# Core vs Pro Architecture & Extension Interface (`PYR-5`)

> Defines the boundary between the public **Core (`esp32cnc`)** firmware/UI and the commercial **Pro (`esp32cnc-pro`)** modules, the atomic + bundle licensing taxonomy, the two-repo overlay architecture (`PYR-6`), and the C++11 / Web UI extension contracts.

---

## 1. Feature Boundary: Core (Free) vs Pro (Paid)

### Core (`esp32cnc` — Public, Free)
Reliable, complete CNC web pendant for GRBL & Marlin without commercial automation add-ons:
- **Controller Abstraction (`US-01`)**: GRBL & Marlin adapters, auto-detection, capability-aware UI, cooperative machine operations.
- **Work Coordinates (`US-02`)**: Machine & Work XYZ, `G54–G59` WCS, `G10 L2/L20`, `G92`, Go to Work Zero, Named Work Areas, reset/homing trust fences.
- **Base Configurable GPIO (`US-03`)**: Board profiles (`esp32cam`, `esp32-devkit`, `esp32-s3`, `cnc-expansion-v1`), safe defaults, debounce/filtering, I/O test view.
- **Universal Probing & Touch Plate (`US-04`, `US-05`)**: Native/External/Hybrid probing, multi-stage stepping, Movable Touch Plate Z-zero.
- **Core Job & Safety**: SD file browser, Workbench 2D G-code preview, streaming execution, Jog, Checkpoint/Recovery, WebSocket telemetry, Operator Lock, OTA update, basic `M6` pause/resume.

### Pro (`esp32cnc-pro` — Commercial, Licensed)
Modular add-ons that can be licensed individually (12 atomic features) or as bundles:

| Atomic Feature ID | Domain | Description |
|---|---|---|
| `cam-designer` | Web UI | 2D CAM Designer (SVG/DXF import, pockets, contours, tabs) |
| `bit-catalog` | Web UI | Bit & Tool Catalog with per-material feed/speed presets |
| `helper-scripts` | Web UI | Spoilboard surfacing, calibration grid, 2D Part Builder |
| `cut-simulator` | Web UI | Animated cut playback & 2.5D/WebGL virtual stock removal |
| `tool-setter` | Firmware + UI | Fixed Tool Length Setter calibration & Z-offset (`US-06`) |
| `tool-library` | Firmware + UI | Persistent Tool Library & usage history (`US-07`) |
| `semi-auto-m6` | Firmware + UI | Multi-tool FreeCAD `M6` workflow, park, modal restore (`US-08`) |
| `tool-power` | Firmware + UI | 9-state Safe Tool Power state machine & anti-parasitic cutoff (`US-09`) |
| `laser` | Firmware + UI | Diode laser mode (`$32`), manual/auto focus, test-fire, interlocks (`US-11`) |
| `aux-devices` | Firmware + UI | Dust/exhaust/air/coolant/light delays, G-code & tool linking (`US-12`) |
| `tool-id` | Firmware + UI | Automatic physical Tool ID & electrical mismatch power block (`US-10`) |
| `macros` | Firmware + UI | Event & Macro automation engine with dry-run & safety guards (`US-13`) |

### Bundle Aliases (`features[]` in `CNC1-...` ECDSA Tokens)

| Bundle Token | Expands To |
|---|---|
| `pro` | All 12 atomic features |
| `cam-suite` | `cam-designer`, `bit-catalog`, `helper-scripts`, `cut-simulator` |
| `tool-pro` | `tool-setter`, `tool-library`, `semi-auto-m6`, `tool-power`, `laser` |
| `automation-pro` | `aux-devices`, `tool-id`, `macros` |

---

## 2. Two-Repo Overlay / Submodule Architecture (`PYR-6`, `PYR-8`)

- **Public `esp32cnc` repo**: Contains only Core firmware, Core `www/` UI, `src/cnc_module.h/.cpp` extension interface, and offline ECDSA public-key verification. Zero proprietary CAM/Pro code.
- **Private `esp32cnc-pro` repo**:
  - Mounts `esp32cnc` as a git submodule (`core/`).
  - Overlays `pro_src/` (implementing `registerProModules(CncModuleRegistry&)`) and `pro_www/modules/` (merged into `www/` during build).
  - Builds `esp32cnc-pro.bin` + SD web packages for ESP Web Tools / Cloudflare R2 OTA (`PYR-8`).

---

## 3. Double License Enforcement & Graceful Degradation

1. **Unlicensed `esp32cnc-pro.bin` behaves identically to Core**: all Core routes and safety-critical stop/abort/status `GET` endpoints remain unlocked.
2. **Firmware API Gate (`requireProFeature(featureId)`)**:
   - Pro `POST`/`DELETE` endpoints check `cncLicenseFeaturesJsonGrants(licenseState.featuresJson, licenseState.valid, featureId)`.
   - If unlicensed, firmware returns **HTTP `403`**:
     ```json
     {"ok":false,"code":"LICENSE_REQUIRED","feature":"laser","error":"Pro license required for feature: laser"}
     ```
3. **UI Gate**: `www/lib/modules.js` reads `/api/license`, `/api/modules`, and `/modules/registry.json` (v2), locking Pro nav items and Settings panels with `🔒` and opening the offline `CNC1-...` activation modal.

---

## 4. Firmware Extension Interface (`src/cnc_module.h`)

- **`ICncModule`** (pure C++11, zero Arduino dependency so `[env:native]` tests compile directly):
  - `const char* id() const`
  - `const char* requiredFeature() const` (`nullptr` = Core)
  - `void onSetup()`
  - `void onLoop(uint32_t nowMs)`
  - `void onBeforeToolChange()`
  - `bool onBeforeToolPowerOn(std::string& reasonOut)`
  - `void onGcodeLine(const char* line)`
  - `void onJobError()`
- **`CncModuleRegistry`**: fixed-capacity (`16` slots) registry dispatching lifecycle hooks without heap churn.
- **`registerProModules(CncModuleRegistry&)`**: weak default no-op in `src/cnc_module.cpp`; overridden by `esp32cnc-pro` at link time.

---

## 5. Web UI Extension Interface (`www/modules/registry.json` v2)

```json
{
  "version": 2,
  "bundles": {
    "pro": ["..."],
    "cam-suite": ["cam-designer", "bit-catalog", "helper-scripts", "cut-simulator"],
    "tool-pro": ["tool-setter", "tool-library", "semi-auto-m6", "tool-power", "laser"],
    "automation-pro": ["aux-devices", "tool-id", "macros"]
  },
  "modules": [
    {
      "id": "laser",
      "name": "Laser Tool Support",
      "tier": "pro",
      "entry": "/#settings",
      "nav": null,
      "settingsPanel": { "panelId": "#laser-tool-panel", "order": 50 }
    }
  ]
}
```
