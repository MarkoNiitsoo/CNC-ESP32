import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import {
  DEFAULT_PROBE_CONFIG,
  PROBE_MODES,
  PROBE_SIGNAL_SOURCES,
  computeRepeatabilityStats,
  validateProbeConfig,
} from '../../www/lib/probe-config.js';

describe('US-04 UI Universal Probing module and panel', () => {
  it('exposes Native/External/Hybrid modes, signal sources, and validates multi-stage config', () => {
    expect(PROBE_MODES.map((m) => m.id)).toEqual(['native', 'external', 'hybrid']);
    expect(PROBE_SIGNAL_SOURCES.map((s) => s.id)).toEqual([
      'controller_probe',
      'touch_plate',
      'tool_setter',
      'custom_gpio',
    ]);
    expect(validateProbeConfig(DEFAULT_PROBE_CONFIG).ok).toBe(true);
    expect(validateProbeConfig({ ...DEFAULT_PROBE_CONFIG, mode: 'hybrid', hybridOutputPin: 0 }).ok).toBe(false);
    expect(validateProbeConfig({
      ...DEFAULT_PROBE_CONFIG,
      stages: [{ stepMm: 0.05, feedMmMin: 60, retractMm: 0.5 }, { stepMm: 0.5, feedMmMin: 120, retractMm: 1 }],
    }).ok).toBe(false);
  });

  it('computes repeatability statistics accurately', () => {
    const pass = computeRepeatabilityStats([10.00, 10.01, 9.995], 0.05);
    expect(pass.passed).toBe(true);
    expect(pass.spreadMm).toBeCloseTo(0.015, 4);

    const fail = computeRepeatabilityStats([10.0, 10.2], 0.05);
    expect(fail.passed).toBe(false);
  });

  it('renders #probe-settings-panel in www/index.html', () => {
    const html = readFileSync('www/index.html', 'utf8');
    expect(html).toContain('id="probe-settings-panel"');
    expect(html).toContain('id="probe-mode-select"');
    expect(html).toContain('id="probe-source-select"');
    expect(html).toContain('id="probe-run-btn"');
    expect(html).toContain('id="probe-repeatability-btn"');
  });
});
