import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const header = readFileSync('src/probe_engine.h', 'utf8');
const impl = readFileSync('src/probe_engine.cpp', 'utf8');
const mainCpp = readFileSync('src/main.cpp', 'utf8');

describe('US-04 firmware Universal Probing invariants', () => {
  it('defines Native, External, and Hybrid modes and multi-stage probing in ProbeEngine', () => {
    expect(header).toContain('class ProbeEngine');
    expect(impl).toContain('"native"');
    expect(impl).toContain('"external"');
    expect(impl).toContain('"hybrid"');
    expect(impl).toContain('0.5f');
    expect(impl).toContain('0.05f');
    expect(impl).toContain('0.01f');
    expect(impl).toContain('AlreadyTriggered');
    expect(impl).toContain('StuckTriggered');
    expect(impl).toContain('MaxTravelExceeded');
    expect(impl).toContain('CommError');
  });

  it('registers /api/probe endpoints and hooks cooperative probing and Stop abort in main.cpp', () => {
    expect(mainCpp).toContain('#include "probe_engine.h"');
    expect(mainCpp).toContain('httpRoute("/api/probe", HTTP_GET, handleProbeGet);');
    expect(mainCpp).toContain('operatorRoute("/api/probe/config", HTTP_POST, handleProbeConfigPost);');
    expect(mainCpp).toContain('operatorRoute("/api/probe/run", HTTP_POST, handleProbeRunPost);');
    expect(mainCpp).toContain('operatorRoute("/api/probe/abort", HTTP_POST, handleProbeAbortPost);');
    expect(mainCpp).toContain('operatorRoute("/api/probe/repeatability", HTTP_POST, handleProbeRepeatabilityPost);');
    expect(mainCpp).toContain('loadProbeConfig();');
    expect(mainCpp).toContain('processProbeEngine();');
    expect(mainCpp).toContain('syncHybridProbeOutput();');

    const stopIdx = mainCpp.indexOf('MachineOperationResult performJobStop() {');
    const stopBody = mainCpp.slice(stopIdx, stopIdx + 300);
    expect(stopBody).toContain('abortActiveProbe(');
  });
});
