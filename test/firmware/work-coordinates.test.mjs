import { describe, expect, it } from 'vitest';
import { readFile } from 'node:fs/promises';

const wcHeader = await readFile(new URL('../../src/work_coordinates.h', import.meta.url), 'utf8');
const wcCpp = await readFile(new URL('../../src/work_coordinates.cpp', import.meta.url), 'utf8');
const mainCpp = await readFile(new URL('../../src/main.cpp', import.meta.url), 'utf8');

describe('Firmware Work Coordinate Management (US-02)', () => {
  it('defines G54-G59 WCS, G10 L2/L20, G92, $# parser, and trust evaluation in work_coordinates', () => {
    expect(wcHeader).toContain('enum class WcsSlot');
    expect(wcHeader).toContain('enum class WorkOffsetMethod');
    expect(wcHeader).toContain('enum class WorkCoordTrustStatus');
    expect(wcHeader).toContain('evaluateWorkCoordinateTrust');
    expect(wcCpp).toContain('G10 L%d P%u');
    expect(wcCpp).toContain('parseGrblParametersResponse');
    expect(wcCpp).toContain('responseIndicatesGrblReset');
  });

  it('wires /api/wcs, /api/work-zero/set-coordinate, and /api/work-areas* in main.cpp without breaking invariants', () => {
    expect(mainCpp).toContain('#include "work_coordinates.h"');
    expect(mainCpp).toContain('httpRoute("/api/wcs", HTTP_GET, handleWcsGet)');
    expect(mainCpp).toContain('operatorRoute("/api/wcs/select", HTTP_POST, handleWcsSelect)');
    expect(mainCpp).toContain('operatorRoute("/api/work-zero/set-coordinate", HTTP_POST, handleSetWorkCoordinate)');
    expect(mainCpp).toContain('httpRoute("/api/work-areas", HTTP_GET, handleWorkAreasList)');
    expect(mainCpp).toContain('operatorRoute("/api/work-areas", HTTP_POST, handleWorkAreasSave)');
    expect(mainCpp).toContain('operatorRoute("/api/work-areas", HTTP_DELETE, handleWorkAreasDelete)');
    expect(mainCpp).toContain('operatorRoute("/api/work-areas/activate", HTTP_POST, handleWorkAreasActivate)');
    expect(mainCpp).toContain('\\"activeWcs\\"');
    expect(mainCpp).toContain('\\"controllerResetDetected\\"');

    const printMatches = mainCpp.match(/Serial\.print\s*\(/g) || [];
    expect(printMatches).toHaveLength(3);
  });
});
