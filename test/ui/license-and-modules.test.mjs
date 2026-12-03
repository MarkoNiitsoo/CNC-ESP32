import { readFile } from 'node:fs/promises';
import { describe, expect, it } from 'vitest';
import {
  generateLicenseKeypair,
  normalizeChipId,
  signLicenseKey,
  verifyLicenseKey,
} from '../../dev/license-crypto.mjs';
import {
  PRO_ATOMIC_FEATURES,
  PRO_BUNDLES,
  expandLicenseFeatures,
  isModuleUnlocked,
  licenseGrantsFeature,
} from '../../www/lib/modules.js';

describe('Offline ECDSA P-256 licensing & Core registry v2', () => {
  it('signs and verifies device-bound CNC1 license keys', () => {
    const { publicKeyPem, privateKeyPem } = generateLicenseKeypair();
    const key = signLicenseKey(
      { deviceId: 'esp32-cnc-aabbccddeeff', features: ['pro'] },
      privateKeyPem,
    );

    const ok = verifyLicenseKey(key, 'esp32-cnc-aabbccddeeff', { publicKeyPem });
    expect(ok.valid).toBe(true);
    expect(ok.features).toEqual(['pro']);

    const wrongDevice = verifyLicenseKey(key, 'esp32-cnc-001122334455', { publicKeyPem });
    expect(wrongDevice.valid).toBe(false);

    // 48-bit chipId normalization + 1-year updates window (upd)
    expect(normalizeChipId('48:e7:29:a1:b2:c3')).toBe('48E729A1B2C3');
    const chipKey = signLicenseKey(
      { deviceId: '48:e7:29:a1:b2:c3', features: ['pro'], upd: '2027-12-03' },
      privateKeyPem,
    );
    const chipOk = verifyLicenseKey(chipKey, ['48E729A1B2C3', 'A1B2C3'], {
      publicKeyPem,
      firmwareBuildYmd: 20271203,
    });
    expect(chipOk.valid).toBe(true);
    expect(chipOk.updatesUntil).toBe(20271203);

    const newerBuild = verifyLicenseKey(chipKey, '48E729A1B2C3', {
      publicKeyPem,
      firmwareBuildYmd: 20271204,
    });
    expect(newerBuild.valid).toBe(false);
    expect(newerBuild.updateExpired).toBe(true);
  });

  it('rejects expired license keys', () => {
    const { publicKeyPem, privateKeyPem } = generateLicenseKeypair();
    const expiredKey = signLicenseKey(
      {
        deviceId: 'esp32-cnc-1234',
        features: ['cam-designer'],
        exp: 1577836800,
      },
      privateKeyPem,
    );

    const result = verifyLicenseKey(expiredKey, 'esp32-cnc-1234', {
      publicKeyPem,
      nowSec: 1796290000,
    });
    expect(result.valid).toBe(false);
  });

  it('expands bundle tokens and keeps Core registry.json free of Pro modules', async () => {
    const registry = JSON.parse(
      await readFile(new URL('../../www/modules/registry.json', import.meta.url), 'utf8'),
    );
    expect(registry.version).toBe(2);
    expect(registry.edition).toBe('core');
    expect(registry.modules).toEqual([]);
    expect(Object.keys(registry.bundles)).toEqual(['pro', 'cam-suite', 'tool-pro', 'automation-pro']);

    const camFeatures = expandLicenseFeatures(['cam-suite']);
    expect(camFeatures).toContain('cam-designer');
    expect(camFeatures).not.toContain('laser');

    const proFeatures = expandLicenseFeatures(['pro']);
    expect(proFeatures.length).toBe(PRO_ATOMIC_FEATURES.length);
    expect(PRO_BUNDLES['tool-pro']).toContain('laser');

    expect(licenseGrantsFeature({ valid: true, features: ['tool-pro'] }, 'laser')).toBe(true);
    expect(licenseGrantsFeature({ valid: true, features: ['tool-pro'] }, 'macros')).toBe(false);
    expect(isModuleUnlocked({ valid: false }, { id: 'core-test', tier: 'core' })).toBe(true);
    expect(isModuleUnlocked({ valid: false }, { id: 'laser', tier: 'pro' })).toBe(false);
  });
});
