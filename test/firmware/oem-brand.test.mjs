import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const mainCpp = readFileSync(new URL('../../src/main.cpp', import.meta.url), 'utf8');
const licenseText = readFileSync(new URL('../../LICENSE', import.meta.url), 'utf8');

describe('PYR-48 OEM white-label firmware & dual-license contract', () => {
  it('loads /esp32-cnc/brand.json, exposes GET /api/brand, and applies defaultApSsid', () => {
    expect(mainCpp).toContain('struct BrandConfig');
    expect(mainCpp).toContain('"/esp32-cnc/brand.json"');
    expect(mainCpp).toContain('void loadBrandConfig()');
    expect(mainCpp).toContain('httpRoute("/api/brand", HTTP_GET, handleBrandGet);');
    expect(mainCpp).toContain('WiFi.softAP(brandConfig.defaultApSsid.c_str(), kSetupApPassword)');
  });

  it('provides GPLv3 community + Commercial OEM Partner dual-license in LICENSE', () => {
    expect(licenseText).toContain('GPL-3.0-or-later');
    expect(licenseText).toContain('Commercial OEM Partner License');
  });
});
