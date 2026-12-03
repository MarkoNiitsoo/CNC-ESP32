import { mkdtemp, rm } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import path from 'node:path';
import { afterEach, describe, expect, it } from 'vitest';
import { createMockServer } from '../../dev/mock-server.mjs';

const instances = [];

async function startServer(options = {}) {
  const root = await mkdtemp(path.join(tmpdir(), 'cnc-gpio-mock-'));
  const instance = await createMockServer({
    mockRoot: root,
    config: { lineDelayMs: 1, operatorLockEnabled: false, ...(options.config || {}) },
    ...options,
  });
  await new Promise((resolve) => instance.server.listen(0, '127.0.0.1', resolve));
  const base = `http://127.0.0.1:${instance.server.address().port}`;
  instances.push({ ...instance, root });
  return { ...instance, base };
}

afterEach(async () => {
  await Promise.all(instances.splice(0).map(async ({ server, root }) => {
    await new Promise((resolve) => server.close(resolve));
    await rm(root, { recursive: true, force: true });
  }));
});

describe('US-03 GPIO Management mock API', () => {
  it('returns default esp32cam board profile with reserved UART/SD pins and free GPIO13', async () => {
    const { base } = await startServer();
    const res = await fetch(`${base}/api/gpio`);
    const body = await res.json();
    expect(res.status).toBe(200);
    expect(body.ok).toBe(true);
    expect(body.boardProfile).toBe('esp32cam');
    const gpio1 = body.boardPins.find((p) => p.pin === 1);
    const gpio14 = body.boardPins.find((p) => p.pin === 14);
    const gpio13 = body.boardPins.find((p) => p.pin === 13);
    expect(gpio1.reserved).toBe(true);
    expect(gpio14.reserved).toBe(true);
    expect(gpio13.reserved).toBe(false);
    expect(gpio13.canInput).toBe(true);
    expect(gpio13.canOutput).toBe(true);
  });

  it('rejects reserved pins, direction mismatches, safety-critical safeDefault=true, and duplicates', async () => {
    const { base } = await startServer();

    const reservedRes = await fetch(`${base}/api/gpio/config`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({
        boardProfile: 'esp32cam',
        pins: [{ pin: 14, function: 'tool_power', mode: 'digital_output' }],
      }),
    });
    expect(reservedRes.status).toBe(400);

    const unsafePowerRes = await fetch(`${base}/api/gpio/config`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({
        boardProfile: 'esp32cam',
        pins: [{ pin: 13, function: 'tool_power', mode: 'digital_output', safeDefault: true }],
      }),
    });
    expect(unsafePowerRes.status).toBe(400);

    const dirMismatchRes = await fetch(`${base}/api/gpio/config`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({
        boardProfile: 'esp32cam',
        pins: [{ pin: 13, function: 'tool_setter', mode: 'digital_output' }],
      }),
    });
    expect(dirMismatchRes.status).toBe(400);

    const dupFnRes = await fetch(`${base}/api/gpio/config`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({
        boardProfile: 'esp32-devkit',
        pins: [
          { pin: 13, function: 'touch_plate', mode: 'digital_input' },
          { pin: 14, function: 'touch_plate', mode: 'digital_input' },
        ],
      }),
    });
    expect(dupFnRes.status).toBe(400);
  });

  it('persists config to /esp32-cnc/gpio.json and supports output test, PWM clamping, input simulation, and safe reset', async () => {
    const { base, env } = await startServer();

    const saveRes = await fetch(`${base}/api/gpio/config`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({
        boardProfile: 'esp32-devkit',
        pins: [
          { pin: 13, function: 'tool_setter', mode: 'digital_input', pull: 'pull_up', activeLow: true, debounceMs: 25 },
          { pin: 25, function: 'tool_power', mode: 'digital_output', activeLow: false, safeDefault: false },
          { pin: 26, function: 'work_light', mode: 'pwm_output', pwmFreqHz: 5000, pwmResolutionBits: 8, pwmSafeDuty: 0 },
          { pin: 34, function: 'tool_id', mode: 'analog_input', pull: 'none' },
        ],
      }),
    });
    expect(saveRes.status).toBe(200);
    const saved = await saveRes.json();
    expect(saved.boardProfile).toBe('esp32-devkit');
    expect(saved.pins).toHaveLength(4);

    const persisted = JSON.parse(await env.sd.readText('/esp32-cnc/gpio.json'));
    expect(persisted.boardProfile).toBe('esp32-devkit');
    expect(persisted.pins).toHaveLength(4);

    // Output test & PWM duty clamping
    const testOut = await fetch(`${base}/api/gpio/test`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ pin: 25, active: true }),
    });
    const outData = await testOut.json();
    expect(outData.pins.find((p) => p.pin === 25).state.outputLogical).toBe(true);

    const testPwm = await fetch(`${base}/api/gpio/test`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ pin: 26, active: true, pwmDuty: 999 }),
    });
    const pwmData = await testPwm.json();
    expect(pwmData.pins.find((p) => p.pin === 26).state.pwmDuty).toBe(255);

    // Input simulation with NC (activeLow) inversion
    const simIn = await fetch(`${base}/api/gpio/test`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ action: 'simulate-input', pin: 13, rawLevel: false }),
    });
    const inData = await simIn.json();
    expect(inData.pins.find((p) => p.pin === 13).state.logicalState).toBe(true);

    // Safe reset turns all outputs back to safeDefault / pwmSafeDuty
    const safeRes = await fetch(`${base}/api/gpio/safe`, { method: 'POST' });
    const safeData = await safeRes.json();
    expect(safeData.pins.find((p) => p.pin === 25).state.outputLogical).toBe(false);
    expect(safeData.pins.find((p) => p.pin === 26).state.outputLogical).toBe(false);
    expect(safeData.pins.find((p) => p.pin === 26).state.pwmDuty).toBe(0);
  });
});
