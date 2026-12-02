#pragma once

#include <cstdint>
#include <string>
#include <vector>

/**
 * Supported CNC controller firmware dialects.
 * Future extensions: FluidNC, GrblHal.
 */
enum class ControllerType {
  Auto = 0,
  Marlin = 1,
  Grbl = 2
};

enum class ControllerSelectionMode {
  Auto = 0,
  Manual = 1
};

enum class ControllerMotionState {
  Unknown = 0,
  Idle = 1,
  AcknowledgedMoving = 2,
  Settling = 3,
  Hold = 4,
  Alarm = 5,
  Homing = 6,
  Door = 7,
  Check = 8
};

struct ControllerCapabilities {
  bool homing = true;
  bool absoluteMachineMove = true;
  bool positionReports = true;
  bool pause = true;
  bool resume = true;
  bool stop = true;
  bool feedOverride = true;
  bool arcs = true;
  bool toolChange = true;
  bool realtimeStatus = false;
  bool workCoordinateSystems = false;
  bool g92Offset = true;
  bool nativeProbe = true;
  bool eepromSettings = true;
  bool marlinMotionConfig = false;
  bool grblSettings = false;
  bool laserMode = false;
  bool alarmUnlock = false;
};

struct ControllerCommand {
  std::string text;
  uint8_t realtimeByte = 0;
  bool expectsOk = true;
  bool waitsForMotionComplete = false;

  bool isRealtime() const { return realtimeByte != 0; }
  bool isEmpty() const { return text.empty() && realtimeByte == 0; }
};

struct ControllerPosition {
  bool valid = false;
  bool hasMachine = false;
  bool hasWork = false;
  bool hasWco = false;
  bool hasCounts = false;
  float machineX = 0.0f;
  float machineY = 0.0f;
  float machineZ = 0.0f;
  float workX = 0.0f;
  float workY = 0.0f;
  float workZ = 0.0f;
  float wcoX = 0.0f;
  float wcoY = 0.0f;
  float wcoZ = 0.0f;
  long countX = 0;
  long countY = 0;
  long countZ = 0;
};

struct ControllerStatusReport {
  bool valid = false;
  ControllerMotionState motionState = ControllerMotionState::Unknown;
  bool commandAcknowledged = false;
  bool motionComplete = false;
  ControllerPosition position;
  int errorCode = 0;
  int alarmCode = 0;
  std::string rawState;
};

struct ControllerMoveOptions {
  bool hasX = false;
  bool hasY = false;
  bool hasZ = false;
  float x = 0.0f;
  float y = 0.0f;
  float z = 0.0f;
  float feed = 0.0f;
  bool rapid = false;
  bool machineCoords = false;
};

struct ControllerProbeOptions {
  char axis = 'Z';
  float distance = -25.0f;
  float feed = 100.0f;
  bool relative = true;
};

const char *controllerTypeToCStr(ControllerType type);
ControllerType parseControllerType(const std::string &raw);
const char *controllerSelectionModeToCStr(ControllerSelectionMode mode);
ControllerSelectionMode parseControllerSelectionMode(const std::string &raw);
const char *controllerMotionStateToCStr(ControllerMotionState state);

class IControllerAdapter {
 public:
  virtual ~IControllerAdapter() {}

  virtual ControllerType type() const = 0;
  virtual const char *typeName() const = 0;
  virtual const char *defaultIdentity() const = 0;
  virtual uint32_t defaultBaudrate() const = 0;
  virtual ControllerCapabilities defaultCapabilities() const = 0;

  virtual ControllerCommand getPosition() const = 0;
  virtual ControllerCommand getStatus() const = 0;
  virtual ControllerCommand setWorkZero(const std::string &axes,
                                        float x = 0.0f,
                                        float y = 0.0f,
                                        float z = 0.0f,
                                        bool useG92 = false) const = 0;
  virtual std::vector<ControllerCommand> moveTo(const ControllerMoveOptions &opts) const = 0;
  virtual std::vector<ControllerCommand> moveRelative(const ControllerMoveOptions &opts) const = 0;
  virtual std::vector<ControllerCommand> waitForIdle() const = 0;
  virtual std::vector<ControllerCommand> probe(const ControllerProbeOptions &opts) const = 0;
  virtual ControllerCommand stopSpindle() const = 0;
  virtual ControllerCommand pause(bool realtimeSupported) const = 0;
  virtual ControllerCommand resume(bool realtimeSupported) const = 0;
  virtual std::vector<ControllerCommand> abort(bool homingInFlight) const = 0;
  virtual ControllerCommand home(const std::string &axes) const = 0;
  virtual ControllerCommand unlock() const = 0;
  virtual ControllerCommand identify() const = 0;

  virtual bool isTerminalResponse(const std::string &response) const = 0;
  virtual bool hasError(const std::string &response, int *outCode = nullptr) const = 0;
  virtual bool isBusy(const std::string &response) const = 0;
  virtual bool parseStatus(const std::string &response,
                           ControllerStatusReport &out,
                           const ControllerPosition *lastWco = nullptr) const = 0;
};

class MarlinControllerAdapter : public IControllerAdapter {
 public:
  ControllerType type() const override;
  const char *typeName() const override;
  const char *defaultIdentity() const override;
  uint32_t defaultBaudrate() const override;
  ControllerCapabilities defaultCapabilities() const override;

  ControllerCommand getPosition() const override;
  ControllerCommand getStatus() const override;
  ControllerCommand setWorkZero(const std::string &axes,
                                float x = 0.0f,
                                float y = 0.0f,
                                float z = 0.0f,
                                bool useG92 = false) const override;
  std::vector<ControllerCommand> moveTo(const ControllerMoveOptions &opts) const override;
  std::vector<ControllerCommand> moveRelative(const ControllerMoveOptions &opts) const override;
  std::vector<ControllerCommand> waitForIdle() const override;
  std::vector<ControllerCommand> probe(const ControllerProbeOptions &opts) const override;
  ControllerCommand stopSpindle() const override;
  ControllerCommand pause(bool realtimeSupported) const override;
  ControllerCommand resume(bool realtimeSupported) const override;
  std::vector<ControllerCommand> abort(bool homingInFlight) const override;
  ControllerCommand home(const std::string &axes) const override;
  ControllerCommand unlock() const override;
  ControllerCommand identify() const override;

  bool isTerminalResponse(const std::string &response) const override;
  bool hasError(const std::string &response, int *outCode = nullptr) const override;
  bool isBusy(const std::string &response) const override;
  bool parseStatus(const std::string &response,
                   ControllerStatusReport &out,
                   const ControllerPosition *lastWco = nullptr) const override;
};

class GrblControllerAdapter : public IControllerAdapter {
 public:
  ControllerType type() const override;
  const char *typeName() const override;
  const char *defaultIdentity() const override;
  uint32_t defaultBaudrate() const override;
  ControllerCapabilities defaultCapabilities() const override;

  ControllerCommand getPosition() const override;
  ControllerCommand getStatus() const override;
  ControllerCommand setWorkZero(const std::string &axes,
                                float x = 0.0f,
                                float y = 0.0f,
                                float z = 0.0f,
                                bool useG92 = false) const override;
  std::vector<ControllerCommand> moveTo(const ControllerMoveOptions &opts) const override;
  std::vector<ControllerCommand> moveRelative(const ControllerMoveOptions &opts) const override;
  std::vector<ControllerCommand> waitForIdle() const override;
  std::vector<ControllerCommand> probe(const ControllerProbeOptions &opts) const override;
  ControllerCommand stopSpindle() const override;
  ControllerCommand pause(bool realtimeSupported) const override;
  ControllerCommand resume(bool realtimeSupported) const override;
  std::vector<ControllerCommand> abort(bool homingInFlight) const override;
  ControllerCommand home(const std::string &axes) const override;
  ControllerCommand unlock() const override;
  ControllerCommand identify() const override;

  bool isTerminalResponse(const std::string &response) const override;
  bool hasError(const std::string &response, int *outCode = nullptr) const override;
  bool isBusy(const std::string &response) const override;
  bool parseStatus(const std::string &response,
                   ControllerStatusReport &out,
                   const ControllerPosition *lastWco = nullptr) const override;
};

const IControllerAdapter &getControllerAdapter(ControllerType type);
ControllerType detectControllerTypeFromResponse(const std::string &response);
