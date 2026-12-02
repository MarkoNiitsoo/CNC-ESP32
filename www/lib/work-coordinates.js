export const WCS_SLOTS = ['G54', 'G55', 'G56', 'G57', 'G58', 'G59'];
export const WORK_OFFSET_METHODS = ['auto', 'g10_l20', 'g10_l2', 'g92'];

export function normalizeWcsSlot(value) {
  const raw = String(value || '').trim().toUpperCase();
  if (WCS_SLOTS.includes(raw)) return raw;
  const pMatch = raw.match(/^P?([1-6])$/);
  if (pMatch) return WCS_SLOTS[Number(pMatch[1]) - 1];
  return 'G54';
}

export function wcsSlotToPNumber(slot) {
  const idx = WCS_SLOTS.indexOf(normalizeWcsSlot(slot));
  return idx >= 0 ? idx + 1 : 1;
}

export function normalizeWorkOffsetMethod(value) {
  const raw = String(value || '').trim().toLowerCase();
  if (raw === 'g10_l20' || raw === 'g10l20') return 'g10_l20';
  if (raw === 'g10_l2' || raw === 'g10l2') return 'g10_l2';
  if (raw === 'g92') return 'g92';
  return 'auto';
}

export function formatCoordinateValue(val) {
  return Number.isFinite(Number(val)) ? Number(val).toFixed(3) : '-';
}

export function evaluateWorkAreaTrust(area, frame = {}, controller = {}) {
  const f = frame && typeof frame === 'object' ? frame : {};
  const ctrl = controller && typeof controller === 'object' ? controller : {};
  const a = area && typeof area === 'object' ? area : {};

  if (f.controllerResetDetected || ctrl.motionState === 'alarm') {
    return {
      trusted: false,
      canRestore: false,
      status: 'controller_reset',
      label: 'Reset / Alarm',
      reason: 'Controller reset or alarm detected; re-home machine before trusting or restoring coordinates.',
    };
  }

  if (f.trusted !== true || f.absoluteFromHome !== true) {
    return {
      trusted: false,
      canRestore: false,
      status: 'unhomed',
      label: 'Unhomed',
      reason: 'Machine is not homed; Home All is required before saved coordinates can be trusted or restored.',
    };
  }

  const hasMachineCoords = Number.isFinite(Number(a.machineX)) && Number.isFinite(Number(a.machineY));
  if (a.bootSessionId && f.bootSessionId && a.bootSessionId !== f.bootSessionId) {
    return {
      trusted: false,
      canRestore: hasMachineCoords,
      status: 'boot_session_changed',
      label: 'New Boot',
      reason: hasMachineCoords
        ? 'Saved in an earlier boot session; activate to restore into the current homed frame.'
        : 'Saved in an earlier boot session without machine coordinates.',
    };
  }

  if ((Number(a.homingEpoch) > 0 && Number(a.homingEpoch) !== Number(f.homingEpoch)) ||
      (a.homingSessionId && a.homingSessionId !== f.homingSessionId)) {
    return {
      trusted: false,
      canRestore: hasMachineCoords,
      status: 'homing_epoch_mismatch',
      label: 'Re-homed',
      reason: hasMachineCoords
        ? 'Machine was re-homed since this area was saved; verify and activate before cutting.'
        : 'Machine was re-homed and saved area has no machine coordinates.',
    };
  }

  if (normalizeWorkOffsetMethod(a.method) === 'g92' && !hasMachineCoords) {
    return {
      trusted: false,
      canRestore: false,
      status: 'volatile_g92',
      label: 'G92 Volatile',
      reason: 'G92 offset without machine coordinates is volatile across resets.',
    };
  }

  return {
    trusted: true,
    canRestore: true,
    status: 'trusted',
    label: 'Trusted',
    reason: 'Matches active homed machine frame.',
  };
}

export function buildWorkAreaSummary(area, frame, controller) {
  const trust = evaluateWorkAreaTrust(area, frame, controller);
  const wcs = normalizeWcsSlot(area?.wcs);
  const x = formatCoordinateValue(area?.machineX);
  const y = formatCoordinateValue(area?.machineY);
  const z = formatCoordinateValue(area?.machineZ);
  return {
    id: String(area?.id || ''),
    name: String(area?.name || 'Unnamed Area'),
    wcs,
    method: normalizeWorkOffsetMethod(area?.method),
    coordsText: `X ${x} · Y ${y} · Z ${z}`,
    notes: String(area?.notes || ''),
    trust,
  };
}

export function validateSetCoordinateInput({ x, y, z, wcs, method, controller } = {}) {
  const hasX = x !== undefined && x !== null && x !== '' && Number.isFinite(Number(x));
  const hasY = y !== undefined && y !== null && y !== '' && Number.isFinite(Number(y));
  const hasZ = z !== undefined && z !== null && z !== '' && Number.isFinite(Number(z));
  if (!hasX && !hasY && !hasZ) {
    return { ok: false, error: 'Enter at least one coordinate (X, Y, or Z).' };
  }
  const slot = normalizeWcsSlot(wcs || 'G54');
  const normMethod = normalizeWorkOffsetMethod(method || 'auto');
  const isGrbl = String(controller?.activeType || controller?.type || 'marlin').toLowerCase() === 'grbl';
  if (!isGrbl && (normMethod === 'g10_l2' || normMethod === 'g10_l20')) {
    return { ok: false, error: 'G10 L2/L20 is only supported on GRBL controllers; use Auto or G92 for Marlin.' };
  }
  if (!isGrbl && slot !== 'G54') {
    return { ok: false, error: 'G55–G59 coordinate systems require a GRBL controller.' };
  }
  return {
    ok: true,
    payload: {
      ...(hasX ? { x: Number(x) } : {}),
      ...(hasY ? { y: Number(y) } : {}),
      ...(hasZ ? { z: Number(z) } : {}),
      wcs: slot,
      method: normMethod,
    },
  };
}
