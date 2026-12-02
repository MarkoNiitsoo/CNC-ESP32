import { describe, expect, it } from 'vitest';
import { readFile } from 'node:fs/promises';

const adapterHeader = await readFile(new URL('../../src/controller_adapter.h', import.meta.url), 'utf8');
const adapterCpp = await readFile(new URL('../../src/controller_adapter.cpp', import.meta.url), 'utf8');
const mainCpp = await readFile(new URL('../../src/main.cpp', import.meta.url), 'utf8');

describe('Firmware Controller Abstraction Layer (US-01)', () => {
  it('defines IControllerAdapter with all required unified methods and capabilities', () => {
    for (const method of [
      'getPosition(',
      'getStatus(',
      'setWorkZero(',
      'moveTo(',
      'moveRelative(',
      'waitForIdle(',
      'probe(',
      'stopSpindle(',
      'pause(',
      'resume(',
      'abort(',
    ]) {
      expect(adapterHeader).toContain(method);
    }
    expect(adapterHeader).toContain('class MarlinControllerAdapter');
    expect(adapterHeader).toContain('class GrblControllerAdapter');
    expect(adapterHeader).toContain('detectControllerTypeFromResponse');
    expect(adapterHeader).toContain('commandAcknowledged');
    expect(adapterHeader).toContain('motionComplete');
  });

  it('implements Marlin and GRBL protocol commands and status parsing', () => {
    expect(adapterCpp).toContain('G10 L20 P1');
    expect(adapterCpp).toContain('makeRealtimeCmd(\'?\')');
    expect(adapterCpp).toContain('makeRealtimeCmd(\'!\')');
    expect(adapterCpp).toContain('makeRealtimeCmd(\'~\')');
    expect(adapterCpp).toContain('makeRealtimeCmd(0x18)');
    expect(adapterCpp).toContain('G4 P0');
    expect(adapterCpp).toContain('M400');
    expect(adapterCpp).toContain('G38.2');
    expect(adapterCpp).toContain('firmware_name:marlin');
    expect(adapterCpp).toContain('[ver:');
  });

  it('integrates controller_adapter.h into main.cpp with /api/controller endpoints and preserved Serial.print invariant', () => {
    expect(mainCpp).toContain('#include "controller_adapter.h"');
    expect(mainCpp).toContain('httpRoute("/api/controller", HTTP_GET, handleControllerGet)');
    expect(mainCpp).toContain('operatorRoute("/api/controller", HTTP_POST, handleControllerPost)');
    expect(mainCpp).toContain('operatorRoute("/api/controller/detect", HTTP_POST, handleControllerDetect)');
    expect(mainCpp).toContain('writeControllerRealtimeByte(');
    expect(mainCpp).toContain('loadControllerConfig()');
    expect(mainCpp).toContain('\\"commandAcknowledged\\"');
    expect(mainCpp).toContain('\\"motionComplete\\"');
    const printMatches = mainCpp.match(/Serial\.print\s*\(/g) || [];
    expect(printMatches).toHaveLength(3);
  });
});
