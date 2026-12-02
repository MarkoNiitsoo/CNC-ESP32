export const SUPPORTED_CONTROLLERS = ['marlin', 'grbl'];

export const DEFAULT_BAUDRATES = {
  marlin: 250000,
  grbl: 115200,
};

export const DEFAULT_CAPABILITIES = {
  marlin: {
    homing: true,
    absoluteMachineMove: true,
    positionReports: true,
    pause: true,
    resume: true,
    stop: true,
    feedOverride: true,
    arcs: true,
    toolChange: true,
    realtimeStatus: false,
    workCoordinateSystems: false,
    g92Offset: true,
    nativeProbe: true,
    eepromSettings: true,
    marlinMotionConfig: true,
    grblSettings: false,
    laserMode: false,
    alarmUnlock: false,
  },
  grbl: {
    homing: true,
    absoluteMachineMove: true,
    positionReports: true,
    pause: true,
    resume: true,
    stop: true,
    feedOverride: true,
    arcs: true,
    toolChange: true,
    realtimeStatus: true,
    workCoordinateSystems: true,
    g92Offset: true,
    nativeProbe: true,
    eepromSettings: true,
    marlinMotionConfig: false,
    grblSettings: true,
    laserMode: true,
    alarmUnlock: true,
  },
};

export function normalizeControllerType(value) {
  const normalized = String(value || '').trim().toLowerCase();
  if (normalized === 'grbl') return 'grbl';
  if (normalized === 'auto') return 'auto';
  return 'marlin';
}

export function normalizeControllerState(raw) {
  const src = raw && typeof raw === 'object' ? raw : {};
  const activeType = normalizeControllerType(src.activeType || src.type || 'marlin');
  const effectiveType = activeType === 'auto' ? 'marlin' : activeType;
  const baseCaps = DEFAULT_CAPABILITIES[effectiveType] || DEFAULT_CAPABILITIES.marlin;
  const rawCaps = src.capabilities && typeof src.capabilities === 'object' ? src.capabilities : {};

  const capabilities = {};
  for (const key of Object.keys(baseCaps)) {
    capabilities[key] = typeof rawCaps[key] === 'boolean' ? rawCaps[key] : baseCaps[key];
  }

  return {
    type: effectiveType,
    activeType: effectiveType,
    mode: String(src.mode || 'manual').toLowerCase() === 'auto' ? 'auto' : 'manual',
    selectedType: normalizeControllerType(src.selectedType || effectiveType),
    detectedType: String(src.detectedType || 'unknown').toLowerCase(),
    identity: String(src.identity || (effectiveType === 'grbl' ? 'Grbl 1.1h' : 'Marlin 2.1.1')),
    baudrate: Number(src.baudrate || DEFAULT_BAUDRATES[effectiveType] || 250000),
    configuredBaudrate: Number(src.configuredBaudrate || 0),
    connected: Boolean(src.connected),
    state: String(src.state || 'unknown'),
    motionState: String(src.motionState || 'unknown'),
    commandAcknowledged: Boolean(src.commandAcknowledged),
    motionComplete: src.motionComplete !== false,
    communication: src.communication || null,
    capabilities,
  };
}

export function hasCapability(controller, capabilityName) {
  if (!controller) return false;
  const norm = controller.capabilities ? controller : normalizeControllerState(controller);
  return Boolean(norm.capabilities && norm.capabilities[capabilityName]);
}

export function formatMotionStateLabel(controller) {
  const norm = normalizeControllerState(controller);
  switch (norm.motionState) {
    case 'idle':
      return 'Idle';
    case 'acknowledged_moving':
      return 'Moving (ACK)';
    case 'settling':
      return 'Settling';
    case 'hold':
      return 'Hold';
    case 'alarm':
      return 'Alarm';
    case 'homing':
      return 'Homing';
    case 'door':
      return 'Door';
    case 'check':
      return 'Check';
    default:
      return norm.motionComplete ? 'Idle' : 'Busy';
  }
}

export function getTerminalPresets(type) {
  const normalized = normalizeControllerType(type);
  if (normalized === 'grbl') {
    return [
      { value: '?', label: '? — Realtime Status' },
      { value: '$I', label: '$I — Build Info' },
      { value: '$$', label: '$$ — Settings' },
      { value: '$#', label: '$# — Work Coordinates' },
      { value: '$G', label: '$G — Parser State' },
      { value: '$H', label: '$H — Home All' },
      { value: '$X', label: '$X — Unlock Alarm' },
      { value: 'G10 L20 P1 X0 Y0 Z0', label: 'G10 L20 P1 — Zero XYZ' },
      { value: 'M5', label: 'M5 — Spindle / Laser Off' },
    ];
  }
  return [
    { value: 'M114', label: 'M114 — Position' },
    { value: 'M119', label: 'M119 — Endstops' },
    { value: 'M115', label: 'M115 — Firmware Info' },
    { value: 'M400', label: 'M400 — Wait for Moves' },
    { value: 'M5', label: 'M5 — Spindle Off' },
    { value: 'G92 X0 Y0 Z0', label: 'G92 X0 Y0 Z0 — Zero XYZ' },
    { value: 'M503', label: 'M503 — Settings' },
    { value: 'M211', label: 'M211 — Soft Endstops' },
  ];
}

export function getControllerCapabilitiesSummary(capabilities) {
  const caps = capabilities && typeof capabilities === 'object' ? capabilities : DEFAULT_CAPABILITIES.marlin;
  const labels = [
    ['homing', 'Homing'],
    ['positionReports', 'Position Reports'],
    ['realtimeStatus', 'Realtime Status (?)'],
    ['workCoordinateSystems', 'WCS (G54–G59)'],
    ['g92Offset', 'G92 Offset'],
    ['nativeProbe', 'Native Probe (G38.2)'],
    ['pause', 'Pause'],
    ['resume', 'Resume'],
    ['feedOverride', 'Feed Override'],
    ['arcs', 'Arcs (G2/G3)'],
    ['marlinMotionConfig', 'Marlin M92/M203'],
    ['grblSettings', 'GRBL $$ Settings'],
    ['laserMode', 'Laser Mode ($32)'],
    ['alarmUnlock', 'Alarm Unlock ($X)'],
  ];
  return labels.map(([key, label]) => ({
    key,
    label,
    supported: Boolean(caps[key]),
  }));
}
