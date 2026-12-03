import crypto from 'node:crypto';

export const LICENSE_PREFIX = 'CNC1-';

export function base64UrlEncode(input) {
  const buf = Buffer.isBuffer(input) ? input : Buffer.from(input);
  return buf.toString('base64').replace(/\+/g, '-').replace(/\//g, '_').replace(/=+$/, '');
}

export function base64UrlDecode(str) {
  const s = String(str || '').trim();
  if (!/^[A-Za-z0-9\-_]+$/.test(s)) {
    throw new Error('Invalid base64url characters');
  }
  const padLen = (4 - (s.length % 4)) % 4;
  const b64 = s.replace(/-/g, '+').replace(/_/g, '/') + '='.repeat(padLen);
  return Buffer.from(b64, 'base64');
}

export function generateLicenseKeypair() {
  const { publicKey, privateKey } = crypto.generateKeyPairSync('ec', {
    namedCurve: 'prime256v1',
  });
  const privateKeyPem = privateKey.export({ type: 'pkcs8', format: 'pem' });
  const publicKeyPem = publicKey.export({ type: 'spki', format: 'pem' });
  const spkiDer = publicKey.export({ type: 'spki', format: 'der' });
  if (spkiDer.length < 65 || spkiDer[spkiDer.length - 65] !== 0x04) {
    throw new Error('Unexpected P-256 SPKI DER layout');
  }
  const uncompressedPublicKeyBytes = Uint8Array.from(spkiDer.subarray(spkiDer.length - 65));
  return {
    privateKeyPem,
    publicKeyPem,
    uncompressedPublicKeyBytes,
  };
}

export function signLicenseKey({ deviceId, features, exp } = {}, privateKeyPem) {
  const id = String(deviceId || '').trim().toUpperCase();
  if (!id) throw new Error('deviceId is required');
  if (!privateKeyPem) throw new Error('privateKeyPem is required');

  const f = Array.isArray(features)
    ? [...new Set(features.map((s) => String(s || '').trim()).filter(Boolean))]
    : [];
  if (!f.length) throw new Error('At least one feature is required');

  const payload = { id, f };
  if (exp !== undefined && exp !== null && exp !== '') {
    const expNum = Number(exp);
    if (!Number.isFinite(expNum) || expNum <= 0) {
      throw new Error('exp must be a positive epoch timestamp in seconds');
    }
    payload.exp = Math.floor(expNum);
  }

  const payloadJson = JSON.stringify(payload);
  const payloadB64 = base64UrlEncode(Buffer.from(payloadJson, 'utf8'));
  const sig64 = crypto.sign('sha256', Buffer.from(payloadB64, 'ascii'), {
    key: privateKeyPem,
    dsaEncoding: 'ieee-p1363',
  });
  if (sig64.length !== 64) {
    throw new Error(`Unexpected P-256 signature length: ${sig64.length}`);
  }
  return `${LICENSE_PREFIX}${payloadB64}.${base64UrlEncode(sig64)}`;
}

export function verifyLicenseKey(
  licenseKey,
  expectedDeviceId,
  { publicKeyPem, nowSec = Math.floor(Date.now() / 1000) } = {},
) {
  const raw = String(licenseKey || '').trim();
  if (!raw) {
    return { valid: false, error: 'License key is empty', tier: 'free', features: [], expiresAt: null };
  }
  if (!publicKeyPem) {
    return { valid: false, error: 'Public key is not configured', tier: 'free', features: [], expiresAt: null };
  }
  if (!raw.startsWith(LICENSE_PREFIX)) {
    return { valid: false, error: 'Invalid license prefix', tier: 'free', features: [], expiresAt: null };
  }

  const body = raw.slice(LICENSE_PREFIX.length);
  const dot = body.indexOf('.');
  if (dot <= 0 || dot !== body.lastIndexOf('.')) {
    return { valid: false, error: 'Malformed license key format', tier: 'free', features: [], expiresAt: null };
  }

  const payloadB64 = body.slice(0, dot);
  const sigB64 = body.slice(dot + 1);

  let sig64;
  let payloadBytes;
  try {
    sig64 = base64UrlDecode(sigB64);
    payloadBytes = base64UrlDecode(payloadB64);
  } catch (err) {
    return { valid: false, error: 'Malformed base64url encoding', tier: 'free', features: [], expiresAt: null };
  }

  if (sig64.length !== 64) {
    return { valid: false, error: 'Invalid ECDSA signature length', tier: 'free', features: [], expiresAt: null };
  }

  let sigOk = false;
  try {
    sigOk = crypto.verify(
      'sha256',
      Buffer.from(payloadB64, 'ascii'),
      { key: publicKeyPem, dsaEncoding: 'ieee-p1363' },
      sig64,
    );
  } catch (err) {
    sigOk = false;
  }
  if (!sigOk) {
    return { valid: false, error: 'Invalid license signature', tier: 'free', features: [], expiresAt: null };
  }

  let payload;
  try {
    payload = JSON.parse(payloadBytes.toString('utf8'));
  } catch (err) {
    return { valid: false, error: 'Invalid license JSON payload', tier: 'free', features: [], expiresAt: null };
  }

  const keyDeviceId = String(payload?.id || '').trim().toUpperCase();
  const expected = String(expectedDeviceId || '').trim().toUpperCase();
  if (!keyDeviceId || !expected || keyDeviceId !== expected) {
    return {
      valid: false,
      error: `License is bound to another device (${keyDeviceId || 'unknown'})`,
      tier: 'free',
      features: [],
      expiresAt: null,
    };
  }

  const features = Array.isArray(payload?.f)
    ? payload.f.map((item) => String(item || '').trim()).filter(Boolean)
    : [];

  const expiresAt = Number.isFinite(Number(payload?.exp)) && Number(payload.exp) > 0
    ? Number(payload.exp)
    : null;
  if (expiresAt !== null && Number.isFinite(nowSec) && nowSec > expiresAt) {
    return {
      valid: false,
      error: 'License has expired',
      deviceId: keyDeviceId,
      tier: 'free',
      features: [],
      expiresAt,
    };
  }

  const tier = features.includes('pro') ? 'pro' : (features.length ? 'custom' : 'free');
  return {
    valid: true,
    deviceId: keyDeviceId,
    features,
    tier,
    expiresAt,
  };
}
