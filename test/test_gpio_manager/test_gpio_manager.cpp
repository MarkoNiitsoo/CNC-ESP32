#include <unity.h>
#include "../../src/gpio_manager.cpp"

void setUp(void) {}
void tearDown(void) {}

void test_board_profiles_and_reserved_pins(void) {
  GpioManager mgr;
  mgr.setBoardProfile(BoardProfileId::Esp32Cam);

  const GpioPinDescriptor* gpio1 = GpioManager::findPinDescriptor(BoardProfileId::Esp32Cam, 1);
  TEST_ASSERT_NOT_NULL(gpio1);
  TEST_ASSERT_TRUE(gpio1->reserved);

  const GpioPinDescriptor* gpio13 = GpioManager::findPinDescriptor(BoardProfileId::Esp32Cam, 13);
  TEST_ASSERT_NOT_NULL(gpio13);
  TEST_ASSERT_FALSE(gpio13->reserved);
  TEST_ASSERT_TRUE(gpio13->canInput);
  TEST_ASSERT_TRUE(gpio13->canOutput);
  TEST_ASSERT_TRUE(gpio13->canPwm);
  TEST_ASSERT_TRUE(gpio13->canAnalog);

  const GpioPinDescriptor* gpio33 = GpioManager::findPinDescriptor(BoardProfileId::Esp32Cam, 33);
  TEST_ASSERT_NOT_NULL(gpio33);
  TEST_ASSERT_FALSE(gpio33->reserved);
  TEST_ASSERT_FALSE(gpio33->canInput);
  TEST_ASSERT_TRUE(gpio33->canOutput);
  TEST_ASSERT_TRUE(gpio33->activeLowHardware);

  const GpioPinDescriptor* devkit34 =
      GpioManager::findPinDescriptor(BoardProfileId::Esp32DevKit, 34);
  TEST_ASSERT_NOT_NULL(devkit34);
  TEST_ASSERT_TRUE(devkit34->canInput);
  TEST_ASSERT_FALSE(devkit34->canOutput);
  TEST_ASSERT_FALSE(devkit34->hasInternalPull);

  const GpioPinDescriptor* s3_48 = GpioManager::findPinDescriptor(BoardProfileId::Esp32S3, 48);
  TEST_ASSERT_NOT_NULL(s3_48);
  TEST_ASSERT_FALSE(s3_48->reserved);
  TEST_ASSERT_TRUE(s3_48->canOutput);
}

void test_validation_rejects_reserved_and_invalid_modes(void) {
  GpioManager mgr;
  mgr.setBoardProfile(BoardProfileId::Esp32Cam);
  std::string err;

  GpioPinConfig reservedCfg;
  reservedCfg.pin = 14;  // SD_MMC CLK
  reservedCfg.mode = GpioPinMode::DigitalOutput;
  TEST_ASSERT_FALSE(mgr.validatePinConfig(reservedCfg, err));

  GpioPinConfig inputOn33;
  inputOn33.pin = 33;  // output-only on ESP32-CAM
  inputOn33.mode = GpioPinMode::DigitalInput;
  TEST_ASSERT_FALSE(mgr.validatePinConfig(inputOn33, err));

  mgr.setBoardProfile(BoardProfileId::Esp32DevKit);
  GpioPinConfig pullOn34;
  pullOn34.pin = 34;  // input-only, no internal pull
  pullOn34.mode = GpioPinMode::DigitalInput;
  pullOn34.pull = GpioPullMode::PullUp;
  TEST_ASSERT_FALSE(mgr.validatePinConfig(pullOn34, err));

  GpioPinConfig dirMismatch;
  dirMismatch.pin = 13;
  dirMismatch.mode = GpioPinMode::DigitalOutput;
  dirMismatch.function = GpioFunction::ToolSetter;  // input function on output mode
  TEST_ASSERT_FALSE(mgr.validatePinConfig(dirMismatch, err));
}

void test_safety_critical_outputs_require_safe_default_false(void) {
  GpioManager mgr;
  mgr.setBoardProfile(BoardProfileId::Esp32Cam);
  std::string err;

  GpioPinConfig unsafePower;
  unsafePower.pin = 13;
  unsafePower.mode = GpioPinMode::DigitalOutput;
  unsafePower.function = GpioFunction::ToolPower;
  unsafePower.safeDefault = true;
  TEST_ASSERT_FALSE(mgr.validatePinConfig(unsafePower, err));

  unsafePower.safeDefault = false;
  TEST_ASSERT_TRUE(mgr.validatePinConfig(unsafePower, err));

  GpioPinConfig unsafePwmEnable;
  unsafePwmEnable.pin = 12;
  unsafePwmEnable.mode = GpioPinMode::DigitalOutput;
  unsafePwmEnable.function = GpioFunction::PwmEnable;
  unsafePwmEnable.safeDefault = true;
  TEST_ASSERT_FALSE(mgr.validatePinConfig(unsafePwmEnable, err));
}

void test_duplicate_pin_and_function_rejected(void) {
  GpioManager mgr;
  mgr.setBoardProfile(BoardProfileId::Esp32DevKit);
  std::string err;

  GpioPinConfig c1;
  c1.pin = 13;
  c1.mode = GpioPinMode::DigitalInput;
  c1.function = GpioFunction::TouchPlate;

  GpioPinConfig c2;
  c2.pin = 13;
  c2.mode = GpioPinMode::DigitalInput;
  c2.function = GpioFunction::ToolSetter;
  TEST_ASSERT_FALSE(mgr.setConfigurations({c1, c2}, err));

  c2.pin = 14;
  c2.function = GpioFunction::TouchPlate;  // duplicate function
  TEST_ASSERT_FALSE(mgr.setConfigurations({c1, c2}, err));

  c2.function = GpioFunction::ToolSetter;
  TEST_ASSERT_TRUE(mgr.setConfigurations({c1, c2}, err));
  TEST_ASSERT_EQUAL_UINT32(2, mgr.getConfigurations().size());
}

void test_digital_input_debounce_and_no_nc_logic(void) {
  GpioManager mgr;
  mgr.setBoardProfile(BoardProfileId::Esp32Cam);
  std::string err;

  GpioPinConfig ncProbe;
  ncProbe.pin = 13;
  ncProbe.mode = GpioPinMode::DigitalInput;
  ncProbe.function = GpioFunction::ToolSetter;
  ncProbe.activeLow = true;  // NC: raw LOW -> logical true (triggered)
  ncProbe.debounceMs = 25;
  TEST_ASSERT_TRUE(mgr.setConfigurations({ncProbe}, err));

  // Initial sample sets baseline immediately
  TEST_ASSERT_TRUE(mgr.updateDigitalInput(13, true, 100));
  const GpioRuntimeState* st = mgr.getRuntimeState(13);
  TEST_ASSERT_NOT_NULL(st);
  TEST_ASSERT_FALSE(st->logicalState);

  // Bounce to false at t=110 (not yet debounced)
  TEST_ASSERT_FALSE(mgr.updateDigitalInput(13, false, 110));
  TEST_ASSERT_FALSE(mgr.getRuntimeState(13)->logicalState);

  // Still false at t=125 (< 25ms since t=110)
  TEST_ASSERT_FALSE(mgr.updateDigitalInput(13, false, 125));
  TEST_ASSERT_FALSE(mgr.getRuntimeState(13)->logicalState);

  // Stable false at t=135 (>= 25ms)
  TEST_ASSERT_TRUE(mgr.updateDigitalInput(13, false, 135));
  TEST_ASSERT_TRUE(mgr.getRuntimeState(13)->logicalState);
}

void test_analog_ema_filtering_and_output_safe_defaults(void) {
  GpioManager mgr;
  mgr.setBoardProfile(BoardProfileId::Esp32DevKit);
  std::string err;

  GpioPinConfig analogId;
  analogId.pin = 34;
  analogId.mode = GpioPinMode::AnalogInput;
  analogId.function = GpioFunction::ToolId;
  analogId.analogAlpha = 64;  // 64/256 = 0.25

  GpioPinConfig activeLowRelay;
  activeLowRelay.pin = 25;
  activeLowRelay.mode = GpioPinMode::DigitalOutput;
  activeLowRelay.function = GpioFunction::ToolPower;
  activeLowRelay.activeLow = true;
  activeLowRelay.safeDefault = false;

  GpioPinConfig pwmOut;
  pwmOut.pin = 26;
  pwmOut.mode = GpioPinMode::PwmOutput;
  pwmOut.function = GpioFunction::WorkLight;
  pwmOut.pwmFreqHz = 5000;
  pwmOut.pwmResolutionBits = 8;
  pwmOut.pwmSafeDuty = 0;

  TEST_ASSERT_TRUE(mgr.setConfigurations({analogId, activeLowRelay, pwmOut}, err));

  // Analog EMA
  TEST_ASSERT_TRUE(mgr.updateAnalogInput(34, 1000));
  TEST_ASSERT_EQUAL_UINT16(1000, mgr.getRuntimeState(34)->filteredAnalog);
  TEST_ASSERT_TRUE(mgr.updateAnalogInput(34, 2000));
  // (64 * 2000 + 192 * 1000) / 256 = 1250
  TEST_ASSERT_EQUAL_UINT16(1250, mgr.getRuntimeState(34)->filteredAnalog);

  // Active-low output physical level
  TEST_ASSERT_TRUE(GpioManager::computePhysicalOutputLevel(activeLowRelay, false));
  TEST_ASSERT_FALSE(GpioManager::computePhysicalOutputLevel(activeLowRelay, true));

  // Output toggle and safe reset
  TEST_ASSERT_TRUE(mgr.setOutputLogical(25, true, 0));
  TEST_ASSERT_TRUE(mgr.setOutputLogical(26, true, 200));
  TEST_ASSERT_TRUE(mgr.getRuntimeState(25)->outputLogical);
  TEST_ASSERT_EQUAL_UINT16(200, mgr.getRuntimeState(26)->pwmDuty);

  mgr.applyAllSafeDefaults();
  TEST_ASSERT_FALSE(mgr.getRuntimeState(25)->outputLogical);
  TEST_ASSERT_FALSE(mgr.getRuntimeState(26)->outputLogical);
  TEST_ASSERT_EQUAL_UINT16(0, mgr.getRuntimeState(26)->pwmDuty);
}

void test_cnc_expansion_v1_board_profile() {
  BoardProfileId parsed = BoardProfileId::Esp32Cam;
  TEST_ASSERT_TRUE(GpioManager::parseBoardProfile("cnc-expansion-v1", parsed));
  TEST_ASSERT_EQUAL(static_cast<int>(BoardProfileId::CncExpansionV1), static_cast<int>(parsed));
  TEST_ASSERT_EQUAL_STRING("cnc-expansion-v1", GpioManager::boardProfileToString(BoardProfileId::CncExpansionV1));

  GpioManager mgr;
  mgr.setBoardProfile(BoardProfileId::CncExpansionV1);
  std::string err;

  // Opto-isolated input 100 (IN1) rejects output mode
  GpioPinConfig badOut;
  badOut.pin = 100;
  badOut.mode = GpioPinMode::DigitalOutput;
  TEST_ASSERT_FALSE(mgr.validatePinConfig(badOut, err));

  // Opto-isolated input 100 (IN1) accepts ToolSetter input
  GpioPinConfig in1;
  in1.pin = 100;
  in1.mode = GpioPinMode::DigitalInput;
  in1.function = GpioFunction::ToolSetter;
  in1.activeLow = true;
  TEST_ASSERT_TRUE(mgr.validatePinConfig(in1, err));

  // Protected high-side ToolPower output 108 (OUT1) enforces safeDefault=false
  GpioPinConfig out1;
  out1.pin = 108;
  out1.mode = GpioPinMode::DigitalOutput;
  out1.function = GpioFunction::ToolPower;
  out1.safeDefault = true;
  TEST_ASSERT_FALSE(mgr.validatePinConfig(out1, err));
  out1.safeDefault = false;
  TEST_ASSERT_TRUE(mgr.validatePinConfig(out1, err));

  // Buffered 5V PWM pin 18 and analog telemetry pins 4, 5, 6
  GpioPinConfig pwmPin;
  pwmPin.pin = 18;
  pwmPin.mode = GpioPinMode::PwmOutput;
  pwmPin.function = GpioFunction::PwmEnable;
  pwmPin.safeDefault = false;
  TEST_ASSERT_TRUE(mgr.validatePinConfig(pwmPin, err));

  GpioPinConfig adcPin;
  adcPin.pin = 4;
  adcPin.mode = GpioPinMode::AnalogInput;
  adcPin.function = GpioFunction::ToolId;
  TEST_ASSERT_TRUE(mgr.validatePinConfig(adcPin, err));
}

int main(int argc, char** argv) {
  UNITY_BEGIN();
  RUN_TEST(test_board_profiles_and_reserved_pins);
  RUN_TEST(test_validation_rejects_reserved_and_invalid_modes);
  RUN_TEST(test_safety_critical_outputs_require_safe_default_false);
  RUN_TEST(test_duplicate_pin_and_function_rejected);
  RUN_TEST(test_digital_input_debounce_and_no_nc_logic);
  RUN_TEST(test_analog_ema_filtering_and_output_safe_defaults);
  RUN_TEST(test_cnc_expansion_v1_board_profile);
  return UNITY_END();
}
