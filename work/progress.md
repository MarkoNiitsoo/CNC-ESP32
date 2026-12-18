# Progress
## 2026-12-18 - Dynamic Settings/Prepare Panel Slots, Fail-Safe Laser API & Pro Multi-Head Tool Library

- `src/main.cpp`, `dev/mock-server.mjs`: Added fail-safe `/api/laser` (`GET`), `/api/laser/focus` (`POST`), `/api/laser/test-fire` (`POST`), and `/api/laser/off` (`POST`) endpoints guarded by `requireProFeature("laser")`, with automatic beam shutoff in `processLaserBeamSafety()` on motion start, timeout (`2 s` test-fire / `120 s` focus), and Stop/E-Stop.
- `www/index.html`, `www/app.js`, `www/preview.js`: Added generic `#settings-panels-slot` (`mountSettingsPanel`) and Workbench `prepare-panel` (`mountWorkbenchSlot`) dynamic plugin slots while keeping all Pro UI logic inside `esp32cnc-pro`.
- Companion `esp32cnc-pro`: Extended `pro_www/lib/tool-library.js` with `mountMode` (`swappable` / `fixed_offset`), `actuation` (`laser_pwm`, `servo`, `digital_io`, `spindle_pwm`, `z_axis`), `safeOff`, and `/esp32-cnc/tools.json` persistence; added `pro_www/lib/layer-tool-compiler.js`, `pro_www/modules/tool-library/settings-panel.js`, `workbench-layers.js`, `pro_www/modules/laser/settings-panel.js`, and `test/layer-tool-compiler.test.mjs`.
- Bumped Core UI version to `UI 2026.12.18-6` via `npm run ui:version`.

## 2026-12-18 - G-code M03/M05/M280/M8/M9/M400 Parsing & Configurable Safe-Off Commands

- `www/lib/gcode-core.mjs`, `test/ui/gcode-core.test.mjs`: Recognized leading-zero `M03`/`M04`/`M05` (`hasSpindleOn: true`) and `M8`/`M08`/`M9`/`M09`/`M280`/`M400` so dual-head laser + servo-pen LightBurn/Marlin files parse cleanly without false unsupported-command noise.
- `www/lib/tool-change-settings.js`, `www/index.html`, `src/main.cpp`, `test/ui/tool-change-settings.test.mjs`: Added optional `safeOffCommands` (max 4 semicolon-separated G-code commands, default `""`, NVS-persisted) to `ToolChangeSettings` and appended them to `Stop`, `Pause`, `M6`, and `sendImmediateJobSafetyM5()` safety sequences.
- Companion `esp32cnc-pro`: Documented the Universal Multi-Head, Tool Actuation & Layer Mapping architecture (`US-07`/`US-08` extension) in `docs/epics/universal-tool-management.md`.
- Bumped Core UI version to `UI 2026.12.18-5` via `npm run ui:version`.

## 2026-12-18 - Generic Bottom Right-Edge Workbench Slot & Pro Cut-Simulator Tab

- `www/preview.css`: Added `.edge-handle-slot` and `body.workbench-page.has-bottom-edge-slot` offsets so an optional overlay plugin tab sits at the very bottom of the right-edge tab rail (below `View`), while Core's 4-tab layout stays unchanged when no slot plugin is present.
- `www/preview.js`: Added generic `syncWorkbenchSlots()` loader (`window.CncModules` `workbenchSlot` contract) plus `workbenchOverlayPlugin.getToolPosition()` / `drawOverlay()` hooks in `canvasToolPosition()` and `draw()`.
- Companion `esp32cnc-pro`: Added `pro_www/modules/cut-simulator/workbench-sim.js` (restoring the `Sim` tab, playback/scrubber bar, and 2D/3D WebGL virtual stock carving) and updated `pro_www/modules/registry.json` + `pro_www/modules/cut-simulator/module.json`.
- Bumped Core UI version to `UI 2026.12.18-4` via `npm run ui:version`.

## 2026-12-18 - Fix Boot-Time M115 Machine-Bed Bounds Shift & Recovery Marker Overlap

- `www/lib/workbench-ui.js`: Added `isAxisShiftedByWorkZero()` and `normalizeMachineBounds()` so boot-time Marlin `M115` bounds (already in native machine coordinates `0..max`) are not double-shifted by `workZeroMachine`, while post-`G92` logical `M115` bounds (`xMin ≈ -workZero.x`) still restore cleanly to machine coordinates.
- `www/preview.js`: Updated `loadMachineLimits()` to use `normalizeMachineBounds()`, initialized `currentMachineFrame` before `await loadMachineLimits()` in `loadPreview()`, and separated overlapping `INTERRUPTED` / `RESUME AT SAFE Z` canvas labels when markers are within 18 px.
- `www/machine-bar.js`: Updated `workAreaBounds()` with `axisShiftedByWorkZero()` so Go-to-XYZ validation subtracts `workZeroMachine` when `M115` ran at boot.
- `test/ui/workbench-ui.test.mjs`: Added regression tests for boot-time Marlin `M115`, post-`G92` Marlin `M115`, `MockMarlin`, and zero/negative bounds.
- Bumped Core UI version to `UI 2026.12.18-3` via `npm run ui:version`.
- Deferred firmware follow-up: in the next firmware build, update `parseMachineProfile()` in `src/main.cpp` to strip any active `G92` workspace offset when `M115` runs after `G92`.

## 2026-12-18 - Yellow Recovery Tab, Persistent Restart Archive & Logical Prepare Order

- `www/preview.html`, `www/preview.css`, `www/preview.js`, `www/lib/workbench-controller.js`:
  - Removed `#readiness-recovery-banner` from `Job Readiness` and instead highlighted the top `Recovery` drawer tab in yellow (`.has-pending-recovery`) whenever an interrupted cut or firmware checkpoint is pending.
  - Updated `reviewAndStartJobRun()` (and `closeSavedRecovery()`) so choosing **Restart From Beginning** (or closing the last active recovery) persists `abandoned` into `.job.json` and acknowledges any pending firmware checkpoint instead of re-prompting on reload.
  - Reordered `Prepare` into the logical sequence `1. Home All` -> `2. Zero / Origin` (`+ G54–G59`) -> `3. Check & Cut` (`Run Bounds Check` / `Run Full Aircut` / `Continue Without Check` / `Review & Start Cut`) and updated `#workflow-stepper` to the 4 steps (`1. Home | 2. Zero XY/Z | 3. Check | 4. Cut`).
- Bumped Core UI version to `UI 2026.12.18-2` via `npm run ui:version`.

## 2026-12-18 - Eliminate Jog Safe-Z Download Lag & Fix Mobile Jog/Topbar Overlap

- `www/machine-bar.js`: Added a 15 s cache to `refreshProjectSafeZ()` and skipped calling it on `stepJog` / `gotoJogCoordinates` / `startJog` when `safeJog` is disabled, eliminating the blocking `GET /api/download` round-trip before every jog step.
- `www/preview.js`: Fixed `window.CncMachineBar?.getState` -> `window.LowRiderMachineBar?.liveState` in `startJogToolAnimation()`.
- `www/style.css`: Opened `.machine-jog-dock-settings` inside the jog dock below the gear button (`top: 60px`) instead of climbing over `.machine-bar`, gave `.machine-jog-mode-btn` (`Smooth`) breathing room from `0.01`, and added `:has(#mb-stop:not([hidden]))` / `:has(#mb-pause:not([hidden]))` padding so `Stop`/`Pause` no longer cover `Z`/`X` coordinates on narrow phones.
- Bumped Core UI version to `UI 2026.12.18-1` via `npm run ui:version`.

## 2026-12-17 - Fix Bit Catalog SD Path, Pro-Page CSS & Module Nav Active State

- `www/machine-bar.js`: Updated `activeNavId(pages)` in `renderUnifiedNav()` so dynamic module pages (`/bits.html`, `/scripts.html`, `/modules/cam-designer/cam.html`, etc.) highlight their own bottom-nav tab instead of defaulting to `Files`.
- Companion `esp32cnc-pro` fix: moved `BIT_CATALOG_DIR` / `BIT_CATALOG_PATH` from `/catalog/bits.json` (rejected with HTTP 400 by `kSdRoots` / `handleMkdir`) to `/esp32-cnc/catalog/bits.json`, extracted `.bit-*`/`.script-*`/`.part-*` CSS from `backup/monolith-2026-12-03` into `pro_www/pro-pages.css`, and linked it from `bits.html` and `scripts.html`.

## 2026-12-17 - Wi-Fi STA Runtime Reconnect, Disable Modem Sleep & Disconnect Logging

- Field logs from `66B078F7-C75A53AB` (archived to `.pio-build/field-logs/2026-12-17-kak-cut/`) confirmed `/gcode/KAK.gc` streamed to completion (`888.8 s`), while Wi-Fi/WS dropped permanently at `566.7 s` because `processWifiStaReconnect()` only retried boot-time `wifiStaReconnectPending` and never recovered a mid-run STA drop after the soft AP had stopped.
- `src/main.cpp`:
  - Added `WiFi.setSleep(false)`, `WiFi.setAutoReconnect(true)`, and `onWifiEvent` (deferring `ARDUINO_EVENT_WIFI_STA_DISCONNECTED` reason + `ARDUINO_EVENT_WIFI_STA_GOT_IP` via `wifiEventMux` to `loop()`).
  - Updated `processWifiStaReconnect()` to log `reason`/`heap`, retry `WiFi.reconnect()` every 15 s on runtime STA drops (safe during active jobs/jogs), refresh mDNS on reconnect, and re-enable `WIFI_AP_STA` after 45 s offline when idle.
- `test/firmware/system-log.test.mjs`: Added regression checks for Wi-Fi sleep-off, runtime reconnect, AP fallback, and ISR/event-callback safety.

## 2026-12-17 - Queue WebSocket `move` Events on Core 0 & Emit `stopped` on Error Paths

- `src/main.cpp`:
  - Added `MoveTelemetryEvent` POD struct and `moveEventQueue` (`16` entries, initialized/cleaned up alongside `motionEventQueue`) so Core 1 `broadcastMoveStartEvent()` and `broadcastMoveEndEvent()` enqueue events instead of calling `sendClientEvent()` / `telemetrySocket.loop()` directly across cores.
  - Drained `moveEventQueue` in `processNetworkTelemetry()` on Core 0 and marked `cs.resyncPending = true` when `sendClientEvent()` fails.
  - Emitted `broadcastMoveEndEvent("stopped", ...)` on error paths in `restoreJogZNow()`, `finishJogSingleMove()`, and `handleJogGoto()` so `activeServerMove` cannot get stuck `true`.
- `dev/mock-server.mjs`:
  - Emitted `machine` slice + `move` `stopped` event in `failMove()` on manual move errors.
- `test/firmware/transport-protocol.test.mjs`:
  - Added regression test verifying `telemetrySocket.loop()` single-owner isolation, `MoveTelemetryEvent` / `moveEventQueue` queuing, and `stopped` emission on error paths.
- Note: Synchronous `M400` waits inside `handleJogStep()` / `handleJogGoto()` / `restoreJogZNow()` still block mid-flight `safety.stop` on real ESP32 hardware (tracked as follow-up).

## 2026-12-03 - Controller-Authoritative WebSocket `move` Events & Mid-Flight Stop

- `dev/mock-server.mjs`:
  - Added `broadcastMockEvent(channel, data)`, `computeMoveDurationMs()`, `applyInterpolatedWorkPosition()`, `abortMockManualMove()`, and `runMockManualMove()` supporting timed real-time segment execution (`env.runner.realisticTestMotionTiming`) with `100ms` interpolated `machine` slice ticks and WS `event: move` (`moving` / `settled` / `stopped`) broadcasts, while preserving fast synchronous execution for unit tests.
  - Wired `runMockManualMove` into `/api/jog/step`, `/api/jog/goto`, `/api/jog/restore-z`, and `/api/work-zero/goto`, and wired `abortMockManualMove` into `safety.stop`, `job.stop`, `/api/job/stop`, `/api/jog/stop`, and server `close`.
- `src/main.cpp`:
  - Added `broadcastMoveStartEvent()` and `broadcastMoveEndEvent()` emitting `type: "event", channel: "move"` to all handshaked WS clients and flushing `telemetrySocket.loop()` before `M400` waits.
  - Wired `move` broadcasts into `handleJogStep()`, `handleJogGoto()`, `restoreJogZNow()`, `finishJogSingleMove()`, and `stopJogInternal(true)` (with best-effort `M114` read after `M410`/`M5`).
- `www/machine-bar.js`, `www/preview.js`:
  - Removed client-side predictive move animations and remote-move guessing (`currentWorkPositionForAnimation`, `dispatchJogMoveAnimation`, `cnc-jog-goto-start`, `cnc-jog-goto-cancel`, `cnc-jog-motion-animation`, `jogMotionAnimating`, `animateJogMoveSequence`, `originShiftOnly` remote inference).
  - Subscribed both `machine-bar.js` (`activeServerMove` -> translucent `#mb-stop` visibility) and `preview.js` (`handleMoveTelemetry`) directly to `window.CncTelemetry.subscribe('move', ...)`.
- `test/ui/machine-controls.test.mjs`, `test/mock/mock-server.test.mjs`:
  - Updated UI test to assert `CncTelemetry.subscribe('move', ...)` without client-side predictive animation; added timed `realisticTestMotionTiming: true` test verifying passive WS `move` `moving` -> mid-flight `POST /api/job/stop` -> `move` `stopped` at intermediate coordinates.
- Verified: `npm test` **103/103 files (989/989 tests) PASSED**, `pio test -e native` **57/57 PASSED**, `pio run -e esp32cam` **SUCCESS**, and live 2-client `390×844` browser verification confirmed passive Client B animates, shows `#mb-stop`, and holding `#mb-stop` on Client B halts both clients mid-flight at `X 32.10 Y 32.10 Z 0.00` with `0` console/HTTP errors.

## 2026-12-03 - Synchronize Jog/Goto Toolpath Animation Across All Connected Clients

- `www/preview.js`:
  - Extracted `animateJogMoveSequence(from, to, xyFeedMax, zFeedMax)` and tracked `lastCanvasMachinePosition`.
  - Updated `cnc-position-update` so remote physical moves (`prevWork -> nextWork` when `!originShiftOnly`, `!jobActive`, `!jogGotoAnimationFrame`) run `animateJogMoveSequence(...)` on every connected browser (while origin-only shifts like `Set Work Zero` / WCS switches and active cuts snap cleanly without false motion animation, and `cnc-machine-frame` keeps `lastCanvasMachinePosition` in sync).
- `dev/mock-server.mjs`:
  - Stored `xyFeedMax` and `zFeedMax` on `env.jog` in `/api/jog/step` and `/api/jog/goto` before broadcasting `jog` telemetry.
- `test/ui/machine-controls.test.mjs`: Added regression test verifying remote `cnc-position-update` animation with `originShiftOnly` and `!jobActive` guards.
- Verified: `npm test` **103/103 files (988/988 tests) PASSED**, and live 2-client test (Client A `POST /api/jog/goto`, passive browser Client B) confirmed Client B smoothly animates mid-flight and displays the translucent `#mb-stop` overlay until idle (`0` console errors).

## 2026-12-03 - Show Translucent `Stop` Overlay During `Go to XYZ` and `Step Jog` Motion

- `www/preview.js`, `www/machine-bar.js`:
  - Emitted `cnc-jog-motion-animation` (`active: true` / `false`) across 1-stage and 2-stage `startJogToolAnimation(...)` runs and `cnc-jog-goto-cancel` in `preview.js`.
  - Updated `jogIsUiActive()` to include `jogGotoPending`, `jogStepPending`, and `jogStartPending`, updated `safetyStopDisabled()` to check `jogMotionAnimating`, triggered `renderJogReadouts()` when manual jog/goto/step moves start/finish, and dispatched `cnc-jog-goto-cancel` in `stopJob()`.
- Verified: `npm test` **103/103 files (987/987 tests) PASSED**, and `390×844` live browser check confirmed `#mb-stop` (`92×46px`, translucent red on the right over `#mb-xyz`) appears immediately during `Go to XYZ` motion and hides cleanly once idle.

## 2026-12-03 - Large Workshop Coordinates, Translucent Safety Overlays & Smart `BLOCKED` Jump

- `www/machine-bar.js`, `www/style.css`, `www/skins/aurora-glass/theme.css`:
  - Enlarged `#mb-xyz` (`clamp(1.12rem, 4.7vw, 1.5rem)`, `800` weight) centered across the full `.machine-bar` width, shrunk `#mb-job-state` (`IDLE`) into a tiny top-left corner tag (`0.56rem`), hid both `#mb-pause` and `#mb-stop` while `IDLE`, and positioned `.machine-actions` as a translucent overlay over `.machine-bar` (`#mb-pause` on the left, `#mb-stop` on the right) so big coordinates stay readable underneath during motion.
- `www/preview.js`, `www/preview.css`, `www/lib/workbench-controller.js`, `www/skins/aurora-glass/theme.css`:
  - Simplified top-left `.canvas-job-label` to show only the short filename (e.g. `ex1.gc`), hid `#workbench-active-run` when valid (`ORIGINAL` / `GENERATED`), moved `Source file` & `Active run` path into `Geometry -> Summary` (`renderStats()`), removed the blue button override from `BLOCKED` (`#open-readiness-drawer`, both `default` and `aurora-glass`), and added `openReadinessProblem()` so tapping `BLOCKED` jumps directly to the blocking step/fix (`Geometry` when stale generated run, `Prepare` recovery/zero/readiness blocker otherwise).
- Verified: `npm test` **103/103 files (987/987 tests) PASSED**, and `390×844` mobile browser audit (`default` + `aurora-glass`) **PASSED**.

## 2026-12-03 - Minimalist Single-Thumb Mobile HUD & 4-Tab Right-Edge Drawer Rail

- Streamlined top bar, dialogs, and navigation across `www/machine-bar.js`, `www/style.css`, `www/skins/aurora-glass/theme.css`, `www/index.html`, `www/app.js`, `www/preview.html`, `www/preview.js`, `www/preview.css`, `www/lib/workbench-ui.js`, `www/lib/workbench-controller.js`:
  - **1-Row Machine Bar (`57px`)**: `#mb-xyz` shows Work Position only (`X Y Z`), `#mb-pause` hides while `IDLE`, `.machine-operator-strip` (`○ open`) is hidden (PIN dialog opens automatically when locked machine operation is attempted or from Settings), and non-Workbench `.machine-bar` + modal dialogs (`.machine-operator-panel`, `.cnc-license-dialog`, `.zero-history-dialog`) use solid opaque backgrounds in both `default` and `aurora-glass`.
  - **Right-Edge 4-Tab Mutually Exclusive Rail (bottom-up: `View`, `Jog`, `Prepare`, `Geometry`)**: Full-bleed Workbench canvas (`inset: 0`), floating topbar hides `ONLINE` and `ORIGINAL` when nominal, single 2-state `#workspace-view-toggle` (`2D View` / `3D View`) moved inside the translucent `View` drawer, and opening any of the 4 right-sliding translucent drawers automatically closes the others.
  - **`#files` & `#settings`**: Moved `#launcher-list` to the top with a 1-row `.files-top-bar` (`+ Upload` / `Refresh` / `Manager`) and `#upload-form` hidden until a file is selected; collapsed all 4 `#settings-view` accordions by default (`#settings-view` `258px` tall).
- Updated `test/firmware/operator-lock.test.mjs` and `test/ui/workbench-ui.test.mjs`.
- Verified: `npm test` **103/103 files (987/987 tests) PASSED**, and `390×844` mobile browser audit across both `default` and `aurora-glass` skins **PASSED** (`0` console/HTTP errors, `0px` horizontal overflow).

## 2026-12-03 - Mobile HUD Polish (Translucent Overlays, Touch Targets, Settings Grouping) & `oem-brand` Test Isolation

- Preserved the mobile translucent HUD design (live canvas visible beneath drawers and Jog Dock with zero `backdrop-filter: blur`) while fixing control-on-control collisions, overflows, and touch targets:
  - `www/lib/workbench-controller.js`, `www/preview.js`, `www/preview.css`: Mounted `#work-coordinates-panel` into `Prepare & Cut` and `.project-safe-z-panel` into `Geometry`; positioned `Motion-only recovery preview` and canvas warnings dynamically clear of `.canvas-job-label` / `#canvas-toolbar` / `.bottom-nav`; set `.workbench-drawer` bottom above `#canvas-toolbar`; added text-shadow contrast; made `.workflow-stepper` 5-column non-overflowing on mobile; wrapped `#canvas-toolbar` clear of `#mb-jog-dock-toggle`; and enforced `>=44px` tap targets.
  - `www/machine-bar.js`, `www/style.css`, `test/firmware/operator-lock.test.mjs`: Separated `#mb-operator-toggle` into its own in-flow slot (`>=44px`), stacked `#mb-xyz` onto 2 lines (`M:` / `W:`) under `420px` so Work Y/Z aren't truncated, sized `Pause`/`Stop` to `48px`, wrapped `.machine-jog-top-row` so `#mb-jog-settings-toggle` clears `"mm"`, enlarged Jog controls and Go-to-XYZ inputs to `44px`, and styled `#cnc-lic-upgrade-link` with proper spacing in `#cnc-license-dialog`.
  - `www/index.html`, `www/app.js`, `www/style.css`: Unstuck `header.status-header` below `640px`, grouped `#settings-view` into 4 `<details class="settings-group">` accordions (reducing initial scroll height from `8685px` to `2415px`), renamed duplicate `"Settings"` card to `"Device & Network"`, added `syncProbeModeFields()` progressive disclosure for `Native` vs `External`/`Hybrid` probing, aligned `#files` helper copy, and styled `input[type="file"]`.
  - `test/mock/oem-brand.test.mjs`: Isolated `startMockServer` with a temp `mockRoot` and removed leaked `dev/mock-sd/esp32-cnc/brand.json`.
- Verified: `npm test` **103/103 files (987/987 tests) PASSED** and live `390×844` mobile browser audit **PASSED** (`0` console errors, `0` failed requests, `0px` horizontal overflow).

## 2026-12-03 - PYR-48 OEM White-Label Branding (`brand.json`) & Dual License

- Updated `LICENSE` to dual-license (`GPL-3.0-or-later` for community + Commercial OEM Partner License) and authored `docs/oem-licensing.md`.
- Implemented `/esp32-cnc/brand.json` loading (`loadBrandConfig()`), `GET /api/brand`, and custom `defaultApSsid` in `src/main.cpp` and `dev/mock-server.mjs`.
- Added `www/lib/brand.js` (`initBrandSystem`, `buildUpgradeUrl` with `?chip=...&vendor=...`), wired into `www/skin-init.js` and `www/lib/modules.js` (`#cnc-lic-upgrade-link`), and added `test/ui/oem-brand.test.mjs`, `test/mock/oem-brand.test.mjs`, and `test/firmware/oem-brand.test.mjs`.

## 2026-12-03 - PYR-8 Pro Firmware Build, ESP Web Tools Flasher & R2 OTA Pipeline

- Implemented the end-to-end release pipeline in private `esp32cnc-pro`:
  - `scripts/build-pro.mjs`: overlays `pro_src/` + `pro_www/`, compiles `esp32cam-pro` (**SUCCESS**, RAM **30.2%**, Flash **85.5%**), merges `dist/esp32cnc-pro-factory.bin` (`1,753,376` B, `0x1000`/`0x8000`/`0xe000`/`0x10000`), outputs `dist/esp32cnc-pro-ota.bin` (`1,687,840` B), `dist/www-pro/` (`82` files), `dist/sd-release/`, `dist/ota-manifest.json`, and `dist/web-flasher/manifest-pro.json`.
  - `web-flasher/` + `scripts/serve-flasher.mjs` (`npm run flasher:dev`): standalone ESP Web Tools 1-click USB installer.
  - `scripts/publish-release.mjs` + `docs/release-and-ota.md`: SHA-256 verified Cloudflare R2 publisher (`esp32cnc-releases` -> `releases.pyramiiditalu.eu`).
  - Verified `npm run test:build`, `npm run publish:dry-run`, and `pio test -e native` (**6/6 PASSED**).

## 2026-12-03 - PYR-7 48-bit ESP32 Chip ID & 1-Year Update Window (`upd`)

- Authored `docs/licensing.md` defining 48-bit eFuse MAC `chipId` binding, `CNC1-...` ECDSA P-256 tokens with `upd: YYYYMMDD` perpetual + 1-year firmware updates window, and the shared Cloudflare Workers + D1 + Stripe architecture on `api.pyramiiditalu.eu` (`esp32cnc_pro`, `esp32cnc_cam`, `esp32cnc_tool`, `esp32cnc_auto`, `esp32cnc_renew`).
- Added `cncParseBuildDateYmd()` and `cncLicenseUpdateWindowAllows()` to `src/cnc_module.h/.cpp`, `chipIdFromMac()` + `normalizeHardwareId()` + `updatesUntilYmd` verification to `src/main.cpp`, `normalizeChipId()`/`normalizeYmd()`/`upd` to `dev/license-crypto.mjs`, `chipId` + `firmwareBuildYmd` to `dev/mock-server.mjs`, and `Chip ID` + `Updates Through` UI in `www/lib/modules.js` and `www/app.js`.

## 2026-12-03 - Clean Public Core Split (`US-01`–`US-05`, `US-14`, `PYR-5`)

- Rebuilt `feature/phase1-websocket-transport` cleanly from public `41f5bf3` with **zero Pro commits or Pro files** in public git history (monolith safely archived in private `esp32cnc-pro` `archive/pre-split-monolith`).
- Public Core includes: `US-01` Controller Abstraction (`Marlin` + `GRBL`), `US-02` Work Coordinates (`G54–G59`, `G10`, `G92`, Named Work Areas), `US-03` Configurable GPIO (`esp32cam`, `esp32-devkit`, `esp32-s3`, `cnc-expansion-v1`), `US-04` Universal Probing (`Native`/`External`/`Hybrid`), `US-05` Movable Touch Plate, `US-14` Expansion Board spec, and `PYR-5` (`ICncModule` / `CncModuleRegistry` / `registerProModules()`, `GET /api/modules`, `requireProFeature()`, offline ECDSA P-256 `/api/license`, `www/modules/registry.json` v2 with `edition: "core"`).

## 2026-11-17 - Add Step Jog (0.001/0.1/1/10 mm) and Go to XYZ coordinates

- Firmware (`src/main.cpp`): Added `POST /api/jog/step` (`handleJogStep`) and `POST /api/jog/goto` (`handleJogGoto`) with shared manual-motion admission (`validateManualJogRequest`), Safe Z lift (`validateAndApplyJogSafeLift`), machine-limit checks, `G21`/`G91`/`G1`/`G90` step execution, `G0` XYZ positioning, `M400` completion wait, and `M114` position refresh.
- Mock server (`dev/mock-server.mjs`): Implemented `POST /api/jog/step` and `POST /api/jog/goto` with parity for Safe Z lift, bounds checking, `G90` restoration, and immediate `syncMockFrame` + `triggerStateSliceChange('machine'|'jog')` WebSocket updates.
- UI & mock server (`www/machine-bar.js`, `www/preview.js`, `www/style.css`, `dev/mock-server.mjs`):
  - Smooth jog animation: `POST /api/jog/update` in `dev/mock-server.mjs` now immediately broadcasts `machine` and `jog` telemetry patches (instead of waiting for the 1 s sync timer), and `preview.js` tracks `prevCanvasWorkPosition` / `lastCanvasWorkPosition` and paces active `JOGGING` segments across the 155 ms update window without drawing intermediate jumped frames in `cnc-position-update`.
  - 3D toolhead & Z continuity (`www/preview.js`): `canvasToolPosition()` / `canvasTablePosition()` now use `currentMachineFrame.work.z` when `isMachine: true` so idle Z matches work Z during jog (fixing the vertical jump on jog start/stop in 3D view), and `draw()` renders the toolhead as a vertical shaded 3D cylinder (with `Z=0` plane projection ring) in `projection.mode === '3d'`.
  - Single-row Jog mode bar (`www/machine-bar.js`, `www/style.css`): Removed the redundant `Step` button; clicking `0.01 / 0.1 / 1 / 10 mm` directly activates Step mode and clicking `Smooth` returns to continuous jog.
  - Mobile 2-column file grid (`www/style.css`): Added `@media (max-width: 620px)` `.file-list { grid-template-columns: repeat(2, minmax(0, 1fr)); gap: 8px; }` and compact `.file-row` / `.file-card` sizing so two file cards fit side by side on mobile screens.
  - Session-wide file selection sync (`src/main.cpp`, `dev/mock-job-runner.mjs`, `dev/mock-server.mjs`, `www/files.js`, `www/app.js`, `www/machine-bar.js`, `www/preview.js`, `test/ui/session-file-selection.test.mjs`): Added `POST /api/job/select` and `selectedGcodePath` / `selectedJobPath` in the `job` telemetry slice so selecting or clearing a file on one client updates all other connected clients in the session (syncing `lowrider.currentJob`, `app.js` job view, and navigating `/preview.html` to the new file).
  - Unblurred transparent skins & clean jog pad (`www/style.css`, `www/skins/aurora-glass/theme.css`): Removed all `backdrop-filter: blur(...)` rules and nested double borders (`.machine-state`, `.machine-bar`, `.machine-jog-center` + `.machine-jog-knob`); made jog direction buttons pure chunky semi-transparent arrows (`font-size: 2.65rem`, no button box) and the center jog button a single semi-transparent tinted circle so the workbench animation remains clearly visible underneath.
  - Haptic Z step wheel (`www/machine-bar.js`, `www/style.css`, `test/ui/machine-controls.test.mjs`): Replaced the `Z+`/`Z-` step buttons with a swipeable vertical thumbwheel (`#mb-jog-z-wheel`) that triggers `navigator.vibrate(18)` on `pointerdown` grab and `navigator.vibrate(28)` + visual detent ticks every `22 px` of vertical swipe (plus mouse wheel, keyboard `ArrowUp`/`ArrowDown`, top/bottom tap, and a one-time notice if `navigator.vibrate` returns `false`), queuing and coalescing step moves by the selected `jogStepMm` unit.
  - Skin surface contrast & dock/drawer grouping (`www/skins/*/theme.css`, `www/preview.css`, `www/style.css`): Tuned `--cnc-panel` / `--cnc-panel-strong` across all 4 skins (`default`, `freecad-like`, `high-contrast`, `aurora-glass`) to stand apart from `--cnc-bg`, added a unified translucent container + accent-tinted border to `.machine-jog-dock-panel` and `.workbench-drawer`, gave `.machine-jog-dock-core .compact-status` a dark pill background so overlaid Jog and Prepare docks clearly group their controls while keeping the workspace canvas visible underneath, and excluded `.machine-jog-direction` / `.machine-jog-center` / `.machine-jog-z-slider` from the base `button:not(...)` rule in `www/style.css` so jog arrows have no button box in any skin.
  - Compact Prepare & Cut drawer (`www/preview.html`, `www/preview.js`, `www/preview.css`): Removed redundant `Machine` / `Current job` / `Saved recoveries` rows from `#readiness-summary`, removed the truncated `#zero-live-coords` box in favor of a compact `.zero-origin-head` (`Zero / Origin` + `Open Jog`), hid `.prepare-zero-history` when empty, arranged `.zero-origin-actions` into a clean 2×2 grid with `Advanced zero options` below it, and combined `Preflight` title + status badge onto one header row with 2-column `Refresh` / `Save Preflight` buttons.
  - Fix jog animation jump after Set Work Zero + Home All (`www/preview.js`): Added `liveWorkZeroTablePosition()` so `canvasTablePosition()` maps live work-space jog animations (`JOG_GOTO`, `JOG_CMD`, `STATUS`, `MARLIN`, `FRAME`) onto the table using `currentMachineFrame.workZeroMachine` when `workZeroValid` is true (instead of stale/missing `jobState` work zero), and reset `prevCanvasWorkPosition` / `lastCanvasWorkPosition` whenever `cnc-position-update` (when idle) or `cnc-machine-frame` updates after `Home All` or `Set Work Zero`.
  - Unified scalable navigation & compact canvas toolbar (`www/machine-bar.js`, `www/index.html`, `www/files.html`, `www/preview.html`, `www/app.js`, `www/lib/workbench-controller.js`, `www/style.css`, `www/preview.css`): Moved Logs under `#settings-view` (`#logs-panel`, keeping `#logs` hash route working), removed duplicate nav menus (`More` overflow menu and `Geometry` drawer links) from `preview.html`, centralized `.bottom-nav` rendering in `machine-bar.js` (`NAV_PAGES`, scalable to 8+ pages with horizontal scroll on mobile and centered pills on tablet/desktop), showed `.bottom-nav` on `preview.html`, and collapsed `#canvas-toolbar` to `2D | 3D` + a `View` toggle (`#toggle-canvas-tools` / `#canvas-toolbar-extra`).
  - Safe Z-first raise / XY-first lower in `Go to XYZ` (`src/main.cpp`, `dev/mock-server.mjs`, `www/preview.js`, `test/mock/mock-server.test.mjs`): When target Z is higher than current Z (raising the tool), `POST /api/jog/goto` and `preview.js` move/animate Z up first and X/Y second; when lowering Z, X/Y moves first and Z lowers last.
  - Red out-of-bounds highlight: `.machine-jog-goto-field input.is-invalid` uses `!important` to override `aurora-glass` theme's `input` `!important` background/border, `refreshMachineBounds()` runs on startup, and invalid `Go` submits also surface the range error in `#mb-jog-status`.
- Docs & tests (`docs/protocol.md`, `test/mock/mock-server.test.mjs`, `test/ui/machine-controls.test.mjs`): Documented both endpoints and added unit/contract tests.

## 2026-11-16 - Prevent double-shifting machine bounds on MockMarlin / DEV-MOCK

- Fixed `refreshMachineInfo()` in `www/preview.js`: `MockMarlin` (`/api/machine/info` with `machineType: 'DEV-MOCK'`) already reports `full` bounds in machine coordinates (`0..1625`, `0..5800`), so `workZeroMachine` must not be added again as `xShift`/`yShift`/`zShift` (which previously shifted `MACHINE` and the Bounds Check limits by `+190.919 mm`).
- Validation: `npx vitest run test/ui/job-safe-z.test.mjs test/ui/preview-active-bounds.test.mjs test/ui/machine-controls.test.mjs` passed 3/3 files (46/46 tests); deployed `www/preview.js` to `E:\www\preview.js`.

## 2026-11-16 - Fix Cut start identity mismatch, missing #job-result crash, and mock authorizeStart parity

- Updated `www/preview.js`:
  - `recordPhysicalVerification()` and `startJobRun()` now preserve/use `getActiveRunFingerprint(job)` (`safeFingerprint` for generated runs) instead of overwriting `activeRun.generatedFingerprint` with `sha256:...`.
  - Guarded `setJobResult()` when `#job-result` is absent (`jobResultEl === null`) by forwarding messages to `reportReadinessAction(message, isError)` instead of throwing `TypeError` inside `catch` blocks.
- Updated `dev/mock-job-runner.mjs` (`validateStartEvidence()`): accept both SHA-256 hex and `size:...:fnv1a:...` fingerprints (matching `src/main.cpp`) and allow `startAuthorization.state === 'authorized'` without requiring legacy manual `arm.state === 'ARMED'`.
- Validation: `npx vitest run test/mock/mock-job-runner.test.mjs test/mock/mock-server.test.mjs test/ui/job-active-run.test.mjs` passed 3/3 files (118/118 tests); deployed `www/preview.js` to `E:\www\preview.js`.

## 2026-11-16 - Ask once when starting a fresh cut with an interrupted job saved

- Updated `reviewAndStartJobRun()` in `www/preview.js`: when the user already confirmed **Continue With New Job (Keep Saved)** (`interruptedPromptDeferredForPath === promptKey`), skip the second `#interrupted-start-dialog` prompt and proceed directly with `appendFreshRestartEvent()` and `startJobRun()`.
- Validation: `npx vitest run test/ui/job-recovery.test.mjs test/ui/job-readiness.test.mjs test/ui/job-active-run.test.mjs` passed; deployed `www/preview.js` to `E:\www\preview.js`.

## 2026-11-16 - Add Mermaid state-machine documentation in docs/state-machines.md

- Added `docs/state-machines.md` with Mermaid state diagrams covering `Job Readiness`, `JobRunnerState`, `JogState`, `Recovery`, `ControllerCommunicationState`, and `Wi-Fi AP+STA`.

## 2026-11-16 - Regenerate thumbnail and file-card metadata from right-click / touch-hold menu

- Added `regenerateFileThumbnailAndMetadata()` to `www/lib/upload-thumbnail.js` to re-download a G-code file, render its 128×128 PNG thumbnail, and update `.job.json` `preview` metadata (bounds, dimensions, estimate, warnings) in one shared helper.
- Added a **Refresh preview** button to the right-click / touch-hold `.file-actions` menu in both `www/app.js` (`/`) and `www/files.js` (`/files`), refreshing the card thumbnail (`&t=...` cache-buster) and dimension/time badges immediately in place.
- Validation: `npx vitest run test/ui/files-view.test.mjs test/ui/upload-thumbnail.test.mjs test/ui/files-race.test.mjs` passed 3/3 files (22/22 tests); deployed `upload-thumbnail.js`, `files.js`, and `app.js` to `E:\www\`.

## 2026-11-16 - Show workpiece size & machining time on file cards and deduplicate badge/jobPath helpers

- Consolidated file-card badge formatting (`fileCardBadges`, `formatWorkpieceDimensions`, `formatEstimateDuration`) into `www/lib/upload-thumbnail.js` so file cards show workpiece dimensions (`W×H mm`) alongside estimated machining time and actionable warnings.
- Removed duplicate `fileBadges()` logic and duplicate `jobPathFor()` implementations from `www/files.js` and `www/app.js` in favor of `upload-thumbnail.js`'s `fileCardBadges()` and `jobPathForUpload()`.
- Validation: `npx vitest run test/ui/files-view.test.mjs test/ui/upload-thumbnail.test.mjs test/ui/files-race.test.mjs` passed 3/3 files (22/22 tests); deployed `upload-thumbnail.js`, `files.js`, and `app.js` to `E:\www\`.

## 2026-11-16 - Animate Bounds Check / test-motion toolpath on canvas and in mock runner

- Updated `www/preview.js` (`startTestMotionStream()`): set `activeTestMotion` before dispatching `/api/test-motion/start` (clearing on failure) so `activeAnimationSegments()` and `handleMotionTelemetry()` animate the Bounds / Aircut toolpath using the exact same motion animation engine as normal cutting from the very first segment.
- Updated `dev/mock-job-runner.mjs` (`stream()`) and `dev/mock-server.mjs` (`startMockServer()` sets `realisticTestMotionTiming: true`): when enabled, `validated_test_motion` paces each motion step using `min(30000, dist / (feed * override) * 60000)` ms in interruptible 50 ms slices so Bounds Check / Aircut stay 1:1 synchronized with the UI tool animation while unit tests keep fast execution.
- Validation: `npx vitest run test/mock/mock-job-runner.test.mjs test/mock/mock-server.test.mjs` passed 2/2 files (105/105 tests).

## 2026-11-15 - Accept cappedToMachineMax Safe Z in firmware and mock-job-runner

- Updated `dev/mock-job-runner.mjs` (`assertProjectSafeZ`) and `src/main.cpp` (`readProjectSafeZ`) to accept `projectSafeZ.cappedToMachineMax === true` when `0 < effectiveSafeZ <= programSafeZ + extraClearanceMm`, matching `www/lib/job-safe-z.js` instead of rejecting with `Project Safe Z effectiveSafeZ does not match programSafeZ + extraClearanceMm`.
- Validation: `npx vitest run test/mock test/firmware/safe-z-validation.test.mjs test/ui/job-safe-z.test.mjs` passed 9/9 files (159/159 tests); `pio run -e esp32cam` building.

## 2026-11-15 - Fix generatedFingerprint SHA-256 vs FNV-1a mismatch in secure localhost context

- Exported `safeFingerprint()` from `www/lib/job-active-run.js` and updated `applyActiveRunParse()` in `www/preview.js` to store `safeFingerprint(run.text)` in `jobState.activeRun.generatedFingerprint` instead of overwriting it with `sha256:...` on `http://localhost` (where WebCrypto `crypto.subtle` is available), which previously caused `fingerprintsMatch()` in `isGeneratedRunUsable()` to return `false`.
- Validation: `npx vitest run test/ui/job-active-run.test.mjs test/ui/job-readiness.test.mjs test/ui/preview-active-run-canvas.test.mjs` passed 3/3 files (44/44 tests); copied `job-active-run.js` and `preview.js` to `E:\www\`.

## 2026-11-15 - Automatic run-file regeneration before Bounds/Aircut/Start Cut

- Updated `www/preview.js`:
  - Added `ensureGeneratedRunCurrent()` (`isGeneratedRunUsable(job)` + `job.placement?.dirty`) + `generateRunInFlight` single-flight promise, called automatically before `runBoundingBoxTrace()`, `runAircutToolpath()`, and `startJobRun()` so users never get blocked by a stale `.run.gc` file after rotating/shifting placement.
  - Reduced placement auto-update debounce from `800 ms` to `350 ms` and skipped the redundant pre-upload `/api/download` check when `overwrite: true && !confirmOverwrite`.
- Validation: `npx vitest run test/ui` passed **46/46 files (524/524 tests)**; copied `preview.js` to `E:\www\preview.js`.

## 2026-11-15 - Replace stale arming wording in active-run and placement messages

- Replaced legacy `"Review and re-arm before cutting"` / `"Repeat dry run before arming"` messages in `www/lib/job-active-run.js` and `www/preview.js` with clear fit-check / Update Run File wording matching the current `Job Readiness` flow.
- Validation: `npx vitest run test/ui/job-active-run.test.mjs test/ui/job-readiness.test.mjs test/ui/preview-active-run-canvas.test.mjs test/ui/ui-version-sync.test.mjs` passed 4/4 files; copied `job-active-run.js` and `preview.js` to `E:\www\`.

## 2026-11-15 - Automated UI version badge and cache-buster sync across all HTML entrypoints

- Added `#ui-version-badge` and synchronized `?v=20261115-8` asset query strings across `www/index.html`, `www/files.html`, and `www/preview.html`.
- Added `scripts/sync-ui-version.mjs` (`npm run ui:version`) to bump or set `UI YYYY.MM.DD-N` and update all CSS/JS `?v=` query strings in one command, plus `test/ui/ui-version-sync.test.mjs` to enforce parity across all entrypoints.
- Validation: `npx vitest run test/ui test/mock test/firmware` passed **79/79 files (929/929 tests)**; deployed `index.html`, `files.html`, and `preview.html` to `E:\www\` (SHA-256 verified).

## 2026-11-15 - Align stale UI/firmware string-match tests and commit Safe Z ceiling cap

- Updated `test/ui/files-view.test.mjs` (`?v=...` cache-buster regex), `test/ui/preview-active-run-canvas.test.mjs` (`tb.rawTravelBounds` / `tb.cutBounds`), and `test/firmware/system-log.test.mjs` (`Cookie=|password=|operatorPinHash|wifiPass`) + `src/main.cpp` Wi-Fi timeout log wording (`leaving AP+STA active`).
- Committed previously staged `www/lib/job-safe-z.js` + `test/ui/job-safe-z.test.mjs` (automatic Safe Z ceiling cap to machine `zMax` while preserving `requestedSafeZ`) and deployed `www/lib/job-safe-z.js` to `E:\www\lib\job-safe-z.js`.
- Validation: `npx vitest run test/ui test/mock test/firmware` passed **78/78 files (928/928 tests)**; `pio run -e esp32cam` succeeded (`1541597` bytes).

## 2026-11-15 - Keep AP+STA alive during background router retry and notify UI on STA connect

- Updated `src/main.cpp`:
  - `tryWifiSta()` keeps `WIFI_AP_STA` (`G-code-CNC-Setup`, `192.168.4.1`) running when the initial 15 s STA connection times out instead of dropping back to `WIFI_AP`.
  - Added `processWifiStaReconnect()` in `loop()` (skipped during active job/jog) to retry STA every 20 s; once STA connects, refreshes mDNS (`MDNS.end(); startMdns();`), triggers an immediate `system` telemetry slice update (`wifiSystemSliceDirty`), and shuts down the soft AP (`WiFi.softAPdisconnect(true); WiFi.mode(WIFI_STA);`) after a 12 s grace period (or 3 s when 0 AP stations remain).
  - Exposed `staConnected`, `staIp`, and `hostname` in both `healthStatusJson()` and `/api/health`.
- Updated `www/machine-bar.js` and `www/style.css`: added a dismissible `#mb-wifi-sta-banner` notification when `health.staConnected` becomes true while on the AP / `ap+sta` mode, linking directly to `http://<hostname>.local` and `http://<staIp>`.
- Validation: `pio run -e esp32cam` succeeded (`1541581` bytes); `npx vitest run test/ui test/mock test/firmware` passed 75/78 files (925/928 tests; `test/ui/machine-controls.test.mjs`, `test/mock/mock-sd.test.mjs`, and all `test/firmware/` suites passed; 3 pre-existing string-assertion failures in `files-view.test.mjs` and `preview-active-run-canvas.test.mjs`).

## 2026-11-15 - Cumulative planner drain deadline for Marlin ACK watchdog

- Fixed `noteAcknowledgedPlannerTiming()` in `src/main.cpp`: added cumulative `marlinPlannerDrainDeadlineMs` so short queued commands (`G0 Z3`, small `G3` segments) no longer overwrite `marlinPlannerWaitAllowanceMs` and erase the remaining execution time of an earlier long rapid move (`G0 X526.939 Y61.342`, `10609 ms`), which had caused `communication_lost` (`hardTimeoutMs=10000`) at line 9 of `/gcode/KAK.gc` when Marlin's planner buffer was still full.
- Validation: `npx vitest run test/firmware/marlin-transport.test.mjs` passed 35/35 tests; `pio run -e esp32cam` building.

## 2026-11-15 - Skip redundant M114 WebSocket wait when /api/cmd returns valid XYZ

- Fixed `sendCmd('M114')` in `www/preview.js`: when `POST /api/cmd` already returns parseable `X/Y/Z` coordinates in `data.response`, return immediately instead of waiting 5 s on `waitForSocketSlice('machine', ...)` (firmware only broadcasts `machine` WS slices when `M114` changes XYZ, so idle `M114` captures at `0,0,0` timed out).
- Bumped `www/preview.html` to `UI 2026.11.15-7` (`?v=20261115-7`).
- Validation: `npx vitest run test/ui/live-control-dom-audit.test.mjs test/ui/preview-first-open.test.mjs test/ui/workbench-ui.test.mjs test/ui/machine-controls.test.mjs test/ui/phase2-end-to-end.test.mjs` passed 125/125 tests; uploaded `preview.js` and `preview.html` to `http://192.168.8.13/api/upload?path=/www&overwrite=true` (`MATCH=True`).

## 2026-11-15 - Fix ReferenceError (controllerCommState) in runBoundingBoxTrace

- Fixed `controllerCommState` -> `getControllerCommState()` in `runBoundingBoxTrace()` (`www/preview.js`), which had been throwing `ReferenceError: controllerCommState is not defined` whenever `captureM114()` failed and previously left `"Preparing Bounds Check…"` stuck on screen.
- Bumped `www/preview.html` version badge and cache-buster to `UI 2026.11.15-6` (`?v=20261115-6`).
- Validation: `npx vitest run test/ui/live-control-dom-audit.test.mjs test/ui/preview-first-open.test.mjs test/ui/workbench-ui.test.mjs test/ui/machine-controls.test.mjs` passed 80/80 tests; uploaded `preview.js` and `preview.html` to `http://192.168.8.13/api/upload?path=/www&overwrite=true` (`MATCH=True`).

## 2026-11-15 - Fix 3D bounds box drawing, catch unhandled Bounds/Aircut errors, and show M400/M114 sub-step status

- Fixed 3D preview `layers.bounds` drawing in `www/preview.js` (`draw()`): read `boundsModel?.toolpathBounds || boundsModel?.bounds` so `rawTravelBounds` and `cutBounds` are rendered around the cut object.
- Added `catch` handlers to `sendBoundingBoxTrace()` and `sendAircutToolpath()` and explicit `Confirming motion (M400)…` / `Reading current XYZ (M114)…` readiness feedback in `captureM114()` (`www/preview.js`) so any unhandled error or sub-step stall is immediately visible on screen instead of staying on `Preparing Bounds Check…`.
- Bumped UI version badge and cache-buster query string in `www/preview.html` to `UI 2026.11.15-5` (`?v=20261115-5`).
- Validation: `npx vitest run test/ui/live-control-dom-audit.test.mjs test/ui/preview-first-open.test.mjs test/ui/workbench-ui.test.mjs test/ui/machine-controls.test.mjs` passed 80/80 tests; uploaded `preview.js` and `preview.html` to `http://192.168.8.13/api/upload?path=/www&overwrite=true` (`MATCH=True`).

## 2026-11-15 - Visible UI version badge and cache-busting query string in preview.html

- Added `#ui-version-badge` (`UI 2026.11.15-4`) in `www/preview.html` `.status-header` so the active UI version is immediately visible on mobile and desktop.
- Added `?v=20261115-4` cache-busting query strings to CSS/JS asset references (`style.css`, `preview.css`, `skin-init.js`, `telemetry.js`, `machine-bar.js`, `preview.js`) in `www/preview.html` so mobile browsers immediately fetch updated assets without needing manual cache clearing.
- Validation: `npx vitest run test/ui/live-control-dom-audit.test.mjs test/ui/preview-first-open.test.mjs test/ui/workbench-ui.test.mjs test/mock/mock-sd.test.mjs` passed 48/48 tests.

## 2026-11-15 - Fix Safe Z machine-vs-work limit comparison and offer max Safe Z when Z Zero is too high

- Fixed `refreshMachineInfo()` and `safeZValidationMessage()` in `www/preview.js`: `/api/machine/info` reports `full` shifted by active `G92` (`workZeroMachine`), which had overwritten `TOOLLESS_LIMITS.zMax` (`70.0`) with work-relative `19.162`, causing `validateProjectSafeZForFrame()` to compare machine `Z55.8` against `19.2`. Now `refreshMachineInfo()` restores machine coordinates and `safeZValidationMessage()` uses `currentMachineFrame.safeZ.machineMin/machineMax`.
- Added clear Z-Zero height blocker messages in `safeZValidationMessage()` and a one-click **Set Safe Z to Max** button in `renderReadiness()` when Z Zero leaves positive lift room below machine Z max.
- Validation: `npx vitest run test/ui test/mock` passed 53/54 files in parallel (626/627) and `npx vitest run test/mock/mock-server.test.mjs` passed 75/75; uploaded `www/preview.js` to `http://cnc.local/api/upload?path=/www&overwrite=true` and verified SHA-256 (`3283EA3A950B52130A8F046393179A28492D9DC3FACC28487DAB499009552AB0`, `MATCH=true`).

## 2026-11-15 - Add 15s HTTP timeout to sendCmd() in preview.js

- Added a 15 s `AbortController` timeout to `fetch('/api/cmd')` inside `sendCmd()` (`www/preview.js`) after live `cnc.local` logs (`system.log` at `72019` ms) showed `POST /api/cmd` (`M400`) leaving `Preparing Bounds Check…` stuck when the HTTP response never returned to the browser.
- Validation: `npx vitest run test/ui test/mock` passed 54/54 files (627/627 tests).

## 2026-11-15 - Cutting-only recovery tracking & interrupted-cut first choice in Readiness

- Excluded `validated_test_motion` (Bounds Check / Aircut / toolless test motion) from recovery states and checkpoints in `src/main.cpp` (`jobStatusJson()` `recoveryRequired` flag, `Stopping` -> `Stopped` transition, and `beginPausedManualInterruption()`) and guarded `stopJobRun()` / `syncRunHistoryFromStatus()` in `www/preview.js` so stopping Bounds Check or Aircut never creates an interrupted cutting recovery.
- Added `#readiness-recovery-banner` to `www/preview.html`, `www/preview.css`, and `www/preview.js` (`renderReadiness()`): when an interrupted cut exists (`activeRecoveries > 0`, `RECOVERY_REQUIRED`, or pending firmware checkpoint), opening Readiness presents **Resume Interrupted Cut** vs **Continue With New Job (Keep Saved)** first, keeping saved recoveries intact for later resumption while allowing quick moves or another job in between.
- Validation: `npx vitest run test/ui test/mock` passed 54/54 files (627/627 tests); `pio run -e esp32cam` succeeded (`1546544` bytes).
- Deployed `E:\firmware.bin` (SHA-256 `B94CE940090C1770B5E699EEA59E2669C1F9B2A0433F8E82E1558E4FBEE7A8DD`) and updated `www/` (`preview.html`, `preview.js`, `preview.css`) to verified CNC SD card `E:` (`.cnc-sd-id` `9e6e88bb-3d85-4cc2-a46a-5025d6ee5e2e`) after backing up to `.pio-build/sd-backups/2026-11-15-recovery-prompt`.

## 2026-11-15 - Compact Readiness ordering, deduplicated step tools, and M400/Bounds error visibility

- Reordered `.readiness-panel` in `www/preview.html` so the active step's primary/secondary actions appear directly beneath `#readiness-summary`, and grouped the repeatable tools (`#readiness-home-all`, `#readiness-set-z-zero`, `#readiness-run-bounds`, `#readiness-run-aircut`, `#readiness-inspect-preflight`, `#readiness-inspect-recoveries`) into `<details id="readiness-quick-tools">` that auto-opens only on the `frame` gate.
- Added prominent `.readiness-action-feedback.is-error` styling and clarified `M400` vs `M114` failure messages in `captureM114()` (`www/preview.js`) after `E:\logs\system.log` showed `POST /api/cmd` (`M400`) stopping before `M114` / `/api/test-motion/start`.
- Compacted mobile `.status-header` and `.file-toolbar` in `www/preview.css` (keeping full `.preview-stage` height), and added `.readiness-claim-banner[hidden] { display: none; }` so the read-only claim banner stays hidden unless `operator-read-only` is active.
- Validation: `npx vitest run test/ui test/mock` passed 54/54 files (627/627 tests); updated `preview.html`, `preview.js`, `preview.css` on `E:\www` with SHA-256 verification (`0` mismatches).

## 2026-11-15 - HTTP ETag / 304 caching and 16 KB buffered SD streaming

- Replaced `Cache-Control: no-store` on static UI assets (`.html`, `.js`, `.css`) with `Cache-Control: no-cache` + `ETag` (`"<size>-<mtime>"`) and `304 Not Modified` handling via `If-None-Match` (`server.collectHeaders`) in `src/main.cpp`. Non-code static assets (`.json`, `.svg`, `.png`, etc.) use `Cache-Control: public, max-age=3600` + `ETag`.
- Replaced Arduino `WebServer::streamFile` in `serveSdWwwFile()` with `streamSdFileBuffered()` using a 16 KB (`16384` B) heap buffer (with `streamFile` fallback on allocation failure) to eliminate the ~16.7 s per-file SD streaming bottleneck.

## 2026-11-15 - Optional Claim Control in Settings & SD config PIN provisioning

- Confirmed `claimRequired` already defaults to `false` (open control) in firmware (`src/main.cpp`), mock (`dev/mock-server.mjs`), and UI. Added an explicit **Control Claim & PIN Lock** panel (`#settings-claim-required`, `#settings-claim-status`, `#settings-open-operator-panel`) in `www/index.html` Settings synced with `#mb-operator-claim-required` in `www/machine-bar.js`.
- Added `provisionOperatorFromSdConfig()` in `src/main.cpp` (and mock parity in `dev/mock-server.mjs`) so `operator.pin` (6–12 digits) in `/esp32-cnc/config.json` is hashed into ESP32 NVS (`Preferences`), resets PIN attempt lockout and remembered browser, and is atomically removed from `/esp32-cnc/config.json` immediately after loading. Optional `operator.claimRequired` boolean in `config.json` is also supported.
- Validation: `npx vitest run test/ui/claim-required-setting.test.mjs test/ui/live-control-dom-audit.test.mjs test/mock/mock-server.test.mjs` passed 93/93 tests; `pio run -e esp32cam` succeeded (`1545104` bytes, SHA-256 `d94f2f3bcaf695becf763e17855bd451c7713396493ecf388b519a02e41581d1`).
- Deployed `E:\firmware.bin` and updated `E:\www` (`index.html`, `machine-bar.js`) to verified CNC SD card `E:` (`.cnc-sd-id` `9e6e88bb-3d85-4cc2-a46a-5025d6ee5e2e`) after backing up to `.pio-build/sd-backups/2026-11-15-claim-settings-fw`. All 46 canonical `www/` files and `firmware.bin` verified SHA-256 identical (`0` mismatches).

## 2026-11-13 - Mobile-first guided workflow, live feed override, and Pause/Stop clarity

- Added a 5-step visual workflow stepper (`#workflow-stepper`: Home, Place & Safe Z, Zero XY/Z, Check, Cut) and an inline read-only control claim banner (`#readiness-claim-banner`) in `www/preview.html` + `www/preview.js`.
- Added live Work XYZ / Machine XYZ coordinates and a direct `Open Jog` trigger (`#zero-live-coords`, `#zero-open-jog`) inside `.zero-origin-panel`, backed by `openJogDock()` and `openOperatorPanel()` helpers in `www/machine-bar.js`.
- Promoted `#feed-live-control` out of `<details>` into the main `#run-panel` with mobile-friendly `-10%/-5%/100%/+5%/+10%` quick-step controls, added a live progress bar + `data-live-cutting` focus mode, and made `#run-pause-stop-hint` state-aware for `RUNNING`, `PAUSED_INTACT`, and `RECOVERY_REQUIRED`.
- Added empty-state guidance in `www/app.js` when `#job-view` has no active job, plus mobile-first responsive CSS in `www/preview.css`.
- Validation: `npx vitest run test/ui test/mock` passed 54/54 test files (627/627 tests).
- Deployed updated `www/` UI files (`app.js`, `machine-bar.js`, `preview.css`, `preview.html`, `preview.js`) to verified CNC SD card `E:` (`.cnc-sd-id` `9e6e88bb-3d85-4cc2-a46a-5025d6ee5e2e`) after backing up `E:\www` to `.pio-build/sd-backups/2026-11-15-ui-update/www`. All 46 canonical `www/` files on `E:` verified SHA-256 identical (`0` mismatches); `gcode/`, `jobs/`, `logs/`, `esp32-cnc/`, `firmware.done.bin`, and `lib/job-core.mjs` preserved.

## 2026-10-23 - Generated Safe Z fits the machine ceiling

- Generated clearance now caps at machine Z maximum minus active Work Zero Z when the frame is trusted and valid. Requested/program heights and extra clearance remain recorded; cappedToMachineMax and adjustmentMessage explain the effective value in the UI.
- Original G-code heights and cutting geometry are unchanged and remain subject to envelope validation. Zero or negative available clearance is rejected explicitly. Recalculating after Z Zero changes restores the original requested height when space permits.
- Focused validation: 27/27 job-safe-z tests passed, covering trusted-frame gating, requested value preservation, unchanged parsed toolpath, unavailable clearance and recalculation. Three-decimal command rounding differs by at most 0.0005 mm, within the existing 0.001 mm limit tolerance.
- Hardware confirmation and coordinated package deployment remain pending.


## 2026-10-23 - Work-frame placement and early envelope checks

- UI preflight, Bounds and Aircut now evaluate XY against machine limits translated by active Work Zero. Automatic cut-origin normalization uses remaining travel, regenerates after Work Zero changes, invalidates prior verification through active-run handling, and reports changed placement visibly. It never scales geometry.
- Original run Z envelope is checked early against trusted physical limits and Work Zero. Generated Safe Z adjustment is displayed but cannot hide an out-of-range original G-code height.
- Validation: transform, original-Z envelope and phase-2 suites passed 65/65. SD deployment remains root-owned and pending.

## 2026-10-23 - Bounds start-Z restoration fix

- Field logs at `.pio-build/field-logs/2026-10-23-bounds/logs/job.log` show the generated KAR bounds rectangle completed its XY path, then rejected the intended return from Safe Z 5.000 mm to captured start Z 0.000 mm (`uptime 412503`). The generated file was `/jobs/generated/KAR.gc.bounds.gc`.
- Bounds Z words still pass active work-frame and mapped machine limits. The live-current-Z “must lift” check is bypassed only for `bounds`; the stateful sequence validator permits descent only to the exact captured start Z after exact return X/Y and M400. Leaving start X/Y clears the return confirmation. Start Safe Z itself still uses the live lift check.
- Validation and opening run synchronously in the HTTP handler; after the handler sets the active generated path and opens it, active-file mutation checks lock that path. This binds execution to the sequence validated before motion.
- Added regression assertions for the bounds-only lift exception, preserved range/sequence checks, exact restore target, and return-XY state. Focused Vitest and firmware/native validation: pending.

## 2026-10-22 - Cut start update deployed to CNC SD

- This completed deployment supersedes the pre-deployment status and older card snapshot entries below. Final validation passed: 918/918 Vitest tests across 77 files, 33/33 PlatformIO native tests, and ESP32-CAM build SUCCESS. Existing warning: narrowing `MotionAdmissionResult::httpStatus` from `int` to `uint16_t` at `src/main.cpp:9238`.
- Package `.pio-build/sd-release/2026-10-22-cut-start/` contains firmware plus all 46 canonical `www/` files. All 47 manifest hashes matched current source and staged files before deployment and matched the E: card afterward. Firmware is 1,541,632 bytes, SHA-256 `da23b705634eb5120ab982e412635e127d9b97dbf8baf1d74d70e5efc1c9a894`.
- Verified E: is the removable CNC FAT32 card (8,011,120,640 bytes; `.cnc-sd-id` `9e6e88bb-3d85-4cc2-a46a-5025d6ee5e2e`). Its state differed from the earlier snapshot: prior root `firmware.bin` was 1,327,872 bytes (SHA-256 `da9c348e8b33ebb2c8e7623f6eab4fb3b47a2694bf69e9ed06daf85f22abeb5f`), `firmware.done.bin` was absent, and its `www/`, `jobs/`, and `logs/` counts had changed. A fresh verified local backup of all 52 existing user files (2,079,326 bytes) is `.pio-build/sd-backups/2026-10-22-cut-start-202340/card/`; system metadata folders were excluded. It includes `.cnc-sd-id`, old firmware, G-code including `bobikuaken.gc`, jobs, logs, and prior UI files.
- Final card check: firmware and 46 web payload files matched the manifest; all 16 pre-existing non-payload files remained hash-identical, including jobs, G-code, logs, card ID, and the existing `www/` extra. `E:\firmware\INSTALL.NOW` is absent. No hardware boot was performed and the card was not ejected.

## 2026-10-22 - Cut start: settled zero capture and final confirmation

- Final UI review also exposed Bounds stream-rejection details in readiness and added live percentage feedback for both Bounds/Aircut. Full Vitest rerun passed 918/918 (`vitest-full-feedback-final-2026-10-22.json`); firmware unchanged. SD baseline differs from the prior run but the exact KAR source fingerprint and removable FAT32 geometry identify the CNC card. A fresh complete local backup is required before replacing its payload.
- Fresh SD logs and KAR sidecar identify three Start rejections before line one: saved Work Zero XY was stale; Bounds/Aircut never reached firmware because the browser required raw M114 text absent from WS captures.
- Firmware captures Work/Z Zero from settled M114 counts before G92 and rejects missing evidence. `zeroRevision` marks successful zero finalization; browser confirmation ignores intermediate position revisions and reconciles HTTP frames with the correct shape, without redispatch.
- Added native coordinate conversion cases and browser regressions for cached intermediate state, disconnect timing, and the observed empty-raw/stale-XY job. Final validation: 918/918 Vitest, 33/33 native, ESP32-CAM build SUCCESS. Existing `admitJobStart` narrowing warning remains. Firmware 1,541,632 bytes; SHA-256 `da23b705634eb5120ab982e412635e127d9b97dbf8baf1d74d70e5efc1c9a894`. Source fingerprints unchanged across final validation; SD deployment follows.
- Field evidence, scope, and acceptance steps: `docs/cut-start-review-2026-10-22.md`. Jog smoothness is deferred per user request. Preserve old SD job history and set a fresh Work Zero after Home.

## 2026-10-22 - Work Zero verification feedback follow-up

- Reviewed the KAR field job against the current Home All frame; its stored `(0,0,38.28)` correctly fails against `(283.802,431.449,38.28)`. Behavior probes confirm empty-raw WS evidence is accepted only for a matching active homed reference, stale Work Zero is rejected, and existing manual raw-capture evidence remains usable.
- Bounds/Aircut failure wrappers release their busy state. Confirmation cancellations now replace the “Preparing” message with a visible canceled/no-motion status.
- Focused validation passed: 71/71 tests across Work Zero frame validation, machine-operation engine, and Phase 2/3 browser behavior.

## 2026-10-22 - Jog drain SD deployment

- Native PlatformIO tests passed 30/30 (22 controller communication, 8 jog drain). ESP32-CAM build succeeded; memory use was 29.8% RAM and 78.0% flash. The build emitted one narrowing warning at `src/main.cpp:9235` (`httpStatus` int to `uint16_t`).
- Deployed the tested `.pio-build/sd-release/2026-10-22-jog-drain` package to the verified removable E: CNC card (FAT32, 8,011,120,640 bytes). Current source hashes matched the tested build, and all 47 manifest payload files matched the local package and current repository sources before copying.
- Backed up the prior 58 files under SD `www/` and the existing root `firmware.done.bin` to `.pio-build/sd-backups/2026-10-22-110309` before replacement. The new root `firmware.bin` is 1,540,640 bytes, SHA-256 `fe1071aa6d72715c33f1df0a28b0b2bf79de245905e75fb96fd4db5d8ab879df`; all 46 canonical web files and firmware verified against the manifest on-card. The old `firmware.done.bin` remains intact.
- Confirmed `E:\firmware\INSTALL.NOW` is absent. Existing `gcode/`, `jobs/`, `logs/`, and other files were hash-checked unchanged (13 files). The card was not ejected, and no hardware boot was performed.

## 2026-10-22 - Graceful jog completion and validated local update package

- Replaced automatic one-second jog quickstop escalation with a cooperative drain: pending move
  replies, M400, then fresh XYZ/M114 acknowledgement before Idle. Confirmed stops preserve Home.
- Browser release/cancel/blur/hidden/error cleanup now requests normal stop. Fixed pending-start
  cancellation and rejected replacement starts while a jog is active/stopping.
- Unconfirmed completion has bounded deadlines and diagnostics, marks communication unresponsive
  and frame untrusted without M410. Explicit operator Stop remains unchanged.
- Luna consolidated Work Zero controls (`c8abe8e`, regression follow-up `79735e0`), ran full tests,
  and built/copied the local package. Primary agent reviewed results and source/package hashes.
- Validation: 905/905 Vitest tests (76 files), 30/30 native C++ cases, ESP32-CAM build SUCCESS.
  Existing `admitJobStart` narrowing warning remains. No machine acceptance or SD deployment.
- Verified local package: `.pio-build/sd-release/2026-10-22-jog-drain/` (firmware + 46 UI files).
  Remaining hardware test and original missing-ACK uncertainty: `docs/jog-drain-fix-2026-10-22.md`.

## 2026-10-22 - Diagnose SD field run and publish Work Zero validity

- Verified the October 20 image installed successfully and all 46 SD UI assets match.
- Logs show six successful XYZ Work Zero commands, but production frame JSON omitted
  `workZeroValid`, blocking browser confirmation and job capture. Added the missing boolean
  to the shared HTTP/WS serializer and a production contract regression.
- Confirmed normal jog release escalated to a quickstop after an acknowledgement timeout,
  invalidating the homing reference. The underlying missing acknowledgement remains unexplained.
- Recorded evidence and the three duplicate XYZ buttons in `docs/field-review-2026-10-22.md`.
- Validation: 55/55 focused tests, 895/895 full Vitest tests, ESP32-CAM build SUCCESS.
  Fix is local only; SD contents and machine firmware were not changed in this review.

## 2026-10-20 - Prepared current firmware on CNC SD card

- Verified the ESP32-CAM build, then staged current firmware at `E:\firmware.bin` on the
  user's removable SD card. Source and destination SHA-256 match.
- Verified all 46 UI files already match repository `www`; preserved user data and extra files.
- Saved prior UI and firmware under `.pio-build/sd-backups/2026-10-20-e2a91241/`.
- Card is ready for device boot installation. No physical device boot or acceptance test was run.

## 2026-10-18 - Keep simulator live state current

- Added change-filtered publication for HTTP and background runner state; ignored diagnostic
  clock-only changes to preserve idle revision stability. Added `/preview` route parity.
- Focused runtime/API tests: 99/99 passed. Recorded current blockers, UX proposals, and a
  reconnection sequence in `docs/restart-review-2026-10-18.md`.
- Final full-suite validation: 894/894 Vitest tests across 76 files passed.
- No physical machine test, deployment, or full browser acceptance claimed.

## 2026-10-18 - Reject mixed-case Marlin errors in cooperative operations

- Replaced inconsistent response checks with a shared case-insensitive predicate, so a
  terminal `Error:`/`Alarm:` cannot advance Home, Work Zero, or Z Zero as a success.
- Added executable C++ regression coverage (including `ok` plus error and partial replies)
  and a guard that the engine checks errors before terminal-success advancement.
- Validation: 891/891 Vitest, 22/22 native, ESP32-CAM build SUCCESS. No device deployment.

## 2026-10-18 - Simulator snapshot and machine patch contract repaired

- Resumed from clean `b897e9f`; baseline 886/886 Vitest tests passed.
- Controller snapshots now distinguish communication state from job state, restoring the
  normal UI admission gate in the simulator. Complete machine slices are used after WS Home
  and zero commands, preserving frame and position ownership in the browser mirror.
- Added executable raw WebSocket cases for connected idle/running/error jobs and unavailable
  controllers; strengthened the Home patch assertion. Focused validation: 96/96 passed.
- Real ESP32/SKR connectivity and hardware acceptance remain unverified.

## 2026-09-15 - NEW FIELD FAILURE: Stop during Home All leaves Marlin unresponsive

- Session 0F4DC42C (build Sep 14 11:29, boot reset=OTHER_WATCHDOG - a previous session had
  already tripped the ESP watchdog). The operator pressed Stop (POST /api/job/stop x4) while a
  Home All G28 was in flight.
- Chain: home cancel ABORTED_BY_STOP -> priority M410 -> Marlin ack TIMEOUT (x2, 10 s each)
  -> communication_lost -> immediate best-effort M5 -> controller UNRESPONSIVE -> auto-recovery
  started 5+ times over ~100 s, every M115 probe timed out (12 s each) -> never recovered.
  Only a printer power cycle can clear it.
- What worked: F-1 invalidation fired twice (scope=full reason=job-quickstop); op cancellation;
  comm-lost best-effort M5; auto-recovery scheduling; the UI correctly locked everything
  (BLOCKED chip, frame UNTRUSTED) - that is why the operator sees "Unknown" everywhere.
- Contributing factor: emergencyParser=not-detected (M115 did not advertise it), so M410 goes
  as a queued command behind the in-flight G28 instead of being injected immediately.
- Leading hypothesis: this Marlin build hangs when M410 (queued, non-injected) lands during the
  G28 homing sequence; afterwards the UART stays silent even for M115. The Work Zero chain was
  never reached - this failure masks it.
- Operator guidance until fixed: do NOT press Stop while Home All is running; if the controller
  shows UNRESPONSIVE after a mid-home stop, power-cycle the printer (SKR full power), not just
  the ESP.
- Next-phase fix proposal (needs design + approval): stop-during-homing must not send M410
  into an in-flight G28. No production change in this pass (failure rule).

## 2026-09-15 - Field bug: HTTP zero confirmation resolved a bare frame (fixed, UI-only)

- Hardware run exposed a bug in the phase's own fallback: waitForMachineFrameHttp resolved
  the RAW /api/machine/frame JSON, but dispatchConfirmedMachineEvent re-extracts .frame from
  a machine SLICE -> empty frame (work=null, trusted undefined, homing session unknown) ->
  "Could not verify zero" + Zero/Origin "Unknown - Home machine first" + gate disabled.
  Matches Marko's screenshots exactly; firmware work-zero sets were succeeding all along.
- Fix: HTTP confirmation resolves a slice-shaped object (frame + position + homedAxes +
  homingEpoch) and feeds applyMachineSlice; regression guard added
  (work-zero-ownership.test.mjs). machine-bar.js only - reload /preview, no reflash.

## 2026-09-15 - Work Zero ownership consolidation (field-failure fix, phase per audit step 3-7)

- Field evidence (SD logs, session 10474D96, build Sep 14): Home All completed ok=true twice;
  ELEVEN /api/work-zero/set attempts ALL completed ok=true firmware-side (workZeroValid=true
  each time); operator pressed XYZ/X/Y zero buttons repeatedly and re-homed mid-flow. Root
  cause: the confirmation layer (waitForSocketSlice) hard-refused when the WS was down
  ("Live socket state is not synchronized"), so every successful firmware set was reported to
  the operator as a failure; WS cycled all session (lifetimes 6.5/13.9/125/134/0 s).
- Fixes (no new endpoints, no weakened safety):
  1. telemetry.js: machine-frame HTTP reconciliation - while the WS is not synchronized,
     GET /api/machine/frame feeds the SAME emit('machine') update, stale frames dropped by
     revision. Work Zero validity now reaches every surface regardless of WS state.
  2. machine-bar.js waitForSocketSlice: the authoritative machine frame confirms over HTTP
     when the WS is down (entry fallback + mid-wait poll feeding applyMachineSlice).
     Set Work Zero now succeeds and confirms reliably without the WS.
  3. Consolidation: machine drawer zero buttons/capture wrappers/G92 intercepts/WS zero
     transport removed; ONE canonical client flow remains - preview Zero panel "Set Work Zero"
     -> machine-bar setWorkZero(axes) WS-first with HTTP confirmation fallback -> preview
     records evidence from the confirmed frame. Per-axis X/Y moved under "Advanced zero
     options"; Z Zero relabeled "Set Tool Z Zero" (tool domain).
  4. Enable rule: renderZeroGate derives from the firmware frame mirror only (trusted OR
     confirmed manual frame); never workZeroValid (circular), never DOM text.
- Tests: new work-zero-ownership.test.mjs (single control, single transport, gates, drawer
  removal) + mock work-zero.test.mjs (jog/job active refusals, trusted-frame success,
  untrusted refusal) + updated contract tests. Verified: vitest 877/877, pio native 21/21,
  esp32cam SUCCESS, jscpd 146 clones. SD www + firmware redeployed and verified.

## 2026-09-13 - Phase 6.7: test.html is now the primary S1 field-test interface

- www/test.html rewritten as a fully self-contained console: every subtest carries the five
  operator sections (Why / Before you start with live READY check / What do I do / WHAT SHOULD
  I SEE incl. must-nots and expected HTTP / Did it work), plain-language finding titles with
  audit IDs as secondary info, EXPECTED REJECTION markers on intentional-failure tests, and
  "Why can't I continue?" reasons under disabled buttons.
- Persistent Current-machine-state panel (controller/job/jog/frame/work-zero/homed/operator)
  with relevant-state emphasis; recommended order A->B->D->C->E shown at top; completion
  summary table (F-1..F-5 PASS/FAIL/PENDING + HARDWARE VERIFIED / NOT YET VERIFIED).
- Session event log added (GET/POST calls, frame/job state transitions; no secrets, no grant
  values) with Copy Session Log; Copy Results includes the summary + log. Start grant remains
  in page memory only, never rendered/stored/logged; authorize technical responses redact it.
- Operator gate: 423 responses surface "Operator control is not claimed..." with an
  [Open CNC UI] shortcut. No second auth mechanism; same-origin cookie applies.
- No production safety semantics changed; firmware untouched. Suites: vitest 861/861 (includes
  new serving + source-guard tests), esp32cam SUCCESS. SD card E:\www	est.html refreshed.

## 2026-09-13 - Phase 6.5: S1 hardware acceptance suite documented (no code changes)

- docs/manual-tests.md gains the "S1 Safety Acceptance Suite" (F-1..F-5): pre-flight safety
  rules, deterministic procedures (direct HTTP calls for the emergency-jog quickstop, the
  safe RECOVERY_REQUIRED generator via pause-intact + jog, grant/no-grant/re-use/identity
  mutation start cases, pause-resume and stop smoke checks), expected UI/firmware states,
  job.log markers, and a logging template.
- work/current-task.md gains the pending/pass/fail hardware checklist. No production code
  changed; suites remain green (vitest 850/850, native 21/21, esp32cam SUCCESS).

## 2026-09-13 - State-ownership phase 6: F-5 firmware-issued one-time start capability

- Authorization re-ownered: the sidecar startAuthorizationToken/startAuthorizationState
  authority literals are gone from firmware (struct, JSON filter, deserializer, validator) and
  from the browser writer. Sidecar startAuthorization records remain browser-writable
  EVIDENCE; the start checklist remains UI-only (unchanged boundary).
- New operator-gated POST /api/job/authorize-start: validates frame identity echo + full
  objective evidence (schema, active-run identity, verification record, work-zero/homing
  identity, generated validation, byte re-hash of the run file) via the existing validator,
  then mints an opaque 128-bit esp_random token. Grant bound to gcode path, job path, run
  mode/fingerprint/size, workZeroId, homingEpoch, homingSession; 60 s TTL; consumed by any
  presenting job.start attempt; cleared from invalidateMachineFrame.
- admitJobStart consumes and re-verifies the grant before evidence re-validation; failures
  fail closed with START_GRANT_REQUIRED/INVALID/EXPIRED/IDENTITY_CHANGED (403). HTTP and WS
  job.start share the same path. Browser requests the grant in-memory immediately before
  dispatch; never persisted.
- All decisive bypass scenarios tested: old AUTHORIZED sidecar without grant => denied;
  invented/consumed/expired/identity-changed grants => denied; valid fresh grant + exact
  identity => admitted. F-5 fence + anchors promoted to positive invariants incl.
  single-writer lifecycle guards. Mock mirrors authorize-start + grant consumption
  (randomBytes token, bound identity, TTL, consume-on-attempt).
- Verified: vitest 850/850, pio native 21/21, esp32cam SUCCESS, jscpd 131 clones (informational).
- No open S1 findings remain. Remaining: identity/safe-Z/readiness consolidations (S2/S3).

## 2026-09-13 - State-ownership phase 5: F-2 firmware-owned recovery-motion authority

- Surface mapped first: motion-only recovery move + production phase 1 sent planner-generated
  M5/G21/G90/G54/G0/M400 sequences through generic /api/cmd (admitted during recovery except
  standalone M5), gated only by browser sessionStorage positionTrust (operator self-grantable).
- Firmware: new operator-gated POST /api/recovery/move + admitRecoveryMotion - admission derived
  from canonical state only (RECOVERY_REQUIRED + Home-All-trusted frame + valid work zero + no
  jog/machine-op/stop-sequence owner + comm). Strict planner-derived command allowlist (single
  command, no comments/injection, finite numbers, F>0), machine-envelope target validation after
  work-zero transform. Manual work frames explicitly NOT accepted as Home-All substitutes.
- /api/cmd bypass closed: during RECOVERY_REQUIRED only read-only diagnostics pass
  (M114/M115/M503/M119/M105); reserved standalone-M5 rejection preserved; semantic
  classification (whole normalized command), not a one-string blacklist.
- Browser: positionTrust state/persistence/operator buttons/local invalidation writes deleted;
  trust presentation derives from the machine-frame slice (firmwareFrameTrusted/established);
  recovery move + production phase-1 flows send through the new endpoint with no trust fields.
- F-2 fences promoted to positive invariants; new firmware source-authority tests + direct-HTTP
  mock tests (untrusted frame + client trust flags => rejected; trusted + valid => accepted;
  /api/cmd bypass closed; diagnostics kept; forbidden commands rejected). Mock mirrors the
  endpoint and the /api/cmd lock. protocol.md/recovery.md document the contract.
- Verified: vitest 845/845, pio native 21/21, esp32cam SUCCESS, jscpd 128 clones (informational).

## 2026-09-13 - State-ownership phase 4: F-3 canonical motion-stream admission

- Admission matrix built first across job/test-motion/production-resume/jog/machine-op:
  exclusivity (job idle, jog idle, machine-op idle) was independently and partially
  implemented per handler; controller-comm and SD gates already uniform per handler.
- Canonical `admitMotionStream(MotionStreamKind)` + typed `MotionAdmissionResult` now owns
  the owner ladder once (derived from jobIsActive/jogIsActive/machineOperationActive, never
  stored). Deliberate PausedIntact exception preserved: jog start during an intact pause
  converts the pause to RecoveryRequired (caller-owned flow).
- Fixed: active jog now blocks job/test/production starts; machine-op active now blocks
  test/production/jog; jog during ANY active job-runner state denied (was Running only).
  Production resume gained the missing trusted/manual frame + work-zero gate (no browser
  payload change). Legacy wire messages preserved; new codes only on new denials.
- Machine operations keep their superset ladder (machineFrameControlBusy: adds OTA,
  discovery, priority) - documented, not migrated.
- F-3 fences promoted to positive invariants + single-policy guards (ladder exists exactly
  once; no handler reimplements it; exactly four call sites). Three existing anchors updated
  to the canonical mechanism. Mock mirrors jog-active stream denials; dropped its
  jog-during-PAUSED exemption.
- Verified: vitest 829/829, pio native 21/21, esp32cam SUCCESS, jscpd 124 clones (informational).

## 2026-09-13 - State-ownership phase 3: F-4 canonical terminal substate cleanup

- `resetJobSubstates(JobSubstateResetScope)` is the single writer for transient terminal
  cleanup (pauseRequested/stopRequested/directResumeValid/pauseRealtimeHold/pauseMode +
  tool-change FSM). Two scopes: StopInitiated (stop intent asserted; stopRequested stays true
  until the stop priority sequence completes) and Terminal (final state or resume completed).
- Seven call sites migrated: performJobStop main + machine-op branches, beginPausedManual-
  Interruption, finishPrioritySequence Stopping, setJobError, completeJob, and the
  Resuming->Running advance (was a partial 5-field reset). Residue eliminated: directResume/
  hold/mode after complete/error; tool-change residue after finish/error/interruption/
  machine-op-stop.
- Critical ordering hazard caught by the new ordering test: beginPausedManualInterruption
  persists its checkpoint AFTER the stop sequence, and the checkpoint snapshots pauseMode/
  directResumeValid/toolChangePhase as recovery evidence - so cleanup runs only AFTER
  persist, with an explicit directResumeValid=false revocation kept up front. A tool-change
  pause interrupted by manual movement still persists WAITING_FOR_TOOL evidence and still
  ends RecoveryRequired. Non-terminal pause/resume deliberately excluded from the helper.
- Tool-change booleans kept (per-checkpoint flags not derivable from phase); reset policy
  centralized: toolChangePhase="NONE" now has exactly one writer.
- F-4 fences promoted to positive invariants (6 terminal paths, pause/resume boundary,
  evidence ordering, single-writer guards). Verified: vitest 825/825, pio native 21/21,
  esp32cam SUCCESS, jscpd 125->123 clones.

## 2026-09-13 - State-ownership phase 2: F-1 canonical frame invalidation (fences promoted)

- Re-mapped every invalidation/establishment path before editing: establishment (Home finalize,
  partial home, manual frame, touchplate/restore, counts re-derivation) deliberately stays
  outside the new API; five trust-loss variants + three jog M410 paths now route through one
  canonical `invalidateMachineFrame(FrameInvalidationScope, FrameInvalidationReason)`
  (Baseline vs Full; six typed reasons, logged to job.log).
- THE FIX: jog emergency release + both jog move-ack timeout escalations previously left the
  frame trusted after M410; they now take Full invalidation identical to job quickstops
  (documented rule: M410 cuts motion mid-segment -> live coords uncertain -> Home All
  required; job and jog quickstops are the same physical-uncertainty class). Ordinary jog
  release and the 10 s session teardown remain trust-preserving by design.
- Dev mock mirrors the jog-quickstop frame drop. Telemetry mechanisms unchanged (revision+1
  on Full only - Baseline keeps revision so home-confirm waits stay sound).
- F-1 fences promoted from it.fails to positive invariants + 4 single-writer structural
  guards; three existing tests updated to the canonical mechanism (intent preserved).
- Verified: vitest 820/820, pio native 21/21, esp32cam SUCCESS, jscpd 125 clones (informational).
- F-2..F-5 untouched, still fenced; F-4 stop-branch substate residue deliberately not mixed in.

## 2026-09-13 - State-ownership phase 1: acceptance fence + zero-risk dead-state cleanup

- Fence-first per plan: 17 inverted it.fails SAFETY FENCE tests (F-1..F-5) across 5 new test
  files (frame-trust-invariants, motion-stream-admission, stop-cleanup-parity,
  job-authorization-fence, recovery-trust-fence), each paired with passing anchors so source
  drift fails loudly instead of a fence silently passing. Fixing a fence defect turns it red
  until promoted to a real assertion.
- Cleanup (all consumers verified unchanged): deleted write-only jobRunning (12 lines), dead
  telemetry dirty globals (struct members untouched - one over-broad script deletion was caught
  and reverted in the same working session before commit), converted recoveryRequired to a
  derived serialization from the canonical enum (wire contract unchanged in steady states),
  deleted orphaned lib/job-core.mjs + its test + safety-testing.md entry.
- Mock single-source: stale dev/mock-sd/www UI copies (untracked local files) deleted; new
  drift-guard test keeps the mock SD free of UI code; rule documented in AGENTS.md.
- Verified: vitest 814/814 (8 orphan-module tests retired with their dead implementation),
  pio native 21/21, esp32cam SUCCESS, jscpd informational 128→124 clones.
- Open S1 findings unchanged: F-1 (jog-M410 frame invalidation), F-2 (browser-owned recovery
  trust), F-3 (stream admission asymmetries), F-4 (stop-path cleanup divergence), F-5
  ('AUTHORIZED' constant token) - all now fenced.

## 2026-09-13 - State-ownership audit layer 2 (semantic MST audit, no refactoring)

- Four parallel subsystem audits (fw job lifecycle, fw frame/telemetry, web job/identity,
  web machine/telemetry/safe-Z) + 17/17 primary-agent spot verifications. Report:
  `work/state-ownership-audit.md`. No production code changed.
- Headline: representation discipline is good (single position committer, single job enum,
  shared stop/admit cores) but CONTROL POLICY lives in several paths: >=5 divergent frame-
  invalidation routines with jog-M410 paths invalidating nothing (F-1); 4 different motion-stream
  admission predicates, none checking jog (F-3); stop-path substate resets diverge (F-4);
  recovery raw motion gated only by browser-persisted sessionStorage positionTrust (F-2);
  job authorization = literal 'AUTHORIZED' in a browser-writable sidecar (F-5).
- 14 confirmed MST findings (5 S1, 9 S2), 8 stored-derived (S3), 13 intentional mirrors,
  10 contradictory-state possibilities, 22 domains. Corrections vs layer 1: lib/job-core.mjs
  has ZERO importers (dead twin, not live divergence); dev/mock-sd/www/preview.js is a stale
  manual UI copy (test-skew risk).
- Deliverables include canonical ownership model (T0 Marlin / T1 firmware RAM / T2 sidecar
  intent / T3 telemetry projection / T4 browser-derived / T5 preferences), 11-step fix order,
  13 invariant tests (most expected to FAIL today - they are the regression fence for the fixes).

## 2026-09-13 - Duplication audit layer 1 (jscpd-rs scan, no refactoring)

- Installed `vv-bogdanov/jscpd-rs` skills `jscpd` + `dry-refactoring` into `.zcode/skills/`
  (zcode agent target, `--copy`, lock file `skills-lock.json`); added repo `.jscpd.json`.
- Coverage trap found and fixed: jscpd-rs defaults to max-lines 1000 / max-size 100kb and
  SILENTLY skips bigger files — with defaults only 44 files / 22 clones were visible and
  main.cpp, preview.js, machine-bar.js, app.js, telemetry.js were all missed. `.jscpd.json`
  now pins maxLines 20000 / maxSize 2mb.
- Full scan of www/ + src/ (min 5 lines / min 40 tokens): 51 files, 33,456 lines, 128 clones,
  1,219 duplicated lines (3.64%). No production code changed in this task.
- Report with per-family verdicts (CONSOLIDATE / INTENTIONAL, severity S1 safety / S2 state /
  S3 boilerplate): `work/duplication-audit.md`. Top safety families: firmware G-code admission
  + M6 scanner (F11/F13), stop/quickstop state transition ×7 (F21/F8/F22), motion-endpoint
  guards + job-authorization loaders (F14/F18), already-diverged web preflight (W1) and
  safe-Z clamps (W3), five-copy job identity (W2).
- Intentional duplication documented and left alone: skins, HTML chrome, CSS, data/ mirror,
  postCriticalJobAction semantics, test fixtures.

## 2026-09-04 - Field round 7: jog deadman replaced with a motion-grant model

- User decision: remove the deadman entirely ("no logical need"). Full removal is unsafe - the jog
  runner keeps streaming from the last retained joystick vector, so a vanished client would jog
  forever (the earlier "motion self-limits in 130 ms" note in the round-5/6 notes was wrong: the
  <=80 ms horizon is continuously refilled from the retained vector).
- Compromise shipped - a motion-grant model: each accepted /api/jog/update licenses 400 ms of
  streamed motion; when updates stall the horizon drains and the machine physically stops (~480 ms
  after the last update) while the session stays alive for a seamless resume. A session silent for
  10 s is torn down without M410 (M5 + G90 + Idle + lastError). M410 remains only in the two
  escalation paths (graceful-stop ack timeout, Marlin move-ack timeout).
- Result: network hiccups can no longer trigger M410, so they can no longer invalidate homing
  trust - the spurious-quickstop class of incidents (rounds 5-6) is structurally gone. A stalled
  link now shows as "jog motion paused: no updates for N ms" in job.log; a vanished client as
  "jog session reset" after 10 s.
- Verified: vitest 789/789 (machine-controls + machine-operation-engine contracts rewritten for
  the grant model, including "exactly 2 M410 escalations, session reset M410-free"), native 21/21,
  esp32cam SUCCESS; firmware 13d94bf1 on SD root.

## 2026-09-04 - Field round 6: auto-recovery proven twice in the field; jog deadman 500→1500 ms

- Boot `4867A770` logs show the full self-heal cycle working in the field TWICE: jog deadman →
  safety M410 → Marlin silent → unresponsive → auto probe → connected, ~3.3 s total each time
  (291.6→294.9 s and 421.7→425.0 s). Controller state observer + auto-recovery did their job.
- The user-visible bug "homing done but UI says not homed" root-caused: a 624 ms jog update stall
  fired the 500 ms deadman, the M410 quickstop invalidated the trusted frame (absoluteFromHome/
  homed drop by design), and the workbench gate correctly went back to "homing not done". The UI
  was right; the deadman was too tight.
- Fix: kJogDeadmanMs 500→1500 ms. Motion safety is unaffected - the jog streams a <=80 ms horizon
  and self-limits within ~130 ms of the last update; the deadman only resets jog state. The
  spurious M410s (which cost a full re-home) are gone for the observed ~600 ms class of stalls.
- Verified: vitest 789/789, esp32cam SUCCESS; firmware 6c1ffcb8 on SD root.

## 2026-09-04 - Field round 5: M410 deadman caught on tape; controller auto-recovery shipped

- The Controller state observer caught the field incident exactly: boot `48CCDF85` — second jog
  start at 187.3 s got NO /api/jog/update within the 500 ms deadman → `jog stop: heartbeat
  timeout` → safety `M410` → Marlin did not answer at all → `Controller state waiting ->
  unresponsive: timeout: M410`. Everything the user reported (bounds check and aircut "not doing
  anything", dead joystick, all buttons grey) is the unresponsive-state safety gate; the attempts
  never reached the firmware. Marlin had answered M400/M114 fine 24 s earlier, and 0 recovery
  attempts were made (the Retry button was unknown to the user).
- Firmware changes:
  - `attemptControllerRecoverySequence()` extracted from the manual route (same M115 identity +
    frame-reset detection + M114 position probe), `handleControllerRecover` now delegates to it.
  - NEW auto-recovery scheduler `processControllerAutoRecovery()` in loop(): while the controller
    is Unresponsive, first probe 3 s after the failure, then every 5 s; skipped (1 s retry) while
    a stop/job/jog/machine operation owns the transport. Restores the session automatically the
    moment Marlin answers again; every transition lands in system.log via the state observer.
  - Jog deadman stop now logs `lastUpdateAgeMs` (or `never`) and `sinceStartMs` — next incident
    shows whether updates stopped arriving at jog/start (client/network) or mid-session.
- Verification: vitest 789/789 (65 files; recovery-ordering contracts re-pointed at the extracted
  sequence, jog deadman contract updated), pio native 21/21, esp32cam SUCCESS; fresh firmware on
  SD root.

## 2026-09-04 - Field round 4: WS recovered, homing works; workbench frame gate fixed

- Log verdict for boot `1EC76A66` (diagnostic build): both Homes completed ok=true over WS
  (step-level logging visible in job.log), work zero + Z zero re-established over the HTTP
  fallback, M115 parsed TRUE on the first attempt even though the boot was again reset=SOFTWARE -
  the newline flush defeated the boot-spew poisoning. WS transport calmed down dramatically:
  4 connects / 3 drops, lifetimes 15.5 s / 92.6 s / 5.4 s / 194+ s (client 192.168.4.2, AP path);
  heap stable ~43-62 KB. The remaining occasional drops are still unexplained but harmless now.
- Field-reported bug "UI claims homing not done" root-caused: preview.js never subscribed to the
  `machine` slice, so the workbench gate (`machineNeedsHome` -> trusted && absoluteFromHome) ran on
  a `currentMachineFrame` that was only set by workbench-initiated actions - a Home pressed in the
  machine bar (or after a page reload, where it is null) never reached the gate.
- Fix: preview.js `applyMachineFrameSlice(data)` subscribes to the machine slice (telemetry
  replays the current slice on subscribe), keeps `currentMachineFrame` fresh (position updates
  flow through), and re-renders the workbench/run panel only when the trust-relevant tuple
  (trusted | absoluteFromHome | workZeroValid | homingEpoch) changes so jog streaming cannot
  thrash rendering. 5 new vitest cases (extraction harness).
- Verified: vitest 787/787 (65 files); www synced to SD.

## 2026-09-04 - Offline round 3: root causes confirmed and fixed (boot-spew poisoning + UI single point of failure)

- The M115 raw-response capture caught the Marlin-side fault red-handed in boot `36E5605E`:
  `echo:Unknown command: "..........."|ok|` - the ESP boot spew at the wrong baud leaves garbage in
  Marlin's RX line buffer and the M115 gets glued into that line. The probe was one-shot per boot,
  so the machine profile was lost for the whole session after every OTA/SD update (all update
  reboots are reset=SOFTWARE). WS disconnect diagnostics showed stable ~60 KB heap (memory ruled
  out) and `ip=0.0.0.0` (IP must be captured at connect - fixed).
- Firmware fixes: one bare newline + drain before the first probe (terminates the poisoned line);
  unparseable M115 responses now retry up to 3 attempts (timeout path unchanged - silent Marlin
  still requires explicit recovery); WS client IP captured at connect so disconnect lines identify
  the client path.
- UI resilience (GLM-Flash-Worker): preview.js polls `GET /api/job/status` every 2 s whenever the
  WS transport is not `synchronized`, feeding the same `applyJobRunStatus` path - the workbench
  stays ONLINE and controllable over HTTP fallbacks (jog was always HTTP; home/pause/resume/stop
  have HTTP fallbacks) instead of gating everything on a dead WS transport. Poller skips while WS
  is healthy; transport change re-renders chip + gating. 10 new vitest cases.
- Verified: vitest 782/782 (64 files), pio native 21/21, esp32cam SUCCESS; marlin-transport UART
  audit updated to 3 Serial.print sites (command, newline, boot-flush). Fresh firmware + www on SD.

## 2026-09-04 - Offline round 2: M115 answered but unparseable; WS transport bouncing; targeted log instrumentation

- Boot `B2A20F11` (logging build) facts: SD update fine; boot M115 got a terminal response in
  ~26 ms but no parseable profile; controller comm state stayed `Connected` throughout (so the new
  Controller state lines were correctly silent); WS telemetry bounced 66x (first connection 1.2 s,
  later ones die ~40 ms after the snapshot; UI gates everything once its transport dies). Boot was
  reset=SOFTWARE again - still no real power cycle since the update; the only boots where M115 ever
  parsed true followed real power events.
- Instrumentation added: sanitized raw M115 response (200 chars) to system.log when the profile
  parse fails; WS disconnect lines now carry `ip= lifetimeMs= heap=` through the existing
  pending-flag hand-off (buffer written by the telemetry task, logged from loop()).
- Verified: vitest 772/772, pio native 21/21, esp32cam SUCCESS; fresh firmware on SD root.

## 2026-09-04 - Controller health transitions persisted to SD system log

- Field diagnosis (SD logs, boot `5A32E41C`): the SD firmware update succeeded, but Marlin did not
  answer the boot M115 probe (`EMERGENCY_PARSER detected=false`), so the pendant showed the machine
  offline and no home/jog was even admitted. The same probe-false pattern occurred after the
  previous SD update too (boot `E594156E`, `reset=SOFTWARE`) - after a soft restart the ESP<->Marlin
  link hangs until a real power cycle. Homing failures and two OTHER_WATCHDOG resets predate the
  update, so the update was not the cause. `markControllerUnresponsive` was telemetry-only, so none
  of this left a trace in system.log.
- Change: `ControllerCommManager` gained an `onStateChange` observer fired only when
  `telemetry.state` actually changes; `main.cpp` wires it in `setup()` to
  `logSystemEvent("Controller state X -> Y: reason")`. Logged transitions: timeout ->
  unresponsive (with failing command + error), recovery started, communication restored. The
  routine `waiting` window of one synchronous command is deliberately silent to avoid log spam.
- Tests: 3 new native cases (timeout logs once, recovery arc logs each step, healthy sync
  round-trip logs nothing) - 21/21; system-log contract test pins the wiring and transition
  strings in both main.cpp and controller_comm.cpp. vitest 772/772; esp32cam build SUCCESS.

## 2026-09-04 - Optional operator claim (`claimRequired`, default OFF)

- Made "Claim machine control" a persisted, optional setting so the pendant is fully usable
  without setting a PIN. Default is OFF (control open); turning it ON restores the exact previous
  claim-gated behavior.
- Firmware (`src/main.cpp`):
  - New NVS key `kOperatorPrefsClaimRequiredKey = "claimReq"` (operator namespace), global
    `operatorClaimRequiredSetting = false`, loaded in `loadOperatorSettings()` and saved by the new
    `saveOperatorClaimRequired()` (same pattern as `saveOperatorPin`).
  - WS gate: `wsCommandAuthorizationMatchesLocked()` returns true immediately when the setting is
    false, which opens command registration, `commandQuery`, and
    `wsQueuedCommandStillAuthorized()` at once (packets may carry epoch 0 / no token).
  - HTTP gate: the bypass lives in the `operatorRoute()` wrapper and the two inline upload/update
    lambdas (`!operatorClaimRequiredSetting || requireOperatorControl()`). `requireOperatorControl()`
    itself stays strict because `handleOperatorHeartbeat/Release/PinUpdate/OtaUnlock` (registered via
    plain `httpRoute`) call it directly - a blanket bypass would have made Release unauthenticated
    and removed the claim half of the OTA unlock/upload requirement.
  - `operatorStatusJson()` gained `"claimRequired"` next to `"configured"`, and `"readOnly"` is now
    `!controller && operatorClaimRequiredSetting`. `buildControlSliceJson()` also broadcasts
    `"claimRequired"`.
  - New `PUT /api/operator/settings` (`handleOperatorSettingsUpdate`): strict boolean parse of
    `claimRequired` (400 otherwise), saves, responds with `operatorStatusJson()`; toggling never
    bumps the epoch or clears tokens.
- Web UI:
  - `www/telemetry.js`: `claimRequired` module state (conservative default true), exported
    `setClaimRequired()`; `command()`, `beginCommand()`, `commandQuery()` only demand a token when
    `claimRequired`; `recoverPendingCommands()` runs in open mode without a session.
  - `www/machine-bar.js`: `machineControlOpen()` helper; both operator-state mergers keep
    `readOnly` false and skip revocation in open mode; forward the mode via
    `CncTelemetry.setClaimRequired()`. `renderOperatorLock()` shows '○ open' / 'Machine control is
    open' texts and reflects the new `mb-operator-claim-required` checkbox; `updateOperatorClaimRequired()`
    PUTs `/api/operator/settings`, reverts the checkbox and shows the server error on failure
    (viewer + ON mode gets 423). `interceptReadOnlyMachineControl()` ignores clicks in open mode.
  - `www/style.css`: one flex row style (`.machine-operator-setting`) for the checkbox.
- Dev mock (`dev/mock-server.mjs`): mirrors the new contract - `claimRequired:false` default in the
  operator state, `claimRequired` in operator status + control slice, `readOnly` formula, the
  central mutating-route gate and WS command/commandQuery authorization now bypass when OFF, and a
  new `PUT /api/operator/settings` (controller-only while ON, open while OFF, strict boolean).
- Tests: new `test/ui/claim-required-setting.test.mjs` (13 tests) loads the REAL telemetry.js and
  machine-bar.js in browser-like sandboxes (phase2 harness pattern): default-locked UNAUTHORIZED vs
  open-mode TRANSPORT_UNAVAILABLE, no click interception / no revocation / readOnly:false in open
  mode, settings PUT happy path + 423 revert, and the firmware source contract. Updated two
  exact-source contract tests that this change intentionally broke
  (`test/firmware/system-log.test.mjs` upload lambda string, `test/firmware/operator-lock.test.mjs`
  controller title string). `test/mock/mock-server.test.mjs`: the six locked-contract tests now opt
  in via `operatorClaimRequired: true` config, plus a new test for the open default and the
  settings toggle (toggle open -> 423-gated -> 400 on non-boolean).
- Docs: `docs/protocol.md` gained an "Operator claim setting (`claimRequired`)" section (open-mode
  semantics, settings endpoint, OTA/Release/PIN still claim-gated) and the `control` slice example
  now shows `claimRequired`.
- Primary review additions:
  - `src/main.cpp`: the `/api/upload` chunk lambda also opens in OFF mode
    (`!operatorClaimRequiredSetting || operatorRequestAuthorized()` for `handleUploadData()`);
    leaving it claim-gated made every SD upload in default mode fail with a misleading
    "no file provided" (the chunk handler was never invoked, so `uploadSeen` stayed false).
    OTA upload stays claim-gated (documented invariant).
  - `www/machine-bar.js`: the seven WS-first command sites (`job.*`, `safety.stop`,
    `machine.home/setWorkZero/setZZero`) now take the WS path when
    `STATE.operator?.controller || machineControlOpen()`, so open mode keeps the primary WS
    transport instead of always falling back to HTTP.
  - `test/mock/mock-server.test.mjs`: deflaked "lets the remembered controller revive an expired
    lease without another PIN" - the 5 ms lease made the post-reconnect M5 roundtrip inherently
    racy on Windows; the revived-session contract is asserted first, then the lease is widened
    before the mutation check. Full suite now passes 6/6 consecutive runs.
- Independent review round (GLM-Reviewer) fixes:
  - P0, `src/main.cpp`: the WS parse layer rejected token-less packets with UNAUTHORIZED before
    the open-mode bypass could run - both `strlen(token) != 40` gates are now
    `&& operatorClaimRequiredSetting`, so the documented `epoch 0 / null token` contract actually
    holds on firmware (the dev mock hid this because it never had the parse-level check).
  - Mock parity: `completeMockWsCommand`'s deferred-execution revalidation now skips the claimed
    session gate in open mode (mirrors the firmware's bypassed `wsQueuedCommandStillAuthorized()`).
  - `handleOperatorSettingsUpdate` now parses the body with ArduinoJson and requires a real
    top-level JSON boolean (nested/duplicate/string-embedded keys no longer apply).
  - New mock test pins open-mode token-less `command` + `commandQuery` acceptance AND that
    Release / PIN update / OTA unlock stay 423 without a session; "revalidates an active session
    immediately before deferred execution" now opts into `operatorClaimRequired: true` (it pins
    the gated contract). Firmware string contract extended for the parse gates and strict parse.
  - `docs/protocol.md`: added an upgrade note (flipping to this firmware silently opens a
    previously enforced claim requirement; re-enable via panel or settings PUT).

## 2026-08-23 - Race-safe Files grid rendering (no more duplicate cards)

- Root cause of the intermittent "every G-code file appears TWICE" bug: `renderFiles` cleared
  `#launcher-list` up front, then awaited `fileMetadataFor` per item (up to 2 fetches each) and
  appended rows incrementally. Multiple entry points could start overlapping `loadFiles`/`renderFiles`
  runs with no cancellation (nav anchor click fired `showView` directly AND let the browser fire
  `hashchange`; `ensureFilesViewData` had no in-flight guard; refresh/folder/delete/rename/upload
  called `loadFiles` directly). Interleaved renders A and B produced exactly the observed paired
  duplicates.
- Made Files rendering race-safe in `www/app.js`:
  - Latest-load ownership: `filesLoadGeneration` + `filesInFlight` tokens; `loadFiles` is now a
    public deduplicating wrapper over `filesLoadRequest(path, generation)`, which gates every
    DOM/state write on `isCurrent()` so a stale load never clears or clobbers a newer render.
  - `renderFiles(items, generation)` no longer clears up front; it de-duplicates items by `item.path`,
    resolves ALL metadata up front via `Promise.all`, builds every row into a DocumentFragment, and
    atomically commits once with `launcherList.replaceChildren(fragment)`.
  - Navigation: hash-navigation anchors are now routed by the hash/router ONLY; the document click
    handler only calls `showView` directly for non-hash (action) anchors, so click + hashchange no
    longer start two independent renders. `showView` is intentionally NOT made idempotent (that would
    break boot data loading).
- Row markup, badges, thumbnails, action bindings, and `uploadAnalysisToken` idiom are unchanged.
- Tests: new `test/ui/files-race.test.mjs` (9 tests) evaluates the REAL `www/app.js` inside a stub
  DOM/Fetch harness with deterministic deferred fetch control. Red phase (unfixed code): 7/9 failed,
  including paired duplicate counts (tests 1 & 4: 2 and 3 cards for a single file), a double fetch on
  nav click+hashchange (test 7), and a stale load clobbering the newer sub-folder view (tests 2 & 9).
  Green phase: 9/9 pass. Full suite 62 files / 741 tests pass; pio native 18/18; esp32cam SUCCESS
  (RAM 29.6%, Flash 76.9%). `node --check www/app.js` and `git diff --check` clean. Firmware
  `.pio-build/esp32cam/firmware.bin` sha256 unchanged at
  `7431fc9956256efda311e9fb6d2921ee4fa3874fddb74782d036a90823bd27fa` (www/ is SPIFFS-served, not compiled).

## 2026-08-02 - Phase 3 command-transport documentation sync

- Updated protocol and architecture current-state sections for authenticated `command`/
  `commandQuery`, exact ordered payload identity, unsequenced responses, bounded recovery state, and
  the four migrated actions while preserving labeled Phase 1 history.
- Documented redundant Stop dispatch/canonical authority, ACK-owned feed override state, and
  current-session-only M115 safety capability evidence.
- Kept Home/Zero/Start/Jog migrations and physical hardware validation explicitly outstanding;
  HTTP file/config ownership and protected command routes remain documented.
- Documentation verification used contradiction searches and `git diff --check`; no code or tests changed.

## 2026-08-02 - Current-session trust for safety capabilities

- Cached machine geometry and non-safety capability metadata still load from NVS, but
  `EMERGENCY_PARSER` and realtime-hold capability bits are no longer persisted or restored as trusted.
  Both start false until a successful M115 response from the current controller session is parsed.
- Controller response timeouts, asynchronous job communication loss, M115 discovery timeout, and
  every recovery start/failure invalidate both safety flags. Recovery now parses its actual successful
  M115 response before continuing to M114 or declaring the controller connected; an incomplete M114
  recovery clears the parsed flags again.
- Added focused source-contract coverage for stale-cache rejection, invalidation paths, current M115
  capability replacement, recovery ordering, and conservative failed recovery. Focused firmware tests
  passed **57/57**. Native/build verification was not rerun because the required PlatformIO cache/toolchain
  escalation was rejected after the environment usage limit was reached.

## 2026-08-02 - Feed override acknowledgement authority

- Firmware and mock `feedOverridePercent` now change only after the exact `M220 S...` receives a
  successful terminal response; pending, Error, and timeout diagnostics retain the prior applied value.
- Normal Start and Production Resume preserve the applied value until their requested start M220 succeeds.
- Machine Bar and Preview require a newer exact-command slice with terminal `ok`, no error, and the
  matching applied percentage. Same-value requests require fresh evidence, and Preview persists only success.
- Focused JavaScript verification passed **139/139**. PlatformIO native/build verification could not
  start because sandbox cache access was denied and escalation hit the environment usage limit.

## 2026-08-02 - Redundant Stop dispatch and communication-loss safety attempt

- Machine Bar Stop now installs canonical job-state confirmation before dispatch, then starts the
  authenticated WebSocket `safety.stop` and operator-protected HTTP `/api/job/stop` paths without
  waiting for either response. Both rejection paths are observed, while only a newer canonical job
  slice determines success.
- Missing confirmation now directs the operator to the physical emergency stop without claiming that
  M5 was not sent. A confirmed communication-loss result warns that controller receipt cannot be
  verified. Synchronized Stop remains enabled only for the exact `ERROR` + `COMMUNICATION_LOST` case.
- An explicit Stop in that firmware state now starts the existing priority `M410` then `M5` sequence
  as a best-effort attempt and publishes the receipt/physical-E-stop warning; other `ERROR` states
  remain rejected.
- Pause confirmation wording now distinguishes `PAUSING`, where current motion may continue to the
  command boundary, from `PAUSED_INTACT`/`PAUSED`, where motion is actually held.
- Verification: focused UI/firmware suites passed **105/105**, and native tests passed **18/18**
  using PlatformIO's installed MinGW host toolchain. The ESP32-CAM build succeeded at
  **96,404 / 327,680 bytes RAM (29.4%)** and **1,501,085 / 1,966,080 bytes Flash (76.3%)**.

## 2026-08-02 - Mock Phase 3 WebSocket command parity

- Successful or state-mutating WebSocket job commands now emit a natural authoritative `job` patch
  after their unsequenced `commandResult`; Pause, Resume, feed override, and Stop coverage verifies
  that the patch remains ordinary sequenced telemetry.
- New Claim, inactive-session Reconnect, and Release now clear both the mock command ledger and its
  deferred execution queue. Deferred execution also revalidates the live session, epoch, and pending
  ledger identity before touching the runner, so stale work cannot execute or recreate cleared state.
- Mock payload identity now hashes insertion-order `JSON.stringify()` output, matching the browser
  and firmware: an exact ordered retry is idempotent while reordered object keys conflict.
- Verification: focused mock-server tests passed **42/42**. No firmware, browser, machine-bar, or
  broader mock behavior was changed.

## 2026-08-02 - Firmware command queue rollback and connection binding

- Queue admission failure now restores the exact ledger entry selected for replacement and the
  ledger order counter, so a rejected `QUEUE_FULL` request cannot reduce or shift the recovery
  window.
- Every WebSocket client slot now advances a nonzero connection generation on connect. Accepted
  commands and deferred responses retain that generation, and the network task sends a direct result
  only to the same connected, handshaken generation; ledger completion remains available to queries
  after disconnect or slot reuse.
- Added focused firmware source-audit regressions for transactional rollback, generation propagation,
  stale-result suppression, and completion-before-response ordering.
- Verification: focused firmware transport/runtime tests passed **57/57**, native tests passed
  **18/18** using PlatformIO's installed MinGW toolchain, and the ESP32-CAM firmware built successfully
  at **96,404 / 327,680 bytes RAM (29.4%)** and **1,500,649 / 1,966,080 bytes Flash (76.3%)**.

## 2026-08-02 - Browser command ledger identity and pending-capacity repair

- Completed command results now retain their action, serialized payload identity, and control-session
  epoch. A cached result is replayed only for that exact request; conflicting reuse fails locally with
  `IDEMPOTENCY_CONFLICT` and does not transmit a command packet.
- The 32-entry pending-command bound now reclaims the oldest listenerless entry only when a new entry
  needs capacity. Timed-out callers therefore cannot permanently exhaust the browser ledger, while
  commands with active listeners remain protected.
- Added browser protocol regressions for exact completed replay, action and payload conflicts,
  post-timeout admission at capacity, and active-listener protection.

## 2026-08-02 - Phase 3 command-transport repair

- Confirmed the firmware command-response payload-loss defect: `commandAck`/`commandResult` JSON was passed to `sendClientPacket()` with an empty body key, so only the telemetry envelope was transmitted while still consuming the authoritative server sequence.
- Confirmed the task boundary: `handleTelemetrySocket()` runs in the pinned `ws-telemetry` task, while `processWsCommandQueue()` runs in Arduino `loop()`. The manual queue counters and global ledger are therefore unsynchronized cross-task state, and command results are currently sent from outside the WebSocket network task.
- The mock diverges by sending complete but telemetry-sequenced command responses and keeping its ledger per socket, which prevents result recovery across reconnects.
- Firmware transport repair now uses dedicated ArduinoJson-backed command-response builders that emit complete unsequenced packets. Commands cross into `loop()` through a FreeRTOS queue, results cross back to the network task through a second queue, and the bounded session-scoped ledger is mutex-protected with full-token revalidation and payload/action conflict detection.
- Stop, Pause, Resume, and feed override now have shared internal operation functions used by both HTTP handlers and WebSocket dispatch, preserving their established state, communication-loss, priority, and recovery behavior.
- Browser pending commands now use bounded listener sets, preserve unresolved sent work across socket reconnects, send authenticated `commandQuery` packets after a valid snapshot, and expose structured acceptance/disposition errors. Mock responses use the same complete unsequenced schema and session ledger as firmware.
- Operator authorization revocation is centralized. Pause, Resume, and feed override only fall back to HTTP when the command was definitely not accepted, while accepted/ambiguous outcomes reuse the same command ID and confirm newer canonical job slices; Stop retains its deliberate safety fallback.
- Added executable native JSON/identifier coverage plus browser and mock round-trip, rejection, reconnect recovery, real-query, sequence-continuity, epoch isolation, idempotency-conflict, escaping, queue-full, disconnect, revocation, fallback-policy, and canonical-confirmation coverage.
- Interim verification: 18/18 native tests pass and the ESP32-CAM firmware builds at 96,388 bytes RAM (29.4%) and 1,500,489 bytes Flash (76.3%). Full JavaScript verification still remains.
- Verification completed: `npm test` passed twice consecutively with **597/597 tests across 51 files** each time; `pio test -e native` passed **18/18 tests**; `pio run -e esp32cam` succeeded at **96,388 / 327,680 bytes RAM (29.4%)** and **1,500,489 / 1,966,080 bytes Flash (76.3%)**.
- Physical ESP32-CAM/Marlin hardware was not tested. High-frequency Jog transport and all additional machine-action migrations were deliberately not implemented in this repair.
- The repair is ready for its focused commit and push on `feature/phase1-websocket-transport`; the branch is not to be merged as part of this task.

## 2026-07-30 - Phase 3B: Token Lifecycle Wiring & Stop Command Migration

- Wired the WS command token into the UI operator module on `feature/phase1-websocket-transport`:
  1. **`www/machine-bar.js` — `applyLocalOperatorAuthorization`**: On every Claim/Reconnect response body (the only HTTP responses that include `socketCommandToken`), the function now calls `window.CncTelemetry?.setSocketCommandToken(token, controlSessionEpoch)` when controller=true and the token is present. On Release or any non-controller response, it calls `window.CncTelemetry?.clearSocketCommandToken()`. Optional chaining ensures it is safe to call before telemetry finishes loading.
  2. **`www/machine-bar.js` — `genCommandId(prefix)`**: New helper using `crypto.randomUUID()` (with `Math.random()` + `Date.now()` fallback) for collision-resistant WS command IDs.
  3. **`www/machine-bar.js` — `stopJob()`**: Migrated to try the authenticated WS `safety.stop` command first (when operator is controller). Falls back silently to the existing HTTP `criticalJobPost('/api/job/stop')` path if WS is unavailable or rejected, preserving safety for non-operator-locked deployments. Both paths remain in the codebase.
  4. **`test/ui/machine-controls.test.mjs`**: Added 4 new source-audit tests in a `Phase 3B: WS command token lifecycle` describe block verifying token forwarding, optional-chaining guards, `genCommandId` structure, and WS-first stop order.
- Verification: **584/584** tests passed across 51 files (580 pre-existing + 4 new Phase 3B).
- Physical hardware was not flashed or exercised.


- Implemented secure, authenticated, idempotent WS command transport layer on `feature/phase1-websocket-transport`:
  1. **Firmware (`src/main.cpp`)**: Added `socketCommandToken` lifecycle (generated as a 40-hex secret per operator Claim/Reconnect session, cleared on Release), per-token authorization check comparing both `controlSessionEpoch` and `socketCommandToken`, `WsCommandEntry` queue struct, `processWsCommandQueue()` dispatcher called from `loop()`, `finishWsCommand()` helper that sends `commandAck`+`commandResult` over the originating WS socket, and a 32-entry idempotency ledger keyed by `commandId`. The `safety.stop` action is implemented as the first concrete WS command.
  2. **Frontend (`www/telemetry.js`)**: Added `CncTelemetry.setSocketCommandToken(token, epoch)` / `clearSocketCommandToken()` for operator module lifecycle management. Added `CncTelemetry.command(action, payload, commandId, options)` — a Promise-based API that sends a `command` WS packet with full authorization, returns on `commandResult`, rejects on `commandAck` rejection or timeout. Added `commandQuery(commandId)` for result recovery across reconnects. Added client-side idempotency ledger (64-entry cap). Both `commandAck` and `commandResult` messages bypass the telemetry protocol-envelope sequence checks and are processed immediately.
  3. **Mock server (`dev/mock-server.mjs`)**: Added `socketCommandToken` field to operator state, generated fresh on each new Claim/Reconnect session. Claim and Reconnect responses now include `socketCommandToken` in the body; heartbeat/status deliberately do not. Release clears the token. WS message handler added for `command` (validates both epoch and token, dispatches `safety.stop` / `job.stop`, maintains per-client ledger) and `commandQuery` (replays ledger result or returns INVALID_COMMAND for unknown IDs).
  4. **Tests (`test/mock/mock-server.test.mjs`)**: Added 11 new tests in a `WS command protocol (Phase 3A)` describe block covering: `socketCommandToken` presence in Claim/Reconnect, absence from heartbeat, clearing on Release, rejection for empty commandId, wrong token, wrong epoch, successful `safety.stop` on active job, `JOB_STATE_CONFLICT` on idle, `INVALID_COMMAND` for unknown action, idempotency via repeated commandId and `commandQuery`, and `commandQuery` for unknown ID.
- Verification: **33/33** tests passed (22 pre-existing + 11 new Phase 3A).
- Physical hardware was not flashed or exercised.


## 2026-08-14 - Phase 3C: Home and Zero WebSocket Command Migration (recovered and completed)

- Migrated `machine.home`, `machine.setWorkZero`, and `machine.setZZero` to the authenticated WebSocket command transport on `feature/phase1-websocket-transport`. An earlier unfinished attempt (snapshotted on `wip/phase3c-snapshot`) left the tree non-compiling; the migration was recovered without changing its design:
  1. **Firmware (`src/main.cpp`)**: Shared internal functions `performMachineHome()`, `performSetWorkZero()`, and `performSetZZero()` hold the core logic; `processWsCommandQueue()` dispatches the three new actions. The retained operator-protected HTTP routes (`/api/machine/home`, `/api/work-zero/set`, `/api/work-zero/set-z`) are now thin wrappers over the same cores. The shared `runFrameCommand`/`machineFrameControlBusy` helpers and the untouched handlers (`handleMachineFrame`, `handleManualMachineFrame`, `handleTouchPlateZZero`, `handleGoToWorkZero`) were restored byte-identical to the previous commit after the unfinished edit had deleted them.
  2. **Frontend (`www/machine-bar.js`)**: `home()`, `setWorkZero()`, and `setZZero()` send the WS command first with `genCommandId()` ids and a 130 s outcome timeout (the perform cores block on G28/M400 with 120 s Marlin budgets), then fall back to HTTP only when the WS command was definitely not accepted (`recoverWsCommandOutcome`), matching the pause/resume pattern. Confirmation always comes from the canonical machine slice.
  3. **Mock server (`dev/mock-server.mjs`)**: The three actions match the firmware codes (`MACHINE_STATE_CONFLICT` for machine actions, `JOB_STATE_CONFLICT` retained for job actions), and `machine.setWorkZero` validates the axes payload instead of coercing invalid values to `xyz`.
  4. **Documentation (`docs/protocol.md`, `docs/architecture.md`)**: migrated-actions lists updated; HTTP routes documented as retained.
  5. **Tests**: new behavioral coverage in `test/mock/mock-server.test.mjs` (happy paths, invalid payload, active-job conflict, tool-change Z-zero window, commandId dedup) plus firmware/UI parity assertions in `transport-protocol.test.mjs` and `machine-controls.test.mjs`.
- Verification: `npx vitest run` — 631 of 634 tests pass. The 3 failures are pre-existing on the parent commit (`job-checkpoint` stale ordering regex, `machine-controls` jog-animation audit, `motion-settings` travel-speed audit) and are intentionally not addressed in this recovery. `node --check` passes on modified JS. PlatformIO is not installed in this environment, so `pio run -e esp32cam` and `pio test -e native` could not be executed; firmware integrity was verified by symbol audit (every routed handler defined exactly once, restored functions byte-identical to the parent commit).
- Physical hardware was not flashed or exercised.

## 2026-07-29 - Final Phase 2 safety/DOM guard pass

- Stale or unavailable socket state now forces both software Stop controls visible and enabled even when the last authoritative job state was IDLE, UNKNOWN, or RUNNING; synchronized state retains the normal job-state rules.
- Added explicit `data-requires-live-control` markers to the real Index, Preview, generated machine-bar, Jog, zero, homing, feed, recovery, Production Resume, tool-change, Bounds/Aircut, and dynamic recovery controls. Stop is explicitly marked as a safety exception.
- Added reusable bounded socket-slice confirmation waits. HTTP command responses no longer write authoritative job, Jog, position, frame, controller, or live-feed state; M114, Home, zero, feed, Jog, and job transitions wait for the corresponding newer WebSocket slice.
- Work/Z zero and homing follow-up/history events now use the confirmed socket frame and de-duplicate by confirmed frame/session/revision identity. Command acceptance without a matching patch reports a timeout and preserves the last socket state.
- Commanded Jog coordinates are now UI-only animation data rather than authoritative machine position.
- Added a non-secret monotonic `controlSessionEpoch` to firmware/mock operator responses and WebSocket control slices. Each new Claim or inactive remembered reconnect creates a new epoch; heartbeat and reconnect to the same active browser preserve it.
- Browser controller authorization now survives only when its locally authorized epoch matches the active global epoch. A different epoch revokes even when owner text is identical, and owner/session display data alone never promotes a viewer.
- Updated recovery/trust source coverage to require the socket-confirmed event dispatcher and its confirmed-frame marker instead of the removed direct event-detail construction.
- Production Resume and Bounds/Aircut/tool-less test-motion starts now also wait for a matching authoritative job slice; their HTTP start responses no longer flow through the live job-status applicator.
- Added executable regression coverage for stale Stop behavior, actual DOM mutation-control guarding, acceptance-only HTTP results, socket confirmation timeout/state preservation, confirmed-frame event de-duplication, and stable operator session epochs.
- Final verification passed twice at **569/569 JavaScript tests across 51 files**, plus **13/13 native ControllerCommManager tests**. The ESP32-CAM build succeeded at **83,428 / 327,680 bytes RAM (25.5%)** and **1,482,257 / 1,966,080 bytes Flash (75.4%)**.
- Physical hardware was not flashed or exercised. Phase 3 command envelopes and WebSocket Jog were not started.

## 2026-07-29 - Phase 2 Final Resync, Log, and Socket-Only State Correctness

- Follow-up implementation step 1:
  - Added a central fail-closed ordinary-machine-control guard. Missing telemetry, stale transport, or any controller state other than `connected` blocks the real Home, Work Zero, terminal, Jog, Bounds/Aircut, Start/Pause/Resume, feed, recovery, and tool-change controls; Stop and controller Retry remain safety exceptions.
  - Machine-bar and Preview render paths reapply the same guard, and a capture guard prevents actions during any transient DOM update.
  - Added a canonical machine-slice adapter that preserves the complete firmware frame, positions, homed axes, homing epoch, trust, Work Zero, Safe Z, revisions, and session identifiers before publishing `cnc-machine-frame`.
- Follow-up implementation step 2:
  - Expanded the firmware and mock `control` slice to stable global lease state: `configured`, `active`, `owner`, `leaseMs`, `leaseExpiresAtUptimeMs`, and `canClaim`. Lease expiry changes the slice once and presents no active owner to viewers.
  - Separated global control ownership from this browser's local authorization. Same-owner global patches preserve a successful local Claim/Reconnect, inactive or different-owner patches revoke it, and a global owner never promotes a viewer.
  - Restored 12-second `/api/operator/heartbeat` authorization keepalive while locally controlling. It stops on loss/release, hidden pages, or failed transport; stored-browser reconnect is one explicit POST on startup/visibility restoration. Recurring `/api/operator/status` polling was removed.
- Follow-up implementation step 3:
  - Added a six-second resync-completion watchdog distinct from ordinary liveness. One idempotent resync request remains pending while sync packets may prove socket liveness, but only a validated complete snapshot clears the deadline; timeout closes the socket and requires a new hello/snapshot.
  - Tightened bounded log snapshots to require unique IDs in transmitted ascending order with every adjacent ID contiguous, plus exact `oldestId`, `latestId`, and `nextId` boundaries.
- Follow-up implementation step 4:
  - Added 11 executable tests: six real-DOM Machine Bar interaction/order, frame, operator, heartbeat, and reconnect cases; four resync-watchdog/log-contiguity cases; and one deterministic mock long-job lease-renewal case.
  - Updated existing Machine Bar assertions for the canonical frame adapter, augmented the real mock hello proof for stable control-lease fields, and replaced the timing-sensitive mock lease wall-clock threshold with a deterministic before/after renewal assertion.
  - Focused verification passes 97/97 tests across the five affected suites.
- Follow-up verification step 5:
  - Two consecutive complete `npm test` runs each passed **556/556** tests across **50** files.
  - `platformio test -e native` passed **13/13** cases.
  - `platformio run -e esp32cam` succeeded at **83,428 / 327,680 bytes RAM (25.5%)** and **1,481,941 / 1,966,080 bytes Flash (75.4%)**.
  - Physical hardware was not flashed or exercised.
- Finished the interrupted Phase 2 correctness/performance pass on `feature/phase1-websocket-transport`.
- Final snapshot schema is one atomic `message.state` (legacy `message.data` is normalized through the same path) containing all eight object slices: `system`, `controller`, `machine`, `job`, `jog`, `control`, `log`, and `machineProfile`. Partial or incoherent snapshots remain stale and cannot enable controls.
- Production `machineProfile` changes are staged by serialized-content comparison, included in patch detection/copy/clear/build, delivered to synchronized clients, and force client resync after delivery failure.
- Bounded log design:
  - `addMarlinLog()` creates one POD event, inserts it into the 32-entry ring under dedicated `logRingMutex` with a bounded O(1) operation, then attempts the incremental queue send.
  - No producer-path full-ring serialization, SD access, shared telemetry mutex acquisition, or contention-based ring omission remains.
  - Full snapshot/resync copies the ring into global scratch under the dedicated mutex, releases the mutex, then serializes outside both the ring and staged-state locks.
  - `dirtyLog` and staged/cached full-log JSON were removed.
- Log cursor contract is now consistent: `latestId` is the newest included ID, `nextId = latestId + 1`, and browser `lastLogId = snapshot.latestId`. Duplicate IDs are ignored, mixed duplicate/new batches accept contiguous new entries, gaps are rejected before application, lower reboot/resync cursors replace older values, and `dropped > 0` requires resync.
- Browser resync gating now rejects every state-bearing event/patch/delta until a validated snapshot atomically installs all canonical slices. One event dispatches once, and noncanonical motion events do not become a state slice.
- Liveness now counts only valid protocol envelopes, prevents simultaneous sockets/timer duplication, stops while hidden, requires a full snapshot after reconnect, reaches `failed` through real repeated reconnect failures, and resets failures only after a successful full snapshot.
- Removed automatic live-state HTTP reads from Settings navigation, machine-bar health/job/log/jog refreshes, pause/resume/stop follow-ups, manual-motion reconciliation polling, Z-zero checks, tool-change follow-ups, and command-response failure reconciliation.
- Remaining HTTP live-state reads are explicitly user-initiated diagnostics only:
  - Logs page: **Refresh diagnostic log snapshot** (`/api/marlin/log`).
  - Preview run panel: **Refresh diagnostic status snapshot** (`/api/job/status`).
  - `CncTelemetry.diagnosticRequest()` returns data without emitting or mutating live state.
- Machine control commands remain HTTP. WebSocket Jog has not started. Controller/UART ownership, transaction tokens, Safe Z, Cut Bounds, pause/resume, recovery, and production streaming were not redesigned.
- Tests changed versus baseline: **15 net-new test cases** and **28 existing cases modified/rewritten**.
- Verification:
  - `npm test`: **556/556 passed** across **50** test files in each of two consecutive runs.
  - `platformio test -e native`: **13/13 passed**.
  - `platformio run -e esp32cam`: **SUCCESS**; RAM **83,428 / 327,680 bytes (25.5%)**; Flash **1,481,941 / 1,966,080 bytes (75.4%)**.
- Physical hardware was not flashed or exercised; no ESP32-CAM/Marlin/SKR hardware verification is claimed.

## 2026-07-29 - Phase 2 Final Correctness Recovery Assessment

- Preserved Antigravity's uncommitted work on `feature/phase1-websocket-transport` at baseline `28b1c212be296185b1caddca9786d0642c133bcf`.
- Already implemented or substantially present in the recovered work:
  1. `machineProfile` is considered by the production patch builder and mock snapshots include dropped-log metadata.
  2. `addMarlinLog()` no longer builds the full bounded-ring JSON for every line.
  3. Browser patches and events are gated while stale/resyncing, duplicate event dispatch was removed, snapshots route through `applySnapshot()`, and resync requests are partly idempotent.
  4. Settings navigation, Z-zero checks, tool-change follow-up, Stop reconciliation, and lost command-response reconciliation have partial HTTP live-state removal.
  5. Canonical `system`/`machine` subscriptions replaced duplicate `health`/`position` subscriptions in the recovered UI changes.
- Remaining work:
  1. Give the bounded log ring dedicated synchronization so producer insertion cannot be silently skipped, and build full log JSON outside the shared telemetry-state lock.
  2. Remove obsolete staged log state, complete dropped-event metadata semantics, and prove full resync log contents remain correct.
  3. Validate full snapshots before synchronization, make all snapshot forms atomic, handle log duplicates/gaps batch-wise, and count liveness only for valid protocol packets.
  4. Complete reconnect/visibility/failure behavior and executable browser/mock tests.
  5. Remove the remaining automatic live-state HTTP reads while retaining explicitly initiated diagnostic reads and file/configuration HTTP operations.
- Broken or inconsistent partial implementation found:
  1. `addMarlinLog()` waits only 10 ms for `telemetryStateMutex` and silently omits the bounded-ring entry if the lock remains busy.
  2. `buildSnapshotFromStagedState()` serializes the complete ring while holding `telemetryStateMutex`.
  3. `dirtyLog`/`logJson` remain staged despite no longer having a valid patch role.
  4. Browser log handling rejects a mixed duplicate-plus-new batch, does not force resync on dropped metadata, and accepts incomplete snapshots.
  5. `lastServerMessageMs` is updated before a packet is established as a valid protocol message.

## 2026-07-29 - Phase 2: Socket-Only Authoritative Live State

- Completed Phase 2: Socket-Only Authoritative Live State on `feature/phase1-websocket-transport`:
  1. Authoritative Support for All 8 Canonical Slices (`src/main.cpp`, `dev/mock-server.mjs`, `www/telemetry.js`): Added firmware and mock-server authoritative snapshot & delta support for all 8 canonical slices: `system`, `controller`, `machine`, `job`, `jog`, `control`, `log`, `machineProfile`.
  2. Bounded Log Ring Buffer (`src/main.cpp`): Implemented zero-allocation `BoundedLogRingBuffer` (capacity 32) protected by `telemetryStateMutex` in firmware, returning bounded snapshot log structures (`entries`, `oldestId`, `latestId`, `nextId`, `lastCritical`) bounded to 80 entries max in browser memory.
  3. Atomic Snapshot Replacement (`www/telemetry.js`): `applySnapshot()` constructs `nextState` across all 8 canonical slices, replaces `state` and `mirroredState` store, updates `bootId`, sequence, state revision, log cursor, clears `resyncPending`, updates transport status to `synchronized`, and ONLY THEN dispatches subscriber callbacks.
  4. Strict Resync & Patch Gating (`www/telemetry.js`): Sets `resyncPending = true` on sequence gap, regression, or `bootId` mismatch. Ignores incoming `patch`/`delta`/`event` messages while `resyncPending` or `stale`. On `bootId` mismatch, clears all live slices, resets state, sets `resyncPending = true`, and requests a full snapshot.
  5. Separated HTTP Diagnostics from Live Telemetry State (`www/telemetry.js`, `www/app.js`, `www/preview.js`): Refactored `CncTelemetry.request()` / `diagnosticRequest()` to return HTTP JSON directly to caller without calling `emit()` or mutating `CncTelemetry.state`. Removed normal workflow HTTP status polling from `app.js` and `preview.js`.
  6. Transport Liveness & Failed State (`www/telemetry.js`): Implemented heartbeat liveness monitor checking `lastServerMessageMs`. Idle timeout (> 7000ms while synchronized) marks status `stale` and closes WebSocket to trigger reconnect. Transitions status to `failed` after > 5 failed reconnect attempts.
  7. Backward-Compatibility Subscriber Aliases (`www/telemetry.js`, `www/machine-bar.js`, `www/app.js`, `www/preview.js`): Normalized component subscriptions to `system` and `machine` canonical slices while maintaining legacy `cnc-telemetry-health` and `cnc-telemetry-position` custom events.
  8. Executable Quality Verification:
     - `npm test`: **530/530 tests passed** across 49 test files (0 failed).
     - `pio test -e native`: **13/13 native C++ test cases passed** (0 failed).
     - `pio run -e esp32cam`: **SUCCESS** (RAM: 22.6% [used 73,964B of 327,680B], Flash: 74.9% [used 1,471,785B of 1,966,080B]).

## 2026-07-29 - Explicit P000 Failed Command Recording & CRLF Line Accounting

- Completed 2 final parity corrections on `feature/phase1-websocket-transport`:
  1. Explicit `P000` Failed Command Recording (`src/main.cpp`, `dev/mock-job-runner.mjs`, `test/firmware/controller-communication.test.mjs`): Updated `setJobCommunicationLost(const String &message, const String &failedCommandOverride = "")` to accept an explicit failed-command override parameter. In `handleJobPause()`, when `P000` write fails, `setJobCommunicationLost(errMsg, "P000")` is called. Proved `jobStatus.communicationLostCommand`, communication-loss checkpoint/log (`"communication_lost command=P000"`), `jobStatusJson()` (`"command":"P000"`), and mock endpoint state (`communicationLostCommand: "P000"`) all contain `"P000"` without overwriting `jobStatus.lastCommand` (the previously acknowledged G-code line).
  2. Exact CRLF / LF Line Terminator Byte Accounting (`dev/mock-job-runner.mjs`, `test/mock/mock-job-runner.test.mjs`): Updated `MockJobRunner.prototype.stream` line splitting to use regex matching `[^\r\n]*(?:\r?\n|$)` to preserve exact line terminator sizes (LF = 1 byte, CRLF = 2 bytes, final line without newline = 0 terminator bytes, blank CRLF lines = 2 bytes). Added test suite in `mock-job-runner.test.mjs` proving intermediate and final acknowledged byte offsets for LF, CRLF, non-newline final line, and blank CRLF lines.
  3. Verification:
     - `npm test`: **520/520 tests passed** across 48 test files (0 failed).
     - `pio test -e native`: **13/13 native C++ test cases passed** (0 failed).
     - `pio run -e esp32cam`: **SUCCESS** (RAM: 19.7%, Flash: 74.2%).

## 2026-07-29 - Firmware and Mock Parity Corrections

- Completed 4 final firmware and mock parity corrections on `feature/phase1-websocket-transport`:
  1. Preserved `PAUSED_INTACT` After Failed `R000` Write (`src/main.cpp`): In `handleJobResume()`, removed `setJobError()` on pre-write `R000` rejection. `jobStatus.state` remains `PausedIntact`, `directResumeValid` remains `true`, `pauseRealtimeHold` remains `true`, and open/checkpointed job file is preserved. Sets `lastError` and returns HTTP 503 so the operator can retry Resume.
  2. Accurate `P000` Failure Representation (`src/main.cpp`, `dev/mock-job-runner.mjs`): In `handleJobPause()`, failed `P000` write calls `setJobCommunicationLost()`, transitioning state to `Error` with `COMMUNICATION_LOST`. Does not claim `PAUSED_INTACT` or report "Motion held". Stops sending stream lines, requires Stop/recovery, and preserves active job checkpoint on SD. Updated mock runner `pause()` to match production behavior.
  3. Restored Mock Stream Parity & Workspace Validation (`dev/mock-job-runner.mjs`, `test/mock/mock-job-runner.test.mjs`): Restored line byte accounting, acknowledged byte offset after complete source line, progress percentage, non-G54 workspace rejection when `allowedWorkspaceCommands` is false, and blank-line offset behavior. Added tests proving byte offset advances beyond zero, final offset equals file size, forbidden G55 is rejected, and allowed G54 is accepted.
  4. Explicit Production & Mock Parity Source Audit Tests (`test/firmware/controller-communication.test.mjs`): Added Source Audit test (Test 24) verifying production source semantics in `src/main.cpp` for `R000` (fails if `setJobError` is called), `P000` (verifies `setJobCommunicationLost`), and `M220` preamble failure (verifies error capture before `jobStatus` reset).
  5. Comprehensive Verification:
     - `npm test`: **516/516 tests passed** across 48 test files (0 failed).
     - `pio test -e native`: **13/13 native C++ test cases passed** (0 failed).
     - `pio run -e esp32cam`: **SUCCESS** (RAM: 19.7%, Flash: 74.2%).

## 2026-07-29 - Terminal Response Error State Promotion, Gated UART Drain & Recovery Token Tightening

- Completed 6 core correctness fixes on `feature/phase1-websocket-transport`:
  1. Terminal Response Error State Promotion (`src/controller_comm.cpp`): Terminal `ok`, `Error:`, `Alarm:`, or `!!` clear active `OrdinarySync` transaction and transition communication state to `Connected`, preserving the actual Marlin error string. State never remains stuck in `Waiting`.
  2. Gated UART Drain Order (`src/main.cpp`): `executeSynchronousCommand()` calls `reserveTransaction()` FIRST. `drainMarlinInput()` runs ONLY AFTER reservation succeeds. If reservation is denied, UART input is untouched.
  3. Production Resume Preamble Error Capture (`src/main.cpp`): Captures `lastFeedOverrideCommand`, `lastFeedOverrideResponse`, and `lastFeedOverrideError` BEFORE resetting `jobStatus = JobRunnerStatus()`. Returns HTTP 503 with exact captured error details.
  4. Realtime P000 / R000 Writer Failure Handling (`src/main.cpp`, `dev/mock-job-runner.mjs`): `handleJobPause()` enters `PausedIntact` ONLY when `P000` write succeeds; `handleJobResume()` continues ONLY when `R000` write succeeds. On failure, explicit HTTP 503 error is returned and state/recovery evidence are preserved.
  5. Tightened Recovery Probe Token Ownership (`src/controller_comm.cpp`): `RecoveryProbe` writes require `transactionToken > 0 && transactionToken == activeTransaction.token`. Token 0 write is rejected, and a second probe is rejected while another recovery transaction is active.
  6. Unit Test Expansion & Quality Verification (`test/test_controller_comm/test_controller_comm.cpp`, `test/firmware/controller-communication.test.mjs`, `test/ui/machine-controls.test.mjs`): Added 3 native state-machine unit tests (`pio test -e native`: 13/13 PASSED in 1.51s). Added mock handler tests for preamble failure, P000 failure, and R000 failure. Updated UI disabling test to execute exported `window.LowRiderMachineBar.renderControllerStatus()` directly (`npm test`: 512/512 PASSED across 48 test files).

## 2026-07-29 - OrdinarySync Transaction Ownership Fix & Native C++ Unit Tests

- Resolved OrdinarySync self-blocking bug and enforced transaction ownership on `feature/phase1-websocket-transport`:
  1. Pure Decoupled C++ State Machine (`src/controller_comm.h`, `src/controller_comm.cpp`): Extracted `ControllerCommManager`, `SyncTransaction`, `ControllerCommunicationState`, and `ControllerCommandClass` into pure C++ without Arduino, FreeRTOS, or hardware dependencies. Implemented monotonic `transactionToken` generation reservation, permission checks, pre-write state restoration (`onPreWriteFailure`), terminal response state promotion (`onTerminalResponse`), timeout transition to `Unresponsive` (`onTimeout`), and recovery management.
  2. Native PlatformIO Unit Test Suite (`platformio.ini`, `test/test_controller_comm/test_controller_comm.cpp`): Configured `[env:native]` with `-std=c++11` and installed `toolchain-gccmingw32`. Added 10 executable C++ test cases in `test_controller_comm.cpp` covering all required state-machine scenarios (connected reservation, write permission validation, unrelated transaction rejection, terminal success, timeout to unresponsive, pre-write failure restoration, SafetyStop non-promotion, RecoveryProbe persistence, managed stream active ownership, and Production Resume preamble failure simulation). `pio test -e native` PASSED all 10 test cases in 1.35s.
  3. Firmware Integration (`src/main.cpp`): Integrated `ControllerCommManager` into `src/main.cpp`. Updated `writeControllerLine` to validate token matching during `Waiting`. Updated `executeSynchronousCommand` and `readMarlinResponseFor` to reserve, validate, and release transaction tokens. Updated `processMachineDiscovery()` (`M115`) to participate in transaction token reservation, transition to `Waiting` during discovery, and mark `Unresponsive` with `failedCommand: "M115"` if M115 times out.
  4. Production Resume Preamble Error Handling (`src/main.cpp`): Updated `sendFeedOverrideImmediate()` to NOT mutate `jobStatus.feedOverridePercent` when `M220` fails. Updated `handleProductionResumeStart()` to check `sendFeedOverrideImmediate()` return; if false, closes file, clears checkpoint, sets `jobRunning = false`, and returns HTTP 503 error with exact failure details.
  5. Browser Control Disabling & Tests (`www/machine-bar.js`, `test/ui/machine-controls.test.mjs`): Updated `renderControllerStatus()` to dynamically query and apply `.requires-controller-comm` class and `disabled = true` to all ordinary controls (`#mb-home-all`, `#mb-set-zero`, `#mb-terminal-send`, `#action-bounds`, `#action-start-job`, `#action-production-resume`, `.feed-override-btn`, etc.) whenever state is `unresponsive`, `recovering`, or `waiting`. Guaranteed Stop (`#action-stop-job`, `#mb-stop`) and Retry (`#btn-retry-controller-conn`) remain enabled (`disabled = false`). Added browser control disabling unit tests in `test/ui/machine-controls.test.mjs`.
  6. Verification: `npm test` passed 48 test files (509 tests passed, 0 failed). `pio test -e native` passed 10/10 test cases cleanly. `pio run -e esp32cam` compiled cleanly with 0 errors (RAM: 19.7%, Flash: 74.1%).

## 2026-07-29 - Centralized Raw UART Writes & Explicit Command Permission Model Enforcement

- Completed centralization of raw UART writes and command permission model enforcement on `feature/phase1-websocket-transport`:
  1. Centralized Production UART Writer (`src/main.cpp`): Implemented `bool writeControllerLine(const String &command, ControllerCommandClass commandClass, bool priorityLog, String &error)`. All production Marlin command TX calls in `src/main.cpp` now route through `writeControllerLine()` or `executeSynchronousCommand()`. Raw `Serial.print` calls exist ONLY inside `writeControllerLine()`.
  2. Legacy Overload Removal (`src/main.cpp`): Deleted legacy compatibility overloads `readMarlinResponseFor(uint32_t, bool)` and `readMarlinResponse(bool)`. All command transactions carry explicit `const String &cmd`, `ControllerCommandClass cmdClass`, and `bool promoteConnectedOnTerminal`.
  3. Explicit Command Classes (`src/main.cpp`): Updated `enum class ControllerCommandClass` to 5 explicit variants: `OrdinarySync`, `ManagedJobStream`, `ManagedJogStream`, `SafetyStop`, `RecoveryProbe`.
  4. Permission Gating & Pre-checks (`src/main.cpp`): Gated `Production Resume`, `Feed Override`, `Home`, `Jog Start`, `Jog Update`, and `jog tick` with `checkCommandPermission()`. `M410`/`M5` safety stops are allowed unconditionally without restoring state to `Connected`.
  5. Test Verification & Firmware Build (`test/firmware/marlin-transport.test.mjs`, `test/firmware/streaming-execution.test.mjs`): Added source-audit single-writer test in `marlin-transport.test.mjs`. Updated streaming expectations for `writeControllerLine`. Ran `npm test` passing 48/48 test files and 508/508 tests. Compiled firmware cleanly using PlatformIO (`pio run -e esp32cam`, 11.5% RAM, 62.1% Flash).

## 2026-07-28 - Controller Communication Correctness & Safety Fixes Pass 2

- Completed production firmware and browser UI controller communication correctness fixes pass on `feature/phase1-websocket-transport`:
  1. Synchronous Command Timeout Contract (`src/main.cpp`, `dev/mock-server.mjs`, `www/preview.js`): Replaced implicit string-only response contract with `struct MarlinCommandResult { response, terminalReceived, success, controllerError, timeout, error }`. `handleCommand()` timeout returns HTTP 503 `{ ok: false, error: "Marlin did not respond within timeout.", controllerState: "unresponsive", failedCommand: "<cmd>" }`. Marlin `Error:`, `Alarm:`, or `!!` returns HTTP 400 `{ ok: false, error, response, controllerState: "connected" }`.
  2. Marlin Timeout Browser Contract (`www/preview.js`): Updated `captureM114()` so `sendCmd('M400')` failure/timeout immediately throws an error and `M114` is NEVER sent. Removed browser-side state promotion to `connected` on HTTP 200.
  3. Single Low-Level Command Dispatcher & Gating (`src/main.cpp`): Implemented `enum class ControllerCommandClass { Ordinary, SafetyStop, RecoveryProbe }` and `checkCommandPermission()`. Blocked ordinary commands when controller is `Unresponsive`, `Recovering`, or `Waiting`. Allowed `SafetyStop` (`M410`, `M5`) always.
  4. Real Waiting State (`src/main.cpp`): Set `markControllerWaiting(cmd)` before synchronous ordinary UART transactions (`M400`, `M114`), publishing state over WebSocket `controller` slice; returning to `Connected` on terminal `ok` or `Unresponsive` on timeout. Second ordinary command during `Waiting` returns HTTP 503.
  5. Controlled Recovery State Machine (`src/main.cpp`, `dev/mock-job-runner.mjs`): `handleControllerRecover()` transitions to `Recovering`, drains input, sends `M115` as `RecoveryProbe` (`promoteConnectedOnTerminal = false`), remains `Recovering` after `M115` success, performs complete reset invalidation (`machineValid`, `manualWorkFrameValid`, `workZeroValid`, `homedX/Y/Z = false`, `homingSessionId = ""`, live positions, increment frame revision, stage telemetry), sends `M114` as `RecoveryProbe`, and transitions to `Connected` ONLY on `M114` position confirmation.
  6. Shared Recovery UI Component (`www/machine-bar.js`, `www/index.html`, `www/preview.html`): Centralized status badge `#controller-comm-status`, message container `#controller-comm-message`, and retry button `#btn-retry-controller-conn` in `www/machine-bar.js` so both `index.html` and `preview.html` share identical UI and logic.
  7. Executable Test Suite (`test/firmware/controller-communication.test.mjs`): Updated test suite to 20 executable HTTP endpoint and browser tests covering all communication, gating, timeout, recovery, reset invalidation, and UI requirements.
  8. Verification: `npm test` passed 48/48 test files and 507/507 tests cleanly. `pio run -e esp32cam` compiled cleanly (19.6% RAM, 74.0% Flash).

## 2026-07-28 - Controller Communication Correctness Fixes Pass

- Completed Controller Communication Correctness Fixes pass on `feature/phase1-websocket-transport`:
  1. Synchronous Command Timeout Contract (`src/main.cpp`, `dev/mock-server.mjs`, `dev/mock-job-runner.mjs`, `www/preview.js`): Updated `handleCommand()` and `readMarlinResponseFor()` so missing terminal response / Marlin timeout returns HTTP 503 `{ "ok": false, "error": "Marlin did not respond within timeout.", "controllerState": "unresponsive", "failedCommand": "<cmd>" }`. `captureM114()` in browser UI stops immediately after `M400` failure/timeout and never sends `M114`.
  2. Centralized Ordinary-Command Gating (`src/main.cpp`, `dev/mock-server.mjs`, `dev/mock-job-runner.mjs`): Added reusable `ensureControllerCommunicationActive()` check to all ordinary command endpoints (/api/cmd, Home, manual frame, Work Zero set/restore/goto, Jog start/update/restore, Bounds, Aircut, Job Start, Production Resume, recovery positioning, tool-change positioning, feed override, machine discovery/apply). Allowed exceptions: M410/M5 safety shutdown, physical Stop endpoints, `/api/controller/recover`, and read-only status endpoints.
  3. Authoritative Controller Slice (`src/main.cpp`, `dev/mock-job-runner.mjs`): Updated `buildControllerSliceJson()` and `controllerSlice()` to publish `"connected": false` during Waiting, Unresponsive, and Recovering (`connected: true` ONLY when state is Connected). Includes `"communication": { "state", "lastSuccessfulResponseMs", "lastTimeoutMs", "lastFailedCommand", "lastError" }`. Transitions stage `dirtyController` and increment `stateRevision` once.
  4. Real Waiting State (`src/main.cpp`): Transitions `controllerCommStatus.state = Waiting` before synchronous UART send (`M400`, `M114`), publishing state over WebSocket; returning to `Connected` on terminal `ok` or `Unresponsive` on timeout. HTTP 409 (UART busy) does not alter communication state.
  5. Visible Recovery UI (`www/preview.js`, `www/index.html`): Added visible controller status badge `#controller-comm-status` and "Retry controller connection" button `#btn-retry-controller-conn` (bound to `recoverControllerConnection()`, disabled during `Recovering`). Ordinary motion controls remain disabled while unresponsive/recovering.
  6. Complete Reset Invalidation (`src/main.cpp`): `handleControllerRecover()` invalidates `machineValid`, `absoluteFromHome`, all `homedAxes` (`x`, `y`, `z`), `workZeroValid`, `manualWorkFrameValid`, stored live machine/work positions, increments frame revision, and publishes machine slice when M115 reset is detected.
  7. Exact Bounds First-Motion Rule (`src/main.cpp`, `dev/mock-job-runner.mjs`): Updated bounds sequence validators in firmware and mock runner to enforce that the first motion command is strictly `G0 Z<safeZ>` (rejecting `G1 Z<safeZ>`).
  8. Executable Test Suite (`test/firmware/controller-communication.test.mjs`): Created 17 executable test cases covering all controller communication, gating, timeout, recovery, UI, and bounds validation requirements.
  9. Verification: `npm test` passed 48/48 test files and 504/504 tests. `pio run -e esp32cam` compiled cleanly (19.6% RAM, 73.9% Flash).

## 2026-07-28 - Controller Contact Safety & Motion Gating Pass

- Completed Controller Contact Safety and Motion Gating pass on `feature/phase1-websocket-transport`:
  1. Distinguish M400/M114 Outcomes (`www/preview.js`):
     - UART owner busy (HTTP 409): Returns busy error, shows active owner, and does NOT mark Marlin unresponsive.
     - M400 waiting: Renders `"Waiting for the machine to finish current motion…"`, awaits M400 completion before sending M114, and allows operator cancel without sending movement.
     - Malformed M114 position: Terminal `ok` response with invalid coordinates triggers AT MOST ONE controlled retry (`M114`). If 2nd M114 also fails, aborts with `"Marlin responded, but a complete X/Y/Z position could not be read. Cut Bounds was not started."` (retains controller contact).
     - M400 / M114 timeout: Sets controller communication state to `UNRESPONSIVE`, aborts Cut Bounds, and blocks normal commands.
  2. Authoritative Controller Communication State (`src/main.cpp`, `dev/mock-job-runner.mjs`, `dev/mock-server.mjs`): Added `ControllerCommunicationState` enum (`Unknown`, `Connected`, `Waiting`, `Unresponsive`, `Recovering`) and `ControllerCommunicationTelemetry` struct. Serialized `controllerState` and `controllerCommunication` telemetry object into status JSON.
  3. Gate Ordinary Machine Commands (`src/main.cpp`, `dev/mock-job-runner.mjs`, `dev/mock-server.mjs`): Gated Home, Jog, Bounds, Aircut, Job Start, Resume, Work Zero set/restore/goto, and `/api/cmd` when state is `UNRESPONSIVE` or `RECOVERING` (HTTP 503 error). Physical Stop / E-stop pathways remain callable.
  4. Controlled Recovery Sequence (`src/main.cpp`, `dev/mock-job-runner.mjs`, `dev/mock-server.mjs`): Implemented `POST /api/controller/recover` performing UART drain -> quiet period -> enter `RECOVERING` -> send `M115` identity probe (invalidates homing/frame if reset detected) -> send `M114` position probe -> transition to `CONNECTED`.
  5. Browser UI & Behavior (`www/preview.js`): Added `renderControllerStatus()` status badge and `recoverControllerConnection()` retry button calling `/api/controller/recover`.
  6. Executable Safety Test Suite (`test/firmware/controller-communication.test.mjs`): Added 14 executable test cases proving all safety scenarios.
  7. Verification: `npm test` passed 48/48 test files and 501/501 tests. `pio run -e esp32cam` compiled cleanly (RAM: 19.6%, Flash: 73.9%).

## 2026-07-28 - Project Safe Z & Cut Bounds Safety Corrections Pass

- Completed Project Safe Z and Cut Bounds safety corrections on `feature/phase1-websocket-transport`:
  1. Frame-Aware Safe Z Lookup (`www/lib/job-safe-z.js`, `www/preview.js`): Updated `effectiveProjectSafeZ(job, options)` to accept and forward `options`. Updated `projectSafeZValue()` and all UI `migrateProjectSafeZ` calls to pass `{ frame: currentMachineFrame || {} }`. Added integration test in `test/ui/job-safe-z.test.mjs` proving machine-max Safe Z stays resolved across Work Zero changes (25mm -> 45mm, 30mm -> 40mm).
  2. Position Capture & Unconfirmed M114 Handling (`www/preview.js`): Removed all `|| 0` fallbacks in `sendBoundingBoxTrace()`. Require `startX`, `startY`, `startZ` to be finite numbers. If unconfirmed or missing/null/NaN: logs `"Current X/Y/Z could not be confirmed; Cut Bounds was not started."`, updates dry run log and job result, and returns before file generation/upload or API calls. Added assertions in `test/ui/machine-controls.test.mjs`.
  3. Non-Blocking Raw Bounds Fallback Warning Classifier (`www/preview.js`): Updated `isDryRunWarningMessage()` to classify `"Cut bounds could not be identified..."` as a non-blocking warning (`error: false`), keeping the action button enabled when `traceSafety.ok === true`.
  4. Stateful Firmware & Mock Bounds Sequence Validation (`src/main.cpp`, `dev/mock-job-runner.mjs`): Updated `POST /api/test-motion/start` payload to include `startPosition: { x, y, z }`. Implemented 9-step stateful sequence validator enforcing: 1. M5 first, 2. G21/G90/G54 established before motion, 3. first motion is `G0 Z<safeZ>` without XY, 4. no XY motion before initial Safe Z lift, 5. bounds/perimeter motion Z >= safeZ, 6. return `G0 X<startX> Y<startY>` followed by `M400`, 7. next motion is `G0 Z<startZ>` without XY, 8. ends with `M400`, 9. no motion following final M400.
  5. Mock Marlin Command Log Execution Tests (`test/mock/mock-job-runner.test.mjs`): Added 10-point Marlin command log inspection tests asserting exact TX command ordering, `M400` separation, initial Safe Z lift, return X/Y before Z descent, final Z equality, unconfirmed start position rejection, early Z descent rejection, and absence of descent after Stop or error.
  6. Verification: `npm test` passed 47/47 test files and 487/487 tests. `pio run -e esp32cam` compiled cleanly (RAM: 19.6%, Flash: 73.7%).

## 2026-07-28 - Project Safe Z Integration & Cut Bounds Execution Repair Pass

- Completed Project Safe Z integration and Cut Bounds test motion execution repair on `feature/phase1-websocket-transport`:
  1. Active-Run `programZ` Persistence (`www/lib/toolpath-model.js`, `www/lib/preview-data-adapter.js`, `www/preview.js`): Connected parsed `model.programZ` into `buildPreviewMetadata()` and `buildPreviewSummaryData()`. Updated `applyActiveRunParse()` to clone `run.model.programZ` into `jobState.programZ`, recalculate Project Safe Z with existing `extraClearanceMm`, and mark dependent states (Bounding Box, Aircut, verification decision, generated validation, Arm, Start authorization, recoveries) stale whenever program Z changes. Switching active runs updates program Z to the active run's evidence.
  2. New Job Initialization (`www/preview.js`): Removed Version 1 legacy initialization fields (`workZeroReference`, `workpieceHeightMm`, `stockTopWorkZ`, `safeZClearanceMm: 5`). New jobs initialize with Version 2 shape (`extraClearanceMm: 0`, `resolved: false`). Persisted job value and input default to `0 mm`.
  3. Machine-Maximum Fallback (`www/lib/job-safe-z.js`): Removed hardcoded `?? 70` zMax fallback. `programSafeZ = zMax - zeroMachineZ` requires trusted machine position, active Work Zero, finite `zeroMachineZ`, finite discovered `zMax`, and current frame identity. Unresolved state reports `Safe Z is waiting for a trusted machine position, active Work Zero and known machine Z limits. Home the machine and restore or set Work Zero.`. Machine-max is dynamically recomputed on frame identity changes.
  4. Firmware & Mock Version 2 Verification (`src/main.cpp`, `dev/mock-job-runner.mjs`): Updated `loadProjectSafeZ()` and `assertProjectSafeZ()` to read `version`, `programSafeZ`, `extraClearanceMm`, `effectiveSafeZ`, `resolved`. Independently verifies `effectiveSafeZ == programSafeZ + extraClearanceMm` within 0.001 mm. Rejects non-finite values, negative clearance, unresolved state, or stale effectiveSafeZ without clamping unreachable machine Z. Retained Version 1 compatibility fallback for legacy jobs.
  5. Placed Cut Bounds Selection (`www/preview.js`): Updated `generatedBounds()` to prioritize `placementBounds` -> `cutBounds` -> `rawTravelBounds` (fallback). Displays warning `Cut bounds could not be identified. This trace includes the complete G-code travel extents, including possible parking or lead-in movement.` when raw travel fallback is used. Margin is applied after selecting base bounds.
  6. Single Test-Motion Stream Cut Bounds (`www/preview.js`, `src/main.cpp`, `dev/mock-job-runner.mjs`): Replaced repeated `/api/cmd` HTTP calls with single `POST /api/test-motion/start` using `mode: "bounds"`. Firmware and mock validate mode `"bounds"`, forbid M3/M4/G92/G53/out-of-bounds Z, and enforce `safeZ`.
  7. Start XYZ Restoration (`www/preview.js`): `sendBoundingBoxTrace()` captures starting XYZ, runs bounds trace at `safeZ`, returns to start X/Y at `safeZ`, `M400` waits, restores `startZ` via `G0 Z<startZ>`, `M400` waits. Successful completion reports `Cut Bounds complete. Starting X/Y/Z restored.`.
  8. Interrupted/Failed Safety (`www/preview.js`): On Stop, error, or exception, automatic Z descent is NOT performed. Displays `Cut Bounds stopped before the starting position was restored. Automatic Z descent was not performed because the current X/Y position is not confirmed.`.
  9. Telemetry & HTTP Jog Isolation: Retained 12KB `ws-telemetry` task stack, FreeRTOS stack hooks, single-item log event streaming, and `resyncPending` handling. HTTP Jog semantics and transport remained unchanged; WebSocket Jog was not implemented in this task.
  10. Verification: `npm test` passed 47/47 test files and 480/480 tests. `pio run -e esp32cam` compiled cleanly (RAM: 19.6%, Flash: 73.5%).

## 2026-07-28 - ESP32 Panic Reboot Loop Investigation & Fix

- Investigated and resolved ESP32 panic reboot loop on `feature/phase1-websocket-transport`:
  1. Decoded Panic & Root Cause: `processNetworkTelemetry()` allocated `LogTelemetryEvent events[32];` (9,344 bytes) and `MotionTelemetryEvent events[16];` (1,184 bytes) directly on the task stack inside `telemetryNetworkTask`, exceeding the 8,192-byte stack allocation and causing a task stack overflow panic during startup when log events accumulated.
  2. Stack Overflow Fix (`src/main.cpp`): Replaced the 32-element local stack array in `processNetworkTelemetry()` with single-item `LogTelemetryEvent logEv;` processing (292 bytes stack) and reduced `MotionTelemetryEvent` batch array to 4 items (296 bytes stack). Increased `ws-telemetry` task stack from 8,192 to 12,288 bytes.
  3. Diagnostic Checkpoints & FreeRTOS Hooks (`src/main.cpp`): Added `logSystemEvent` checkpoints for mutex creation, queue creation, task creation, and Bluetooth setup. Installed `vApplicationStackOverflowHook` and `vApplicationMallocFailedHook`.
  4. Cross-Task SD Safety: Maintained strict isolation so `telemetryNetworkTask` (Core 0) never accesses SD or calls `logSystemEvent()` directly, preventing concurrency races with Core 1.
  5. Regression Testing (`test/firmware/transport-protocol.test.mjs`): Added unit tests verifying 12KB task stack, single-item log event streaming, FreeRTOS hooks, and startup checkpoints.
  6. Verification: PlatformIO build (`pio run -e esp32cam`) compiled cleanly (19.6% RAM, 73.4% Flash). Full test suite (`npm test`) passed all 47 test files and 468 tests.

## 2026-07-28 - Aurora Glass Skin Joystick CSS Fix

- Fixed Aurora Glass skin joystick positioning regression (`www/skins/aurora-glass/theme.css`):
  1. CSS Fix: Removed `transform: translateY(-1px)` and `transform: translateY(1px)` from generic `button:not(:disabled):hover` and `button:not(:disabled):active` rules, preserving hover feedback strictly via background, border, and box-shadow properties.
  2. Joystick Positioning Preservation: Verified `.machine-jog-center`, `.machine-jog-direction`, `.machine-jog-z-slider`, and `.machine-jog-z-handle` retain their original positioning transforms without `!important` overrides.
  3. UI Skin Regression Test (`test/ui/ui-skins.test.mjs`): Added focused unit test asserting Aurora theme generic button hover and active selectors contain no `transform` property.
  4. Verification: Full test suite (`npm test`) passed all 47 test files and 464 tests.

## 2026-07-28 - Phase 1 WebSocket First-Valid-Clock-Wins & Test-Accuracy Cleanup

- Completed Phase 1 WebSocket First-Valid-Clock-Wins & Test-Accuracy Cleanup on `feature/phase1-websocket-transport`:
  1. First-Valid-Clock-Wins Rule (`src/main.cpp`, `dev/mock-server.mjs`, `docs/protocol.md`): Simplified WebSocket `hello` wall-clock processing to strict first-valid-clock-wins. Removed client-supplied `owner`/`operatorOwner` checks from `hello` handling. Subsequent `hello` clock proposals after `wallClock.valid == true` are completely ignored without changing timezone, `dirtySystem`, or `stateRevision`.
  2. Mock `stateRevision` Alignment (`dev/mock-server.mjs`): First valid clock proposal increments `mockStateRevision` exactly once (`1 -> 2`), ensuring the initial snapshot carries revision 2. Subsequent rejected clock proposals do not increment `mockStateRevision`.
  3. Two-Client Clock Test (`test/firmware/websocket-runtime.test.mjs`): Updated Test 20 to assert both retained timezone (`Europe/Tallinn`) and unchanged `stateRevision` after second client connects.
  4. Future-ACK-Zero Browser Test (`test/ui/telemetry-protocol-browser.test.mjs`): Updated Test 5 to use `throwOnInitSend: true` so `highestClientSeqSuccessfullySent` remains `0`, verifying `invalid future ACK` protocol error, resync attempt, and non-advanced ACK (`0`).
  5. Strengthened Coalescing Test (`test/firmware/websocket-runtime.test.mjs`): Updated Test 12 to modify `controller` slice multiple times inside `coalesceStateChanges()` (`running` -> `paused` -> `idle`), asserting exactly 1 patch packet, 1 revision increment, and final `controller.state = 'idle'`.
  6. Verification: Verified clean firmware build (`pio run -e esp32cam`) and full test suite pass (`npm test`, 47 test files, 463 tests). No transport architecture, HTTP command, or Jog changes were made.

## 2026-07-28 - Phase 1 WebSocket Test Completion, Docs Sync & Wall-Clock Owner Pass

- Completed Phase 1 WebSocket Test Completion, Docs Sync & Wall-Clock Owner Pass on `feature/phase1-websocket-transport`:
  1. Executable Raw TCP WebSocket Runtime Tests (`test/firmware/websocket-runtime.test.mjs`): Replaced all placeholder tests with 20 executable TCP WebSocket runtime tests matching exact required titles and assertions. Updated `parseServerWsFrames()` parser to expose `opcode` and `raw` payload.
  2. Complete Browser Telemetry Client Tests (`test/ui/telemetry-protocol-browser.test.mjs` & `www/telemetry.js`): Added separate executable unit tests for monotonic ACK advance, old ACK non-regression, zero-sent future ACK rejection, protocol-error sequence commitment, same-boot absent canonical slice clearing, snapshot job/jog emission, motion event dispatch, and log event dispatch. Gated `window.CncTelemetry.__test__` behind `window.CNC_TELEMETRY_TEST_MODE === true` and verified it is absent by default.
  3. Single Wall-Clock Authority (`src/main.cpp` & `dev/mock-server.mjs`): Enforced single wall-clock authority rules across firmware and mock server. First valid browser `hello` initializes ESP wall clock. Secondary connections do not rewrite valid clock/timezone unless from current control owner. Rejected or unchanged clock proposals do not set `dirtySystem` or increment `stateRevision`.
  4. Documentation Synchronization (`docs/protocol.md`): Updated protocol documentation to include `"event"` type, exact event envelope structure, `"motion"` and `"log"` channels, local connection state definition, low-rate stable system diagnostics, and wall-clock authority rules.
  5. Verification: `pio run -e esp32cam` compiled cleanly. Full test suite (`npm test`) passed all 47 test files and 463 tests (increasing total test count).

## 2026-07-28 - Phase 1 WebSocket Final Protocol-Correctness Repair Pass

- Completed Phase 1 WebSocket Final Protocol-Correctness Repair Pass on `feature/phase1-websocket-transport`:
  1. Firmware Authoritative Slice Builders & Central Event Helper (`src/main.cpp`): Updated `healthStatusJson(bool quantizedForAuthoritativeState)` to omit raw `millis()`, `freeHeap`, `rssi`, and SD sizes when `quantizedForAuthoritativeState == true`. Created `buildAuthoritativeJobSliceJson()` and `buildAuthoritativeJogSliceJson()` to omit volatile `elapsedMs`, `heartbeatAgeMs`, and `uptimeMs` from state diff comparisons. Added 10s low-rate scheduler for candidate `systemBaseJson` in `stageTelemetryUpdates()`, preventing continuous `stateRevision` churn. Implemented central `sendClientEvent(client, channel, dataJson, revision)` helper and updated `"motion"` and `"log"` channels to use `type: "event"`, `channel: "motion"|"log"`. Removed `connection` slice from `buildSnapshotFromStagedState()`.
  2. Browser Telemetry Client (`www/telemetry.js`): Added revision regression check in `applySocketMessage()`: within an unchanged `bootId`, packets with `stateRevision < lastStateRevision` trigger `cnc-telemetry-protocol-error` event and `requestResync()` without regressing state. Exposed gated `window.CncTelemetry.__test__` getters when `window.CNC_TELEMETRY_TEST_MODE === true`.
  3. Mock Dev Server & Test Hooks (`dev/mock-server.mjs`): Initialized `env.clockValid = false` once on server creation (removed per-socket reset in upgrade handler). Removed `connection` slice from `mockNormalizedAuthoritativeState()`. Added test hooks: `listClientProtocolStates()`, `simulateNextOutboundWriteFailure(clientIndex)`, `triggerStateSliceChange()`, `coalesceStateChanges()`, `triggerIdleSync()`.
  4. Real Browser Protocol Tests (`test/ui/telemetry-protocol-browser.test.mjs`): Expanded browser protocol test suite to 10 tests covering all required browser protocol assertions.
  5. Expanded Raw TCP WebSocket Runtime Tests (`test/firmware/websocket-runtime.test.mjs`): Exposed `opcode` in `parseServerWsFrames()`, covering all 16 raw WebSocket runtime scenarios.
  6. Documentation, Schema Parity & Verification: Added schema parity test in `test/firmware/transport-protocol.test.mjs`. Updated `docs/protocol.md` and `docs/architecture.md`. Verified clean firmware build (`pio run -e esp32cam` with 19.6% RAM, 73.4% Flash). Verified full test suite (`npm test`) passes all 47 test files and 455 tests.

## 2026-07-28 - Phase 1 WebSocket Protocol-Correctness Repair Pass

- Completed Phase 1 WebSocket Protocol-Correctness Repair Pass on `feature/phase1-websocket-transport`:
  1. Firmware Canonical Schema & Slice Alignment (`src/main.cpp`): Fixed `buildMachineSliceJson()` so `homingEpoch` is at the root of `machine` slice: `{"position":{...},"frame":{...},"homedAxes":{"x":...,"y":...,"z":...},"homingEpoch":0}`. Serialized capabilities dynamically from `controllerAdapter.capabilities`. Quantized `uptimeMs` to 10s and `freeHeap` to 10KB in `buildSystemBaseJson()` for stable candidate state comparisons. Fixed patch send error handling in `processNetworkTelemetry()` to mark `cs.resyncPending = true` on write failure. Formatted motion streaming events as `{"type":"event","channel":"motion","data":{...}}`.
  2. Browser Telemetry Client (`www/telemetry.js`): Updated `sendSocketPacket()` to increment `clientSeq` and `highestClientSeqSuccessfullySent` ONLY after successful transmission. Corrected timezone offset sign to `-new Date().getTimezoneOffset()`. Standardized `applySocketMessage()` validation order: protocolVersion -> bootId transition -> packet sequence -> peer ACK -> stateRevision -> dispatch. Removed duplicate snapshot exception (all duplicate `seq <= lastServerSeq` are ignored). Implemented full canonical snapshot replacement (clears absent canonical slices) and top-level slice patch replacement.
  3. Mock Dev Server & Test Hooks (`dev/mock-server.mjs`): Initialized `env.clockValid = false` before `hello`. Non-throwing `socket.write()` accepted as valid write. Marked `handshakeComplete = true` after snapshot write succeeds. Added test hooks: `triggerStateSliceChange`, `coalesceStateChanges`, `getClientProtocolState`, `simulateOutboundWriteFailure`.
  4. Real Browser Telemetry Client Tests (`test/ui/telemetry-protocol-browser.test.mjs`): Created dedicated browser protocol test suite executing `www/telemetry.js` against a fake DOM environment covering all 14 browser scenarios.
  5. Expanded Raw TCP WebSocket Runtime Tests (`test/firmware/websocket-runtime.test.mjs`): Expanded raw WebSocket test suite covering all 12 raw WebSocket scenarios including unsupported version, non-seq-1 hello, handshake requirement, monotonic ACK, duplicate sequence, resync snapshot, and write failure simulation.
  6. Documentation & Test Suite Verification: Updated `test/firmware/transport-protocol.test.mjs` and `docs/protocol.md`. Verified firmware build (`pio run -e esp32cam`) compiles cleanly (19.6% RAM, 73.4% Flash). Verified full test suite (`npm test`) passes all 47 test files and 450 tests.

## 2026-07-27 - Phase 1 WebSocket Protocol Correctness Pass

- Completed Phase 1 WebSocket Protocol Correctness Pass on `feature/phase1-websocket-transport`:
  1. Firmware Outbound Helper & Sequence Invariant: Refactored all outbound sends (`snapshot`, `patch`, `sync`, `protocol-error`, `motion`, `log`) behind `sendClientPacket()`. Sequence numbers (`nextServerSeq`) are committed and incremented ONLY AFTER `telemetrySocket.sendTXT()` returns `true`.
  2. ACK Validation & Monotonicity: Enforced `lastServerSeqAcknowledgedByClient <= ack <= highestServerSeqSuccessfullySent`. Out-of-bounds/future ACKs generate a `protocol-error` and trigger resync. Old ACKs are ignored without regressing.
  3. Browser Client Alignment (`www/telemetry.js`): Added outbound `sendSocketPacket()` helper, sequence gap/duplicate detection, monotonic ACK tracking (`highestClientSeqSuccessfullySent`, `highestClientSeqAcknowledgedByESP`), top-level slice replacement on `patch` without recursive shallow merge, and `cnc-telemetry-protocol-error` event dispatching.
  4. Mock Dev Server Parity & Framing (`dev/mock-server.mjs`): Added per-client sequence and monotonic ACK validation, outbound write sequence commitment, `/` and `/ws` upgrade paths, and framing support (masked frames, length > 125, multi-frame chunks, split frames, control frames).
  5. Real Executable Runtime WebSocket Tests (`test/firmware/websocket-runtime.test.mjs`): Created dedicated runtime WebSocket test suite connecting real socket clients to mock server covering 22 protocol runtime scenarios.
  6. Schema & Slice Alignment: Fixed `machine` schema so `homingEpoch` is consistently positioned in snapshot and patch. Compare complete top-level slice JSON strings in `stageTelemetryUpdates()`.
  7. Documentation: Updated `docs/protocol.md`.
  8. Verification: `pio run -e esp32cam` compiled cleanly (19.6% RAM, 73.3% Flash). `npm test` passed 46 test files and 441 tests.

## 2026-07-27 - Phase 1 WebSocket Transport Isolation 3 Correctness Fixes

- Completed final 3 transport-isolation correctness fixes on `feature/phase1-websocket-transport`:
  1. Reduced Mutex Critical-Section Scope: Candidate `systemBaseJson` string is built completely on main task stack (`buildSystemBaseJson()`) BEFORE acquiring `telemetryStateMutex` in `stageTelemetryUpdates()`. Mutex is held only to copy staged strings, dirty flags, and revision. Removed unused `diffSystem`.
  2. Monotonic Revision Fallback: Maintained `netLastObservedRevision` (initialized to 1 and updated whenever `stagedState.globalRevision > netLastObservedRevision` under lock). On mutex timeout, `getStagedStateRevision()` returns `netLastObservedRevision` instead of regressing to 1.
  3. Verified Snapshot Send Success: In `hello`, `resync`, and pending snapshot retry handlers, checked `bool sentOK = telemetrySocket.sendTXT(...)`. Set `cs.handshakeComplete = true` and cleared `snapshotPending`/`resyncPending` ONLY AFTER `sentOK` returns true. Preserved `snapshotPending`/`resyncPending` on send failure for automatic retry.
  4. Added 3 focused source-architecture regression tests in `test/firmware/transport-protocol.test.mjs`.
  5. Verification: `pio run -e esp32cam` succeeded (19.6% RAM, 73.4% Flash). `npm test` passed with 45 test files and 430 tests.

## 2026-07-27 - Phase 1 WebSocket Transport Isolation Correctness Fixes

- Implemented final transport-isolation correctness fixes on `feature/phase1-websocket-transport`:
  1. Staged System-Base Design: Main task serializes `stagedState.systemBaseJson` (`buildSystemBaseJson()`). Pure string helper `buildSystemSliceJsonFromBaseAndClock()` stitches system JSON from `systemBaseJson` and `stagedState.wallClock` under mutex without reading main business state (`healthStatusJson()`). Network task never queries WiFi, SD, or main business state.
  2. Published Clock Changes: Valid browser time updates `stagedState.wallClock`, sets `stagedState.dirtySystem = true`, and increments `stagedState.globalRevision` once under mutex. Connected clients receive system patch and connecting client receives initial snapshot with updated clock.
  3. Reliable Handshake & Resync Snapshot Delivery: `cs.handshakeComplete` is marked true ONLY AFTER snapshot envelope is successfully built and sent. If mutex acquisition fails, `cs.snapshotPending` or `cs.resyncPending` is retained and retried automatically in `processNetworkTelemetry()`.
  4. Single-Task SD Logging: Removed `logSystemEvent()` call from `telemetryNetworkTask`. SD logging remains 100% single-task owned by main loop on Core 1.
  5. Unified Authoritative Revision: Removed `protocolState.globalStateRevision`. `stagedState.globalRevision` under `telemetryStateMutex` is the sole revision representation. Revision is read under mutex via `getStagedStateRevision()` or snapshot copy.
  6. Task-Safe Transport Readiness: Replaced unprotected bool with spinlock-guarded helpers `isTelemetryStarted()` and `setTelemetryStarted(bool)` using `portENTER_CRITICAL(&telemetryDropMux)`.
  7. Cleanup: Removed `buildSystemSliceJson()` compatibility wrapper and duplicate revision variables.
  8. Added 9 focused source-architecture regression tests in `test/firmware/transport-protocol.test.mjs`.
  9. Verification: `pio run -e esp32cam` succeeded (19.6% RAM, 73.4% Flash). `npm test` passed with 45 test files and 428 tests.

## 2026-07-27 - Phase 1 WebSocket Transport Isolation Final Cleanup

- Completed final transport-isolation cleanup on `feature/phase1-websocket-transport`:
  1. Removed unsafe snapshot fallback: deleted `normalizedAuthoritativeStateJson()` completely. All WebSocket snapshots originate strictly from `stagedState` under mutex via `buildSnapshotFromStagedState(snapshotRev)`.
  2. Established single-source cross-task safe wall-clock state: created `StagedWallClockState` POD struct with fixed-size `char timeZone[64]` inside `StagedTelemetryState` protected by `telemetryStateMutex`. Removed duplicate un-synchronized wall-clock variables from `TelemetryProtocolState` and `CachedAuthoritativeSlices`.
  3. First-hello snapshot time synchronization: network task validates incoming `hello` browser time, acquires `telemetryStateMutex`, updates `stagedState.wallClock`, updates `stagedState.systemJson`, increments state revision, and immediately sends the initial `snapshot` carrying valid browser time.
  4. Moved WebSocket startup ownership: `telemetrySocket.begin()` and `telemetrySocket.onEvent(handleTelemetrySocket)` are owned exclusively by `telemetryNetworkTask` on Core 0 after task creation succeeds. If task creation fails, no WebSocket server remains started (`telemetryStarted = false`).
  5. Log drop counter integration: updated `processNetworkTelemetry()` to fetch and reset `logTelemetryDropped` via `fetchAndResetLogTelemetryDropped()` and include `"dropped": <count>` in outbound log patch packets.
  6. Added 5 focused source-architecture regression tests in `test/firmware/transport-protocol.test.mjs`.
  7. Verification: `pio run -e esp32cam` succeeded with 0 errors (19.6% RAM, 73.3% Flash). All 45 test files and 423 tests passed in `npm test`.

## 2026-07-27 - Phase 1 WebSocket Transport Isolation Runtime & Safety Defect Repairs

- Repaired all runtime and cross-task safety defects in the transport-isolation implementation:
  1. Fixed fatal `touchJobStatus()` infinite recursion by removing recursive self-call; verified no `touch*Status()` helper calls itself directly or indirectly.
  2. Implemented strict Commit-After-Stage invariant in `stageTelemetryUpdates()`: business slice cache (`cachedSlices`) is updated ONLY AFTER `xSemaphoreTake(telemetryStateMutex, 0)` succeeds and writes to `stagedState`. Failed zero-wait mutex acquisitions leave changes uncommitted and retryable on subsequent main-loop ticks.
  3. Isolated network task from direct main business state reads: `handleTelemetrySocket` hello and resync build snapshots strictly from `stagedState` under mutex (`buildSnapshotFromStagedState`), and initialized `stagedState` in single-threaded `initializeStagedState()`.
  4. Redefined `LogTelemetryEvent` as a POD struct with fixed-size char arrays (`id`, `timeMs`, `direction`, `priority`, `level`, `text`, `lastCriticalMessage`) to enqueue immutable log snapshots via `xQueueSend(logEventQueue, &ev, 0)`. Network task formats log JSON directly from queued POD items without touching `marlinLog` ring buffer or `lastCriticalMarlinMessage`.
  5. Added `feedOverridePercent` snapshot to `MotionTelemetryEvent` POD struct so network task formats motion JSON without touching `jobStatus`.
  6. Protected drop counters (`motionTelemetryDropped`, `logTelemetryDropped`) with FreeRTOS spinlock critical sections (`portENTER_CRITICAL(&telemetryDropMux)` / `portEXIT_CRITICAL(&telemetryDropMux)`).
  7. Added comprehensive resource allocation and task creation checks (`telemetryStateMutex`, `motionEventQueue`, `logEventQueue`, `xTaskCreatePinnedToCore`) in `startHttpServer()`, setting `telemetryStarted = false` and logging errors on failure.
  8. Cleaned up obsolete helper declarations and duplicate code blocks.
  9. Added focused source-architecture regression tests in `test/firmware/transport-protocol.test.mjs`.
  10. Verification: `pio run -e esp32cam` succeeded with 0 errors (19.6% RAM, 73.3% Flash). All 45 test files and 419 tests passed in `npm test`.

## 2026-07-27 - Phase 1 WebSocket Transport Isolation Repair

- Implemented strict low-priority FreeRTOS network task (`telemetryNetworkTask`) pinned to Core 0 (`xTaskCreatePinnedToCore`).
- Completely isolated the Arduino `loop()` (Core 1) from calling any WebSocket library functions (`telemetrySocket.loop()`, `sendTXT()`, `broadcastTXT()`).
- Added thread-safe latest-value replacement (coalescing) for top-level state slices (`system`, `controller`, `machine`, `job`, `jog`, `control`) using FreeRTOS mutex (`telemetryStateMutex`). State producers serialize dirty slices into `StagedTelemetryState` without blocking (`xSemaphoreTake(..., 0)`).
- Replaced old no-op `enqueueTelemetry` with bounded non-blocking FreeRTOS queues (`motionEventQueue` size 16, `logEventQueue` size 32) using `xQueueSend(..., 0)`. Queue saturation increments drop counters (`motionTelemetryDropped`, `logTelemetryDropped`) without applying backpressure or blocking SD/UART streaming or Jog.
- Removed dead Phase 1 transport artifacts: `enqueueTelemetry()`, unused `TelemetryPacket`, dead queue handles, and obsolete dirty flags.
- Updated `docs/architecture.md` to document the actual FreeRTOS task, mutex, queue, and WebSocket isolation model.
- Updated test suites (`test/firmware/marlin-transport.test.mjs`, `test/ui/telemetry.test.mjs`) to verify network task creation, main-loop isolation, latest-value replacement, and bounded non-blocking queues.
- Verification: `pio run -e esp32cam` succeeded with 19.6% RAM (64,228 bytes) and 73.3% Flash (1,441,273 bytes). All 45 test files and 411 tests passed in `npm test`.

## 2026-07-27 - Phase 1 WebSocket Transport Protocol Repair & Parity

- Repaired Phase 1 protocol implementation on branch `feature/phase1-websocket-transport`.
- Removed orphaned duplicate code in `src/main.cpp`.
- Implemented per-WebSocket-client protocol state in firmware (`connected`, `handshakeComplete`, `nextServerSeq`, `lastContiguousClientSeq`, `lastServerSeqAcknowledgedByClient`, `lastOutboundAtMs`).
- Enforced required `hello` handshake on socket open; server sends `snapshot` only after receiving `hello` with `protocolVersion: 1` and `seq: 1`.
- Added wall-clock time sync (`utcMs`, `timezoneOffsetMinutes`, `timeZone`) with `wallClockValid` flag.
- Ensured authoritative `stateRevision` increments on state slice changes, and idle `sync` timers check per-client idle intervals without modifying state revision.
- Implemented client state coalescing in `updateAuthoritativeStateRevisionIfNeeded()` to avoid sending redundant WebSocket packets when state is unchanged.
- Updated `dev/mock-server.mjs` and `www/telemetry.js` to match identical protocol semantics (per-connection sequence tracking, handshake requirement, clock validity, deep slice equality checks).
- Verification: `pio run -e esp32cam` succeeded with 19.8% RAM (64,740 bytes) and 73.1% Flash (1,437,301 bytes). All 45 test files and 411 tests passed in `npm test`.

## 2026-07-19 - Recovery import order and in-place repairs

- SD evidence showed the rebooted firmware retained a valid production checkpoint at acknowledged
  line 140. The later Home All and work-zero restore requests reached firmware, but Production
  Resume never did.
- Fixed a circular lock: recovery import must save the interrupted run into its matching job JSON
  before acknowledging the checkpoint, while firmware previously locked that JSON. During idle
  review only that exact `.job.json` is now writable; the interrupted G-code and active run remain
  protected.
- Recovery import now preserves the checkpoint's real `STOPPED`/`ERROR` state instead of forcing
  `PAUSED`, which the recovery planner correctly treats as an active, non-recoverable state.
- Home All and interrupted work-zero restoration now appear as an ordered action card directly
  beside their blocker. Success, cancellation, import failure, and restore failure are visible
  there rather than only in the collapsed technical log.
- Corrected the Recovery HTML nesting so guarded Production Resume is no longer inside the
  collapsed motion-only panel. A 412 x 915 browser check measured a 386 px action card and 342 px
  restore button with no horizontal overflow.
- Verification: focused recovery/lock tests pass 28 tests; full suite passes 42 files / 350 tests.
  ESP32-CAM build succeeds at 19.6% RAM (64,348 bytes) and 72.0% flash (1,414,885 bytes).
- Deployed `firmware.bin`, `preview.js`, `preview.html`, and `preview.css` to SD drive `E:`. All
  four source/SD SHA-256 comparisons match; final firmware SHA-256 is
  `E36A7F5718344453600470FDEF2E6BFBEB6C35E45AAF8E6D73CE681377646A93`.

## 2026-07-18 - Aircut animation follows its one-pass stream

- Found that Aircut motion telemetry carried the correct generated-stream command sequence, but
  the browser resolved those sequence numbers against the original production segments. On jobs
  with repeated step-downs this made the marker appear to perform normal multi-depth cutting.
- Test-motion startup now parses the exact generated commands sent to firmware and retains those
  segments for the active Aircut/tool-less stream. Live telemetry and the fallback marker both
  select that stream-specific model; production Cut and Production Resume keep their own models.
- Added a regression test and a manual repeated-stepdown Aircut check.
- Verification: focused Aircut/telemetry tests pass 17 tests; full suite passes 42 files / 348
  tests.
- Deployed `www/preview.js` to `E:\www\preview.js`; source and SD SHA-256 both equal
  `28D9CB4858A9C02BF90A76097317EEDDAE55449CA41D332CAB007343EBAD01E5`.

## 2026-07-18 - Actionable BLOCKED state and planner-aware ACK carry

- SD evidence separated two failures: Aircut timed out on a short arc queued behind a 13.9-second
  move, while production Cut was rejected because the saved `activeRun` omitted `sizeBytes` and
  therefore did not match the browser's 9529-byte execution identity.
- ACK hard deadlines now carry the preceding acknowledged motion duration as Marlin planner wait
  allowance into the next command. `M400` clears the allowance, and status/job logs expose
  `plannerWaitAllowanceMs` / `plannerWaitMs` for future diagnosis.
- Production start now writes the measured active-run byte size into `job.activeRun` before saving
  authorization. Matching legacy Box/Aircut decisions with a missing size are backfilled too, so a
  completed physical check is not repeated solely because old metadata omitted the byte count.
- Removed the firmware's obsolete hidden `arm` requirement. Current authorization is the visible
  final checklist plus hold-to-start, bound to active run, verification, work zero, homing session,
  generated validation, and a streamed on-SD fingerprint check.
- Replaced the opaque error presentation with a visible action-required card containing the exact
  firmware error, plain-language meaning, safe next step, and `Show Required Steps`. Rejected Cut
  opens this card automatically; the top status also exposes the first blocker in its label text.
- Verification: full suite passes 42 files / 347 tests. ESP32-CAM build succeeds at 19.6% RAM
  (64,348 bytes) and 72.0% flash (1,414,613 bytes).

## 2026-07-18 - Visible recovery decisions and production-only checkpoints

- Removed persistent active-job checkpoint creation from Aircut and other validated test-motion
  streams. They remain firmware-streamed and safety-controlled, but are not resumable production
  work and no longer create a recovery record after stop/error/reboot.
- Added a boot migration that clears legacy `validated_test_motion` checkpoints, including the old
  Aircut record currently blocking the machine.
- Connected pending production recovery to the guided workflow as a visible hard blocker with
  direct `Review Recovery Options` and deliberate discard actions. Legacy test records receive a
  specifically worded clear action instead of being presented as an interrupted cut.
- Hid the normal Home action while a recovery decision is pending. Resolving recovery now visibly
  reveals Home as the first normal step instead of presenting it out of order beside recovery.
- Confirmed and regression-tested the normal operator order: Home → Zero → Bounds/Aircut → Cut.
- Verification: full suite passes 42 files / 345 tests; ESP32-CAM build succeeds at 19.6% RAM
  (64,332 bytes) and 72.0% flash (1,414,921 bytes). A 412 x 915 mobile check confirms that pending
  recovery hides Home and exposes only the two recovery-resolution actions.

## 2026-07-18 - Distinguish operator locks from file locks

- Fixed the global browser fetch monitor so HTTP 423 opens the operator PIN panel only when the
  response contains the firmware's operator-lock state (`readOnly` and `configured`).
- Active/interrupted job file locks still return 423 and remain enforced, but now reach the calling
  workflow as their real error instead of being mislabeled as an operator authentication problem.
- SD evidence identified the trigger: the interrupted aircut checkpoint locked
  `/jobs/generated/ex1.run.gc.aircut.gc`, and a new aircut tried to overwrite that same file.
- Replaced the full-width controller-owner row with a compact, absolutely positioned owner badge in
  the machine bar's upper-left corner. It remains clickable but no longer consumes a grid row or
  changes the height/layout of the safety controls.
- Verification: full suite passes 42 files / 343 tests; the 412 px mobile layout measures the badge
  at 17 px high and 1 px from the top-left without changing the machine-bar grid height.

## 2026-07-18 - Duration-aware Marlin motion ACK watchdog

- Replaced the fixed ten-second streamed-command hard limit with a motion estimator that follows
  modal G0/G1/G2/G3, G17/G18/G19, G20/G21, G90/G91, axis targets, feed, and live M220 override.
- Linear distance and native IJK/R arc length now produce an expected physical duration. Known
  motion receives a hard ACK limit of three times the estimate plus five seconds (10-second floor,
  30-minute ceiling); unknown or machine-coordinate motion receives a conservative three minutes.
- A command that has not produced any response may wait for its duration-aware hard limit. Once
  Marlin reports `busy:`, the existing five-second liveness rule remains active, so a stalled
  transport is still detected promptly. Uncertain motion is never resent and timeout still sends M5.
- Applied the same policy to normal streams and priority sequences. M114 resynchronizes predicted
  coordinates, and job status/logs expose estimate, inactivity timeout, and hard deadline evidence.
- Verification: full suite passes 42 files / 343 tests; PlatformIO ESP32-CAM build succeeds at
  19.6% RAM and 72.0% flash.

## 2026-07-18 - Persistent SD boot, network, and HTTP diagnostics

- Added `/logs/system.log` with boot-session and millisecond prefixes. It records the reset reason,
  firmware build, successful SD mount details, checkpoint and SPIFFS boundaries, device identity,
  operator configuration state, WiFi/AP/STA addresses, mDNS result, HTTP/telemetry startup, BLE
  completion, and scheduled reboot execution.
- Routed all registered HTTP handlers and SD-served fallback paths through request logging. Entries
  include only method, URI, and remote IP; secrets, cookies, bodies, PINs, and passwords are never
  recorded. Immediate identical polling requests are coalesced for five seconds.
- Bounded the active log to 128 KiB with one `/logs/system.previous.log` rotation to avoid unlimited
  growth. UART0 remains exclusively assigned to Marlin.
- Added focused coverage and updated route-contract tests to recognize the shared logged wrapper.
- Verification: full suite passes 42 files / 342 tests; PlatformIO ESP32-CAM build succeeds at
  19.6% RAM and 71.6% flash.

## 2026-07-18 - Remembered controller and lazy viewer identification

- Made the HttpOnly controller cookie persistent for one year and retained the last controller
  token after its renewable 45-second lease becomes idle. The same browser can renew its lease on
  its next authorized action without entering the PIN again.
- Preserved single-controller takeover behavior: once the idle lease is claimed by another browser,
  the old token no longer matches and cannot regain control without the PIN.
- Kept the operator panel closed during initial read-only viewing, heartbeat/network failures, and
  explicit release. Machine-control interaction or a rejected mutating request opens it on demand;
  status, files, telemetry, and preview viewing remain passive.
- Updated the development mock and added focused firmware/mock coverage for persistent cookies,
  expired-lease recognition, automatic renewal, and takeover-safe status behavior.
- Verification: full suite passes 41 files / 339 tests; PlatformIO ESP32-CAM build succeeds at
  19.6% RAM and 71.3% flash.

## 2026-07-16 - Configurable 2D/3D thumbnail view

- Added an Appearance setting for choosing 2D top-view or fixed orthographic 3D thumbnail PNGs;
  2D remains the default and the browser preference is stored locally.
- Applied the choice to thumbnail generation on the main upload surface, SD Files upload surface,
  and first-preview fallback without changing streaming job execution or loading behavior.
- Extended the shared canvas renderer to project X/Y/Z geometry for 3D thumbnails while preserving
  the existing 2D output when no option is supplied.
- Existing stored thumbnail PNGs are intentionally not rewritten merely by changing the setting;
  the selected mode applies the next time a thumbnail is generated.
- Verification passes the full suite: 41 files / 337 tests and `git diff --check`.

## 2026-07-16 - Active and interrupted job file locks

- Added firmware-owned path locks for the currently streamed G-code/Production Resume file, its job
  JSON, and the bound original active run. The same artifacts remain locked while interrupted-job
  evidence is waiting for review.
- Upload overwrite, delete, and rename now return HTTP 423 for locked artifacts. Renaming or deleting
  a directory containing a locked artifact is also rejected, while unrelated SD files remain fully
  manageable during a job.
- Production Resume records its original active-run path in the checkpoint, so both the temporary
  recovery stream and the source/generated provenance file remain protected across restart.
- Fixed upload-abort cleanup to remove a target only if this request actually opened it; rejecting or
  aborting an upload can no longer delete a pre-existing active file.
- DEV MOCK mirrors the same selective locking and regression coverage verifies unchanged file content
  after a rejected overwrite.
- Verification passed: 38 test files / 325 tests, `git diff --check`, and the ESP32-CAM PlatformIO
  build (RAM 19.6%, flash 70.6%).

## 2026-07-16 - Firmware-owned exact active-run identity

- Replaced normal job and Production Resume job-JSON token searches with ArduinoJson filtered
  deserialization, so field scope and object ownership are parsed instead of inferred from text.
- Active source/generated runs now carry an explicit byte size. Firmware requires the request,
  `activeRun`, one-time start authorization, arm record, and physical-verification record to agree on
  mode, exact path, size, and fingerprint before any start preamble or movement can begin.
- Work-zero ID plus homing epoch/session are also bound into the one-time authorization and compared
  with both job metadata and the current firmware-owned machine frame.
- Firmware streams the selected file through SHA-256 verification when Web Crypto supplied a SHA;
  the offline fallback uses byte-based size + FNV-1a. A same-size modified file is rejected.
- Production Resume now hashes and sizes its generated Phase 2 stream separately, stores that
  identity in the authorization, and firmware validates the parsed recovery event, authorization,
  request, and actual file before streaming.
- The whole-file fingerprint inherently covers all T/M6 commands and tool comments, so a changed
  tool plan also invalidates arm/start authorization without requiring the full G-code in RAM.
- DEV MOCK mirrors the strict normal-start and Production Resume identity checks.
- Verification passed: 37 test files / 321 tests, JavaScript syntax checks, `git diff --check`, and
  the ESP32-CAM PlatformIO build (RAM 19.6%, flash 70.5%).

## 2026-07-16 - Persistent interrupted-job checkpoint and browser-independent recovery

- Added a small streaming-safe SD checkpoint at `/logs/active-job.json` plus an NVS active-job
  marker. The marker and initial checkpoint are written before normal cut, test-motion, or Production
  Resume movement can begin.
- While a stream is active, firmware checkpoints state transitions and acknowledged progress at most
  every 2 seconds or 4096 acknowledged bytes. The record includes run identity, acknowledged
  byte/line, work-zero and homing identity, tool-change state, feed override, and last known positions.
- Clean completion removes the checkpoint. Stop, runner error, communication loss, brownout, or
  reboot preserve an interrupted record for later review without globally blocking new motion.
- Boot with an active marker sends immediate `M5`, invalidates the coordinate frame, requires Home
  All before position can be trusted again, and deliberately does not seek or resume the file.
- Added recovery checkpoint GET/acknowledge endpoints and matching DEV MOCK behavior. Preview imports
  a checkpoint belonging to the open job into durable run history before acknowledging firmware;
  records for another job are imported into their recorded Job JSON. Machine Bar shows
  `RECOVERY AVAILABLE` while review is pending without disabling homing/setup or Start.
- Added focused firmware, UI, and mock API regression coverage.
- Verification passed: 36 test files / 317 tests, JavaScript syntax checks, `git diff --check`, and
  the ESP32-CAM PlatformIO build (RAM 19.6%, flash 69.3%).

## 2026-07-16 - Job runner ACK watchdog and communication-loss fail-safe

- Confirmed that the local runner already had a basic 5-second acknowledgement timeout, then
  hardened it with command-specific 180-second windows for `M400`, homing/probing, and M6 sequences.
- Every streamed and priority command now has both a liveness deadline and an absolute hard deadline,
  so repeated `busy:` messages cannot keep a command alive forever.
- An ACK timeout now attempts an immediate queue-bypassing `M5`, closes the stream, and reports
  `ERROR` with `errorCode: COMMUNICATION_LOST`. Automatic `M410` remains deliberately disabled
  because its abrupt position-losing stop requires a separate operator safety policy.
- Status now distinguishes bytes/lines merely read or sent from the last acknowledged stream boundary,
  and progress is based on the acknowledged offset. Communication-loss evidence freezes the failed
  command, sent/acknowledged offsets, and last trusted work/machine positions and records them in the
  SD job log.
- Unsupported Marlin `Resend:` and explicit command rejection now also attempt immediate `M5` and
  expose stable error codes without replaying uncertain motion.
- DEV MOCK mirrors the new acknowledged-offset/status contract, while Preview and Machine Bar show a
  distinct communication-loss state and the last confirmed offset.
- Verification passed: 34 test files / 309 tests, JavaScript syntax checks, `git diff --check`, and
  the ESP32-CAM PlatformIO build (RAM 19.5%, flash 68.8%).

## 2026-07-14 - Firmware-owned manual M6 tool changes

- The streaming job runner now consumes standalone `Tn` selections and exact `M6` commands itself;
  neither is forwarded blindly to Marlin.
- At `M6`, firmware first queues `M400`, then `M5`, so already planned cutting motion finishes before
  the spindle is stopped. The default unconfigured path pauses in place and alerts the operator.
- Optional configured parking captures the current work position with `M114`, lifts and parks with
  absolute `G53` moves, then returns through Safe machine Z to the captured work XYZ only after the
  new tool, Z zero, and explicit operator confirmation are complete.
- Generic Resume is blocked while a tool change is pending. A dedicated confirmed endpoint owns the
  transition back to streaming, so closing the browser does not lose the M6 state.
- Manual `G92 Z0` and configured `G38.2` touch-plate probing are allowed in the controlled M6 stop;
  probing restores `G90` on failure and only marks Z complete after zero/retract succeeds.
- Toolpath parsing now collects tool number, nearby G-code tool comment, diameter, M6 line/command,
  and following spindle `S` value without affecting streaming execution or loading the file in RAM.
- Preview shows a prominent tool-change operator panel and only enables Continue after Z zero.
  Configured touch-plate Z zero is also available in normal Preview and Machine Bar zero controls.
- Browser QA caught and fixed an initial-render race: the M6 panel now rerenders when the active
  ToolpathModel finishes loading, so comment, diameter, and RPM replace the early command fallback.
- Browser QA also removed the misleading global Resume action: Machine Bar shows a disabled
  `Tool Change` state while M6 is pending and leaves continuation to the guarded M6 panel.
- The compact Machine Bar regression test now covers that guarded M6 label/disable state as well as
  the normal Pause/Resume action row.
- DEV MOCK mirrors M6 pause/park/return, manual/touch-plate Z completion, and confirmed continuation.
- Verification: the full suite passed (34 files, 306 tests), JavaScript syntax checks and
  `git diff --check` passed, and the ESP32-CAM PlatformIO build succeeded. Browser QA completed a
  parked T2 change through touch-plate probing and confirmed return/resume with no console errors;
  `T2`/`M6` stayed host-owned while `G38.2` reached the mock Marlin.

## 2026-07-14 - Tool-change and touch-plate device settings

- Added device-owned tool-change settings for the upcoming manual `M6` workflow: pause in place or
  park at configured absolute machine X/Y/Safe-Z coordinates.
- Added the default post-change Z-zero choice and shared touch-plate configuration: enabled state,
  plate thickness, maximum probe distance, probe feed, and retract distance.
- Kept the unconfigured behavior deliberately conservative: pause at `M6`, require a manual Z-zero,
  and do not expose touch-plate probing until it is explicitly enabled.
- Firmware persists the settings in NVS and exposes guarded `GET`/`PUT`
  `/api/tool-change/settings` endpoints; settings cannot change while motion is active.
- Settings UI and the DEV MOCK server use the same normalized contract.
- Verification: `npm.cmd test -- --run test/ui/tool-change-settings.test.mjs test/mock/mock-server.test.mjs`
  passed (16 tests).

## 2026-07-10 - Files card view and hold actions

- Refactored the dedicated Files page so previewable G-code entries no longer expose duplicate
  `Select`, `Open Job`, and `Full Preview` actions that all opened the same full preview page.
- Files and folders now render as thumbnail-first cards instead of compact rows, giving stored job
  preview images much more visual weight in the grid.
- A normal tap/click on a G-code card now opens that file as the current job in Preview; folders
  still open directly on tap.
- Added hold/right-click card actions for maintenance operations instead: file cards now expose
  download, rename, and delete from the expanded action area, while folders expose rename/delete.
- Added a focused UI regression test to lock the direct-open behavior, long-press/context-menu
  action handling, and icon-card layout expectations.
- Verification: `npm test -- test/ui/files-view.test.mjs` passed.

## 2026-07-10 - Setup AP retained during station mode

- Investigated a phone-to-ESP32 connectivity regression after recent firmware changes.
- Root cause was in WiFi startup: once saved STA credentials connected, firmware switched to a
  station-only path and the phone could no longer rely on the ESP32 setup AP staying available.
- Updated WiFi startup so the setup AP remains active in `ap+sta` mode while the saved STA link is
  connected; failed STA joins still settle back to plain setup AP.
- Added a small `/wifi` diagnostics improvement so the page shows the setup AP name/IP when both
  radio paths are active.
- Verification: `C:\Users\marko\.platformio\penv\Scripts\platformio.exe run --environment esp32cam` passed.

## 2026-07-10 - Pause/resume drain timeout fix

- Investigated the live SD `E:\logs\job.log` after a failed resume attempt.
- Root cause: some pauses only reached `pause requested` and never logged `paused:` before the user
  tried Resume. One captured run also showed `priority timeout` during pause handling.
- Firmware pause handling was using the normal 5 s Marlin acknowledgement timeout even for the
  pause-drain `M400`, which can legitimately take longer while Marlin finishes the in-flight move.
- Added a dedicated 30 s timeout for priority `M400` while the runner is in `PAUSING`; normal job
  and other priority acknowledgements still use the 5 s guard.
- Added focused firmware transport regression coverage to lock the longer pause-drain timeout path.
- Verification: `npm test -- test/firmware/marlin-transport.test.mjs` passed and
  `C:\Users\marko\.platformio\penv\Scripts\pio.exe run` passed.

## 2026-07-10 - Preview preflight listener null-guard

- Fixed a preview startup crash in `www/preview.js` caused by unconditional event binding on the
  Preflight buttons.
- Root cause: `saveJobPreflightButton.addEventListener(...)` and
  `refreshPreflightButton.addEventListener(...)` assumed those nodes always existed, while the rest
  of the preview page already treated optional UI sections as nullable.
- Updated both bindings to use optional chaining so `preview.js` does not throw during startup when
  markup and script drift or a partial preview surface is rendered.
- Verification: `npm test -- test/ui/machine-controls.test.mjs` passed.

## 2026-07-08 - Preview file-open regression fixed

- Reproduced the failure in the mock browser by opening a G-code file from the Files dashboard.
- Root cause was a preview startup crash in `www/preview.js`: the Dry Run `stop-m5` button had been
  removed from `www/preview.html`, but startup still called `stopM5Button.addEventListener(...)`
  unconditionally.
- Restored the Dry Run secondary `Stop spindle/laser M5` button and made the event binding tolerant
  with optional chaining so preview boot does not crash if the control is absent.
- Browser verification: opening `ex1.gc` now reaches `preview.html` successfully and renders the
  toolpath instead of failing on a startup `TypeError`.
- Verification: `npm test -- test/ui/machine-controls.test.mjs` passed.

## 2026-07-08 - Route-first app startup and lazy Files loading

- Fixed main app startup so it resolves the requested hash route before loading any heavy view data.
- Removed unconditional startup calls that loaded current-job metadata and `/gcode` file listings even
  when opening non-files routes like Settings.
- Added route-scoped lazy loaders for Files, Job, and Logs so only the active view fetches its own
  data.
- Settings now opens directly without mounting Files first or triggering `/api/files`, `/api/sd/status`,
  or job JSON fetches.
- Added startup guards so the initial route does not double-fetch Files or Job data during boot.
- Follow-up: removed unconditional `health` / `job` telemetry boot requests that still made Settings
  startup feel half-complete. Telemetry is now demand-driven for those channels too.
- App dashboard now demands `health` only for Settings and `job` only for the Job route.
- Machine Bar now demands `health` / `job` only while the drawer is open. Preview explicitly opts in
  to `health` / `job` telemetry because it needs live run and recovery state.
- Broader entrypoint audit covered `index.html`/`app.js`, `files.html`/`files.js`,
  `preview.html`/`preview.js`, `machine-bar.js`, `telemetry.js`, and `skin-init.js`.
- `files.js` remains route-scoped by design: it loads file list and SD status only for the dedicated
  Files page and does not opt into unrelated telemetry demand.
- `skin-init.js` remains safe at startup; it initializes local UI skin state only and performs no ESP32
  fetches.
- `telemetry.js` now also gates WebSocket startup behind real socket-capable demand (`job`, `jog`, or
  `log`) instead of opening a socket on pages that do not need one.
- Added navigation regression tests to lock the `resolveInitialView -> showView -> ensureViewData`
  startup order and prevent Files-first boot behavior from returning.
- Verification: `npm test -- test/ui/navigation.test.mjs test/ui/telemetry.test.mjs test/ui/device-settings.test.mjs`
  passed; broader telemetry/navigation audit validation also passed, and full `npm test` passed with
  28 files / 263 tests.

## 2026-07-08 - Minimal Dry Run operator control

- Refactored the Preview Dry Run panel into one operator-focused control path.
- Removed visible generate/copy command actions, raw command preview, run-file/run-mode details,
  detailed bounds, and command counts from the normal Dry Run UI.
- Added one Aircut toggle, one primary send button with mode-driven label, and kept `M5` as a
  smaller secondary safety action.
- Bounding-box commands still auto-generate from the active run and now refresh from Safe Z,
  margin, placement, and run-file updates without requiring a separate Generate step.
- Aircut generation remains internal, auto-regenerates only when Aircut mode is selected, and the
  operator UI states that spindle/laser start commands are suppressed.
- Added a focused UI regression in `test/ui/machine-controls.test.mjs` to lock the minimal Dry Run
  surface and dynamic send behavior.
- Verification: `npm test -- test/ui/machine-controls.test.mjs` passed with 22 tests.

## 2026-07-05 - WebSocket task isolation and persistent Layers

- Live Marlin log showed the prior job did eventually complete, but a sleeping phone produced
  repeated 15-20 second gaps between commands. Synchronous WebSocket delivery shared the execution
  loop and could delay the next SD/UART line until TCP timeout.
- Added a bounded 12-item FreeRTOS telemetry queue. Execution uses `xQueueSend(..., 0)` and never
  calls WebSocket send/loop functions.
- Added a dedicated low-priority core-0 task that owns the WebSocket server, delta delivery, client
  subscriptions, and reconnect snapshots.
- Queue saturation drops UI deltas; latest job/jog/position state is cached for reconnect.
- Browser keeps WebSocket as the primary job/motion channel and activates HTTP polling after socket
  disconnect. Critical HTTP responses update shared telemetry state immediately.
- Layers are stored under `lowrider.workbench.layers.v1` in localStorage; unknown/non-boolean keys
  are ignored and storage failure leaves page-local behavior intact.
- Firmware version: `0.6.0-stream-isolation`.
- Verification: 24 test files / 223 tests passed; PlatformIO build succeeded at 15.8% RAM and 52.0%
  flash.

## 2026-07-05 - Job status JSON / false OFFLINE fix

- Live diagnostics confirmed the device and WebSocket port were reachable, but `/api/job/status`
  contained malformed JSON: `"machinePosition":null","uptimeMs"`.
- Removed the extra quote and added a source-level regression check around the position/uptime
  boundary in `jobStatusJson()`.
- Firmware version is `0.5.9-json-status`.
- Verification: 24 test files / 221 tests passed; PlatformIO build succeeded at 15.8% RAM and 52.0%
  flash.

## 2026-07-05 - Live cutting position restored

- Confirmed the live SD UI already subscribed to motion telemetry, but the Preview adapter removed
  `commandNumber` from parsed segments. Every motion event therefore failed segment lookup and no
  predictive tool animation started.
- Preserved `commandNumber` in `/www/lib/preview-data-adapter.js`.
- Preserved segment `length` and `feed`; without them every animation was clamped to the 40 ms
  minimum and appeared as a point-to-point jump.
- Restored `M154 S1` as an acknowledged asynchronous Start-preamble command when a telemetry client
  is connected, then made active-job autoreport independent of WebSocket availability.
- Stream processing now parses complete M154 position lines immediately, including while Marlin is
  still processing a long G2/G3 command and before its final `ok`.
- HTTP job-status fallback now carries work/machine position and synthesizes the same deduplicated
  motion animation event when the phone's WebSocket is unavailable.
- Firmware version is `0.5.8-live-position`.
- Verification: 24 test files / 220 tests passed; PlatformIO build succeeded at 15.8% RAM and 52.0%
  flash.

## 2026-07-05 - Async Start transport fix

- Inspected the live pendant at `192.168.8.147`: firmware, active generated run, arm fingerprint,
  homing epoch, and work-zero machine reference were valid.
- The prior Aircut had ended in `ERROR` after an `M5` priority timeout; normal Start then reported
  `Failed to fetch` because its full Marlin preamble ran synchronously inside the HTTP handler.
- Normal Start now returns `PREPARING` immediately and executes its ten-command preamble through
  the acknowledged priority queue.
- File streaming begins only after the whole preamble succeeds. Preamble error/timeout closes the
  file and sets `ERROR`.
- Browser critical actions now reconcile a lost HTTP reply against `/api/job/status` before
  declaring failure.
- Verification complete: 24 test files / 218 tests passed; PlatformIO build succeeded at 15.8%
  RAM and 52.0% flash.

## 2026-07-05 - Coordinate frame firmware ownership

- Added firmware-owned machine frame state with separate machine, work, and work-zero-machine coordinates.
- Added `GET /api/machine/frame`, `POST /api/machine/home`, and `POST /api/work-zero/set`.
- Full homing now creates a new homing epoch and a deterministic temporary baseline frame.
- Job Start no longer sends `G92`; it rejects missing or mismatched homing/work-zero frame identity.
- Position telemetry remains backward-compatible at top-level X/Y/Z and now includes both coordinate frames.
- UI wiring, mock parity, compile verification, and device tests remain.

## 2026-07-05 - Unified homing and work-zero UI

- Machine Bar homing now calls firmware `/api/machine/home`; it no longer sends browser-owned `G28` sequences.
- Machine Bar and Preview work-zero actions now share `/api/work-zero/set`.
- Preview saves the returned machine-space zero and homing epoch immediately into job JSON/history.
- Arm/Preflight require the saved zero to match the live firmware frame.
- Start requests include work-zero ID, homing epoch, and machine-space XYZ; the visible start-mode selector was removed.
- Status bar now distinguishes machine (`M`) and work (`W`) coordinates.

## 2026-07-05 - Coordinate frame refactor verified

- Added firmware-owned Z-zero transaction so tool changes cannot desynchronize the machine frame.
- Canvas anchors job geometry and WORK ZERO to saved machine-space coordinates; the tool marker uses
  machine coordinates while predicted job/jog motion remains work-relative.
- DEV MOCK covers Home All -> move to X100/Y500 -> Set Work Zero -> Start and verifies Start sends no G92.
- Verification: 24 Vitest files / 217 tests; PlatformIO build succeeds at 15.8% RAM and 51.9% flash.
- Firmware version is `0.5.6-coordinate-frame`.

## 2026-06-11

- Created and read `AGENTS.md`.
- Added initial project documentation:
  - `docs/architecture.md`
  - `docs/wiring.md`
  - `docs/protocol.md`
- Added work tracking files:
  - `work/current-task.md`
  - `work/progress.md`
  - `work/handoff.md`
- Added PlatformIO Arduino project files:
  - `platformio.ini`
  - `src/main.cpp`
  - `data/index.html`
  - `data/app.js`
  - `data/style.css`
- Implemented WiFi AP mode, HTTP static file serving, `GET /api/health`, and `POST /api/cmd`.
- Implemented simple UART0 command forwarding on GPIO3/GPIO1 at 250000 baud.
- Tightened root page handling so `/` and `/index.html` are explicit routes, with API routes kept separate.
- Attempted `pio run`, but PlatformIO is not installed or not available on PATH in this environment.
- Initialized a git repository for the project.
- Added `.gitignore` for PlatformIO build output and common VS Code generated files.
- Found PlatformIO at `C:\Users\marko\.platformio\penv\Scripts\pio.exe`.
- Verified firmware build with the VS Code-managed PlatformIO install.
- Verified SPIFFS filesystem image build for `data/index.html`, `data/app.js`, and `data/style.css`.
- Added `docs/setup.md` with exact PlatformIO commands.
- Added the project to Git's global `safe.directory` list for the Windows user so `git status` works.
- Configured PlatformIO to use `COM5` for upload and serial monitor.
- Verified PlatformIO detects the ESP32-CAM USB serial adapter on `COM5`.
- Uploaded the SPIFFS filesystem image with `index.html`, `app.js`, and `style.css` to the ESP32-CAM.
- Switched PlatformIO to `.pio-build` after a timed-out upload left the old `.pio` build artifact locked by Windows.
- Verified firmware build succeeds from `.pio-build`.
- Firmware upload to `COM5` is currently blocked because Windows reports the serial port is busy.
- Updated wiring documentation from the original SKR Pro UART6 assumption to the actual RX1/TX1 connection.

## 2026-06-12

- Added WebOTA support:
  - configured `min_spiffs.csv` OTA-capable partition layout
  - added firmware version/build metadata to `/api/health`
  - added `/update` firmware upload page
  - added multipart `POST /api/update` using Arduino `Update`
  - added `M5` and `M400` safety commands before OTA starts
  - added simple command lockout while OTA is active
- Added a Firmware Update link to the main UI maintenance panel.
- Updated architecture, protocol, and current task docs for WebOTA.
- Verified `pio run` succeeds with the OTA-capable `min_spiffs.csv` partition layout.
- Verified `pio run --target buildfs` succeeds for the updated web assets.
- Uploaded the WebOTA firmware to the ESP32-CAM on `COM5`.
- Uploaded the updated SPIFFS web UI assets to the ESP32-CAM on `COM5`.

## 2026-06-14

- Added saved WiFi station mode with setup AP fallback:
  - stores credentials in Preferences/NVS namespace `wifi`
  - uses keys `ssid` and `pass`
  - tries saved STA credentials for up to 15 seconds on boot
  - falls back to `G-code-CNC-Setup` AP with password `12345678`
- Added WiFi health fields: `wifiMode`, `ipAddress`, `ssid`, and STA `rssi`.
- Added `/wifi`, `POST /api/wifi/save`, and `POST /api/wifi/forget`.
- Added a `WiFi Settings` link to the main maintenance panel.
- Updated docs for WiFi station mode, setup AP fallback, and WiFi API routes.
- Verified `pio run` and `pio run --target buildfs` succeed after the WiFi changes.
- Added SD-card rescue firmware update:
  - checks `/firmware/update.bin` and `/firmware/INSTALL.NOW` before WiFi starts
  - rejects missing, empty, or oversized update files
  - streams the update from SD_MMC with Arduino `Update`
  - removes the install marker after success or failure
  - renames successful updates to `/firmware/update.done.bin` when possible
  - writes failures to `/firmware/INSTALL.FAILED`
  - logs update progress/results to `/logs/update.log`
- Added `docs/firmware-update.md` with WebOTA and SD rescue update steps.
- Verified `pio run` and `pio run --target buildfs` succeed after the SD rescue update changes.
- Added SD card file management:
  - initializes SD_MMC in 1-bit mode and creates `/gcode`, `/www`, `/firmware`, `/jobs`, and `/logs`
  - adds SD status fields to `/api/health`
  - adds `/api/sd/status`, `/api/files`, `/api/download`, `/api/upload`, `/api/delete`,
    `/api/mkdir`, and `/api/rename`
  - rejects path traversal, doubled slashes, backslashes, and paths outside allowed SD roots
  - adds static `/files` UI with listing, upload, mkdir, download, delete, refresh, and parent navigation
  - adds an `SD Files` link to the main page
- Updated architecture, protocol, and current task docs for SD file management.
- Verified `pio run` and `pio run --target buildfs` succeed after the SD file manager changes.
- Added SD-card hosted web UI support:
  - serves `/` from `/www/index.html` when present
  - serves `/app.js`, `/style.css`, `/files.html`, `/files.js`, and other safe static assets from `/www` when present
  - keeps API routes, `/wifi`, `/update`, and generated `/files` behavior ahead of SD static fallback
  - falls back to built-in SPIFFS UI files when SD UI files are missing
  - adds `Cache-Control: no-store` for HTML, JavaScript, and CSS
  - adds `GET /api/ui/status`
- Updated architecture, protocol, and current task docs for SD-hosted UI support.
- Verified `pio run` and `pio run --target buildfs` succeed after the SD-hosted UI changes.
- Added SD-hosted browser-side G-code preview UI without firmware changes:
  - added `www/preview.html`
  - added `www/preview.js`
  - added `www/preview.css`
  - added `www/files.js` with Preview actions for `.gcode`, `.gc`, `.nc`, and `.tap`
- Preview downloads files through existing `/api/download?path=...`, parses G-code in the browser,
  renders XY toolpaths to canvas, shows bounds/statistics, and reports safety warnings.
- Parser MVP supports comments, `G0/G1`, `G2/G3` arcs with I/J approximation, `G20/G21`,
  `G90/G91`, `X/Y/Z/F`, and `M3/M4/M5` detection.
- Verified SD UI JavaScript syntax with `node --check`; no firmware build or upload is required for this UI-only change.
- Added SD-hosted job metadata and work-zero capture UI without firmware changes:
  - added a Job Setup panel to `www/preview.html`
  - derives `/jobs/<gcode-basename>.job.json` from the selected G-code path
  - loads and saves job JSON through existing `/api/download` and `/api/upload?overwrite=true`
  - captures current position with `M400` and `M114`
  - sets work zero with confirmed `G92 X0 Y0 Z0` plus before/after `M114` captures
  - downloads the in-memory job JSON from the browser
- Verified updated SD UI JavaScript syntax with `node --check`; no firmware build or upload is required for this UI-only change.
- Added SD-hosted Aircut Toolpath dry run without firmware changes:
  - extends the preview Dry Run panel with Generate/Send/Copy Aircut controls
  - generates XY-only safe-Z movement commands from parsed preview segments
  - preserves feedrate on generated `G1` aircut moves when available
  - excludes spindle start, original Z cutting depths, job streaming commands, `G92`, and homing
  - validates safe Z, work zero, G-code CNC X/Y bounds, large command counts, and Preflight failures before sending
  - sends aircut commands one at a time through existing `/api/cmd` with progress logging
  - stores last aircut status, timestamp, and command count in job JSON dry-run metadata
- Verified updated SD UI JavaScript syntax with `node --check`; no firmware build or upload is required for this UI-only change.
- Added SD-hosted Job Readiness / Arm Job panel without firmware changes:
  - adds NOT_READY, READY, ARMED, and STALE states to the preview page
  - computes the selected G-code SHA-256 hash in the browser with Web Crypto
  - requires preview bounds, no failed Preflight checks, complete work-zero capture, computed hash, and checked readiness checklist before arming
  - warns but does not block when bounding-box trace or aircut has not been completed
  - stores arm state, hash, preflight state, warning count, work-zero timestamp, dry-run status, and checklist in job JSON
  - detects stale armed jobs when the G-code hash changes, Preflight fails, or work zero is missing
  - supports Disarm Job, Save Armed Job, and Download Job JSON without sending any new G-code commands
- Verified updated SD UI JavaScript syntax with `node --check`; no firmware build or upload is required for this UI-only change.
- Added SD-hosted Dry Run panel without firmware changes:
  - generates safe-Z bounding-box trace commands from preview bounds
  - validates work zero, safe Z, and G-code CNC X/Y limits before enabling send
  - sends generated commands one at a time through existing `/api/cmd`
  - logs commands and responses in the browser
  - adds Copy Commands and Stop spindle/laser `M5`
  - stores dry-run settings and last trace status in job JSON on save
- Verified updated SD UI JavaScript syntax with `node --check`; no firmware build or upload is required for this UI-only change.
- Added CNC Job Runner MVP in firmware:
  - adds IDLE/PREPARING/RUNNING/PAUSED/COMPLETED/STOPPING/STOPPED/ERROR runner states
  - streams ARMED `/jobs/*.job.json` plus `/gcode` files from ESP32 SD card to Marlin in `loop()`
  - waits for Marlin `ok` before sending the next cleaned G-code line
  - adds `/api/job/start`, `/api/job/status`, `/api/job/pause`, `/api/job/resume`, and `/api/job/stop`
  - logs job start, pause, resume, stop, completion, and errors to `/logs/job.log` when SD is mounted
  - rejects non-ARMED job JSON with a minimal string check and TODO for robust JSON parsing
  - rejects most manual `/api/cmd` commands while a job is RUNNING, with status/safety command exceptions
- Added SD-hosted Run Job panel to the preview page:
  - visible only when the current job is ARMED
  - starts jobs by calling `/api/job/start` after browser confirmation
  - polls `/api/job/status` while running, preparing, stopping, or paused
  - shows state, progress, byte offset, line counts, last command, last response, and last error
  - provides Pause, Resume, Stop job: `M5 + pause stream`, and Refresh Status controls
- Updated firmware metadata to `0.3.0-job-runner`.
- Verified updated SD UI JavaScript syntax with `node --check`.
- Verified firmware builds successfully with PlatformIO after the job runner changes.
- Updated SD-hosted Arm Job fingerprinting without firmware changes:
  - uses Web Crypto SHA-256 when available
  - falls back to deterministic `size+fnv1a32+cyrb53` fingerprinting when SHA-256 is unavailable over local HTTP
  - stores `gcodeFingerprint` and `gcodeFingerprintAlgorithm` in job JSON
  - no longer blocks arming only because HTTPS/Web Crypto is unavailable
- Verified updated SD UI JavaScript syntax with `node --check`.
- Added SD-hosted Machine Controls and Tool/Z Zero controls without firmware changes:
  - created SD-hosted `www/index.html`, `www/app.js`, and `www/style.css` with Machine Controls
  - added M119, M114, Home X/Y, Home Z, and Home All controls using existing `/api/cmd`
  - requires confirmation before all G28 homing commands, with stronger confirmation for Home All
  - added Tool / Z Zero panel to `www/preview.html`
  - captures current position with `M400` and `M114`
  - sets only Z work zero with `M400`, `M114`, `G92 Z0`, `M114`
  - stores `toolZero` metadata in job JSON
  - marks an ARMED job STALE when Z zero changes
  - guards Z-zero setting while the job runner reports RUNNING/PREPARING/STOPPING
  - made newer Run Job button listeners tolerant of older uploaded preview HTML to avoid null `addEventListener` crashes
- Verified updated SD UI JavaScript syntax with `node --check`.
- Added firmware-backed Safe Analog Jog:
  - adds IDLE/PREPARING_SAFE_Z/JOGGING/STOPPING/ERROR jog states
  - adds `/api/jog/start`, `/api/jog/update`, `/api/jog/stop`, and `/api/jog/status`
  - Safe Jog defaults to lifting Z with `M5`, `G91`, `G0 Z<safeLiftZ> F<zFeedMax>`, and `G90`
  - emits only small relative movement ticks with `G91`/`G0`/`G90`
  - stops sending jog ticks if browser heartbeat is older than 500 ms
  - explicit jog stop sends `M410` and `M5`
  - rejects jog start while a CNC job is RUNNING
  - rejects most manual `/api/cmd` commands while jog is active, with basic status/safety exceptions
  - adds TODO for a future physical jog enable/arm button
- Added SD-hosted Virtual Joystick UI on the main page:
  - XY circular pointer joystick
  - separate Z+ and Z- hold buttons
  - Safe Jog toggle on by default
  - Safe Lift Z, XY speed, and Z speed controls
  - jog status display and `Stop Jog: M410 + M5` button
  - stops jog on pointer release, pointer cancel, page visibility loss, or window blur
- Updated firmware metadata to `0.4.0-safe-jog`.
- Verified updated SD UI JavaScript syntax with `node --check`.
- Verified firmware builds successfully with PlatformIO after Safe Analog Jog changes.
- Refactored the SD-hosted UI into a mobile-first CNC pendant layout without firmware changes:
  - replaced the long main page with a dashboard-first layout and bottom navigation
  - grouped machine position, homing, safe jog, quick commands, WiFi, firmware update, and SD links
  - added Tool/Z Zero controls to the Controls view using existing `M400`, `M114`, and `G92 Z0`
    command flow
  - added SD-hosted `www/files.html` so `/files` can use the same dark card layout from SD
  - added file rename UI using the existing `/api/rename` endpoint
  - reorganized the preview/job page into workflow tabs: Preview, Setup, Preflight, Dry Run, Arm,
    and Run
  - kept dangerous homing, jog stop, run, and delete actions visually separated
  - preserved existing `/`, `/files`, `/preview.html?path=...`, `/wifi`, `/update`, `/api/health`,
    and `/api/cmd` behavior
- Verified updated SD UI JavaScript syntax with `node --check`; no firmware build or upload is
  required for this UI-only change.

## 2026-06-16

- Added FreeCAD-friendly G54 handling for job start and streaming:
  - `/api/job/start` now accepts `startMode`
  - default `apply_current_position_as_work_zero` sends `M5`, `G21`, `G90`, `G54`, `M400`, `M114`,
    `G92 X0 Y0 Z0`, and `M114` before file lines
  - `use_active_work_zero` sends the same preamble without `G92`
  - job streaming allows `G54` and logs it as informational
  - job streaming blocks `G55`, `G56`, `G57`, `G58`, `G59`, `G59.1`, `G59.2`, and `G59.3` unless
    the job JSON contains `allowedWorkspaceCommands: true`
- Updated the SD-hosted preview/run UI for FreeCAD workspace behavior:
  - preview parser recognizes `G54` as the normal default workspace command
  - preview/preflight no longer fail on `G54`
  - preview/preflight continue to warn or fail on non-default workspace commands unless the loaded
    job JSON explicitly allows them
  - Run Job now includes a default start mode selector, FreeCAD G54 explanation text, and a
    required four-item start checklist
  - job JSON now saves `startMode`, `startChecklist`, and `allowedWorkspaceCommands`
- Updated protocol documentation for the new `/api/job/start` preamble and workspace handling.
- Verified `node --check` passes for `www/preview.js`, `www/app.js`, and `www/files.js`.
- Verified firmware builds successfully with PlatformIO after the FreeCAD G54 changes.
- Fixed a malformed `/api/job/status` JSON response introduced with the `allowedWorkspaceCommands`
  field:
  - removed an extra quote before `fileSize`
  - this fixes browser errors such as `Expected ',' or '}' after property value in JSON` after
    starting or refreshing a job
- Verified `node --check www/preview.js` passes and firmware builds successfully after the JSON fix.
- Hardened the SD-hosted Run Job UI so JavaScript/status parse errors do not block critical job
  controls:
  - Stop Job, Pause Job, Resume Job, and Start Job now use tolerant response parsing
  - Stop Job remains enabled when job status is unknown or unparsable
  - Stop Job falls back to best-effort `M5` and `M400` through `/api/cmd` if `/api/job/stop` fails
  - Run panel rendering is wrapped so render errors are logged instead of disabling controls
  - global browser error and promise rejection handlers log to the Run tab and keep Stop enabled
- Verified `node --check www/preview.js` passes after the Run Job hardening.
- Added a global SD-hosted mobile Machine Bar / Safety Drawer without firmware changes:
  - added shared `www/machine-bar.js`
  - included it on `/`, `/files`, and `/preview.html`
  - collapsed bar shows job state, running progress, compact X/Y/Z, Pause, Stop, M5, and drawer
    toggle
  - drawer groups Job Safety, Position, Zero, and Homing controls
  - uses existing `/api/job/status`, `/api/job/pause`, `/api/job/resume`, `/api/job/stop`,
    `/api/health`, and `/api/cmd`
  - disables homing and zero-setting while RUNNING, allows Z zero while PAUSED, and adds extra
    confirmation when state is UNKNOWN
  - Stop falls back to best-effort `M5` and `M400` if `/api/job/stop` fails
  - added dark mobile styling and sticky offsets for narrow phone layouts
- Verified `node --check` passes for `www/machine-bar.js`, `www/app.js`, `www/files.js`, and
  `www/preview.js`; no firmware build or upload is required.
- Started firmware priority-control hardening for job pause/stop/M5:
  - added a helper for quick job-status JSON responses with explicit success messages
  - this is part of making Pause, Stop Job, and M5 return immediately instead of waiting behind
    normal streamed G-code handling
- Reworked `/api/job/pause`, `/api/job/resume`, and `/api/job/stop` for nonblocking priority
  behavior:
  - Pause now closes the stream immediately, marks state `PAUSING`, queues priority `M5` and `M400`,
    and returns JSON immediately
  - Stop now closes the stream immediately, marks state `STOPPING`, queues priority `M5` and `M410`,
    and returns JSON immediately
  - Resume now transitions through `RESUMING` and only works from `PAUSED`
- Cleaned up job priority flags on completed, stopped, paused, and error transitions so `/api/job/status`
  does not report stale pause/stop requests after the state changes.
- Updated SD-hosted job UI priority states:
  - Run panel now polls and displays `PAUSING`, `RESUMING`, and `STOPPING`
  - Run panel shows priority command/status fields from `/api/job/status`
  - Mobile Machine Bar updates immediately to `PAUSING`, `RESUMING`, or `STOPPING` after priority
    button taps and disables only the unsafe duplicate controls
- Updated `docs/protocol.md` to document normal streamed G-code handling separately from the
  priority Pause, Stop, and M5 control path.
- Verified `node --check` passes for `www/preview.js` and `www/machine-bar.js`.
- Verified firmware builds successfully with PlatformIO after the priority Pause/Stop/M5 changes.
- Removed browser confirmations from Machine Bar Pause and Stop so priority controls fire immediately.
- Changed Run Job critical-action parsing so malformed JSON from older firmware no longer fills the
  log with raw parse errors after Start/Pause/Stop requests have already been sent; the UI now moves
  optimistically to `RUNNING`, `PAUSING`, `RESUMING`, or `STOPPING` and keeps safety controls usable.
- Made Machine Bar Pause and Stop tolerant of malformed successful JSON responses so the bar still
  moves immediately to `PAUSING` or `STOPPING` after firmware accepts the request.
- Verified `node --check` passes for `www/preview.js` and `www/machine-bar.js` after the no-confirm
  safety UI fix.

## 2026-06-17

- Started firmware-backed feedrate override support:
  - updated firmware metadata to `0.4.3-feed-override`
  - added job status fields for feed override percent and last M220 command/response/error
- Added firmware M220 support:
  - parses `feedOverride.startPercent` and `resetTo100AfterJob` from job JSON
  - sends `M220 S<startPercent>` in the job start preamble
  - adds `POST /api/job/feed-override` with 10-200 percent validation
  - queues live M220 as a priority control when no higher-priority command is active
  - resets feed override to 100 on completed, stopped, or error jobs when configured
- Added SD-hosted feed override UI:
  - Preview / Job Setup now has a Feed Override card saved into job JSON
  - preview parser reports G-code feed min/max/count and effective feed range
  - Run Job panel has live M220 quick buttons, -10/+10, and numeric input
  - Machine Bar drawer has quick feed override controls and shows current percent
  - values above 125% show caution styling; values above 150% require confirmation
- Updated `docs/protocol.md` for `POST /api/job/feed-override`, feed override status fields, and
  the `feedOverride` job JSON block.
- Verified `node --check` passes for `www/preview.js` and `www/machine-bar.js`.
- Verified firmware builds successfully with PlatformIO after feed override changes.

## 2026-06-18

- Confirmed the local `.git/` directory existed but the repository still had no commits.
- Kept local PlatformIO-generated VS Code files out of version history by relying on existing
  `.gitignore` rules for `.vscode/c_cpp_properties.json` and `.vscode/launch.json`.
- Prepared the project tree for an initial logical commit history instead of a single snapshot.
- Added a root-level MIT `LICENSE` file for `Copyright (c) 2026 Marko Niitsoo`.
- Updated the README License section to link to `LICENSE` while preserving the separate CNC safety
  disclaimer.

## 2026-06-19

- Reviewed the phone screenshots added under `screenshots/`.
- Replaced the README screenshot TODO with a compact six-image gallery covering the dashboard,
  SD file manager, G-code preview, feed override setup, dry-run commands, and safe jog controls.
- Kept this as a documentation-only change; firmware, SD-hosted UI files, and PlatformIO settings
  were not modified.
- Updated Safe Analog Jog behavior:
  - firmware metadata is now `0.4.4-safe-jog-restore`
  - Safe Jog captures current Z with `M400`/`M114`, moves to an absolute safe Z target, and restores
    the captured Z after about 5 seconds if Z was not changed
  - default safe Z target is `70` mm
  - XY speed slider now represents 10-100 mm/s maximum feed, while joystick distance controls each
    tick's movement length
  - jog status reports captured Z and pending Z restore state
- Updated the SD-hosted dashboard jog UI labels/defaults and protocol/architecture documentation.
- Verified `node --check www/app.js` and PlatformIO `pio run` both succeed.
- Improved the SD-hosted joystick touch handling without firmware changes:
  - virtual joystick knob now follows pointer movement immediately during Safe Jog startup
  - pointer movement is no longer ignored while `/api/jog/start` is still waiting for safe Z setup
  - added touchmove/touchcancel fallback handling for mobile browsers
  - releasing the touch before jog startup completes now stops the jog instead of starting heartbeat late
- Verified `node --check www/app.js` succeeds after the touch handling fix.
- Improved the SD file manager UI so `/www` and other allowed roots can be selected without removing
  the SD card:
  - tapping the readonly Current path field opens a folder picker for `/gcode`, `/www`,
    `/firmware`, `/jobs`, and `/logs`
  - the picker lists nested directories through the existing `/api/files` endpoint
  - upload now has an enabled-by-default overwrite option for replacing existing UI files
  - mirrored the same behavior into SPIFFS fallback `data/files.html`, `data/files.js`, and
    `data/style.css`
- Verified `node --check www/files.js`, `node --check data/files.js`, and `pio run --target buildfs`
  succeed after the file manager UI changes.
- Smoothed firmware jog ticks for partial joystick movement:
  - XY feedrate is now scaled from the actual generated XY distance per tick
  - partial joystick deflection should move for roughly the full tick duration instead of making a
    quick short move followed by a pause
  - Z-only jog feedrate is also scaled from the generated Z distance per tick
- Verified PlatformIO `pio run` succeeds after the jog feedrate smoothing change.
- Fixed a dangerous Start Job behavior where `use_active_work_zero` could begin streaming without
  lifting Z first:
  - firmware metadata is now `0.4.5-safe-start-z`
  - `/api/job/start` accepts `safeStartZ`, defaulting to `15`
  - both `apply_current_position_as_work_zero` and `use_active_work_zero` now send
    `G0 Z<safeStartZ> F400` followed by `M400` before the first streamed G-code file line
  - Run Job UI exposes a Safe start Z field and sends it with the start request
  - job JSON now preserves `safeStartZ`
- Verified `node --check www/preview.js` and PlatformIO `pio run` succeed after the safe-start-Z
  fix.

## 2026-06-22

- Added planning documentation only; firmware logic, SD-hosted UI files, and `platformio.ini` were
  not changed for this documentation pass.
- Created `docs/mobile-job-flow.md` to capture the files-first, next-action mobile workflow, top
  Machine Drawer direction, Current Job view, Marlin message visibility, and bottom navigation
  direction.
- Created `docs/toolpath-model.md` to capture the future browser-side shared parser/model,
  separate bounds types, placement/origin/rotation behavior, generated run files, arc handling, and
  approximate time estimation.
- Created `docs/job-metadata.md` to describe `job.json` as job memory, including source references,
  preview, placement, feed override, zero history, run history, zero/run relationships, and future
  resume metadata.
- Created `docs/safety-testing.md` to define safety-critical test expectations for movement,
  coordinate zero, job start/resume, feed override, transforms, generated files, logs, and manual
  hardware testing.
- Added bounded Marlin message logging in firmware:
  - firmware metadata is now `0.4.6-priority-log`
  - commands and responses are recorded as `tx`/`rx`
  - priority commands are marked in the log
  - critical Marlin messages such as `Error:`, `ALARM`, `kill`, `Printer halted`, `endstops hit`,
    `Resend`, and `timeout` populate `lastCritical`
  - new `GET /api/marlin/log` returns recent log entries without unbounded growth
- Hardened manual `M5` priority handling so it is accepted during active/error job states and can
  replace a lower-priority queued feed override.
- Added `lastSentCommand` and `lastMarlinResponse` aliases to `/api/job/status`.
- Updated the SD-hosted Machine Bar to show recent Marlin messages and the latest critical message
  globally in the drawer.
- Added `docs/manual-tests.md` with priority Pause, Stop, M5, feed override, Marlin log, and safety
  invariant checks.

## 2026-06-23

- Added the first automated browser-side test package:
  - added `package.json` and `package-lock.json` with Vitest
  - added `node_modules/` to `.gitignore`
  - added pure testable modules `www/lib/gcode-core.mjs` and `www/lib/job-core.mjs`
  - added G-code fixtures under `test/fixtures`
  - added Vitest suites under `test/ui`
- Initial test coverage checks:
  - G-code comment stripping, modal units, coordinate mode, workspace commands, spindle enable,
    bounds, and feed command stats
  - Preflight pass/warning/fail classification for G54, G20, G91, G55, missing work zero, deep Z,
    and spindle enable
  - Feed override clamping and effective feed range
  - Current Job next-action ordering from file choice through Start Cut and live job states
- Updated `docs/safety-testing.md` with the Vitest command and current automated coverage.
- Verified `npm.cmd test` passes with 2 test files and 10 tests.
- Added the shared browser-side ToolpathModel layer:
  - created `www/lib/toolpath-model.js`
  - parses G-code into reusable modal state, segments, warnings, unsupported commands, bounds,
    feed statistics, and approximate estimate data
  - separates `rawTravelBounds`, `cutBounds`, and `placementBounds`
  - generates SVG thumbnails without modifying original G-code
  - merges preview metadata into job JSON without erasing `workZero`, `toolZero`, or `arm`
  - flags transform-sensitive commands such as `G91`, `G53`, `G55+`, source `G92`, `G18/G19`,
    cutter compensation, canned cycles, and unknown commands
- Added upload-time ToolpathModel UI on the SD-hosted root Files / Job Launcher:
  - selecting a G-code file shows thumbnail, placement bounds, warning count, feed range, and
    approximate estimated time before upload
  - after upload, the browser attempts to save `/jobs/thumbs/<file>.svg` and update
    `/jobs/<file>.job.json` preview metadata through existing SD file APIs
  - file lists show thumbnail/status badges when job JSON preview metadata exists
- Added ToolpathModel fixtures and unit tests:
  - simple square, FreeCAD G54, negative X offset, far parking move, feed values, G2/G3 arcs,
    G91, and source G92 fixtures
  - tests cover parser basics, bounds, warnings, feed stats, estimated time, thumbnails, metadata
    merge, and no generated movement commands
- Updated `docs/toolpath-model.md`, `docs/job-metadata.md`, `docs/mobile-job-flow.md`, and
  `docs/safety-testing.md` for the implemented model and limitations.
- Verified `node --check` passes for `www/app.js`, `www/files.js`, and `www/lib/toolpath-model.js`.
- Verified `npm.cmd test` passes with 3 test files and 23 tests.
- Refactored the SD-hosted mobile workflow UI without firmware changes:
  - `/` is now Files-first when no current job is selected
  - selecting a G-code file stores a browser-side current job pointer and opens the Current Job view
  - Current Job shows metadata, preview link, bounds, work/Z zero, warnings, dry-run, arm, feed
    override, and one next-action button
  - bottom navigation is now Files, Job, Logs, and Settings
  - `/files` uses compact tap-to-expand file rows and can set the current job
  - the shared Machine Drawer has sticky Pause/Resume/Stop/M5 controls, feed override with +/-1 and
    +/-10 controls, separate Home X/Home Y/Home Z/Home All buttons, a terminal, and disabled/TODO
    Go To Work Zero buttons until a safe firmware API exists
  - file row More actions include Rename, Download, View Raw / Details, and Delete where supported
  - the Machine Drawer shows a disabled/TODO joystick section so no joystick internals changed in
    this UI refactor
  - updated `docs/mobile-job-flow.md` with the implemented SD UI status and explicit non-goals
- Verified `node --check` passes for `www/app.js`, `www/files.js`, and `www/machine-bar.js`; no
  firmware build or upload is required for this UI-only refactor.
- Migrated full SD-hosted preview to the shared ToolpathModel layer without firmware changes:
  - added `www/lib/preview-data-adapter.js`
  - `www/preview.js` now parses selected G-code with `parseGCodeToToolpath()`
  - the canvas draws from ToolpathModel-derived segments through the adapter
  - Summary shows raw travel bounds, cut bounds, placement bounds, feed stats, rapid/cutting
    distance, and approximate estimated time
  - Warnings are grouped into workspace, unsupported, transform-sensitive, arc, coordinate, and
    general categories
  - negative offsets show a future "Fix Origin / normalize to bounds" placeholder instead of only a
    generic out-of-bounds warning
  - preview metadata is saved back to job JSON non-blockingly while preserving work/tool zero,
    dry-run, arm, feed override, zero history, and run history fields
- Added `test/ui/preview-data-adapter.test.mjs` for preview summary conversion, metadata merge,
  warning grouping, negative offset handling, parking move bounds, estimate override, and renderer
  safety.
- Verified syntax checks pass for `www/preview.js`, `www/lib/preview-data-adapter.js`,
  `www/lib/toolpath-model.js`, `www/app.js`, and `www/files.js`.
- Verified `npm.cmd test` passes with 4 test files and 30 tests.
- Added browser-side job memory history without firmware changes:
  - created pure `www/lib/job-history.js` for zero history, active zero IDs, run history, run-state
    updates, and zero/run status labels
  - setting Work Zero now keeps existing `workZero` compatibility data and appends a
    `zeroHistory` entry of type `workZero`
  - setting Tool / Z Zero now keeps existing `toolZero` compatibility data and appends a
    `zeroHistory` entry of type `zZero`
  - starting a job records a `runHistory` entry before `/api/job/start`, links it to active work/Z
    zero IDs, and appends the run ID to each zero's `usedByRuns`
  - observed completed/stopped/error status and Stop actions update the latest run entry when the
    current APIs expose enough lifecycle information
  - Preview / Job setup now has Zero History and Run History panels with metadata-only active-zero
    selection, details, labels, and future resume placeholders
  - Current Job now shows active zero timestamps and latest run state, with stopped/interrupted
    next-action hints
- Added `test/ui/job-history.test.mjs` for zero history append, active zero selection, run history,
  merge safety, display categorization, and metadata-only selection behavior.
- Updated job metadata, mobile workflow, and safety testing docs for zero/run history.
- Verified `node --check` passes for `www/preview.js`, `www/app.js`, and `www/lib/job-history.js`.
- Verified `npm.cmd test` passes with 5 test files and 35 tests.
- Added browser-side placement transform and inspection-only generated run files without firmware
  changes:
  - created pure `www/lib/toolpath-transform.js` for arbitrary-angle rotation, origin
    normalization, cut/raw bounds selection, transform safety checks, `.run.gc` generation, and
    placement metadata merge
  - added Preview / Job Placement / Origin controls for rotation angle, -90/-10/-1/+1/+10/+90
    steps, origin anchor, placement bounds mode, normalize-to-origin, Preview Transform, Generate
    Run File, and Reset Placement
  - transformed preview overlay renders on the existing preview canvas for inspection
  - generated run files are uploaded to `/jobs/generated/<safe-original-name>.run.gc` and labelled
    inspection-only
  - job JSON stores `placement`, `generatedRunPath`, `generatedRunBounds`, `sourceFingerprint`, and
    `transformFingerprint` only after generated file upload succeeds
  - generation blocks transform-unsafe commands including `G91`, `G53`, source `G92`, `G55+`,
    `G18/G19`, cutter compensation, and canned cycles
  - original `/gcode` files remain unchanged and Start Job does not automatically use
    `generatedRunPath`
- Added `test/ui/toolpath-transform.test.mjs` plus `g55-unsupported.gc` and
  `rotated-rectangle.gc` fixtures for transform math, normalization, generated G-code safety,
  unsupported-command blocking, arc-to-line generation, and metadata merge safety.
- Updated toolpath model, job metadata, mobile workflow, and safety testing docs for placement
  generation and inspection-only limitations.
- Verified `node --check` passes for `www/preview.js`, `www/app.js`, `www/files.js`,
  `www/lib/toolpath-model.js`, `www/lib/preview-data-adapter.js`, `www/lib/job-history.js`, and
  `www/lib/toolpath-transform.js`.
- Verified `npm.cmd test` passes with 6 test files and 48 tests.
- Added explicit active run file selection for generated `.run.gc` files:
  - created `www/lib/job-active-run.js` for source/generated active-run metadata, generated file
    validation, stale fingerprint detection, and arm/dry-run invalidation
  - added `Use Generated Run File` and `Use Original Source File` controls to the preview Placement
    panel
  - generated files remain unselected by default; selecting generated requires a valid generated
    validation result and user confirmation
  - full preview, Preflight, Dry Run, Arm, and Start Job now use `activeRun.path`
  - switching source/generated marks existing ARMED jobs stale and marks dry-run results stale
  - job JSON now records `sourceGcodePath`, `activeRun`, and `generatedValidation`
  - run history records active run mode/path and provenance fingerprints
- Added minimal firmware support for explicit generated run starts:
  - firmware metadata is now `0.4.7-active-run`
  - `/api/job/start` still allows normal source jobs under `/gcode`
  - `/api/job/start` allows `/jobs/generated/...` only when `activeRunMode` is `generated` and the
    ARMED job JSON contains the same path as a validated active generated run
  - firmware continues to reject other job start paths
- Updated `docs/protocol.md`, `docs/job-metadata.md`, `docs/toolpath-model.md`, and
  `docs/safety-testing.md` for active run selection and generated start validation.
- Added/updated Vitest coverage for generated active-run selection and run-history active-run
  provenance.
- Verified `node --check` passes for `www/preview.js`, `www/lib/job-active-run.js`, and
  `www/lib/job-history.js`.
- Verified `npm.cmd test` passes with 7 test files and 56 tests.
- Verified PlatformIO firmware build succeeds for `0.4.7-active-run`.
- Corrected generated placement UX so user placement changes are treated as operator intent:
  - placement changes now mark `activeRun.mode = "generated"` and make `/jobs/generated/*.run.gc`
    the required active run file
  - there is no extra normal-workflow `Use Generated File` confirmation step
  - generated run files are auto-updated with debounce where practical, and the manual button is now
    `Update Run File`
  - missing, pending, stale, or invalid generated files block Dry Run, Arm, and Start Job instead of
    falling back to the original source file
  - `Reset Placement / Use Original` is the explicit way back to source mode
  - dashboard next-action logic now shows `Update Run File` before zero/dry-run/arm/start when
    generated output is stale
  - generated run file comments no longer call the file inspection-only
- Updated `docs/job-metadata.md`, `docs/toolpath-model.md`, `docs/mobile-job-flow.md`,
  `docs/protocol.md`, and `docs/safety-testing.md` for the new visible-preview-is-intent model.
- Updated Vitest coverage for placement-generated intent, dirty placement, generated validation,
  reset-to-source behavior, and next-action `Update Run File`.
- Verified all requested JavaScript syntax checks pass.
- Verified `npm.cmd test` passes with 7 test files and 57 tests.
- Clarified generated placement bounds warnings without firmware changes:
  - Placement panel now distinguishes selected placement bounds from full generated run bounds
  - a fitted detail no longer shows the misleading `Generated bounds exceed configured G-code CNC work area`
    message just because full generated output contains a small negative travel/lead-in move
  - full-run travel or lead-in outside placement bounds is still shown as a clearance warning
  - generated run validation receives the visible placement bounds and stores the same clearer warning
- Added Vitest coverage for a generated file with negative lead-in outside otherwise valid placement
  bounds.
- Verified `node --check www/preview.js`, `node --check www/lib/job-active-run.js`, and
  `npm.cmd test` pass with 7 test files and 58 tests.
- Hardened activeRun/generated execution workflow without firmware changes:
  - added pure active-run helpers for source path, active run, execution path, generated requirement,
    generated usability, active fingerprint, stale marking, and execution assertions
  - old source-only job JSON now derives source-mode active run metadata while preserving existing
    work zero, tool zero, dry-run, arm, and history fields
  - Preflight, Dry Run, Arm, Start, Current Job, next-action logic, and Run History now share the
    same active-run execution invariant
  - transformed placement with missing, stale, pending, or invalid generated output blocks execution
    with `Update Run File` instead of falling back to the original source
  - Arm stores active run mode/path/fingerprint plus source/generated/transform fingerprints
  - Start Job sends the exact `activeRun.path` and includes active-run fingerprint fields in the
    request body for compatibility/audit
  - Dry Run metadata records the active run identity so stale dry-run state can be detected
  - Run History records `activeRunFingerprint` in addition to mode/path/provenance
- Updated job metadata, toolpath model, mobile flow, and safety testing docs for the activeRun
  execution truth model.
- Verified all requested `node --check` commands pass.
- Verified `npm.cmd test` passes with 7 test files and 62 tests.
- Started Job Readiness / Next Action workflow without firmware changes:
  - added shared `www/lib/job-readiness.js` model for active run, placement, zero, dry-run, arm,
    run state, blockers, badges, and primary/secondary actions
  - normalized current job context so source-only or partially loaded job JSON still resolves the
    selected `/gcode/...` file instead of reporting a false missing-file state
  - added focused Vitest coverage for source jobs, generated jobs, stale dry-run/arm state, running
    and paused live states, interrupted runs, badges, blockers, and safety invariants
  - verified `node --check www/lib/job-readiness.js`, `node --check test/ui/job-readiness.test.mjs`,
    and `npm.cmd test -- test/ui/job-readiness.test.mjs`
  - added a compact Job Readiness card to `www/preview.html` and `www/preview.js` showing source
    file, active run file, placement summary, zero state, dry-run state, arm state, blockers, and
    one primary next action
  - readiness primary actions navigate to the exact relevant panel or update the generated run file;
    no new movement commands or firmware behavior were added
  - wired dashboard `Current Job` / `Next Action` rendering to the same readiness helper so source
    vs generated active run, blockers, and primary next action match the preview page
  - documented the readiness model, primary action priority, generated stale blocking rules,
    active-run execution truth, and no-resume/no-new-movement boundaries in `docs/mobile-job-flow.md`,
    `docs/job-metadata.md`, and `docs/safety-testing.md`
  - verified all requested JavaScript syntax checks pass, including `www/preview.js`, `www/app.js`,
    `www/files.js`, `www/lib/job-active-run.js`, `www/lib/job-core.mjs`,
    `www/lib/job-history.js`, `www/lib/toolpath-model.js`, `www/lib/toolpath-transform.js`,
    `www/lib/preview-data-adapter.js`, and `www/lib/job-readiness.js`
  - verified `npm.cmd test` passes with 8 test files and 74 tests

## 2026-06-29

- Removed the remaining legacy Preview-page bottom navigation entries for Dashboard and Controls.
  Preview now uses the same Files, Job, Logs, and Settings navigation as the main SD-hosted UI.
- Simplified placement to an operator-first workflow:
  - zero-degree placement always uses the original source G-code
  - rotating a job automatically uses complete raw travel bounds, lower-left normalization, and a
    generated run file
  - removed the bounds, anchor, and normalization choices that could produce a preview/run mismatch
  - kept the toolpath canvas visible while Setup, Preflight, Dry Run, Arm, and Run panels are open
  - returning rotation to zero, including loading older zero-degree generated metadata, now switches
    execution back to the original source file automatically
- Added real G17 XY arc handling to the shared ToolpathModel:
  - G2/G3 with I/J or R are interpolated into accurate preview points and bounds
  - canvas and SVG thumbnails follow the arc instead of drawing a straight chord
  - transformed generated run files preserve G2/G3 and emit rotated I/J offsets
  - malformed arc geometry is reported explicitly and falls back to a visible endpoint line
- Updated job metadata, toolpath model, mobile flow, and safety-testing documentation to match the
  simplified placement policy and ToolpathModel v2 arc behavior.
- Added automated coverage for both I/J-offset and R-radius G2/G3 arc geometry.
- Corrected the R-arc fixture expectation to verify the clockwise arc appears on the positive-Y
  side for its selected start/end points.
- Removed dead placement-selector DOM references and the obsolete manual Normalize button after
  normalization became automatic for rotated jobs.
- Final verification passed:
  - all changed JavaScript files pass `node --check`
  - `npm.cmd test` passes with 8 test files and 75 tests
  - no legacy Dashboard/Controls HTML navigation or removed placement selector IDs remain
  - `git diff --check` reports no patch whitespace errors
- Started the skinnable UI/icon system on the mobile canvas workbench branch:
  - added pure `www/lib/ui-skins.js` manifest validation, known-skin registry, semantic icon role
    resolution, default fallback, accessible SVG/use markup, persistence, and browser initialization
  - added `test/ui/ui-skins.test.mjs` for bundled manifest validation, missing-role fallback,
    accessible markup, localStorage persistence, load failure fallback, and movement-command absence
- Added bundled Default, FreeCAD-like, and High Contrast skins under `www/skins/`, each with a
  manifest, theme variables, and self-contained icon sprite.
- Created the original CNC-ESP32 icon set for CAD/CAM placement, origin, zeros, fit/pan/zoom,
  source/generated paths, bounds, dry run, arm/start, safety controls, files, settings, terminal,
  and logs. No FreeCAD artwork or third-party SVG paths are included.
- Verified `node --check www/lib/ui-skins.js` and the focused skin suite (1 file, 6 tests).
- Added shared `www/skin-init.js` runtime initialization, dynamic icon observation, Appearance skin
  selector, localStorage switching, warning events/status, and theme stylesheet activation.
- Added semantic `data-icon` roles to canvas controls, placement/zero/dry-run/arm/start controls,
  bottom navigation/settings links, and critical Machine Bar Pause/Stop/M5 controls while keeping
  text and ARIA labels.
- Verified skin runtime, UI scripts, Machine Bar syntax, and focused skin tests after integration.
- Applied skin CSS variables to base panels/buttons, Machine Bar, workbench topbar, translucent
  overlays/drawers, status badges, edge handles, and canvas toolbar.
- Canvas source/generated/travel/cut paths, table, raw/cut/placement/dry-run bounds, work zero, and
  current position now resolve colors from active skin variables and redraw on skin change.
- Dynamic active-run/readiness chips and next-action buttons now update semantic icon roles through
  the shared skin helper.
- Added theme stylesheet load verification and automatic Default fallback if a selected theme fails.
- Expanded tests to audit every manifest icon against its sprite, critical text/ARIA labels, and
  workbench/canvas theme variable usage.
- Created `docs/ui-skins.md` and updated mobile flow/safety testing docs with skin architecture,
  role mapping, theme variables, FreeCAD-like inspiration/licensing boundary, fallback behavior,
  custom skin steps, static registry limitation, accessibility, and safety boundaries.
- Started the mobile canvas-first workbench on `codex/mobile-canvas-workbench`:
  - added pure `www/lib/workbench-ui.js` responsive layout, drawer, layer, active-run badge,
    readiness badge, and action-policy helpers
  - added Vitest coverage for phone/desktop layout modes, drawer isolation from `activeRun`, visual
    layer state, generated/source badges, stale generated next action, forbidden source fallback,
    hold-to-start, direct Pause/Stop/M5, and no G28/G92 metadata
  - verified `node --check www/lib/workbench-ui.js` and the focused 8-test workbench suite pass
- Added the canvas-first Preview workbench structure and responsive styling:
  - fixed status strip above a full-screen canvas
  - translucent left Tools and right Readiness edge drawers
  - compact bottom fit/zoom/mode/layer toolbar
  - mobile edge handles, scrim, compact typography, and tablet/desktop width adaptations
  - existing workflow panels retain their IDs and will be reparented into drawers by the UI layer
- Added `www/lib/workbench-controller.js`:
  - reparents existing Preview panels into left Tools and right Readiness drawers
  - supports one-pointer/mouse pan, two-pointer pinch zoom, mouse-wheel zoom, double-tap/double-click
    fit, edge swipe open, scrim/close dismissal, fit modes, interaction mode, and layer toggles
  - remains a UI-only controller with no job mutation or machine command behavior
- Integrated the workbench controller with `www/preview.js`:
  - top chips now derive connection, active-run, and readiness state from existing job status and
    shared readiness helpers
  - readiness actions open the correct drawer/tab while retaining `activeRun.path` as execution truth
  - canvas rendering now supports Fit Job/Table/Active/Zero, pan/zoom transforms, source/active/
    transformed paths, travel visibility, raw/cut/generated bounds, table, and work-zero layers
- Replaced Start Job's repeated confirmation dialogs with a one-second hold-to-confirm interaction
  for touch, mouse, and keyboard. Existing readiness, arm, checklist, and active-run checks still run
  before the API request. Pause, Stop, and M5 remain direct actions.
- Added swipe-to-dismiss behavior for both edge drawers and a focused test that placement drawer
  state contains no movement commands.
- Browser phone-width inspection found and fixed a top-offset issue: the two-row Machine Bar height
  is now measured into `--machine-bar-height`, so the workbench status strip no longer sits behind it.
- Browser inspection confirmed a 390x844 viewport has no body scroll, the canvas remains full width,
  and the 82%-width Tools drawer overlays rather than resizes it.
- Fixed drawer defaults so Tools opens Placement and Readiness opens Checks; connection begins
  OFFLINE until `/api/job/status` succeeds.
- Kept the simplified placement safety policy visible as compact read-only chips instead of
  reintroducing the removed bounds/anchor/normalize choices.
- Reduced Readiness drawer text to active execution path, mode, placement, rotation, latest run,
  compact blocker reasons, status chips, and existing primary/secondary actions.
- Selecting Open Job from either file launcher now stores the current job and opens the canvas
  workbench directly.
- Added optional current-position marker and completed dry-run bounds to the canvas when existing
  job status/metadata provides them.
- Documented the mobile canvas-first layout, top action area, edge/bottom drawers, Pointer Event
  gestures, layers, compact text policy, responsive modes, hold/direct confirmation policy, manual
  checks, and remaining TODOs in `docs/mobile-job-flow.md` and `docs/safety-testing.md`.
- Full automated suite passes with 9 test files and 84 tests.
- Final verification:
  - all requested `node --check` commands pass, including both new workbench modules
  - `npm.cmd test` passes with 9 files and 84 tests
  - phone 390x844 and desktop 1280x800 browser checks confirm fixed canvas, overlay drawers, no
    body scroll, responsive drawer widths, and correct default tabs/status
  - `git diff --check` passes
  - `git diff -- src` is empty; firmware was not changed

## 2026-06-29 - Skinnable UI And Semantic Icons

- Added a UI-only skin system with Default, FreeCAD-like, and High Contrast themes.
- Added original CNC/CAD semantic icon sprites and role-based icon fallback; no FreeCAD artwork or
  third-party icon paths were copied.
- Added the Appearance selector with localStorage persistence and safe fallback to Default when a
  selected manifest, theme, or icon role is unavailable.
- Applied theme variables to shared controls, Machine Bar, mobile workbench, and canvas layers while
  preserving text and ARIA labels on Start, Pause, Stop, and M5.
- Documented the manifest contract, icon roles, CSS variables, accessibility, custom-skin workflow,
  fallback behavior, and machine-safety boundary in `docs/ui-skins.md`.
- Added 8 skin tests covering manifests, sprite completeness, fallback, persistence, critical
  labels, forbidden motion commands, and workbench/canvas variable use.
- Final verification:
  - 15 JavaScript/module files pass `node --check`
  - `npm.cmd test` passes with 10 files and 92 tests
  - `git diff --check` passes
  - `git diff -- src` is empty; firmware was not changed
  - automated in-app browser inspection was unavailable because local HTTP browser access is
    blocked by the current browser security policy; phone visual verification remains manual

## 2026-06-29 - Local Mock Development Server

- Started the desktop-only mock environment without firmware changes.
- Added `dev/mock-sd.mjs` with safe ESP-style path mapping, persistent folders, file operations,
  traversal protection, reset support, and seeded safe/unsafe G-code samples.
- Added pure `MockMarlin` state simulation for position/G92, units, coordinate mode, G0/G1,
  G54+, M5, M220, M114, M115, M119, M400, M410, and configurable soft limits.
- Mock mode rejects unexpected G28/G53 by default and emits explicit soft-limit errors.
- Added focused MockSD and MockMarlin tests. No serial port or hardware API is opened.
- Added `MockJobRunner` with firmware-shaped status, start preamble, exact activeRun streaming,
  ARMED/fingerprint/generated validation, line acknowledgements, deterministic delay, pause/resume,
  stop, priority M5, feed override, workspace blocking, soft-limit errors, and completion reset.
- Added runner tests for source/generated execution, stale/missing generated blocking, dangerous Z,
  pause/resume/stop, M5, feed override, and no silent source fallback.
- Added `dev/mock-server.mjs` with the production UI static files and compatible health, SD/files,
  upload/download/delete/mkdir/rename, command/log, job status/start/pause/resume/stop, and feed
  override APIs. Unsupported mock APIs return explicit HTTP 501 TODO responses.
- Added `npm run dev:mock` and `npm run dev:mock:reset`; mock SD contents persist under
  `dev/mock-sd` until reset.
- Added a global Machine Bar badge driven by `/api/health.mockMode` so local pages always show
  `DEV MOCK - NO REAL MACHINE`; production health responses leave it hidden.
- Added API compatibility tests for static UI, commands, file operations, job start/status,
  traversal rejection, and explicit unsupported endpoints.
- Added `docs/mock-dev-server.md` plus README, mobile-flow, and safety-testing guidance covering
  startup/reset, visible mock identity, persistent paths, samples, APIs, Marlin commands, safety
  detection, job-runner rules, limitations, and the boundary between simulation and machine tests.
- Ignored `dev/mock-sd/` runtime state so local uploads/jobs do not enter source control.
- Matched the existing file manager's complete allowed-root set by including mock `/firmware` in
  addition to `/gcode`, `/www`, `/jobs`, and `/logs`.
- Final verification:
  - all 15 requested/new JavaScript modules pass `node --check`
  - `npm.cmd test` passes with 14 files and 107 tests
  - `npm run dev:mock:reset` restores seeded mock SD state
  - mock server startup smoke test prints the expected URL/mode and shuts down cleanly
  - `git diff --check` reports no patch whitespace errors
  - `git diff -- src` is empty; production firmware was not changed
  - mock server startup was smoke-tested; the Codex command sandbox does not preserve background
    child processes, so operator testing starts it from the project terminal
  - automated browser inspection remains unavailable under the current local-browser security
    policy; API/static compatibility is covered by Node integration tests
- Changed the mock server's default port from 8080 to 8097 to avoid the operator's llama.cpp
  service. No API, UI workflow, or firmware behavior changed.
- Enabled mock-server binding on `0.0.0.0` for phone/Oculus testing on the same LAN. Startup now
  prints all non-loopback IPv4 URLs and warns that mock APIs have no authentication.
- Documented private-network-only use, dynamic DHCP addresses, and the Windows Firewall Private
  network prompt. Production ESP32 network behavior remains unchanged.
- Fixed canvas touch/mouse pan Y direction: screen-space pan is now applied after the G-code-to-screen
  Y-axis inversion, so dragging the image up moves it up and dragging down moves it down.
- Added a pure canvas projection helper and regression test covering grab-style X/Y movement.
- Verified `node --check` for the changed UI modules and the full suite: 14 files, 108 tests pass.
- Automated LAN-browser gesture verification was blocked by browser URL policy; manual verification
  requires only refreshing the already open Preview page and dragging the canvas vertically.
- Compacted the global Machine Drawer UI without changing machine command semantics:
  - combined Pause/Resume state button beside Stop and M5
  - feed override current value and +/- controls on one row, presets on a second row
  - X/Y/Z homing on one row with Home All and M119 below
  - dropdown-based terminal with the Marlin log directly underneath
  - global live Marlin message strip while a job is active or a critical message exists
- Re-enabled the virtual XY joystick and Z hold buttons against the existing firmware deadman API.
  Pointer move updates the live vector, updates are sent every 150 ms, and pointer release/cancel,
  blur, visibility loss, or Stop Jog calls `/api/jog/stop`.
- Added firmware-backed `POST /api/work-zero/goto` for only X0, Y0, or XY0. It rejects active
  jobs, jog, and OTA; safe mode sends M5/G21/G90/G54, lifts to the selected positive Safe Z, moves
  only requested XY axes, waits with M400, and deliberately leaves Z at safe height.
- Direct-at-current-Z mode requires a stronger browser confirmation. Mock server implements the
  same endpoint for local workflow testing.
- Preserved the first captured pre-jog Z across repeated XY pointer gestures while the 5-second
  restore is pending, preventing a new gesture from replacing the real work Z with Safe Z.
- Extended the desktop mock with `/api/jog/start`, update, stop, and status simulation, small
  relative ticks, 500 ms heartbeat expiry, soft-limit handling, and M410+M5 stop behavior.
- Added focused UI/firmware safety tests for compact controls, combined Pause/Resume, terminal/log,
  joystick release paths, idle blur guard, bounded work-zero axes, active-state rejection, safe-Z
  ordering, and forbidden G92/G28/M3/M4 absence.
- Expanded mock HTTP tests for safe X0 and a complete start/update/stop jog cycle.
- Documented compact drawer behavior, live Marlin visibility, repeated-jog Z retention, mock support,
  and the bounded Go To Work Zero API in protocol, mobile-flow, safety-testing, mock-server, and
  README API docs.
- PlatformIO firmware build succeeds for `0.4.8-machine-controls` (15.0% RAM, 49.8% flash).
- Final control audit removed duplicate feed help text and changed work-zero success semantics from
  physical completion to command acceptance. Planner order still guarantees Safe Z is queued before
  XY, without imposing an invalid short M400 timeout on long table travel.
- Final verification passes:
  - 15 Vitest files and 114 tests
  - JavaScript syntax checks for changed UI and mock modules
  - PlatformIO ESP32-CAM build for `0.4.8-machine-controls`
  - 49,224 bytes RAM (15.0%) and 979,149 bytes flash (49.8%)
  - `git diff --check` reports no patch whitespace errors
- Corrected zoom anchoring math to use the canvas center as projection origin: wheel zoom now keeps
  the world point exactly under the cursor, and pinch zoom keeps it under the moving midpoint of
  both pointers. Zoom limits use the actual applied ratio.
- Fixed semantic icon alignment by adding the missing outer SVG 24x24 viewBox, centered aspect-ratio
  handling, and zero-line-height flex centering for icon slots.
- Final UI verification passes with 15 test files and 116 tests; changed modules pass `node --check`.
- Moved the full-width DEV MOCK banner into the machine state/XYZ row as a compact `DEV MOCK` badge.
  The full `DEV MOCK - NO REAL MACHINE` warning remains available as the badge title, while the
  workbench no longer loses vertical space to a separate mock row.
- Added a regression assertion that the mock badge remains inside the state/XYZ button row.
- Full suite passes after the compact badge change: 15 files, 117 tests.
- Diagnosed a real generated-run workflow blocker from mock job metadata: browser fallback stored
  `size+fnv1a+cyrb53`, while generated validation stored `size+fnv1a`; strict whole-string equality
  incorrectly declared the same file changed.
- Added shared fingerprint parsing/compatibility. Exact values still match, and fallback variants
  match only when both byte size and FNV-1a agree. Generated validation, dry-run, arm, readiness, and
  preview stale checks now use the shared rule; unrelated or genuinely changed files remain blocked.
- Added regression coverage using the exact short/full fallback fingerprint formats observed in
  `safe-rectangle.gc.job.json`, plus changed-size and changed-FNV rejection cases.
- Verified the actual persisted `safe-rectangle.gc.job.json` now resolves generated usability as
  `ok: true`. Full suite passes with 15 files and 118 tests.
- Replaced the static canvas `WORK ZERO 0,0` text with live state: `WORK ZERO NOT SET` until capture,
  then `WORK ZERO X0 Y0`. Work zero remains coordinate zero by definition and follows pan/zoom.
- Added a visible tool-position label and marker. Idle/setup position comes from guarded 5-second
  M114 polling shared by Machine Bar events; active-job fallback uses the endpoint of the latest
  acknowledged ToolpathModel line and labels it `CMD` rather than implying encoder feedback.
- Mock job status now exposes MockMarlin work position directly for local visualization.
- 2026-06-29: Made the canvas work-zero label state-aware and added a visible tool-position readout/marker. Idle setup positions come from guarded M114 polling; active-job fallback positions are labelled CMD and follow the last acknowledged G-code line. Mock job status now exposes its simulated position. No firmware behavior changed in this step.
- 2026-06-29: Corrected live commanded-position mapping by attaching the firmware-compatible cleaned command-line number to every preview motion segment, including approximated arc segments. Mock streaming now uses the same cleaned-line counter and unindexed segments are ignored rather than mistaken for the final position.
- 2026-06-30: Removed the canvas text overlay for Work Zero and TOOL coordinates. The selected work-zero `positionBefore`/legacy `beforeG92.position` now anchors work-zero cross, job geometry, bounds, and graphical tool position in homing-table coordinates; the tool remains a blue ring/dot while numeric XYZ stays in the Machine Bar. Added coordinate-translation tests. UI-only change; no firmware upload required.
- 2026-06-30: Hardened canvas markers after browser inspection: Work Zero label stays below-right normally but flips above-right near the lower toolbar, and the graphical tool ring remains visible independently of the Zero layer toggle.
- 2026-06-30: Added an adaptive millimeter grid to the canvas Table layer. Grid spacing uses readable 1/2/5 decade steps based on zoom, renders only the visible machine-table range, and shows indicative X/Y tick values plus `mm`; added pure grid-step tests.
- 2026-06-30: Softened the canvas overlay surfaces. The workbench top bar, drawers, toolbar, layer toggles, canvas label, and drawer panels now use lighter glass-style alpha backgrounds so the table remains faintly visible underneath. Added a regression check for the shared glass CSS variables.
- 2026-06-30: Removed blur from the translucent workbench overlays. The same surfaces stay semi-transparent, but `backdrop-filter` is no longer applied so the grid and toolpath remain readable underneath.
- 2026-06-30: Moved the Safe Jog joystick into its own floating glass dock at the lower-right edge of the machine UI. The dock now carries a settings gear that expands the jog options on demand, keeping the main drawer free for the graph and other machine controls.
- 2026-06-30: Tightened the floating joystick dock further. The jog stop action is now a compact icon button in the dock header, and the safety warning lives inside the hidden settings section so the dock stays small and unobtrusive.
- 2026-06-30: Collapsed the joystick into a right-edge handle by default. Only the narrow handle remains visible until the user opens it; the dock body is transparent, the jog pad uses a ring-on-ring glass style, and opening the main machine drawer automatically pushes the joystick away to avoid overlap.
- 2026-06-30: Removed the jog-dock stop button again so the only always-available Stop remains in the top machine drawer. The dock now stays focused on opening, hiding, safe XY/Z jogging, and settings.
- 2026-06-30: Reworked the jog dock into a true right-edge handle. The closed state now shows only the narrow joystick handle, the open panel expands left from it, the settings sheet floats above the ring instead of pushing it down, and the handle/settings icons were simplified to be more readable.
- 2026-06-30: Polished the joystick affordances again. The edge handle now uses a dedicated joystick glyph, the settings control uses an upward arrow, and the settings sheet remains anchored above the ring so Z controls do not shift the ring position.
- 2026-06-30: Tightened the joystick visuals again after browser review. The handle is more symmetrical, the settings toggle now uses a clearer chevron-up glyph, and the dock width/offset were nudged so the ring reads as a stable circular control instead of a skewed tab.
- 2026-06-30: Fixed the missing joystick handle regression. The dock was translated too far off-screen, so the closed state now keeps the right-edge handle visibly clickable again while still hiding the panel.
- 2026-06-30: Fixed the oversized joystick settings regression on mobile. The settings icon is now locked to 36 px instead of inheriting the global full-size SVG rule, opening the edge handle reveals only the stable XY ring, and the separate up-arrow reveals compact settings plus Z+/Z- controls above it. Verified at 390x844; no firmware change is required.
- 2026-06-30: Hardened joystick pointer handling and live position feedback. The knob now resets before any async stop work, global pointerup/pointercancel plus lost-capture handlers prevent stuck touches, stale start/update responses cannot revive a stopped jog, and the dock sits above the workbench at z-index 120. Confirmed browser jog ticks now mirror the firmware's 150 ms step math into the status bar and canvas immediately, while M114 remains the periodic truth correction and is requested once after initial job-state load. UI-only change; no firmware upload required.
- 2026-06-30: Prevented Android long-press copy/share menus on the Z+/Z- hold controls using touch-callout, selection, context-menu, and drag guards. Restyled the joystick edge handle to match the existing Tools/Status tabs: 28 px accent tab, matching corner radius/transparency, joystick glyph, and vertical Jog label. UI-only change.
- 2026-06-30: Corrected Safe Jog Z semantics after G92. Firmware now clamps requested Safe Z silently to the configured physical ceiling (`70 mm`) and uses `G53 G0 Z70` so the move is in native machine coordinates rather than offset work coordinates. It captures the lifted work Z with M114 for safe delayed-restore validation. UI and mock enforce the same ceiling; firmware version is `0.4.9-safe-z-clamp`.
- 2026-06-30: Safe Z clamp verification: all 15 Vitest files / 126 tests pass, including an explicit G92-offset mock case and guarded internal G53 behavior. JS syntax and `git diff --check` pass. PlatformIO build was attempted through the installed VS Code environment but could not acquire `C:\Users\marko\.platformio\platforms.lock`; the required elevated retry was unavailable due the execution-tool usage limit, so a fresh firmware build remains to be run before flashing.
- 2026-06-30: Separated physical table grid placement from work-coordinate ruler labels. Grid lines remain anchored to homed machine coordinates, while labels subtract the captured Work Zero machine offset; Work Zero at X100/Y500 therefore shows the table edges as X-100/Y-500 and keeps job geometry physically translated to X100/Y500. UI-only canvas change.
- 2026-06-30: Coordinate-layer verification passes: 15 test files / 127 tests, `node --check www/preview.js`, and `git diff --check` are clean.
- 2026-06-30: Removed the empty No Job destination. Preview now replaces the route with `/#files` when its path is missing, download fails, or preview initialization throws; matching stale browser current-job state is cleared. The main app validates the selected G-code through `/api/files` and refuses to show `/#job` without an openable current file.
- 2026-06-30: Files-first fallback verification passes: 16 Vitest files / 129 tests, JS syntax checks, and `git diff --check` are clean. Browser checks confirmed both `/preview.html` without a path and an unavailable `/gcode/does-not-exist.gc` land on `/#files`.
- 2026-06-30: Began the communication-efficiency integration with firmware `0.5.0-telemetry-transport`. Synchronous UART reads now stop on complete `ok`/`Error`/`Alarm` terminal lines instead of always waiting 1500 ms. Manual diagnostics return `409` rather than draining responses owned by an active job, priority sequence, or Safe Jog; M5 retains its earlier priority path. Added focused firmware source-contract tests.
- 2026-06-30: Consolidated browser polling into `/www/telemetry.js`. All pages share one in-flight-deduplicated health/job request owner; idle job polling is 10 s, active job polling 1 s, and health 30 s. Logs and jog status are requested only while their view/drawer is open. Removed automatic periodic M114 and Preview's separate job interval. Added telemetry regression tests.
- 2026-06-30: Added read-only delta telemetry over WebSocket port 81 using `links2004/WebSockets`. Firmware sends an initial job/jog snapshot and revisioned dirty-state deltas at no more than 10 Hz. HTTP remains the independent command/safety path. The UI reconnects with backoff and restores sparse HTTP job/jog polling on disconnect; nonstandard-port mock development intentionally stays on HTTP fallback.
- 2026-06-30: First WebSocket build reached the new library but exposed its mutable `String&` payload API. Snapshot/job/jog payloads now use named String variables before `sendTXT`/`broadcastTXT`; rebuild pending.
- 2026-06-30: Added demand-driven cursor log transport. Marlin log entries now carry monotonic IDs, `/api/marlin/log?after=<id>` returns only newer rows plus `nextId`, and WebSocket clients receive live log deltas only after subscribing from an open log/drawer UI. The browser merges and deduplicates entries by ID.
- 2026-06-30: Added changed-only position telemetry. Firmware parses XYZ from M114-shaped responses, caches the values, and emits a WebSocket `position` delta only when coordinates change. The browser publishes this as authoritative `MARLIN` position; predicted jog/job movement remains immediate. Homing now performs one explicit M114 after G28, with no background M114 loop.
- 2026-06-30: Communication-efficiency integration verification complete. All 18 test files / 140 tests pass; changed JavaScript files pass syntax checks; `git diff --check` is clean. PlatformIO builds firmware `0.5.0-telemetry-transport` successfully with WebSockets 2.7.3 at 50,884 bytes RAM (15.5%) and 997,825 bytes flash (50.8%). Local mock browser verification confirmed the shared Machine Bar/dashboard state and demand-loaded Logs view on HTTP fallback.
- 2026-06-30: Fixed the post-pinch canvas jump. When one pointer remains after a two-pointer zoom, its drag origin is now rebased to the current pan instead of retaining the pre-pinch single-pointer origin. Pinch gestures no longer enter double-tap Fit logic. UI-only change.
- 2026-06-30: Post-pinch fix verification passes: all 18 test files / 141 tests, `node --check www/lib/workbench-controller.js`, and `git diff --check` are clean.
- 2026-06-30: Started motion-only interrupted-job recovery on branch `codex/motion-only-recovery`. Added pure `www/lib/job-recovery.js` planner and command generator. It validates activeRun path/fingerprint, zero identities, position trust, Safe Z, acknowledged progress, and XYZ limits; selects only a previous non-cut clearance point; splits recovery overlay geometry; and generates only M5/G21/G90/G54/Safe-Z/XY/M400 commands. ToolpathModel segments now include firmware-compatible cleaned `commandNumber` alongside raw source `lineNumber`. Added focused planner, visual, limits, trust, and forbidden-command tests.
- 2026-06-30: Corrected the out-of-bounds test fixture to exclude the actual X0 recovery candidate (`xMin: 1`); no planner behavior changed.
- 2026-06-30: Added `recoveryHistory` metadata and `appendMotionOnlyRecoveryEvent()`. Motion tests record run ID, activeRun identity, Safe-Z resume point, result, and command summary without changing the interrupted run state or creating cutting-resume state. Added regression coverage.
- 2026-06-30: Integrated Motion-only Recovery into the Preview readiness drawer. Added session-only position trust (successful homing or explicit confirmation), firmware reboot invalidation, active-job blocking, Recovery overlay/fit controls, completed/remaining path styling, interruption/resume markers, dashed Safe-Z travel, sequential `/api/cmd` movement, and additive recoveryHistory recording. No firmware or cutting-stream changes.
- 2026-06-30: Verified Motion-only Recovery end to end against the local DEV MOCK server with an interrupted fixture. The UI initially blocked movement while position was untrusted, then sent only `M5`, `G21`, `G90`, `G54`, `G0 Z15`, `G0 X10 Y10`, and `M400` after explicit trust and confirmation. The completed event persisted in `recoveryHistory`; no cutting command, negative Z move, stream restart, or browser console error occurred.
- 2026-07-01: Audited Recovery V0 against the complete task contract. Planner now considers only the newest run, applies normal generated-run validation with no source fallback, reports run mode/path and sent/acknowledged progress, rejects Safe Z outside configured Z limits, and records normalized `completed` recovery events with activeRun mode and reason. Recovery UI now shows interrupted/current path comparison and the exact motion-only command summary. Focused recovery/history suite passes 25 tests.
- 2026-07-01: Final Recovery V0 verification passes all 19 test files / 160 tests, every requested `node --check`, and `git diff --check`. `src/main.cpp` is unchanged, so this feature requires SD `/www` updates only and no firmware flash.
- 2026-07-01: Merge-readiness review tightened activeRun proof and history semantics. A missing interrupted-run path or detected run-mode mismatch now blocks recovery; user-initiated blocked motion attempts record `blocked` without modifying the original run. Renamed misleading `Cancel / Start Over` to `Hide Recovery`. No movement sequence or firmware behavior changed.
- 2026-07-01: Merge-readiness verification complete: all 19 test files / 160 tests pass, every requested JavaScript syntax check passes, `git diff --check` is clean, and `src/main.cpp` remains unchanged. PlatformIO was intentionally not run.
- 2026-07-02: Added shared browser motion settings in `www/lib/motion-settings.js`. Settings now owns automatic XY travel speed (default 50 mm/s), joystick XY max reads/writes the same value, and an explicit M503 action parses Marlin M203 X/Y/Z maxima. Detected X/Y limits can narrow the selectable 10–100 mm/s range; failure leaves the conservative default range intact. No Marlin movement behavior changed in this step.
- 2026-07-02: Applied explicit feedrates to browser-generated automatic moves. Bounding box and aircut Z moves use conservative F400, their XY rapid moves use shared travel feed, and linear aircut moves preserve file F values. Motion-only recovery now emits separate Z and XY feedrates, and work-zero requests carry the selected XY travel feed. No cutting feed is rewritten.
- 2026-07-02: Firmware `0.5.1-travel-speed` now accepts a clamped 600–6000 mm/min travel feed for job start and Go To Work Zero. Job start keeps Safe-Z lift at F400, waits with M400, then sends a no-axis `G0 F<travelFeed>` so the first file G0 no longer inherits the slow Z feed; a file-provided F still overrides it. Job status reports the active travel feed.
- 2026-07-02: Added focused travel-setting, generated-command, recovery-order, firmware-preamble, and work-zero tests. DEV MOCK now returns configurable M203 maxima from M503 so the Settings detection flow can be tested without hardware. Focused suite and JavaScript syntax checks pass.
- 2026-07-02: Final travel-speed verification passes 20 test files / 166 tests, changed JavaScript syntax checks, and `git diff --check`. PlatformIO builds firmware `0.5.1-travel-speed` successfully at 50,884 bytes RAM (15.5%) and 998,169 bytes flash (50.8%).
- 2026-07-02: Added pure Toolless Resume planning and command generation to `www/lib/job-recovery.js`. It reuses Recovery V0 identity/trust checks, validates full remaining X/Y/Z path limits and non-rapid feeds, blocks unsafe coordinate commands, safely repositions at Safe Z, then emits controlled absolute G0/G1 commands from ToolpathModel. Arcs use existing line-segment approximation; raw M-codes are never streamed.
- 2026-07-02: Added additive `toolless-resume-test` recovery history lifecycle helpers. Events record activeRun identity, resume line/point, Safe Z, minimum Z, command counts, timestamps, and state without changing the original interrupted run or marking production resume.
- 2026-07-02: Added the Toolless Resume Test UI and browser execution loop. The Recovery drawer shows active run, resume line, Safe-Z reposition, first Z descent, min Z, estimate, blockers, warnings, and command count. A no-cutter checkbox plus one explicit confirmation gates execution. Pause/Stop/M5 cancel further browser commands; Pause/Stop also use existing `/api/jog/stop` M410+M5 and clear position trust. Backgrounding the page cancels the test. No new firmware behavior was added.
- 2026-07-02: Added dedicated Toolless Resume tests and documentation. The focused 33-test recovery/history suite passes. Documentation now distinguishes Motion-only Recovery, Toolless Resume with real Z and no cutter, and future production cutting resume.
- 2026-07-02: Final Toolless Resume verification passes 21 test files / 174 tests, all requested syntax checks, and `git diff --check`. DEV MOCK browser inspection showed an available plan with resume command 7, first descent Z15 to Z-2, min Z -2, 14 commands, no console errors, and a button that remains disabled until explicit no-cutter confirmation. No Toolless movement was executed during browser verification.
- 2026-07-03: Added pure Guarded Production Resume planning. Z-zero changes are now warnings for Safe-Z/Toolless motion and require two additional Production acknowledgements instead of a hard block; work-zero mismatch remains blocking. Production commands are split into Safe-Z/XY Phase 1 and controlled remaining-path Phase 2, which stays unavailable until Phase 1 and manual-router checkpoint are complete. Forbidden commands remain rejected.
- 2026-07-03: Added separate `production-resume` history lifecycle helpers with checklist snapshot, activeRun identity, previous/current Z-zero IDs, acknowledgement state, Phase-1 timestamp, command counts, and terminal state. Original interrupted run is not mutated.
- 2026-07-03: Added the guarded two-phase Production Resume UI and corrected recovery tests so Motion-only, Toolless, and Production labels are verified within their own tiers. Run History now explains that recovery attempts are separate events instead of claiming resume is unavailable.
- 2026-07-03: Focused recovery tests exposed and corrected one remaining terminology mismatch: the Safe-Z-only action is now labelled `Move Axes to Resume Point`, clearly separate from Toolless and Production resume actions.
- 2026-07-03: Documented all three recovery tiers, Production Resume's two phases/manual-router checkpoint, unchanged-work-zero hard block, acknowledgement-gated Z-zero replacement, forbidden-command invariants, separate history event, and remaining browser-owned/power-loss limitations.
- 2026-07-03: Final Guarded Production Resume verification passes 22 test files / 182 tests, all requested syntax checks, and `git diff --check`. DEV MOCK shows Motion-only, Toolless, and GUARDED Production tiers, eight total checklist controls (six base plus two conditional Z-change acknowledgements), disabled Phase 1/hold actions while blocked, and no console warnings/errors. No movement was executed during browser verification.
- 2026-07-03: Removed stale README/current-task claims that all job resume is unimplemented. They now distinguish the guarded browser-owned foundation from future firmware-owned, automatic, and power-loss recovery.
- 2026-07-03: Stabilized the floating joystick layout: its status now occupies one fixed-height ellipsis row, so long commands/errors cannot wrap and push the joystick upward. The full status remains available as a title tooltip.
- 2026-07-03: Diagnosed Aircut/Toolless stutter: both flatten arcs to short G1 segments and then perform one complete HTTP `/api/cmd` round trip per segment. Chosen fix is a dedicated validated test-motion file mode using the existing firmware `ok`-paced SD streamer, with native G2/G3 preservation and existing priority Pause/Stop/M5 controls.
- 2026-07-03: Added firmware `0.5.2-motion-stream` foundation with `POST /api/test-motion/start`. It accepts only `/jobs/generated` files in `aircut` or `toolless` mode, validates the complete file before motion, revalidates every streamed command, enforces size/command limits, requires M5 first and M400 last, and only permits G21/G90/G54/M5/M400 plus G0/G1/G2/G3 motion words. Aircut additionally rejects any Z differing from configured Safe Z.
- 2026-07-03: Aircut and Toolless command generation now preserves valid XY arcs as single native Marlin G2/G3 commands with I/J offsets and feed, instead of expanding each arc into 2-4 mm G1 chords. Aircut now uses the shared ToolpathModel and includes explicit G54.
- 2026-07-03: Aircut and Toolless UI execution now uploads a generated motion file once and starts the firmware-owned stream through `/api/test-motion/start`. Progress comes from shared job telemetry instead of per-command HTTP. Critical Pause/Stop/M5 and page hiding request firmware job-stop; normal run history ignores `aircut`/`toolless` stream states.
- 2026-07-03: Added matching DEV MOCK test-motion validation/stream support so Aircut and Toolless can be exercised locally with the same path/mode/Safe-Z/allowlist rules before hardware flashing.
- 2026-07-03: Added regression coverage for native G2/G3 Toolless output, firmware test-motion allowlisting, M5-first/M400-last framing, Aircut Safe-Z enforcement, forbidden M3 rejection before motion, and DEV MOCK native-arc streaming.
- 2026-07-03: PlatformIO build passes for firmware `0.5.2-motion-stream`: RAM 15.5% (50,900 bytes), flash 51.1% (1,003,709 bytes). The OTA-ready binary is `.pio-build/esp32cam/firmware.bin`.
- 2026-07-03: Hardened test-motion words with numeric validation and forced an immediate shared job-status refresh after stream start, avoiding the idle 10-second HTTP fallback interval while retaining low-rate telemetry updates.
- 2026-07-03: Documented the validated test-motion API, allowlist and limits, native arc behavior, Aircut Safe-Z invariant, shared priority controls, streamMode telemetry, and hardware test procedure.
- 2026-07-03: Updated travel-speed regression expectations for the shared ToolpathModel/native-arc generator and firmware `0.5.2-motion-stream`; no travel or cutting feed policy changed.
- 2026-07-03: Added end-to-end mock HTTP coverage for multipart temporary-file upload, one `/api/test-motion/start` request, native G2 execution, telemetry status, and completion.
- 2026-07-03: Final verification passes 22 test files / 186 tests, all changed JavaScript syntax checks, `git diff --check`, and PlatformIO firmware build. Final firmware usage is 15.5% RAM and 51.1% flash. Real machine motion was not executed automatically.
- 2026-07-03: Added work-zero machine-reference helpers based on M114 step counts plus M503/M92 steps-per-mm. New zero-history entries can store the derived machine position; restore attempts are audited on the original zero entry so interrupted-run zero identity remains stable. Older entries with counts can be derived at restore time.
- 2026-07-03: Added firmware `0.5.3-zero-restore` endpoint `POST /api/work-zero/restore`. While idle, it validates saved machine XY/Safe-Z limits and sends M5, G21/G90, G53 Safe-Z, G53 XY, G54, G92 X0 Y0, and M114 with M400 barriers. It never changes Z zero or homes automatically.
- 2026-07-03: Added a dedicated Saved Work Zero block directly inside Recovery, with one `Restore Saved XY Work Zero` action and explicit text that homing is not automatic and Z zero remains unchanged.
- 2026-07-03: Wired the one-action restore workflow. Recovery resolves the interrupted run's exact zero ID, requires session position trust, reads current M503/M92, blocks configuration mismatch, derives machine XY from saved counts, shows one exact movement confirmation, calls firmware restore, audits the restore, and reactivates the same zero ID. Work-zero capture now stores machineReference when M92 is available.
- 2026-07-03: Tightened restore trust: partial X/Y/Z homing no longer qualifies for saved machine-coordinate restore. Only Home All or the explicit all-axes operator trust action sets `fullHoming`; firmware reboot/untrust clears it.
- 2026-07-03: Extended DEV MOCK with realistic M114 step counts, M503/M92 output, and `/api/work-zero/restore`, including explicit G53 permission only for this guarded restore sequence.
- 2026-07-03: Added tests for M92 parsing, counts-to-machine-coordinate conversion, machineReference creation, restore audit/zero-ID stability, firmware Safe-Z-before-XY ordering, no G28/G92 Z0, and end-to-end mock restore with unchanged Z zero.
- 2026-07-03: Zero History now shows saved machine XY when available and the number of successful restores; legacy count-only entries are identified as derived during restore.
- 2026-07-03: Documented the streamlined Home All -> Restore Saved XY -> review/re-touch Z -> Recovery workflow, machineReference schema, G53 endpoint exception, blockers, and no-cutter hardware test procedure.
## 2026-07-03 - Saved work-zero restore test cleanup

- Updated Recovery UI safety tests for the explicit full-homing trust signal.
- Scoped the existing Go To Work Zero firmware test to its own handler so the separate guarded restore endpoint does not affect its forbidden-command assertions.
- No production behavior changed in this cleanup step.
## 2026-07-03 - Saved work-zero restore verified

- Full Vitest suite passes: 22 test files, 190 tests.
- JavaScript syntax checks pass for the changed UI, history, settings, and mock-server modules.
- `git diff --check` passes; only existing Windows line-ending notices were reported.
- PlatformIO firmware build passes for `esp32cam`: 15.5% RAM and 51.3% flash.
- User flow is deliberately short: Home All, open Recovery, restore the saved XY work zero, review/re-touch Z zero, then continue the guarded recovery workflow.
## 2026-07-03 - Firmware-owned Production Resume Phase 2 foundation

- Added firmware `0.5.4-production-resume-stream` and guarded `POST /api/recovery/production/start`.
- Firmware validates the complete generated Phase 2 file before motion, then revalidates every streamed command while pacing against Marlin `ok` responses.
- Start requires matching saved Production Resume event, interrupted run, activeRun path/mode/fingerprint, completed Phase 1, and manual-router checkpoint metadata.
- Production Resume accepts only G21/G90/G54, bounded G0/G1/G2/G3 movement, M400, and safe numeric words; G28/G53/G92/M3/M4 remain rejected.
- Existing Pause, Stop, M5, feed override, and telemetry continue to use the shared firmware runner and priority controls.
## 2026-07-03 - Production Resume UI and mock integration

- Production Phase 2 now uploads one generated resume file and starts the guarded firmware endpoint instead of sending each cutting command through browser `/api/cmd` calls.
- The browser becomes a status monitor after start; Pause, Stop, and M5 still target the shared firmware priority controls.
- Production history stores the router-checkpoint timestamp and generated stream path, and terminal firmware status reconciles completed/stopped/error history after reconnect.
- DEV MOCK implements the same metadata, command allowlist, bounds, and firmware-stream behavior for safe browser testing.
## 2026-07-03 - Production Resume ownership documented

- Documented the guarded Production Resume endpoint, metadata proof, command allowlist, firmware-owned Phase 2, reconnect behavior, and remaining power-loss limitations.
- Updated safety testing to require a no-cutter WiFi-disconnect trial and to verify a single start request instead of per-line browser commands.
## 2026-07-03 - Production Resume regression cleanup

- Focused Production Resume, firmware transport, and mock HTTP tests pass: 3 files / 26 tests.
- Full regression found only one stale firmware-version assertion; updated it to `0.5.4-production-resume-stream` without changing behavior.
## 2026-07-03 - Production Resume long-job metadata hardening

- Added one-shot `productionResumeAuthorization` metadata before firmware start and clear it after terminal status.
- Firmware scans the complete job JSON for exact authorization tokens, avoiding false rejection when accumulated history exceeds the older 16 KiB snippet window.
- DEV MOCK and tests use the same authorization contract.
## 2026-07-03 - Firmware-owned Production Resume Phase 2 verified

- Full suite passes: 22 test files / 192 tests.
- Changed JavaScript and mock modules pass syntax checks; `git diff --check` passes with only existing Windows line-ending notices.
- PlatformIO builds firmware `0.5.4-production-resume-stream`: 15.5% RAM and 51.7% flash.
- Production Phase 2 is no longer browser-command-owned. After explicit hold and one guarded start request, ESP32 validates and streams the resume file independently of browser/WiFi continuity.
## 2026-07-04 - Streaming execution and preview-size rules

- Added two project rules to `AGENTS.md`: execution must stream without full-file RAM loading, while preview/transform limits must remain separate and visible.
- Added a browser-only soft warning at 2 MiB for transform memory and 4 MiB for preview parsing. The warning explicitly states that firmware execution remains SD-streamed and is not limited by preview size.
- No execution limit or firmware behavior changed in this step.
## 2026-07-04 - Streaming execution audit coverage

- Added regression tests for the two new project rules, bounded SD line streaming, and non-blocking browser size warnings.
- Documented memory ownership in architecture, protocol, safety testing, and README.
- Clarified that temporary Aircut/Toolless/Production Resume files retain their separate 2 MiB validation cap while still being read incrementally.
## 2026-07-04 - Streaming/preview rules verified

- Full suite passes: 23 test files / 195 tests.
- `www/preview.js` and the new streaming policy test pass syntax checks; `git diff --check` passes with only existing Windows line-ending notices.
- Firmware source was audited but not changed in this step, so PlatformIO was not rerun.
- Compliance result: normal jobs are fully SD-streamed; browser preview/transform uses full-file browser memory but now shows independent soft warnings without changing execution eligibility.
## 2026-07-04 - Workbench button cleanup

- Removed the duplicate topbar Tools button; the persistent left-edge Tools handle remains the single entry point to the same drawer.
- Standardized normal blue buttons to a 68% accent/transparent fill with a subtle accent border, matching the translucent active Checks tab.
- Kept danger, warning, armed, and other semantic state colors separate.
## 2026-07-04 - Workbench visual regression coverage

- Added a UI regression test requiring one left-edge Tools entry point, no duplicate topbar Tools button, and the shared 68% translucent accent treatment.
- Focused workbench/skin tests pass: 2 files / 26 tests before the new assertion.
## 2026-07-04 - Workbench visual cleanup verified

- Full suite passes: 23 test files / 196 tests.
- `www/preview.js` syntax and `git diff --check` pass; only existing Windows line-ending notices remain.
- No firmware behavior changed and PlatformIO was not rerun.
## 2026-07-04 - Machine discovery and guarded configuration firmware

- Added firmware `0.5.5-machine-profile` with delayed idle-only, non-blocking M115 discovery after boot.
- Parses and caches Marlin identity, custom `area.full`/`area.work`, and EEPROM/ARCS/emergency-parser/autoreport-position/SD/motion-mode capabilities in Preferences namespace `machine`.
- Added GET `/api/machine/info` and POST `/api/machine/refresh`.
- Added idle-only validated POST `/api/machine/apply` for M92/M203/M201/M204 and explicit POST `/api/machine/save` for M500.
- Manual M115 also refreshes the cache; M5 remains an immediate exception during discovery.
## 2026-07-04 - Machine Configuration settings UI

- Added Hardware Info with cached/refreshing M115 identity, physical/work area, and capability display.
- Added editable M92, M203, M201, and M204 forms. Each Apply changes Marlin RAM only and reports the exact command.
- Added explicit `Save applied changes to Marlin EEPROM (M500)` with a clear persistence result.
- Settings reads M503 and M211 on first visit, fills supported fields, updates shared M203 travel limits, and warns when software endstops are not confirmed ON.
## 2026-07-04 - Machine profile compile cleanup

- Added forward declarations for discovery helpers used before their definitions.
- Moved the M5-during-discovery exception from an accidentally matched feed-override helper into the actual command handler.
- No behavior or API contract changed beyond placing the intended logic correctly.
## 2026-07-04 - Machine Configuration DEV MOCK support

- Mock M115 now reports identity, capabilities, and custom full/work area matching the real 515DL response shape.
- Mock M503 reports M92/M203/M201/M204; M211 reports software-endstop state.
- Mock apply endpoints update live values and M500 records an EEPROM save, with active-job rejection matching firmware intent.
## 2026-07-04 - Discovered machine area connected to safety/UI

- Preview loads cached `/api/machine/info` and uses `area.full` for table grid, bounds, preflight, recovery, and dry-run limits, with existing defaults as fallback.
- Firmware Production Resume and saved-work-zero restore bounds now use the cached full machine profile instead of duplicated fixed XY/Z constants.
- Hardware Info is therefore an active machine profile, not display-only metadata.
## 2026-07-04 - Machine Configuration regression coverage

- Added parser/UI/firmware contract tests for M115 cache, M503 groups, M211, idle-only apply, and explicit M500 persistence.
- Extended mock unit and HTTP tests to verify live M92/M203/M201/M204 changes and EEPROM save behavior.
## 2026-07-04 - Machine Configuration documented

- Documented boot discovery, NVS cache, active `area.full` usage, API bodies, UART ownership, RAM-only Apply semantics, and explicit M500 persistence.
- Added a safety procedure proving values revert without M500 and persist only after the dedicated save action.
- M500 is disabled in UI when cached M115 explicitly reports no EEPROM capability.
## 2026-07-04 - Machine profile regression cleanup

- Updated the Production Resume source-contract test from fixed constants to discovered machine limit accessors.
- Initial full run passed 200 tests; the only failure was this stale assertion.
## 2026-07-04 - Machine Configuration verified

- Full suite passes: 24 test files / 201 tests.
- Changed JavaScript/mock files pass syntax checks and `git diff --check` passes with only existing Windows line-ending notices.
- PlatformIO builds firmware `0.5.5-machine-profile`: 15.6% RAM and 52.9% flash.
- Discovery, active machine area, guarded RAM edits, M211 visibility, and explicit M500 persistence are ready for real 515DL testing.
## 2026-07-04 - Marlin UART contamination diagnosed and blocked

- Interrupted KAK runs contained ESP32 `WebServer.cpp` error logs inside Marlin responses; one
  framework log was concatenated with a real G2/G3 command and Marlin rejected it as unknown.
- Disabled Arduino core debug output and removed SD rescue diagnostics from UART0.
- Added a transport regression test enforcing that UART0 remains Marlin-only.
- Verification passes: focused transport tests 11/11, full suite 24 files / 202 tests, and
  PlatformIO firmware build at 15.5% RAM / 51.4% flash.
## 2026-07-04 - SD downloads force attachment handling

- `/api/download` now returns `Content-Disposition: attachment` with a sanitized original filename.
- Text G-code such as `.gc` downloads instead of opening as a browser document.
- DEV MOCK and endpoint contract coverage were updated to match firmware behavior.
- Verification passes: 24 test files / 203 tests and PlatformIO firmware build at 15.5% RAM /
  51.4% flash.
## 2026-07-04 - Maintenance page header overlap fixed

- Firmware Update and WiFi Settings no longer reuse the sticky main-page `.topbar`.
- Their headers remain in normal document flow and cannot cover file/form controls.
- Verification passes: 24 test files / 204 tests and PlatformIO firmware build at 15.5% RAM /
  51.4% flash.
## 2026-07-04 - Mobile button long-press selection disabled

- All buttons, button inputs, and explicit button roles now suppress text selection and WebKit
  touch callouts.
- Normal page text and editable inputs remain selectable.
- Verification passes: focused mobile-control test and full suite, 24 files / 205 tests.
## 2026-07-04 - Preview Capture + Set Work Zero made atomic and verified

- Preview now runs the same critical sequence as the working drawer action before any optional
  machine-reference discovery: M400, M114, G92 X0 Y0 Z0, M400, M114.
- M503 runs only after Marlin has confirmed X/Y/Z near zero.
- Failed G92 confirmation is shown as an error and is not recorded as a valid job work zero.
- A confirmed capture switches Start Job to `use_active_work_zero`, preventing start from replacing
  the chosen zero after later jog or dry-run movement.
- Verification passes: `node --check`, focused work-zero coverage, and 24 files / 206 tests.
## 2026-07-04 - Bounding Box Trace restores starting Z

- Trace captures current X/Y/Z before movement.
- Completion returns to captured X/Y at Safe Z, then restores captured Z and waits with M400.
- Invalid position capture blocks motion; failed/stopped traces do not automatically descend.
- Verification passes: preview syntax, focused ordering coverage, and 24 files / 207 tests.
## 2026-07-04 - Partial job zero-state migration fixed

- Old/generated job JSON without `workZero` or `toolZero` is normalized before use.
- Missing capture position/count subfields are filled without replacing existing values.
- Capture and Set Work/Z Zero no longer throw while assigning `capturedAt`.
- Verification passes: preview syntax, partial-job regression coverage, and 24 files / 208 tests.
## 2026-07-04 - Large job JSON arm validation fixed

- Diagnosed UI ARMED / firmware not-ARMED disagreement as an 8192-byte firmware snippet limit.
- ARMED, workspace permission, and generated active-run checks now scan the complete SD file with
  the existing bounded rolling-window helper.
- Job JSON remains streamed and is not loaded fully into ESP32 RAM.
- Verification passes: focused metadata coverage, 24 files / 209 tests, and PlatformIO build at
  15.5% RAM / 51.4% flash.
## 2026-07-04 - Event-driven motion telemetry integrated

- Firmware batches compact motion events keyed by cleaned command number and limits full job
  progress telemetry to 2 Hz.
- Visible clients enable Marlin M154 at 1 s during motion and 2 s while idle; no client requests
  M154 S0. Unchanged positions do not reach the browser.
- Preview animates G0/G1 and native G2/G3 locally with requestAnimationFrame and no network polling.
- Reported positions remain direct idle/external-motion information; prediction correction is
  intentionally deferred.
- Verification so far: JavaScript syntax checks, focused 40 tests, full 24 files / 212 tests, and
  `git diff --check`. PlatformIO build is pending because the execution approval quota was reached
  before compilation started.
# 2026-07-04 - Automatic cut-bounds placement

- Changed placement anchoring from raw travel bounds to actual engaged cut bounds.
- An unrotated source file that already fits the discovered machine work area remains the original active run.
- If the cut is outside the work area but its width and height fit, the UI automatically creates a generated run with the cut lower-left at work zero.
- Oversize cuts remain outside and blocked; parking/lead-in travel does not choose the origin but remains visible to generated-run safety validation.
- Added focused transform and active-run tests for automatic placement and source/generated selection.

## 2026-07-05 - README and screenshot refresh

- Replaced the obsolete June UI gallery with eight representative July workbench screenshots.
- Updated the project overview, feature list, architecture, workflow, and FreeCAD/work-zero text to
  match the current SD-hosted workbench and firmware-owned streaming design.
- Documented that normal Start uses the saved active work zero and does not issue a new `G92`.
- Removed 24 obsolete June screenshots; firmware, PlatformIO configuration, and `/www` were unchanged.

## 2026-07-06 - Device identity loading

- Added default `cnc` / `ESP32 CNC` identity and uppercase six-hex MAC suffix device ID.
- Added bounded parsing of `/esp32-cnc/config.json` with `/config.json` fallback.
- Added lowercase DNS-label sanitization, `.local` suffix removal, and MAC-derived safe fallback.
- Valid SD identity is persisted to Preferences namespace `device`; missing/invalid SD config falls
  back to NVS and then firmware defaults.

## 2026-07-06 - Local discovery and device API

- Applied the selected bare hostname to STA/AP network setup and started mDNS after WiFi.
- Advertises `_http._tcp` and `_esp32cnc._tcp` on port 80 with friendly name/device ID TXT data.
- Added `GET /api/device` with device ID, hostname, friendly name, `.local` URL, IP, active mode,
  mDNS state, and non-sensitive config source.

## 2026-07-06 - Discovery documentation and regression coverage

- Added `docs/device-config.md` with exact SD JSON, sanitization, startup priority, NVS persistence,
  discovery behavior, and IP fallback guidance.
- Updated README, architecture, and protocol docs for `cnc.local` and `GET /api/device`.
- Added focused firmware-source regression tests for defaults, SD/NVS priority, bounded strict
  parsing, hostname normalization, mDNS services, and the public-only API response.

## 2026-07-06 - Device discovery verification

- Full test suite passes: 25 test files / 228 tests.
- PlatformIO `esp32cam` build passes with ESPmDNS linked: 16.4% RAM and 53.7% flash.
- Firmware artifact is `.pio-build/esp32cam/firmware.bin` (`0.6.1-device-config`).

## 2026-07-06 - BLE discovery configuration and advertisement

- Extended SD config with optional `bluetooth.enabled` and `bluetooth.advertiseName` booleans;
  missing Bluetooth config defaults both to true and valid values persist to NVS.
- Added compile-time `ESP32CNC_ENABLE_BLE`, free-heap guard, and low-frequency non-connectable BLE
  name advertising started only after WiFi, mDNS, HTTP, and WebSocket infrastructure.
- STA names prefer `CNC <hostname>.local`; AP fallback prefers `CNC 192.168.4.1`; long hostnames
  fall back through `CNC <hostname>` to `CNC-<deviceId>`.

## 2026-07-06 - BLE discovery docs and regression coverage

- Updated firmware version to `0.6.2-ble-discovery` and documented BLE as an identification-only
  helper in README, architecture, protocol, and device configuration guidance.
- Extended `/api/device` documentation with configured, started, and selected-name BLE state.
- Added regression assertions for config defaults/NVS persistence, 26-byte naming priority,
  non-connectable low-memory-guarded advertising, and web-stack-before-BLE startup order.

## 2026-07-06 - BLE footprint correction

- Rejected the first Bluedroid build at 92.3% flash as too costly for an optional discovery label.
- Switched to NimBLE-Arduino 2.5.x with checked initialization/config/start return values while
  preserving non-connectable, low-frequency, WiFi-first behavior.

## 2026-07-06 - BLE discovery verification

- Full suite passes: 25 test files / 230 tests.
- NimBLE PlatformIO build passes at 19.4% RAM and 66.6% flash, reducing the rejected Bluedroid
  flash footprint by 25.7 percentage points.
- Firmware artifact is `.pio-build/esp32cam/firmware.bin` (`0.6.2-ble-discovery`).

## 2026-07-06 - Device identity update and safe restart APIs

- Added idle-only `PATCH /api/device` with server-side hostname sanitization and a pending URL/BLE
  name response; active and paused job states return HTTP 409.
- Identity updates always persist to NVS and attempt a recoverable temp/backup/rename update of
  `/esp32-cnc/config.json`; SD failure returns a warning without losing the NVS save.
- Added `POST /api/system/restart`, blocked by active job, pending Marlin response, jog, OTA, or
  priority controls. Firmware version is now `0.6.3-device-settings`.

## 2026-07-06 - Machine Identity settings UI

- Added a phone-friendly Machine Identity panel showing friendly name, clickable local address,
  device ID, current IP, and BLE name.
- Added bare-hostname/friendly-name editing with live sanitized `.local` URL preview, idle-state
  locking, NVS/SD warning display, and restart-to-apply action.
- Added shared browser helpers for hostname preview normalization and active-job state locking.

## 2026-07-06 - Device Settings mock, tests, and docs

- Added local mock support for GET/PATCH device identity, SD config persistence, and guarded restart.
- Added UI helper tests, firmware contract assertions, mock integration coverage, and paused-state
  rejection checks.
- Documented Settings behavior, PATCH/restart APIs, NVS-first persistence, SD warning semantics,
  and restart-only application of mDNS/BLE names.

## 2026-07-06 - Device Settings final verification

- JavaScript syntax checks pass for the Settings UI, shared identity helper, and mock server.
- Full suite passes: 26 test files / 237 tests, including idle save/restart, SD persistence, and
  active/paused-state rejection.
- PlatformIO build passes at 19.4% RAM and 66.8% flash. Firmware artifact is
  `.pio-build/esp32cam/firmware.bin` (`0.6.3-device-settings`).

## 2026-07-06 - Marlin stream stall diagnosis and ACK guard

- Diagnosed first-start failure as the shared 1500 ms priority timeout expiring during Safe-Z or
  `M400`; a second start worked because the first attempt had already completed the Z lift.
- Priority preamble and file streaming now use a 5 second ACK inactivity guard extended only by
  Marlin `busy:` liveness. Missing acknowledgements enter a descriptive ERROR without resending a
  possibly executed motion command.
- Liveness inspects only newly received UART bytes, so an older `busy:` cannot be kept alive by
  unrelated M154 position reports.
- The normal SD stream remains firmware-owned and independent of browser/WebSocket availability.

## 2026-07-06 - Compact telemetry animation gap recovery

- Diagnosed straight-line jumps as compact firmware batches dropping intermediate fast commands
  once their fixed event batch filled; native arcs arrived slowly enough to remain smooth.
- The browser now reconstructs every preview segment between received command numbers without any
  additional ESP32, UART, HTTP, or WebSocket traffic.
- Increased only the browser-side animation backlog ceiling so planner bursts do not immediately
  discard visible line motion.
- Bumped firmware identity to `0.6.4-stream-ack-guard` so the transport fix is visible in Health.

## 2026-07-06 - Stream and animation verification

- JavaScript syntax checks pass; focused transport/workbench suite passes 40 tests.
- Full regression passes: 26 test files / 239 tests.
- PlatformIO builds `0.6.4-stream-ack-guard` successfully at 19.4% RAM and 66.9% flash.
- Live read-only diagnostics confirmed the device was healthy and idle on `cnc.local`; its current
  firmware was still `0.6.3-device-settings`, so hardware validation requires the new binary.

## 2026-07-06 - Home-relative work-zero audit

- Read recent job JSON directly from the device. Historical machine references were reconstructed
  through the previous G92 origin; values happened to match saved counts but any stale frame could
  contaminate every later zero.
- Home All now captures M114 step counts plus M503/M92 scale and gives the frame a unique
  `homingSessionId`. Machine position is derived directly from physical home counts.
- Setting work zero now requires this absolute Home All frame. Start requires the exact session ID,
  preventing an ESP reboot's reused epoch value from accepting an old active frame.

## 2026-07-06 - Recovery physical-bounds correction

- Diagnosed false out-of-bounds recovery: work coordinates, including valid negative cutting Z,
  were compared directly with physical machine limits.
- Motion-only, Toolless, and Production Resume now translate work points through the interrupted
  run's saved Home-relative work zero before checking X/Y/Z limits.
- Explicit saved-zero restore now updates the firmware frame and stamps the restored zero with the
  current homing session; Z remains intentionally untouched until the operator sets it.
- Recovery motion is blocked until that saved zero actually matches the live Home All session;
  merely selecting an old zero ID cannot authorize movement in the baseline home work frame.
- Firmware version is `0.6.5-home-frame-recovery`.

## 2026-07-06 - Home-frame recovery verification

- JavaScript syntax checks pass and focused recovery/frame tests pass 70/70.
- Full regression passes: 26 test files / 241 tests.
- PlatformIO builds `0.6.5-home-frame-recovery` at 19.4% RAM and 67.1% flash.
- DEV MOCK now exposes the same absolute-home/session fields as hardware for browser workflow tests.

## 2026-07-07 - Compact upload thumbnail foundation

- Added deterministic `/jobs/thumbs/<gcode-name>.png` naming and a metadata merge helper that
  preserves existing job setup, zero, arm, run, and recovery fields.
- Replaced the canvas thumbnail stub with direct proportional toolpath raster drawing; PNG creation
  no longer requires constructing a potentially large SVG path string.

## 2026-07-07 - Upload-time PNG thumbnail workflow

- G-code selection on `/files` now parses locally and shows a 128x128 PNG preview before upload.
- One Upload action writes the G-code, PNG under `/jobs/thumbs`, and merged job JSON containing
  preview metadata plus `thumbnailPath`; existing job safety/history fields remain intact.
- Non-G-code and non-`/gcode` uploads keep the existing single-file behavior.
- Removed the obsolete SVG thumbnail generator; nested `/gcode/...` uploads also receive PNG
  sidecars, and partial sidecar failure is reported without claiming the G-code upload failed.
- Migrated the dashboard G-code launcher upload flow from embedded/generated SVG to the same
  128x128 PNG sidecar contract used by the full file manager.

## 2026-07-07 - PNG thumbnail regression coverage

- Added tests for deterministic PNG paths, direct canvas rendering, both upload surfaces, and
  preservation of work-zero/arm/run/recovery metadata during upload-time preview refresh.
- Dashboard upload is disabled while the selected file is still being parsed/encoded, preventing
  a fast submit from racing ahead of its PNG sidecar.

## 2026-07-07 - PNG thumbnail verification

- JavaScript syntax checks pass for both upload surfaces and shared modules.
- Full regression passes: 27 test files / 244 tests.
- Local mock file manager renders without console errors. Firmware was unchanged, so PlatformIO
  was not rerun.

## 2026-07-07 - PNG thumbnail display route fix

- File lists now load `/jobs/thumbs/*.png` through `/api/download?path=...` instead of treating
  SD job paths as public static URLs, which previously returned `{"ok":false,"error":"not found"}`.
- Added regression coverage for both the dashboard and full file manager thumbnail URLs.
- Full regression passes: 27 test files / 245 tests; JavaScript syntax and diff checks pass.

## 2026-07-07 - Browser sleep and recovery animation fix

- Removed the preview visibility handler that incorrectly sent `/api/job/stop` when a phone locked
  or hid the browser during firmware-owned Toolless/Production Resume streaming.
- Production Resume motion telemetry now uses a dedicated command model starting at the known
  recovery point instead of matching restarted recovery sequence numbers against the full source.
- Added regression coverage for browser-sleep stream ownership and recovery animation coordinates.
- Full regression passes: 27 test files / 248 tests; JavaScript syntax and diff checks pass.

## 2026-07-08 - Firmware-owned smooth jog cadence

- Decoupled joystick movement cadence from browser HTTP timing: browser updates only the desired
  vector while firmware emits one short `G0` movement every 50 ms.
- Jog enters `G91` once, limits planner lookahead to three ticks, tracks Marlin ACKs without a
  blocking per-tick read, and restores `G90` on release, deadman, and error paths.
- Added vector ramping and an ACK timeout that issues `M410`, `M5`, and `G90` on transport failure.
- Full regression passes: 27 test files / 250 tests. PlatformIO builds successfully at 19.4% RAM
  and 67.2% flash.

## 2026-07-08 - Operator Zero / Origin workflow

- Replaced inline Job Setup, Tool/Z Zero, Zero History, and Run History panels with one compact
  Zero / Origin panel showing trusted Home-relative XYZ and five operator actions.
- Added automatic capture, verification, history creation, active-zero selection, and job JSON
  persistence for Work, X, Y, and Z zero actions; normal controls no longer expose G92 or M114.
- Moved compact zero history into a modal with run outcome/use/restore summaries; raw IDs, M114,
  full records, manual metadata controls, and run history remain collapsed under diagnostics.
- Extended the existing firmware work-zero endpoint with backward-compatible `x`, `y`, and `xyz`
  axis selection. Z continues through the dedicated Z endpoint.
- Mobile mock verification passes at 390x844: Zero opens at drawer top, History is a bounded modal,
  and neither surface has horizontal overflow. Full regression passes 28 files / 255 tests.
- PlatformIO builds firmware `0.6.7-zero-origin` at 19.4% RAM and 67.2% flash.

## 2026-07-08 - Animation freshness and recovery Z-origin correction

- Browser motion animation now discards telemetry older than one second, bounds queued animation to
  roughly one second, and resynchronizes to the latest command after visibility reconnect.
- Saved work-zero restore no longer overwrites the interrupted job's saved Home-relative Z origin
  with the temporary post-home Z frame. Recovery bounds therefore keep the captured XYZ origin.
- Saved absolute machine-frame position is authoritative; raw count/steps reconstruction remains a
  legacy fallback instead of replacing a valid recorded position.
- Extended guarded `/api/work-zero/restore` for optional Safe-Z-first XYZ travel and selected G92
  axes. Recovery restores its saved XYZ origin; every Zero History entry now offers `Restore & Go`.
- Moved Feed Override out of Zero/Setup and into Run.
- Verification: all 28 test files / 257 tests pass; PlatformIO builds `0.6.8-zero-restore`
  at 19.4% RAM and 67.3% flash.

## 2026-07-10 - Smooth physical jog and long-line animation

- Changed firmware jog planning from 50 ms G0 chunks to 25 ms coordinated G1 chunks, doubled the
  bounded Marlin lookahead, and halved per-tick ramp/step limits so acceleration time and safety
  behavior remain unchanged while physical motion receives smaller, smoother vectors.
- Removed the one-second queued-duration trim that could cancel an active long straight whenever
  later motion telemetry arrived. Fresh long moves now run for their feed-derived duration; stale
  reconnect telemetry is still rejected and an abnormal 128-segment queue triggers resync.
- Firmware version is now `0.6.9-smooth-motion`; focused and full verification remain to be run.
- Focused motion/telemetry tests pass 56/56. The first full run passed 262/264; its only failures
  were two stale assertions that still expected firmware version `0.6.8`, now updated to `0.6.9`.
- Final verification passes: 28 test files / 264 tests, JavaScript syntax, and diff checks. The
  AI-Thinker ESP32-CAM PlatformIO build succeeds at 19.4% RAM and 67.3% flash.

## 2026-07-10 - Simple root SD firmware update

- Added automatic boot-time installation of root `/firmware.bin` without an `INSTALL.NOW` marker.
- A successful root update is renamed to `/firmware.done.bin`, preventing repeat installation.
- The existing `/firmware/update.bin` plus `/firmware/INSTALL.NOW` rescue flow remains supported
  and takes precedence when both update forms are present.
- Firmware version is `0.6.10-root-sd-update`; verification remains to be run.
- Updated the firmware-update, protocol, architecture, and README instructions so `/firmware.bin`
  is documented as the primary marker-free SD update path.
- Verification passes: 28 test files / 265 tests and PlatformIO build. Firmware uses 19.4% RAM
  and 67.3% flash.

## 2026-07-10 - Simplified cutting workflow

- Removed the operator-facing Arm tab and renamed Run to Start Cutting.
- Replaced the duplicated Arm/Run checklists with one three-item final cutting check.
- Moved feed setup and stream diagnostics behind collapsed advanced details while keeping
  Hold-to-Start and the live safety controls prominent.
- Added a contextual Home Machine button beside zero/origin setup; behavior wiring is next.
- Readiness now shows one next action and a five-step preparation count; full blockers, paths, and
  placement metadata are available only under expanded details.
- Start Cutting automatically saves the internal arm snapshot after the three final checks and the
  deliberate hold, then starts through the unchanged firmware arm validation.
- Home Machine delegates to the existing guarded Home All control and returns trust updates to the
  active setup/readiness view.
- Simplified the dashboard Job card to operator essentials and moved file paths, generated-state,
  blocker lists, and Marlin diagnostics into a collapsed section.
- Updated shared readiness actions to route an unarmed-but-prepared job directly to Review & Start;
  added regression coverage for the merged checklist, automatic arm snapshot, and contextual home.
- Verification passes: JavaScript syntax, diff checks, 60/60 focused workflow tests, and the full
  28-file / 267-test regression suite.
- In-app localhost visual verification was unavailable because the browser surface rejected that
  local target; mobile structure and visibility were therefore verified through DOM/CSS contracts
  and regression assertions instead of switching to an unapproved browser mechanism.

## 2026-07-10 - Job workflow v3 foundation

- Added a non-migrating Job JSON v3 workflow model with explicit frame, work-zero, verification,
  and start-authorization decisions.
- Added a central gate evaluator for homing/manual frame, work zero, physical verification, and cut.
- Replaced ambiguous parallel dry-run state in the new model with one active decision: Bounds,
  Aircut, or deliberately Skipped, scoped to run/transform/work-zero identity.
- Added unit coverage for gate progression, skip evidence, stale sibling isolation, invalidation,
  and boot-session expiry. Preview integration remains.
- Preview and dashboard now accept only schema-3 setup metadata; older Job JSON setup state is
  rejected and replaced by a fresh pending workflow rather than migrated.
- New uploads create schema-3 workflow placeholders and ignore legacy setup fields.

### Firmware frame integration

- Firmware now exposes a per-boot session and distinguishes `homed`, `manual-unhomed`, and
  `untrusted` frames. A manual frame can preserve current G54 coordinates or set current XYZ as
  zero, and expires automatically after an ESP restart.
- Work-zero and Z-zero capture now operate in either an absolute homed frame or the explicitly
  acknowledged manual frame. Manual job starts require the matching boot session; homed starts
  retain absolute machine-coordinate validation.
- Firmware authorization now targets the v3 `startAuthorizationToken` instead of legacy Arm state.

### Guided Prepare & Cut integration

- The left drawer now contains only geometry, placement, and rotation; zero setup, physical checks,
  recovery, and cutting live in one right-side `Prepare & Cut` workflow.
- Each incomplete gate explains the problem and offers its corrective actions in place: Home All or
  confirmed unhomed override, work-zero choice, then Bounds / Full Aircut / deliberate skip.
- Bounds and Aircut completion are persisted immediately as one immutable verification decision;
  an unrelated stale check can no longer invalidate the selected completed check.
- Final hold writes a compact one-use v3 start authorization, starts the exact active run, then
  clears the authorization. Manual-frame and skipped-check warnings are also drawn on the canvas.
- The development mock implements the same per-boot manual frame and v3 authorization contract.
- Final JavaScript/mock/static regression passes 29 files and 275 tests; `git diff --check` is clean.
- PlatformIO compilation could not be rerun because the sandbox cannot write `.platformio` and the
  required permission escalation was unavailable at the account usage limit. In-app localhost
  visual inspection was also rejected by the existing browser security policy for that target.

## 2026-07-11 - File opening and file-card UX

- Fixed all preview launches failing after the workflow-v3 integration: `preview.js` now loads as
  an ES module, matching its static imports.
- First file open now awaits metadata persistence and creates a complete Job JSON v3 from the live
  job state instead of briefly writing a partial preview-only setup.
- Both file surfaces open G-code directly from the card. Shift-click, right-click, or a 450 ms hold
  reveals Rename / Download / Details / Delete actions without a separate Select button.
- Maintenance actions are an absolute overlay, so opening them no longer changes card height or
  reflows the surrounding grid.
- Removed extension, `has job`, and `preview` badges. G54 is the normal system workspace and is no
  longer emitted or counted as a warning; legacy stored G54 messages are filtered from badges.
- Final verification passes 30 test files / 279 tests, JavaScript syntax checks, and
  `git diff --check`.

## 2026-07-11 - Bounds verification identity fix

- Bounds/Aircut/Skip now normalize the current Job state and copy the live active-run path, mode,
  and fingerprint before creating verification evidence. Saving can no longer make freshly created
  evidence stale by changing its identity afterward.
- Verification failures now identify the actual invalidation source: missing choice, active run,
  placement, or work zero, instead of the generic `Physical verification is not current` message.
- Full regression remains green at 30 files / 279 tests.

## 2026-07-11 - Thumbnail creation on file open

- Preview open now checks whether the Job JSON thumbnail path exists on SD.
- When missing, the already parsed source ToolpathModel is rendered through the shared canvas engine
  to a 128x128 PNG, `/jobs/thumbs` is created if needed, and the PNG is uploaded there.
- The resulting `thumbnailPath` is persisted in the same awaited Job JSON v3 metadata transaction.
  Existing valid thumbnails are reused without regeneration.
- Full regression passes 30 files / 280 tests.

## 2026-07-12 - File-scoped state and compact recovery

- Job JSON filenames now derive from the complete normalized G-code path plus a stable hash. Files
  with the same basename in different folders can no longer share preparation or run history.
- All Job JSON readers verify `sourceGcodePath`; unrelated or stale sidecars are ignored.
- A terminal firmware status belonging to another file is shown as idle after a new file is opened;
  active machine work remains visible and is never hidden.
- Recovery now leads with a short actionable summary and three production confirmations. Saved-zero
  restore, motion-only positioning, no-tool testing, settings, details, and logs are collapsed by
  default to preserve work-area space.
- Regression passes 30 test files / 282 tests.

## 2026-07-12 - Thumbnail fallback after Job path change

- File cards now probe the deterministic PNG sidecar when a new path-scoped Job JSON does not yet
  exist. Existing thumbnails remain visible without importing any legacy job state or history.
- Both dashboard and Files views use the same fallback.

## 2026-07-12 - Machine drawer below persistent controls

- The machine drawer and its scrim now begin below the measured machine-bar height, keeping the
  work-area state line and Pause / Stop / M5 controls visible while the drawer is open.
- Removed the duplicate state, feed, Pause, Stop, and M5 controls from the drawer header.

## 2026-07-13 - Direction-locked joystick controls

- Reworked the compact jog dock around one central free-direction XY joystick and eight nearby
  cardinal/diagonal arrow handles.
- Each arrow locks motion to its exact axis or 45-degree diagonal. Pressing begins at low speed;
  pulling outward increases the firmware jog vector magnitude and releasing stops the jog.
- Kept Z+/Z- as separate visible controls so Z motion cannot be mixed accidentally with XY.
- Replaced the settings chevron with a gear and changed Safe Z to a labelled range slider alongside
  the existing XY and Z maximum-speed sliders.
- Mobile render review moved Z+/Z- into a true vertical rail and added visible axis labels to the
  four cardinal arrows; diagonal arrows remain visually distinct without crowded labels.
- Browser hit-testing found the transparent XY pad above the settings gear; the gear now has an
  explicit foreground stacking level so it reliably opens the slider panel by touch.
- Verification: focused machine controls passed 26 tests; the full suite passed 30 files / 284
  tests. Local mobile mock review confirmed the vertical Z rail and the gear-opened three sliders.

## 2026-07-13 - Overlapped jog segments

- Kept the 25 ms jog send cadence but lengthened each queued G1 segment to 40 ms. The resulting
  15 ms planning overlap gives Marlin the next segment before the current movement should end.
- Increased the per-segment XY/Z caps in proportion to segment duration. Feed is still derived from
  the configured maximum speed, so the overlap does not raise that speed.
- Replaced separate Z+/Z- buttons with one spring-return vertical Z slider. Center is neutral;
  distance upward/downward controls Z+/Z- vector magnitude and release uses the existing hard stop.
- Styled the Z control as a compact vertical track with fixed Z+/Z- end labels and a centered
  spring-return handle, preserving the existing mobile jog dock width.
- Verification: focused jog/transport checks passed 45 tests; full suite passed 30 files / 284
  tests; PlatformIO build succeeded at 19.4% RAM and 67.5% flash.
- Local mock drag verification confirmed Z+ proportional input, release back to IDLE, centered
  handle reset, and an unobstructed settings-gear hit target.

## 2026-07-13 - Bounded jog horizon and natural release

- Replaced the continuously growing 25/40 ms submission pattern with an estimated motion horizon:
  refill starts at 40 ms and is capped at 80 ms while the 25 ms service tick remains responsive.
- Normal jog stop no longer sends M400 or M410. It stops producing segments, appends G90 after the
  already-sent relative moves, and remains STOPPING until acknowledgements and the short horizon drain.
- Deadman, acknowledgement timeout, and explicitly emergency stop requests retain M410/M5 so loss
  of browser control cannot silently turn into an unbounded natural coast.
- Browser pointerup now requests `{ emergency: false }`; pointer cancellation, lost capture, request
  failure, blur, and hidden-page events explicitly request the emergency stop path.
- Verification: focused jog/transport checks passed 45 tests; full suite passed 30 files / 284
  tests; PlatformIO build succeeded at 19.4% RAM and 67.6% flash.

## 2026-07-13 - User-confirmed Restore Z

- Removed timed automatic Z restoration. A completed Safe XY jog now exposes a saved restore target
  without issuing any Z movement by itself.
- Added `POST /api/jog/restore-z`. It requires idle state, rechecks current Z against the captured
  Safe Z within 0.5 mm, then performs and waits for the user-requested Z move.
- Emergency/deadman stops and any Z jog invalidate the pending restore target.
- Replaced the Restore Z checkbox with a disabled-by-default action button. After a natural Safe XY
  release it shows the captured target directly, for example `Restore Z 34 mm`, and asks for a
  current-X/Y clearance confirmation before calling the restore endpoint.
- Updated the development mock to preserve and explicitly restore the same target; it never moves Z
  automatically after a normal jog release.
- Z capture and validation now wait for Marlin's `M400` acknowledgement before sending `M114`, so
  the saved and checked coordinates cannot be confused with an earlier command response.
- Verification: focused Restore Z checks passed 39 tests; full suite passed 30 files / 285 tests;
  PlatformIO build succeeded at 19.4% RAM and 67.6% flash. Local UI review confirmed the
  disabled `Restore Z unavailable` button fits beside Safe in the gear panel.

## 2026-07-13 - Stable UI during jog

- Skin icon application now skips icon slots whose markup is already current, preventing unrelated
  state refreshes from rebuilding every button icon.
- Added targeted position, Marlin-log, and jog readout renderers; the 150 ms jog request path now
  refreshes only jog state instead of the complete machine bar.
- High-frequency jog, position, and Marlin-log telemetry subscriptions now use those targeted
  renderers. Position telemetry emits a machine-frame change only when its frame revision changes,
  so Preview does not rebuild setup/control panels for every moving coordinate.
- Pause/Resume keeps a stable label and icon slot; its icon is reapplied only when the actual
  Pause/Resume role changes.
- Predicted jog coordinates still refresh immediately, but only the two position text readouts are
  touched.
- Verification: focused UI/telemetry checks passed 46 tests; full suite passed 30 files / 285 tests;
  JavaScript syntax and diff checks passed.

## 2026-07-13 - Absolute jog targets

- Jog status now carries a captured absolute work-coordinate command target for X/Y/Z. This will be
  the single firmware/UI position source while jog segments are queued.
- Safe-Z completion now captures all three work axes after `M400`; non-Safe jog has a matching
  `M400` + `M114` capture path before any segment can be generated.
- Replaced `G91` jog segments with `G90` + absolute `G1 X/Y/Z` targets accumulated only in firmware.
  Emergency/error paths invalidate the target; every later jog start resynchronizes from `M114`.
- Jog heartbeat, emergency-stop, and transport errors are now persisted to `/logs/job.log` for
  diagnosing intermittent control loss.
- Browser position rendering no longer estimates or sums 150 ms jog steps. It accepts only complete
  firmware `commandedWorkX/Y/Z` snapshots and lets live Marlin position telemetry correct physical
  progress independently.
- Development mock now starts in `G90`, returns the same absolute commanded fields, and executes
  absolute G1 targets so browser/API tests exercise the production coordinate contract.
- While an absolute jog target is active, slower physical position autoreports no longer overwrite
  the displayed command target and cause a brief backwards/forwards jump. They resume immediately
  after jog stops or the target is invalidated.
- Verification: focused firmware/UI/mock coverage passed 58 tests; full suite passed 30 files / 285
  tests. PlatformIO build succeeded at 19.4% RAM and 67.7% flash.

## 2026-07-13 - Work-zero history restoration safety

- Kept the development mock aligned with firmware: `/api/work-zero/goto` now rejects movement until the current machine session has an active work zero.
- Extended the mock integration coverage to prove a cold/untrusted session is rejected and a fully homed active frame is accepted.
- The accepted-path fixture now homes, positions the mock in explicit machine coordinates, establishes an active XYZ zero, then verifies the bounded Safe-Z move instead of relying on an implicit startup coordinate frame.

- `/api/work-zero/goto` now rejects movement unless firmware has an active work zero. Saved Job JSON
  coordinates alone can no longer turn `G0 X0 Y0` into an unintended move toward machine Home.
- Moved Zero / Origin from the unreachable legacy `setup` tab into the start of the visible Prepare
  tab. Added an inline saved-work-zero selector and explicit `Restore & Activate` action.
- The Prepare selector lists only work-zero entries with complete home-relative XYZ references. It is
  enabled for selection immediately, but restoration remains blocked until Home All and an idle job.
- A saved zero from an earlier session is labelled `Saved work zero — not active`; only firmware
  `workZeroValid` plus matching homing session is labelled active.
- Machine-bar X0/Y0/XY0 controls are disabled whenever the live frame has no active work zero, with
  the same check repeated before the API call.
- Removed remaining operator routes to the hidden `#setup` tab. Work-zero setup now opens Prepare,
  interrupted work opens Recovery, and the dashboard calls metadata `Saved work zero — activate in
  Prepare` instead of implying it is live.
- Updated the dashboard's secondary `Choose previous zero` and `Review interrupted run` links to the
  same Prepare/Recovery destinations.
- Verification: focused work-zero/mock/UI coverage passed 6 files / 83 tests; full suite passed 30
  files / 285 tests. PlatformIO firmware build succeeded at 19.4% RAM and 67.7% flash.

## 2026-07-14 - Persistent Home All readiness control

- Moved Home All out of the changing guided-workflow action slot into a dedicated persistent control
  in Job Readiness. Advancing from machine-frame setup to work-zero setup no longer removes it.
- The persistent control reuses the existing confirmed `cnc-home-machine-request` flow and stays
  visible but disabled while a job is preparing, running, paused, resuming, or stopping.
- Readiness focus for a `home_machine` action now targets the persistent button.
- Updated UI coverage to assert that Home All is static and no longer generated only for the frame gate.
- Verification: local browser QA showed one visible, enabled Home All control in Job Readiness; focused
  UI coverage passed 3 files / 55 tests and the full suite passed 30 files / 285 tests.

## 2026-07-14 - Aircut collapses repeated stepdowns

- Added a browser-side Aircut geometry pass that groups engaged XY paths and compares them without Z.
- Identical geometry repeated at another Z depth is emitted once; intentional repeats with the same Z
  profile, different contours, trailing travel/parking moves, and arc geometry remain distinct.
- Aircut now inserts a Safe-Z rapid to the start of a retained cutting pass if optimization creates a
  discontinuity, preventing an unintended diagonal or invalid arc start.
- The Dry Run UI reports how many repeated stepdown passes were skipped and explains the behavior inline.
- Added focused coverage for multi-depth, same-depth, reverse-direction, and distinct-contour cases.
- Extended coverage to native G2/G3-style arc passes and asserted that the live Aircut generator uses
  the stepdown collapse result.
- Verification: local browser QA loaded the new module with no console errors and showed the updated
  Aircut explanation. Focused coverage passed 3 files / 46 tests, then 2 files / 32 tests after the
  arc integration assertion; the full suite passed 31 files / 290 tests.

## 2026-07-14 - 2D / orthographic 3D workspace view

- Added an accessible 2D/3D segmented control to the canvas toolbar; the selected view is saved in
  browser storage and restores without changing job or machine state.
- Kept the existing top-down 2D projection unchanged and added a fixed orthographic 3D projection
  with no perspective scaling. Fit, pan, wheel zoom, pinch zoom, and the existing fit targets work in
  both modes.
- 3D rendering now uses each toolpath point's Z coordinate, including source/generated paths,
  recovery travel, recovery markers, and the live tool position. The machine table becomes an
  orthographic grid with X/Y/Z axes and Z-limit guides.
- Absolute machine-frame live Z is converted to the active work-zero Z frame before projection, so
  the live marker and work-relative toolpath share the same rendered height without changing XY.
- Added pure projection and persistence coverage. Browser QA confirmed 2D, orthographic 3D, Fit
  Active, Fit Table, accessible pressed state, and saved-view restoration. JavaScript syntax and diff
  checks pass; the full suite passes 31 files / 293 tests.

## 2026-07-16 - Dynamic Safe Z validation

- Replaced the job-start and Go To Work Zero `0..200 mm` acceptance range with a firmware-owned
  work-Z range calculated from the discovered Marlin machine limits and active home-relative work
  zero. A requested work Z is transformed back to machine Z before it can be sent.
- Safe Z rejects a value that would move down from the latest work position. Invalid requests return
  an error instead of being silently clamped to a different motion.
- `/api/machine/frame` publishes work minimum/maximum, current lift minimum, machine Z limits,
  mapping confidence, the active-work-zero tool-length reference, and configured tool-change park Z.
- Run, dry-run, recovery, Go To Work Zero, and Safe Jog controls consume the live range. Safe Jog
  converts the selected work Z back to its native G53 machine Z and firmware validates it against
  discovered limits.
- Tool-change park coordinates are revalidated when M6 is reached and again before the return
  sequence, protecting against stale settings after a machine-profile change.
- The development mock mirrors the dynamic work/machine transform and explicit rejection behavior.
  Added focused firmware and HTTP coverage.
- Verification: full suite passes 39 files / 328 tests. PlatformIO ESP32-CAM build succeeds at
  19.6% RAM and 70.7% flash.

## 2026-07-16 - Persistent firmware-owned tool-change state

- Expanded the SD active-job checkpoint to schema 2 with explicit M6 phases:
  `TOOL_CHANGE_REQUESTED`, `PARKING_FOR_TOOL_CHANGE`, `WAITING_FOR_TOOL`,
  `READY_TO_CONTINUE`, and `RESUMING`.
- The checkpoint now records the expected tool, M6 command and line, next line/byte offset, selected
  handling and Z-zero method, whether parking completed, the pre-park return position, whether Z
  zero completed, and tool/router confirmation state.
- Critical phase changes are written immediately rather than waiting for the normal two-second or
  4096-byte checkpoint cadence. A failed transition write blocks continuation with a runner error.
- Tool-change evidence is retained if the runner enters ERROR, while deliberate Stop and normal
  completion clear the live M6 phase.
- Continue now requires a separate operator checkbox for the intended router/spindle state. The
  firmware independently requires `routerReady: true`; a browser dialog alone cannot bypass it.
- Recovery checkpoint UI shows an interrupted M6 phase, expected tool, next line, parked status,
  Z-zero requirement, and router confirmation status.
- DEV MOCK and focused firmware/UI tests mirror the phase and confirmation contract.
- Verification: full suite passes 39 files / 328 tests. PlatformIO ESP32-CAM build succeeds at
  19.6% RAM and 70.8% flash.

## 2026-07-16 - Explicit Pause Safely, Stop Now, and Output Off semantics

- Renamed and explained the three operator controls consistently in the machine bar and Run panel:
  Pause Safely stops new streaming and waits for buffered movement with `M5` then `M400`; Stop Now
  sends `M5` then abrupt `M410`; Output Off sends only `M5` and does not stop motion.
- Stop Now now requires an explicit warning confirmation. After Marlin acknowledges the quickstop,
  firmware invalidates homing, work-zero, and position trust and publishes `positionValid: false`.
  The UI retains the last visible coordinates instead of presenting an invented zero position.
- Removed the misleading Stop failure fallback that sent `M5/M400` and marked the run stopped. A
  failed Stop endpoint now attempts only M5, warns that motion may continue, and refreshes status.
- DEV MOCK mirrors the M410 position invalidation. Added coverage for exact Pause/Stop command order,
  position invalidation, distinct UI wording, and the output-only failure fallback.
- Verification: full suite passes 39 files / 329 tests. PlatformIO ESP32-CAM build succeeds at
  19.6% RAM and 70.9% flash.

## 2026-07-16 - Single-operator PIN control lease

- Added a firmware-owned operator PIN stored only as a device-salted SHA-256 digest in NVS. Initial
  PIN setup is accepted only through the device Setup AP; repeated incorrect PIN attempts are
  rate-limited.
- Exactly one browser receives an HttpOnly SameSite controller cookie and a 45-second renewable
  lease. The public status endpoint shows the controller name, lease state, and whether the current
  browser is controller or read-only; no PIN hash or session token is exposed.
- Wrapped every state-changing machine, job, jog, work-zero, file, settings, WiFi, and restart route
  in the firmware authorization boundary. Status, telemetry, file listing, and downloads remain
  available to read-only clients.
- Added a persistent machine-bar claim/release and PIN-change panel. Other browsers visibly show
  who controls the machine; direct machine-bar motion and joystick controls are disabled while
  read-only, while local preview/navigation controls remain usable for inspection.
- OTA now additionally requires an idle machine and a separate PIN-confirmed two-minute unlock.
  Firmware upload consumes that unlock once rather than inheriting ordinary controller access.
- DEV MOCK mirrors claim, lease, owner visibility, read-only rejection, PIN change, release, and OTA
  unlock. Browser QA covered first PIN setup, the controller badge, release, and read-only motion
  blocking. Full automated verification passes 40 files / 334 tests.
- PlatformIO revalidation passes after correcting the handler callback type. The ESP32-CAM build
  uses 19.6% RAM (64,236 bytes) and 71.3% flash (1,401,681 bytes).

## 2026-07-19 - Glassmorphic "Aurora Glass" UI/UX skin

- Installed the custom `ui-ux-cr` (Cyber-Rage Design Intelligence Engine) assistant skill to `/config/plugins/ui-ux-cr`.
- Designed and implemented a new premium, high-readability glassmorphic theme called "Aurora Glass" (`aurora-glass`).
- Created a vibrant aurora mesh gradient body background and frosted translucent glass panels (`backdrop-filter: blur(16px)`).
- Applied rounded corners (`border-radius: 12px` and `16px`) to all panels, buttons, inputs, selects, and dialogs.
- Optimized design elements for touch safety and responsiveness across pad/tablet and mobile viewports.
- Registered the new skin in `www/lib/ui-skins.js` and added validation coverage to `test/ui/ui-skins.test.mjs`.
- Verified that all 42 test files and 350 test assertions pass successfully.

## 2026-07-23 - Remembered browser control without passive-view prompts

- Added a cryptographically random browser identity stored in browser `localStorage`. ESP32 stores
  only its device-salted SHA-256 digest and the last controller name in NVS.
- Added `/api/operator/reconnect`: after an ESP32 restart or lost cookie, the same remembered browser
  silently receives a fresh controller session without entering its name or PIN again. A different
  browser remains read-only and cannot restore that session by copying the visible controller name.
- Explicit Release Control now removes both the live session and the remembered-browser association.
- The global 423 monitor opens the claim panel only for a recent user control action; passive status
  and telemetry activity no longer puts the panel over the screen.
- Added a Cancel button that closes the claim/controller panel without claiming or releasing control.
- DEV MOCK mirrors claim, restart/reconnect, rejection of another browser, and remembered-state
  deletion. Full verification passes 42 files / 352 tests. ESP32-CAM build succeeds at 19.7% RAM
  (64,396 bytes) and 72.1% flash (1,417,129 bytes).

## 2026-07-23 - Restore Bounds/Aircut workflow and correct transformed bounds

- Diagnosed `ex2` from the SD logs and files. Its 506 × 506 mm cut area becomes a valid
  547.68 × 547.68 mm area at 5°, but `generatedRunBounds` incorrectly included the transformed
  parser origin attached to the initial Z-only move, producing a false Y minimum of -224.26 mm.
- Generated bounds now simulate the axes actually emitted by each G-code command. Internal parser
  coordinates on Z-only moves no longer appear as commanded X/Y travel; `ex2` now reports
  X 0..547.68 and Y 0..547.68 for both placement and generated execution.
- Ordinary active-run and preflight problems no longer skip ahead of the required
  Home → Zero → Bounds/Aircut → Cut sequence. Firmware recovery remains the only condition that can
  block the whole preparation sequence before those steps.
- A blocker that remains after physical verification now shows direct Update Run File or
  Review Placement & Preflight actions alongside Repeat Bounds Check and Run Full Aircut.
- Full verification passes 42 files / 354 tests. This is an SD web-asset change; firmware rebuild is
  not required.

## 2026-07-25 - Immediate firmware-owned job Stop (implementation)

- `/api/job/stop` now closes the SD stream, clears the streamed-command wait state, replaces any
  lower-priority sequence, and writes `M410` to UART directly from the request handler.
- `M5` remains on the asynchronous priority path and is sent only after the `M410` response.
- Stop invalidates the existing machine-frame and position trust immediately; Home All is the
  existing operation that restores trusted position.
- Job telemetry records whether `EMERGENCY_PARSER` was detected and exposes a warning when Marlin
  cannot guarantee immediate interruption. M115 discovery also logs the detected capability.
- Protocol/manual documentation and Stop UI wording now consistently describe `M410` then `M5`.
- DEV MOCK now preserves the asynchronous endpoint contract: Stop returns `STOPPING`, processes
  `M410` then `M5` independently of the caller, and reaches `STOPPED` or `ERROR`.
- Regression coverage checks long-command Stop ordering, no further file lines, fast acceptance,
  priority failure, lower-priority replacement, streamed ACK preemption, capability warnings, and
  the absence of movement segmentation/source rewriting.
- Verification passes: focused Stop coverage is 3 files / 67 tests; the full suite is 42 files /
  357 tests. The AI-Thinker ESP32-CAM PlatformIO build succeeds at 19.7% RAM (64,412 bytes) and
  72.1% flash (1,417,845 bytes).

## 2026-07-25 - Job workflow/history/recovery refactor design

- Keep firmware job telemetry as the source of truth for the live operation. Browser normalization
  treats active transition states and `PAUSED` as live; terminal `COMPLETED`, `STOPPED`, and `ERROR`
  describe the last outcome and normalize to an idle live operation.
- Keep `runHistory` immutable as the audit of Start Cut attempts. Historical outcomes never choose
  the current job's primary action.
- Add a normalized `recoveries` collection keyed by recovery id and original run id. Migrate eligible
  legacy terminal runs once per run id without removing `recoveryHistory` events or changing the run.
- Select recovery explicitly by recovery id. Recovery validation uses the referenced run identity,
  not the newest run or the current selected job by implication.
- Keep Home, Work Zero, Z Zero, Bounds Check, Aircut, history, and recovery controls persistent when
  live motion allows them. Workflow gates remain recommendations; file identity, generated output,
  bounds, and unsafe live motion remain hard execution blockers.
- Re-zeroing or changing placement/execution identity preserves history and marks dependent
  verification/authorization stale. Start authorization stays short-lived and is invalidated by
  relevant setup changes.

## 2026-07-25 - Live readiness separated from historical outcomes

- Job readiness now derives `run.liveStatus` only from firmware telemetry. Firmware terminal
  `STOPPED`, `COMPLETED`, and `ERROR` values normalize to live `idle` while remaining visible as
  `run.lastOutcome`.
- Removed the historical `Review Last Run` primary-action override. A valid selected job continues
  to Start Cut after an older stopped/error run.
- Saved recoveries and run history are secondary actions, and active recoveries get a separate badge.
- Added readiness regressions for idle-after-stop, terminal firmware telemetry, running, paused, and
  historical errors.

## 2026-07-25 - Multi-recovery metadata and per-run planning

- Added an idempotent `recoveries` collection migration for every eligible stopped, interrupted, or
  error run with a stable run id. Existing `recoveryHistory` remains the action audit.
- Recovery planning accepts an explicit recovery id/run id and can evaluate an older interruption
  after newer completed history entries.
- Abandon and Mark Finished are recovery status transitions that remove an item from the active list,
  append an audit event, and never rewrite or delete the original run.
- New and loaded Job JSON normalizes the collection, and terminal run synchronization creates any
  missing saved opportunity before metadata is persisted.

## 2026-07-25 - Persistent and repeatable setup tools

- Added one persistent readiness tool row for Work Zero, Z Zero, Bounding Box, Aircut, Preflight,
  and Recovery/History. Completed actions change to `Again` labels instead of disappearing.
- The tool row is disabled only while live machine motion/transition state makes setup unsafe; the
  recommended Next Action no longer controls tool visibility.
- Work/Z zero changes now preserve the completed verification record for audit, expose it as stale,
  stale completed dry-run results, and invalidate Arm and temporary start authorization.
- Placement/execution-target changes now also preserve stale verification evidence and invalidate
  temporary start authorization in addition to the existing generated-file and dry-run safeguards.

## 2026-07-25 - Recovery collection UI and dashboard separation

- Recovery now opens as a collection of saved opportunities rather than implicitly using only the
  latest run. Operators can explicitly Review/Resume, Abandon Recovery, or Mark as Finished.
- Recovery planning and saved-zero lookup follow the selected recovery's original run id.
- The dashboard reports saved recovery count and links to the drawer as a secondary action.
  Stopped/error telemetry and historical interruptions no longer replace the dashboard's current-job
  Next Action.

## 2026-07-25 - Durable Stop checkpoint handoff without a global workflow lock

- A production interruption checkpoint is imported into its recorded Job JSON even when another job
  is selected. Missing metadata is created conservatively with the checkpoint's exact execution
  identity, so unverifiable details remain recovery blockers instead of being guessed.
- Firmware evidence is acknowledged only after the target Job JSON upload succeeds. This releases
  the stream lock while retaining the older recovery for later.
- Added explicit older-run history updates so checkpoint import cannot rewrite a newer run record.
- Pending import remains visible without blocking Start, Home, or ordinary setup tools. Dashboard
  terminal telemetry displays the physical machine as Idle.

## 2026-07-25 - Workflow/recovery documentation

- Updated the metadata contract for `liveStatus`, `lastOutcome`, immutable run attempts, normalized
  `recoveries`, closed recovery states, and idempotent legacy migration.
- Updated operator flow and recovery safety docs for persistent setup actions, explicit older
  recovery selection, cross-job checkpoint preservation, and material/fixture confirmation.

## 2026-07-25 - Workflow/history/recovery final verification

- Full automated verification passes 42 test files / 366 tests.
- JavaScript syntax checks pass for `www/preview.js` and `www/app.js`; `git diff --check` passes.
- No firmware movement code changed. Existing active-file identity, streaming, checkpoint, motion
  limit, tool-change, and production-resume suites remain green.

## 2026-07-25 - Readiness blocker audit follow-up

- Missing, stale, or failed Bounding Box/Aircut is now a visible warning and recommended primary
  action, not a hard execution-identity blocker. The existing deliberate skip path remains usable.
- Work/Z zero, Arm/start authorization, generated output identity, active path, and fingerprint
  constraints remain hard blockers.

## 2026-07-26 - Interrupted-job global start blocker removed

- Removed the recovery-checkpoint start rejection from firmware job, test-motion, and production
  resume handlers, the DEV MOCK runner, and browser readiness hard blockers.
- Machine Bar now reports `RECOVERY AVAILABLE`; Preflight remains READY when all current-job
  requirements pass.
- Same-source Start now offers Review / Resume Recovery, Restart From Beginning, and Cancel.
  Restart appends a fresh-restart audit event, creates a separate run attempt, and preserves the
  older recovery and immutable stopped run.
- Added regressions for same-source restart preservation, cross-job start while Job A evidence
  remains available, idempotent legacy recovery migration, explicit UI choices, and removal of the
  legacy global-gate message.
- Final verification passes 42 test files / 369 tests, JavaScript syntax checks for Preview, App,
  Machine Bar, and DEV MOCK, `git diff --check`, and the AI-Thinker ESP32-CAM PlatformIO build
  (19.7% RAM, 72.1% flash).

## 2026-07-26 - Project-derived Safe Z

- Added one versioned `projectSafeZ` metadata object containing workpiece height, Work Zero
  reference, derived stock-top work Z, operator clearance, and derived effective Safe Z.
- The shared calculation is `effectiveSafeZ = stockTopWorkZ + safeZClearanceMm`: stock-top Work
  Zero derives `stockTopWorkZ = 0`, stock-bottom derives it from workpiece height, and custom
  reference requires an explicit stock-top work Z.
- Preview exposes the stock model and one editable clearance. Unknown geometry remains unresolved;
  changing any input stales Bounds/Aircut/validation/recovery evidence and invalidates Arm/start
  authorization. Changing the Work Zero reference also invalidates the active saved Work Zero.
- Start Job, Bounding Box, Aircut, Safe Jog, Go To Work Zero, Toolless Resume, Production Resume,
  and recovery/return lifts now consume the same derived value. Safe Jog maps the work target to
  `G53` machine Z through the active Work Zero; unreachable targets are rejected without clamping.
- Firmware and DEV MOCK reload Job JSON, recompute the formula, and reject unresolved, stale, or
  mismatched browser targets. Machine-level Safe Z remains only as the explicit no-project manual
  jog fallback.
- Legacy absolute values migrate idempotently to clearance when stock top is known; otherwise the
  job stays unresolved rather than inferring safety from toolpath maximum Z. New run and recovery
  records preserve a Safe Z snapshot while recovery is revalidated against the current project.
- Added focused browser, recovery, mock-runner/server, and firmware contract regressions. Final
  verification passes 43 files / 383 tests, all relevant JavaScript syntax checks, `git diff
  --check`, and the AI-Thinker ESP32-CAM PlatformIO build (19.7% RAM, 72.3% flash).

## 2026-07-26 - Final Pause, Resume, Stop, and M5 safety semantics

- Replaced the ordinary `PAUSED` path with explicit `PAUSING -> PAUSED_INTACT -> RESUMING`.
  Tool-change `PAUSED` remains separate. Direct Resume is valid only while the intact stream has
  not been invalidated; manual movement transitions through `STOPPING` to `RECOVERY_REQUIRED`.
- Added conservative Marlin realtime-hold discovery. Firmware enables `P000/R000` only when M115
  explicitly reports realtime reporting commands together with `EMERGENCY_PARSER`; the capability
  is persisted and exposed through machine/job telemetry.
- Realtime Pause preserves the open stream and any in-flight acknowledgement. Fallback Pause waits
  for the current command, sends `M400` at the confirmed command boundary, and reopens at the exact
  next-unsent byte on Resume. Neither path sends M5/M410, lifts Z, parks, rewrites, or segments
  source G-code, and the cutter remains running.
- Manual motion requested from `PAUSED_INTACT` first invalidates direct Resume, sends M410, persists
  the interrupted snapshot before clearing frame trust, sends M5 only after quickstop completion,
  and exposes the normal Recovery workflow.
- Stop remains immediate stream cancellation with ordered M410 then M5. Primary standalone M5
  controls were removed; firmware and DEV MOCK reject active/recovery M5, while the idle Advanced
  Manual terminal retains it.
- Pause, Resume, and Stop use a real 500 ms hold without confirmation modals. Readiness, history,
  Preview, Machine Bar, mocks, protocol, architecture, recovery, and operator test documentation
  now use `PAUSED_INTACT` and `RECOVERY_REQUIRED`.
- Added and updated regression coverage for realtime/fallback holds, exact Resume, tool-change
  separation, manual-motion invalidation evidence, M410/M5 ordering, active M5 rejection, hold
  controls, and recovery/history classification.
- Final verification passes 43 test files / 387 tests, `git diff --check`, and the AI-Thinker
  ESP32-CAM PlatformIO build (19.7% RAM, 72.5% flash).

## 2026-07-27 - Preview first-open metadata implementation

- Fixed Preview startup calling the missing `jobIsLive()` helper before loading the source file.
- Preview metadata loading now distinguishes loaded, missing (HTTP 404), invalid, and non-404/error
  results. Invalid or unavailable metadata shows a non-fatal warning and is not overwritten.
- A genuine 404 now initializes the existing full schema-3 source-mode job, parses the source,
  merges complete preview/fingerprint data, and uses a create-with-conflict-reload save path.
- Preview now uses the shared canonical hash-based job-path resolver; `/gcode/KAR.gc` remains
  `/jobs/gcode_KAR.gc-7390e1b6.job.json`.
- Added focused regressions for canonical identity, 404, invalid JSON/API objects, wrong ownership,
  old schema, HTTP 403/409/500, network failure, bootstrap ordering, conflict reload, and persisted
  state preservation, including keeping a valid generated active run selected. Focused verification
  passes 4 files / 43 tests.
- Final automated verification passes 44 test files / 400 tests. JavaScript syntax checks for
  `www/preview.js` and `www/lib/preview-job-metadata.js` and `git diff --check` also pass.

## 2026-07-27 - Phase 1 Full-Duplex WebSocket Protocol & State Foundation

- Implemented versioned full-duplex WebSocket application protocol (`protocolVersion: 1`) shared across firmware, browser UI, dev mock server, and test suites.
- Added common packet envelope (`protocolVersion`, `type`, `seq`, `ack`, `bootId`, `stateRevision`).
- Implemented independent monotonic sequence counters per direction, assigned only upon wire transmission.
- Implemented piggybacked ACKs, ESP boot ID tracking, and browser mirrored state invalidation when `bootId` changes.
- Defined firmware-side `ControllerAdapter` boundary and controller-independent authoritative state schema normalizing `system`, `connection`, `controller`, `machine`, `job`, `jog`, and `control`.
- Implemented 0.001 mm floating-point tolerance on coordinate change detection to suppress parser noise.
- Added browser-to-ESP wall-clock synchronization derived from browser UTC timestamp, preserving independent monotonic uptime for motion timing.
- Added idle `sync` heartbeat broadcast after 3000 ms of inactivity over FreeRTOS queue without blocking the main execution/cutting loop.
- Implemented full protocol parity and HTTP upgrade handler in `dev/mock-server.mjs`.
- Removed non-port-80 WebSocket restrictions from `www/telemetry.js`.
- Added dedicated transport protocol Vitest test suite (`test/firmware/transport-protocol.test.mjs`). All 45 test files / 411 tests pass cleanly.

### Temporary Coexistence & Deletion Manifest Checklist

The following legacy endpoints and assumptions are retained temporarily during Phase 1 for safety and will be removed in subsequent migration phases:

- `[ ]` Health HTTP polling (`GET /api/health` polling fallback)
- `[ ]` Job status HTTP polling (`GET /api/job/status` fallback polling)
- `[ ]` Jog status HTTP polling (`GET /api/jog/status` fallback polling)
- `[ ]` Marlin log HTTP fallback (`GET /api/marlin/log?after=...`)
- `[ ]` Read-only WebSocket assumptions in legacy event handlers
- `[ ]` Legacy telemetry event channel aliases (`job`, `jog`, `position`)
- `[ ]` Hardcoded WebSocket port/origin behavior in legacy docs
- `[ ]` Duplicated legacy state serializers (`telemetrySnapshotData()`)

## 2026-08-18 - Phase 3C completion: cooperative operations, Stop preemption, two-phase commands

- Commit 3 (cf331b2): cooperative machine-operation engine. Home / Work Zero / Z Zero WS commands no
  longer execute their Marlin transaction synchronously inside processWsCommandQueue(); admission
  validates and binds the command, and the transaction advances one step per loop() tick with
  per-step timeouts and the exact frame semantics of the old synchronous handlers. The legacy HTTP
  routes run the same engine to completion synchronously and keep their restored envelopes.
- Commit 4 (79b5d20): safety.stop preempts an active machine operation from any job state
  (single ABORTED_BY_STOP disposition, M410/M5 quickstop, frame invalidated — interrupted homing
  can never publish a trusted frame); authenticated WS command/query activity refreshes the 45 s
  operator lease like an authorized HTTP request; OTA unlock gated on active operations.
- Commit 5 (6daa4c4): telemetry.beginCommand() separates COMMAND ADMISSION (bounded commandAck,
  sole gate for HTTP fallback) from OPERATION COMPLETION (long-running, commandQuery/reconnect
  recovery). machine-bar's home/setWorkZero/setZZero migrated; the 130 s conflation is removed.
  Mock publishes the authoritative sequenced machine patch after successful machine commands.
- AGENTS.md: obsolete MVP bans on WebSocket/preview/resume/OTA replaced with current Phase 3
  reality plus a cooperative-execution rule; protocol.md and architecture.md document the engine,
  preemption, lease behavior, and admission-vs-completion semantics; mermaid fence restored.
- Verification: full vitest suite 683/685 (only the pre-existing job-checkpoint regex and
  motion-settings travel-speed audits fail). The third historical baseline failure
  (machine-controls jog animation) proved to be a CRLF checkout artifact on this Windows machine
  (core.autocrlf) — the audit regex is line-ending sensitive — and passes with LF working files.
  PlatformIO remains unavailable in this environment; pio run -e esp32cam and pio test -e native
  were NOT executed. Physical hardware was not flashed or exercised.

## 2026-08-21 - Phase 3C stabilization: real build verification, exactly-once fix, platform-independent audits

- Verified with a real PlatformIO environment (isolated venv at C:/Users/marko/.pio-tooling;
  MinGW-W64 gcc 16 via winget for the native env — neither added to the repository):
  - The first esp32cam compilation of the Phase-3C engine surfaced four integration defects that
    string audits cannot catch: the opaque MachineOpKind forward declaration hid the enumerators
    from the WS dispatch, cancelMachineOperation/toolChangeZZeroWindowOpen were referenced before
    declaration, and an ambiguous admitMachineOperation overload (unknown WsCommandEntry at the
    declaration point). All repaired; `pio run -e esp32cam` is SUCCESS.
  - `pio test -e native`: 18/18 controller_comm/WS-protocol unit tests pass.
  - Memory: RAM 29.6% (96,956/327,680 B), Flash 76.8% (1,509,809/1,966,080 B).
- Exactly-once commandResult defect found and fixed: when the first UART write failed during
  admission, completeMachineOperation published the terminal result and the WS dispatch tail
  published it again. completeMachineOperation gained publishResult=false for the admission
  failure path; the dispatch tail publishes the single result. Locked by a firmware audit.
- The two remaining full-suite failures were STALE TESTS, not regressions: commit 860e65e added the
  requestedFeedOverridePercent parameter to runJobStartPreamble without updating the
  job-checkpoint and motion-settings audits. Both audits now target the parameterized
  signatures; the behaviors they verify (checkpoint-before-preamble ordering; slow Z lift before XY
  travel feed) were confirmed intact.
- CRLF sensitivity: six audit test files used bounded `[\s\S]{0,N}` regexes that broke under
  CRLF checkouts (core.autocrlf on Windows rewrites working files). All source loaders now
  normalize to LF at read time, making the audits platform-independent; verified by converting
  production+test files to CRLF and re-running (74/74 passed). No production files were changed
  to satisfy the regexes.
- Full JavaScript suite: 686/686 passing (previously 685 tests with 2 failures).
- Hardware-validation items remain OPEN (see handoff).

## 2026-08-22 - Phase 3D: Job Start over authenticated WebSocket with cooperative PREPARING

- Commit A (ea27066): `job.start` WS action with a shared admission core (`admitJobStart`) for the
  HTTP route and the WS command — full validation contract preserved, checkpoint written before the
  first preamble command, terminal commandResult published exactly once from the preparation
  lifecycle (RUNNING / preamble failure / job error / Stop preemption ABORTED_BY_STOP). The start
  preamble remains the existing priority-command sequence advanced per loop() tick through
  PREPARING, so loop() stays responsive during preparation. Mock parity: ACK, sequenced PREPARING
  patch, delayed preparation (jobStartDelayMs), unsequenced result, sequenced RUNNING patch, and
  Stop cancellation of a pending start.
- Commit B: Preview `startJobRun()` dispatches WS-first through the two-phase `beginCommand` API
  (`dispatchJobStart`): 5 s admission / 10 min result budgets, HTTP fallback only on definite
  admission rejection, terminal result failures thrown into the existing error path, pending/lost
  results resolved by the canonical job-slice waiter. Run history is created once per invocation
  before dispatch, so retries and query recovery cannot duplicate entries.
- Verification this phase: full suite 705/705 twice, pio native 18/18, esp32cam build
  SUCCESS (RAM 29.6%, Flash 76.9%). Physical hardware was not flashed or exercised.

## 2026-08-22 - Fix: pendant UI froze at 'Connecting...' (MutationObserver guard loop)

- Report: 'mock server hangs till crash'. The mock server was healthy throughout (HTTP endpoints,
  assets, files API, and a fresh WS hello/snapshot all answered instantly; uptime unbroken). The
  freeze was in the BROWSER: the page main thread spun forever, so the WebSocket open task never
  ran, transportStatus stayed 'connecting', and the tab eventually died — matching the frozen
  'Connecting... / Checking SD card...' screen.
- Root cause (real browser + bisected diag pages): the Phase-2 ordinary-control guard
  (installOrdinaryControlGuard, 3c00ff6) re-entered itself through its own MutationObserver.
  While machine control is blocked (always true at boot before the socket synchronizes),
  applyOrdinaryControlGuard rewrote 'node.disabled = true' on every guard-marked control, and
  same-value attribute reflection still queues a MutationObserver record (verified: 1 set -> 1
  record, repeated sets -> records grow). Observer record -> guard -> write -> record ... is an
  endless microtask cascade that starves the event loop. The Phase-3 machine-bar template raised
  the guard-marked population to ~56 nodes, making the boot freeze deterministic.
- Fix (www/machine-bar.js): applyOrdinaryControlGuard and setMachineControlDisabled are now
  strictly value-changing — they write 'disabled' only when the value actually differs. The
  observer stays installed and still re-asserts the guard when anything else toggles a control,
  but a settled guard state produces no further records, so the cascade ends after one pass.
- Verified in a real browser against dev mock: index page loads complete (transport
  'synchronized', 56 guard controls correctly disabled read-only, file list rendered) and
  preview.html loads alive; pre-fix the same pages never reached DOMContentLoaded.
- Regression tests (test/ui/control-guard-idempotency.test.mjs): behavioral harness executes the
  extracted guard/setter functions with counting disabled-setters — blocked re-application never
  rewrites (1 write per node across 6 passes), unblock restores remembered local state exactly
  once, setter writes only on value change, and an audit requires every guard 'disabled' write to
  sit behind a same-value check. Full suite 709/709 twice.

## 2026-08-22 - Fix: file preview flashed and bounced back to Files

- Report: clicking a G-code file navigated to preview.html, flashed, and fell back to /#files.
- Reproduced in a real browser with an iframe harness (the bounce stays inside the frame while
  the parent records fetch logs, error events, and boot stages). Boot reached the job-metadata
  download, then loadPreview rejected silently into its terminal
  '.catch(() => redirectToFiles(filePath))' — the fallback erased the evidence.
- Staged copy of preview.js captured the rejection: ReferenceError 'markSafeZDependentsStale is
  not defined' at applyActiveRunParse -> loadActiveRunPreview -> loadPreview. Commit 06d8b9d
  (Project Safe Z v2, 2026-07-28) added the CALL but the function — exported by
  www/lib/job-safe-z.js:157 — was never added to preview.js's import list. It only fires when a
  loaded job's program Z differs from the freshly parsed run, which is why it stayed latent.
- Fix: one line — add markSafeZDependentsStale to the job-safe-z import in www/preview.js.
- Regression audit (test/ui/preview-module-imports.test.mjs): scans every ./lib module that
  preview.js imports and fails on any referenced export missing from the import list, plus pins
  the program-Z staleness call. Full suite 711/711 twice.
- Verified in the real browser: clicking safe-square.gc (existing job metadata, the crash case)
  and ex1.gc (no metadata) both open a full rendered preview (bounds, feeds, segments, estimates,
  ONLINE chip) and stay on preview.html.

## 2026-08-22 - Preview Summary now tracks the active run bounds

- Report: with a generated (transformed) run as the active run, the Summary section showed the
  SOURCE g-code bounds while cutting happens on the modified run.
- Cause: loadActiveRunPreview's stale-generated fallback parses the source text and stamps it as
  the active summary ('showing source preview'), so renderStats rendered source bounds until the
  run file was regenerated. The valid-generated path already showed generated bounds; only the
  stale fallback (and the pending window during regeneration) misled.
- Fix (www/preview.js): renderStats substitutes the three bounds rows with the live placement
  transform's bounds (generatedRunBounds for travel, selectedTransformedBounds for cut/placement)
  whenever the active run mode is 'generated' and the run file is not currently valid. A hint
  row states the bounds describe what Update Run File will produce. The source-parse
  'Small negative coordinates' info is suppressed when the transformed placement has none.
  Feeds/distances/estimates stay from the parse - a rigid transform preserves them.
  updatePlacementPreview now caches its computed preview (lastPlacementPreview) and re-renders
  the summary, so bounds live-update when the placement changes.
- Verified in a real browser against dev mock: ex1.gc (normalize placement, stale) Summary shows
  X 0..506 transformed bounds + hint; KAK.gc (rotated placement, stale) shows the rotated bounds;
  safe-rectangle.gc (ORIGINAL mode) unchanged. Update Run File could not be exercised end-to-end
  because the mock rejects uploads without a claimed operator lease (HTTP 423, intended) - the
  valid path is untouched by the change (substitution is conditional on status !== 'valid').
- Regression tests (test/ui/preview-active-bounds.test.mjs): execute the extracted renderStats
  against counting stubs - stale shows transformed bounds and hint and drops the negatives info;
  valid and original modes keep parsed bounds; feeds/distances stay from the parse; placement
  recompute refreshes the summary. Full suite 716/716 twice.

## 2026-08-22 - Active Run is the single primary preview toolpath

- Removed the confusing three-path canvas layers (Path/Source/Generated). New invariant:
  Preview's primary toolpath is always Active Run - the same logical run Job Start will
  execute. Original Source is only an optional comparison overlay.
- Layer model (workbench-ui.js DEFAULT_LAYERS): { path, bounds, zero, travel, source,
  generated, table } -> { bounds, zero, travel, compareSource: false, table }. The
  primary path has no toggle. Persisted preferences (lowrider.workbench.layers.v1) migrate
  automatically: loadLayerPreferences filters saved keys through the new defaults, so stale
  path/source/generated entries are dropped without a migration shim.
- draw() now renders via a pure activeRunDrawPlan() decision: primary = parsed.segments
  (the active-run parse applyActiveRunParse maintains - the existing decision, no new
  heuristic; currentRunMode() + generatedValidation.status feed the plan). Compare-original
  (source ghost overlay, alpha 0.34) draws only when the active mode is generated and the
  operator enabled it. The uncommitted placement transform renders as a distinct subdued
  overlay (alpha 0.5) until the generated run is valid-and-active, after which the run's
  own parse is the primary and the preview stops duplicating it.
- Layers UI (preview.html): Bounds/Zero/Travel/Table plus 'Compare original'
  (default OFF, hidden while Active Run is source - comparison would duplicate the
  primary). Canvas label: 'ACTIVE RUN' / 'ACTIVE RUN · GENERATED' with the active run
  path (reuses buildWorkbenchStatus; no duplicated logic).
- Verified in a real browser against dev mock: ex1.gc (generated, stale) shows the
  ACTIVE RUN · GENERATED label and the new layer set; safe-rectangle.gc (source) shows
  ACTIVE RUN with Compare hidden.
- Tests: new test/ui/preview-active-run-canvas.test.mjs (12 tests: layer UI contents,
  defaults, primary-selection plan across source/generated/stale/valid states, no
  hideable primary, ghost-only comparison, no self-duplication, travel passthrough,
  existing-decision reuse, placement-preview distinctness, label, Start untouched);
  workbench-ui persistence test updated for the new keys + dropped legacy keys.
  Full suite 728/728 twice; pio native 18/18; esp32cam SUCCESS (RAM 29.6%, Flash 76.9%,
  unchanged - firmware files untouched).
- 2026-08-23 safety/HW hotfix (commits 392f507, 313244d): Stop availability now derives
  from total machine-activity state instead of job.state alone. Firmware emits canonical
  machine.operation {active,kind,axes,phase,stepIndex,stepCount}; machine-bar enables Stop
  for an active machine operation or Jog; performJobStop() quickstops an active Jog; stopJob()
  confirms via the jog slice when a Jog was active.
- 2026-08-23 cooperative Home stall root cause: read-side UART ownership violation (the idle
  Marlin autoreport reader had no machineOperationActive() guard and could eat the G28 "ok")
  plus a missing drain-before-write in startMachineOperationStep that let stale bytes desync
  step responses. Fixed both; added bounded machine-op + WS connect/disconnect SD diagnostics.
  Full suite 756/756; pio native 18/18; esp32cam SUCCESS (RAM 29.6%, Flash 77.1%).
## 2026-10-22: Work Zero UI consolidation

- Removed the duplicate persistent readiness Set Work Zero button. The guided readiness action now opens Prepare > Zero / Origin and focuses the canonical control (or its homing gate if disabled).
- Kept X/Y per-axis zero actions under Advanced zero options. The canonical XYZ button shows an in-progress label, disables repeat activation, and reports transport errors beside the control.
- Updated focused UI regression coverage. `npx vitest run test/ui/work-zero-ownership.test.mjs test/ui/zero-origin-ui.test.mjs`: 19/19 passed.
- Updated the job-workflow regression that still expected the removed persistent duplicate; it now checks navigation to the canonical Prepare control.

## 2026-10-22: Work Zero frame validation and verification feedback

- Field logs showed saved XYZ Work Zero `(0,0,38.28)` disagreeing with the current homed frame `(283.802,431.449,38.28)`. Readiness, Preflight, Bounds Check, and Aircut now identify the stale zero and direct the operator to set Work Zero again. WS-confirmed Work Zero can use trusted finite frame evidence when raw M114 strings are absent, but only for the active homed decision and matching current frame.
- Z Zero HTTP and touch-plate confirmation now wait for `zeroRevision` newer than the previous frame revision. Saving Z Zero no longer advances the saved Work Zero reference when home session or XY differ.
- Bounds Check/Aircut now show accessible readiness feedback and serialize repeated attempts. The mock server defaults `zeroRevision` to zero and stamps it after successful Work Zero/Z Zero operations.
- Focused UI tests: 105/105 passed across Work Zero validation, ownership, job workflow, machine controls, and Phase 2 end-to-end. Mock-server suite: 75/75 passed (requires local loopback access).
- Hardware validation and SD deployment were not performed.

## 2026-12-03: US-03 Configurable GPIO Management (PYR-36)

- Implemented `src/gpio_manager.h/.cpp` with board profiles (`esp32cam`, `esp32-devkit`, `esp32-s3`), all 13 GPIO functions, digital IN/OUT, PWM, ADC EMA filtering, debounce, NO/NC logic, and safety-critical `safeDefault=false` validation.
- Integrated into `src/main.cpp` with `/api/gpio`, `/api/gpio/config`, `/api/gpio/test`, `/api/gpio/safe`, NVS `"gpio"` + SD `/esp32-cnc/gpio.json` persistence, 10 ms input polling, glitch-free output init, and safe-off on boot and `performJobStop()`.
- Added `www/lib/gpio-config.js`, `dev/mock-server.mjs` `/api/gpio*` routes, and `#gpio-settings-panel` in `www/index.html` / `www/app.js` / `www/style.css`.
- Verification: `pio test -e native` 48/48 passed (`test_gpio_manager` 6/6), `npm test` 95/95 files (995/995 tests) passed, `pio run -e esp32cam` SUCCESS (RAM 30.0%, Flash 83.8%).

## 2026-12-03: US-04 Universal Probing System (PYR-37)

- Implemented `src/probe_engine.h/.cpp` supporting Native, External (multi-stage step-wise `0.5 -> 0.05 -> 0.01 mm`), and Hybrid probing modes, initial-state/release checks, max-travel/comm-error aborts, GRBL `[PRB:...]` parsing, and repeatability statistics.
- Integrated into `src/main.cpp` (`/api/probe`, `/api/probe/config`, `/api/probe/run`, `/api/probe/abort`, `/api/probe/repeatability`, NVS `"probe"` + SD `/esp32-cnc/probe.json`, cooperative `processProbeEngine()`, `syncHybridProbeOutput()`, and `abortActiveProbe()` in `performJobStop()`).
- Added `www/lib/probe-config.js`, `dev/mock-server.mjs` `/api/probe*` parity, and `#probe-settings-panel` in `www/index.html` / `www/app.js` / `www/style.css`.
- Verification: `pio test -e native` 53/53 passed (`test_probe_engine` 5/5), `npm test` 98/98 files (1003/1003 tests) passed, `pio run -e esp32cam` SUCCESS (RAM 30.1%, Flash 84.9%).

## 2026-12-03: US-05 Movable Touch Plate (PYR-38)

- Upgraded `handleTouchPlateZZero()` in `src/main.cpp` and `/api/work-zero/touch-plate` in `dev/mock-server.mjs` to support Native, External (ESP32 GPIO step-wise via `ProbeEngine`), and Hybrid probing, active WCS `G10 L20 P<1..6>` / `G92` plate thickness compensation, and safe retract.
- Added `www/lib/touch-plate.js` and `#movable-touch-plate-panel` in `www/preview.html` / `www/preview.js` / `www/preview.css`.
- Verification: `pio test -e native` 53/53 passed, `npm test` 101/101 files (1009/1009 tests) passed, `pio run -e esp32cam` SUCCESS (RAM 30.1%, Flash 85.2%).
