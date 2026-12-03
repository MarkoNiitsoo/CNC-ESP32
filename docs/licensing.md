# ESP32 Chip-Bound Licensing & Cloudflare/Stripe Architecture (`PYR-7`)

> Defines the 48-bit ESP32 eFuse MAC `chipId` binding, offline ECDSA P-256 `CNC1-...` token format with a **perpetual + 1-year firmware updates (`upd: YYYYMMDD`)** window, and the shared Cloudflare Workers + D1 + Stripe payment/activation flow on `api.pyramiiditalu.eu`.

---

## 1. Hardware Identity (`chipId` vs `deviceId`)

| Field | Source | Format | Usage |
|---|---|---|---|
| `chipId` | `ESP.getEfuseMac() & 0xFFFFFFFFFFFFULL` | 12 uppercase hex chars (`48E729A1B2C3`) | Primary hardware binding for `CNC1-...` license tokens |
| `deviceId` | `ESP.getEfuseMac() & 0xFFFFFFULL` | 6 uppercase hex chars (`A1B2C3`) | Legacy mDNS/BLE suffix & backwards-compatible dev token fallback |

- Input normalization (`normalizeHardwareId` / `normalizeChipId` / `normalizeEsp32ChipId`) strips `:`, `-`, and whitespace and uppercases, so `48:E7:29:A1:B2:C3` and `48e729a1b2c3` both normalize to `48E729A1B2C3`.
- Firmware (`verifyOfflineLicenseKey`) checks `doc["id"]` against both `deviceIdentity.chipId` and legacy `deviceIdentity.deviceId`.

---

## 2. Perpetual + 1-Year Updates (`upd: YYYYMMDD`) & Offline Token (`CNC1-...`)

```text
CNC1-<base64url(JSON_payload)>.<base64url(64-byte IEEE-P1363 r||s)>
```

- **Payload**: `{"id":"48E729A1B2C3","f":["pro"],"upd":20271203}` (optional `"exp": <unix_sec>`).
- **Perpetual + 1-Year Updates Model (LightBurn / Estlcam style)**:
  - `upd` is an integer `YYYYMMDD` date (1 year from purchase or renewal; `0` / omitted = unlimited).
  - Offline firmware compares `upd` against its **compile-time build date** (`cncParseBuildDateYmd(__DATE__)`), **not** wall-clock time.
  - Any firmware released on or before `upd` (`firmwareBuildYmd <= upd`) works **forever offline** with zero NTP/internet dependency.
  - Only flashing a *newer* firmware build (`firmwareBuildYmd > upd`) requires an optional update renewal (`esp32cnc_renew`).
- **Signature**: ECDSA P-256 (`prime256v1` / `SECP256R1`) over SHA-256 of the ASCII `<payloadB64>` string, encoded as 64-byte `r || s` (`ieee-p1363`).
- **Verification**: 100% offline on ESP32 via mbedTLS `MBEDTLS_ECP_DP_SECP256R1` against `src/license_pubkey.h` (`kLicensePublicKeyUncompressed[65]`).
- **Persistence**: NVS (`license` namespace) + SD (`/esp32-cnc/license.key`).

---

## 3. Shared Cloudflare Workers + D1 + Stripe (`api.pyramiiditalu.eu`)

Shared with GeoForge/Vormik (`pyramiiditalu-license-api` D1 database, `product = 'esp32cnc'`).

### Plans (Perpetual per ESP32 Chip + 1 Year of Firmware Updates)

| Plan ID | Price (EUR) | Features (`f[]`) | Updates | Included Modules |
|---|---:|---|---:|---|
| `esp32cnc_pro` | €49.00 | `["pro"]` | 1 year | All 12 Pro modules |
| `esp32cnc_cam` | €25.00 | `["cam-suite"]` | 1 year | `cam-designer`, `bit-catalog`, `helper-scripts`, `cut-simulator` |
| `esp32cnc_tool` | €25.00 | `["tool-pro"]` | 1 year | `tool-setter`, `tool-library`, `semi-auto-m6`, `tool-power`, `laser` |
| `esp32cnc_auto` | €19.00 | `["automation-pro"]` | 1 year | `aux-devices`, `tool-id`, `macros` |
| `esp32cnc_renew` | €19.00 | *(keeps existing)* | +1 year | Extends `updates_until` by +1 year from `max(today, current)` (requires `license_key`) |

### Checkout, Activation & Renewal Flows

1. **1-Step Checkout (Chip ID known at purchase)**:
   - `POST /api/checkout` `{ plan: "esp32cnc_pro", chip_id: "48E729A1B2C3" }`
   - Stripe `checkout.session.completed` webhook creates D1 `licenses` row (`ESP-XXXX-XXXX-XXXX`, `expires_at = NULL`, `updates_until = +1 year`), signs `CNC1-...` immediately using `env.ESP32CNC_SIGNING_PRIVATE_KEY_PEM` via WebCrypto, and stores `offline_token` in `metadata_json`.
   - `GET /api/checkout/session?session_id=...` returns both `license_key` and `offline_token`.
2. **2-Step Buy First, Activate Later**:
   - `POST /api/checkout` without `chip_id` -> webhook issues unbound `ESP-XXXX-XXXX-XXXX`.
   - On the machine UI, user copies 12-hex `chipId` and calls `POST /api/esp32cnc/activate` `{ license_key: "ESP-...", chip_id: "48E729A1B2C3" }` -> Worker binds `chip_id`, signs `CNC1-...` (with `upd: updates_until_ymd`), and returns `offline_token`.
3. **Hardware Replacement (`rebind`)**:
   - Each license allows 1 free hardware replacement (`max_rebinds: 1`): `POST /api/esp32cnc/activate` with `rebind: true` moves the binding to the new `chip_id`, records the old chip in `previous_chip_ids`, and returns a fresh `CNC1-...` token (2nd rebind returns `403 REBIND_LIMIT_REACHED`).
4. **Optional Update Renewal (`esp32cnc_renew`)**:
   - `POST /api/checkout` `{ plan: "esp32cnc_renew", license_key: "ESP-XXXX-XXXX-XXXX" }`.
   - Webhook extends `updates_until` by +1 year from `max(today, current updates_until)` and immediately re-signs `offline_token` with the new `upd` if `chip_id` is already bound.

### Secret Management

- Private ECDSA P-256 key (`PKCS#8` PEM) lives **only** in Cloudflare Worker Secrets (`wrangler secret put ESP32CNC_SIGNING_PRIVATE_KEY_PEM`) and local gitignored `.secrets/license-private.pem`. Never commit private keys.
