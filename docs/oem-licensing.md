# OEM White-Label Branding & Partner Licensing (`PYR-48`)

> Enables hobby CNC manufacturers to ship **CNC-ESP32** as their machine's built-in wireless web pendant with their own branding, Wi-Fi SSID, and accent theme — while keeping a zero-reflash upgrade path to **CNC-ESP32 Pro**.

---

## 1. `/esp32-cnc/brand.json` Schema

Place `/esp32-cnc/brand.json` on the SD card (or pass `--brand <path>` to `esp32cnc-pro`'s `scripts/build-pro.mjs`):

```json
{
  "vendorId": "acme-cnc",
  "brandName": "Acme CNC Pendant",
  "tagline": "Wireless Touch Control",
  "accentColor": "#22d3ee",
  "defaultSkin": "default",
  "defaultApSsid": "Acme-CNC-Setup",
  "supportUrl": "https://acme-cnc.example/support",
  "upgradeUrl": "https://cnc.pyramiiditalu.eu/upgrade"
}
```

- `vendorId`: lowercase `[a-z0-9_-]`, max 32 chars.
- `defaultApSsid`: 1–31 printable ASCII chars; used for the fallback Setup AP if no STA Wi-Fi is configured.
- `accentColor`: `#RGB` or `#RRGGBB` hex color applied to `--cnc-accent` in the browser UI.
- `GET /api/brand` returns the active brand configuration (`source: "sd" | "defaults"`).

---

## 2. Zero-Reflash OEM Delivery & `vendor_id` Revenue Share

1. **Partner OEM (€0 upfront + 20% Pro rev-share)**:
   - Manufacturer ships locked `esp32cnc-pro.bin` + `/esp32-cnc/brand.json`.
   - Out of the box, all **Core** features run free with the manufacturer's branding.
   - When an end user clicks **Get Pro License**, the UI appends `?chip=<CHIP_ID>&vendor=<VENDOR_ID>` to `upgradeUrl`.
   - `api.pyramiiditalu.eu` records `vendor_id` on the Stripe Checkout session and D1 `orders` / `licenses` rows, allowing exact per-vendor reporting via `GET /api/admin/licenses?vendor_id=<id>`.
2. **Bulk OEM**:
   - Manufacturer pre-purchases `CNC1-...` or `ESP-...` Pro keys in volume and pre-provisions `/esp32-cnc/license.key` before shipping.

---

## 3. Dual-License Summary (`LICENSE`)

- **Community / Makers**: `GPL-3.0-or-later`.
- **Commercial CNC Vendors**: Commercial OEM Partner License (available for free under the Partner OEM rev-share program or via bulk Pro licensing).
