import { mkdtemp, rm } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import path from 'node:path';
import { afterEach, describe, expect, it } from 'vitest';
import { createMockServer } from '../../dev/mock-server.mjs';

const instances = [];

async function startServer(options = {}) {
  const root = await mkdtemp(path.join(tmpdir(), 'cnc-tp-mock-'));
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

describe('US-05 Movable Touch Plate mock API', () => {
  it('probes Z in Native mode on GRBL with active WCS and plate thickness compensation', async () => {
    const { base, env } = await startServer({ config: { controllerType: 'grbl' } });
    await fetch(`${base}/api/machine/home`, { method: 'POST', body: '{}' });
    await fetch(`${base}/api/wcs/select`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ wcs: 'G55' }),
    });
    await fetch(`${base}/api/work-zero/set`, { method: 'POST', body: '{}' });

    const res = await fetch(`${base}/api/work-zero/touch-plate`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({
        thicknessMm: 15.5,
        probeFeedMmMin: 80,
        probeDistanceMm: 20,
        retractDistanceMm: 6,
        mode: 'native',
        forceEnable: true,
      }),
    });
    const body = await res.json();
    expect(res.status).toBe(200);
    expect(body.ok).toBe(true);
    expect(body.probeMode).toBe('native');
    expect(body.plateThicknessMm).toBeCloseTo(15.5, 3);
    expect(body.retractTargetZ).toBeCloseTo(21.5, 3);
    expect(body.workZeroMachineZ).toBeCloseTo(body.contactMachineZ - 15.5, 3);
    const wcsRes = await fetch(`${base}/api/wcs?refresh=1`);
    const wcsData = await wcsRes.json();
    expect(wcsData.activeWcs).toBe('G55');
    expect(Number.isFinite(wcsData.offsets.G55.z)).toBe(true);
  });

  it('supports External GPIO multi-stage touch-plate probing and rejects initial-triggered or missing GPIO', async () => {
    const { base } = await startServer();
    await fetch(`${base}/api/machine/home`, { method: 'POST', body: '{}' });
    await fetch(`${base}/api/work-zero/set`, { method: 'POST', body: '{}' });
    await fetch(`${base}/api/cmd`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ cmd: 'G0 Z-30' }),
    });

    // Missing GPIO -> 400
    const noGpioRes = await fetch(`${base}/api/work-zero/touch-plate`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ mode: 'external', forceEnable: true }),
    });
    expect(noGpioRes.status).toBe(400);

    // Configure GPIO13 as Touch Plate
    await fetch(`${base}/api/gpio/config`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({
        boardProfile: 'esp32cam',
        pins: [{ pin: 13, function: 'touch_plate', mode: 'digital_input', pull: 'pull_up', activeLow: true }],
      }),
    });

    // Initial triggered -> 409
    await fetch(`${base}/api/probe/simulate`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ alreadyTriggered: true }),
    });
    const trigRes = await fetch(`${base}/api/work-zero/touch-plate`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ mode: 'external', forceEnable: true }),
    });
    expect(trigRes.status).toBe(409);

    // Valid external touch-plate probe
    await fetch(`${base}/api/probe/simulate`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ alreadyTriggered: false, contactZ: -34.0 }),
    });
    const okRes = await fetch(`${base}/api/work-zero/touch-plate`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({
        thicknessMm: 19.0,
        probeFeedMmMin: 60,
        probeDistanceMm: 25,
        retractDistanceMm: 5,
        mode: 'external',
        forceEnable: true,
      }),
    });
    const okData = await okRes.json();
    expect(okData.error).toBeUndefined();
    expect(okRes.status).toBe(200);
    expect(okData.probeMode).toBe('external');
    expect(okData.stagesCompleted).toBe(3);
    expect(okData.retractTargetZ).toBeCloseTo(24.0, 3);
  });
});
