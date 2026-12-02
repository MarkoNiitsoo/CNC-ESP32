import { describe, expect, it } from 'vitest';
import { readFile } from 'node:fs/promises';
import {
  WCS_SLOTS,
  buildWorkAreaSummary,
  evaluateWorkAreaTrust,
  normalizeWcsSlot,
  validateSetCoordinateInput,
} from '../../www/lib/work-coordinates.js';

const previewHtml = await readFile(new URL('../../www/preview.html', import.meta.url), 'utf8');
const previewJs = await readFile(new URL('../../www/preview.js', import.meta.url), 'utf8');
const machineBarJs = await readFile(new URL('../../www/machine-bar.js', import.meta.url), 'utf8');

describe('Work Coordinate Management UI & Helpers (US-02)', () => {
  it('validates WCS slots, coordinate input, and trust/staleness states', () => {
    expect(WCS_SLOTS).toEqual(['G54', 'G55', 'G56', 'G57', 'G58', 'G59']);
    expect(normalizeWcsSlot('p3')).toBe('G56');

    expect(validateSetCoordinateInput({ x: '', y: '', z: '' }).ok).toBe(false);
    expect(validateSetCoordinateInput({ x: 10, wcs: 'G55', controller: { type: 'marlin' } }).ok).toBe(false);
    expect(validateSetCoordinateInput({ x: 10, wcs: 'G55', method: 'g10_l20', controller: { type: 'grbl' } }).ok).toBe(true);

    const frame = {
      trusted: true,
      absoluteFromHome: true,
      homingEpoch: 2,
      homingSessionId: 'S2',
      bootSessionId: 'B1',
    };
    const area = {
      id: 'wa-1',
      name: 'Jig A',
      wcs: 'G55',
      method: 'g10_l20',
      machineX: 50,
      machineY: 40,
      machineZ: 0,
      homingEpoch: 2,
      homingSessionId: 'S2',
      bootSessionId: 'B1',
    };
    expect(evaluateWorkAreaTrust(area, frame, {}).status).toBe('trusted');
    expect(evaluateWorkAreaTrust(area, { ...frame, homingEpoch: 3 }, {}).status).toBe('homing_epoch_mismatch');
    expect(evaluateWorkAreaTrust(area, { ...frame, controllerResetDetected: true }, {}).status).toBe('controller_reset');

    const summary = buildWorkAreaSummary(area, frame, {});
    expect(summary.wcs).toBe('G55');
    expect(summary.coordsText).toContain('X 50.000');
  });

  it('wires #work-coordinates-panel and WCS/Named Work Areas into preview and machine-bar', () => {
    expect(previewHtml).toContain('id="work-coordinates-panel"');
    expect(previewHtml).toContain('data-wcs-select="G54"');
    expect(previewHtml).toContain('data-wcs-select="G59"');
    expect(previewHtml).toContain('id="wc-set-coord-form"');
    expect(previewHtml).toContain('id="wc-area-save-form"');
    expect(previewJs).toContain("from './lib/work-coordinates.js'");
    expect(previewJs).toContain('/api/wcs/select');
    expect(previewJs).toContain('/api/work-zero/set-coordinate');
    expect(previewJs).toContain('/api/work-areas/activate');
    expect(machineBarJs).toContain('STATE.frame?.activeWcs');
  });
});
