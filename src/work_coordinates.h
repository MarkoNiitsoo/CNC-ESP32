#pragma once

#include <cstdint>
#include <string>

#include "controller_adapter.h"

enum class WcsSlot {
  G54 = 1,
  G55 = 2,
  G56 = 3,
  G57 = 4,
  G58 = 5,
  G59 = 6
};

enum class WorkOffsetMethod {
  Auto = 0,
  G10L20 = 1,
  G10L2 = 2,
  G92 = 3
};

struct WcsOffsetEntry {
  bool valid = false;
  float x = 0.0f;
  float y = 0.0f;
  float z = 0.0f;
};

struct WcsTable {
  WcsOffsetEntry slots[6];
  WcsOffsetEntry g92;
  WcsOffsetEntry prb;
  bool prbSuccess = false;
};

enum class WorkCoordTrustStatus {
  Trusted = 0,
  Unhomed = 1,
  ControllerReset = 2,
  BootSessionChanged = 3,
  HomingEpochMismatch = 4,
  VolatileG92 = 5,
  UntrustedFrame = 6
};

struct WorkAreaTrustInput {
  bool frameTrusted = false;
  bool frameAbsoluteFromHome = false;
  bool frameWorkZeroValid = false;
  bool controllerReset = false;
  uint32_t frameHomingEpoch = 0;
  std::string frameHomingSessionId;
  std::string frameBootSessionId;
  uint32_t savedHomingEpoch = 0;
  std::string savedHomingSessionId;
  std::string savedBootSessionId;
  WorkOffsetMethod method = WorkOffsetMethod::Auto;
  bool hasMachineCoords = false;
};

struct WorkAreaTrustResult {
  bool trusted = false;
  bool canRestore = false;
  WorkCoordTrustStatus status = WorkCoordTrustStatus::UntrustedFrame;
  std::string reason;
};

const char *wcsSlotToCStr(WcsSlot slot);
bool parseWcsSlot(const std::string &raw, WcsSlot &out);
uint8_t wcsSlotToPNumber(WcsSlot slot);

const char *workOffsetMethodToCStr(WorkOffsetMethod method);
WorkOffsetMethod parseWorkOffsetMethod(const std::string &raw);

const char *workCoordTrustStatusToCStr(WorkCoordTrustStatus status);

std::string buildSelectWcsCommand(WcsSlot slot);
std::string buildSetCoordinateCommand(ControllerType ctrlType,
                                      WcsSlot slot,
                                      WorkOffsetMethod method,
                                      bool hasX,
                                      float x,
                                      bool hasY,
                                      float y,
                                      bool hasZ,
                                      float z);
std::string buildClearG92Command(ControllerType ctrlType);

bool parseGrblParametersResponse(const std::string &response, WcsTable &out);
WorkAreaTrustResult evaluateWorkCoordinateTrust(const WorkAreaTrustInput &in);
bool responseIndicatesGrblReset(const std::string &response);
