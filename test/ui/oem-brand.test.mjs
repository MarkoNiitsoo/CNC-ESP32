import { describe, expect, it } from 'vitest';
import {
  DEFAULT_BRAND,
  buildUpgradeUrl,
  isSafeHexColor,
  normalizeBrandConfig,
  sanitizeVendorId,
} from '../../www/lib/brand.js';

describe('PYR-48 OEM white-label brand.js helpers', () => {
  it('sanitizes vendorId and validates hex accentColor', () => {
    expect(sanitizeVendorId('Acme CNC!@# 2026')).toBe('acmecnc2026');
    expect(sanitizeVendorId('acme-cnc_v1')).toBe('acme-cnc_v1');
    expect(isSafeHexColor('#22d3ee')).toBe(true);
    expect(isSafeHexColor('#f0a')).toBe(true);
    expect(isSafeHexColor('javascript:alert(1)')).toBe(false);
  });

  it('normalizes brand config with safe defaults and builds OEM upgrade URL', () => {
    const brand = normalizeBrandConfig({
      vendorId: 'Acme-CNC',
      brandName: 'Acme Pendant',
      accentColor: '#ff8800',
      defaultApSsid: 'Acme-Setup',
      upgradeUrl: 'https://cnc.pyramiiditalu.eu/upgrade',
      source: 'sd',
    });
    expect(brand.vendorId).toBe('acme-cnc');
    expect(brand.brandName).toBe('Acme Pendant');
    expect(brand.accentColor).toBe('#ff8800');

    const url = buildUpgradeUrl(brand, '48E729A1B2C3', 'cam-designer');
    expect(url).toBe('https://cnc.pyramiiditalu.eu/upgrade?chip=48E729A1B2C3&vendor=acme-cnc&module=cam-designer');

    const defaultUrl = buildUpgradeUrl(DEFAULT_BRAND, '48E729A1B2C3');
    expect(defaultUrl).toBe('https://cnc.pyramiiditalu.eu/upgrade?chip=48E729A1B2C3');
  });
});
