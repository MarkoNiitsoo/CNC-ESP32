import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { BOARD_PROFILES, validatePinConfig } from '../../www/lib/gpio-config.js';

describe('US-14 CNC-ESP32 Expansion Board UI & documentation', () => {
  it('defines cnc-expansion-v1 board profile with opto inputs, protected outputs, buffered PWM, and analog sensing', () => {
    const profile = BOARD_PROFILES['cnc-expansion-v1'];
    expect(profile).toBeDefined();
    expect(profile.pins.find((p) => p.pin === 100)).toMatchObject({ canInput: true, canOutput: false });
    expect(profile.pins.find((p) => p.pin === 108)).toMatchObject({ canInput: false, canOutput: true });
    expect(profile.pins.find((p) => p.pin === 18)).toMatchObject({ canOutput: true, canPwm: true });
    expect(profile.pins.find((p) => p.pin === 4)).toMatchObject({ canAnalog: true });
    expect(profile.pins.find((p) => p.pin === 5)).toMatchObject({ canAnalog: true });
    expect(profile.pins.find((p) => p.pin === 6)).toMatchObject({ canAnalog: true });

    const invalid = validatePinConfig('cnc-expansion-v1', {
      pin: 100,
      mode: 'digital_output',
      function: 'dust_extraction',
    });
    expect(invalid.ok).toBe(false);

    const validPower = validatePinConfig('cnc-expansion-v1', {
      pin: 108,
      mode: 'digital_output',
      function: 'tool_power',
      safeDefault: false,
    });
    expect(validPower.ok).toBe(true);
  });

  it('exposes cnc-expansion-v1 option in www/index.html and documents all hardware stages', () => {
    const html = readFileSync(new URL('../../www/index.html', import.meta.url), 'utf8');
    expect(html).toContain('value="cnc-expansion-v1"');

    const spec = readFileSync(new URL('../../docs/hardware/cnc-esp32-expansion-board.md', import.meta.url), 'utf8');
    expect(spec).toContain('CNC-UTC-8');
    expect(spec).toContain('74AHCT125');
    expect(spec).toContain('MCP23017');
    expect(spec).toContain('INA219');
    expect(spec).toContain('ADS1115');
    expect(spec).toContain('Soft-Start');
    expect(spec).toContain('Bleeder');
    expect(spec).toContain('Hardware Safety Loop');
  });
});
