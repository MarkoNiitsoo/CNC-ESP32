import { createServer } from 'node:http';
import { readFile, stat } from 'node:fs/promises';
import { networkInterfaces } from 'node:os';
import { createHash, randomBytes } from 'node:crypto';
import path from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';
import { MockJobRunner } from './mock-job-runner.mjs';
import { MockGrbl } from './mock-grbl.mjs';
import { MockMarlin } from './mock-marlin.mjs';
import { MockSD } from './mock-sd.mjs';
import {
  DEFAULT_BAUDRATES,
  DEFAULT_CAPABILITIES,
  SUPPORTED_CONTROLLERS,
  normalizeControllerType,
} from '../www/lib/controller-adapter.js';
import {
  WCS_SLOTS,
  evaluateWorkAreaTrust,
  normalizeWcsSlot,
  normalizeWorkOffsetMethod,
  wcsSlotToPNumber,
} from '../www/lib/work-coordinates.js';
import {
  BOARD_PROFILES,
  getBoardPins,
  validatePinList,
} from '../www/lib/gpio-config.js';
import {
  DEFAULT_PROBE_CONFIG,
  computeRepeatabilityStats,
  validateProbeConfig,
} from '../www/lib/probe-config.js';
import { validateTouchPlateParams } from '../www/lib/touch-plate.js';
import {
  PRO_ATOMIC_FEATURES,
  PRO_BUNDLES,
  licenseGrantsFeature,
} from '../www/lib/modules.js';
import { normalizeBrandConfig } from '../www/lib/brand.js';
import { deviceIdentityLocked, localUrlForHostname, sanitizeHostnameInput } from '../www/lib/device-settings.js';
import { DEFAULT_TOOL_CHANGE_SETTINGS, normalizeToolChangeSettings } from '../www/lib/tool-change-settings.js';
import { migrateProjectSafeZ } from '../www/lib/job-safe-z.js';
import { verifyLicenseKey } from './license-crypto.mjs';
import { LICENSE_PUBLIC_KEY_PEM } from './license-pubkey.mjs';

const DEV_DIR = path.dirname(fileURLToPath(import.meta.url));
const DEFAULT_PROJECT_ROOT = path.resolve(DEV_DIR, '..');

const CONTENT_TYPES = {
  '.css': 'text/css; charset=utf-8', '.gc': 'text/plain; charset=utf-8', '.gcode': 'text/plain; charset=utf-8',
  '.html': 'text/html; charset=utf-8', '.ico': 'image/x-icon', '.jpg': 'image/jpeg', '.js': 'application/javascript; charset=utf-8',
  '.json': 'application/json; charset=utf-8', '.mjs': 'application/javascript; charset=utf-8', '.nc': 'text/plain; charset=utf-8',
  '.png': 'image/png', '.svg': 'image/svg+xml', '.tap': 'text/plain; charset=utf-8', '.txt': 'text/plain; charset=utf-8',
};

function send(res, status, body, contentType = 'application/json; charset=utf-8', headers = {}) {
  const data = Buffer.isBuffer(body) ? body : Buffer.from(String(body));
  res.writeHead(status, { 'Content-Type': contentType, 'Content-Length': data.length, 'Cache-Control': 'no-store', ...headers });
  res.end(data);
}

function json(res, status, value, headers = {}) {
  send(res, status, JSON.stringify(value), 'application/json; charset=utf-8', headers);
}

function errorStatus(message) {
  if (/not found|ENOENT/i.test(message)) return 404;
  if (/exists|active|armed|stale|changed|paused|running|generated|only when.*idle/i.test(message)) return 409;
  if (/unsafe|outside|invalid|must|percent|missing/i.test(message)) return 400;
  return 500;
}

async function readBody(req, limit = 25 * 1024 * 1024) {
  const chunks = [];
  let size = 0;
  for await (const chunk of req) {
    size += chunk.length;
    if (size > limit) throw new Error('request body too large');
    chunks.push(chunk);
  }
  return Buffer.concat(chunks);
}

async function readJson(req) {
  const body = await readBody(req);
  if (!body.length) return {};
  try {
    return JSON.parse(body.toString('utf8'));
  } catch {
    throw new Error('invalid JSON body');
  }
}

function parseMultipart(buffer, contentType) {
  const boundary = contentType.match(/boundary=(?:"([^"]+)"|([^;]+))/i)?.slice(1).find(Boolean);
  if (!boundary) throw new Error('multipart boundary missing');
  const marker = Buffer.from(`--${boundary}`);
  const parts = [];
  let cursor = buffer.indexOf(marker);
  while (cursor >= 0) {
    cursor += marker.length;
    if (buffer.subarray(cursor, cursor + 2).toString() === '--') break;
    if (buffer.subarray(cursor, cursor + 2).toString() === '\r\n') cursor += 2;
    const headerEnd = buffer.indexOf(Buffer.from('\r\n\r\n'), cursor);
    if (headerEnd < 0) break;
    const headers = buffer.subarray(cursor, headerEnd).toString('utf8');
    const next = buffer.indexOf(marker, headerEnd + 4);
    if (next < 0) break;
    const disposition = headers.match(/content-disposition:\s*form-data;\s*name="([^"]+)"(?:;\s*filename="([^"]*)")?/i);
    let end = next;
    if (buffer.subarray(end - 2, end).toString() === '\r\n') end -= 2;
    if (disposition) parts.push({ name: disposition[1], filename: disposition[2] || '', data: buffer.subarray(headerEnd + 4, end) });
    cursor = next;
  }
  return parts;
}

function safeUploadName(filename) {
  const name = String(filename || '');
  if (!name || name === '.' || name === '..' || name.includes('/') || name.includes('\\')) throw new Error('unsafe file name');
  return name;
}

function updateMockSafeZ(env) {
  const backend = env.activeBackend ? env.activeBackend() : env.marlin;
  const machine = backend.machine;
  const zero = env.frame.absoluteFromHome && env.frame.workZeroValid ? env.frame.workZeroMachine : null;
  const workMin = zero ? machine.zMin - Number(zero.z) : machine.zMin;
  const workMax = zero ? machine.zMax - Number(zero.z) : machine.zMax;
  env.frame.safeZ = {
    workMin, workMax, liftMin: Math.max(workMin, Number(backend.position.z)),
    machineMin: machine.zMin, machineMax: machine.zMax,
    mappedToMachine: Boolean(zero), toolLengthReference: 'active-work-zero',
    toolChangeParkMachineZ: env.toolChangeSettings?.parkMachineZ ?? machine.zMax,
  };
}

function syncMockFrame(env) {
  const backend = env.activeBackend ? env.activeBackend() : env.marlin;
  env.frame.positionValid = true;
  env.frame.machine = { ...backend.machinePosition };
  env.frame.work = { ...backend.position };
  env.frame.activeWcs = env.wcs?.activeWcs || 'G54';
  env.frame.coordinateMethod = env.wcs?.lastMethod || 'auto';
  updateMockSafeZ(env);
  env.frame.revision += 1;
}

async function staticFile(wwwRoot, pathname) {
  const routes = { '/': '/index.html', '/files': '/files.html', '/preview': '/preview.html' };
  const route = routes[pathname] || pathname;
  const decoded = decodeURIComponent(route);
  if (decoded.includes('..') || decoded.includes('\\') || !decoded.startsWith('/')) throw new Error('unsafe static path');
  const target = path.resolve(wwwRoot, `.${decoded}`);
  if (!target.startsWith(`${wwwRoot}${path.sep}`)) throw new Error('unsafe static path');
  const info = await stat(target);
  if (!info.isFile()) throw new Error('static file not found');
  return { body: await readFile(target), contentType: CONTENT_TYPES[path.extname(target).toLowerCase()] || 'application/octet-stream' };
}

function controllerCapabilitiesFor(type) {
  const caps = DEFAULT_CAPABILITIES[type] || DEFAULT_CAPABILITIES.marlin;
  return { ...caps };
}

function buildControllerPayload(env) {
  const type = env.controller.activeType;
  return {
    ok: true,
    mode: env.controller.mode,
    selectedType: env.controller.selectedType,
    activeType: type,
    type,
    detectedType: env.controller.detectedType,
    identity: env.controller.identity,
    baudrate: env.controller.baudrate,
    configuredBaudrate: env.controller.configuredBaudrate,
    motionState: env.controller.motionState,
    commandAcknowledged: env.controller.commandAcknowledged,
    motionComplete: env.controller.motionComplete,
    capabilities: controllerCapabilitiesFor(type),
    supportedControllers: [...SUPPORTED_CONTROLLERS],
  };
}

export async function createMockEnvironment(options = {}) {
  const projectRoot = path.resolve(options.projectRoot || DEFAULT_PROJECT_ROOT);
  const configPath = options.configPath || path.join(projectRoot, 'dev', 'mock-config.json');
  const config = { ...JSON.parse(await readFile(configPath, 'utf8')), ...(options.config || {}) };
  const sd = new MockSD(options.mockRoot || path.join(projectRoot, 'dev', 'mock-sd'));
  await sd.seedSamples();
  const marlin = new MockMarlin(config);
  const grbl = new MockGrbl(config);
  const initialType = normalizeControllerType(
    options.controllerType ?? config.controllerType ?? process.env.CNC_MOCK_CONTROLLER ?? 'marlin',
  );
  const activeType = initialType === 'auto' ? 'marlin' : initialType;
  const controller = {
    mode: initialType === 'auto' ? 'auto' : 'manual',
    selectedType: initialType,
    activeType,
    detectedType: activeType,
    configuredBaudrate: 0,
    baudrate: DEFAULT_BAUDRATES[activeType] || 250000,
    identity: activeType === 'grbl' ? 'Grbl 1.1h' : 'MockMarlin 2.1.1',
    motionState: 'idle',
    commandAcknowledged: true,
    motionComplete: true,
  };
  const activeBackend = () => (controller.activeType === 'grbl' ? grbl : marlin);
  const wcs = { activeWcs: 'G54', lastMethod: 'auto' };
  const gpio = {
    boardProfile: 'esp32cam',
    pins: [],
    states: {},
  };
  const probe = {
    config: { ...DEFAULT_PROBE_CONFIG, stages: DEFAULT_PROBE_CONFIG.stages.map((s) => ({ ...s })) },
    state: 'idle',
    lastResult: null,
    repeatability: null,
    sim: {
      contactZ: -5.0,
      alreadyTriggered: false,
      stuck: false,
      commError: false,
      noiseMm: 0.004,
    },
  };
  const frame = {
    machine: null, work: { ...activeBackend().position }, positionValid: true, workZeroMachine: null,
    homedAxes: { x: false, y: false, z: false }, homingEpoch: 0, homingSessionId: '',
    bootSessionId: `mock-boot-${Date.now()}`, absoluteFromHome: false, manualWorkFrameValid: false,
    workZeroValid: false, frameMode: 'untrusted', homeReference: null, revision: 0, zeroRevision: 0, trusted: false,
    activeWcs: 'G54', coordinateMethod: 'auto', controllerResetDetected: false, invalidationReason: '',
  };
  const toolChangeSettings = { ...DEFAULT_TOOL_CHANGE_SETTINGS };
  const bootstrapEnv = { frame, marlin: activeBackend(), toolChangeSettings };
  updateMockSafeZ(bootstrapEnv);
  const runner = new MockJobRunner({
    sd, marlin: activeBackend(), frame, toolChangeSettings, lineDelayMs: config.lineDelayMs,
    realtimeHold: config.realtimeHold !== false,
    realisticTestMotionTiming: Boolean(options.realisticTestMotionTiming ?? config.realisticTestMotionTiming),
  });
  const jog = {
    state: 'IDLE', safeJog: true, zLiftedForJog: false, safeLiftZ: 70,
    zRestoreAvailable: false, originalZ: null, safeLiftWorkZ: null, zChangedDuringJog: false,
    commandedPositionCaptured: false, commandedWorkX: null, commandedWorkY: null, commandedWorkZ: null,
    xyFeedMax: 3000, zFeedMax: 400, lastCommand: '', lastError: '',
    lastUpdateAt: 0,
  };
  const marlinLog = { entries: [], nextId: 1, lastCritical: null };
  const chipId = String(config.chipId || '48E729A1B2C3').replace(/[:\-\s]/g, '').trim().toUpperCase();
  const device = {
    deviceId: 'DEVM01', chipId, hostname: 'cnc', friendlyName: 'ESP32 CNC Dev Mock', ip: '127.0.0.1',
    mode: 'mock', mdnsEnabled: true,
    bluetooth: { enabled: true, advertiseName: true, started: true, name: 'CNC cnc.local' },
    configSource: 'mock',
  };
  const recoveryCheckpoint = {
    available: false, requiresReview: false, bootInterrupted: false,
    requiresHoming: false, resetReason: '', checkpoint: null,
  };
  const operator = {
    configured: false, pin: '', token: '', owner: '', lastSeenAt: 0,
    browserId: '', rememberedBrowserId: '', rememberedOwner: '',
    leaseMs: Number(config.operatorLeaseMs ?? 45000), otaUnlockedUntil: 0, controlSessionEpoch: 0,
    // Optional claim gate; mirrors the firmware default (OFF = control is open).
    claimRequired: false,
    // WS command-authorization secret — never sent in state slices, only in Claim/Reconnect body.
    socketCommandToken: '',
  };
  const license = {
    key: String(config.licenseKey || '').trim(),
    publicKeyPem: config.licensePublicKeyPem || LICENSE_PUBLIC_KEY_PEM,
    mockUnlockAll: config.mockUnlockAll !== false,
  };
  return {
    projectRoot, wwwRoot: path.join(projectRoot, 'www'), config, sd, marlin, grbl, controller, activeBackend,
    wcs, gpio, probe, runner, frame, jog, device, marlinLog,
    toolChangeSettings, recoveryCheckpoint, operator, license, startedAt: Date.now(),
  };
}

export async function createMockServer(options = {}) {
  const env = await createMockEnvironment(options);
  const operatorLockEnabled = env.config.operatorLockEnabled !== false;
  // Optional claim gate; the dev default mirrors the firmware default (OFF =
  // control is open). Tests of the locked contract opt in via config.
  env.operator.claimRequired = env.config.operatorClaimRequired === true;
  try {
    const sdConfigPath = path.join(env.sd.root, 'esp32-cnc', 'config.json');
    if (fs.existsSync(sdConfigPath)) {
      const parsed = JSON.parse(fs.readFileSync(sdConfigPath, 'utf8'));
      const op = parsed && typeof parsed.operator === 'object' ? parsed.operator : null;
      if (op) {
        if (typeof op.claimRequired === 'boolean') env.operator.claimRequired = op.claimRequired;
        const pin = typeof op.pin === 'string' ? op.pin.trim() : '';
        if (/^\d{6,12}$/.test(pin)) {
          env.operator.pin = pin;
          env.operator.configured = true;
          env.operator.rememberedBrowserId = '';
          env.operator.rememberedOwner = '';
          delete op.pin;
          if (Object.keys(op).length === 0) delete parsed.operator;
          fs.writeFileSync(sdConfigPath, `${JSON.stringify(parsed, null, 2)}\n`, 'utf8');
        }
      }
    }
  } catch {}
  const requestToken = (req) => String(req.headers.cookie || '').split(';')
    .map((part) => part.trim()).find((part) => part.startsWith('cnc_operator='))?.slice(13) || '';
  const operatorActive = () => {
    if (!env.operator.token) return false;
    if (Date.now() - env.operator.lastSeenAt <= env.operator.leaseMs) return true;
    env.operator.otaUnlockedUntil = 0;
    return false;
  };
  const operatorAuthorized = (req, refresh = true) => {
    const active = operatorActive();
    const valid = active && Boolean(env.operator.token) && requestToken(req) === env.operator.token;
    if (valid && refresh) env.operator.lastSeenAt = Date.now();
    return valid;
  };
  const operatorStatus = (req) => {
    const active = operatorActive();
    const controller = active && Boolean(env.operator.token) && requestToken(req) === env.operator.token;
    return {
      ok: true, configured: env.operator.configured, claimRequired: env.operator.claimRequired,
      active, controller, readOnly: !controller && env.operator.claimRequired,
      canClaim: !active, owner: active || controller ? env.operator.owner : null,
      leaseRemainingMs: active ? Math.max(0, env.operator.leaseMs - (Date.now() - env.operator.lastSeenAt)) : 0,
      leaseMs: env.operator.leaseMs,
      controlSessionEpoch: active ? env.operator.controlSessionEpoch : 0,
      otaUnlocked: controller && Date.now() < env.operator.otaUnlockedUntil,
    };
  };
  const operatorControlSlice = () => {
    const active = operatorActive();
    return {
      configured: env.operator.configured,
      claimRequired: env.operator.claimRequired,
      active,
      owner: active ? env.operator.owner : null,
      leaseMs: env.operator.leaseMs,
      leaseExpiresAtUptimeMs: active
        ? Math.max(0, env.operator.lastSeenAt + env.operator.leaseMs - env.startedAt)
        : 0,
      controlSessionEpoch: active ? env.operator.controlSessionEpoch : 0,
      canClaim: !active,
    };
  };
  const wsCommandLedger = new Map();
  const deferredWsCommands = [];
  // Simulated cooperative machine operations: admitted at ACK time, executed
  // after config.machineOperationDelayMs (default 0 = next macrotask), and
  // cancellable by Stop before execution, mirroring the firmware engine.
  const pendingMachineOps = [];
  // Cooperative WS job.start: admitted (validated + PREPARING) at ACK time,
  // preparation completes after config.jobStartDelayMs (default 0), cancellable
  // by Stop with ABORTED_BY_STOP, mirroring the firmware PREPARING lifecycle.
  let pendingJobStart = null;
  const wsCommandQueueCapacity = 8;
  const clearWsCommandSession = () => {
    deferredWsCommands.splice(0);
    wsCommandLedger.clear();
  };
  const rememberWsLedger = (commandId, entry) => {
    wsCommandLedger.delete(commandId);
    wsCommandLedger.set(commandId, entry);
    while (wsCommandLedger.size > 32) wsCommandLedger.delete(wsCommandLedger.keys().next().value);
  };
  const machineActionNames = ['machine.home', 'machine.setWorkZero', 'machine.setZZero'];
  const executeSharedJobOperation = (action, payload = {}, { validateOnly = false } = {}) => {
    try {
      let body;
      // Cooperative machine operations: admission (guards only) runs before the
      // ACK so payload/state conflicts reject immediately; execution happens
      // later, mirroring the firmware engine's loop()-tick progression.
      if (validateOnly && machineActionNames.includes(action)) {
        if (pendingMachineOps.length > 0) {
          return { ok: false, accepted: true, httpStatus: 409, code: 'MACHINE_STATE_CONFLICT', message: 'another machine operation is already in progress', body: null };
        }
        if (action === 'machine.home' && env.runner.isActive()) {
          return { ok: false, accepted: true, httpStatus: 409, code: 'MACHINE_STATE_CONFLICT', message: 'homing requires idle Marlin transport', body: null };
        }
        if (action === 'machine.setWorkZero' && (!env.frame.trusted && !env.frame.manualWorkFrameValid || env.runner.isActive())) {
          return { ok: false, accepted: true, httpStatus: 409, code: 'MACHINE_STATE_CONFLICT', message: 'Home All or a confirmed manual work frame is required before setting work zero', body: null };
        }
        if (action === 'machine.setZZero') {
          const toolChangeWindow = env.runner.status.state === 'PAUSED' && env.runner.status.toolChangePending && env.runner.status.toolChangeReady;
          if ((!env.frame.trusted && !env.frame.manualWorkFrameValid) || !env.frame.workZeroValid ||
              (env.runner.isActive() && !toolChangeWindow)) {
            return { ok: false, accepted: true, httpStatus: 409, code: 'MACHINE_STATE_CONFLICT', message: 'an active work frame and idle transport or a ready M6 stop are required before setting Z zero', body: null };
          }
        }
        return { ok: true, accepted: true, httpStatus: 200, code: 'VALIDATED', message: 'admitted', body: null };
      }
      if (action === 'safety.stop' || action === 'job.stop') {
        const stoppedManual = abortMockManualMove('stop');
        if (env.runner.status.state === 'STOPPING') body = env.runner.snapshot('Stop already in progress.');
        else if ((stoppedManual || (Date.now() - lastManualMoveStoppedAt < 1500)) && !env.runner.isActive()) {
          body = env.runner.snapshot('Manual move stopped.');
        } else body = env.runner.stop();
      } else if (action === 'job.pause') {
        body = env.runner.pause();
      } else if (action === 'job.resume') {
        body = env.runner.resume();
      } else if (action === 'job.setFeedOverride') {
        body = env.runner.setFeedOverride(payload.percent);
      } else if (action === 'machine.home') {
        if (env.runner.isActive()) return { ok: false, accepted: true, httpStatus: 409, code: 'MACHINE_STATE_CONFLICT', message: 'homing requires idle Marlin transport', body: null };
        const axes = String(payload.axes || 'all').toLowerCase();
        if (!['x', 'y', 'z', 'xy', 'all'].includes(axes)) {
          return { ok: false, accepted: true, httpStatus: 400, code: 'INVALID_PAYLOAD', message: 'axes must be x, y, z, xy, or all', body: null };
        }
        env.marlin.allowHoming = true;
        const suffix = axes === 'all' ? '' : ` ${axes.toUpperCase().split('').join(' ')}`;
        const result = env.marlin.execute(`G28${suffix}`);
        env.marlin.allowHoming = false;
        if (!result.ok) {
          return { ok: false, accepted: true, httpStatus: 502, code: 'EXECUTION_FAILED', message: `Marlin homing failed: ${result.error || result.response}`, body: null };
        }

        if (axes === 'all') {
          env.marlin.execute('G54');
          env.marlin.execute('G92 X0 Y0 Z0');
          env.frame.homedAxes = { x: true, y: true, z: true };
          env.frame.homingEpoch += 1;
          env.frame.homingSessionId = `mock-home-${env.frame.homingEpoch}-${Date.now()}`;
          env.frame.absoluteFromHome = true;
          env.frame.manualWorkFrameValid = false;
          env.frame.workZeroValid = true;
          env.frame.frameMode = 'homed';
          env.frame.homeReference = {
            counts: Object.fromEntries(['x', 'y', 'z'].map((axis) => [axis, Math.round(env.marlin.machinePosition[axis] * env.marlin.stepsPerMm[axis])])),
            stepsPerMm: { ...env.marlin.stepsPerMm },
          };
          env.frame.trusted = true;
          env.frame.workZeroMachine = { ...env.marlin.machinePosition };
        } else {
          for (const axis of axes) env.frame.homedAxes[axis] = true;
          env.frame.trusted = false;
          env.frame.absoluteFromHome = false;
          env.frame.manualWorkFrameValid = false;
          env.frame.workZeroValid = false;
          env.frame.frameMode = 'untrusted';
          env.frame.homingSessionId = '';
          env.frame.homeReference = null;
          env.frame.workZeroMachine = null;
        }
        env.frame.machine = { ...env.marlin.machinePosition };
        env.frame.work = { ...env.marlin.position };
        syncMockFrame(env);
        body = env.frame;
      } else if (action === 'machine.setWorkZero') {
        if ((!env.frame.trusted && !env.frame.manualWorkFrameValid) || env.runner.isActive()) {
          return { ok: false, accepted: true, httpStatus: 409, code: 'MACHINE_STATE_CONFLICT', message: 'Home All or a confirmed manual work frame is required before setting work zero', body: null };
        }
        const axes = String(payload.axes || '').toLowerCase() || 'xyz';
        if (!['x', 'y', 'xyz'].includes(axes)) {
          return { ok: false, accepted: true, httpStatus: 400, code: 'INVALID_PAYLOAD', message: 'axes must be x, y, or xyz', body: null };
        }
        const backend = env.activeBackend();
        const isGrbl = env.controller.activeType === 'grbl';
        const posCmd = isGrbl ? '?' : 'M114';
        const before = backend.execute(posCmd).response;
        const zeroCmd = isGrbl
          ? (axes === 'x' ? 'G10 L20 P1 X0' : axes === 'y' ? 'G10 L20 P1 Y0' : 'G10 L20 P1 X0 Y0 Z0')
          : (axes === 'x' ? 'G92 X0' : axes === 'y' ? 'G92 Y0' : 'G92 X0 Y0 Z0');
        backend.execute(zeroCmd);
        const after = backend.execute(posCmd).response;
        syncMockFrame(env);
        if (env.frame.absoluteFromHome) {
          env.frame.workZeroMachine ||= { ...backend.machinePosition };
          if (axes === 'x' || axes === 'xyz') env.frame.workZeroMachine.x = backend.machinePosition.x;
          if (axes === 'y' || axes === 'xyz') env.frame.workZeroMachine.y = backend.machinePosition.y;
          if (axes === 'xyz') env.frame.workZeroMachine.z = backend.machinePosition.z;
        }
        env.frame.workZeroValid = true;
        updateMockSafeZ(env);
        env.frame.revision += 1;
        env.frame.zeroRevision = env.frame.revision;
        body = { ok: true, axes, before, after, frame: env.frame };
      } else if (action === 'machine.setZZero') {
        const toolChangeWindow = env.runner.status.state === 'PAUSED' && env.runner.status.toolChangePending && env.runner.status.toolChangeReady;
        if ((!env.frame.trusted && !env.frame.manualWorkFrameValid) || !env.frame.workZeroValid ||
            (env.runner.isActive() && !toolChangeWindow)) {
          return { ok: false, accepted: true, httpStatus: 409, code: 'MACHINE_STATE_CONFLICT', message: 'an active work frame and idle transport or a ready M6 stop are required before setting Z zero', body: null };
        }
        const backend = env.activeBackend();
        const isGrbl = env.controller.activeType === 'grbl';
        const posCmd = isGrbl ? '?' : 'M114';
        const before = backend.execute(posCmd).response;
        backend.execute(isGrbl ? 'G10 L20 P1 Z0' : 'G92 Z0');
        const after = backend.execute(posCmd).response;
        syncMockFrame(env);
        if (env.frame.workZeroMachine) env.frame.workZeroMachine.z = backend.machinePosition.z;
        updateMockSafeZ(env);
        env.frame.zeroRevision = env.frame.revision;
        if (toolChangeWindow) {
          env.runner.markToolChangeZZero('manual');
        }
        body = { ok: true, before, after, frame: env.frame };
      } else {
        return { ok: false, accepted: true, httpStatus: 400, code: 'INVALID_COMMAND',
          message: `Unknown action: ${action}`, body: null };
      }
      return { ok: true, accepted: true, httpStatus: 200, code: 'OK',
        message: body.message || 'Command completed.', body };
    } catch (error) {
      const message = String(error.message || error);
      const communicationError = /P000|R000|UART|communication/i.test(message);
      const invalidPayload = action === 'job.setFeedOverride' && /between 10 and 200/i.test(message);
      // Machine actions reject with MACHINE_STATE_CONFLICT to match firmware perform* cores;
      // job actions keep JOB_STATE_CONFLICT to match performJobPause/Stop/Resume.
      const machineAction = action === 'machine.home' || action === 'machine.setWorkZero' ||
        action === 'machine.setZZero';
      return {
        ok: false,
        accepted: true,
        httpStatus: communicationError ? 503 : invalidPayload ? 400 : 409,
        code: communicationError ? 'COMM_ERROR'
          : invalidPayload ? 'INVALID_PAYLOAD'
          : machineAction ? 'MACHINE_STATE_CONFLICT'
          : 'JOB_STATE_CONFLICT',
        message,
        body: null,
      };
    }
  };
  const mutationTouchesLockedFile = (candidate) => {
    if (!env.runner.isActive() && !env.recoveryCheckpoint.requiresReview) return false;
    const normalized = String(candidate || '').replace(/\/$/, '');
    const locked = [
      env.runner.status.gcodePath, env.runner.status.jobPath, env.runner.status.authorizationActiveRunPath,
      env.recoveryCheckpoint.checkpoint?.gcodePath, env.recoveryCheckpoint.checkpoint?.jobPath,
      env.recoveryCheckpoint.checkpoint?.authorizationActiveRunPath,
    ].filter(Boolean);
    return locked.some((item) => item === normalized || item.startsWith(`${normalized}/`));
  };
  const server = createServer(async (req, res) => {
    try {
      const url = new URL(req.url || '/', 'http://localhost');
      const pathname = url.pathname;

      if (env.runner.controllerState === 'unresponsive' || env.runner.controllerState === 'recovering') {
        const exempt = ['/api/job/stop', '/api/jog/stop', '/api/stop', '/api/controller/recover', '/api/operator/status', '/api/health', '/api/device', '/api/brand', '/api/license', '/api/modules', '/api/job/status', '/api/ui/status', '/api/sd/status', '/api/marlin/log'];
        if (!exempt.includes(pathname) && !pathname.startsWith('/api/operator/') && !pathname.startsWith('/api/license')) {
          return json(res, 503, {
            ok: false,
            error: 'Marlin is not responding. Machine commands are blocked until controller communication is restored.',
            controllerState: env.runner.controllerState,
          });
        }
      }

      if (req.method === 'POST' && pathname === '/api/controller/recover') {
        if (env.runner.isActive()) return json(res, 409, { ok: false, error: 'Controller recovery cannot be started while a job or jog is active.' });
        const result = await env.runner.recoverController();
        if (!result.ok) {
          return json(res, 503, result);
        }
        return json(res, 200, result);
      }

      if (req.method === 'GET' && pathname === '/api/operator/status') {
        return json(res, 200, operatorStatus(req));
      }
      if (req.method === 'POST' && pathname === '/api/operator/claim') {
        const body = await readJson(req);
        const owner = String(body.owner || '').trim();
        const pin = String(body.pin || '').trim();
        const browserId = String(body.browserId || '').trim();
        if (!owner || owner.length > 32 || !/^\d{6,12}$/.test(pin) || !/^[a-f0-9]{64}$/.test(browserId)) {
          return json(res, 400, { ok: false, error: 'owner, browser identity, and a 6-12 digit PIN are required' });
        }
        if (operatorActive() && !operatorAuthorized(req, false)) {
          return json(res, 423, { ...operatorStatus(req), ok: false, error: 'Operator control is locked.' });
        }
        if (env.operator.configured && pin !== env.operator.pin) {
          return json(res, 403, { ok: false, error: 'incorrect operator PIN' });
        }
        const newEpoch = (env.operator.controlSessionEpoch + 1) || 1;
        Object.assign(env.operator, {
          configured: true, pin, token: randomBytes(20).toString('hex'), owner,
          browserId, rememberedBrowserId: browserId, rememberedOwner: owner,
          lastSeenAt: Date.now(), otaUnlockedUntil: 0,
          controlSessionEpoch: newEpoch,
          socketCommandToken: randomBytes(20).toString('hex'),
        });
        clearWsCommandSession();
        const cookie = `cnc_operator=${env.operator.token}`;
        const claimStatus = operatorStatus({ headers: { cookie } });
        return json(res, 200, { ...claimStatus, socketCommandToken: env.operator.socketCommandToken }, {
          'Set-Cookie': `${cookie}; Path=/; SameSite=Strict; HttpOnly; Max-Age=31536000`,
        });
      }
      if (req.method === 'POST' && pathname === '/api/operator/reconnect') {
        const browserId = String((await readJson(req)).browserId || '').trim();
        if (!/^[a-f0-9]{64}$/.test(browserId)) {
          return json(res, 400, { ok: false, error: 'valid browser identity is required' });
        }
        if (!env.operator.rememberedBrowserId || browserId !== env.operator.rememberedBrowserId) {
          return json(res, 403, { ok: false, error: 'this browser is not the remembered controller' });
        }
        const activeSession = operatorActive();
        if (activeSession && env.operator.browserId && browserId !== env.operator.browserId) {
          return json(res, 423, { ...operatorStatus(req), ok: false, error: 'Operator control is locked.' });
        }
        if (activeSession) {
          env.operator.lastSeenAt = Date.now();
        } else {
          Object.assign(env.operator, {
            token: randomBytes(20).toString('hex'),
            owner: env.operator.rememberedOwner || 'Remembered controller',
            browserId,
            lastSeenAt: Date.now(),
            otaUnlockedUntil: 0,
            controlSessionEpoch: (env.operator.controlSessionEpoch + 1) || 1,
            socketCommandToken: randomBytes(20).toString('hex'),
          });
          clearWsCommandSession();
        }
        const cookie = `cnc_operator=${env.operator.token}`;
        const reconnStatus = operatorStatus({ headers: { cookie } });
        return json(res, 200, { ...reconnStatus, socketCommandToken: env.operator.socketCommandToken }, {
          'Set-Cookie': `${cookie}; Path=/; SameSite=Strict; HttpOnly; Max-Age=31536000`,
        });
      }
      if (req.method === 'POST' && pathname === '/api/operator/heartbeat') {
        if (!operatorAuthorized(req)) return json(res, 423, { ...operatorStatus(req), ok: false, error: 'Operator control is locked.' });
        return json(res, 200, operatorStatus(req));
      }
      if (req.method === 'POST' && pathname === '/api/operator/release') {
        if (!operatorAuthorized(req)) return json(res, 423, { ...operatorStatus(req), ok: false, error: 'Operator control is locked.' });
        Object.assign(env.operator, {
          token: '', owner: '', browserId: '', rememberedBrowserId: '', rememberedOwner: '',
          lastSeenAt: 0, otaUnlockedUntil: 0, socketCommandToken: '', // revoke WS command auth
        });
        clearWsCommandSession();
        return json(res, 200, operatorStatus(req), { 'Set-Cookie': 'cnc_operator=; Path=/; Max-Age=0' });
      }
      if (req.method === 'PUT' && pathname === '/api/operator/pin') {
        if (!operatorAuthorized(req)) return json(res, 423, { ...operatorStatus(req), ok: false, error: 'Operator control is locked.' });
        const body = await readJson(req);
        if (body.currentPin !== env.operator.pin) return json(res, 403, { ok: false, error: 'current operator PIN is incorrect' });
        if (!/^\d{6,12}$/.test(String(body.newPin || ''))) return json(res, 400, { ok: false, error: 'new PIN must contain 6-12 digits' });
        env.operator.pin = String(body.newPin);
        env.operator.otaUnlockedUntil = 0;
        return json(res, 200, { ok: true, message: 'Operator PIN updated.' });
      }
      if (req.method === 'PUT' && pathname === '/api/operator/settings') {
        // Mirrors firmware operatorRoute gating: controller-only while the
        // claim requirement holds, open while it does not. Toggling never
        // disturbs an active session (no epoch bump, no token clearing).
        if (env.operator.claimRequired && !operatorAuthorized(req)) {
          return json(res, 423, { ...operatorStatus(req), ok: false, error: 'Operator control is locked.' });
        }
        const body = await readJson(req);
        if (typeof body.claimRequired !== 'boolean') {
          return json(res, 400, { ok: false, error: 'claimRequired must be a JSON boolean' });
        }
        env.operator.claimRequired = body.claimRequired;
        return json(res, 200, operatorStatus(req));
      }
      if (req.method === 'POST' && pathname === '/api/operator/ota-unlock') {
        if (!operatorAuthorized(req)) return json(res, 423, { ...operatorStatus(req), ok: false, error: 'Operator control is locked.' });
        if (env.runner.isActive()) return json(res, 409, { ok: false, error: 'OTA unlock is allowed only while the machine is idle' });
        if ((await readJson(req)).pin !== env.operator.pin) return json(res, 403, { ok: false, error: 'operator PIN is incorrect' });
        env.operator.otaUnlockedUntil = Date.now() + 120000;
        return json(res, 200, { ok: true, message: 'OTA unlocked for 2 minutes.' });
      }
      // Open control mode (claimRequired=false): mutating routes are ungated.
      // The /api/operator/* claim-flow routes above keep their own strict gate.
      if (operatorLockEnabled && env.operator.claimRequired && req.method !== 'GET' && !operatorAuthorized(req)) {
        return json(res, 423, { ...operatorStatus(req), ok: false, error: 'Operator control is locked. Claim the controller session with the device PIN.' });
      }

      if (req.method === 'GET' && pathname === '/api/health') {
        return json(res, 200, {
          firmware: 'CNC-ESP32 Mock Dev Server', firmwareVersion: 'mock-dev', buildDate: new Date().toISOString().slice(0, 10),
          buildTime: 'local', uptimeMs: Date.now() - env.startedAt, freeHeap: 0, flashSize: 0, sketchSize: 0,
          freeSketchSpace: 0, baudrate: env.controller.baudrate, controllerType: env.controller.activeType,
          wifiMode: 'mock', ipAddress: '127.0.0.1', ssid: 'DEV MOCK', rssi: 0,
          sdMounted: true, sdCardType: 'MOCK_FS', sdTotalBytes: 0, sdUsedBytes: 0, sdFreeBytes: 0,
          mockMode: true, modeLabel: 'DEV MOCK - NO REAL MACHINE',
        });
      }
      if (req.method === 'GET' && pathname === '/api/controller') {
        return json(res, 200, buildControllerPayload(env));
      }
      if (req.method === 'POST' && pathname === '/api/controller') {
        if (env.runner.isActive() || env.jog.state !== 'IDLE') {
          return json(res, 409, { ok: false, error: 'controller configuration requires idle transport' });
        }
        const body = await readJson(req);
        if (body.mode !== undefined) {
          env.controller.mode = String(body.mode).toLowerCase() === 'auto' ? 'auto' : 'manual';
        }
        if (body.type !== undefined) {
          const nextSel = normalizeControllerType(body.type);
          env.controller.selectedType = nextSel;
          if (nextSel === 'auto') {
            env.controller.mode = 'auto';
          } else {
            env.controller.activeType = nextSel;
          }
        }
        if (body.baudrate !== undefined) {
          const reqBaud = Number(body.baudrate);
          if (![0, 115200, 250000].includes(reqBaud)) {
            return json(res, 400, { ok: false, error: 'baudrate must be 0 (auto), 115200, or 250000' });
          }
          env.controller.configuredBaudrate = reqBaud;
        }
        const active = env.controller.activeType;
        env.controller.baudrate = env.controller.configuredBaudrate || DEFAULT_BAUDRATES[active] || 250000;
        env.controller.identity = active === 'grbl' ? 'Grbl 1.1h' : 'MockMarlin 2.1.1';
        env.controller.detectedType = active;
        env.runner.marlin = env.activeBackend();
        syncMockFrame(env);
        const normState = mockNormalizedAuthoritativeState();
        triggerStateSliceChange('controller', normState.controller);
        triggerStateSliceChange('machineProfile', normState.machineProfile);
        triggerStateSliceChange('machine', normState.machine);
        return json(res, 200, buildControllerPayload(env));
      }
      if (req.method === 'POST' && pathname === '/api/controller/detect') {
        if (env.runner.isActive() || env.jog.state !== 'IDLE') {
          return json(res, 409, { ok: false, error: 'controller detection requires idle transport' });
        }
        const backend = env.activeBackend();
        const detected = env.controller.activeType;
        backend.execute(detected === 'grbl' ? '$I' : 'M115');
        env.controller.detectedType = detected;
        env.controller.identity = detected === 'grbl' ? 'Grbl 1.1h' : 'MockMarlin 2.1.1';
        const normState = mockNormalizedAuthoritativeState();
        triggerStateSliceChange('controller', normState.controller);
        triggerStateSliceChange('machineProfile', normState.machineProfile);
        return json(res, 200, buildControllerPayload(env));
      }
      if (req.method === 'GET' && pathname === '/api/device') {
        return json(res, 200, { ...env.device, localUrl: localUrlForHostname(env.device.hostname) });
      }
      if (req.method === 'PATCH' && pathname === '/api/device') {
        if (deviceIdentityLocked(env.runner.status.state)) throw new Error('Device address can be changed only when the machine is idle.');
        const body = await readJson(req);
        const hostname = sanitizeHostnameInput(body.hostname);
        const friendlyName = String(body.friendlyName || '').trim();
        if (!friendlyName) throw new Error('friendlyName is required');
        env.device.hostname = hostname;
        env.device.friendlyName = friendlyName;
        env.device.bluetooth.name = `CNC ${hostname}.local`;
        await env.sd.writeText('/esp32-cnc/config.json', JSON.stringify({
          device: { hostname, friendlyName }, bluetooth: { enabled: true, advertiseName: true },
        }, null, 2), { overwrite: true });
        return json(res, 200, {
          ok: true, requiresRestart: true, sdConfigWritten: true,
          device: { hostname, friendlyName, localUrl: localUrlForHostname(hostname), bleName: env.device.bluetooth.name },
        });
      }
      if (req.method === 'POST' && pathname === '/api/system/restart') {
        if (deviceIdentityLocked(env.runner.status.state)) throw new Error('Restart is allowed only when the machine is idle.');
        return json(res, 202, { ok: true, restarting: true, mockMode: true });
      }
      const firmwareBuildYmd = Number(env.config.firmwareBuildYmd || new Date().toISOString().slice(0, 10).replace(/-/g, ''));
      const currentLicenseStatus = () => {
        if (env.license.key) {
          const verified = verifyLicenseKey(env.license.key, [env.device.chipId, env.device.deviceId], {
            publicKeyPem: env.license.publicKeyPem,
            firmwareBuildYmd,
          });
          if (verified.valid) {
            return {
              ok: true,
              deviceId: env.device.deviceId,
              chipId: env.device.chipId,
              valid: true,
              tier: verified.tier,
              features: verified.features,
              expiresAt: verified.expiresAt,
              updatesUntil: verified.updatesUntil || null,
              firmwareBuildYmd,
              source: 'key',
              mockMode: true,
              mockUnlockAll: false,
            };
          }
          return {
            ok: true,
            deviceId: env.device.deviceId,
            chipId: env.device.chipId,
            valid: false,
            tier: 'free',
            features: [],
            expiresAt: verified.expiresAt || null,
            updatesUntil: verified.updatesUntil || null,
            firmwareBuildYmd,
            source: 'none',
            error: verified.error,
            mockMode: true,
            mockUnlockAll: false,
          };
        }
        if (env.license.mockUnlockAll) {
          return {
            ok: true,
            deviceId: env.device.deviceId,
            chipId: env.device.chipId,
            valid: true,
            tier: 'pro',
            features: ['pro'],
            expiresAt: null,
            updatesUntil: null,
            firmwareBuildYmd,
            source: 'mock-dev',
            mockMode: true,
            mockUnlockAll: true,
          };
        }
        return {
          ok: true,
          deviceId: env.device.deviceId,
          chipId: env.device.chipId,
          valid: false,
          tier: 'free',
          features: [],
          expiresAt: null,
          updatesUntil: null,
          firmwareBuildYmd,
          source: 'none',
          mockMode: true,
          mockUnlockAll: false,
        };
      };
      const requireMockProFeature = (featureId) => {
        const lic = currentLicenseStatus();
        if (lic.mockUnlockAll || licenseGrantsFeature(lic, featureId)) {
          return true;
        }
        json(res, 403, {
          ok: false,
          code: 'LICENSE_REQUIRED',
          feature: featureId,
          error: `Pro license required for feature: ${featureId}`,
        });
        return false;
      };
      if (req.method === 'GET' && pathname === '/api/brand') {
        let brandRaw = env.config.brand || {};
        let source = env.config.brand ? 'config' : 'defaults';
        try {
          const sdText = await env.sd.readText('/esp32-cnc/brand.json');
          if (sdText) {
            brandRaw = JSON.parse(sdText);
            source = 'sd';
          }
        } catch {
          // Use defaults when /esp32-cnc/brand.json is absent
        }
        return json(res, 200, { ok: true, ...normalizeBrandConfig({ ...brandRaw, source }) });
      }
      if (req.method === 'GET' && pathname === '/api/modules') {
        const lic = currentLicenseStatus();
        let registryModules = [];
        try {
          const rawRegistry = await readFile(path.join(env.wwwRoot, 'modules', 'registry.json'), 'utf8');
          const parsedRegistry = JSON.parse(rawRegistry);
          if (Array.isArray(parsedRegistry?.modules)) {
            registryModules = parsedRegistry.modules;
          }
        } catch {
          registryModules = [];
        }
        return json(res, 200, {
          ok: true,
          edition: registryModules.length > 0 ? 'pro' : 'core',
          licenseValid: Boolean(lic.valid),
          tier: lic.tier,
          bundles: PRO_BUNDLES,
          modules: registryModules.map((mod) => ({
            id: mod.id,
            tier: mod.tier || 'core',
            unlocked: mod.tier !== 'pro' || Boolean(lic.mockUnlockAll || licenseGrantsFeature(lic, mod.id)),
          })),
        });
      }
      if (req.method === 'GET' && pathname === '/api/license') {
        return json(res, 200, currentLicenseStatus());
      }
      if (req.method === 'POST' && pathname === '/api/license') {
        const body = await readJson(req);
        const rawKey = String(body.key || '').trim();
        const verified = verifyLicenseKey(rawKey, [env.device.chipId, env.device.deviceId], {
          publicKeyPem: env.license.publicKeyPem,
          firmwareBuildYmd,
        });
        if (!verified.valid) {
          return json(res, 400, { ok: false, error: verified.error || 'Invalid license key' });
        }
        env.license.key = rawKey;
        env.license.mockUnlockAll = false;
        await env.sd.writeText('/esp32-cnc/license.key', rawKey, { overwrite: true });
        return json(res, 200, currentLicenseStatus());
      }
      if (req.method === 'DELETE' && pathname === '/api/license') {
        env.license.key = '';
        env.license.mockUnlockAll = false;
        await env.sd.delete('/esp32-cnc/license.key').catch(() => {});
        return json(res, 200, currentLicenseStatus());
      }
      if (req.method === 'POST' && pathname === '/api/license/mock-mode') {
        const body = await readJson(req);
        const mode = String(body.mode || '').toLowerCase();
        if (mode !== 'free' && mode !== 'pro') {
          return json(res, 400, { ok: false, error: 'mode must be free or pro' });
        }
        env.license.key = '';
        env.license.mockUnlockAll = mode === 'pro';
        return json(res, 200, currentLicenseStatus());
      }
      if (req.method === 'GET' && pathname === '/api/ui/status') {
        return json(res, 200, { sdUiAvailable: true, indexFromSd: false, wwwPath: '/www', mockMode: true });
      }
      if (req.method === 'GET' && pathname === '/api/sd/status') {
        return json(res, 200, { mounted: true, cardType: 'MOCK_FS', totalBytes: 0, usedBytes: 0, freeBytes: 0 });
      }
      if (req.method === 'GET' && pathname === '/api/files') return json(res, 200, await env.sd.list(url.searchParams.get('path') || '/gcode'));
      if (req.method === 'GET' && pathname === '/api/download') {
        const espPath = url.searchParams.get('path') || '';
        const body = await env.sd.read(espPath);
        const fileName = path.basename(espPath).replace(/["\r\n]/g, '_');
        return send(res, 200, body, CONTENT_TYPES[path.extname(espPath).toLowerCase()] || 'application/octet-stream', {
          'Content-Disposition': `attachment; filename="${fileName}"`,
        });
      }
      if (req.method === 'POST' && pathname === '/api/upload') {
        const body = await readBody(req);
        const parts = parseMultipart(body, req.headers['content-type'] || '');
        const dir = parts.find((part) => part.name === 'path')?.data.toString('utf8') || url.searchParams.get('path') || '/gcode';
        const file = parts.find((part) => part.name === 'file' && part.filename);
        if (!file || !file.data.length) throw new Error('no file provided or empty upload');
        const target = `${dir.replace(/\/$/, '')}/${safeUploadName(file.filename)}`;
        if (mutationTouchesLockedFile(target)) return json(res, 423, { ok: false, error: `file is locked by the active or interrupted job: ${target}` });
        await env.sd.write(target, file.data, { overwrite: url.searchParams.get('overwrite') === 'true' });
        return json(res, 200, { ok: true, path: target });
      }
      if (req.method === 'POST' && pathname === '/api/delete') {
        const target = (await readJson(req)).path;
        if (mutationTouchesLockedFile(target)) return json(res, 423, { ok: false, error: `file is locked by the active or interrupted job: ${target}` });
        await env.sd.delete(target);
        return json(res, 200, { ok: true });
      }
      if (req.method === 'POST' && pathname === '/api/mkdir') {
        await env.sd.mkdir((await readJson(req)).path);
        return json(res, 200, { ok: true });
      }
      if (req.method === 'POST' && pathname === '/api/rename') {
        const body = await readJson(req);
        if (mutationTouchesLockedFile(body.from) || mutationTouchesLockedFile(body.to)) {
          return json(res, 423, { ok: false, error: 'file is locked by the active or interrupted job' });
        }
        await env.sd.rename(body.from, body.to);
        return json(res, 200, { ok: true });
      }
      if (req.method === 'GET' && pathname === '/api/marlin/log') {
        const errors = env.marlin.log.filter((entry) => entry.level === 'error');
        return json(res, 200, { ok: true, entries: env.marlin.log.slice(-100), lastCritical: errors.at(-1)?.text || null });
      }
      // Mirror firmware F-2: recovery motion is authorized by firmware frame state
      // only; browser-supplied trust flags are ignored.
      if (req.method === 'POST' && pathname === '/api/recovery/move') {
        const body = await readJson(req);
        const command = String(body.command || '').trim();
        const upper = command.toUpperCase();
        if (env.runner.status.state !== 'RECOVERY_REQUIRED') {
          return json(res, 409, { ok: false, code: 'RECOVERY_STATE_REQUIRED', error: 'recovery motion is only available while the job is in RECOVERY_REQUIRED' });
        }
        if (env.jog.state !== 'IDLE') {
          return json(res, 409, { ok: false, code: 'JOG_ACTIVE', error: 'jog motion is active; release it before recovery motion' });
        }
        if (!env.frame.trusted || !env.frame.workZeroValid) {
          return json(res, 409, { ok: false, code: 'FRAME_UNTRUSTED', error: 'recovery motion requires a trusted homed frame and a valid work zero; Home All and restore the work zero first' });
        }
        const simpleAllowed = ['M5', 'M400', 'G21', 'G90', 'G54'].includes(upper);
        const g0Allowed = /^G0( [XYZF]-?\d+(?:\.\d+)?)+$/.test(upper) && / [XYZ]/.test(upper);
        if (!simpleAllowed && !g0Allowed) {
          return json(res, 400, { ok: false, code: 'COMMAND_FORBIDDEN', error: 'command is not part of the recovery motion command class' });
        }
        const result = env.marlin.execute(command, { priority: true });
        return json(res, result.ok ? 200 : 502, { ok: result.ok, response: result.response || '' });
      }
      if (req.method === 'POST' && pathname === '/api/cmd') {
        const command = String((await readJson(req)).cmd || '').trim();
        if (!command) throw new Error('missing cmd');
        const upper = command.toUpperCase();
        // Mirror firmware F-2: during recovery review the generic terminal only
        // passes read-only diagnostics; motion requires /api/recovery/move.
        if (env.runner.status.state === 'RECOVERY_REQUIRED' &&
            !['M114', 'M115', 'M503', 'M119', 'M105'].includes(upper)) {
          return json(res, 409, {
            ok: false,
            error: 'Marlin transport is locked to recovery review; motion commands require /api/recovery/move',
          });
        }
        if (env.runner.controllerState === 'unresponsive' || env.runner.controllerState === 'recovering' || env.runner.controllerState === 'waiting') {
          return json(res, 503, {
            ok: false,
            error: env.runner.controllerState === 'unresponsive'
              ? 'Marlin is not responding. Machine commands are blocked until controller communication is restored.'
              : (env.runner.controllerState === 'recovering'
                  ? 'Controller communication recovery is in progress. Machine commands are blocked.'
                  : 'Marlin is processing a synchronous command. Second command rejected.'),
            controllerState: env.runner.controllerState,
            failedCommand: env.runner.lastFailedCommand || command,
          });
        }
        if (env.runner.isActive() || (upper === 'M5' && env.runner.status.state === 'RECOVERY_REQUIRED')) {
          return json(res, 409, { ok: false, error: 'active or resumable job; manual command rejected' });
        }
        const backend = env.activeBackend();
        const result = backend.execute(command, { priority: upper === 'M5' });
        if (result.timeout || result.controllerState === 'unresponsive') {
          env.runner.controllerState = 'unresponsive';
          env.runner.lastFailedCommand = command;
          env.runner.lastError = result.error || 'Controller did not respond within timeout.';
          return json(res, 503, { ok: false, error: env.runner.lastError, controllerState: 'unresponsive', failedCommand: command });
        }
        if (result.ok === false) {
          return json(res, 400, { ok: false, error: result.error || result.response, response: result.response, controllerState: 'connected' });
        }
        if (env.controller.activeType === 'grbl') {
          if (command === '\x18' && (env.frame.trusted || env.frame.workZeroValid)) {
            env.frame.trusted = false;
            env.frame.workZeroValid = false;
            env.frame.absoluteFromHome = false;
            env.frame.controllerResetDetected = true;
            env.frame.invalidationReason = 'controller-reset';
            env.frame.frameMode = 'untrusted';
            env.frame.revision += 1;
            triggerStateSliceChange('machine', mockMachineSlice());
          }
          env.controller.commandAcknowledged = Boolean(backend.commandAcknowledged);
          env.controller.motionComplete = Boolean(backend.motionComplete);
          env.controller.motionState = String(backend.status || 'Idle').split(':')[0].toLowerCase();
          if (env.controller.motionState === 'run' || env.controller.motionState === 'jog') {
            env.controller.motionState = 'acknowledged_moving';
          }
        }
        if (result.ok && env.frame.trusted) syncMockFrame(env);
        return json(res, 200, result);
      }
      if (req.method === 'GET' && pathname === '/api/job/status') {
        return json(res, 200, {
          ...env.runner.snapshot(),
          recoveryCheckpoint: {
            requiresReview: env.recoveryCheckpoint.requiresReview,
            bootInterrupted: env.recoveryCheckpoint.bootInterrupted,
            gcodePath: env.recoveryCheckpoint.checkpoint?.gcodePath || '',
            jobPath: env.recoveryCheckpoint.checkpoint?.jobPath || '',
            resetReason: env.recoveryCheckpoint.resetReason,
          },
        });
      }
      if (req.method === 'GET' && pathname === '/api/recovery/checkpoint') return json(res, 200, env.recoveryCheckpoint);
      if (req.method === 'POST' && pathname === '/api/recovery/checkpoint/acknowledge') {
        const body = await readJson(req);
        if (body.confirmed !== true) return json(res, 400, { ok: false, error: 'confirmed true is required' });
        if (env.runner.isActive()) return json(res, 409, { ok: false, error: 'cannot clear recovery evidence while a job is active' });
        Object.assign(env.recoveryCheckpoint, {
          available: false, requiresReview: false, bootInterrupted: false,
          requiresHoming: false, resetReason: '', checkpoint: null,
        });
        return json(res, 200, { ok: true, message: 'Recovery checkpoint cleared. Machine position remains untrusted until Home All.' });
      }
      if (req.method === 'POST' && pathname === '/api/job/authorize-start') {
        return json(res, 200, await env.runner.authorizeStart(await readJson(req)));
      }
      if (req.method === 'POST' && pathname === '/api/job/start') {
        if (env.jog.state !== 'IDLE') return json(res, 409, { ok: false, error: 'jog motion is active; release it before starting' });
        return json(res, 200, await env.runner.start(await readJson(req)));
      }
      if (req.method === 'POST' && pathname === '/api/test-motion/start') {
        if (env.jog.state !== 'IDLE') return json(res, 409, { ok: false, error: 'jog motion is active; release it before starting' });
        return json(res, 200, await env.runner.startTestMotion(await readJson(req)));
      }
      if (req.method === 'POST' && pathname === '/api/recovery/production/start') {
        if (env.jog.state !== 'IDLE') return json(res, 409, { ok: false, error: 'jog motion is active; release it before starting' });
        try {
          return json(res, 200, await env.runner.startProductionResume(await readJson(req)));
        } catch (err) {
          const status = err.message.includes('M220') ? 503 : 409;
          return json(res, status, { ok: false, error: err.message });
        }
      }
      if (req.method === 'POST' && pathname === '/api/job/pause') {
        const result = executeSharedJobOperation('job.pause');
        return json(res, result.httpStatus, result.ok ? result.body : { ok: false, error: result.message });
      }
      if (req.method === 'POST' && pathname === '/api/job/resume') {
        const result = executeSharedJobOperation('job.resume');
        return json(res, result.httpStatus, result.ok ? result.body : { ok: false, error: result.message });
      }
      if (req.method === 'POST' && pathname === '/api/job/interrupt-for-manual-motion') {
        return json(res, 202, env.runner.interruptForManualMotion());
      }
      if (req.method === 'POST' && pathname === '/api/job/tool-change/complete') {
        return json(res, 200, env.runner.completeToolChange(await readJson(req)));
      }
      if (req.method === 'POST' && pathname === '/api/job/stop') {
        const result = executeSharedJobOperation('job.stop');
        return json(res, result.httpStatus, result.ok ? result.body : { ok: false, error: result.message });
      }
      if (req.method === 'POST' && pathname === '/api/job/feed-override') {
        const result = executeSharedJobOperation('job.setFeedOverride', await readJson(req));
        return json(res, result.httpStatus, result.ok ? result.body : { ok: false, error: result.message });
      }
      if (req.method === 'POST' && pathname === '/api/job/select') {
        const body = await readJson(req);
        const gcodePath = String(body.gcodePath || '').trim();
        const jobPath = String(body.jobPath || '').trim();
        if (gcodePath) {
          try {
            await env.sd.read(gcodePath);
          } catch (err) {
            return json(res, 404, { ok: false, error: 'gcode file not found' });
          }
        }
        const snap = env.runner.selectJob(gcodePath, jobPath);
        triggerStateSliceChange('job', snap);
        return json(res, 200, snap);
      }
      if (req.method === 'POST' && pathname === '/api/work-zero/goto') {
        if (env.runner.status.state === 'PAUSED_INTACT') {
          env.runner.interruptForManualMotion();
          return json(res, 409, { ok: false, error: 'direct Resume invalidated; wait for RECOVERY_REQUIRED before moving' });
        }
        if (env.runner.isActive()) return json(res, 409, { ok: false, error: 'go to work zero rejected while job is active' });
        if (!env.frame.workZeroValid) {
          return json(res, 409, {
            ok: false,
            error: 'go to work zero requires an active work zero; set it or restore one from history first',
          });
        }
        const body = await readJson(req);
        if (body.jobPath) {
          const job = JSON.parse(await env.sd.readText(body.jobPath));
          const projectSafeZ = migrateProjectSafeZ(job);
          if (!projectSafeZ.resolved || Math.abs(Number(body.safeZ) - projectSafeZ.effectiveSafeZ) > 0.001) {
            return json(res, 409, { ok: false, error: 'requested Safe Z does not match project metadata' });
          }
        }
        const axes = String(body.axes || '').toLowerCase();
        if (!['x', 'y', 'xy'].includes(axes)) throw new Error('axes must be x, y, or xy');
        const safeMove = body.safeMove !== false;
        const safeZ = Number(body.safeZ ?? 70);
        if (safeMove) {
          env.runner.assertSafeZ(safeZ);
        }
        const backend = env.activeBackend();
        for (const command of ['M5', 'G21', 'G90', env.wcs?.activeWcs || 'G54']) {
          const result = backend.execute(command, { priority: true });
          if (!result.ok) return json(res, 502, result);
        }
        const wzSegments = [];
        if (safeMove) {
          wzSegments.push({
            command: `G0 Z${safeZ.toFixed(3)} F400`,
            to: { z: safeZ },
            feedMmMin: 400,
          });
        }
        wzSegments.push({
          command: `G0${axes.includes('x') ? ' X0' : ''}${axes.includes('y') ? ' Y0' : ''} F3000`,
          to: {
            ...(axes.includes('x') ? { x: 0 } : {}),
            ...(axes.includes('y') ? { y: 0 } : {}),
            ...(safeMove ? { z: safeZ } : {}),
          },
          feedMmMin: 3000,
        });
        wzSegments.push({ command: 'G90', feedMmMin: 3000 });
        const moveResult = await runMockManualMove({ source: 'work-zero', segments: wzSegments, backend });
        if (!moveResult.ok) return json(res, 502, { ok: false, error: moveResult.error });
        syncMockFrame(env);
        return json(res, 200, {
          ok: true, axes, safeMove, safeZ, stopped: Boolean(moveResult.stopped),
          message: moveResult.stopped
            ? 'Work-zero move stopped.'
            : 'Work-zero move accepted. Z will remain at safe height after XY movement.',
        });
      }
      if (req.method === 'GET' && pathname === '/api/machine/frame') return json(res, 200, env.frame);
      if (req.method === 'POST' && pathname === '/api/machine/home') {
        if (env.runner.isActive()) return json(res, 409, { ok: false, error: 'homing requires idle Marlin transport' });
        const axes = String((await readJson(req)).axes || 'all').toLowerCase();
        if (!['x', 'y', 'z', 'xy', 'all'].includes(axes)) throw new Error('axes must be x, y, z, xy, or all');
        const backend = env.activeBackend();
        const isGrbl = env.controller.activeType === 'grbl';
        backend.allowHoming = true;
        const suffix = axes === 'all' ? '' : ` ${axes.toUpperCase().split('').join(' ')}`;
        const result = backend.execute(isGrbl ? '$H' : `G28${suffix}`);
        backend.allowHoming = false;
        if (!result.ok) return json(res, 502, result);
        if (axes === 'all') {
          if (isGrbl) {
            backend.execute('?');
          } else {
            backend.execute('G54');
            backend.execute('G92 X0 Y0 Z0');
          }
          env.frame.homedAxes = { x: true, y: true, z: true };
          env.frame.homingEpoch += 1;
          env.frame.homingSessionId = `mock-home-${env.frame.homingEpoch}-${Date.now()}`;
          env.frame.absoluteFromHome = true;
          env.frame.manualWorkFrameValid = false;
          env.frame.workZeroValid = true;
          env.frame.frameMode = 'homed';
          env.frame.homeReference = {
            counts: Object.fromEntries(['x', 'y', 'z'].map((axis) => [axis, Math.round(backend.machinePosition[axis] * backend.stepsPerMm[axis])])),
            stepsPerMm: { ...backend.stepsPerMm },
          };
          env.frame.trusted = true;
          env.frame.workZeroMachine = isGrbl ? { ...backend.wco } : { ...backend.machinePosition };
        } else {
          for (const axis of axes) env.frame.homedAxes[axis] = true;
          env.frame.trusted = false;
          env.frame.absoluteFromHome = false;
          env.frame.manualWorkFrameValid = false;
          env.frame.workZeroValid = false;
          env.frame.frameMode = 'untrusted';
          env.frame.homingSessionId = '';
          env.frame.homeReference = null;
          env.frame.workZeroMachine = null;
        }
        env.frame.machine = { ...backend.machinePosition };
        env.frame.work = { ...backend.position };
        syncMockFrame(env);
        return json(res, 200, env.frame);
      }
      if (req.method === 'POST' && pathname === '/api/machine/manual-frame') {
        if (env.runner.isActive()) return json(res, 409, { ok: false, error: 'confirming a manual work frame requires idle Marlin transport' });
        const mode = String((await readJson(req)).mode || '').toLowerCase();
        if (!['confirm', 'preserve', 'set-zero'].includes(mode)) throw new Error('mode must be confirm, preserve, or set-zero');
        const before = env.marlin.execute('M114').response;
        if (mode !== 'confirm') env.marlin.execute('G54');
        if (mode === 'set-zero') env.marlin.execute('G92 X0 Y0 Z0');
        const after = env.marlin.execute('M114').response;
        env.frame.machine = null;
        env.frame.work = { ...env.marlin.position };
        env.frame.workZeroMachine = null;
        env.frame.homedAxes = { x: false, y: false, z: false };
        env.frame.homingSessionId = '';
        env.frame.absoluteFromHome = false;
        env.frame.manualWorkFrameValid = true;
        env.frame.workZeroValid = mode !== 'confirm';
        env.frame.frameMode = 'manual-unhomed';
        env.frame.homeReference = null;
        env.frame.trusted = false;
        updateMockSafeZ(env);
        env.frame.revision += 1;
        return json(res, 200, { ok: true, mode, before, after, frame: env.frame });
      }
      if (req.method === 'POST' && pathname === '/api/work-zero/set') {
        if (env.jog.state !== 'IDLE') return json(res, 409, { ok: false, error: 'jog motion is active; release it before setting Work Zero' });
        if ((!env.frame.trusted && !env.frame.manualWorkFrameValid) || env.runner.isActive()) return json(res, 409, { ok: false, error: 'Home All or a confirmed manual work frame is required before setting work zero' });
        const body = await readJson(req);
        // Body and axes are optional (default xyz); invalid axes are rejected like
        // the firmware handler instead of being silently coerced.
        const axes = String(body.axes || '').toLowerCase() || 'xyz';
        if (!['x', 'y', 'xyz'].includes(axes)) {
          return json(res, 400, { ok: false, error: 'axes must be x, y, or xyz' });
        }
        const backend = env.activeBackend();
        const isGrbl = env.controller.activeType === 'grbl';
        const posCmd = isGrbl ? '?' : 'M114';
        const before = backend.execute(posCmd).response;
        const zeroCmd = isGrbl
          ? (axes === 'x' ? 'G10 L20 P1 X0' : axes === 'y' ? 'G10 L20 P1 Y0' : 'G10 L20 P1 X0 Y0 Z0')
          : (axes === 'x' ? 'G92 X0' : axes === 'y' ? 'G92 Y0' : 'G92 X0 Y0 Z0');
        backend.execute(zeroCmd);
        const after = backend.execute(posCmd).response;
        syncMockFrame(env);
        if (env.frame.absoluteFromHome) {
          env.frame.workZeroMachine ||= { ...backend.machinePosition };
          if (axes === 'x' || axes === 'xyz') env.frame.workZeroMachine.x = backend.machinePosition.x;
          if (axes === 'y' || axes === 'xyz') env.frame.workZeroMachine.y = backend.machinePosition.y;
          if (axes === 'xyz') env.frame.workZeroMachine.z = backend.machinePosition.z;
        }
        env.frame.workZeroValid = true;
        updateMockSafeZ(env);
        env.frame.revision += 1;
        env.frame.zeroRevision = env.frame.revision;
        return json(res, 200, { ok: true, axes, before, after, frame: env.frame });
      }
      if (req.method === 'POST' && pathname === '/api/work-zero/set-z') {
        const toolChangeWindow = env.runner.status.state === 'PAUSED' && env.runner.status.toolChangePending && env.runner.status.toolChangeReady;
        if ((!env.frame.trusted && !env.frame.manualWorkFrameValid) || !env.frame.workZeroValid ||
            (env.runner.isActive() && !toolChangeWindow)) {
          return json(res, 409, { ok: false, error: 'Home All and an active work frame are required before setting Z zero' });
        }
        const backend = env.activeBackend();
        const isGrbl = env.controller.activeType === 'grbl';
        const posCmd = isGrbl ? '?' : 'M114';
        const before = backend.execute(posCmd).response;
        backend.execute(isGrbl ? 'G10 L20 P1 Z0' : 'G92 Z0');
        const after = backend.execute(posCmd).response;
        syncMockFrame(env);
        if (env.frame.workZeroMachine) env.frame.workZeroMachine.z = backend.machinePosition.z;
        updateMockSafeZ(env);
        env.frame.zeroRevision = env.frame.revision;
        env.runner.markToolChangeZZero('manual');
        return json(res, 200, { ok: true, before, after, frame: env.frame });
      }
      if (req.method === 'POST' && pathname === '/api/work-zero/touch-plate') {
        const toolChangeWindow = env.runner.status.state === 'PAUSED' && env.runner.status.toolChangePending && env.runner.status.toolChangeReady;
        let body = {};
        try { body = await readJson(req); } catch {}
        const forceEnable = Boolean(body?.forceEnable);
        if (!env.toolChangeSettings.touchPlateEnabled && !forceEnable) {
          throw new Error('touch plate is not enabled in Tool Change settings');
        }
        if ((!env.frame.trusted && !env.frame.manualWorkFrameValid) || !env.frame.workZeroValid ||
            (env.runner.isActive() && !toolChangeWindow)) {
          throw new Error('an active work frame and idle transport or a ready M6 stop are required before probing Z zero');
        }
        const settings = env.toolChangeSettings;
        const paramCheck = validateTouchPlateParams({
          thicknessMm: body?.thicknessMm ?? settings.touchPlateThickness,
          probeFeedMmMin: body?.probeFeedMmMin ?? settings.touchPlateProbeFeed,
          probeDistanceMm: body?.probeDistanceMm ?? settings.touchPlateProbeDistance,
          retractDistanceMm: body?.retractDistanceMm ?? settings.touchPlateRetractDistance,
          mode: body?.mode ?? 'auto',
        });
        if (!paramCheck.ok) {
          return json(res, 400, { ok: false, error: paramCheck.error });
        }
        const tp = paramCheck.params;
        const effectiveMode = tp.mode === 'auto' ? (env.probe.config.mode || 'native') : tp.mode;
        const tpPin = env.gpio.pins.find((p) => p.function === 'touch_plate')?.pin
          ?? (env.probe.config.customInputPin > 0 ? env.probe.config.customInputPin : -1);
        if (effectiveMode === 'external' || effectiveMode === 'hybrid') {
          if (tpPin < 0) {
            return json(res, 400, { ok: false, error: 'External/Hybrid touch-plate probing requires a configured Touch Plate GPIO input' });
          }
          const gpioActive = Boolean(env.probe.sim.alreadyTriggered || env.gpio.states[tpPin]?.logicalState);
          if (gpioActive) {
            return json(res, 409, { ok: false, error: 'Touch plate sensor is already triggered before probing starts' });
          }
          if (env.probe.sim.stuck) {
            return json(res, 409, { ok: false, error: 'Probe remained triggered after retracting' });
          }
        }
        const backend = env.activeBackend();
        const isGrbl = env.controller.activeType === 'grbl';
        const waitCmd = isGrbl ? 'G4 P0' : 'M400';
        const posCmd = isGrbl ? '?' : 'M114';
        const activeWcs = normalizeWcsSlot(env.wcs?.activeWcs || 'G54');
        const before = backend.execute(posCmd).response;
        const startWorkZ = Number(backend.position?.z ?? 0);
        let probeCommand = `G38.2 Z-${tp.probeDistanceMm.toFixed(3)} F${tp.probeFeedMmMin.toFixed(1)}`;
        let stagesCompleted = 1;
        let contact = '';

        if (effectiveMode === 'external') {
          const contactTargetZ = Number(env.probe.sim.contactZ ?? -5.0);
          const neededTravel = startWorkZ - contactTargetZ;
          if (neededTravel < 0 || neededTravel > tp.probeDistanceMm) {
            return json(res, 409, { ok: false, error: 'Touch plate was not reached within the configured probe distance' });
          }
          probeCommand = 'EXTERNAL_GPIO_STEP_PROBE';
          for (const cmd of ['M5', waitCmd, 'G21', 'G90', activeWcs]) {
            const r = backend.execute(cmd, { priority: true });
            if (!r.ok) throw new Error(r.error);
          }
          for (const st of env.probe.config.stages) {
            backend.execute('G91', { priority: true });
            backend.execute(`G1 Z-${Number(st.stepMm).toFixed(3)} F${Number(st.feedMmMin).toFixed(0)}`, { priority: true });
            if (st.retractMm > 0) {
              backend.execute(`G1 Z${Number(st.retractMm).toFixed(3)} F${Number(env.probe.config.retractFeedMmMin).toFixed(0)}`, { priority: true });
            }
            backend.execute('G90', { priority: true });
          }
          backend.position.z = contactTargetZ;
          stagesCompleted = env.probe.config.stages.length;
          contact = backend.execute(posCmd).response;
        } else {
          const commands = ['M5', waitCmd, 'G21', 'G90', activeWcs, 'G91', probeCommand, 'G90', waitCmd, posCmd];
          let result;
          for (const command of commands) {
            result = backend.execute(command, { priority: true });
            if (!result.ok) throw new Error(result.error);
          }
          contact = result.response;
        }

        const contactMachineZ = backend.machinePosition.z;
        const zeroCmd = `${isGrbl ? `G10 L20 P${wcsSlotToPNumber(activeWcs)} Z` : 'G92 Z'}${tp.thicknessMm.toFixed(3)}`;
        const retractTargetZ = Number((tp.thicknessMm + tp.retractDistanceMm).toFixed(3));
        let afterRes;
        for (const command of [
          zeroCmd,
          `G0 Z${retractTargetZ.toFixed(3)} F${tp.probeFeedMmMin.toFixed(1)}`,
          waitCmd, posCmd,
        ]) {
          afterRes = backend.execute(command, { priority: true });
          if (!afterRes.ok) throw new Error(afterRes.error);
        }
        syncMockFrame(env);
        const workZeroMachineZ = Number((contactMachineZ - tp.thicknessMm).toFixed(4));
        if (env.frame.workZeroMachine) env.frame.workZeroMachine.z = workZeroMachineZ;
        updateMockSafeZ(env);
        env.frame.zeroRevision = env.frame.revision;
        env.runner.markToolChangeZZero('touchplate');
        env.probe.lastResult = {
          ok: true,
          mode: effectiveMode,
          axis: 'Z',
          startWorkZ,
          triggerWorkZ: tp.thicknessMm,
          triggerMachineZ: contactMachineZ,
          travelUsedMm: Number(Math.abs(startWorkZ - (contactMachineZ - (env.frame.workZeroMachine?.z || 0) + workZeroMachineZ)).toFixed(4)),
          stagesCompleted,
          errorCode: 'NONE',
          errorMessage: '',
        };
        return json(res, 200, {
          ok: true,
          method: 'touchplate',
          probeMode: effectiveMode,
          plateThicknessMm: tp.thicknessMm,
          contactMachineZ,
          workZeroMachineZ,
          retractTargetZ,
          stagesCompleted,
          probeCommand,
          before,
          contact,
          after: afterRes.response,
          frame: env.frame,
        });
      }
      if (req.method === 'GET' && pathname === '/api/machine/info') {
        const backend = env.activeBackend();
        const m = backend.machine;
        const isGrbl = env.controller.activeType === 'grbl';
        return json(res, 200, {
          available: true, refreshing: false,
          firmwareName: isGrbl ? 'MockGrbl 1.1h' : 'MockMarlin 2.1.1',
          machineType: isGrbl ? 'DEV-MOCK-GRBL' : 'DEV-MOCK',
          sourceCodeUrl: 'local',
          full: { xMin: m.xMin, xMax: m.xMax, yMin: m.yMin, yMax: m.yMax, zMin: m.zMin, zMax: m.zMax },
          work: { xMin: m.xMin, xMax: m.xMax, yMin: m.yMin, yMax: m.yMax, zMin: m.zMin, zMax: m.zMax },
          capabilities: {
            emergencyParser: true, realtimeHold: isGrbl ? true : env.runner.realtimeHold, arcs: true,
            autoreportPosition: isGrbl, eeprom: true, sdCard: !isGrbl, motionModes: true,
            ...controllerCapabilitiesFor(env.controller.activeType),
          },
          refreshedAtMs: Date.now() - env.startedAt, lastError: '',
        });
      }
      if (req.method === 'GET' && pathname === '/api/tool-change/settings') {
        return json(res, 200, { ok: true, settings: env.toolChangeSettings });
      }
      if (req.method === 'PUT' && pathname === '/api/tool-change/settings') {
        if (env.runner.isActive()) throw new Error('Tool-change settings can be changed only when the machine is idle.');
        const body = await readJson(req);
        const settings = normalizeToolChangeSettings(body);
        const machine = env.marlin.machine;
        if (settings.zZeroMethod === 'touchplate' && !settings.touchPlateEnabled) {
          throw new Error('touchplate Z zero requires an enabled touch plate');
        }
        if (settings.parkMachineX < machine.xMin || settings.parkMachineX > machine.xMax ||
            settings.parkMachineY < machine.yMin || settings.parkMachineY > machine.yMax ||
            settings.parkMachineZ < machine.zMin || settings.parkMachineZ > machine.zMax) {
          throw new Error('tool-change position is outside configured machine limits');
        }
        Object.assign(env.toolChangeSettings, settings);
        return json(res, 200, { ok: true, settings });
      }
      if (req.method === 'GET' && pathname === '/api/laser') {
        return json(res, 200, { ok: true, focusActive: false, testFireActive: false, testFireRemainingMs: 0, lastCommand: '' });
      }
      if (req.method === 'POST' && pathname === '/api/laser/focus') {
        const body = await readJson(req);
        const active = body.active === true;
        return json(res, 200, {
          ok: true,
          focusActive: active,
          testFireActive: false,
          testFireRemainingMs: 0,
          lastCommand: active ? `${body.command === 'M106' ? 'M106' : 'M3'} S${Number(body.powerS) || 0}` : 'M5',
        });
      }
      if (req.method === 'POST' && pathname === '/api/laser/test-fire') {
        const body = await readJson(req);
        return json(res, 200, {
          ok: true,
          focusActive: false,
          testFireActive: true,
          testFireRemainingMs: Math.min(2000, Math.max(50, Number(body.durationMs) || 250)),
          lastCommand: `${body.command === 'M106' ? 'M106' : 'M3'} S${Number(body.powerS) || 0}`,
        });
      }
      if (req.method === 'POST' && pathname === '/api/laser/off') {
        return json(res, 200, { ok: true, focusActive: false, testFireActive: false, testFireRemainingMs: 0, lastCommand: 'M5' });
      }
      if (req.method === 'POST' && pathname === '/api/machine/refresh') {
        const isGrbl = env.controller.activeType === 'grbl';
        env.activeBackend().execute(isGrbl ? '$I' : 'M115');
        return json(res, 202, { ok: true, message: isGrbl ? '$I discovery queued' : 'M115 discovery queued' });
      }
      if (req.method === 'POST' && pathname === '/api/machine/apply') {
        if (env.runner.isActive()) return json(res, 409, { ok: false, error: 'machine configuration requires idle Marlin transport' });
        const body = await readJson(req);
        const group = String(body.group || '').toUpperCase();
        const fields = group === 'M204' ? ['p', 'r', 't'] : ['x', 'y', 'z'];
        if (!['M92', 'M203', 'M201', 'M204'].includes(group) || fields.some((field) => !Number.isFinite(Number(body[field])))) {
          throw new Error('editable group or values are invalid');
        }
        const command = `${group} ${fields.map((field) => `${field.toUpperCase()}${Number(body[field])}`).join(' ')}`;
        const result = env.marlin.execute(command);
        return json(res, result.ok ? 200 : 400, { ...result, command });
      }
      if (req.method === 'POST' && pathname === '/api/machine/save') {
        if (env.runner.isActive()) return json(res, 409, { ok: false, error: 'M500 requires idle Marlin transport' });
        const result = env.marlin.execute('M500');
        return json(res, result.ok ? 200 : 400, { ...result, command: 'M500', message: 'Changes saved to Marlin EEPROM' });
      }
      if (req.method === 'POST' && pathname === '/api/work-zero/restore') {
        if (env.runner.isActive()) return json(res, 409, { ok: false, error: 'work-zero restore rejected while motion is active' });
        const body = await readJson(req);
        const machineX = Number(body.machineX);
        const machineY = Number(body.machineY);
        const machineZ = Number(body.machineZ);
        const safeMachineZ = Number(body.safeMachineZ ?? 70);
        const travelFeed = Number(body.travelFeedMmMin ?? 3000);
        const axes = String(body.axes || 'xy').toLowerCase();
        const moveToZ = body.moveToZ === true;
        const backend = env.activeBackend();
        const isGrbl = env.controller.activeType === 'grbl';
        const machine = backend.machine;
        if (!Number.isFinite(machineX) || !Number.isFinite(machineY) || machineX < machine.xMin || machineX > machine.xMax || machineY < machine.yMin || machineY > machine.yMax) {
          throw new Error('saved work-zero XY is outside configured machine limits');
        }
        if (!Number.isFinite(safeMachineZ) || safeMachineZ < machine.zMin || safeMachineZ > machine.zMax) throw new Error('Safe machine Z is outside configured limits');
        if (!['x', 'y', 'z', 'xy', 'xyz'].includes(axes)) throw new Error('axes must be x, y, z, xy, or xyz');
        if (moveToZ && (!Number.isFinite(machineZ) || machineZ < machine.zMin || machineZ > machine.zMax)) throw new Error('saved zero Z is outside configured machine limits');
        if (moveToZ && machineZ > safeMachineZ) throw new Error('saved zero Z cannot be above Safe machine Z');
        let last;
        if (isGrbl) {
          const pNum = wcsSlotToPNumber(env.wcs.activeWcs);
          const words = [
            ['x', 'xy', 'xyz'].includes(axes) ? `X${machineX.toFixed(3)}` : '',
            ['y', 'xy', 'xyz'].includes(axes) ? `Y${machineY.toFixed(3)}` : '',
            ['z', 'xyz'].includes(axes) ? `Z${(Number.isFinite(machineZ) ? machineZ : 0).toFixed(3)}` : '',
          ].filter(Boolean).join(' ');
          for (const command of ['M5', 'G21', 'G90', 'G4 P0', env.wcs.activeWcs, `G10 L2 P${pNum} ${words}`, '?']) {
            last = backend.execute(command, { priority: true });
            if (!last.ok) return json(res, 502, last);
          }
        } else {
          const commands = [
            'M5', 'G21', 'G90', 'M400', `G53 G0 Z${safeMachineZ.toFixed(3)} F400`, 'M400',
            `G53 G0 X${machineX.toFixed(3)} Y${machineY.toFixed(3)} F${travelFeed.toFixed(0)}`,
            'M400',
          ];
          if (moveToZ) commands.push(`G53 G0 Z${machineZ.toFixed(3)} F400`, 'M400');
          const zeroWords = [
            ['x', 'xy', 'xyz'].includes(axes) ? 'X0' : '',
            ['y', 'xy', 'xyz'].includes(axes) ? 'Y0' : '',
            ['z', 'xyz'].includes(axes) ? 'Z0' : '',
          ].filter(Boolean).join(' ');
          commands.push('G54', `G92 ${zeroWords}`, 'M114');
          for (const command of commands) {
            last = backend.execute(command, { priority: true, allowMachineCoordinates: true });
            if (!last.ok) return json(res, 502, last);
          }
        }
        if (['x', 'xy', 'xyz'].includes(axes)) env.frame.workZeroMachine = { ...(env.frame.workZeroMachine || { x: 0, y: 0, z: 0 }), x: machineX };
        if (['y', 'xy', 'xyz'].includes(axes)) env.frame.workZeroMachine = { ...(env.frame.workZeroMachine || { x: 0, y: 0, z: 0 }), y: machineY };
        if (['z', 'xyz'].includes(axes) && Number.isFinite(machineZ)) env.frame.workZeroMachine = { ...(env.frame.workZeroMachine || { x: 0, y: 0, z: 0 }), z: machineZ };
        env.frame.workZeroValid = true;
        syncMockFrame(env);
        return json(res, 200, {
          ok: true, machineX, machineY, machineZ: moveToZ ? machineZ : null, axes, moveToZ, safeMachineZ,
          response: last.response, frame: env.frame, message: 'Saved zero restored and activated.',
        });
      }
      if (req.method === 'GET' && pathname === '/api/wcs') {
        const isGrbl = env.controller.activeType === 'grbl';
        if (isGrbl && url.searchParams.get('refresh') === '1') {
          env.grbl.execute('$#');
        }
        const offsets = {};
        for (const slot of WCS_SLOTS) {
          const entry = isGrbl ? env.grbl.wcsOffsets[slot] : (slot === 'G54' ? (env.frame.workZeroMachine || { x: 0, y: 0, z: 0 }) : { x: 0, y: 0, z: 0 });
          offsets[slot] = { valid: isGrbl || slot === 'G54', x: entry.x, y: entry.y, z: entry.z };
        }
        const g92 = isGrbl ? env.grbl.g92Offset : env.marlin.g92Offset;
        offsets.G92 = { valid: true, x: g92.x, y: g92.y, z: g92.z };
        return json(res, 200, {
          ok: true,
          activeWcs: env.wcs.activeWcs,
          supportsWcs: isGrbl,
          method: env.wcs.lastMethod,
          supportedWcs: [...WCS_SLOTS],
          offsets,
        });
      }
      if (req.method === 'POST' && pathname === '/api/wcs/select') {
        if (env.runner.isActive() || env.jog.state !== 'IDLE') {
          return json(res, 409, { ok: false, error: 'WCS selection requires idle controller transport' });
        }
        const body = await readJson(req);
        const rawWcs = String(body.wcs || '').trim().toUpperCase();
        if (!WCS_SLOTS.includes(rawWcs)) {
          return json(res, 400, { ok: false, error: 'wcs must be G54, G55, G56, G57, G58, or G59' });
        }
        const isGrbl = env.controller.activeType === 'grbl';
        if (!isGrbl && rawWcs !== 'G54') {
          return json(res, 400, { ok: false, error: 'active controller only supports G54' });
        }
        const backend = env.activeBackend();
        backend.execute(rawWcs);
        backend.execute(isGrbl ? '?' : 'M114');
        env.wcs.activeWcs = rawWcs;
        if (isGrbl) {
          env.frame.workZeroMachine = { ...env.grbl.wco };
        }
        syncMockFrame(env);
        triggerStateSliceChange('machine', mockMachineSlice());
        return json(res, 200, { ok: true, activeWcs: env.wcs.activeWcs, frame: env.frame });
      }
      if (req.method === 'POST' && pathname === '/api/work-zero/set-coordinate') {
        if (env.runner.isActive() || env.jog.state !== 'IDLE') {
          return json(res, 409, { ok: false, error: 'setting work coordinate requires idle controller transport' });
        }
        if (!env.frame.trusted && !env.frame.manualWorkFrameValid) {
          return json(res, 409, { ok: false, error: 'Home All or a confirmed manual work frame is required before setting coordinates' });
        }
        const body = await readJson(req);
        const hasX = Number.isFinite(Number(body.x)) && body.x !== '' && body.x !== null;
        const hasY = Number.isFinite(Number(body.y)) && body.y !== '' && body.y !== null;
        const hasZ = Number.isFinite(Number(body.z)) && body.z !== '' && body.z !== null;
        if (!hasX && !hasY && !hasZ) {
          return json(res, 400, { ok: false, error: 'at least one coordinate (x, y, or z) is required' });
        }
        const slot = normalizeWcsSlot(body.wcs || env.wcs.activeWcs);
        const method = normalizeWorkOffsetMethod(body.method || 'auto');
        const isGrbl = env.controller.activeType === 'grbl';
        const args = [
          hasX ? `X${Number(body.x).toFixed(3)}` : '',
          hasY ? `Y${Number(body.y).toFixed(3)}` : '',
          hasZ ? `Z${Number(body.z).toFixed(3)}` : '',
        ].filter(Boolean).join(' ');
        const cmd = isGrbl
          ? (method === 'g92' ? `G92 ${args}` : `G10 L${method === 'g10_l2' ? 2 : 20} P${wcsSlotToPNumber(slot)} ${args}`)
          : `G92 ${args}`;
        const backend = env.activeBackend();
        backend.execute(isGrbl ? 'G4 P0' : 'M400');
        const resCmd = backend.execute(cmd);
        if (!resCmd.ok) return json(res, 502, resCmd);
        backend.execute(isGrbl ? '?' : 'M114');
        env.wcs.activeWcs = slot;
        env.wcs.lastMethod = isGrbl ? (method === 'auto' ? 'g10_l20' : method) : 'g92';
        env.frame.workZeroValid = true;
        if (env.frame.absoluteFromHome) {
          if (isGrbl) {
            env.frame.workZeroMachine = { ...env.grbl.wco };
          } else {
            env.frame.workZeroMachine ||= { ...backend.machinePosition };
            if (hasX) env.frame.workZeroMachine.x = backend.machinePosition.x - Number(body.x);
            if (hasY) env.frame.workZeroMachine.y = backend.machinePosition.y - Number(body.y);
            if (hasZ) env.frame.workZeroMachine.z = backend.machinePosition.z - Number(body.z);
          }
        }
        syncMockFrame(env);
        triggerStateSliceChange('machine', mockMachineSlice());
        return json(res, 200, { ok: true, command: cmd, activeWcs: env.wcs.activeWcs, method: env.wcs.lastMethod, frame: env.frame });
      }
      if (req.method === 'GET' && pathname === '/api/work-areas') {
        let store = { version: 1, areas: [] };
        try { store = JSON.parse(await env.sd.readText('/esp32-cnc/work-areas.json')); } catch {}
        const areas = (Array.isArray(store.areas) ? store.areas : []).map((area) => ({
          ...area,
          trust: evaluateWorkAreaTrust(area, env.frame, env.controller),
        }));
        return json(res, 200, { ok: true, version: 1, areas });
      }
      if (req.method === 'POST' && pathname === '/api/work-areas') {
        const body = await readJson(req);
        const name = String(body.name || '').trim();
        if (!name || name.length > 48) return json(res, 400, { ok: false, error: 'name must be 1..48 characters' });
        const hasExplicit = Number.isFinite(Number(body.machineX)) && Number.isFinite(Number(body.machineY));
        if (!hasExplicit && (!env.frame.workZeroValid || !env.frame.absoluteFromHome)) {
          return json(res, 409, { ok: false, error: 'Home All and an active work zero are required to save current area' });
        }
        let store = { version: 1, areas: [] };
        try { store = JSON.parse(await env.sd.readText('/esp32-cnc/work-areas.json')); } catch {}
        store.areas ||= [];
        const id = String(body.id || '').trim() || `wa-${Date.now().toString(36)}-${Math.random().toString(36).slice(2, 6)}`;
        const entry = {
          id,
          name,
          wcs: normalizeWcsSlot(body.wcs || env.wcs.activeWcs),
          method: normalizeWorkOffsetMethod(body.method || env.wcs.lastMethod),
          machineX: hasExplicit ? Number(body.machineX) : Number(env.frame.workZeroMachine.x),
          machineY: hasExplicit ? Number(body.machineY) : Number(env.frame.workZeroMachine.y),
          machineZ: Number.isFinite(Number(body.machineZ)) ? Number(body.machineZ) : Number(env.frame.workZeroMachine?.z ?? 0),
          notes: String(body.notes || ''),
          homingEpoch: env.frame.homingEpoch,
          homingSessionId: env.frame.homingSessionId,
          bootSessionId: env.frame.bootSessionId,
          updatedAtMs: Date.now() - env.startedAt,
        };
        const idx = store.areas.findIndex((a) => a.id === id);
        if (idx >= 0) store.areas[idx] = entry;
        else store.areas.push(entry);
        await env.sd.mkdir('/esp32-cnc').catch(() => {});
        await env.sd.writeText('/esp32-cnc/work-areas.json', JSON.stringify(store, null, 2), { overwrite: true });
        return json(res, 200, { ok: true, area: { ...entry, trust: evaluateWorkAreaTrust(entry, env.frame, env.controller) } });
      }
      if (req.method === 'DELETE' && pathname === '/api/work-areas') {
        const body = req.headers['content-length'] ? await readJson(req).catch(() => ({})) : {};
        const id = String(url.searchParams.get('id') || body.id || '').trim();
        if (!id) return json(res, 400, { ok: false, error: 'work area id is required' });
        let store = { version: 1, areas: [] };
        try { store = JSON.parse(await env.sd.readText('/esp32-cnc/work-areas.json')); } catch {}
        const next = (store.areas || []).filter((a) => a.id !== id);
        if (next.length === (store.areas || []).length) return json(res, 404, { ok: false, error: 'work area not found' });
        await env.sd.writeText('/esp32-cnc/work-areas.json', JSON.stringify({ version: 1, areas: next }, null, 2), { overwrite: true });
        return json(res, 200, { ok: true });
      }
      if (req.method === 'POST' && pathname === '/api/work-areas/activate') {
        if (env.runner.isActive() || env.jog.state !== 'IDLE') {
          return json(res, 409, { ok: false, error: 'activating a work area requires idle controller transport' });
        }
        if (!env.frame.trusted || !env.frame.absoluteFromHome) {
          return json(res, 409, { ok: false, error: 'Home All is required before activating a saved work area' });
        }
        const body = await readJson(req);
        const id = String(body.id || '').trim();
        let store = { version: 1, areas: [] };
        try { store = JSON.parse(await env.sd.readText('/esp32-cnc/work-areas.json')); } catch {}
        const found = (store.areas || []).find((a) => a.id === id);
        if (!found) return json(res, 404, { ok: false, error: 'work area not found' });
        const slot = normalizeWcsSlot(found.wcs);
        const backend = env.activeBackend();
        const isGrbl = env.controller.activeType === 'grbl';
        if (isGrbl) {
          backend.execute('G4 P0');
          backend.execute(slot);
          backend.execute(`G10 L2 P${wcsSlotToPNumber(slot)} X${Number(found.machineX).toFixed(3)} Y${Number(found.machineY).toFixed(3)} Z${Number(found.machineZ).toFixed(3)}`);
          backend.execute('?');
        } else {
          for (const cmd of [
            'M5', 'M400', `G53 G0 Z${backend.machine.zMax.toFixed(3)} F400`, 'M400',
            `G53 G0 X${Number(found.machineX).toFixed(3)} Y${Number(found.machineY).toFixed(3)} F3000`,
            'M400', 'G54', 'G92 X0 Y0', 'M114',
          ]) {
            backend.execute(cmd, { priority: true, allowMachineCoordinates: cmd.startsWith('G53') });
          }
        }
        env.wcs.activeWcs = slot;
        env.frame.workZeroMachine = { x: Number(found.machineX), y: Number(found.machineY), z: Number(found.machineZ) };
        env.frame.workZeroValid = true;
        syncMockFrame(env);
        triggerStateSliceChange('machine', mockMachineSlice());
        return json(res, 200, { ok: true, activeWcs: env.wcs.activeWcs, frame: env.frame });
      }
      if (req.method === 'GET' && pathname === '/api/gpio') {
        const boardPins = getBoardPins(env.gpio.boardProfile);
        const pins = env.gpio.pins.map((cfg) => ({
          ...cfg,
          state: env.gpio.states[cfg.pin] || {
            rawLevel: false,
            debouncedLevel: false,
            logicalState: Boolean(cfg.safeDefault),
            rawAnalog: 0,
            filteredAnalog: 0,
            outputLogical: Boolean(cfg.safeDefault),
            pwmDuty: Number(cfg.pwmSafeDuty || 0),
          },
        }));
        return json(res, 200, {
          ok: true,
          boardProfile: env.gpio.boardProfile,
          boardPins,
          pins,
        });
      }
      if (req.method === 'POST' && pathname === '/api/gpio/config') {
        const body = await readJson(req);
        const boardProfile = String(body.boardProfile || env.gpio.boardProfile || 'esp32cam');
        if (!BOARD_PROFILES[boardProfile]) {
          return json(res, 400, { ok: false, error: 'Unsupported boardProfile' });
        }
        const rawPins = Array.isArray(body.pins) ? body.pins : [];
        const validation = validatePinList(boardProfile, rawPins);
        if (!validation.ok) {
          return json(res, 400, { ok: false, error: validation.error });
        }
        env.gpio.boardProfile = boardProfile;
        env.gpio.pins = rawPins
          .filter((p) => (p.mode || 'disabled') !== 'disabled')
          .map((p) => ({
            pin: Number(p.pin),
            function: p.function || 'none',
            mode: p.mode,
            pull: p.pull || 'none',
            activeLow: Boolean(p.activeLow),
            safeDefault: Boolean(p.safeDefault),
            debounceMs: Number(p.debounceMs ?? 20),
            analogAlpha: Number(p.analogAlpha ?? 32),
            pwmFreqHz: Number(p.pwmFreqHz ?? 5000),
            pwmResolutionBits: Number(p.pwmResolutionBits ?? 8),
            pwmSafeDuty: Number(p.pwmSafeDuty ?? 0),
            ...(p.customName ? { customName: String(p.customName) } : {}),
          }));
        env.gpio.states = {};
        for (const cfg of env.gpio.pins) {
          env.gpio.states[cfg.pin] = {
            rawLevel: false,
            debouncedLevel: false,
            logicalState: Boolean(cfg.safeDefault),
            rawAnalog: 0,
            filteredAnalog: 0,
            outputLogical: Boolean(cfg.safeDefault),
            pwmDuty: Number(cfg.pwmSafeDuty || 0),
          };
        }
        await env.sd.mkdir('/esp32-cnc').catch(() => {});
        await env.sd.writeText(
          '/esp32-cnc/gpio.json',
          JSON.stringify({ boardProfile: env.gpio.boardProfile, pins: env.gpio.pins }, null, 2),
          { overwrite: true },
        );
        return json(res, 200, {
          ok: true,
          boardProfile: env.gpio.boardProfile,
          boardPins: getBoardPins(env.gpio.boardProfile),
          pins: env.gpio.pins.map((cfg) => ({ ...cfg, state: env.gpio.states[cfg.pin] })),
        });
      }
      if (req.method === 'POST' && pathname === '/api/gpio/test') {
        const body = await readJson(req);
        const pinNum = Number(body.pin);
        const cfg = env.gpio.pins.find((p) => p.pin === pinNum);
        if (!cfg) {
          return json(res, 404, { ok: false, error: 'GPIO pin is not configured' });
        }
        const st = env.gpio.states[pinNum];
        if (body.action === 'simulate-input') {
          if (cfg.mode === 'digital_input') {
            const rawLevel = Boolean(body.rawLevel);
            st.rawLevel = rawLevel;
            st.debouncedLevel = rawLevel;
            st.logicalState = cfg.activeLow ? !rawLevel : rawLevel;
          } else if (cfg.mode === 'analog_input') {
            const rawAnalog = Number(body.rawAnalog ?? 0);
            st.rawAnalog = rawAnalog;
            st.filteredAnalog = rawAnalog;
            st.logicalState = rawAnalog > 2048;
          } else {
            return json(res, 400, { ok: false, error: 'Pin is not configured as input' });
          }
        } else {
          if (cfg.mode !== 'digital_output' && cfg.mode !== 'pwm_output') {
            return json(res, 400, { ok: false, error: 'Pin is not configured as output' });
          }
          const active = Boolean(body.active);
          st.outputLogical = active;
          st.logicalState = active;
          if (cfg.mode === 'pwm_output') {
            const maxDuty = (1 << (cfg.pwmResolutionBits || 8)) - 1;
            const duty = Number(body.pwmDuty ?? 0);
            st.pwmDuty = active ? Math.max(0, Math.min(maxDuty, duty)) : 0;
          }
        }
        return json(res, 200, {
          ok: true,
          boardProfile: env.gpio.boardProfile,
          boardPins: getBoardPins(env.gpio.boardProfile),
          pins: env.gpio.pins.map((p) => ({ ...p, state: env.gpio.states[p.pin] })),
        });
      }
      if (req.method === 'POST' && pathname === '/api/gpio/safe') {
        for (const cfg of env.gpio.pins) {
          if (cfg.mode === 'digital_output' || cfg.mode === 'pwm_output') {
            const st = env.gpio.states[cfg.pin];
            st.outputLogical = Boolean(cfg.safeDefault);
            st.logicalState = Boolean(cfg.safeDefault);
            st.pwmDuty = Number(cfg.pwmSafeDuty || 0);
          }
        }
        return json(res, 200, {
          ok: true,
          boardProfile: env.gpio.boardProfile,
          boardPins: getBoardPins(env.gpio.boardProfile),
          pins: env.gpio.pins.map((p) => ({ ...p, state: env.gpio.states[p.pin] })),
        });
      }
      function resolveMockProbePin() {
        const src = env.probe.config.signalSource;
        if (src === 'touch_plate') return env.gpio.pins.find((p) => p.function === 'touch_plate')?.pin ?? -1;
        if (src === 'tool_setter') return env.gpio.pins.find((p) => p.function === 'tool_setter')?.pin ?? -1;
        if (src === 'custom_gpio') return env.probe.config.customInputPin > 0 ? env.probe.config.customInputPin : -1;
        return -1;
      }
      function readMockProbeActive() {
        if (env.probe.sim.alreadyTriggered) return true;
        const pin = resolveMockProbePin();
        if (pin >= 0 && env.gpio.states[pin]) return Boolean(env.gpio.states[pin].logicalState);
        return false;
      }
      function runMockProbeSingle(noiseOffset = 0) {
        const cfg = env.probe.config;
        const backend = env.activeBackend();
        const startWorkZ = Number(backend.position?.z ?? 0);
        if (readMockProbeActive()) {
          env.probe.state = 'failed';
          env.probe.lastResult = {
            ok: false,
            mode: cfg.mode,
            axis: 'Z',
            startWorkZ,
            triggerWorkZ: startWorkZ,
            travelUsedMm: 0,
            stagesCompleted: 0,
            errorCode: 'ALREADY_TRIGGERED',
            errorMessage: 'Probe sensor is already triggered before probing starts',
          };
          return { ok: false, status: 409, result: env.probe.lastResult };
        }
        if ((cfg.mode === 'external' || cfg.mode === 'hybrid') && resolveMockProbePin() < 0) {
          env.probe.state = 'failed';
          env.probe.lastResult = {
            ok: false,
            mode: cfg.mode,
            axis: 'Z',
            startWorkZ,
            triggerWorkZ: startWorkZ,
            travelUsedMm: 0,
            stagesCompleted: 0,
            errorCode: 'NO_GPIO_CONFIGURED',
            errorMessage: 'External/Hybrid probe requires a configured GPIO input pin',
          };
          return { ok: false, status: 400, result: env.probe.lastResult };
        }
        if (cfg.mode === 'native' && !controllerCapabilitiesFor(env.controller.activeType).nativeProbe) {
          env.probe.state = 'failed';
          env.probe.lastResult = {
            ok: false,
            mode: cfg.mode,
            axis: 'Z',
            startWorkZ,
            triggerWorkZ: startWorkZ,
            travelUsedMm: 0,
            stagesCompleted: 0,
            errorCode: 'NATIVE_UNSUPPORTED',
            errorMessage: 'Active controller does not support native probing',
          };
          return { ok: false, status: 409, result: env.probe.lastResult };
        }
        if (env.probe.sim.commError) {
          env.probe.state = 'failed';
          env.probe.lastResult = {
            ok: false,
            mode: cfg.mode,
            axis: 'Z',
            startWorkZ,
            triggerWorkZ: startWorkZ,
            travelUsedMm: 0,
            stagesCompleted: 0,
            errorCode: 'COMM_ERROR',
            errorMessage: 'Controller communication failed during probing',
          };
          return { ok: false, status: 502, result: env.probe.lastResult };
        }
        const targetZ = Number(env.probe.sim.contactZ) + noiseOffset;
        const neededTravel = startWorkZ - targetZ;
        if (neededTravel < 0 || neededTravel > cfg.maxTravelMm) {
          env.probe.state = 'failed';
          env.probe.lastResult = {
            ok: false,
            mode: cfg.mode,
            axis: 'Z',
            startWorkZ,
            triggerWorkZ: startWorkZ,
            travelUsedMm: cfg.maxTravelMm,
            stagesCompleted: 0,
            errorCode: 'MAX_TRAVEL_EXCEEDED',
            errorMessage: 'Max probe travel exceeded without contact',
          };
          return { ok: false, status: 409, result: env.probe.lastResult };
        }
        if (env.probe.sim.stuck) {
          env.probe.state = 'failed';
          env.probe.lastResult = {
            ok: false,
            mode: cfg.mode,
            axis: 'Z',
            startWorkZ,
            triggerWorkZ: targetZ,
            travelUsedMm: neededTravel,
            stagesCompleted: 1,
            errorCode: 'STUCK_TRIGGERED',
            errorMessage: 'Probe remained triggered after retracting',
          };
          return { ok: false, status: 409, result: env.probe.lastResult };
        }
        if (cfg.mode === 'native' || cfg.mode === 'hybrid') {
          backend.execute('G91');
          backend.execute(`G38.2 Z-${Number(cfg.maxTravelMm).toFixed(3)} F${Number(cfg.probeFeedMmMin).toFixed(0)}`);
          backend.execute('G90');
        } else {
          for (const st of cfg.stages) {
            backend.execute('G91');
            backend.execute(`G1 Z-${Number(st.stepMm).toFixed(3)} F${Number(st.feedMmMin).toFixed(0)}`);
            if (st.retractMm > 0) {
              backend.execute(`G1 Z${Number(st.retractMm).toFixed(3)} F${Number(cfg.retractFeedMmMin).toFixed(0)}`);
            }
            backend.execute('G90');
          }
        }
        backend.position.z = Number((targetZ + Number(cfg.retractMm)).toFixed(4));
        syncMockFrame(env);
        env.probe.state = 'succeeded';
        env.probe.lastResult = {
          ok: true,
          mode: cfg.mode,
          axis: 'Z',
          startWorkZ,
          triggerWorkZ: Number(targetZ.toFixed(4)),
          triggerMachineZ: Number((targetZ + (env.frame.workZeroMachine?.z || 0)).toFixed(4)),
          travelUsedMm: Number(neededTravel.toFixed(4)),
          stagesCompleted: cfg.mode === 'external' ? cfg.stages.length : 1,
          errorCode: 'NONE',
          errorMessage: '',
        };
        return { ok: true, status: 200, result: env.probe.lastResult };
      }
      function mockProbeResponse() {
        return {
          ok: true,
          state: env.probe.state,
          sensorActive: readMockProbeActive(),
          resolvedPin: resolveMockProbePin(),
          config: env.probe.config,
          lastResult: env.probe.lastResult,
          repeatability: env.probe.repeatability,
        };
      }
      if (req.method === 'GET' && pathname === '/api/probe') {
        return json(res, 200, mockProbeResponse());
      }
      if (req.method === 'POST' && pathname === '/api/probe/config') {
        const body = await readJson(req);
        const merged = { ...env.probe.config, ...body };
        const check = validateProbeConfig(merged);
        if (!check.ok) {
          return json(res, 400, { ok: false, error: check.error });
        }
        env.probe.config = check.config;
        await env.sd.mkdir('/esp32-cnc').catch(() => {});
        await env.sd.writeText('/esp32-cnc/probe.json', JSON.stringify(env.probe.config, null, 2), { overwrite: true });
        return json(res, 200, mockProbeResponse());
      }
      if (req.method === 'POST' && pathname === '/api/probe/run') {
        if (env.runner.isActive() || env.jog.state !== 'IDLE') {
          return json(res, 409, { ok: false, error: 'probing requires idle controller transport' });
        }
        const out = runMockProbeSingle(0);
        if (!out.ok) {
          return json(res, out.status, { ok: false, error: out.result.errorMessage, ...mockProbeResponse() });
        }
        return json(res, 200, mockProbeResponse());
      }
      if (req.method === 'POST' && pathname === '/api/probe/abort') {
        env.probe.state = 'aborted';
        env.probe.lastResult = {
          ...(env.probe.lastResult || {}),
          ok: false,
          errorCode: 'ABORTED',
          errorMessage: 'Aborted by user',
        };
        return json(res, 200, mockProbeResponse());
      }
      if (req.method === 'POST' && pathname === '/api/probe/repeatability') {
        const body = await readJson(req);
        const runs = Number(body.runs ?? 3);
        if (!Number.isInteger(runs) || runs < 2 || runs > 10) {
          return json(res, 400, { ok: false, error: 'runs must be between 2 and 10' });
        }
        const samples = [];
        for (let i = 0; i < runs; ++i) {
          const jitter = (i % 2 === 0 ? 1 : -1) * Number(env.probe.sim.noiseMm || 0) * 0.5;
          const out = runMockProbeSingle(jitter);
          if (!out.ok) {
            env.probe.repeatability = {
              passed: false,
              requestedRuns: runs,
              completedRuns: samples.length,
              samplesMm: samples,
              errorMessage: out.result.errorMessage,
            };
            return json(res, out.status, { ok: false, error: out.result.errorMessage, ...mockProbeResponse() });
          }
          samples.push(out.result.triggerWorkZ);
        }
        env.probe.repeatability = computeRepeatabilityStats(samples, env.probe.config.repeatabilityToleranceMm);
        return json(res, 200, mockProbeResponse());
      }
      if (req.method === 'POST' && pathname === '/api/probe/simulate') {
        const body = await readJson(req);
        Object.assign(env.probe.sim, body || {});
        return json(res, 200, { ok: true, sim: env.probe.sim, ...mockProbeResponse() });
      }
      if (req.method === 'GET' && pathname === '/api/jog/status') {
        const age = env.jog.lastUpdateAt ? Date.now() - env.jog.lastUpdateAt : 0;
        if (env.jog.state === 'JOGGING' && age > 500) {
          env.jog.state = 'IDLE';
          env.jog.zRestoreAvailable = false;
          env.jog.commandedPositionCaptured = false;
          env.jog.lastError = 'jog heartbeat timeout; stopped jogging';
        }
        return json(res, 200, { ...env.jog, heartbeatAgeMs: age, uptimeMs: Date.now() - env.startedAt });
      }
      if (req.method === 'POST' && pathname === '/api/jog/start') {
        if (['PREPARING_SAFE_Z', 'JOGGING', 'STOPPING'].includes(env.jog.state)) {
          return json(res, 409, { ok: false, error: 'previous jog is active or stopping; wait for confirmed Idle' });
        }
        if (env.runner.status.state === 'PAUSED_INTACT') {
          env.runner.interruptForManualMotion();
          return json(res, 409, { ok: false, error: 'direct Resume invalidated; wait for RECOVERY_REQUIRED before jogging' });
        }
        if (env.runner.isActive()) {
          return json(res, 409, { ok: false, error: 'jog rejected while a job is active' });
        }
        const body = await readJson(req);
        if (body.safeJog !== false && body.jobPath) {
          const job = JSON.parse(await env.sd.readText(body.jobPath));
          const projectSafeZ = migrateProjectSafeZ(job);
          const expectedWorkZ = Number(projectSafeZ.effectiveSafeZ);
          const expectedMachineZ = Number(env.frame.workZeroMachine?.z) + expectedWorkZ;
          if (!projectSafeZ.resolved || !env.frame.trusted || !env.frame.workZeroValid ||
              Math.abs(Number(body.safeWorkZ) - expectedWorkZ) > 0.001 ||
              Math.abs(Number(body.safeLiftZ) - expectedMachineZ) > 0.001) {
            return json(res, 409, { ok: false, error: 'safe jog does not match reachable project Safe Z' });
          }
        }
        const continuePendingRestore = env.jog.zRestoreAvailable && Number.isFinite(env.jog.originalZ) && body.safeJog !== false;
        const pendingOriginalZ = env.jog.originalZ;
        const originalZ = env.marlin.position.z;
        const requestedSafeLiftZ = Number(body.safeLiftZ ?? env.marlin.machine.zMax);
        if (body.safeJog !== false && (!Number.isFinite(requestedSafeLiftZ) ||
            requestedSafeLiftZ < env.marlin.machine.zMin || requestedSafeLiftZ > env.marlin.machine.zMax)) {
          throw new Error('safe jog machine Z is outside the current machine limits');
        }
        env.jog = {
          ...env.jog,
          state: 'JOGGING',
          safeJog: body.safeJog !== false,
          safeLiftZ: requestedSafeLiftZ,
          zRestoreAvailable: false,
          originalZ: continuePendingRestore ? pendingOriginalZ : null,
          safeLiftWorkZ: null,
          zChangedDuringJog: false,
          commandedPositionCaptured: false,
          commandedWorkX: null,
          commandedWorkY: null,
          commandedWorkZ: null,
          xyFeedMax: Number(body.xyFeedMax ?? 3000),
          zFeedMax: Number(body.zFeedMax ?? 400),
          zLiftedForJog: false,
          lastError: '',
          lastUpdateAt: Date.now(),
        };
        if (env.jog.safeJog) {
          if (!Number.isFinite(env.jog.originalZ)) env.jog.originalZ = originalZ;
          for (const command of ['M5', 'G90', `G53 G0 Z${env.jog.safeLiftZ.toFixed(3)} F${env.jog.zFeedMax}`, 'G90']) {
            const result = env.marlin.execute(command, { priority: true, allowMachineCoordinates: command.startsWith('G53 ') });
            if (!result.ok) {
              env.jog.state = 'ERROR';
              env.jog.lastError = result.error;
              return json(res, 400, { ok: false, error: result.error });
            }
            env.jog.lastCommand = command;
          }
          env.jog.safeLiftWorkZ = env.marlin.position.z;
          env.jog.zLiftedForJog = true;
        }
        env.jog.commandedWorkX = env.marlin.position.x;
        env.jog.commandedWorkY = env.marlin.position.y;
        env.jog.commandedWorkZ = env.marlin.position.z;
        env.jog.commandedPositionCaptured = true;
        env.marlin.execute('G90', { priority: true });
        return json(res, 200, { ...env.jog, heartbeatAgeMs: 0 });
      }
      if (req.method === 'POST' && pathname === '/api/jog/update') {
        if (env.jog.state !== 'JOGGING') return json(res, 409, { ok: false, error: 'jog is not active' });
        const body = await readJson(req);
        const x = Math.max(-1, Math.min(1, Number(body.x || 0)));
        const y = Math.max(-1, Math.min(1, Number(body.y || 0)));
        const z = Math.max(-1, Math.min(1, Number(body.z || 0)));
        const speed = Math.max(0, Math.min(1, Number(body.speed || 0)));
        const dx = x * Math.min(15, env.jog.xyFeedMax / 60 * 0.15);
        const dy = y * Math.min(15, env.jog.xyFeedMax / 60 * 0.15);
        const dz = z * speed * Math.min(0.5, env.jog.zFeedMax / 60 * 0.15);
        if (Math.abs(dz) >= 0.005) {
          env.jog.zChangedDuringJog = true;
          env.jog.zRestoreAvailable = false;
        }
        if (Math.abs(dx) >= 0.01 || Math.abs(dy) >= 0.01 || Math.abs(dz) >= 0.005) {
          const distance = Math.hypot(dx, dy);
          const feed = Math.abs(dz) >= 0.005 && distance < 0.01
            ? Math.max(20, Math.min(env.jog.zFeedMax, Math.abs(dz) / 0.15 * 60))
            : Math.max(60, Math.min(env.jog.xyFeedMax, distance / 0.15 * 60));
          if (Math.abs(dx) >= 0.01) env.jog.commandedWorkX += dx;
          if (Math.abs(dy) >= 0.01) env.jog.commandedWorkY += dy;
          if (Math.abs(dz) >= 0.005) env.jog.commandedWorkZ += dz;
          const move = `G1${Math.abs(dx) >= 0.01 ? ` X${env.jog.commandedWorkX.toFixed(3)}` : ''}${Math.abs(dy) >= 0.01 ? ` Y${env.jog.commandedWorkY.toFixed(3)}` : ''}${Math.abs(dz) >= 0.005 ? ` Z${env.jog.commandedWorkZ.toFixed(3)}` : ''} F${feed.toFixed(0)}`;
          const result = env.marlin.execute(move, { priority: true });
          if (!result.ok) {
            env.jog.state = 'ERROR';
            env.jog.lastError = result.error;
            env.jog.commandedPositionCaptured = false;
            return json(res, 400, { ok: false, error: result.error });
          }
          env.jog.lastCommand = move;
          syncMockFrame(env);
          triggerStateSliceChange('machine', mockMachineSlice());
          triggerStateSliceChange('jog', { ...env.jog });
        }
        env.jog.lastUpdateAt = Date.now();
        return json(res, 200, { ...env.jog, heartbeatAgeMs: 0 });
      }
      if (req.method === 'POST' && pathname === '/api/jog/stop') {
        const body = await readJson(req);
        const emergency = body.emergency === true;
        abortMockManualMove(emergency ? 'stop' : 'jog-stop');
        if (emergency) {
          env.marlin.execute('M410', { priority: true });
          env.marlin.execute('M5', { priority: true });
          // Mirror firmware F-1 policy: a jog quickstop cuts motion mid-segment, so the
          // frame loses trust exactly like a job-side quickstop (Home All re-establishes).
          Object.assign(env.frame, {
            machine: null, work: { x: 0, y: 0, z: 0 }, positionValid: false, workZeroMachine: null,
            homedAxes: { x: false, y: false, z: false }, absoluteFromHome: false,
            manualWorkFrameValid: false, workZeroValid: false, frameMode: 'untrusted',
            homeReference: null, trusted: false, revision: Number(env.frame.revision || 0) + 1,
          });
          env.jog.zRestoreAvailable = false;
          env.jog.commandedPositionCaptured = false;
        } else {
          env.jog.zRestoreAvailable = env.jog.safeJog && env.jog.zLiftedForJog &&
            Number.isFinite(env.jog.originalZ) && !env.jog.zChangedDuringJog;
        }
        env.jog.state = 'IDLE';
        env.jog.lastCommand = emergency ? 'M5' : 'G90';
        env.jog.lastUpdateAt = Date.now();
        return json(res, 200, { ...env.jog, heartbeatAgeMs: 0 });
      }
      if (req.method === 'POST' && pathname === '/api/jog/restore-z') {
        if (env.runner.isActive() || env.jog.state !== 'IDLE') {
          return json(res, 409, { ok: false, error: 'Z restore is unavailable while motion is active' });
        }
        if (!env.jog.zRestoreAvailable || !Number.isFinite(env.jog.originalZ) ||
            !Number.isFinite(env.jog.safeLiftWorkZ) || Math.abs(env.marlin.position.z - env.jog.safeLiftWorkZ) > 0.5) {
          env.jog.zRestoreAvailable = false;
          return json(res, 409, { ok: false, error: 'saved jog Z is not available at the current Z position' });
        }
        const targetZ = env.jog.originalZ;
        const restoreRes = await runMockManualMove({
          source: 'restore-z',
          segments: [
            { command: 'G90', feedMmMin: env.jog.zFeedMax },
            { command: `G0 Z${targetZ.toFixed(3)} F${env.jog.zFeedMax}`, to: { z: targetZ }, feedMmMin: env.jog.zFeedMax },
            { command: 'G90', feedMmMin: env.jog.zFeedMax },
          ],
        });
        if (!restoreRes.ok) return json(res, 400, { ok: false, error: restoreRes.error });
        if (!restoreRes.stopped) {
          env.jog.zRestoreAvailable = false;
          env.jog.zLiftedForJog = false;
          env.jog.commandedWorkZ = targetZ;
          env.jog.commandedPositionCaptured = true;
          env.jog.originalZ = null;
          env.jog.safeLiftWorkZ = null;
        }
        return json(res, 200, { ...env.jog, heartbeatAgeMs: 0, stopped: Boolean(restoreRes.stopped) });
      }
      if (req.method === 'POST' && (pathname === '/api/jog/step' || pathname === '/api/jog/goto')) {
        if (['PREPARING_SAFE_Z', 'JOGGING', 'STOPPING'].includes(env.jog.state)) {
          return json(res, 409, { ok: false, error: 'previous jog is active or stopping; wait for confirmed Idle' });
        }
        if (env.runner.status.state === 'PAUSED_INTACT') {
          env.runner.interruptForManualMotion();
          return json(res, 409, { ok: false, error: 'direct Resume invalidated; wait for RECOVERY_REQUIRED before moving' });
        }
        if (env.runner.isActive()) {
          return json(res, 409, { ok: false, error: 'manual move rejected while a job is active' });
        }
        const body = await readJson(req);
        const safeJog = body.safeJog !== false;
        const xyFeedMax = Math.max(600, Math.min(6000, Number(body.xyFeedMax ?? 3000)));
        const zFeedMax = Math.max(20, Math.min(800, Number(body.zFeedMax ?? 400)));
        const buildSafeLiftSegments = async (needsXyLift) => {
          if (!safeJog || !needsXyLift) return { error: null, segments: [], lifted: false };
          if (body.jobPath) {
            const job = JSON.parse(await env.sd.readText(body.jobPath));
            const projectSafeZ = migrateProjectSafeZ(job);
            const expectedWorkZ = Number(projectSafeZ.effectiveSafeZ);
            const expectedMachineZ = Number(env.frame.workZeroMachine?.z) + expectedWorkZ;
            if (!projectSafeZ.resolved || !env.frame.trusted || !env.frame.workZeroValid ||
                Math.abs(Number(body.safeWorkZ) - expectedWorkZ) > 0.001 ||
                Math.abs(Number(body.safeLiftZ) - expectedMachineZ) > 0.001) {
              return { error: { status: 409, error: 'safe jog does not match reachable project Safe Z' }, segments: [], lifted: false };
            }
          }
          const requestedSafeLiftZ = Number(body.safeLiftZ ?? env.marlin.machine.zMax);
          if (!Number.isFinite(requestedSafeLiftZ) ||
              requestedSafeLiftZ < env.marlin.machine.zMin || requestedSafeLiftZ > env.marlin.machine.zMax) {
            return { error: { status: 400, error: 'safe jog machine Z is outside the current machine limits' }, segments: [], lifted: false };
          }
          const continuePendingRestore = env.jog.zRestoreAvailable && Number.isFinite(env.jog.originalZ);
          if (!continuePendingRestore && !Number.isFinite(env.jog.originalZ)) {
            env.jog.originalZ = env.marlin.position.z;
          }
          env.jog.safeJog = true;
          env.jog.safeLiftZ = requestedSafeLiftZ;
          const safeLiftWorkZ = env.marlin.position.z + (requestedSafeLiftZ - env.marlin.machinePosition.z);
          return {
            error: null,
            lifted: true,
            safeLiftWorkZ,
            segments: [
              { command: 'M5', feedMmMin: zFeedMax },
              { command: 'G90', feedMmMin: zFeedMax },
              {
                command: `G53 G0 Z${requestedSafeLiftZ.toFixed(3)} F${zFeedMax}`,
                allowMachineCoordinates: true,
                to: { z: safeLiftWorkZ },
                feedMmMin: zFeedMax,
              },
              { command: 'G90', feedMmMin: zFeedMax },
            ],
          };
        };

        if (pathname === '/api/jog/step') {
          const dx = Number(body.dx ?? 0);
          const dy = Number(body.dy ?? 0);
          const dz = Number(body.dz ?? 0);
          const hasX = Math.abs(dx) >= 0.0005;
          const hasY = Math.abs(dy) >= 0.0005;
          const hasZ = Math.abs(dz) >= 0.0005;
          if (!Number.isFinite(dx) || !Number.isFinite(dy) || !Number.isFinite(dz) ||
              Math.abs(dx) > 100 || Math.abs(dy) > 100 || Math.abs(dz) > 100 || (!hasX && !hasY && !hasZ)) {
            return json(res, 400, { ok: false, error: 'step delta must be non-zero and within +/-100 mm' });
          }
          const m = env.marlin.machine;
          const curM = env.marlin.machinePosition;
          if (env.frame.trusted && curM) {
            if ((hasX && (curM.x + dx < m.xMin - 0.001 || curM.x + dx > m.xMax + 0.001)) ||
                (hasY && (curM.y + dy < m.yMin - 0.001 || curM.y + dy > m.yMax + 0.001)) ||
                (hasZ && (curM.z + dz < m.zMin - 0.001 || curM.z + dz > m.zMax + 0.001))) {
              return json(res, 400, { ok: false, error: 'step target is outside the current machine limits' });
            }
          }
          const liftPlan = await buildSafeLiftSegments((hasX || hasY) && !hasZ);
          if (liftPlan.error) return json(res, liftPlan.error.status, { ok: false, error: liftPlan.error.error });
          if (hasZ) {
            env.jog.zChangedDuringJog = true;
            env.jog.zRestoreAvailable = false;
            env.jog.zLiftedForJog = false;
          } else if (liftPlan.lifted) {
            env.jog.safeLiftWorkZ = liftPlan.safeLiftWorkZ;
            env.jog.zLiftedForJog = true;
            env.jog.zChangedDuringJog = false;
          }
          const stepFeed = (hasX || hasY) ? xyFeedMax : zFeedMax;
          const moveCmd = `G1${hasX ? ` X${dx.toFixed(3)}` : ''}${hasY ? ` Y${dy.toFixed(3)}` : ''}${hasZ ? ` Z${dz.toFixed(3)}` : ''} F${stepFeed}`;
          const targetZ = liftPlan.lifted ? liftPlan.safeLiftWorkZ + dz : env.marlin.position.z + dz;
          const stepSegments = [
            ...liftPlan.segments,
            { command: 'G21', feedMmMin: stepFeed },
            { command: 'G91', feedMmMin: stepFeed },
            {
              command: moveCmd,
              to: {
                x: env.marlin.position.x + dx,
                y: env.marlin.position.y + dy,
                z: targetZ,
              },
              feedMmMin: stepFeed,
            },
            { command: 'G90', feedMmMin: stepFeed },
          ];
          const moveResult = await runMockManualMove({ source: 'step', segments: stepSegments });
          if (!moveResult.ok) {
            env.marlin.execute('G90', { priority: true });
            env.jog.lastError = moveResult.error;
            return json(res, 400, { ok: false, error: moveResult.error });
          }
          env.jog.xyFeedMax = xyFeedMax;
          env.jog.zFeedMax = zFeedMax;
          env.jog.commandedWorkX = env.marlin.position.x;
          env.jog.commandedWorkY = env.marlin.position.y;
          env.jog.commandedWorkZ = env.marlin.position.z;
          env.jog.commandedPositionCaptured = true;
          env.jog.zRestoreAvailable = Boolean(!moveResult.stopped && safeJog && (hasX || hasY) && !hasZ && env.jog.zLiftedForJog && Number.isFinite(env.jog.originalZ));
          env.jog.lastError = '';
          env.jog.lastUpdateAt = Date.now();
          syncMockFrame(env);
          triggerStateSliceChange('machine', mockMachineSlice());
          triggerStateSliceChange('jog', { ...env.jog });
          return json(res, 200, { ...env.jog, heartbeatAgeMs: 0, stopped: Boolean(moveResult.stopped) });
        }

        // POST /api/jog/goto
        const hasX = body.x !== undefined && body.x !== null && body.x !== '' && Number.isFinite(Number(body.x));
        const hasY = body.y !== undefined && body.y !== null && body.y !== '' && Number.isFinite(Number(body.y));
        const hasZ = body.z !== undefined && body.z !== null && body.z !== '' && Number.isFinite(Number(body.z));
        if (!hasX && !hasY && !hasZ) {
          return json(res, 400, { ok: false, error: 'at least one target coordinate (x, y, or z) is required' });
        }
        const tx = hasX ? Number(body.x) : null;
        const ty = hasY ? Number(body.y) : null;
        const tz = hasZ ? Number(body.z) : null;
        if (env.frame.trusted && env.frame.workZeroValid && env.frame.workZeroMachine) {
          const m = env.marlin.machine;
          const wz = env.frame.workZeroMachine;
          if ((hasX && (wz.x + tx < m.xMin - 0.001 || wz.x + tx > m.xMax + 0.001)) ||
              (hasY && (wz.y + ty < m.yMin - 0.001 || wz.y + ty > m.yMax + 0.001)) ||
              (hasZ && (wz.z + tz < m.zMin - 0.001 || wz.z + tz > m.zMax + 0.001))) {
            return json(res, 400, { ok: false, error: 'target coordinate is outside the current machine limits' });
          }
        }
        const hasXy = hasX || hasY;
        const liftPlan = await buildSafeLiftSegments(hasXy);
        if (liftPlan.error) return json(res, liftPlan.error.status, { ok: false, error: liftPlan.error.error });
        if (liftPlan.lifted) {
          env.jog.safeLiftWorkZ = liftPlan.safeLiftWorkZ;
          env.jog.zLiftedForJog = true;
          env.jog.zChangedDuringJog = false;
        }
        const currentWorkZ = liftPlan.lifted ? liftPlan.safeLiftWorkZ : Number(env.marlin.position.z);
        const raiseZFirst = !safeJog && hasXy && hasZ && Number.isFinite(currentWorkZ) && tz > currentWorkZ + 0.001;
        const gotoSegments = [
          ...liftPlan.segments,
          { command: 'G21', feedMmMin: xyFeedMax },
          { command: 'G90', feedMmMin: xyFeedMax },
        ];
        const xySeg = hasXy
          ? {
              command: `G0${hasX ? ` X${tx.toFixed(3)}` : ''}${hasY ? ` Y${ty.toFixed(3)}` : ''} F${xyFeedMax}`,
              to: {
                ...(hasX ? { x: tx } : {}),
                ...(hasY ? { y: ty } : {}),
                ...(raiseZFirst && hasZ ? { z: tz } : { z: currentWorkZ }),
              },
              feedMmMin: xyFeedMax,
            }
          : null;
        const zSeg = hasZ
          ? {
              command: `G0 Z${tz.toFixed(3)} F${zFeedMax}`,
              to: {
                ...(!raiseZFirst && hasX ? { x: tx } : {}),
                ...(!raiseZFirst && hasY ? { y: ty } : {}),
                z: tz,
              },
              feedMmMin: zFeedMax,
            }
          : null;
        if (raiseZFirst) {
          if (zSeg) gotoSegments.push(zSeg);
          if (xySeg) gotoSegments.push(xySeg);
        } else {
          if (xySeg) gotoSegments.push(xySeg);
          if (zSeg) gotoSegments.push(zSeg);
        }
        if (hasZ) {
          env.jog.zChangedDuringJog = true;
          env.jog.zRestoreAvailable = false;
          env.jog.zLiftedForJog = false;
        }
        const moveResult = await runMockManualMove({ source: 'goto', segments: gotoSegments });
        if (!moveResult.ok) {
          env.jog.lastError = moveResult.error;
          return json(res, 400, { ok: false, error: moveResult.error });
        }
        env.jog.xyFeedMax = xyFeedMax;
        env.jog.zFeedMax = zFeedMax;
        env.jog.commandedWorkX = env.marlin.position.x;
        env.jog.commandedWorkY = env.marlin.position.y;
        env.jog.commandedWorkZ = env.marlin.position.z;
        env.jog.commandedPositionCaptured = true;
        env.jog.zRestoreAvailable = Boolean(!moveResult.stopped && safeJog && hasXy && !hasZ && env.jog.zLiftedForJog && Number.isFinite(env.jog.originalZ));
        env.jog.lastError = '';
        env.jog.lastUpdateAt = Date.now();
        syncMockFrame(env);
        triggerStateSliceChange('machine', mockMachineSlice());
        triggerStateSliceChange('jog', { ...env.jog });
        return json(res, 200, { ...env.jog, heartbeatAgeMs: 0, stopped: Boolean(moveResult.stopped) });
      }
      if (pathname.startsWith('/api/')) return json(res, 501, { ok: false, error: `Mock API not implemented: ${pathname}` });
      if (req.method !== 'GET') return json(res, 405, { ok: false, error: 'method not allowed' });
      const file = await staticFile(env.wwwRoot, pathname);
      return send(res, 200, file.body, file.contentType);
    } catch (error) {
      return json(res, errorStatus(error.message), { ok: false, error: error.message });
    }
  });

  const wsClients = new Set();
  let mockStateRevision = 1;

  function mockMachineSlice() {
    return {
      position: {
        work: { ...env.marlin.position },
        machine: { ...env.marlin.machinePosition },
      },
      frame: { ...env.frame },
      homedAxes: { ...env.frame.homedAxes },
      homingEpoch: env.frame.homingEpoch,
    };
  }

  function mockNormalizedAuthoritativeState() {
    return {
      system: {
        bootId: env.frame.bootSessionId || `mock-boot-${env.startedAt}`,
        protocolVersion: 1,
        health: {
          firmware: 'CNC-ESP32 Mock Dev Server',
          firmwareVersion: 'mock-dev',
          buildDate: new Date().toISOString().slice(0, 10),
          buildTime: 'local',
          uptimeMs: Date.now() - env.startedAt,
          wifiMode: 'mock',
          ipAddress: '127.0.0.1',
        },
        time: {
          utcMs: env.clockOffsetMs !== undefined && env.clockOffsetMs !== null ? Date.now() + env.clockOffsetMs : Date.now(),
          timezoneOffsetMinutes: env.timezoneOffsetMinutes || 0,
          timeZone: env.timeZone || 'UTC',
          valid: env.clockValid !== false,
        },
      },
      controller: {
        ...env.runner.controllerSlice(),
        type: env.controller.activeType,
        mode: env.controller.mode,
        selectedType: env.controller.selectedType,
        detectedType: env.controller.detectedType,
        baudrate: env.controller.baudrate,
        configuredBaudrate: env.controller.configuredBaudrate,
        identity: env.controller.identity,
        motionState: env.controller.motionState,
        commandAcknowledged: env.controller.commandAcknowledged,
        motionComplete: env.controller.motionComplete,
        lastError: env.runner.status.lastError || null,
        capabilities: controllerCapabilitiesFor(env.controller.activeType),
      },
      machine: mockMachineSlice(),
      job: env.runner.snapshot(),
      jog: { ...env.jog },
      control: operatorControlSlice(),
      log: {
        entries: Array.isArray(env.marlinLog?.entries) ? [...env.marlinLog.entries] : [],
        oldestId: env.marlinLog?.entries?.length ? Math.min(...env.marlinLog.entries.map((e) => Number(e.id))) : 0,
        latestId: env.marlinLog?.nextId ? Math.max(0, env.marlinLog.nextId - 1) : 0,
        nextId: env.marlinLog?.nextId || 1,
        lastCritical: env.marlinLog?.lastCritical || null,
        dropped: 0,
      },
      machineProfile: {
        name: 'LowRider3',
        firmwareName: env.controller.activeType === 'grbl' ? 'MockGrbl 1.1h' : 'MockMarlin 2.1.1',
        machineType: env.controller.activeType === 'grbl' ? 'GRBL' : 'CNC',
        capabilities: controllerCapabilitiesFor(env.controller.activeType),
      },
    };
  }

  const wsClientStates = new Map();

  function parseWsFrame(buffer) {
    if (buffer.length < 2) return null;
    const firstByte = buffer[0];
    const opcode = firstByte & 0x0f;
    const secondByte = buffer[1];
    const isMasked = (secondByte & 0x80) === 0x80;
    let payloadLen = secondByte & 0x7f;
    let offset = 2;

    if (payloadLen === 126) {
      if (buffer.length < 4) return null;
      payloadLen = buffer.readUInt16BE(2);
      offset = 4;
    } else if (payloadLen === 127) {
      if (buffer.length < 10) return null;
      payloadLen = Number(buffer.readBigUInt64BE(2));
      offset = 10;
    }

    if (isMasked && buffer.length < offset + 4) return null;
    const maskingKey = isMasked ? buffer.subarray(offset, offset + 4) : null;
    if (isMasked) offset += 4;

    if (buffer.length < offset + payloadLen) return null;
    const payload = Buffer.from(buffer.subarray(offset, offset + payloadLen));
    if (isMasked && maskingKey) {
      for (let i = 0; i < payload.length; i++) {
        payload[i] ^= maskingKey[i % 4];
      }
    }

    return { opcode, payload: payload.toString('utf8'), frameLength: offset + payloadLen };
  }

  function buildWsFrame(textPayload, opcode = 0x1) {
    const payloadBuf = Buffer.from(textPayload, 'utf8');
    const len = payloadBuf.length;
    let header;

    if (len <= 125) {
      header = Buffer.from([0x80 | (opcode & 0x0f), len]);
    } else if (len <= 65535) {
      header = Buffer.alloc(4);
      header[0] = 0x80 | (opcode & 0x0f);
      header[1] = 126;
      header.writeUInt16BE(len, 2);
    } else {
      header = Buffer.alloc(10);
      header[0] = 0x80 | (opcode & 0x0f);
      header[1] = 127;
      header.writeBigUInt64BE(BigInt(len), 2);
    }

    return Buffer.concat([header, payloadBuf]);
  }

  function sendMockWsPacket(socket, type, extra = {}) {
    if (!socket || socket.destroyed) return false;
    const cs = wsClientStates.get(socket);
    if (!cs || cs.simulateWriteFailure) return false;
    if (cs.failNextWrite) {
      cs.failNextWrite = false;
      return false;
    }

    const seq = cs.nextServerSeq;
    const ack = cs.lastContiguousClientSeq;
    const msgObj = {
      protocolVersion: 1,
      type,
      seq,
      ack,
      bootId: env.frame.bootSessionId || `mock-boot-${env.startedAt}`,
      stateRevision: mockStateRevision,
      ...extra,
    };

    try {
      const frame = buildWsFrame(JSON.stringify(msgObj));
      socket.write(frame);
      cs.highestServerSeqSuccessfullySent = seq;
      cs.nextServerSeq++;
      cs.lastOutboundAtMs = Date.now();
      return true;
    } catch {
      // socket write threw exception
    }
    return false;
  }

  function sendMockCommandResponse(socket, type, fields = {}) {
    if (!socket || socket.destroyed) return false;
    const cs = wsClientStates.get(socket);
    if (!cs || cs.simulateWriteFailure) return false;
    if (cs.failNextWrite) {
      cs.failNextWrite = false;
      return false;
    }
    const isResult = type === 'commandResult';
    const message = {
      protocolVersion: 1,
      type,
      commandId: String(fields.commandId || ''),
      accepted: isResult ? true : fields.accepted === true,
      inProgress: isResult ? false : fields.inProgress === true,
      ok: isResult ? fields.ok === true : false,
      code: String(fields.code || ''),
      message: String(fields.message || ''),
    };
    try {
      socket.write(buildWsFrame(JSON.stringify(message)));
      cs.lastOutboundAtMs = Date.now();
      return true;
    } catch {
      return false;
    }
  }

  function mapJobStartError(error) {
    const message = String(error.message || error);
    if (/start grant/i.test(message)) {
      const code = /already used/i.test(message) ? 'START_GRANT_INVALID'
        : /expired/i.test(message) ? 'START_GRANT_EXPIRED'
        : /no longer matches/i.test(message) ? 'START_GRANT_IDENTITY_CHANGED'
        : 'START_GRANT_REQUIRED';
      return { httpStatus: 403, code, message };
    }
    if (/another job is already active/i.test(message)) {
      return { httpStatus: 409, code: 'JOB_STATE_CONFLICT', message };
    }
    if (/not found|no such/i.test(message)) {
      return { httpStatus: 404, code: 'FILE_NOT_FOUND', message };
    }
    if (/communication|UART|P000|R000/i.test(message)) {
      return { httpStatus: 503, code: 'COMM_ERROR', message };
    }
    return { httpStatus: 409, code: 'PRECONDITION_FAILED', message };
  }

  async function handleMockJobStart(queued) {
    try {
      const { snapshot, ctx } = await env.runner.startCooperative(queued.payload || {});
      // The authoritative PREPARING transition ships as a normal sequenced
      // job patch immediately after the unsequenced ACK.
      triggerStateSliceChange('job', snapshot);
      const delayMs = Math.max(0, Number(env.config.jobStartDelayMs || 0));
      pendingJobStart = {
        entry: queued,
        ctx,
        timer: setTimeout(() => {
          const op = pendingJobStart;
          pendingJobStart = null;
          if (!op) return;
          const finished = env.runner.finishStartPreparation(op.ctx);
          rememberWsLedger(op.entry.commandId, {
            epoch: op.entry.epoch, action: op.entry.action, payloadDigest: op.entry.payloadDigest,
            completed: true, ok: true, code: 'OK', message: 'start preamble complete; job is RUNNING',
          });
          sendMockCommandResponse(op.entry.socket, 'commandResult', {
            commandId: op.entry.commandId, ok: true, code: 'OK',
            message: 'start preamble complete; job is RUNNING',
          });
          triggerStateSliceChange('job', finished);
        }, delayMs),
      };
    } catch (error) {
      const mapped = mapJobStartError(error);
      completeMockWsCommandImmediateResult(queued, {
        ok: false, accepted: true, httpStatus: mapped.httpStatus,
        code: mapped.code, message: mapped.message, body: null,
      });
    }
  }

  function cancelPendingJobStart(code, message) {
    const op = pendingJobStart;
    pendingJobStart = null;
    if (!op) return;
    clearTimeout(op.timer);
    rememberWsLedger(op.entry.commandId, {
      epoch: op.entry.epoch, action: op.entry.action, payloadDigest: op.entry.payloadDigest,
      completed: true, ok: false, code, message,
    });
    sendMockCommandResponse(op.entry.socket, 'commandResult', {
      commandId: op.entry.commandId, ok: false, code, message,
    });
  }

  function cancelPendingMachineOps(code, message) {
    while (pendingMachineOps.length > 0) {
      const op = pendingMachineOps.shift();
      clearTimeout(op.timer);
      rememberWsLedger(op.entry.commandId, {
        epoch: op.entry.epoch, action: op.entry.action, payloadDigest: op.entry.payloadDigest,
        completed: true, ok: false, code, message,
      });
      sendMockCommandResponse(op.entry.socket, 'commandResult', {
        commandId: op.entry.commandId, ok: false, code, message,
      });
    }
  }

  function completeMockWsCommandImmediateResult(entry, result) {
    rememberWsLedger(entry.commandId, {
      epoch: entry.epoch, action: entry.action, payloadDigest: entry.payloadDigest,
      completed: true, ok: result.ok, code: result.code, message: result.message,
    });
    sendMockCommandResponse(entry.socket, 'commandResult', {
      commandId: entry.commandId, ok: result.ok, code: result.code, message: result.message,
    });
  }

  function scheduleMockMachineOp(entry) {
    const delayMs = Math.max(0, Number(env.config.machineOperationDelayMs || 0));
    const op = { entry, timer: null };
    op.timer = setTimeout(() => {
      const index = pendingMachineOps.indexOf(op);
      if (index >= 0) pendingMachineOps.splice(index, 1);
      completeMockWsCommand(entry);
    }, delayMs);
    pendingMachineOps.push(op);
  }

  function completeMockWsCommand(entry) {
    const opIndex = pendingMachineOps.findIndex((op) => op.entry.commandId === entry.commandId);
    if (opIndex >= 0) {
      clearTimeout(pendingMachineOps[opIndex].timer);
      pendingMachineOps.splice(opIndex, 1);
    }
    const pending = wsCommandLedger.get(entry.commandId);
    // Open control mode (claimRequired=false) mirrors the firmware's bypassed
    // wsQueuedCommandStillAuthorized(): a token-less epoch-0 entry completes
    // without an active claimed session.
    const claimGateBlocks = env.operator.claimRequired &&
        (!operatorActive() || entry.epoch !== env.operator.controlSessionEpoch);
    if (claimGateBlocks || !pending || pending.completed || pending.epoch !== entry.epoch ||
        pending.action !== entry.action || pending.payloadDigest !== entry.payloadDigest) return;
    const runnerStateBefore = JSON.stringify(env.runner.status);
    const result = executeSharedJobOperation(entry.action, entry.payload || {});
    if (entry.action === 'safety.stop' || entry.action === 'job.stop') {
      // Stop preempts an in-flight job.start and admitted machine operations
      // before any later phase runs, exactly like the firmware Stop path.
      cancelPendingJobStart('ABORTED_BY_STOP', 'Job start cancelled by Stop during preparation');
      cancelPendingMachineOps('ABORTED_BY_STOP', 'Machine operation cancelled by Stop');
    }
    const runnerStateChanged = JSON.stringify(env.runner.status) !== runnerStateBefore;
    rememberWsLedger(entry.commandId, {
      epoch: entry.epoch, action: entry.action, payloadDigest: entry.payloadDigest,
      completed: true, ok: result.ok, code: result.code, message: result.message,
    });
    sendMockCommandResponse(entry.socket, 'commandResult', {
      commandId: entry.commandId, ok: result.ok, code: result.code, message: result.message,
    });
    if (runnerStateChanged) triggerStateSliceChange('job', env.runner.snapshot());
    // Machine commands publish the authoritative machine slice as a normal
    // sequenced patch after the unsequenced commandResult, exactly like the
    // firmware engine's stageTelemetryUpdates on the next telemetry tick.
    if (machineActionNames.includes(entry.action) && result.ok) {
      triggerStateSliceChange('machine', mockMachineSlice());
    }
  }

  function flushDeferredWsCommands() {
    while (deferredWsCommands.length > 0) completeMockWsCommand(deferredWsCommands.shift());
  }

  function broadcastMockPatch(patchData) {
    for (const [name, slice] of Object.entries(patchData)) {
      lastLiveSliceJson[name] = liveSliceSignature(name, slice);
    }
    mockStateRevision += 1;
    for (const socket of wsClients) {
      const cs = wsClientStates.get(socket);
      if (cs && cs.handshakeComplete && !socket.destroyed) {
        sendMockWsPacket(socket, 'patch', { patch: patchData });
      }
    }
  }

  function broadcastMockEvent(channel, data) {
    for (const socket of wsClients) {
      const cs = wsClientStates.get(socket);
      if (cs && cs.handshakeComplete && !socket.destroyed) {
        sendMockWsPacket(socket, 'event', { channel, data });
      }
    }
  }

  let activeManualMove = null;
  let lastManualMoveStoppedAt = 0;

  function computeMoveDurationMs(from, to, feedMmMin) {
    const dist = Math.hypot(
      (Number(to?.x) || 0) - (Number(from?.x) || 0),
      (Number(to?.y) || 0) - (Number(from?.y) || 0),
      (Number(to?.z) || 0) - (Number(from?.z) || 0),
    );
    if (dist < 0.0005) return 0;
    const speedMmS = Math.max(1, (Number(feedMmMin) || 3000) / 60);
    return Math.max(120, Math.round((dist / speedMmS) * 1000));
  }

  function applyInterpolatedWorkPosition(workPos, backend = env.marlin) {
    const cur = backend.position;
    const dx = workPos.x - cur.x;
    const dy = workPos.y - cur.y;
    const dz = workPos.z - cur.z;
    if (backend.machinePosition) {
      backend.machinePosition = {
        x: Number((backend.machinePosition.x + dx).toFixed(3)),
        y: Number((backend.machinePosition.y + dy).toFixed(3)),
        z: Number((backend.machinePosition.z + dz).toFixed(3)),
      };
    }
  }

  function abortMockManualMove(reason = 'stop') {
    if (!activeManualMove) return false;
    const move = activeManualMove;
    activeManualMove = null;
    lastManualMoveStoppedAt = Date.now();
    if (move.stepTimer) clearTimeout(move.stepTimer);
    if (move.tickInterval) clearInterval(move.tickInterval);
    let stoppedWork = { ...env.marlin.position };
    if (move.currentSegment) {
      const seg = move.currentSegment;
      const t = Math.max(0, Math.min(1, (Date.now() - seg.startMs) / Math.max(1, seg.durationMs)));
      stoppedWork = {
        x: seg.from.x + (seg.to.x - seg.from.x) * t,
        y: seg.from.y + (seg.to.y - seg.from.y) * t,
        z: seg.from.z + (seg.to.z - seg.from.z) * t,
      };
      applyInterpolatedWorkPosition(stoppedWork);
    }
    env.marlin.execute('M410', { priority: true });
    env.marlin.execute('M5', { priority: true });
    env.marlin.execute('G90', { priority: true });
    env.jog.state = 'IDLE';
    env.jog.commandedWorkX = stoppedWork.x;
    env.jog.commandedWorkY = stoppedWork.y;
    env.jog.commandedWorkZ = stoppedWork.z;
    env.jog.commandedPositionCaptured = true;
    env.jog.zRestoreAvailable = false;
    env.jog.lastCommand = 'M5';
    env.jog.lastUpdateAt = Date.now();
    syncMockFrame(env);
    triggerStateSliceChange('machine', mockMachineSlice());
    triggerStateSliceChange('jog', { ...env.jog });
    broadcastMockEvent('move', {
      status: 'stopped',
      source: reason,
      position: { ...stoppedWork },
    });
    move.resolve({ ok: true, stopped: true, position: stoppedWork });
    return true;
  }

  async function runMockManualMove({ source, segments, backend = env.marlin }) {
    if (!env.runner?.realisticTestMotionTiming) {
      for (const seg of segments) {
        const from = { ...env.marlin.position };
        const result = backend.execute(seg.command, {
          priority: true,
          allowMachineCoordinates: Boolean(seg.allowMachineCoordinates),
        });
        if (!result.ok) return { ok: false, error: result.error };
        env.jog.lastCommand = seg.command;
        const to = { ...env.marlin.position };
        const durationMs = computeMoveDurationMs(from, to, seg.feedMmMin);
        if (durationMs > 0) {
          broadcastMockEvent('move', {
            status: 'moving',
            source,
            from,
            to,
            feedMmMin: Number(seg.feedMmMin) || 3000,
            durationMs,
          });
        }
      }
      syncMockFrame(env);
      broadcastMockEvent('move', {
        status: 'settled',
        source,
        position: { ...env.marlin.position },
      });
      return { ok: true, stopped: false };
    }

    env.jog.state = 'JOGGING';
    env.jog.lastUpdateAt = Date.now();
    triggerStateSliceChange('jog', { ...env.jog });

    return new Promise((resolve) => {
      const moveState = {
        stepTimer: null,
        tickInterval: null,
        currentSegment: null,
        resolve,
      };
      activeManualMove = moveState;
      let segIndex = 0;

      const finishMove = () => {
        if (activeManualMove !== moveState) return;
        activeManualMove = null;
        if (moveState.stepTimer) clearTimeout(moveState.stepTimer);
        if (moveState.tickInterval) clearInterval(moveState.tickInterval);
        env.jog.state = 'IDLE';
        env.jog.commandedWorkX = env.marlin.position.x;
        env.jog.commandedWorkY = env.marlin.position.y;
        env.jog.commandedWorkZ = env.marlin.position.z;
        env.jog.commandedPositionCaptured = true;
        env.jog.lastUpdateAt = Date.now();
        syncMockFrame(env);
        triggerStateSliceChange('machine', mockMachineSlice());
        triggerStateSliceChange('jog', { ...env.jog });
        broadcastMockEvent('move', {
          status: 'settled',
          source,
          position: { ...env.marlin.position },
        });
        resolve({ ok: true, stopped: false });
      };

      const failMove = (error) => {
        if (activeManualMove !== moveState) return;
        activeManualMove = null;
        if (moveState.stepTimer) clearTimeout(moveState.stepTimer);
        if (moveState.tickInterval) clearInterval(moveState.tickInterval);
        env.jog.state = 'IDLE';
        env.jog.lastError = error;
        env.jog.lastUpdateAt = Date.now();
        syncMockFrame(env);
        triggerStateSliceChange('jog', { ...env.jog });
        triggerStateSliceChange('machine', mockMachineSlice());
        broadcastMockEvent('move', {
          status: 'stopped',
          source,
          position: { ...env.marlin.position },
        });
        resolve({ ok: false, error });
      };

      const runNextSegment = () => {
        if (activeManualMove !== moveState) return;
        if (segIndex >= segments.length) {
          finishMove();
          return;
        }
        const seg = segments[segIndex++];
        const from = { ...env.marlin.position };
        const target = {
          x: Number.isFinite(Number(seg.to?.x)) ? Number(seg.to.x) : from.x,
          y: Number.isFinite(Number(seg.to?.y)) ? Number(seg.to.y) : from.y,
          z: Number.isFinite(Number(seg.to?.z)) ? Number(seg.to.z) : from.z,
        };
        const durationMs = computeMoveDurationMs(from, target, seg.feedMmMin);
        if (durationMs <= 0) {
          const result = backend.execute(seg.command, {
            priority: true,
            allowMachineCoordinates: Boolean(seg.allowMachineCoordinates),
          });
          if (!result.ok) {
            failMove(result.error);
            return;
          }
          env.jog.lastCommand = seg.command;
          runNextSegment();
          return;
        }

        const startMs = Date.now();
        moveState.currentSegment = { from, to: target, startMs, durationMs };
        broadcastMockEvent('move', {
          status: 'moving',
          source,
          from,
          to: target,
          feedMmMin: Number(seg.feedMmMin) || 3000,
          durationMs,
        });

        moveState.tickInterval = setInterval(() => {
          if (activeManualMove !== moveState) return;
          const t = Math.max(0, Math.min(1, (Date.now() - startMs) / durationMs));
          applyInterpolatedWorkPosition({
            x: from.x + (target.x - from.x) * t,
            y: from.y + (target.y - from.y) * t,
            z: from.z + (target.z - from.z) * t,
          });
          syncMockFrame(env);
          triggerStateSliceChange('machine', mockMachineSlice());
        }, 100);

        moveState.stepTimer = setTimeout(() => {
          if (activeManualMove !== moveState) return;
          if (moveState.tickInterval) {
            clearInterval(moveState.tickInterval);
            moveState.tickInterval = null;
          }
          // Restore exact pre-segment position before executing Marlin command so
          // relative (G91) or machine (G53) commands do not double-apply deltas.
          applyInterpolatedWorkPosition(from);
          const result = backend.execute(seg.command, {
            priority: true,
            allowMachineCoordinates: Boolean(seg.allowMachineCoordinates),
          });
          if (!result.ok) {
            failMove(result.error);
            return;
          }
          env.jog.lastCommand = seg.command;
          moveState.currentSegment = null;
          syncMockFrame(env);
          triggerStateSliceChange('machine', mockMachineSlice());
          runNextSegment();
        }, durationMs);
      };

      runNextSegment();
    });
  }

  server.on('close', () => {
    if (activeManualMove) {
      if (activeManualMove.stepTimer) clearTimeout(activeManualMove.stepTimer);
      if (activeManualMove.tickInterval) clearInterval(activeManualMove.tickInterval);
      activeManualMove.resolve({ ok: false, stopped: true, error: 'server closed' });
      activeManualMove = null;
    }
  });

  server.on('upgrade', (req, socket) => {
    const url = new URL(req.url || '/', 'http://localhost');
    if (url.pathname !== '/' && url.pathname !== '/ws') {
      socket.destroy();
      return;
    }
    const key = req.headers['sec-websocket-key'];
    if (!key) {
      socket.destroy();
      return;
    }
    const acceptKey = createHash('sha1').update(key + '258EAFA5-E914-47DA-95CA-C5AB0DC85B11').digest('base64');
    socket.write([
      'HTTP/1.1 101 Switching Protocols',
      'Upgrade: websocket',
      'Connection: Upgrade',
      `Sec-WebSocket-Accept: ${acceptKey}`,
      '', '',
    ].join('\r\n'));

    const clientState = {
      connected: true,
      handshakeComplete: false,
      nextServerSeq: 1,
      highestServerSeqSuccessfullySent: 0,
      lastServerSeqAcknowledgedByClient: 0,
      lastContiguousClientSeq: 0,
      lastOutboundAtMs: Date.now(),
      logSubscribed: false,
    };
    wsClients.add(socket);
    wsClientStates.set(socket, clientState);

    let buf = Buffer.alloc(0);

    socket.on('data', (chunk) => {
      buf = Buffer.concat([buf, chunk]);
      while (buf.length > 0) {
        const parsed = parseWsFrame(buf);
        if (!parsed) break;
        buf = buf.subarray(parsed.frameLength);

        if (parsed.opcode === 0x8) { // Close frame
          try { socket.write(buildWsFrame('', 0x8)); } catch {}
          socket.destroy();
          break;
        }
        if (parsed.opcode === 0x9) { // Ping frame
          try { socket.write(buildWsFrame(parsed.payload, 0xa)); } catch {}
          continue;
        }

        try {
          if (Buffer.byteLength(parsed.payload, 'utf8') > 6144) {
            sendMockCommandResponse(socket, 'commandAck', {
              commandId: '', accepted: false, code: 'PAYLOAD_TOO_LARGE',
              message: 'WebSocket message exceeds 6144 bytes',
            });
            continue;
          }
          const msg = JSON.parse(parsed.payload);
          const versionVal = Number(msg.protocolVersion || 1);
          const seqVal = Number(msg.seq || 0);
          const ackVal = Number(msg.ack || 0);

          if (ackVal > 0) {
            if (ackVal > clientState.highestServerSeqSuccessfullySent) {
              sendMockWsPacket(socket, 'protocol-error', { error: 'future sequence ack received' });
              return;
            } else if (ackVal >= clientState.lastServerSeqAcknowledgedByClient) {
              clientState.lastServerSeqAcknowledgedByClient = ackVal;
            }
          }

          if (versionVal !== 1) {
            sendMockWsPacket(socket, 'protocol-error', { error: 'unsupported protocol version' });
            return;
          }

          if (seqVal > 0) {
            if (seqVal === clientState.lastContiguousClientSeq + 1) {
              clientState.lastContiguousClientSeq = seqVal;
            } else if (seqVal <= clientState.lastContiguousClientSeq) {
              return;
            } else {
              sendMockWsPacket(socket, 'protocol-error', { error: 'sequence gap detected' });
              return;
            }
          }

          if (msg.type === 'hello') {
            if (seqVal !== 1) {
              sendMockWsPacket(socket, 'protocol-error', { error: 'hello must have seq 1' });
              return;
            }
            if (msg.utcMs !== undefined && msg.utcMs !== null) {
              if (!env.clockValid) {
                env.clockOffsetMs = Number(msg.utcMs) - Date.now();
                env.timezoneOffsetMinutes = Number(msg.timezoneOffsetMinutes || 0);
                env.timeZone = String(msg.timeZone || 'UTC');
                env.clockValid = true;
                mockStateRevision++;
              }
            }
            const sent = sendMockWsPacket(socket, 'snapshot', {
              state: mockNormalizedAuthoritativeState(),
            });
            if (sent) {
              clientState.handshakeComplete = true;
            }
          } else if (!clientState.handshakeComplete) {
            sendMockWsPacket(socket, 'protocol-error', { error: 'handshake incomplete; send hello first' });
          } else if (msg.type === 'resync') {
            sendMockWsPacket(socket, 'snapshot', {
              state: mockNormalizedAuthoritativeState(),
            });
          } else if (msg.type === 'log') {
            clientState.logSubscribed = msg.log === true || msg.subscribe?.log === true;
          } else if (msg.type === 'command') {
            const cmdId = String(msg.commandId || '');
            const action = String(msg.action || '');
            const auth = msg.authorization || {};
            const payloadJson = msg.payload === undefined ? '' : JSON.stringify(msg.payload);
            const payloadDigest = createHash('sha256').update(`${action}\n${payloadJson}`).digest('hex');
            if (!/^[A-Za-z0-9._:-]{1,96}$/.test(cmdId) || !/^[A-Za-z0-9._-]{1,64}$/.test(action)) {
              sendMockCommandResponse(socket, 'commandAck', { commandId: cmdId, accepted: false, code: 'INVALID_COMMAND', message: 'commandId or action contains invalid characters or length' });
            } else if (Buffer.byteLength(payloadJson, 'utf8') > 4096) {
              sendMockCommandResponse(socket, 'commandAck', { commandId: cmdId, accepted: false, code: 'PAYLOAD_TOO_LARGE', message: 'Command payload exceeds 4096 bytes' });
            } else if (env.operator.claimRequired &&
                (!operatorActive() || !env.operator.socketCommandToken ||
                Number(auth.controlSessionEpoch) !== env.operator.controlSessionEpoch ||
                String(auth.socketCommandToken) !== env.operator.socketCommandToken)) {
              sendMockCommandResponse(socket, 'commandAck', { commandId: cmdId, accepted: false, code: 'UNAUTHORIZED', message: 'Command authorization invalid or expired' });
            } else {
              // Authenticated WS activity refreshes the lease like the firmware's
              // wsCommandAuthorizationMatchesLocked, so live queries during a long
              // machine operation keep their session alive.
              env.operator.lastSeenAt = Date.now();
              const existing = wsCommandLedger.get(cmdId);
              if (existing) {
                if (existing.epoch !== env.operator.controlSessionEpoch ||
                    existing.action !== action || existing.payloadDigest !== payloadDigest) {
                  sendMockCommandResponse(socket, 'commandAck', { commandId: cmdId, accepted: false, code: 'IDEMPOTENCY_CONFLICT', message: 'commandId was already used with a different action or payload' });
                } else if (existing.completed) {
                  sendMockCommandResponse(socket, 'commandResult', { commandId: cmdId, ok: existing.ok, code: existing.code, message: existing.message });
                } else {
                  sendMockCommandResponse(socket, 'commandAck', { commandId: cmdId, accepted: true, inProgress: true, code: 'IN_PROGRESS', message: 'Command is still in progress' });
                }
              } else {
                if (env.config.deferWsCommandExecution === true && deferredWsCommands.length >= wsCommandQueueCapacity) {
                  sendMockCommandResponse(socket, 'commandAck', { commandId: cmdId, accepted: false, code: 'QUEUE_FULL', message: 'Command queue is full' });
                  continue;
                }
                const queued = { socket, commandId: cmdId, action, payload: msg.payload,
                  payloadDigest, epoch: env.operator.controlSessionEpoch };
                rememberWsLedger(cmdId, { epoch: env.operator.controlSessionEpoch, action, payloadDigest, completed: false, ok: false, code: '', message: '' });
                sendMockCommandResponse(socket, 'commandAck', { commandId: cmdId, accepted: true, code: 'ACCEPTED', message: 'Command accepted' });
                if (action === 'job.start') {
                  // ACK first, then cooperative admission: full validation plus the
                  // PREPARING transition, followed by delayed preparation.
                  handleMockJobStart(queued);
                } else if (machineActionNames.includes(action)) {
                  // Admit synchronously (payload/state conflicts reject now), then
                  // execute after machineOperationDelayMs like the firmware engine.
                  const admission = executeSharedJobOperation(action, msg.payload || {}, { validateOnly: true });
                  if (admission.ok) scheduleMockMachineOp(queued);
                  else completeMockWsCommandImmediateResult(queued, admission);
                } else if (env.config.deferWsCommandExecution === true) deferredWsCommands.push(queued);
                else completeMockWsCommand(queued);
              }
            }
          } else if (msg.type === 'commandQuery') {
            const queryId = String(msg.commandId || '');
            const auth = msg.authorization || {};
            if (!/^[A-Za-z0-9._:-]{1,96}$/.test(queryId)) {
              sendMockCommandResponse(socket, 'commandAck', { commandId: queryId, accepted: false, code: 'INVALID_COMMAND', message: 'Valid commandId is required' });
            } else if (env.operator.claimRequired &&
                (!operatorActive() || !env.operator.socketCommandToken ||
                Number(auth.controlSessionEpoch) !== env.operator.controlSessionEpoch ||
                String(auth.socketCommandToken) !== env.operator.socketCommandToken)) {
              sendMockCommandResponse(socket, 'commandAck', { commandId: queryId, accepted: false, code: 'UNAUTHORIZED', message: 'Command query authorization invalid or expired' });
            } else {
              env.operator.lastSeenAt = Date.now();
              const entry = wsCommandLedger.get(queryId);
              if (entry?.epoch === env.operator.controlSessionEpoch) {
              if (entry.completed) {
                  sendMockCommandResponse(socket, 'commandResult', { commandId: queryId, ok: entry.ok, code: entry.code, message: entry.message });
              } else {
                  sendMockCommandResponse(socket, 'commandAck', { commandId: queryId, accepted: true, inProgress: true, code: 'IN_PROGRESS', message: 'Command is still in progress' });
                }
              } else {
                sendMockCommandResponse(socket, 'commandAck', { commandId: queryId, accepted: false, code: 'INVALID_COMMAND', message: 'Command not found in this control session' });
              }
            }
          }
        } catch {
          sendMockCommandResponse(socket, 'commandAck', {
            commandId: '', accepted: false, code: 'INVALID_JSON', message: 'Malformed JSON message',
          });
        }
      }
    });

    socket.on('close', () => {
      wsClients.delete(socket);
      wsClientStates.delete(socket);
    });
    socket.on('error', () => {
      wsClients.delete(socket);
      wsClientStates.delete(socket);
    });
  });

  // HTTP commands and the asynchronous runner change the same state as WS
  // commands. Publish those changes even while the browser skips HTTP polling.
  // Diagnostic clocks alone must not create a new authoritative revision.
  function liveSliceSignature(name, slice) {
    if (name === 'job') {
      const { uptimeMs, ...stable } = slice;
      return JSON.stringify(stable);
    }
    if (name === 'controller') {
      const { lastSuccessfulResponseMs, ...communication } = slice.communication || {};
      return JSON.stringify({ ...slice, communication });
    }
    return JSON.stringify(slice);
  }

  const liveSliceNames = ['controller', 'machine', 'job', 'jog', 'control'];
  const initialState = mockNormalizedAuthoritativeState();
  const lastLiveSliceJson = Object.fromEntries(liveSliceNames.map((name) =>
    [name, liveSliceSignature(name, initialState[name])]));
  const mockSyncTimer = setInterval(() => {
    const now = Date.now();
    const state = mockNormalizedAuthoritativeState();
    const patch = {};
    for (const name of liveSliceNames) {
      if (liveSliceSignature(name, state[name]) !== lastLiveSliceJson[name]) {
        patch[name] = state[name];
      }
    }
    if (Object.keys(patch).length) broadcastMockPatch(patch);
    for (const socket of wsClients) {
      const cs = wsClientStates.get(socket);
      if (cs && cs.handshakeComplete && now - cs.lastOutboundAtMs >= 3000) {
        sendMockWsPacket(socket, 'sync');
      }
    }
  }, 1000);

  server.on('close', () => clearInterval(mockSyncTimer));

  function triggerStateSliceChange(sliceName, sliceData) {
    broadcastMockPatch({ [sliceName]: sliceData });
  }

  function appendMockLog(entryData = {}) {
    const id = env.marlinLog.nextId;
    const entry = {
      id,
      time: String(entryData.time || Date.now()),
      direction: entryData.direction || 'rx',
      priority: Boolean(entryData.priority),
      level: entryData.level || 'info',
      text: String(entryData.text || ''),
    };
    env.marlinLog.nextId = id + 1;
    env.marlinLog.entries.push(entry);
    if (env.marlinLog.entries.length > 32) env.marlinLog.entries.splice(0, env.marlinLog.entries.length - 32);
    if (entry.level === 'error' || entry.level === 'warning') env.marlinLog.lastCritical = entry.text;
    mockStateRevision += 1;
    const data = {
      entries: [entry],
      latestId: id,
      nextId: id + 1,
      lastCritical: env.marlinLog.lastCritical,
      dropped: Number(entryData.dropped || 0),
    };
    for (const socket of wsClients) {
      const cs = wsClientStates.get(socket);
      if (cs?.handshakeComplete && cs.logSubscribed && !socket.destroyed) {
        sendMockWsPacket(socket, 'event', { channel: 'log', data });
      }
    }
    return data;
  }

  let coalescingMode = false;
  let pendingCoalescedPatch = {};

  function coalesceStateChanges(fn) {
    coalescingMode = true;
    pendingCoalescedPatch = {};
    try {
      fn((sliceName, sliceData) => {
        pendingCoalescedPatch[sliceName] = sliceData;
      });
    } finally {
      coalescingMode = false;
    }
    if (Object.keys(pendingCoalescedPatch).length > 0) {
      mockStateRevision += 1;
      for (const socket of wsClients) {
        const cs = wsClientStates.get(socket);
        if (cs && cs.handshakeComplete && !socket.destroyed) {
          sendMockWsPacket(socket, 'patch', { patch: pendingCoalescedPatch });
        }
      }
      pendingCoalescedPatch = {};
    }
  }

  function listClientProtocolStates() {
    return Array.from(wsClients).map((socket, index) => {
      const cs = wsClientStates.get(socket);
      return {
        index,
        socket,
        connected: cs?.connected ?? false,
        handshakeComplete: cs?.handshakeComplete ?? false,
        nextServerSeq: cs?.nextServerSeq ?? 1,
        highestServerSeqSuccessfullySent: cs?.highestServerSeqSuccessfullySent ?? 0,
        lastServerSeqAcknowledgedByClient: cs?.lastServerSeqAcknowledgedByClient ?? 0,
        lastContiguousClientSeq: cs?.lastContiguousClientSeq ?? 0,
      };
    });
  }

  function simulateNextOutboundWriteFailure(clientIndex = 0) {
    const clients = Array.from(wsClients);
    if (clients[clientIndex]) {
      const cs = wsClientStates.get(clients[clientIndex]);
      if (cs) cs.failNextWrite = true;
    }
  }

  function triggerIdleSync() {
    for (const socket of wsClients) {
      const cs = wsClientStates.get(socket);
      if (cs && cs.handshakeComplete && !socket.destroyed) {
        sendMockWsPacket(socket, 'sync');
      }
    }
  }

  function getClientProtocolState(socket) {
    return wsClientStates.get(socket) ? { ...wsClientStates.get(socket) } : null;
  }

  function simulateOutboundWriteFailure(socket, fail = true) {
    const cs = wsClientStates.get(socket);
    if (cs) cs.simulateWriteFailure = Boolean(fail);
  }

  return {
    server,
    env,
    triggerStateSliceChange,
    appendMockLog,
    coalesceStateChanges,
    getClientProtocolState,
    listClientProtocolStates,
    simulateNextOutboundWriteFailure,
    simulateOutboundWriteFailure,
    flushDeferredWsCommands,
    cancelPendingMachineOps,
    pendingMachineOps,
    cancelPendingJobStart,
    triggerIdleSync,
    wsClients,
  };
}

export async function startMockServer(options = {}) {
  const instance = await createMockServer({ realisticTestMotionTiming: true, ...options });
  const port = Number(options.port ?? instance.env.config.port ?? 8080);
  const host = String(options.host ?? instance.env.config.host ?? '127.0.0.1');
  await new Promise((resolve, reject) => {
    instance.server.once('error', reject);
    instance.server.listen(port, host, resolve);
  });
  const actualPort = instance.server.address().port;
  console.log('CNC-ESP32 mock dev server');
  console.log(`UI: http://localhost:${actualPort}`);
  if (host === '0.0.0.0' || host === '::') {
    const addresses = Object.values(networkInterfaces()).flatMap((items) => items || [])
      .filter((item) => item.family === 'IPv4' && !item.internal)
      .map((item) => item.address)
      .filter((address, index, all) => all.indexOf(address) === index);
    for (const address of addresses) console.log(`LAN: http://${address}:${actualPort}`);
    console.log('LAN control requires the single-operator PIN lease; read-only views remain public.');
  }
  console.log(`Mock SD: ${path.relative(instance.env.projectRoot, instance.env.sd.rootPath)}`);
  console.log('Mode: DEV MOCK - NO REAL MACHINE');
  return { ...instance, port: actualPort, host };
}

if (process.argv[1] && import.meta.url === pathToFileURL(path.resolve(process.argv[1])).href) {
  const controllerArg = process.argv.find((arg) => arg.startsWith('--controller='));
  const controllerType = controllerArg ? controllerArg.split('=')[1] : undefined;
  startMockServer(controllerType ? { controllerType } : {}).catch((error) => {
    console.error(error);
    process.exitCode = 1;
  });
}
