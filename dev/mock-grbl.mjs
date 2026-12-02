function formatNum(value) {
  const num = Number(value) || 0;
  return Number.isInteger(num) ? `${num}.000` : num.toFixed(3);
}

function parseAxisWords(line) {
  const words = {};
  const matches = line.matchAll(/([A-Z])\s*(-?\d+(?:\.\d+)?)/gi);
  for (const match of matches) {
    words[match[1].toUpperCase()] = Number(match[2]);
  }
  return words;
}

const WCS_NAMES = ['G54', 'G55', 'G56', 'G57', 'G58', 'G59'];

export class MockGrbl {
  constructor(config = {}) {
    this.machine = {
      xMin: config.machine?.xMin ?? 0,
      xMax: config.machine?.xMax ?? 1625,
      yMin: config.machine?.yMin ?? 0,
      yMax: config.machine?.yMax ?? 5800,
      zMin: config.machine?.zMin ?? -30,
      zMax: config.machine?.zMax ?? 120,
    };
    this.allowHoming = config.allowHoming ?? true;
    this.failCommands = new Set((config.failCommands ?? []).map((item) => item.toUpperCase()));
    this.stepsPerMm = { x: 80, y: 80, z: 400, ...(config.stepsPerMm ?? {}) };
    this.maxFeedrates = { x: 120, y: 120, z: 30, ...(config.maxFeedrates ?? {}) };
    this.accelerations = { x: 500, y: 500, z: 100, ...(config.accelerations ?? {}) };
    this.laserMode = config.laserMode ? 1 : 0;
    this.machinePosition = { x: 0, y: 0, z: 0 };
    this.wcsOffsets = {
      G54: { x: 0, y: 0, z: 0 },
      G55: { x: 0, y: 0, z: 0 },
      G56: { x: 0, y: 0, z: 0 },
      G57: { x: 0, y: 0, z: 0 },
      G58: { x: 0, y: 0, z: 0 },
      G59: { x: 0, y: 0, z: 0 },
    };
    this.activeWcs = 'G54';
    this.g92Offset = { x: 0, y: 0, z: 0 };
    this.lastProbe = { x: 0, y: 0, z: 0, success: false };
    this.units = 'mm';
    this.absolute = true;
    this.feed = 1200;
    this.spindleSpeed = 0;
    this.spindleOff = true;
    this.feedOverride = 100;
    this.status = 'Idle';
    this.commandAcknowledged = true;
    this.motionComplete = true;
    this.simulateAsyncMotion = Boolean(config.simulateAsyncMotion);
    this.lastCommand = null;
    this.log = [];
    this.simulateTimeout = Boolean(config.simulateTimeout);
    this.controllerResetDetected = false;
  }

  get wco() {
    const wcs = this.wcsOffsets[this.activeWcs] || { x: 0, y: 0, z: 0 };
    return {
      x: Number((wcs.x + this.g92Offset.x).toFixed(3)),
      y: Number((wcs.y + this.g92Offset.y).toFixed(3)),
      z: Number((wcs.z + this.g92Offset.z).toFixed(3)),
    };
  }

  get position() {
    const wco = this.wco;
    return {
      x: Number((this.machinePosition.x - wco.x).toFixed(3)),
      y: Number((this.machinePosition.y - wco.y).toFixed(3)),
      z: Number((this.machinePosition.z - wco.z).toFixed(3)),
    };
  }

  addLog(direction, text, options = {}) {
    this.log.push({
      direction,
      text,
      priority: Boolean(options.priority),
      timestamp: Date.now(),
    });
    if (this.log.length > 200) {
      this.log.splice(0, this.log.length - 200);
    }
  }

  formatStatusReport() {
    const wco = this.wco;
    const f = this.status === 'Run' || this.status === 'Jog' ? Math.round(this.feed) : 0;
    const s = this.spindleOff ? 0 : Math.round(this.spindleSpeed);
    return `<${this.status}|MPos:${formatNum(this.machinePosition.x)},${formatNum(this.machinePosition.y)},${formatNum(this.machinePosition.z)}|FS:${f},${s}|WCO:${formatNum(wco.x)},${formatNum(wco.y)},${formatNum(wco.z)}>`;
  }

  response(text, options = {}) {
    this.addLog('rx', text, options);
    return { ok: true, response: text };
  }

  error(code, message, options = {}) {
    const text = `error:${code} (${message})`;
    this.addLog('rx', text, options);
    return { ok: false, error: text, response: text, code };
  }

  execute(rawCommand, options = {}) {
    if (this.simulateTimeout && !options.ignoreSimulatedTimeout) {
      this.addLog('tx', String(rawCommand || '').trim() || rawCommand, options);
      return { ok: false, timeout: true, error: 'Controller did not respond within timeout.', response: '' };
    }

    if (rawCommand === '\x18' || rawCommand === '<SOFT_RESET>') {
      this.addLog('tx', '<SOFT_RESET>', options);
      const wasMoving = this.status === 'Run' || this.status === 'Home' || this.status === 'Jog';
      this.spindleOff = true;
      this.spindleSpeed = 0;
      this.g92Offset = { x: 0, y: 0, z: 0 };
      this.status = wasMoving ? 'Alarm' : 'Idle';
      this.motionComplete = !wasMoving;
      this.controllerResetDetected = true;
      return this.response("Grbl 1.1h ['$' for help]", options);
    }

    const command = String(rawCommand ?? '').trim();
    if (!command) {
      return this.error(1, 'Empty command', options);
    }

    this.lastCommand = command;
    this.addLog('tx', command, options);

    if (command === '?') {
      return this.response(this.formatStatusReport(), options);
    }
    if (command === '!') {
      this.status = 'Hold:0';
      this.motionComplete = false;
      return { ok: true, response: '' };
    }
    if (command === '~') {
      this.status = 'Idle';
      this.motionComplete = true;
      return { ok: true, response: '' };
    }

    const upper = command.toUpperCase();
    const head = upper.split(/\s+/)[0];
    if (this.failCommands.has(upper) || this.failCommands.has(head)) {
      return this.error(20, `Unsupported or failed command: ${command}`, options);
    }

    if (upper === '$I') {
      return this.response('[VER:1.1h.20190825:MOCK-GRBL]\n[OPT:V,15,128]\nok', options);
    }
    if (upper === '$$') {
      const lines = [
        '$0=10',
        '$1=25',
        `$32=${this.laserMode}`,
        `$100=${this.stepsPerMm.x}`,
        `$101=${this.stepsPerMm.y}`,
        `$102=${this.stepsPerMm.z}`,
        `$110=${Math.round(this.maxFeedrates.x * 60)}`,
        `$111=${Math.round(this.maxFeedrates.y * 60)}`,
        `$112=${Math.round(this.maxFeedrates.z * 60)}`,
        `$120=${this.accelerations.x}`,
        `$121=${this.accelerations.y}`,
        `$122=${this.accelerations.z}`,
        `$130=${this.machine.xMax}`,
        `$131=${this.machine.yMax}`,
        `$132=${this.machine.zMax}`,
        'ok',
      ];
      return this.response(lines.join('\n'), options);
    }
    const settingMatch = upper.match(/^\$(\d+)=(\d+(?:\.\d+)?)$/);
    if (settingMatch) {
      const id = Number(settingMatch[1]);
      const val = Number(settingMatch[2]);
      if (id === 32) this.laserMode = val ? 1 : 0;
      if (id === 100) this.stepsPerMm.x = val;
      if (id === 101) this.stepsPerMm.y = val;
      if (id === 102) this.stepsPerMm.z = val;
      if (id === 130) this.machine.xMax = val;
      if (id === 131) this.machine.yMax = val;
      if (id === 132) this.machine.zMax = val;
      return this.response('ok', options);
    }
    if (upper === '$#') {
      const lines = WCS_NAMES.map((w) => {
        const off = this.wcsOffsets[w];
        return `[${w}:${formatNum(off.x)},${formatNum(off.y)},${formatNum(off.z)}]`;
      });
      lines.push(`[G92:${formatNum(this.g92Offset.x)},${formatNum(this.g92Offset.y)},${formatNum(this.g92Offset.z)}]`);
      lines.push(`[PRB:${formatNum(this.lastProbe.x)},${formatNum(this.lastProbe.y)},${formatNum(this.lastProbe.z)}:${this.lastProbe.success ? 1 : 0}]`);
      lines.push('ok');
      return this.response(lines.join('\n'), options);
    }
    if (upper === '$G') {
      const motion = this.absolute ? 'G90' : 'G91';
      const unit = this.units === 'inch' ? 'G20' : 'G21';
      return this.response(`[GC:G0 ${this.activeWcs} G17 ${unit} ${motion} G94 M${this.spindleOff ? 5 : 3} M9 T0 F${Math.round(this.feed)} S${Math.round(this.spindleSpeed)}]\nok`, options);
    }
    if (upper === '$X') {
      this.status = 'Idle';
      this.motionComplete = true;
      return this.response('[MSG:Caution: Unlocked]\nok', options);
    }
    if (upper === '$H') {
      if (!this.allowHoming) {
        this.status = 'Alarm';
        return this.error(8, 'Homing fail', options);
      }
      this.machinePosition = { x: 0, y: 0, z: 0 };
      this.status = 'Idle';
      this.commandAcknowledged = true;
      this.motionComplete = true;
      return this.response('ok', options);
    }

    if (this.status === 'Alarm') {
      return this.error(9, 'G-code locked out during alarm or jog state', options);
    }

    if (upper === 'M5') {
      this.spindleOff = true;
      this.spindleSpeed = 0;
      return this.response('ok', options);
    }
    if (upper.startsWith('M3') || upper.startsWith('M4')) {
      const words = parseAxisWords(upper);
      this.spindleOff = false;
      this.spindleSpeed = words.S ?? 1000;
      return this.response('ok', options);
    }
    if (upper === 'G20') {
      this.units = 'inch';
      return this.response('ok', options);
    }
    if (upper === 'G21') {
      this.units = 'mm';
      return this.response('ok', options);
    }
    if (upper === 'G90') {
      this.absolute = true;
      return this.response('ok', options);
    }
    if (upper === 'G91') {
      this.absolute = false;
      return this.response('ok', options);
    }
    if (upper === 'G17') {
      return this.response('ok', options);
    }
    if (WCS_NAMES.includes(upper)) {
      this.activeWcs = upper;
      return this.response('ok', options);
    }
    if (upper === 'G92.1') {
      this.g92Offset = { x: 0, y: 0, z: 0 };
      return this.response('ok', options);
    }
    if (upper.startsWith('G92')) {
      const words = parseAxisWords(upper);
      const wcs = this.wcsOffsets[this.activeWcs];
      if (words.X !== undefined) this.g92Offset.x = Number((this.machinePosition.x - wcs.x - words.X).toFixed(3));
      if (words.Y !== undefined) this.g92Offset.y = Number((this.machinePosition.y - wcs.y - words.Y).toFixed(3));
      if (words.Z !== undefined) this.g92Offset.z = Number((this.machinePosition.z - wcs.z - words.Z).toFixed(3));
      return this.response('ok', options);
    }
    if (upper.startsWith('G10')) {
      const words = parseAxisWords(upper);
      const pIdx = Math.max(1, Math.min(6, Math.round(words.P ?? 1)));
      const targetWcs = WCS_NAMES[pIdx - 1];
      if (words.L === 2) {
        if (words.X !== undefined) this.wcsOffsets[targetWcs].x = Number(words.X.toFixed(3));
        if (words.Y !== undefined) this.wcsOffsets[targetWcs].y = Number(words.Y.toFixed(3));
        if (words.Z !== undefined) this.wcsOffsets[targetWcs].z = Number(words.Z.toFixed(3));
        return this.response('ok', options);
      }
      if (words.L === 20) {
        if (words.X !== undefined) this.wcsOffsets[targetWcs].x = Number((this.machinePosition.x - this.g92Offset.x - words.X).toFixed(3));
        if (words.Y !== undefined) this.wcsOffsets[targetWcs].y = Number((this.machinePosition.y - this.g92Offset.y - words.Y).toFixed(3));
        if (words.Z !== undefined) this.wcsOffsets[targetWcs].z = Number((this.machinePosition.z - this.g92Offset.z - words.Z).toFixed(3));
        return this.response('ok', options);
      }
      return this.error(20, 'Unsupported G10 L mode', options);
    }
    if (upper.startsWith('G4')) {
      this.status = 'Idle';
      this.motionComplete = true;
      return this.response('ok', options);
    }
    if (upper.startsWith('G38.2')) {
      const words = parseAxisWords(upper);
      if (words.F !== undefined) this.feed = words.F;
      const targetDelta = words.Z ?? 0;
      const contactDelta = targetDelta < 0 ? Math.max(targetDelta, -1) : Math.min(targetDelta, 1);
      this.machinePosition.z = Number((this.machinePosition.z + contactDelta).toFixed(3));
      this.lastProbe = {
        x: this.machinePosition.x,
        y: this.machinePosition.y,
        z: this.machinePosition.z,
        success: true,
      };
      this.status = 'Idle';
      this.motionComplete = true;
      return this.response(`[PRB:${formatNum(this.lastProbe.x)},${formatNum(this.lastProbe.y)},${formatNum(this.lastProbe.z)}:1]\nok`, options);
    }

    const isMachineMove = upper.startsWith('G53');
    const moveBody = isMachineMove ? upper.replace(/^G53\s+/, '') : upper;
    if (moveBody.startsWith('G0') || moveBody.startsWith('G1') || moveBody.startsWith('$J=')) {
      const words = parseAxisWords(moveBody.replace(/^\$J=/, ''));
      if (words.F !== undefined) this.feed = words.F;
      const scale = this.units === 'inch' ? 25.4 : 1;
      const wco = this.wco;
      const useAbsolute = isMachineMove ? true : this.absolute;

      for (const axis of ['x', 'y', 'z']) {
        const key = axis.toUpperCase();
        if (words[key] === undefined) continue;
        const val = words[key] * scale;
        if (isMachineMove) {
          this.machinePosition[axis] = Number(val.toFixed(3));
        } else if (useAbsolute) {
          this.machinePosition[axis] = Number((wco[axis] + val).toFixed(3));
        } else {
          this.machinePosition[axis] = Number((this.machinePosition[axis] + val).toFixed(3));
        }
      }
      this.commandAcknowledged = true;
      if (this.simulateAsyncMotion) {
        this.status = moveBody.startsWith('$J=') ? 'Jog' : 'Run';
        this.motionComplete = false;
      } else {
        this.status = 'Idle';
        this.motionComplete = true;
      }
      return this.response('ok', options);
    }

    return this.response('ok', options);
  }
}
