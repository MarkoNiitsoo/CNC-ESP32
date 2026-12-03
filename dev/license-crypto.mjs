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

export function normalizeChipId(raw) {
  return String(raw || '').replace(/[:\-\s]/g, '').trim().toUpperCase();
}

export function normalizeYmd(val) {
  if (val === undefined || val === null || val === '') return null;
  if (typeof val === 'number' && Number.isFinite(val)) {
    const n = Math.floor(val);
    return n >= 20000101 && n <= 29991231 ? n : null;
  }
  const s = String(val).trim();
  const digits = s.replace(/-/g, '');
  if (!/^\d{8}$/.test(digits)) return null;
  const n = Number(digits);
  return n >= 20000101 && n <= 29991231 ? n : null;
}

export function signLicenseKey({ deviceId, features, exp, upd } = {}, privateKeyPem) {
  const id = normalizeChipId(deviceId);
  if (!id) throw new Error('deviceId is required');
  if (!privateKeyPem) throw new Error('privateKeyPem is required');

  const f = Array.isArray(features)
    ? [...new Set(features.map((s) => String(s || '').trim()).filter(Boolean))]
    : [];
  if (!f.length) throw new Error('At least one feature is required');

  const payload = { id, f };
  if (upd !== undefined && upd !== null && upd !== '') {
    const updNum = normalizeYmd(upd);
    if (!updNum) {
      throw new Error('upd must be a valid YYYYMMDD or YYYY-MM-DD date');
    }
    payload.upd = updNum;
  }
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
  { publicKeyPem, nowSec = Math.floor(Date.now() / 1000), firmwareBuildYmd = null } = {},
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

  const keyDeviceId = normalizeChipId(payload?.id);
  const expectedCandidates = (Array.isArray(expectedDeviceId) ? expectedDeviceId : [expectedDeviceId])
    .map((id) => normalizeChipId(id))
    .filter(Boolean);
  if (!keyDeviceId || !expectedCandidates.length || !expectedCandidates.includes(keyDeviceId)) {
    return {
      valid: false,
      error: `License is bound to another device (${keyDeviceId || 'unknown'})`,
      tier: 'free',
      features: [],
      expiresAt: null,
      updatesUntil: null,
    };
  }

  const features = Array.isArray(payload?.f)
    ? payload.f.map((item) => String(item || '').trim()).filter(Boolean)
    : [];

  const updatesUntil = normalizeYmd(payload?.upd);
  const buildYmd = normalizeYmd(firmwareBuildYmd);
  if (updatesUntil !== null && buildYmd !== null && buildYmd > updatesUntil) {
    return {
      valid: false,
      updateExpired: true,
      error: `Firmware build (${buildYmd}) is newer than license update window (${updatesUntil})`,
      deviceId: keyDeviceId,
      tier: 'free',
      features: [],
      expiresAt: null,
      updatesUntil,
    };
  }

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
      updatesUntil,
    };
  }

  const tier = features.includes('pro') ? 'pro' : (features.length ? 'custom' : 'free');
  return {
    valid: true,
    deviceId: keyDeviceId,
    features,
    tier,
    expiresAt,
    updatesUntil,
  };
}
