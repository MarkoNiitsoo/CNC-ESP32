#include "probe_engine.h"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace {

std::string formatFloat(float v) {
  char buf[24];
  std::snprintf(buf, sizeof(buf), "%.3f", static_cast<double>(v));
  return std::string(buf);
}

}  // namespace

ProbeConfig ProbeEngine::defaultConfig() {
  ProbeConfig cfg;
  cfg.mode = ProbeMode::Native;
  cfg.signalSource = ProbeSignalSource::ControllerProbe;
  cfg.probeFeedMmMin = 100.0f;
  cfg.retractFeedMmMin = 200.0f;
  cfg.maxTravelMm = 30.0f;
  cfg.retractMm = 2.0f;
  cfg.releaseRetractMm = 1.5f;
  cfg.repeatabilityToleranceMm = 0.05f;
  cfg.stages = {
      {0.5f, 120.0f, 1.5f},
      {0.05f, 60.0f, 0.5f},
      {0.01f, 30.0f, 0.0f},
  };
  return cfg;
}

bool ProbeEngine::validateConfig(const ProbeConfig& cfg, std::string& error) {
  if (cfg.probeFeedMmMin < 5.0f || cfg.probeFeedMmMin > 2000.0f) {
    error = "probeFeedMmMin must be between 5 and 2000 mm/min";
    return false;
  }
  if (cfg.retractFeedMmMin < 10.0f || cfg.retractFeedMmMin > 3000.0f) {
    error = "retractFeedMmMin must be between 10 and 3000 mm/min";
    return false;
  }
  if (cfg.maxTravelMm < 0.5f || cfg.maxTravelMm > 200.0f) {
    error = "maxTravelMm must be between 0.5 and 200 mm";
    return false;
  }
  if (cfg.retractMm < 0.2f || cfg.retractMm > 50.0f) {
    error = "retractMm must be between 0.2 and 50 mm";
    return false;
  }
  if (cfg.releaseRetractMm < 0.1f || cfg.releaseRetractMm > 20.0f) {
    error = "releaseRetractMm must be between 0.1 and 20 mm";
    return false;
  }
  if (cfg.repeatabilityToleranceMm < 0.001f || cfg.repeatabilityToleranceMm > 2.0f) {
    error = "repeatabilityToleranceMm must be between 0.001 and 2.0 mm";
    return false;
  }
  if (cfg.mode == ProbeMode::Hybrid && cfg.hybridOutputPin == 0) {
    error = "Hybrid mode requires hybridOutputPin > 0";
    return false;
  }
  if (cfg.stages.empty() || cfg.stages.size() > 5) {
    error = "Probe stages count must be between 1 and 5";
    return false;
  }
  float prevStep = 100.0f;
  for (size_t i = 0; i < cfg.stages.size(); ++i) {
    const auto& st = cfg.stages[i];
    if (st.stepMm < 0.002f || st.stepMm > 5.0f) {
      error = "Stage stepMm must be between 0.002 and 5.0 mm";
      return false;
    }
    if (st.stepMm > prevStep) {
      error = "Stage stepMm must be monotonic non-increasing";
      return false;
    }
    prevStep = st.stepMm;
    if (st.feedMmMin < 5.0f || st.feedMmMin > 2000.0f) {
      error = "Stage feedMmMin must be between 5 and 2000 mm/min";
      return false;
    }
    if (st.retractMm < 0.0f || st.retractMm > 20.0f) {
      error = "Stage retractMm must be between 0 and 20 mm";
      return false;
    }
  }
  return true;
}

bool ProbeEngine::start(const ProbeConfig& cfg,
                        char axis,
                        float startWorkZ,
                        float startMachineZ,
                        bool initialSensorActive,
                        bool controllerSupportsNative,
                        bool isGrbl,
                        uint32_t nowMs,
                        std::string& error) {
  if (!validateConfig(cfg, error)) {
    result_ = ProbeResult();
    result_.valid = true;
    result_.ok = false;
    result_.mode = cfg.mode;
    result_.axis = axis;
    result_.timestampMs = nowMs;
    result_.errorCode = ProbeErrorCode::InvalidConfig;
    result_.errorMessage = error;
    state_ = ProbeState::Failed;
    return false;
  }

  cfg_ = cfg;
  isGrbl_ = isGrbl;
  stageIndex_ = 0;
  hasTrigger_ = false;
  result_ = ProbeResult();
  result_.valid = false;
  result_.ok = false;
  result_.mode = cfg.mode;
  result_.axis = axis;
  result_.startWorkZ = startWorkZ;
  result_.startMachineZ = startMachineZ;
  result_.timestampMs = nowMs;

  if (initialSensorActive) {
    error = "Probe sensor is already triggered before probing starts";
    fail(ProbeErrorCode::AlreadyTriggered, error, nowMs);
    return false;
  }

  if (cfg.mode == ProbeMode::Native && !controllerSupportsNative) {
    error = "Active controller does not support native probing";
    fail(ProbeErrorCode::NativeUnsupported, error, nowMs);
    return false;
  }

  if (cfg.mode == ProbeMode::Native || cfg.mode == ProbeMode::Hybrid) {
    state_ = ProbeState::NativeProbing;
  } else {
    state_ = ProbeState::SteppingDown;
  }
  return true;
}

bool ProbeEngine::isActive() const {
  return state_ == ProbeState::NativeProbing ||
         state_ == ProbeState::SteppingDown ||
         state_ == ProbeState::RetractingForRelease ||
         state_ == ProbeState::FinalRetract;
}

ProbeStepAction ProbeEngine::nextAction() const {
  ProbeStepAction act;
  switch (state_) {
    case ProbeState::NativeProbing:
      act.type = ProbeActionType::SendGcode;
      act.isNativeProbe = true;
      act.gcode = "G91\nG38.2 " + std::string(1, result_.axis) + "-" +
                  formatFloat(cfg_.maxTravelMm) + " F" +
                  formatFloat(cfg_.probeFeedMmMin) + "\nG90";
      break;
    case ProbeState::SteppingDown: {
      const auto& st = cfg_.stages[stageIndex_];
      act.type = ProbeActionType::SendGcode;
      act.isNativeProbe = false;
      act.gcode = "G91\nG1 " + std::string(1, result_.axis) + "-" +
                  formatFloat(st.stepMm) + " F" +
                  formatFloat(st.feedMmMin) + "\nG90";
      break;
    }
    case ProbeState::RetractingForRelease: {
      const float r = cfg_.stages[stageIndex_].retractMm > 0.0f
                          ? cfg_.stages[stageIndex_].retractMm
                          : cfg_.releaseRetractMm;
      act.type = ProbeActionType::SendGcode;
      act.isNativeProbe = false;
      act.gcode = "G91\nG1 " + std::string(1, result_.axis) +
                  formatFloat(r) + " F" +
                  formatFloat(cfg_.retractFeedMmMin) + "\nG90";
      break;
    }
    case ProbeState::FinalRetract:
      act.type = ProbeActionType::SendGcode;
      act.isNativeProbe = false;
      act.gcode = "G91\nG0 " + std::string(1, result_.axis) +
                  formatFloat(cfg_.retractMm) + " F" +
                  formatFloat(cfg_.retractFeedMmMin) + "\nG90";
      break;
    case ProbeState::Succeeded:
      act.type = ProbeActionType::Complete;
      break;
    case ProbeState::Failed:
    case ProbeState::Aborted:
      act.type = ProbeActionType::Abort;
      break;
    case ProbeState::Idle:
      act.type = ProbeActionType::None;
      break;
  }
  return act;
}

void ProbeEngine::onStepResult(bool commOk,
                               bool sensorActive,
                               float currentWorkZ,
                               float currentMachineZ,
                               const std::string& response,
                               uint32_t nowMs) {
  if (!isActive()) return;
  if (!commOk) {
    fail(ProbeErrorCode::CommError, "Controller communication failed during probing", nowMs);
    return;
  }

  switch (state_) {
    case ProbeState::NativeProbing: {
      float px = 0.0f, py = 0.0f, pz = 0.0f;
      bool prbOk = false;
      if (isGrbl_ && parseGrblProbeResponse(response, px, py, pz, prbOk)) {
        if (!prbOk) {
          fail(ProbeErrorCode::MaxTravelExceeded, "Native probe reached max travel without contact", nowMs);
          return;
        }
        result_.triggerMachineZ = pz;
        result_.triggerWorkZ = result_.startWorkZ + (pz - result_.startMachineZ);
      } else {
        result_.triggerWorkZ = currentWorkZ;
        result_.triggerMachineZ = currentMachineZ;
      }
      result_.travelUsedMm = std::fabs(result_.startWorkZ - result_.triggerWorkZ);
      result_.stagesCompleted = 1;
      hasTrigger_ = true;
      state_ = ProbeState::FinalRetract;
      break;
    }
    case ProbeState::SteppingDown: {
      const auto& st = cfg_.stages[stageIndex_];
      result_.travelUsedMm += st.stepMm;
      if (sensorActive) {
        result_.triggerWorkZ = currentWorkZ;
        result_.triggerMachineZ = currentMachineZ;
        result_.stagesCompleted = static_cast<uint8_t>(stageIndex_ + 1);
        hasTrigger_ = true;
        if (stageIndex_ + 1 < cfg_.stages.size()) {
          state_ = ProbeState::RetractingForRelease;
        } else {
          state_ = ProbeState::FinalRetract;
        }
      } else if (result_.travelUsedMm + st.stepMm > cfg_.maxTravelMm) {
        fail(ProbeErrorCode::MaxTravelExceeded, "External probe exceeded max travel without contact", nowMs);
      }
      break;
    }
    case ProbeState::RetractingForRelease:
      if (sensorActive) {
        fail(ProbeErrorCode::StuckTriggered, "Probe remained triggered after retracting", nowMs);
        return;
      }
      ++stageIndex_;
      state_ = ProbeState::SteppingDown;
      break;
    case ProbeState::FinalRetract:
      if ((cfg_.mode == ProbeMode::External || cfg_.mode == ProbeMode::Hybrid) && sensorActive) {
        fail(ProbeErrorCode::StuckTriggered, "Probe remained triggered after final retract", nowMs);
        return;
      }
      result_.valid = true;
      result_.ok = true;
      result_.timestampMs = nowMs;
      result_.errorCode = ProbeErrorCode::None;
      result_.errorMessage.clear();
      state_ = ProbeState::Succeeded;
      break;
    default:
      break;
  }
}

void ProbeEngine::abort(const std::string& reason, uint32_t nowMs) {
  result_.valid = true;
  result_.ok = false;
  result_.timestampMs = nowMs;
  result_.errorCode = ProbeErrorCode::Aborted;
  result_.errorMessage = reason.empty() ? "Probe aborted" : reason;
  state_ = ProbeState::Aborted;
}

void ProbeEngine::reset() {
  state_ = ProbeState::Idle;
  stageIndex_ = 0;
  hasTrigger_ = false;
}

void ProbeEngine::fail(ProbeErrorCode code, const std::string& msg, uint32_t nowMs) {
  result_.valid = true;
  result_.ok = false;
  result_.timestampMs = nowMs;
  result_.errorCode = code;
  result_.errorMessage = msg;
  state_ = ProbeState::Failed;
}

bool ProbeEngine::parseGrblProbeResponse(const std::string& response,
                                         float& x,
                                         float& y,
                                         float& z,
                                         bool& success) {
  const size_t pos = response.find("[PRB:");
  if (pos == std::string::npos) return false;
  float rx = 0.0f, ry = 0.0f, rz = 0.0f;
  int okFlag = 0;
  if (std::sscanf(response.c_str() + pos, "[PRB:%f,%f,%f:%d]", &rx, &ry, &rz, &okFlag) != 4) {
    return false;
  }
  x = rx;
  y = ry;
  z = rz;
  success = (okFlag != 0);
  return true;
}

ProbeRepeatabilityReport ProbeEngine::computeRepeatabilityStats(
    const std::vector<float>& samples,
    float toleranceMm) {
  ProbeRepeatabilityReport rep;
  rep.toleranceMm = toleranceMm;
  rep.completedRuns = static_cast<uint8_t>(samples.size());
  rep.requestedRuns = rep.completedRuns;
  rep.samplesMm = samples;
  if (samples.empty()) {
    rep.valid = false;
    rep.passed = false;
    rep.errorMessage = "No repeatability samples collected";
    return rep;
  }
  rep.valid = true;
  float minV = samples[0];
  float maxV = samples[0];
  double sum = 0.0;
  for (float v : samples) {
    if (v < minV) minV = v;
    if (v > maxV) maxV = v;
    sum += static_cast<double>(v);
  }
  const double mean = sum / static_cast<double>(samples.size());
  double varSum = 0.0;
  for (float v : samples) {
    const double d = static_cast<double>(v) - mean;
    varSum += d * d;
  }
  rep.minMm = minV;
  rep.maxMm = maxV;
  rep.meanMm = static_cast<float>(mean);
  rep.spreadMm = maxV - minV;
  rep.stdDevMm = static_cast<float>(std::sqrt(varSum / static_cast<double>(samples.size())));
  rep.passed = (rep.spreadMm <= toleranceMm);
  return rep;
}

const char* ProbeEngine::modeToString(ProbeMode mode) {
  switch (mode) {
    case ProbeMode::Native: return "native";
    case ProbeMode::External: return "external";
    case ProbeMode::Hybrid: return "hybrid";
  }
  return "native";
}

bool ProbeEngine::parseMode(const char* str, ProbeMode& out) {
  if (!str) return false;
  if (std::strcmp(str, "native") == 0) { out = ProbeMode::Native; return true; }
  if (std::strcmp(str, "external") == 0) { out = ProbeMode::External; return true; }
  if (std::strcmp(str, "hybrid") == 0) { out = ProbeMode::Hybrid; return true; }
  return false;
}

const char* ProbeEngine::signalSourceToString(ProbeSignalSource src) {
  switch (src) {
    case ProbeSignalSource::ControllerProbe: return "controller_probe";
    case ProbeSignalSource::TouchPlate: return "touch_plate";
    case ProbeSignalSource::ToolSetter: return "tool_setter";
    case ProbeSignalSource::CustomGpio: return "custom_gpio";
  }
  return "controller_probe";
}

bool ProbeEngine::parseSignalSource(const char* str, ProbeSignalSource& out) {
  if (!str) return false;
  if (std::strcmp(str, "controller_probe") == 0) { out = ProbeSignalSource::ControllerProbe; return true; }
  if (std::strcmp(str, "touch_plate") == 0) { out = ProbeSignalSource::TouchPlate; return true; }
  if (std::strcmp(str, "tool_setter") == 0) { out = ProbeSignalSource::ToolSetter; return true; }
  if (std::strcmp(str, "custom_gpio") == 0) { out = ProbeSignalSource::CustomGpio; return true; }
  return false;
}

const char* ProbeEngine::stateToString(ProbeState state) {
  switch (state) {
    case ProbeState::Idle: return "idle";
    case ProbeState::NativeProbing: return "native_probing";
    case ProbeState::SteppingDown: return "stepping_down";
    case ProbeState::RetractingForRelease: return "retracting_for_release";
    case ProbeState::FinalRetract: return "final_retract";
    case ProbeState::Succeeded: return "succeeded";
    case ProbeState::Failed: return "failed";
    case ProbeState::Aborted: return "aborted";
  }
  return "idle";
}

const char* ProbeEngine::errorCodeToString(ProbeErrorCode code) {
  switch (code) {
    case ProbeErrorCode::None: return "NONE";
    case ProbeErrorCode::AlreadyTriggered: return "ALREADY_TRIGGERED";
    case ProbeErrorCode::StuckTriggered: return "STUCK_TRIGGERED";
    case ProbeErrorCode::MaxTravelExceeded: return "MAX_TRAVEL_EXCEEDED";
    case ProbeErrorCode::CommError: return "COMM_ERROR";
    case ProbeErrorCode::SensorFault: return "SENSOR_FAULT";
    case ProbeErrorCode::NoGpioConfigured: return "NO_GPIO_CONFIGURED";
    case ProbeErrorCode::Aborted: return "ABORTED";
    case ProbeErrorCode::InvalidConfig: return "INVALID_CONFIG";
    case ProbeErrorCode::NativeUnsupported: return "NATIVE_UNSUPPORTED";
  }
  return "NONE";
}
