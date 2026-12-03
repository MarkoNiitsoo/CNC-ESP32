import { existsSync, readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const mainCpp = readFileSync(new URL('../../src/main.cpp', import.meta.url), 'utf8');
const cncModuleH = readFileSync(new URL('../../src/cnc_module.h', import.meta.url), 'utf8');

describe('PYR-5 Core extension interface & public Core boundary', () => {
  it('defines ICncModule, CncModuleRegistry, and registerProModules hook in src/cnc_module.h', () => {
    expect(cncModuleH).toContain('class ICncModule');
    expect(cncModuleH).toContain('class CncModuleRegistry');
    expect(cncModuleH).toContain('registerProModules');
    expect(cncModuleH).toContain('cncLicenseFeaturesJsonGrants');
  });

  it('wires requireProFeature(), LICENSE_REQUIRED 403, /api/modules, chipIdFromMac(), and update window checks in src/main.cpp', () => {
    expect(mainCpp).toContain('#include "cnc_module.h"');
    expect(mainCpp).toContain('bool requireProFeature(const char *featureId)');
    expect(mainCpp).toContain('"LICENSE_REQUIRED"');
    expect(mainCpp).toContain('"/api/modules"');
    expect(mainCpp).toContain('registerProModules(cncModuleRegistry);');
    expect(mainCpp).toContain('cncModuleRegistry.dispatchLoop(millis());');
    expect(mainCpp).toContain('String chipIdFromMac()');
    expect(mainCpp).toContain('cncParseBuildDateYmd(__DATE__)');
    expect(mainCpp).toContain('cncLicenseUpdateWindowAllows(upd, buildYmd)');
  });

  it('keeps commercial Pro firmware & UI modules out of the public Core repository', () => {
    const forbiddenProPaths = [
      '../../src/tool_setter.h',
      '../../src/tool_power.h',
      '../../www/modules/cam-designer/cam.html',
      '../../www/bits.html',
      '../../www/scripts.html',
      '../../www/lib/cut-simulator.js',
      '../../tools/license-keygen.mjs',
    ];
    for (const rel of forbiddenProPaths) {
      expect(existsSync(new URL(rel, import.meta.url)), `${rel} must not exist in public Core`).toBe(false);
    }
  });
});
