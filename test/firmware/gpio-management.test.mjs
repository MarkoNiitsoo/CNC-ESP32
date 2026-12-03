import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const header = readFileSync('src/gpio_manager.h', 'utf8');
const impl = readFileSync('src/gpio_manager.cpp', 'utf8');
const mainCpp = readFileSync('src/main.cpp', 'utf8');

describe('US-03 firmware GPIO invariants', () => {
  it('defines all 3 board profiles and all 13 required GPIO functions', () => {
    for (const profile of ['esp32cam', 'esp32-devkit', 'esp32-s3']) {
      expect(impl).toContain(`"${profile}"`);
    }
    for (const fn of [
      'tool_setter',
      'touch_plate',
      'tool_change_confirm',
      'tool_connected',
      'tool_id',
      'enclosure_status',
      'tool_power',
      'pwm_enable',
      'dust_extraction',
      'air_assist',
      'coolant',
      'work_light',
      'status_indicator',
    ]) {
      expect(impl).toContain(`"${fn}"`);
    }
    expect(header).toContain('class GpioManager');
  });

  it('registers /api/gpio endpoints and applies safe defaults on boot and performJobStop', () => {
    expect(mainCpp).toContain('#include "gpio_manager.h"');
    expect(mainCpp).toContain('httpRoute("/api/gpio", HTTP_GET, handleGpioGet);');
    expect(mainCpp).toContain('operatorRoute("/api/gpio/config", HTTP_POST, handleGpioConfigPost);');
    expect(mainCpp).toContain('operatorRoute("/api/gpio/test", HTTP_POST, handleGpioTestPost);');
    expect(mainCpp).toContain('operatorRoute("/api/gpio/safe", HTTP_POST, handleGpioSafePost);');
    expect(mainCpp).toContain('loadGpioConfig();');
    expect(mainCpp).toContain('pollGpioInputs();');

    const stopIdx = mainCpp.indexOf('MachineOperationResult performJobStop() {');
    const stopBody = mainCpp.slice(stopIdx, stopIdx + 300);
    expect(stopBody).toContain('applyAllGpioHardwareSafe();');
  });

  it('writes safe physical level before setting pinMode OUTPUT in applyGpioPinHardware', () => {
    const fnIdx = mainCpp.indexOf('void applyGpioPinHardware(');
    const fnBody = mainCpp.slice(fnIdx, fnIdx + 450);
    const writeIdx = fnBody.indexOf('digitalWrite(cfg.pin, level);');
    const modeIdx = fnBody.indexOf('pinMode(cfg.pin, OUTPUT);');
    expect(writeIdx).toBeGreaterThan(-1);
    expect(modeIdx).toBeGreaterThan(writeIdx);
  });
});
