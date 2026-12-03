# Protocol

## Marlin transport ownership

Firmware `0.5.0-telemetry-transport` treats UART as a single-owner transport. A manual diagnostic
request must not drain or consume a response that belongs to the job runner, a priority sequence,
or Safe Jog. `/api/cmd` therefore returns HTTP `409` while those owners are active. There is no
standalone `M5` exception during an active or resumable job.

Synchronous Marlin reads finish as soon as a complete terminal response line (`ok`, `Error:`,
`Alarm:`, or `!!`) arrives. The configured timeout is now a missing-response ceiling rather than a
fixed delay added to every command.

## Phase 1 WebSocket Application Protocol

The application-level WebSocket protocol operates full-duplex on `ws://<pendant-ip>:81/` (or relative `/ws` on dev origins).

### Architectural Transport Division

- **WebSocket**: authoritative live state, synchronization, and the migrated low-rate machine commands described below.
- **HTTP**: static UI resources, file listing and file transfer, G-code and job JSON, generated files and thumbnails, Aircut workflow, OTA, Wi-Fi and device management.

Historical Phase 1 migrated only state and synchronization; all machine commands remained on HTTP
in that phase. Current Phase 3 additionally carries Stop, Pause, Resume, feed override, Home, Work Zero, and Z Zero over the
authenticated command channel while retaining their operator-protected HTTP routes.

Degraded-transport behavior: while the WebSocket transport is not `synchronized`, the workbench
polls `GET /api/job/status` over HTTP (2 s interval) through the same status path the `job` slice
feeds, so the ONLINE/OFFLINE chip and run gating stay live; the poller skips entirely while the
transport is healthy so the WS slice remains the single source.

### Packet Envelope & Sequencing

Every application packet uses readable JSON keys and the common envelope:

```json
{
  "protocolVersion": 1,
  "type": "sync",
  "seq": 12,
  "ack": 41,
  "bootId": "esp-A1B2C3D4-E5F60708",
  "stateRevision": 106
}
```

- `protocolVersion`: integer `1`.
- `type`: string.
  - Browser to ESP: `"hello"`, `"sync"`, `"resync"`, `"log"`, `"command"`, `"commandQuery"`.
  - ESP to Browser: `"snapshot"`, `"patch"`, `"sync"`, `"event"`, `"commandAck"`, `"commandResult"`, `"protocol-error"`.
- `seq`: monotonic integer counter per connection and per direction. Assigned and committed ONLY AFTER successful transmission over the transport (`sendTXT`). Failed sends do not consume sequence numbers.
- `ack`: highest contiguous packet sequence number successfully processed from the peer. ACKs must advance monotonically (`lastAck <= ack <= highestSent`). ACKs beyond the highest sent sequence generate a protocol error and trigger resync.
- `bootId`: unique string per ESP boot. Browser discards mirrored state when `bootId` changes.
- `stateRevision`: global authoritative state version counter. Increments ONLY when authoritative state slices change. `snapshot`, `resync`, `sync`, `log`, `motion`, and retries do NOT increment `stateRevision`.
- `patch`: contains complete top-level replacement slices (`system`, `controller`, `machine`, `job`, `jog`, `control`). Complete slices replace mirrored state without shallow recursive merging of nested properties. Browser connection state (`connection`) is transport-local client state only and is not part of the 6 canonical state slices.
- `event`: ordered streaming event frame carrying `"channel"` (`"motion"` or `"log"`) and `"data"`. Motion and log events are streaming events, not state patches.
  ```json
  {
    "protocolVersion": 1,
    "type": "event",
    "seq": 15,
    "ack": 3,
    "bootId": "esp-A1B2C3D4-E5F60708",
    "stateRevision": 106,
    "channel": "motion",
    "data": { ... }
  }
  ```
- `commandAck` and `commandResult` are the intentional envelope exception: they are complete,
  immediate, unsequenced responses and do not consume telemetry sequence or state-revision numbers.

### Handshake & Clock Sync Authority

On connection, browser sends:

```json
{
  "protocolVersion": 1,
  "type": "hello",
  "seq": 1,
  "ack": 0,
  "knownBootId": null,
  "lastStateRevision": 0,
  "utcMs": 1785162634123,
  "timezoneOffsetMinutes": 180,
  "timeZone": "Europe/Tallinn"
}
```

- The first valid browser `hello` after boot initializes the ESP wall-clock offset derived from `utcMs` relative to monotonic `millis()`, and replies with a complete authoritative `snapshot`.
- After `wallClock.valid` becomes true, all later WebSocket clock proposals are ignored. Operator
  command authorization is established separately by HTTP Claim/Reconnect and is not carried in `hello`.
- Rejected or unchanged clock proposals do not change timezone, set `dirtySystem`, or increment `stateRevision`.

### Low-Rate Stable System Diagnostics

Candidate system base JSON is updated on a low-rate 10-second scheduler outside the telemetry mutex with quantized diagnostic fields (`uptimeMs`, `freeHeap`, `rssi`, SD capacity metrics). Non-diagnostic business state changes (position, job state, jog state) do not perform heap, SD, or WiFi health queries, preventing continuous `stateRevision` churn.

### Controller-Independent Authoritative State Schema

```json
{
  "system": {
    "bootId": "esp-...",
    "protocolVersion": 1,
    "health": { ... },
    "time": { "utcMs": 1785162634123, "timezoneOffsetMinutes": 180, "timeZone": "Europe/Tallinn", "valid": true }
  },
  "controller": {
    "type": "marlin",
    "identity": "Marlin 2.1.1",
    "connected": true,
    "state": "idle",
    "lastError": null,
    "capabilities": {
      "homing": true, "absoluteMachineMove": true, "positionReports": true,
      "pause": true, "resume": true, "stop": true, "feedOverride": true,
      "arcs": true, "toolChange": true
    }
  },
  "machine": {
    "position": { "work": { "x": 0, "y": 0, "z": 0 }, "machine": { "x": 0, "y": 0, "z": 0 } },
    "frame": { ... },
    "homedAxes": { "x": false, "y": false, "z": false },
    "homingEpoch": 0
  },
  "job": { ... },
  "jog": { ... },
  "control": { "configured": false, "claimRequired": false, "owner": null }
}
```

### Idle Sync & Resync

- When active traffic occurs, no redundant heartbeats are sent.
- After 3000 ms of idle time, firmware broadcasts a minimal `sync` packet.
- On sequence gaps, browser sends `resync`, and ESP replies with a fresh `snapshot`.

### Phase 3 authenticated command channel

A browser holding operator control receives an ephemeral `socketCommandToken` only in a successful
HTTP Claim or Reconnect response. A command supplies that token with the active
`controlSessionEpoch`; Release, a new Claim, or a new inactive-session Reconnect revokes the old
epoch/token and clears incompatible queued and ledger state.

### Operator claim setting (`claimRequired`)

The persisted operator setting `claimRequired` (NVS key `claimReq` in the `operator` namespace,
default `false`) makes claiming OPTIONAL. It is reported as `"claimRequired":true|false` in the
`control` telemetry slice, in `GET /api/operator/status`, and in `POST /api/operator/claim`,
`reconnect`, `heartbeat`, `release`, and `settings` response bodies. With `claimRequired:true` the
behavior is exactly the historical claim-gated contract. Note for upgrades: a deployment that
relied on the claim requirement silently becomes open after flashing, because the NVS key does not
exist yet; re-enable it in the operator panel or with `PUT /api/operator/settings`.

Open mode (`claimRequired:false`):

- WS `command` and `commandQuery` packets are accepted without a claimed session; the browser may
  send `authorization: { "controlSessionEpoch": 0, "socketCommandToken": null }`. Queued commands
  never fail `STALE_CONTROL_SESSION` for a missing claim.
- The mutating operator HTTP routes (every `operatorRoute` endpoint, including SD upload/delete and
  job/jog/work-zero controls) are accepted without a claim.
- OTA update upload/completion and OTA unlock (`POST /api/operator/ota-unlock`) still require a
  claimed controller plus the device PIN, as do Release and the PIN update. Claiming therefore
  stays fully functional in open mode; it is only optional.

The setting is changed with `PUT /api/operator/settings` with body `{"claimRequired":true|false}`
(a JSON boolean is required; anything else is a 400). The route is itself claim-gated: with
`claimRequired:true` only the claimed controller may change it, and with `claimRequired:false` it
is open, so enabling the requirement never requires existing security. Toggling never disturbs an
active operator session (no epoch bump, no token clearing); the response is the full operator
status JSON.

```json
{
  "protocolVersion": 1,
  "type": "command",
  "commandId": "feed-550e8400-e29b-41d4-a716-446655440000",
  "action": "job.setFeedOverride",
  "authorization": { "controlSessionEpoch": 12, "socketCommandToken": "..." },
  "payload": { "percent": 125 }
}
```

- `commandId`, `action`, serialized payload, and control-session epoch form the idempotency
  identity. Payload identity uses insertion-order JSON serialization exactly as sent by the browser
  and firmware; reordered object keys are a conflict rather than an equivalent retry.
- The firmware uses an 8-entry execution queue and a 32-entry session ledger. Exact retries return
  the in-progress acknowledgement or cached result without executing again; incompatible reuse
  returns `IDEMPOTENCY_CONFLICT`.
- `commandQuery` uses the same authorization and `commandId`. It recovers an in-progress or completed
  result after socket reconnect within the same control session, including across different sockets.
- Accepted execution remains on the Arduino loop. `commandAck`/`commandResult` report disposition;
  the subsequent normal sequenced `job` patch is the authoritative machine state.
- Migrated actions are `safety.stop`/`job.stop`, `job.pause`, `job.resume`, `job.setFeedOverride`, `job.start`, `machine.home`, `machine.setWorkZero`, and
  `machine.setZZero`. Their existing operator-protected HTTP routes remain available. Bounding Box, Jog, and other actions remain HTTP/unmigrated. Jog must
  use a separate coalesced realtime design rather than the generic command queue.
- `job.start` runs the full HTTP validation contract (controller communication, active-job and
  machine-operation conflicts, start mode, boot-session/work-zero/homing identity, Safe-Z, path
  roots, file existence, job authorization and fingerprint, project Safe-Z match) inside admission,
  establishes the persistent active-job checkpoint BEFORE the first preamble command, and only then
  enqueues the start preamble. The command ACKs at admission; the terminal `commandResult` is
  published exactly once when the cooperative `PREPARING` preamble reaches `RUNNING`, fails, or is
  cancelled by Stop (`ABORTED_BY_STOP`) — it never waits for the whole job to finish. The browser
  confirms Start from the canonical sequenced `job` slice (`PREPARING`/`RUNNING` with the active run
  path), never from the command result. HTTP fallback is permitted only on a definite admission
  rejection; slow, lost, revoked, or IN_PROGRESS results are resolved by `commandQuery` recovery
  with the same commandId.
- Machine commands (`machine.home`, `machine.setWorkZero`, `machine.setZZero`) run as COOPERATIVE
  OPERATIONS: admission validates payload/state and binds the command before the `commandAck`;
  the Marlin transaction then advances one step per Arduino-loop tick in the machine-operation
  engine, and the terminal `commandResult` is published only when the whole transaction finishes,
  fails, or is cancelled. `commandQuery` reports `IN_PROGRESS` meanwhile, and the authoritative
  `machine` slice is published as a normal sequenced patch after state changes. The legacy HTTP
  routes execute the same engine to completion synchronously and keep their documented
  `{ok, axes, before, after, frame}` envelopes.
- ADMISSION IS NOT COMPLETION: browsers use the two-phase `beginCommand()` API. `accepted` settles
  on the bounded `commandAck` (only a definite rejection permits the HTTP fallback); `result`
  settles on the terminal outcome and may legitimately take minutes for machine operations. A
  slow, lost, or still-pending result never justifies re-executing a command over HTTP.
- `safety.stop` preempts a running machine operation from any job state: the operation receives one
  terminal `ABORTED_BY_STOP` result, the M410/M5 quickstop sequence replaces the UART immediately,
  and the machine frame is invalidated — an interrupted Home can never publish a trusted frame.
- Authenticated WebSocket activity (command admission and `commandQuery`) refreshes the 45 s
  operator lease exactly like an authorized HTTP request, so a long operation with live queries
  cannot expire its own session. Operation results stay scoped to the originating
  control-session epoch.
- Stop deliberately dispatches authenticated WebSocket and protected HTTP requests immediately and
  redundantly. Neither response proves physical success; a newer canonical job slice is the success
  authority. Software Stop is not a physical emergency stop, and controller receipt during
  communication loss cannot be confirmed.
- `feedOverridePercent` is applied state, not queued intent. It changes only after the exact
  `M220 S...` receives a successful terminal Marlin response. Error or timeout retains the prior
  applied percentage and publishes `lastFeedOverrideCommand`, `lastFeedOverrideResponse`, and
  `lastFeedOverrideError` diagnostics.

## Browser API

### `GET /api/device`

Returns the public device identity selected from SD, NVS, or firmware defaults. No WiFi password
or sensitive configuration is included.

```json
{
  "deviceId": "F7C76A",
  "hostname": "cnc",
  "friendlyName": "ESP32 CNC",
  "localUrl": "http://cnc.local",
  "ip": "192.168.1.42",
  "mode": "ap+sta",
  "mdnsEnabled": true,
  "bluetooth": {
    "enabled": true,
    "advertiseName": true,
    "started": true,
    "name": "CNC cnc.local"
  },
  "configSource": "defaults"
}
```

`mode` is `ap`, `sta`, or `ap+sta` depending on the active radio path.

Bluetooth is a discovery label only. `started:false` does not indicate a WiFi or web-server fault.

### `PATCH /api/device`

Updates the bare hostname and friendly display name. The firmware rejects the request while a job
is preparing, running, pausing, paused, resuming, or stopping. NVS is always written first; an SD
write failure is returned as a warning and does not undo the NVS save.

```json
{
  "hostname": "g-code-cnc",
  "friendlyName": "G-code CNC 3"
}
```

```json
{
  "ok": true,
  "requiresRestart": true,
  "sdConfigWritten": true,
  "device": {
    "hostname": "g-code-cnc",
    "friendlyName": "G-code CNC 3",
    "localUrl": "http://g-code-cnc.local",
    "bleName": "CNC g-code-cnc.local"
  }
}
```

### `POST /api/system/restart`

Schedules restart after approximately one second. Returns HTTP 409 while a job, jog, OTA, pending
Marlin response, or priority control is active.

### `GET /api/health`

Returns basic firmware state.

Example response:

```json
{
  "firmware": "G-code CNC Pendant",
  "firmwareVersion": "0.2.0-webota",
  "buildDate": "Jun 12 2026",
  "buildTime": "10:30:00",
  "uptimeMs": 12345,
  "freeHeap": 200000,
  "flashSize": 4194304,
  "sketchSize": 827593,
  "freeSketchSpace": 1310720,
  "baudrate": 250000,
  "wifiMode": "ap+sta",
  "ipAddress": "192.168.1.42",
  "ssid": "WorkshopWiFi",
  "rssi": -58,
  "sdMounted": true,
  "sdCardType": "SDHC",
  "sdTotalBytes": 15931539456,
  "sdUsedBytes": 1048576,
  "sdFreeBytes": 15930490880
}
```

### `POST /api/cmd`

Request body:

```json
{
  "cmd": "M115"
}
```

While a job is in `RECOVERY_REQUIRED`, this endpoint is locked to read-only diagnostics
(`M114`, `M115`, `M503`, `M119`, `M105`); every other command - including motion and
coordinate commands - is rejected with HTTP `409` and must use `POST /api/recovery/move`
(state-ownership audit F-2). Standalone `M5` keeps its dedicated recovery-flow rejection.

The firmware sends the command to Marlin with a newline, waits up to 1500 ms, collects all
available serial response text, and returns it to the browser.

Example response:

```json
{
  "ok": true,
  "response": "FIRMWARE_NAME:Marlin ...\nok\n"
}
```

## Marlin Serial Behavior

- UART0 is a protocol transport, not a debug console. Arduino core logging is disabled and
  application diagnostics must use bounded memory/SD logs instead of `Serial.print*`.
- One command is sent per request.
- Commands are trimmed before sending.
- Empty commands are rejected by the HTTP API.
- The MVP does not maintain a queue or stream long-running jobs.

### `GET /update`

Returns a simple firmware update form.

### `POST /api/update`

Accepts a multipart firmware `.bin` upload, writes it to the OTA partition, and reboots after a
successful update. Before writing firmware, the pendant sends `M5` and `M400` to Marlin and then
stops sending Marlin commands during the OTA operation.

### `GET /wifi`

Returns a WiFi settings form. Passwords are never shown.

### `POST /api/wifi/save`

Stores form fields `ssid` and `pass` in Preferences/NVS namespace `wifi`, keys `ssid` and `pass`,
then reboots after about 1 second.

### `POST /api/wifi/forget`

Removes saved WiFi credentials from Preferences/NVS, then reboots after about 1 second. On the next
boot the pendant starts the `G-code-CNC-Setup` AP if no credentials are saved.

## SD Rescue Update

At boot, before WiFi and the HTTP server start, the firmware first supports the explicit rescue pair:

```text
/firmware/update.bin
/firmware/INSTALL.NOW
```

Both files are required for that flow. If the explicit pair is not present, a root-level
`/firmware.bin` is installed automatically without a marker and renamed to `/firmware.done.bin`
after success. Results are logged to `/logs/update.log`. The explicit rescue flow removes its
marker and renames `update.bin` to `update.done.bin` when possible. On failure it removes the marker
and writes `INSTALL.FAILED` so the device does not enter an update loop.

## SD File API

All paths are rejected unless they are under one of these roots:

```text
/gcode
/www
/firmware
/jobs
/logs
```

Paths containing `..`, `//`, or backslash are rejected.

### `GET /files`

Returns the mobile-friendly SD file manager page. The default path is `/gcode`.

### `GET /api/sd/status`

Returns SD mount and capacity status.

### `GET /api/ui/status`

Returns whether SD-hosted UI files are available:

```json
{
  "sdUiAvailable": true,
  "indexFromSd": true,
  "wwwPath": "/www"
}
```

### `GET /api/files?path=/gcode`

Lists files and directories for the requested path.

### `GET /api/download?path=/gcode/test.gcode`

Downloads a file from an allowed path. The response uses `Content-Disposition: attachment` so
text G-code is saved with its original filename instead of being rendered inline.

### `POST /api/upload`

Accepts multipart form fields `path` and `file`. The default target directory is `/gcode`.
Existing files are rejected unless `overwrite=true` is supplied.

### `POST /api/delete`

Accepts JSON `{ "path": "/gcode/test.gcode" }`. Root directories cannot be deleted.

### `POST /api/mkdir`

Accepts JSON `{ "path": "/gcode/new-folder" }`.

### `POST /api/rename`

Accepts JSON with `from` and `to` paths. Existing targets are rejected.

## CNC Job Runner API

The browser does not stream G-code lines. It requests a job start and the ESP32 streams the selected
SD file to Marlin from firmware `loop()`.

Normal job execution has no browser preview-size dependency. Firmware opens the SD file, keeps only
one bounded G-code line in RAM, waits for Marlin `ok`, and advances the byte offset. Preview or
transform warnings must not change `gcodePath`, substitute another file, or reject an otherwise
valid normal SD job.

### `POST /api/job/authorize-start`

Operator-gated (state-ownership audit F-5). Validates the job's objective execution evidence
(sidecar v3 schema, active-run identity, physical-verification record, work-zero and homing
identity, generated-run validation, and a byte re-hash of the referenced run file) against the
live machine frame, then returns an opaque one-time start capability:

```json
{
  "ok": true,
  "startGrant": "8f3a...",
  "expiresInSeconds": 60
}
```

The grant is bound to the validated run/frame identity, held only in firmware RAM, consumed
by the first `job.start` attempt that presents it, expires after 60 seconds, and is cleared
whenever the machine frame is invalidated. The sidecar field `startAuthorizationToken` is no
longer read by firmware and confers nothing; `startAuthorization` records in the job JSON are
browser-writable evidence only. The request carries the same run/frame identity fields as
`job.start` (`gcodePath`, `jobPath`, `activeRunMode`, `activeRunFingerprint`,
`activeRunSizeBytes`, `workZeroId`, `homingEpoch`, `homingSessionId`, `startMode`,
`bootSessionId` for manual-frame mode).

### `POST /api/job/start`

Request body:

```json
{
  "gcodePath": "/gcode/test.gcode",
  "jobPath": "/jobs/test.gcode.job.json",
  "startGrant": "<opaque token from /api/job/authorize-start>",
  "activeRunMode": "source",
  "startMode": "use_active_work_zero",
  "bootSessionId": "A1B2C3D4-E5F60708",
  "workZeroId": "zero-...",
  "homingEpoch": 3,
  "workZeroMachineX": 100,
  "workZeroMachineY": 500,
  "workZeroMachineZ": 42,
  "safeStartZ": 15
}
```

The firmware rejects unsafe paths, missing files, non-`/jobs` job paths, and Job JSON v3 without
the one-use `startAuthorizationToken: "AUTHORIZED"` written by the final hold action. Normal source jobs must use a `gcodePath` under `/gcode`. Generated transformed jobs
may use `/jobs/generated/...` only when `activeRunMode` is `"generated"` and the saved job JSON
contains the same path as a validated active run. The browser sets generated active-run intent when
the operator changes visible placement; there is no separate generated-file confirmation step in the
normal workflow. Firmware verifies start authorization and generated active-run provenance with
bounded whole-file string checks; robust JSON parsing remains a TODO. Homed starts use
`use_active_work_zero`; an explicitly acknowledged unhomed frame uses `use_manual_work_frame`.

Start authorization, workspace permission, and generated active-run validation tokens are scanned across the
complete SD file with a bounded rolling buffer. Their location is not limited to the first 8/16 KB
of job history.

For a homed start, firmware verifies the requested work-zero ID, homing epoch/session, and
machine-space origin against its active frame. For a manual start, it instead requires the current
per-boot ID and an active manual work frame; no absolute machine coordinates are invented. It then sends:

`M5`, `G21`, `G90`, `G54`, `M220 S<startPercent>`, `M400`, `M114`,
`G0 Z<safeStartZ> F400`, `M400`, `G0 F<travelFeedMmMin>`

Normal Start Job never sends `G92`. A mismatch returns HTTP 409 and requires Set Work Zero or an
explicit saved-zero restore before authorizing start again.

An accepted request returns status with `state: "PREPARING"`. Firmware executes the preamble
asynchronously and publishes the later `RUNNING` or `ERROR` transition through normal job-status
telemetry. An accepted HTTP response does not mean file streaming has already begun.

`startPercent` is read from job JSON `feedOverride.startPercent` and defaults to `100`.

Preview and Machine Bar both use firmware-owned `POST /api/work-zero/set`. The response contains
before/after M114 text and the active machine frame; Preview saves its machine-space origin and
homing epoch immediately.

### Coordinate frame API

- `GET /api/machine/frame` returns `machine`, `work`, `workZeroMachine`, homed axes,
  `homingEpoch`, `homingSessionId`, `bootSessionId`, `frameMode`, revision, `zeroRevision`, and trust state.
  `zeroRevision` is the frame revision at the last successful Work Zero, Z Zero, or touch-plate
  completion. Position reports may advance `revision` while a zero transaction is still running;
  zero confirmation therefore requires `zeroRevision` newer than the pre-command frame revision.
  Both HTTP and WebSocket expose the same marker. Deploy matching firmware and UI together.
  Homed Work/Z Zero derives its machine-space origin from fresh M114 counts after M400,
  before G92; missing position/count evidence rejects the operation before changing the zero.
- `POST /api/machine/home` accepts `{ "axes": "x|y|z|xy|all" }`. Home All establishes a new
  trusted epoch and deterministic temporary baseline at physical home.
- `POST /api/machine/manual-frame` accepts `{ "mode": "confirm|preserve|set-zero" }`. `confirm`
  acknowledges the current unhomed position without selecting a zero; `preserve` accepts current
  G54 work coordinates; `set-zero` applies G92 XYZ0. All manual state expires on ESP restart.
- `POST /api/work-zero/set` requires trusted Home All or the current confirmed manual frame and
  accepts optional `{ "axes": "x|y|xyz" }`. It performs the complete
  M400/M114/G92/M114 transaction for only those axes and returns the synchronized frame.
- `POST /api/work-zero/set-z` performs the corresponding Z-only transaction and updates the same
machine-space frame without changing X/Y origin.

The operator UI automatically stores every verified zero transaction in the active job JSON. Raw
M114 responses and IDs remain diagnostic metadata and are not part of the normal Zero / Origin UI.

Bounding Box Trace captures the current X/Y/Z before motion. After tracing at Safe Z, it returns
to the captured X/Y while still high, restores the captured Z, and finishes with `M400`. A failed
or stopped trace does not descend automatically because XY may no longer be at the return point.
`safeStartZ` is the Job JSON `projectSafeZ.effectiveSafeZ` work-coordinate height before the first
streamed file line. It has no independent default. Firmware recomputes
`stockTopWorkZ + safeZClearanceMm` from the referenced `jobPath` and rejects a mismatch or
unresolved project. The target is converted through the active Work Zero and must be physically
reachable.
`travelFeedMmMin` comes from the browser's automatic XY travel setting and is clamped to
600–6000 mm/min. The feed-only G0 occurs after the Safe-Z wait, so the first file G0 does not
inherit F400. A file line with its own F value still overrides the modal value.

During streaming, `G54` is allowed and logged as informational. `G55`, `G56`, `G57`, `G58`, `G59`,
`G59.1`, `G59.2`, and `G59.3` are blocked unless the job JSON contains
`"allowedWorkspaceCommands": true`.

### `POST /api/test-motion/start`

Starts a firmware-owned Aircut or Toolless stream from an uploaded temporary file:

```json
{
  "path": "/jobs/generated/test.gc.aircut.gc",
  "mode": "aircut",
  "safeZ": 15,
  "jobPath": "/jobs/example.job.json"
}
```

### Machine profile and configuration

`GET /api/machine/info` returns cached M115 identity, `area.full`, `area.work`, capabilities,
refresh state, and last discovery error. The cache is loaded from Preferences namespace `machine`.
Firmware schedules one M115 discovery after boot only when job, jog, priority control, and OTA are
idle. A manual M115 response updates the same cache.

`POST /api/machine/refresh` queues another idle-only M115 discovery and returns `202`.

`POST /api/machine/apply` accepts only these validated groups:

```json
{ "group": "M92", "x": 100, "y": 100, "z": 400 }
{ "group": "M203", "x": 100, "y": 100, "z": 5 }
{ "group": "M201", "x": 1000, "y": 1000, "z": 100 }
{ "group": "M204", "p": 500, "r": 500, "t": 800 }
```

Apply changes Marlin RAM immediately but does not persist them. Requests are rejected while any
motion or discovery owns UART.

`POST /api/machine/save` sends exactly `M500` while idle. It is the only Settings action that
persists applied configuration to Marlin EEPROM. It is never invoked automatically.

`path` must be under `/jobs/generated`; `mode` is `aircut` or `toolless`. Firmware validates the
complete file before moving and revalidates every line while streaming. The first command must be
`M5`, the last must be `M400`, file size is limited to 2 MiB, and command count to 20,000.

Allowed commands are `M5`, `M400`, `G21`, `G90`, `G54`, and `G0/G1/G2/G3` motion words using only
X/Y/Z/F and arc I/J/R as appropriate. `G28`, `G53`, `G92`, `M3`, `M4`, and all other commands are
rejected before streaming. Firmware requires `safeZ` to equal the referenced job's effective
Project Safe Z. In `aircut` mode every supplied Z value must equal `safeZ`; Toolless mode
may follow the already browser-validated remaining Z path.

The endpoint does not run the normal job-start preamble and never applies G92. It uses the existing
SD/UART `ok`-paced runner, so `/api/job/pause`, `/api/job/resume`, `/api/job/stop`, and telemetry
remain available. Job status reports `streamMode` as `aircut`, `toolless`, or `job`.

### `POST /api/recovery/move`

Operator-gated recovery-motion endpoint (state-ownership audit F-2). Authorization is derived
from canonical firmware state only; browser-supplied trust flags are ignored:

- job state must be `RECOVERY_REQUIRED`;
- the machine frame must be trusted (Home-All derived: `machineValid`, `absoluteFromHome`,
  homed X/Y/Z) and the work zero valid; a manually declared work frame is not accepted;
- no competing motion owner (job runner, jog, machine operation, stop sequence);
- controller communication must be available.

Request body:

```json
{
  "command": "G0 X10 Y10 F3000"
}
```

The command class is a strict allowlist derived from the recovery planner: `M5`, `G21`,
`G90`, `G54`, `M400`, and a single `G0` with X/Y/Z coordinates and at most one positive `F`
feed. One command per request; comments, multiple commands, unknown words, and non-finite
numbers are rejected with HTTP `400` `COMMAND_FORBIDDEN`. `G0` targets are validated against
the discovered machine envelope after the work-zero transform. Homing (`G28`), machine
coordinates (`G53`), work offsets (`G92`), and spindle commands (`M3`/`M4`) are outside the
class. The response mirrors `POST /api/cmd`.

### `POST /api/recovery/production/start`

Starts a prepared Production Resume Phase 2 stream owned by firmware:

```json
{
  "path": "/jobs/generated/example.gc.production-resume.gc",
  "jobPath": "/jobs/example.gc.job.json",
  "activeRunPath": "/gcode/example.gc",
  "activeRunMode": "source",
  "activeRunFingerprint": "size:...",
  "eventId": "production-resume-...",
  "interruptedRunId": "run-...",
  "safeZ": 29
}
```

The generated path must be under `/jobs/generated` and end in `.production-resume.gc`. Firmware
checks that job metadata contains the same prepared Production Resume event, interrupted run,
activeRun identity/fingerprint, non-null Phase-1 completion, and manual-router confirmation. A
generated activeRun must still be valid. A one-shot `productionResumeAuthorization.authorized=true`
record carries the exact event/run/activeRun/stream identity; firmware searches the whole job file
so long history metadata does not hide the authorization beyond a fixed-size read window.
Firmware also recomputes the current Project Safe Z from `jobPath` and rejects a missing,
unresolved, stale, or mismatched `safeZ` before accepting Phase 2.

The complete file is validated before movement and each line is revalidated during streaming. It
must begin `G21`, `G90`, `G54`, contain bounded `G0/G1/G2/G3` motion, and end `M400`. Only numeric
X/Y/Z/F and applicable I/J/R words are accepted. `G28`, `G53`, `G92`, `M3`, `M4`, and arbitrary
M-codes are rejected. Firmware then owns Marlin `ok` pacing independently of browser connectivity.

### `GET /api/job/status`

Returns the in-memory job runner state, progress, byte offset, line counts, priority-control state,
last command/response, and last error. Priority fields include `pauseRequested`, `stopRequested`,
`priorityCommandInProgress`, `lastPriorityCommand`, `lastPriorityResponse`, `lastPriorityError`,
`streamingPausedReason`, and `currentLineNumber`. Feed override fields include
`feedOverridePercent`, `lastFeedOverrideCommand`, `lastFeedOverrideResponse`, and
`lastFeedOverrideError`. Compatibility aliases `lastSentCommand` and `lastMarlinResponse` mirror
the latest streamed command and response. `travelFeedMmMin` reports the XY automatic travel feed
selected for the current job start.
`streamMode` distinguishes normal cutting jobs from validated Aircut, Toolless, and
`production-resume` motion streams.

### `POST /api/job/feed-override`

Request body:

```json
{
  "percent": 100
}
```

Sends Marlin `M220 S<percent>` as a priority control command. Valid range is `10` to `200`; invalid
values are rejected. Feed override is allowed while idle and during `RUNNING`, `PAUSING`,
`PAUSED_INTACT`, tool-change `PAUSED`, and `RESUMING`, but it is lower priority than Pause/Resume
state changes and Stop. It is rejected while a higher-priority command is already in progress.
The accepted HTTP or WebSocket response records queued intent only. `feedOverridePercent` changes
after the exact M220 receives terminal `ok`; Error or timeout retains the previous value and updates
the command/response/error diagnostics.
Feed override changes movement speed only and does not change router or spindle RPM.

Job JSON may include:

```json
{
  "feedOverride": {
    "startPercent": 100,
    "lastUsedPercent": null,
    "resetTo100AfterJob": true,
    "updatedAt": null,
    "source": "user"
  }
}
```

When `resetTo100AfterJob` is true, firmware sends `M220 S100` after completed, stopped, or error
jobs.

### `POST /api/job/pause`

Valid from `RUNNING`. The UI requires a continuous 500 ms hold and shows no modal. Firmware stops
submitting new file commands and never sends `M5`, `M410`, a Z lift, or a park move.

When `M115` explicitly reports both `EMERGENCY_PARSER` and realtime reporting commands, firmware
sends `P000` and enters `PAUSED_INTACT`. The cutter remains running and the current stream, modal
state, file offset, and in-flight acknowledgement remain intact. Firmware never assumes this
capability from Marlin identity alone or restores it from NVS. Both safety flags are current
controller-session evidence and are invalidated on communication loss or recovery until M115 is
successfully reprobed.

Without that explicit capability, state remains `PAUSING` while the current command finishes.
Firmware then sends `M400` at the acknowledged file-command boundary and enters `PAUSED_INTACT`.
The UI identifies this as a pending boundary pause; source commands are never segmented or
rewritten.

### `POST /api/job/resume`

Valid only from `PAUSED_INTACT` while `directResumeValid` is true. The UI requires a continuous
500 ms hold and shows no modal. Realtime holds send `R000` and preserve the original in-flight
acknowledgement. Boundary holds reopen at the confirmed next-unsent byte offset. Resume does not
send modal setup, reposition, lift Z, or change cutter state.

### `POST /api/job/interrupt-for-manual-motion`

Valid from `PAUSED_INTACT`. This must complete before jog or another manual move can begin. It
invalidates direct Resume, stops file execution with `M410`, sends `M5` only after the quickstop
response, persists interrupted-run evidence and the last confirmed offsets/positions/frame/work
zero/Project Safe Z/cutter state, clears position trust, and finishes in `RECOVERY_REQUIRED`.
The ordinary Recovery workflow owns all continuation after this transition.

### `POST /api/job/stop`

Valid from active job states such as `PREPARING`, `RUNNING`, `PAUSING`, `PAUSED_INTACT`, tool-change
`PAUSED`, and `RESUMING`. The UI requires a continuous 500 ms hold and shows no modal. Firmware
stops sending new file lines immediately, closes the active SD stream, sets state `STOPPING`,
replaces lower-priority controls, and transmits priority `M410` immediately from the request
handler. Priority `M5` is transmitted only after the `M410` response, and the endpoint returns
without waiting for the sequence to complete. The state changes to `STOPPED` after the priority
sequence completes. If `EMERGENCY_PARSER` was not detected from `M115`, telemetry and the response
warn that immediate interruption cannot be guaranteed, but Stop is still sent. Position trust is
invalidated as soon as the quickstop is issued; Home All restores trust. This is not a physical
emergency stop.

Priority controls are separate from normal file streaming. Normal streaming sends one cleaned
G-code file line at a time and waits for Marlin `ok` before sending the next file line. Pause and
Stop do not wait behind queued source lines. Standalone `M5` is not a primary job control and is
rejected while a job is active, intact-paused, resumable, stopping, or in recovery. It remains an
Advanced Manual command only while no job/automatic motion owns UART and all axes are stationary.
If a lower-priority feed override is queued, Stop replaces it; Stop remains above `M220`.
Stop additionally preempts an active lower-priority sequence so `M410` is never held behind its
acknowledgement or timeout.

### `GET /api/marlin/log`

Returns a bounded in-memory Marlin command/response log. The log is intentionally limited so it
cannot grow without bound.

Example response:

```json
{
  "ok": true,
  "entries": [
    {
      "time": "123456",
      "direction": "tx",
      "priority": true,
      "text": "M5",
      "level": "info"
    },
    {
      "time": "123470",
      "direction": "rx",
      "priority": true,
      "text": "ok\n",
      "level": "info"
    }
  ],
  "lastCritical": null
}
```

`direction` is `tx` for commands sent to Marlin and `rx` for Marlin responses. `priority` marks
controls such as realtime Pause/Resume, Stop, M220, and safety/jog commands. `level` is `info`,
`warning`, or `error`; critical strings such as `Error:`, `ALARM`, `kill`, `Printer halted`,
`endstops hit`, `Resend`, and `timeout` are surfaced through `lastCritical`.

## Safe Jog API

The browser does not stream G-code jog moves. It sends joystick vectors and heartbeat updates; the
ESP32 emits short absolute G1 targets. An expired motion grant stops new targets.

### `POST /api/jog/start`

Request body:

```json
{
  "safeJog": true,
  "safeLiftZ": 59,
  "safeWorkZ": 29,
  "jobPath": "/jobs/example.job.json",
  "projectSafeZ": 29,
  "xyFeedMax": 3000,
  "zFeedMax": 400
}
```

When `safeJog` is true, firmware captures the current work Z with `M400` and `M114`, sends `M5`,
and moves to native machine coordinate `G53 G0 Z<safeLiftZ>` at `F<zFeedMax>` before allowing X/Y
jog ticks.
When a current project exists, `safeWorkZ` must equal its effective Project Safe Z and
`safeLiftZ = workZeroMachineZ + safeWorkZ`. Firmware requires a trusted frame and rejects targets
outside physical Z limits. Without a current project, the existing machine-level manual-jog
fallback remains available and is not persisted into Job JSON.
Firmware reads M114 again after the lift and stores the resulting work-coordinate Z for restore
validation. Z restore is an explicit `/api/jog/restore-z` action; no timed return is scheduled.
Jog start is rejected while another motion owner, including an existing jog or its stopping
sequence, is active. A second start cannot reset outstanding acknowledgements or the stop deadline.

### `POST /api/jog/update`

Request body:

```json
{
  "x": 0.0,
  "y": 0.0,
  "z": 0.0,
  "speed": 0.5
}
```

Values are clamped to safe ranges. The browser updates intent every 150 ms; firmware independently
checks 25 ms ticks, ramps the vector, and sends absolute G1 targets representing nominal 40 ms
segments. It limits outstanding acknowledgements to six and the estimated motion horizon to 80 ms.
The estimate is a pacing aid, not proof that Marlin's planner has finished. `xyFeedMax` controls
the maximum feedrate; the UI maps 10–100 mm/s into 600–6000 mm/min. Updates grant 400 ms of motion.
An expired grant stops new targets; after 10 s without updates the session queues M5 and enters
the confirmed drain described below.

### `POST /api/jog/stop`

The UI sends `{ "emergency": false }` for release, pointer cancellation, blur, visibility loss,
and failed/cancelled starts. It stops sending intent immediately. Firmware publishes `STOPPING`
and cooperatively consumes outstanding move acknowledgements, then sends M400 and waits for its
acknowledgement, then sends M114 and requires fresh XYZ plus its acknowledgement. Only then does
it publish `IDLE`; the existing Home reference is preserved. Duplicate normal stops are idempotent.

A move acknowledgement older than 1 s stops further streaming and enters this drain, never M410.
Each phase has a 10 s deadline. Missing confirmation or a controller error enters `ERROR`, attempts
M5, marks communication unresponsive and clears frame trust (`jog-unconfirmed`). Recovery and
Home All are required when the position cannot be verified. Diagnostics retain the phase, pending
reply count, last command, and last received line/age. HTTP returns current state; the UI awaits
authoritative telemetry for up to 35 s and reports a terminal ERROR rather than claiming success.

Explicit `{ "emergency": true }` retains the M410/M5/G90 quickstop and invalidates homing.
For legacy compatibility an omitted body or omitted `emergency` field still selects this emergency
path in firmware. The global operator Stop remains separate. These are not physical emergency stops.

Marlin documents [M400](https://marlinfw.org/docs/gcode/M400.html) as a motion-completion barrier;
[M410](https://marlinfw.org/docs/gcode/M410.html) stops immediately without normal deceleration and
can leave stepper position uncertain. Normal release therefore uses the former.

### `POST /api/jog/step`

Executes a single relative step move (`dx`, `dy`, `dz` in mm, within `±100` mm) using `G21 G91 G1 ... F...`, immediately restoring `G90`, waiting for `M400`, and refreshing `M114`. When `safeJog` is true and only X/Y axes move, firmware performs the same Safe Z lift validation and lift before moving X/Y. Rejects moves outside machine limits when homed.

### `POST /api/jog/goto`

Moves to explicit work coordinates (`x`, `y`, `z` in mm; at least one axis required) using `G21 G90 G0 ... F...`, waiting for `M400`, and refreshing `M114`. When `safeJog` is true and X or Y is specified, firmware lifts Z to `safeLiftZ` before moving X/Y and moves Z last if specified. Rejects targets outside machine limits when homed with a valid work zero.

### `GET /api/jog/status`

Returns jog state, whether Z was lifted for safe jog, original captured Z, lifted work-coordinate Z,
pending Z restore status, last command, last error, heartbeat age, and configured jog limits.

Repeated safe XY jog gestures made before the pending Z restore keep the first captured work Z.
Starting a new pointer gesture must not replace that original value with the already lifted Safe Z.

## Go To Work Zero API

### `POST /api/work-zero/goto`

Moves only the selected work-coordinate X/Y axes to zero. It never sends G92, G28, M3, M4, or Z0.

Request body:

```json
{
  "axes": "xy",
  "safeMove": true,
  "safeZ": 29,
  "jobPath": "/jobs/example.job.json",
  "projectSafeZ": 29,
  "travelFeedMmMin": 3000
}
```

`axes` must be `x`, `y`, or `xy`. The endpoint rejects requests during OTA, any active job state,
or active jog.

Safe mode sends and acknowledges this bounded sequence before returning success:

```text
M5
G21
G90
G54
G0 Z<safeZ> F400
G0 X0 Y0 F<travelFeedMmMin>   ; selected axes only
G90
```

With a current project, firmware recomputes Project Safe Z from `jobPath` and requires the supplied
`safeZ` to match it exactly; unreachable work- or machine-coordinate targets are rejected without
clamping. With no current project, the Machine Bar's machine-level Safe Z remains an explicit
manual fallback. Travel feed is clamped to 600–6000 mm/min.
Z deliberately remains at Safe Z after the
XY move; firmware does not automatically plunge back toward material. With `safeMove: false`, the
selected XY move happens at current Z and the UI requires a stronger warning confirmation.

Marlin's planner preserves the accepted Z-lift then XY command order. The endpoint reports that the
move was accepted; it does not block the HTTP request until a long physical return has completed.
This is controlled positioning, not a physical emergency stop. A Marlin error, alarm, or missing
`ok` while accepting commands aborts the remaining sequence and returns HTTP 502.

### `POST /api/work-zero/restore`

Restores a saved home-relative zero after Home All. Request fields are `machineX`, `machineY`,
optional `machineZ`, `safeMachineZ`, `travelFeedMmMin`, `axes` (`x`, `y`, `z`, `xy`, or `xyz`),
and `moveToZ`. Saved absolute machine-frame coordinates are authoritative; M114 counts plus
M503/M92 steps-per-mm remain a compatibility fallback for older job JSON.

The idle-only sequence is M5, G21/G90, M400, `G53 G0 Z<safeMachineZ>`, M400,
`G53 G0 X<machineX> Y<machineY>`, M400, optional `G53 G0 Z<machineZ>`, M400, G54, the selected
G92 axes, and M114. The browser uses full XYZ restore for an interrupted work zero and Z-only G92
for a historical tool-Z zero. Home All is required and is never run automatically. Firmware validates
all requested machine coordinates before motion. G53 remains forbidden in uploaded/generated/recovery
streams; this endpoint is the narrow, fully owned Safe-Z-first exception.

## SD-Hosted UI

When `/www/index.html` exists on the SD card, `GET /` serves that file. Known UI assets such as
`/app.js`, `/style.css`, `/files.html`, and `/files.js` are also served from `/www` when present.
Missing SD UI files fall back to the built-in SPIFFS files. API routes, `/wifi`, `/update`, and the
generated `/files` route keep priority over SD static files.

HTML, JavaScript, and CSS responses include `Cache-Control: no-store` for easier development.

## Controller Abstraction Layer (US-01)

### `GET /api/controller`

Returns active controller configuration, detected type, UART baudrate, motion state (distinguishing command acknowledgement from physical motion completion), and capability flags:

```json
{
  "ok": true,
  "mode": "manual",
  "selectedType": "marlin",
  "activeType": "marlin",
  "detectedType": "marlin",
  "identity": "Marlin 2.1.1",
  "baudrate": 250000,
  "configuredBaudrate": 0,
  "motionState": "idle",
  "commandAcknowledged": true,
  "motionComplete": true,
  "capabilities": {
    "homing": true,
    "absoluteMachineMove": true,
    "positionReports": true,
    "pause": true,
    "resume": true,
    "stop": true,
    "feedOverride": true,
    "arcs": true,
    "toolChange": true,
    "realtimeStatus": false,
    "workCoordinateSystems": false,
    "g92Offset": true,
    "nativeProbe": true,
    "eepromSettings": true,
    "marlinMotionConfig": true,
    "grblSettings": false,
    "laserMode": false,
    "alarmUnlock": false
  },
  "supportedControllers": ["marlin", "grbl"]
}
```

### `POST /api/controller`

Updates controller selection (`mode`: `"manual"` | `"auto"`, `type`: `"marlin"` | `"grbl"` | `"auto"`, `baudrate`: `0` | `115200` | `250000`) while transport is idle, persists to NVS (`controller`) and SD (`/esp32-cnc/controller.json`), updates UART0 baudrate if changed, and broadcasts `controller`, `machineProfile`, and `machine` telemetry slices.

### `POST /api/controller/detect`

Probes UART0 while idle (`115200` bps `?` / `$I` for GRBL, `250000` bps `M115` for Marlin) and returns the updated `/api/controller` payload.

### `controller` WebSocket Telemetry Slice

Includes `type`, `mode`, `selectedType`, `detectedType`, `baudrate`, `configuredBaudrate`, `identity`, `connected`, `state`, `motionState`, `commandAcknowledged`, `motionComplete`, `communication`, `lastError`, and `capabilities`.

## Work Coordinate Management (US-02)

### `GET /api/wcs`

Returns active WCS slot (`G54`–`G59`), `supportsWcs` flag, last offset method, and (when `?refresh=1` on GRBL) parsed `$#` WCS/G92 offsets.

### `POST /api/wcs/select`

Selects `G54`–`G59` (only `G54` on controllers without `workCoordinateSystems`), refreshes position, and broadcasts the updated `machine` slice.

### `POST /api/work-zero/set-coordinate`

Sets explicit work coordinates `{ x?, y?, z?, wcs?, method? }` (`method`: `"auto"` | `"g10_l20"` | `"g10_l2"` | `"g92"`). Uses `G10 L20 P1..6` / `G10 L2 P1..6` / `G92` on GRBL and `G92` on Marlin.

### Named Work Areas (`/api/work-areas`, `/api/work-areas/activate`)

- `GET /api/work-areas`: lists saved named work areas from `/esp32-cnc/work-areas.json`, each annotated with live `trust` evaluation (`trusted`, `canRestore`, `status`, `reason`).
- `POST /api/work-areas`: saves or updates a named work area (`name`, `wcs`, `method`, `machineX/Y/Z`, `notes`, `homingEpoch`, `homingSessionId`, `bootSessionId`).
- `DELETE /api/work-areas?id=...`: deletes a saved work area.
- `POST /api/work-areas/activate`: activates a saved work area's WCS and offset into the current homed machine frame.

### `machineFrameJson` Additions

Includes `activeWcs`, `coordinateMethod`, `controllerResetDetected`, and `invalidationReason`.

## Configurable GPIO Management (US-03)

### `GET /api/gpio`

Returns the active `boardProfile` (`esp32cam` | `esp32-devkit` | `esp32-s3`), `boardPins` descriptors (with `reserved`, `reserveReason`, `canInput`, `canOutput`, `canPwm`, `canAnalog`, `hasInternalPull`, `activeLowHardware`, `warning`), and configured `pins` with live `state` (`rawLevel`, `debouncedLevel`, `logicalState`, `rawAnalog`, `filteredAnalog`, `outputLogical`, `pwmDuty`).

### `POST /api/gpio/config`

Validates and persists `{ boardProfile, pins }` to NVS (`gpio`) and SD `/esp32-cnc/gpio.json`. Rejects reserved pins, direction/mode mismatches, duplicate pins/functions, and safety-critical outputs (`tool_power`, `pwm_enable`) with `safeDefault: true`. Applies safe physical output levels before setting `pinMode(..., OUTPUT)`.

### `POST /api/gpio/test`

Toggles a configured digital or PWM output (`{ pin, active, pwmDuty? }`). In the mock server, also supports `{ action: "simulate-input", pin, rawLevel?, rawAnalog? }` for automated testing.

### `POST /api/gpio/safe`

Immediately forces all configured outputs back to their `safeDefault` / `pwmSafeDuty` states. Also invoked automatically on boot and inside `performJobStop()`.

## Universal Probing System (US-04)

### `GET /api/probe`

Returns current `state`, `sensorActive`, `resolvedPin`, active `config` (`mode`: `"native"` | `"external"` | `"hybrid"`, `signalSource`: `"controller_probe"` | `"touch_plate"` | `"tool_setter"` | `"custom_gpio"`, `stages`, `probeFeedMmMin`, `maxTravelMm`, `retractMm`), `lastResult`, and `repeatability` report.

### `POST /api/probe/config`

Validates and persists probe configuration to NVS (`probe`) and SD `/esp32-cnc/probe.json`. Rejects invalid feeds/travels, non-monotonic stage step sizes, and `hybrid` mode without `hybridOutputPin > 0`.

### `POST /api/probe/run` & `POST /api/probe/abort`

Starts a cooperative Z probe (or aborts an active probe). Rejects if the sensor is already triggered (`ALREADY_TRIGGERED`), if `External`/`Hybrid` has no GPIO input (`NO_GPIO_CONFIGURED`), if `Native` is unsupported (`NATIVE_UNSUPPORTED`), or if motion exceeds `maxTravelMm` (`MAX_TRAVEL_EXCEEDED`) or remains triggered after retract (`STUCK_TRIGGERED`).

### `POST /api/probe/repeatability`

Runs `runs` (`2..10`, default `3`) consecutive probes and computes `minMm`, `maxMm`, `meanMm`, `spreadMm`, `stdDevMm`, and `passed` against `repeatabilityToleranceMm`.

## Movable Touch Plate (US-05)

### `POST /api/work-zero/touch-plate`

Accepts optional overrides `{ thicknessMm?, probeFeedMmMin?, probeDistanceMm?, retractDistanceMm?, mode?: "auto" | "native" | "external" | "hybrid", forceEnable?: boolean }`.
- Supports **Native** (`G38.2`), **External** (cooperative ESP32 GPIO multi-stage step-wise probe via `ProbeEngine` + `TouchPlate` GPIO input), and **Hybrid** modes.
- Applies plate thickness compensation into the active WCS (`G10 L20 P<1..6> Z<thickness>` on GRBL, `G92 Z<thickness>` on Marlin), retracts safely to `Z = thicknessMm + retractDistanceMm`, updates `machineFrame.workZeroMachineZ` and `zeroRevision`, and returns `{ ok, method, probeMode, plateThicknessMm, contactMachineZ, workZeroMachineZ, retractTargetZ, stagesCompleted, travelUsedMm, probeCommand, before, contact, after, frame }`.

## Core vs Pro Feature Licensing (`PYR-5`, `PYR-7`)

### `GET /api/modules` & `403 LICENSE_REQUIRED`

- `GET /api/modules` returns `{ ok: true, edition: "core" | "pro", licenseValid, tier, modules: [...] }` (`modules` is `[]` in pure Core and lists registered Pro modules when built with `esp32cnc-pro`).
- `GET /api/license` returns `{ ok: true, deviceId, chipId, valid, tier, features, expiresAt, updatesUntil, firmwareBuildYmd, source, mockMode }` where `chipId` is the 48-bit eFuse MAC (`12` hex chars, e.g. `48E729A1B2C3`).
- `CNC1-...` tokens support optional `upd: YYYYMMDD` (1-year firmware updates window checked offline against `cncParseBuildDateYmd(__DATE__)`).
- Bundle aliases (`pro`, `cam-suite`, `tool-pro`, `automation-pro`) expand automatically in both firmware (`cncLicenseFeaturesJsonGrants`) and UI (`www/lib/modules.js`).
- Unlicensed `POST`/`DELETE` requests to Pro firmware endpoints return HTTP `403`: `{"ok":false,"code":"LICENSE_REQUIRED","feature":"<id>","error":"Pro license required for feature: <id>"}`.

### `GET /api/brand` (`PYR-48`)

- Returns `{ ok: true, vendorId, brandName, tagline, accentColor, defaultSkin, defaultApSsid, supportUrl, upgradeUrl, source }` loaded from `/esp32-cnc/brand.json` (or `defaults`).
