#include <unity.h>
#include "../../src/probe_engine.cpp"

void setUp(void) {}
void tearDown(void) {}

void test_default_config_and_validation(void) {
  ProbeConfig cfg = ProbeEngine::defaultConfig();
  std::string err;
  TEST_ASSERT_TRUE(ProbeEngine::validateConfig(cfg, err));
  TEST_ASSERT_EQUAL_UINT32(3, cfg.stages.size());
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.5f, cfg.stages[0].stepMm);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.05f, cfg.stages[1].stepMm);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.01f, cfg.stages[2].stepMm);

  ProbeConfig badHybrid = cfg;
  badHybrid.mode = ProbeMode::Hybrid;
  badHybrid.hybridOutputPin = 0;
  TEST_ASSERT_FALSE(ProbeEngine::validateConfig(badHybrid, err));

  ProbeConfig nonMonotonic = cfg;
  nonMonotonic.stages[1].stepMm = 0.6f;
  TEST_ASSERT_FALSE(ProbeEngine::validateConfig(nonMonotonic, err));
}

void test_initial_triggered_aborts_immediately(void) {
  ProbeEngine engine;
  ProbeConfig cfg = ProbeEngine::defaultConfig();
  cfg.mode = ProbeMode::External;
  std::string err;
  TEST_ASSERT_FALSE(engine.start(cfg, 'Z', 10.0f, 50.0f, true, true, false, 1000, err));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ProbeState::Failed), static_cast<int>(engine.state()));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ProbeErrorCode::AlreadyTriggered),
                        static_cast<int>(engine.result().errorCode));
}

void test_external_multistage_probe_and_release_checks(void) {
  ProbeEngine engine;
  ProbeConfig cfg = ProbeEngine::defaultConfig();
  cfg.mode = ProbeMode::External;
  cfg.signalSource = ProbeSignalSource::TouchPlate;
  std::string err;
  TEST_ASSERT_TRUE(engine.start(cfg, 'Z', 5.0f, 45.0f, false, false, false, 1000, err));
  TEST_ASSERT_TRUE(engine.isActive());

  // Stage 0 (0.5mm): 1st step miss, 2nd step hit
  TEST_ASSERT_EQUAL_INT(ProbeActionType::SendGcode, engine.nextAction().type);
  engine.onStepResult(true, false, 4.5f, 44.5f, "ok", 1050);
  TEST_ASSERT_EQUAL_INT(ProbeState::SteppingDown, engine.state());

  engine.onStepResult(true, true, 4.0f, 44.0f, "ok", 1100);
  TEST_ASSERT_EQUAL_INT(ProbeState::RetractingForRelease, engine.state());

  // Retract releases contact
  engine.onStepResult(true, false, 5.5f, 45.5f, "ok", 1150);
  TEST_ASSERT_EQUAL_INT(ProbeState::SteppingDown, engine.state());
  TEST_ASSERT_EQUAL_UINT8(1, engine.currentStageIndex());

  // Stage 1 (0.05mm): hit -> retract -> release
  engine.onStepResult(true, true, 4.05f, 44.05f, "ok", 1200);
  TEST_ASSERT_EQUAL_INT(ProbeState::RetractingForRelease, engine.state());
  engine.onStepResult(true, false, 4.55f, 44.55f, "ok", 1250);
  TEST_ASSERT_EQUAL_UINT8(2, engine.currentStageIndex());

  // Stage 2 (0.01mm): hit -> final retract -> succeeded
  engine.onStepResult(true, true, 4.01f, 44.01f, "ok", 1300);
  TEST_ASSERT_EQUAL_INT(ProbeState::FinalRetract, engine.state());
  engine.onStepResult(true, false, 6.01f, 46.01f, "ok", 1350);
  TEST_ASSERT_EQUAL_INT(ProbeState::Succeeded, engine.state());
  TEST_ASSERT_TRUE(engine.result().ok);
  TEST_ASSERT_EQUAL_UINT8(3, engine.result().stagesCompleted);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 4.01f, engine.result().triggerWorkZ);
}

void test_stuck_probe_and_max_travel_and_comm_error(void) {
  ProbeEngine engine;
  ProbeConfig cfg = ProbeEngine::defaultConfig();
  cfg.mode = ProbeMode::External;
  std::string err;

  // Stuck probe on retract
  TEST_ASSERT_TRUE(engine.start(cfg, 'Z', 5.0f, 45.0f, false, false, false, 100, err));
  engine.onStepResult(true, true, 4.5f, 44.5f, "ok", 120);
  TEST_ASSERT_EQUAL_INT(ProbeState::RetractingForRelease, engine.state());
  engine.onStepResult(true, true, 6.0f, 46.0f, "ok", 140);
  TEST_ASSERT_EQUAL_INT(ProbeState::Failed, engine.state());
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ProbeErrorCode::StuckTriggered),
                        static_cast<int>(engine.result().errorCode));

  // Max travel exceeded
  cfg.maxTravelMm = 0.8f;
  TEST_ASSERT_TRUE(engine.start(cfg, 'Z', 5.0f, 45.0f, false, false, false, 200, err));
  engine.onStepResult(true, false, 4.5f, 44.5f, "ok", 220);
  TEST_ASSERT_EQUAL_INT(ProbeState::Failed, engine.state());
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ProbeErrorCode::MaxTravelExceeded),
                        static_cast<int>(engine.result().errorCode));

  // Comm error
  cfg.maxTravelMm = 30.0f;
  TEST_ASSERT_TRUE(engine.start(cfg, 'Z', 5.0f, 45.0f, false, false, false, 300, err));
  engine.onStepResult(false, false, 5.0f, 45.0f, "", 320);
  TEST_ASSERT_EQUAL_INT(ProbeState::Failed, engine.state());
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ProbeErrorCode::CommError),
                        static_cast<int>(engine.result().errorCode));
}

void test_native_grbl_prb_parsing_and_repeatability(void) {
  ProbeEngine engine;
  ProbeConfig cfg = ProbeEngine::defaultConfig();
  cfg.mode = ProbeMode::Native;
  std::string err;
  TEST_ASSERT_TRUE(engine.start(cfg, 'Z', 10.0f, 50.0f, false, true, true, 100, err));
  engine.onStepResult(true, false, 10.0f, 50.0f, "[PRB:0.000,0.000,44.250:1]\nok", 150);
  TEST_ASSERT_EQUAL_INT(ProbeState::FinalRetract, engine.state());
  engine.onStepResult(true, false, 6.25f, 46.25f, "ok", 200);
  TEST_ASSERT_EQUAL_INT(ProbeState::Succeeded, engine.state());
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 44.25f, engine.result().triggerMachineZ);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 4.25f, engine.result().triggerWorkZ);

  auto repPass = ProbeEngine::computeRepeatabilityStats({4.250f, 4.255f, 4.248f}, 0.02f);
  TEST_ASSERT_TRUE(repPass.valid);
  TEST_ASSERT_TRUE(repPass.passed);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.007f, repPass.spreadMm);

  auto repFail = ProbeEngine::computeRepeatabilityStats({4.20f, 4.30f}, 0.05f);
  TEST_ASSERT_TRUE(repFail.valid);
  TEST_ASSERT_FALSE(repFail.passed);
}

int main(int argc, char** argv) {
  UNITY_BEGIN();
  RUN_TEST(test_default_config_and_validation);
  RUN_TEST(test_initial_triggered_aborts_immediately);
  RUN_TEST(test_external_multistage_probe_and_release_checks);
  RUN_TEST(test_stuck_probe_and_max_travel_and_comm_error);
  RUN_TEST(test_native_grbl_prb_parsing_and_repeatability);
  return UNITY_END();
}
