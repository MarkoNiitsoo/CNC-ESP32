#include "gpio_manager.h"

#include <cstring>

namespace {

// AI-Thinker ESP32-CAM pin table.
// Reserved: GPIO0 (boot/XCLK), GPIO1/3 (UART0 Marlin), GPIO2/14/15 (1-bit SD_MMC),
// GPIO16 (PSRAM CS), and camera D0..D7/PCLK/VSYNC/HREF/SIOD/SIOC pins if camera enabled.
// Note: GPIO4 (Flash LED), GPIO12 (MTDI boot strap), GPIO13 (free), GPIO33 (onboard status LED, active-LOW)
// are the primary usable GPIOs when camera is disabled.
const GpioPinDescriptor kEsp32CamPins[] = {
    {0, "GPIO0", true, "Boot strap & Camera XCLK", false, false, false, false, true, false, nullptr},
    {1, "GPIO1", true, "UART0 TX (Marlin)", false, false, false, false, false, false, nullptr},
    {2, "GPIO2", true, "SD_MMC DATA0", false, false, false, false, true, false, nullptr},
    {3, "GPIO3", true, "UART0 RX (Marlin)", false, false, false, false, false, false, nullptr},
    {4, "GPIO4", false, nullptr, true, true, true, true, true, false,
     "Shared with onboard high-power Flash LED"},
    {12, "GPIO12", false, nullptr, true, true, true, true, true, false,
     "Boot strap pin (MTDI): must stay LOW at power-on"},
    {13, "GPIO13", false, nullptr, true, true, true, true, true, false, nullptr},
    {14, "GPIO14", true, "SD_MMC CLK", false, false, false, false, true, false, nullptr},
    {15, "GPIO15", true, "SD_MMC CMD", false, false, false, false, true, false, nullptr},
    {16, "GPIO16", true, "PSRAM CS (UART2 RX)", false, false, false, false, true, false, nullptr},
    {33, "GPIO33", false, nullptr, false, true, true, false, false, true,
     "Onboard red Status LED (active-LOW, output-only)"},
};

// Standard ESP32 DevKit v1 (WROOM-32) pin table.
const GpioPinDescriptor kEsp32DevKitPins[] = {
    {0, "GPIO0", true, "Boot strap button", false, false, false, false, true, false, nullptr},
    {1, "GPIO1", true, "UART0 TX", false, false, false, false, false, false, nullptr},
    {2, "GPIO2", false, nullptr, true, true, true, true, true, false,
     "Boot strap pin & onboard blue LED"},
    {3, "GPIO3", true, "UART0 RX", false, false, false, false, false, false, nullptr},
    {4, "GPIO4", false, nullptr, true, true, true, true, true, false, nullptr},
    {5, "GPIO5", false, nullptr, true, true, true, false, true, false, "VSPI CS / boot strap"},
    {12, "GPIO12", false, nullptr, true, true, true, true, true, false,
     "Boot strap pin (MTDI): must stay LOW at power-on"},
    {13, "GPIO13", false, nullptr, true, true, true, true, true, false, nullptr},
    {14, "GPIO14", false, nullptr, true, true, true, true, true, false, nullptr},
    {15, "GPIO15", false, nullptr, true, true, true, true, true, false, "Boot strap pin"},
    {16, "GPIO16", false, nullptr, true, true, true, false, true, false, "UART2 RX"},
    {17, "GPIO17", false, nullptr, true, true, true, false, true, false, "UART2 TX"},
    {18, "GPIO18", false, nullptr, true, true, true, false, true, false, nullptr},
    {19, "GPIO19", false, nullptr, true, true, true, false, true, false, nullptr},
    {21, "GPIO21", false, nullptr, true, true, true, false, true, false, "Default I2C SDA"},
    {22, "GPIO22", false, nullptr, true, true, true, false, true, false, "Default I2C SCL"},
    {23, "GPIO23", false, nullptr, true, true, true, false, true, false, nullptr},
    {25, "GPIO25", false, nullptr, true, true, true, true, true, false, nullptr},
    {26, "GPIO26", false, nullptr, true, true, true, true, true, false, nullptr},
    {27, "GPIO27", false, nullptr, true, true, true, true, true, false, nullptr},
    {32, "GPIO32", false, nullptr, true, true, true, true, true, false, nullptr},
    {33, "GPIO33", false, nullptr, true, true, true, true, true, false, nullptr},
    {34, "GPIO34", false, nullptr, true, false, false, true, false, false,
     "Input-only, no internal pull-up/pull-down"},
    {35, "GPIO35", false, nullptr, true, false, false, true, false, false,
     "Input-only, no internal pull-up/pull-down"},
    {36, "GPIO36", false, nullptr, true, false, false, true, false, false,
     "Input-only (VP), no internal pull-up/pull-down"},
    {39, "GPIO39", false, nullptr, true, false, false, true, false, false,
     "Input-only (VN), no internal pull-up/pull-down"},
};

// ESP32-S3 DevKitC pin table.
const GpioPinDescriptor kEsp32S3Pins[] = {
    {0, "GPIO0", true, "Boot strap button", false, false, false, false, true, false, nullptr},
    {1, "GPIO1", false, nullptr, true, true, true, true, true, false, nullptr},
    {2, "GPIO2", false, nullptr, true, true, true, true, true, false, nullptr},
    {3, "GPIO3", false, nullptr, true, true, true, true, true, false, "JTAG strap"},
    {4, "GPIO4", false, nullptr, true, true, true, true, true, false, nullptr},
    {5, "GPIO5", false, nullptr, true, true, true, true, true, false, nullptr},
    {6, "GPIO6", false, nullptr, true, true, true, true, true, false, nullptr},
    {7, "GPIO7", false, nullptr, true, true, true, true, true, false, nullptr},
    {8, "GPIO8", false, nullptr, true, true, true, true, true, false, "Default I2C SDA"},
    {9, "GPIO9", false, nullptr, true, true, true, true, true, false, "Default I2C SCL"},
    {10, "GPIO10", false, nullptr, true, true, true, true, true, false, nullptr},
    {11, "GPIO11", false, nullptr, true, true, true, true, true, false, nullptr},
    {12, "GPIO12", false, nullptr, true, true, true, true, true, false, nullptr},
    {13, "GPIO13", false, nullptr, true, true, true, true, true, false, nullptr},
    {14, "GPIO14", false, nullptr, true, true, true, true, true, false, nullptr},
    {15, "GPIO15", false, nullptr, true, true, true, true, true, false, nullptr},
    {16, "GPIO16", false, nullptr, true, true, true, true, true, false, nullptr},
    {17, "GPIO17", false, nullptr, true, true, true, true, true, false, nullptr},
    {18, "GPIO18", false, nullptr, true, true, true, true, true, false, nullptr},
    {19, "GPIO19", true, "USB D-", false, false, false, false, true, false, nullptr},
    {20, "GPIO20", true, "USB D+", false, false, false, false, true, false, nullptr},
    {21, "GPIO21", false, nullptr, true, true, true, false, true, false, nullptr},
    {38, "GPIO38", false, nullptr, true, true, true, false, true, false, nullptr},
    {39, "GPIO39", false, nullptr, true, true, true, false, true, false, nullptr},
    {40, "GPIO40", false, nullptr, true, true, true, false, true, false, nullptr},
    {41, "GPIO41", false, nullptr, true, true, true, false, true, false, nullptr},
    {42, "GPIO42", false, nullptr, true, true, true, false, true, false, nullptr},
    {43, "GPIO43", true, "UART0 TX", false, false, false, false, true, false, nullptr},
    {44, "GPIO44", true, "UART0 RX", false, false, false, false, true, false, nullptr},
    {47, "GPIO47", false, nullptr, true, true, true, false, true, false, nullptr},
    {48, "GPIO48", false, nullptr, true, true, true, false, true, false, "Onboard RGB LED"},
};

// CNC-ESP32 Expansion Board v1 (Isolated I/O + I2C MCP23017/INA219/ADS1115 + 74AHCT125 PWM).
const GpioPinDescriptor kCncExpansionV1Pins[] = {
    {0, "GPIO0", true, "Boot strap button", false, false, false, false, true, false, nullptr},
    {1, "GPIO1", true, "UART0 TX (Controller)", false, false, false, false, false, false, nullptr},
    {3, "GPIO3", true, "UART0 RX (Controller)", false, false, false, false, false, false, nullptr},
    {8, "GPIO8", true, "I2C SDA (MCP23017 / INA219 / ADS1115)", false, false, false, false, true, false, nullptr},
    {9, "GPIO9", true, "I2C SCL (MCP23017 / INA219 / ADS1115)", false, false, false, false, true, false, nullptr},
    {4, "CH4 · TOOL_ID_ADC", false, nullptr, true, false, false, true, false, false, "Tool ID Resistor ADC / 1-Wire"},
    {5, "CH5 · VBUS_SENSE", false, nullptr, true, false, false, true, false, false, "Switched Tool Bus Voltage Sense"},
    {6, "CH6 · IBUS_SENSE", false, nullptr, true, false, false, true, false, false, "Tool Current Shunt Sense"},
    {18, "CH18 · PWM_OUT (5V)", false, nullptr, false, true, true, false, false, false, "Buffered 5V PWM (Hardware Safety Gated)"},
    {100, "IN1 · Opto Tool Setter", false, nullptr, true, false, false, false, false, false, "Optically isolated 5-24V input"},
    {101, "IN2 · Opto Touch Plate", false, nullptr, true, false, false, false, false, false, "Optically isolated 5-24V input"},
    {102, "IN3 · Opto Enclosure", false, nullptr, true, false, false, false, false, false, "Series hardware safety interlock"},
    {103, "IN4 · Opto Tool Lock", false, nullptr, true, false, false, false, false, false, "CNC-UTC-8 connector lock sense"},
    {104, "IN5 · Opto Change Confirm", false, nullptr, true, false, false, false, false, false, "Optically isolated 5-24V input"},
    {105, "IN6 · Opto Aux Input", false, nullptr, true, false, false, false, false, false, "Optically isolated 5-24V input"},
    {108, "OUT1 · High-Side Tool Power", false, nullptr, false, true, false, false, false, false, "Soft-start + Bleeder + eFuse"},
    {109, "OUT2 · PWM Buffer Enable", false, nullptr, false, true, false, false, false, false, "74AHCT125 /OE gate"},
    {110, "OUT3 · Dust Relay", false, nullptr, false, true, false, false, false, false, "Contactor coil driver"},
    {111, "OUT4 · Air Assist", false, nullptr, false, true, false, false, false, false, "Protected 24V MOSFET driver"},
    {112, "OUT5 · Coolant", false, nullptr, false, true, false, false, false, false, "Protected 24V MOSFET driver"},
    {113, "OUT6 · Work Light", false, nullptr, false, true, false, false, false, false, "Protected 24V MOSFET driver"},
    {114, "OUT7 · Status Indicator", false, nullptr, false, true, false, false, false, false, "Protected tower LED driver"},
};

}  // namespace

GpioManager::GpioManager() = default;

void GpioManager::setBoardProfile(BoardProfileId profile) {
  boardProfile_ = profile;
}

const GpioPinDescriptor* GpioManager::getBoardPins(BoardProfileId profile, size_t& count) {
  switch (profile) {
    case BoardProfileId::Esp32Cam:
      count = sizeof(kEsp32CamPins) / sizeof(kEsp32CamPins[0]);
      return kEsp32CamPins;
    case BoardProfileId::Esp32DevKit:
      count = sizeof(kEsp32DevKitPins) / sizeof(kEsp32DevKitPins[0]);
      return kEsp32DevKitPins;
    case BoardProfileId::Esp32S3:
      count = sizeof(kEsp32S3Pins) / sizeof(kEsp32S3Pins[0]);
      return kEsp32S3Pins;
    case BoardProfileId::CncExpansionV1:
      count = sizeof(kCncExpansionV1Pins) / sizeof(kCncExpansionV1Pins[0]);
      return kCncExpansionV1Pins;
  }
  count = 0;
  return nullptr;
}

const GpioPinDescriptor* GpioManager::findPinDescriptor(BoardProfileId profile, uint8_t pin) {
  size_t count = 0;
  const GpioPinDescriptor* pins = getBoardPins(profile, count);
  for (size_t i = 0; i < count; ++i) {
    if (pins[i].pin == pin) {
      return &pins[i];
    }
  }
  return nullptr;
}

bool GpioManager::validatePinConfig(const GpioPinConfig& cfg, std::string& error) const {
  const GpioPinDescriptor* desc = findPinDescriptor(boardProfile_, cfg.pin);
  if (!desc) {
    error = "GPIO pin is not available on selected board profile";
    return false;
  }
  if (desc->reserved) {
    error = std::string("GPIO pin is reserved: ") +
            (desc->reserveReason ? desc->reserveReason : "system");
    return false;
  }
  if (cfg.mode == GpioPinMode::Disabled) {
    return true;
  }

  switch (cfg.mode) {
    case GpioPinMode::DigitalInput:
      if (!desc->canInput) {
        error = "Pin does not support digital input";
        return false;
      }
      break;
    case GpioPinMode::DigitalOutput:
      if (!desc->canOutput) {
        error = "Pin does not support digital output";
        return false;
      }
      break;
    case GpioPinMode::PwmOutput:
      if (!desc->canPwm) {
        error = "Pin does not support PWM output";
        return false;
      }
      if (cfg.pwmFreqHz < 1 || cfg.pwmFreqHz > 40000) {
        error = "PWM frequency must be between 1 and 40000 Hz";
        return false;
      }
      if (cfg.pwmResolutionBits < 1 || cfg.pwmResolutionBits > 16) {
        error = "PWM resolution must be between 1 and 16 bits";
        return false;
      }
      break;
    case GpioPinMode::AnalogInput:
      if (!desc->canAnalog) {
        error = "Pin does not support analog input (ADC)";
        return false;
      }
      break;
    case GpioPinMode::Disabled:
      break;
  }

  if (cfg.pull != GpioPullMode::None && !desc->hasInternalPull) {
    error = "Pin does not have internal pull-up/pull-down resistors";
    return false;
  }

  if (cfg.function != GpioFunction::None) {
    const bool isInputMode =
        (cfg.mode == GpioPinMode::DigitalInput || cfg.mode == GpioPinMode::AnalogInput);
    const bool isOutputMode =
        (cfg.mode == GpioPinMode::DigitalOutput || cfg.mode == GpioPinMode::PwmOutput);
    if (isFunctionInput(cfg.function) && !isInputMode) {
      error = "Selected function requires an input mode";
      return false;
    }
    if (isFunctionOutput(cfg.function) && !isOutputMode) {
      error = "Selected function requires an output mode";
      return false;
    }
    if (isSafetyCriticalOutput(cfg.function) && cfg.safeDefault) {
      error = "Safety-critical output must have safeDefault=false";
      return false;
    }
  }

  if (cfg.debounceMs > 5000) {
    error = "Debounce time must be <= 5000 ms";
    return false;
  }

  return true;
}

bool GpioManager::setConfigurations(const std::vector<GpioPinConfig>& configs, std::string& error) {
  for (size_t i = 0; i < configs.size(); ++i) {
    if (!validatePinConfig(configs[i], error)) {
      return false;
    }
    for (size_t j = i + 1; j < configs.size(); ++j) {
      if (configs[i].pin == configs[j].pin) {
        error = "Duplicate GPIO pin in configuration";
        return false;
      }
      if (configs[i].function != GpioFunction::None &&
          configs[i].function == configs[j].function) {
        error = "Duplicate GPIO function assignment";
        return false;
      }
    }
  }

  configs_.clear();
  for (const auto& cfg : configs) {
    if (cfg.mode != GpioPinMode::Disabled) {
      configs_.push_back(cfg);
    }
  }
  rebuildRuntimeStates();
  applyAllSafeDefaults();
  return true;
}

void GpioManager::clearConfigurations() {
  configs_.clear();
  states_.clear();
}

void GpioManager::rebuildRuntimeStates() {
  states_.clear();
  states_.reserve(configs_.size());
  for (const auto& cfg : configs_) {
    GpioRuntimeState st;
    st.pin = cfg.pin;
    st.outputLogical = cfg.safeDefault;
    st.pwmDuty = cfg.pwmSafeDuty;
    states_.push_back(st);
  }
}

const GpioPinConfig* GpioManager::findConfigByPin(uint8_t pin) const {
  for (const auto& cfg : configs_) {
    if (cfg.pin == pin) {
      return &cfg;
    }
  }
  return nullptr;
}

const GpioPinConfig* GpioManager::findConfigByFunction(GpioFunction fn) const {
  if (fn == GpioFunction::None) {
    return nullptr;
  }
  for (const auto& cfg : configs_) {
    if (cfg.function == fn) {
      return &cfg;
    }
  }
  return nullptr;
}

const GpioRuntimeState* GpioManager::getRuntimeState(uint8_t pin) const {
  for (const auto& st : states_) {
    if (st.pin == pin) {
      return &st;
    }
  }
  return nullptr;
}

GpioRuntimeState* GpioManager::findMutableState(uint8_t pin) {
  for (auto& st : states_) {
    if (st.pin == pin) {
      return &st;
    }
  }
  return nullptr;
}

bool GpioManager::updateDigitalInput(uint8_t pin, bool rawLevel, uint32_t nowMs) {
  const GpioPinConfig* cfg = findConfigByPin(pin);
  GpioRuntimeState* st = findMutableState(pin);
  if (!cfg || !st || cfg->mode != GpioPinMode::DigitalInput) {
    return false;
  }

  st->rawLevel = rawLevel;
  if (!st->debounceInitialized) {
    st->debounceInitialized = true;
    st->debouncedLevel = rawLevel;
    st->pendingLevel = rawLevel;
    st->lastBounceMs = nowMs;
    st->logicalState = cfg->activeLow ? !rawLevel : rawLevel;
    return true;
  }

  if (rawLevel != st->pendingLevel) {
    st->pendingLevel = rawLevel;
    st->lastBounceMs = nowMs;
    return false;
  }

  if (rawLevel != st->debouncedLevel &&
      static_cast<uint32_t>(nowMs - st->lastBounceMs) >= cfg->debounceMs) {
    st->debouncedLevel = rawLevel;
    st->logicalState = cfg->activeLow ? !rawLevel : rawLevel;
    return true;
  }

  return false;
}

bool GpioManager::updateAnalogInput(uint8_t pin, uint16_t rawAdc) {
  const GpioPinConfig* cfg = findConfigByPin(pin);
  GpioRuntimeState* st = findMutableState(pin);
  if (!cfg || !st || cfg->mode != GpioPinMode::AnalogInput) {
    return false;
  }

  st->rawAnalog = rawAdc;
  if (!st->analogInitialized) {
    st->analogInitialized = true;
    st->filteredAnalog = rawAdc;
  } else {
    const uint32_t alpha = cfg->analogAlpha == 0 ? 1 : cfg->analogAlpha;
    const uint32_t filtered =
        (alpha * rawAdc + (256U - alpha) * st->filteredAnalog) >> 8;
    st->filteredAnalog = static_cast<uint16_t>(filtered);
  }
  st->logicalState = st->filteredAnalog > 2048;
  return true;
}

bool GpioManager::computePhysicalOutputLevel(const GpioPinConfig& cfg, bool logicalActive) {
  return cfg.activeLow ? !logicalActive : logicalActive;
}

bool GpioManager::setOutputLogical(uint8_t pin, bool logicalActive, uint16_t pwmDuty) {
  const GpioPinConfig* cfg = findConfigByPin(pin);
  GpioRuntimeState* st = findMutableState(pin);
  if (!cfg || !st) {
    return false;
  }
  if (cfg->mode != GpioPinMode::DigitalOutput && cfg->mode != GpioPinMode::PwmOutput) {
    return false;
  }
  st->outputLogical = logicalActive;
  st->logicalState = logicalActive;
  if (cfg->mode == GpioPinMode::PwmOutput) {
    const uint16_t maxDuty = static_cast<uint16_t>((1U << cfg->pwmResolutionBits) - 1U);
    st->pwmDuty = logicalActive ? (pwmDuty > maxDuty ? maxDuty : pwmDuty) : 0;
  }
  return true;
}

void GpioManager::applyAllSafeDefaults() {
  for (const auto& cfg : configs_) {
    if (cfg.mode == GpioPinMode::DigitalOutput || cfg.mode == GpioPinMode::PwmOutput) {
      GpioRuntimeState* st = findMutableState(cfg.pin);
      if (st) {
        st->outputLogical = cfg.safeDefault;
        st->logicalState = cfg.safeDefault;
        st->pwmDuty = cfg.pwmSafeDuty;
      }
    }
  }
}

const char* GpioManager::boardProfileToString(BoardProfileId id) {
  switch (id) {
    case BoardProfileId::Esp32Cam:
      return "esp32cam";
    case BoardProfileId::Esp32DevKit:
      return "esp32-devkit";
    case BoardProfileId::Esp32S3:
      return "esp32-s3";
    case BoardProfileId::CncExpansionV1:
      return "cnc-expansion-v1";
  }
  return "esp32cam";
}

bool GpioManager::parseBoardProfile(const char* str, BoardProfileId& out) {
  if (!str) return false;
  if (std::strcmp(str, "esp32cam") == 0) {
    out = BoardProfileId::Esp32Cam;
    return true;
  }
  if (std::strcmp(str, "esp32-devkit") == 0) {
    out = BoardProfileId::Esp32DevKit;
    return true;
  }
  if (std::strcmp(str, "esp32-s3") == 0) {
    out = BoardProfileId::Esp32S3;
    return true;
  }
  if (std::strcmp(str, "cnc-expansion-v1") == 0 || std::strcmp(str, "expansion") == 0) {
    out = BoardProfileId::CncExpansionV1;
    return true;
  }
  return false;
}

const char* GpioManager::pinModeToString(GpioPinMode mode) {
  switch (mode) {
    case GpioPinMode::Disabled:
      return "disabled";
    case GpioPinMode::DigitalInput:
      return "digital_input";
    case GpioPinMode::DigitalOutput:
      return "digital_output";
    case GpioPinMode::PwmOutput:
      return "pwm_output";
    case GpioPinMode::AnalogInput:
      return "analog_input";
  }
  return "disabled";
}

bool GpioManager::parsePinMode(const char* str, GpioPinMode& out) {
  if (!str) return false;
  if (std::strcmp(str, "disabled") == 0) {
    out = GpioPinMode::Disabled;
    return true;
  }
  if (std::strcmp(str, "digital_input") == 0) {
    out = GpioPinMode::DigitalInput;
    return true;
  }
  if (std::strcmp(str, "digital_output") == 0) {
    out = GpioPinMode::DigitalOutput;
    return true;
  }
  if (std::strcmp(str, "pwm_output") == 0) {
    out = GpioPinMode::PwmOutput;
    return true;
  }
  if (std::strcmp(str, "analog_input") == 0) {
    out = GpioPinMode::AnalogInput;
    return true;
  }
  return false;
}

const char* GpioManager::pullModeToString(GpioPullMode pull) {
  switch (pull) {
    case GpioPullMode::None:
      return "none";
    case GpioPullMode::PullUp:
      return "pull_up";
    case GpioPullMode::PullDown:
      return "pull_down";
  }
  return "none";
}

bool GpioManager::parsePullMode(const char* str, GpioPullMode& out) {
  if (!str) return false;
  if (std::strcmp(str, "none") == 0) {
    out = GpioPullMode::None;
    return true;
  }
  if (std::strcmp(str, "pull_up") == 0) {
    out = GpioPullMode::PullUp;
    return true;
  }
  if (std::strcmp(str, "pull_down") == 0) {
    out = GpioPullMode::PullDown;
    return true;
  }
  return false;
}

const char* GpioManager::functionToString(GpioFunction fn) {
  switch (fn) {
    case GpioFunction::None:
      return "none";
    case GpioFunction::ToolSetter:
      return "tool_setter";
    case GpioFunction::TouchPlate:
      return "touch_plate";
    case GpioFunction::ToolChangeConfirm:
      return "tool_change_confirm";
    case GpioFunction::ToolConnected:
      return "tool_connected";
    case GpioFunction::ToolId:
      return "tool_id";
    case GpioFunction::EnclosureStatus:
      return "enclosure_status";
    case GpioFunction::ToolPower:
      return "tool_power";
    case GpioFunction::PwmEnable:
      return "pwm_enable";
    case GpioFunction::DustExtraction:
      return "dust_extraction";
    case GpioFunction::AirAssist:
      return "air_assist";
    case GpioFunction::Coolant:
      return "coolant";
    case GpioFunction::WorkLight:
      return "work_light";
    case GpioFunction::StatusIndicator:
      return "status_indicator";
  }
  return "none";
}

bool GpioManager::parseFunction(const char* str, GpioFunction& out) {
  if (!str) return false;
  if (std::strcmp(str, "none") == 0) { out = GpioFunction::None; return true; }
  if (std::strcmp(str, "tool_setter") == 0) { out = GpioFunction::ToolSetter; return true; }
  if (std::strcmp(str, "touch_plate") == 0) { out = GpioFunction::TouchPlate; return true; }
  if (std::strcmp(str, "tool_change_confirm") == 0) { out = GpioFunction::ToolChangeConfirm; return true; }
  if (std::strcmp(str, "tool_connected") == 0) { out = GpioFunction::ToolConnected; return true; }
  if (std::strcmp(str, "tool_id") == 0) { out = GpioFunction::ToolId; return true; }
  if (std::strcmp(str, "enclosure_status") == 0) { out = GpioFunction::EnclosureStatus; return true; }
  if (std::strcmp(str, "tool_power") == 0) { out = GpioFunction::ToolPower; return true; }
  if (std::strcmp(str, "pwm_enable") == 0) { out = GpioFunction::PwmEnable; return true; }
  if (std::strcmp(str, "dust_extraction") == 0) { out = GpioFunction::DustExtraction; return true; }
  if (std::strcmp(str, "air_assist") == 0) { out = GpioFunction::AirAssist; return true; }
  if (std::strcmp(str, "coolant") == 0) { out = GpioFunction::Coolant; return true; }
  if (std::strcmp(str, "work_light") == 0) { out = GpioFunction::WorkLight; return true; }
  if (std::strcmp(str, "status_indicator") == 0) { out = GpioFunction::StatusIndicator; return true; }
  return false;
}

bool GpioManager::isFunctionInput(GpioFunction fn) {
  switch (fn) {
    case GpioFunction::ToolSetter:
    case GpioFunction::TouchPlate:
    case GpioFunction::ToolChangeConfirm:
    case GpioFunction::ToolConnected:
    case GpioFunction::ToolId:
    case GpioFunction::EnclosureStatus:
      return true;
    default:
      return false;
  }
}

bool GpioManager::isFunctionOutput(GpioFunction fn) {
  switch (fn) {
    case GpioFunction::ToolPower:
    case GpioFunction::PwmEnable:
    case GpioFunction::DustExtraction:
    case GpioFunction::AirAssist:
    case GpioFunction::Coolant:
    case GpioFunction::WorkLight:
    case GpioFunction::StatusIndicator:
      return true;
    default:
      return false;
  }
}

bool GpioManager::isSafetyCriticalOutput(GpioFunction fn) {
  switch (fn) {
    case GpioFunction::ToolPower:
    case GpioFunction::PwmEnable:
      return true;
    default:
      return false;
  }
}
