export const DEFAULT_TOOL_CHANGE_SETTINGS = Object.freeze({
  handling: 'pause',
  parkMachineX: 0,
  parkMachineY: 0,
  parkMachineZ: 70,
  zZeroMethod: 'manual',
  touchPlateEnabled: false,
  touchPlateThickness: 15,
  touchPlateProbeDistance: 30,
  touchPlateProbeFeed: 100,
  touchPlateRetractDistance: 3,
  safeOffCommands: '',
});

function finite(value, fallback) {
  const number = Number(value);
  return Number.isFinite(number) ? number : fallback;
}

export function normalizeSafeOffCommands(raw = '') {
  const parts = String(raw || '').split(/[;\r\n]+/);
  const cleaned = [];
  for (const part of parts) {
    const token = part.replace(/[^A-Za-z0-9 .+-]/g, '').replace(/\s+/g, ' ').trim();
    if (!token) continue;
    const candidate = cleaned.length ? `${cleaned.join('; ')}; ${token}` : token;
    if (candidate.length > 160) break;
    cleaned.push(token);
    if (cleaned.length >= 4) break;
  }
  return cleaned.join('; ');
}

export function normalizeToolChangeSettings(settings = {}) {
  const handling = settings.handling === 'park' ? 'park' : 'pause';
  const touchPlateEnabled = settings.touchPlateEnabled === true;
  const requestedZMethod = settings.zZeroMethod === 'touchplate' ? 'touchplate' : 'manual';
  return {
    handling,
    parkMachineX: finite(settings.parkMachineX, DEFAULT_TOOL_CHANGE_SETTINGS.parkMachineX),
    parkMachineY: finite(settings.parkMachineY, DEFAULT_TOOL_CHANGE_SETTINGS.parkMachineY),
    parkMachineZ: finite(settings.parkMachineZ, DEFAULT_TOOL_CHANGE_SETTINGS.parkMachineZ),
    zZeroMethod: requestedZMethod === 'touchplate' && touchPlateEnabled ? 'touchplate' : 'manual',
    touchPlateEnabled,
    touchPlateThickness: Math.max(0.01, finite(settings.touchPlateThickness, DEFAULT_TOOL_CHANGE_SETTINGS.touchPlateThickness)),
    touchPlateProbeDistance: Math.max(0.1, finite(settings.touchPlateProbeDistance, DEFAULT_TOOL_CHANGE_SETTINGS.touchPlateProbeDistance)),
    touchPlateProbeFeed: Math.max(1, finite(settings.touchPlateProbeFeed, DEFAULT_TOOL_CHANGE_SETTINGS.touchPlateProbeFeed)),
    touchPlateRetractDistance: Math.max(0.1, finite(settings.touchPlateRetractDistance, DEFAULT_TOOL_CHANGE_SETTINGS.touchPlateRetractDistance)),
    safeOffCommands: normalizeSafeOffCommands(settings.safeOffCommands),
  };
}

export function touchPlateAvailable(settings = {}) {
  return normalizeToolChangeSettings(settings).touchPlateEnabled;
}
