// Shared Universal Probing System (US-04) configuration, validation, and repeatability helpers.
// Mirrors src/probe_engine.cpp so browser UI and Node mock server stay aligned.

export const PROBE_MODES = [
  { id: 'native', label: 'Native Probe (Controller PROBE)' },
  { id: 'external', label: 'External Probe (ESP32 GPIO step-wise)' },
  { id: 'hybrid', label: 'Hybrid Probe (ESP32 -> Controller)' },
];

export const PROBE_SIGNAL_SOURCES = [
  { id: 'controller_probe', label: 'Controller Probe Input' },
  { id: 'touch_plate', label: 'Touch Plate (GPIO)' },
  { id: 'tool_setter', label: 'Tool Setter (GPIO)' },
  { id: 'custom_gpio', label: 'Custom GPIO Pin' },
];

export const DEFAULT_PROBE_STAGES = [
  { stepMm: 0.5, feedMmMin: 120, retractMm: 1.5 },
  { stepMm: 0.05, feedMmMin: 60, retractMm: 0.5 },
  { stepMm: 0.01, feedMmMin: 30, retractMm: 0.0 },
];

export const DEFAULT_PROBE_CONFIG = {
  mode: 'native',
  signalSource: 'controller_probe',
  customInputPin: 0,
  hybridOutputPin: 0,
  hybridOutputActiveLow: false,
  probeFeedMmMin: 100,
  retractFeedMmMin: 200,
  maxTravelMm: 30,
  retractMm: 2,
  releaseRetractMm: 1.5,
  repeatabilityToleranceMm: 0.05,
  stages: DEFAULT_PROBE_STAGES.map((s) => ({ ...s })),
};

export function validateProbeConfig(raw) {
  const cfg = { ...DEFAULT_PROBE_CONFIG, ...(raw || {}) };
  if (!PROBE_MODES.some((m) => m.id === cfg.mode)) {
    return { ok: false, error: 'Unsupported probe mode' };
  }
  if (!PROBE_SIGNAL_SOURCES.some((s) => s.id === cfg.signalSource)) {
    return { ok: false, error: 'Unsupported probe signalSource' };
  }
  if (cfg.probeFeedMmMin < 5 || cfg.probeFeedMmMin > 2000) {
    return { ok: false, error: 'probeFeedMmMin must be between 5 and 2000 mm/min' };
  }
  if (cfg.retractFeedMmMin < 10 || cfg.retractFeedMmMin > 3000) {
    return { ok: false, error: 'retractFeedMmMin must be between 10 and 3000 mm/min' };
  }
  if (cfg.maxTravelMm < 0.5 || cfg.maxTravelMm > 200) {
    return { ok: false, error: 'maxTravelMm must be between 0.5 and 200 mm' };
  }
  if (cfg.retractMm < 0.2 || cfg.retractMm > 50) {
    return { ok: false, error: 'retractMm must be between 0.2 and 50 mm' };
  }
  if (cfg.releaseRetractMm < 0.1 || cfg.releaseRetractMm > 20) {
    return { ok: false, error: 'releaseRetractMm must be between 0.1 and 20 mm' };
  }
  if (cfg.repeatabilityToleranceMm < 0.001 || cfg.repeatabilityToleranceMm > 2.0) {
    return { ok: false, error: 'repeatabilityToleranceMm must be between 0.001 and 2.0 mm' };
  }
  if (cfg.mode === 'hybrid' && Number(cfg.hybridOutputPin || 0) <= 0) {
    return { ok: false, error: 'Hybrid mode requires hybridOutputPin > 0' };
  }
  const stages = Array.isArray(cfg.stages) ? cfg.stages : [];
  if (stages.length < 1 || stages.length > 5) {
    return { ok: false, error: 'Probe stages count must be between 1 and 5' };
  }
  let prevStep = 100;
  for (const st of stages) {
    const stepMm = Number(st.stepMm);
    const feedMmMin = Number(st.feedMmMin);
    const retractMm = Number(st.retractMm ?? 0);
    if (!Number.isFinite(stepMm) || stepMm < 0.002 || stepMm > 5.0) {
      return { ok: false, error: 'Stage stepMm must be between 0.002 and 5.0 mm' };
    }
    if (stepMm > prevStep) {
      return { ok: false, error: 'Stage stepMm must be monotonic non-increasing' };
    }
    prevStep = stepMm;
    if (!Number.isFinite(feedMmMin) || feedMmMin < 5 || feedMmMin > 2000) {
      return { ok: false, error: 'Stage feedMmMin must be between 5 and 2000 mm/min' };
    }
    if (!Number.isFinite(retractMm) || retractMm < 0 || retractMm > 20) {
      return { ok: false, error: 'Stage retractMm must be between 0 and 20 mm' };
    }
  }
  return { ok: true, config: cfg };
}

export function computeRepeatabilityStats(samples, toleranceMm = 0.05) {
  if (!Array.isArray(samples) || samples.length === 0) {
    return { valid: false, passed: false, requestedRuns: 0, completedRuns: 0, samplesMm: [], errorMessage: 'No repeatability samples collected' };
  }
  const minMm = Math.min(...samples);
  const maxMm = Math.max(...samples);
  const meanMm = samples.reduce((a, b) => a + b, 0) / samples.length;
  const variance = samples.reduce((acc, v) => acc + (v - meanMm) ** 2, 0) / samples.length;
  const stdDevMm = Math.sqrt(variance);
  const spreadMm = maxMm - minMm;
  return {
    valid: true,
    passed: spreadMm <= toleranceMm,
    requestedRuns: samples.length,
    completedRuns: samples.length,
    samplesMm: samples,
    minMm,
    maxMm,
    meanMm,
    spreadMm,
    stdDevMm,
    toleranceMm,
  };
}

export function formatProbeError(code, fallbackMessage) {
  const map = {
    ALREADY_TRIGGERED: 'Probe sensor is already triggered before starting',
    STUCK_TRIGGERED: 'Probe remained triggered after retracting',
    MAX_TRAVEL_EXCEEDED: 'Max probe travel exceeded without contact',
    COMM_ERROR: 'Controller communication failed during probing',
    NO_GPIO_CONFIGURED: 'No GPIO input configured for External/Hybrid probe',
    ABORTED: 'Probe aborted',
    NATIVE_UNSUPPORTED: 'Active controller does not support native probing',
  };
  return map[code] || fallbackMessage || 'Probe error';
}
