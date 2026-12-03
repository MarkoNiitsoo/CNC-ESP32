#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

enum class BoardProfileId : uint8_t {
  Esp32Cam = 0,
  Esp32DevKit = 1,
  Esp32S3 = 2,
  CncExpansionV1 = 3
};

enum class GpioPinMode : uint8_t {
  Disabled = 0,
  DigitalInput = 1,
  DigitalOutput = 2,
  PwmOutput = 3,
  AnalogInput = 4
};

enum class GpioPullMode : uint8_t {
  None = 0,
  PullUp = 1,
  PullDown = 2
};

enum class GpioFunction : uint8_t {
  None = 0,
  ToolSetter = 1,
  TouchPlate = 2,
  ToolChangeConfirm = 3,
  ToolConnected = 4,
  ToolId = 5,
  EnclosureStatus = 6,
  ToolPower = 7,
  PwmEnable = 8,
  DustExtraction = 9,
  AirAssist = 10,
  Coolant = 11,
  WorkLight = 12,
  StatusIndicator = 13
};

struct GpioPinDescriptor {
  uint8_t pin;
  const char* label;
  bool reserved;
  const char* reserveReason;
  bool canInput;
  bool canOutput;
  bool canPwm;
  bool canAnalog;
  bool hasInternalPull;
  bool activeLowHardware;
  const char* warning;
};

struct GpioPinConfig {
  uint8_t pin = 0;
  GpioFunction function = GpioFunction::None;
  GpioPinMode mode = GpioPinMode::Disabled;
  GpioPullMode pull = GpioPullMode::None;
  bool activeLow = false;       // true = NC / inverted logic, false = NO / active-HIGH
  bool safeDefault = false;     // logical safe startup/E-stop state for outputs
  uint16_t debounceMs = 20;     // input debounce (ms)
  uint8_t analogAlpha = 32;     // EMA filter weight (1..255, /256)
  uint32_t pwmFreqHz = 5000;    // PWM frequency (1..40000 Hz)
  uint8_t pwmResolutionBits = 8;
  uint16_t pwmSafeDuty = 0;     // safe duty cycle on boot / E-stop
  std::string customName;
};

struct GpioRuntimeState {
  uint8_t pin = 0;
  bool rawLevel = false;
  bool debouncedLevel = false;
  bool logicalState = false;
  bool pendingLevel = false;
  uint32_t lastBounceMs = 0;
  bool debounceInitialized = false;
  uint16_t rawAnalog = 0;
  uint16_t filteredAnalog = 0;
  bool analogInitialized = false;
  bool outputLogical = false;
  uint16_t pwmDuty = 0;
};

class GpioManager {
 public:
  GpioManager();

  void setBoardProfile(BoardProfileId profile);
  BoardProfileId getBoardProfile() const { return boardProfile_; }

  static const GpioPinDescriptor* getBoardPins(BoardProfileId profile, size_t& count);
  static const GpioPinDescriptor* findPinDescriptor(BoardProfileId profile, uint8_t pin);

  bool validatePinConfig(const GpioPinConfig& cfg, std::string& error) const;
  bool setConfigurations(const std::vector<GpioPinConfig>& configs, std::string& error);
  void clearConfigurations();

  const std::vector<GpioPinConfig>& getConfigurations() const { return configs_; }
  const GpioPinConfig* findConfigByPin(uint8_t pin) const;
  const GpioPinConfig* findConfigByFunction(GpioFunction fn) const;
  const GpioRuntimeState* getRuntimeState(uint8_t pin) const;

  bool updateDigitalInput(uint8_t pin, bool rawLevel, uint32_t nowMs);
  bool updateAnalogInput(uint8_t pin, uint16_t rawAdc);
  static bool computePhysicalOutputLevel(const GpioPinConfig& cfg, bool logicalActive);
  bool setOutputLogical(uint8_t pin, bool logicalActive, uint16_t pwmDuty = 0);
  void applyAllSafeDefaults();

  static const char* boardProfileToString(BoardProfileId id);
  static bool parseBoardProfile(const char* str, BoardProfileId& out);

  static const char* pinModeToString(GpioPinMode mode);
  static bool parsePinMode(const char* str, GpioPinMode& out);

  static const char* pullModeToString(GpioPullMode pull);
  static bool parsePullMode(const char* str, GpioPullMode& out);

  static const char* functionToString(GpioFunction fn);
  static bool parseFunction(const char* str, GpioFunction& out);
  static bool isFunctionInput(GpioFunction fn);
  static bool isFunctionOutput(GpioFunction fn);
  static bool isSafetyCriticalOutput(GpioFunction fn);

 private:
  BoardProfileId boardProfile_ = BoardProfileId::Esp32Cam;
  std::vector<GpioPinConfig> configs_;
  std::vector<GpioRuntimeState> states_;

  GpioRuntimeState* findMutableState(uint8_t pin);
  void rebuildRuntimeStates();
};
