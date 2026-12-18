# Handoff
## 2026-12-18 - Dynamic Settings/Prepare Panel Slots, Fail-Safe Laser API & Pro Multi-Head Tool Library

- `src/main.cpp`, `dev/mock-server.mjs`, `www/index.html`, `www/app.js`, `www/preview.js`, `www/files.html`, `www/preview.html`:
  - Added fail-safe `/api/laser*` endpoints (`GET /api/laser`, `POST /api/laser/focus`, `/test-fire`, `/off`) with auto-shutoff on motion/timeout/Stop, plus generic `#settings-panels-slot` and Workbench `prepare-panel` plugin slots (`UI 2026.12.18-6`).
- `esp32cnc-pro`: Wired `Tool Library` (`US-07`, `mountMode`, `offset`, `actuation`, `safeOff`) and `Laser` (`US-11`, `M3`/`M106`, `0–255` default, focus/test-fire) Settings panels and the Workbench `Layer → Tool` compiler (`layer-tool-compiler.js` + `workbench-layers.js`) with unit tests.

## 2026-12-18 - G-code M03/M05/M280/M8/M9/M400 Parsing & Configurable Safe-Off Commands

- `www/lib/gcode-core.mjs`, `www/lib/tool-change-settings.js`, `www/index.html`, `src/main.cpp`, `test/ui/gcode-core.test.mjs`, `test/ui/tool-change-settings.test.mjs`, `www/files.html`, `www/preview.html`:
  - Fixed leading-zero `M03`/`M04`/`M05` and `M8`/`M9`/`M280`/`M400` parsing in `gcode-core.mjs`, added optional `safeOffCommands` (`M9; M280 P0 S0`, max 4 commands) to `ToolChangeSettings` (UI + NVS + `Stop`/`Pause`/`M6` safety sequences), and bumped to `UI 2026.12.18-5`.
- `esp32cnc-pro`: Documented the Universal Multi-Head / Tool Actuation & Layer Mapping design in `docs/epics/universal-tool-management.md`.

## 2026-12-18 - Generic Bottom Right-Edge Workbench Slot & Pro Cut-Simulator Tab

- `www/preview.css`, `www/preview.js`, `www/index.html`, `www/files.html`, `www/preview.html`:
  - Added generic `workbenchSlot` plugin loader and `.edge-handle-slot` bottom right-edge tab rail support (`UI 2026.12.18-4`).
- `esp32cnc-pro`: Added `pro_www/modules/cut-simulator/workbench-sim.js` and pointed `cut-simulator` in `pro_www/modules/registry.json` and `module.json` to it so Pro users get the `Sim` tab at the bottom of the right-edge rail (`Geometry`, `Prepare`, `Jog`, `View`, `Sim`).

## 2026-12-18 - Fix Boot-Time M115 Machine-Bed Bounds Shift & Recovery Marker Overlap

- `www/lib/workbench-ui.js`, `www/preview.js`, `www/machine-bar.js`, `test/ui/workbench-ui.test.mjs`, `www/index.html`, `www/files.html`, `www/preview.html`:
  - Prevented `loadMachineLimits()` from double-shifting boot-time Marlin `M115` bounds by `workZeroMachine` (which caused the homed toolhead at `(0, 0)` to render outside the drawn bed), fixed matching Go-to-XYZ `workAreaBounds()` logic in `machine-bar.js`, separated overlapping `INTERRUPTED` / `RESUME AT SAFE Z` labels, and bumped to `UI 2026.12.18-3`.
- Deferred firmware note: update `parseMachineProfile()` in `src/main.cpp` to strip active `G92` workspace offset if `M115` runs after `G92` in the next firmware build.

## 2026-12-18 - Yellow Recovery Tab, Persistent Restart Archive & Logical Prepare Order

- `www/preview.html`, `www/preview.css`, `www/preview.js`, `www/lib/workbench-controller.js`, `www/index.html`, `www/files.html`:
  - Replaced `#readiness-recovery-banner` with a yellow `.has-pending-recovery` state on the top `Recovery` tab, persisted `abandoned` + firmware checkpoint acknowledgement when restarting from the beginning, reordered `Prepare` into `1. Home All -> 2. Zero / Origin -> 3. Check & Cut`, and bumped to `UI 2026.12.18-2`.

## 2026-12-18 - Eliminate Jog Safe-Z Download Lag & Fix Mobile Jog/Topbar Overlap

- `www/machine-bar.js`, `www/preview.js`, `www/style.css`, `www/index.html`, `www/files.html`, `www/preview.html`:
  - Skipped redundant `GET /api/download` Safe-Z fetches on normal jogs (15 s cache when `safeJog` is enabled), fixed `LowRiderMachineBar.liveState()` lookup, fixed mobile jog-settings popover / `Smooth` button / `#mb-stop` coordinate overlap, and bumped to `UI 2026.12.18-1`.

## 2026-12-17 - Fix Bit Catalog SD Path, Pro-Page CSS & Module Nav Active State

- `www/machine-bar.js`: `activeNavId(pages)` now matches dynamic module `page.href` paths so `Bits`, `Scripts`, and `Designer` highlight correctly in `.bottom-nav`.
- `esp32cnc-pro`: Moved bit catalog to `/esp32-cnc/catalog/bits.json` (fixing HTTP 400 on SD), restored `.bit-*`/`.script-*`/`.part-*` CSS into `pro_www/pro-pages.css` linked from `bits.html` and `scripts.html`, and deployed the 5 updated UI files to `E:\www\`.

## 2026-12-17 - Wi-Fi STA Runtime Reconnect, Disable Modem Sleep & Disconnect Logging

- Archived field logs from `66B078F7-C75A53AB` (`E:\logs`) to `.pio-build/field-logs/2026-12-17-kak-cut/`: `/gcode/KAK.gc` completed at `888.8 s`, while client connectivity dropped at `566.7 s` because runtime STA drops never triggered `WiFi.reconnect()` or AP fallback.
- `src/main.cpp`, `test/firmware/system-log.test.mjs`: Added `WiFi.setSleep(false)`, `WiFi.setAutoReconnect(true)`, `onWifiEvent` disconnect reason logging (via `wifiEventMux` -> `loop()`), 15 s `WiFi.reconnect()` retries, and 45 s idle `WIFI_AP_STA` fallback.

## 2026-12-17 - Queue WebSocket `move` Events on Core 0 & Emit `stopped` on Error Paths

- `src/main.cpp`, `dev/mock-server.mjs`, `test/firmware/transport-protocol.test.mjs`:
  - Decoupled `broadcastMoveStartEvent()` / `broadcastMoveEndEvent()` onto `MoveTelemetryEvent` + `moveEventQueue` drained by `processNetworkTelemetry()` on Core 0 (fixing the Core 1/Core 0 `telemetrySocket` and `nextServerSeq` race introduced in `267d215`), and set `cs.resyncPending = true` on failed `sendClientEvent()`.
  - Emitted `move` `stopped` on `restoreJogZNow()`, `finishJogSingleMove()`, `handleJogGoto()`, and mock `failMove()` error paths so `activeServerMove` cannot stay stuck `true`.
- Follow-up: Synchronous `M400` waits in `handleJogStep()` / `handleJogGoto()` / `restoreJogZNow()` still block mid-flight `safety.stop` on real ESP32 hardware until migrated to the cooperative machine-operation engine.

## 2026-12-03 - Controller-Authoritative WebSocket `move` Events & Mid-Flight Stop

- `dev/mock-server.mjs`, `src/main.cpp`, `www/machine-bar.js`, `www/preview.js`, `test/ui/machine-controls.test.mjs`, `test/mock/mock-server.test.mjs`:
  - Replaced client-side predictive jog/goto animations and remote-move guessing with controller-authoritative WebSocket `event` (`channel: "move"`, `status: "moving" | "settled" | "stopped"`) emitted by both `src/main.cpp` and `dev/mock-server.mjs`.
  - All connected browsers now drive canvas tool animation and translucent `#mb-stop` visibility purely from server `move` events, and `Stop` (`M410` / `/api/job/stop` / `safety.stop`) halts timed moves mid-flight at the exact interpolated/physical position across all clients.
- Verified: `npm test` **103/103 files (989/989 tests) PASSED**, `pio test -e native` **57/57 PASSED**, `pio run -e esp32cam` **SUCCESS**, and live 2-client `390×844` browser verification **PASSED**.

## 2026-12-03 - Synchronize Jog/Goto Toolpath Animation Across All Connected Clients

- `www/preview.js`, `dev/mock-server.mjs`, `test/ui/machine-controls.test.mjs`: Remote `cnc-position-update` physical moves now trigger `animateJogMoveSequence(...)` (with `originShiftOnly` and `!jobActive` guards) so all connected browsers (PC + phone) animate jog/goto/step moves and show `#mb-stop` together.
- Verified: `npm test` **103/103 files (988/988 tests) PASSED**; live 2-client browser check **PASSED**.

## 2026-12-03 - Show Translucent `Stop` Overlay During `Go to XYZ` and `Step Jog` Motion

- `www/preview.js`, `www/machine-bar.js`: `#mb-stop` now becomes visible and active during `Go to XYZ` (`jogGotoPending` + `cnc-jog-motion-animation`), `Step Jog` (`jogStepPending`), and `Smooth Jog` (`jogStartPending` / `JOGGING`), and hides again once idle.
- Verified: `npm test` **103/103 files (987/987 tests) PASSED**; `390×844` browser check **PASSED**.

## 2026-12-03 - Large Workshop Coordinates, Translucent Safety Overlays & Smart `BLOCKED` Jump

- `www/machine-bar.js`, `www/style.css`, `www/preview.js`, `www/preview.css`, `www/lib/workbench-controller.js`, `www/skins/aurora-glass/theme.css`:
  - Workshop-scale centered `#mb-xyz` coordinates with tiny corner `IDLE` tag; `#mb-pause` (left) and `#mb-stop` (right) hidden in `IDLE` and overlaid translucently over `.machine-bar` only during motion/active jobs.
  - Workbench top-left displays only the short filename (`ex1.gc`), green `GENERATED` chip hidden when valid (`Source file` + `Active run` moved to `Geometry -> Summary`), red-tinted translucent `BLOCKED` chip in both `default` and `aurora-glass`, and smart `openReadinessProblem()` jump straight to the active blocker.
- Verified: `npm test` **103/103 files (987/987 tests) PASSED**; `390×844` mobile audit (`default` + `aurora-glass`) **PASSED**.

## 2026-12-03 - Minimalist Single-Thumb Mobile HUD & 4-Tab Right-Edge Drawer Rail

- `www/machine-bar.js`, `www/style.css`, `www/skins/aurora-glass/theme.css`, `www/index.html`, `www/app.js`, `www/preview.html`, `www/preview.js`, `www/preview.css`, `www/lib/workbench-ui.js`, `www/lib/workbench-controller.js`:
  - 1-row `57px` machine bar (Work XYZ only, `Pause` hidden in `IDLE`, `○ open` hidden, opaque non-Workbench topbar and opaque modal dialogs in all skins).
  - Full-bleed Workbench canvas with conditional corner status pills and a unified right-edge 4-tab bottom-up rail (`View`, `Jog`, `Prepare`, `Geometry`) with mutually exclusive translucent drawers and a single 2-state `2D View`/`3D View` toggle inside `View`.
  - Files-first `#files` with 1-tap `+ Upload` bar, and all 4 `#settings-view` accordions collapsed initially (`258px`).
- Verified: `npm test` **103/103 files (987/987 tests) PASSED**; `390×844` mobile audit (`default` + `aurora-glass`) **PASSED**.

## 2026-12-03 - Mobile HUD Polish & `oem-brand` Test Isolation

- `www/index.html`, `www/app.js`, `www/machine-bar.js`, `www/preview.js`, `www/lib/workbench-controller.js`, `www/style.css`, `www/preview.css`, `test/firmware/operator-lock.test.mjs`, `test/mock/oem-brand.test.mjs`:
  - Kept translucent mobile HUD overlays (no blur, no opaque drawers over canvas) while fixing occluded `#work-coordinates-panel`, `#mb-operator-toggle` / `#mb-jog-settings-toggle` / canvas badge collisions, 2-line `#mb-xyz` coordinates, `44px`/`48px` touch targets, `View` & `5. Cut` horizontal overflows, `#cnc-lic-upgrade-link` spacing, 4 collapsible `#settings-view` groups (`8685px -> 2415px`), `Universal Probing System` progressive disclosure, and isolated `oem-brand.test.mjs` temp `mockRoot`.
- Verified: `npm test` **103/103 files (987/987 tests) PASSED**; `390×844` mobile browser audit **PASSED** (`0` console/network errors, `0px` horizontal overflow).

## 2026-12-03 - PYR-48 OEM White-Label Branding (`brand.json`) & Dual License

- `LICENSE`, `docs/oem-licensing.md`, `src/main.cpp`, `dev/mock-server.mjs`, `www/lib/brand.js`, `www/skin-init.js`, `www/lib/modules.js`: Added `/esp32-cnc/brand.json` OEM white-label config, `GET /api/brand`, custom AP SSID, `?chip=...&vendor=...` Pro upgrade link, and GPLv3 + Commercial OEM Partner dual-license.
- Next: `vendor_id` tracking in `vormik/workers/license-api`, `--brand` flag in `esp32cnc-pro`, then `PYR-50` / `PYR-49`.

## 2026-12-03 - PYR-8 Pro Firmware Build, ESP Web Tools Flasher & R2 OTA Pipeline

- `esp32cnc-pro`: Implemented `scripts/build-pro.mjs` (merged factory `.bin`, OTA `.bin`, `sd-release/`, `ota-manifest.json`), `web-flasher/` (ESP Web Tools 1-click USB installer + `npm run flasher:dev`), `scripts/publish-release.mjs` (Cloudflare R2 publisher), and `test/build-pipeline.test.mjs`. Real `esp32cam-pro` build **SUCCESS** (RAM 30.2%, Flash 85.5%).
- Next: **PYR-49** physical hardware acceptance test on CNC (`dist/sd-release/` or `npm run flasher:dev`) and/or **PYR-48** (`brand.json` OEM support).

## 2026-12-03 - PYR-7 48-bit ESP32 Chip ID & 1-Year Update Window (`upd`)

- `docs/licensing.md`, `src/cnc_module.h/.cpp`, `src/main.cpp`, `dev/license-crypto.mjs`, `dev/mock-server.mjs`, `www/lib/modules.js`, `www/app.js`: Added 48-bit `chipId` (`ESP.getEfuseMac() & 0xFFFFFFFFFFFFULL`) and offline `upd: YYYYMMDD` build-date window verification (keeping legacy 6-char `deviceId` backwards compatibility).
- Next: Shared Cloudflare Worker (`vormik/workers/license-api`) implementation & `esp32cnc-pro` sync.

## 2026-12-03 - Clean Public Core Split (`US-01`–`US-05`, `US-14`, `PYR-5`)

- Clean public Core branch contains `US-01`–`US-05`, `US-14`, and `PYR-5` (`src/cnc_module.h/.cpp`, `GET /api/modules`, `/api/license`, `www/modules/registry.json` v2 `edition: "core"`). All commercial Pro modules live exclusively in private `esp32cnc-pro`.
- Next: Update `esp32cnc-pro`'s `core/` submodule to this clean Core commit and proceed to `PYR-7`.

## 2026-11-17 - Add Step Jog (0.001/0.1/1/10 mm) and Go to XYZ coordinates

- `src/main.cpp`, `dev/mock-server.mjs`, `docs/protocol.md`: Added `POST /api/jog/step` (relative `G91` step with guaranteed `G90` restore, `0.001` mm precision, Safe Z lift, and machine-bounds check) and `POST /api/jog/goto` (work-coordinate `G0` to optional X/Y/Z: raises Z before X/Y when target Z > current Z, moves X/Y before lowering Z when target Z <= current Z, Safe Z lift when enabled, and bounds check). Mock server also broadcasts `machine` and `jog` WebSocket telemetry slices after each move.
- `www/style.css`: Forced 2-column `.file-list` (`repeat(2, minmax(0, 1fr))`) with compact 8 px gap/padding under `@media (max-width: 620px)` so two file cards fit side by side on mobile.
- `src/main.cpp`, `dev/mock-job-runner.mjs`, `dev/mock-server.mjs`, `www/files.js`, `www/app.js`, `www/machine-bar.js`, `www/preview.js`, `test/ui/session-file-selection.test.mjs`: Added `POST /api/job/select` and `selectedGcodePath` / `selectedJobPath` on the `job` telemetry slice (`jobStatusJson()` and `MockJobRunner.snapshot()`); `files.js` and `app.js` publish selections to `/api/job/select`, while `machine-bar.js` (`syncSelectedJobFromSlice`, also invoked by `preview.js` HTTP fallback) updates `lowrider.currentJob`, dispatches `cnc-selected-job-changed` for `app.js`, and switches `/preview.html?path=...` on other connected clients.
- `www/style.css`, `www/skins/aurora-glass/theme.css`: Removed all `backdrop-filter: blur(...)` rules and double borders across skins and overlays; styled `.machine-jog-direction` as boxless chunky semi-transparent arrows (`2.65rem`) and `.machine-jog-knob` as a single semi-transparent tinted circle (with borderless `.machine-jog-center`).
- `www/machine-bar.js`, `www/style.css`, `test/ui/machine-controls.test.mjs`: Replaced `#mb-jog-z-step-up`/`#mb-jog-z-step-down` with `#mb-jog-z-wheel` — a swipeable knurled Z step wheel with `navigator.vibrate(18)` on `pointerdown` grab and `navigator.vibrate(28)` detent haptic feedback (plus blocked-vibration notice if `false`), `--wheel-offset` visual notch scrolling, mouse-wheel/keyboard/tap support, and queued `stepJog` execution by `STATE.jogStepMm`.
- `www/skins/*/theme.css`, `www/preview.css`, `www/style.css`: Elevated `--cnc-panel` / `--cnc-panel-strong` contrast against `--cnc-bg` across all 4 skins, added unified translucent containers with accent-tinted borders to `.machine-jog-dock-panel` and `.workbench-drawer` (plus a readable pill background on `.machine-jog-dock-core .compact-status`), and excluded `.machine-jog-direction` / `.machine-jog-center` / `.machine-jog-z-slider` from the base `button:not(...)` rule in `www/style.css` so jog arrows have no button box in any skin.
- `www/preview.html`, `www/preview.js`, `www/preview.css`: Streamlined the Prepare & Cut right drawer by removing redundant status/coordinate duplication (`operator-current-state`, truncated `#zero-live-coords`), hiding empty `.prepare-zero-history`, fixing `.zero-origin-actions` to a clean 2-column grid with `Advanced zero options` below, and putting `Preflight` + its state badge on a single header row.
- `www/preview.js`: Fixed jog animation coordinate-frame jump after `Set Work Zero` + `Home All` by using `currentMachineFrame.workZeroMachine` in `liveWorkZeroTablePosition()` for live jog/work positions and syncing `prevCanvasWorkPosition` / `lastCanvasWorkPosition` on `cnc-machine-frame` and non-jogging `cnc-position-update`.
- `www/machine-bar.js`, `www/index.html`, `www/files.html`, `www/preview.html`, `www/app.js`, `www/lib/workbench-controller.js`, `www/style.css`, `www/preview.css`: Centralized `.bottom-nav` rendering in `machine-bar.js` (`NAV_PAGES`: `Files`, `Workbench`, `Settings`, horizontally scrollable for 8+ future pages), moved Logs into `#settings-view` (`#logs-panel`), removed duplicate `More` / `Geometry` nav links from `preview.html`, enabled `.bottom-nav` on `preview.html`, and collapsed `#canvas-toolbar` to `2D | 3D` + expandable `View` tools (`#toggle-canvas-tools`).
- `www/machine-bar.js`, `www/preview.js`, `www/style.css`, `dev/mock-server.mjs`: Added single-row `Smooth` + `0.01` / `0.1` / `1` / `10` mm step buttons (clicking any step size enters Step mode directly), dedicated `Z+` / `Z-` step buttons (`#mb-jog-z-step-up` / `#mb-jog-z-step-down`), `#mb-jog-safe` unchecked by default, `#mb-jog-goto-form` (`X`, `Y`, `Z`, `Go`) with `!important` red `.is-invalid` highlight (overriding `aurora-glass` theme `input` rules) + `#mb-jog-status` error message, gap-free 155 ms jog segment interpolation, consistent work-Z mapping between idle and jog (`zIsWork` in `preview.js`), and a 3D cylindrical cutter toolhead in 3D projection mode.
- `test/mock/mock-server.test.mjs`, `test/ui/machine-controls.test.mjs`: Added mock HTTP and UI/firmware contract tests.

## 2026-11-16 - Prevent double-shifting machine bounds on MockMarlin / DEV-MOCK

- `www/preview.js`: `refreshMachineInfo()` skips `workZeroMachine` offset restoration when `/api/machine/info` reports `DEV-MOCK` / `MockMarlin`, keeping `MACHINE` bounds at `0..1625`, `0..5800`.
- Validation: `npx vitest run test/ui/job-safe-z.test.mjs test/ui/preview-active-bounds.test.mjs test/ui/machine-controls.test.mjs` passed 3/3 files (46/46 tests); deployed `preview.js` to `E:\www\preview.js`.

## 2026-11-16 - Fix Cut start identity mismatch, missing #job-result crash, and mock authorizeStart parity

- `www/preview.js`, `dev/mock-job-runner.mjs`: Fixed `recordPhysicalVerification()`/`startJobRun()` activeRunFingerprint handling, guarded null `jobResultEl` in `setJobResult()` (routing errors to `reportReadinessAction`), and aligned `MockJobRunner.validateStartEvidence()` with `src/main.cpp` (FNV-1a + SHA-256 fingerprints, `startAuthorization` without mandatory legacy `arm.state === 'ARMED'`).
- Validation: `npx vitest run test/mock/mock-job-runner.test.mjs test/mock/mock-server.test.mjs test/ui/job-active-run.test.mjs` passed 3/3 files (118/118 tests); deployed `preview.js` to `E:\www\preview.js`.

## 2026-11-16 - Ask once when starting a fresh cut with an interrupted job saved

- `www/preview.js`: `reviewAndStartJobRun()` now respects the user's prior **Continue With New Job (Keep Saved)** decision (`interruptedPromptDeferredForPath`) instead of re-prompting with `#interrupted-start-dialog`.
- Validation: `npx vitest run test/ui/job-recovery.test.mjs test/ui/job-readiness.test.mjs test/ui/job-active-run.test.mjs` passed; deployed `preview.js` to `E:\www\preview.js`.

## 2026-11-16 - Add Mermaid state-machine documentation in docs/state-machines.md

- `docs/state-machines.md`: Documented `Job Readiness`, `JobRunnerState`, `JogState`, `Recovery`, `ControllerCommunicationState`, and `Wi-Fi AP+STA` as Mermaid diagrams.

## 2026-11-16 - Regenerate thumbnail and file-card metadata from right-click / touch-hold menu

- `www/lib/upload-thumbnail.js`, `www/app.js`, `www/files.js`: Added `regenerateFileThumbnailAndMetadata()` and wired **Refresh preview** into the `.file-actions` right-click/long-press menu on both `/` and `/files`, updating the thumbnail image and size/time badges immediately.
- Validation: `npx vitest run test/ui/files-view.test.mjs test/ui/upload-thumbnail.test.mjs test/ui/files-race.test.mjs` passed 3/3 files (22/22 tests); deployed to `E:\www\`.

## 2026-11-16 - Show workpiece size & machining time on file cards and deduplicate badge/jobPath helpers

- `www/lib/upload-thumbnail.js`, `www/files.js`, `www/app.js`: Added `fileCardBadges()` (`W×H mm` workpiece size + machining time + warnings) in `upload-thumbnail.js` and removed duplicate `fileBadges()` / `jobPathFor()` helpers from both `files.js` and `app.js`.
- Validation: `npx vitest run test/ui/files-view.test.mjs test/ui/upload-thumbnail.test.mjs test/ui/files-race.test.mjs` passed 3/3 files (22/22 tests); deployed to `E:\www\`.

## 2026-11-16 - Animate Bounds Check / test-motion toolpath on canvas and in mock runner

- `www/preview.js`, `dev/mock-job-runner.mjs`, `dev/mock-server.mjs`: Set `activeTestMotion` prior to `/api/test-motion/start` and enabled `realisticTestMotionTiming` in `startMockServer()` (`dist / (feed * override) * 60000` ms, interruptible every 50 ms) so Bounds Check and Aircut stay 1:1 synchronized with the UI animation engine.
- Validation: `npx vitest run test/mock/mock-job-runner.test.mjs test/mock/mock-server.test.mjs` passed 2/2 files (105/105 tests).

## 2026-11-15 - Accept cappedToMachineMax Safe Z in firmware and mock-job-runner

- `dev/mock-job-runner.mjs`, `src/main.cpp`: Accepted `cappedToMachineMax: true` Safe Z values (`0 < effectiveSafeZ <= programSafeZ + extraClearanceMm`) so Bounds Check, Aircut, and Job Start match `www/lib/job-safe-z.js`.
- Validation: `npx vitest run test/mock test/firmware/safe-z-validation.test.mjs test/ui/job-safe-z.test.mjs` passed 9/9 files (159/159 tests).

## 2026-11-15 - Fix generatedFingerprint SHA-256 vs FNV-1a mismatch in secure localhost context

- `www/lib/job-active-run.js`, `www/preview.js`: Exported `safeFingerprint()` and used it in `applyActiveRunParse()` for `jobState.activeRun.generatedFingerprint` so `http://localhost` (`crypto.subtle` SHA-256) no longer mismatches `validateGeneratedRun()`'s `size:...:fnv1a:...` fingerprint.
- Validation: `npx vitest run test/ui/job-active-run.test.mjs test/ui/job-readiness.test.mjs test/ui/preview-active-run-canvas.test.mjs` passed 3/3 files (44/44 tests); deployed to `E:\www\`.

## 2026-11-15 - Automatic run-file regeneration before Bounds/Aircut/Start Cut

- `www/preview.js`: Added `ensureGeneratedRunCurrent()` (calling `active.isGeneratedRunUsable(job)`) and `generateRunInFlight` so any pending or stale transformed `.run.gc` file is automatically regenerated and uploaded before Bounds Check, Aircut, or Start Cut (`350 ms` debounce, no redundant `/api/download` preflight when `overwrite: true`).
- Validation: `npx vitest run test/ui` passed **46/46 files (524/524 tests)**; deployed `preview.js` to `E:\www\preview.js`.

## 2026-11-15 - Replace stale arming wording in active-run and placement messages

- `www/lib/job-active-run.js`, `www/preview.js`: Replaced legacy `re-arm` / `before arming` messages with `Update Run File and re-check fit before cutting` / `Check fit before cutting`.
- Validation: `npx vitest run test/ui/job-active-run.test.mjs test/ui/job-readiness.test.mjs test/ui/preview-active-run-canvas.test.mjs test/ui/ui-version-sync.test.mjs` passed 4/4 files.

## 2026-11-15 - Automated UI version badge and cache-buster sync across all HTML entrypoints

- `scripts/sync-ui-version.mjs`, `package.json` (`npm run ui:version`): Single-command sync for `#ui-version-badge` (`UI YYYY.MM.DD-N`) and `?v=YYYYMMDD-N` query strings across `www/index.html`, `www/files.html`, and `www/preview.html`.
- `test/ui/ui-version-sync.test.mjs`: Enforces that all HTML entrypoints share the exact same version badge and matching `?v=` cache-busters on all local CSS/JS references.
- Validation: `npx vitest run test/ui test/mock test/firmware` passed **79/79 files (929/929 tests)**; deployed `index.html`, `files.html`, `preview.html` to `E:\www\` (SHA-256 verified).

## 2026-11-15 - Align stale UI/firmware string-match tests and commit Safe Z ceiling cap

- `test/ui/files-view.test.mjs`, `test/ui/preview-active-run-canvas.test.mjs`, `test/firmware/system-log.test.mjs`, `src/main.cpp`: Fixed the 3 remaining test-suite string/regex mismatches so the entire test suite is green.
- `www/lib/job-safe-z.js`, `test/ui/job-safe-z.test.mjs`: Committed Safe Z machine-ceiling cap (`ceilingWorkZ`, `cappedToMachineMax`, `adjustmentMessage`) and deployed `job-safe-z.js` to `E:`.
- Validation: `npx vitest run test/ui test/mock test/firmware` passed **78/78 files (928/928 tests)**; `pio run -e esp32cam` succeeded.

## 2026-11-15 - Keep AP+STA alive during background router retry and notify UI on STA connect

- `src/main.cpp`: `tryWifiSta()` now stays in `WIFI_AP_STA` on timeout and schedules `processWifiStaReconnect()` in `loop()` (paused during active job/jog) to retry STA every 20 s, refresh mDNS + `system` telemetry on connect, and turn off the soft AP after 12 s (or 3 s with 0 AP stations). `healthStatusJson()` and `/api/health` now include `staConnected`, `staIp`, and `hostname`.
- `www/machine-bar.js`, `www/style.css`: Added `#mb-wifi-sta-banner` toast/banner notifying connected AP users when local Wi-Fi connects, with clickable `http://<hostname>.local` and `http://<staIp>` links.
- Validation: `pio run -e esp32cam` succeeded; deployed `firmware.bin`, `machine-bar.js`, and `style.css` to `E:` (SHA-256 verified).

## 2026-11-15 - Cumulative planner drain deadline for Marlin ACK watchdog

- `src/main.cpp`: Added `marlinPlannerDrainDeadlineMs` in `noteAcknowledgedPlannerTiming()` so short queued commands no longer overwrite `marlinPlannerWaitAllowanceMs` while a long rapid move is still executing in Marlin's planner.
- Validation: `npx vitest run test/firmware/marlin-transport.test.mjs` passed 35/35; `pio run -e esp32cam` succeeded; deploying `firmware.bin` to `E:`.

## 2026-11-15 - Fix 3D bounds box drawing & unhandled Bounds/Aircut error reporting

- `www/preview.js`, `www/preview.html`: Fixed `draw()` `layers.bounds` to read `toolpathBounds || bounds`, added `catch` error reporting to `sendBoundingBoxTrace()`/`sendAircutToolpath()` + `M400`/`M114` sub-step status in `captureM114()`, and bumped to `UI 2026.11.15-5`.
- Deployed `preview.js` and `preview.html` over WiFi to `http://192.168.8.13` (SHA-256 verified).

## 2026-11-15 - Visible UI version badge and cache-busting query string in preview.html

- `www/preview.html`: Added `#ui-version-badge` (`UI 2026.11.15-4`) and `?v=20261115-4` query strings to CSS/JS asset references to force mobile cache refresh and provide visual version confirmation.
- Uploaded `www/preview.html` to `http://cnc.local/api/upload?path=/www&overwrite=true` (SHA-256 verified).

## 2026-11-15 - Fix Safe Z machine-vs-work limit comparison & max Safe Z offer

- `www/preview.js`: Fixed `refreshMachineInfo()` and `safeZValidationMessage()` so machine Z limits (`currentMachineFrame.safeZ.machineMin/machineMax`, e.g. `0..70`) are never overwritten with work-relative `/api/machine/info` `full.zMax`, added explicit Z-Zero height blocker messages, and added a **Set Safe Z to Max** button in `renderReadiness()`.
- Deployed `www/preview.js` over WiFi to `http://cnc.local/api/upload?path=/www&overwrite=true` (SHA-256 verified).

## 2026-11-15 - Add 15s HTTP timeout to sendCmd() in preview.js

- `www/preview.js`: Added a 15 s `AbortController` timeout to `sendCmd()` so a dropped `/api/cmd` HTTP response no longer leaves `dryRunActionBusy` stuck on `Preparing Bounds Check…`.
- Validation: `npx vitest run test/ui test/mock` passed 54/54 files (627/627 tests).

## 2026-11-15 - Cutting-only recovery tracking & interrupted-cut first choice in Readiness

- `src/main.cpp`: Excluded `startMode == "validated_test_motion"` from `recoveryRequired`, `JobRunnerState::RecoveryRequired` on manual pause interruption, and persistent checkpoints in `beginPausedManualInterruption()`.
- `www/preview.html`, `www/preview.js`, `www/preview.css`: Guarded `stopJobRun()` / `syncRunHistoryFromStatus()` against test-motion runs, and added `#readiness-recovery-banner` at the top of Readiness offering **Resume Interrupted Cut** or **Continue With New Job (Keep Saved)** when an interrupted cut is available.
- Validation: `npx vitest run test/ui test/mock` passed 54/54 files (627/627 tests); `pio run -e esp32cam` succeeded (`1546544` bytes). Deployed `firmware.bin` and `preview.html`, `preview.js`, `preview.css` to `E:` (SHA-256 verified).

## 2026-11-15 - Compact Readiness ordering & Bounds error visibility

- `www/preview.html`, `www/preview.js`, `www/preview.css`: Placed `#readiness-primary`/`#readiness-secondary` directly under `#readiness-summary`, tucked repeatable tools into `<details id="readiness-quick-tools">` (auto-open on `frame` gate, collapsed on later gates to avoid duplicate Bounds/Aircut/Z-zero buttons), added `.readiness-action-feedback.is-error` + explicit `M400` failure context in `captureM114()`, added `.readiness-claim-banner[hidden] { display: none; }`, and restored full mobile `.preview-stage` height.
- Validation: `npx vitest run test/ui test/mock` passed 54/54 files (627/627 tests); deployed updated `preview.html`, `preview.js`, `preview.css` to `E:\www` (SHA-256 verified).

## 2026-11-15 - HTTP ETag / 304 caching and 16 KB buffered SD streaming

- `src/main.cpp`: Added `If-None-Match` header collection, `ETag` + `304 Not Modified` revalidation (`Cache-Control: no-cache` for `.html`/`.js`/`.css`, `public, max-age=3600` for other static assets), and `streamSdFileBuffered()` (16 KB buffer) in `serveSdWwwFile()`.
- Deploy updated `firmware.bin` to `E:` if attached.

## 2026-11-15 - Optional Claim Control in Settings & SD config PIN provisioning

- Added **Control Claim & PIN Lock** to `www/index.html` Settings (`#settings-claim-required`, `#settings-open-operator-panel`), wired in `www/machine-bar.js`. `claimRequired` remains `false` (disabled) by default.
- Added `provisionOperatorFromSdConfig()` in `src/main.cpp` and `dev/mock-server.mjs`: setting `"operator": { "pin": "123456" }` in `/esp32-cnc/config.json` provisions/resets the PIN into ESP32 NVS on boot (clearing lockout/remembered browser) and removes `operator.pin` from the SD config file.
- Deployed `firmware.bin` (`1545104` bytes, SHA-256 `d94f2f3bcaf695becf763e17855bd451c7713396493ecf388b519a02e41581d1`) and updated `www/` (`index.html`, `machine-bar.js`) to verified CNC SD card `E:` (`.cnc-sd-id` `9e6e88bb-3d85-4cc2-a46a-5025d6ee5e2e`) after backing up to `.pio-build/sd-backups/2026-11-15-claim-settings-fw`. Verified all 46 canonical `www/` files and `firmware.bin` (`0` mismatches). Card was not ejected.

## 2026-11-13 - Mobile-first guided workflow & live-cut monitor

- Implemented the 5-step guided workflow stepper (`#workflow-stepper`), inline read-only claim banner (`#readiness-claim-banner`), side-by-side live Work/Machine XYZ + `Open Jog` in `.zero-origin-panel`, visible live `Feed Override` with quick-step buttons during cutting, live progress bar + `data-live-cutting` mobile focus, state-aware Pause/Resume/Stop guidance, and `#job-view` empty-state guidance (`www/app.js`, `www/machine-bar.js`, `www/preview.html`, `www/preview.js`, `www/preview.css`).
- Validation: `npx vitest run test/ui test/mock` passed 54/54 files (627/627 tests).
- Deployed the 5 updated `www/` files to verified CNC SD card `E:` (`.cnc-sd-id` `9e6e88bb-3d85-4cc2-a46a-5025d6ee5e2e`), backed up prior `E:\www` to `.pio-build/sd-backups/2026-11-15-ui-update/www`, and verified SHA-256 hashes for all 46 canonical `www/` files (`0` mismatches). Card was not ejected.
- Pre-existing uncommitted `job-safe-z` edits in `www/lib/job-safe-z.js` and `test/ui/job-safe-z.test.mjs` were left untouched.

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

- Fresh field evidence is in `.pio-build/field-logs/2026-10-23-bounds/logs/job.log`: the KAR bounds XY rectangle completed, then firmware rejected the expected restore from Z 5.000 mm to captured start Z 0.000 mm at uptime 412503. Generated sequence: `/jobs/generated/KAR.gc.bounds.gc`.
- Firmware now retains work-frame/machine Z bounds for every bounds Z command, while the live “cannot move downward from current Z” gate applies to the initial Safe Z admission. The bounds validator permits only exact captured start-Z restoration after return to exact start X/Y and M400; any subsequent XY departure clears that state. Start Safe Z still requires a valid lift.
- The HTTP handler validates and opens the generated path synchronously before returning; once active, the path is covered by active-job mutation locks. No deployment or hardware boot was performed for this fix.
- Regression coverage added. Focused tests and full build validation pending; root review and coordinated validation are next.

## 2026-10-22 handoff: Cut start update deployed

- The final 47-file package `.pio-build/sd-release/2026-10-22-cut-start/` is deployed to verified E: (removable FAT32, 8,011,120,640 bytes; card ID `9e6e88bb-3d85-4cc2-a46a-5025d6ee5e2e`). Current source, staged package, and card payload hashes matched. Firmware: 1,541,632 bytes, SHA-256 `da23b705634eb5120ab982e412635e127d9b97dbf8baf1d74d70e5efc1c9a894`; `www/` has 46 canonical payload files plus one preserved extra.
- The prior card state differed from the older snapshot: root `firmware.bin` was 1,327,872 bytes / SHA-256 `da9c348e8b33ebb2c8e7623f6eab4fb3b47a2694bf69e9ed06daf85f22abeb5f`; `firmware.done.bin` was absent; G-code/jobs/logs/UI contents had changed. Fresh full user-file backup (52 files, 2,079,326 bytes; excludes only protected system metadata) is `.pio-build/sd-backups/2026-10-22-cut-start-202340`, with its hash list in `card-files.json`. All 16 existing non-payload files verified unchanged after deployment.
- `E:\firmware\INSTALL.NOW` was absent. No hardware boot was performed and the SD card was not ejected. Full validation passed: 918/918 Vitest across 77 files, 33/33 native tests, ESP32-CAM build SUCCESS; `admitJobStart` narrowing warning remains at `src/main.cpp:9238`.
- User preference remains: for a tested update ready for hardware acceptance, deploy matching firmware and canonical `www/` to the verified attached CNC SD without another confirmation, after backing up the current card and checking source/staged/card hashes. Preserve all other user files.

## 2026-10-22 - Cut start fix validated; SD deployment next

- Final readiness feedback includes Bounds firmware-rejection details and running percentages for both verification actions. Full Vitest rerun passed 918/918 after this UI-only follow-up; firmware unchanged. Current E: has an older/different payload but the exact KAR source fingerprint matches the project. Deploy only after backing up that current state; the earlier card snapshot is not the deployment baseline.
- Latest field boot confirmed Home/zero completion but all three Cut attempts stopped at line zero due to stale saved Work Zero XY; no Bounds/Aircut start requests reached firmware. See `docs/cut-start-review-2026-10-22.md`.
- Matching source changes add settled pre-G92 counts capture, a successful-zero `zeroRevision` marker, WS/HTTP confirmation fixes, frame-based verification validation, stale-zero readiness gating, and visible Bounds/Aircut feedback. Preserve the firmware Start coordinate check.
- Final validation: 918/918 Vitest, 33/33 native, ESP32-CAM build SUCCESS (existing narrowing warning in `admitJobStart`). Firmware 1,541,632 bytes, SHA-256 `da23b705634eb5120ab982e412635e127d9b97dbf8baf1d74d70e5efc1c9a894`; relevant source hashes stayed unchanged during final validation.
- Next: deploy matching firmware + canonical www to verified CNC SD with backup/hash checks under standing user authorization. Preserve jobs/logs/G-code/config/extras. User acceptance: Home -> physical joystick -> fresh Work Zero/Z Zero -> Bounds -> Aircut -> Cut. Jog smoothness remains out of scope.

## 2026-10-22 - Work Zero feedback review

- KAR field job’s saved Work Zero `(0,0,38.28)` does not match active homed frame `(283.802,431.449,38.28)`; stale-zero rejection is correct. Targeted behavior probes cover matching WS evidence with empty M114 text, mismatched saved reference, and manual raw-capture evidence.
- Bounds/Aircut release their shared busy state after failures. Confirmation-dialog cancellation now reports that no motion was sent instead of leaving a stale “Preparing” status.
- Follow-up focused validation passed 71/71; full suite and firmware validation are handled with the matching zero-confirmation firmware update.

## 2026-10-22 handoff: Jog drain hardware acceptance package

- Tested package is staged at `.pio-build/sd-release/2026-10-22-jog-drain` and was copied to the verified removable CNC SD card on E:. Before deployment, current source and staged package hashes matched the build manifest for all 47 files. After deployment, all 46 canonical `www/` files and root `firmware.bin` matched the same manifest.
- Local backup of the prior card `www/` tree (58 files) and existing root `firmware.done.bin` is `.pio-build/sd-backups/2026-10-22-110309`. Existing jobs, G-code, and logs were preserved. `E:\firmware\INSTALL.NOW` was absent; no hardware boot was performed and the card was not ejected.
- User preference: when a tested update is ready for hardware acceptance, deploy the matching firmware and canonical `www/` payload to the verified attached CNC SD card without another confirmation. Verify card identity and current sources, back up existing `www/` and firmware markers locally, hash-check every payload before and after copying, preserve jobs/G-code/logs/config/extras, and leave safe removal to the user.

## 2026-10-22 - Jog drain fix complete locally; hardware acceptance pending

- Normal release and browser cancellation/focus loss no longer request M410. A one-second delayed
  jog reply also stops new targets without quickstop. STOPPING owns UART until all pending replies,
  M400, then fresh XYZ and M114 acknowledgement confirm completion; only then is Idle published.
- Each drain phase times out after 10 s. Failure attempts M5, reports unresponsive/Error and full
  `jog-unconfirmed` frame invalidation; no automatic M410. Explicit Stop still quickstops and
  invalidates Home. Original missing UART acknowledgement is not yet reproduced or explained.
- New jogs cannot replace active/stopping state, and the browser start guard/cancellation check
  precedes async setup. Duplicate normal stops do not reset the confirmation deadline.
- Diagnostics log phase, pending replies, last command and bounded last RX/age. See
  `docs/jog-drain-fix-2026-10-22.md` for hardware steps and `docs/protocol.md` for current semantics.
- Luna UI commits `c8abe8e` + `79735e0` leave one Work Zero primary action with readiness navigation.
- Full validation: 905/905 Vitest (76 files), 30/30 native C++ tests, ESP32-CAM build SUCCESS.
  Existing narrowing warning in `admitJobStart` remains. Final source hashes match agent build.
- Local package `.pio-build/sd-release/2026-10-22-jog-drain/` contains firmware + all 46 canonical
  UI assets; manifest verifies source/destination bytes and SHA-256 for all 47 payload files.
  Firmware: 1,540,640 bytes; SHA-256
  `FE1071AA6D72715C33F1DF0A28B0B2BF79DE245905E75FB96FD4DB5D8AB879DF`.
- NOT copied to SD/ESP32. Next deployment must install matching firmware AND UI, then Home,
  short jog/release on XY/Z, cancellation/focus-loss, and single Work Zero capture test.
  Existing Stop-latch, zero capture timing and EOF completion findings remain outside this fix.

## 2026-10-22 - Field diagnosis; Work Zero serializer fixed locally

- Supersedes the October 20 pending-install status: SD logs and image hash confirm installation.
  Latest reviewed session `59AD0D54-52DDC697` ran build Oct 18 2026 20:21:22.
- Home succeeded. Six Work Zero operations succeeded in Marlin, but `machineFrameJson()`
  omitted `workZeroValid`. UI predicates therefore timed out and job captures were not saved.
  Added the flag to the shared HTTP/WS frame serializer; mock had already supplied it.
- Full validation: 76 files / 895 Vitest tests passed; ESP32-CAM build SUCCESS. Existing
  `admitJobStart()` narrowing warning remains. New binary is local, NOT on SD or ESP32.
- Normal jog stop at 102325 ms escalated to `jog-quickstop` at 103442 ms after a pending-ack
  timeout. Homing loss is real frame invalidation; do not preserve trust after quickstop.
  Add bounded jog/UART diagnostics and reproduce to establish the pending-ack root cause.
- Three visible XYZ zero entry points remain. Consolidate into one primary Zero/Origin
  action with readiness navigation and clear progress/result feedback.
- Detailed evidence and deployment boundary: `docs/field-review-2026-10-22.md`.
  Local raw logs: `.pio-build/field-logs/2026-10-22-2ba84e75/` (not committed).
- No SD writes, machine commands, or hardware acceptance in this review. Earlier Stop latch,
  zero capture timing and EOF completion issues remain open.

## 2026-10-20 - SD card updated; firmware installation pending

- User requested updating the SD card. Verified removable FAT32 card at `E:\`.
- Rechecked current ESP32-CAM build: SUCCESS. Copied the verified image to
  `E:\firmware.bin` using a staging file, flushed it, and verified SHA-256 after rename.
- Image: 1,539,328 bytes; SHA-256
  `11BB1CC9387B880A269D7320E1C282642884203288A37095051F453F518E1BC0`.
- All 46 canonical `www` files already matched the repository byte-for-byte; none needed
  replacement. Existing extra skin copies were preserved. G-code, jobs, logs and settings
  were not changed.
- Backed up the prior `www` tree and `firmware.done.bin` to
  `.pio-build/sd-backups/2026-10-20-e2a91241/` on this computer.
- Next: safely eject the card, insert it into the powered-off ESP32, then boot and allow
  installation/reboot. Confirm the update log and `firmware.done.bin` afterward.
  Only SD staging is verified; device installation and hardware acceptance are NOT verified.
- The outstanding Stop latch, zero capture timing, and job completion issues in the October 18
  review remain open. This deployment does not claim to fix them.

## 2026-10-18 - Mock live updates and restart checklist

- Mock telemetry now publishes changes made by HTTP handlers and the asynchronous runner
  (controller, machine, job, jog, control). Diagnostic clock changes alone do not generate
  patches. Immediate WS command patches update the same comparison cache.
- `/preview` now serves canonical `www/preview.html`, matching the firmware route.
- Focused socket/API tests: 99/99 passed, including HTTP Home updates, job/controller changes,
  idle revision stability, and preview routing. No hardware commands or deployment.
- Final full-suite validation: 76 files, 894/894 Vitest tests passed; firmware/native results
  from the preceding step remain 22/22 native and ESP32-CAM build SUCCESS.
- Current prioritized findings and operator reconnection steps are in
  `docs/restart-review-2026-10-18.md`; `work/current-task.md` now starts with the actual next work.
- Browser smoke testing was limited by a native confirm dialog automation timeout. The local
  test server was stopped. Do not report the full Home -> Zero -> Start browser flow as verified.

## 2026-10-18 - Firmware error replies no longer advance Home/Zero

- Cooperative operations checked uppercase error tokens against an unnormalized response.
  `Error:` or `Alarm:` could therefore be accepted as a successful terminal response and
  advance to G92 or finalization. Both synchronous and cooperative paths now use the same
  allocation-free case-insensitive error predicate; error handling runs before step advance.
- Validation: 891/891 Vitest, 22/22 native C++ tests, ESP32-CAM build SUCCESS (RAM 29.8%,
  flash 78.0%). Native cases include mixed casing, error plus `ok`, and partial input.
- Firmware was built locally only, NOT installed on ESP32. Hardware behavior remains untested.
- Browser smoke check: file launcher opens `safe-square.gc`, ONLINE and CONNECTED appear,
  Home All is enabled. Full Home/Zero UI completion not yet verified: browser automation
  timed out while trying to handle the native Home confirmation dialog.

## 2026-10-18 - Restart audit: local simulator communication repaired

- Current branch: `feature/phase1-websocket-transport`; September work continued through
  `b897e9f`. Older entries below are historical, not the current implementation checklist.
- Baseline: 76 Vitest files / 886 tests passed. Local socket tests require execution outside
  the restricted sandbox on this Windows host.
- Fixed mock snapshots reporting job `idle` as controller communication state (which locked
  ordinary UI controls). They now use the runner's actual communication state and diagnostics.
- Fixed Home/Work Zero/Z Zero WS patches replacing the complete machine slice with a bare
  frame. Snapshots and patches now share the same slice builder.
- Validation: mock-server + raw WebSocket suites, 96/96 passed including five new communication
  cases. No UI assets copied into mock SD, no real machine commands or firmware deployment.
- Physical connection remains unresolved: user says ESP32 is on a router but not the local
  network. Asked for a working browser address and whether SKR/Marlin is powered.
- Remaining audit findings: mock HTTP/asynchronous changes do not publish all live slices;
  cooperative firmware operation error detection misses mixed-case `Error:`/`Alarm:`;
  September Stop latch has guards but no transition into a stopped state. Hardware F1-F5
  acceptance is still pending; a passing simulator suite does not verify machine behavior.

## 2026-09-15 - NEW FIELD FAILURE: stop-during-Home-All hangs Marlin (docs only, unfixed)

- Session 0F4DC42C: operator Stop (x4) during an active Home All G28 -> priority M410 ack
  timeout x2 -> communication_lost -> auto-recovery looped 5+ times on "M115: Marlin did not
  respond within timeout" -> controller never recovered; printer power cycle required.
- UI behavior was CORRECT: frame invalidated (F-1 reason=job-quickstop twice), everything
  locked with the BLOCKED chip - the operator-visible "Unknown" is the controller-unresponsive
  gate, not a Work Zero defect. The Work Zero chain was simply never reached.
- Also observed: emergencyParser=not-detected (M410 queued, not injected) and the boot itself
  followed reset=OTHER_WATCHDOG (previous session tripped the ESP watchdog).
- NEXT FIELD FIX (needs design decision): stop-during-homing must not send M410 into an
  in-flight G28. Candidate designs: (a) cancel the machine-op and defer M410 until the in-
  flight G28 boundary, (b) homing-aware stop that skips M410 entirely and relies on the G28
  finishing + M5, (c) require/verify EMERGENCY_PARSER capability before ever queueing M410.
  No production change in this pass per the failure rule.
- Meanwhile the Work Zero fix (0cd8e90/eff10bb) is deployed and UNTESTED on hardware - the
  failed session never reached it. Re-test after a printer power cycle: Home All -> Set Work
  Zero without pressing Stop mid-home.

## 2026-09-15 - FIELD BUG FIXED: HTTP zero confirmation resolved a bare frame (UI-only, eff10bb)

- Marko's hardware run hit a real bug in the phase's own fallback: the WS-down confirmation
  (waitForMachineFrameHttp) resolved the RAW /api/machine/frame JSON, but every consumer
  (dispatchConfirmedMachineEvent -> machineFrameFromSlice, zero verification) re-extracts
  .frame from a machine SLICE. Result: an empty frame (work=null, trusted=undefined,
  homing session unknown) replaced the mirror -> "Could not verify zero", Zero/Origin
  "Unknown - Home machine first", frame gate disabled. EXACTLY the reported screenshots.
- Fix: the HTTP confirmation now resolves the same slice-shaped object the WS path delivers
  (frame + position + homedAxes + homingEpoch) and feeds applyMachineSlice. UI-only;
  machine-bar.js changed. Regression guard in work-zero-ownership.test.mjs.
- ACTION FOR MARKO: just reload /preview (and /test.html) - no reflash needed. Then Home All
  -> Set Work Zero -> expect VALID, and continue the S1 suite.

## 2026-09-15 - Work Zero ownership consolidated (field-failure fix)

- Field session 10474D96 (build Sep 14): Home All ok; ELEVEN work-zero sets ALL ok=true
  firmware-side; operator kept retrying XYZ/X/Y because the UI reported failure. Root cause:
  the zero confirmation (waitForSocketSlice) hard-refused while the WS was down, and the WS
  cycled 5x in one session; the browser frame mirror updated only over WS.
- Fixes: (1) telemetry.js reconciles the machine frame over GET /api/machine/frame while the
  WS is not synchronized (revision-ordered, stale frames dropped, same emit('machine') update);
  (2) machine-bar waitForSocketSlice confirms the machine frame over HTTP when the WS is down
  (entry fallback + mid-wait poll); (3) ONE Work Zero flow: Preview Zero panel "Set Work Zero"
  -> machine-bar setWorkZero(axes) WS-first + HTTP confirmation fallback -> preview records
  evidence from the confirmed frame; drawer duplicates/G92 intercepts/per-axis buttons removed
  (per-axis under Preview "Advanced zero options"); Z Zero relabeled tool domain.
- Enable rule: renderZeroGate - firmware frame trusted OR confirmed manual frame; work-zero
  validity deliberately NOT required (circular); no DOM scraping.
- Verified: vitest 877/877, pio native 21/21, esp32cam SUCCESS, jscpd 146 clones. SD www
  redeployed (byte-identical) + fresh firmware.bin (no src changes in this phase beyond none -
  firmware unchanged, only www). Next: Marko re-runs the field procedure (Home All -> Set Work
  Zero -> VALID), then the S1 suite on /test.html.

## 2026-09-13 - Phase 6.7: /test.html is the primary S1 field-test interface

- www/test.html is now fully self-contained: operator instructions, preconditions with live
  READY checks, expected outcomes (incl. must-nots and expected HTTP), EXPECTED REJECTION
  markers, per-subtest PASS/FAIL/NOT EXECUTED + notes (FAIL reveals what-went-wrong + stop
  notice), session event log, copy results, completion summary (F-1..F-5 + HARDWARE VERIFIED).
  Marko can run the whole suite from a phone without DevTools or the markdown doc.
- docs/manual-tests.md stays as the technical reference and now points to /test.html as the
  preferred interface. SD card E:\www	est.html refreshed to the new build.
- Design invariants enforced by test/ui/test-console.test.mjs: API path allowlist (production
  endpoints only), read-only polling, safety interlock gating with data-motion markers, grant
  held in page memory only (never localStorage/sessionStorage/DOM/results/log), confirm
  dialogs before deliberate motion, no invented jog protocol (jog starts happen in the normal
  UI). Firmware untouched this phase.
- Still awaiting physical field execution of the suite (checklist in work/current-task.md).

## 2026-09-13 - Phase 6.5 prepared: S1 hardware acceptance suite (awaiting field execution)

- docs/manual-tests.md now contains the deterministic S1 acceptance suite for F-1..F-5:
  Test A jog-quickstop frame invalidation (+ ordinary-release control), Test B motion-owner
  exclusion (jog/job/test/production; production optional by safety), Test C recovery
  authority (safe RECOVERY_REQUIRED via pause-intact + jog; FRAME_UNTRUSTED on /api/recovery/move;
  /api/cmd M114 allowed vs G0 locked; trusted-frame 1 mm recovery move), Test D start grant
  (no-grant/grant/re-use/identity-mutation), Test E pause-resume + stop smoke.
- Checklist added to work/current-task.md; all five marked pending until Marko reports
  physical results. Deterministic emergency-jog trigger: POST /api/jog/stop {"emergency":true}
  mid-jog. No production code changed in this phase.

## 2026-09-13 - Phase 6 shipped: F-5 firmware-issued one-time start capability (last S1 closed)

- Commit ad677e9: the client-writable "AUTHORIZED" sidecar contract is fully removed.
  Authority is `JobStartGrant` in firmware RAM: issued by operator-gated
  `POST /api/job/authorize-start` ONLY after full objective evidence validation (schema,
  active-run identity, verification record, work-zero/homing identity vs live frame,
  generated validation, byte re-hash) + F-3 exclusivity + frame identity echo. Bound to
  gcodePath/jobPath/activeRunMode/activeRunFingerprint/activeRunSizeBytes/workZeroId/
  homingEpoch/homingSessionId. 128-bit esp_random token, 60 s TTL, consumed by ANY
  presenting job.start attempt (HTTP or WS identically), cleared by
  invalidateMachineFrame. Fail-closed codes: START_GRANT_REQUIRED / INVALID / EXPIRED /
  IDENTITY_CHANGED (403).
- Browser: Start flow persists evidence, then `requestStartGrant(identity)` and carries the
  grant in-memory in the immediate job.start payload. Never persisted anywhere. The literal
  token is no longer written by preview.js or job-safe-z.js.
- Objective evidence checks (validator + byte re-hash) preserved in full and now run TWICE:
  at authorize and at start - a grant means firmware personally validated that exact
  evidence, and the file must still match at start.
- Checklist stays advisory: firmware never reads startChecklist (fence-documented).
- Tests: F-5 fence/anchors promoted (constant contract absent in firmware+browser;
  single-writer lifecycle: one issue, one consume, one clear; use-time identity binding;
  in-memory browser grant); mock direct-bypass denials covered (no-grant, invented,
  consumed, expired, identity-changed, valid-fresh) via runner fixture authorizeStart +
  prepareAuthorizedJob authorize step. Stale-generated fixture now asserts the
  authorization-stage rejection (earlier pipeline stage, same outcome).
- Verified: vitest 850/850, pio native 21/21, esp32cam SUCCESS, jscpd 131 clones.
- Remaining (S2/S3, no S1 open): identity consolidation (F-10 family), Safe-Z policy
  consolidation, readiness consolidation, run-history contamination fix, telemetry
  transport-order cleanup. Field checks pending: F-1 jog-quickstop STALE, F-3
  jog/job-conflict refusals, F-2 recovery-move refusals, and now: job.start without a
  fresh grant must refuse with START_GRANT_REQUIRED; re-using a grant must refuse with
  START_GRANT_INVALID.

## 2026-09-13 - Phase 5 shipped: F-2 firmware-owned recovery-motion authority

- Commit a3c59f7: new operator-gated `POST /api/recovery/move`. Admission
  (`admitRecoveryMotion`) derives from canonical firmware state ONLY: RECOVERY_REQUIRED state,
  Home-All-trusted frame (machineValid+absoluteFromHome+homedX/Y/Z; manual work frames NOT
  accepted), valid work zero, no jog/machine-op/stop-sequence owner, controller comm. Strict
  planner-derived command allowlist (M5/G21/G90/G54/M400 + single G0 X/Y/Z/F, no comments or
  injection, finite numbers, F>0) + machine-envelope target validation after work-zero
  transform. Browser trust fields are ignored by contract.
- /api/cmd bypass CLOSED: during RECOVERY_REQUIRED only read-only diagnostics pass
  (M114/M115/M503/M119/M105); standalone-M5 rejection preserved; other transport gates
  untouched. Outside the recovery state the terminal is unchanged.
- Browser: positionTrust machinery deleted (sessionStorage persistence, operator self-grant/
  untrust buttons + their DOM elements, local invalidation writes, cnc-position-trust trust
  writes). Trust presentation derives from the machine-frame slice
  (firmwareFrameTrusted/established). Motion-only recovery move + production phase 1 send
  through the new endpoint (one command per request, no trust fields). The recovery planner
  gate remains as early-rejection UX, now fed from firmware truth.
- Tests: F-2 browser fences promoted (no persistence/grant; derived presentation; recovery
  endpoint usage); new test/firmware/recovery-motion-authority.test.mjs (route, admission
  rule, strict class incl. explicit absence of G28/G53/G92/G1/M3/M4, envelope check,
  /api/cmd lock) and test/mock/recovery-move.test.mjs (direct-HTTP decisive scenarios:
  untrusted frame + client trust flags => 409 FRAME_UNTRUSTED; invalid work zero => 409;
  wrong state => 409; jog active => 409; trusted+valid => 200; forbidden commands => 400;
  /api/cmd G0 => 409 while M114 => 200). Mock mirrors endpoint + lock. Three pre-existing
  contract tests updated to the new mechanism with intent preserved.
- Verified: vitest 845/845, pio native 21/21, esp32cam SUCCESS, jscpd 128 clones.
- Remaining: F-5 (firmware-issued start token), then identity/safe-Z/readiness consolidation
  (safe-Z policy for the recovery envelope check currently uses discovered profile limits).
- Field checks pending: jog-quickstop STALE behavior (F-1), jog/job-conflict refusals (F-3),
  and now recovery-move refusals with untrusted frame (this phase).

## 2026-09-13 - Phase 4 shipped: F-3 canonical motion-stream admission

- Commit 765c3a8: `admitMotionStream(MotionStreamKind)` + `MotionAdmissionResult` own the
  shared machine-exclusivity ladder (machine-op / jog / job-runner) exactly once, derived
  from the canonical FSMs. All four entry points (admitJobStart, handleTestMotionStart,
  handleProductionResumeStart, handleJogStart) route through it. Ownership is DERIVED - no
  new mutable owner state.
- Behavior changes (all exclusivity-tightening): active jog now denies job/test/production
  starts; machine-op active now denies test/production/jog starts; jog during any active
  job-runner state denied (was Running-only; PausedIntact still converts to
  RecoveryRequired interruption first); production resume now requires trusted-or-manual
  frame + valid work zero (fence-demanded; no browser payload change). Legacy messages
  preserved for pre-existing denials; JOG_ACTIVE / MACHINE_OPERATION_ACTIVE codes only on
  new denials. Comm/SD gates and machine-op superset ladder (OTA/discovery/priority)
  deliberately unchanged - see audit F-3 resolution note for the boundary rationale.
- Mock parity: stream starts now reject while jog is active; jog during PAUSED no longer
  exempted. Machine-op-vs-stream parity NOT mirrored (mock has no machine-op active flag);
  noted as a known mock gap.
- F-3 fences promoted to positive invariants + single-policy guards (owner ladder exactly
  once; no handler reimplements it; exactly four call sites; stream-specific checks stay
  explicit). Three existing anchors updated to canonical mechanism, intent preserved.
- Verified: vitest 829/829, pio native 21/21, esp32cam SUCCESS, jscpd 124 clones.
- Remaining: F-2 (firmware recovery-move gate), F-5 (firmware-issued start token), then
  identity/safe-Z/readiness consolidation. F-1 hardware field check still pending. Field
  check for this phase: jog during an active job must now be refused with
  "jog rejected while a job is active"; production resume without Home All must now be
  refused with the new frame message.

## 2026-09-13 - Phase 3 shipped: F-4 canonical terminal substate cleanup

- Commit 848d646: `resetJobSubstates(JobSubstateResetScope)` owns transient terminal cleanup.
  Scopes: StopInitiated (entering Stopping; stopRequested stays asserted until the priority
  sequence completes) and Terminal (final state / resume completed). Field set owned:
  pauseRequested, stopRequested, directResumeValid, pauseRealtimeHold, pauseMode, tool-change
  FSM (pending/ready/zZeroCompleted/parked/toolConfirmed/routerReadyConfirmed + phase).
  NOT owned (caller/evidence state): pauseInterruptedForManualMotion, streamingPausedReason,
  stopWarning/lastError, toolChange tool/return-position metadata, checkpoint evidence.
- Callers migrated: performJobStop (main + machine-op branches), beginPausedManualInterruption,
  finishPrioritySequence Stopping, setJobError, completeJob, Resuming->Running advance.
  Fixed residue: complete/error left directResumeValid+pauseMode+hold; finish/error/
  interruption/machine-op-stop left tool-change state; resume advance reset only 5 of 7 TC
  fields. Pause and Resume flows deliberately do NOT call the helper (resume authority must
  survive a pause; resume consumes its own authority).
- CRITICAL ordering rule now enforced + tested: persist recovery evidence BEFORE cleanup.
  beginPausedManualInterruption persists its checkpoint (snapshots pauseMode/directResumeValid/
  toolChangePhase) after the M410/M5 sequence and before resetJobSubstates - so a tool-change
  pause interrupted by manual movement still persists WAITING_FOR_TOOL evidence and still ends
  RecoveryRequired. The ordering test failed during development and forced the correct layout.
- Tool-change parallel state: booleans kept (not derivable from phase without a redesign);
  only reset policy centralized (single writer for toolChangePhase="NONE").
- F-4 fences promoted to positive invariants in test/firmware/stop-cleanup-parity.test.mjs.
- Verified: vitest 825/825, pio native 21/21, esp32cam SUCCESS, jscpd 123 clones.
- Next fenced phases: F-3 (unified stream admission), F-2 (firmware recovery-move gate),
  F-5 (firmware-issued start token), then identity/safe-Z/readiness consolidation. F-1
  hardware field check (jog quickstop -> STALE chip) still pending.

## 2026-09-13 - Phase 2 shipped: F-1 canonical frame invalidation (jog M410 trust hole closed)

- Commit b94eb63 on top of phase 1: `invalidateMachineFrame(FrameInvalidationScope, FrameInvalidationReason)`
  is now the single writer for frame trust loss. Scopes: Baseline (machineValid/workZeroValid only;
  homing reference re-derivable from counts - used by machine-op baseline failures) and Full
  (wholesale reset + revision+1 - used by every quickstop). Reasons typed + logged to job.log
  ("machine frame invalidated: scope=... reason=...") for field diagnostics.
- Jog M410 paths (emergency release, both move-ack timeout escalations) now take Full
  invalidation = same trust result as job quickstops. This closes the F-1 defect where a jog
  quickstop left a stale trusted frame (stale job.start echo would pass). Ordinary jog release
  and 10 s session teardown deliberately do NOT invalidate (no M410; horizon drains with acks).
- Establishment paths (Home finalize incl. partial-home downgrade, zero capture/restore,
  manual frame, counts re-derivation) intentionally stay outside the API. Boot interrupted-job
  now bumps revision to 1 (was reset to 0 - inconsistency fixed as a side effect).
- F-1 fences PROMOTED: test/firmware/frame-trust-invariants.test.mjs now has positive
  invariant tests (jog quickstop + both escalations fully invalidate; ordinary release keeps
  trust) + single-writer guards (wholesale reset exactly once, no hand-cleared epoch). Three
  pre-existing tests updated to the canonical mechanism with intent preserved.
- Verified: vitest 820/820, pio native 21/21, esp32cam SUCCESS. jscpd 125 clones (noise).
- Next phases (individually fenced): F-4 resetJobSubstates parity, F-3 unified stream
  admission, F-2 firmware recovery-move gate, F-5 firmware-issued start token. NOTE: field
  verification on hardware still pending for the jog-quickstop scenario (Home All demanded
  after emergency jog release) - expected browser behavior: STALE chip + gated controls.

## 2026-09-13 - Phase 1 shipped: safety fences + dead-state cleanup (no behavior change)

- Commit chain from 987e1e2: e139670 (mock UI single-source + drift guard + AGENTS.md rule),
  bd4f179 (17 SAFETY FENCE it.fails tests for F-1..F-5 + passing anchors),
  d639837 (delete jobRunning + dead dirty globals; recoveryRequired now derived in
  jobStatusJson from state==Stopped||RecoveryRequired - wire contract unchanged),
  725df11 (delete orphaned www/lib/job-core.mjs + test + safety-testing.md entry).
- Fences: test/firmware/{frame-trust-invariants,motion-stream-admission,stop-cleanup-parity,
  job-authorization-fence}.test.mjs + test/ui/recovery-trust-fence.test.mjs. They are
  it.fails INVERTED tests: green today (defect present), RED when a defect is fixed, which
  forces promoting each fence to a real assertion in its fix phase. Never weaken or delete
  a fence to make it green.
- Suite state: vitest 814/814, pio native 21/21, esp32cam SUCCESS, jscpd 124 clones
  (informational). Accepted coverage gap: preview.js twins of the deleted dead module's
  pure functions (clampFeedPercent/computePreflight/effectiveFeedRange/nextJobAction) have
  no direct unit tests - readiness consolidation phase owns them.
- Next phases (individually fenced, in audit S9 order): (2) one invalidateMachineFrame
  policy incl. jog-M410 decision, (3) resetJobSubstates + finish path parity, (4) unified
  motion-stream admission, (5) firmware recovery-move gate, (6) firmware-issued start token.
  Each phase promotes its fences to passing as acceptance proof.

## 2026-09-13 - Layer-2 state-ownership audit complete; refactoring plan ready for approval

- `work/state-ownership-audit.md` is the deliverable: ownership matrix (22 domains), behavior
  matrix (13 behaviors), 14 confirmed multiple-Source-of-Truth findings with file:line evidence
  (F-1..F-14; 5 are S1 safety-class), contradictory-state list, canonical ownership model
  (T0-T5), ordered 11-step refactor plan, 13 invariant tests. Evidence: 4 subsystem audits,
  every load-bearing claim re-verified against source (17/17).
- Top risks, in recommended fix order: (1) recovery raw motion gated only by browser
  sessionStorage positionTrust - move gate to firmware, demote browser flag to display;
  (2) jog-side M410 never invalidates frame trust while every job-side M410 does - one
  invalidateMachineFrame(reason, scope); (3) four divergent motion-stream admissions, none
  checking jog; (4) stop-path substate reset divergence (toolChange residue); (5) job
  authorization literal 'AUTHORIZED' in browser-writable sidecar - firmware-issued token.
- Layer-1 correction: lib/job-core.mjs is ORPHANED (zero importers) - W1 "already diverged"
  was actually "dead twin"; preview.js is the only live preflight. Also dev/mock-sd/www/
  preview.js is a stale manual copy (tests can skew).
- Invariant tests in section 10 double as the acceptance fence: several are expected to FAIL
  against current code (frame-trust policy, stop-reset, admission matrix, transport ordering,
  history contamination, no-DOM gating, safe-Z parity).
- No production code touched in this pass. Next session: get user approval on the §9 order
  (or a subset) before any refactoring commit.

## 2026-09-13 - Duplication audit layer 1 complete; layer 2 (state ownership) seeded

- Skills `jscpd` + `dry-refactoring` (from `vv-bogdanov/jscpd-rs`) installed repo-locally under
  `.zcode/skills/` via `npx skills add vv-bogdanov/jscpd-rs --skill <name> --agent zcode -y`
  (copied, not symlinked) plus `skills-lock.json`. New ZCode sessions auto-discover them; in
  existing sessions read the SKILL.md directly.
- Tool config: repo `.jscpd.json` (minLines 5, minTokens 40, maxLines 20000, maxSize 2mb,
  reporters ai). IMPORTANT: jscpd-rs defaults max-lines to 1000 and silently skips larger files —
  a default run missed main.cpp/preview.js/app.js/telemetry.js/machine-bar.js entirely and
  under-reported 22 vs the true 128 clones. Always scan via `npx jscpd-rs www src` so the config
  applies.
- Results + classification: `work/duplication-audit.md` (128 clones, 3.64%, ~70 families; S1/S2/S3
  severity + CONSOLIDATE vs INTENTIONAL verdicts; nothing refactored yet).
- Highest-value next refactors (when approved, each its own commit): firmware admission/validation
  (main.cpp F11/F13/F2), then guards/loaders/estop transitions (F14/F18/F21/F8/F22/F24); web side:
  shared job-identity module (W2), finish job-core.mjs preflight extraction (W1), one safe-Z limit
  source (W3). Layer-2 state-ownership seeds listed in audit section 8.
- No production code was modified in this task; firmware.bin unchanged (skills/config/docs only).

## 2026-09-04 - Field round 7: jog deadman replaced with a motion-grant model

- Correction to rounds 5-6 notes: "motion self-limits within ~130 ms" was WRONG - the jog runner
  refills the <=80 ms horizon from the retained joystick vector, so without a deadman a vanished
  client jogs forever. The deadman was load-bearing; it was just tuned badly (500 ms) for a flaky
  WiFi link, and every spurious M410 invalidated homing trust.
- New model (user-approved direction): each accepted jog update licenses 400 ms of motion
  (kJogMotionGrantMs). Stalled updates -> horizon drains -> machine stands still (~480 ms after
  the last update) while the session survives for a seamless resume ("jog motion paused" logged
  once per stall). 10 s of silence tears the session down gently (M5, G90, Idle - NO M410).
  M410 remains only for real escalations: graceful-stop ack timeout and Marlin move-ack timeout.
- Net effect: network hiccups pause jogging instead of killing homing trust; a vanished client
  cannot cause runaway jogging (motion stops via the grant) and gets cleaned up after 10 s.
- Verified: vitest 789/789 (contracts rewritten: exactly 2 M410 escalations in the runner, reset
  path M410-free), native 21/21, esp32cam SUCCESS. Firmware 13d94bf1 on SD root.

## 2026-09-04 - Field round 6: auto-recovery proven twice; jog deadman 500→1500 ms

- Auto-recovery proven in the field: two full unresponsive→recovering→connected cycles (~3.3 s
  each) in boot `4867A770`, both triggered by jog-deadman M410s that Marlin ignored. The state
  observer logged every transition exactly as designed.
- "Homing done but UI says not homed" (round 2 of this complaint) root-caused: a 624 ms jog update
  gap fired the 500 ms deadman → M410 quickstop → trusted frame invalidated (absoluteFromHome/
  homed drop is BY DESIGN after a quickstop) → workbench gate correctly demanded re-homing. The
  UI was telling the truth; the deadman was the bug. kJogDeadmanMs is now 1500 ms - safe because
  the jog horizon is <=80 ms and motion self-limits within ~130 ms.
- Reminder for users: after any Stop/M410 quickstop, Home All is required before the position is
  trusted again; work zero set on an untrusted frame does not restore trust.
- Verified: vitest 789/789, esp32cam SUCCESS. Firmware 6c1ffcb8 on SD root.

## 2026-09-04 - Field round 5: auto-recovery shipped; incident timeline fully explained

- Incident (boot `48CCDF85`, user report "bounds/aircut/joystick/buttons dead"): second jog start
  at 187.3 s received no /api/jog/update within the 500 ms deadman → safety M410 → Marlin silent →
  controller Unresponsive at 189 s → bounds/aircut attempts rejected client+server side, joystick
  and all live controls greyed by the ordinary-control guard. All by design; the missing piece was
  self-healing. 0 manual recovery attempts (Retry button unused/unknown).
- Shipped: (1) auto-recovery scheduler in loop() — while Unresponsive, probe M115+M114 every 5 s
  (first probe after 3 s), skipped while stop/job/jog/machine-op owns the transport, restores the
  session automatically the moment Marlin answers; (2) recovery sequence extracted to
  `attemptControllerRecoverySequence()` shared by the manual route and the scheduler; (3) jog
  deadman stop logs `lastUpdateAgeMs`/`sinceStartMs` to separate client-stall from mid-session
  stall.
- Still open: why Marlin went silent mid-session for M410 (link/EMI/Marlin hang — the boot also
  started with OTHER_WATCHDOG), and why the phone's jog updates stalled (phone/AP+STA network).
  The new jog-stop detail line will discriminate on the next incident.
- Verified: vitest 789/789, pio native 21/21, esp32cam SUCCESS. Firmware hash aa53e650 on SD root.

## 2026-09-04 - Field round 4: everything works; workbench homing gate now follows live frames

- Field results (boot `1EC76A66`): 2x Home ok over WS, work zero/Z zero ok over HTTP fallback,
  M115 true on first attempt after an update reboot (flush fix confirmed in the field), WS calm
  (4 connects, lifetimes 15.5/92.6/5.4/194+ s, client 192.168.4.2, heap stable). The earlier
  40-180 ms bounce storm has not recurred; if it does, the `ip=` lines now identify the client.
- Fixed the "UI says homing not done" report: preview.js never consumed the machine slice, so its
  workbench gate (`currentMachineFrame.trusted && absoluteFromHome`) missed homes done via the
  machine bar and started null after every page load. Now `applyMachineFrameSlice` subscribes to
  the machine slice (subscribe() replays the current slice), refreshes `currentMachineFrame`
  continuously, and re-renders only when trusted/absoluteFromHome/workZeroValid/homingEpoch
  change (position-only updates stay silent to keep jog streaming cheap).
- Note: re-homing invalidates saved work zeros by design (homingEpoch bump) - the user must
  re-set work zero after Home All; that part of the flow behaved correctly.
- Verified: vitest 787/787 (65 files); www synced to SD root. Not committed at time of writing.

## 2026-09-04 - Offline round 3: boot-spew poisoning fixed + workbench HTTP fallback

- ROOT CAUSE (Marlin side), caught by the raw-response capture in boot `36E5605E`: after an ESP
  soft restart the first M115 answer is `echo:Unknown command: "..........."|ok|` - the ESP boot
  spew at the wrong baud poisons Marlin's RX line buffer and the probe gets glued into the garbage
  line. The one-shot probe then left `machineProfile.available=false` for the whole session after
  every OTA/SD update (their reboots are always reset=SOFTWARE; hard power boots never showed this).
- FIXES shipped: (1) firmware sends one bare newline + drains before the first probe and retries
  unparseable M115 responses up to 3x (timeout path unchanged - silent Marlin keeps the explicit
  recovery flow); (2) WS client IP captured at connect (disconnect previously logged 0.0.0.0);
  (3) preview.js polls /api/job/status over HTTP every 2 s while the WS transport is not
  `synchronized`, so the workbench stays ONLINE via the existing HTTP command fallbacks instead of
  gating on a dead WS. The bouncing WS transport itself is still unexplained (heap ruled out at
  ~60 KB stable) - next log pull with connect-time `ip=` will show whether the client rides the AP
  (192.168.4.x) or home STA path; meanwhile the pendant is fully usable either way.
- Verified: vitest 782/782 (64 files), pio native 21/21, esp32cam SUCCESS. marlin-transport UART
  audit now expects 3 Serial.print sites. Fresh firmware (hash 36676692...) + www synced to SD root.

## 2026-09-04 - Second offline round: deep log analysis + targeted instrumentation

- Log facts from boot `B2A20F11` (logging build, installed OK): Marlin ANSWERED the boot M115
  within ~26 ms (`parseMachineProfile` only runs on a terminal response) but the response did not
  parse into a profile (`EMERGENCY_PARSER detected=false`). The raw answer was RAM-only, hence
  invisible on SD. Controller comm state never left `Connected` - so the "Controller state" lines
  correctly never fired; the UI "offline" experience is the WS telemetry transport bouncing
  (66 connect/sync/disconnect cycles; first connection lived 1.2 s, all later ones die ~40 ms after
  the snapshot), not the Marlin link. No home/jog was attempted; the UI gates everything when the
  transport is dead. This boot was AGAIN reset=SOFTWARE - no real power cycle has happened since
  the update; the only healthy boots (M115 parsed true) followed real power events.
- New instrumentation: (1) when the M115 profile parse fails, the sanitized raw response
  (200 chars, CR/LF -> '|') goes to system.log; (2) every WS disconnect logs
  `ws client disconnected ip=<addr> lifetimeMs=<n> heap=<n>` (client ip tells AP vs STA path; heap
  rules memory in/out). Both ride existing patterns: M115 line from loop(), disconnect detail
  through the pending-flag hand-off (buffer `wsDisconnectDetail` written by the telemetry task).
- Open questions for the next log pull: what Marlin actually says to M115 after a soft restart
  (suspect: ESP boot spew at wrong baud on SKR RX6 leaves Marlin answering errors), and whether
  the bouncing WS client sits on the AP (192.168.4.x) or STA path and if heap collapses.
- Verified: vitest 772/772, pio native 21/21, esp32cam SUCCESS. Fresh firmware copied to SD root.

## 2026-09-04 - Controller health transitions persisted to SD system log

- Why: the offline-machine field diagnosis from SD logs hit a wall because controller timeouts were
  telemetry-only (`markControllerUnresponsive` never touched system.log). Now
  `ControllerCommManager.onStateChange` fires on real state changes only and main.cpp logs
  `Controller state connected -> unresponsive: timeout: <cmd>: <error>` style lines to the SD
  system log. Deliberately NOT logged: the per-command `waiting` window (would spam during jobs).
- Diagnosis context for the next session: SD-update soft reboots correlate with the Marlin link
  being dead at boot (probe false on boots E594156E and 5A32E41C right after updates; true on hard
  boots). Recommended field action remains a full power cycle of ESP + SKR Pro; if it recurs after
  the next update, the new log lines will show the exact outage timeline.
- Verified: pio native 21/21 (3 new observer tests), vitest 772/772, esp32cam build SUCCESS.

## 2026-09-04 - Optional operator claim (`claimRequired`, default OFF)

- Machine control no longer REQUIRES claiming by default. The persisted setting `claimRequired`
  (NVS `operator`/`claimReq`, default false) selects between open control (OFF: mutating operator
  HTTP routes and WS commands accepted without a session; WS packets may carry epoch 0 / null
  token) and the previous claim-gated behavior (ON: byte-for-byte the old contract). Claiming,
  PIN, lease, Release, and OTA unlock/upload keep working in BOTH modes - claiming is optional,
  never impossible.
- Gate placement matters (do not "simplify" later): the HTTP bypass intentionally lives in the
  `operatorRoute()` wrapper + the two inline upload/update lambdas, NOT inside
  `requireOperatorControl()`. Four handlers registered via plain `httpRoute`
  (`handleOperatorHeartbeat/Release/PinUpdate/OtaUnlock`) call `requireOperatorControl()` directly;
  a blanket bypass there would let anyone Release a claimed session and would drop the claim half
  of OTA unlock. The WS bypass DOES live inside `wsCommandAuthorizationMatchesLocked()`, which
  covers registration, commandQuery, and queued-command re-checks with one statement.
- Toggle endpoint: `PUT /api/operator/settings` with `{"claimRequired":bool}` (strict boolean, 400
  otherwise). Claim-gated ON, open OFF (enabling security never requires security). No epoch bump
  or token clearing on toggle. The control slice and operator status now carry `claimRequired`;
  `readOnly` is `!controller && claimRequired`.
- UI flow: telemetry.js holds the mode (`setClaimRequired`, token demanded only when required);
  machine-bar merges the flag from every operator/control payload, forwards it to telemetry, skips
  revocation and the read-only class in open mode, shows '○ open' + the panel checkbox
  (`mb-operator-claim-required` -> PUT settings, revert+error on failure incl. 423 for viewers).
- Verified: `node --check` clean on machine-bar/telemetry/app/mock-server; vitest 770/770; pio
  native 18/18; esp32cam SUCCESS (RAM 29.6%, Flash 77.1%). Two exact-source contract tests updated
  intentionally (system-log upload lambda, operator-lock controller title); the six locked-contract
  mock tests now pass `operatorClaimRequired: true` and a new mock test covers the open default +
  settings toggle. Not committed - left for review.
- Primary review additions after the implementation pass: the SD upload chunk lambda opens in OFF
  mode too (otherwise default-mode uploads died with "no file provided"); the seven WS-first
  command sites in machine-bar.js use the WS path in open mode as well
  (`controller || machineControlOpen()`); the 5 ms-lease reconnect mock test was deflaked
  (6/6 green full-suite runs after the fix).
- Review round (independent): the firmware WS parse layer was still rejecting token-less packets
  before the open-mode bypass - the two `strlen(token) != 40` gates are now conditional on
  `operatorClaimRequiredSetting`, and the mock's deferred-execution revalidation gained the same
  open-mode bypass for parity. Settings PUT parses via ArduinoJson (real boolean only). New mock
  test pins token-less WS acceptance + claim-flow routes staying 423 in open mode. Final state:
  vitest 771/771 (3 consecutive runs), pio native 18/18, esp32cam build SUCCESS. Not committed.
- Hardware test idea: with no PIN set (fresh NVS), jog/home over WS without claiming; then tick
  "Require control claim (PIN)" in the panel, confirm viewer requests start failing with 423 and
  the checkbox revert path shows the error.

## 2026-08-23 - Race-safe Files grid rendering

- The "every G-code file appears TWICE" bug is fixed in `www/app.js` Files rendering. Root cause:
  `renderFiles` cleared the list up front and appended rows incrementally across awaited per-file
  metadata fetches, so overlapping loads (nav click + hashchange, missing in-flight guard in
  `ensureFilesViewData`, direct refresh/folder/delete/rename/upload calls) interleaved into paired
  duplicates.
- New invariants to preserve:
  - Latest-load ownership: `filesLoadGeneration`/`filesInFlight`; `loadFiles` dedupes concurrent same-
    path loads; `filesLoadRequest(path, generation)` ignores any response whose generation is stale.
  - `renderFiles(items, generation)` is atomic: de-dupe by path, resolve all metadata up front, build a
    DocumentFragment, commit once with `replaceChildren`. It no longer clears up front.
  - Hash-navigation anchors are router-owned; the document click handler only calls `showView` directly
    for non-matching-href (action) anchors. Do NOT make `showView` idempotent.
- `ensureFilesViewData` is unchanged. Row markup/badges/thumbnails/action bindings unchanged. `www/` is
  SPIFFS-served; firmware is untouched (bin sha256 identical before/after).
- Tests: `test/ui/files-race.test.mjs` (9 tests) evaluates the REAL app.js in a stub DOM/Fetch harness
  with manually-resolved deferred fetches. To add a test, resolve the per-URL deferreds exactly as the
  existing tests do. Full suite 741/741; pio native 18/18; esp32cam SUCCESS.

## 2026-08-02 - Phase 3 command-transport documentation sync

- `docs/protocol.md` now defines the implemented authenticated command/query channel, ordered payload
  identity, queue/ledger bounds, reconnect recovery, response sequencing exception, and current action split.
- `docs/architecture.md` now distinguishes historical Phase 1 from current Phase 3, removes WebSocket
  as a blanket out-of-scope item, and records Stop, feed ACK, and session-scoped M115 safety semantics.
- Home/Zero/Start remain HTTP, Jog still needs a coalesced realtime design, and current transport
  hardware validation remains outstanding. No implementation files changed in this documentation step.

## 2026-08-02 - Safety capability session-trust follow-up

- `capEmergencyParser` and `capRealtimeReporting` are runtime evidence from a successful current-session
  M115 only. NVS continues to preserve geometry and non-safety metadata, but cannot restore either
  safety flag true after boot or a controller-session change.
- Communication loss and recovery invalidate both flags. A valid recovery M115 is parsed before the
  existing M114 probe, and either failed probe leaves the flags false; Connected is still published
  only after the full M115 then M114 sequence succeeds.
- Focused firmware contracts pass **57/57**. PlatformIO native/build verification remains for the root
  agent because escalation for its user-level cache/toolchain was rejected at the environment usage limit.

## 2026-08-02 - Feed override acknowledgement authority

- Feed override request admission publishes pending M220 diagnostics without changing the applied percent;
  exact terminal success is now the only authority that updates it in firmware and the mock runner.
- Error and timeout retain the prior applied value. Job-start and Production Resume M220 targets follow
  the same rule, and job timing continues to use the applied percentage.
- Machine Bar and Preview use a 12-second confirmation window and require exact command, terminal response,
  no error, and matching applied percent. Preview metadata is written only after that proof.
- Focused tests pass **139/139**. Native/build remain for the root agent because PlatformIO cache access
  was sandbox-blocked and the escalation request was rejected by the environment usage limit.

## 2026-08-02 - Stop and boundary-pause safety follow-up

- Authorized software Stop no longer waits behind the WebSocket command timeout. WS and the existing
  operator-protected HTTP route are dispatched redundantly, with rejection handlers attached, and a
  preinstalled canonical job-slice waiter is the sole success authority.
- The UI no longer infers that M5 was unsent from a missing HTTP/WS response. Unconfirmed Stop directs
  the operator to the physical emergency stop; confirmed communication loss says controller receipt
  cannot be verified. Only `ERROR` + `COMMUNICATION_LOST` keeps synchronized Stop enabled.
- Firmware accepts that exact error state for an explicit best-effort priority `M410` then `M5`
  attempt and retains rejection for every other `ERROR`. Boundary `PAUSING` is described as pending
  motion, while only confirmed paused states are described as held.
- Focused verification passed **105/105** tests, native verification passed **18/18**, and the
  ESP32-CAM build succeeded at 29.4% RAM / 76.3% Flash.

## 2026-08-02 - Mock Phase 3 WebSocket command parity

- The dev mock now publishes a sequenced authoritative `job` patch whenever a completed WebSocket
  operation changed runner state; command acknowledgements/results remain complete and unsequenced.
- Session replacement/revocation clears queued work along with the session ledger, and the deferred
  executor refuses inactive, wrong-epoch, missing-ledger, completed, or identity-mismatched entries.
- Idempotency payload identity intentionally preserves JSON object insertion order to match the
  browser and firmware serializers. Exact ordered duplicates recover the result; reordered keys are
  `IDEMPOTENCY_CONFLICT`.
- Focused mock-server verification passes **42/42**. The queue and ledger bounds, same-session
  cross-socket recovery, and HTTP/mock job paths remain covered and unchanged.

## 2026-08-02 - Firmware command transport follow-up

- A full command ledger no longer loses its oldest recoverable result if the execution queue rejects
  a new command: registration restores both the exact overwritten slot and the prior order counter.
- Deferred command results are bound to the WebSocket connection instance that submitted them using a
  monotonically advancing nonzero per-slot generation. Reusing a numeric client slot cannot receive a
  prior connection's result; the completed session ledger remains the recovery source for an
  authenticated `commandQuery`.
- Focused transport source audits cover rollback, connect-time generation, command-to-response
  propagation, stale-generation filtering, and ledger completion before response queueing.
- Verification passed for **57/57** focused firmware transport/runtime JavaScript tests,
  **18/18** native tests using PlatformIO's installed MinGW toolchain, and the ESP32-CAM build
  (29.4% RAM, 76.3% Flash).

## 2026-08-02 Browser command-ledger repair handoff

- Completed client-ledger entries are request-bound by action, serialized payload, and control-session
  epoch. Exact retries receive the cached result; conflicting command-id reuse is rejected without a
  WebSocket send.
- Pending command storage remains capped at 32. On capacity pressure only, the browser reclaims the
  oldest entry whose listeners have all timed out; it never evicts an entry with an active caller.
- Ordinary reconnect recovery and authorization-revocation clearing remain unchanged. Focused browser
  protocol tests cover completed replay identity and bounded-capacity recovery.

## 2026-08-02 - Phase 3 command-transport repair

- Audit confirms command responses must move to a dedicated unsequenced sender; the current firmware drops their payload and advances telemetry sequence state.
- The WebSocket callback and Arduino loop are separate FreeRTOS tasks. The repair will use real cross-task command/response queues, keep machine execution on the main loop, and protect the session-scoped idempotency ledger with a dedicated mutex.
- Firmware now follows that design: command responses never touch telemetry sequence/revision state, response writes occur only on the network task, queue-full registration rolls back cleanly, disconnected results remain queryable, and new/released operator sessions clear incompatible queue and ledger state.
- HTTP and WS Stop/Pause/Resume/feed dispatch now share the same internal operations rather than duplicating state transitions.
- Browser reconnect recovery, authenticated queries, bounded listener/ledger state, centralized authorization revocation, and safe ambiguous-result handling are implemented. Machine controls confirm all four migrated operations from newer canonical job slices without mutating state from command results.
- Native protocol helpers now have 18 passing tests, including complete unsequenced packet fields and JSON escaping. The ESP32-CAM build succeeds at 29.4% RAM and 76.3% Flash; mock/browser executable transport and queue/disconnect tests have been added.
- Final verification passed: JavaScript **597/597 across 51 files**, twice consecutively; native C++ **18/18**; ESP32-CAM build **29.4% RAM** and **76.3% Flash**.
- Physical hardware was not tested. No high-frequency Jog transport or additional machine actions were added.
- Shared Pause/Resume/Stop/feed operations are now used by both HTTP and WebSocket dispatch. Remaining
  command migration is Home/Work Zero, then Job Start; Jog stays last and requires a separate
  coalesced realtime transport rather than generic command messages.

## 2026-07-30 - Phase 3B: Token Lifecycle Wiring & Stop Command Migration

- Completed Phase 3B initial migration. All 584 tests pass.
- **What was built**:
  - `applyLocalOperatorAuthorization` in `machine-bar.js` now manages the WS command token lifecycle. It reads `data.socketCommandToken` from Claim/Reconnect response bodies and forwards it via `window.CncTelemetry?.setSocketCommandToken(token, epoch)`. Release and all non-controller transitions call `clearSocketCommandToken()`. Optional chaining prevents load-order issues.
  - `genCommandId(prefix)` helper added — uses `crypto.randomUUID()` with `Math.random()+Date.now()` fallback to generate collision-resistant command IDs for idempotency.
  - `stopJob()` now tries `CncTelemetry.command('safety.stop', ...)` first (5 s timeout) when the operator holds the controller role. WS rejections and timeouts are caught and logged; the HTTP `criticalJobPost('/api/job/stop')` fallback always runs if the WS path fails.
- **What remains (Phase 3C)**:
  - Add WS command handlers in `processWsCommandQueue()` for: `job.pause`, `job.resume`, `job.start`, `machine.home`, `machine.setWorkZero`, `job.setFeedOverride`, jog actions (`jog.start`, `jog.update`, `jog.stop`).
  - Migrate corresponding JS functions in `machine-bar.js` (and `preview.js` where applicable) to use `CncTelemetry.command()` with HTTP fallback (same pattern as `stopJob`).
  - After each batch: run all 51 test files, build firmware, update docs, commit.


- Completed Phase 3A on `feature/phase1-websocket-transport`. All 33 mock-server tests pass.
- **What was built**: A full round-trip for secure, authenticated WS commands:
  - The firmware generates a fresh 40-hex `socketCommandToken` on every new Claim or Reconnect and clears it on Release. It is returned only in Claim/Reconnect HTTP response bodies, never in state slices or snapshots.
  - The browser stores the token via `CncTelemetry.setSocketCommandToken()` and uses it inside `CncTelemetry.command()` to send `{ type: "command", commandId, action, authorization: { controlSessionEpoch, socketCommandToken }, payload? }` WS packets.
  - The firmware validates the epoch+token pair before queuing the command. It sends `commandAck` (accepted/rejected) immediately and `commandResult` after execution.
  - A client-side idempotency ledger (64 entries) tracks completed commands so re-sending the same `commandId` returns the cached result rather than re-executing.
  - `commandQuery` allows result recovery after a reconnect for any in-flight or recently completed command.
  - The first concrete WS command is `safety.stop` (and its alias `job.stop`).
- **What remains (Phase 3B/3C)**:
  - Migrate remaining machine control commands (Jog start/update/stop, Home, Work Zero, job Start/Pause/Resume/Stop/feed-override) from HTTP POST to WS `command` packets.
  - Wire `CncTelemetry.command()` into the UI operator module: call `setSocketCommandToken` on Claim/Reconnect, `clearSocketCommandToken` on Release/session expiry.
  - Add firmware command handlers for each migrated action.
- **Key design decisions**:
  - `commandAck`/`commandResult` bypass the telemetry protocol-envelope sequence checks — they are handled before the seq/stateRevision path.
  - `controlSessionEpoch` acts as a replay-attack barrier; mismatched epoch always returns `UNAUTHORIZED`.
  - `socketCommandToken` is ephemeral and never persisted to SD, NVS, or state snapshots.


## 2026-07-29 - Final Phase 2 safety/DOM guard pass

- Both machine-bar and Preview Stop are now visible/enabled whenever WebSocket live state is stale, regardless of the last job state. Synchronized views continue to use normal Stop state rules.
- Real static and generated machine-mutation controls now carry explicit live-control markers, including Preview X/Y zero, all Jog inputs, recovery movement, Production Resume, tool-change, feed override, and Index machine-configuration commands. Dynamic readiness and recovery actions are marked at creation time; Stop carries an explicit safety-exception marker.
- HTTP responses are now acceptance/result channels only. A reusable bounded WebSocket-slice waiter confirms M114, Home, zero, feed, Jog, and job state transitions; timeout leaves the last authoritative live state unchanged.
- Zero/trust follow-ups use confirmed socket frames and duplicate confirmed revisions do not create duplicate events/history. Commanded Jog positions are isolated as animation data.
- Firmware, mock, HTTP operator responses, and socket control slices now include `controlSessionEpoch`. New sessions increment it, same-active-session heartbeat/reconnect preserves it, and browser authorization requires an exact local/global epoch match instead of comparing owner display text.
- Recovery/trust regression coverage now asserts the socket-confirmed event path and no longer expects the removed response-derived event payload.
- Production Resume and test-motion start responses are acceptance-only too; matching stream-mode/path job slices confirm those workflows before their UI-only motion tracking starts.
- Final verification: two consecutive **569/569** JavaScript passes across 51 files, **13/13** native tests, and an ESP32-CAM **SUCCESS** build using **83,428 bytes RAM (25.5%)** and **1,482,257 bytes Flash (75.4%)**.
- Hardware was not flashed or exercised. Phase 3 command migration and WebSocket Jog remain intentionally unstarted.

## 2026-07-29 - Phase 2: Socket-Only Authoritative Live State Handoff

- Follow-up step 1 closes the stale-control and machine-frame gaps:
  - Ordinary controls now fail closed when `CncTelemetry` is missing, the transport is not synchronized, or controller communication is not `connected`. A shared guard survives later Machine Bar and Preview renders; Stop and Retry remain available.
  - The canonical `machine` subscriber now merges `position`, the full authoritative `frame`, `homedAxes`, and `homingEpoch` without reconstructing trusted machine coordinates from browser assumptions.
- Follow-up step 2 closes operator ownership and lease gaps:
  - The socket `control` slice contains stable global lease fields and clears the presented owner after expiration.
  - Browser-local `controller` authorization survives a matching global owner patch but is revoked by inactive or different-owner state; viewers cannot be promoted by socket ownership data.
  - A bounded 12-second HTTP authorization heartbeat renews long-job leases. It stops while hidden/failed or after authorization loss, and stored-browser restoration uses one reconnect POST rather than status polling.
- Follow-up step 3 closes persistent-stale and malformed-log gaps:
  - A six-second full-snapshot watchdog closes and reconnects a live socket when an idempotent resync request or replacement snapshot is lost. Sync packets do not clear it; only atomic validated snapshot installation does.
  - Snapshot log IDs must be unique, already ascending, and contiguous with exact oldest/latest/next metadata.
- Follow-up step 4 adds executable regression coverage:
  - Six DOM interaction tests exercise fail-closed ordering with real IDs, complete frame delivery, Claim/global-patch authorization, heartbeat, and stored reconnect.
  - Four socket-timer tests cover lost/malformed/valid replacement snapshots and non-contiguous log rejection.
  - One deterministic mock test proves repeated heartbeat renewal throughout a simulated long job. Focused result: 97/97.
- Follow-up step 5 verification:
  - Two consecutive complete JavaScript runs: **556/556**, 50 files, both clean.
  - Native ControllerCommManager tests: **13/13**.
  - ESP32-CAM build: **SUCCESS**, RAM **83,428 bytes (25.5%)**, Flash **1,481,941 bytes (75.4%)**.
  - Physical hardware was not flashed or exercised.
- Completed Phase 2: Socket-Only Authoritative Live State on `feature/phase1-websocket-transport`:
- Key Highlights:
  1. Authoritative Support for All 8 Canonical Slices (`src/main.cpp`, `dev/mock-server.mjs`, `www/telemetry.js`): Full WebSocket snapshots emit all 8 canonical slices: `system`, `controller`, `machine`, `job`, `jog`, `control`, `log`, `machineProfile`.
  2. Bounded Log Ring Buffer (`src/main.cpp`): Implemented zero-allocation `BoundedLogRingBuffer` (capacity 32) protected by a dedicated `logRingMutex`. The producer performs only O(1) insertion and incremental event enqueue; snapshots copy to global scratch under the short ring lock and serialize after releasing it.
  3. Atomic Snapshot Replacement (`www/telemetry.js`): `applySnapshot()` constructs `nextState` across all 8 canonical slices, replaces `state` and `mirroredState` store, updates `bootId`, sequence, state revision, log cursor, clears `resyncPending`, updates transport status to `synchronized`, and ONLY THEN dispatches subscriber callbacks.
  4. Strict Resync & Patch Gating (`www/telemetry.js`): Sets `resyncPending = true` on sequence gap, regression, or `bootId` mismatch. Ignores incoming `patch`/`delta`/`event` messages while `resyncPending` or `stale`. On `bootId` mismatch, clears all live slices, resets state, sets `resyncPending = true`, and requests a full snapshot.
  5. Separated HTTP Diagnostics from Live Telemetry State (`www/telemetry.js`, `www/app.js`, `www/machine-bar.js`, `www/preview.js`): Refactored `CncTelemetry.request()` / `diagnosticRequest()` to return HTTP JSON directly to callers without calling `emit()` or mutating `CncTelemetry.state`. Removed normal-workflow HTTP status polling; only explicit log and job diagnostic buttons retain read endpoints.
  6. Transport Liveness & Failed State (`www/telemetry.js`): Implemented heartbeat liveness monitor checking `lastServerMessageMs`. Idle timeout (> 7000ms while synchronized) marks status `stale` and closes WebSocket to trigger reconnect. Transitions status to `failed` after > 5 failed reconnect attempts.
  7. Backward-Compatibility Subscriber Aliases (`www/telemetry.js`, `www/machine-bar.js`, `www/app.js`, `www/preview.js`): Normalized component subscriptions to `system` and `machine` canonical slices while maintaining legacy `cnc-telemetry-health` and `cnc-telemetry-position` custom events.
  8. Executable Quality Verification:
     - `npm test`: **556/556 tests passed** across 50 test files in two consecutive runs (0 failed).
     - `pio test -e native`: **13/13 native C++ test cases passed** (0 failed).
     - `pio run -e esp32cam`: **SUCCESS** (RAM: 25.5% [used 83,428B of 327,680B], Flash: 75.4% [used 1,481,941B of 1,966,080B]).
  9. Physical hardware was not flashed or exercised. Machine control commands remain HTTP, and WebSocket Jog has not started.

## 2026-07-29 - Explicit P000 Failed Command Recording & CRLF Line Accounting Handoff

- Completed 2 final parity corrections on `feature/phase1-websocket-transport`:
- Key Highlights:
  1. Explicit `P000` Failed Command Recording (`src/main.cpp`, `dev/mock-job-runner.mjs`, `test/firmware/controller-communication.test.mjs`): Updated `setJobCommunicationLost(const String &message, const String &failedCommandOverride = "")` to accept an explicit failed-command override parameter. In `handleJobPause()`, when `P000` write fails, `setJobCommunicationLost(errMsg, "P000")` is called. Proved `jobStatus.communicationLostCommand`, communication-loss checkpoint/log (`"communication_lost command=P000"`), `jobStatusJson()` (`"command":"P000"`), and mock endpoint state (`communicationLostCommand: "P000"`) all contain `"P000"` without overwriting `jobStatus.lastCommand` (the previously acknowledged G-code line).
  2. Exact CRLF / LF Line Terminator Byte Accounting (`dev/mock-job-runner.mjs`, `test/mock/mock-job-runner.test.mjs`): Updated `MockJobRunner.prototype.stream` line splitting to use regex matching `[^\r\n]*(?:\r?\n|$)` to preserve exact line terminator sizes (LF = 1 byte, CRLF = 2 bytes, final line without newline = 0 terminator bytes, blank CRLF lines = 2 bytes). Added test suite in `mock-job-runner.test.mjs` proving intermediate and final acknowledged byte offsets for LF, CRLF, non-newline final line, and blank CRLF lines.
  3. Verification:
     - `npm test`: **520/520 tests passed** across 48 test files (0 failed).
     - `pio test -e native`: **13/13 native C++ test cases passed** (0 failed).
     - `pio run -e esp32cam`: **SUCCESS** (RAM: 19.7%, Flash: 74.2%).

## 2026-07-29 - Firmware and Mock Parity Corrections Handoff

- Completed 4 final firmware and mock parity corrections on `feature/phase1-websocket-transport`:
- Key Highlights:
  1. Preserved `PAUSED_INTACT` After Failed `R000` Write (`src/main.cpp`): In `handleJobResume()`, removed `setJobError()` on pre-write `R000` rejection. `jobStatus.state` remains `PausedIntact`, `directResumeValid` remains `true`, `pauseRealtimeHold` remains `true`, and open/checkpointed job file is preserved. Sets `lastError` and returns HTTP 503 so the operator can retry Resume.
  2. Accurate `P000` Failure Representation (`src/main.cpp`, `dev/mock-job-runner.mjs`): In `handleJobPause()`, failed `P000` write calls `setJobCommunicationLost()`, transitioning state to `Error` with `COMMUNICATION_LOST`. Does not claim `PAUSED_INTACT` or report "Motion held". Stops sending stream lines, requires Stop/recovery, and preserves active job checkpoint on SD. Updated mock runner `pause()` to match production behavior.
  3. Restored Mock Stream Parity & Workspace Validation (`dev/mock-job-runner.mjs`, `test/mock/mock-job-runner.test.mjs`): Restored line byte accounting, acknowledged byte offset after complete source line, progress percentage, non-G54 workspace rejection when `allowedWorkspaceCommands` is false, and blank-line offset behavior. Added tests proving byte offset advances beyond zero, final offset equals file size, forbidden G55 is rejected, and allowed G54 is accepted.
  4. Explicit Production & Mock Parity Source Audit Tests (`test/firmware/controller-communication.test.mjs`): Added Source Audit test (Test 24) verifying production source semantics in `src/main.cpp` for `R000` (fails if `setJobError` is called), `P000` (verifies `setJobCommunicationLost`), and `M220` preamble failure (verifies error capture before `jobStatus` reset).
  5. Verification:
     - `npm test`: **516/516 tests passed** across 48 test files (0 failed).
     - `pio test -e native`: **13/13 native C++ test cases passed** (0 failed).
     - `pio run -e esp32cam`: **SUCCESS** (RAM: 19.7%, Flash: 74.2%).

## 2026-07-29 - Terminal Response Error State Promotion, Gated UART Drain & Recovery Token Tightening Handoff

- Completed 6 core correctness fixes on `feature/phase1-websocket-transport`:
- Key Highlights:
  1. Terminal Response Error State Promotion (`src/controller_comm.cpp`): Terminal `ok`, `Error:`, `Alarm:`, or `!!` clear active `OrdinarySync` transaction and transition communication state to `Connected`, preserving the actual Marlin error string. State never remains stuck in `Waiting`.
  2. Gated UART Drain Order (`src/main.cpp`): `executeSynchronousCommand()` calls `reserveTransaction()` FIRST. `drainMarlinInput()` runs ONLY AFTER reservation succeeds. If reservation is denied, UART input is untouched.
  3. Production Resume Preamble Error Capture (`src/main.cpp`): Captures `lastFeedOverrideCommand`, `lastFeedOverrideResponse`, and `lastFeedOverrideError` BEFORE resetting `jobStatus = JobRunnerStatus()`. Returns HTTP 503 with exact captured error details.
  4. Realtime P000 / R000 Writer Failure Handling (`src/main.cpp`, `dev/mock-job-runner.mjs`): `handleJobPause()` enters `PausedIntact` ONLY when `P000` write succeeds; `handleJobResume()` continues ONLY when `R000` write succeeds. On failure, explicit HTTP 503 error is returned and state/recovery evidence are preserved.
  5. Tightened Recovery Probe Token Ownership (`src/controller_comm.cpp`): `RecoveryProbe` writes require `transactionToken > 0 && transactionToken == activeTransaction.token`. Token 0 write is rejected, and a second probe is rejected while another recovery transaction is active.
  6. Unit Test Expansion & Quality Verification (`test/test_controller_comm/test_controller_comm.cpp`, `test/firmware/controller-communication.test.mjs`, `test/ui/machine-controls.test.mjs`): Added 3 native state-machine unit tests (`pio test -e native`: 13/13 PASSED in 1.51s). Added mock handler tests for preamble failure, P000 failure, and R000 failure. Updated UI disabling test to execute exported `window.LowRiderMachineBar.renderControllerStatus()` directly (`npm test`: 512/512 PASSED across 48 test files).

## 2026-07-29 - OrdinarySync Transaction Ownership Fix & Native C++ Unit Tests Handoff

- Resolved OrdinarySync self-blocking bug and enforced transaction ownership on `feature/phase1-websocket-transport`:
- Key Highlights:
  1. Pure Decoupled C++ State Machine (`src/controller_comm.h`, `src/controller_comm.cpp`): Extracted `ControllerCommManager`, `SyncTransaction`, `ControllerCommunicationState`, and `ControllerCommandClass` into pure C++ without Arduino, FreeRTOS, or hardware dependencies. Implemented monotonic `transactionToken` generation reservation, permission checks, pre-write state restoration (`onPreWriteFailure`), terminal response state promotion (`onTerminalResponse`), timeout transition to `Unresponsive` (`onTimeout`), and recovery management.
  2. Native PlatformIO Unit Test Suite (`platformio.ini`, `test/test_controller_comm/test_controller_comm.cpp`): Configured `[env:native]` with `-std=c++11` and installed `toolchain-gccmingw32`. Added 10 executable C++ test cases in `test_controller_comm.cpp` covering all required state-machine scenarios (connected reservation, write permission validation, unrelated transaction rejection, terminal success, timeout to unresponsive, pre-write failure restoration, SafetyStop non-promotion, RecoveryProbe persistence, managed stream active ownership, and Production Resume preamble failure simulation). `pio test -e native` PASSED all 10 test cases in 1.35s.
  3. Firmware Integration (`src/main.cpp`): Integrated `ControllerCommManager` into `src/main.cpp`. Updated `writeControllerLine` to validate token matching during `Waiting`. Updated `executeSynchronousCommand` and `readMarlinResponseFor` to reserve, validate, and release transaction tokens. Updated `processMachineDiscovery()` (`M115`) to participate in transaction token reservation, transition to `Waiting` during discovery, and mark `Unresponsive` with `failedCommand: "M115"` if M115 times out.
  4. Production Resume Preamble Error Handling (`src/main.cpp`): Updated `sendFeedOverrideImmediate()` to NOT mutate `jobStatus.feedOverridePercent` when `M220` fails. Updated `handleProductionResumeStart()` to check `sendFeedOverrideImmediate()` return; if false, closes file, clears checkpoint, sets `jobRunning = false`, and returns HTTP 503 error with exact failure details.
  5. Browser Control Disabling & Tests (`www/machine-bar.js`, `test/ui/machine-controls.test.mjs`): Updated `renderControllerStatus()` to dynamically query and apply `.requires-controller-comm` class and `disabled = true` to all ordinary controls (`#mb-home-all`, `#mb-set-zero`, `#mb-terminal-send`, `#action-bounds`, `#action-start-job`, `#action-production-resume`, `.feed-override-btn`, etc.) whenever state is `unresponsive`, `recovering`, or `waiting`. Guaranteed Stop (`#action-stop-job`, `#mb-stop`) and Retry (`#btn-retry-controller-conn`) remain enabled (`disabled = false`). Added browser control disabling unit tests in `test/ui/machine-controls.test.mjs`.
  6. Verification: `npm test` passed 48 test files (509 tests passed, 0 failed). `pio test -e native` passed 10/10 test cases cleanly. `pio run -e esp32cam` compiled cleanly with 0 errors (RAM: 19.7%, Flash: 74.1%).

## 2026-07-29 - Centralized Raw UART Writes & Explicit Command Permission Model Enforcement Handoff

- Completed centralization of raw UART writes and command permission model enforcement on `feature/phase1-websocket-transport`:
- Key Highlights:
  1. Centralized Production UART Writer (`src/main.cpp`): Implemented `bool writeControllerLine(const String &command, ControllerCommandClass commandClass, bool priorityLog, String &error)`. All production Marlin command TX calls in `src/main.cpp` now route through `writeControllerLine()` or `executeSynchronousCommand()`. Raw `Serial.print` calls exist ONLY inside `writeControllerLine()`.
  2. Legacy Overload Removal (`src/main.cpp`): Deleted legacy compatibility overloads `readMarlinResponseFor(uint32_t, bool)` and `readMarlinResponse(bool)`. All command transactions carry explicit `const String &cmd`, `ControllerCommandClass cmdClass`, and `bool promoteConnectedOnTerminal`.
  3. Explicit Command Classes (`src/main.cpp`): Updated `enum class ControllerCommandClass` to 5 explicit variants: `OrdinarySync`, `ManagedJobStream`, `ManagedJogStream`, `SafetyStop`, `RecoveryProbe`.
  4. Permission Gating & Pre-checks (`src/main.cpp`): Gated `Production Resume`, `Feed Override`, `Home`, `Jog Start`, `Jog Update`, and `jog tick` with `checkCommandPermission()`. `M410`/`M5` safety stops are allowed unconditionally without restoring state to `Connected`.
  5. Test Verification & Firmware Build (`test/firmware/marlin-transport.test.mjs`, `test/firmware/streaming-execution.test.mjs`): Added source-audit single-writer test in `marlin-transport.test.mjs`. Updated streaming expectations for `writeControllerLine`. Ran `npm test` passing 48/48 test files and 508/508 tests. Compiled firmware cleanly using PlatformIO (`pio run -e esp32cam`, 11.5% RAM, 62.1% Flash).

## 2026-07-28 - Controller Communication Correctness & Safety Fixes Pass 2 Handoff

- Completed production firmware and browser UI controller communication correctness fixes pass on `feature/phase1-websocket-transport`:
- Key Highlights:
  1. Synchronous Command Timeout Contract (`src/main.cpp`, `dev/mock-server.mjs`, `www/preview.js`): `handleCommand()` timeout returns HTTP 503 `{ ok: false, error: "Marlin did not respond within timeout.", controllerState: "unresponsive", failedCommand: "<cmd>" }`. Marlin `Error:`, `Alarm:`, or `!!` returns HTTP 400 `{ ok: false, error, response, controllerState: "connected" }`.
  2. Marlin Timeout Browser Contract (`www/preview.js`): `captureM114()` throws immediately after `M400` failure/timeout and `M114` is NEVER sent. Browser state is no longer promoted to `connected` on HTTP 200.
  3. Single Low-Level Command Dispatcher & Gating (`src/main.cpp`): Implemented `enum class ControllerCommandClass { Ordinary, SafetyStop, RecoveryProbe }` and `checkCommandPermission()`. Blocked ordinary commands when controller is `Unresponsive`, `Recovering`, or `Waiting`. Allowed `SafetyStop` (`M410`, `M5`) always.
  4. Real Waiting State (`src/main.cpp`): Set `markControllerWaiting(cmd)` before synchronous ordinary UART transactions (`M400`, `M114`), publishing state over WebSocket `controller` slice; returning to `Connected` on terminal `ok` or `Unresponsive` on timeout. Second ordinary command during `Waiting` returns HTTP 503.
  5. Controlled Recovery State Machine (`src/main.cpp`, `dev/mock-job-runner.mjs`): `handleControllerRecover()` transitions to `Recovering`, drains input, sends `M115` as `RecoveryProbe` (`promoteConnectedOnTerminal = false`), remains `Recovering` after `M115` success, performs complete reset invalidation (`machineValid`, `manualWorkFrameValid`, `workZeroValid`, `homedX/Y/Z = false`, `homingSessionId = ""`, live positions, increment frame revision, stage telemetry), sends `M114` as `RecoveryProbe`, and transitions to `Connected` ONLY on `M114` position confirmation.
  6. Shared Recovery UI Component (`www/machine-bar.js`, `www/index.html`, `www/preview.html`): Centralized status badge `#controller-comm-status`, message container `#controller-comm-message`, and retry button `#btn-retry-controller-conn` in `www/machine-bar.js` so both `index.html` and `preview.html` share identical UI and logic.
  7. Executable Test Suite (`test/firmware/controller-communication.test.mjs`): Updated test suite to 20 executable HTTP endpoint and browser tests covering all communication, gating, timeout, recovery, reset invalidation, and UI requirements.
  8. Verification: `npm test` passed 48/48 test files and 507/507 tests cleanly. `pio run -e esp32cam` compiled cleanly (19.6% RAM, 74.0% Flash).

## 2026-07-28 - Controller Communication Correctness Fixes Handoff

- Completed Controller Communication Correctness Fixes pass on `feature/phase1-websocket-transport`:
- Key Highlights:
  1. Synchronous Command Timeout Contract (`src/main.cpp`, `dev/mock-server.mjs`, `dev/mock-job-runner.mjs`, `www/preview.js`): `handleCommand()` and `readMarlinResponseFor()` return HTTP 503 `{ "ok": false, "error": "Marlin did not respond within timeout.", "controllerState": "unresponsive", "failedCommand": "<cmd>" }` on Marlin timeout. Browser `captureM114()` stops immediately after `M400` failure/timeout and never sends `M114`.
  2. Centralized Ordinary-Command Gating (`src/main.cpp`, `dev/mock-server.mjs`, `dev/mock-job-runner.mjs`): `ensureControllerCommunicationActive()` gates all non-exempt endpoints when controller state is Unresponsive or Recovering, returning identical structured 503 error payloads. Exemptions: M410/M5 safety shutdown, physical Stop endpoints, `/api/controller/recover`, and read-only status endpoints.
  3. Authoritative Controller Slice (`src/main.cpp`, `dev/mock-job-runner.mjs`): WebSocket `controller` slice emits `"connected": false` during Waiting, Unresponsive, and Recovering (`connected: true` ONLY when state is Connected). Includes `"communication": { "state", "lastSuccessfulResponseMs", "lastTimeoutMs", "lastFailedCommand", "lastError" }`. Every transition stages `dirtyController` and increments `stateRevision` once.
  4. Real Waiting State (`src/main.cpp`): Controller communication state transitions to `Waiting` before synchronous UART sends (`M400`, `M114`), publishing state over WebSocket; returning to `Connected` on terminal `ok` or `Unresponsive` on timeout. HTTP 409 (UART busy) does not alter communication state.
  5. Visible Recovery UI (`www/preview.js`, `www/index.html`): Added visible controller status badge `#controller-comm-status` and "Retry controller connection" button `#btn-retry-controller-conn` (bound to `recoverControllerConnection()`, disabled during `Recovering`). Ordinary motion controls remain disabled while unresponsive/recovering.
  6. Complete Reset Invalidation (`src/main.cpp`): `handleControllerRecover()` invalidates `machineValid`, `absoluteFromHome`, all `homedAxes` (`x`, `y`, `z`), `workZeroValid`, `manualWorkFrameValid`, stored live machine/work positions, increments frame revision, and publishes machine slice when M115 reset is detected.
  7. Exact Bounds First-Motion Rule (`src/main.cpp`, `dev/mock-job-runner.mjs`): Bounds sequence validators in firmware and mock runner require the first motion command to be strictly `G0 Z<safeZ>` (rejecting `G1 Z<safeZ>`).
  8. Executable Test Suite (`test/firmware/controller-communication.test.mjs`): Added 17 executable test cases covering all controller communication, gating, timeout, recovery, UI, and bounds validation requirements.
  9. Verification: `npm test` passed 48/48 test files and 504/504 tests. `pio run -e esp32cam` compiled cleanly (RAM: 19.6%, Flash: 73.9%).

## 2026-07-28 - Controller Contact Safety & Motion Gating Handoff

- Completed Controller Contact Safety and Motion Gating pass on `feature/phase1-websocket-transport`:
- Key Highlights:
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

## 2026-07-28 - Project Safe Z & Cut Bounds Safety Corrections Handoff

- Completed Project Safe Z and Cut Bounds safety corrections on `feature/phase1-websocket-transport`:
- Key Highlights:
  1. Frame-Aware Safe Z Lookup (`www/lib/job-safe-z.js`, `www/preview.js`): Updated `effectiveProjectSafeZ(job, options)` to accept and forward `options`. Updated `projectSafeZValue()` and all UI `migrateProjectSafeZ` calls to pass `{ frame: currentMachineFrame || {} }`. Added integration test in `test/ui/job-safe-z.test.mjs` proving machine-max Safe Z stays resolved across Work Zero changes (25mm -> 45mm, 30mm -> 40mm).
  2. Position Capture & Unconfirmed M114 Handling (`www/preview.js`): Removed all `|| 0` fallbacks in `sendBoundingBoxTrace()`. Require `startX`, `startY`, `startZ` to be finite numbers. If unconfirmed or missing/null/NaN: logs `"Current X/Y/Z could not be confirmed; Cut Bounds was not started."`, updates dry run log and job result, and returns before file generation/upload or API calls. Added assertions in `test/ui/machine-controls.test.mjs`.
  3. Non-Blocking Raw Bounds Fallback Warning Classifier (`www/preview.js`): Updated `isDryRunWarningMessage()` to classify `"Cut bounds could not be identified..."` as a non-blocking warning (`error: false`), keeping the action button enabled when `traceSafety.ok === true`.
  4. Stateful Firmware & Mock Bounds Sequence Validation (`src/main.cpp`, `dev/mock-job-runner.mjs`): Updated `POST /api/test-motion/start` payload to include `startPosition: { x, y, z }`. Implemented 9-step stateful sequence validator enforcing: 1. M5 first, 2. G21/G90/G54 established before motion, 3. first motion is `G0 Z<safeZ>` without XY, 4. no XY motion before initial Safe Z lift, 5. bounds/perimeter motion Z >= safeZ, 6. return `G0 X<startX> Y<startY>` followed by `M400`, 7. next motion is `G0 Z<startZ>` without XY, 8. ends with `M400`, 9. no motion following final M400.
  5. Mock Marlin Command Log Execution Tests (`test/mock/mock-job-runner.test.mjs`): Added 10-point Marlin command log inspection tests asserting exact TX command ordering, `M400` separation, initial Safe Z lift, return X/Y before Z descent, final Z equality, unconfirmed start position rejection, early Z descent rejection, and absence of descent after Stop or error.
  6. Verification: `npm test` passed 47/47 test files and 487/487 tests. `pio run -e esp32cam` compiled cleanly (RAM: 19.6%, Flash: 73.7%).

## 2026-07-28 - Project Safe Z Integration & Cut Bounds Execution Repair Handoff

- Completed Project Safe Z integration and Cut Bounds test motion execution repair on `feature/phase1-websocket-transport`:
- Key Highlights:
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

## 2026-07-28 - ESP32 Panic Reboot Loop Investigation & Fix Handoff

- Investigated and resolved ESP32 panic reboot loop on `feature/phase1-websocket-transport`:
- Key Highlights:
  1. Decoded Panic & Root Cause: `processNetworkTelemetry()` allocated `LogTelemetryEvent events[32];` (9,344 bytes) and `MotionTelemetryEvent events[16];` (1,184 bytes) directly on the task stack inside `telemetryNetworkTask`, exceeding the 8,192-byte stack allocation and causing a task stack overflow panic during startup when log events accumulated.
  2. Stack Overflow Fix (`src/main.cpp`): Replaced the 32-element local stack array in `processNetworkTelemetry()` with single-item `LogTelemetryEvent logEv;` processing (292 bytes stack) and reduced `MotionTelemetryEvent` batch array to 4 items (296 bytes stack). Increased `ws-telemetry` task stack from 8,192 to 12,288 bytes.
  3. Diagnostic Checkpoints & FreeRTOS Hooks (`src/main.cpp`): Added `logSystemEvent` checkpoints for mutex creation, queue creation, task creation, and Bluetooth setup. Installed `vApplicationStackOverflowHook` and `vApplicationMallocFailedHook`.
  4. Cross-Task SD Safety: Maintained strict isolation so `telemetryNetworkTask` (Core 0) never accesses SD or calls `logSystemEvent()` directly, preventing concurrency races with Core 1.
  5. Regression Testing (`test/firmware/transport-protocol.test.mjs`): Added unit tests verifying 12KB task stack, single-item log event streaming, FreeRTOS hooks, and startup checkpoints.
  6. Verification: PlatformIO build (`pio run -e esp32cam`) compiled cleanly (19.6% RAM, 73.4% Flash). Full test suite (`npm test`) passed all 47 test files and 468 tests.

## 2026-07-28 - Aurora Glass Skin Joystick CSS Fix Handoff

- Fixed Aurora Glass skin joystick positioning regression (`www/skins/aurora-glass/theme.css`):
- Key Highlights:
  1. Generic Button Transform Removal: Removed `transform: translateY(-1px)` and `transform: translateY(1px)` from `button:not(:disabled):hover` and `button:not(:disabled):active` in `www/skins/aurora-glass/theme.css`. Hover state visual feedback is now maintained purely using background, border, and box-shadow properties.
  2. Joystick Positioning Integrity: Guaranteed that `.machine-jog-center`, `.machine-jog-direction`, `.machine-jog-z-slider`, and `.machine-jog-z-handle` retain their original `transform: translate(-50%, -50%)` positioning without using `!important` overrides or altering joystick JavaScript / transport / firmware code.
  3. UI Skin Regression Test: Added unit test in `test/ui/ui-skins.test.mjs` verifying Aurora generic button hover/active rules do not contain `transform`.
  4. Verification: Full test suite (`npm test`) passed all 47 test files and 464 tests.

## 2026-07-28 - Phase 1 WebSocket First-Valid-Clock-Wins & Test-Accuracy Cleanup Handoff

- Completed Phase 1 WebSocket First-Valid-Clock-Wins & Test-Accuracy Cleanup on `feature/phase1-websocket-transport`:
- Key Highlights:
  1. First-Valid-Clock-Wins Rule (`src/main.cpp`, `dev/mock-server.mjs`, `docs/protocol.md`): Simplified WebSocket `hello` wall-clock processing to strict first-valid-clock-wins. Removed client-supplied `owner`/`operatorOwner` checks from `hello` handling. Subsequent `hello` clock proposals after `wallClock.valid == true` are completely ignored without changing timezone, `dirtySystem`, or `stateRevision`.
  2. Mock `stateRevision` Alignment (`dev/mock-server.mjs`): First valid clock proposal increments `mockStateRevision` exactly once (`1 -> 2`), ensuring the initial snapshot carries revision 2. Subsequent rejected clock proposals do not increment `mockStateRevision`.
  3. Two-Client Clock Test (`test/firmware/websocket-runtime.test.mjs`): Updated Test 20 to assert both retained timezone (`Europe/Tallinn`) and unchanged `stateRevision` after second client connects.
  4. Future-ACK-Zero Browser Test (`test/ui/telemetry-protocol-browser.test.mjs`): Updated Test 5 to use `throwOnInitSend: true` so `highestClientSeqSuccessfullySent` remains `0`, verifying `invalid future ACK` protocol error, resync attempt, and non-advanced ACK (`0`).
  5. Strengthened Coalescing Test (`test/firmware/websocket-runtime.test.mjs`): Updated Test 12 to modify `controller` slice multiple times inside `coalesceStateChanges()` (`running` -> `paused` -> `idle`), asserting exactly 1 patch packet, 1 revision increment, and final `controller.state = 'idle'`.
  6. Verification: `pio run -e esp32cam` compiled cleanly (19.6% RAM, 73.4% Flash). Full test suite (`npm test`) passed all 47 test files and 463 tests.

## 2026-07-28 - Phase 1 WebSocket Test Completion, Docs Sync & Wall-Clock Owner Pass Handoff

- Completed Phase 1 WebSocket Test Completion, Docs Sync & Wall-Clock Owner Pass on `feature/phase1-websocket-transport`:
- Key Highlights:
  1. Executable Raw TCP WebSocket Runtime Tests (`test/firmware/websocket-runtime.test.mjs`): 20 executable TCP WebSocket runtime tests matching exact required titles and assertions. Updated `parseServerWsFrames()` to return `{ opcode, payload, raw, frames, remaining }`.
  2. Complete Browser Telemetry Client Tests (`test/ui/telemetry-protocol-browser.test.mjs` & `www/telemetry.js`): Added unit tests for monotonic ACK advance, old ACK non-regression, zero-sent future ACK rejection, protocol-error sequence commitment, same-boot absent canonical slice clearing, snapshot job/jog emission, motion event dispatch, and log event dispatch. Gated `window.CncTelemetry.__test__` behind `window.CNC_TELEMETRY_TEST_MODE === true` and verified it is absent by default.
  3. Single Wall-Clock Authority (`src/main.cpp` & `dev/mock-server.mjs`): Enforced single wall-clock authority rules across firmware and mock server. First valid browser `hello` initializes ESP wall clock. Secondary connections do not rewrite valid clock/timezone unless from current control owner. Rejected or unchanged clock proposals do not set `dirtySystem` or increment `stateRevision`.
  4. Documentation Synchronization (`docs/protocol.md`): Updated protocol documentation to include `"event"` type, exact event envelope structure, `"motion"` and `"log"` channels, local connection state definition, low-rate stable system diagnostics, and wall-clock authority rules.
  5. Verification: `pio run -e esp32cam` compiled cleanly (19.6% RAM, 73.4% Flash). Full test suite (`npm test`) passed all 47 test files and 463 tests (increasing total test count from 455).

## 2026-07-28 - Phase 1 WebSocket Final Protocol-Correctness Repair Pass Handoff

- Completed Phase 1 WebSocket Final Protocol-Correctness Repair Pass on `feature/phase1-websocket-transport`:
- Key Architectural Highlights:
  1. Firmware Authoritative Slice Builders & Event Helper (`src/main.cpp`): `healthStatusJson(bool quantizedForAuthoritativeState)` omits raw `millis()`, `freeHeap`, `rssi`, and SD sizes when `quantizedForAuthoritativeState == true`. Created `buildAuthoritativeJobSliceJson()` and `buildAuthoritativeJogSliceJson()` to omit volatile `elapsedMs`, `heartbeatAgeMs`, and `uptimeMs` from state diff comparisons. Added 10s low-rate scheduler for candidate `systemBaseJson` in `stageTelemetryUpdates()`, preventing continuous `stateRevision` churn. Implemented central `sendClientEvent(client, channel, dataJson, revision)` helper and updated `"motion"` and `"log"` channels to use `type: "event"`, `channel: "motion"|"log"`. Removed `connection` slice from `buildSnapshotFromStagedState()`.
  2. Browser Telemetry Client Alignment (`www/telemetry.js`): Added revision regression check in `applySocketMessage()`: within an unchanged `bootId`, packets with `stateRevision < lastStateRevision` trigger `cnc-telemetry-protocol-error` event and `requestResync()` without regressing state. Exposed gated `window.CncTelemetry.__test__` getters when `window.CNC_TELEMETRY_TEST_MODE === true`.
  3. Mock Dev Server & Test Hooks (`dev/mock-server.mjs`): Initialized `env.clockValid = false` once on server creation (removed per-socket reset in upgrade handler). Removed `connection` slice from `mockNormalizedAuthoritativeState()`. Added test hooks: `listClientProtocolStates()`, `simulateNextOutboundWriteFailure(clientIndex)`, `triggerStateSliceChange()`, `coalesceStateChanges()`, `triggerIdleSync()`.
  4. Real Browser Protocol Tests (`test/ui/telemetry-protocol-browser.test.mjs`): Expanded browser protocol test suite to 10 tests covering all required browser protocol assertions.
  5. Expanded Raw TCP WebSocket Runtime Tests (`test/firmware/websocket-runtime.test.mjs`): Exposed `opcode` in `parseServerWsFrames()`, covering all 16 raw WebSocket runtime scenarios.
  6. Documentation & Test Suite Verification: Added schema parity test in `test/firmware/transport-protocol.test.mjs`. Updated `docs/protocol.md` and `docs/architecture.md`. Verified clean firmware build (`pio run -e esp32cam` with 19.6% RAM, 73.4% Flash). Verified full test suite (`npm test`) passes all 47 test files and 455 tests.

## 2026-07-28 - Phase 1 WebSocket Protocol-Correctness Repair Pass Handoff

- Completed Phase 1 WebSocket Protocol-Correctness Repair Pass on `feature/phase1-websocket-transport`:
- Key Architectural Highlights:
  1. Firmware Schema & Dynamic Serialization: `buildMachineSliceJson()` has `homingEpoch` at root of `machine` slice: `{"position":{...},"frame":{...},"homedAxes":{"x":...,"y":...,"z":...},"homingEpoch":0}`. `buildControllerSliceJson()` serializes capabilities dynamically from `controllerAdapter.capabilities`. Quantized `uptimeMs` to 10s and `freeHeap` to 10KB in `buildSystemBaseJson()` for stable state comparison. `processNetworkTelemetry()` marks `cs.resyncPending = true` if `sendClientPacket()` fails during state patch delivery.
  2. Browser Telemetry Client Alignment (`www/telemetry.js`): Outbound `sendSocketPacket()` increments sequence and `highestClientSeqSuccessfullySent` ONLY after successful transmission. Browser timezone offset uses protocol sign `-new Date().getTimezoneOffset()`. Strict validation order: protocolVersion -> bootId transition -> packet sequence -> peer ACK -> stateRevision -> dispatch. Ignore every duplicate `seq <= lastServerSeq`. Full canonical snapshot replacement clears absent canonical slices. Top-level slice patch replacement without recursive merging.
  3. Mock Dev Server & Test Hooks (`dev/mock-server.mjs`): Initialized `env.clockValid = false` before `hello`. Non-throwing `socket.write()` accepted as valid send. `handshakeComplete = true` set after snapshot write succeeds. Added test hooks: `triggerStateSliceChange`, `coalesceStateChanges`, `getClientProtocolState`, `simulateOutboundWriteFailure`.
  4. Real Browser Telemetry Client Tests (`test/ui/telemetry-protocol-browser.test.mjs`): Added 14 unit tests executing `www/telemetry.js` against a fake DOM environment.
  5. Expanded Raw TCP WebSocket Runtime Tests (`test/firmware/websocket-runtime.test.mjs`): Expanded test suite covering all 12 raw WebSocket scenarios.
- Verification: `pio run -e esp32cam` compiled cleanly (19.6% RAM, 73.4% Flash). `npm test` passed all 47 test files and 455 tests.

## 2026-07-27 - Phase 1 WebSocket Protocol Correctness Pass Handoff

- Completed Phase 1 WebSocket Protocol Correctness Pass on `feature/phase1-websocket-transport`.
- Key Architectural Highlights:
  - Firmware outbound helper `sendClientPacket` commits sequence numbers ONLY on `sendTXT()` success.
  - Strict monotonic ACK validation across firmware, browser (`www/telemetry.js`), and mock server (`dev/mock-server.mjs`).
  - Top-level slice patches replace complete slices without recursive shallow merging.
  - Executable WebSocket runtime tests in `test/firmware/websocket-runtime.test.mjs`.
  - Machine commands and Jog remain on HTTP for Phase 1.
- Verification: `pio run -e esp32cam` compiled cleanly (19.6% RAM, 73.3% Flash). `npm test` passed 46 test files and 441 tests.

## 2026-07-27 - Phase 1 WebSocket Transport Isolation 3 Correctness Fixes Handoff

- Completed final 3 transport-isolation correctness fixes on `feature/phase1-websocket-transport`.
- Architecture & Correctness highlights:
  1. Reduced Mutex Critical-Section Scope: Candidate `systemBaseJson` is constructed completely on main task stack (`buildSystemBaseJson()`) BEFORE acquiring `telemetryStateMutex`. Mutex is held only for atomic copy of staged strings, dirty flags, and revision. Removed unused `diffSystem`.
  2. Monotonic Revision Fallback: Maintained `netLastObservedRevision` (initialized to 1 and updated whenever `stagedState.globalRevision > netLastObservedRevision` under lock). On mutex timeout, `getStagedStateRevision()` returns `netLastObservedRevision` instead of regressing to 1.
  3. Verified Snapshot Send Success: Handshake completion (`cs.handshakeComplete = true`) and pending flag clears (`snapshotPending`, `resyncPending`) occur ONLY AFTER `telemetrySocket.sendTXT()` returns `true`. On send failure, pending flags are retained for automatic retry.
- Verification: `pio run -e esp32cam` succeeded (19.6% RAM, 73.4% Flash). `npm test` passed with 45 test files and 430 tests.

## 2026-07-27 - Phase 1 WebSocket Transport Isolation Correctness Fixes Handoff

- Completed final transport-isolation correctness fixes on `feature/phase1-websocket-transport`.
- Architecture & Correctness highlights:
  1. Staged System-Base Design: Main task serializes `stagedState.systemBaseJson` (`buildSystemBaseJson()`). Pure string helper `buildSystemSliceJsonFromBaseAndClock()` combines `systemBaseJson` and `stagedState.wallClock` under mutex without reading main business state (`healthStatusJson()`). Network task never queries WiFi, SD, or main business state.
  2. Published Clock Changes: Valid browser time updates `stagedState.wallClock`, sets `stagedState.dirtySystem = true`, and increments `stagedState.globalRevision` once under mutex. Connected clients receive system patch and connecting client receives initial snapshot with updated clock.
  3. Reliable Handshake & Resync Snapshot Delivery: `cs.handshakeComplete` is marked true ONLY AFTER snapshot envelope is successfully built and sent. If mutex acquisition fails, `cs.snapshotPending` or `cs.resyncPending` is retained and retried automatically in `processNetworkTelemetry()`.
  4. Single-Task SD Logging: Removed `logSystemEvent()` call from `telemetryNetworkTask`. SD logging remains 100% single-task owned by main loop on Core 1.
  5. Unified Authoritative Revision: Removed `protocolState.globalStateRevision`. `stagedState.globalRevision` under `telemetryStateMutex` is the sole revision representation. Revision is read under mutex via `getStagedStateRevision()` or snapshot copy.
  6. Task-Safe Transport Readiness: Replaced unprotected bool with spinlock-guarded helpers `isTelemetryStarted()` and `setTelemetryStarted(bool)` using `portENTER_CRITICAL(&telemetryDropMux)`.
  7. Cleanup: Removed `buildSystemSliceJson()` compatibility wrapper and duplicate revision variables.
- Verification: `pio run -e esp32cam` succeeded (19.6% RAM, 73.4% Flash). `npm test` passed with 45 test files and 428 tests.

## 2026-07-27 - Phase 1 WebSocket Transport Isolation Final Cleanup Handoff

- Completed final transport-isolation cleanup on `feature/phase1-websocket-transport`.
- Architecture & Safety highlights:
  1. Removed unsafe snapshot fallback: deleted `normalizedAuthoritativeStateJson()` completely. All WebSocket snapshots use `buildSnapshotFromStagedState(snapshotRev)` under mutex.
  2. Single-source wall-clock ownership: wall clock is stored strictly in `stagedState.wallClock` (`StagedWallClockState` POD struct) under `telemetryStateMutex`. Duplicate un-synchronized wall-clock fields in `TelemetryProtocolState` and `CachedAuthoritativeSlices` were removed.
  3. First-hello snapshot time: browser time from `hello` is staged under mutex and immediately serialized into the initial `snapshot` sent back to the client.
  4. Network task socket ownership: `telemetrySocket.begin()` and `telemetrySocket.onEvent(...)` are called inside `telemetryNetworkTask` on Core 0 after task creation succeeds. On task creation failure, no WebSocket server remains started.
  5. Log drop counter: `fetchAndResetLogTelemetryDropped()` is called in `processNetworkTelemetry()` and included as `"dropped": <count>` in outbound log patches.
- Verification: `pio run -e esp32cam` succeeded with 0 errors (19.6% RAM, 73.3% Flash). All 45 test files and 423 tests passed in `npm test`.

## 2026-07-27 - Phase 1 WebSocket Transport Isolation Runtime & Safety Repair Handoff

- Completed all 10 transport-isolation runtime & cross-task safety defect repairs on `feature/phase1-websocket-transport`.
- Architecture & Safety highlights:
  1. Fixed `touchJobStatus()` infinite recursion by removing recursive self-call on line 1305. Verified no recursive calls in any `touch*Status()` helper.
  2. Implemented Commit-After-Stage invariant in `stageTelemetryUpdates()`: business slice cache (`cachedSlices`) is updated ONLY AFTER `xSemaphoreTake(telemetryStateMutex, 0)` succeeds and updates `stagedState`. Lock failures leave pending diffs uncommitted for retry on next tick.
  3. Network task strictly owns copy of staged state: `handleTelemetrySocket` hello and resync build snapshots under mutex (`buildSnapshotFromStagedState`), preventing network task from reading main business state variables (`jobStatus`, `jogStatus`, `machineFrame`, `marlinPosition`, `operatorSessionOwner`, `machineProfile`).
  4. Redefined `LogTelemetryEvent` POD struct with fixed-size char arrays (`id`, `timeMs`, `direction`, `priority`, `level`, `text`, `lastCriticalMessage`) enqueued via `xQueueSend(logEventQueue, &ev, 0)`. Network task formats log JSON directly from queue items without inspecting `marlinLog` ring buffer.
  5. Added `feedOverridePercent` snapshot to `MotionTelemetryEvent` POD struct so network task formats motion JSON without touching `jobStatus`.
  6. Protected `motionTelemetryDropped` and `logTelemetryDropped` counter updates with `portENTER_CRITICAL(&telemetryDropMux)`.
  7. Added full allocation and task creation failure checks (`telemetryStateMutex`, `motionEventQueue`, `logEventQueue`, `xTaskCreatePinnedToCore`) in `startHttpServer()`, cleanly setting `telemetryStarted = false` on error.
- Verification: `pio run -e esp32cam` succeeded with 0 errors (19.6% RAM, 73.3% Flash). All 45 test files and 419 tests passed in `npm test`.

## 2026-07-27 - Phase 1 WebSocket Transport Isolation Handoff

- Completed transport-isolation repair on `feature/phase1-websocket-transport`.
- Architecture highlights:
  - Core 0 network task `telemetryNetworkTask` exclusively owns `telemetrySocket.loop()`, WebSocket callbacks (`handleTelemetrySocket`), client protocol sequencing, and socket sends (`sendTXT`).
  - Arduino main `loop()` on Core 1 never invokes WebSocket functions.
  - Latest-value replacement (coalescing) via `telemetryStateMutex` for top-level state slices (`system`, `controller`, `machine`, `job`, `jog`, `control`). Main loop calls `stageTelemetryUpdates()` non-blockingly (`xSemaphoreTake(..., 0)`). Network task locks mutex for 5ms, copies staged state, clears dirty flags, releases lock, and sends patch packets outside the lock.
  - Bounded non-blocking event queues (`motionEventQueue` max 16, `logEventQueue` max 32) using `xQueueSend(..., 0)` for ordered motion events and Marlin logs.
  - Removed obsolete `enqueueTelemetry()`, dead queue handles, and dead dirty flag variables.
- Verification: `pio run -e esp32cam` succeeded with 0 errors (19.6% RAM, 73.3% Flash). All 45 test files and 411 tests passed in `npm test`.

## 2026-07-27 - Phase 1 WebSocket Transport Protocol Handoff

- Fixed Phase 1 full-duplex protocol foundation on `feature/phase1-websocket-transport`.
- Firmware compiles cleanly with `pio run -e esp32cam` (19.8% RAM, 73.1% Flash).
- All 411 tests pass cleanly (`npm test`).
- Firmware WebSocket protocol (`src/main.cpp`) features:
  - Per-connection state tracking (`ProtocolState` with client array `TelemetryClientState`).
  - Required `hello` handshake on socket connect before any `snapshot` is sent.
  - Sequenced transport envelope with connection-specific sequence numbers (`seq`), peer acknowledgments (`ack`), global state revision (`stateRevision`), and boot session ID (`bootId`).
  - Wall-clock sync during handshake (`utcMs`, `timezoneOffsetMinutes`, `timeZone`).
  - Non-blocking coalesced state revision updates (`updateAuthoritativeStateRevisionIfNeeded`) emitting unified JSON patch broadcasts (`broadcastDirtyPatches`) when state slices change.
  - Dynamic motion and log event broadcasting over WebSocket for active subscribers.
  - Idle sync pinging every 3 seconds for active client connections.
- Mock server parity (`dev/mock-server.mjs`) features identical per-connection client state, sequence tracking, required handshake, wall-clock validity, and coalesced patch broadcasts.
- Browser telemetry client (`www/telemetry.js`) features:
  - Connection sequence counters reset per socket lifecycle.
  - Handshake `hello` payload on connect with UTC timestamp and timezone offset.
  - Sequence gap detection (`seq > lastServerSeq + 1`) triggering resync request.
  - Protocol error surface (`protocol-error` handling and event emission).
  - Deep slice equality checks (`isSliceEqual`) preventing duplicate event dispatches.

## 2026-07-19 - Recovery workflow repair handoff

- Keep recovery evidence durable in this order: read checkpoint, update matching job history,
  save that job JSON, then acknowledge the firmware checkpoint. The narrow recovery-review lock
  exception exists solely to make that safe ordering possible; never unlock the motion files.
- Do not convert imported checkpoints to `PAUSED`. Preserve firmware `STOPPED`/`ERROR` so
  `planMotionOnlyRecovery()` can identify a recoverable terminal run.
- Recovery blocker repairs belong in `.recovery-fix-card`: Home All, then restore the interrupted
  work zero. Their results and failures must stay visible next to the blocker, not only in logs or
  separate preparation tabs.
- Production Resume is a top-level guarded recovery section. It must not be nested in the
  motion-only `<details>` element.
- Full automated verification passes 42 files / 350 tests. The ESP32-CAM build uses 19.6% RAM
  (64,348 bytes) and 72.0% flash (1,414,885 bytes).
- Firmware and all three changed recovery web assets are installed on SD drive `E:` with matching
  SHA-256 hashes. Final firmware hash is `E36A7F5718344453600470FDEF2E6BFBEB6C35E45AAF8E6D73CE681377646A93`;
  the pending production checkpoint was deliberately preserved for repaired import.

## 2026-07-18 - Aircut animation model handoff

- Aircut is physically generated from `aircutCommands`, including collapsed repeated step-down
  paths. Its UI animation must therefore use the segments parsed from those same commands, never
  command indices into the original production `parsed.segments`.
- `activeAnimationSegments()` now selects Production Resume recovery segments first, active
  Aircut/tool-less test-motion segments second, and production segments otherwise. Keep telemetry
  sequence numbers and the selected command model from the same stream.
- The live position fallback uses the same selector, preventing a stale production-depth marker
  when no interpolated telemetry frame is active.
- Full automated verification passes 42 files / 348 tests.
- The updated `preview.js` is installed on SD drive `E:` and its SHA-256 matches the repository
  source (`28D9CB4858A9C02BF90A76097317EEDDAE55449CA41D332CAB007343EBAD01E5`).

## 2026-07-18 - Actionable Cut blockers and planner wait handoff

- The observed Aircut failure was `COMMUNICATION_LOST` on `G2 X503 Y0 I-3 J0 F1500`. Its own
  estimate was only 188 ms, but it followed a 13,876 ms G1. The next ACK deadline now includes the
  previous acknowledged motion as planner wait; `M400` resets that carry.
- The observed production rejection was `requested file does not match job activeRun identity`.
  `/jobs/gcode_ex2.gc-15b19927.job.json` had no `activeRun.sizeBytes`, while the request and
  authorization correctly used 9529. `startJobRun()` now persists the measured size before upload
  and safely backfills the matching completed verification decision.
- Firmware no longer requires the legacy hidden `arm` object. Do not reintroduce it unless the UI
  also exposes it as a deliberate workflow step; the present visible flow ends with checklist and
  hold-to-start after Home, Zero, and Bounds/Aircut.
- Do not reduce the UI back to a status chip plus technical log. An ERROR or rejected Cut must show
  the exact reason, what the safety system did, and a visible route to the required corrective step.
- Full verification passes 42 files / 347 tests. Firmware uses 19.6% RAM (64,348 bytes) and 72.0%
  flash (1,414,613 bytes).

## 2026-07-18 - Recovery UX and test-motion checkpoint handoff

- `handleTestMotionStart()` no longer calls `beginPersistentJobCheckpoint()`. Production jobs and
  Production Resume still do; recovery safety and durability for real cutting are unchanged.
- Boot removes legacy checkpoints whose `startMode` is `validated_test_motion`. This is intentional:
  test motion is not resumed, while every reboot already invalidates the live machine frame.
- `workflowHardBlockers()` now includes pending firmware recovery. The readiness card offers review
  or deliberate discard and only then returns to Home → Zero → Bounds/Aircut → Cut.
- The readiness Home button is hidden while recovery is pending so the exception decision cannot be
  mistaken for a later workflow step; setup controls reappear after recovery is resolved.
- Keep recovery decisions explicit for production cuts; do not silently discard a production
  checkpoint or allow a test stream to create one.
- Full verification passes 42 files / 345 tests. The ESP32-CAM build uses 19.6% RAM (64,332 bytes)
  and 72.0% flash (1,414,921 bytes); mobile recovery rendering was checked at 412 x 915.

## 2026-07-18 - HTTP 423 lock classification handoff

- `installOperatorFetchMonitor()` now clones a 423 response and checks for the operator status
  fields before opening the PIN panel. A generic 423 is not sufficient because firmware also uses
  that status for active/interrupted job file locks.
- The observed false prompt came from a pending firmware recovery checkpoint whose generated
  aircut path was protected from overwrite. That safety lock is unchanged; the operator must import
  or deliberately dismiss the recovery record before starting new motion.
- Keep future 423 consumers aware of both meanings: operator ownership and protected SD mutation.
- `.machine-operator-strip` is now an absolute upper-left overlay. Its compact owner badge opens the
  same control panel without participating in the machine-bar grid or pushing other status content.
- Full automated verification passes 42 files / 343 tests, and the 412 x 915 browser check confirms
  the owner badge is a 17 px overlay at the top-left while the controller panel remains accessible.

## 2026-07-18 - Duration-aware ACK handoff

- `estimateAndApplyMotionTiming()` owns the lightweight firmware-side modal timing state. It is
  separate from execution/preview geometry and stores only the state needed to estimate the next
  command's length and effective feed.
- For a known motion, `hard timeout = clamp(estimated duration * 3 + 5 s, 10 s, 30 min)`. Unknown
  geometry and G53 use 180 seconds. M400, homing, probing, and tool-change special limits remain.
- The five-second timeout now means stale known liveness: it applies after at least one `busy:` was
  seen. A silent long motion waits until its calculated hard deadline, since silence alone does not
  prove Marlin failed while executing a blocking command.
- `/api/job/status.ackWatchdog` keeps the legacy `timeoutMs` alias and adds
  `inactivityTimeoutMs`, `hardTimeoutMs`, and `estimatedCommandDurationMs`. Long-motion timing and
  any communication-loss boundary are also written to `/logs/job.log`.
- Safety behavior is unchanged: no uncertain G-code replay, immediate M5 on communication loss,
  and no automatic M410.
- Full automated verification passes 42 files / 345 tests. The ESP32-CAM build uses 19.6% RAM
  (64,332 bytes) and 72.0% flash (1,414,921 bytes).

## 2026-07-18 - SD system diagnostics handoff

- The new diagnostic source is `/logs/system.log`; the previous 128 KiB generation is retained as
  `/logs/system.previous.log`. Each line starts with `millis bootSessionId` so separate starts can be
  distinguished without a real-time clock.
- A normal boot should progress through `SD mounted`, `BOOT firmware`, checkpoint load, SPIFFS,
  identity/operator settings, WiFi, mDNS, `HTTP server started`, telemetry, Bluetooth, and
  `BOOT complete`. The last line identifies the setup boundary where a failed boot stopped.
- Every HTTP route logs method, URI, and client IP. A missing `GET /api/health` after HTTP startup
  means the phone request did not reach the ESP. No Cookie, PIN, password, or request body is logged.
- SD logging cannot record an SD mount failure because the destination is unavailable. If no new
  boot-session line appears at all, check card seating, power, FAT32 integrity, and the SD hardware.
- Install the new firmware, reproduce once, then inspect the log using the steps in
  `docs/manual-tests.md`.
- Full automated verification passes 42 files / 342 tests. The ESP32-CAM build uses 19.6% RAM
  (64,252 bytes) and 71.6% flash (1,406,837 bytes).

## 2026-07-18 - Remembered controller handoff

- `cnc_operator` remains an HttpOnly, SameSite=Strict bearer cookie and now has a one-year Max-Age.
  The PIN and cookie token are still never exposed to JavaScript.
- Lease expiry now makes the controller idle and available for takeover without deleting its token.
  A matching remembered browser is reported as controller and its next guarded request renews the
  45-second lease. A different browser can claim during the idle window and replaces the token.
- Ordinary viewers no longer see the claim panel on load or heartbeat failure. The Machine Bar
  intercepts read-only machine controls, and a shared HTTP 423 monitor covers other mutating UI
  actions; either path opens the claim panel only after control is attempted.
- Deploy firmware with `www/machine-bar.js` and `www/style.css`. The development mock mirrors the
  new cookie and lease semantics; follow the remembered-controller checks in `docs/manual-tests.md`.
- Full automated verification passes 41 files / 339 tests; the ESP32-CAM firmware build uses 19.6%
  RAM (64,236 bytes) and 71.3% flash (1,401,721 bytes).

## 2026-07-16 - Configurable thumbnail projection handoff

- Settings -> Appearance owns `#thumbnail-view-mode`. The preference is browser-local under
  `lowrider.thumbnail.view-mode.v1`; missing or invalid values normalize to `2d`.
- `renderToolpathToCanvas()` accepts `options.viewMode`. Omitting it retains the previous 2D
  behavior; `3d` applies the same 35-degree yaw / 30-degree pitch orthographic projection used by
  the full workbench.
- `app.js`, `files.js`, and the missing-thumbnail path in `preview.js` load the preference at
  generation time. Stored `/jobs/thumbs/*.png` files are not bulk-regenerated on a setting change.
- This is web-only and does not alter G-code, preview size warnings, firmware RAM use, or the
  SD-streaming execution path.
- Full automated verification passes 41 files / 337 tests.

## 2026-07-16 - Active and interrupted job file locks

- `mutationPathTouchesLockedFile()` is the single firmware guard used by upload, delete, and rename.
  It checks active runner paths plus checkpoint paths and treats a parent directory mutation as
  touching every locked descendant.
- Locked paths are `jobStatus.gcodePath`, `jobStatus.jobPath`, and
  `jobStatus.authorizationActiveRunPath`; interrupted equivalents are loaded from
  `/logs/active-job.json` at boot. Production Resume therefore locks both its Phase 2 stream and the
  original active run used as provenance.
- Locks apply while the runner/checkpoint is active and while recovery review is pending. Clearing
  the checkpoint through the explicit acknowledgement endpoint releases interrupted locks.
- Mutation endpoints return HTTP 423 with a clear JSON error. Unrelated files intentionally remain
  editable; this is not a global SD read-only mode.
- `uploadTargetOpened` distinguishes a target actually created/opened by this upload from a rejected
  existing target. Keep this guard around empty/aborted cleanup to avoid deleting user files.
- There is no separate tool-plan file today; T/M6/tool comments are inside the locked and hashed
  G-code. If an external tool-plan artifact is added, include its path in both checkpoint identity and
  `mutationPathTouchesLockedFile()`.
- Validation passed: 38 test files / 325 tests, `git diff --check`, and the ESP32-CAM firmware build
  (RAM 19.6%, flash 70.6%).

## 2026-07-16 - Firmware-owned exact active-run identity

- `platformio.ini` now pins ArduinoJson 7.x. `loadJobExecutionAuthorization()` uses filtered
  deserialization from the SD `File`; do not replace it with whole-file `String` loading or token
  searches.
- Normal start requires matching `mode/path/size/fingerprint` across `activeRun`, `arm`,
  `verificationDecision`, `startAuthorization`, and the request. It also binds `activeWorkZeroId`,
  authorization work-zero ID, homing epoch, and homing session.
- `activeRunFileMatches()` reads the file in 512-byte chunks. It verifies SHA-256 via mbedTLS or the
  byte-based size/FNV-1a offline fallback, preserving streaming execution and bounded memory use.
- Browser `activeRun.sizeBytes`, arm, verification, and start authorization are now part of schema-v3
  data in practice. Older saved jobs naturally become stale and must be reopened, reverified, and
  re-armed; there is no permissive legacy fallback.
- Production Resume authorization now includes `streamPath`, `streamSizeBytes`, and
  `streamFingerprint`. The generated file is uploaded before the authorization-bearing job JSON is
  saved, and firmware parses the matching recovery event before hashing the actual stream.
- The strict file fingerprint covers tool commands/tool comments as part of the exact file. A future
  separately editable tool-plan artifact must receive its own locked path and fingerprint.
- Next step is active-file mutation locking in upload/delete/rename handlers; identity checking
  already prevents changed content from starting but does not yet reject all mutation attempts while
  a stream is active.
- Validation passed: 37 test files / 321 tests, JS syntax checks, `git diff --check`, and the
  ESP32-CAM firmware build (RAM 19.6%, flash 70.5%).

## 2026-07-16 - Persistent interrupted-job checkpoint and browser-independent recovery

- Firmware writes `/logs/active-job.json` through `/logs/active-job.tmp` and separately stores the
  `recovery/activeJob` NVS marker. `beginPersistentJobCheckpoint()` is called before any of the three
  streaming start paths can issue movement.
- `processPersistentJobCheckpoint()` persists acknowledged progress every 2 s / 4096 bytes and on
  state changes. `COMPLETED` clears evidence; `STOPPED` and `ERROR` finalize it as interrupted.
- On boot, an active NVS marker or active checkpoint triggers immediate raw `M5`, clears the machine
  frame and position validity, and sets the review gate. There is intentionally no automatic file
  open, seek, homing, or resume.
- `GET /api/recovery/checkpoint` exposes the full evidence. `POST
  /api/recovery/checkpoint/acknowledge` requires `{ "confirmed": true }`, an idle runner, and is the
  only path that clears interrupted evidence.
- All new stream starts reject while `recoveryCheckpointRequiresReview` is true. Homing and setup
  controls remain usable so the operator can re-establish a trustworthy frame.
- Preview matches checkpoint ownership by non-empty `jobPath`, maps firmware state to an interrupted
  run-history entry, persists the job JSON, and only then acknowledges firmware. Its explicit dismiss
  path is destructive and keeps position untrusted. Empty-job test-motion records cannot auto-import.
- The next planned hardening step is exact active-run identity binding (path plus fingerprint and
  stream mode) throughout start/recovery validation; do not turn the current checkpoint into an
  automatic resume mechanism.
- Validation passed: 36 test files / 317 tests, JS syntax checks, `git diff --check`, and the
  ESP32-CAM firmware build (RAM 19.6%, flash 69.3%).

## 2026-07-16 - Job runner ACK watchdog and communication-loss fail-safe

- `marlinAckTimeoutForCommand()` assigns the normal 5-second ACK window or the longer 180-second
  `M400`, homing/probe, and tool-change window. `marlinAckWatchdogExpired()` also enforces a hard
  deadline at twice that value even while Marlin keeps sending `busy:`.
- Both streamed commands and priority sequences route timeout failures through
  `setJobCommunicationLost()`. It snapshots the failed command, last acknowledged byte/line and last
  trusted positions, sends raw `M5` without waiting for the failed transport, then enters `ERROR` with
  `COMMUNICATION_LOST`.
- Do not automatically add `M410` to this path without an explicit setting and operator decision: it
  changes the failure from graceful spindle shutdown to an abrupt planner stop and invalidates position.
- `currentByteOffset` remains the reader/sent boundary; `lastAcknowledgedByteOffset` is the safe
  confirmed boundary and now drives progress. M6 advances it only after guarded tool confirmation.
- `Resend:` remains intentionally unsupported until numbered/checksummed streaming plus a bounded
  replay buffer is implemented; it now fails with `RESEND_UNSUPPORTED` and immediate `M5`.
- Validation passed: 34 test files / 309 tests, JS syntax checks, `git diff --check`, and the
  ESP32-CAM firmware build (RAM 19.5%, flash 68.8%).

## 2026-07-14 - Firmware-owned manual M6 tool changes

- `src/main.cpp` now owns the `Tn`/`M6` stream boundary. The minimum behavior is always a firmware
  pause with an operator-visible pending tool change; `M6` is not sent to Marlin.
- The M6 stop order is deliberately `M400` then `M5`. Configured parking is allowed only with a
  trusted absolute machine frame and uses `G53`; otherwise firmware falls back to pausing in place.
- Park mode captures the pre-park work XYZ and uses a guarded return sequence after the new Z zero
  and explicit `POST /api/job/tool-change/complete { confirmed: true }`.
- `POST /api/work-zero/set-z` supports the controlled pending-M6 window. The new shared
  `POST /api/work-zero/touch-plate` runs `G38.2`, applies plate thickness with `G92`, retracts, and
  updates the firmware frame only after success.
- Preview maps pending firmware status to `ToolpathModel.toolChanges` so it can show T number,
  comment/name, diameter, and requested RPM when those values exist in the G-code.
- `applyActiveRunParse()` rerenders the run panel after parsing; keep this call because M6 status can
  arrive before the source model and would otherwise leave the tool detail card on its fallback text.
- Machine Bar deliberately disables its pause/resume button and labels it `Tool Change` while
  `toolChangePending` is true; only the dedicated confirmed endpoint may resume that state.
- `test/ui/machine-controls.test.mjs` asserts this guarded label and disabled state; do not reduce it
  back to the old unconditional Pause/Resume string check.
- Touch-plate controls remain hidden unless enabled in device settings. When enabled they appear in
  the M6 panel, Preview Zero / Origin actions, and Machine Bar Zero actions.
- Full validation passed: 34 test files / 306 tests, JS syntax checks, `git diff --check`, and an
  ESP32-CAM PlatformIO build. Browser QA also completed a parked T2 change with touch-plate probing,
  guarded confirmation, captured-position return, and resumed streaming; the browser console was
  clean and the mock Marlin log contained `G38.2` but no forwarded `T2` or `M6`.

## 2026-07-14 - Tool-change and touch-plate device settings

- Settings now contains a `Tool Change` panel backed by device NVS through
  `/api/tool-change/settings`.
- Defaults remain `pause` + `manual`; optional machine-coordinate parking and touch-plate probing
  must be explicitly configured by the operator.
- Touch-plate settings are intentionally shared device configuration so the same probe operation can
  later be offered both during `M6` and beside the normal Set Z Zero controls.
- This step establishes only the persisted configuration contract. Firmware stream interception,
  tool metadata, the operator change dialog, probing, and confirmed continuation are the next step.
- Focused validation passed: `npm.cmd test -- --run test/ui/tool-change-settings.test.mjs test/mock/mock-server.test.mjs`.

## 2026-07-10 - Files card view and hold actions

- The Files page no longer shows the redundant `Select`, `Open Job`, and `Full Preview` controls.
  Previewable G-code cards now open Preview directly on normal tap/click.
- Maintenance actions were moved behind card hold/right-click. File cards expose Download, Rename,
  and Delete; folder cards expose Rename and Delete.
- The folder contents surface is now a thumbnail-first card grid so saved PNG previews are larger
  and easier to scan on touch devices.
- Focused regression coverage lives in `test/ui/files-view.test.mjs`.
- Validation passed: `npm test -- test/ui/files-view.test.mjs`.

## 2026-07-10 - Setup AP retained during station mode

- Firmware WiFi startup no longer drops the setup AP after a saved STA join succeeds.
- The ESP32 now keeps `G-code-CNC-Setup` active in `ap+sta` mode, so a phone can still connect
  directly even when the controller is also on the saved infrastructure network.
- If the saved STA join times out, the firmware stays in plain setup AP mode as before.
- `/wifi` now shows the setup AP SSID/IP alongside the STA status when both are active.
- Validation passed: `C:\Users\marko\.platformio\penv\Scripts\platformio.exe run --environment esp32cam`.

## 2026-07-10 - Pause/resume drain timeout fix

- Live SD `E:\logs\job.log` showed the failing pattern for resume-after-pause: `pause requested`
  without a later `paused:` marker, plus at least one `priority timeout` during pause handling.
- Firmware now gives the pause-drain priority `M400` up to 30 s while the runner is in `PAUSING`.
  This keeps long in-flight moves from tripping the generic 5 s priority timeout before the stream
  can enter `PAUSED`.
- The normal 5 s Marlin acknowledgement timeout still applies to regular streamed commands and other
  priority operations.
- Focused regression coverage was added in `test/firmware/marlin-transport.test.mjs`.
- Validation passed: `npm test -- test/firmware/marlin-transport.test.mjs` and
  `C:\Users\marko\.platformio\penv\Scripts\pio.exe run`.

## 2026-07-10 - Preview preflight listener null-guard

- `www/preview.js` no longer hard-crashes on startup if the Preflight action buttons are missing.
- The `save-job-preflight` and `refresh-preflight` listener hookups now use optional chaining,
  matching the rest of the preview page's tolerant event binding pattern.
- Focused validation passed: `npm test -- test/ui/machine-controls.test.mjs`.

## 2026-07-08 - Preview file-open regression fixed

- Preview file opening from the Files dashboard regressed because `www/preview.js` still assumed the
  Dry Run `stop-m5` button existed during startup.
- Current `www/preview.html` again includes the secondary `Stop spindle/laser M5` button in the Dry
  Run operator panel.
- Current `www/preview.js` uses `stopM5Button?.addEventListener(...)` so the page does not hard-crash
  if markup and script drift again.
- Reproduced and verified in the live mock browser: opening `ex1.gc` now lands on the preview page
  and renders job content normally.
- Focused regression coverage remains in `test/ui/machine-controls.test.mjs`, and that file passed.

## 2026-07-08 - Route-first app startup and lazy Files loading

- Main dashboard startup in `www/app.js` is now route-first. It resolves the initial hash route before
  loading route data.
- Startup no longer unconditionally calls current-job metadata load or `/gcode` file-list load.
- Files data is now fetched only through `ensureFilesViewData()`, which is activated by the Files
  route and explicit file operations.
- Job metadata is now fetched only through `ensureJobViewData()`, which is activated by the Job route.
- Logs are fetched lazily on first Logs activation instead of at startup.
- Settings still lazy-loads only its own machine/device settings path and no longer causes a brief
  Files-first render or file-list traffic on direct entry.
- Follow-up completion: `www/telemetry.js` no longer auto-requests `job` and `health` at startup.
  Those channels are now demand-driven.
- `www/app.js` requests `health` only on Settings and `job` only on the Job route.
- `www/machine-bar.js` requests `health` / `job` only while the machine drawer is open, so the
  compact shell no longer forces those requests on every route.
- `www/preview.js` explicitly opts in to `health` / `job` telemetry because Preview really does need
  live run and recovery state.
- Broader entrypoint audit verified that `www/files.js` is intentionally route-specific and does not
  add unrelated telemetry demand, while `www/skin-init.js` performs no ESP32 fetches.
- `www/telemetry.js` now opens the telemetry WebSocket only when a socket-capable channel is actually
  demanded. Pages with no `job` / `jog` / `log` demand no longer open an idle socket.
- Added navigation tests that assert startup now uses `resolveInitialView()`, then mounts that route,
  then loads only that route's data.
- Added telemetry tests that assert `health` / `job` are demand-driven and not auto-requested on
  telemetry start, and that socket startup is also demand-gated.
- Verification passed: `npm test -- test/ui/navigation.test.mjs test/ui/telemetry.test.mjs test/ui/device-settings.test.mjs`
  plus targeted telemetry/navigation reruns, and full `npm test`.

## 2026-07-08 - Minimal Dry Run operator control

- Dry Run on the Preview page is now reduced to the operator essentials: box size, Safe Z, margin,
  Aircut toggle, one primary send button, and secondary `M5`.
- Visible Generate/Copy buttons, raw G-code preview, command counts, run-file/run-mode text, and
  detailed bounds were removed from the normal Dry Run surface.
- The primary button is now mode-driven: `Send Box Trace` when Aircut is off, `Send Aircut Toolpath`
  when Aircut is on.
- Bounding-box commands still regenerate automatically on active-run/placement/Safe-Z/margin
  changes. Aircut commands regenerate automatically when Aircut mode is selected.
- The UI now shows a short reason when the selected dry-run mode cannot be generated or sent.
- Aircut help text and confirmation now state that spindle/laser start commands are suppressed.
- Focused validation passed: `npm test -- test/ui/machine-controls.test.mjs`.

## 2026-07-05 - Coordinate frame refactor in progress

- Firmware is now the intended owner of homing and work-zero frame transitions.
- New frame schema separates `machine`, `work`, and `workZeroMachine`; `homingEpoch` identifies the current trusted Home All session.
- Normal `/api/job/start` accepts only `use_active_work_zero` and never reapplies `G92`.
- Do not flash this intermediate state yet: Machine Bar, Preview, DEV MOCK, tests, and docs still need the matching contract.
- Machine Bar and Preview are now wired to the new contract, but DEV MOCK/test updates and firmware compilation are still pending.

## 2026-07-05 - Coordinate frame refactor ready for no-cutter device test

- Firmware: `.pio-build/esp32cam/firmware.bin` (`0.5.6-coordinate-frame`).
- SD UI upload: `/www/preview.html`, `/www/preview.js`, `/www/machine-bar.js`, and
  `/www/lib/workbench-ui.js`.
- Also upload matching documentation only to the repository; docs are not device UI assets.
- First device test: router off/no cutter, Home All, jog near machine X100/Y500 with Z clearance,
  Set Work Zero, reload Preview, run Bounding Box, Arm, then Start.
- Confirm M and W coordinates differ correctly, geometry/WORK ZERO appear at machine X100/Y500,
  and Marlin log contains no G92 after Start is requested.
- Old job JSON without machine-space zero + homing epoch will intentionally fail Preflight/Start;
  Home All and Set Work Zero once to migrate it safely.

## Current State

The repository now has the required agent instructions, documentation, work tracking files, and
a PlatformIO Arduino MVP firmware.

The HTTP server uses explicit handlers for `/` and `/index.html`, static routes for `/app.js`
and `/style.css`, and JSON handlers for `/api/health` and `/api/cmd`.

Git has been initialized in the project directory. `.gitignore` excludes PlatformIO build output
and common generated VS Code files.

The project was added to Git's global `safe.directory` list because the repository was initialized
from the sandbox user and Windows Git required an explicit trust entry for `marko`.

PlatformIO was found at `C:\Users\marko\.platformio\penv\Scripts\pio.exe`. Firmware and SPIFFS
image builds succeeded using that executable.

The ESP32-CAM is connected on `COM5`, and `platformio.ini` now sets `upload_port` and
`monitor_port` to `COM5`.

SPIFFS upload to `COM5` succeeded. The ESP32-CAM was detected as an ESP32-D0WDQ6, and the flash
write was verified.

A timed-out firmware upload left an old `.pio` build artifact locked by Windows, so PlatformIO now
uses `.pio-build` as its build directory. Both `.pio/` and `.pio-build/` are ignored by git.

Firmware builds successfully from `.pio-build`, but uploading the firmware is currently blocked
because Windows reports `COM5` is busy. SPIFFS has already been uploaded successfully.

The actual SKR Pro connection is now documented as RX1/TX1, which should be Marlin serial port `1`.

WebOTA has been added. The project now uses `board_build.partitions = min_spiffs.csv`, exposes
firmware metadata in `/api/health`, serves `/update`, and accepts multipart firmware uploads at
`POST /api/update`. OTA sends `M5` and `M400` before writing firmware and rejects normal commands
while OTA is active.

Build verification passed for both firmware and SPIFFS image generation.

The WebOTA firmware and updated SPIFFS web UI were uploaded successfully to the ESP32-CAM on `COM5`.

Saved WiFi station mode has been added. On boot the firmware reads Preferences/NVS namespace `wifi`
keys `ssid` and `pass`, tries STA mode for up to 15 seconds, and falls back to setup AP
`G-code-CNC-Setup` with password `12345678`. The UI now links to `/wifi`, and `/api/health`
reports `wifiMode`, `ipAddress`, `ssid`, and STA `rssi`.

Build verification passed for both firmware and SPIFFS image generation after the WiFi changes.

SD-card rescue firmware update has been added. On boot, before WiFi and the HTTP server start, the
firmware initializes SD_MMC and only starts an automatic update when both `/firmware/update.bin` and
`/firmware/INSTALL.NOW` exist. It ignores root-level `/firmware.bin`, logs to `/logs/update.log`,
removes the marker on success or failure, renames successful updates to
`/firmware/update.done.bin` when possible, and writes `/firmware/INSTALL.FAILED` on failure so the
device does not reboot-loop.

Build verification passed for both firmware and SPIFFS image generation after the SD rescue update
changes.

SD card file management has been added. SD_MMC initializes in 1-bit mode and creates `/gcode`,
`/www`, `/firmware`, `/jobs`, and `/logs`. The main UI links to `/files`, which lists `/gcode` by
default and supports upload, download, delete, new folder, refresh, and parent navigation. JSON APIs
are available for SD status, listing, download, upload, delete, mkdir, and rename. Path operations
are restricted to the allowed SD roots and reject traversal, doubled slashes, and backslashes.

Build verification passed for both firmware and SPIFFS image generation after the SD file manager
changes.

SD-card hosted UI support has been added. If `/www/index.html` exists on SD, `GET /` serves it.
Known assets such as `/app.js`, `/style.css`, `/files.html`, and `/files.js` prefer `/www` when
present and fall back to SPIFFS. Other safe GET assets are also served from `/www` through the
not-found handler. API routes, `/wifi`, `/update`, and generated `/files` remain explicit and take
priority. `GET /api/ui/status` reports SD UI availability, and HTML/JS/CSS responses send
`Cache-Control: no-store`.

Build verification passed for both firmware and SPIFFS image generation after the SD-hosted UI
changes.

Browser-side G-code preview has been added as SD-hosted UI only. No firmware or SPIFFS fallback
files were changed. Upload `www/preview.html`, `www/preview.js`, `www/preview.css`, and
`www/files.js` to SD `/www` through the existing file manager, then refresh the browser. The file
manager will show Preview actions for `.gcode`, `.gc`, `.nc`, and `.tap`, and the preview page uses
the existing `/api/download?path=...` endpoint.

Syntax verification passed for `www/preview.js` and `www/files.js` with `node --check`.

Job metadata and work-zero capture have been added as SD-hosted UI only. No firmware, SPIFFS
fallback UI, or API changes were made. Upload the updated `www/preview.html`, `www/preview.js`, and
`www/preview.css` to SD `/www`. The preview page can now load/save `/jobs/*.job.json`, capture
current position with `M400`/`M114`, and set work zero with a confirmed `G92 X0 Y0 Z0` workflow.

Syntax verification passed for the updated `www/preview.js` and `www/files.js` with `node --check`.

Dry Run bounding-box trace has been added as SD-hosted UI only. No firmware, SPIFFS fallback UI, or
API changes were made. Upload the updated `www/preview.html`, `www/preview.js`, and
`www/preview.css` to SD `/www`. The preview page can generate a safe-Z bounding box trace, validate
work zero and G-code CNC bounds before enabling send, send commands one at a time through `/api/cmd`,
log responses, copy commands, send spindle/laser stop `M5`, and save dry-run metadata into the job
JSON.

Syntax verification passed for the updated `www/preview.js` and `www/files.js` with `node --check`.

Aircut Toolpath dry run has been added as SD-hosted UI only. No firmware, SPIFFS fallback UI, or
API changes were made. Upload the updated `www/preview.html` and `www/preview.js` to SD `/www`.
The preview page can generate XY-only safe-Z aircut commands from the parsed toolpath, preserve
feedrate on generated `G1` moves, copy the generated command list, and send commands one at a time
through `/api/cmd` with progress logging. The Aircut sender blocks on missing work zero or
out-of-bounds preview, warns for command lists over 5000 lines, asks for browser confirmation before
movement, and asks for an extra confirmation when Preflight has failed checks. Job JSON dry-run
metadata now preserves last aircut timestamp, status, and command count.

Syntax verification passed for the updated `www/preview.js` and `www/files.js` with `node --check`.

Job Readiness / Arm Job has been added as SD-hosted UI only. No firmware, SPIFFS fallback UI, or API
changes were made. Upload the updated `www/preview.html`, `www/preview.js`, and `www/preview.css`
to SD `/www`. The preview page now computes a SHA-256 hash for the selected G-code file, requires a
six-item readiness checklist, blocks arming when preview bounds, Preflight, work zero, hash, or
saveability requirements are not met, and saves the ARMED state to `/jobs/*.job.json`. Loaded ARMED
jobs show STALE if the current G-code hash differs, Preflight has failed checks, or work zero is
missing. Arming and disarming do not send any G-code commands.

Syntax verification passed for the updated `www/preview.js` and `www/files.js` with `node --check`.

CNC Job Runner MVP has been added in firmware, so this change requires a firmware flash or WebOTA.
Firmware version is now `0.3.0-job-runner`. The runner starts only from an ARMED job JSON under
`/jobs` and a selected G-code file under `/gcode`, streams from SD in `loop()`, waits for Marlin
`ok` before sending each next cleaned line, and exposes `/api/job/start`, `/api/job/status`,
`/api/job/pause`, `/api/job/resume`, and `/api/job/stop`. Job events are logged to `/logs/job.log`
when SD is mounted. `Resend:` is treated as an MVP error with a TODO for line-numbered resend
support.

The preview page now has a Run Job panel that appears only for ARMED jobs. It starts jobs through
the firmware API after confirmation, polls status every 2 seconds while active, and provides Pause,
Resume, Stop job: `M5 + pause stream`, and Refresh Status controls. Upload the updated
`www/preview.html`, `www/preview.js`, and `www/preview.css` to SD `/www` after flashing the firmware.

Syntax verification passed for the updated `www/preview.js` and `www/files.js` with `node --check`.
Firmware build verification passed with PlatformIO.

Arm Job fingerprinting has been relaxed for local HTTP. The preview page still uses Web Crypto
SHA-256 when available, but falls back to deterministic `size+fnv1a32+cyrb53` fingerprinting when
SHA-256 is blocked or unavailable. Job JSON stores both `gcodeFingerprint` and
`gcodeFingerprintAlgorithm`; `gcodeHashSha256` is kept when SHA-256 succeeds. Local HTTP no longer
blocks arming solely because Web Crypto is unavailable.

Machine Controls and Tool/Z Zero controls have been added as SD-hosted UI only. No firmware changes
were made for this patch. Upload `www/index.html`, `www/app.js`, `www/style.css`,
`www/preview.html`, `www/preview.js`, and `www/preview.css` to SD `/www`. The main page now has
M119, M114, Home X/Y, Home Z, and Home All buttons; all homing buttons require confirmation. The
preview page now has a Tool / Z Zero panel that captures M114, sets only `G92 Z0`, stores
`toolZero` metadata in the job JSON, and marks ARMED jobs STALE when Z zero changes. The preview JS
also tolerates missing newer Run Job elements so mixed SD UI uploads do not crash on load.

Safe Analog Jog has been added in firmware, so this change requires a firmware flash or WebOTA.
Firmware version is now `0.4.0-safe-jog`. The browser sends `/api/jog/update` heartbeat vectors,
but firmware owns jog safety, short relative movement ticks, Safe Jog Z lift, and the 500 ms deadman
timeout. New endpoints are `/api/jog/start`, `/api/jog/update`, `/api/jog/stop`, and
`/api/jog/status`. Safe Jog is on by default in the SD-hosted main page joystick UI. Explicit jog
stop sends `M410` and `M5`, but this is not a physical emergency stop.

The SD-hosted UI has been refactored into a mobile-first app layout without firmware changes. Upload
the updated `www/index.html`, `www/app.js`, `www/style.css`, `www/files.html`, `www/files.js`,
`www/preview.html`, `www/preview.js`, and `www/preview.css` to SD `/www`. The main page now opens
as a dashboard with bottom navigation, quick machine state, workflow cards, and separate Controls
and Settings sections. Controls includes position, homing, safe jog, and Tool/Z Zero actions using
the existing command bridge. The file manager has matching dark card styling and a Rename action
using the existing API. The preview/job page is organized into Preview, Setup, Preflight, Dry Run,
Arm, and Run tabs while preserving the existing parser, job setup, preflight, dry run, arm, and
runner logic.

FreeCAD-style G54 handling has been added in firmware, so this change requires a firmware flash or
WebOTA plus the updated SD-hosted preview UI. Firmware version is now `0.4.1-freecad-g54`.
`/api/job/start` now accepts `startMode`. The default start mode,
`apply_current_position_as_work_zero`, sends `M5`, `G21`, `G90`, `G54`, `M400`, `M114`,
`G92 X0 Y0 Z0`, and `M114` before streaming file lines. `use_active_work_zero` sends the same
preamble without `G92`. During streaming, `G54` is allowed and logged as informational; `G55`
through `G59.3` are blocked unless the loaded `/jobs/*.job.json` contains
`"allowedWorkspaceCommands": true`.

The SD-hosted preview/run UI now treats `G54` as the normal FreeCAD default workspace command.
Preview and Preflight no longer fail on `G54`, but still warn or fail on non-default workspace
commands unless the job JSON explicitly allows them. The Run tab now shows FreeCAD G54 explanation
text, defaults Start Mode to `Apply current position as work zero`, and requires a four-item
physical start checklist before Start Job is enabled.

A follow-up JSON bug was fixed in `/api/job/status`: the `allowedWorkspaceCommands` field had an
extra quote before `fileSize`, causing Chrome to show `Expected ',' or '}' after property value in
JSON` after Start Job or Refresh Status. The firmware now builds cleanly with the corrected JSON.

The SD-hosted Run Job UI has also been hardened so browser/status parsing errors do not block
critical controls. Upload the updated `www/preview.js` to SD `/www`. Stop Job stays enabled even
when status is unknown, critical job actions tolerate malformed JSON after the request is sent, and
Stop Job falls back to best-effort `M5` and `M400` through `/api/cmd` if `/api/job/stop` fails.

A global mobile Machine Bar / Safety Drawer has been added as SD-hosted UI only. No firmware changes
were made for this patch. Upload `www/machine-bar.js`, `www/index.html`, `www/files.html`,
`www/preview.html`, `www/style.css`, and `www/preview.css` to SD `/www`. The shared bar appears on
the dashboard, files page, and preview/job page. It polls `/api/job/status` every 2 seconds while
visible, polls `/api/health` every 5 seconds, and exposes Pause, Stop Job, M5, Position, Zero, and
Homing controls through a touch-friendly drawer. It does not auto-poll M114; position updates only
after the user presses Refresh Position M114.

Priority-control hardening has been added in firmware, so this change requires a firmware flash or
WebOTA. Firmware version is now `0.4.2-priority-controls`. Firmware now has a quick job-status JSON helper for
Pause/Stop responses so those endpoints can acknowledge browser safety actions without blocking on
normal streamed G-code acknowledgements.

The job pause/stop endpoints now stop the file stream immediately and return quickly. Pause marks
`PAUSING` and queues priority `M5`/`M400`; Stop marks `STOPPING` and queues priority `M5`/`M410`.
The queued priority commands are processed from `loop()` instead of blocking the browser request.
Priority flags are cleared when jobs reach `PAUSED`, `STOPPED`, `COMPLETED`, or `ERROR` so status
polling does not show stale safety requests.

The SD-hosted Run panel and global Machine Bar have been updated for priority states. They now show
`PAUSING`, `RESUMING`, and `STOPPING`, keep M5 available, and update the visible state immediately
after Pause/Resume/Stop taps while firmware finishes the priority sequence.

`docs/protocol.md` now documents the priority control path separately from normal job streaming:
file lines still wait for Marlin `ok`, but Pause, Stop, and active-job `M5` stop/pause the stream
first and are not queued behind future file lines.

Follow-up safety UI fix: Machine Bar Pause and Stop no longer use browser confirmation, even when
job state is `UNKNOWN`. The Run tab also suppresses raw malformed-JSON text after critical job
actions and moves optimistically to `RUNNING`, `PAUSING`, `RESUMING`, or `STOPPING` so safety
controls stay usable while older firmware/status JSON is being updated. Machine Bar Pause and Stop
also tolerate malformed successful JSON responses from firmware.

Feed override support has been added. Firmware metadata is now `0.4.3-feed-override`, and job
status has fields for the current feed override percent plus last M220 command/response/error.
Firmware now parses `feedOverride.startPercent` and `resetTo100AfterJob` from job JSON, sends
`M220 S<startPercent>` during the job start preamble, exposes `POST /api/job/feed-override`, and
resets to `M220 S100` after completed/stopped/error jobs when configured. Live M220 requests are
queued only when the higher-priority Pause/Stop/M5 lane is free.
The SD-hosted preview UI now saves `feedOverride` in job JSON, shows G-code F min/max/count and the
effective feed range, and adds live feed override controls in the Run panel. The Machine Bar drawer
also has 50/75/100/125/150 and -10/+10 controls. Feed override changes movement speed only; it does
not change router RPM.

Verification passed for feed override: `node --check` on `www/preview.js` and `www/machine-bar.js`,
plus PlatformIO firmware build. Flash/WebOTA `0.4.3-feed-override` and upload updated
`www/preview.html`, `www/preview.js`, `www/machine-bar.js`, and `www/style.css` to SD `/www`.

## Next Step

Flash or WebOTA `0.4.3-feed-override`, upload the updated SD UI files, then test M220:
set 75% while idle, start a job with a saved `feedOverride.startPercent`, change to 50% while
running, restore 100%, and confirm Pause/Stop/M5 still take priority over feed override.

## Implemented Files

- `platformio.ini`
- `src/main.cpp`
- `data/index.html`
- `data/app.js`
- `data/files.html`
- `data/files.js`
- `data/style.css`
- `www/files.js`
- `www/machine-bar.js`
- `www/preview.html`
- `www/preview.js`
- `www/preview.css`
- `www/style.css`
- `docs/protocol.md`
- `docs/firmware-update.md`

## Constraints To Preserve

- Do not initialize or use the camera.
- Keep UART0 on GPIO3/GPIO1 at 250000 baud.
- Use setup AP SSID `G-code-CNC-Setup` when no saved WiFi can connect.
- Keep the MVP offline and simple.

## Repository History

The working tree already had a local `.git/` directory, but no commits had been created yet.
Existing ignore rules already exclude local PlatformIO-generated `.vscode/c_cpp_properties.json`
and `.vscode/launch.json`, so the first project history can start from portable source, docs, and
SD UI artifacts rather than machine-specific editor state.

## License

The repository now has a root-level MIT `LICENSE` file using `Copyright (c) 2026 Marko Niitsoo`.
The README License section links to `LICENSE` and keeps CNC safety warnings separate from the MIT
warranty disclaimer.

## README Screenshots

The README now includes a compact screenshot gallery using selected images from `screenshots/`.
The chosen images show the dashboard, SD file manager, G-code preview, feed override setup,
dry-run command preview, and safe jog controls. This was a documentation-only update; no firmware,
SD-hosted UI, or PlatformIO behavior changed.

## Safe Jog Restore

Safe Analog Jog has been updated in firmware and SD-hosted dashboard UI. Firmware metadata is now
`0.4.4-safe-jog-restore`. Safe Jog captures current Z with `M400`/`M114`, moves to an absolute
safe Z target before X/Y jogging, and schedules a return to the captured Z about 5 seconds after
jogging stops when Z was not changed. The default safe Z target in the UI and firmware is `70` mm.

The XY slider now represents maximum XY feed from 10 to 100 mm/s, mapped to `xyFeedMax` 600 to
6000 mm/min. Joystick distance from center controls the movement length of each firmware jog tick.
Upload updated `www/index.html` and `www/app.js` to SD `/www` after flashing/WebOTA firmware
`0.4.4-safe-jog-restore`.

Follow-up UI-only joystick smoothing was added in `www/app.js`. The knob now follows pointer/touch
movement immediately while `/api/jog/start` is still waiting for firmware Safe Jog setup, and
touchmove/touchcancel fallbacks are wired for mobile browsers. No firmware change is required for
that smoothing fix; upload the updated `www/app.js` to SD `/www`.

## File Manager Folder Picker

The file manager can now upload directly to `/www` from the browser. Tapping the readonly Current
path field opens a folder picker for `/gcode`, `/www`, `/firmware`, `/jobs`, and `/logs`, including
nested directories discovered through the existing `/api/files` endpoint. Upload has an
enabled-by-default overwrite checkbox so replacing SD-hosted UI files such as `/www/app.js` is no
longer a manual API call. The same behavior is mirrored in SPIFFS fallback `data/files.*`.

No firmware API changes were needed. Upload updated `www/files.html`, `www/files.js`, and
`www/style.css` to SD `/www`; if using fallback SPIFFS, rebuild/upload the filesystem image.

Safe Jog feed smoothing follow-up: firmware now scales jog feedrate from the actual generated
distance per 150 ms tick. Partial joystick deflection should therefore move for roughly the full
tick instead of making a fast short move and waiting. This is a firmware behavior change, so it
requires flashing/WebOTA the current firmware build.

## Safe Start Z

Start Job has been hardened after real-machine testing showed `use_active_work_zero` could begin
streaming while the tool was still at cutting depth. Firmware metadata is now
`0.4.5-safe-start-z`. `/api/job/start` accepts `safeStartZ` and both start modes send
`G0 Z<safeStartZ> F400` plus `M400` before the first streamed file line. `apply_current_position_as_work_zero`
still applies `G92 X0 Y0 Z0` first; `use_active_work_zero` still does not send `G92`.

The Run Job UI now has a Safe start Z field, defaulting from job JSON `safeStartZ` or dry-run
`safeZ` and falling back to 15 mm. Upload updated `www/preview.html` and `www/preview.js` to SD
`/www` after flashing/WebOTA firmware `0.4.5-safe-start-z`.

## Mobile Workflow And Safety Planning Docs

Four planning documents have been added without changing firmware logic, SD-hosted UI files, or
`platformio.ini`:

- `docs/mobile-job-flow.md`
- `docs/toolpath-model.md`
- `docs/job-metadata.md`
- `docs/safety-testing.md`

These documents define the intended direction for future work: files-first mobile UX, a persistent
Machine Drawer, Current Job / Next Action flow, browser-owned toolpath parsing and transforms,
generated run files under `/jobs/generated`, richer `job.json` memory, zero/run history, and
movement-related testing rules.

Future implementation tasks should treat these docs as product and safety guidance before adding
more job workflow, transform, resume, or movement features.

## Priority Controls And Marlin Visibility

Firmware metadata is now `0.4.6-priority-log`. Firmware keeps a bounded in-memory Marlin log and
exposes it at `GET /api/marlin/log`. Log
entries distinguish `tx` commands, `rx` responses, priority controls, and critical messages. The
latest critical Marlin text is returned as `lastCritical`.

Manual `M5` is accepted during `RUNNING`, `PAUSING`, `PAUSED`, `RESUMING`, `STOPPING`, and `ERROR`.
If only a lower-priority feed override is queued, M5 can replace it. Pause and Stop continue to stop
normal file streaming immediately and use the priority command path.

`/api/job/status` now includes `lastSentCommand` and `lastMarlinResponse` aliases in addition to the
existing `lastCommand` and `lastResponse` fields.

The SD-hosted Machine Bar drawer now polls `/api/marlin/log` and shows the latest Marlin message,
latest critical warning, and a recent bounded log. Upload updated `www/machine-bar.js` to SD
`/www` after flashing/WebOTA the firmware.

`docs/manual-tests.md` contains the current manual/simulated test checklist for Pause, Stop, M5,
feed override, Marlin log visibility, and safety invariants.

## SD Mobile Workflow Refactor

The SD-hosted `/www` UI has been refactored toward the Files -> Job -> Logs -> Settings phone flow
without firmware movement changes. Upload updated `www/index.html`, `www/app.js`, `www/files.html`,
`www/files.js`, `www/machine-bar.js`, and `www/style.css` to SD `/www`.

The root page now opens as a Files / Job Launcher when no current job is stored in browser
localStorage. Selecting a G-code file stores `lowrider.currentJob`, then the Job view shows current
file metadata, status, warnings, work/Z zero state, dry-run state, arm state, and a single primary
next action. The Logs view shows Marlin messages through `/api/marlin/log` when the current firmware
supports it.

The shared Machine Drawer now keeps Pause, Resume, Stop, and M5 in a sticky drawer header. It also
has feed override quick controls including +/-1%, separate Home X/Home Y/Home Z/Home All buttons,
manual terminal quick commands, a disabled/TODO joystick section, and disabled Go To Work Zero
buttons. Go-to-zero is intentionally disabled until firmware exposes a bounded safe API for that
behavior. Joystick internals were not changed in this pass.

This pass intentionally did not implement rotation/origin transforms, generated run files,
resume/recovery, joystick behavior changes, new firmware endpoints, or PlatformIO changes.

## First Automated Test Package

Vitest is now installed as the first browser-side unit test framework. Use:

```powershell
npm.cmd test
```

The first pure logic modules are:

- `www/lib/gcode-core.mjs`
- `www/lib/job-core.mjs`

The first tests are:

- `test/ui/gcode-core.test.mjs`
- `test/ui/job-core.test.mjs`

Fixtures live in `test/fixtures`. Current tests cover G-code parser safety basics, G54/G55
workspace handling, G20/G21, G90/G91, M3/M4 detection, bounds, feed stats, preflight classification,
feed override math, and Current Job next-action ordering.

Next testing step: move more of the live `www/preview.js` parser/preflight code and `www/app.js`
next-action logic onto these pure modules so tests exercise the same functions used by the UI.

## Shared ToolpathModel

A shared browser-side ToolpathModel now exists at `www/lib/toolpath-model.js`. It is used by the
SD-hosted root Files / Job Launcher upload flow and covered by Vitest tests. It parses source
G-code into reusable modal state, segments, warnings, unsupported commands, raw travel bounds, cut
bounds, placement bounds, feed statistics, and approximate time estimates.

Upload flow behavior:

- Selecting a G-code file in `/` parses it in the browser before upload.
- The UI shows an SVG thumbnail, placement bounds, warning count, feed range, and approximate
  estimated time.
- After upload, the browser tries to save `/jobs/thumbs/<safe-file-name>.svg`.
- It also merges preview metadata into `/jobs/<gcode-file>.job.json` through the existing upload
  API.
- Existing `workZero`, `toolZero`, `arm`, `dryRun`, and other job setup fields are preserved by the
  merge helper.

File list behavior:

- The root compact file list and `/files` page show thumbnail/status badges when job JSON preview
  metadata exists.
- If thumbnail metadata is missing, the UI keeps the existing placeholder.

Current status:

- Full `www/preview.js` now parses with `ToolpathModel`.
- `www/lib/preview-data-adapter.js` provides the compatibility shape still needed by existing
  dry-run, preflight, arm, and runner UI functions.
- The preview Summary panel shows raw travel bounds, cut bounds, placement bounds, feed stats,
  rapid/cutting distance, and approximate estimated time.
- Warning output is grouped by workspace, unsupported commands, transform-sensitive commands, arc
  approximation, coordinates, and general messages.
- Preview metadata is saved back to `/jobs/*.job.json` non-blockingly, preserving work/tool zero,
  dry-run, arm, feed override, zero history, and run history fields.

Remaining limitations:

- No rotation/origin UI was added.
- No generated transformed run files were written.
- No resume/recovery behavior was added.
- No firmware movement behavior changed.

## Zero And Run History

Browser-side job memory history has been added without firmware changes. Upload updated
`www/preview.html`, `www/preview.js`, `www/preview.css`, `www/app.js`, and `www/lib/job-history.js`
to SD `/www`.

Behavior:

- Confirmed Work Zero (`G92 X0 Y0 Z0`) still updates the existing `workZero` compatibility field
  and now appends a `zeroHistory` entry with before/after `M114` data.
- Confirmed Tool / Z Zero (`G92 Z0`) still updates the existing `toolZero` compatibility field and
  now appends a `zeroHistory` entry.
- `activeWorkZeroId` and `activeZZeroId` point at the currently selected history entries.
- Selecting a previous zero in the Zero History panel is metadata-only. It does not move the CNC
  and does not send `G92`.
- Starting a job creates a `runHistory` entry before `/api/job/start`, links active zero IDs, and
  appends the run ID to each zero's `usedByRuns`.
- Stop actions and observed terminal `/api/job/status` states update the latest run entry as far as
  current firmware status data allows.

UI:

- Preview / Job setup now has Zero History and Run History panels.
- Current Job shows active zero timestamps and the latest run state.
- Stopped/interrupted runs show review/future-recovery hints only.

Verification passed:

- `node --check www/preview.js`
- `node --check www/app.js`
- `node --check www/lib/job-history.js`
- `npm.cmd test` with 5 test files and 35 tests.

TODO for future recovery:

- Firmware/browser must record richer trusted position and line/byte recovery data.
- Safe resume must be a separate explicit feature with tested safe-Z motion.
- Selecting an old zero must remain metadata-only until a separately confirmed restore flow exists.

## Placement Transform And Generated Run Files

Browser-side placement transform support has been added without firmware changes. Upload updated
`www/preview.html`, `www/preview.js`, `www/preview.css`, and `www/lib/toolpath-transform.js` to SD
`/www`.

Behavior:

- Preview / Job now includes a Placement / Origin section on the Preview tab.
- The operator can inspect rotation angle, origin anchor, placement bounds mode, and
  normalize-to-origin behavior.
- Cut bounds are the default placement mode when available so parking/travel moves do not distort
  rotation/origin.
- Preview Transform draws an overlay on the existing preview canvas.
- Generate Run File writes `/jobs/generated/<safe-original-name>.run.gc` through existing SD file
  APIs and then stores placement metadata in job JSON.
- Generated files include a deterministic comment block, `G21`, `G90`, `G17`, `G54`, transformed
  `G0/G1` moves, `M5`, and `M400`.
- Generated files are explicitly inspection-only. Start Job does not automatically use
  `generatedRunPath` yet.
- Original files under `/gcode` remain unchanged.

Generation blocks transform-unsafe source commands including `G91`, `G53`, source `G92`, `G55+`,
`G18/G19`, cutter compensation, and canned cycles. Current `G2/G3` arc segments are emitted as
`G1` line segments with a warning.

Verification passed:

- `node --check www/preview.js`
- `node --check www/app.js`
- `node --check www/files.js`
- `node --check www/lib/toolpath-model.js`
- `node --check www/lib/preview-data-adapter.js`
- `node --check www/lib/job-history.js`
- `node --check www/lib/toolpath-transform.js`
- `npm.cmd test` with 6 test files and 48 tests.

TODO before real cutting from generated files:

- Add hardware/manual tests with router off and tool above material.
- Decide whether generated files need stronger line numbering or provenance logs.

Parser limitations:

- `G2/G3` arcs are marked as approximated for preview/statistics.
- `cutBounds` use an MVP rule: XY `G1`/arc movement below `Z0` is treated as engaged.
- `G91`, `G53`, `G55+`, source `G92`, `G18/G19`, cutter compensation, canned cycles, and unknown
  commands are warnings/unsupported for future transform safety.

Verification passed:

- `node --check www/app.js`
- `node --check www/files.js`
- `node --check www/preview.js`
- `node --check www/lib/preview-data-adapter.js`
- `node --check www/lib/toolpath-model.js`
- `npm.cmd test` with 4 test files and 30 tests

## Active Generated Run Selection

Generated `.run.gc` files are now selected by placement intent rather than by a separate
confirmation step. Upload updated `www/preview.html`, `www/preview.js`, `www/app.js`,
`www/lib/job-active-run.js`, `www/lib/job-core.mjs`, `www/lib/job-history.js`, and
`www/lib/toolpath-transform.js` to SD `/www`.

Behavior:

- Identity/default placement uses the original source file under `/gcode`.
- When the operator changes rotation, origin, bounds mode, or normalize behavior, the visible
  placement is treated as intent and `activeRun.mode` becomes `generated`.
- Generated run files are updated automatically with debounce where practical. The manual button is
  `Update Run File`.
- Missing, pending, stale, or invalid generated files block Dry Run, Arm, and Start Job. The system
  must not silently fall back to source while showing transformed placement.
- `Reset Placement / Use Original` is the explicit way back to the original source file.
- Switching active source/generated or changing placement marks existing arm state and dry-run
  results stale.
- Full Preview, Preflight, Dry Run, Arm, Start Job, and Run History use the selected `activeRun.path`.
- Run history now records `sourceGcodePath`, `activeRunMode`, `activeRunPath`, and source/generated
  provenance fingerprints.

Firmware metadata is now `0.4.7-active-run`, so this change also requires flashing/WebOTA. Normal
source jobs still start only from `/gcode`. Generated jobs may start from `/jobs/generated/...` only
when the request includes `activeRunMode: "generated"` and the ARMED job JSON contains that same
validated active generated path. Other start paths remain rejected.

Verification passed:

- `node --check www/preview.js`
- `node --check www/app.js`
- `node --check www/files.js`
- `node --check www/lib/toolpath-model.js`
- `node --check www/lib/preview-data-adapter.js`
- `node --check www/lib/job-active-run.js`
- `node --check www/lib/job-history.js`
- `node --check www/lib/toolpath-transform.js`
- `node --check www/lib/job-core.mjs`
- `npm.cmd test` with 7 test files and 57 tests
- PlatformIO `pio run` firmware build

## Generated Bounds Warning Clarification

The SD-hosted preview UI now distinguishes the visible selected placement bounds from the full
generated run bounds. This is important for files that fit on the table but include small negative
lead-in or travel moves around the selected cut bounds.

Upload updated `www/preview.js` and `www/lib/job-active-run.js` to SD `/www`. No firmware upload is
required for this clarification.

Behavior:

- If the selected placement bounds exceed the configured G-code CNC work area, the UI still reports a
  work-area problem.
- If the selected placement fits but the full generated file includes travel or lead-in moves
  outside that placement, the UI now shows a clearance warning instead of saying the generated
  bounds exceed the G-code CNC work area.
- Generated run validation receives the visible placement bounds so saved job JSON warnings use the
  same clearer wording.
- `G2/G3` arcs are still emitted as `G1` line segments in generated output and remain visible as a
  separate warning.

Verification passed:

- `node --check www/preview.js`
- `node --check www/lib/job-active-run.js`
- `npm.cmd test` with 7 test files and 58 tests

## ActiveRun Execution Hardening

The active run workflow has been hardened without firmware changes. Upload updated
`www/preview.js`, `www/app.js`, `www/lib/job-active-run.js`, `www/lib/job-core.mjs`, and
`www/lib/job-history.js` to SD `/www`. Firmware `0.4.7-active-run` remains compatible; no new
movement behavior was added.

Behavior:

- `activeRun.path` is the execution truth for Preflight, Dry Run, Arm, Start Job, and Run History.
- `sourceGcodePath` remains the original uploaded `/gcode/...` file.
- Identity/default placement uses source mode.
- Transformed placement requires generated mode under `/jobs/generated/...`.
- Missing, pending, stale, or invalid generated output blocks execution and makes `Update Run File`
  the required next action.
- The UI must not silently fall back to the original source file while showing transformed
  placement.
- Older job JSON files with only `gcodePath` derive source-mode `activeRun` metadata without
  deleting setup or history fields.
- Arming stores active run mode, path, active fingerprint, source fingerprint, generated
  fingerprint, and transform fingerprint. If these change, the arm state is stale and the job must
  be reviewed and re-armed.
- Dry-run metadata records the active run identity so dry runs can become stale when the run file
  changes.
- Run history records `activeRunFingerprint` in addition to active mode/path and generated
  provenance.

Verification passed:

- `node --check www/preview.js`
- `node --check www/app.js`
- `node --check www/files.js`
- `node --check www/lib/job-active-run.js`
- `node --check www/lib/job-core.mjs`
- `node --check www/lib/job-history.js`
- `node --check www/lib/toolpath-model.js`
- `node --check www/lib/toolpath-transform.js`
- `node --check www/lib/preview-data-adapter.js`
- `npm.cmd test` with 7 test files and 62 tests

## Job Readiness / Next Action In Progress

Work started on a shared `www/lib/job-readiness.js` helper. It derives the active run, blocker list,
badges, and primary next action from job JSON plus live job status. It is SD UI / JavaScript only;
firmware has not been changed.

Initial helper tests are in `test/ui/job-readiness.test.mjs` and cover source/generate/stale/live
state behavior plus the no-movement-command invariant.

`www/preview.html`, `www/preview.js`, and `www/preview.css` now include a compact Job Readiness
card. It shows source path, active run path, badges, placement, zero/dry-run/arm/run state, blockers,
and primary/secondary next actions. Actions navigate to existing panels or update the generated run
file only; no new movement behavior was added.

Dashboard `www/app.js` now uses the same helper for Current Job / Next Action so the first screen and
preview page agree about active run path, blockers, and the primary next action.

Docs updated:

- `docs/mobile-job-flow.md` describes primary action priority and the visible readiness card.
- `docs/job-metadata.md` documents the readiness model and generated stale blocking rules.
- `docs/safety-testing.md` lists the new readiness-helper test coverage and invariants.

Verification passed:

- `node --check www/preview.js`
- `node --check www/app.js`
- `node --check www/files.js`
- `node --check www/lib/job-active-run.js`
- `node --check www/lib/job-core.mjs`
- `node --check www/lib/job-history.js`
- `node --check www/lib/toolpath-model.js`
- `node --check www/lib/toolpath-transform.js`
- `node --check www/lib/preview-data-adapter.js`
- `node --check www/lib/job-readiness.js`
- `npm.cmd test` with 8 test files and 74 tests

Upload updated SD UI files to `/www`: `app.js`, `style.css`, `preview.html`, `preview.js`,
`preview.css`, and `lib/job-readiness.js`. Firmware upload is not required.

## Preview Workflow Polish In Progress

- `www/preview.html` now uses the current Files, Job, Logs, and Settings bottom navigation. The
  legacy Dashboard and Controls links were removed.
- Placement now has one predictable policy: rotation `0` uses the untouched source file; a non-zero
  rotation fits and normalizes the complete raw travel path into a generated run file. The bounds,
  anchor, and normalize selectors were removed from the operator UI.
- Returning rotation to `0` automatically selects the original source G-code, including when an
  older job JSON still points at a zero-degree generated run.
- The preview canvas is always present and sticky across the Job workflow tabs so placement changes
  remain visible while setup and readiness panels are reviewed.
- ToolpathModel v2 now resolves G17 G2/G3 geometry from I/J or R, uses interpolated points for
  preview/bounds/thumbnails, and preserves G2/G3 with transformed I/J offsets in generated run files.
- `docs/job-metadata.md`, `docs/toolpath-model.md`, `docs/mobile-job-flow.md`, and
  `docs/safety-testing.md` describe the new behavior.
- Arc tests cover both common I/J output and R-radius commands.
- The R-form test explicitly checks clockwise sweep direction as well as radius and interpolation.
- No legacy placement selectors or non-functional Normalize action remain in the Preview UI.

Verification passed with all requested JavaScript syntax checks and `npm.cmd test` (8 files,
75 tests). No firmware source was changed for this task.

Upload these updated SD UI files to `/www`:

- `preview.html`
- `preview.js`
- `preview.css`
- `lib/toolpath-model.js`
- `lib/toolpath-transform.js`
- `lib/preview-data-adapter.js`
- `lib/job-active-run.js`
- `lib/job-readiness.js`

No firmware upload is required.

## Skinnable UI Complete

- Added `www/lib/ui-skins.js` and `test/ui/ui-skins.test.mjs`.
- Skin/icon code is UI-only and contains no G28, G92, M3, M4, homing, or movement behavior.
- Bundled skins now exist at `www/skins/default`, `www/skins/freecad-like`, and
  `www/skins/high-contrast`, each with `skin.json`, `icons.svg`, and `theme.css`.
- Icon artwork is original to this project; FreeCAD artwork was not copied.
- Focused skin tests pass: 1 file, 8 tests.
- `www/skin-init.js` initializes skins on index, preview, and files pages, observes dynamic controls,
  persists Appearance selection, and applies semantic icons without removing critical text labels.
- Runtime integration syntax checks and focused skin tests pass.
- Workbench components and canvas layers now consume `--cnc-*` theme variables. Dynamic badges and
  readiness actions update semantic icons through `window.CncSkin`.
- Theme CSS failure falls back to Default; tests audit sprite completeness, critical labels, and
  canvas/workbench theme-variable integration.
- Skin architecture, original-artwork rule, custom skin workflow, fallback, accessibility, and
  safety boundaries are documented in `docs/ui-skins.md`, mobile flow, and safety testing docs.
- Full Vitest suite passes: 10 files, 92 tests. Fifteen UI modules pass `node --check`,
  `git diff --check` passes, and firmware `src/` has no diff.
- Automated local browser inspection was blocked by the current browser security policy. Perform a
  final phone check after copying the UI bundle to SD: change Appearance through all three skins,
  reload to verify persistence, and confirm Start/Pause/Stop/M5 retain visible text and icons.

Upload these skin UI files to `/www` while preserving directories:

- `index.html`
- `files.html`
- `preview.html`
- `style.css`
- `preview.css`
- `preview.js`
- `machine-bar.js`
- `skin-init.js`
- `lib/ui-skins.js`
- `skins/default/skin.json`, `icons.svg`, `theme.css`
- `skins/freecad-like/skin.json`, `icons.svg`, `theme.css`
- `skins/high-contrast/skin.json`, `icons.svg`, `theme.css`

No firmware upload is required for the skin system.

## Local Mock Development Server In Progress

- Added `dev/mock-config.json`, `dev/mock-sd.mjs`, and `dev/mock-marlin.mjs` as desktop-only code.
- Mock SD state will live under `dev/mock-sd`; source UI files remain in repo `www/`.
- Seed samples include safe square/rectangle plus negative-X, out-of-bounds, and dangerous-Z jobs.
- G28 and G53 are rejected by default in MockMarlin; no real serial connection is created.
- Added focused unit tests under `test/mock/`.
- Next: add mock job runner, HTTP API/static server, visible mock badge, scripts, docs, and full tests.
- Added `dev/mock-job-runner.mjs`; it imports the production UI active-run invariant instead of
  reimplementing source/generated fallback decisions.
- Runner streams only the armed `activeRun.path`, blocks stale/missing generated output, and models
  firmware-shaped pause/resume/stop/feed/status behavior without physical timing or serial I/O.
- Next: add HTTP API/static server, visible mock badge, scripts, docs, and full tests.
- Added the Node HTTP server and package scripts. Run `npm run dev:mock`, then open
  `http://localhost:8097`; reset persistent sample state with `npm run dev:mock:reset`.
- Health includes `mockMode: true`, and the global Machine Bar displays a high-contrast
  `DEV MOCK - NO REAL MACHINE` badge. Production firmware behavior is unchanged.
- HTTP tests cover core UI/API compatibility. Safe jog remains an explicit mock TODO and returns
  HTTP 501; no joystick behavior was added or changed.
- Next: finish documentation, full syntax/test audit, and manual local smoke test where permitted.
- Added complete operating notes in `docs/mock-dev-server.md` and a short README development entry.
- Added safety/mobile documentation for the global mock badge and simulation limitations.
- Runtime `dev/mock-sd/` is git-ignored; use `npm run dev:mock:reset` to restore seeded samples.
- MockSD supports all existing file-manager roots, including `/firmware`; firmware upload/update
  execution itself is intentionally not simulated.
- Local mock development feature is complete. Final audit: 15 syntax checks pass, 14 Vitest files
  and 107 tests pass, diff whitespace is clean, and firmware `src/` has no diff.
- Start the mock server from the project terminal with `npm run dev:mock`, then open
  `http://localhost:8097`. Reset state with `npm run dev:mock:reset`.
- Browser-level visual automation was blocked by the current local-browser security policy. The
  remaining manual check is to open the URL, verify the yellow mock badge, and walk through sample
  Preview -> placement/generated -> Preflight -> Dry Run -> Arm -> Start/Pause/Stop.
- Mock server now defaults to `http://localhost:8097`; port 8080 remains available for llama.cpp.
- Mock server now binds to `0.0.0.0` and prints `LAN:` URLs for mobile/Oculus testing. Current Wi-Fi
  address observed during implementation: `http://192.168.8.142:8097`.
- LAN mock APIs are unauthenticated. Use only on a trusted private network and do not create a router
  port-forward. This change affects desktop mock development only, not ESP32 firmware.
- Canvas panning now follows direct-manipulation semantics on mouse and touch. `panY` is applied in
  screen coordinates after the machine Y-axis inversion, with a focused regression test.
- Full suite passes with 108 tests. Refresh the mock Preview page before testing because the local
  server serves source files directly but the browser may retain the previously loaded script.
- Machine Drawer compaction, joystick restoration, mock jog support, and bounded Go To Work Zero
  are implemented.
- Go To Work Zero is now backed by firmware endpoint `/api/work-zero/goto`; X0/Y0/XY0 never send
  G92 or Z0. Safe mode lifts first and does not automatically lower Z. This firmware change requires
  a wired/WebOTA/SD-rescue firmware update before the controls work on the ESP32.
- Repeated safe XY jog gestures retain the original captured Z until restore. Mock mode now supports
  the jog API, so joystick UI can be exercised from desktop/mobile/Oculus without CNC hardware.
- Focused tests cover the compact drawer and new movement safety invariants. Automatic blur/hidden
  stop is guarded so an idle page cannot emit M410/M5 merely because focus changed.
- PlatformIO build passes for firmware `0.4.8-machine-controls`: 15.0% RAM and 49.8% flash.
- Work-zero endpoint returns after Marlin accepts the ordered lift/XY commands; it does not claim
  long physical travel is already complete or wait on M400 through a short HTTP timeout.
- Final verification: 114 tests and the PlatformIO build pass. Refresh the mock UI to load the new
  Machine Bar. Real ESP32 Go To Work Zero requires flashing `0.4.8-machine-controls`; the compact
  UI and existing jog controls are SD `/www` updates.
- Wheel and pinch zoom now preserve their screen-space anchor under cursor/midpoint. Semantic icons
  render inside an explicit 24x24 SVG viewport instead of being clipped or offset by CSS sizing.
- Final suite after zoom/icon fixes: 15 files, 116 tests pass. Refresh the mock page to load the
  updated UI modules; no additional firmware flash is needed for these two visual fixes.
- Mock identity is now a small badge in the state/XYZ row rather than a full-width banner. This is a
  UI-only change and appears after refreshing the mock page.
- Final suite after the badge change: 15 files, 117 tests pass.
- Fixed false `Generated run fingerprint changed` blocking for fallback fingerprints where one
  component stores `size+fnv1a` and another stores `size+fnv1a+cyrb53`. Compatibility requires the
  same size and FNV-1a; this is UI/shared metadata logic only and needs no firmware flash.
- Actual mock `safe-rectangle.gc.job.json` validation returns `Generated run file is valid`; final
  suite passes with 118 tests. Refresh Preview, then continue Dry Run -> Arm -> Start.
- Canvas now distinguishes work zero from tool position. M114 positions are shown as actual reported
  work coordinates; during a real running job without a status position field, the marker is labelled
  `CMD` and represents the latest acknowledged G-code endpoint, not measured physical position.
- Next: run the complete syntax/test/diff audit and report any remaining mock limitations.

## Mobile Canvas Workbench In Progress

- Feature branch: `codex/mobile-canvas-workbench`.
- Added pure `www/lib/workbench-ui.js` state helpers and `test/ui/workbench-ui.test.mjs`.
- The helper layer contains no machine commands and does not mutate job or `activeRun` metadata.
- Focused workbench tests pass: 1 file, 8 tests.
- `www/preview.html` and `www/preview.css` now define the full-screen canvas, top status strip,
  translucent left/right edge drawers, and bottom canvas toolbar. Existing panel IDs are preserved.
- Added `www/lib/workbench-controller.js` for panel reparenting, drawers, gestures, fit/zoom, and
  visual layer state. It does not send machine commands.
- `www/preview.js` now renders and labels the canvas from controller fit/pan/zoom/layer state and
  uses shared readiness/active-run helpers for the top workbench badges.
- Start Cut is now hold-to-confirm instead of repeated modal confirmation. Pause/Stop/M5 remain
  direct. Drawer swipes only change UI state and do not create movement commands.
- Workbench top offset follows the measured Machine Bar height on narrow two-row phone layouts.
- Phone browser inspection confirms full-width canvas, no page scroll, and translucent overlay
  drawers. Tools defaults to Placement; Readiness defaults to Checks; connection defaults OFFLINE.
- Placement shows the fixed lower-left/full-travel/normalize-on policy as read-only chips.
- File selection now returns directly to `/preview.html?path=...`; Readiness uses compact text.
- Existing current-position and completed dry-run metadata render as optional canvas layers.
- Canvas workbench architecture, responsive behavior, gestures, layer controls, safety confirmation
  policy, tests, manual checks, and TODOs are documented in `docs/mobile-job-flow.md` and
  `docs/safety-testing.md`.
- Full Vitest suite passes: 9 files, 84 tests.
- Final browser checks passed at 390x844 and 1280x800. All requested syntax checks and
  `git diff --check` pass. Firmware `src/` has no diff.

Upload these SD UI files to `/www`:

- `app.js`
- `files.js`
- `preview.html`
- `preview.css`
- `preview.js`
- `lib/workbench-ui.js`
- `lib/workbench-controller.js`

No firmware upload is required.
- 2026-06-29 tool-position UI: the canvas overlay now says `WORK ZERO NOT SET` until a captured work zero exists, then `WORK ZERO X0 Y0`. `TOOL ... M114` is an idle/setup position, `TOOL ... STATUS` is supplied by job status (including the mock runner), and `TOOL ... CMD` is the commanded endpoint inferred from the latest acknowledged file line while real firmware is streaming. Background M114 polling is disabled for active job states and active jog.
- 2026-06-29 position mapping detail: `currentLineNumber` is a cleaned non-empty command counter in firmware, so legacy preview segments now carry `lineNumber: parsedLines`; all approximated segments from one G2/G3 command share that command number. The mock runner mirrors this counter. `CMD` is the latest streamed command endpoint, not encoder feedback.
- 2026-06-30 canvas coordinates: the top-right Work Zero/TOOL text overlay is gone. Preview resolves the selected active work-zero history entry's `positionBefore` first, then legacy `workZero.beforeG92.position`, as the G54 table-space offset from homing `(0,0)`. Paths/bounds and work-coordinate tool feedback are translated by this offset. Work zero is a yellow cross labelled just below-right; the tool is a blue ring/dot; numeric XYZ remains in the shared Machine Bar. No firmware change.
- 2026-06-30 marker edge behavior: Work Zero text uses a screen-space offset and flips above the cross near the canvas bottom so the toolbar cannot cover it. The blue tool ring is drawn outside the Zero-layer condition and remains visible when zero markers are hidden.
- 2026-06-30 table grid: `drawMachineGrid()` renders behind all paths when the Table layer is enabled. `adaptiveGridStep(scale, 74)` keeps lines roughly screen-spaced using 1/2/5 decade values, visible-world clipping prevents excessive work at high zoom, and axis labels remain in screen space above the bottom toolbar.
- 2026-06-30 glass pass: the workbench top bar, drawers, canvas toolbar, canvas label, layer toggles, and drawer panels now use lighter transparent backgrounds so the machine table stays visible beneath the UI chrome. A small regression test keeps the shared glass CSS variables present.
- 2026-06-30 blur removal: the translucent workbench surfaces keep their alpha backgrounds, but the blur effect was removed from the top bar, drawers, canvas label, and canvas toolbar so the grid and toolpath remain crisp underneath.
- 2026-06-30 jog dock move: the Safe Jog joystick is no longer inside the main drawer. It now lives in a compact floating glass dock at the lower-right edge, with a settings gear that expands the jog options only when needed.
- 2026-06-30 jog dock trim: the dock was tightened further so it reads as a small control chip. Stop Jog is now an icon button in the dock header and the safety warning is tucked into the hidden settings area.
- 2026-06-30 dock collapse: the joystick now defaults to a narrow right-edge handle with only the edge strip visible. The dock body opens from that handle, stays transparent, and auto-hides when the main machine drawer opens so the canvas never gets crowded by overlapping panels.
- 2026-06-30 jog stop cleanup: the jog dock no longer carries a Stop button. The always-available Stop stays in the top machine drawer, while the dock focuses on the handle, settings gear, and safe jog controls.
- 2026-06-30 dock refit: the joystick now opens from a narrow right-edge handle. Only the handle stays visible when closed, the panel extends left when opened, and the settings sheet floats above the ring so Z buttons/settings do not shove the joystick position around.
- 2026-06-30 joystick polish: the handle icon is now a more symmetrical joystick glyph, the settings control uses a clearer chevron-up icon, and the dock geometry was nudged so the closed-state edge tab reads less skewed.
- 2026-06-30 handle fix: the dock had been translated too far off-screen, so the closed state now keeps the handle visibly clickable again instead of hiding it beyond the viewport edge.
- 2026-06-30 mobile jog-settings fix: a global `.cnc-icon` sizing rule made the settings arrow expand to roughly the whole dock. The arrow now has explicit 36 px bounds, the handle opens only the XY ring, and the arrow separately opens a compact settings sheet containing Safe/Restore, speed controls, and Z+/Z-. The ring remains fixed while settings open upward. SD UI files only; no firmware upload.
- 2026-06-30 jog pointer/live-position fix: `stopJog()` now centers the knob synchronously before checking whether an HTTP stop is needed. Window-level pointerup/pointercancel and pad lostpointercapture handlers cover releases outside the ring; a jog session id prevents late start/update responses from reviving stopped UI state. Each accepted 150 ms update mirrors firmware XY/Z step math into `STATE.position` and publishes `cnc-position-update` with source `JOG_CMD`, so both Machine Bar and canvas move immediately. Periodic M114 remains authoritative for external/Marlin-side movement, with an initial M114 requested after job state loads. No firmware change.
- 2026-06-30 Z-hold/handle polish: Z+/Z- suppress Android long-press selection, copy/share context menus, and drag behavior while retaining pointer hold jogging. The right-edge joystick handle now uses the same 28 px translucent accent-tab geometry as the Tools/Status handles, with a joystick glyph and vertical Jog label. Upload `www/machine-bar.js` and `www/style.css`; no firmware flash.
- 2026-06-30 Safe Z ceiling fix: this step does require firmware `0.4.9-safe-z-clamp`. Safe Jog no longer interprets `Z70` through the active G54/G92 work offset. Requests are silently clamped to the configured machine maximum and firmware sends internal `G53 G0 Z70`, then captures the resulting work-coordinate Z for the delayed restore guard. Generated/user G-code `G53` remains blocked; only the firmware-owned Safe Jog pre-lift is allowed. Update `www/machine-bar.js` too so its input and commanded-position feedback use the same 70 mm ceiling.
- Safe Z verification status: 126 automated tests pass, including machine-coordinate movement after G92. PlatformIO compilation still needs one local run before flashing because this session could not write PlatformIO's user-level lock/cache and the elevated retry was unavailable due tool usage limits.
- 2026-06-30 table/work-coordinate visualization: `www/preview.js` still draws physical grid lines at machine/homing coordinates and translates job geometry by the captured pre-G92 Work Zero position. Grid/ruler labels now display work coordinates by subtracting that offset, so a physical table edge at machine zero appears as X-100/Y-500 for Work Zero X100/Y500. Update `www/preview.js` and `www/lib/workbench-ui.js`; this canvas step needs no firmware change.
- Coordinate-layer tests pass with the full 127-test suite; preview syntax and diff checks also pass.
- 2026-06-30 files-first fallback: `www/preview.js` redirects missing/unopenable jobs to `/#files` and clears only a matching stale current-job pointer. `www/app.js` validates the current G-code listing during startup, routes `/#job` to Files when no valid job exists, and no longer renders a "No Current Job" card. UI-only; update both JS files on SD.
- Files-first fallback was also exercised in the local browser: missing preview path and a nonexistent G-code path both resolve to `http://localhost:8097/#files`. The full suite passes with 129 tests.
- Communication integration step 1 is in progress. Firmware `0.5.0-telemetry-transport` ends synchronous Marlin reads immediately on terminal response lines and prevents `/api/cmd` diagnostics from stealing active job/jog UART responses. M5 remains priority. Run the automated suite and PlatformIO build before flashing; WebSocket/delta telemetry is not implemented yet.
- Browser polling consolidation is implemented in `www/telemetry.js`; upload it before the updated HTML/JS files. Machine Bar, dashboard, and Preview now share job/health telemetry, logs/jog are demand-driven, and there is no automatic M114. WebSocket delta telemetry remains the next integration step.
- WebSocket job/jog delta telemetry is now implemented on port 81 with revision ordering and 10 Hz throttling. Commands remain HTTP. Browser reconnect/fallback is in `www/telemetry.js`. PlatformIO now depends on `links2004/WebSockets@^2.6.1`; rebuild firmware before hardware testing. Cursor-based log deltas are still pending.
- The initial WebSockets compile required named mutable String payloads for the library API; that compile fix is applied. A clean successful rebuild is still required before flashing.
- Cursor log delivery is implemented: HTTP supports `after`, socket log delivery is opt-in, and the UI keeps an 80-entry deduplicated local tail. Rebuild and tests are required after this log step.
- Position is now a changed-only WebSocket channel sourced from actual M114 responses. Browser periodic M114 remains removed; homing deliberately refreshes once after G28. Final tests/build and hardware latency checks remain.
- Communication integration is build/test complete: 140 tests pass and firmware uses 15.5% RAM / 50.8% flash. Upload firmware `0.5.0-telemetry-transport`, then upload `/www/telemetry.js`, updated HTML files, `app.js`, `machine-bar.js`, and `preview.js`. Before cutting, perform router-off checks for terminal latency, joystick deadman/release, homing plus one M114 refresh, Pause/Stop/M5 priority, socket reconnect, and log-view subscription.
- Pinch-release jump fix is UI-only in `www/lib/workbench-controller.js`: the remaining finger starts a fresh pan baseline at the current transformed view, and a completed pinch cannot trigger double-tap Fit. Upload this module to SD `/www/lib`.
- Pinch fix verification: 141 tests pass and the controller syntax/diff checks are clean. No firmware flash is required.
- Motion-only recovery step 1 is implemented in `www/lib/job-recovery.js`. It is pure UI logic and does not resume streaming or cutting. Toolpath segments now expose `commandNumber` matching firmware run counters. Recovery commands always start M5, lift to Safe Z before XY, stop at the candidate, and forbid G28/G53/G92/M3/M4. UI/history integration remains pending.
- The initial limits test used `xMax: 5` while the selected safe candidate was X0 and therefore still legal. The test now uses `xMin: 1` to exercise the intended rejection.
- `www/lib/job-history.js` now owns additive `recoveryHistory` events. `motion-only-recovery-move` records the test but deliberately leaves the related run interrupted/stopped/error; it never marks cutting resumed or completed.
- Preview now has a right-drawer Recovery tab and graphical overlay. Motion stays disabled until session position trust, idle machine state, activeRun/fingerprint/zero identity, Safe Z, and XYZ limits pass. The only sequence is M5/G21/G90/G54/lift Z/move XY/M400. `src/main.cpp` is unchanged for this feature.
- Local DEV MOCK browser verification passed with an interrupted `safe-square.gc` fixture. Recovery correctly selected the previous X10/Y10/Z15 clearance point, required explicit position trust, sent the seven-command motion-only sequence one command at a time, saved a `completed` recovery event, and produced no console errors. Real-machine validation must still be router-off, tool-clear, and start with a physical emergency stop in reach.
- 2026-07-01 contract audit: recovery now refuses an older interruption when a newer run exists and blocks generated active runs unless `generatedValidation` is valid. The candidate may originate from a positive-Z retract point, but all movement first lifts to configured Safe Z and stays there. History result is now `completed` (legacy `complete` input is normalized), with `activeRunMode` and `reason`. No firmware change.
- Final verification: 19 Vitest files / 160 tests pass, all requested JavaScript syntax checks pass, patch whitespace is clean, and firmware remains unchanged. Upload the changed Preview UI/modules to SD `/www`; do not flash firmware for Recovery V0.
- Merge-readiness cleanup blocks recovery when interrupted activeRun path is absent or mode differs, records explicit user-triggered `blocked` attempts in `recoveryHistory`, and labels the non-destructive close action `Hide Recovery`. Re-run the full suite before merge; original interrupted run state remains untouched.
- Merge-readiness suite is green: 19 files / 160 tests plus all requested syntax checks and patch whitespace validation. Firmware is unchanged, so no PlatformIO build or firmware flash is required for this branch.
- 2026-07-02 travel-speed step 1: `www/lib/motion-settings.js` stores a shared 50 mm/s default used by Settings and joystick XY max. Settings can send M503 while idle, parse M203, display X/Y/Z limits, and narrow the UI maximum to the smaller X/Y value without exceeding 100 mm/s. Automatic command generation and firmware use are the next steps.
- Travel-speed step 2: Preview-generated bounding box, aircut rapid, and recovery XY moves now carry the shared travel feed; all their Safe-Z moves explicitly return to F400. Aircut G1 keeps the G-code feed. Machine Bar includes `travelFeedMmMin` in work-zero requests. Firmware must now validate/use that field and reset modal G0 feed after job-start Z lift.
- Travel-speed step 3 requires firmware/WebOTA `0.5.1-travel-speed`. `/api/job/start` and `/api/work-zero/goto` clamp `travelFeedMmMin` to 600–6000 mm/min. The start preamble sends Safe Z at F400, M400, then `G0 F<travelFeed>` before streaming. Build/tests remain pending.
- Focused travel tests pass. DEV MOCK M503 reports M203 X100/Y100/Z5 by default and accepts custom maxima in tests. Full suite and PlatformIO build remain before upload.
- Final travel-speed verification is green: 20 Vitest files / 166 tests, syntax/diff checks, and PlatformIO build. Firmware `0.5.1-travel-speed` uses 15.5% RAM and 50.8% flash. Flash/WebOTA firmware, then upload the changed SD UI including new `/www/lib/motion-settings.js`.
- Toolless Resume planner step: `buildToollessResumePlan()` and `buildToollessResumeCommands()` generate only M5/G21/G90/G54 plus controlled G0/G1/M400. They include original remaining Z values, block missing feeds/limits and unsafe G28/G53/G92 source state, omit M3/M4, and never touch activeRun files. History helpers append/update a separate non-production event; UI/execution/tests remain pending.
- Toolless UI/execution is implemented entirely in SD UI. It requires explicit no-cutter confirmation, streams the controlled list one command at a time, and records started/completed/stopped/error. All unsupported ToolpathModel commands and command lists over 20,000 are blocked. Machine Bar critical controls cancel the loop; Pause/Stop invoke existing jog-stop M410+M5 and invalidate trust. Tests/docs/final verification remain.
- Dedicated Toolless Resume tests cover real Z, limits, identity/trust/generated blockers, arcs, forbidden commands, history invariants, UI wording, and critical-control cancellation. Focused suite passes; full suite and final syntax/diff checks remain.
- Toolless Resume verification is complete: 21 Vitest files / 174 tests, required syntax checks, diff check, and DEV MOCK UI inspection all pass. Browser showed correct Z descent/min-Z/command summary and no console errors; the start button gates on explicit no-cutter confirmation. This feature adds no firmware changes beyond the already-built travel-speed firmware in the same working tree.
- Production Resume planner/history foundation is added. It reuses controlled ToolpathModel commands, splits reposition and cutting motion into two phases, and treats intentional Z-zero replacement as acknowledgement-gated rather than a hard block. Work-zero/activeRun/generated/trust/limits remain hard blockers. UI/execution/tests are pending; no new firmware behavior was added.
- Guarded Production Resume UI/execution is now wired as a separate third recovery tier. Phase 1 performs only M5/modal setup/Safe-Z/XY reposition; Phase 2 requires the manual-router checkpoint and a 1.5-second hold. Motion-only and Toolless tests now scope their wording assertions to their own controls.
- The Motion-only button now uses the required `Move Axes to Resume Point` wording. It remains Safe-Z reposition only and cannot descend into the remaining cutting path.
- Recovery, safety-testing, mobile-flow, and job-metadata docs now describe guarded Production Resume. Work-zero mismatch blocks; intentional Z-zero replacement is allowed only after two explicit acknowledgements. No M3/M4/G28/G53/G92, auto-home, auto-zero, or source fallback is introduced.
- Guarded Production Resume verification is complete: 22 Vitest files / 182 tests, all requested syntax checks, `git diff --check`, and DEV MOCK UI inspection pass. Three tiers and checklist/hold gates render correctly with no console errors. No Production Resume movement was executed and this feature adds no firmware changes.
- README/current-task terminology now reflects the implemented guarded foundation while retaining durable firmware-owned and power-loss resume as future work.
- Floating joystick status is now a fixed one-line row with ellipsis and full-text tooltip. This prevents changing jog status content from moving the joystick vertically. UI-only; upload `www/style.css` and `www/machine-bar.js`.
- Aircut/Toolless stutter root cause is confirmed: browser stop-and-wait `/api/cmd` per flattened arc chord. Implementation direction is a firmware-owned, allowlist-validated temporary motion-file stream under `/jobs/generated`, retaining existing job priority controls and native G2/G3 commands.
- Firmware `0.5.2-motion-stream` now has the validated `/api/test-motion/start` stream entry point. It reuses the existing SD/UART job runner and priority controls, but skips normal job start/G92 preamble. Files are allowlist-checked before and during streaming; Aircut Z must remain exactly at Safe Z.
- Toolless/Aircut generators now emit native G2/G3 I/J arcs through the shared ToolpathModel. This substantially reduces command counts and preserves Marlin's continuous arc planner behavior.
- Preview UI now uses one upload + one start request for Aircut/Toolless, then observes existing job telemetry. Temporary files are `/jobs/generated/<active-name>.aircut.gc` or `.toolless.gc`. Per-command browser HTTP loops are removed.
- DEV MOCK implements the same `/api/test-motion/start` contract and rejects forbidden commands or Aircut Z values that differ from Safe Z.
- Tests now cover native G2/G3 preservation and both firmware/mock rejection paths for forbidden commands and Aircut Z descent.
- Firmware `0.5.2-motion-stream` builds successfully at 15.5% RAM and 51.1% flash. This change requires one WebOTA/wired firmware update before the new SD UI can start test-motion streams.
- Test-motion validation rejects malformed numeric words as well as forbidden command letters. UI requests one immediate status snapshot after start, then uses normal delta/fallback telemetry.
- README, architecture, protocol, and safety-testing docs now cover the new firmware-owned test-motion transport. Flash firmware `0.5.2-motion-stream`, then upload the matching SD UI before testing.
- The two full-suite failures were stale source-text assertions from the previous travel-speed implementation; expectations now cover the native-arc path and current firmware version.
- Mock HTTP integration now exercises the same upload/start/status sequence used by the browser and confirms native G2 reaches the mock Marlin runner.
- Final test-motion verification: 22 files / 186 tests pass, syntax and diff checks pass, and `0.5.2-motion-stream` builds at 15.5% RAM / 51.1% flash. Hardware testing remains: flash firmware, upload matching UI, test Aircut with router off, then Toolless with no cutter.
- Saved work-zero restoration foundation now derives machine coordinates from M114 counts and M503/M92 steps-per-mm, stores the reference in zero history, and records restore attempts without replacing the interrupted run's zero ID.
- Firmware `0.5.3-zero-restore` adds idle-only `/api/work-zero/restore`: Safe machine-Z first, machine-coordinate XY, then G92 X0 Y0. Z zero is intentionally untouched. This explicit endpoint is the only restore path allowed to use G53; recovery/generated streams still forbid it.
- Recovery UI now has a visible Saved Work Zero block; users do not need to search Zero History to find the restore action.
- Restore UI supports old jobs with saved counts and new jobs with machineReference. It uses one confirmation after deriving the exact target, then automatically marks the interrupted run's zero active and refreshes Recovery. M92 mismatch or untrusted/unhomed position blocks before motion.
- Saved XY restore requires `fullHoming`, not merely a single-axis home. Home All emits this trust automatically; the existing explicit operator trust button now means all axes were homed in this powered session.
- DEV MOCK now provides M92/count-based machine references and the guarded restore endpoint, so the complete workflow can be tested without hardware.
- Restore regression tests cover calculation, identity/audit, command ordering, forbidden auto-home/Z-zero behavior, and mock physical position outcome.
- Zero History exposes saved machine XY and restore count for user-visible auditability.
- Protocol/recovery/metadata/safety docs now describe saved XY restoration and why G53 is permitted only inside the bounded firmware endpoint.
## 2026-07-03 - Saved work-zero restore verification

- Two stale tests were aligned with the new restore contract: full-machine homing is required for automatic XY restoration, and Go To Work Zero assertions inspect only that endpoint.
- Next: run the complete UI/mock test suite, syntax checks, diff checks, and a PlatformIO firmware build.
## 2026-07-03 - Saved work-zero restore ready for device testing

- Firmware `0.5.3-zero-restore` builds successfully and exposes guarded `POST /api/work-zero/restore`.
- The Recovery panel restores the interrupted run's exact saved XY zero after full homing, using recorded M114 counts and current M503/M92 calibration.
- Restore moves at machine safe Z, does not restore Z automatically, and reuses the same zero-history identity with an audit entry.
- Verification: 22 test files / 190 tests pass; PlatformIO build uses 15.5% RAM and 51.3% flash.
- Device test: remove cutter or keep spindle/router off, Home All, restore saved XY, verify physical position, then set/review Z separately.
## 2026-07-03 - Production Resume firmware stream foundation

- New endpoint: `POST /api/recovery/production/start`.
- It starts only a validated `/jobs/generated/*.production-resume.gc` file whose provenance matches the prepared Production Resume event in the job JSON.
- Phase 2 will continue in firmware if the browser disconnects; UI wiring, tests, documentation, and device build remain to be completed.
## 2026-07-03 - Production Resume Phase 2 UI ownership transfer

- Holding `Resume Cutting` now saves the manual-router checkpoint, uploads `/jobs/generated/*.production-resume.gc`, and calls `/api/recovery/production/start` once.
- The ESP32 owns all subsequent command pacing; browser loss no longer stops Phase 2.
- UI and DEV MOCK are wired. Focused tests, full regression tests, documentation, and firmware build remain.
## 2026-07-03 - Production Resume documentation complete

- README, protocol, recovery, job metadata, mobile flow, safety test procedure, and current task now describe firmware-owned Phase 2 accurately.
- Remaining hardening is power-loss recovery, durable on-device recovery history, modal reconstruction, and lead-in strategy.
## 2026-07-03 - Production Resume test cleanup

- The only full-suite failure was an expected firmware version string from the previous zero-restore release; it is now aligned with `0.5.4-production-resume-stream`.
- Full suite and PlatformIO build still need their final rerun.
## 2026-07-03 - Production Resume authorization hardening

- Firmware start now requires a one-shot whole-file authorization proof matching event ID, interrupted run ID, activeRun path/mode/fingerprint, and generated stream path.
- This keeps long-lived job JSON files usable after their history grows beyond 16 KiB.
## 2026-07-03 - Production Resume Phase 2 ready for no-cutter device test

- Firmware binary: `.pio-build/esp32cam/firmware.bin` (`0.5.4-production-resume-stream`).
- Verification: 22 files / 192 tests; PlatformIO 15.5% RAM, 51.7% flash.
- First hardware trial must use no cutter/router output: prepare Phase 1, confirm router checkpoint without starting a tool, hold Phase 2, then deliberately disconnect WiFi and confirm firmware continues while reconnect restores status.
- Real cutting remains operator-supervised; power-loss recovery and durable firmware-side history are still future work.
## 2026-07-04 - Streaming/preview separation rule added

- Normal job execution remains firmware-owned and line-streamed from SD.
- Preview warns at 4 MiB and transform warns at 2 MiB; both are soft browser warnings and do not block original-file execution.
- Next: add audit tests/documentation and run the full suite.
## 2026-07-04 - Streaming/preview audit ready for verification

- Firmware normal job execution complies: SD `File`, one line up to 180 characters, one Marlin command in flight.
- Preview/transform warnings are browser-only soft thresholds and preserve `activeRun.path` and normal execution eligibility.
- Added focused source-contract tests; full test suite and syntax checks remain to run.
## 2026-07-04 - Streaming/preview policy verification complete

- Verification: 23 files / 195 tests.
- Normal execution: compliant, one bounded 180-character line in ESP32 RAM and one Marlin command in flight.
- Preview/transform: browser still loads the file for visualization by design; 2 MiB transform and 4 MiB preview warnings are explicit and non-blocking.
- SD UI upload for this step: `/www/preview.html` and `/www/preview.js`. No firmware upload is required solely for these rules.
## 2026-07-04 - Workbench visual cleanup

- Preview topbar no longer duplicates the left Tools handle.
- Normal blue actions now share one translucent treatment across global, preview-tab, readiness-tab, and primary-action styles.
- UI-only change; no firmware upload is required.
## 2026-07-04 - Workbench visual regression guard

- The test suite now prevents the removed topbar Tools duplicate and opaque blue button styling from returning unnoticed.
- Full regression suite remains to run.
## 2026-07-04 - Workbench visual cleanup ready for SD upload

- Upload `/www/preview.html`, `/www/preview.css`, and `/www/style.css`.
- Expected result: only the left edge Tools handle remains, and ordinary blue buttons consistently reveal the work-area graphics beneath them.
- Verification: 23 files / 196 tests. No firmware upload required.
## 2026-07-04 - Machine profile firmware foundation

- Firmware now discovers M115 once after boot without blocking the HTTP loop, preserves cached info across boots, and exposes machine profile APIs.
- Editable machine groups are restricted to M92/M203/M201/M204; persistence is a separate explicit M500 endpoint.
- UI, mock support, tests, docs, and build remain.
## 2026-07-04 - Machine Configuration UI wired

- Settings now separates cached hardware discovery, live editable RAM values, and explicit EEPROM persistence.
- New SD UI dependency: `/www/lib/machine-config.js`.
- DEV MOCK, tests, documentation, and firmware build remain.
## 2026-07-04 - Machine profile compile cleanup

- Early PlatformIO build found declaration-order issues and misplaced M5 discovery handling; both are corrected.
- Rebuild is required after mock/test integration.
## 2026-07-04 - Machine Configuration mock ready

- Hardware Info, editable RAM settings, software endstops, and M500 can now be tested at the local DEV MOCK address without hardware.
- Tests and docs remain.
## 2026-07-04 - Machine area is now active configuration

- A valid cached M115 `area.full` drives Preview and guarded firmware restore/resume bounds.
- If discovery is missing or invalid, defaults remain X 0..1625, Y 0..5800, with the existing Z fallback.
## 2026-07-04 - Machine Configuration tests added

- New test file: `test/ui/machine-config.test.mjs`.
- Mock tests now exercise the complete Settings API flow. Focused/full test runs and documentation remain.
## 2026-07-04 - Machine Configuration documentation complete

- README, architecture, protocol, and safety-testing now distinguish discovery, temporary RAM changes, and EEPROM persistence.
- Focused tests pass; full regression and final PlatformIO build remain.
## 2026-07-04 - Machine profile regression cleanup

- Production Resume tests now require cached/fallback machine profile bounds instead of duplicated hardcoded constants.
- Final full test/build rerun remains.
## 2026-07-04 - Machine Configuration ready for device test

- Firmware binary: `.pio-build/esp32cam/firmware.bin` (`0.5.5-machine-profile`).
- SD UI: `/www/index.html`, `/www/app.js`, `/www/style.css`, `/www/preview.js`, `/www/lib/machine-config.js`.
- First test: flash firmware, upload UI, wait for idle M115 discovery, open Settings, verify 1625×5800×70 and capabilities, read M503/M211, then test a reversible harmless setting before using M500.
- Verification: 24 files / 201 tests; PlatformIO 15.6% RAM, 52.9% flash.
## 2026-07-04 - Cutting jerk root cause and required firmware update

- Root cause: framework WebServer error logging contaminated UART0, which is also the Marlin link.
- Evidence exists in the stopped KAK job history as `Unknown command` lines containing
  `[E][WebServer.cpp:638]`; a G2/G3 line was merged into one of those messages.
- Fix: firmware builds with `CORE_DEBUG_LEVEL=0`; SD rescue diagnostics no longer use Serial.
- A new firmware build/flash is required. No SD `/www` upload is needed for this fix.
- Verified artifact: `.pio-build/esp32cam/firmware.bin`; 24 test files / 202 tests pass.
- First real-machine verification must use router/spindle off and exercise missing HTTP routes
  during harmless motion; Marlin must receive no `[E][WebServer.cpp...]` text.
## 2026-07-04 - Forced SD file downloads

- `/api/download?path=/gcode/KAK.gc` now forces an attachment named `KAK.gc`.
- This is a firmware endpoint change; rebuild and upload firmware. No `/www` file changed.
- Verified binary: `.pio-build/esp32cam/firmware.bin`; 24 test files / 203 tests pass.
## 2026-07-04 - Maintenance header layout

- Upload new firmware and `/www/style.css` to fix the `/update` header overlap.
- `/wifi` receives the same preventive layout correction.
- Verified binary: `.pio-build/esp32cam/firmware.bin`; 24 test files / 204 tests pass.
## 2026-07-04 - Mobile button press behavior

- Upload `/www/style.css`; long-pressing Run or other buttons no longer opens text selection.
- Joystick and hold controls retain their more specific `touch-action: none` behavior.
- UI-only change: no firmware build or flash is required.
## 2026-07-04 - Work-zero capture correction

- Upload `/www/preview.js`; no firmware flash is required.
- Real-machine retest: home, jog away, use Capture + Set Work Zero, and confirm the status bar and
  After G92 capture both report X/Y/Z approximately zero before dry run or arming.
- Then jog or dry-run away from zero and start: the Run panel must show `use active work zero` and
  must not apply another G92 at the moved position.
- UI-only fix; no firmware flash is required.
## 2026-07-04 - Bounding Box return position

- Upload `/www/preview.js`; no firmware flash is required.
- First test must use the router off: start above material, run trace, and verify final M114 matches
  the captured starting X/Y/Z within normal motion tolerance.
- UI-only change; firmware remains unchanged.
## 2026-07-04 - Zero-state runtime crash fixed

- Upload `/www/preview.js`; no firmware flash is required.
- Regression addressed: `Cannot set properties of undefined (setting 'capturedAt')` on partial jobs.
- Firmware remains unchanged.
## 2026-07-04 - Large job metadata arming fix

- The supplied ex1 job is correctly ARMED, but its arm object occurs after byte 8192.
- Firmware update is required; UI files do not need another upload for this specific fix.
- Verified binary: `.pio-build/esp32cam/firmware.bin`.
## 2026-07-04 - Motion telemetry implementation

- Firmware and SD UI both changed. Required UI files: `/www/telemetry.js`, `/www/preview.js`, and
  `/www/lib/workbench-ui.js`.
- Device test must verify M154 output for both streamed motion and the machine's physical joystick.
- Prediction-error correction is explicitly not implemented.
- Do not flash this iteration until `pio run` is rerun successfully; the prior attempt was blocked
  before compilation by the tool execution quota, not by a compiler error.
# Handoff - Automatic cut-bounds placement (2026-07-04)

- UI-only behavior: no firmware change was required for this placement feature.
- Placement now uses `cutBounds`; `rawTravelBounds` no longer controls the origin.
- `autoShiftToWorkZero` becomes true only for an unrotated cut that is outside the discovered work area and still fits by width/height.
- Auto-shifted placement requires a generated `/jobs/generated/*.run.gc`; an in-bounds 0-degree source continues using the original G-code.
- Rotated jobs continue to normalize their cut lower-left to work zero and use a generated run.
- Full generated travel bounds are still checked and may warn/block independently of the cut anchor.
- Upload to SD `/www`: `preview.js`, `lib/toolpath-transform.js`, and `lib/job-active-run.js`.

## 2026-07-05 - Authoritative machine/work coordinate frames

- Firmware `0.5.6-coordinate-frame` now owns the machine frame, homing epoch, and saved work-zero machine reference.
- Normal Start Job accepts only `use_active_work_zero`; it verifies the armed zero identity and never sends `G92`.
- Home All establishes the machine frame. Setting work zero uses the dedicated firmware endpoint and saves its machine-space reference into the job JSON.
- Old job JSON without a matching machine reference and homing epoch is intentionally blocked. Home All, set work zero, save, and arm again.
- Firmware artifact: `.pio-build/esp32cam/firmware.bin`.
- Upload to SD `/www`: `preview.html`, `preview.js`, `machine-bar.js`, `lib/workbench-ui.js`, and `lib/job-history.js`.
- First hardware test must use router/spindle off and no cutter: Home All, jog to a visible X/Y offset, set work zero, run Bounding Box, arm, and start. The job must remain at that work zero and Start must not issue another `G92`.
- Verification: 24 test files / 217 tests; PlatformIO build succeeded at 15.8% RAM and 51.9% flash.

## 2026-07-05 - Async Start transport

- Live diagnosis found valid job/arm/zero metadata but `Failed to fetch` during normal Start;
  device WiFi was weak (`-82 dBm`) and the HTTP handler synchronously waited through the complete
  Marlin preamble.
- Firmware `0.5.7-async-start` returns `PREPARING` immediately, then transitions to `RUNNING` only
  after every queued preamble command is acknowledged.
- Upload firmware and `/www/preview.js`. Existing job and generated G-code files do not need
  regeneration for this fix.
- Verified artifact: `.pio-build/esp32cam/firmware.bin`; 24 test files / 218 tests passed;
  PlatformIO used 15.8% RAM and 52.0% flash.
- First device retest must use router/spindle off: clear the prior failed test-motion state with
  Stop if needed, start the armed job, and verify the UI transitions `PREPARING` to `RUNNING`
  without `Failed to fetch`.

## 2026-07-05 - Live cutting position

- Firmware artifact: `.pio-build/esp32cam/firmware.bin` (`0.5.8-live-position`).
- Upload SD UI files: `/www/preview.js` and `/www/lib/preview-data-adapter.js`.
- `telemetry.js` and `machine-bar.js` on the live device already matched the repository and do not
  need another upload for this fix.
- First test should use router/spindle off: start a short arc job and verify the canvas marker moves
  continuously at the parsed segment feed while the top bar receives approximately one
  authoritative Marlin position update per second. Repeat once with WebSocket unavailable to verify
  HTTP status fallback also animates instead of jumping.
- Verification: 24 test files / 220 tests; PlatformIO 15.8% RAM and 52.0% flash.

## 2026-07-05 - False OFFLINE regression

- Firmware `0.5.8-live-position` emitted malformed `/api/job/status` JSON due to one extra quote
  between `machinePosition` and `uptimeMs`; UI consequently stayed OFFLINE.
- Flash `.pio-build/esp32cam/firmware.bin` (`0.5.9-json-status`). No additional UI file changed for
  this JSON-only correction; the preceding live-animation UI uploads are still required.
- Verification: 24 test files / 221 tests; PlatformIO 15.8% RAM and 52.0% flash.

## 2026-07-05 - WebSocket execution isolation

- Flash `.pio-build/esp32cam/firmware.bin` (`0.6.0-stream-isolation`).
- Upload `/www/telemetry.js`, `/www/preview.js`, `/www/lib/preview-data-adapter.js`, and
  `/www/lib/workbench-controller.js`.
- WebSocket remains the primary UI transport, but all network delivery now runs in a separate
  FreeRTOS task behind a bounded zero-wait queue. Browser sleep/WiFi loss may drop UI frames but must
  not delay Marlin streaming.
- Layers now persist in browser localStorage.
- First hardware test: router off, short job, then lock the phone or disable phone WiFi for at least
  30 seconds. The machine must continue without 15-20 second gaps; reopening the UI must restore a
  current snapshot.
- Verification: 24 test files / 223 tests; PlatformIO 15.8% RAM and 52.0% flash.

## 2026-07-05 - Documentation refresh handoff

- `README.md` now describes the current workbench, generated active-run validation, machine/work
  coordinate ownership, guarded workflow, SD streaming, and isolated WebSocket telemetry.
- The README gallery uses the July 5 screenshots in `screenshots/`; all June 19 screenshots were
  removed because they represented an obsolete UI.
- No firmware or SD `/www` upload is required for this documentation-only change.

## 2026-07-06 - Device identity loading handoff

- Firmware now has the SD -> NVS -> defaults identity selection layer. The SD parser is bounded to
  4096 bytes and accepts the documented minimal `device.hostname` / `device.friendlyName` object.
- mDNS startup, `/api/device`, tests, and final documentation remain to be completed in this task.

## 2026-07-06 - Local discovery handoff

- mDNS and `/api/device` are now implemented. Default discovery URL is `http://cnc.local`; a
  sanitized configured hostname produces the equivalent `http://<hostname>.local` URL.
- HTTP and `_esp32cnc._tcp` services advertise on port 80. Verification and protocol/config docs
  remain before hardware upload.

## 2026-07-06 - Device discovery verification handoff

- Device configuration and API behavior are documented in `docs/device-config.md` and
  `docs/protocol.md`; README now leads users to `http://cnc.local` first.
- Focused regression coverage is present in `test/firmware/device-discovery.test.mjs`.
- Unit tests and PlatformIO build are the remaining acceptance checks.

## 2026-07-06 - Device discovery ready for hardware test

- Verification passed: 25 test files / 228 tests; PlatformIO uses 16.4% RAM and 53.7% flash.
- Flash `.pio-build/esp32cam/firmware.bin`, then verify `http://cnc.local/api/device` with no SD
  config. Next test a preferred SD config, malformed JSON fallback, and SD removal after NVS cache.
- This feature requires firmware upload; no `/www` files changed.

## 2026-07-06 - BLE discovery implementation handoff

- BLE is an optional, non-connectable human-readable advertisement only; it is never a control
  transport. Startup occurs last and is skipped when disabled, name advertising is disabled, or
  free heap is below 70 KB.
- `/api/device` now includes configured BLE state, selected name, and whether advertising started.
- Documentation, regression assertions, full tests, and a new PlatformIO memory check remain.

## 2026-07-06 - BLE discovery verification handoff

- Documentation and focused regression assertions now cover the BLE configuration, name priority,
  API state, compile-time disable path, and WiFi-first startup contract.
- Full tests and PlatformIO build remain; watch RAM/flash growth because classic ESP32 BLE is
  intentionally enabled only when memory permits.

- The initial Bluedroid build reached 92.3% flash and was not accepted. Implementation now uses
  NimBLE-Arduino; rerun tests and build to confirm the reduced final footprint.

## 2026-07-06 - BLE discovery ready for hardware test

- Verification passed: 25 test files / 230 tests; NimBLE build uses 19.4% RAM and 66.6% flash.
- Flash `.pio-build/esp32cam/firmware.bin`, then check a phone BLE scanner for `CNC cnc.local` in
  STA mode and `CNC 192.168.4.1` in setup AP mode. Confirm `/api/device` reports `started:true`.
- Repeat once with `bluetooth.enabled:false`; WiFi, mDNS, and HTTP must remain unchanged.

## 2026-07-06 - Device Settings API handoff

- Firmware persistence and restart endpoints are implemented. PATCH saves NVS first, reports SD
  write status separately, and never changes the live hostname before restart.
- Both identity changes and restart are firmware-blocked during active/paused cutting. The SD UI,
  API tests, documentation, and full verification remain.

## 2026-07-06 - Machine Identity UI handoff

- Settings now exposes the full device identity workflow and clearly distinguishes current address
  from the address available after restart. Active/paused states disable editing and restart in UI,
  with firmware checks remaining authoritative.
- Upload requirements will include firmware plus `/www/index.html`, `/www/app.js`,
  `/www/style.css`, and `/www/lib/device-settings.js` after verification.

## 2026-07-06 - Device Settings verification handoff

- Firmware, SD UI, mock server, tests, and docs now cover the complete identity workflow.
- Verification is complete: JavaScript syntax checks, 26 test files / 237 tests, and PlatformIO
  build all pass. Final footprint is 19.4% RAM and 66.8% flash.
- Hardware acceptance remains: flash `0.6.3-device-settings`, change the identity while idle,
  restart, then confirm mDNS, BLE name, NVS fallback, and `/esp32-cnc/config.json` on the device.

## 2026-07-06 - Stream ACK guard handoff

- Safe-Z/M400 preparation no longer shares the too-short 1500 ms request timeout.
- Streaming never retries an unacknowledged motion automatically. Marlin `busy:` extends the ACK
  deadline; silence becomes an explicit ERROR naming the uncertain command instead of an endless
  stationary RUNNING state.

## 2026-07-06 - Animation gap recovery handoff

- Missing sequence numbers inside compact motion telemetry are expanded from the already parsed
  active-run preview. This specifically addresses straight-line jumping without increasing device
  communication load; arc interpolation remains unchanged.

## 2026-07-06 - Stream/animation hardware handoff

- Flash `.pio-build/esp32cam/firmware.bin` (`0.6.4-stream-ack-guard`) and upload the changed SD UI
  files before testing.
- First test with router/cutter off: start from Z below Safe Z, verify preparation survives the lift,
  then run a straight-heavy file and confirm continuous browser animation.
- If streaming enters ERROR, capture `/api/job/status` and `/api/marlin/log` before rebooting; the
  new error names the unacknowledged command and deliberately does not replay it.

## 2026-07-06 - Home-frame recovery handoff

- Old zero history remains for audit, but entries without `homingSessionId` are legacy. After the
  firmware update: Home All, explicitly restore the interrupted XY zero or set a new work zero,
  then set/review Z zero and re-arm.
- Recovery remains blocked between Home All and explicit zero restore, even when the interrupted
  run and selected zero ID match. This prevents work-coordinate moves from using home as work zero.
- Recovery bounds now operate in physical machine space. For example work Z -32 with a machine-Z
  work origin at 35.7 is checked as machine Z 3.7, not rejected merely for being negative.
- Hardware validation must confirm Count/M92-based machine coordinates after Home All, jog, G92,
  another jog, and saved-zero restore before any cutter-on recovery test.
- Verification passes: 26 test files / 241 tests; PlatformIO uses 19.4% RAM and 67.1% flash.

## 2026-07-07 - PNG thumbnail foundation handoff

- Upload thumbnail target is fixed at 128x128 PNG under `/jobs/thumbs`; existing job JSON fields
  are preserved when upload-time preview metadata is refreshed.
- Firmware remains unchanged; browser upload wiring and verification continue next.

## 2026-07-07 - PNG thumbnail upload handoff

- Upload-time sidecars use `/jobs/thumbs/<original-name>.png` and `/jobs/<original-name>.job.json`.
- A sidecar failure is reported after the original file upload; the CNC file remains available and
  can be selected/uploaded again to regenerate metadata.
- Regression coverage rejects reintroduction of SVG thumbnail generation in either upload surface.
- Verification passes at 27 test files / 244 tests; deploy SD UI files only, with no firmware flash.

## 2026-07-07 - PNG thumbnail display fix handoff

- Job metadata continues to store the SD path `/jobs/thumbs/*.png`; UI rendering converts it to
  `/api/download?path=...` because only `/www` is served as static SD content.
- Deploy updated `/www/app.js` and `/www/files.js`; firmware remains unchanged.
- Verification passes at 27 test files / 245 tests.

## 2026-07-07 - Recovery sleep/animation fix handoff

- Hiding or locking the browser no longer issues a job control request. ESP32-owned recovery and
  normal streams continue while WebSocket telemetry is disconnected; reconnect only resumes UI.
- Production Resume animation has its own command-number model seeded from the resume position.
- Firmware remains unchanged; deploy `/www/preview.js` and `/www/lib/toolpath-model.js`.
- Verification passes at 27 test files / 248 tests.

## 2026-07-08 - Smooth jog handoff

- Firmware `0.6.6-smooth-jog` owns a 50 ms velocity-jog loop with three-tick bounded lookahead;
  browser `/api/jog/update` timing no longer directly schedules Marlin movement.
- Every jog session verifies `G91`, sends one movement command per tick, tracks ACKs, and restores
  `G90` for normal stop, deadman stop, or ACK failure. Firmware flash is required.
- Verification passes at 27 test files / 250 tests; PlatformIO build uses 19.4% RAM and 67.2% flash.

## 2026-07-08 - Zero / Origin UI handoff

- Setup now presents only trusted Home-relative zero coordinates plus Set Work Zero, X, Y, Z, and
  History. Job metadata loads and saves automatically.
- History is operator-oriented and modal; diagnostics retain all legacy/raw metadata without
  dominating setup.
- Firmware `0.6.7-zero-origin` adds optional `{axes:"x|y|xyz"}` to `/api/work-zero/set`, so a
  firmware flash and updated Preview SD UI are both required.
- Verification passes at 28 test files / 255 tests and mobile 390x844 mock rendering. PlatformIO
  build uses 19.4% RAM and 67.2% flash.

## 2026-07-08 - Animation/recovery correction handoff

- Reopening a sleeping browser skips stale motion deltas and catches up to the current streamed
  command; animation backlog is capped at about one second.
- Recovery zero restore uses saved absolute Home-relative XYZ, with counts/M92 only as a legacy
  fallback. The guarded firmware sequence is M5, Safe machine Z, machine XY, optional saved machine
  Z, selected G92 axes, then M114; Home All and idle state are mandatory.
- Zero History entries expose `Restore & Go`; work-zero entries activate XYZ and Z-zero entries
  activate only Z after moving through Safe Z. Feed Override belongs to Run, not Zero/Setup.
- Firmware version is `0.6.8-zero-restore` and must be flashed for the expanded restore contract.
- Verification passes at 28 test files / 257 tests. PlatformIO build passes at 19.4% RAM and
  67.3% flash. Upload `www/preview.html`, `www/preview.js`, `www/preview.css`,
  `www/lib/job-history.js`, and `www/lib/workbench-controller.js` to SD `/www`; then install the
  new firmware once by WebOTA or wire.

## 2026-07-10 - Smooth motion handoff

- Firmware `0.6.9-smooth-motion` emits 25 ms G1 jog vectors with six-command bounded lookahead;
  deadman stop, ACK timeout, M410/M5, and G90 restoration are unchanged.
- Preview animation no longer treats valid planned duration above one second as stale. It still
  drops telemetry whose firmware timestamp is already stale and resynchronizes after browser sleep.
- Hardware acceptance should compare joystick motion at low/default/high XY speed with the cutter
  off, then run a file containing a single multi-second straight and confirm continuous animation.
- Deployments require the new firmware plus `www/preview.js`; verification is pending.
- Focused tests pass 56/56. The first full regression had only two stale firmware-version
  assertions (262/264 passed); those assertions are updated and final rerun/build are pending.
- Final regression passes 28 files / 264 tests. PlatformIO builds successfully at 19.4% RAM and
  67.3% flash; the verified image is `.pio-build/esp32cam/firmware.bin`.

## 2026-07-10 - Root SD update handoff

- The simple operator path is now: copy a PlatformIO image to SD root as `/firmware.bin`, insert
  the card, and reboot. No marker file is required.
- After a successful install the device renames it to `/firmware.done.bin`; update diagnostics
  remain in `/logs/update.log`.
- The older marker-based `/firmware/update.bin` rescue path remains backward compatible and has
  priority if both forms are present. Firmware/build verification is pending.
- Documentation now presents root `/firmware.bin` as the primary SD update method and retains the
  marker-based flow as a backward-compatible recovery option.
- Verification passes 28 files / 265 tests. PlatformIO builds at 19.4% RAM and 67.3% flash; the
  verified bootstrap image is `.pio-build/esp32cam/firmware.bin`.
- Existing devices must install `0.6.10-root-sd-update` once through WebOTA or the older
  `/firmware/update.bin` plus `/firmware/INSTALL.NOW` flow. Marker-free root updates work after that.

## 2026-07-10 - Simplified cutting UI handoff

- The readiness drawer now exposes Checks, Recovery, and Start Cutting; Arm remains internal only.
- Start Cutting has one concise three-item final check and keeps Hold-to-Start as the deliberate
  motion boundary. Feed and transport details are collapsed under advanced sections.
- Zero / Origin now has a Home Machine action. Automatic arm and homing wiring/tests remain.
- Readiness is progressive: it shows one contextual next action, including Home Machine before zero
  setup, while full check metadata stays collapsed.
- Holding Start now persists the internal arm snapshot from the final three checks immediately
  before calling the existing firmware-guarded start endpoint. Wiring is complete; tests remain.
- Dashboard and shared next-action logic now say Review & Start Cut instead of exposing Arm Job.
- Dedicated tests cover the three-check final review, removal of the physical-X0 prerequisite,
  automatic arm persistence, and guarded Home Machine routing. Verification remains.
- Final verification passes 28 test files / 267 tests plus JavaScript syntax and diff checks.
- Browser-based localhost rendering was blocked by the in-app browser policy, so the final mobile
  visual acceptance should be done on-device after deploying the updated SD UI files.

## 2026-07-10 - Workflow v3 foundation handoff

- `www/lib/job-workflow.js` defines the new schema-3 four-gate workflow; no legacy migration path
  is planned.
- Physical verification is now modeled as exactly one current Bounds/Aircut/Skipped decision whose
  identity includes run path/fingerprint, transform, and work-zero token.
- Manual-frame decisions expire when the firmware boot-session changes. Firmware exposure of that
  boot session and preview integration are next.
- Preview/dashboard loading now rejects non-v3 setup metadata, and upload metadata creation emits
  schema 3 directly. Existing SD Job JSON files must be recreated after deployment.
- Firmware `0.6.11-guided-cut-workflow` adds `/api/machine/manual-frame` with `preserve` and
  `set-zero` modes without inventing homed or absolute machine coordinates.
- Manual starts require `use_manual_work_frame` and the current `bootSessionId`; homed starts retain
  homing-session and absolute work-zero checks. Preview must write
  `startAuthorizationToken: "AUTHORIZED"` immediately before start and clear it afterward.
- Preview integration is complete: `renderReadiness()` is now driven by the central v3 evaluator,
  offers the corrective action at each gate, and uses one-time start authorization rather than Arm.
- The geometry drawer is intentionally separate on the left. All operational preparation and cut
  actions are grouped in the right `Prepare & Cut` drawer, while warning state remains visible on
  the graphical work area.
- Verification passes all 29 test files / 275 tests plus JavaScript syntax and diff checks.
  PlatformIO build and on-device visual acceptance remain because this session could not obtain
  `.platformio` write permission and the in-app browser policy blocks the configured localhost.

## 2026-07-11 file-view handoff

- The deployed `preview.html` must include `<script type="module" src="/preview.js">`; the missing
  module type was the reason every selected G-code returned immediately to Files.
- Copy the updated `preview.html`, `preview.js`, `app.js`, `files.js`, `style.css`,
  `lib/gcode-core.mjs`, and `lib/toolpath-model.js` to `/www` while preserving the `/www/lib`
  directory structure.
- File actions now overlay cards and are available through Shift-click, right-click, or hold.
  Ordinary click/tap opens the file and missing Job JSON v3 is generated during that first open.
- Final verification: 30 test files / 279 tests pass; JavaScript syntax and diff checks pass.
- Bounds verification now goes through `recordPhysicalVerification()`, which canonicalizes the live
  run identity before evidence creation and immediate persistence. Deploy updated `preview.js` and
  `lib/job-workflow.js` together.
- Missing thumbnails are now generated during preview open using `sourceToolpathModel` and the same
  `renderToolpathToCanvas()` engine used by upload previews. Deploy updated `preview.js`; it reuses
  `/www/lib/upload-thumbnail.js` and writes the PNG to `/jobs/thumbs` before saving Job JSON.
- Final regression after thumbnail-on-open integration: 30 files / 280 tests.

## 2026-07-12 recovery and new-file handoff

- Deploy `preview.html`, `preview.js`, `app.js`, `files.js`, and `lib/upload-thumbnail.js` together:
  job sidecar naming changed to full-path-derived hashed names. Old basename-only sidecars are
  intentionally unsupported and will be recreated when a file is opened.
- Opening another file starts with that file's own preparation/history state. Machine-level facts
  such as homing and the live work frame remain intact because they describe the physical machine.
- Recovery remains available only for the exact interrupted run identity. Advanced and diagnostic
  controls are present but collapsed by default; production resume uses the compact checklist from
  `lib/job-recovery.js`.
- Verification: 30 test files / 282 tests. On-device visual and real interrupted-cut acceptance are
  still required before relying on production recovery.
- `app.js` and `files.js` also restore existing PNG cards directly when the new hashed Job JSON has
  not been created yet; this does not restore old preparation or run state.
- Deploy `machine-bar.js` and `style.css` together for the drawer offset and simplified header. The
  offset follows the live machine-bar height, including a temporarily visible Marlin status row.

## 2026-07-13 joystick handoff

- Deploy `machine-bar.js` and `style.css` together. The jog dock now has a free XY center stick,
  eight direction-locked draggable arrows, visible Z+/Z- controls, and a gear-opened slider panel.
- Direction arrows reuse the existing firmware-backed jog start/update/stop heartbeat. Their exact
  axis or diagonal is fixed; only vector magnitude changes as the handle is pulled radially.
- Safe Z remains capped by the existing 70 mm machine limit. No firmware endpoint changed.
- The final mobile layout uses a vertical Z rail and labels the cardinal direction handles X+/X-/Y+/Y-.
- The settings gear has an explicit foreground z-index; keep it above the pad when adjusting dock layout.
- Verification: `npm.cmd test` passed 30 files / 284 tests. Local mock browser hit-testing confirmed
  that the gear itself receives the click and exposes Safe Z, XY max, and Z max sliders.

## 2026-07-13 continuous jog follow-up

- Firmware jog G1 segments now represent 40 ms while being submitted every 25 ms, keeping a
  bounded 15 ms overlap in Marlin's planner without changing the configured feed limit.
- Z is now one centered vertical proportional slider. Pull up/down for Z+/Z-; pull distance controls
  vector magnitude, and pointer release/cancel/loss uses the existing jog stop path.
- The Z handle is visually centered at rest and moves only inside its labelled vertical track.
- Verification: 30 files / 284 tests pass and the ESP32-CAM firmware build succeeds (19.4% RAM,
  67.5% flash). Mock-browser Z+ drag/release returned to IDLE and recentered the handle.

## 2026-07-13 natural jog-stop follow-up

- Firmware now keeps an estimated 40-80 ms motion horizon instead of submitting 40 ms moves every
  25 ms indefinitely. This bounds input lag while keeping the next G1 available to Marlin.
- `/api/jog/stop` accepts `{ "emergency": false }` for natural planner drain without M400/M410;
  missing body or `emergency: true` remains the hard safety-stop path.
- `machine-bar.js` sends natural stop only for pointerup. All ambiguous control-loss events send
  `emergency: true`, preserving the safety boundary.
- Verification: 30 files / 284 tests pass and ESP32-CAM firmware builds at 19.4% RAM / 67.6% flash.

## 2026-07-13 manual Restore Z handoff

- Firmware never restores jog Z on a timer. Safe XY release only sets `zRestoreAvailable` and keeps
  the captured `originalZ` for explicit `POST /api/jog/restore-z`.
- Restore validates idle state and unchanged Safe Z before moving. Emergency stop or Z-axis jog
  invalidates the saved target.
- Deploy `machine-bar.js` and `style.css` with the firmware. The settings panel now exposes a button
  labelled with the pending target (for example `Restore Z 34 mm`); it is disabled when no target is
  safely available and asks for explicit clearance confirmation before the request.
- The mock endpoint mirrors this manual-only flow. Firmware coordinate capture waits for `M400 ok`
  before `M114`, including before the restore safety check.
- Verification: 30 files / 285 tests pass; ESP32-CAM firmware builds at 19.4% RAM / 67.6% flash.
  The inactive Restore Z button was also checked in the local gear-panel layout.

## 2026-07-13 stable jog UI handoff

- Deploy `lib/ui-skins.js` with the jog UI update. Icon application is now idempotent and no longer
  rewrites unchanged button icon markup.
- `machine-bar.js` has separate fast readout renderers; jog acknowledgements no longer invoke the
  full machine-bar render.
- Jog/log/position telemetry uses those fast paths. Stable frame revisions no longer emit repeated
  `cnc-machine-frame` events, and Pause/Resume preserves its existing icon DOM.
- Predicted jog motion updates only the machine-bar and drawer coordinate text, preserving responsive
  feedback without rebuilding controls.
- Verification: 30 files / 285 tests pass, including focused machine-control, telemetry, and skin
  coverage. No firmware rebuild is needed for this UI-only follow-up.

## 2026-07-13 absolute jog target handoff

- Firmware jog status exposes `commandedWorkX/Y/Z` only after an absolute starting position has been
  captured; clients must ignore these fields when `commandedPositionCaptured` is false.
- Both Safe and non-Safe starts obtain the absolute baseline only after Marlin confirms queued motion
  complete and returns a full XYZ `M114` position.
- Jog motion now remains in `G90` and queues absolute `G1` targets. Any hard stop/error invalidates
  the commanded target so a subsequent session must recapture actual Marlin position.
- `/logs/job.log` now records jog heartbeat timeouts, requested emergency stops, and jog errors.
- `machine-bar.js` removed browser-side incremental jog prediction. It renders the firmware's complete
  absolute commanded position when valid, while ordinary position telemetry remains authoritative for
  measured physical position.
- The mock server mirrors the absolute `G1` target/status contract; keep it aligned when jog status is
  extended further.
- During JOGGING/STOPPING with a valid command target, the UI ignores lagging position autoreports to
  avoid visual oscillation. Physical telemetry becomes authoritative again after stop/error.
- Deploy firmware, `machine-bar.js`, and the matching mock/test changes together. Verification passes
  30 files / 285 tests; ESP32-CAM build uses 19.4% RAM / 67.7% flash.

## 2026-07-13 work-zero history safety handoff

- The development mock now enforces the same active-work-zero guard as firmware; its integration test covers both the rejected cold-session path and the accepted active-frame path.
- The accepted mock path uses an explicit machine-coordinate fixture and establishes XYZ zero after homing, so the test does not depend on startup offsets.

- Firmware Go To Work Zero now requires `machineFrame.workZeroValid`. After restart the operator must
  set a new zero or explicitly restore a saved history entry before X0/Y0 movement is accepted.
- `preview.html` places Zero / Origin in Prepare and exposes saved work-zero selection inline; the old
  History dialog remains available for detailed work- and Z-zero history.
- `preview.js` distinguishes saved metadata from the live active frame. Restore remains guarded by
  Home All, Safe-Z machine-coordinate travel, and idle job state, then refreshes history/readiness.
- `machine-bar.js` disables and rejects Go To Work Zero when live `workZeroValid` is false; firmware
  independently enforces the same boundary.
- Dashboard/readiness links no longer target `#setup`. Saved metadata is explicitly labelled saved,
  while activation/restoration happens in Prepare after Home All.
- Verification passed 30 files / 285 tests; ESP32-CAM firmware build uses 19.4% RAM / 67.7% flash.
- Deploy the firmware plus `preview.html`, `preview.js`, `preview.css`, `machine-bar.js`, and `app.js`
  together so the active-frame safety rule and its operator workflow stay aligned.

## 2026-07-14 persistent Home All handoff

- Job Readiness now owns a static Home All button. It remains in the same place after successful
  homing while the gate-specific action advances to Set Work Zero, verification, or start review.
- It dispatches the existing guarded full-homing request and is disabled, not hidden, during active
  job states. Re-homing starts a new homing session, so the saved work zero must then be restored or set.
- Local browser QA confirmed the control is visible in Job Readiness. Full verification passed 30
  files / 285 tests; no firmware change or firmware upload is required for this UI-only update.

## 2026-07-14 Aircut stepdown-collapse handoff

- Aircut no longer repeats an identical XY cutting pass merely because the source repeats it at other
  Z depths. The first geometry pass is retained and later different-Z copies are removed.
- Same-Z repeats are deliberately preserved, as are different contours and final travel/parking moves.
- Generated Aircut remains a bounded browser-side artifact; firmware still validates and streams the
  uploaded test-motion file without loading the production job into RAM.
- Functional tests cover line contours in both traversal directions, intentional same-Z repeats,
  distinct geometry, trailing travel, and repeated native arc passes.
- Browser QA confirmed the module loads and the operator hint describes the one-pass behavior. Full
  verification passed 31 files / 290 tests. This is a web-asset change; no firmware upload is required.

## 2026-07-14 2D / orthographic 3D workspace handoff

- The preview canvas now has a persistent 2D/3D view selector. 2D remains the default for a browser
  with no saved choice; 3D uses a fixed orthographic camera, not a perspective camera.
- `workbench-ui.js` owns the pure world-to-canvas projection. `preview.js` supplies machine-space XY
  and path-relative Z consistently to paths, bounds, recovery overlays, and the live tool marker.
- When live telemetry is explicitly machine-frame data, its Z is rendered relative to the active
  work zero while X/Y stay in homing-table coordinates. Work-coordinate telemetry remains unchanged.
- Switching views resets only camera zoom/pan and retains the current Fit target, layers, job state,
  and all machine state. The choice is stored under `lowrider.workbench.view-mode.v1`.
- This is a web-only change. Browser QA covered both projections, Fit Active/Table, and saved-view
  restoration. JavaScript syntax and diff checks pass; the full suite passes 31 files / 293 tests.

## 2026-07-16 dynamic Safe Z handoff

- Firmware is authoritative for Safe Z. Normal Start, validated test motion, and Go To Work Zero
  call the same validator; the former fixed `0..200` UI/API range is no longer a safety boundary.
- In a homed frame, `machine target Z = workZeroMachineZ + requested work Z`. The target must stay
  inside the Marlin-discovered full Z range and must not be lower than the current work Z for a
  safety lift. Manual/unhomed frames can only use the discovered work range and are exposed as
  `mappedToMachine: false`.
- Installed tool length is represented by the active Z work zero, so it is intentionally not added
  a second time. Tool-change station Z remains an independent G53 target and is checked at settings
  save, M6 park, and M6 return time.
- `/api/machine/frame.safeZ` is the browser contract. Deploy firmware together with `preview.js` and
  `machine-bar.js`; otherwise old browser inputs will not display the narrower live range even though
  firmware will still reject unsafe motion.
- Full verification passes 39 files / 328 tests. ESP32-CAM firmware build uses 19.6% RAM / 70.7%
  flash.

## 2026-07-16 persistent tool-change handoff

- `/logs/active-job.json` now uses checkpoint schema 2. Its nested `toolChange` object contains the
  authoritative M6 phase and all evidence required to understand an interrupted change without the
  original browser session.
- The phase sequence is requested -> optional parking -> waiting for tool -> ready after Z zero ->
  resuming. Firmware persists each critical boundary immediately; ordinary periodic checkpointing
  remains unchanged for streamed progress.
- `nextByteOffset` points after the intercepted M6 command and `nextLineNumber` names the following
  source line. These are recovery evidence only: boot still sends M5, invalidates position, and never
  automatically resumes or completes a tool change.
- Park completion and the captured work-coordinate return position are persisted separately. A
  restart or error therefore cannot imply that parking or return motion completed when it did not.
- `POST /api/job/tool-change/complete` now requires both `{ confirmed: true, routerReady: true }`
  after Z zero. The Preview UI supplies `routerReady` only after the operator checks the new
  router/spindle-state confirmation.
- Deploy firmware, `preview.html`, and `preview.js` together because older UI code does not send the
  new required confirmation field.
- Full verification passes 39 files / 328 tests; firmware build is 19.6% RAM / 70.8% flash.

## 2026-07-16 Pause / Stop / M5 safety handoff

- Pause Safely is intentionally not immediate: firmware closes the stream, sends priority M5, then
  waits on M400 while Marlin completes movement already in its planner. Normal Resume remains valid.
- Stop Now is the abrupt path: firmware sends M5 followed by M410. Once both are acknowledged, the
  current machine/work position, homing frame, and active work zero are invalidated. The next motion
  requires Home All and the existing recovery review; no automatic coordinate restoration occurs.
- `/api/machine/frame` now includes `positionValid`. A false value updates frame trust without
  replacing the last operator-visible coordinate readout with zeroes.
- Output Off (M5) only controls router/spindle output and explicitly does not claim to stop motion.
  If `/api/job/stop` fails, both browser surfaces make only this best-effort M5 attempt and do not
  mark the run stopped or send M400 as a substitute for M410.
- Deploy firmware together with `machine-bar.js`, `preview.html`, and `preview.js`. Full verification
  passes 39 files / 329 tests; firmware build is 19.6% RAM / 70.9% flash.

## 2026-07-16 single-operator lock handoff

- A new or erased device has no operator PIN and rejects all state-changing requests. Connect to the
  device Setup AP at `192.168.4.1`, enter a controller name, and choose a unique 6-12 digit PIN. NVS
  stores only `SHA-256(deviceId + ":" + PIN)`.
- The controller cookie is HttpOnly and SameSite=Strict. Its firmware-side lease expires 45 seconds
  after the last authorized request/heartbeat; sleeping or disconnected browsers therefore do not
  lock out the machine indefinitely. A new client can claim only after release/expiry and still
  needs the PIN.
- All mutating HTTP routes are firmware-guarded. Read-only clients retain health, job status,
  telemetry, file lists/downloads, and preview exploration, but cannot send commands or mutate SD,
  settings, coordinate frames, jobs, jog state, WiFi, or restart state.
- OTA is not enabled merely by owning the controller lease. The Update page requires the PIN again,
  the firmware verifies that job/jog/priority motion is idle, and one upload may begin within the
  two-minute unlock window.
- Deploy firmware and at least `machine-bar.js` plus `style.css` together. An updated UI connected to
  older firmware fails closed as read-only because `/api/operator/status` is absent.
- Automated verification passes 40 files / 334 tests, browser QA passes, and the ESP32-CAM
  PlatformIO build succeeds at 19.6% RAM (64,236 bytes) and 71.3% flash (1,401,681 bytes).

## 2026-07-19 Aurora Glass UI/UX skin handoff

- Implemented the `aurora-glass` theme using glassmorphism design parameters generated via the Cyber-Rage Design Intelligence Engine.
- The skin is defined in `/www/skins/aurora-glass/` containing `skin.json` and `theme.css`.
- Registered `aurora-glass` as an active skin in `/www/lib/ui-skins.js` under the `KNOWN_SKINS` array.
- Included validation assertions in `/test/ui/ui-skins.test.mjs` to check the `skin.json` syntax and icon availability.
- Deploy the new `/www/` resources to the SD card (under `/www/skins/aurora-glass/` and `/www/lib/ui-skins.js`) to make it selectable in the settings/skin selector of the web pendant UI.
- All 42 tests and 350 assertions verify the new skin structure. Build footprint is unchanged.

## 2026-07-23 remembered controller handoff

- Deploy firmware and `www/machine-bar.js` together. The updated claim request includes `browserId`,
  and old firmware does not provide `/api/operator/reconnect`.
- On the first successful claim, the browser keeps a random 256-bit identity under
  `cnc.operator.browserId`. Firmware persists only
  `SHA-256(deviceId + ":browser:" + browserId)` plus the controller display name.
- Opening or refreshing the page stays read-only while status is checked. If that browser identity
  matches the last controller stored by ESP32, reconnect happens silently and a fresh HttpOnly cookie
  is issued; otherwise no dialog appears until the user attempts a machine-changing action.
- Cancel only closes the panel. Release Control intentionally also forgets the browser on both sides,
  so the next controller claim requires the PIN and establishes a new remembered browser.
- DEV MOCK and firmware contract tests cover restart recovery and wrong-browser rejection. Full suite
  passes 42 files / 352 tests; PlatformIO ESP32-CAM build succeeds at 19.7% RAM / 72.1% flash.

## 2026-07-23 Bounds/Aircut and transformed-bounds handoff

- Deploy `www/preview.js`, `www/lib/job-workflow.js`, and
  `www/lib/toolpath-transform.js` together; no firmware update is needed.
- The generated bounds contract now describes commands actually written to the run file. A
  transformed parser `from` coordinate is not counted when the emitted command changes only Z.
- For SD `ex2.gc` at 5°, the corrected placement and generated bounds are both
  X 0..547.68, Y 0..547.68. The old -224.26 mm Y minimum was metadata-only and was never an emitted
  XY target.
- Normal preflight failures are deferred until after the current preparation step, so they cannot
  remove the Bounds Check and Full Aircut choices. Recovery checkpoints are surfaced separately
  from preparation and start authorization.
- Full suite passes 42 files / 354 tests, including a regression with an initial Z-only move before
  the first transformed XY command.

## 2026-07-25 Immediate Stop handoff

- Firmware Stop now preempts queued/active lower-priority control state and transmits priority
  `M410` synchronously in `/api/job/stop`; priority `M5` follows only after the M410 acknowledgement.
- The endpoint still returns without waiting for Stop completion, and the firmware runner owns the
  remaining `STOPPING` to `STOPPED` transition if the browser disconnects.
- The existing machine-frame state is invalidated when M410 is issued. Home All is required to
  restore trusted position before recovery or safety-sensitive motion.
- `stopEmergencyParserDetected` and `stopWarning` are included in job telemetry. When M115 did not
  report `EMERGENCY_PARSER`, Stop remains functional but explicitly warns that immediate interruption
  cannot be guaranteed.
- DEV MOCK and firmware contract tests now cover asynchronous acceptance, `M410` before `M5`, stream
  cancellation, priority failures, ACK/lower-priority preemption, and capability warnings.
- Verification passes: 42 test files / 357 tests, plus an AI-Thinker ESP32-CAM PlatformIO build at
  19.7% RAM (64,412 bytes) and 72.1% flash (1,417,845 bytes).
- Deploy the firmware and updated `www/machine-bar.js` / `www/preview.js` together so displayed Stop
  order and Emergency Parser warnings match the controller behavior.

## 2026-07-25 workflow/history/recovery refactor design handoff

- The implementation boundary is browser metadata and UI normalization; firmware movement behavior
  does not need to change. Firmware already treats `STOPPED`, `COMPLETED`, and `ERROR` as non-active.
- Preserve the existing `activeRun` metadata name for executable-file compatibility, but expose it
  to new logic as the execution target. Use `liveStatus` for physical operation state and
  `lastOutcome` for historical/terminal telemetry.
- Add `recoveries` without replacing `recoveryHistory`: the former is the saved opportunity
  collection, while the latter remains an append-only action/event audit.
- Migration must be deterministic and idempotent by `runId`; older Job JSON remains loadable and no
  fingerprints, generated validation, zero history, run history, or recovery events may be dropped.

## 2026-07-25 live readiness separation handoff

- `buildJobReadiness().run` now exposes `liveStatus`, `lastOutcome`, and `latest`. The old `status`
  key remains as an alias of `liveStatus` for compatibility.
- Do not reintroduce a primary-action branch based on `runHistory`. Recovery/history affordances
  belong in badges and secondary actions.
- Firmware keeps its existing terminal telemetry for diagnostics; browser normalization supplies the
  required idle live-state behavior without changing Stop movement semantics.

## 2026-07-25 multi-recovery metadata handoff

- Job JSON now carries `recoveries` alongside the append-only `recoveryHistory`. Each entry references
  an immutable `runHistory` record and snapshots the execution identity needed for later validation.
- `normalizeRecoveries()` is safe to call repeatedly and derives only missing entries for eligible
  runs with stable ids. It does not remove legacy history or fingerprints.
- `planMotionOnlyRecovery()` accepts `recoveryId` or `runId`; callers should pass the operator's
  explicit selection instead of relying on default newest-eligible selection.
- Closing states (`abandoned`, `marked_finished`, `recovery_completed`) remain auditable in the
  collection but are excluded from active recovery counts.

## 2026-07-25 persistent setup tools handoff

- Readiness has a static setup-tool row. Keep it independent from the dynamic primary recommendation.
- Re-zeroing retains the prior verification decision with `staleReason`/`staleAt`, marks completed
  dry-run modes stale, and clears authorization. This keeps history inspectable and makes immediate
  Bounds/Aircut repetition possible.
- Placement/execution identity invalidation follows the same pattern and continues to enforce
  generated-file identity rather than falling back to source G-code.

## 2026-07-25 recovery collection UI handoff

- The Recovery tab lists every active saved opportunity and passes the selected recovery id into the
  planner. Closing a recovery preserves both its collection entry and original run audit.
- The dashboard shows recovery count separately. Its current-job action no longer branches on
  terminal firmware telemetry or the latest historical run.

## 2026-07-25 durable checkpoint handoff

- Preview startup saves a production firmware checkpoint into the `jobPath` recorded by firmware,
  including when a different job is selected, then acknowledges the checkpoint.
- Upload must remain before acknowledgement. If recorded metadata cannot be written, firmware keeps
  its checkpoint visible as recovery evidence; it does not globally block Start.
- Legacy test-motion checkpoints still require deliberate clearing because they are not recoverable
  production runs.

## 2026-07-25 workflow/recovery documentation handoff

- `docs/job-metadata.md`, `docs/recovery.md`, and `docs/mobile-job-flow.md` now describe the separated
  live/current/history/recovery model and supersede older newest-run/Review-Last-Run behavior.

## 2026-07-25 workflow/history/recovery verification handoff

- Full suite: 42 files / 366 tests passing.
- This refactor is an SD web-asset/metadata change; firmware movement behavior is unchanged.
- Real-machine acceptance should still cover Stop A -> select/run B -> reopen A, stale Bounds after
  re-zero, generated-file-change recovery blocking, and deliberate material/fixture confirmation.

## 2026-07-25 readiness blocker audit handoff

- `buildJobReadiness()` now returns `warnings` separately from `blockingReasons`. Bounding
  Box/Aircut recommendations live in warnings; execution identity and required authorization remain
  blockers.

## 2026-07-26 interrupted-job start behavior handoff

- `recoveryCheckpointRequiresReview` remains useful for checkpoint visibility and artifact locking,
  but no start handler may use it as a global authorization gate.
- Same-source Start is the only place that prompts about an active recovery. Review opens the
  selected recovery, Restart records `recovery-fresh-restart` and starts a unique new run, and
  Cancel changes nothing.
- A recovery owned by Job A must not affect Job B readiness or start. Keep the checkpoint/recovery
  visible until explicit import/acknowledgement, without restoring the removed 409 gate.
- Legacy recovery normalization remains deterministic by stable run id and must stay idempotent.
- Verification at handoff: 42 files / 369 tests, all relevant JavaScript syntax checks,
  `git diff --check`, and an AI-Thinker ESP32-CAM build at 19.7% RAM / 72.1% flash.

## 2026-07-26 project-derived Safe Z handoff

- `www/lib/job-safe-z.js` is the browser source of truth. Keep all project motion workflows on
  `calculateProjectSafeZ()` / `effectiveProjectSafeZ()`; do not derive Safe Z from maximum G-code Z
  or add per-workflow editable copies.
- Persist `projectSafeZ.workpieceHeightMm`, `workZeroReference`, `stockTopWorkZ`,
  `safeZClearanceMm`, and `effectiveSafeZ`. Only clearance is the normal safety control; the
  effective value is always `stockTopWorkZ + safeZClearanceMm`.
- Firmware `loadProjectSafeZ()` deliberately recomputes the value from Job JSON before Start,
  Aircut/Toolless, Production Resume, project Safe Jog, and project Go To Work Zero. Keep physical
  work/machine limit validation separate and reject unreachable values instead of clamping.
- Project Safe Jog converts work Z to `G53` machine Z using the trusted active Work Zero.
  Machine-level Safe Z is a no-project manual fallback only and must not be persisted into a job.
- Safe Z changes stale dependent verification and authorization. Run history stores the original
  geometry/value snapshot; recovery warns when it changed and plans against the current revalidated
  value.
- Legacy migration is deterministic and idempotent: derive clearance from an old absolute Safe Z
  only when stock top is known; otherwise preserve unresolved geometry and require the operator to
  choose the reference.
- Verification at handoff: 43 files / 383 tests, relevant JavaScript syntax checks, `git diff
  --check`, and an AI-Thinker ESP32-CAM build at 19.7% RAM / 72.3% flash. See the focused Git
  commit containing this handoff for the implementation SHA.

## 2026-07-26 Pause/Resume/Stop/M5 safety handoff

- Ordinary Pause must never send M5, M410, Z lift, or park motion. `PAUSED_INTACT` means the cutter
  is still running and direct Resume is valid only until any manual-movement request.
- Realtime `P000/R000` is allowed only after explicit M115 evidence for both realtime reporting and
  Emergency Parser. Unknown capability must stay on the acknowledged command-boundary/M400
  fallback; never infer support from firmware name.
- Realtime Resume must preserve `jobWaitingForOk` and the original response buffer. Boundary Resume
  reopens at `currentByteOffset`, which is the next unsent command after the confirmed boundary.
- Jog and Go To Work Zero call `/api/job/interrupt-for-manual-motion` first. That transition sends
  M410 immediately, writes schema-3 recovery evidence while positions/frame/work zero are still
  available, then invalidates frame trust; M5 follows only after the M410 priority response.
- Tool-change `PAUSED` is intentionally distinct and remains owned by the existing M6 confirmation
  workflow. Generic Resume must not bypass it.
- Standalone M5 has no primary button. Keep it in Advanced Manual only while job, recovery, jog,
  discovery, priority, and automatic motion owners are idle; firmware remains the enforcement
  boundary.
- Verification at handoff: 43 files / 387 tests, `git diff --check`, and AI-Thinker ESP32-CAM build
  at 19.7% RAM / 72.5% flash. Real-machine acceptance should verify both an M115 profile that
  explicitly advertises realtime commands and one that does not.

## 2026-07-27 Preview first-open metadata handoff

- Preview source G-code is the required artifact; hash-based Job JSON is optional persisted
  metadata. Only a missing/unreadable source redirects to Files.
- Treat only HTTP 404 from the canonical sidecar as first-open. Invalid JSON, wrong-source/schema
  metadata, non-404 HTTP failures, and network failures keep the source preview visible, display a
  concise warning, and must not trigger automatic overwrite.
- First-open persistence happens after parsing and includes the source fingerprint and preview
  metadata. The initial create does not overwrite; a 409 reloads and merges a concurrently created
  valid sidecar before retrying.
- Keep Preview on the shared `jobPathForUpload()` resolver so file selection and Preview cannot
  diverge on canonical sidecar identity.
- Focused regression command:
  `npm.cmd test -- --run test/ui/preview-first-open.test.mjs test/ui/upload-thumbnail.test.mjs
  test/ui/job-active-run.test.mjs test/ui/job-workflow.test.mjs` (4 files / 43 tests passing).
- Full verification: `npm.cmd test` passes 44 files / 400 tests; Preview and metadata-loader syntax
  checks and `git diff --check` pass.

## 2026-07-27 Phase 1 Full-Duplex WebSocket Protocol & State Foundation handoff

- Phase 1 WebSocket application protocol specification and foundation implementation is complete:
  - Envelope: `{ "protocolVersion": 1, "type": "...", "seq": N, "ack": M, "bootId": "...", "stateRevision": R }`
  - Sequencing: independent monotonic sequence counters per direction, assigned at transmission.
  - Piggybacked ACKs: `ack` carries highest contiguous sequence received from peer.
  - Boot Identity: ESP boot session ID invalidates browser mirrored state on boot ID changes.
  - Controller Boundary: normalized authoritative state schema (`system`, `connection`, `controller`, `machine`, `job`, `jog`, `control`).
  - Homing Epoch & Capabilities: controller state reports capabilities and `homingEpoch` to abstract controller details away from browser UI.
  - Floating-point tolerance: 0.001 mm threshold on coordinates prevents parser noise from polluting delta broadcasts.
  - Clock Sync: browser sends `utcMs` + `timezoneOffsetMinutes` + `timeZone` in `hello`; firmware sets wall-clock offset without modifying monotonic `millis()` used for timing.
  - FreeRTOS Async Queue: all telemetry broadcasts and idle `sync` heartbeats run asynchronously on Core 0 task `telemetryNetworkTask`; main loop / cutting stream never call socket send directly.
  - Parity & Mock: `dev/mock-server.mjs` supports WebSocket upgrade, zero-dependency framing, hello/snapshot/patch/sync envelope handling, and non-port-80 origins.
- All 45 Vitest test files and 411 unit tests pass (`npm test`).
- Documents `docs/protocol.md` and `docs/architecture.md` are fully updated.
- Temporary Coexistence & Deletion Manifest Checklist recorded in `work/progress.md`.

## 2026-08-14 Phase 3C machine command migration recovery handoff

- The unfinished Phase-3C migration (machine.home / machine.setWorkZero / machine.setZZero over the
  authenticated WS command channel) was recovered and completed on
  `feature/phase1-websocket-transport`. The broken intermediate state is preserved verbatim on
  branch `wip/phase3c-snapshot` (commit d5f7531); do not build from it.
- Architecture as intended: shared `perform*` cores in `src/main.cpp` serve both the WS command
  queue (`processWsCommandQueue`) and the retained operator-protected HTTP wrapper routes. The
  browser sends WS first (`genCommandId` ids, 130 s outcome timeout) and falls back to HTTP only on
  a definite WS rejection; the canonical machine slice confirms every outcome.
- Known pre-existing failures (present on the parent commit 860e65e, deliberately not fixed here):
  `job-checkpoint` marker-ordering regex expects `runJobStartPreamble()` with no arguments,
  `machine-controls` jog-animation audit, and `motion-settings` travel-speed audit. Fix these in a
  separate commit; the latter two may be real regressions from 860e65e rather than stale tests.
- PlatformIO is not installed in this environment; run `pio run -e esp32cam` and `pio test -e
  native` before flashing. Nothing has been flashed.
- git stash@{0} holds a superseded early Phase-3A draft; leave it untouched.

## 2026-08-18 Phase 3C execution-architecture handoff

- Commits 3-5 (cf331b2, 79b5d20, 6daa4c4) implement the agreed execution architecture:
  - src/main.cpp machine-operation engine: `admitMachineOperation` (validation + step list + WS
    binding + OrdinarySync reservation), `processMachineOperation` (one step per loop tick),
    `finalizeMachineOperation` (frame mutations ported verbatim from the old handlers),
    `completeMachineOperation` (single terminal commandResult + comm ownership release), and
    `cancelMachineOperation` (ABORTED_BY_STOP). `runMachineOperationToCompletion` serves the
    legacy synchronous HTTP routes over the same engine — the only remaining long-blocking HTTP
    paths, isolated and documented.
  - `performJobStop` preempts active operations from ANY job state and fires the quickstop; the
    machine-op stop path deliberately transitions jobStatus to Stopping/RecoveryRequired even with
    no job running, because M410 untrusts position.
  - `wsCommandAuthorizationMatchesLocked` refreshes the operator lease on valid WS activity only.
  - telemetry.js `beginCommand()` two-phase API; machine-bar uses 5 s admission / 10 min result
    timeouts; HTTP fallback only on definite admission rejection.
- Mock: machine ops admit synchronously and execute after `config.machineOperationDelayMs`;
  `operatorLeaseMs` configurable; stop cancels pending ops; sequenced machine patches after
  successful machine commands; `pendingMachineOps`/`cancelPendingMachineOps` exposed for tests.
- PlatformIO unavailable here — run `pio run -e esp32cam` and `pio test -e native` before
  flashing; nothing has been flashed.
- Known baseline failures (pre-existing, untouched): job-checkpoint marker regex,
  motion-settings travel-speed audit. The jog-animation audit is CRLF-sensitive on Windows
  checkouts (core.autocrlf); it passes with LF files.
- Not started (deliberately): Job Start migration, realtime Jog transport, touch-plate migration.

## 2026-08-21 Stabilization handoff: build environment and open hardware validation

- Verification tooling (installed OUTSIDE the repository, no repo dependencies added):
  - PlatformIO 6.1.19 in C:/Users/marko/.pio-tooling (venv); invoke via
    `C:/Users/marko/.pio-tooling/Scripts/pio`.
  - MinGW-W64 gcc 16.1.0 (winget WinLibs.POSIX.UCRT) — required on PATH for `pio test -e native`;
    the esp32cam build needs no host compiler.
- Verified state: JS 686/686, native 18/18, esp32cam build SUCCESS
  (RAM 29.6%, Flash 76.8%). PlatformIO compiles clean with no engine warnings.
- OPEN HARDWARE-VALIDATION ITEMS (do not claim completion without device testing):
  1. Whether M410 actually interrupts a Marlin G28 in flight on the SKR Pro/Marlin build in use.
     The firmware sends the quickstop and invalidates the frame; physical interruption depends on
     Marlin's EMERGENCY_PARSER capability and has NOT been tested on hardware.
  2. Cooperative engine timing on the real device: step latency under WiFi/telemetry load, G28 and
     M503 response parsing against real Marlin output, and the M154 autoreport interaction.
  3. Stop/heartbeat responsiveness during a real multi-second homing (loop-tick cadence).
  4. Recovery checkpoint round-trip across an actual power loss during a job (writes every 2 s /
     4 KB; SD card behavior on the AI-Thinker module).
  5. Touch plate and OTA paths remain untouched by Phase 3C and are untested in this cycle.
- Not started (deliberately deferred): Job Start migration, realtime Jog transport, touch-plate
  migration, and fixes for the two historical baseline audits' underlying behaviors (the audits
  themselves are fixed and green).

## 2026-08-22 Phase 3D handoff: cooperative WS Job Start

- `job.start` is migrated: shared `admitJobStart` core (src/main.cpp), WS binding via
  `jobStartCommand` + `completeJobStartCommand` (publish-then-clear exactly-once guard), completion
  hooks in finishPrioritySequence (RUNNING), processPriorityCommands (preamble error), setJobError
  (timeout/comm loss), performJobStop (ABORTED_BY_STOP before the quickstop).
- Preview dispatch: `dispatchJobStart()` in www/preview.js — two-phase beginCommand, strict
  admission-only fallback, canonical slice confirmation unchanged.
- Mock: `jobStartDelayMs` config; `validateStartRequest`/`applyStartPreparing`/
  `finishStartPreparation` split in mock-job-runner.mjs; HTTP /api/job/start behavior unchanged.
- Deliberately NOT migrated: Jog, Bounding Box, Aircut, touch plate, saved-zero restore, goto
  zero, recovery movement, Production Resume, toolless resume, tool-change movement.
- Hardware validation still open (unchanged from the 2026-08-21 list): M410-during-G28 behavior,
  on-device preparation timing under load, power-loss checkpoint round-trip. Job Start's
  PREPARING preamble (M5/G21/G90/G54/M220/M400/M114/Safe-Z/M400/travel) executes through the same
  priority-command path as before — no new Marlin sequence — so its hardware risk profile is
  unchanged; only the admission/telemetry wiring moved.

## 2026-08-22 handoff: pendant UI boot freeze (guard MutationObserver loop)

- Symptom: 'mock server hangs' report was a browser-side freeze. The dev mock server was healthy;
  the page main thread spun in a MutationObserver->applyOrdinaryControlGuard->disabled-write
  microtask cascade while the machine was 'blocked' (always before first WS synchronization), so
  the socket open task never ran and the tab eventually crashed. Deterministic since the Phase-3
  machine-bar template (~56 guard-marked controls render at install).
- Fix: guard + setMachineControlDisabled write 'disabled' only on value change
  (www/machine-bar.js). Same-value reflection still queues observer records in Chromium — any
  future DOM-writing code that feeds this observer must stay idempotent; the regression suite
  (test/ui/control-guard-idempotency.test.mjs) enforces it for these two functions.
- Diagnosis artifacts (temporary www/__diag_t*.html pages, WS probe script) were removed; the
  dev mock instance the user left running on port 8097 was NOT touched.
- dev:mock usage note: the server logs nothing while idle; an idle console is normal, not a hang.

## 2026-08-22 handoff: preview bounce on file open

- Root cause: markSafeZDependentsStale called in www/preview.js (applyActiveRunParse, program-Z
  change path) since 06d8b9d but never imported from www/lib/job-safe-z.js. The loadPreview
  chain swallowed the ReferenceError into redirectToFiles, so the UI symptom was a silent bounce
  to /#files. Now imported; test/ui/preview-module-imports.test.mjs sweeps all lib imports for
  the same class of bug.
- Diagnosis pattern that worked: iframe harness + sessionStorage capture + fetch/error/stage
  probes (temporary www/__diag_* artifacts, removed after use).

## 2026-08-22 handoff: active-run bounds in Preview Summary

- renderStats substitutes bounds from lastPlacementPreview (cached by updatePlacementPreview)
  when currentRunMode()==='generated' && generatedValidation.status !== 'valid'. Any new
  placement-affecting control should re-run updatePlacementPreview so the summary stays in sync.
- Mock note: /api/upload answers 423 without a claimed operator lease, so regenerating run files
  in the dev browser requires claiming control first (PIN from dev/mock-config.json).

## 2026-08-22 handoff: Active Run primary canvas

- Canvas invariant: the bold toolpath is ALWAYS the active-run parse (parsed.segments);
  there is no layer that can hide it. activeRunDrawPlan() (preview.js) is the pure
  decision helper - extend it (not draw()) if more overlay logic is needed.
- compareSource layer: diagnostic ghost of the original, only rendered when the active
  mode is generated; the checkbox is hidden while mode is source.
- Placement transform preview: subdued overlay while (mode!=='generated' or validation
  !== 'valid'); suppressed once the generated run is current to avoid double-drawing.
- Layer persistence auto-migrates (saved keys filtered through DEFAULT_LAYERS); the
  storage key is unchanged (lowrider.workbench.layers.v1).
- Out of scope (noticed, left): the workbench top-bar chip and the canvas label both
  show the active-run path; the zero/table overlays could get the same 'always primary'
  review treatment later.

## 2026-08-23 handoff: safety Stop + cooperative Home stall hotfix (Phase 3C)

- Disabled-Stop root cause: machine-bar Stop availability was gated solely on
  ACTIVE_STATES(job.state), and job.state stays IDLE while a Home/Zero machine operation is
  physically running. No telemetry carried machine-operation activity. Stop was already
  exempted from the data-requires-live-control guard (safetyException), so that guard was
  not the culprit.
- Stop fix (commit 392f507): firmware now emits machine.operation (active/kind/axes/phase/
  stepIndex/stepCount) in the machine slice; machine-bar.safetyStopDisabled() enables Stop
  when a machine operation or Jog is active; performJobStop() now quickstops an active Jog;
  stopJob() confirms the Jog->IDLE transition via the jog slice.
- Home-stall root cause (commit 313244d): read-side UART ownership violation — the idle
  Marlin autoreport reader (processIdleMarlinAutoreport) lacked a machineOperationActive()
  guard and could consume the G28 terminal "ok" before processMachineOperation read it. The
  cooperative engine also never drained the FIFO before writing a step (the old synchronous
  executor did), letting stale bytes desync step responses. Fixed the guard (and its write
  twin) and added drainMarlinInput() before each step write.
- Diagnostics added: machine-op <kind> step tx / rx-terminal / error / timeout in job.log,
  plus complete/cancel with code; system.log gains "ws client connected", "ws handshake
  synchronized", "ws client disconnected" (latched on the network task, logged from loop()
  so SD writes stay off the pinned network task).
- Next hardware test: on SKR Pro + Marlin V1CNC, Home All over WS. Confirm job.log shows
  machine-op home step=1/6 tx="G28" -> rx-terminal, then step=2/6 tx="M400" ... and a final
  complete ok=true; confirm Stop stays enabled during the homing phase and M410 aborts (one
  ABORTED_BY_STOP, no trusted frame).
- Left for later (not part of this hotfix): dev-mock long-running-Home phase simulation
  (delayed ACK / fragmented / busy / no-terminal). The mock still executes machine ops
  synchronously; Home regression coverage lives in firmware source-audit + UI DOM tests.
## 2026-10-22 handoff: Work Zero UI consolidation

- `www/preview.html` and `www/preview.js` now expose one primary XYZ Set Work Zero action in Zero / Origin. Readiness guidance navigates to and focuses it; it does not send a second command.
- The canonical control displays “Setting Work Zero…” and disables itself while the operation runs. Success continues through the existing confirmed-frame capture flow; errors remain shown in the Zero / Origin result area. Advanced X/Y controls and separate Tool Z zero remain available.
- Focused validation passed: 19/19 tests across `test/ui/work-zero-ownership.test.mjs` and `test/ui/zero-origin-ui.test.mjs`.
- The `job-workflow.test.mjs` readiness assertion now reflects the canonical Zero / Origin control and navigation path. Prepare is the tab containing the Zero / Origin panel.
- Hardware validation and SD deployment were not performed.

## 2026-10-22 handoff: Work Zero field validation and feedback

- Fresh session 14E5FF74 logs showed Work Zero history `(0,0,38.28)` while the active Home All frame was `(283.802,431.449,38.28)`. The firmware rejection was correct; the earlier WS capture raced and retained stale coordinates.
- `www/preview.js` now requires `zeroRevision > previousRevision` for direct and touch-plate Z Zero frame confirmation. It accepts raw-capture-free WS Work Zero only when the trusted active frame, active homed decision, finite machine reference, and home session all match. A stale saved Work Zero blocks readiness and dry-run validation with “Set Work Zero again”; Z Zero does not rewrite stale XY evidence.
- Bounds/Aircut readiness actions show live status for blocked, running, complete, or failed outcomes and reject repeated concurrent invocations. `dev/mock-server.mjs` stamps `zeroRevision` after successful Work Zero and Z Zero transactions so browser tests match firmware semantics.
- Validation: UI focused suite 105/105 passed; mock-server suite 75/75 passed with loopback access. Hardware retest after Home All + fresh Work Zero and SD deployment remain outstanding.

## 2026-12-03 handoff: US-03 Configurable GPIO Management (PYR-36)

- GPIO configuration and live I/O test panel are available in Settings (`#gpio-settings-panel`) backed by `/api/gpio*` on both ESP32 firmware and `dev/mock-server.mjs`.
- Next story: US-04 Universal Probing System (`PYR-37`) building on `GpioManager` (`ToolSetter` / `TouchPlate`) and `IControllerAdapter`.

## 2026-12-03 handoff: US-04 Universal Probing System (PYR-37)

- Universal Probing System (`#probe-settings-panel`, `/api/probe*`) is ready for Native, External, and Hybrid probing plus 3x repeatability testing.
- Next story: US-05 Movable Touch Plate (`PYR-38`) unifying movable touch-plate Z-zeroing with `ProbeEngine` (Native + External + Hybrid) and safe retract.

## 2026-12-03 handoff: US-05 Movable Touch Plate (PYR-38)

- Movable Touch Plate (`#movable-touch-plate-panel`, `/api/work-zero/touch-plate`) supports Native, External, and Hybrid probing with configurable plate thickness, feed, distance, and safe retract.
- Next story: US-06 Fixed Tool Length Setter (`PYR-39`) — Stage 2 begins!
