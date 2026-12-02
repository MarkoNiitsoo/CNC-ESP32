import { mkdtemp, rm } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import path from 'node:path';
import { afterEach, describe, expect, it } from 'vitest';
import { MockGrbl } from '../../dev/mock-grbl.mjs';
import { createMockServer } from '../../dev/mock-server.mjs';

const instances = [];

async function startServer(options = {}) {
  const root = await mkdtemp(path.join(tmpdir(), 'cnc-mock-grbl-'));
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

describe('MockGrbl unit behavior', () => {
  it('supports $I, $$, $H, G10 L20, G54-G59, G38.2, and realtime ?/!/~/0x18', () => {
    const grbl = new MockGrbl({ simulateAsyncMotion: true });
    expect(grbl.execute('$I').response).toContain('[VER:1.1h');
    expect(grbl.execute('$$').response).toContain('$130=1625');

    expect(grbl.execute('$H').ok).toBe(true);
    expect(grbl.execute('G0 X10 Y20 Z5').ok).toBe(true);
    expect(grbl.motionComplete).toBe(false);
    expect(grbl.execute('?').response).toContain('<Run|MPos:10.000,20.000,5.000');

    expect(grbl.execute('G4 P0').ok).toBe(true);
    expect(grbl.motionComplete).toBe(true);
    expect(grbl.execute('?').response).toContain('<Idle|MPos:10.000,20.000,5.000');

    expect(grbl.execute('G10 L20 P1 X0 Y0 Z0').ok).toBe(true);
    expect(grbl.position).toEqual({ x: 0, y: 0, z: 0 });
    expect(grbl.wco).toEqual({ x: 10, y: 20, z: 5 });

    grbl.execute('!');
    expect(grbl.status).toBe('Hold:0');
    grbl.execute('~');
    expect(grbl.status).toBe('Idle');

    const prb = grbl.execute('G38.2 Z-10 F100');
    expect(prb.ok).toBe(true);
    expect(prb.response).toContain('[PRB:');

    grbl.execute('G0 X5');
    const reset = grbl.execute('\x18');
    expect(reset.response).toContain('Grbl 1.1h');
    expect(grbl.status).toBe('Alarm');
    expect(grbl.execute('G0 X0').ok).toBe(false);
    expect(grbl.execute('$X').ok).toBe(true);
    expect(grbl.status).toBe('Idle');
  });
});

describe('MockServer GRBL mode and Marlin<->GRBL live switching', () => {
  it('boots in GRBL mode and supports Home, Work Zero, Touch Plate, and /api/controller switching', async () => {
    const { base, env } = await startServer({ controllerType: 'grbl' });

    const ctrlRes = await fetch(`${base}/api/controller`);
    expect(ctrlRes.status).toBe(200);
    const ctrl = await ctrlRes.json();
    expect(ctrl.activeType).toBe('grbl');
    expect(ctrl.baudrate).toBe(115200);
    expect(ctrl.capabilities.grblSettings).toBe(true);
    expect(ctrl.capabilities.marlinMotionConfig).toBe(false);

    const homeRes = await fetch(`${base}/api/machine/home`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ axes: 'all' }),
    });
    expect(homeRes.status).toBe(200);
    const homeFrame = await homeRes.json();
    expect(homeFrame.trusted).toBe(true);
    expect(env.grbl.log.some((e) => e.text === '$H')).toBe(true);

    const moveRes = await fetch(`${base}/api/cmd`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ cmd: 'G0 X25 Y15 Z10' }),
    });
    expect(moveRes.status).toBe(200);

    const zeroRes = await fetch(`${base}/api/work-zero/set`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ axes: 'xyz' }),
    });
    expect(zeroRes.status).toBe(200);
    const zeroBody = await zeroRes.json();
    expect(zeroBody.frame.work).toEqual({ x: 0, y: 0, z: 0 });
    expect(env.grbl.log.some((e) => e.text === 'G10 L20 P1 X0 Y0 Z0')).toBe(true);

    const tcRes = await fetch(`${base}/api/tool-change/settings`, {
      method: 'PUT',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({
        handling: 'pause',
        parkMachineX: 0,
        parkMachineY: 0,
        parkMachineZ: 70,
        zZeroMethod: 'touchplate',
        touchPlateEnabled: true,
        touchPlateThickness: 15,
        touchPlateProbeDistance: 30,
        touchPlateProbeFeed: 100,
        touchPlateRetractDistance: 5,
      }),
    });
    expect(tcRes.status).toBe(200);

    const tpRes = await fetch(`${base}/api/work-zero/touch-plate`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({}),
    });
    expect(tpRes.status).toBe(200);
    const tpBody = await tpRes.json();
    expect(tpBody.ok).toBe(true);

    // Switch live from GRBL to Marlin
    const switchRes = await fetch(`${base}/api/controller`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ mode: 'manual', type: 'marlin', baudrate: 0 }),
    });
    expect(switchRes.status).toBe(200);
    const switched = await switchRes.json();
    expect(switched.activeType).toBe('marlin');
    expect(switched.baudrate).toBe(250000);
    expect(switched.capabilities.marlinMotionConfig).toBe(true);
    expect(switched.capabilities.grblSettings).toBe(false);

    const detectRes = await fetch(`${base}/api/controller/detect`, { method: 'POST' });
    expect(detectRes.status).toBe(200);
    const detected = await detectRes.json();
    expect(detected.detectedType).toBe('marlin');
  });
});
