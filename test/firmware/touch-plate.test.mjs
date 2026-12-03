import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const mainCpp = readFileSync('src/main.cpp', 'utf8');

describe('US-05 firmware Movable Touch Plate invariants', () => {
  it('supports Native, External, and Hybrid modes in handleTouchPlateZZero with active WCS and thickness compensation', () => {
    const startIdx = mainCpp.indexOf('void handleTouchPlateZZero()');
    const endIdx = mainCpp.indexOf('void handleGoToWorkZero()');
    const body = mainCpp.slice(startIdx, endIdx);

    expect(body).toContain('ProbeMode::External');
    expect(body).toContain('ProbeMode::Hybrid');
    expect(body).toContain('resolveTouchPlateInputPin()');
    expect(body).toContain('readTouchPlateSensorActive(tpPin)');
    expect(body).toContain('wcsSlotToPNumber(activeWcsSlot)');
    expect(body).toContain('contactMachineZ - thicknessMm');
    expect(body).toContain('thicknessMm + retractDistanceMm');
    expect(body).toContain('probeMode');
    expect(body).toContain('plateThicknessMm');
    expect(body).toContain('retractTargetZ');
  });
});
