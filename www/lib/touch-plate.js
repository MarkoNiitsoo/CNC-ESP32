// Shared Movable Touch Plate (US-05) validation, math, and formatting helpers.

export const TOUCH_PLATE_DEFAULTS = {
  thicknessMm: 19.0,
  probeFeedMmMin: 60,
  probeDistanceMm: 25,
  retractDistanceMm: 5,
  mode: 'auto',
};

export const TOUCH_PLATE_LIMITS = {
  thicknessMm: { min: 0.1, max: 100 },
  probeFeedMmMin: { min: 5, max: 1000 },
  probeDistanceMm: { min: 1, max: 150 },
  retractDistanceMm: { min: 0.5, max: 50 },
};

const VALID_MODES = ['auto', 'native', 'external', 'hybrid'];

export function validateTouchPlateParams(raw = {}) {
  const params = {
    thicknessMm: Number(raw.thicknessMm ?? TOUCH_PLATE_DEFAULTS.thicknessMm),
    probeFeedMmMin: Number(raw.probeFeedMmMin ?? TOUCH_PLATE_DEFAULTS.probeFeedMmMin),
    probeDistanceMm: Number(raw.probeDistanceMm ?? TOUCH_PLATE_DEFAULTS.probeDistanceMm),
    retractDistanceMm: Number(raw.retractDistanceMm ?? TOUCH_PLATE_DEFAULTS.retractDistanceMm),
    mode: String(raw.mode ?? TOUCH_PLATE_DEFAULTS.mode),
  };

  if (!VALID_MODES.includes(params.mode)) {
    return { ok: false, error: 'Unsupported touch-plate probe mode' };
  }
  for (const [key, bounds] of Object.entries(TOUCH_PLATE_LIMITS)) {
    const v = params[key];
    if (!Number.isFinite(v) || v < bounds.min || v > bounds.max) {
      return { ok: false, error: `${key} must be between ${bounds.min} and ${bounds.max}` };
    }
  }
  return { ok: true, params };
}

export function computeTouchPlateZero({ contactMachineZ, thicknessMm, retractDistanceMm }) {
  const contact = Number(contactMachineZ);
  const thickness = Number(thicknessMm);
  const retract = Number(retractDistanceMm);
  return {
    workZeroMachineZ: Number((contact - thickness).toFixed(4)),
    retractTargetWorkZ: Number((thickness + retract).toFixed(4)),
  };
}

export function formatTouchPlateResult(data) {
  if (!data || data.ok === false) {
    return data?.error || 'Touch-plate Z zero failed';
  }
  const mode = data.probeMode || 'native';
  const thickness = Number(data.plateThicknessMm ?? 0).toFixed(3);
  const contact = Number(data.contactMachineZ ?? 0).toFixed(3);
  const zeroZ = Number(data.workZeroMachineZ ?? 0).toFixed(3);
  const retractZ = Number(data.retractTargetZ ?? 0).toFixed(3);
  return `Touch-plate Z zero (${mode}) complete · plate=${thickness} mm · contact M=${contact} -> WZ0=${zeroZ} · retracted to Z=${retractZ} mm`;
}
