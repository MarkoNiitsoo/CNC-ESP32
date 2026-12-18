import { createWorkbenchState, reduceWorkbenchState, zoomPanForGesture } from './workbench-ui.js';

const LEFT_TABS = new Set(['preview']);
const RIGHT_TABS = new Set(['setup', 'dry-run', 'preflight', 'recovery', 'arm', 'run']);
export const LAYER_STORAGE_KEY = 'lowrider.workbench.layers.v1';
export const VIEW_MODE_STORAGE_KEY = 'lowrider.workbench.view-mode.v1';

export function loadViewMode(storage) {
  try {
    return storage?.getItem(VIEW_MODE_STORAGE_KEY) === '3d' ? '3d' : '2d';
  } catch (_) {
    return '2d';
  }
}

export function saveViewMode(storage, mode) {
  try {
    storage?.setItem(VIEW_MODE_STORAGE_KEY, mode === '3d' ? '3d' : '2d');
  } catch (_) {
    // Storage can be unavailable; the selected view still works for this page load.
  }
}

export function loadLayerPreferences(storage, defaults) {
  try {
    const saved = JSON.parse(storage?.getItem(LAYER_STORAGE_KEY) || '{}');
    return Object.fromEntries(Object.entries(defaults).map(([key, value]) => [
      key, typeof saved[key] === 'boolean' ? saved[key] : value,
    ]));
  } catch (_) {
    return { ...defaults };
  }
}

export function saveLayerPreferences(storage, layers) {
  try {
    storage?.setItem(LAYER_STORAGE_KEY, JSON.stringify(layers));
  } catch (_) {
    // Storage can be unavailable in private browsing; layers still work for this page load.
  }
}

function byId(id) {
  return document.getElementById(id);
}

function appendExisting(target, selectors) {
  selectors.forEach((selector) => {
    const node = document.querySelector(selector);
    if (node) target?.append(node);
  });
}

export function installWorkbench(options = {}) {
  const canvas = options.canvas;
  let state = createWorkbenchState(window.innerWidth);
  state.layers = loadLayerPreferences(window.localStorage, state.layers);
  const view = {
    zoom: 1,
    panX: 0,
    panY: 0,
    fitMode: 'active',
    projection: loadViewMode(window.localStorage),
  };
  const pointers = new Map();
  let dragStart = null;
  let pinchStart = null;
  let gestureHadPinch = false;
  let edgeStart = null;
  let lastTapAt = 0;

  const leftDrawer = byId('tools-drawer');
  const rightDrawer = byId('readiness-drawer');
  const scrim = byId('workbench-scrim');
  const layerPanel = byId('canvas-layers');
  const leftHandle = byId('left-edge-handle');
  const rightHandle = byId('right-edge-handle');
  const canvasToolsBtn = byId('toggle-canvas-tools');
  const canvasToolsExtra = byId('canvas-toolbar-extra');
  const viewToggleBtn = byId('workspace-view-toggle');
  let viewDrawerOpen = false;

  function syncMachineBarHeight() {
    const height = Math.ceil(document.querySelector('.machine-shell')?.getBoundingClientRect().height || 58);
    document.documentElement.style.setProperty('--machine-bar-height', `${height}px`);
  }

  appendExisting(byId('tools-drawer-content'), [
    '.preview-stats',
    '.placement-panel',
    '.project-safe-z-panel',
    '#preview-warnings-panel',
  ]);
  appendExisting(byId('readiness-drawer-content'), [
    '.readiness-panel',
    '.zero-origin-panel',
    '#work-coordinates-panel',
    '.readiness-actions-panel',
    '.dry-run-panel',
    '.preflight-panel',
    '.recovery-panel',
    '.feed-override-panel',
    '.run-panel',
  ]);

  function notify() {
    options.onViewChange?.({ view: { ...view }, layers: { ...state.layers }, state: { ...state } });
  }

  function renderState() {
    const leftOpen = state.leftDrawer === 'open';
    const rightOpen = state.rightDrawer === 'open';
    leftDrawer?.classList.toggle('open', leftOpen);
    rightDrawer?.classList.toggle('open', rightOpen);
    leftDrawer?.setAttribute('aria-hidden', String(!leftOpen));
    rightDrawer?.setAttribute('aria-hidden', String(!rightOpen));
    if (canvasToolsExtra) {
      canvasToolsExtra.hidden = !viewDrawerOpen;
      canvasToolsExtra.classList.toggle('open', viewDrawerOpen);
      canvasToolsExtra.setAttribute('aria-hidden', String(!viewDrawerOpen));
    }
    leftHandle?.classList.toggle('is-active', leftOpen);
    leftHandle?.setAttribute('aria-expanded', String(leftOpen));
    rightHandle?.classList.toggle('is-active', rightOpen);
    rightHandle?.setAttribute('aria-expanded', String(rightOpen));
    canvasToolsBtn?.classList.toggle('active', viewDrawerOpen);
    canvasToolsBtn?.classList.toggle('is-active', viewDrawerOpen);
    canvasToolsBtn?.setAttribute('aria-expanded', String(viewDrawerOpen));
    if (scrim) scrim.hidden = !leftOpen && !rightOpen && !viewDrawerOpen;
    if (layerPanel) layerPanel.hidden = !viewDrawerOpen || state.bottomDrawer !== 'expanded';
    canvas?.classList.toggle('select-mode', state.interactionMode === 'select');
    const modeButton = byId('canvas-mode');
    if (modeButton) modeButton.textContent = state.interactionMode === 'pan' ? 'Pan' : 'Select';
    if (viewToggleBtn) {
      const is3d = view.projection === '3d';
      viewToggleBtn.textContent = is3d ? '3D View' : '2D View';
      viewToggleBtn.setAttribute('aria-pressed', String(is3d));
      viewToggleBtn.classList.toggle('active', is3d);
    }
    document.querySelectorAll('[data-workspace-view]').forEach((button) => {
      const active = button.dataset.workspaceView === view.projection;
      button.classList.toggle('active', active);
      button.setAttribute('aria-pressed', String(active));
    });
    document.querySelectorAll('[data-canvas-layer]').forEach((input) => {
      input.checked = state.layers[input.dataset.canvasLayer] !== false;
    });
    notify();
  }

  function dispatch(action) {
    state = reduceWorkbenchState(state, action);
    if (action.type === 'toggle-layer') saveLayerPreferences(window.localStorage, state.layers);
    renderState();
  }

  function openDrawer(side) {
    viewDrawerOpen = false;
    window.dispatchEvent(new CustomEvent('cnc-workbench-drawer-open'));
    dispatch({ type: side === 'right' ? 'open-right' : 'open-left' });
  }

  function closeDrawers() {
    viewDrawerOpen = false;
    dispatch({ type: 'close-drawers' });
  }

  function openForTab(tab) {
    if (LEFT_TABS.has(tab)) openDrawer('left');
    else if (RIGHT_TABS.has(tab)) openDrawer('right');
  }

  function fit(mode = 'active') {
    view.fitMode = mode;
    view.zoom = 1;
    view.panX = 0;
    view.panY = 0;
    notify();
  }

  function setProjection(mode) {
    view.projection = mode === '3d' ? '3d' : '2d';
    view.zoom = 1;
    view.panX = 0;
    view.panY = 0;
    saveViewMode(window.localStorage, view.projection);
    renderState();
  }

  function zoomBy(factor, center = null) {
    const previous = view.zoom;
    view.zoom = Math.max(0.15, Math.min(30, previous * factor));
    if (center && previous > 0) {
      const ratio = view.zoom / previous;
      const rect = canvas.getBoundingClientRect();
      const nextPan = zoomPanForGesture({
        panX: view.panX,
        panY: view.panY,
        startPoint: center,
        currentPoint: center,
        viewportCenter: { x: rect.width / 2, y: rect.height / 2 },
        ratio,
      });
      view.panX = nextPan.panX;
      view.panY = nextPan.panY;
    }
    notify();
  }

  function point(event) {
    const rect = canvas.getBoundingClientRect();
    return { x: event.clientX - rect.left, y: event.clientY - rect.top };
  }

  canvas?.addEventListener('wheel', (event) => {
    event.preventDefault();
    zoomBy(event.deltaY < 0 ? 1.12 : 0.89, point(event));
  }, { passive: false });

  canvas?.addEventListener('pointerdown', (event) => {
    canvas.setPointerCapture?.(event.pointerId);
    const current = point(event);
    pointers.set(event.pointerId, current);
    canvas.classList.add('is-dragging');
    if (pointers.size === 1) {
      gestureHadPinch = false;
      dragStart = { point: current, panX: view.panX, panY: view.panY };
      const width = canvas.getBoundingClientRect().width;
      if (current.x <= 18) edgeStart = { side: 'left', x: current.x };
      else if (current.x >= width - 18) edgeStart = { side: 'right', x: current.x };
      else edgeStart = null;
    } else if (pointers.size === 2) {
      gestureHadPinch = true;
      const [a, b] = [...pointers.values()];
      pinchStart = {
        distance: Math.max(1, Math.hypot(b.x - a.x, b.y - a.y)),
        center: { x: (a.x + b.x) / 2, y: (a.y + b.y) / 2 },
        zoom: view.zoom,
        panX: view.panX,
        panY: view.panY,
      };
    }
  });

  canvas?.addEventListener('pointermove', (event) => {
    if (!pointers.has(event.pointerId)) return;
    const current = point(event);
    pointers.set(event.pointerId, current);
    if (pointers.size >= 2 && pinchStart) {
      const [a, b] = [...pointers.values()];
      const distance = Math.max(1, Math.hypot(b.x - a.x, b.y - a.y));
      const center = { x: (a.x + b.x) / 2, y: (a.y + b.y) / 2 };
      view.zoom = Math.max(0.15, Math.min(30, pinchStart.zoom * distance / pinchStart.distance));
      const rect = canvas.getBoundingClientRect();
      const nextPan = zoomPanForGesture({
        panX: pinchStart.panX,
        panY: pinchStart.panY,
        startPoint: pinchStart.center,
        currentPoint: center,
        viewportCenter: { x: rect.width / 2, y: rect.height / 2 },
        ratio: view.zoom / pinchStart.zoom,
      });
      view.panX = nextPan.panX;
      view.panY = nextPan.panY;
      notify();
      return;
    }
    if (dragStart && state.interactionMode === 'pan') {
      view.panX = dragStart.panX + current.x - dragStart.point.x;
      view.panY = dragStart.panY + current.y - dragStart.point.y;
      notify();
    }
    if (edgeStart) {
      const distance = current.x - edgeStart.x;
      if (edgeStart.side === 'left' && distance > 52) {
        openDrawer('left');
        edgeStart = null;
      } else if (edgeStart.side === 'right' && distance < -52) {
        openDrawer('right');
        edgeStart = null;
      }
    }
  });

  function endPointer(event) {
    pointers.delete(event.pointerId);
    if (pointers.size < 2) {
      pinchStart = null;
      if (pointers.size === 1) {
        const remaining = [...pointers.values()][0];
        dragStart = { point: remaining, panX: view.panX, panY: view.panY };
        edgeStart = null;
      }
    }
    if (pointers.size === 0) {
      canvas?.classList.remove('is-dragging');
      dragStart = null;
      edgeStart = null;
      if (!gestureHadPinch && event.type === 'pointerup') {
        const now = Date.now();
        if (now - lastTapAt < 320) fit('active');
        lastTapAt = now;
      }
      gestureHadPinch = false;
    }
  }

  canvas?.addEventListener('pointerup', endPointer);
  canvas?.addEventListener('pointercancel', endPointer);
  canvas?.addEventListener('dblclick', () => fit('active'));

  function openTabDrawer(tab, side) {
    options.onTabRequested?.(tab);
    openDrawer(side);
  }

  byId('open-tools-drawer')?.addEventListener('click', () => openTabDrawer('preview', 'left'));
  leftHandle?.addEventListener('click', () => {
    if (state.leftDrawer === 'open') dispatch({ type: 'close-left' });
    else openTabDrawer('preview', 'left');
  });
  byId('close-tools-drawer')?.addEventListener('click', () => dispatch({ type: 'close-left' }));
  byId('open-readiness-drawer')?.addEventListener('click', () => {
    if (options.onReadinessTrigger) options.onReadinessTrigger();
    else openTabDrawer('preflight', 'right');
  });
  rightHandle?.addEventListener('click', () => {
    if (state.rightDrawer === 'open') dispatch({ type: 'close-right' });
    else openTabDrawer('preflight', 'right');
  });
  byId('close-readiness-drawer')?.addEventListener('click', () => dispatch({ type: 'close-right' }));
  byId('close-view-drawer')?.addEventListener('click', () => {
    viewDrawerOpen = false;
    renderState();
  });
  scrim?.addEventListener('click', closeDrawers);
  window.addEventListener('cnc-jog-dock-open', () => closeDrawers());

  function installDrawerSwipe(drawer, onClose) {
    let startX = null;
    drawer?.addEventListener('pointerdown', (event) => {
      startX = event.clientX;
    });
    drawer?.addEventListener('pointerup', (event) => {
      if (startX === null) return;
      const distance = event.clientX - startX;
      if (distance > 60) onClose();
      startX = null;
    });
    drawer?.addEventListener('pointercancel', () => { startX = null; });
  }

  installDrawerSwipe(leftDrawer, () => dispatch({ type: 'close-left' }));
  installDrawerSwipe(rightDrawer, () => dispatch({ type: 'close-right' }));
  installDrawerSwipe(canvasToolsExtra, () => {
    viewDrawerOpen = false;
    renderState();
  });
  canvasToolsBtn?.addEventListener('click', () => {
    if (!canvasToolsExtra) return;
    const nextOpen = !viewDrawerOpen;
    if (nextOpen) {
      window.dispatchEvent(new CustomEvent('cnc-workbench-drawer-open'));
      viewDrawerOpen = true;
      dispatch({ type: 'close-drawers' });
    } else {
      viewDrawerOpen = false;
      renderState();
    }
  });
  viewToggleBtn?.addEventListener('click', () => {
    setProjection(view.projection === '3d' ? '2d' : '3d');
  });
  byId('toggle-layers')?.addEventListener('click', () => dispatch({ type: 'toggle-bottom' }));
  byId('canvas-mode')?.addEventListener('click', () => dispatch({
    type: 'set-interaction',
    mode: state.interactionMode === 'pan' ? 'select' : 'pan',
  }));
  document.querySelectorAll('[data-fit-view]').forEach((button) => {
    button.addEventListener('click', () => fit(button.dataset.fitView));
  });
  document.querySelectorAll('[data-canvas-zoom]').forEach((button) => {
    button.addEventListener('click', () => zoomBy(button.dataset.canvasZoom === 'in' ? 1.2 : 0.83));
  });
  document.querySelectorAll('[data-workspace-view]').forEach((button) => {
    button.addEventListener('click', () => setProjection(button.dataset.workspaceView));
  });
  document.querySelectorAll('[data-canvas-layer]').forEach((input) => {
    input.addEventListener('change', () => dispatch({ type: 'toggle-layer', layer: input.dataset.canvasLayer }));
  });
  window.addEventListener('resize', () => {
    syncMachineBarHeight();
    dispatch({ type: 'resize', width: window.innerWidth });
  });

  syncMachineBarHeight();
  renderState();
  return {
    closeDrawers,
    fit,
    getLayers: () => ({ ...state.layers }),
    getState: () => ({ ...state, layers: { ...state.layers } }),
    getView: () => ({ ...view }),
    openDrawer,
    openForTab,
    setProjection,
    zoomBy,
  };
}
