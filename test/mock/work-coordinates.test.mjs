import { mkdtemp, rm } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import path from 'node:path';
import { afterEach, describe, expect, it } from 'vitest';
import { createMockServer } from '../../dev/mock-server.mjs';

const instances = [];

async function startServer(options = {}) {
  const root = await mkdtemp(path.join(tmpdir(), 'cnc-wc-mock-'));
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

describe('US-02 Work Coordinate Management (GRBL & Marlin)', () => {
  it('supports G54-G59 WCS, G10 L2/L20, G92, Go to Work Zero, Named Work Areas, and reset invalidation on GRBL', async () => {
    const { base, env } = await startServer({ controllerType: 'grbl' });

    const homeRes = await fetch(`${base}/api/machine/home`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ axes: 'all' }),
    });
    expect(homeRes.status).toBe(200);

    // Switch to G55
    const wcsSel = await fetch(`${base}/api/wcs/select`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ wcs: 'G55' }),
    });
    expect(wcsSel.status).toBe(200);
    const wcsSelBody = await wcsSel.json();
    expect(wcsSelBody.activeWcs).toBe('G55');

    // Move machine to X100 Y50 Z10 and set coordinate via G10 L20 (current = X0 Y0 Z5)
    await fetch(`${base}/api/cmd`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ cmd: 'G0 X100 Y50 Z10' }),
    });
    const setCoord = await fetch(`${base}/api/work-zero/set-coordinate`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ x: 0, y: 0, z: 5, wcs: 'G55', method: 'g10_l20' }),
    });
    expect(setCoord.status).toBe(200);
    const setCoordBody = await setCoord.json();
    expect(setCoordBody.command).toBe('G10 L20 P2 X0.000 Y0.000 Z5.000');
    expect(setCoordBody.frame.work).toEqual({ x: 0, y: 0, z: 5 });

    // Read WCS table
    const wcsGet = await fetch(`${base}/api/wcs?refresh=1`);
    expect(wcsGet.status).toBe(200);
    const wcsData = await wcsGet.json();
    expect(wcsData.activeWcs).toBe('G55');
    expect(wcsData.supportsWcs).toBe(true);
    expect(wcsData.offsets.G55.x).toBe(100);
    expect(wcsData.offsets.G55.y).toBe(50);

    // Save Named Work Area
    const saveArea = await fetch(`${base}/api/work-areas`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ name: 'Jig A', wcs: 'G55', notes: 'Corner jig' }),
    });
    expect(saveArea.status).toBe(200);
    const saved = await saveArea.json();
    expect(saved.area.trust.trusted).toBe(true);
    const areaId = saved.area.id;

    // Go to Work Zero (XY)
    const gotoRes = await fetch(`${base}/api/work-zero/goto`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ axes: 'xy', safeMove: true, safeZ: 20 }),
    });
    expect(gotoRes.status).toBe(200);
    expect(env.grbl.position.x).toBe(0);
    expect(env.grbl.position.y).toBe(0);

    // Simulate GRBL soft reset (\x18) -> invalidates frame and marks saved area untrusted
    await fetch(`${base}/api/cmd`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ cmd: '\x18' }),
    });
    const areasAfterReset = await (await fetch(`${base}/api/work-areas`)).json();
    expect(areasAfterReset.areas[0].trust.trusted).toBe(false);
    expect(areasAfterReset.areas[0].trust.status).toBe('controller_reset');

    // Unlock, re-home, and re-activate Named Work Area
    await fetch(`${base}/api/cmd`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ cmd: '$X' }),
    });
    await fetch(`${base}/api/machine/home`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ axes: 'all' }),
    });
    const activateRes = await fetch(`${base}/api/work-areas/activate`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ id: areaId }),
    });
    expect(activateRes.status).toBe(200);
    const activated = await activateRes.json();
    expect(activated.activeWcs).toBe('G55');
    expect(activated.frame.workZeroMachine.x).toBe(100);

    // Delete Named Work Area
    const delRes = await fetch(`${base}/api/work-areas?id=${encodeURIComponent(areaId)}`, { method: 'DELETE' });
    expect(delRes.status).toBe(200);
  });

  it('uses G92 on Marlin and rejects non-G54 WCS', async () => {
    const { base } = await startServer({ controllerType: 'marlin' });

    await fetch(`${base}/api/machine/home`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ axes: 'all' }),
    });

    const badWcs = await fetch(`${base}/api/wcs/select`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ wcs: 'G55' }),
    });
    expect(badWcs.status).toBe(400);

    const setCoord = await fetch(`${base}/api/work-zero/set-coordinate`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ x: 12.5, y: -4, method: 'auto' }),
    });
    expect(setCoord.status).toBe(200);
    const body = await setCoord.json();
    expect(body.command).toBe('G92 X12.500 Y-4.000');
    expect(body.method).toBe('g92');
  });
});
