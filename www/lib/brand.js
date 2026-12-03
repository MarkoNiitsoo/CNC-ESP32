export const DEFAULT_BRAND = Object.freeze({
  vendorId: '',
  brandName: 'CNC-ESP32',
  tagline: '',
  accentColor: '',
  defaultSkin: '',
  defaultApSsid: 'G-code-CNC-Setup',
  supportUrl: '',
  upgradeUrl: 'https://cnc.pyramiiditalu.eu/upgrade',
  source: 'defaults',
});

export function sanitizeVendorId(raw) {
  const cleaned = String(raw || '').trim().toLowerCase().replace(/[^a-z0-9_-]/g, '');
  return cleaned.slice(0, 32);
}

export function isSafeHexColor(raw) {
  return /^#([0-9a-fA-F]{3}|[0-9a-fA-F]{6})$/.test(String(raw || '').trim());
}

export function normalizeBrandConfig(raw = {}) {
  const src = raw && typeof raw === 'object' ? raw : {};
  const brandName = String(src.brandName || '').trim().slice(0, 64) || DEFAULT_BRAND.brandName;
  const vendorId = sanitizeVendorId(src.vendorId);
  const tagline = String(src.tagline || '').trim().slice(0, 96);
  const accentColor = isSafeHexColor(src.accentColor) ? String(src.accentColor).trim() : '';
  const defaultSkin = String(src.defaultSkin || '').trim().slice(0, 32);
  const defaultApSsid = String(src.defaultApSsid || '').trim().slice(0, 31) || DEFAULT_BRAND.defaultApSsid;
  const supportUrl = String(src.supportUrl || '').trim().slice(0, 200);
  const upgradeUrl = String(src.upgradeUrl || '').trim().slice(0, 200) || DEFAULT_BRAND.upgradeUrl;
  const source = String(src.source || 'defaults').trim() || 'defaults';
  return {
    vendorId,
    brandName,
    tagline,
    accentColor,
    defaultSkin,
    defaultApSsid,
    supportUrl,
    upgradeUrl,
    source,
  };
}

export function buildUpgradeUrl(brand = DEFAULT_BRAND, chipId = '', moduleId = '') {
  const base = (brand && brand.upgradeUrl) ? String(brand.upgradeUrl).trim() : DEFAULT_BRAND.upgradeUrl;
  try {
    const url = new URL(base);
    if (chipId) url.searchParams.set('chip', String(chipId).trim().toUpperCase());
    const vendor = sanitizeVendorId(brand?.vendorId);
    if (vendor) url.searchParams.set('vendor', vendor);
    if (moduleId) url.searchParams.set('module', String(moduleId).trim());
    return url.toString();
  } catch {
    return DEFAULT_BRAND.upgradeUrl;
  }
}

export function applyBrandToDocument(brand = DEFAULT_BRAND, doc = typeof document !== 'undefined' ? document : null) {
  if (!doc) return;
  const normalized = normalizeBrandConfig(brand);
  if (normalized.accentColor && doc.documentElement?.style?.setProperty) {
    doc.documentElement.style.setProperty('--cnc-accent', normalized.accentColor);
  }
  doc.querySelectorAll?.('[data-brand-name]')?.forEach((el) => {
    el.textContent = normalized.brandName;
  });
}

export async function initBrandSystem({
  fetcher = typeof fetch !== 'undefined' ? fetch.bind(globalThis) : null,
  doc = typeof document !== 'undefined' ? document : null,
} = {}) {
  let brand = { ...DEFAULT_BRAND };
  if (fetcher) {
    try {
      const res = await fetcher('/api/brand', { cache: 'no-store' });
      if (res.ok) {
        brand = normalizeBrandConfig(await res.json());
      }
    } catch {
      brand = { ...DEFAULT_BRAND };
    }
  }
  applyBrandToDocument(brand, doc);
  if (typeof window !== 'undefined') {
    window.CncBrand = brand;
    window.dispatchEvent(new CustomEvent('cnc-brand-ready', { detail: brand }));
  }
  return brand;
}
