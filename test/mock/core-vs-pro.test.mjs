import { afterEach, describe, expect, it } from 'vitest';
import { startMockServer } from '../../dev/mock-server.mjs';
import { generateLicenseKeypair, signLicenseKey } from '../../dev/license-crypto.mjs';

const servers = [];

afterEach(async () => {
  while (servers.length) {
    const srv = servers.pop();
    if (srv?.server) {
      await new Promise((resolve) => srv.server.close(resolve));
    }
  }
});

describe('PYR-5 Core mock server modules & license endpoints', () => {
  it('reports edition="core" and empty modules list from GET /api/modules', async () => {
    const srv = await startMockServer({ port: 0, mockUnlockAll: false });
    servers.push(srv);
    const baseUrl = `http://${srv.host}:${srv.port}`;

    const res = await fetch(`${baseUrl}/api/modules`);
    expect(res.status).toBe(200);
    const body = await res.json();
    expect(body.ok).toBe(true);
    expect(body.edition).toBe('core');
    expect(body.modules).toEqual([]);
    expect(Object.keys(body.bundles)).toEqual(['pro', 'cam-suite', 'tool-pro', 'automation-pro']);
  });

  it('activates, persists, and deletes offline ECDSA P-256 license keys via /api/license', async () => {
    const pair = generateLicenseKeypair();
    const srv = await startMockServer({
      port: 0,
      config: {
        mockUnlockAll: false,
        licensePublicKeyPem: pair.publicKeyPem,
      },
    });
    servers.push(srv);
    const baseUrl = `http://${srv.host}:${srv.port}`;

    const initial = await (await fetch(`${baseUrl}/api/license`)).json();
    expect(initial.valid).toBe(false);
    expect(initial.tier).toBe('free');

    const key = signLicenseKey(
      { deviceId: initial.deviceId, features: ['cam-suite'] },
      pair.privateKeyPem,
    );
    const postRes = await fetch(`${baseUrl}/api/license`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ key }),
    });
    expect(postRes.status).toBe(200);
    const postBody = await postRes.json();
    expect(postBody.valid).toBe(true);
    expect(postBody.features).toEqual(['cam-suite']);

    const delRes = await fetch(`${baseUrl}/api/license`, { method: 'DELETE' });
    expect(delRes.status).toBe(200);
    const delBody = await delRes.json();
    expect(delBody.valid).toBe(false);
  });
});
