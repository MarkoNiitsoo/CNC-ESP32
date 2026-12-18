const health = document.querySelector('#health');
const pageTitle = document.querySelector('#page-title');
const clearCurrentJobButton = document.querySelector('#clear-current-job');
const launcherList = document.querySelector('#launcher-list');
const refreshFilesButton = document.querySelector('#refresh-files');
const uploadTriggerButton = document.querySelector('#upload-trigger');
const uploadForm = document.querySelector('#upload-form');
const uploadFile = document.querySelector('#upload-file');
const uploadPreviewEl = document.querySelector('#upload-preview');
const uploadSubmitButton = uploadForm?.querySelector('button[type="submit"]');
const sdStatusEl = document.querySelector('#sd-status');
const currentJobCard = document.querySelector('#current-job-card');
const nextActionCard = document.querySelector('#next-action-card');
const systemSummary = document.querySelector('#system-summary');
const marlinLogEl = document.querySelector('#marlin-log');
const diagnosticMarlinLogEl = document.querySelector('#diagnostic-marlin-log');
const criticalLogEl = document.querySelector('#critical-log');
const refreshLogsButton = document.querySelector('#refresh-logs');
const travelSpeedInput = document.querySelector('#travel-speed');
const travelSpeedNumberInput = document.querySelector('#travel-speed-number');
const travelSpeedStatus = document.querySelector('#travel-speed-status');
const readMarlinLimitsButton = document.querySelector('#read-marlin-limits');
const machineInfoSummary = document.querySelector('#machine-info-summary');
const refreshMachineInfoButton = document.querySelector('#refresh-machine-info');
const machineConfigPanel = document.querySelector('.machine-config-panel');
const controllerActiveBadge = document.querySelector('#controller-active-badge');
const controllerModeSelect = document.querySelector('#controller-mode-select');
const controllerTypeSelect = document.querySelector('#controller-type-select');
const controllerBaudSelect = document.querySelector('#controller-baud-select');
const controllerApplyBtn = document.querySelector('#controller-apply-btn');
const controllerDetectBtn = document.querySelector('#controller-detect-btn');
const controllerSettingsStatus = document.querySelector('#controller-settings-status');
const controllerCapabilitiesList = document.querySelector('#controller-capabilities-list');
const gpioBoardSelect = document.querySelector('#gpio-board-select');
const gpioPinSelect = document.querySelector('#gpio-pin-select');
const gpioFunctionSelect = document.querySelector('#gpio-function-select');
const gpioModeSelect = document.querySelector('#gpio-mode-select');
const gpioPullSelect = document.querySelector('#gpio-pull-select');
const gpioDebounceInput = document.querySelector('#gpio-debounce-ms');
const gpioPwmFreqInput = document.querySelector('#gpio-pwm-freq');
const gpioActiveLowInput = document.querySelector('#gpio-active-low');
const gpioSafeDefaultInput = document.querySelector('#gpio-safe-default');
const gpioAddBtn = document.querySelector('#gpio-add-btn');
const gpioSaveBtn = document.querySelector('#gpio-save-btn');
const gpioSafeBtn = document.querySelector('#gpio-safe-btn');
const gpioRefreshBtn = document.querySelector('#gpio-refresh-btn');
const gpioPinWarning = document.querySelector('#gpio-pin-warning');
const gpioSettingsStatus = document.querySelector('#gpio-settings-status');
const gpioConfiguredList = document.querySelector('#gpio-configured-list');
const probeSensorBadge = document.querySelector('#probe-sensor-badge');
const probeModeSelect = document.querySelector('#probe-mode-select');
const probeSourceSelect = document.querySelector('#probe-source-select');
const probeCustomPinInput = document.querySelector('#probe-custom-pin');
const probeHybridPinInput = document.querySelector('#probe-hybrid-pin');
const probeFeedInput = document.querySelector('#probe-feed-input');
const probeMaxTravelInput = document.querySelector('#probe-max-travel-input');
const probeRetractInput = document.querySelector('#probe-retract-input');
const probeStage1Input = document.querySelector('#probe-stage1-step');
const probeStage2Input = document.querySelector('#probe-stage2-step');
const probeStage3Input = document.querySelector('#probe-stage3-step');
const probeSaveBtn = document.querySelector('#probe-save-btn');
const probeRunBtn = document.querySelector('#probe-run-btn');
const probeAbortBtn = document.querySelector('#probe-abort-btn');
const probeRepeatabilityBtn = document.querySelector('#probe-repeatability-btn');
const probeSettingsStatus = document.querySelector('#probe-settings-status');
const probeLastResultEl = document.querySelector('#probe-last-result');
const probeRepeatabilityResultEl = document.querySelector('#probe-repeatability-result');
const refreshMachineConfigButton = document.querySelector('#refresh-machine-config');
const machineConfigForms = [...document.querySelectorAll('[data-machine-group]')];
const softwareEndstopStatus = document.querySelector('#software-endstop-status');
const saveMarlinEepromButton = document.querySelector('#save-marlin-eeprom');
const machineConfigResult = document.querySelector('#machine-config-result');
const deviceInfoSummary = document.querySelector('#device-info-summary');
const deviceIdBadge = document.querySelector('#device-id-badge');
const deviceSettingsForm = document.querySelector('#device-settings-form');
const deviceFriendlyNameInput = document.querySelector('#device-friendly-name');
const deviceHostnameInput = document.querySelector('#device-hostname');
const deviceUrlPreview = document.querySelector('#device-url-preview');
const deviceSettingsResult = document.querySelector('#device-settings-result');
const saveDeviceSettingsButton = document.querySelector('#save-device-settings');
const restartDeviceButton = document.querySelector('#restart-device');
const toolChangeSettingsForm = document.querySelector('#tool-change-settings-form');
const toolChangeHandlingInput = document.querySelector('#tool-change-handling');
const toolChangeZMethodInput = document.querySelector('#tool-change-z-method');
const toolChangeParkFields = document.querySelector('#tool-change-park-fields');
const touchPlateEnabledInput = document.querySelector('#touch-plate-enabled');
const touchPlateFields = document.querySelector('#touch-plate-fields');
const toolChangeSettingsResult = document.querySelector('#tool-change-settings-result');
const modulesLicenseSummary = document.querySelector('#modules-license-summary');
const modulesListEl = document.querySelector('#modules-list');
const manageLicenseBtn = document.querySelector('#manage-license-btn');
const toggleMockLicenseBtn = document.querySelector('#toggle-mock-license-btn');

const currentJobKey = 'lowrider.currentJob';
const FILE_LONG_PRESS_MS = 450;
let currentJob = readCurrentJob();
let jobMeta = null;
let jobStatus = { state: 'UNKNOWN' };
let activeFilePath = '';
let pendingUploadPreview = null;
let uploadAnalysisToken = 0;
let motionSettingsModule = null;
let machineConfigModule = null;
let machineSettingsLoaded = false;
let deviceInfo = null;
let deviceRestartRequired = false;
let filesLoadedPath = '';
// Latest-load ownership: each Files load takes a generation token and a load
// is "current" only while its token still matches. This mirrors the
// uploadAnalysisToken guard used for upload previews below - a stale load must
// never clear or clobber a newer render.
let filesLoadGeneration = 0;
let filesInFlight = null; // { path, generation, promise } of the active load
let jobMetaLoadedForPath = '';
let logsLoadedOnce = false;
let bootingInitialRoute = false;
const motionSettingsPromise = import('/lib/motion-settings.js').then((module) => {
  motionSettingsModule = module;
  return module;
});
const machineConfigPromise = import('/lib/machine-config.js').then((module) => {
  machineConfigModule = module;
  return module;
});
const deviceSettingsPromise = import('/lib/device-settings.js');
const uploadThumbnailPromise = import('/lib/upload-thumbnail.js');
let uploadThumbnailModule = null;
uploadThumbnailPromise.then((mod) => { uploadThumbnailModule = mod; }).catch(() => {});
const toolChangeSettingsPromise = import('/lib/tool-change-settings.js');
const thumbnailSettingsPromise = import('/lib/thumbnail-settings.js');
const controllerAdapterPromise = import('/lib/controller-adapter.js');
const gpioConfigPromise = import('/lib/gpio-config.js');
let gpioConfigModule = null;
let gpioState = { boardProfile: 'esp32cam', boardPins: [], pins: [] };
const probeConfigPromise = import('/lib/probe-config.js');
let probeConfigModule = null;
let probeState = null;
let controllerAdapterModule = null;
let currentControllerState = null;
const thumbnailViewMode = document.querySelector('#thumbnail-view-mode');
const thumbnailViewStatus = document.querySelector('#thumbnail-view-status');

const toolpathModulePromise = import('/lib/toolpath-model.js').catch((err) => {
  console.warn('ToolpathModel unavailable', err);
  return null;
});

function thumbnailUrl(path, cacheBust = '') {
  const base = `/api/download?path=${encodeURIComponent(path)}`;
  return cacheBust ? `${base}&t=${encodeURIComponent(cacheBust)}` : base;
}
let activeRunModule = null;
import('/lib/job-active-run.js')
  .then((module) => {
    activeRunModule = module;
    renderCurrentJob();
  })
  .catch((err) => console.warn('ActiveRun helpers unavailable', err));
let readinessModule = null;
import('/lib/job-readiness.js')
  .then((module) => {
    readinessModule = module;
    renderCurrentJob();
  })
  .catch((err) => console.warn('Job readiness helpers unavailable', err));

function html(value) {
  return String(value ?? '').replace(/[&<>"']/g, (char) => ({
    '&': '&amp;',
    '<': '&lt;',
    '>': '&gt;',
    '"': '&quot;',
    "'": '&#39;',
  })[char]);
}

function readCurrentJob() {
  try {
    return JSON.parse(localStorage.getItem(currentJobKey) || 'null');
  } catch (err) {
    return null;
  }
}

function saveCurrentJob(job) {
  currentJob = job;
  if (job) {
    localStorage.setItem(currentJobKey, JSON.stringify(job));
  } else {
    localStorage.removeItem(currentJobKey);
  }
}

async function publishSelectedJob(gcodePath = '', jobPath = '') {
  try {
    await Promise.race([
      fetch('/api/job/select', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ gcodePath, jobPath }),
        keepalive: true,
      }),
      new Promise((resolve) => setTimeout(resolve, 400)),
    ]);
  } catch (err) {
    // Keep UI responsive when offline or read-only.
  }
}

function showTravelSpeed(value, settings = motionSettingsModule?.loadMotionSettings()) {
  const maximum = motionSettingsModule?.travelSpeedUpperLimit(settings) ?? 100;
  const speed = motionSettingsModule?.normalizeTravelSpeed(value, maximum) ?? 50;
  if (travelSpeedInput) travelSpeedInput.max = maximum;
  if (travelSpeedNumberInput) travelSpeedNumberInput.max = maximum;
  if (travelSpeedInput) travelSpeedInput.value = speed;
  if (travelSpeedNumberInput) travelSpeedNumberInput.value = speed;
  if (travelSpeedStatus) {
    const detected = settings?.marlinMaxFeedrates;
    const limits = detected ? ` Marlin M203: X${detected.x}, Y${detected.y}, Z${detected.z ?? '-'}.` : '';
    travelSpeedStatus.textContent = `Automatic XY travel: ${speed} mm/s (${speed * 60} mm/min), selectable 10–${maximum} mm/s.${limits} Z safety moves remain slower.`;
  }
  return speed;
}

function saveTravelSpeed(value) {
  if (!motionSettingsModule) return;
  const settings = motionSettingsModule.saveMotionSettings({ travelSpeedMmS: value });
  showTravelSpeed(settings.travelSpeedMmS, settings);
  dispatchEvent(new CustomEvent('cnc-motion-settings-change', { detail: settings }));
}

function updateToolChangeSettingsVisibility() {
  if (toolChangeParkFields) toolChangeParkFields.hidden = toolChangeHandlingInput?.value !== 'park';
  if (touchPlateFields) touchPlateFields.hidden = !touchPlateEnabledInput?.checked;
  if (toolChangeZMethodInput) {
    const touchOption = toolChangeZMethodInput.querySelector('option[value="touchplate"]');
    if (touchOption) touchOption.disabled = !touchPlateEnabledInput?.checked;
    if (!touchPlateEnabledInput?.checked && toolChangeZMethodInput.value === 'touchplate') {
      toolChangeZMethodInput.value = 'manual';
    }
  }
}

function renderToolChangeSettings(settings) {
  if (!toolChangeSettingsForm) return;
  for (const [name, value] of Object.entries(settings || {})) {
    const input = toolChangeSettingsForm.elements.namedItem(name);
    if (!input) continue;
    if (input.type === 'checkbox') input.checked = value === true;
    else input.value = value;
  }
  updateToolChangeSettingsVisibility();
}

async function loadToolChangeSettings() {
  if (!toolChangeSettingsForm) return null;
  const [res, module] = await Promise.all([
    fetch('/api/tool-change/settings', { cache: 'no-store' }),
    toolChangeSettingsPromise,
  ]);
  const data = await readJson(res);
  if (!res.ok || data.ok === false) throw new Error(data.error || 'Tool-change settings unavailable');
  const settings = module.normalizeToolChangeSettings(data.settings || data);
  renderToolChangeSettings(settings);
  if (toolChangeSettingsResult) toolChangeSettingsResult.textContent = 'Tool-change settings loaded from this CNC device.';
  return settings;
}

async function saveToolChangeSettings(event) {
  event.preventDefault();
  const module = await toolChangeSettingsPromise;
  const values = Object.fromEntries(new FormData(toolChangeSettingsForm).entries());
  values.touchPlateEnabled = touchPlateEnabledInput?.checked === true;
  const settings = module.normalizeToolChangeSettings(values);
  const res = await fetch('/api/tool-change/settings', {
    method: 'PUT',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify(settings),
  });
  const data = await readJson(res);
  if (!res.ok || data.ok === false) throw new Error(data.error || 'Tool-change settings were not saved');
  renderToolChangeSettings(data.settings || settings);
  if (toolChangeSettingsResult) toolChangeSettingsResult.textContent = 'Tool-change and touch-plate settings saved on the CNC device.';
}

function basename(path) {
  const index = String(path || '').lastIndexOf('/');
  return index >= 0 ? path.slice(index + 1) : path;
}

function formatBytes(value) {
  const number = Number(value || 0);
  if (number < 1024) return `${number} B`;
  if (number < 1024 * 1024) return `${Math.round(number / 1024)} KB`;
  return `${(number / 1024 / 1024).toFixed(1)} MB`;
}

function formatMinutes(seconds) {
  const value = Number(seconds);
  if (!Number.isFinite(value) || value <= 0) return '-';
  if (value < 60) return `~${Math.max(1, Math.round(value))} sec`;
  return `~${Math.max(1, Math.round(value / 60))} min`;
}

function formatBounds(bounds) {
  if (!bounds || bounds.xMin === null || bounds.xMin === undefined) return '-';
  return `X ${Number(bounds.xMin).toFixed(2)}..${Number(bounds.xMax).toFixed(2)} | Y ${Number(bounds.yMin).toFixed(2)}..${Number(bounds.yMax).toFixed(2)} | Z ${Number(bounds.zMin).toFixed(2)}..${Number(bounds.zMax).toFixed(2)}`;
}

function isGcodeFile(item) {
  return item?.type === 'file' && /\.(gcode|gc|nc|tap)$/i.test(item.name || '');
}

async function readJson(res) {
  const text = await res.text();
  try {
    return text ? JSON.parse(text) : {};
  } catch (err) {
    throw new Error(`Invalid JSON: ${err.message}`);
  }
}

function setDeviceSettingsResult(message, warning = false) {
  if (!deviceSettingsResult) return;
  deviceSettingsResult.textContent = message;
  deviceSettingsResult.classList.toggle('warning', warning);
}

async function updateDeviceUrlPreview() {
  if (!deviceUrlPreview) return;
  const module = await deviceSettingsPromise;
  const url = module.localUrlForHostname(deviceHostnameInput?.value || deviceInfo?.hostname || 'cnc');
  deviceUrlPreview.href = url;
  deviceUrlPreview.textContent = url;
}

async function updateDeviceSettingsLock() {
  const module = await deviceSettingsPromise;
  const locked = module.deviceIdentityLocked(jobStatus?.state);
  if (deviceHostnameInput) deviceHostnameInput.disabled = locked;
  if (deviceFriendlyNameInput) deviceFriendlyNameInput.disabled = locked;
  if (saveDeviceSettingsButton) saveDeviceSettingsButton.disabled = locked;
  if (restartDeviceButton) restartDeviceButton.disabled = locked;
  if (locked) {
    if (deviceSettingsResult) deviceSettingsResult.dataset.locked = 'true';
    setDeviceSettingsResult('Device address can be changed only when the machine is idle.', true);
  } else if (deviceSettingsResult?.dataset.locked === 'true') {
    delete deviceSettingsResult.dataset.locked;
    setDeviceSettingsResult(deviceRestartRequired
      ? 'Saved. Restart is required to apply the new address.'
      : 'Machine is idle. Identity can be changed safely.');
  }
}

function renderDeviceInfo(info) {
  deviceInfo = info;
  if (deviceIdBadge) deviceIdBadge.textContent = `Device ${info?.deviceId || '-'}`;
  if (deviceInfoSummary) {
    const localUrl = info?.localUrl || '-';
    deviceInfoSummary.innerHTML = `
      <dl>
        <dt>Friendly name</dt><dd>${html(info?.friendlyName || '-')}</dd>
        <dt>Local address</dt><dd><a href="${html(localUrl)}">${html(localUrl)}</a></dd>
        <dt>Device ID</dt><dd>${html(info?.deviceId || '-')}</dd>
        <dt>Current IP</dt><dd>${html(info?.ip || '-')}</dd>
        <dt>BLE name</dt><dd>${html(info?.bluetooth?.name || 'disabled')}</dd>
      </dl>`;
  }
  if (deviceFriendlyNameInput) deviceFriendlyNameInput.value = info?.friendlyName || '';
  if (deviceHostnameInput) deviceHostnameInput.value = info?.hostname || 'cnc';
  updateDeviceUrlPreview();
  updateDeviceSettingsLock();
}

function formatYmd(ymd) {
  const s = String(ymd || '');
  return /^\d{8}$/.test(s) ? `${s.slice(0, 4)}-${s.slice(4, 6)}-${s.slice(6, 8)}` : s;
}

function renderModulesLicensePanel(detail = window.CncModules?.getState?.()) {
  if (!modulesLicenseSummary && !modulesListEl) return;
  const license = detail?.license || {};
  const modules = Array.isArray(detail?.modules) ? detail.modules : [];
  const tierLabel = license.valid
    ? `${String(license.tier || 'pro').toUpperCase()} (${(license.features || []).join(', ') || 'pro'})`
    : 'Free Edition';
  if (modulesLicenseSummary) {
    const updatesLine = license.updatesUntil
      ? `<dt>Updates Through</dt><dd>${html(formatYmd(license.updatesUntil))}</dd>`
      : '';
    modulesLicenseSummary.innerHTML = `
      <dl>
        <dt>Chip ID</dt><dd><code>${html(license.chipId || license.deviceId || '-')}</code></dd>
        <dt>License Status</dt><dd>${html(tierLabel)}</dd>
        ${updatesLine}
        <dt>Source</dt><dd>${html(license.source || 'none')}</dd>
      </dl>`;
  }
  if (toggleMockLicenseBtn) {
    toggleMockLicenseBtn.hidden = !license.mockMode;
    toggleMockLicenseBtn.textContent = license.mockUnlockAll
      ? 'Dev: Switch to Free (Locked)'
      : 'Dev: Switch to Pro (Unlocked)';
  }
  if (modulesListEl) {
    if (!modules.length) {
      modulesListEl.innerHTML = '<p class="form-hint">No modular add-ons loaded.</p>';
    } else {
      modulesListEl.innerHTML = modules.map((mod) => {
        const unlocked = Boolean(mod.unlocked);
        const badgeClass = unlocked ? 'is-unlocked' : 'is-locked';
        const badgeText = unlocked ? 'Unlocked' : 'Locked 🔒';
        const actionHtml = unlocked && mod.nav?.href
          ? `<a class="secondary-button" href="${html(mod.nav.href)}">Open</a>`
          : unlocked
            ? '<span class="form-hint">Active in Workbench</span>'
            : `<button type="button" class="primary-action" data-unlock-module="${html(mod.id)}">Unlock</button>`;
        return `
          <div class="module-license-row">
            <div>
              <strong>${html(mod.name || mod.id)}</strong>
              <p class="form-hint">${html(mod.description || '')}</p>
            </div>
            <div class="module-license-actions">
              <span class="module-tier-badge ${badgeClass}">${badgeText}</span>
              ${actionHtml}
            </div>
          </div>`;
      }).join('');
    }
  }
}

async function loadDeviceSettings() {
  const res = await fetch('/api/device');
  const data = await readJson(res);
  if (!res.ok) throw new Error(data.error || 'Device identity could not be loaded');
  renderDeviceInfo(data);
  return data;
}

async function saveDeviceSettings(event) {
  event.preventDefault();
  const module = await deviceSettingsPromise;
  const hostname = module.sanitizeHostnameInput(deviceHostnameInput?.value || '');
  const friendlyName = String(deviceFriendlyNameInput?.value || '').trim();
  if (!friendlyName) {
    setDeviceSettingsResult('Friendly name is required.', true);
    return;
  }

  saveDeviceSettingsButton.disabled = true;
  try {
    const res = await fetch('/api/device', {
      method: 'PATCH',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ hostname, friendlyName }),
    });
    const data = await readJson(res);
    if (!res.ok || data.ok === false) throw new Error(data.error || 'Device identity save failed');
    if (deviceHostnameInput) deviceHostnameInput.value = data.device.hostname;
    if (deviceFriendlyNameInput) deviceFriendlyNameInput.value = data.device.friendlyName;
    await updateDeviceUrlPreview();
    deviceRestartRequired = data.requiresRestart === true;
    if (restartDeviceButton) restartDeviceButton.hidden = !deviceRestartRequired;
    const warning = data.warning ? ` ${data.warning}` : '';
    if (deviceSettingsResult) {
      const url = data.device.localUrl;
      deviceSettingsResult.innerHTML = deviceRestartRequired
        ? `New address will be available after restart: <a href="${html(url)}">${html(url)}</a>.${html(warning)}`
        : `Machine identity saved.${html(warning)}`;
      deviceSettingsResult.classList.toggle('warning', Boolean(data.warning));
    }
  } catch (err) {
    setDeviceSettingsResult(err.message, true);
  } finally {
    await updateDeviceSettingsLock();
  }
}

async function restartDevice() {
  restartDeviceButton.disabled = true;
  try {
    const res = await fetch('/api/system/restart', { method: 'POST' });
    const data = await readJson(res);
    if (!res.ok || data.ok === false) throw new Error(data.error || 'Restart failed');
    setDeviceSettingsResult('Restarting. Reopen the pendant at the new local address.');
  } catch (err) {
    setDeviceSettingsResult(err.message, true);
    await updateDeviceSettingsLock();
  }
}

function showView(name) {
  const scrollToLogs = name === 'logs';
  const requested = scrollToLogs ? 'settings' : (name || (currentJob ? 'job' : 'files'));
  const viewName = requested === 'job' && !currentJob ? 'files' : requested;
  syncAppTelemetryDemand(viewName);
  window.CncTelemetry?.setDemand('log', 'app-log-view', viewName === 'settings');
  document.querySelectorAll('.view-section').forEach((section) => {
    section.classList.toggle('active', section.dataset.view === viewName);
  });
  document.querySelectorAll('[data-nav-target]').forEach((link) => {
    link.classList.toggle('active', link.dataset.navTarget === viewName);
  });
  if (pageTitle) {
    pageTitle.textContent = viewName === 'job'
      ? 'Current Job'
      : viewName === 'settings'
        ? 'Settings'
        : 'Files';
  }
  if (viewName === 'settings') {
    renderModulesLicensePanel();
  }
  if (viewName === 'settings' && !machineSettingsLoaded) {
    machineSettingsLoaded = true;
    loadMachineSettings().catch((err) => setMachineConfigResult(err.message, true));
  }
  if (!bootingInitialRoute && viewName === 'files') {
    ensureFilesViewData().catch((err) => {
      if (launcherList) launcherList.textContent = err.message || 'Could not list files.';
    });
  }
  if (!bootingInitialRoute && viewName === 'job') {
    ensureJobViewData().catch((err) => {
      jobMeta = null;
      renderCurrentJob();
      if (nextActionCard) {
        nextActionCard.innerHTML = `<p class="warning">${html(err.message || 'Job data could not be loaded.')}</p>`;
      }
    });
  }
  if (viewName === 'settings' && !logsLoadedOnce) {
    logsLoadedOnce = true;
    refreshLogs().catch((err) => applyLogs({ marlinLog: [], lastError: err.message }));
  }
  if (scrollToLogs) {
    const logsGroup = document.querySelector('#logs-panel')?.closest('details.settings-group');
    if (logsGroup) logsGroup.open = true;
    requestAnimationFrame(() => {
      document.querySelector('#logs-panel')?.scrollIntoView({ behavior: 'smooth', block: 'start' });
    });
  }
}

function syncAppTelemetryDemand(viewName) {
  window.CncTelemetry?.setDemand('health', 'app-view', viewName === 'settings');
  window.CncTelemetry?.setDemand('job', 'app-view', viewName === 'job');
}

function setMachineConfigResult(message, error = false) {
  if (!machineConfigResult) return;
  machineConfigResult.textContent = message;
  machineConfigResult.classList.toggle('warning', error);
}

function areaText(area) {
  return area ? `X ${area.xMin}..${area.xMax}, Y ${area.yMin}..${area.yMax}, Z ${area.zMin}..${area.zMax} mm` : '-';
}

function renderMachineInfo(info) {
  if (!machineInfoSummary) return;
  const caps = info?.capabilities || {};
  if (saveMarlinEepromButton) {
    saveMarlinEepromButton.disabled = info?.available && caps.eeprom !== true;
    saveMarlinEepromButton.title = caps.eeprom === false ? 'Marlin M115 reports no EEPROM capability.' : '';
  }
  machineInfoSummary.innerHTML = `
    <dl>
      <dt>Status</dt><dd>${info?.refreshing ? 'Reading M115...' : info?.available ? 'Cached and available' : 'Not discovered'}</dd>
      <dt>Marlin</dt><dd>${html(info?.firmwareName || '-')}</dd>
      <dt>Machine</dt><dd>${html(info?.machineType || '-')}</dd>
      <dt>Physical area</dt><dd>${html(areaText(info?.full))}</dd>
      <dt>Workspace area</dt><dd>${html(areaText(info?.work))}</dd>
      <dt>Capabilities</dt><dd>${[
        caps.emergencyParser && 'Emergency parser', caps.arcs && 'Arcs', caps.autoreportPosition && 'Position autoreport',
        caps.eeprom && 'EEPROM', caps.sdCard && 'SD card', caps.motionModes && 'Motion modes',
      ].filter(Boolean).join(', ') || '-'}</dd>
      <dt>Discovery</dt><dd>${info?.lastError ? html(info.lastError) : info?.refreshedAtMs ? `uptime ${Math.round(info.refreshedAtMs / 1000)} sec` : 'cached from NVS or waiting'}</dd>
    </dl>`;
}

async function loadMachineInfo({ refresh = false } = {}) {
  if (refresh) {
    const queued = await fetch('/api/machine/refresh', { method: 'POST' });
    const queuedData = await readJson(queued);
    if (!queued.ok) throw new Error(queuedData.error || 'M115 refresh failed');
  }
  for (let attempt = 0; attempt < 30; attempt += 1) {
    const res = await fetch('/api/machine/info');
    const info = await readJson(res);
    if (!res.ok) throw new Error(info.error || 'Machine info failed');
    renderMachineInfo(info);
    if (!info.refreshing && (!refresh || info.available || info.lastError)) return info;
    await new Promise((resolve) => setTimeout(resolve, 500));
  }
  throw new Error('M115 discovery is still running');
}

async function sendDiagnostic(cmd) {
  const res = await fetch('/api/cmd', {
    method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ cmd }),
  });
  const data = await readJson(res);
  if (!res.ok || data.ok === false) throw new Error(data.error || `${cmd} failed`);
  return data.response || '';
}

function fillMachineConfig(config) {
  machineConfigForms.forEach((form) => {
    const values = config?.[form.dataset.machineGroup];
    if (!values) return;
    Object.entries(values).forEach(([name, value]) => {
      const input = form.elements.namedItem(name);
      if (input) input.value = value;
    });
  });
}

async function refreshMachineConfiguration() {
  await machineConfigPromise;
  if (refreshMachineConfigButton) refreshMachineConfigButton.disabled = true;
  try {
    const m503 = await sendDiagnostic('M503');
    const config = machineConfigModule.parseM503Configuration(m503);
    fillMachineConfig(config);
    if (config.M203 && motionSettingsModule) {
      const settings = motionSettingsModule.saveMotionSettings({ marlinMaxFeedrates: config.M203 });
      showTravelSpeed(settings.travelSpeedMmS, settings);
    }
    const m211 = await sendDiagnostic('M211');
    const endstops = machineConfigModule.parseM211State(m211);
    if (softwareEndstopStatus) {
      softwareEndstopStatus.textContent = endstops.enabled === null
        ? 'Software endstop state was not recognized.'
        : `Software endstops: ${endstops.enabled ? 'ON' : 'OFF'}`;
      softwareEndstopStatus.classList.toggle('warning', endstops.enabled !== true);
    }
    setMachineConfigResult('Configuration loaded from Marlin. Apply buttons change RAM only until M500 is used.');
  } finally {
    if (refreshMachineConfigButton) refreshMachineConfigButton.disabled = false;
  }
}

async function loadMachineSettings() {
  await Promise.all([motionSettingsPromise, machineConfigPromise]);
  await loadDeviceSettings();
  const info = await loadMachineInfo();
  if (info.refreshing) await loadMachineInfo();
  await refreshMachineConfiguration();
}

async function applyMachineGroup(form) {
  const group = form.dataset.machineGroup;
  const body = { group };
  [...form.elements].filter((item) => item.name).forEach((input) => { body[input.name] = Number(input.value); });
  const button = form.querySelector('button[type="submit"]');
  if (button) button.disabled = true;
  try {
    const res = await fetch('/api/machine/apply', {
      method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(body),
    });
    const data = await readJson(res);
    if (!res.ok || data.ok === false) throw new Error(data.error || `${group} apply failed`);
    setMachineConfigResult(`${data.command} applied to Marlin RAM. Use M500 below to keep it after restart.`);
  } finally {
    if (button) button.disabled = false;
  }
}

function routeFromHash() {
  const target = (window.location.hash || '').slice(1);
  if (target === 'job' && !currentJob) {
    history.replaceState(null, '', '#files');
    showView('files');
    return;
  }
  if (['files', 'job', 'logs', 'settings'].includes(target)) {
    showView(target);
    return;
  }
  showView(currentJob ? 'job' : 'files');
}

function requestedViewFromLocation() {
  const target = (window.location.hash || '').slice(1);
  if (['files', 'job', 'logs', 'settings'].includes(target)) return target;
  return currentJob ? 'job' : 'files';
}

async function resolveInitialView() {
  const requested = requestedViewFromLocation();
  if (requested === 'job') {
    const valid = await validateCurrentJobFile();
    if (!valid) {
      history.replaceState(null, '', '#files');
      return 'files';
    }
  }
  return requested;
}

function applyHealth(data) {
    const wifi = data.wifiMode && data.ipAddress ? `${data.wifiMode} ${data.ipAddress}` : 'WiFi unknown';
    if (health) health.textContent = `${data.firmwareVersion || data.firmware || 'Pendant'} | ${wifi}`;
    if (systemSummary) {
      systemSummary.innerHTML = `
        <dl>
          <dt>Firmware</dt><dd>${html(data.firmwareVersion || '-')}</dd>
          <dt>Build</dt><dd>${html(data.buildDate || '-')} ${html(data.buildTime || '')}</dd>
          <dt>WiFi</dt><dd>${html(wifi)}</dd>
          <dt>SSID</dt><dd>${html(data.ssid || '-')}</dd>
          <dt>Heap</dt><dd>${formatBytes(data.freeHeap || 0)}</dd>
          <dt>SD</dt><dd>${data.sdMounted ? `${formatBytes(data.sdFreeBytes)} free` : 'not mounted'}</dd>
        </dl>
      `;
    }
}

function applyJobStatus(data) {
  jobStatus = data;
  updateDeviceSettingsLock();
  if (!currentJob && jobStatus.gcodePath) {
    if (jobStatus.jobPath) {
      saveCurrentJob({ gcodePath: jobStatus.gcodePath, jobPath: jobStatus.jobPath });
    } else {
      uploadThumbnailPromise.then((thumbnail) => {
        if (!currentJob && jobStatus?.gcodePath) {
          saveCurrentJob({ gcodePath: jobStatus.gcodePath, jobPath: thumbnail.jobPathForUpload(jobStatus.gcodePath) });
        }
      }).catch(() => {});
    }
  }
}

async function loadJobMeta() {
  jobMeta = null;
  jobMetaLoadedForPath = '';
  if (!currentJob?.jobPath) return;
  try {
    const res = await fetch(`/api/download?path=${encodeURIComponent(currentJob.jobPath)}`);
    if (!res.ok) return;
    const loaded = await res.json();
    jobMeta = Number(loaded?.schemaVersion) === 3 && loaded.sourceGcodePath === currentJob.gcodePath ? loaded : null;
    if (!jobMeta) return;
    jobMetaLoadedForPath = currentJob.jobPath;
  } catch (err) {
    jobMeta = null;
    jobMetaLoadedForPath = '';
  }
}

async function validateCurrentJobFile() {
  if (!currentJob?.gcodePath) return false;
  const path = String(currentJob.gcodePath);
  const index = path.lastIndexOf('/');
  const parent = index > 0 ? path.slice(0, index) : '/gcode';
  try {
    const res = await fetch(`/api/files?path=${encodeURIComponent(parent)}`);
    const data = await readJson(res);
    const exists = res.ok && Array.isArray(data.items) &&
      data.items.some((item) => item.type === 'file' && item.path === path);
    if (exists) return true;
  } catch (err) {
    // Fall through: an unopenable current job must not leave an empty Job destination.
  }
  saveCurrentJob(null);
  jobMeta = null;
  return false;
}

function previewBounds(meta = jobMeta) {
  const bounds = meta?.preview?.bounds;
  return bounds?.placementBounds || bounds?.cutBounds || bounds?.rawTravelBounds || bounds || meta?.preview?.generatedRunBounds || null;
}

function warningCount(meta = jobMeta) {
  return (meta?.preview?.warnings || []).filter((warning) => !/G54 default workspace|default-workspace/i.test(String(warning?.message || warning))).length;
}

function hasWorkZero(meta = jobMeta) {
  return Boolean(meta?.workZero?.beforeG92 && meta?.workZero?.afterG92);
}

function hasZZero(meta = jobMeta) {
  return Boolean(meta?.toolZero?.afterG92Z?.rawM114 || meta?.toolZero?.capturedAt);
}

function dryRunDone(meta = jobMeta) {
  return meta?.verificationDecision?.result === 'complete';
}

function verificationLabel(meta = jobMeta) {
  const decision = meta?.verificationDecision;
  if (decision?.result !== 'complete') return 'Not chosen';
  if (decision.type === 'bounds') return 'Bounds complete';
  if (decision.type === 'aircut') return 'Full Aircut complete';
  if (decision.type === 'skipped') return 'Skipped deliberately';
  return 'Not chosen';
}

function armState(meta = jobMeta) {
  return meta?.arm?.state || 'NOT ARMED';
}

function activeRunNeedsUpdate(meta = jobMeta) {
  if (!meta) return false;
  if (activeRunModule?.assertCanUseActiveRunForExecution) {
    return !activeRunModule.assertCanUseActiveRunForExecution(meta).ok;
  }
  return meta?.activeRun?.mode === 'generated' &&
    (meta?.placement?.dirty || meta?.generatedValidation?.status !== 'valid');
}

function activeRun(meta = jobMeta) {
  if (activeRunModule?.getActiveRun) return activeRunModule.getActiveRun(meta || currentJob || {});
  return {
    mode: meta?.activeRun?.mode || 'source',
    path: meta?.activeRun?.path || currentJob?.gcodePath || '',
  };
}

function jobStateName() {
  const state = String(jobStatus?.state || 'UNKNOWN').toUpperCase();
  return ['STOPPED', 'COMPLETED', 'ERROR'].includes(state) ? 'IDLE' : state;
}

function activeZeroMeta(type, meta = jobMeta) {
  const id = type === 'zZero' ? meta?.activeZZeroId : meta?.activeWorkZeroId;
  return (meta?.zeroHistory || []).find((zero) => zero.id === id && zero.type === type) || null;
}

function latestRunMeta(meta = jobMeta) {
  return Array.isArray(meta?.runHistory) && meta.runHistory.length ? meta.runHistory[meta.runHistory.length - 1] : null;
}

function shortTime(value) {
  if (!value) return '-';
  const date = new Date(value);
  return Number.isNaN(date.getTime()) ? value : date.toLocaleString();
}

function hasNewerUnusedWorkZero(meta = jobMeta) {
  const zeros = (meta?.zeroHistory || []).filter((zero) => zero.type === 'workZero');
  if (zeros.length < 2) return false;
  return zeros.some((zero) => zero.id !== meta.activeWorkZeroId && !(zero.usedByRuns || []).length);
}

function nextAction() {
  if (readinessModule && Number(jobMeta?.schemaVersion) !== 3) {
    const readiness = readinessModule.buildJobReadiness(jobMeta || {}, {
      currentJob,
      jobStatus,
    });
    return readinessActionForDashboard(readiness.primaryAction);
  }
  const state = jobStateName();
  const lastRun = latestRunMeta();
  if (!currentJob?.gcodePath) return { label: 'Choose G-code File', view: 'files' };
  if (state === 'RUNNING' || state === 'PREPARING' || state === 'RESUMING') return { label: 'Monitor Job', view: 'job' };
  if (state === 'PAUSED_INTACT') return { label: 'Resume Job', api: '/api/job/resume' };
  if (state === 'RECOVERY_REQUIRED') return { label: 'Review Recovery', href: `${previewUrl()}#recovery` };
  if (!previewBounds()) return { label: 'Open Preview', href: previewUrl() };
  if (activeRunNeedsUpdate()) return { label: 'Update Run File', href: `${previewUrl()}#preview` };
  if (Number(jobMeta?.schemaVersion) === 3) return { label: 'Prepare & Cut', href: `${previewUrl()}#preflight` };
  if (!hasWorkZero()) return { label: 'Set Work Zero', href: `${previewUrl()}#preflight` };
  if (!hasZZero()) return { label: 'Set Z Zero', href: `${previewUrl()}#preflight` };
  if (jobMeta?.preflight?.state === 'NOT_READY') return { label: 'Review Preflight', href: `${previewUrl()}#preflight` };
  if (!dryRunDone()) return { label: 'Run Bounding Box', href: `${previewUrl()}#dryrun` };
  if (armState() !== 'ARMED') return { label: 'Review & Start Cut', href: `${previewUrl()}#run` };
  return { label: 'Start Cut', href: `${previewUrl()}#run` };
}

function previewUrl(path = currentJob?.gcodePath) {
  return `/preview.html?path=${encodeURIComponent(path || '')}`;
}

function readinessActionForDashboard(action = {}) {
  const target = action.target === 'dryrun' ? 'dry-run' : action.target;
  if (action.id === 'choose_file') return { label: action.label, view: 'files' };
  if (action.id === 'resume_job') return { label: action.label, api: '/api/job/resume' };
  if (action.id === 'monitor_job') return { label: action.label, view: 'job' };
  if (target === 'files') return { label: action.label || 'Choose G-code File', view: 'files' };
  if (target === 'run' && (action.id === 'start_cut' || action.id === 'arm_job')) return { label: action.label, href: `${previewUrl()}#run` };
  if (target === 'setup' || target === 'preview' || target === 'preflight' || target === 'dry-run' || target === 'arm' || target === 'run') {
    return { label: action.label || 'Open Job', href: `${previewUrl()}#${target}` };
  }
  return { label: action.label || 'Open Job', href: previewUrl() };
}

function dashboardReadiness() {
  if (!readinessModule || !currentJob || Number(jobMeta?.schemaVersion) === 3) return null;
  return readinessModule.buildJobReadiness(jobMeta || {}, {
    currentJob,
    jobStatus,
  });
}

async function postJob(url, message) {
  const res = await fetch(url, { method: 'POST' });
  const data = await readJson(res);
  if (!res.ok || data.ok === false) throw new Error(data.error || message || 'Job action failed');
  renderCurrentJob();
}

function renderCurrentJob() {
  if (clearCurrentJobButton) clearCurrentJobButton.hidden = !currentJob;
  if (!currentJobCard || !nextActionCard) return;

  if (!currentJob) {
    currentJobCard.innerHTML = `
      <h2>No active job</h2>
      <p class="form-hint">Choose a G-code file to open the guided workflow: Home, Place &amp; Safe Z, Zero XY/Z, Bounds/Aircut, and Cut.</p>
      <div class="job-actions">
        <a class="maintenance-link primary-action" href="#files" data-nav-target="files">Choose G-code File</a>
        <a class="maintenance-link" href="/files">Full File Manager</a>
      </div>
    `;
    nextActionCard.textContent = '';
    return;
  }

  const bounds = previewBounds();
  const feed = jobMeta?.feedOverride?.startPercent ?? jobStatus?.feedOverridePercent ?? 100;
  const state = jobStateName();
  const critical = window.LowRiderMachineBar?.lastCritical?.() || '';
  const activeWorkZero = activeZeroMeta('workZero');
  const activeZZero = activeZeroMeta('zZero');
  const run = activeRun();
  const readiness = dashboardReadiness();
  const lastRun = latestRunMeta();
  const savedRecoveries = Array.isArray(jobMeta?.recoveries)
    ? jobMeta.recoveries.filter((item) => !['abandoned', 'marked_finished', 'recovery_completed'].includes(item?.status)).length
    : 0;
  const lastRunBadge = lastRun?.state === 'stopped' || lastRun?.state === 'interrupted'
    ? '<span class="status-badge caution">Last run interrupted/stopped</span>'
    : '';
  currentJobCard.innerHTML = `
    <h2>${html(basename(currentJob.gcodePath))}</h2>
    <div class="mini-preview">
      <span>Preview</span>
      <a class="maintenance-link" href="${previewUrl()}">Open Full Preview</a>
    </div>
    <dl>
      <dt>Job state</dt><dd>${html(state)}</dd>
      <dt>Bounds</dt><dd>${bounds ? formatBounds(bounds) : 'Preview needed'}</dd>
      <dt>Feed override</dt><dd>${html(feed)}%</dd>
      <dt>Estimated time</dt><dd>${formatMinutes(jobMeta?.preview?.estimate?.effectiveSecondsWithOverride || jobMeta?.preview?.estimate?.nominalSeconds || jobMeta?.preview?.estimatedTimeSeconds)}</dd>
      <dt>Saved work zero</dt><dd>${activeWorkZero ? `${html(shortTime(activeWorkZero.capturedAt))} — activate in Prepare` : (hasWorkZero() ? 'Saved — activate in Prepare' : 'Missing')}</dd>
      <dt>Physical check</dt><dd>${html(verificationLabel())}</dd>
    </dl>
    <details class="diagnostics-panel">
      <summary>Advanced / Diagnostics</summary>
      <dl>
        <dt>Source file</dt><dd>${html(jobMeta?.sourceGcodePath || currentJob.gcodePath)}</dd>
        <dt>Run file</dt><dd>${html(run.path || currentJob.gcodePath)}</dd>
        <dt>Run mode</dt><dd>${html(run.mode || 'source')}</dd>
        <dt>Generated</dt><dd>${html(activeRunNeedsUpdate() ? 'Update required' : (jobMeta?.generatedValidation?.status || '-'))}</dd>
        <dt>Warnings</dt><dd>${warningCount()}</dd>
       <dt>Last run</dt><dd>${lastRun ? `${html(lastRun.state || 'started')} ${lastRunBadge}` : '-'}</dd>
        <dt>Saved recoveries</dt><dd>${savedRecoveries}</dd>
        <dt>Preparation</dt><dd>${readiness?.blockingReasons?.length ? readiness.blockingReasons.map((reason) => html(reason.message)).join('<br>') : 'Open Prepare & Cut for live checks'}</dd>
        <dt>Marlin critical</dt><dd>${html(critical || '-')}</dd>
      </dl>
    </details>
  `;

  const primary = nextAction();
  const buttonAttrs = primary.href
    ? `href="${primary.href}" class="maintenance-link primary-action"`
    : `href="#" class="maintenance-link primary-action" ${primary.api ? `data-primary-api="${primary.api}"` : `data-action-view="${primary.view || ''}"`}`;
  nextActionCard.innerHTML = `
    <h2>Next Action</h2>
    <a ${buttonAttrs}>${html(primary.label)}</a>
    <div class="secondary-actions">
      <a class="maintenance-link" href="${previewUrl()}">Full Preview</a>
      <a class="maintenance-link" href="${previewUrl()}#preview">Place & Rotate</a>
      ${hasNewerUnusedWorkZero() ? `<a class="maintenance-link" href="${previewUrl()}#preflight">Choose previous zero</a>` : ''}
      ${savedRecoveries ? `<a class="maintenance-link" href="${previewUrl()}#recovery">Saved recoveries (${savedRecoveries})</a>` : ''}
      <a class="maintenance-link" href="${previewUrl()}#preflight">Prepare & Cut</a>
      <a class="maintenance-link" href="#logs" data-nav-target="logs">Open Log</a>
    </div>
  `;
}

function fileBadges(item, meta = null) {
  const badges = typeof uploadThumbnailModule?.fileCardBadges === 'function'
    ? uploadThumbnailModule.fileCardBadges(meta)
    : [];
  return badges.map((badge) => `<span class="status-badge">${html(badge)}</span>`).join('');
}

function bindLauncherCard(row, actions, item) {
  let longPressTimer = null;
  let suppressClick = false;
  const setActionsOpen = (open) => {
    document.querySelectorAll('#launcher-list .file-card.expanded').forEach((other) => {
      if (other === row) return;
      other.classList.remove('expanded');
      const otherActions = other.querySelector('.file-actions');
      if (otherActions) otherActions.hidden = true;
    });
    row.classList.toggle('expanded', open);
    actions.hidden = !open;
  };
  const clearLongPress = () => {
    if (longPressTimer) clearTimeout(longPressTimer);
    longPressTimer = null;
  };
  row.addEventListener('contextmenu', (event) => {
    event.preventDefault();
    setActionsOpen(true);
  });
  row.addEventListener('pointerdown', (event) => {
    if (event.button !== 0 || event.target.closest('.file-actions')) return;
    suppressClick = false;
    clearLongPress();
    longPressTimer = setTimeout(() => {
      suppressClick = true;
      setActionsOpen(true);
    }, FILE_LONG_PRESS_MS);
  });
  ['pointerup', 'pointercancel', 'pointerleave', 'dragstart'].forEach((name) => row.addEventListener(name, clearLongPress));
  row.addEventListener('click', (event) => {
    if (event.target.closest('.file-actions')) return;
    if (suppressClick) {
      suppressClick = false;
      event.preventDefault();
      return;
    }
    if (event.shiftKey) {
      event.preventDefault();
      setActionsOpen(true);
      return;
    }
    if (item.type === 'dir') loadFiles(item.path);
    else openJob(item.path);
  });
  row.addEventListener('keydown', (event) => {
    if (!['Enter', ' '].includes(event.key) || event.target.closest('.file-actions')) return;
    event.preventDefault();
    if (item.type === 'dir') loadFiles(item.path);
    else openJob(item.path);
  });
}

async function fileMetadataFor(item) {
  if (!isGcodeFile(item)) return null;
  const thumbnail = uploadThumbnailModule || await uploadThumbnailPromise;
  uploadThumbnailModule = thumbnail;
  try {
    const jobPath = typeof thumbnail?.jobPathForUpload === 'function'
      ? thumbnail.jobPathForUpload(item.path)
      : `/jobs/${basename(item.path)}.job.json`;
    const res = await fetch(`/api/download?path=${encodeURIComponent(jobPath)}`);
    if (res.ok) {
      const loaded = await res.json();
      if (loaded?.sourceGcodePath === item.path) return loaded;
    }
  } catch (err) {
    // A thumbnail may still exist even when this file has no current Job JSON.
  }
  const thumbnailPath = thumbnail.thumbnailPathFor(item.name || basename(item.path));
  const thumbnailRes = await fetch(thumbnailUrl(thumbnailPath)).catch(() => null);
  return thumbnailRes?.ok ? { sourceGcodePath: item.path, thumbnailPath } : null;
}

async function renderFiles(items, generation) {
  const isCurrent = () => generation === filesLoadGeneration;
  // Defensively de-duplicate by path before rendering so a buggy backend or an
  // overlapping render can never surface the same file twice.
  const seenPaths = new Set();
  const uniqueItems = (items || []).filter((item) => {
    if (!item?.path || seenPaths.has(item.path)) return false;
    seenPaths.add(item.path);
    return true;
  });
  const gcodeItems = uniqueItems.filter((item) => item.type === 'dir' || isGcodeFile(item));
  if (!gcodeItems.length) {
    if (isCurrent()) launcherList.textContent = 'No G-code files found in /gcode.';
    return;
  }

  const metas = await Promise.all(gcodeItems.map((item) => fileMetadataFor(item)));
  if (generation !== filesLoadGeneration) return;

  // Build the whole list off-DOM and commit once, so the previous list stays
  // visible (and atomic) until the new render fully replaces it.
  const fragment = document.createDocumentFragment();
  gcodeItems.forEach((item, index) => {
    const meta = metas[index];
    const row = document.createElement('article');
    row.className = 'file-row file-card compact-row';
    row.dataset.path = item.path;
    row.tabIndex = 0;
    row.setAttribute('role', 'button');
    const thumb = item.type === 'dir'
      ? '<span class="thumb-placeholder" aria-hidden="true">Folder</span>'
      : meta?.thumbnailPath
        ? `<img class="thumb-image" src="${html(thumbnailUrl(meta.thumbnailPath, meta.updatedAt || ''))}" alt="">`
        : '<span class="thumb-placeholder" aria-hidden="true">No preview</span>';
    row.innerHTML = `
      <div class="file-name file-main">
        ${thumb}
        <span>
          <strong>${html(item.type === 'dir' ? `${item.name}/` : item.name)}</strong>
          <small>${item.type === 'file' ? formatBytes(item.size) : 'folder'}</small>
          <span class="badge-row">${fileBadges(item, meta)}</span>
        </span>
      </div>
      <div class="file-actions" hidden></div>
    `;
    const actions = row.querySelector('.file-actions');
    actions.innerHTML = item.type === 'file' ? `
      <button type="button" data-rename>Rename</button>
      <a class="maintenance-link" href="/api/download?path=${encodeURIComponent(item.path)}">Download</a>
      ${isGcodeFile(item) ? '<button type="button" data-regenerate>Refresh preview</button>' : ''}
      <button type="button" data-view-raw>Details</button>
      <button type="button" data-delete class="danger-button">Delete</button>
    ` : '';
    bindLauncherCard(row, actions, item);
    actions.querySelector('[data-rename]')?.addEventListener('click', () => renameFile(item.path));
    actions.querySelector('[data-regenerate]')?.addEventListener('click', async (event) => {
      const btn = event.currentTarget;
      btn.disabled = true;
      btn.textContent = 'Updating…';
      try {
        const thumbnail = uploadThumbnailModule || await uploadThumbnailPromise;
        uploadThumbnailModule = thumbnail;
        const updated = await thumbnail.regenerateFileThumbnailAndMetadata(item.path);
        const nextUrl = thumbnailUrl(updated.thumbnailPath, updated.updatedAt || Date.now());
        const thumbHost = row.querySelector('.file-main');
        const oldThumb = thumbHost?.querySelector('.thumb-image, .thumb-placeholder');
        if (oldThumb) {
          const img = document.createElement('img');
          img.className = 'thumb-image';
          img.src = nextUrl;
          img.alt = '';
          oldThumb.replaceWith(img);
        }
        const badgeRow = row.querySelector('.badge-row');
        if (badgeRow) badgeRow.innerHTML = fileBadges(item, updated);
        row.classList.remove('expanded');
        actions.hidden = true;
      } catch (err) {
        alert(`Refresh preview failed: ${err.message}`);
      } finally {
        btn.disabled = false;
        btn.textContent = 'Refresh preview';
      }
    });
    actions.querySelector('[data-view-raw]')?.addEventListener('click', () => {
      const preview = meta?.preview;
      alert(`${item.path}\n${formatBytes(item.size)}\nWarnings: ${preview?.warnings?.length || 0}\nEstimate: ${formatMinutes(preview?.estimate?.effectiveSecondsWithOverride || preview?.estimate?.nominalSeconds)}\nBounds: ${formatBounds(preview?.bounds?.placementBounds || preview?.bounds)}`);
    });
    actions.querySelector('[data-delete]')?.addEventListener('click', () => deleteFile(item.path));
    actions.querySelectorAll('a, button').forEach((control) => control.addEventListener('click', (event) => event.stopPropagation()));
    fragment.append(row);
  });
  launcherList.replaceChildren(fragment);
}

async function loadFiles(path = '/gcode') {
  if (filesInFlight?.path === path && filesInFlight.generation === filesLoadGeneration) {
    return filesInFlight.promise;
  }
  const generation = ++filesLoadGeneration;
  const promise = filesLoadRequest(path, generation);
  filesInFlight = { path, generation, promise };
  try {
    return await promise;
  } finally {
    if (filesInFlight?.promise === promise) filesInFlight = null;
  }
}

async function filesLoadRequest(path, generation) {
  const isCurrent = () => generation === filesLoadGeneration;
  try {
    const res = await fetch(`/api/files?path=${encodeURIComponent(path)}`);
    const data = await readJson(res);
    if (!isCurrent()) return;                       // stale: do nothing at all
    if (!res.ok) {
      launcherList.textContent = data.error || 'Could not list files.';
      filesLoadedPath = '';
      return;
    }
    const status = await fetch('/api/sd/status').then(readJson).catch(() => null);
    if (!isCurrent()) return;
    if (sdStatusEl && status?.mounted) {
      sdStatusEl.textContent = `${status.cardType} | ${formatBytes(status.freeBytes)} free`;
    }
    await renderFiles(data.items || [], generation);
    if (!isCurrent()) return;
    filesLoadedPath = path;
  } catch (err) {
    if (!isCurrent()) return;                       // stale failure must not clobber the newer view
    throw err;
  }
}

async function ensureFilesViewData(path = activeFilePath || '/gcode') {
  const targetPath = path || '/gcode';
  if (filesLoadedPath === targetPath && launcherList?.childElementCount) return;
  await loadFiles(targetPath);
}

async function ensureJobViewData() {
  if (!currentJob) {
    jobMeta = null;
    jobMetaLoadedForPath = '';
    renderCurrentJob();
    return;
  }
  const valid = await validateCurrentJobFile();
  if (!valid) {
    renderCurrentJob();
    routeFromHash();
    return;
  }
  if (jobMetaLoadedForPath !== currentJob.jobPath) await loadJobMeta();
  renderCurrentJob();
}

async function openJob(gcodePath) {
  const thumbnail = uploadThumbnailModule || await uploadThumbnailPromise;
  uploadThumbnailModule = thumbnail;
  const jobPath = thumbnail.jobPathForUpload(gcodePath);
  saveCurrentJob({ gcodePath, jobPath });
  await publishSelectedJob(gcodePath, jobPath);
  window.location.href = previewUrl(gcodePath);
}

async function deleteFile(path) {
  if (!confirm(`Delete ${basename(path)}?`)) return;
  const res = await fetch('/api/delete', {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({ path }),
  });
  const data = await readJson(res).catch(() => ({}));
  if (!res.ok) alert(data.error || 'Delete failed');
  await loadFiles();
}

async function renameFile(path) {
  const oldName = basename(path);
  const nextName = prompt('Rename to:', oldName);
  if (!nextName || nextName === oldName) return;
  if (nextName.includes('/') || nextName.includes('\\') || nextName.includes('..')) {
    alert('Unsafe file name');
    return;
  }
  const parent = path.slice(0, path.lastIndexOf('/')) || '/gcode';
  const res = await fetch('/api/rename', {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({ from: path, to: `${parent}/${nextName}` }),
  });
  const data = await readJson(res).catch(() => ({}));
  if (!res.ok) alert(data.error || 'Rename failed');
  await loadFiles(parent);
}

async function uploadTextFile(path, text, contentType = 'application/json') {
  const parent = path.slice(0, path.lastIndexOf('/')) || '/jobs';
  const name = basename(path);
  const form = new FormData();
  form.append('path', parent);
  form.append('file', new File([text], name, { type: contentType }));
  const res = await fetch('/api/upload?overwrite=true', { method: 'POST', body: form });
  const data = await readJson(res).catch(() => ({}));
  if (!res.ok) throw new Error(data.error || `Upload failed for ${path}`);
  return data;
}

async function loadExistingJob(path) {
  try {
    const res = await fetch(`/api/download?path=${encodeURIComponent(path)}`);
    if (!res.ok) return null;
    return await res.json();
  } catch (err) {
    return null;
  }
}

async function saveUploadPreviewMetadata(gcodePath, fileName) {
  if (!pendingUploadPreview?.metadata || !pendingUploadPreview?.pngBlob) return;
  const [mod, thumbnail] = await Promise.all([toolpathModulePromise, uploadThumbnailPromise]);
  if (!mod || !thumbnail) return;

  const jobPath = thumbnail.jobPathForUpload(gcodePath);
  const existing = await loadExistingJob(jobPath);
  let thumbnailPath = null;
  try {
    await fetch('/api/mkdir', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ path: '/jobs/thumbs' }),
    });
    thumbnailPath = thumbnail.thumbnailPathFor(fileName);
    await uploadTextFile(thumbnailPath, pendingUploadPreview.pngBlob, 'image/png');
  } catch (err) {
    thumbnailPath = null;
  }

  const nextJob = thumbnail.mergeUploadedFileMetadata(existing, {
    gcodePath,
    jobPath,
    thumbnailPath,
    preview: pendingUploadPreview.metadata,
  });
  await uploadTextFile(jobPath, JSON.stringify(nextJob, null, 2));
}

function canvasPngBlob(canvas) {
  return new Promise((resolve, reject) => {
    canvas.toBlob((blob) => blob ? resolve(blob) : reject(new Error('Browser could not encode PNG.')), 'image/png');
  });
}

async function analyzeSelectedUploadFile() {
  const token = ++uploadAnalysisToken;
  pendingUploadPreview = null;
  if (!uploadPreviewEl) return;
  uploadPreviewEl.hidden = true;
  uploadPreviewEl.textContent = '';
  const file = uploadFile?.files?.[0];
  if (!file) {
    if (uploadSubmitButton) uploadSubmitButton.disabled = false;
    return;
  }
  if (uploadSubmitButton) uploadSubmitButton.disabled = true;

  const [mod, thumbnail] = await Promise.all([toolpathModulePromise, uploadThumbnailPromise]);
  if (!mod || !thumbnail) {
    uploadPreviewEl.hidden = false;
    uploadPreviewEl.textContent = 'ToolpathModel is unavailable; upload will still work without preview metadata.';
    if (uploadSubmitButton) uploadSubmitButton.disabled = false;
    return;
  }

  try {
    const source = await file.text();
    if (token !== uploadAnalysisToken) return;
    const model = mod.parseGCodeToToolpath(source);
    const metadata = mod.buildPreviewMetadata(model);
    uploadPreviewEl.hidden = false;
    uploadPreviewEl.innerHTML = `
      <div class="upload-thumb"><canvas width="128" height="128" aria-label="Selected G-code thumbnail preview"></canvas></div>
      <dl>
        <dt>Placement bounds</dt><dd>${html(formatBounds(metadata.bounds.placementBounds))}</dd>
        <dt>Warnings</dt><dd>${metadata.warnings.length}</dd>
        <dt>Feed</dt><dd>${metadata.feed.commandCount ? `F${metadata.feed.min}..F${metadata.feed.max}` : '-'}</dd>
        <dt>Estimated time</dt><dd>${formatMinutes(metadata.estimate.nominalSeconds)}</dd>
      </dl>
      <p class="warning">Estimate is approximate. Review warnings before running.</p>
    `;
    const canvas = uploadPreviewEl.querySelector('canvas');
    mod.renderToolpathToCanvas(model, canvas, {
      width: thumbnail.THUMBNAIL_SIZE,
      height: thumbnail.THUMBNAIL_SIZE,
      viewMode: (await thumbnailSettingsPromise).loadThumbnailViewMode(),
    });
    const pngBlob = await canvasPngBlob(canvas);
    if (token !== uploadAnalysisToken) return;
    pendingUploadPreview = { model, metadata, pngBlob };
  } catch (err) {
    uploadPreviewEl.hidden = false;
    uploadPreviewEl.textContent = `Could not analyze file: ${err.message}`;
  } finally {
    if (token === uploadAnalysisToken && uploadSubmitButton) uploadSubmitButton.disabled = false;
  }
}

async function uploadGcode(event) {
  event.preventDefault();
  if (!uploadFile?.files?.length) return;
  const file = uploadFile.files[0];
  const form = new FormData();
  form.append('path', '/gcode');
  form.append('file', file);
  const res = await fetch('/api/upload?overwrite=true', { method: 'POST', body: form });
  const data = await readJson(res).catch(() => ({}));
  if (!res.ok) alert(data.error || 'Upload failed');
  else {
    try {
      await saveUploadPreviewMetadata(`/gcode/${file.name}`, file.name);
    } catch (err) {
      alert(`G-code uploaded, but preview metadata was not saved: ${err.message}`);
    }
  }
  uploadForm.reset();
  uploadForm.hidden = true;
  uploadAnalysisToken += 1;
  if (uploadPreviewEl) uploadPreviewEl.hidden = true;
  pendingUploadPreview = null;
  await loadFiles();
}

function applyLogs(data) {
    const entries = Array.isArray(data.entries) ? data.entries.slice(-80) : [];
    if (criticalLogEl) {
      criticalLogEl.hidden = !data.lastCritical;
      criticalLogEl.textContent = data.lastCritical ? `Critical: ${data.lastCritical}` : '';
    }
    if (marlinLogEl) {
      marlinLogEl.textContent = entries.length
        ? entries.map((entry) => {
          const prefix = entry.level === 'error' || entry.level === 'warning'
            ? '!'
            : entry.direction === 'tx' ? '->' : '<-';
          return `${entry.time || '-'} ${prefix}${entry.priority ? ' priority' : ''} ${entry.text || ''}`;
        }).join('\n')
        : 'No recent Marlin log entries.';
    }
}

async function refreshLogs() {
  try {
    const data = window.CncTelemetry
      ? await window.CncTelemetry.diagnosticRequest('log')
      : await readJson(await fetch('/api/marlin/log'));
    const entries = Array.isArray(data.entries) ? data.entries.slice(-80) : [];
    if (diagnosticMarlinLogEl) {
      diagnosticMarlinLogEl.textContent = entries.length
        ? entries.map((entry) => `${entry.time || '-'} ${entry.direction === 'tx' ? '->' : '<-'} ${entry.text || ''}`).join('\n')
        : 'Diagnostic snapshot contains no log entries.';
    }
  } catch (err) {
    if (diagnosticMarlinLogEl) diagnosticMarlinLogEl.textContent = `Diagnostic log unavailable: ${err.message}`;
  }
}

clearCurrentJobButton?.addEventListener('click', () => {
  saveCurrentJob(null);
  jobMeta = null;
  publishSelectedJob('', '').catch(() => {});
  renderCurrentJob();
  showView('files');
});

window.addEventListener('cnc-selected-job-changed', (event) => {
  const next = event.detail?.gcodePath ? event.detail : null;
  if (currentJob?.gcodePath === next?.gcodePath && currentJob?.jobPath === next?.jobPath) return;
  saveCurrentJob(next);
  jobMeta = null;
  jobMetaLoadedForPath = '';
  ensureJobViewData().catch(() => {});
});
refreshFilesButton?.addEventListener('click', () => loadFiles());
uploadTriggerButton?.addEventListener('click', () => uploadFile?.click());
uploadForm?.addEventListener('submit', uploadGcode);
uploadFile?.addEventListener('change', () => {
  if (uploadForm) uploadForm.hidden = !uploadFile?.files?.length;
  analyzeSelectedUploadFile().catch((err) => {
    if (uploadPreviewEl) {
      uploadPreviewEl.hidden = false;
      uploadPreviewEl.textContent = `Could not analyze file: ${err.message}`;
    }
  });
});
refreshLogsButton?.addEventListener('click', refreshLogs);
travelSpeedInput?.addEventListener('input', (event) => saveTravelSpeed(event.currentTarget.value));
travelSpeedNumberInput?.addEventListener('change', (event) => saveTravelSpeed(event.currentTarget.value));
readMarlinLimitsButton?.addEventListener('click', async () => {
  if (!motionSettingsModule) return;
  readMarlinLimitsButton.disabled = true;
  const isGrbl = currentControllerState?.type === 'grbl';
  try {
    const res = await fetch('/api/cmd', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: isGrbl ? JSON.stringify({ cmd: '$$' }) : JSON.stringify({ cmd: 'M503' }),
    });
    const data = await readJson(res);
    if (!res.ok || data.ok === false) throw new Error(data.error || `${isGrbl ? '$$' : 'M503'} failed`);
    if (isGrbl) {
      const m110 = String(data.response || '').match(/\$110=(\d+(?:\.\d+)?)/);
      const m111 = String(data.response || '').match(/\$111=(\d+(?:\.\d+)?)/);
      const xMmS = m110 ? Number(m110[1]) / 60 : null;
      const yMmS = m111 ? Number(m111[1]) / 60 : null;
      if (xMmS && yMmS) {
        const settings = motionSettingsModule.saveMotionSettings({ marlinMaxFeedrates: { x: xMmS, y: yMmS } });
        showTravelSpeed(settings.travelSpeedMmS, settings);
        dispatchEvent(new CustomEvent('cnc-motion-settings-change', { detail: settings }));
      }
      if (travelSpeedStatus) travelSpeedStatus.textContent = `Read GRBL $$ limits${xMmS ? ` (X ${xMmS.toFixed(0)} mm/s, Y ${yMmS.toFixed(0)} mm/s)` : ''}.`;
    } else {
      const limits = motionSettingsModule.parseMarlinMaxFeedrates(data.response || '');
      if (!limits) throw new Error('M503 response did not contain usable M203 X/Y limits');
      const settings = motionSettingsModule.saveMotionSettings({ marlinMaxFeedrates: limits });
      showTravelSpeed(settings.travelSpeedMmS, settings);
      dispatchEvent(new CustomEvent('cnc-motion-settings-change', { detail: settings }));
    }
  } catch (err) {
    if (travelSpeedStatus) travelSpeedStatus.textContent = `Could not read controller limits: ${err.message}`;
  } finally {
    readMarlinLimitsButton.disabled = false;
  }
});
refreshMachineInfoButton?.addEventListener('click', async () => {
  refreshMachineInfoButton.disabled = true;
  try {
    await loadMachineInfo({ refresh: true });
  } catch (err) {
    setMachineConfigResult(err.message, true);
  } finally {
    refreshMachineInfoButton.disabled = false;
  }
});
refreshMachineConfigButton?.addEventListener('click', () => {
  refreshMachineConfiguration().catch((err) => setMachineConfigResult(err.message, true));
});
machineConfigForms.forEach((form) => form.addEventListener('submit', (event) => {
  event.preventDefault();
  applyMachineGroup(form).catch((err) => setMachineConfigResult(err.message, true));
}));
saveMarlinEepromButton?.addEventListener('click', async () => {
  saveMarlinEepromButton.disabled = true;
  try {
    const res = await fetch('/api/machine/save', { method: 'POST' });
    const data = await readJson(res);
    if (!res.ok || data.ok === false) throw new Error(data.error || 'M500 failed');
    setMachineConfigResult('M500 succeeded. Applied Marlin settings are now stored in EEPROM.');
  } catch (err) {
    setMachineConfigResult(err.message, true);
  } finally {
    saveMarlinEepromButton.disabled = false;
  }
});
toolChangeHandlingInput?.addEventListener('change', updateToolChangeSettingsVisibility);
touchPlateEnabledInput?.addEventListener('change', updateToolChangeSettingsVisibility);
toolChangeSettingsForm?.addEventListener('submit', (event) => {
  saveToolChangeSettings(event).catch((err) => {
    if (toolChangeSettingsResult) toolChangeSettingsResult.textContent = err.message;
  });
});
thumbnailViewMode?.addEventListener('change', async () => {
  const settings = await thumbnailSettingsPromise;
  const mode = settings.saveThumbnailViewMode(thumbnailViewMode.value);
  thumbnailViewMode.value = mode;
  if (thumbnailViewStatus) {
    thumbnailViewStatus.textContent = `${mode.toUpperCase()} will be used for newly generated thumbnails. Existing stored PNGs are unchanged.`;
  }
});
deviceHostnameInput?.addEventListener('input', updateDeviceUrlPreview);
deviceSettingsForm?.addEventListener('submit', saveDeviceSettings);
restartDeviceButton?.addEventListener('click', restartDevice);
document.addEventListener('click', (event) => {
  const apiTarget = event.target.closest('[data-primary-api]');
  if (apiTarget) {
    event.preventDefault();
    postJob(apiTarget.dataset.primaryApi, apiTarget.textContent.trim()).catch((err) => {
      if (nextActionCard) {
        const error = document.createElement('p');
        error.className = 'warning';
        error.textContent = err.message || String(err);
        nextActionCard.append(error);
      }
    });
    return;
  }
  const target = event.target.closest('[data-nav-target], [data-action-view]');
  if (!target) return;
  const view = target.dataset.navTarget || target.dataset.actionView;
  if (!view) return;
  const href = target.getAttribute('href');
  if (href === `#${view}`) {
    // Hash links let the router own the transition: the browser updates the
    // hash and hashchange routes the view. When the hash already matches, no
    // hashchange fires, so refresh the view directly (so an error state can be
    // retried).
    if ((window.location.hash || '') === href) showView(view);
    return;
  }
  event.preventDefault();
  showView(view);
});
window.addEventListener('hashchange', routeFromHash);

manageLicenseBtn?.addEventListener('click', () => {
  window.CncModules?.openLicenseDialog?.('');
});

toggleMockLicenseBtn?.addEventListener('click', () => {
  const lic = window.CncModules?.getState?.().license;
  window.CncModules?.setMockMode?.(lic?.mockUnlockAll ? 'free' : 'pro');
});

modulesListEl?.addEventListener('click', (event) => {
  const btn = event.target.closest('[data-unlock-module]');
  if (btn) {
    window.CncModules?.openLicenseDialog?.(btn.dataset.unlockModule || '');
  }
});

const mountedSettingsPanels = new Map();
const loadingSettingsPanels = new Set();

function appVersionSearchSuffix() {
  try {
    const badge = document.querySelector('#ui-version-badge')?.textContent || '';
    const m = badge.match(/UI\s+(\d{4})\.(\d{2})\.(\d{2})-(\d+)/);
    return m ? `?v=${m[1]}${m[2]}${m[3]}-${m[4]}` : '';
  } catch (err) {
    return '';
  }
}

async function syncSettingsPanelSlots(detail = window.CncModules?.getState?.()) {
  const slotEl = document.querySelector('#settings-panels-slot');
  if (!slotEl) return;
  const mods = (detail?.modules || [])
    .filter((m) => m?.settingsPanel?.script)
    .sort((a, b) => (Number(a.settingsPanel.order) || 50) - (Number(b.settingsPanel.order) || 50));
  const wantedIds = new Set(mods.map((m) => m.id));

  for (const [id, entry] of mountedSettingsPanels.entries()) {
    if (!wantedIds.has(id)) {
      entry.plugin?.unmount?.();
      entry.wrapper?.remove();
      mountedSettingsPanels.delete(id);
    }
  }

  const versionSuffix = appVersionSearchSuffix();
  for (const mod of mods) {
    if (mountedSettingsPanels.has(mod.id)) {
      mountedSettingsPanels.get(mod.id)?.plugin?.syncLockState?.();
      continue;
    }
    if (loadingSettingsPanels.has(mod.id)) continue;
    loadingSettingsPanels.add(mod.id);
    try {
      const rawScript = mod.settingsPanel.script;
      const importUrl = versionSuffix && !rawScript.includes('?') ? `${rawScript}${versionSuffix}` : rawScript;
      const loaded = await import(/* @vite-ignore */ importUrl);
      if (typeof loaded?.mountSettingsPanel === 'function') {
        const wrapper = document.createElement('div');
        wrapper.dataset.settingsModule = mod.id;
        wrapper.dataset.order = String(Number(mod.settingsPanel.order) || 50);
        const beforeNode = [...slotEl.children].find((child) => Number(child.dataset.order || 50) > Number(wrapper.dataset.order));
        if (beforeNode) slotEl.insertBefore(wrapper, beforeNode);
        else slotEl.appendChild(wrapper);

        const plugin = loaded.mountSettingsPanel({
          host: wrapper,
          moduleId: mod.id,
          isUnlocked: () => (window.CncModules ? window.CncModules.isUnlocked(mod.id) : false),
          openLicenseDialog: () => window.CncModules?.openLicenseDialog?.(mod.id),
        });
        mountedSettingsPanels.set(mod.id, { plugin, wrapper });
      }
    } catch (err) {
      console.warn(`Settings panel load failed (${mod.id}):`, err);
    } finally {
      loadingSettingsPanels.delete(mod.id);
    }
  }
}

void syncSettingsPanelSlots();

window.addEventListener('cnc-modules-changed', (event) => {
  renderModulesLicensePanel(event.detail);
  void syncSettingsPanelSlots(event.detail);
});

function applyControllerCapabilitiesToSettings(ctrl) {
  if (!ctrl || !controllerAdapterModule) return;
  const hasMarlinConfig = controllerAdapterModule.hasCapability(ctrl, 'marlinMotionConfig');
  if (machineConfigPanel) {
    machineConfigPanel.hidden = !hasMarlinConfig;
  }
  if (readMarlinLimitsButton) {
    readMarlinLimitsButton.textContent = ctrl.type === 'grbl'
      ? 'Read Limits from GRBL ($$)'
      : 'Read Limits from Marlin (M503)';
  }
  if (refreshMachineInfoButton) {
    refreshMachineInfoButton.textContent = ctrl.type === 'grbl' ? 'Refresh Info ($I)' : 'Refresh M115';
  }
}

function renderControllerSettings(raw) {
  if (!controllerAdapterModule || !raw) return;
  const ctrl = controllerAdapterModule.normalizeControllerState(raw);
  currentControllerState = ctrl;
  if (controllerActiveBadge) {
    controllerActiveBadge.textContent = `${ctrl.type.toUpperCase()} · ${controllerAdapterModule.formatMotionStateLabel(ctrl)}`;
  }
  if (controllerModeSelect && document.activeElement !== controllerModeSelect) {
    controllerModeSelect.value = ctrl.mode;
  }
  if (controllerTypeSelect && document.activeElement !== controllerTypeSelect) {
    controllerTypeSelect.value = ctrl.selectedType === 'auto' ? ctrl.type : ctrl.selectedType;
  }
  if (controllerBaudSelect && document.activeElement !== controllerBaudSelect) {
    controllerBaudSelect.value = String(ctrl.configuredBaudrate || 0);
  }
  if (controllerSettingsStatus) {
    controllerSettingsStatus.textContent =
      `Active: ${ctrl.identity} (${ctrl.type.toUpperCase()}) at ${ctrl.baudrate} bps · Motion: ${controllerAdapterModule.formatMotionStateLabel(ctrl)}${ctrl.detectedType && ctrl.detectedType !== 'unknown' ? ` · Detected: ${ctrl.detectedType.toUpperCase()}` : ''}`;
  }
  if (controllerCapabilitiesList) {
    const summary = controllerAdapterModule.getControllerCapabilitiesSummary(ctrl.capabilities);
    controllerCapabilitiesList.innerHTML = summary
      .map((item) => `<span class="controller-cap-pill ${item.supported ? 'is-supported' : ''}">${html(item.label)}</span>`)
      .join('');
  }
  applyControllerCapabilitiesToSettings(ctrl);
}

async function loadControllerConfig() {
  controllerAdapterModule ||= await controllerAdapterPromise;
  const res = await fetch('/api/controller');
  const data = await readJson(res);
  if (res.ok) renderControllerSettings(data);
  return data;
}

controllerApplyBtn?.addEventListener('click', async () => {
  controllerAdapterModule ||= await controllerAdapterPromise;
  controllerApplyBtn.disabled = true;
  try {
    const res = await fetch('/api/controller', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({
        mode: controllerModeSelect?.value || 'manual',
        type: controllerTypeSelect?.value || 'marlin',
        baudrate: Number(controllerBaudSelect?.value || 0),
      }),
    });
    const data = await readJson(res);
    if (!res.ok || data.ok === false) throw new Error(data.error || 'Failed to apply controller');
    renderControllerSettings(data);
    await loadMachineInfo().catch(() => {});
  } catch (err) {
    if (controllerSettingsStatus) controllerSettingsStatus.textContent = err.message;
  } finally {
    controllerApplyBtn.disabled = false;
  }
});

controllerDetectBtn?.addEventListener('click', async () => {
  controllerAdapterModule ||= await controllerAdapterPromise;
  controllerDetectBtn.disabled = true;
  if (controllerSettingsStatus) controllerSettingsStatus.textContent = 'Probing UART for Marlin / GRBL...';
  try {
    const res = await fetch('/api/controller/detect', { method: 'POST' });
    const data = await readJson(res);
    if (!res.ok || data.ok === false) throw new Error(data.error || 'Auto-detect failed');
    renderControllerSettings(data);
  } catch (err) {
    if (controllerSettingsStatus) controllerSettingsStatus.textContent = err.message;
  } finally {
    controllerDetectBtn.disabled = false;
  }
});

function updateGpioPinWarning() {
  if (!gpioPinWarning || !gpioConfigModule) return;
  const pinNum = Number(gpioPinSelect?.value || 0);
  const desc = gpioConfigModule.findPinDescriptor(gpioState.boardProfile, pinNum);
  if (!desc) {
    gpioPinWarning.textContent = '';
    return;
  }
  const caps = [
    desc.canInput ? 'IN' : null,
    desc.canOutput ? 'OUT' : null,
    desc.canPwm ? 'PWM' : null,
    desc.canAnalog ? 'ADC' : null,
  ].filter(Boolean).join('/');
  const notes = [caps ? `Capabilities: ${caps}` : ''];
  if (desc.warning) notes.push(`Warning: ${desc.warning}`);
  if (desc.reserved) notes.push(`Reserved: ${desc.reserveReason || 'system'}`);
  gpioPinWarning.textContent = notes.filter(Boolean).join(' · ');
}

function populateGpioSelectors(profileId) {
  if (!gpioConfigModule) return;
  const pins = gpioConfigModule.getBoardPins(profileId);
  if (gpioPinSelect) {
    const prev = gpioPinSelect.value;
    gpioPinSelect.innerHTML = pins
      .map((p) => {
        const suffix = p.reserved ? ` (Reserved: ${p.reserveReason || 'system'})` : (p.warning ? ` (${p.warning})` : '');
        return `<option value="${p.pin}" ${p.reserved ? 'disabled' : ''}>${html(p.label + suffix)}</option>`;
      })
      .join('');
    const firstFree = pins.find((p) => !p.reserved);
    if (prev && pins.some((p) => String(p.pin) === String(prev) && !p.reserved)) {
      gpioPinSelect.value = prev;
    } else if (firstFree) {
      gpioPinSelect.value = String(firstFree.pin);
    }
  }
  if (gpioFunctionSelect && !gpioFunctionSelect.options.length) {
    gpioFunctionSelect.innerHTML = gpioConfigModule.GPIO_FUNCTIONS
      .map((f) => `<option value="${html(f.id)}">${html(f.label)} (${f.direction})</option>`)
      .join('');
  }
  if (gpioModeSelect && !gpioModeSelect.options.length) {
    gpioModeSelect.innerHTML = gpioConfigModule.GPIO_MODES
      .map((m) => `<option value="${html(m.id)}">${html(m.label)}</option>`)
      .join('');
  }
  if (gpioPullSelect && !gpioPullSelect.options.length) {
    gpioPullSelect.innerHTML = gpioConfigModule.GPIO_PULL_MODES
      .map((p) => `<option value="${html(p.id)}">${html(p.label)}</option>`)
      .join('');
  }
  updateGpioPinWarning();
}

function renderGpioSettings(data) {
  if (!gpioConfigModule || !data) return;
  gpioState = {
    boardProfile: data.boardProfile || gpioState.boardProfile || 'esp32cam',
    boardPins: Array.isArray(data.boardPins) ? data.boardPins : gpioConfigModule.getBoardPins(gpioState.boardProfile),
    pins: Array.isArray(data.pins) ? data.pins : [],
  };
  if (gpioBoardSelect && document.activeElement !== gpioBoardSelect) {
    gpioBoardSelect.value = gpioState.boardProfile;
  }
  populateGpioSelectors(gpioState.boardProfile);
  if (gpioSettingsStatus) {
    gpioSettingsStatus.textContent = `Board: ${gpioState.boardProfile} · Configured pins: ${gpioState.pins.length}`;
  }
  if (gpioConfiguredList) {
    if (!gpioState.pins.length) {
      gpioConfiguredList.innerHTML = '<p class="form-hint">No GPIO pins configured yet.</p>';
      return;
    }
    gpioConfiguredList.innerHTML = gpioState.pins
      .map((cfg) => {
        const fnMeta = gpioConfigModule.getFunctionMeta(cfg.function);
        const fnLabel = fnMeta ? fnMeta.label : cfg.function;
        const st = cfg.state || {};
        const isOutput = cfg.mode === 'digital_output' || cfg.mode === 'pwm_output';
        const isAnalog = cfg.mode === 'analog_input';
        const active = Boolean(isOutput ? st.outputLogical : st.logicalState);
        const stateText = isAnalog
          ? `ADC ${Number(st.filteredAnalog || 0)} (raw ${Number(st.rawAnalog || 0)})`
          : (active ? 'ACTIVE' : 'INACTIVE');
        const pwmInput = cfg.mode === 'pwm_output'
          ? `<input class="gpio-pwm-duty" type="number" min="0" max="255" value="${Number(st.pwmDuty || 0)}" data-gpio-pwm="${cfg.pin}" aria-label="PWM duty">`
          : '';
        const testBtn = isOutput
          ? `<button type="button" data-gpio-test="${cfg.pin}" data-next-active="${active ? '0' : '1'}" data-requires-live-control>${active ? 'Turn OFF' : 'Turn ON'}</button>`
          : '';
        return `<div class="gpio-pin-row">
          <div class="gpio-pin-meta">
            <strong>GPIO${cfg.pin}</strong>
            <span>${html(fnLabel)}</span>
            <span class="form-hint">${html(cfg.mode)} · ${html(cfg.pull || 'none')} · ${cfg.activeLow ? 'NC' : 'NO'}</span>
            <span class="gpio-state-pill ${active ? 'is-active' : ''}">${html(stateText)}</span>
          </div>
          <div class="gpio-pin-actions">
            ${pwmInput}
            ${testBtn}
            <button type="button" data-gpio-remove="${cfg.pin}" data-requires-live-control>Remove</button>
          </div>
        </div>`;
      })
      .join('');
  }
}

async function loadGpioConfig() {
  if (!gpioConfiguredList) return null;
  gpioConfigModule ||= await gpioConfigPromise.catch(() => null);
  if (!gpioConfigModule) return null;
  const res = await fetch('/api/gpio');
  const data = await readJson(res);
  if (res.ok) renderGpioSettings(data);
  return data;
}

gpioBoardSelect?.addEventListener('change', () => {
  if (!gpioConfigModule) return;
  const nextProfile = gpioBoardSelect.value || 'esp32cam';
  gpioState.boardProfile = nextProfile;
  gpioState.pins = gpioState.pins.filter((p) => gpioConfigModule.validatePinConfig(nextProfile, p).ok);
  renderGpioSettings(gpioState);
});

gpioPinSelect?.addEventListener('change', updateGpioPinWarning);

gpioAddBtn?.addEventListener('click', () => {
  if (!gpioConfigModule) return;
  const cfg = {
    pin: Number(gpioPinSelect?.value || 0),
    function: gpioFunctionSelect?.value || 'none',
    mode: gpioModeSelect?.value || 'disabled',
    pull: gpioPullSelect?.value || 'none',
    activeLow: Boolean(gpioActiveLowInput?.checked),
    safeDefault: Boolean(gpioSafeDefaultInput?.checked),
    debounceMs: Number(gpioDebounceInput?.value ?? 20),
    pwmFreqHz: Number(gpioPwmFreqInput?.value ?? 5000),
    pwmResolutionBits: 8,
    pwmSafeDuty: 0,
  };
  const nextPins = gpioState.pins.filter((p) => Number(p.pin) !== cfg.pin);
  if (cfg.mode !== 'disabled') {
    nextPins.push(cfg);
  }
  const check = gpioConfigModule.validatePinList(gpioState.boardProfile, nextPins);
  if (!check.ok) {
    if (gpioSettingsStatus) gpioSettingsStatus.textContent = check.error;
    return;
  }
  gpioState.pins = nextPins;
  renderGpioSettings(gpioState);
  if (gpioSettingsStatus) {
    gpioSettingsStatus.textContent = `Staged GPIO${cfg.pin}. Click Save GPIO Config to persist.`;
  }
});

gpioSaveBtn?.addEventListener('click', async () => {
  if (!gpioConfigModule) return;
  gpioSaveBtn.disabled = true;
  try {
    const res = await fetch('/api/gpio/config', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({
        boardProfile: gpioState.boardProfile,
        pins: gpioState.pins,
      }),
    });
    const data = await readJson(res);
    if (!res.ok || data.ok === false) throw new Error(data.error || 'Failed to save GPIO config');
    renderGpioSettings(data);
    if (gpioSettingsStatus) gpioSettingsStatus.textContent = 'GPIO configuration saved.';
  } catch (err) {
    if (gpioSettingsStatus) gpioSettingsStatus.textContent = err.message;
  } finally {
    gpioSaveBtn.disabled = false;
  }
});

gpioSafeBtn?.addEventListener('click', async () => {
  gpioSafeBtn.disabled = true;
  try {
    const res = await fetch('/api/gpio/safe', { method: 'POST' });
    const data = await readJson(res);
    if (!res.ok || data.ok === false) throw new Error(data.error || 'Failed to apply safe defaults');
    renderGpioSettings(data);
    if (gpioSettingsStatus) gpioSettingsStatus.textContent = 'All GPIO outputs set to safe defaults.';
  } catch (err) {
    if (gpioSettingsStatus) gpioSettingsStatus.textContent = err.message;
  } finally {
    gpioSafeBtn.disabled = false;
  }
});

gpioRefreshBtn?.addEventListener('click', () => {
  loadGpioConfig().catch((err) => {
    if (gpioSettingsStatus) gpioSettingsStatus.textContent = err.message;
  });
});

gpioConfiguredList?.addEventListener('click', async (event) => {
  const testBtn = event.target.closest('[data-gpio-test]');
  if (testBtn) {
    const pin = Number(testBtn.dataset.gpioTest);
    const active = testBtn.dataset.nextActive === '1';
    const dutyEl = gpioConfiguredList.querySelector(`[data-gpio-pwm="${pin}"]`);
    const pwmDuty = dutyEl ? Number(dutyEl.value || 0) : 0;
    try {
      const res = await fetch('/api/gpio/test', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ pin, active, pwmDuty }),
      });
      const data = await readJson(res);
      if (!res.ok || data.ok === false) throw new Error(data.error || 'GPIO test failed');
      renderGpioSettings(data);
    } catch (err) {
      if (gpioSettingsStatus) gpioSettingsStatus.textContent = err.message;
    }
    return;
  }
  const removeBtn = event.target.closest('[data-gpio-remove]');
  if (removeBtn) {
    const pin = Number(removeBtn.dataset.gpioRemove);
    gpioState.pins = gpioState.pins.filter((p) => Number(p.pin) !== pin);
    renderGpioSettings(gpioState);
    if (gpioSettingsStatus) gpioSettingsStatus.textContent = `Removed GPIO${pin}. Click Save GPIO Config to persist.`;
  }
});

function setFieldHidden(el, hidden) {
  const row = el?.closest('label');
  if (row) row.hidden = hidden;
}

function syncProbeModeFields() {
  const mode = probeModeSelect?.value || 'native';
  const source = probeSourceSelect?.value || 'controller_probe';
  const isNative = mode === 'native';
  const isHybrid = mode === 'hybrid';
  setFieldHidden(probeSourceSelect, isNative);
  setFieldHidden(probeCustomPinInput, isNative || source !== 'custom_gpio');
  setFieldHidden(probeHybridPinInput, !isHybrid);
  setFieldHidden(probeStage1Input, isNative);
  setFieldHidden(probeStage2Input, isNative);
  setFieldHidden(probeStage3Input, isNative);
}

function renderProbeSettings(data) {
  if (!probeConfigModule || !data) return;
  probeState = data;
  const cfg = data.config || probeConfigModule.DEFAULT_PROBE_CONFIG;
  if (probeSensorBadge) {
    probeSensorBadge.textContent = data.sensorActive ? 'SENSOR ACTIVE' : 'SENSOR IDLE';
    probeSensorBadge.classList.toggle('is-active', Boolean(data.sensorActive));
  }
  if (probeModeSelect && document.activeElement !== probeModeSelect) probeModeSelect.value = cfg.mode || 'native';
  if (probeSourceSelect && document.activeElement !== probeSourceSelect) probeSourceSelect.value = cfg.signalSource || 'controller_probe';
  if (probeCustomPinInput && document.activeElement !== probeCustomPinInput) probeCustomPinInput.value = String(cfg.customInputPin || 0);
  if (probeHybridPinInput && document.activeElement !== probeHybridPinInput) probeHybridPinInput.value = String(cfg.hybridOutputPin || 0);
  if (probeFeedInput && document.activeElement !== probeFeedInput) probeFeedInput.value = String(cfg.probeFeedMmMin ?? 100);
  if (probeMaxTravelInput && document.activeElement !== probeMaxTravelInput) probeMaxTravelInput.value = String(cfg.maxTravelMm ?? 30);
  if (probeRetractInput && document.activeElement !== probeRetractInput) probeRetractInput.value = String(cfg.retractMm ?? 2);
  const stages = Array.isArray(cfg.stages) ? cfg.stages : probeConfigModule.DEFAULT_PROBE_STAGES;
  if (probeStage1Input && stages[0] && document.activeElement !== probeStage1Input) probeStage1Input.value = String(stages[0].stepMm);
  if (probeStage2Input && stages[1] && document.activeElement !== probeStage2Input) probeStage2Input.value = String(stages[1].stepMm);
  if (probeStage3Input && stages[2] && document.activeElement !== probeStage3Input) probeStage3Input.value = String(stages[2].stepMm);
  syncProbeModeFields();

  if (probeSettingsStatus) {
    probeSettingsStatus.textContent = `State: ${data.state || 'idle'} · Mode: ${cfg.mode} · Resolved GPIO: ${data.resolvedPin >= 0 ? `GPIO${data.resolvedPin}` : 'none'}`;
  }
  if (probeLastResultEl) {
    const lr = data.lastResult;
    probeLastResultEl.textContent = lr
      ? (lr.ok
        ? `Last probe (${lr.mode}): Z=${Number(lr.triggerWorkZ).toFixed(4)} mm · travel=${Number(lr.travelUsedMm).toFixed(3)} mm · stages=${lr.stagesCompleted}`
        : `Last probe failed (${lr.errorCode}): ${lr.errorMessage}`)
      : 'No probe result recorded yet.';
  }
  if (probeRepeatabilityResultEl) {
    const rep = data.repeatability;
    probeRepeatabilityResultEl.textContent = rep
      ? (rep.passed
        ? `Repeatability PASS (${rep.completedRuns}/${rep.requestedRuns}): spread=${Number(rep.spreadMm).toFixed(4)} mm · stdDev=${Number(rep.stdDevMm).toFixed(4)} mm (tol ${Number(rep.toleranceMm).toFixed(3)} mm)`
        : `Repeatability FAIL: ${rep.errorMessage || `spread=${Number(rep.spreadMm || 0).toFixed(4)} mm`}`)
      : '';
  }
}

function collectProbeFormConfig() {
  return {
    mode: probeModeSelect?.value || 'native',
    signalSource: probeSourceSelect?.value || 'controller_probe',
    customInputPin: Number(probeCustomPinInput?.value || 0),
    hybridOutputPin: Number(probeHybridPinInput?.value || 0),
    probeFeedMmMin: Number(probeFeedInput?.value || 100),
    retractFeedMmMin: 200,
    maxTravelMm: Number(probeMaxTravelInput?.value || 30),
    retractMm: Number(probeRetractInput?.value || 2),
    releaseRetractMm: 1.5,
    repeatabilityToleranceMm: 0.05,
    stages: [
      { stepMm: Number(probeStage1Input?.value || 0.5), feedMmMin: 120, retractMm: 1.5 },
      { stepMm: Number(probeStage2Input?.value || 0.05), feedMmMin: 60, retractMm: 0.5 },
      { stepMm: Number(probeStage3Input?.value || 0.01), feedMmMin: 30, retractMm: 0 },
    ],
  };
}

async function loadProbeConfig() {
  if (!probeModeSelect) return null;
  probeConfigModule ||= await probeConfigPromise.catch(() => null);
  if (!probeConfigModule) return null;
  const res = await fetch('/api/probe');
  const data = await readJson(res);
  if (res.ok) renderProbeSettings(data);
  return data;
}

probeSaveBtn?.addEventListener('click', async () => {
  probeConfigModule ||= await probeConfigPromise.catch(() => null);
  if (!probeConfigModule) return;
  const cfg = collectProbeFormConfig();
  const check = probeConfigModule.validateProbeConfig(cfg);
  if (!check.ok) {
    if (probeSettingsStatus) probeSettingsStatus.textContent = check.error;
    return;
  }
  probeSaveBtn.disabled = true;
  try {
    const res = await fetch('/api/probe/config', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify(cfg),
    });
    const data = await readJson(res);
    if (!res.ok || data.ok === false) throw new Error(data.error || 'Failed to save probe config');
    renderProbeSettings(data);
    if (probeSettingsStatus) probeSettingsStatus.textContent = 'Probe configuration saved.';
  } catch (err) {
    if (probeSettingsStatus) probeSettingsStatus.textContent = err.message;
  } finally {
    probeSaveBtn.disabled = false;
  }
});

probeRunBtn?.addEventListener('click', async () => {
  probeRunBtn.disabled = true;
  if (probeSettingsStatus) probeSettingsStatus.textContent = 'Probing Z...';
  try {
    const res = await fetch('/api/probe/run', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: '{}' });
    const data = await readJson(res);
    if (!res.ok || data.ok === false) {
      if (data?.config) renderProbeSettings(data);
      throw new Error(data.error || 'Probe failed');
    }
    renderProbeSettings(data);
  } catch (err) {
    if (probeSettingsStatus) probeSettingsStatus.textContent = err.message;
  } finally {
    probeRunBtn.disabled = false;
  }
});

probeAbortBtn?.addEventListener('click', async () => {
  try {
    const res = await fetch('/api/probe/abort', { method: 'POST' });
    const data = await readJson(res);
    if (res.ok) renderProbeSettings(data);
  } catch (err) {
    if (probeSettingsStatus) probeSettingsStatus.textContent = err.message;
  }
});

probeRepeatabilityBtn?.addEventListener('click', async () => {
  probeRepeatabilityBtn.disabled = true;
  if (probeSettingsStatus) probeSettingsStatus.textContent = 'Running 3x repeatability test...';
  try {
    const res = await fetch('/api/probe/repeatability', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ runs: 3 }),
    });
    const data = await readJson(res);
    if (!res.ok || data.ok === false) {
      if (data?.config) renderProbeSettings(data);
      throw new Error(data.error || 'Repeatability test failed');
    }
    renderProbeSettings(data);
  } catch (err) {
    if (probeSettingsStatus) probeSettingsStatus.textContent = err.message;
  } finally {
    probeRepeatabilityBtn.disabled = false;
  }
});

probeModeSelect?.addEventListener('change', syncProbeModeFields);
probeSourceSelect?.addEventListener('change', syncProbeModeFields);

async function init() {
  syncProbeModeFields();
  bootingInitialRoute = true;
  controllerAdapterModule = await controllerAdapterPromise.catch(() => null);
  gpioConfigModule = await gpioConfigPromise.catch(() => null);
  probeConfigModule = await probeConfigPromise.catch(() => null);
  const initialView = await resolveInitialView();
  showView(initialView);
  const motion = await motionSettingsPromise;
  const savedMotion = motion.loadMotionSettings();
  if (thumbnailViewMode) thumbnailViewMode.value = (await thumbnailSettingsPromise).loadThumbnailViewMode();
  showTravelSpeed(savedMotion.travelSpeedMmS, savedMotion);
  window.CncTelemetry?.subscribe('system', (data) => {
    if (data) applyHealth(data.health || data);
  });
  window.CncTelemetry?.subscribe('controller', (data) => {
    if (data) renderControllerSettings(data);
  });
  window.CncTelemetry?.subscribe('job', (data) => {
    applyJobStatus(data);
    renderCurrentJob();
  });
  window.CncTelemetry?.subscribe('log', applyLogs);
  window.CncTelemetry?.start();
  loadControllerConfig().catch(() => {});
  loadGpioConfig().catch(() => {});
  loadProbeConfig().catch(() => {});
  renderCurrentJob();
  renderModulesLicensePanel();
  await ensureViewData(initialView);
  bootingInitialRoute = false;
  routeFromHash();
  window.CncTelemetry?.setDemand('log', 'app-log-view', initialView === 'logs');
}

async function ensureViewData(viewName) {
  if (!bootingInitialRoute && viewName === 'files') {
    await ensureFilesViewData();
    return;
  }
  if (!bootingInitialRoute && viewName === 'job') {
    window.CncTelemetry?.setDemand('job', 'app-view', true);
    await ensureJobViewData();
    return;
  }
  if (viewName === 'settings') {
    if (window.CncTelemetry?.state?.system) {
      applyHealth(window.CncTelemetry.state.system.health || window.CncTelemetry.state.system);
    }
    await loadToolChangeSettings().catch((err) => {
      if (toolChangeSettingsResult) toolChangeSettingsResult.textContent = err.message;
    });
    await loadGpioConfig().catch(() => {});
    await loadProbeConfig().catch(() => {});
    return;
  }
  if (viewName === 'logs' && !logsLoadedOnce) {
    logsLoadedOnce = true;
  }
}

init().catch((err) => {
  if (health) health.textContent = `UI startup failed: ${err.message}`;
  console.error(err);
});
