import { describe, expect, it } from 'vitest';
import { readFile } from 'node:fs/promises';
import {
  DEFAULT_BAUDRATES,
  formatMotionStateLabel,
  getControllerCapabilitiesSummary,
  getTerminalPresets,
  hasCapability,
  normalizeControllerState,
} from '../../www/lib/controller-adapter.js';

const indexHtml = await readFile(new URL('../../www/index.html', import.meta.url), 'utf8');
const appJs = await readFile(new URL('../../www/app.js', import.meta.url), 'utf8');
const machineBarJs = await readFile(new URL('../../www/machine-bar.js', import.meta.url), 'utf8');
const previewJs = await readFile(new URL('../../www/preview.js', import.meta.url), 'utf8');

describe('Controller Abstraction Frontend (US-01)', () => {
  it('normalizes Marlin and GRBL states, baudrates, and capabilities', () => {
    const marlin = normalizeControllerState({ type: 'marlin', motionState: 'idle' });
    expect(marlin.baudrate).toBe(DEFAULT_BAUDRATES.marlin);
    expect(hasCapability(marlin, 'marlinMotionConfig')).toBe(true);
    expect(hasCapability(marlin, 'grblSettings')).toBe(false);

    const grbl = normalizeControllerState({ type: 'grbl', motionState: 'acknowledged_moving' });
    expect(grbl.baudrate).toBe(DEFAULT_BAUDRATES.grbl);
    expect(hasCapability(grbl, 'grblSettings')).toBe(true);
    expect(hasCapability(grbl, 'marlinMotionConfig')).toBe(false);
    expect(hasCapability(grbl, 'realtimeStatus')).toBe(true);
    expect(hasCapability(grbl, 'alarmUnlock')).toBe(true);
    expect(formatMotionStateLabel(grbl)).toBe('Moving (ACK)');
  });

  it('provides controller-specific terminal presets and capability summaries', () => {
    const grblPresets = getTerminalPresets('grbl').map((p) => p.value);
    expect(grblPresets).toContain('?');
    expect(grblPresets).toContain('$H');
    expect(grblPresets).toContain('$X');
    expect(grblPresets).toContain('G10 L20 P1 X0 Y0 Z0');

    const marlinPresets = getTerminalPresets('marlin').map((p) => p.value);
    expect(marlinPresets).toContain('M114');
    expect(marlinPresets).toContain('M400');

    const summary = getControllerCapabilitiesSummary(normalizeControllerState({ type: 'grbl' }).capabilities);
    expect(summary.some((item) => item.key === 'workCoordinateSystems' && item.supported)).toBe(true);
    expect(summary.some((item) => item.key === 'marlinMotionConfig' && !item.supported)).toBe(true);
  });

  it('wires #controller-settings-panel and capability-aware controls across UI modules', () => {
    expect(indexHtml).toContain('id="controller-settings-panel"');
    expect(indexHtml).toContain('id="controller-type-select"');
    expect(indexHtml).toContain('id="controller-detect-btn"');
    expect(appJs).toContain('applyControllerCapabilitiesToSettings');
    expect(appJs).toContain('/api/controller/detect');
    expect(machineBarJs).toContain('applyControllerCapabilitiesToBar');
    expect(machineBarJs).toContain('mb-unlock-alarm');
    expect(previewJs).toContain("from './lib/controller-adapter.js'");
    expect(previewJs).toContain("const waitCmd = isGrbl ? 'G4 P0' : 'M400'");
  });
});
