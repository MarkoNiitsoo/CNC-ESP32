# US-14 – CNC-ESP32 Expansion Board (`cnc-expansion-v1`)

> Hardware architecture, protection stages, Universal Tool Connector (`CNC-UTC-8`) standard, I²C expansion bus, and logical channel mapping for the CNC-ESP32 Expansion Board.

---

## 1. System Overview & Architecture

The **CNC-ESP32 Expansion Board (`cnc-expansion-v1`)** adds optically isolated inputs, protected relay/MOSFET outputs, hardware-interlocked tool power switching, buffered 5 V PWM, tool identification, and current/voltage telemetry to any GRBL, Marlin, FluidNC, or grblHAL CNC machine without replacing the main motion controller.

```mermaid
flowchart LR
  MCU["ESP32-S3 / DevKit"] -->|"UART0 (TX/RX)"| CTRL["CNC Controller (GRBL / Marlin)"]
  MCU -->|"I2C (SDA=8, SCL=9)"| I2C["I2C Bus: MCP23017 0x20, INA219 0x40, ADS1115 0x48"]
  FIELD["24V Field Sensors (Tool Setter, Touch Plate, Enclosure, Lock)"] -->|"TVS + RC + PC817 Opto"| I2C
  LOOP["Hardware Safety Loop (E-Stop NC + Enclosure NC + Lock NC)"] -->|"Direct /OE Gate"| PWMBUF["74AHCT125 PWM Buffer (3.3V -> 5V)"]
  LOOP -->|"Gate Enable"| PWR["High-Side Tool Power Switch (Soft-Start + Bleeder + eFuse)"]
  MCU -->|"GPIO18 PWM"| PWMBUF
  I2C -->|"OUT1..OUT7"| PWR
  I2C -->|"OUT3..OUT7"| RELAYS["Protected Relays / Contactors (Dust, Air, Coolant, Light, Status)"]
  PWR --> UTC["Universal Tool Connector (CNC-UTC-8)"]
  PWMBUF --> UTC
  TOOLID["Tool ID Interface (Resistor ADC / 1-Wire / Hall / RFID)"] --> UTC
```

---

## 2. Power Architecture & Safe Tool Power Stage

- **Input Supply**: `12–24 V DC` industrial rail (`VIN_CNC`), reverse-polarity protected via ideal diode (`LM74700` or P-FET), fused (`10 A` slow-blow), and stepped down to `5 V` (`TPS54331`) + `3.3 V` (`AMS1117-3.3` / buck) for logic isolation.
- **High-Side Tool Power Switch (`OUT1`)**:
  - Smart high-side MOSFET switch (e.g. `BTS7008-2EPA` or P-channel MOSFET + gate driver) rated for `24 V / 10 A` continuous.
  - **Soft-Start (Inrush Limiting)**: RC-controlled gate slew rate (`~5–10 ms` rise time) prevents brownouts when energizing capacitive diode laser drivers or DC spindle supplies.
  - **Overload / Short-Circuit Protection**: Hardware current-limit + latched overcurrent fault (`OC_FAULT` reported to ESP32), paired with a `10 A` resettable/blade fuse.
  - **Active Residual Voltage Bleeder**: When `OUT1` turns OFF, an N-MOSFET + `100 Ω / 2 W` power resistor bleeder engages to discharge output bulk capacitors to `< 2 V` before `ToolPowerManager` transitions `DISCHARGING -> SAFE_TO_CHANGE`.
- **Voltage & Current Telemetry (`INA219` / `INA226` at `I2C 0x40` + `VBUS_SENSE` / `IBUS_SENSE`)**:
  - `0.01 Ω` shunt monitors real-time tool current and bus voltage.
  - `VBUS_SENSE` (`GPIO5` ADC divider) and `IBUS_SENSE` (`GPIO6`) provide fast analog backup telemetry.

---

## 3. Hardware Safety Loop & PWM Blocker

CNC-ESP32 firmware **never** replaces a hardware E-Stop. The expansion board implements an independent series hardware safety chain:

`24V_SAFE -> E-STOP (NC) -> ENCLOSURE_INTERLOCK (NC) -> TOOL_CONNECTOR_LOCK (NC) -> SAFETY_LOOP_OK`

1. If **any** contact in the series loop opens, `SAFETY_LOOP_OK` drops LOW in hardware (`< 1 ms`).
2. `SAFETY_LOOP_OK` directly gates:
   - The `74AHCT125` PWM buffer active-LOW `/OE` pin (via hardware AND/inverter with `OUT2 / PwmEnable`), forcing `PWM_OUT` into high-impedance with a `10 kΩ` pull-down to `0 V`.
   - The `OUT1` high-side tool power switch enable pin, cutting tool power even if the ESP32 is frozen or crashed.
3. On ESP32 boot or brownout reset, `10 kΩ` external pull-downs on all output gates guarantee `ToolPower`, `PwmEnable`, and all auxiliary relays remain **OFF**.

---

## 4. Protected & Optically Isolated Inputs (`IN1`–`IN6`)

All field inputs pass through bidirectional TVS diodes (`SMBJ24CA`), `1 kΩ / 100 nF` RC noise filters, and `PC817` / `TLP281-4` optocouplers powered by an isolated field rail (`VIN_ISO`), protecting the ESP32 and I²C bus from ground loops and stepper EMI.

| Channel | Logical Pin | Default Function | Electrical Spec | Preferred Logic |
|---|---:|---|---|---|
| `IN1` | `100` | `ToolSetter` | 5–24 V Opto-Isolated | **NC** (fail-safe open-wire) |
| `IN2` | `101` | `TouchPlate` | 5–24 V Opto-Isolated | NO (to spindle/ground clip) |
| `IN3` | `102` | `EnclosureStatus` | 5–24 V Opto-Isolated | **NC** (series door switch) |
| `IN4` | `103` | `ToolConnected` | 5–24 V Opto-Isolated | **NC** (connector lock sense) |
| `IN5` | `104` | `ToolChangeConfirm` | 5–24 V Opto-Isolated | NO momentary button |
| `IN6` | `105` | `Aux Input` | 5–24 V Opto-Isolated | Configurable NO/NC |

---

## 5. Protected Digital Outputs & Relay/Contactor Drivers (`OUT1`–`OUT7`)

| Channel | Logical Pin | Default Function | Driver Stage | Safe Boot State |
|---|---:|---|---|---|
| `OUT1` | `108` | `ToolPower` | Smart High-Side MOSFET (24V/10A) + Bleeder | **OFF (`false`)** |
| `OUT2` | `109` | `PwmEnable` | Hardware `/OE` Gate to `74AHCT125` | **OFF (`false`)** |
| `OUT3` | `110` | `DustExtraction` | Opto-Relay / Contactor Coil Driver + Flyback | **OFF (`false`)** |
| `OUT4` | `111` | `AirAssist` | Protected Low-Side MOSFET (24V/3A) + Flyback | **OFF (`false`)** |
| `OUT5` | `112` | `Coolant` | Protected Low-Side MOSFET (24V/3A) + Flyback | **OFF (`false`)** |
| `OUT6` | `113` | `WorkLight` | Protected Low-Side MOSFET (24V/3A) | **OFF (`false`)** |
| `OUT7` | `114` | `StatusIndicator` | Protected 24V/5V Tower LED Driver | **OFF (`false`)** |

---

## 6. Buffered PWM Output (`PWM_OUT`)

- Driven by `GPIO18` (3.3 V LEDC PWM) through a `74AHCT125` 5 V CMOS level-shifter/line driver (`20 mA` sink/source capability, `100 Ω` series termination + `5.1 V` Zener ESD clamp).
- Output is hardware-blocked (`0 V` via `10 kΩ` pull-down) whenever `OUT2 (PwmEnable)` is LOW or `SAFETY_LOOP_OK` is open.

---

## 7. Tool Identification Interface (`TOOL_ID`)

Multi-mode identification header routed to the Universal Tool Connector:
- **Resistor Ladder ADC** (`GPIO4 / TOOL_ID_ADC` + `ADS1115 0x48`): `10 kΩ` precision `0.1%` pull-up to `3.3 V_REF` with TVS clamp; identifies up to 16+ tools with `±120` raw ADC tolerance.
- **1-Wire (`DS2401` / `DS28E07`)**: `4.7 kΩ` switchable pull-up on `AUX_1W_IO`.
- **Hall Binary / RFID / NFC / Tool MCU**: Supported via I²C expansion header (`PN532` / `MFRC522` or UART/I²C tool MCU).

---

## 8. Universal Tool Connector Standard (`CNC-UTC-8`)

Standardized 8-pin locking connector (`GX16-8` or `Weipu SP21-8`, with **mate-last / break-first** `CONN_LOCK_NC` loop):

| Pin | Signal | Direction | Voltage / Rating | Notes |
|---:|---|---|---|---|
| 1 | `TOOL_PWR+` | Output | 12–24 V DC, 10 A max | Switched via `OUT1` + Soft-Start + Bleeder |
| 2 | `TOOL_PWR-` | Return | 10 A max | High-current power ground |
| 3 | `SIG_GND` | Reference | 0 V | Isolated signal ground (star-tied at board) |
| 4 | `PWM_CTRL` | Output | 0–5 V PWM (buffered) | Gated by `SAFETY_LOOP_OK` & `PwmEnable` |
| 5 | `TOOL_ID` | Input | 0–3.3 V ADC / 1-Wire | Resistor ID or 1-Wire chip |
| 6 | `CONN_LOCK_RET` | Input | 24 V Loop | Shorted to Pin 7 inside plug (break-first) |
| 7 | `CONN_LOCK_SRC` | Output | 24 V Loop | Feeds `IN4` + Hardware Safety Loop |
| 8 | `AUX_1W_IO` | Bidir | 3.3 V / 5 V | Tool probe / Hall / UART / auxiliary sense |

---

## 9. I²C Expansion Bus (`SDA=GPIO8`, `SCL=GPIO9`)

3.3 V Qwiic / JST-SH 4-pin header with `4.7 kΩ` pull-ups and `PCA9515` / TVS ESD protection:

| I²C Address | Device | Role |
|---|---|---|
| `0x20` | `MCP23017` | 16-bit GPIO expander (`IN1`–`IN6` opto inputs + `OUT1`–`OUT7` drivers) |
| `0x40` | `INA219` / `INA226` | Tool bus voltage (`0–36 V`) & current (`0–10 A`) sensing |
| `0x48` | `ADS1115` | 16-bit precision ADC for resistor-based Tool ID & analog probes |
| `0x21`–`0x27` | User `MCP23017` / `PCF8574` | Additional relays, tower lights, or tool-changer sensors |

---

## 10. Firmware Board Profile (`cnc-expansion-v1`) & Verification Checklist

The `cnc-expansion-v1` profile is built into `src/gpio_manager.h/.cpp` (`BoardProfileId::CncExpansionV1`) and `www/lib/gpio-config.js`:
- [x] Verify `OUT1` (`108`) and `OUT2` (`109`) stay `LOW` during power-on and ESP32 reset.
- [x] Verify opening `IN3` (`EnclosureStatus`) or `IN4` (`ToolConnected`) cuts `OUT1` and `PWM_OUT` in hardware regardless of MCU state.
- [x] Verify active bleeder discharges `TOOL_PWR+` below `2.0 V` before `SAFE_TO_CHANGE`.
- [x] Verify `100`–`105` are input-only and `108`–`114` are output-only in `GpioManager::validatePinConfig()`.
