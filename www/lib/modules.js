import { buildUpgradeUrl } from './brand.js';

export const DEFAULT_CORE_NAV = Object.freeze([
  { id: 'files', label: 'Files', href: (isIndex) => (isIndex ? '#files' : '/#files'), navTarget: 'files', icon: 'files', order: 10 },
  { id: 'workbench', label: 'Workbench', href: () => '/#job', navTarget: 'job', icon: 'placement', order: 20 },
  { id: 'settings', label: 'Settings', href: (isIndex) => (isIndex ? '#settings' : '/#settings'), navTarget: 'settings', icon: 'settings', order: 90 },
]);

export const PRO_ATOMIC_FEATURES = Object.freeze([
  'cam-designer',
  'bit-catalog',
  'helper-scripts',
  'cut-simulator',
  'tool-setter',
  'tool-library',
  'semi-auto-m6',
  'tool-power',
  'laser',
  'aux-devices',
  'tool-id',
  'macros',
]);

export const PRO_BUNDLES = Object.freeze({
  pro: PRO_ATOMIC_FEATURES,
  'cam-suite': Object.freeze(['cam-designer', 'bit-catalog', 'helper-scripts', 'cut-simulator']),
  'tool-pro': Object.freeze(['tool-setter', 'tool-library', 'semi-auto-m6', 'tool-power', 'laser']),
  'automation-pro': Object.freeze(['aux-devices', 'tool-id', 'macros']),
});

export function expandLicenseFeatures(features = []) {
  const out = new Set();
  for (const token of Array.isArray(features) ? features : []) {
    const key = String(token || '').trim();
    if (!key) continue;
    if (PRO_BUNDLES[key]) {
      for (const f of PRO_BUNDLES[key]) out.add(f);
    } else {
      out.add(key);
    }
  }
  return Array.from(out);
}

export function licenseGrantsFeature(licenseState, featureId) {
  if (!featureId) return true;
  if (!licenseState || licenseState.valid !== true) return false;
  const expanded = expandLicenseFeatures(licenseState.features);
  return expanded.includes(featureId);
}

export function isModuleUnlocked(licenseState, mod) {
  if (!mod || mod.tier !== 'pro') return true;
  return licenseGrantsFeature(licenseState, mod.id);
}

export function getSettingsPanelModules(registryModules = [], licenseState = null) {
  return (Array.isArray(registryModules) ? registryModules : [])
    .filter((mod) => mod && mod.settingsPanel && mod.settingsPanel.panelId)
    .map((mod) => ({
      id: mod.id,
      name: mod.name || mod.id,
      tier: mod.tier || 'free',
      panelId: mod.settingsPanel.panelId,
      order: Number.isFinite(mod.settingsPanel.order) ? mod.settingsPanel.order : 50,
      locked: !isModuleUnlocked(licenseState, mod),
    }))
    .sort((a, b) => a.order - b.order);
}

export function buildNavEntries(corePages = DEFAULT_CORE_NAV, registryModules = [], licenseState = null) {
  const core = (Array.isArray(corePages) ? corePages : []).map((page, idx) => ({
    ...page,
    order: Number.isFinite(page.order) ? page.order : (idx + 1) * 10,
    locked: false,
    moduleId: null,
  }));

  const mods = (Array.isArray(registryModules) ? registryModules : [])
    .filter((mod) => mod && mod.nav && mod.nav.label && mod.nav.href)
    .map((mod) => ({
      id: mod.nav.id || mod.id,
      moduleId: mod.id,
      moduleName: mod.name || mod.id,
      description: mod.description || '',
      tier: mod.tier || 'free',
      label: mod.nav.label,
      href: mod.nav.href,
      navTarget: mod.nav.id || mod.id,
      icon: mod.nav.icon || 'placement',
      order: Number.isFinite(mod.nav.order) ? mod.nav.order : 50,
      locked: !isModuleUnlocked(licenseState, mod),
    }));

  return [...core, ...mods].sort((a, b) => a.order - b.order);
}

function escapeHtml(value) {
  return String(value ?? '')
    .replace(/&/g, '&amp;')
    .replace(/</g, '&lt;')
    .replace(/>/g, '&gt;')
    .replace(/"/g, '&quot;');
}

export async function initModuleSystem({ fetcher = typeof fetch === 'function' ? fetch.bind(window) : null } = {}) {
  let modules = [];
  let license = { ok: true, deviceId: '', valid: false, tier: 'free', features: [], expiresAt: null, source: 'none', mockMode: false };
  let dialogEl = null;
  let dialogFocusModuleId = '';

  async function refresh() {
    if (!fetcher) return { modules, license };
    try {
      const [regRes, licRes] = await Promise.all([
        fetcher('/modules/registry.json', { cache: 'no-store' }).catch(() => null),
        fetcher('/api/license', { cache: 'no-store' }).catch(() => null),
      ]);
      if (regRes && regRes.ok) {
        const reg = await regRes.json().catch(() => null);
        if (Array.isArray(reg?.modules)) modules = reg.modules;
      }
      if (licRes && licRes.ok) {
        const lic = await licRes.json().catch(() => null);
        if (lic && typeof lic === 'object') license = lic;
      }
    } catch (err) {
      // Keep prior/default state when offline or unavailable.
    }
    const detail = getState();
    if (typeof window !== 'undefined' && typeof window.dispatchEvent === 'function') {
      window.dispatchEvent(new CustomEvent('cnc-modules-changed', { detail }));
    }
    if (dialogEl?.open) renderDialogContent();
    return detail;
  }

  function isUnlocked(moduleId) {
    const mod = modules.find((m) => m.id === moduleId);
    if (!mod) return true;
    return isModuleUnlocked(license, mod);
  }

  function getNavModules() {
    return modules
      .filter((mod) => mod && mod.nav && mod.nav.label && mod.nav.href)
      .map((mod) => ({
        id: mod.nav.id || mod.id,
        moduleId: mod.id,
        moduleName: mod.name || mod.id,
        tier: mod.tier || 'free',
        label: mod.nav.label,
        href: mod.nav.href,
        navTarget: mod.nav.id || mod.id,
        icon: mod.nav.icon || 'placement',
        order: Number.isFinite(mod.nav.order) ? mod.nav.order : 50,
        locked: !isModuleUnlocked(license, mod),
      }));
  }

  function getState() {
    return {
      modules: modules.map((m) => ({ ...m, unlocked: isModuleUnlocked(license, m) })),
      license: { ...license },
    };
  }

  async function activateKey(key) {
    const res = await fetcher('/api/license', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ key: String(key || '').trim() }),
    });
    const data = await res.json().catch(() => ({}));
    if (!res.ok || data.ok === false) {
      throw new Error(data.error || `License activation failed (${res.status})`);
    }
    await refresh();
    return getState();
  }

  async function removeLicense() {
    const res = await fetcher('/api/license', { method: 'DELETE' });
    const data = await res.json().catch(() => ({}));
    if (!res.ok || data.ok === false) {
      throw new Error(data.error || `Could not clear license (${res.status})`);
    }
    await refresh();
    return getState();
  }

  async function setMockMode(mode) {
    const res = await fetcher('/api/license/mock-mode', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ mode }),
    });
    const data = await res.json().catch(() => ({}));
    if (!res.ok || data.ok === false) {
      throw new Error(data.error || `Could not switch mock mode (${res.status})`);
    }
    await refresh();
    return getState();
  }

  function ensureDialog() {
    if (dialogEl || typeof document === 'undefined') return dialogEl;
    dialogEl = document.createElement('dialog');
    dialogEl.id = 'cnc-license-dialog';
    dialogEl.className = 'zero-history-dialog cnc-license-dialog';
    document.body.append(dialogEl);
    return dialogEl;
  }

  function renderDialogContent(feedbackMsg = '', isError = false) {
    if (!dialogEl) return;
    const focusedMod = modules.find((m) => m.id === dialogFocusModuleId);
    const reasonHtml = focusedMod && !isModuleUnlocked(license, focusedMod)
      ? `<p class="warning"><strong>${escapeHtml(focusedMod.name)}</strong> requires an active license key for this device.</p>`
      : '';
    const statusText = license.valid
      ? `Active (${String(license.tier || 'pro').toUpperCase()}) · ${escapeHtml((license.features || []).join(', ') || 'pro')}`
      : 'Free Edition (add-on modules locked)';
    const hardwareId = license.chipId || license.deviceId || 'UNKNOWN';
    const updStr = license.updatesUntil ? String(license.updatesUntil) : '';
    const updFormatted = /^\d{8}$/.test(updStr) ? `${updStr.slice(0, 4)}-${updStr.slice(4, 6)}-${updStr.slice(6, 8)}` : updStr;
    const updatesRowHtml = updFormatted
      ? `<div><strong>Updates Through:</strong> <span>${escapeHtml(updFormatted)}</span></div>`
      : '';
    const mockToggleHtml = license.mockMode
      ? `<button type="button" id="cnc-lic-mock-toggle" class="secondary-button">Dev: Switch to ${license.mockUnlockAll ? 'Free (Locked)' : 'Pro (Unlocked)'}</button>`
      : '';
    const upgradeUrl = (!license.valid && typeof window !== 'undefined' && window.CncBrand)
      ? buildUpgradeUrl(window.CncBrand, hardwareId, dialogFocusModuleId)
      : (!license.valid ? buildUpgradeUrl(undefined, hardwareId, dialogFocusModuleId) : '');
    const upgradeLinkHtml = upgradeUrl
      ? `<a id="cnc-lic-upgrade-link" class="secondary-button" href="${escapeHtml(upgradeUrl)}" target="_blank" rel="noopener noreferrer">Get Pro License</a>`
      : '';

    dialogEl.innerHTML = `
      <div class="history-dialog-head">
        <div><p class="eyebrow">MODULAR ADD-ONS</p><h2>Modules &amp; License</h2></div>
        <button id="cnc-lic-close" type="button">Close</button>
      </div>
      ${reasonHtml}
      <div class="job-summary cnc-license-meta">
        <div><strong>Status:</strong> <span>${escapeHtml(statusText)}</span></div>
        ${updatesRowHtml}
        <div><strong>Chip ID:</strong> <code id="cnc-lic-device-id">${escapeHtml(hardwareId)}</code> <button type="button" id="cnc-lic-copy-id" class="secondary-button">Copy ID</button></div>
      </div>
      <label class="cnc-license-key-field">
        <span>License Key (<code>CNC1-...</code>)</span>
        <textarea id="cnc-lic-key-input" rows="3" placeholder="Paste CNC1-... license key for Chip ID ${escapeHtml(hardwareId)}"></textarea>
      </label>
      ${feedbackMsg ? `<p id="cnc-lic-feedback" class="${isError ? 'warning' : 'form-hint'}">${escapeHtml(feedbackMsg)}</p>` : '<p id="cnc-lic-feedback" class="form-hint" hidden></p>'}
      <div class="job-actions">
        <button type="button" id="cnc-lic-activate" class="primary-action">Activate Key</button>
        ${upgradeLinkHtml}
        <button type="button" id="cnc-lic-remove" class="secondary-button"${license.source === 'key' || license.source === 'sd' || license.source === 'nvs' || license.source === 'sd+nvs' ? '' : ' hidden'}>Remove License</button>
        ${mockToggleHtml}
      </div>
    `;

    dialogEl.querySelector('#cnc-lic-close')?.addEventListener('click', () => dialogEl.close());
    dialogEl.querySelector('#cnc-lic-copy-id')?.addEventListener('click', async () => {
      const id = license.chipId || license.deviceId || '';
      try {
        await navigator.clipboard?.writeText(id);
        renderDialogContent(`Copied Device ID: ${id}`, false);
      } catch (err) {
        renderDialogContent(`Device ID: ${id}`, false);
      }
    });
    dialogEl.querySelector('#cnc-lic-activate')?.addEventListener('click', async () => {
      const input = dialogEl.querySelector('#cnc-lic-key-input');
      try {
        await activateKey(input?.value || '');
        renderDialogContent('License activated.', false);
      } catch (err) {
        renderDialogContent(err.message || 'Activation failed.', true);
      }
    });
    dialogEl.querySelector('#cnc-lic-remove')?.addEventListener('click', async () => {
      try {
        await removeLicense();
        renderDialogContent('License removed. Reverted to Free tier.', false);
      } catch (err) {
        renderDialogContent(err.message || 'Could not remove license.', true);
      }
    });
    dialogEl.querySelector('#cnc-lic-mock-toggle')?.addEventListener('click', async () => {
      try {
        await setMockMode(license.mockUnlockAll ? 'free' : 'pro');
      } catch (err) {
        renderDialogContent(err.message || 'Mock toggle failed.', true);
      }
    });
  }

  function openLicenseDialog(focusModuleId = '') {
    dialogFocusModuleId = focusModuleId || '';
    const dlg = ensureDialog();
    if (!dlg) return;
    renderDialogContent();
    if (typeof dlg.showModal === 'function' && !dlg.open) {
      dlg.showModal();
    } else {
      dlg.open = true;
    }
  }

  const api = {
    getState,
    isUnlocked,
    getNavModules,
    refresh,
    openLicenseDialog,
    activateKey,
    removeLicense,
    setMockMode,
  };

  if (typeof window !== 'undefined') {
    window.CncModules = api;
  }

  await refresh();
  return api;
}
