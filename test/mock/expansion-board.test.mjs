import { mkdtemp, rm } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import path from 'node:path';
import { afterEach, describe, expect, it } from 'vitest';
import { createMockServer } from '../../dev/mock-server.mjs';

const instances = [];

async function startServer(options = {}) {
  const root = await mkdtemp(path.join(tmpdir(), 'cnc-exp-mock-'));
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

describe('US-14 CNC-ESP32 Expansion Board mock API', () => {
  it('switches to cnc-expansion-v1, validates isolated inputs & protected outputs, and rejects invalid direction', async () => {
    const { base } = await startServer();

    // Opto-isolated input 100 cannot be configured as digital_output
    const badRes = await fetch(`${base}/api/gpio/config`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({
        boardProfile: 'cnc-expansion-v1',
        pins: [{ pin: 100, mode: 'digital_output', function: 'dust_extraction' }],
      }),
    });
    expect(badRes.status).toBe(400);

    // Valid cnc-expansion-v1 configuration: isolated input 100, high-side power 108, buffered PWM 18
    const okRes = await fetch(`${base}/api/gpio/config`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({
        boardProfile: 'cnc-expansion-v1',
        pins: [
          { pin: 100, mode: 'digital_input', function: 'tool_setter', activeLow: true },
          { pin: 108, mode: 'digital_output', function: 'tool_power', safeDefault: false },
          { pin: 18, mode: 'pwm_output', function: 'pwm_enable', safeDefault: false },
        ],
      }),
    });
    expect(okRes.status).toBe(200);
    const data = await okRes.json();
    expect(data.boardProfile).toBe('cnc-expansion-v1');
    expect(data.pins).toHaveLength(3);
  });
});
