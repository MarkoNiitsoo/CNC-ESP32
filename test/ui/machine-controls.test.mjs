import { readFile } from 'node:fs/promises';
import { describe, expect, it } from 'vitest';

const machineBar = (await readFile(new URL('../../www/machine-bar.js', import.meta.url), 'utf8')).replace(/\r\n/g, '\n');
const firmware = (await readFile(new URL('../../src/main.cpp', import.meta.url), 'utf8')).replace(/\r\n/g, '\n');
const styles = (await readFile(new URL('../../www/style.css', import.meta.url), 'utf8')).replace(/\r\n/g, '\n');
const preview = (await readFile(new URL('../../www/preview.js', import.meta.url), 'utf8')).replace(/\r\n/g, '\n');
const previewHtml = (await readFile(new URL('../../www/preview.html', import.meta.url), 'utf8')).replace(/\r\n/g, '\n');

describe('compact machine drawer', () => {
  it('keeps geometry left and the guided preparation workflow together on the right', () => {
    expect(previewHtml).toContain('<h2>Placement</h2>');
    expect(previewHtml).toContain('<h2>Prepare & Cut</h2>');
    expect(previewHtml).not.toContain('data-preview-tab-button="setup"');
    expect(previewHtml).not.toContain('data-preview-tab-button="dry-run"');
    expect(preview).toContain("workflowButton('Continue Without Homing'");
    expect(preview).toContain("workflowButton('Use Existing G54 Coordinates'");
    expect(preview).toContain("workflowButton('Run Bounds Check'");
    expect(preview).toContain("workflowButton('Repeat Bounds Check'");
    expect(preview).toContain("runFileProblem ? 'Update Run File' : 'Review Placement & Preflight'");
    expect(preview).toContain("workflowButton('Continue Without Check'");
  });

  it('persists Bounds and Aircut evidence immediately as one workflow decision', () => {
    expect(preview).toMatch(/lastBoundingBoxTraceStatus = 'complete';[\s\S]*await recordPhysicalVerification\('bounds'/);
    expect(preview).toMatch(/lastAircutStatus = 'complete';[\s\S]*await recordPhysicalVerification\('aircut'/);
    expect(preview).toMatch(/async function recordPhysicalVerification[\s\S]*ensureJobState\(\)[\s\S]*createVerificationDecision[\s\S]*await saveJobQuietly\(\)/);
  });

  it('uses one operator-facing Review and Start workflow with a one-time authorization', () => {
    expect(previewHtml).not.toContain('data-preview-tab-button="arm"');
    expect(previewHtml).toContain('data-preview-tab-button="run" data-icon="start">Start Cutting');
    expect(previewHtml).toContain('data-run-check="materialAndPathClear"');
    expect(previewHtml).toContain('data-run-check="toolAndZZeroVerified"');
    expect(previewHtml).toContain('data-run-check="spindleStateReady"');
    expect(previewHtml).not.toContain('data-run-check="toolAtWorkZero"');
    expect(preview).toMatch(/reviewAndStartJobRun[\s\S]*await startJobRun\(\)/);
    expect(preview).toContain("await requestStartGrant(");
    expect(preview).toContain("'/api/job/authorize-start'");
  });

  it('prevents mobile long-press selection on interactive buttons', () => {
    expect(styles).toMatch(/button,[\s\S]*?\[role="button"\][\s\S]*?user-select:\s*none;[\s\S]*?-webkit-user-select:\s*none;[\s\S]*?-webkit-touch-callout:\s*none;/);
  });

  it('sets Preview work zero through the firmware-owned frame transaction', async () => {
    const preview = (await readFile(new URL('../../www/preview.js', import.meta.url), 'utf8')).replace(/\r\n/g, '\n');
    const start = preview.indexOf('async function setWorkZeroWithCapture(');
    const end = preview.indexOf('function downloadJobJson()', start);
    const action = preview.slice(start, end);
    // The transport lives in machine-bar (WS-first + HTTP frame reconcile);
    // the recorder only accepts the CONFIRMED transaction.
    expect(action).toContain('data.confirmedBySocket !== true');
    expect(action).not.toContain("sendCmd('G92 X0 Y0 Z0')");
    expect(action).toContain('const machinePosition = frame?.workZeroMachine');
    expect(action).toContain('confirmedBySocket');
    expect(action).toContain('homingEpoch');
    expect(action).toContain("job.startMode = 'use_active_work_zero'");
    expect(action).toContain('startModeSelect.value = job.startMode');
  });

  it('restores the captured X/Y before restoring Z after bounding box trace', async () => {
    const preview = (await readFile(new URL('../../www/preview.js', import.meta.url), 'utf8')).replace(/\r\n/g, '\n');
    const sendStart = preview.indexOf('async function sendBoundingBoxTrace()');
    const sendEnd = preview.indexOf('async function sendAircutToolpath()', sendStart);
    const send = preview.slice(sendStart, sendEnd);
    expect(send).toContain('returnCapture = await captureM114()');
    expect(send).toContain('const startX = returnCapture?.position?.x');
    expect(send).toContain('!Number.isFinite(startX) || !Number.isFinite(startY) || !Number.isFinite(startZ)');
    expect(send).toContain('Current X/Y/Z could not be confirmed; Cut Bounds was not started.');
    expect(send).toContain("startTestMotionStream('bounds'");
    expect(send).toContain('Starting X/Y/Z restored.');
  });

  it('keeps the dry run operator UI minimal and mode-driven', () => {
    expect(previewHtml).toContain('id="send-dry-run"');
    expect(previewHtml).toContain('id="dry-run-aircut"');
    expect(previewHtml).not.toContain('id="stop-m5"');
    expect(previewHtml).not.toContain('Generate Bounding Box Commands');
    expect(previewHtml).not.toContain('Generate Aircut Commands');
    expect(previewHtml).not.toContain('Copy Commands');
    expect(previewHtml).not.toContain('Copy Aircut Commands');
    expect(preview).toContain("function sendSelectedDryRun()");
    expect(preview).toContain("return dryRunModeIsAircut() ? 'Send Aircut Toolpath' : 'Send Box Trace';");
    expect(preview).toContain("if (dryRunModeIsAircut()) await sendAircutToolpath();");
    expect(preview).toContain("Spindle/laser start commands are suppressed.");
    expect(preview).toContain('collapseRepeatedStepdownPasses(toolpathModel?.segments || parsed.segments)');
    expect(preview).toContain('repeated stepdown pass');
  });

  it('normalizes missing zero objects in accepted v3 job JSON before capture', async () => {
    const preview = (await readFile(new URL('../../www/preview.js', import.meta.url), 'utf8')).replace(/\r\n/g, '\n');
    expect(preview).toContain('function ensureZeroState(job)');
    expect(preview).toMatch(/function ensureJobState\(\)[\s\S]*?ensureZeroState\(jobState\)/);
    expect(preview).toMatch(/jobState = loaded;[\s\S]*?ensureZeroState\(jobState\)/);
    expect(preview).toMatch(/function applyLoadedJobState\(loaded\)[\s\S]*?ensureZeroState\(jobState\)/);
    expect(preview).toContain('beforeG92: normalizedCapture(workZero.beforeG92)');
    expect(preview).toContain('beforeG92Z: normalizedCapture(toolZero.beforeG92Z)');
  });

  it('keeps mock identity inside the compact state and XYZ row', () => {
    const stateStart = machineBar.indexOf('<button id="mb-toggle"');
    const stateEnd = machineBar.indexOf('</button>', stateStart);
    const stateMarkup = machineBar.slice(stateStart, stateEnd);
    expect(stateMarkup).toContain('id="mb-job-state"');
    expect(stateMarkup).toContain('id="mb-xyz"');
    expect(stateMarkup).toContain('id="mb-mock-badge"');
    expect(stateMarkup).not.toContain('DEV MOCK - NO REAL MACHINE</strong>');
  });

  it('makes hold-to-pause/resume and hold-to-stop the only primary job safety actions', () => {
    expect(machineBar).not.toContain('id="mb-drawer-pause-resume"');
    expect(machineBar).not.toContain('id="mb-drawer-stop"');
    expect(machineBar).not.toContain('id="mb-drawer-m5"');
    expect(machineBar).toContain("style.setProperty('--machine-bar-height'");
    expect(machineBar).toContain("const toolChangePending = paused && STATE.job?.toolChangePending === true");
    expect(machineBar).toContain("'PAUSED_INTACT'");
    expect(machineBar).toContain("'RECOVERY_REQUIRED'");
    expect(machineBar).toContain("'Review Recovery'");
    expect(machineBar).toContain('Hold to Stop with M410');
    expect(machineBar).not.toContain('id="mb-m5"');
    expect(previewHtml).toContain('cutter remains running');
    expect(machineBar).toContain('installCriticalHold');
    expect(machineBar).toMatch(/setTimeout\([\s\S]*?, 500\)/);
    const machineStop = machineBar.slice(machineBar.indexOf('async function stopJob()'), machineBar.indexOf('async function refreshPosition()'));
    expect(machineStop).not.toContain('confirm(');
    expect(machineStop).not.toContain("sendCmd('M5')");
    expect(machineStop).not.toContain("sendCmd('M400')");
    const previewStop = preview.slice(preview.indexOf('async function stopJobRun()'), preview.indexOf('async function markLatestRunStopped'));
    expect(previewStop).not.toContain('confirm(');
    expect(previewStop).not.toContain("sendCmdBestEffort('M5')");
    expect(previewStop).not.toContain("sendCmdBestEffort('M400')");
    expect(machineBar).toMatch(/frame\.positionValid === false[\s\S]*cnc-machine-frame/);
  });

  it('makes a runner communication loss visible without treating it as resumable', () => {
    expect(machineBar).toContain("STATE.job?.errorCode === 'COMMUNICATION_LOST' ? 'COMM LOST' : state");
    expect(preview).toContain("jobRunStatus?.errorCode === 'COMMUNICATION_LOST' ? 'COMMUNICATION LOST' : state");
    expect(preview).toContain('<dt>Last confirmed offset</dt>');
    expect(preview).toContain('<dt>Error code</dt>');
  });

  it('keeps feed presets, homing, terminal, and the joystick edge dock compact and present', () => {
    expect(machineBar).toMatch(/machine-feed-adjust[\s\S]*machine-feed-presets/);
    expect(machineBar).toMatch(/machine-homing-axis-row[\s\S]*machine-homing-action-row/);
    expect(machineBar).toMatch(/mb-terminal-select[\s\S]*mb-marlin-log/);
    expect(machineBar).toMatch(/machine-jog-dock[\s\S]*mb-jog-dock-toggle[\s\S]*mb-jog-settings-toggle[\s\S]*mb-jog-pad/);
    expect(machineBar).toMatch(/machine-jog-dock-settings[\s\S]*mb-jog-safe-z-output[\s\S]*mb-jog-xy-speed[\s\S]*mb-jog-z-speed/);
    expect(machineBar).toMatch(/mb-jog-center[\s\S]*mb-jog-knob/);
    expect(machineBar).toMatch(/mb-jog-z-slider[\s\S]*mb-jog-z-handle/);
    expect(machineBar).toContain('machine-jog-handle-label');
    expect(machineBar).toContain('>Jog</span>');
    expect(machineBar.indexOf('mb-jog-pad')).toBeLessThan(machineBar.indexOf('id="machine-drawer"'));
    expect(machineBar).toContain('if (!STATE.jogDockOpen) STATE.jogSettingsOpen = false');
    expect(machineBar).toContain('id="mb-jog-restore-z" class="machine-jog-restore-button" type="button" disabled');
    expect(machineBar).not.toContain('id="mb-jog-restore-z" type="checkbox"');
  });

  it('stops active jog on pointer release, cancel, blur, and visibility loss', () => {
    expect(machineBar).toContain("window.addEventListener('pointerup', end, true)");
    expect(machineBar).toContain("window.addEventListener('pointercancel', end, true)");
    expect(machineBar).toContain("pad?.addEventListener('lostpointercapture', end)");
    expect(machineBar).toContain("window.addEventListener('blur', () => stopJog(false, false)");
    expect(machineBar).toMatch(/document\.hidden[\s\S]*stopJog\(false, false\)/);
    expect(machineBar).toMatch(/async function stopJog[\s\S]*resetJoystickVisual\(\)[\s\S]*if \(!shouldStop\) return/);
    expect(machineBar).toContain("apiPost('/api/jog/stop', { emergency })");
    expect(machineBar).not.toContain("stopJog(false, true)");
    expect(machineBar).not.toContain("stopJog(false, event.type !== 'pointerup')");
    expect(machineBar).toMatch(/async function stopJog[\s\S]*waitForSocketSlice\([\s\S]*'jog'[\s\S]*'Jog stop'/);
    expect(machineBar).not.toMatch(/apiPost\('\/api\/jog\/stop'[\s\S]{0,100}STATE\.jog\s*=/);
    expect(styles).toMatch(/\.machine-jog-dock\s*\{[\s\S]*?z-index:\s*120;[\s\S]*?pointer-events:\s*none;/);
    expect(styles).toMatch(/\.machine-jog-dock-panel\s*\{[\s\S]*?pointer-events:\s*auto;/);
    expect(styles).toMatch(/\.machine-jog-handle\s*\{[\s\S]*?width:\s*28px;[\s\S]*?min-height:\s*74px;[\s\S]*?var\(--cnc-accent\) 68%/);
    expect(styles).toMatch(/\.machine-jog-z-slider[\s\S]*?-webkit-touch-callout:\s*none;/);
    expect(machineBar).toContain("zSlider?.addEventListener('contextmenu', (event) => event.preventDefault())");
  });

  it('locks eight draggable arrows to cardinal and diagonal jog vectors', () => {
    expect(machineBar.match(/<button class="machine-jog-direction"/g)).toHaveLength(8);
    expect(machineBar).toContain('function updateDirectionalVector(event, item)');
    expect(machineBar).toContain('const projectedRadius = pointerX * unitX - pointerY * unitY');
    expect(machineBar).toContain('x: unitX * speed, y: unitY * speed');
    expect(machineBar).toMatch(/data-direction-label="Y\+"[\s\S]*data-direction-label="X\+"[\s\S]*data-direction-label="Y-"[\s\S]*data-direction-label="X-"/);
    expect(machineBar).toContain("item.addEventListener('lostpointercapture', stopDirection)");
    expect(styles).toMatch(/\.machine-jog-direction\s*\{[\s\S]*touch-action:\s*none;/);
    expect(machineBar).toContain('function updateZSliderVector(event)');
    expect(machineBar).toContain('z: speed > 0 ? Math.sign(normalized) : 0, speed');
    expect(machineBar).toContain("zSlider?.addEventListener('lostpointercapture', stopZSlider)");
    expect(styles).toMatch(/\.machine-jog-settings-toggle\s*\{[\s\S]*z-index:\s*6;/);
  });

  it('keeps commanded jog animation separate from socket-authoritative position', () => {
    expect(machineBar).toContain('STATE.jogAnimationPosition = next');
    expect(machineBar).toContain("new CustomEvent('cnc-commanded-jog-position'");
    expect(machineBar).not.toContain("publishPosition('JOG_CMD')");
    expect(machineBar).not.toContain("publishPosition('M114')");
    expect(machineBar).toContain('commandedPositionCaptured !== true');
    expect(machineBar).toContain('x: Number(jog.commandedWorkX)');
    expect(machineBar).not.toContain('applyPredictedJogTick');
    expect(machineBar).not.toMatch(/setInterval\([\s\S]{0,180}pollPosition/);
    expect(machineBar).not.toContain('refreshJobStatus().then(() => pollPosition())');
    expect(machineBar).toContain("button('mb-m114', refreshPosition)");
    expect(machineBar).toContain("subscribe('machine'");
    expect(machineBar).toContain('applyMachineSlice(data)');
    expect(machineBar).toMatch(/async function home[\s\S]*apiPost\('\/api\/machine\/home'/);
    const update = machineBar.slice(machineBar.indexOf('async function sendJogUpdate()'), machineBar.indexOf('async function startJog'));
    expect(update).toContain('renderJogReadouts()');
    expect(update).not.toContain('render();');
    expect(update).not.toMatch(/STATE\.jog\s*=/);
    expect(machineBar).toMatch(/subscribe\('jog'[\s\S]{0,120}renderJogReadouts\(\)/);
    expect(machineBar).toMatch(/subscribe\('machine'[\s\S]{0,260}renderPositionReadouts\(\)/);
    expect(machineBar).toMatch(/function applyMachineSlice[\s\S]*machineFrameFromSlice\(data\)[\s\S]*applyFrame\(frame, 'MARLIN'\)/);
    expect(machineBar).toMatch(/subscribe\('log'[\s\S]{0,240}renderMarlinReadouts\(\)/);
    expect(machineBar).not.toContain("applyIcons?.(document.querySelector('.machine-shell'))");
    expect(machineBar).toContain("source !== 'MARLIN' || frame.revision !== previousRevision");
  });
});

describe('firmware-backed Go To Work Zero', () => {
  it('anchors machine coordinates to Home All counts instead of the previous G92 frame', () => {
    expect(firmware).toContain('parseM114Counts');
    expect(firmware).toContain('parseM92Steps');
    expect(firmware).toContain('machineFrame.absoluteFromHome = true');
    expect(firmware).toMatch(/countX - machineFrame\.homeCountX/);
    expect(firmware).toContain('homingSessionId');
    expect(preview).toContain('homingSessionId: zeroReference.homingSessionId');
  });
  const handler = firmware.slice(
    firmware.indexOf('void handleGoToWorkZero()'),
    firmware.indexOf('void handleRestoreWorkZero()')
  );

  it('allows only X, Y, or XY and blocks active job, jog, and OTA', () => {
    expect(handler).toMatch(/axes != "x" && axes != "y" && axes != "xy"/);
    expect(handler).toMatch(/otaActive[\s\S]*jobIsActive\(\)[\s\S]*jogIsActive\(\)/);
    expect(handler).toContain('if (!machineFrame.workZeroValid)');
    expect(handler).toContain('set it or restore one from history first');
    expect(machineBar).toContain("STATE.frame?.workZeroValid !== true");
    expect(machineBar).toContain('No active work zero. Set one or restore a saved zero from Prepare first.');
  });

  it('lifts before XY in safe mode and never sends G92, G28, M3, or M4', () => {
    expect(handler.indexOf('G0 Z')).toBeLessThan(handler.indexOf('String move = "G0"'));
    expect(handler).toContain('Z will remain at safe height after XY movement');
    expect(handler).not.toMatch(/sendChecked\("(?:G92|G28|M3|M4)(?:\s|")/);
    expect(handler).toContain('extractJsonFloat(body, "travelFeedMmMin", kDefaultTravelFeed)');
    expect(handler).toContain('String(travelFeedMmMin, 0)');
    expect(machineBar).toContain('travelFeedMmMin: Math.round(travelSpeedMmS * 60)');
  });
});

describe('firmware-owned coordinate frames', () => {
  it('owns homing and work-zero transitions in dedicated endpoints', () => {
    expect(firmware).toContain('httpRoute("/api/machine/frame", HTTP_GET, handleMachineFrame)');
    expect(firmware).toContain('operatorRoute("/api/machine/home", HTTP_POST, handleMachineHome)');
    expect(firmware).toContain('operatorRoute("/api/work-zero/set", HTTP_POST, handleSetWorkZero)');
    expect(machineBar).toContain("apiPost('/api/machine/home'");
    expect(machineBar).toContain("apiPost('/api/work-zero/set'");
  });

  it('sends homing and zero commands over WebSocket first with two-phase admission', () => {
    expect(machineBar).toContain("telemetry.beginCommand('machine.home'");
    expect(machineBar).toContain("telemetry.beginCommand('machine.setWorkZero'");
    expect(machineBar).toContain("telemetry.beginCommand('machine.setZZero'");
    // Admission and result are separate phases; HTTP fallback is gated on a
    // definite admission rejection only, never on a slow or lost result.
    expect(machineBar).toContain('await handle.accepted');
    expect(machineBar).toContain('wsCommandDefinitelyNotAccepted(admissionError)');
    expect(machineBar).toContain('settleMachineCommandResult(handle');
    expect((machineBar.match(/admissionTimeoutMs: 5000, resultTimeoutMs: 600000/g) || []).length).toBe(3);
    for (const route of ["apiPost('/api/machine/home'", "apiPost('/api/work-zero/set'", "apiPost('/api/work-zero/set-z'"]) {
      expect(machineBar).toContain(route);
    }
    expect(machineBar).toContain("genCommandId('machine-home')");
    expect(machineBar).toContain("genCommandId('machine-setworkzero')");
    expect(machineBar).toContain("genCommandId('machine-setzzero')");
    expect(machineBar).not.toContain('machine-home-${Date.now()}');
    expect(machineBar).not.toContain('timeoutMs: 130000');
  });

  it('never reapplies G92 from the normal Start Job preamble', () => {
    const preamble = firmware.slice(firmware.indexOf('bool runJobStartPreamble('), firmware.indexOf('void handleJobStatus()'));
    expect(preamble).not.toMatch(/G92/);
    expect(firmware).toContain('startMode must use an active homed or manually confirmed work frame');
    expect(preview).toContain("'use_manual_work_frame'");
    expect(previewHtml).not.toContain('value="apply_current_position_as_work_zero"');
  });

  it('runs Start Job preamble asynchronously before streaming file lines', () => {
    const preamble = firmware.slice(firmware.indexOf('bool runJobStartPreamble('), firmware.indexOf('void handleJobStatus()'));
    expect(preamble).toContain('appendPriorityCommand(command)');
    expect(firmware).toContain('jobStatus.state == JobRunnerState::Preparing');
    expect(firmware).toContain('start preamble complete: ');
    expect(preview).toContain('Command result uncertain due to network failure');
  });

  it('enables position autoreport and parses reports while a streamed command is active', () => {
    const preamble = firmware.slice(firmware.indexOf('bool runJobStartPreamble('), firmware.indexOf('void handleJobStatus()'));
    const runner = firmware.slice(firmware.indexOf('void processJobRunner() {'), firmware.indexOf('String htmlPage'));
    expect(preamble).toContain('appendPriorityCommand("M154 S1")');
    expect(machineBar).toContain('`M X ${fmtAxis(machine.x)}');
    expect(machineBar).toContain('STATE.frame.work = { ...STATE.position }');
    expect(machineBar).toContain('x: zero.x + STATE.position.x');
  });
});

describe('firmware-backed Safe Jog Z ceiling', () => {
  const startHandler = firmware.slice(firmware.indexOf('void handleJogStart()'), firmware.indexOf('void handleJogUpdate()'));
  const safeLift = firmware.slice(firmware.indexOf('bool prepareSafeJogLift()'), firmware.indexOf('void processJogRunner()'));

  it('validates the requested target dynamically and moves in native machine coordinates', () => {
    expect(firmware).toContain('constexpr float kMachineZMaxMm = 70.0f');
    expect(startHandler).toContain('jogStatus.safeLiftZ < machineZMin()');
    expect(startHandler).toContain('jogStatus.safeLiftZ > machineZMax()');
    expect(safeLift).toContain('G53 G0 Z');
    expect(safeLift).toContain('captureJogSafeLiftWorkZ()');
    expect(machineBar).toContain('function safeZBounds()');
    expect(machineBar).toContain('STATE.frame?.safeZ');
    expect(machineBar).toContain('Math.min(safeZBounds().max');
    expect(machineBar).toContain('safeWorkZToMachine(safeWorkZ)');
    expect(machineBar).toContain('max="70"');
  });

  it('decouples smooth 25 ms movement ticks from browser heartbeat timing', () => {
    const runner = firmware.slice(firmware.indexOf('void processJogRunner()'), firmware.indexOf('bool restoreJogZNow'));
    expect(firmware).toContain('constexpr uint32_t kJogTickIntervalMs = 25');
    expect(firmware).toContain('constexpr uint32_t kJogSegmentDurationMs = 40');
    expect(firmware).toContain('constexpr uint32_t kJogHorizonRefillMs = 40');
    expect(firmware).toContain('constexpr uint32_t kJogMaxHorizonMs = 80');
    expect(firmware).toContain('constexpr uint8_t kJogPlannerLookahead = 6');
    expect(firmware).toContain('constexpr float kJogVectorRampPerTick = 0.125f');
    expect(startHandler).toContain('sendJogCommandForResponse("G90", 300)');
    expect(startHandler).toContain('captureJogCommandedWorkPosition()');
    expect(runner).toContain('processJogResponses()');
    expect(runner).toContain('jogStatus.pendingMoveAcks >= kJogPlannerLookahead');
    expect(runner).toContain('const float segmentSeconds = kJogSegmentDurationMs / 1000.0f');
    expect(runner).toContain('jogStatus.queuedMotionHorizonMs > kJogHorizonRefillMs');
    expect(runner).toContain('jogStatus.queuedMotionHorizonMs + kJogSegmentDurationMs');
    expect(runner).toContain('String cmd = "G1"');
    expect(runner).toContain('jogStatus.commandedWorkX += dx');
    expect(runner).toContain('String(jogStatus.commandedWorkX, 3)');
    expect(runner).not.toContain('sendJogCommandForResponse("G91"');
    expect(runner).not.toContain('readMarlinResponseFor(60');
  });

  it('keeps absolute mode and invalidates targets on hard-stop paths', () => {
    const stop = firmware.slice(firmware.indexOf('void stopJogInternal'), firmware.indexOf('void setJogError'));
    const runner = firmware.slice(firmware.indexOf('void processJogRunner()'), firmware.indexOf('bool restoreJogZNow'));
    expect(stop).toContain('sendJogCommand("G90")');
    expect(stop).toContain('Normal pointer release');
    expect(stop).not.toContain('sendJogCommand("M400")');
    expect(stop).toContain('jogStatus.commandedPositionCaptured = false');
    // Motion grant: fresh updates license streamed motion; a stalled link
    // pauses jogging (the <=80 ms horizon drains) instead of firing M410, and
    // a vanished client enters a confirmed drain after 10 s, without quickstop.
    expect(runner).toContain('kJogMotionGrantMs');
    expect(runner).toContain('jog motion paused: no updates for ');
    expect(runner).toContain('kJogSessionResetMs');
    expect(runner).toContain('jog session reset: no updates for ');
    expect(runner).toContain('confirming motion completion');
    expect(runner).toContain('jog acknowledgement delayed; stopping new moves without quickstop');
    expect(runner).toContain('jogStatus.drain.nextCommand(jogStatus.pendingMoveAcks)');
    expect(runner).not.toContain('M410');
    const resetBlock = firmware.slice(firmware.indexOf('jog session reset: no updates for '), firmware.indexOf('bool restoreJogZNow'));
    expect(resetBlock).not.toContain('sendJogCommand("M410")');
  });

  it('offers an explicit labelled Restore Z action instead of timed automatic motion', () => {
    const restore = firmware.slice(firmware.indexOf('bool restoreJogZNow'), firmware.indexOf('String stripParenComments'));
    expect(firmware).toContain('operatorRoute("/api/jog/restore-z", HTTP_POST, handleJogRestoreZ)');
    expect(firmware).toContain('jogStatus.zRestoreAvailable = true');
    expect(firmware).not.toContain('processJogZRestore');
    expect(machineBar).toContain('`Restore Z ${formatRestoreZ(restoreTargetZ)} mm`');
    expect(machineBar).toContain("apiPost('/api/jog/restore-z')");
    expect(machineBar).toContain('Make sure the path below the tool is clear.');
    expect(restore).toContain('sendJogCommandForResponse("M400", 120000)');
    expect(restore).toContain("fabs(currentZ - jogStatus.safeLiftWorkZ) > 0.5f");
  });

  it('supports Smooth/Step jog mode (0.01/0.1/1/10 mm) and exact coordinate goto', () => {
    expect(firmware).toContain('operatorRoute("/api/jog/step", HTTP_POST, handleJogStep)');
    expect(firmware).toContain('operatorRoute("/api/jog/goto", HTTP_POST, handleJogGoto)');
    expect(machineBar).toContain('data-mb-jog-mode="smooth"');
    for (const step of ['0.01', '0.1', '1', '10']) {
      expect(machineBar).toContain(`data-mb-jog-step="${step}"`);
    }
    expect(machineBar).toContain("apiPost('/api/jog/step'");
    expect(machineBar).toContain("apiPost('/api/jog/goto'");
    expect(machineBar).toContain('id="mb-jog-z-wheel"');
    expect(machineBar).toContain('vibrateZWheel(28)');
    expect(machineBar).toContain('id="mb-jog-goto-form"');
    expect(machineBar).toContain('id="mb-jog-goto-x"');
    expect(machineBar).toContain('id="mb-jog-goto-y"');
    expect(machineBar).toContain('id="mb-jog-goto-z"');
  });
});

describe('browser control disabling', () => {
  it('uses one fail-closed guard with the real control selectors and explicit safety exceptions', () => {
    expect(machineBar).toContain('function ordinaryMachineControlBlocked()');
    expect(machineBar).toContain("if (!telemetry || telemetry.transportStatus !== 'synchronized') return true");
    expect(machineBar).toContain("return controllerCommunicationState() !== 'connected'");
    expect(machineBar).toContain("'#mb-home-x', '#mb-home-y', '#mb-home-z', '#mb-home-all'");
    // The drawer no longer carries Work Zero controls (single primary control
    // lives in the Preview Zero panel, gated by renderZeroGate).
    expect(machineBar).not.toContain('mb-set-work-zero');
    expect(machineBar).toContain("'#start-job', '#pause-job', '#resume-job'");
    expect(machineBar).toContain("'#feed-live-percent', '#feed-live-set'");
    expect(machineBar).toContain('function safetyStopDisabled(');
    expect(machineBar).toContain('if (!socketLiveStateSynchronized()) return false');
    expect(machineBar).toMatch(/setDisabled\([\s\S]{0,80}'mb-stop',[\s\S]{0,80}safetyStopDisabled\(state\)[\s\S]{0,80}safetyException: true/);
    expect(machineBar).not.toContain("transportStatus || 'synchronized'");
  });
});

describe('Phase 3B: WS command token lifecycle (source audit)', () => {
  it('applyLocalOperatorAuthorization calls setSocketCommandToken when controller + token present', () => {
    // Extract the function body.
    const start = machineBar.indexOf('function applyLocalOperatorAuthorization(');
    const end = machineBar.indexOf('\n  }', start) + 4;
    const fn = machineBar.slice(start, end);
    expect(fn).toContain('setSocketCommandToken(token, controlSessionEpoch)');
    expect(fn).toContain('revokeLocalOperatorControl(');
    // Token comes from data.socketCommandToken, never from STATE.operator.
    expect(fn).toContain('data?.socketCommandToken');
    expect(fn).toContain('controller && token');
    expect(fn).toContain('!controller');
  });

  it('applyLocalOperatorAuthorization guards setSocketCommandToken behind window.CncTelemetry?.', () => {
    const start = machineBar.indexOf('function applyLocalOperatorAuthorization(');
    const end = machineBar.indexOf('\n  }', start) + 4;
    const fn = machineBar.slice(start, end);
    // Must use optional chaining — CncTelemetry may not be loaded yet.
    expect(fn).toContain('window.CncTelemetry?.setSocketCommandToken');
    expect(machineBar).toContain('window.CncTelemetry?.revokeCommandAuthorization?.');
  });

  it('genCommandId generates a prefix-tagged unique string', () => {
    const start = machineBar.indexOf('function genCommandId(');
    const end = machineBar.indexOf('\n  }', start) + 4;
    const fn = machineBar.slice(start, end);
    expect(fn).toContain('crypto.randomUUID');
    // Falls back gracefully when crypto.randomUUID is unavailable.
    expect(fn).toContain('Math.random()');
    expect(fn).toContain('Date.now()');
    // Output is prefixed.
    expect(fn).toContain('`${prefix}-${rnd}`');
  });

  it('stopJob() dispatches redundant WS and HTTP Stop with canonical confirmation', () => {
    const start = machineBar.indexOf('async function stopJob()');
    const end = machineBar.indexOf('\n  }', start) + 4;
    const fn = machineBar.slice(start, end);
    // WS command is attempted when operator is controller.
    expect(fn).toContain("telemetry.command('safety.stop'");
    expect(fn).toContain("STATE.operator?.controller");
    // genCommandId used for idempotency.
    expect(fn).toContain("genCommandId('stop')");
    // HTTP path remains present and does not wait for WS settlement.
    expect(fn).toContain("criticalJobPost('/api/job/stop')");
    // WS path comes before HTTP path.
    expect(fn.indexOf("telemetry.command")).toBeLessThan(fn.indexOf("criticalJobPost"));
    expect(fn).toContain('const jobConfirmation = waitForSocketSlice');
    expect(fn).toContain('const stopConfirmation = jogActive');
    expect(fn).toContain("waitForSocketSlice('jog'");
    expect(fn).toContain('void Promise.resolve(');
    expect(fn).not.toContain('M5 was not sent');
    // Both request promises have rejection handlers; canonical state is authoritative.
    expect(fn).toContain('console.warn');
  });
});

describe('Phase 3 command fallback and canonical confirmation policy', () => {
  it('allows HTTP replay only when WebSocket non-acceptance is definite', () => {
    const start = machineBar.indexOf('function wsCommandDefinitelyNotAccepted(');
    const end = machineBar.indexOf('\n  }', start) + 4;
    const policy = new Function(`return (${machineBar.slice(start, end).trim()});`)();
    expect(policy({ definitelyNotAccepted: true, commandDisposition: 'not-sent' })).toBe(true);
    expect(policy({ definitelyNotAccepted: false, commandDisposition: 'accepted' })).toBe(false);
    expect(policy({ commandDisposition: 'outcome-unknown' })).toBe(false);
  });

  it('recovers ambiguous Pause, Resume, and feed outcomes by query without HTTP replay', () => {
    const recovery = machineBar.slice(machineBar.indexOf('async function recoverWsCommandOutcome('), machineBar.indexOf('async function setFeedOverride('));
    expect(recovery).toContain('telemetry.commandQuery(commandId');
    expect(recovery).not.toContain('apiPost(');
    for (const [name, endpoint] of [['setFeedOverride', '/api/job/feed-override'], ['pauseJob', '/api/job/pause'], ['resumeJob', '/api/job/resume']]) {
      const start = machineBar.indexOf(`async function ${name}(`);
      const next = machineBar.indexOf('\n  async function ', start + 1);
      const body = machineBar.slice(start, next);
      expect(body).toContain('acceptedOrUnknown');
      expect(body.indexOf('if (acceptedOrUnknown)')).toBeLessThan(body.indexOf(endpoint));
    }
  });

  it('keeps Stop fallback and confirms all migrated actions through canonical job slices', () => {
    expect(machineBar).toMatch(/pauseJob\(\)[\s\S]*PAUSING[\s\S]*PAUSED_INTACT/);
    expect(machineBar).toMatch(/resumeJob\(\)[\s\S]*RESUMING[\s\S]*RUNNING/);
    expect(machineBar).toMatch(/setFeedOverride\(percent\)[\s\S]*waitForFeedOverrideConfirmation/);
    const stop = machineBar.slice(machineBar.indexOf('async function stopJob()'), machineBar.indexOf('async function refreshPosition()'));
    expect(stop).toContain("criticalJobPost('/api/job/stop')");
    expect(stop).toContain("['STOPPING', 'STOPPED', 'RECOVERY_REQUIRED']");
    expect(stop).toContain("confirmedState === 'ERROR' && job?.errorCode === 'COMMUNICATION_LOST'");
    expect(stop.indexOf('const stopConfirmation = waitForSocketSlice')).toBeLessThan(stop.indexOf("telemetry.command('safety.stop'"));
  });

  it('requires terminal command-specific feed diagnostics before Machine Bar or Preview confirms', () => {
    const machineFeed = machineBar.slice(
      machineBar.indexOf('function feedOverrideCommandCompleted('),
      machineBar.indexOf('async function sendCmd('),
    );
    expect(machineFeed).toContain('lastFeedOverrideCommand');
    expect(machineFeed).toContain('lastFeedOverrideResponse');
    expect(machineFeed).toContain('lastFeedOverrideError');
    expect(machineFeed).toContain('feedOverridePercent');
    expect(machineFeed).toContain('timeoutMs: 12000');

    const previewFeed = preview.slice(
      preview.indexOf('function feedOverrideCommandCompleted('),
      preview.indexOf('function updateJobRunPolling()'),
    );
    expect(previewFeed).toContain('lastFeedOverrideCommand');
    expect(previewFeed).toContain('lastFeedOverrideResponse');
    expect(previewFeed).toContain('lastFeedOverrideError');
    expect(previewFeed).toContain('timeoutMs: 12000');
    expect(previewFeed.indexOf('if (!feedOverrideCommandSucceeded(confirmed, value))')).toBeLessThan(
      previewFeed.indexOf('lastUsedPercent: Number(confirmed.feedOverridePercent)'),
    );
  });

  it('drives jog and goto animations purely from server-authoritative WS move events', () => {
    expect(preview).toContain("window.CncTelemetry?.subscribe('move', handleMoveTelemetry)");
    expect(preview).toContain('function handleMoveTelemetry(ev)');
    expect(preview).not.toContain('function animateJogMoveSequence(');
    expect(preview).not.toContain("addEventListener('cnc-jog-goto-start'");
    expect(machineBar).toContain("window.CncTelemetry?.subscribe('move', (ev) =>");
    expect(machineBar).not.toContain('dispatchJogMoveAnimation');
  });
});
