import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import {
  TOUCH_PLATE_DEFAULTS,
  computeTouchPlateZero,
  formatTouchPlateResult,
  validateTouchPlateParams,
} from '../../www/lib/touch-plate.js';

describe('US-05 UI Movable Touch Plate module and Workbench controls', () => {
  it('validates thickness, feed, distance, retract, and probe mode', () => {
    expect(validateTouchPlateParams(TOUCH_PLATE_DEFAULTS).ok).toBe(true);
    expect(validateTouchPlateParams({ thicknessMm: 0.01 }).ok).toBe(false);
    expect(validateTouchPlateParams({ probeFeedMmMin: 2000 }).ok).toBe(false);
    expect(validateTouchPlateParams({ mode: 'invalid' }).ok).toBe(false);
  });

  it('computes workZeroMachineZ and retractTargetWorkZ and formats result summary', () => {
    const math = computeTouchPlateZero({
      contactMachineZ: 25.0,
      thicknessMm: 19.0,
      retractDistanceMm: 5.0,
    });
    expect(math.workZeroMachineZ).toBeCloseTo(6.0, 4);
    expect(math.retractTargetWorkZ).toBeCloseTo(24.0, 4);

    const text = formatTouchPlateResult({
      ok: true,
      probeMode: 'external',
      plateThicknessMm: 19.0,
      contactMachineZ: 25.0,
      workZeroMachineZ: 6.0,
      retractTargetZ: 24.0,
    });
    expect(text).toContain('external');
    expect(text).toContain('19.000');
    expect(text).toContain('24.000');
  });

  it('renders #movable-touch-plate-panel in www/preview.html', () => {
    const html = readFileSync('www/preview.html', 'utf8');
    expect(html).toContain('id="movable-touch-plate-panel"');
    expect(html).toContain('id="tp-thickness-input"');
    expect(html).toContain('id="tp-feed-input"');
    expect(html).toContain('id="tp-distance-input"');
    expect(html).toContain('id="tp-retract-input"');
    expect(html).toContain('id="tp-mode-select"');
    expect(html).toContain('id="tp-probe-z-btn"');
  });
});
