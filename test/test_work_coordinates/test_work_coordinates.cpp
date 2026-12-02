#include <unity.h>

#include "../../src/work_coordinates.cpp"

void setUp() {}
void tearDown() {}

void test_wcs_slot_parsing() {
  WcsSlot slot = WcsSlot::G54;
  TEST_ASSERT_TRUE(parseWcsSlot("G54", slot));
  TEST_ASSERT_EQUAL_STRING("G54", wcsSlotToCStr(slot));
  TEST_ASSERT_EQUAL_UINT8(1, wcsSlotToPNumber(slot));

  TEST_ASSERT_TRUE(parseWcsSlot("g57", slot));
  TEST_ASSERT_EQUAL_STRING("G57", wcsSlotToCStr(slot));
  TEST_ASSERT_EQUAL_UINT8(4, wcsSlotToPNumber(slot));

  TEST_ASSERT_TRUE(parseWcsSlot("P6", slot));
  TEST_ASSERT_EQUAL_STRING("G59", wcsSlotToCStr(slot));

  TEST_ASSERT_FALSE(parseWcsSlot("G53", slot));
  TEST_ASSERT_FALSE(parseWcsSlot("G60", slot));
}

void test_set_coordinate_commands_for_grbl_and_marlin() {
  TEST_ASSERT_EQUAL_STRING(
      "G10 L20 P1 X0 Y0 Z5.5",
      buildSetCoordinateCommand(ControllerType::Grbl, WcsSlot::G54, WorkOffsetMethod::Auto,
                                true, 0.0f, true, 0.0f, true, 5.5f).c_str());

  TEST_ASSERT_EQUAL_STRING(
      "G10 L2 P2 X10 Y20.25",
      buildSetCoordinateCommand(ControllerType::Grbl, WcsSlot::G55, WorkOffsetMethod::G10L2,
                                true, 10.0f, true, 20.25f, false, 0.0f).c_str());

  TEST_ASSERT_EQUAL_STRING(
      "G92 Z12",
      buildSetCoordinateCommand(ControllerType::Grbl, WcsSlot::G54, WorkOffsetMethod::G92,
                                false, 0.0f, false, 0.0f, true, 12.0f).c_str());

  TEST_ASSERT_EQUAL_STRING(
      "G92 X10 Y20 Z5.5",
      buildSetCoordinateCommand(ControllerType::Marlin, WcsSlot::G55, WorkOffsetMethod::G10L2,
                                true, 10.0f, true, 20.0f, true, 5.5f).c_str());

  TEST_ASSERT_EQUAL_STRING("G56", buildSelectWcsCommand(WcsSlot::G56).c_str());
  TEST_ASSERT_EQUAL_STRING("G92.1", buildClearG92Command(ControllerType::Grbl).c_str());
}

void test_parse_grbl_parameters_response() {
  const std::string resp =
      "[G54:10.000,20.500,-5.000]\n"
      "[G55:100.000,200.000,0.000]\n"
      "[G92:1.250,-2.500,0.000]\n"
      "[PRB:10.000,20.000,-12.345:1]\n"
      "ok\n";
  WcsTable table;
  TEST_ASSERT_TRUE(parseGrblParametersResponse(resp, table));
  TEST_ASSERT_TRUE(table.slots[0].valid);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 10.0f, table.slots[0].x);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 20.5f, table.slots[0].y);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, -5.0f, table.slots[0].z);

  TEST_ASSERT_TRUE(table.slots[1].valid);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 100.0f, table.slots[1].x);

  TEST_ASSERT_TRUE(table.g92.valid);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.25f, table.g92.x);

  TEST_ASSERT_TRUE(table.prb.valid);
  TEST_ASSERT_TRUE(table.prbSuccess);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, -12.345f, table.prb.z);
}

void test_trust_and_reset_evaluation() {
  WorkAreaTrustInput base;
  base.frameTrusted = true;
  base.frameAbsoluteFromHome = true;
  base.frameWorkZeroValid = true;
  base.frameHomingEpoch = 3;
  base.frameHomingSessionId = "S3";
  base.frameBootSessionId = "B1";
  base.savedHomingEpoch = 3;
  base.savedHomingSessionId = "S3";
  base.savedBootSessionId = "B1";
  base.hasMachineCoords = true;

  TEST_ASSERT_EQUAL(static_cast<int>(WorkCoordTrustStatus::Trusted),
                    static_cast<int>(evaluateWorkCoordinateTrust(base).status));

  WorkAreaTrustInput resetCase = base;
  resetCase.controllerReset = true;
  WorkAreaTrustResult resetRes = evaluateWorkCoordinateTrust(resetCase);
  TEST_ASSERT_FALSE(resetRes.trusted);
  TEST_ASSERT_FALSE(resetRes.canRestore);
  TEST_ASSERT_EQUAL(static_cast<int>(WorkCoordTrustStatus::ControllerReset),
                    static_cast<int>(resetRes.status));

  WorkAreaTrustInput bootCase = base;
  bootCase.savedBootSessionId = "B0";
  WorkAreaTrustResult bootRes = evaluateWorkCoordinateTrust(bootCase);
  TEST_ASSERT_FALSE(bootRes.trusted);
  TEST_ASSERT_TRUE(bootRes.canRestore);
  TEST_ASSERT_EQUAL(static_cast<int>(WorkCoordTrustStatus::BootSessionChanged),
                    static_cast<int>(bootRes.status));

  WorkAreaTrustInput epochCase = base;
  epochCase.savedHomingEpoch = 2;
  WorkAreaTrustResult epochRes = evaluateWorkCoordinateTrust(epochCase);
  TEST_ASSERT_FALSE(epochRes.trusted);
  TEST_ASSERT_TRUE(epochRes.canRestore);
  TEST_ASSERT_EQUAL(static_cast<int>(WorkCoordTrustStatus::HomingEpochMismatch),
                    static_cast<int>(epochRes.status));

  TEST_ASSERT_TRUE(responseIndicatesGrblReset("Grbl 1.1h ['$' for help]\r\n"));
  TEST_ASSERT_FALSE(responseIndicatesGrblReset("<Idle|MPos:0.000,0.000,0.000|FS:0,0>"));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_wcs_slot_parsing);
  RUN_TEST(test_set_coordinate_commands_for_grbl_and_marlin);
  RUN_TEST(test_parse_grbl_parameters_response);
  RUN_TEST(test_trust_and_reset_evaluation);
  return UNITY_END();
}
