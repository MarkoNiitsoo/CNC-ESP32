#include <unity.h>

#include "../../src/controller_adapter.cpp"

void setUp() {}
void tearDown() {}

void test_marlin_adapter_commands_and_capabilities() {
  const IControllerAdapter &marlin = getControllerAdapter(ControllerType::Marlin);
  TEST_ASSERT_EQUAL_STRING("marlin", marlin.typeName());
  TEST_ASSERT_EQUAL_UINT32(250000, marlin.defaultBaudrate());

  ControllerCapabilities caps = marlin.defaultCapabilities();
  TEST_ASSERT_TRUE(caps.marlinMotionConfig);
  TEST_ASSERT_FALSE(caps.grblSettings);
  TEST_ASSERT_FALSE(caps.realtimeStatus);
  TEST_ASSERT_FALSE(caps.workCoordinateSystems);

  TEST_ASSERT_EQUAL_STRING("M114", marlin.getPosition().text.c_str());
  TEST_ASSERT_EQUAL_STRING("M114", marlin.getStatus().text.c_str());
  TEST_ASSERT_EQUAL_STRING("G92 X0 Y0", marlin.setWorkZero("xy").text.c_str());
  TEST_ASSERT_EQUAL_STRING("M5", marlin.stopSpindle().text.c_str());
  TEST_ASSERT_EQUAL_STRING("G28", marlin.home("all").text.c_str());
  TEST_ASSERT_EQUAL_STRING("M999", marlin.unlock().text.c_str());
  TEST_ASSERT_EQUAL_STRING("M115", marlin.identify().text.c_str());

  TEST_ASSERT_EQUAL_STRING("P000", marlin.pause(true).text.c_str());
  TEST_ASSERT_TRUE(marlin.pause(false).isEmpty());
  TEST_ASSERT_EQUAL_STRING("R000", marlin.resume(true).text.c_str());
  TEST_ASSERT_TRUE(marlin.resume(false).isEmpty());

  std::vector<ControllerCommand> abortNormal = marlin.abort(false);
  TEST_ASSERT_EQUAL_UINT32(2, abortNormal.size());
  TEST_ASSERT_EQUAL_STRING("M410", abortNormal[0].text.c_str());
  TEST_ASSERT_EQUAL_STRING("M5", abortNormal[1].text.c_str());

  std::vector<ControllerCommand> abortHoming = marlin.abort(true);
  TEST_ASSERT_EQUAL_UINT32(1, abortHoming.size());
  TEST_ASSERT_EQUAL_STRING("M112", abortHoming[0].text.c_str());

  std::vector<ControllerCommand> waitCmds = marlin.waitForIdle();
  TEST_ASSERT_EQUAL_UINT32(1, waitCmds.size());
  TEST_ASSERT_EQUAL_STRING("M400", waitCmds[0].text.c_str());
  TEST_ASSERT_TRUE(waitCmds[0].waitsForMotionComplete);
}

void test_grbl_adapter_commands_and_capabilities() {
  const IControllerAdapter &grbl = getControllerAdapter(ControllerType::Grbl);
  TEST_ASSERT_EQUAL_STRING("grbl", grbl.typeName());
  TEST_ASSERT_EQUAL_UINT32(115200, grbl.defaultBaudrate());

  ControllerCapabilities caps = grbl.defaultCapabilities();
  TEST_ASSERT_FALSE(caps.marlinMotionConfig);
  TEST_ASSERT_TRUE(caps.grblSettings);
  TEST_ASSERT_TRUE(caps.realtimeStatus);
  TEST_ASSERT_TRUE(caps.workCoordinateSystems);
  TEST_ASSERT_TRUE(caps.alarmUnlock);

  ControllerCommand posCmd = grbl.getPosition();
  TEST_ASSERT_TRUE(posCmd.isRealtime());
  TEST_ASSERT_EQUAL_UINT8('?', posCmd.realtimeByte);
  TEST_ASSERT_FALSE(posCmd.expectsOk);

  TEST_ASSERT_EQUAL_UINT8('?', grbl.getStatus().realtimeByte);
  TEST_ASSERT_EQUAL_STRING("G10 L20 P1 X0 Y0 Z0", grbl.setWorkZero("xyz").text.c_str());
  TEST_ASSERT_EQUAL_STRING("G92 Z5", grbl.setWorkZero("z", 0.0f, 0.0f, 5.0f, true).text.c_str());
  TEST_ASSERT_EQUAL_STRING("$H", grbl.home("all").text.c_str());
  TEST_ASSERT_EQUAL_STRING("$X", grbl.unlock().text.c_str());
  TEST_ASSERT_EQUAL_STRING("$I", grbl.identify().text.c_str());
  TEST_ASSERT_EQUAL_STRING("M5", grbl.stopSpindle().text.c_str());

  TEST_ASSERT_EQUAL_UINT8('!', grbl.pause(true).realtimeByte);
  TEST_ASSERT_EQUAL_UINT8('~', grbl.resume(true).realtimeByte);

  std::vector<ControllerCommand> abortCmds = grbl.abort(false);
  TEST_ASSERT_EQUAL_UINT32(2, abortCmds.size());
  TEST_ASSERT_EQUAL_UINT8(0x18, abortCmds[0].realtimeByte);
  TEST_ASSERT_EQUAL_STRING("M5", abortCmds[1].text.c_str());

  std::vector<ControllerCommand> waitCmds = grbl.waitForIdle();
  TEST_ASSERT_EQUAL_UINT32(2, waitCmds.size());
  TEST_ASSERT_EQUAL_STRING("G4 P0", waitCmds[0].text.c_str());
  TEST_ASSERT_EQUAL_UINT8('?', waitCmds[1].realtimeByte);
}

void test_move_and_probe_command_builders() {
  const IControllerAdapter &grbl = getControllerAdapter(ControllerType::Grbl);

  ControllerMoveOptions absOpts;
  absOpts.hasX = true;
  absOpts.x = 12.5f;
  absOpts.hasY = true;
  absOpts.y = -3.0f;
  absOpts.rapid = true;
  absOpts.machineCoords = true;
  std::vector<ControllerCommand> moveAbs = grbl.moveTo(absOpts);
  TEST_ASSERT_EQUAL_UINT32(2, moveAbs.size());
  TEST_ASSERT_EQUAL_STRING("G90", moveAbs[0].text.c_str());
  TEST_ASSERT_EQUAL_STRING("G53 G0 X12.5 Y-3", moveAbs[1].text.c_str());

  ControllerMoveOptions relOpts;
  relOpts.hasZ = true;
  relOpts.z = 1.25f;
  relOpts.feed = 300.0f;
  std::vector<ControllerCommand> moveRel = grbl.moveRelative(relOpts);
  TEST_ASSERT_EQUAL_UINT32(3, moveRel.size());
  TEST_ASSERT_EQUAL_STRING("G91", moveRel[0].text.c_str());
  TEST_ASSERT_EQUAL_STRING("G1 Z1.25 F300", moveRel[1].text.c_str());
  TEST_ASSERT_EQUAL_STRING("G90", moveRel[2].text.c_str());

  ControllerProbeOptions probeOpts;
  probeOpts.axis = 'Z';
  probeOpts.distance = -20.0f;
  probeOpts.feed = 80.0f;
  std::vector<ControllerCommand> probeCmds = grbl.probe(probeOpts);
  TEST_ASSERT_EQUAL_UINT32(3, probeCmds.size());
  TEST_ASSERT_EQUAL_STRING("G91", probeCmds[0].text.c_str());
  TEST_ASSERT_EQUAL_STRING("G38.2 Z-20 F80", probeCmds[1].text.c_str());
  TEST_ASSERT_EQUAL_STRING("G90", probeCmds[2].text.c_str());
}

void test_grbl_status_parsing_and_ack_vs_motion_completion() {
  const IControllerAdapter &grbl = getControllerAdapter(ControllerType::Grbl);

  // "ok" alone only acknowledges command acceptance, not physical motion completion.
  ControllerStatusReport ackOnly;
  TEST_ASSERT_TRUE(grbl.parseStatus("ok\n", ackOnly));
  TEST_ASSERT_TRUE(ackOnly.commandAcknowledged);
  TEST_ASSERT_FALSE(ackOnly.motionComplete);
  TEST_ASSERT_EQUAL(static_cast<int>(ControllerMotionState::AcknowledgedMoving),
                    static_cast<int>(ackOnly.motionState));

  // <Idle|MPos:...|WCO:...> confirms physical idle and computes Work position.
  ControllerStatusReport idleReport;
  TEST_ASSERT_TRUE(grbl.parseStatus(
      "<Idle|MPos:10.500,20.250,-5.000|FS:0,0|WCO:1.500,2.250,0.000>\r\n", idleReport));
  TEST_ASSERT_TRUE(idleReport.motionComplete);
  TEST_ASSERT_EQUAL(static_cast<int>(ControllerMotionState::Idle),
                    static_cast<int>(idleReport.motionState));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 10.5f, idleReport.position.machineX);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 9.0f, idleReport.position.workX);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 18.0f, idleReport.position.workY);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, -5.0f, idleReport.position.workZ);

  // <Run|MPos:...> without WCO reuses cached WCO and marks motion incomplete.
  ControllerStatusReport runReport;
  TEST_ASSERT_TRUE(grbl.parseStatus(
      "<Run|MPos:15.500,22.250,-5.000|FS:800,0>\r\n", runReport, &idleReport.position));
  TEST_ASSERT_FALSE(runReport.motionComplete);
  TEST_ASSERT_EQUAL(static_cast<int>(ControllerMotionState::AcknowledgedMoving),
                    static_cast<int>(runReport.motionState));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 14.0f, runReport.position.workX);

  ControllerStatusReport holdReport;
  TEST_ASSERT_TRUE(grbl.parseStatus("<Hold:0|MPos:0,0,0|FS:0,0>", holdReport));
  TEST_ASSERT_EQUAL(static_cast<int>(ControllerMotionState::Hold),
                    static_cast<int>(holdReport.motionState));

  int code = 0;
  TEST_ASSERT_TRUE(grbl.hasError("error:20\r\n", &code));
  TEST_ASSERT_EQUAL_INT(20, code);
  TEST_ASSERT_TRUE(grbl.hasError("ALARM:1\r\n", &code));
  TEST_ASSERT_EQUAL_INT(1, code);
}

void test_marlin_status_parsing_and_auto_detection() {
  const IControllerAdapter &marlin = getControllerAdapter(ControllerType::Marlin);

  ControllerStatusReport m114Report;
  TEST_ASSERT_TRUE(marlin.parseStatus(
      "X:12.34 Y:56.78 Z:-1.50 E:0.00 Count X:1234 Y:5678 Z:-600\nok\n", m114Report));
  TEST_ASSERT_TRUE(m114Report.commandAcknowledged);
  TEST_ASSERT_FALSE(m114Report.motionComplete);
  TEST_ASSERT_TRUE(m114Report.position.hasWork);
  TEST_ASSERT_TRUE(m114Report.position.hasCounts);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 12.34f, m114Report.position.workX);
  TEST_ASSERT_EQUAL_INT32(-600, m114Report.position.countZ);

  TEST_ASSERT_TRUE(marlin.isBusy("echo:busy: processing\n"));
  TEST_ASSERT_TRUE(marlin.hasError("Error:Printer halted. kill() called!\n"));

  TEST_ASSERT_EQUAL(
      static_cast<int>(ControllerType::Marlin),
      static_cast<int>(detectControllerTypeFromResponse(
          "FIRMWARE_NAME:Marlin 2.1.1 (Oct 1 2024) SOURCE_CODE_URL:github.com/MarlinFirmware\nCap:ARCS:1\nok")));
  TEST_ASSERT_EQUAL(
      static_cast<int>(ControllerType::Grbl),
      static_cast<int>(detectControllerTypeFromResponse("Grbl 1.1h ['$' for help]\n")));
  TEST_ASSERT_EQUAL(
      static_cast<int>(ControllerType::Grbl),
      static_cast<int>(detectControllerTypeFromResponse("[VER:1.1h.20190825:]\nok\n")));
  TEST_ASSERT_EQUAL(
      static_cast<int>(ControllerType::Grbl),
      static_cast<int>(detectControllerTypeFromResponse("<Idle|MPos:0.000,0.000,0.000|FS:0,0>")));
  TEST_ASSERT_EQUAL(
      static_cast<int>(ControllerType::Auto),
      static_cast<int>(detectControllerTypeFromResponse("random noise")));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_marlin_adapter_commands_and_capabilities);
  RUN_TEST(test_grbl_adapter_commands_and_capabilities);
  RUN_TEST(test_move_and_probe_command_builders);
  RUN_TEST(test_grbl_status_parsing_and_ack_vs_motion_completion);
  RUN_TEST(test_marlin_status_parsing_and_auto_detection);
  return UNITY_END();
}
