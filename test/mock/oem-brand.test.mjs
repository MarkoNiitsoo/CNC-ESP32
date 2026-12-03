import { afterEach, describe, expect, it } from 'vitest';
import { startMockServer } from '../../dev/mock-server.mjs';

const servers = [];

afterEach(async () => {
  while (servers.length) {
    const srv = servers.pop();
    if (srv?.server) {
      await new Promise((resolve) => srv.server.close(resolve));
    }
  }
});

describe('PYR-48 mock server /api/brand endpoint', () => {
  it('returns default brand when /esp32-cnc/brand.json is absent and loads SD brand.json when present', async () => {
    const srv = await startMockServer({ port: 0 });
    servers.push(srv);
    const baseUrl = `http://${srv.host}:${srv.port}`;

    const defRes = await fetch(`${baseUrl}/api/brand`);
    expect(defRes.status).toBe(200);
    const defBody = await defRes.json();
    expect(defBody.brandName).toBe('CNC-ESP32');
    expect(defBody.source).toBe('defaults');

    await srv.env.sd.writeText('/esp32-cnc/brand.json', JSON.stringify({
      vendorId: 'Nordic-Mill',
      brandName: 'NordicMill Control',
      accentColor: '#38bdf8',
      defaultApSsid: 'NordicMill-AP',
    }), { overwrite: true });

    const sdRes = await fetch(`${baseUrl}/api/brand`);
    expect(sdRes.status).toBe(200);
    const sdBody = await sdRes.json();
    expect(sdBody.vendorId).toBe('nordic-mill');
    expect(sdBody.brandName).toBe('NordicMill Control');
    expect(sdBody.accentColor).toBe('#38bdf8');
    expect(sdBody.defaultApSsid).toBe('NordicMill-AP');
    expect(sdBody.source).toBe('sd');
  });
});
