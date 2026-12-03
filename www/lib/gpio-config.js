// Shared GPIO board profiles, pin capability descriptors, and validation rules.
// Mirrors src/gpio_manager.cpp so browser UI and Node mock server stay aligned.

export const BOARD_PROFILES = {
  esp32cam: {
    id: 'esp32cam',
    label: 'AI-Thinker ESP32-CAM',
    pins: [
      { pin: 0, label: 'GPIO0', reserved: true, reserveReason: 'Boot strap & Camera XCLK', canInput: false, canOutput: false, canPwm: false, canAnalog: false, hasInternalPull: true, activeLowHardware: false },
      { pin: 1, label: 'GPIO1', reserved: true, reserveReason: 'UART0 TX (Marlin)', canInput: false, canOutput: false, canPwm: false, canAnalog: false, hasInternalPull: false, activeLowHardware: false },
      { pin: 2, label: 'GPIO2', reserved: true, reserveReason: 'SD_MMC DATA0', canInput: false, canOutput: false, canPwm: false, canAnalog: false, hasInternalPull: true, activeLowHardware: false },
      { pin: 3, label: 'GPIO3', reserved: true, reserveReason: 'UART0 RX (Marlin)', canInput: false, canOutput: false, canPwm: false, canAnalog: false, hasInternalPull: false, activeLowHardware: false },
      { pin: 4, label: 'GPIO4', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: true, hasInternalPull: true, activeLowHardware: false, warning: 'Shared with onboard high-power Flash LED' },
      { pin: 12, label: 'GPIO12', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: true, hasInternalPull: true, activeLowHardware: false, warning: 'Boot strap pin (MTDI): must stay LOW at power-on' },
      { pin: 13, label: 'GPIO13', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: true, hasInternalPull: true, activeLowHardware: false },
      { pin: 14, label: 'GPIO14', reserved: true, reserveReason: 'SD_MMC CLK', canInput: false, canOutput: false, canPwm: false, canAnalog: false, hasInternalPull: true, activeLowHardware: false },
      { pin: 15, label: 'GPIO15', reserved: true, reserveReason: 'SD_MMC CMD', canInput: false, canOutput: false, canPwm: false, canAnalog: false, hasInternalPull: true, activeLowHardware: false },
      { pin: 16, label: 'GPIO16', reserved: true, reserveReason: 'PSRAM CS (UART2 RX)', canInput: false, canOutput: false, canPwm: false, canAnalog: false, hasInternalPull: true, activeLowHardware: false },
      { pin: 33, label: 'GPIO33', reserved: false, canInput: false, canOutput: true, canPwm: true, canAnalog: false, hasInternalPull: false, activeLowHardware: true, warning: 'Onboard red Status LED (active-LOW, output-only)' },
    ],
  },
  'esp32-devkit': {
    id: 'esp32-devkit',
    label: 'ESP32 DevKit v1 (WROOM-32)',
    pins: [
      { pin: 0, label: 'GPIO0', reserved: true, reserveReason: 'Boot strap button', canInput: false, canOutput: false, canPwm: false, canAnalog: false, hasInternalPull: true, activeLowHardware: false },
      { pin: 1, label: 'GPIO1', reserved: true, reserveReason: 'UART0 TX', canInput: false, canOutput: false, canPwm: false, canAnalog: false, hasInternalPull: false, activeLowHardware: false },
      { pin: 2, label: 'GPIO2', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: true, hasInternalPull: true, activeLowHardware: false, warning: 'Boot strap pin & onboard blue LED' },
      { pin: 3, label: 'GPIO3', reserved: true, reserveReason: 'UART0 RX', canInput: false, canOutput: false, canPwm: false, canAnalog: false, hasInternalPull: false, activeLowHardware: false },
      { pin: 4, label: 'GPIO4', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: true, hasInternalPull: true, activeLowHardware: false },
      { pin: 5, label: 'GPIO5', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: false, hasInternalPull: true, activeLowHardware: false, warning: 'VSPI CS / boot strap' },
      { pin: 12, label: 'GPIO12', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: true, hasInternalPull: true, activeLowHardware: false, warning: 'Boot strap pin (MTDI): must stay LOW at power-on' },
      { pin: 13, label: 'GPIO13', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: true, hasInternalPull: true, activeLowHardware: false },
      { pin: 14, label: 'GPIO14', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: true, hasInternalPull: true, activeLowHardware: false },
      { pin: 15, label: 'GPIO15', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: true, hasInternalPull: true, activeLowHardware: false, warning: 'Boot strap pin' },
      { pin: 16, label: 'GPIO16', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: false, hasInternalPull: true, activeLowHardware: false, warning: 'UART2 RX' },
      { pin: 17, label: 'GPIO17', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: false, hasInternalPull: true, activeLowHardware: false, warning: 'UART2 TX' },
      { pin: 18, label: 'GPIO18', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: false, hasInternalPull: true, activeLowHardware: false },
      { pin: 19, label: 'GPIO19', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: false, hasInternalPull: true, activeLowHardware: false },
      { pin: 21, label: 'GPIO21', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: false, hasInternalPull: true, activeLowHardware: false, warning: 'Default I2C SDA' },
      { pin: 22, label: 'GPIO22', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: false, hasInternalPull: true, activeLowHardware: false, warning: 'Default I2C SCL' },
      { pin: 23, label: 'GPIO23', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: false, hasInternalPull: true, activeLowHardware: false },
      { pin: 25, label: 'GPIO25', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: true, hasInternalPull: true, activeLowHardware: false },
      { pin: 26, label: 'GPIO26', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: true, hasInternalPull: true, activeLowHardware: false },
      { pin: 27, label: 'GPIO27', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: true, hasInternalPull: true, activeLowHardware: false },
      { pin: 32, label: 'GPIO32', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: true, hasInternalPull: true, activeLowHardware: false },
      { pin: 33, label: 'GPIO33', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: true, hasInternalPull: true, activeLowHardware: false },
      { pin: 34, label: 'GPIO34', reserved: false, canInput: true, canOutput: false, canPwm: false, canAnalog: true, hasInternalPull: false, activeLowHardware: false, warning: 'Input-only, no internal pull-up/pull-down' },
      { pin: 35, label: 'GPIO35', reserved: false, canInput: true, canOutput: false, canPwm: false, canAnalog: true, hasInternalPull: false, activeLowHardware: false, warning: 'Input-only, no internal pull-up/pull-down' },
      { pin: 36, label: 'GPIO36', reserved: false, canInput: true, canOutput: false, canPwm: false, canAnalog: true, hasInternalPull: false, activeLowHardware: false, warning: 'Input-only (VP), no internal pull-up/pull-down' },
      { pin: 39, label: 'GPIO39', reserved: false, canInput: true, canOutput: false, canPwm: false, canAnalog: true, hasInternalPull: false, activeLowHardware: false, warning: 'Input-only (VN), no internal pull-up/pull-down' },
    ],
  },
  'esp32-s3': {
    id: 'esp32-s3',
    label: 'ESP32-S3 DevKitC',
    pins: [
      { pin: 0, label: 'GPIO0', reserved: true, reserveReason: 'Boot strap button', canInput: false, canOutput: false, canPwm: false, canAnalog: false, hasInternalPull: true, activeLowHardware: false },
      { pin: 1, label: 'GPIO1', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: true, hasInternalPull: true, activeLowHardware: false },
      { pin: 2, label: 'GPIO2', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: true, hasInternalPull: true, activeLowHardware: false },
      { pin: 3, label: 'GPIO3', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: true, hasInternalPull: true, activeLowHardware: false, warning: 'JTAG strap' },
      { pin: 4, label: 'GPIO4', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: true, hasInternalPull: true, activeLowHardware: false },
      { pin: 5, label: 'GPIO5', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: true, hasInternalPull: true, activeLowHardware: false },
      { pin: 6, label: 'GPIO6', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: true, hasInternalPull: true, activeLowHardware: false },
      { pin: 7, label: 'GPIO7', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: true, hasInternalPull: true, activeLowHardware: false },
      { pin: 8, label: 'GPIO8', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: true, hasInternalPull: true, activeLowHardware: false, warning: 'Default I2C SDA' },
      { pin: 9, label: 'GPIO9', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: true, hasInternalPull: true, activeLowHardware: false, warning: 'Default I2C SCL' },
      { pin: 10, label: 'GPIO10', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: true, hasInternalPull: true, activeLowHardware: false },
      { pin: 11, label: 'GPIO11', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: true, hasInternalPull: true, activeLowHardware: false },
      { pin: 12, label: 'GPIO12', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: true, hasInternalPull: true, activeLowHardware: false },
      { pin: 13, label: 'GPIO13', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: true, hasInternalPull: true, activeLowHardware: false },
      { pin: 14, label: 'GPIO14', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: true, hasInternalPull: true, activeLowHardware: false },
      { pin: 15, label: 'GPIO15', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: true, hasInternalPull: true, activeLowHardware: false },
      { pin: 16, label: 'GPIO16', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: true, hasInternalPull: true, activeLowHardware: false },
      { pin: 17, label: 'GPIO17', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: true, hasInternalPull: true, activeLowHardware: false },
      { pin: 18, label: 'GPIO18', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: true, hasInternalPull: true, activeLowHardware: false },
      { pin: 19, label: 'GPIO19', reserved: true, reserveReason: 'USB D-', canInput: false, canOutput: false, canPwm: false, canAnalog: false, hasInternalPull: true, activeLowHardware: false },
      { pin: 20, label: 'GPIO20', reserved: true, reserveReason: 'USB D+', canInput: false, canOutput: false, canPwm: false, canAnalog: false, hasInternalPull: true, activeLowHardware: false },
      { pin: 21, label: 'GPIO21', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: false, hasInternalPull: true, activeLowHardware: false },
      { pin: 38, label: 'GPIO38', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: false, hasInternalPull: true, activeLowHardware: false },
      { pin: 39, label: 'GPIO39', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: false, hasInternalPull: true, activeLowHardware: false },
      { pin: 40, label: 'GPIO40', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: false, hasInternalPull: true, activeLowHardware: false },
      { pin: 41, label: 'GPIO41', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: false, hasInternalPull: true, activeLowHardware: false },
      { pin: 42, label: 'GPIO42', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: false, hasInternalPull: true, activeLowHardware: false },
      { pin: 43, label: 'GPIO43', reserved: true, reserveReason: 'UART0 TX', canInput: false, canOutput: false, canPwm: false, canAnalog: false, hasInternalPull: true, activeLowHardware: false },
      { pin: 44, label: 'GPIO44', reserved: true, reserveReason: 'UART0 RX', canInput: false, canOutput: false, canPwm: false, canAnalog: false, hasInternalPull: true, activeLowHardware: false },
      { pin: 47, label: 'GPIO47', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: false, hasInternalPull: true, activeLowHardware: false },
      { pin: 48, label: 'GPIO48', reserved: false, canInput: true, canOutput: true, canPwm: true, canAnalog: false, hasInternalPull: true, activeLowHardware: false, warning: 'Onboard RGB LED' },
    ],
  },
  'cnc-expansion-v1': {
    id: 'cnc-expansion-v1',
    label: 'CNC-ESP32 Expansion Board v1 (Isolated I/O + I2C)',
    pins: [
      { pin: 0, label: 'GPIO0', reserved: true, reserveReason: 'Boot strap button', canInput: false, canOutput: false, canPwm: false, canAnalog: false, hasInternalPull: true, activeLowHardware: false },
      { pin: 1, label: 'GPIO1', reserved: true, reserveReason: 'UART0 TX (Controller)', canInput: false, canOutput: false, canPwm: false, canAnalog: false, hasInternalPull: false, activeLowHardware: false },
      { pin: 3, label: 'GPIO3', reserved: true, reserveReason: 'UART0 RX (Controller)', canInput: false, canOutput: false, canPwm: false, canAnalog: false, hasInternalPull: false, activeLowHardware: false },
      { pin: 8, label: 'GPIO8', reserved: true, reserveReason: 'I2C SDA (MCP23017 / INA219 / ADS1115)', canInput: false, canOutput: false, canPwm: false, canAnalog: false, hasInternalPull: true, activeLowHardware: false },
      { pin: 9, label: 'GPIO9', reserved: true, reserveReason: 'I2C SCL (MCP23017 / INA219 / ADS1115)', canInput: false, canOutput: false, canPwm: false, canAnalog: false, hasInternalPull: true, activeLowHardware: false },
      { pin: 4, label: 'CH4 · TOOL_ID_ADC', reserved: false, canInput: true, canOutput: false, canPwm: false, canAnalog: true, hasInternalPull: false, activeLowHardware: false, warning: 'Tool ID Resistor ADC / 1-Wire' },
      { pin: 5, label: 'CH5 · VBUS_SENSE', reserved: false, canInput: true, canOutput: false, canPwm: false, canAnalog: true, hasInternalPull: false, activeLowHardware: false, warning: 'Switched Tool Bus Voltage Sense' },
      { pin: 6, label: 'CH6 · IBUS_SENSE', reserved: false, canInput: true, canOutput: false, canPwm: false, canAnalog: true, hasInternalPull: false, activeLowHardware: false, warning: 'Tool Current Shunt Sense' },
      { pin: 18, label: 'CH18 · PWM_OUT (5V)', reserved: false, canInput: false, canOutput: true, canPwm: true, canAnalog: false, hasInternalPull: false, activeLowHardware: false, warning: 'Buffered 5V PWM (Hardware Safety Gated)' },
      { pin: 100, label: 'IN1 · Opto Tool Setter', reserved: false, canInput: true, canOutput: false, canPwm: false, canAnalog: false, hasInternalPull: false, activeLowHardware: false, warning: 'Optically isolated 5-24V input' },
      { pin: 101, label: 'IN2 · Opto Touch Plate', reserved: false, canInput: true, canOutput: false, canPwm: false, canAnalog: false, hasInternalPull: false, activeLowHardware: false, warning: 'Optically isolated 5-24V input' },
      { pin: 102, label: 'IN3 · Opto Enclosure', reserved: false, canInput: true, canOutput: false, canPwm: false, canAnalog: false, hasInternalPull: false, activeLowHardware: false, warning: 'Series hardware safety interlock' },
      { pin: 103, label: 'IN4 · Opto Tool Lock', reserved: false, canInput: true, canOutput: false, canPwm: false, canAnalog: false, hasInternalPull: false, activeLowHardware: false, warning: 'CNC-UTC-8 connector lock sense' },
      { pin: 104, label: 'IN5 · Opto Change Confirm', reserved: false, canInput: true, canOutput: false, canPwm: false, canAnalog: false, hasInternalPull: false, activeLowHardware: false, warning: 'Optically isolated 5-24V input' },
      { pin: 105, label: 'IN6 · Opto Aux Input', reserved: false, canInput: true, canOutput: false, canPwm: false, canAnalog: false, hasInternalPull: false, activeLowHardware: false, warning: 'Optically isolated 5-24V input' },
      { pin: 108, label: 'OUT1 · High-Side Tool Power', reserved: false, canInput: false, canOutput: true, canPwm: false, canAnalog: false, hasInternalPull: false, activeLowHardware: false, warning: 'Soft-start + Bleeder + eFuse' },
      { pin: 109, label: 'OUT2 · PWM Buffer Enable', reserved: false, canInput: false, canOutput: true, canPwm: false, canAnalog: false, hasInternalPull: false, activeLowHardware: false, warning: '74AHCT125 /OE gate' },
      { pin: 110, label: 'OUT3 · Dust Relay', reserved: false, canInput: false, canOutput: true, canPwm: false, canAnalog: false, hasInternalPull: false, activeLowHardware: false, warning: 'Contactor coil driver' },
      { pin: 111, label: 'OUT4 · Air Assist', reserved: false, canInput: false, canOutput: true, canPwm: false, canAnalog: false, hasInternalPull: false, activeLowHardware: false, warning: 'Protected 24V MOSFET driver' },
      { pin: 112, label: 'OUT5 · Coolant', reserved: false, canInput: false, canOutput: true, canPwm: false, canAnalog: false, hasInternalPull: false, activeLowHardware: false, warning: 'Protected 24V MOSFET driver' },
      { pin: 113, label: 'OUT6 · Work Light', reserved: false, canInput: false, canOutput: true, canPwm: false, canAnalog: false, hasInternalPull: false, activeLowHardware: false, warning: 'Protected 24V MOSFET driver' },
      { pin: 114, label: 'OUT7 · Status Indicator', reserved: false, canInput: false, canOutput: true, canPwm: false, canAnalog: false, hasInternalPull: false, activeLowHardware: false, warning: 'Protected tower LED driver' },
    ],
  },
};

export const GPIO_FUNCTIONS = [
  { id: 'none', label: 'Unassigned', direction: 'any', safetyCritical: false },
  { id: 'tool_setter', label: 'Tool Setter', direction: 'input', safetyCritical: false },
  { id: 'touch_plate', label: 'Touch Plate', direction: 'input', safetyCritical: false },
  { id: 'tool_change_confirm', label: 'Tool Change Confirmation', direction: 'input', safetyCritical: false },
  { id: 'tool_connected', label: 'Tool Connected', direction: 'input', safetyCritical: false },
  { id: 'tool_id', label: 'Tool ID', direction: 'input', safetyCritical: false },
  { id: 'enclosure_status', label: 'Enclosure Status', direction: 'input', safetyCritical: false },
  { id: 'tool_power', label: 'Tool Power', direction: 'output', safetyCritical: true },
  { id: 'pwm_enable', label: 'PWM Enable', direction: 'output', safetyCritical: true },
  { id: 'dust_extraction', label: 'Dust Extraction', direction: 'output', safetyCritical: false },
  { id: 'air_assist', label: 'Air Assist', direction: 'output', safetyCritical: false },
  { id: 'coolant', label: 'Coolant', direction: 'output', safetyCritical: false },
  { id: 'work_light', label: 'Work Light', direction: 'output', safetyCritical: false },
  { id: 'status_indicator', label: 'Status Indicator', direction: 'output', safetyCritical: false },
];

export const GPIO_MODES = [
  { id: 'disabled', label: 'Disabled' },
  { id: 'digital_input', label: 'Digital Input' },
  { id: 'digital_output', label: 'Digital Output' },
  { id: 'pwm_output', label: 'PWM Output' },
  { id: 'analog_input', label: 'Analog Input (ADC)' },
];

export const GPIO_PULL_MODES = [
  { id: 'none', label: 'None (Floating)' },
  { id: 'pull_up', label: 'Internal Pull-Up' },
  { id: 'pull_down', label: 'Internal Pull-Down' },
];

export function getBoardPins(profileId) {
  return BOARD_PROFILES[profileId]?.pins || [];
}

export function findPinDescriptor(profileId, pin) {
  return getBoardPins(profileId).find((p) => p.pin === Number(pin)) || null;
}

export function getFunctionMeta(fnId) {
  return GPIO_FUNCTIONS.find((f) => f.id === fnId) || null;
}

export function computePhysicalOutputLevel(cfg, logicalActive) {
  return cfg?.activeLow ? !Boolean(logicalActive) : Boolean(logicalActive);
}

export function validatePinConfig(profileId, cfg) {
  if (!BOARD_PROFILES[profileId]) {
    return { ok: false, error: 'Unsupported boardProfile' };
  }
  const desc = findPinDescriptor(profileId, cfg?.pin);
  if (!desc) {
    return { ok: false, error: 'GPIO pin is not available on selected board profile' };
  }
  if (desc.reserved) {
    return { ok: false, error: `GPIO pin is reserved: ${desc.reserveReason || 'system'}` };
  }
  const mode = cfg.mode || 'disabled';
  if (mode === 'disabled') {
    return { ok: true };
  }
  if (mode === 'digital_input' && !desc.canInput) {
    return { ok: false, error: 'Pin does not support digital input' };
  }
  if (mode === 'digital_output' && !desc.canOutput) {
    return { ok: false, error: 'Pin does not support digital output' };
  }
  if (mode === 'pwm_output') {
    if (!desc.canPwm) {
      return { ok: false, error: 'Pin does not support PWM output' };
    }
    const freq = Number(cfg.pwmFreqHz ?? 5000);
    if (!Number.isFinite(freq) || freq < 1 || freq > 40000) {
      return { ok: false, error: 'PWM frequency must be between 1 and 40000 Hz' };
    }
    const res = Number(cfg.pwmResolutionBits ?? 8);
    if (!Number.isFinite(res) || res < 1 || res > 16) {
      return { ok: false, error: 'PWM resolution must be between 1 and 16 bits' };
    }
  }
  if (mode === 'analog_input' && !desc.canAnalog) {
    return { ok: false, error: 'Pin does not support analog input (ADC)' };
  }

  const pull = cfg.pull || 'none';
  if (pull !== 'none' && !desc.hasInternalPull) {
    return { ok: false, error: 'Pin does not have internal pull-up/pull-down resistors' };
  }

  const fnMeta = getFunctionMeta(cfg.function || 'none');
  if (!fnMeta) {
    return { ok: false, error: 'Unsupported GPIO function' };
  }
  const isInputMode = mode === 'digital_input' || mode === 'analog_input';
  const isOutputMode = mode === 'digital_output' || mode === 'pwm_output';
  if (fnMeta.direction === 'input' && !isInputMode) {
    return { ok: false, error: 'Selected function requires an input mode' };
  }
  if (fnMeta.direction === 'output' && !isOutputMode) {
    return { ok: false, error: 'Selected function requires an output mode' };
  }
  if (fnMeta.safetyCritical && Boolean(cfg.safeDefault)) {
    return { ok: false, error: 'Safety-critical output must have safeDefault=false' };
  }

  const debounceMs = Number(cfg.debounceMs ?? 20);
  if (!Number.isFinite(debounceMs) || debounceMs < 0 || debounceMs > 5000) {
    return { ok: false, error: 'Debounce time must be <= 5000 ms' };
  }

  return { ok: true };
}

export function validatePinList(profileId, pins) {
  if (!Array.isArray(pins)) {
    return { ok: false, error: 'pins must be an array' };
  }
  const seenPins = new Set();
  const seenFunctions = new Set();
  for (const cfg of pins) {
    const res = validatePinConfig(profileId, cfg);
    if (!res.ok) return res;
    const pinNum = Number(cfg.pin);
    if (seenPins.has(pinNum)) {
      return { ok: false, error: 'Duplicate GPIO pin in configuration' };
    }
    seenPins.add(pinNum);
    const fn = cfg.function || 'none';
    if (fn !== 'none') {
      if (seenFunctions.has(fn)) {
        return { ok: false, error: 'Duplicate GPIO function assignment' };
      }
      seenFunctions.add(fn);
    }
  }
  return { ok: true };
}
