#include "work_coordinates.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>

namespace {

std::string toLowerTrim(const std::string &s) {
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
  std::string out = s.substr(start, end - start);
  for (size_t i = 0; i < out.size(); ++i) {
    out[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(out[i])));
  }
  return out;
}

std::string formatCoordFloat(float v) {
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

bool parseTripletCsv(const std::string &csv, float &x, float &y, float &z) {
  const char *p = csv.c_str();
  char *e1 = nullptr;
  x = std::strtof(p, &e1);
  if (e1 == p || *e1 != ',') return false;
  char *e2 = nullptr;
  y = std::strtof(e1 + 1, &e2);
  if (e2 == e1 + 1 || *e2 != ',') return false;
  char *e3 = nullptr;
  z = std::strtof(e2 + 1, &e3);
  if (e3 == e2 + 1) return false;
  return true;
}

}  // namespace

const char *wcsSlotToCStr(WcsSlot slot) {
  switch (slot) {
    case WcsSlot::G54: return "G54";
    case WcsSlot::G55: return "G55";
    case WcsSlot::G56: return "G56";
    case WcsSlot::G57: return "G57";
    case WcsSlot::G58: return "G58";
    case WcsSlot::G59: return "G59";
  }
  return "G54";
}

bool parseWcsSlot(const std::string &raw, WcsSlot &out) {
  std::string s = toLowerTrim(raw);
  if (s == "g54" || s == "p1" || s == "1") { out = WcsSlot::G54; return true; }
  if (s == "g55" || s == "p2" || s == "2") { out = WcsSlot::G55; return true; }
  if (s == "g56" || s == "p3" || s == "3") { out = WcsSlot::G56; return true; }
  if (s == "g57" || s == "p4" || s == "4") { out = WcsSlot::G57; return true; }
  if (s == "g58" || s == "p5" || s == "5") { out = WcsSlot::G58; return true; }
  if (s == "g59" || s == "p6" || s == "6") { out = WcsSlot::G59; return true; }
  return false;
}

uint8_t wcsSlotToPNumber(WcsSlot slot) {
  return static_cast<uint8_t>(slot);
}

const char *workOffsetMethodToCStr(WorkOffsetMethod method) {
  switch (method) {
    case WorkOffsetMethod::Auto: return "auto";
    case WorkOffsetMethod::G10L20: return "g10_l20";
    case WorkOffsetMethod::G10L2: return "g10_l2";
    case WorkOffsetMethod::G92: return "g92";
  }
  return "auto";
}

WorkOffsetMethod parseWorkOffsetMethod(const std::string &raw) {
  std::string s = toLowerTrim(raw);
  if (s == "g10_l20" || s == "g10l20") return WorkOffsetMethod::G10L20;
  if (s == "g10_l2" || s == "g10l2") return WorkOffsetMethod::G10L2;
  if (s == "g92") return WorkOffsetMethod::G92;
  return WorkOffsetMethod::Auto;
}

const char *workCoordTrustStatusToCStr(WorkCoordTrustStatus status) {
  switch (status) {
    case WorkCoordTrustStatus::Trusted: return "trusted";
    case WorkCoordTrustStatus::Unhomed: return "unhomed";
    case WorkCoordTrustStatus::ControllerReset: return "controller_reset";
    case WorkCoordTrustStatus::BootSessionChanged: return "boot_session_changed";
    case WorkCoordTrustStatus::HomingEpochMismatch: return "homing_epoch_mismatch";
    case WorkCoordTrustStatus::VolatileG92: return "volatile_g92";
    case WorkCoordTrustStatus::UntrustedFrame: return "untrusted_frame";
  }
  return "untrusted_frame";
}

std::string buildSelectWcsCommand(WcsSlot slot) {
  return std::string(wcsSlotToCStr(slot));
}

std::string buildSetCoordinateCommand(ControllerType ctrlType,
                                      WcsSlot slot,
                                      WorkOffsetMethod method,
                                      bool hasX,
                                      float x,
                                      bool hasY,
                                      float y,
                                      bool hasZ,
                                      float z) {
  std::string args;
  if (hasX) args += " X" + formatCoordFloat(x);
  if (hasY) args += " Y" + formatCoordFloat(y);
  if (hasZ) args += " Z" + formatCoordFloat(z);
  if (args.empty()) {
    return "";
  }

  if (ctrlType == ControllerType::Grbl) {
    if (method == WorkOffsetMethod::G92) {
      return "G92" + args;
    }
    char prefix[32];
    const int lMode = (method == WorkOffsetMethod::G10L2) ? 2 : 20;
    std::snprintf(prefix, sizeof(prefix), "G10 L%d P%u", lMode, static_cast<unsigned>(wcsSlotToPNumber(slot)));
    return std::string(prefix) + args;
  }

  return "G92" + args;
}

std::string buildClearG92Command(ControllerType ctrlType) {
  if (ctrlType == ControllerType::Grbl) {
    return "G92.1";
  }
  return "G92 X0 Y0 Z0";
}

bool parseGrblParametersResponse(const std::string &response, WcsTable &out) {
  bool parsedAny = false;
  size_t pos = 0;
  while (pos < response.size()) {
    size_t open = response.find('[', pos);
    if (open == std::string::npos) break;
    size_t close = response.find(']', open);
    if (close == std::string::npos) break;

    std::string entry = response.substr(open + 1, close - open - 1);
    size_t colon = entry.find(':');
    if (colon != std::string::npos) {
      std::string tag = toLowerTrim(entry.substr(0, colon));
      std::string rest = entry.substr(colon + 1);
      WcsSlot slot = WcsSlot::G54;
      if (parseWcsSlot(tag, slot)) {
        float x = 0, y = 0, z = 0;
        if (parseTripletCsv(rest, x, y, z)) {
          size_t idx = static_cast<size_t>(wcsSlotToPNumber(slot)) - 1;
          out.slots[idx].valid = true;
          out.slots[idx].x = x;
          out.slots[idx].y = y;
          out.slots[idx].z = z;
          parsedAny = true;
        }
      } else if (tag == "g92") {
        float x = 0, y = 0, z = 0;
        if (parseTripletCsv(rest, x, y, z)) {
          out.g92.valid = true;
          out.g92.x = x;
          out.g92.y = y;
          out.g92.z = z;
          parsedAny = true;
        }
      } else if (tag == "prb") {
        size_t secondColon = rest.find(':');
        std::string coords = (secondColon == std::string::npos) ? rest : rest.substr(0, secondColon);
        float x = 0, y = 0, z = 0;
        if (parseTripletCsv(coords, x, y, z)) {
          out.prb.valid = true;
          out.prb.x = x;
          out.prb.y = y;
          out.prb.z = z;
          out.prbSuccess = (secondColon != std::string::npos &&
                            secondColon + 1 < rest.size() &&
                            rest[secondColon + 1] == '1');
          parsedAny = true;
        }
      }
    }
    pos = close + 1;
  }
  return parsedAny;
}

WorkAreaTrustResult evaluateWorkCoordinateTrust(const WorkAreaTrustInput &in) {
  WorkAreaTrustResult res;
  if (in.controllerReset) {
    res.trusted = false;
    res.canRestore = false;
    res.status = WorkCoordTrustStatus::ControllerReset;
    res.reason = "Controller reset detected; re-home machine before trusting or restoring coordinates.";
    return res;
  }
  if (!in.frameTrusted || !in.frameAbsoluteFromHome) {
    res.trusted = false;
    res.canRestore = false;
    res.status = WorkCoordTrustStatus::Unhomed;
    res.reason = "Machine is not homed; Home All is required before saved coordinates can be trusted or restored.";
    return res;
  }
  if (!in.savedBootSessionId.empty() && in.savedBootSessionId != in.frameBootSessionId) {
    res.trusted = false;
    res.canRestore = in.hasMachineCoords;
    res.status = WorkCoordTrustStatus::BootSessionChanged;
    res.reason = in.hasMachineCoords
        ? "Saved in an earlier boot session; restore into active homed frame to reactivate."
        : "Saved in an earlier boot session without machine coordinates.";
    return res;
  }
  if ((in.savedHomingEpoch > 0 && in.savedHomingEpoch != in.frameHomingEpoch) ||
      (!in.savedHomingSessionId.empty() && in.savedHomingSessionId != in.frameHomingSessionId)) {
    res.trusted = false;
    res.canRestore = in.hasMachineCoords;
    res.status = WorkCoordTrustStatus::HomingEpochMismatch;
    res.reason = in.hasMachineCoords
        ? "Machine was re-homed since this area was saved; verify and activate before cutting."
        : "Machine was re-homed and saved area has no machine coordinates.";
    return res;
  }
  if (in.method == WorkOffsetMethod::G92 && !in.hasMachineCoords) {
    res.trusted = false;
    res.canRestore = false;
    res.status = WorkCoordTrustStatus::VolatileG92;
    res.reason = "G92 offset without machine coordinates is volatile across resets.";
    return res;
  }

  res.trusted = true;
  res.canRestore = true;
  res.status = WorkCoordTrustStatus::Trusted;
  res.reason = "Matches active homed machine frame.";
  return res;
}

bool responseIndicatesGrblReset(const std::string &response) {
  std::string lower = toLowerTrim(response);
  return lower.find("grbl ") != std::string::npos &&
         (lower.find("['$' for help]") != std::string::npos || lower.find("grbl 1.") != std::string::npos);
}
