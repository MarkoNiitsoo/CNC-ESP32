#pragma once

#include <cstdint>
#include <string>
#include <vector>

enum class ProbeMode : uint8_t {
  Native = 0,
  External = 1,
  Hybrid = 2
};

enum class ProbeSignalSource : uint8_t {
  ControllerProbe = 0,
  TouchPlate = 1,
  ToolSetter = 2,
  CustomGpio = 3
};

enum class ProbeState : uint8_t {
  Idle = 0,
  NativeProbing = 1,
  SteppingDown = 2,
  RetractingForRelease = 3,
  FinalRetract = 4,
  Succeeded = 5,
  Failed = 6,
  Aborted = 7
};

enum class ProbeErrorCode : uint8_t {
  None = 0,
  AlreadyTriggered = 1,
  StuckTriggered = 2,
  MaxTravelExceeded = 3,
  CommError = 4,
  SensorFault = 5,
  NoGpioConfigured = 6,
  Aborted = 7,
  InvalidConfig = 8,
  NativeUnsupported = 9
};

enum class ProbeActionType : uint8_t {
  None = 0,
  SendGcode = 1,
  Complete = 2,
  Abort = 3
};

struct ProbeStage {
  float stepMm = 0.5f;
  float feedMmMin = 120.0f;
  float retractMm = 1.5f;

  ProbeStage() = default;
  ProbeStage(float s, float f, float r) : stepMm(s), feedMmMin(f), retractMm(r) {}
};

struct ProbeConfig {
  ProbeMode mode = ProbeMode::Native;
  ProbeSignalSource signalSource = ProbeSignalSource::ControllerProbe;
  uint8_t customInputPin = 0;
  uint8_t hybridOutputPin = 0;
  bool hybridOutputActiveLow = false;
  float probeFeedMmMin = 100.0f;
  float retractFeedMmMin = 200.0f;
  float maxTravelMm = 30.0f;
  float retractMm = 2.0f;
  float releaseRetractMm = 1.5f;
  float repeatabilityToleranceMm = 0.05f;
  std::vector<ProbeStage> stages;
};

struct ProbeStepAction {
  ProbeActionType type = ProbeActionType::None;
  std::string gcode;
  bool isNativeProbe = false;
};

struct ProbeResult {
  bool valid = false;
  bool ok = false;
  ProbeMode mode = ProbeMode::Native;
  char axis = 'Z';
  float startWorkZ = 0.0f;
  float startMachineZ = 0.0f;
  float triggerWorkZ = 0.0f;
  float triggerMachineZ = 0.0f;
  float travelUsedMm = 0.0f;
  uint8_t stagesCompleted = 0;
  uint32_t timestampMs = 0;
  ProbeErrorCode errorCode = ProbeErrorCode::None;
  std::string errorMessage;
};

struct ProbeRepeatabilityReport {
  bool valid = false;
  bool passed = false;
  uint8_t requestedRuns = 0;
  uint8_t completedRuns = 0;
  std::vector<float> samplesMm;
  float minMm = 0.0f;
  float maxMm = 0.0f;
  float meanMm = 0.0f;
  float spreadMm = 0.0f;
  float stdDevMm = 0.0f;
  float toleranceMm = 0.05f;
  std::string errorMessage;
};

class ProbeEngine {
 public:
  ProbeEngine() = default;

  static ProbeConfig defaultConfig();
  static bool validateConfig(const ProbeConfig& cfg, std::string& error);

  bool start(const ProbeConfig& cfg,
             char axis,
             float startWorkZ,
             float startMachineZ,
             bool initialSensorActive,
             bool controllerSupportsNative,
             bool isGrbl,
             uint32_t nowMs,
             std::string& error);

  bool isActive() const;
  ProbeState state() const { return state_; }
  uint8_t currentStageIndex() const { return stageIndex_; }
  float travelUsedMm() const { return result_.travelUsedMm; }
  const ProbeResult& result() const { return result_; }

  ProbeStepAction nextAction() const;
  void onStepResult(bool commOk,
                    bool sensorActive,
                    float currentWorkZ,
                    float currentMachineZ,
                    const std::string& response,
                    uint32_t nowMs);
  void abort(const std::string& reason, uint32_t nowMs);
  void reset();

  static bool parseGrblProbeResponse(const std::string& response,
                                     float& x,
                                     float& y,
                                     float& z,
                                     bool& success);
  static ProbeRepeatabilityReport computeRepeatabilityStats(
      const std::vector<float>& samples,
      float toleranceMm);

  static const char* modeToString(ProbeMode mode);
  static bool parseMode(const char* str, ProbeMode& out);
  static const char* signalSourceToString(ProbeSignalSource src);
  static bool parseSignalSource(const char* str, ProbeSignalSource& out);
  static const char* stateToString(ProbeState state);
  static const char* errorCodeToString(ProbeErrorCode code);

 private:
  ProbeConfig cfg_;
  ProbeState state_ = ProbeState::Idle;
  ProbeResult result_;
  uint8_t stageIndex_ = 0;
  bool isGrbl_ = false;
  bool hasTrigger_ = false;

  void fail(ProbeErrorCode code, const std::string& msg, uint32_t nowMs);
};
