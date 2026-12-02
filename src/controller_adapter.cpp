#include "controller_adapter.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>

namespace {

std::string toLowerCopy(const std::string &s) {
  std::string out(s);
  for (size_t i = 0; i < out.size(); ++i) {
    out[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(out[i])));
  }
  return out;
}

std::string trimCopy(const std::string &s) {
  size_t start = 0;
  while (start < s.size() &&
         (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n')) {
    ++start;
  }
  size_t end = s.size();
  while (end > start &&
         (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n')) {
    --end;
  }
  return s.substr(start, end - start);
}

std::string formatFloat(float v) {
  char buf[32];
  std::snprintf(buf, sizeof(buf), "%.3f", static_cast<double>(v));
  std::string s(buf);
  size_t dot = s.find('.');
  if (dot != std::string::npos) {
    size_t last = s.size() - 1;
    while (last > dot && s[last] == '0') {
      --last;
    }
    if (last == dot) {
      s.erase(dot);
    } else {
      s.erase(last + 1);
    }
  }
  if (s == "-0") {
    return "0";
  }
  return s;
}

ControllerCommand makeLineCmd(const std::string &text, bool waitsForMotionComplete = false) {
  ControllerCommand cmd;
  cmd.text = text;
  cmd.realtimeByte = 0;
  cmd.expectsOk = true;
  cmd.waitsForMotionComplete = waitsForMotionComplete;
  return cmd;
}

ControllerCommand makeRealtimeCmd(uint8_t byte) {
  ControllerCommand cmd;
  cmd.realtimeByte = byte;
  cmd.expectsOk = false;
  cmd.waitsForMotionComplete = false;
  return cmd;
}

std::string buildAxisArgs(const std::string &axes, float x, float y, float z) {
  std::string lower = toLowerCopy(axes);
  bool wantAll = lower.empty() || lower.find("all") != std::string::npos;
  bool wantX = wantAll || lower.find('x') != std::string::npos;
  bool wantY = wantAll || lower.find('y') != std::string::npos;
  bool wantZ = wantAll || lower.find('z') != std::string::npos;

  std::string out;
  if (wantX) {
    out += " X" + formatFloat(x);
  }
  if (wantY) {
    out += " Y" + formatFloat(y);
  }
  if (wantZ) {
    out += " Z" + formatFloat(z);
  }
  return out;
}

std::string buildMoveCommandLine(const ControllerMoveOptions &opts) {
  std::string line;
  if (opts.machineCoords) {
    line += "G53 ";
  }
  line += opts.rapid ? "G0" : "G1";
  if (opts.hasX) {
    line += " X" + formatFloat(opts.x);
  }
  if (opts.hasY) {
    line += " Y" + formatFloat(opts.y);
  }
  if (opts.hasZ) {
    line += " Z" + formatFloat(opts.z);
  }
  if (opts.feed > 0.0f) {
    line += " F" + formatFloat(opts.feed);
  }
  return line;
}

std::vector<std::string> splitLines(const std::string &text) {
  std::vector<std::string> lines;
  size_t pos = 0;
  while (pos <= text.size()) {
    size_t nl = text.find('\n', pos);
    std::string raw = (nl == std::string::npos) ? text.substr(pos) : text.substr(pos, nl - pos);
    std::string trimmed = trimCopy(raw);
    if (!trimmed.empty()) {
      lines.push_back(trimmed);
    }
    if (nl == std::string::npos) {
      break;
    }
    pos = nl + 1;
  }
  return lines;
}

bool parseTriplet(const std::string &csv, float &a, float &b, float &c) {
  const char *p = csv.c_str();
  char *end1 = nullptr;
  a = std::strtof(p, &end1);
  if (end1 == p || *end1 != ',') {
    return false;
  }
  char *end2 = nullptr;
  b = std::strtof(end1 + 1, &end2);
  if (end2 == end1 + 1 || *end2 != ',') {
    return false;
  }
  char *end3 = nullptr;
  c = std::strtof(end2 + 1, &end3);
  if (end3 == end2 + 1) {
    return false;
  }
  return true;
}

bool parseAxisValue(const std::string &line, const char *prefix, float &outVal) {
  size_t idx = line.find(prefix);
  if (idx == std::string::npos) {
    return false;
  }
  const char *start = line.c_str() + idx + std::char_traits<char>::length(prefix);
  char *end = nullptr;
  float val = std::strtof(start, &end);
  if (end == start) {
    return false;
  }
  outVal = val;
  return true;
}

bool parseCountValue(const std::string &line, const char *prefix, long &outVal) {
  size_t idx = line.find(prefix);
  if (idx == std::string::npos) {
    return false;
  }
  const char *start = line.c_str() + idx + std::char_traits<char>::length(prefix);
  char *end = nullptr;
  long val = std::strtol(start, &end, 10);
  if (end == start) {
    return false;
  }
  outVal = val;
  return true;
}

bool parseTrailingInt(const std::string &text, size_t startIdx, int &outVal) {
  if (startIdx >= text.size()) {
    return false;
  }
  const char *start = text.c_str() + startIdx;
  char *end = nullptr;
  long val = std::strtol(start, &end, 10);
  if (end == start) {
    return false;
  }
  outVal = static_cast<int>(val);
  return true;
}

}  // namespace

const char *controllerTypeToCStr(ControllerType type) {
  switch (type) {
    case ControllerType::Auto:
      return "auto";
    case ControllerType::Marlin:
      return "marlin";
    case ControllerType::Grbl:
      return "grbl";
  }
  return "marlin";
}

ControllerType parseControllerType(const std::string &raw) {
  std::string lower = toLowerCopy(trimCopy(raw));
  if (lower == "grbl") {
    return ControllerType::Grbl;
  }
  if (lower == "marlin") {
    return ControllerType::Marlin;
  }
  if (lower == "auto") {
    return ControllerType::Auto;
  }
  return ControllerType::Marlin;
}

const char *controllerSelectionModeToCStr(ControllerSelectionMode mode) {
  switch (mode) {
    case ControllerSelectionMode::Auto:
      return "auto";
    case ControllerSelectionMode::Manual:
      return "manual";
  }
  return "manual";
}

ControllerSelectionMode parseControllerSelectionMode(const std::string &raw) {
  std::string lower = toLowerCopy(trimCopy(raw));
  if (lower == "auto") {
    return ControllerSelectionMode::Auto;
  }
  return ControllerSelectionMode::Manual;
}

const char *controllerMotionStateToCStr(ControllerMotionState state) {
  switch (state) {
    case ControllerMotionState::Unknown:
      return "unknown";
    case ControllerMotionState::Idle:
      return "idle";
    case ControllerMotionState::AcknowledgedMoving:
      return "acknowledged_moving";
    case ControllerMotionState::Settling:
      return "settling";
    case ControllerMotionState::Hold:
      return "hold";
    case ControllerMotionState::Alarm:
      return "alarm";
    case ControllerMotionState::Homing:
      return "homing";
    case ControllerMotionState::Door:
      return "door";
    case ControllerMotionState::Check:
      return "check";
  }
  return "unknown";
}

// --- MarlinControllerAdapter ---

ControllerType MarlinControllerAdapter::type() const { return ControllerType::Marlin; }
const char *MarlinControllerAdapter::typeName() const { return "marlin"; }
const char *MarlinControllerAdapter::defaultIdentity() const { return "Marlin 2.1.1"; }
uint32_t MarlinControllerAdapter::defaultBaudrate() const { return 250000; }

ControllerCapabilities MarlinControllerAdapter::defaultCapabilities() const {
  ControllerCapabilities caps;
  caps.homing = true;
  caps.absoluteMachineMove = true;
  caps.positionReports = true;
  caps.pause = true;
  caps.resume = true;
  caps.stop = true;
  caps.feedOverride = true;
  caps.arcs = true;
  caps.toolChange = true;
  caps.realtimeStatus = false;
  caps.workCoordinateSystems = false;
  caps.g92Offset = true;
  caps.nativeProbe = true;
  caps.eepromSettings = true;
  caps.marlinMotionConfig = true;
  caps.grblSettings = false;
  caps.laserMode = false;
  caps.alarmUnlock = false;
  return caps;
}

ControllerCommand MarlinControllerAdapter::getPosition() const {
  return makeLineCmd("M114", false);
}

ControllerCommand MarlinControllerAdapter::getStatus() const {
  return makeLineCmd("M114", false);
}

ControllerCommand MarlinControllerAdapter::setWorkZero(const std::string &axes,
                                                       float x,
                                                       float y,
                                                       float z,
                                                       bool /*useG92*/) const {
  std::string args = buildAxisArgs(axes, x, y, z);
  if (args.empty()) {
    args = " X0 Y0 Z0";
  }
  return makeLineCmd("G92" + args, false);
}

std::vector<ControllerCommand> MarlinControllerAdapter::moveTo(
    const ControllerMoveOptions &opts) const {
  std::vector<ControllerCommand> cmds;
  cmds.push_back(makeLineCmd("G90", false));
  cmds.push_back(makeLineCmd(buildMoveCommandLine(opts), false));
  return cmds;
}

std::vector<ControllerCommand> MarlinControllerAdapter::moveRelative(
    const ControllerMoveOptions &opts) const {
  std::vector<ControllerCommand> cmds;
  cmds.push_back(makeLineCmd("G91", false));
  ControllerMoveOptions relOpts = opts;
  relOpts.machineCoords = false;
  cmds.push_back(makeLineCmd(buildMoveCommandLine(relOpts), false));
  cmds.push_back(makeLineCmd("G90", false));
  return cmds;
}

std::vector<ControllerCommand> MarlinControllerAdapter::waitForIdle() const {
  std::vector<ControllerCommand> cmds;
  cmds.push_back(makeLineCmd("M400", true));
  return cmds;
}

std::vector<ControllerCommand> MarlinControllerAdapter::probe(
    const ControllerProbeOptions &opts) const {
  std::vector<ControllerCommand> cmds;
  char axisUpper = static_cast<char>(std::toupper(static_cast<unsigned char>(opts.axis)));
  if (axisUpper != 'X' && axisUpper != 'Y' && axisUpper != 'Z') {
    axisUpper = 'Z';
  }
  if (opts.relative) {
    cmds.push_back(makeLineCmd("G91", false));
  }
  std::string line = "G38.2 ";
  line.push_back(axisUpper);
  line += formatFloat(opts.distance);
  if (opts.feed > 0.0f) {
    line += " F" + formatFloat(opts.feed);
  }
  cmds.push_back(makeLineCmd(line, true));
  if (opts.relative) {
    cmds.push_back(makeLineCmd("G90", false));
  }
  return cmds;
}

ControllerCommand MarlinControllerAdapter::stopSpindle() const {
  return makeLineCmd("M5", false);
}

ControllerCommand MarlinControllerAdapter::pause(bool realtimeSupported) const {
  if (realtimeSupported) {
    return makeLineCmd("P000", false);
  }
  return ControllerCommand();
}

ControllerCommand MarlinControllerAdapter::resume(bool realtimeSupported) const {
  if (realtimeSupported) {
    return makeLineCmd("R000", false);
  }
  return ControllerCommand();
}

std::vector<ControllerCommand> MarlinControllerAdapter::abort(bool homingInFlight) const {
  std::vector<ControllerCommand> cmds;
  if (homingInFlight) {
    cmds.push_back(makeLineCmd("M112", false));
  } else {
    cmds.push_back(makeLineCmd("M410", false));
    cmds.push_back(makeLineCmd("M5", false));
  }
  return cmds;
}

ControllerCommand MarlinControllerAdapter::home(const std::string &axes) const {
  std::string lower = toLowerCopy(axes);
  if (lower.empty() || lower.find("all") != std::string::npos) {
    return makeLineCmd("G28", true);
  }
  std::string cmd = "G28";
  if (lower.find('x') != std::string::npos) cmd += " X";
  if (lower.find('y') != std::string::npos) cmd += " Y";
  if (lower.find('z') != std::string::npos) cmd += " Z";
  return makeLineCmd(cmd, true);
}

ControllerCommand MarlinControllerAdapter::unlock() const {
  return makeLineCmd("M999", false);
}

ControllerCommand MarlinControllerAdapter::identify() const {
  return makeLineCmd("M115", false);
}

bool MarlinControllerAdapter::isTerminalResponse(const std::string &response) const {
  std::vector<std::string> lines = splitLines(response);
  for (size_t i = 0; i < lines.size(); ++i) {
    std::string lower = toLowerCopy(lines[i]);
    if (lower == "ok" || lower.find("ok ") == 0 ||
        lower.find("error:") == 0 || lower.find("alarm:") == 0 ||
        lower.find("!!") == 0) {
      return true;
    }
  }
  return false;
}

bool MarlinControllerAdapter::hasError(const std::string &response, int *outCode) const {
  std::string lower = toLowerCopy(response);
  if (outCode) {
    *outCode = 0;
  }
  return lower.find("error:") != std::string::npos ||
         lower.find("alarm:") != std::string::npos ||
         lower.find("!!") != std::string::npos;
}

bool MarlinControllerAdapter::isBusy(const std::string &response) const {
  return toLowerCopy(response).find("busy:") != std::string::npos;
}

bool MarlinControllerAdapter::parseStatus(const std::string &response,
                                          ControllerStatusReport &out,
                                          const ControllerPosition * /*lastWco*/) const {
  out = ControllerStatusReport();
  std::vector<std::string> lines = splitLines(response);
  if (lines.empty()) {
    return false;
  }

  bool sawBusy = false;
  bool sawOk = false;
  bool sawErr = false;

  for (size_t i = 0; i < lines.size(); ++i) {
    const std::string &line = lines[i];
    std::string lower = toLowerCopy(line);
    if (lower == "ok" || lower.find("ok ") == 0) {
      sawOk = true;
    }
    if (lower.find("busy:") != std::string::npos) {
      sawBusy = true;
    }
    if (lower.find("error:") != std::string::npos ||
        lower.find("alarm:") != std::string::npos ||
        lower.find("!!") != std::string::npos) {
      sawErr = true;
    }

    float x = 0, y = 0, z = 0;
    if (parseAxisValue(line, "X:", x) &&
        parseAxisValue(line, "Y:", y) &&
        parseAxisValue(line, "Z:", z)) {
      out.position.valid = true;
      out.position.hasWork = true;
      out.position.workX = x;
      out.position.workY = y;
      out.position.workZ = z;
    }
    long cx = 0, cy = 0, cz = 0;
    size_t countPos = line.find("Count ");
    if (countPos != std::string::npos) {
      std::string countPart = line.substr(countPos);
      if (parseCountValue(countPart, "X:", cx) &&
          parseCountValue(countPart, "Y:", cy) &&
          parseCountValue(countPart, "Z:", cz)) {
        out.position.hasCounts = true;
        out.position.countX = cx;
        out.position.countY = cy;
        out.position.countZ = cz;
      }
    }
  }

  out.commandAcknowledged = sawOk;
  if (sawErr) {
    out.valid = true;
    out.motionState = ControllerMotionState::Alarm;
    out.motionComplete = false;
    out.rawState = "error";
    return true;
  }
  if (sawBusy) {
    out.valid = true;
    out.motionState = ControllerMotionState::Settling;
    out.motionComplete = false;
    out.rawState = "busy";
    return true;
  }
  if (out.position.valid || sawOk) {
    out.valid = true;
    out.motionState = sawOk ? ControllerMotionState::Idle : ControllerMotionState::Unknown;
    // Receiving "ok" on a buffered G0/G1 move only acknowledges planner queueing;
    // physical motion completion requires M400 or explicit idle confirmation.
    out.motionComplete = false;
    out.rawState = sawOk ? "ok" : "position";
    return true;
  }
  return false;
}

// --- GrblControllerAdapter ---

ControllerType GrblControllerAdapter::type() const { return ControllerType::Grbl; }
const char *GrblControllerAdapter::typeName() const { return "grbl"; }
const char *GrblControllerAdapter::defaultIdentity() const { return "Grbl 1.1h"; }
uint32_t GrblControllerAdapter::defaultBaudrate() const { return 115200; }

ControllerCapabilities GrblControllerAdapter::defaultCapabilities() const {
  ControllerCapabilities caps;
  caps.homing = true;
  caps.absoluteMachineMove = true;
  caps.positionReports = true;
  caps.pause = true;
  caps.resume = true;
  caps.stop = true;
  caps.feedOverride = true;
  caps.arcs = true;
  caps.toolChange = true;
  caps.realtimeStatus = true;
  caps.workCoordinateSystems = true;
  caps.g92Offset = true;
  caps.nativeProbe = true;
  caps.eepromSettings = true;
  caps.marlinMotionConfig = false;
  caps.grblSettings = true;
  caps.laserMode = true;
  caps.alarmUnlock = true;
  return caps;
}

ControllerCommand GrblControllerAdapter::getPosition() const {
  return makeRealtimeCmd('?');
}

ControllerCommand GrblControllerAdapter::getStatus() const {
  return makeRealtimeCmd('?');
}

ControllerCommand GrblControllerAdapter::setWorkZero(const std::string &axes,
                                                     float x,
                                                     float y,
                                                     float z,
                                                     bool useG92) const {
  std::string args = buildAxisArgs(axes, x, y, z);
  if (args.empty()) {
    args = " X0 Y0 Z0";
  }
  if (useG92) {
    return makeLineCmd("G92" + args, false);
  }
  return makeLineCmd("G10 L20 P1" + args, false);
}

std::vector<ControllerCommand> GrblControllerAdapter::moveTo(
    const ControllerMoveOptions &opts) const {
  std::vector<ControllerCommand> cmds;
  cmds.push_back(makeLineCmd("G90", false));
  cmds.push_back(makeLineCmd(buildMoveCommandLine(opts), false));
  return cmds;
}

std::vector<ControllerCommand> GrblControllerAdapter::moveRelative(
    const ControllerMoveOptions &opts) const {
  std::vector<ControllerCommand> cmds;
  cmds.push_back(makeLineCmd("G91", false));
  ControllerMoveOptions relOpts = opts;
  relOpts.machineCoords = false;
  cmds.push_back(makeLineCmd(buildMoveCommandLine(relOpts), false));
  cmds.push_back(makeLineCmd("G90", false));
  return cmds;
}

std::vector<ControllerCommand> GrblControllerAdapter::waitForIdle() const {
  std::vector<ControllerCommand> cmds;
  cmds.push_back(makeLineCmd("G4 P0", true));
  cmds.push_back(makeRealtimeCmd('?'));
  return cmds;
}

std::vector<ControllerCommand> GrblControllerAdapter::probe(
    const ControllerProbeOptions &opts) const {
  std::vector<ControllerCommand> cmds;
  char axisUpper = static_cast<char>(std::toupper(static_cast<unsigned char>(opts.axis)));
  if (axisUpper != 'X' && axisUpper != 'Y' && axisUpper != 'Z') {
    axisUpper = 'Z';
  }
  if (opts.relative) {
    cmds.push_back(makeLineCmd("G91", false));
  }
  std::string line = "G38.2 ";
  line.push_back(axisUpper);
  line += formatFloat(opts.distance);
  if (opts.feed > 0.0f) {
    line += " F" + formatFloat(opts.feed);
  }
  cmds.push_back(makeLineCmd(line, true));
  if (opts.relative) {
    cmds.push_back(makeLineCmd("G90", false));
  }
  return cmds;
}

ControllerCommand GrblControllerAdapter::stopSpindle() const {
  return makeLineCmd("M5", false);
}

ControllerCommand GrblControllerAdapter::pause(bool /*realtimeSupported*/) const {
  return makeRealtimeCmd('!');
}

ControllerCommand GrblControllerAdapter::resume(bool /*realtimeSupported*/) const {
  return makeRealtimeCmd('~');
}

std::vector<ControllerCommand> GrblControllerAdapter::abort(bool /*homingInFlight*/) const {
  std::vector<ControllerCommand> cmds;
  cmds.push_back(makeRealtimeCmd(0x18));
  cmds.push_back(makeLineCmd("M5", false));
  return cmds;
}

ControllerCommand GrblControllerAdapter::home(const std::string & /*axes*/) const {
  // Standard GRBL 1.1 homes all configured axes via $H.
  return makeLineCmd("$H", true);
}

ControllerCommand GrblControllerAdapter::unlock() const {
  return makeLineCmd("$X", false);
}

ControllerCommand GrblControllerAdapter::identify() const {
  return makeLineCmd("$I", false);
}

bool GrblControllerAdapter::isTerminalResponse(const std::string &response) const {
  std::vector<std::string> lines = splitLines(response);
  for (size_t i = 0; i < lines.size(); ++i) {
    const std::string &line = lines[i];
    std::string lower = toLowerCopy(line);
    if (lower == "ok" || lower.find("error:") == 0 || lower.find("alarm:") == 0) {
      return true;
    }
    if (!line.empty() && line.front() == '<' && line.back() == '>') {
      return true;
    }
  }
  return false;
}

bool GrblControllerAdapter::hasError(const std::string &response, int *outCode) const {
  if (outCode) {
    *outCode = 0;
  }
  std::vector<std::string> lines = splitLines(response);
  for (size_t i = 0; i < lines.size(); ++i) {
    std::string lower = toLowerCopy(lines[i]);
    if (lower.find("error:") == 0) {
      int code = 0;
      if (outCode && parseTrailingInt(lines[i], 6, code)) {
        *outCode = code;
      }
      return true;
    }
    if (lower.find("alarm:") == 0) {
      int code = 0;
      if (outCode && parseTrailingInt(lines[i], 6, code)) {
        *outCode = code;
      }
      return true;
    }
  }
  return false;
}

bool GrblControllerAdapter::isBusy(const std::string &response) const {
  std::string lower = toLowerCopy(response);
  return lower.find("<run") != std::string::npos ||
         lower.find("<home") != std::string::npos ||
         lower.find("<jog") != std::string::npos;
}

bool GrblControllerAdapter::parseStatus(const std::string &response,
                                        ControllerStatusReport &out,
                                        const ControllerPosition *lastWco) const {
  out = ControllerStatusReport();
  std::vector<std::string> lines = splitLines(response);
  if (lines.empty()) {
    return false;
  }

  bool sawStatusFrame = false;
  for (size_t i = 0; i < lines.size(); ++i) {
    const std::string &line = lines[i];
    std::string lower = toLowerCopy(line);

    if (lower == "ok") {
      out.valid = true;
      out.commandAcknowledged = true;
      if (!sawStatusFrame && out.motionState == ControllerMotionState::Unknown) {
        out.motionState = ControllerMotionState::AcknowledgedMoving;
        out.motionComplete = false;
        out.rawState = "ok";
      }
      continue;
    }
    if (lower.find("error:") == 0) {
      out.valid = true;
      int code = 0;
      parseTrailingInt(line, 6, code);
      out.errorCode = code;
      out.rawState = line;
      return true;
    }
    if (lower.find("alarm:") == 0) {
      out.valid = true;
      int code = 0;
      parseTrailingInt(line, 6, code);
      out.alarmCode = code;
      out.motionState = ControllerMotionState::Alarm;
      out.motionComplete = false;
      out.rawState = line;
      return true;
    }

    if (line.size() >= 3 && line.front() == '<' && line.back() == '>') {
      sawStatusFrame = true;
      out.valid = true;
      std::string inner = line.substr(1, line.size() - 2);
      size_t pos = 0;
      bool firstField = true;
      while (pos <= inner.size()) {
        size_t sep = inner.find('|', pos);
        std::string token = (sep == std::string::npos) ? inner.substr(pos)
                                                       : inner.substr(pos, sep - pos);
        if (firstField) {
          firstField = false;
          out.rawState = token;
          std::string stateLower = toLowerCopy(token);
          if (stateLower == "idle") {
            out.motionState = ControllerMotionState::Idle;
            out.motionComplete = true;
          } else if (stateLower == "run") {
            out.motionState = ControllerMotionState::AcknowledgedMoving;
            out.motionComplete = false;
          } else if (stateLower.find("hold") == 0) {
            out.motionState = ControllerMotionState::Hold;
            out.motionComplete = false;
          } else if (stateLower == "alarm") {
            out.motionState = ControllerMotionState::Alarm;
            out.motionComplete = false;
          } else if (stateLower == "home") {
            out.motionState = ControllerMotionState::Homing;
            out.motionComplete = false;
          } else if (stateLower == "jog") {
            out.motionState = ControllerMotionState::AcknowledgedMoving;
            out.motionComplete = false;
          } else if (stateLower.find("door") == 0) {
            out.motionState = ControllerMotionState::Door;
            out.motionComplete = false;
          } else if (stateLower == "check") {
            out.motionState = ControllerMotionState::Check;
            out.motionComplete = false;
          }
        } else if (token.find("MPos:") == 0) {
          float mx = 0, my = 0, mz = 0;
          if (parseTriplet(token.substr(5), mx, my, mz)) {
            out.position.valid = true;
            out.position.hasMachine = true;
            out.position.machineX = mx;
            out.position.machineY = my;
            out.position.machineZ = mz;
          }
        } else if (token.find("WPos:") == 0) {
          float wx = 0, wy = 0, wz = 0;
          if (parseTriplet(token.substr(5), wx, wy, wz)) {
            out.position.valid = true;
            out.position.hasWork = true;
            out.position.workX = wx;
            out.position.workY = wy;
            out.position.workZ = wz;
          }
        } else if (token.find("WCO:") == 0) {
          float ox = 0, oy = 0, oz = 0;
          if (parseTriplet(token.substr(4), ox, oy, oz)) {
            out.position.hasWco = true;
            out.position.wcoX = ox;
            out.position.wcoY = oy;
            out.position.wcoZ = oz;
          }
        }
        if (sep == std::string::npos) {
          break;
        }
        pos = sep + 1;
      }

      const ControllerPosition *wcoSrc =
          out.position.hasWco ? &out.position
                              : (lastWco && lastWco->hasWco ? lastWco : nullptr);
      if (wcoSrc) {
        if (!out.position.hasWco) {
          out.position.hasWco = true;
          out.position.wcoX = wcoSrc->wcoX;
          out.position.wcoY = wcoSrc->wcoY;
          out.position.wcoZ = wcoSrc->wcoZ;
        }
        if (out.position.hasMachine && !out.position.hasWork) {
          out.position.hasWork = true;
          out.position.workX = out.position.machineX - wcoSrc->wcoX;
          out.position.workY = out.position.machineY - wcoSrc->wcoY;
          out.position.workZ = out.position.machineZ - wcoSrc->wcoZ;
        } else if (out.position.hasWork && !out.position.hasMachine) {
          out.position.hasMachine = true;
          out.position.machineX = out.position.workX + wcoSrc->wcoX;
          out.position.machineY = out.position.workY + wcoSrc->wcoY;
          out.position.machineZ = out.position.workZ + wcoSrc->wcoZ;
        }
      } else if (out.position.hasMachine && !out.position.hasWork) {
        out.position.hasWork = true;
        out.position.workX = out.position.machineX;
        out.position.workY = out.position.machineY;
        out.position.workZ = out.position.machineZ;
      }
    }
  }

  return out.valid;
}

// --- Factory & Auto-Detection ---

const IControllerAdapter &getControllerAdapter(ControllerType type) {
  static MarlinControllerAdapter marlinAdapter;
  static GrblControllerAdapter grblAdapter;
  if (type == ControllerType::Grbl) {
    return grblAdapter;
  }
  return marlinAdapter;
}

ControllerType detectControllerTypeFromResponse(const std::string &response) {
  std::string lower = toLowerCopy(response);
  if (lower.empty()) {
    return ControllerType::Auto;
  }

  if (lower.find("firmware_name:marlin") != std::string::npos ||
      lower.find("protocol_version:") != std::string::npos ||
      lower.find("cap:") != std::string::npos ||
      lower.find("echo:marlin") != std::string::npos ||
      lower.find("count x:") != std::string::npos) {
    return ControllerType::Marlin;
  }

  if (lower.find("grbl ") != std::string::npos ||
      lower.find("[ver:") != std::string::npos ||
      lower.find("[opt:") != std::string::npos ||
      lower.find("<idle|") != std::string::npos ||
      lower.find("<run|") != std::string::npos ||
      lower.find("<hold") != std::string::npos ||
      lower.find("<alarm|") != std::string::npos ||
      lower.find("<home|") != std::string::npos ||
      lower.find("<jog|") != std::string::npos) {
    return ControllerType::Grbl;
  }

  return ControllerType::Auto;
}
