import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import {
  BOARD_PROFILES,
  GPIO_FUNCTIONS,
  computePhysicalOutputLevel,
  findPinDescriptor,
  validatePinConfig,
  validatePinList,
} from '../../www/lib/gpio-config.js';

describe('US-03 UI GPIO module and settings panel', () => {
  it('exposes esp32cam, esp32-devkit, esp32-s3, and cnc-expansion-v1 profiles and all 13 functions', () => {
    expect(Object.keys(BOARD_PROFILES)).toEqual(['esp32cam', 'esp32-devkit', 'esp32-s3', 'cnc-expansion-v1']);
    expect(GPIO_FUNCTIONS.filter((f) => f.id !== 'none')).toHaveLength(13);
    expect(findPinDescriptor('esp32cam', 13)?.reserved).toBe(false);
    expect(findPinDescriptor('esp32cam', 1)?.reserved).toBe(true);
    expect(findPinDescriptor('esp32-devkit', 34)?.canOutput).toBe(false);
    expect(findPinDescriptor('esp32-devkit', 34)?.hasInternalPull).toBe(false);
  });

  it('validates pin capabilities, safety-critical outputs, and NO/NC physical level calculation', () => {
    expect(validatePinConfig('esp32cam', { pin: 14, mode: 'digital_output', function: 'coolant' }).ok).toBe(false);
    expect(validatePinConfig('esp32cam', { pin: 13, mode: 'digital_output', function: 'tool_power', safeDefault: true }).ok).toBe(false);
    expect(validatePinConfig('esp32cam', { pin: 13, mode: 'digital_output', function: 'tool_power', safeDefault: false }).ok).toBe(true);
    expect(validatePinList('esp32-devkit', [
      { pin: 13, mode: 'digital_input', function: 'tool_setter' },
      { pin: 13, mode: 'digital_input', function: 'touch_plate' },
    ]).ok).toBe(false);

    expect(computePhysicalOutputLevel({ activeLow: false }, true)).toBe(true);
    expect(computePhysicalOutputLevel({ activeLow: true }, true)).toBe(false);
    expect(computePhysicalOutputLevel({ activeLow: true }, false)).toBe(true);
  });

  it('renders #gpio-settings-panel in www/index.html', () => {
    const html = readFileSync('www/index.html', 'utf8');
    expect(html).toContain('id="gpio-settings-panel"');
    expect(html).toContain('id="gpio-board-select"');
    expect(html).toContain('id="gpio-pin-select"');
    expect(html).toContain('id="gpio-function-select"');
    expect(html).toContain('id="gpio-configured-list"');
    expect(html).toContain('id="gpio-safe-btn"');
  });
});
