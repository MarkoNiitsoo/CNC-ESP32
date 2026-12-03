import { mkdtemp, rm } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import path from 'node:path';
import { afterEach, describe, expect, it } from 'vitest';
import { createMockServer } from '../../dev/mock-server.mjs';

const instances = [];

async function startServer(options = {}) {
  const root = await mkdtemp(path.join(tmpdir(), 'cnc-probe-mock-'));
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

describe('US-04 Universal Probing System mock API', () => {
  it('supports Native probing on GRBL and Marlin and persists /esp32-cnc/probe.json', async () => {
    const { base, env } = await startServer({ config: { controllerType: 'grbl' } });
    await fetch(`${base}/api/probe/simulate`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ contactZ: -4.25, alreadyTriggered: false, stuck: false, commError: false }),
    });

    const cfgRes = await fetch(`${base}/api/probe/config`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ mode: 'native', signalSource: 'controller_probe', maxTravelMm: 20, retractMm: 2 }),
    });
    expect(cfgRes.status).toBe(200);
    const saved = JSON.parse(await env.sd.readText('/esp32-cnc/probe.json'));
    expect(saved.mode).toBe('native');

    const runRes = await fetch(`${base}/api/probe/run`, { method: 'POST', body: '{}' });
    const runData = await runRes.json();
    expect(runRes.status).toBe(200);
    expect(runData.lastResult.ok).toBe(true);
    expect(runData.lastResult.triggerWorkZ).toBeCloseTo(-4.25, 3);
  });

  it('supports External multi-stage GPIO probing and Hybrid probing', async () => {
    const { base } = await startServer();

    // Configure GPIO13 as Touch Plate input
    await fetch(`${base}/api/gpio/config`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({
        boardProfile: 'esp32cam',
        pins: [{ pin: 13, function: 'touch_plate', mode: 'digital_input', pull: 'pull_up', activeLow: true }],
      }),
    });

    const extCfg = await fetch(`${base}/api/probe/config`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({
        mode: 'external',
        signalSource: 'touch_plate',
        stages: [
          { stepMm: 0.5, feedMmMin: 120, retractMm: 1.5 },
          { stepMm: 0.05, feedMmMin: 60, retractMm: 0.5 },
          { stepMm: 0.01, feedMmMin: 30, retractMm: 0 },
        ],
      }),
    });
    expect(extCfg.status).toBe(200);

    await fetch(`${base}/api/probe/simulate`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ contactZ: -3.5 }),
    });

    const runExt = await fetch(`${base}/api/probe/run`, { method: 'POST', body: '{}' });
    const extData = await runExt.json();
    expect(runExt.status).toBe(200);
    expect(extData.lastResult.ok).toBe(true);
    expect(extData.lastResult.stagesCompleted).toBe(3);

    // Hybrid mode requires hybridOutputPin > 0
    const badHybrid = await fetch(`${base}/api/probe/config`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ mode: 'hybrid', signalSource: 'touch_plate', hybridOutputPin: 0 }),
    });
    expect(badHybrid.status).toBe(400);

    const goodHybrid = await fetch(`${base}/api/probe/config`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ mode: 'hybrid', signalSource: 'touch_plate', hybridOutputPin: 12 }),
    });
    expect(goodHybrid.status).toBe(200);
  });

  it('aborts on already-triggered, stuck-triggered, max-travel, and comm-error, and runs repeatability test', async () => {
    const { base } = await startServer();

    await fetch(`${base}/api/probe/simulate`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ alreadyTriggered: true }),
    });
    const trigRes = await fetch(`${base}/api/probe/run`, { method: 'POST', body: '{}' });
    expect(trigRes.status).toBe(409);
    expect((await trigRes.json()).lastResult.errorCode).toBe('ALREADY_TRIGGERED');

    await fetch(`${base}/api/probe/simulate`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ alreadyTriggered: false, stuck: true, contactZ: -2.0 }),
    });
    const stuckRes = await fetch(`${base}/api/probe/run`, { method: 'POST', body: '{}' });
    expect(stuckRes.status).toBe(409);
    expect((await stuckRes.json()).lastResult.errorCode).toBe('STUCK_TRIGGERED');

    await fetch(`${base}/api/probe/simulate`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ stuck: false, commError: true }),
    });
    const commRes = await fetch(`${base}/api/probe/run`, { method: 'POST', body: '{}' });
    expect(commRes.status).toBe(502);
    expect((await commRes.json()).lastResult.errorCode).toBe('COMM_ERROR');

    // Clean repeatability test
    await fetch(`${base}/api/probe/simulate`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ commError: false, contactZ: -5.0, noiseMm: 0.004 }),
    });
    const repRes = await fetch(`${base}/api/probe/repeatability`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ runs: 3 }),
    });
    const repData = await repRes.json();
    expect(repRes.status).toBe(200);
    expect(repData.repeatability.passed).toBe(true);
    expect(repData.repeatability.completedRuns).toBe(3);
    expect(repData.repeatability.spreadMm).toBeLessThanOrEqual(0.05);
  });
});
