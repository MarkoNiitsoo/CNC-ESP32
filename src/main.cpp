#include <Arduino.h>
#include <ArduinoJson.h>
#ifndef ESP32CNC_ENABLE_BLE
#define ESP32CNC_ENABLE_BLE 1
#endif

#if ESP32CNC_ENABLE_BLE
#include <NimBLEDevice.h>
#endif
#include <ESPmDNS.h>
#include <Preferences.h>
#include <SD_MMC.h>
#include <SPIFFS.h>
#include <Update.h>
#include <WebServer.h>
#include <WebSocketsServer.h>
#include <WiFi.h>
#include <esp_system.h>
#include <mbedtls/sha256.h>
#include <mbedtls/ecdsa.h>
#include <mbedtls/ecp.h>
#include <mbedtls/bignum.h>
#include <mbedtls/base64.h>
#include <freertos/queue.h>
#include <freertos/task.h>
#include "license_pubkey.h"
#include "controller_adapter.h"
#include "work_coordinates.h"
#include "gpio_manager.h"
#include "probe_engine.h"
#include "cnc_module.h"
#include "controller_comm.h"
#include "marlin_response.h"
#include "jog_drain.h"
#include "zero_capture.h"
#include "ws_command_protocol.h"

extern "C" void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName) {
  (void)xTask;
  (void)pcTaskName;
}

extern "C" void vApplicationMallocFailedHook(void) {
}

namespace {
constexpr const char *kFirmwareName = "G-code CNC Pendant";
constexpr const char *firmwareVersion = "0.6.11-guided-cut-workflow";
constexpr const char *buildDate = __DATE__;
constexpr const char *buildTime = __TIME__;
constexpr const char *kSetupApSsid = "G-code-CNC-Setup";
constexpr const char *kSetupApPassword = "12345678";
constexpr const char *kWifiPrefsNamespace = "wifi";
constexpr const char *kWifiPrefsSsidKey = "ssid";
constexpr const char *kWifiPrefsPassKey = "pass";
constexpr const char *kMachinePrefsNamespace = "machine";
constexpr const char *kControllerPrefsNamespace = "controller";
constexpr const char *kControllerConfigPath = "/esp32-cnc/controller.json";
constexpr const char *kWorkAreasPath = "/esp32-cnc/work-areas.json";
constexpr size_t kMaxWorkAreas = 16;
constexpr const char *kGpioPrefsNamespace = "gpio";
constexpr const char *kGpioConfigPath = "/esp32-cnc/gpio.json";
constexpr uint32_t kGpioPollIntervalMs = 10;
constexpr const char *kProbePrefsNamespace = "probe";
constexpr const char *kProbeConfigPath = "/esp32-cnc/probe.json";
constexpr const char *kProbeLastResultPath = "/esp32-cnc/probe-last.json";
constexpr const char *kToolChangePrefsNamespace = "toolchange";
constexpr const char *kRecoveryPrefsNamespace = "recovery";
constexpr const char *kRecoveryPrefsActiveJobKey = "activeJob";
constexpr const char *kOperatorPrefsNamespace = "operator";
constexpr const char *kOperatorPrefsPinHashKey = "pinHash";
constexpr const char *kOperatorPrefsBrowserHashKey = "browserHash";
constexpr const char *kOperatorPrefsOwnerKey = "lastOwner";
constexpr const char *kOperatorPrefsClaimRequiredKey = "claimReq";
constexpr uint32_t kOperatorLeaseMs = 45000;
constexpr uint32_t kOperatorCookieMaxAgeSeconds = 31536000;
constexpr uint32_t kOperatorOtaUnlockMs = 120000;
constexpr uint32_t kOperatorFailedPinWindowMs = 30000;
constexpr uint8_t kOperatorMaxPinAttempts = 5;
constexpr const char *kDevicePrefsNamespace = "device";
constexpr const char *kDevicePrefsHostnameKey = "hostname";
constexpr const char *kDevicePrefsFriendlyNameKey = "friendlyName";
constexpr const char *kDevicePrefsBleEnabledKey = "bleEnabled";
constexpr const char *kDevicePrefsBleNameKey = "bleName";
constexpr const char *kDefaultDeviceHostname = "cnc";
constexpr const char *kDefaultDeviceFriendlyName = "ESP32 CNC";
constexpr const char *kPrimaryDeviceConfigPath = "/esp32-cnc/config.json";
constexpr const char *kFallbackDeviceConfigPath = "/config.json";
constexpr size_t kMaxDeviceConfigBytes = 4096;
constexpr size_t kMaxBleAdvertisementNameBytes = 26;
constexpr const char *kSdUpdateBinPath = "/firmware/update.bin";
constexpr const char *kSdInstallMarkerPath = "/firmware/INSTALL.NOW";
constexpr const char *kSdDoneBinPath = "/firmware/update.done.bin";
constexpr const char *kSdFailedMarkerPath = "/firmware/INSTALL.FAILED";
constexpr const char *kSdRootUpdateBinPath = "/firmware.bin";
constexpr const char *kSdRootDoneBinPath = "/firmware.done.bin";
constexpr const char *kSdUpdateLogPath = "/logs/update.log";
constexpr const char *kSdJobLogPath = "/logs/job.log";
constexpr const char *kSdSystemLogPath = "/logs/system.log";
constexpr const char *kSdSystemLogPreviousPath = "/logs/system.previous.log";
constexpr size_t kMaxSystemLogBytes = 128 * 1024;
constexpr uint32_t kRepeatedHttpLogIntervalMs = 5000;
constexpr const char *kSdActiveJobCheckpointPath = "/logs/active-job.json";
constexpr const char *kSdActiveJobCheckpointTempPath = "/logs/active-job.tmp";
constexpr size_t kMaxJobCheckpointBytes = 8192;
constexpr uint32_t kJobCheckpointIntervalMs = 2000;
constexpr size_t kJobCheckpointByteInterval = 4096;
constexpr const char *kSdRoots[] = {"/gcode", "/www", "/firmware", "/jobs", "/logs",
                                    "/esp32-cnc"};
constexpr uint32_t kMarlinBaudrate = 250000;
constexpr uint32_t kMarlinTimeoutMs = 1500;
constexpr uint32_t kMarlinCommandAckTimeoutMs = 5000;
constexpr uint32_t kMarlinMotionDrainAckTimeoutMs = 180000;
constexpr uint32_t kMarlinHomingAckTimeoutMs = 180000;
constexpr uint32_t kMarlinToolChangeAckTimeoutMs = 180000;
constexpr uint32_t kMarlinDefaultHardAckTimeoutMs = 10000;
constexpr uint32_t kMarlinUnknownMotionHardAckTimeoutMs = 180000;
constexpr uint32_t kMarlinMaxMotionHardAckTimeoutMs = 30 * 60 * 1000;
constexpr uint32_t kMotionAckOverheadMs = 5000;
constexpr float kMotionAckDurationMultiplier = 3.0f;
constexpr float kPi = 3.14159265358979323846f;
constexpr uint16_t kTelemetryWebSocketPort = 81;
constexpr uint32_t kTelemetryMinBroadcastMs = 100;
constexpr uint32_t kJobProgressBroadcastMs = 500;
constexpr size_t kMotionTelemetrySize = 24;
constexpr uint32_t kStaConnectTimeoutMs = 15000;
constexpr uint32_t kJogTickIntervalMs = 25;
constexpr uint32_t kJogSegmentDurationMs = 40;
constexpr uint32_t kJogHorizonRefillMs = 40;
constexpr uint32_t kJogMaxHorizonMs = 80;
// Motion grant: each accepted /api/jog/update licenses this much streamed
// motion. When updates stall the horizon drains and the machine stands still
// (a retained vector alone never re-licenses motion), so a vanished client
// cannot cause runaway jogging and a network hiccup cannot trigger M410.
constexpr uint32_t kJogMotionGrantMs = 400;
// A silent jog session enters the confirmed drain without M410. Jog stays
// absolute throughout; M5 is queued before the completion barrier.
constexpr uint32_t kJogSessionResetMs = 10000;
constexpr uint8_t kJogPlannerLookahead = 6;
constexpr float kJogVectorRampPerTick = 0.125f;
constexpr float kJogMaxXyStepMm = 4.0f;
constexpr float kJogMaxZStepMm = 0.4f;
constexpr float kMachineXMaxMm = 1625.0f;
constexpr float kMachineYMaxMm = 5800.0f;
constexpr float kMachineZMaxMm = 70.0f;
constexpr float kJobStartZFeed = 400.0f;
constexpr float kDefaultTravelFeed = 3000.0f;
constexpr float kGotoWorkZeroZFeed = 400.0f;
constexpr size_t kMaxGcodeLineLength = 180;
constexpr size_t kMaxTestMotionFileSize = 2 * 1024 * 1024;
constexpr uint32_t kMaxTestMotionCommands = 20000;
constexpr size_t kMarlinLogSize = 40;
constexpr int kMarlinRxPin = 3;
constexpr int kMarlinTxPin = 1;

enum class JobRunnerState {
  Idle,
  Preparing,
  Running,
  Pausing,
  PausedIntact,
  Paused,
  Resuming,
  RecoveryRequired,
  Completed,
  Stopping,
  Stopped,
  Error,
};

struct JobRunnerStatus {
  JobRunnerState state = JobRunnerState::Idle;
  String gcodePath;
  String jobPath;
  String activeRunMode;
  String activeRunFingerprint;
  String authorizationActiveRunPath;
  String workZeroId;
  String homingSessionId;
  uint32_t homingEpoch = 0;
  String startMode = "use_active_work_zero";
  String streamMode = "job";
  bool allowedWorkspaceCommands = false;
  float safeStartZ = 15.0f;
  float travelFeedMmMin = kDefaultTravelFeed;
  size_t fileSize = 0;
  size_t currentByteOffset = 0;
  size_t lastAcknowledgedByteOffset = 0;
  uint32_t sentLineCount = 0;
  uint32_t acknowledgedLineCount = 0;
  uint32_t currentLineNumber = 0;
  uint32_t lastAcknowledgedLineNumber = 0;
  bool pauseRequested = false;
  bool pauseRealtimeHold = false;
  bool pauseInterruptedForManualMotion = false;
  bool directResumeValid = false;
  String pauseMode = "none";
  bool stopRequested = false;
  bool priorityCommandInProgress = false;
  int feedOverridePercent = 100;
  bool resetFeedOverrideAfterJob = true;
  bool toolChangePending = false;
  bool toolChangeReady = false;
  bool toolChangeZZeroCompleted = false;
  bool toolChangeParked = false;
  bool toolChangeToolConfirmed = false;
  bool toolChangeRouterReadyConfirmed = false;
  int selectedToolNumber = -1;
  int activeToolNumber = -1;
  int toolChangeToolNumber = -1;
  uint32_t toolChangeLine = 0;
  bool toolChangeReturnPositionCaptured = false;
  float toolChangeReturnWorkX = 0.0f;
  float toolChangeReturnWorkY = 0.0f;
  float toolChangeReturnWorkZ = 0.0f;
  String toolChangeCommand;
  String toolChangeHandling = "pause";
  String toolChangeZZeroMethod = "manual";
  String toolChangePhase = "NONE";
  String lastCommand;
  String lastResponse;
  String lastError;
  String errorCode;
  uint32_t communicationLostAtMs = 0;
  String communicationLostCommand;
  bool communicationLostWorkPositionValid = false;
  float communicationLostWorkX = 0.0f;
  float communicationLostWorkY = 0.0f;
  float communicationLostWorkZ = 0.0f;
  bool communicationLostMachinePositionValid = false;
  float communicationLostMachineX = 0.0f;
  float communicationLostMachineY = 0.0f;
  float communicationLostMachineZ = 0.0f;
  String lastPriorityCommand;
  String lastPriorityResponse;
  String lastPriorityError;
  bool stopEmergencyParserDetected = false;
  // Set when Stop interrupted an active Home All: M410 is withheld (field
  // failure 2026-09-15 - an injected M410 during the G28 homing sequence
  // wedges this Marlin build) and the finish message reports the interruption.
  bool stopDuringHomingLeg = false;
  String stopWarning;
  String lastFeedOverrideCommand;
  String lastFeedOverrideResponse;
  String lastFeedOverrideError;
  String streamingPausedReason;
  uint32_t startedAtMs = 0;
  uint32_t updatedAtMs = 0;
  uint32_t pausedAtMs = 0;
  uint32_t completedAtMs = 0;
};

String selectedJobGcodePath = "";
String selectedJobMetaPath = "";

enum class JogState {
  Idle,
  PreparingSafeZ,
  Jogging,
  Stopping,
  Error,
};

struct JogStatus {
  JogState state = JogState::Idle;
  bool safeJog = true;
  bool zLiftedForJog = false;
  bool originalZCaptured = false;
  bool safeLiftWorkZCaptured = false;
  bool zChangedDuringJog = false;
  bool zRestoreAvailable = false;
  float safeLiftZ = kMachineZMaxMm;
  float safeLiftWorkZ = 0.0f;
  float originalZ = 0.0f;
  float xyFeedMax = 3000.0f;
  float zFeedMax = 400.0f;
  float x = 0.0f;
  float y = 0.0f;
  float z = 0.0f;
  float speed = 0.0f;
  float appliedX = 0.0f;
  float appliedY = 0.0f;
  float appliedZ = 0.0f;
  float appliedSpeed = 0.0f;
  bool commandedPositionCaptured = false;
  float commandedWorkX = 0.0f;
  float commandedWorkY = 0.0f;
  float commandedWorkZ = 0.0f;
  uint8_t pendingMoveAcks = 0;
  JogDrain drain;
  uint32_t lastResponseAtMs = 0;
  String lastResponseLine;
  String responseLine;
  String lastCommand;
  String lastError;
  String lastM114;
  uint32_t startedAtMs = 0;
  uint32_t lastUpdateMs = 0;
  bool motionGrantExpired = false;
  uint32_t lastTickMs = 0;
  uint32_t lastMoveSentAtMs = 0;
  uint32_t queuedMotionHorizonMs = 0;
  uint32_t lastHorizonUpdateMs = 0;
};

struct MarlinLogEntry {
  uint32_t id = 0;
  uint32_t timeMs = 0;
  String direction;
  bool priority = false;
  String text;
  String level = "info";
};

ControllerCommManager controllerCommManager;
#define controllerCommStatus controllerCommManager.telemetry

String controllerCommunicationStateToString(ControllerCommunicationState state) {
  return ControllerCommManager::stateToCStr(state);
}

struct MarlinCommandResult {
  String response = "";
  bool terminalReceived = false;
  bool success = false;
  bool controllerError = false;
  bool timeout = false;
  String error = "";
};
struct MachineOperationResult {
  bool ok = false;
  bool accepted = false;
  bool completed = true;
  uint16_t httpStatus = 500;
  String code = "EXECUTION_FAILED";
  String message = "Machine operation failed";
  MachineOperationResult() = default;
  MachineOperationResult(bool resultOk, bool resultAccepted, bool resultCompleted,
                         uint16_t status, const String &resultCode, const String &resultMessage)
      : ok(resultOk), accepted(resultAccepted), completed(resultCompleted),
        httpStatus(status), code(resultCode), message(resultMessage) {}
};

void stageTelemetryUpdates(void); // Forward declaration
void addMarlinLog(const String &direction, bool priority, const String &text, const String &level = ""); // Forward declaration
bool jobIsActive(); // Forward declaration
bool jogIsActive(); // Forward declaration
bool operatorSessionActive(); // Forward declaration
String wsCommandPayloadDigest(const String &payloadJson); // Forward declaration
MachineOperationResult performJobPause();
MachineOperationResult performJobResume();
MachineOperationResult performJobStop();
MachineOperationResult performJobFeedOverride(int percent);
MachineOperationResult performMachineHome(const String& axes);
MachineOperationResult performSetWorkZero(const String& axes, String* axesOut = nullptr,
                                          String* beforeOut = nullptr, String* afterOut = nullptr);
MachineOperationResult performSetZZero(String* beforeOut = nullptr, String* afterOut = nullptr);
void invalidateControllerSessionSafetyCapabilities();
// Cooperative machine-operation engine (definitions near the frame handlers).
enum class MachineOpKind : uint8_t { Home, SetWorkZero, SetZZero };
MachineOpKind machineOperationKind();
bool homeOperationInFlight();
// Set when an emergency M112 has been sent to Marlin during a homing stop
// (field failure 2026-09-15). Marlin stays in the killed state until M999 or
// a power cycle; every motion admission gate treats this as hard-blocked.
bool controllerKilledByEmergencyStop = false;
bool operatorStopLatchRestartRequested = false;

// ── Operator Stop latch (firmware-owned operator safety state) ──────────────
// Stop is a latched operator state, not just a transient command. While
// latched, no motion-producing operation is admitted by any path (WS, HTTP,
// /api/cmd, recovery). The latch survives browser reloads, WS reconnects,
// and other browsers connecting: it lives here, in firmware RAM.
enum class OperatorStopLatch : uint8_t { None, Stopped, EmergencyStopped, HomeRequired };
OperatorStopLatch operatorStopLatch = OperatorStopLatch::None;

const char *operatorStopLatchName() {
  switch (operatorStopLatch) {
    case OperatorStopLatch::Stopped: return "stopped";
    case OperatorStopLatch::EmergencyStopped: return "emergency_stopped";
    case OperatorStopLatch::HomeRequired: return "home_required";
    default: return "none";
  }
}

bool operatorStopLatchBlocksMotion() {
  return operatorStopLatch != OperatorStopLatch::None;
}
struct WsCommandEntry;
bool toolChangeZZeroWindowOpen();
bool machineOperationActive();
String machineOperationStateJson(); // Canonical machine-operation slice fragment (defined near the engine).
void cancelMachineOperation(const char *code, const String &message);
MachineOperationResult admitMachineOperation(MachineOpKind kind, const String &axesParam,
                                             const WsCommandEntry *entry);
// Cooperative Job Start (Phase 3D): the WS job.start command admits through the
// same validation/setup/checkpoint core as the HTTP route, and its terminal
// result is published when the PREPARING preamble reaches RUNNING, fails, or is
// cancelled by Stop — never from the dispatch tail.
struct JobStartCommandState {
  bool active = false;
  uint32_t epoch = 0;
  char commandId[kWsCommandIdMaxLength + 1] = {};
  uint8_t clientId = 0;
  uint32_t connectionGeneration = 0;
};
JobStartCommandState jobStartCommand;
bool jobStartCommandActive();
void completeJobStartCommand(bool ok, const char *code, const String &message);
MachineOperationResult admitJobStart(const String &body, const WsCommandEntry *entry);

bool isControllerCommunicationActive() {
  return controllerCommManager.telemetry.state == ControllerCommunicationState::Connected ||
         controllerCommManager.telemetry.state == ControllerCommunicationState::Unknown;
}

bool checkCommandPermission(ControllerCommandClass cmdClass, String &error) {
  controllerCommManager.activeJobRunning = jobIsActive();
  controllerCommManager.activeJogRunning = jogIsActive();
  std::string stdErr;
  bool ok = controllerCommManager.checkPermission(cmdClass, stdErr);
  if (!ok) error = stdErr.c_str();
  return ok;
}

bool writeControllerLine(const String &command, ControllerCommandClass commandClass, uint32_t transactionToken, bool priorityLog, String &error) {
  controllerCommManager.activeJobRunning = jobIsActive();
  controllerCommManager.activeJogRunning = jogIsActive();
  std::string stdErr;
  if (!controllerCommManager.validateWritePermission(commandClass, transactionToken, stdErr)) {
    error = stdErr.c_str();
    return false;
  }
  addMarlinLog("tx", priorityLog, command);
  Serial.print(command);
  Serial.print('\n');
  return true;
}

bool writeControllerLine(const String &command, ControllerCommandClass commandClass, bool priorityLog, String &error) {
  return writeControllerLine(command, commandClass, 0, priorityLog, error);
}

bool writeControllerRealtimeByte(uint8_t byte, ControllerCommandClass commandClass, uint32_t transactionToken, bool priorityLog, String &error) {
  controllerCommManager.activeJobRunning = jobIsActive();
  controllerCommManager.activeJogRunning = jogIsActive();
  std::string stdErr;
  if (!controllerCommManager.validateWritePermission(commandClass, transactionToken, stdErr)) {
    error = stdErr.c_str();
    return false;
  }
  String label;
  if (byte == 0x18) {
    label = "<SOFT_RESET>";
  } else {
    label = String(static_cast<char>(byte));
  }
  addMarlinLog("tx", priorityLog, label);
  Serial.write(byte);
  return true;
}

bool ensureControllerCommunicationActive(String &error) {
  return checkCommandPermission(ControllerCommandClass::OrdinarySync, error);
}

void markControllerWaiting(const String &cmd) {
  uint32_t token = 0;
  std::string tokErr;
  controllerCommManager.reserveTransaction(ControllerCommandClass::OrdinarySync, cmd.c_str(), true, token, tokErr);
  stageTelemetryUpdates();
}

void markControllerResponseSuccess() {
  controllerCommManager.onRecoveryComplete(millis());
  stageTelemetryUpdates();
}

void markControllerUnresponsive(const String &cmd, const String &errorMsg) {
  invalidateControllerSessionSafetyCapabilities();
  controllerCommManager.onTimeout(0, cmd.c_str(), errorMsg.c_str(), millis());
  stageTelemetryUpdates();
}

void markControllerRecovering() {
  controllerCommManager.onRecovering();
  stageTelemetryUpdates();
}

struct PositionTelemetry {
  bool valid = false;
  float x = 0;
  float y = 0;
  float z = 0;
};

struct MachineFrameState {
  bool machineValid = false;
  bool absoluteFromHome = false;
  bool manualWorkFrameValid = false;
  bool workZeroValid = false;
  bool homedX = false;
  bool homedY = false;
  bool homedZ = false;
  float machineX = 0;
  float machineY = 0;
  float machineZ = 0;
  float workZeroMachineX = 0;
  float workZeroMachineY = 0;
  float workZeroMachineZ = 0;
  float stepsX = 0;
  float stepsY = 0;
  float stepsZ = 0;
  int32_t homeCountX = 0;
  int32_t homeCountY = 0;
  int32_t homeCountZ = 0;
  int32_t countX = 0;
  int32_t countY = 0;
  int32_t countZ = 0;
  String homingSessionId;
  uint32_t homingEpoch = 0;
  uint32_t revision = 0;
  uint32_t zeroRevision = 0; // revision of the last successfully completed zero transaction
  uint32_t updatedAtMs = 0;
};

// Single writer for machine-frame trust-loss policy (state-ownership audit F-1):
// same physical uncertainty => same frame-trust result, independent of entry point.
// Establishing/refreshing a trusted frame (Home All finalize, zero capture, restore,
// manual frame) is a separate canonical path and must not route through this.
enum class FrameInvalidationScope : uint8_t {
  Baseline,  // live position + work-zero confidence lost; the homing reference survives
             // and counts-based M114 re-derivation may restore machineValid.
  Full,      // the homing reference itself is unusable; Home All is required to
             // re-establish trust.
};

enum class FrameInvalidationReason : uint8_t {
  JobQuickstop,             // job/safety stop quickstop (M410)
  JogQuickstop,             // explicitly requested jog emergency stop (M410)
  PausedManualInterruption, // manual motion during a pause invalidated direct resume
  MachineOperationFailure,  // machine-operation baseline step failed or timed out
  ControllerReset,          // Marlin restart detected during a recovery probe
  BootInterruptedJob,       // active-job marker found at boot
  JogUnconfirmed,           // jog completion/position could not be verified
};

void invalidateMachineFrame(FrameInvalidationScope scope, FrameInvalidationReason reason);
void clearJobStartGrant();

// Single writer for transient job-control cleanup on terminal/interrupted job paths
// (state-ownership audit F-4): same terminal semantic outcome => same transient cleanup.
// Owns pauseRequested/stopRequested/directResumeValid/pauseRealtimeHold/pauseMode and
// the tool-change transient FSM (booleans + phase). Does NOT own domain evidence or
// caller-specific state: pauseInterruptedForManualMotion, streamingPausedReason,
// stopWarning/lastError, toolChange return-position/tool metadata, and recovery/
// checkpoint evidence must be persisted BEFORE calling this.
enum class JobSubstateResetScope : uint8_t {
  StopInitiated, // entering Stopping: stop intent asserted, resume/pause authority revoked,
                 // tool-change window closed; stopRequested stays asserted until the stop
                 // priority sequence completes.
  Terminal,      // job reached a final state (Stopped/RecoveryRequired/Completed/Error) or
                 // a resume completed: all transient control state discarded.
};

void resetJobSubstates(JobSubstateResetScope scope);

struct MotionTelemetryEvent {
  uint32_t sequence = 0;
  uint32_t sentAtMs = 0;
  char command[64] = {};
  uint16_t feedOverridePercent = 100;
};

struct MoveTelemetryEvent {
  bool isStart = false;
  bool hasPosition = false;
  char status[16] = {};
  char source[16] = {};
  float fromX = 0.0f;
  float fromY = 0.0f;
  float fromZ = 0.0f;
  float toX = 0.0f;
  float toY = 0.0f;
  float toZ = 0.0f;
  float feedMmMin = 3000.0f;
  uint32_t durationMs = 80;
};

struct LogTelemetryEvent {
  uint32_t id = 0;
  uint32_t timeMs = 0;
  char direction[8] = {};
  bool priority = false;
  char level[16] = {};
  char text[128] = {};
  char lastCriticalMessage[128] = {};
};

enum class MachineDiscoveryState { Idle, WaitingM115 };

struct MachineProfile {
  bool available = false;
  bool refreshing = false;
  String firmwareName;
  String machineType;
  String sourceCodeUrl;
  float fullXMin = 0.0f;
  float fullXMax = kMachineXMaxMm;
  float fullYMin = 0.0f;
  float fullYMax = kMachineYMaxMm;
  float fullZMin = 0.0f;
  float fullZMax = kMachineZMaxMm;
  float workXMin = 0.0f;
  float workXMax = kMachineXMaxMm;
  float workYMin = 0.0f;
  float workYMax = kMachineYMaxMm;
  float workZMin = 0.0f;
  float workZMax = kMachineZMaxMm;
  bool capEmergencyParser = false;
  bool capArcs = false;
  bool capAutoreportPos = false;
  bool capRealtimeReporting = false;
  bool capEeprom = false;
  bool capSdCard = false;
  bool capMotionModes = false;
  uint32_t refreshedAtMs = 0;
  String lastError;
};

struct DeviceIdentity {
  String deviceId;
  String chipId;
  String hostname = kDefaultDeviceHostname;
  String friendlyName = kDefaultDeviceFriendlyName;
  String source = "defaults";
  bool mdnsEnabled = false;
  bool bluetoothEnabled = true;
  bool bluetoothAdvertiseName = true;
  bool bluetoothStarted = false;
  String bluetoothName;
};

struct MotionTimingState {
  bool xValid = false;
  bool yValid = false;
  bool zValid = false;
  bool absolute = true;
  float x = 0.0f;
  float y = 0.0f;
  float z = 0.0f;
  float unitScale = 1.0f;
  float feedMmMin = kDefaultTravelFeed;
  String motionMode = "G0";
  String plane = "G17";
};

struct MotionTimingEstimate {
  bool motion = false;
  bool durationKnown = false;
  float distanceMm = 0.0f;
  float effectiveFeedMmMin = 0.0f;
  uint32_t durationMs = 0;
};

struct ToolChangeSettings {
  String handling = "pause";
  float parkMachineX = 0.0f;
  float parkMachineY = 0.0f;
  float parkMachineZ = kMachineZMaxMm;
  String zZeroMethod = "manual";
  bool touchPlateEnabled = false;
  float touchPlateThickness = 15.0f;
  float touchPlateProbeDistance = 30.0f;
  float touchPlateProbeFeed = 100.0f;
  float touchPlateRetractDistance = 3.0f;
  String safeOffCommands = "";
};

bool laserFocusActive = false;
unsigned long laserFocusEndMs = 0;
bool laserTestFireActive = false;
unsigned long laserTestFireEndMs = 0;
String laserActiveOffCommand = "M5";
bool laserActiveAirAssist = false;
String laserLastCommand = "";
constexpr uint32_t kLaserFocusMaxDurationMs = 120000;
constexpr uint32_t kLaserTestFireMaxDurationMs = 2000;

WebServer server(80);
WebSocketsServer telemetrySocket(kTelemetryWebSocketPort);
Preferences wifiPrefs;
Preferences machinePrefs;
Preferences devicePrefs;
Preferences toolChangePrefs;
Preferences recoveryPrefs;
Preferences operatorPrefs;
Preferences licensePrefs;

struct LicenseState {
  bool valid = false;
  String rawKey;
  String tier = "free";
  String featuresJson = "[]";
  uint64_t expiresAt = 0;
  uint32_t updatesUntilYmd = 0;
  String source = "none";
  String error;
};

constexpr const char *kLicensePrefsNamespace = "license";
constexpr const char *kLicensePrefsKey = "key";
constexpr const char *kLicenseSdPath = "/esp32-cnc/license.key";

struct BrandConfig {
  String vendorId;
  String brandName = "CNC-ESP32";
  String tagline;
  String accentColor;
  String defaultSkin;
  String defaultApSsid = kSetupApSsid;
  String supportUrl;
  String upgradeUrl = "https://cnc.pyramiiditalu.eu/upgrade";
  String source = "defaults";
};

BrandConfig brandConfig;
constexpr const char *kBrandConfigPath = "/esp32-cnc/brand.json";

LicenseState licenseState;
DeviceIdentity deviceIdentity;
ToolChangeSettings toolChangeSettings;
String activeWifiMode = "ap";
String activeWifiSsid = kSetupApSsid;
String configuredStaSsid;
String configuredStaPass;
bool wifiStaReconnectPending = false;
bool wifiApShutdownPending = false;
bool wifiSystemSliceDirty = false;
uint32_t lastWifiStaRetryAtMs = 0;
uint32_t wifiStaConnectedAtMs = 0;
uint32_t wifiStaDisconnectedAtMs = 0;
bool wifiStaWasConnected = false;
bool wifiEventsRegistered = false;
static portMUX_TYPE wifiEventMux = portMUX_INITIALIZER_UNLOCKED;
volatile bool wifiDisconnectEventPending = false;
volatile uint8_t wifiDisconnectEventReason = 0;
volatile bool wifiGotIpEventPending = false;
bool otaActive = false;
bool otaUploadSeen = false;
bool otaUploadOk = false;
uint32_t rebootAtMs = 0;
String otaError;
String operatorPinHash;
String operatorRememberedBrowserHash;
String operatorRememberedOwner;
// Optional claim gate (persisted). false = machine control is open: mutating
// HTTP routes and WS commands are accepted without a claimed operator session.
bool operatorClaimRequiredSetting = false;
String operatorSessionToken;
String operatorSessionOwner;
String operatorSessionBrowserHash;
uint32_t operatorSessionClaimedAtMs = 0;
uint32_t operatorSessionLastSeenMs = 0;
uint32_t operatorControlSessionEpoch = 0;
// Opaque command-authorization secret; returned only in successful Claim/Reconnect.
// Never stored to flash, never broadcast in state slices or logs.
String operatorSocketCommandToken;
uint32_t operatorOtaUnlockedUntilMs = 0;
uint32_t operatorFailedPinWindowStartedAtMs = 0;
uint8_t operatorFailedPinAttempts = 0;
bool sdMounted = false;
bool systemLogMountRecorded = false;
String lastLoggedHttpRequest;
uint32_t lastLoggedHttpRequestAtMs = 0;
File uploadFile;
String uploadError;
String uploadTargetPath;
bool uploadSeen = false;
bool uploadOk = false;
bool uploadTargetOpened = false;
File jobFile;
JobRunnerStatus jobStatus;
bool jobWaitingForOk = false;
String jobResponseBuffer;
uint32_t jobCommandStartedAtMs = 0;
uint32_t jobCommandLivenessAtMs = 0;
uint32_t jobCommandAckTimeoutMs = kMarlinCommandAckTimeoutMs;
uint32_t jobCommandHardTimeoutMs = kMarlinDefaultHardAckTimeoutMs;
uint32_t jobCommandEstimatedDurationMs = 0;
uint32_t jobCommandPlannerWaitMs = 0;
JogStatus jogStatus;
constexpr uint8_t kMaxPriorityCommands = 12;
String priorityCommands[kMaxPriorityCommands];
uint8_t priorityCommandCount = 0;
uint8_t priorityCommandIndex = 0;
String priorityResponseBuffer;
uint32_t priorityCommandStartedAtMs = 0;
uint32_t priorityCommandLivenessAtMs = 0;
uint32_t priorityCommandAckTimeoutMs = kMarlinCommandAckTimeoutMs;
uint32_t priorityCommandHardTimeoutMs = kMarlinDefaultHardAckTimeoutMs;
uint32_t priorityCommandEstimatedDurationMs = 0;
uint32_t priorityCommandPlannerWaitMs = 0;
MarlinLogEntry marlinLog[kMarlinLogSize];
size_t marlinLogNext = 0;
size_t marlinLogCount = 0;
String lastCriticalMarlinMessage;
uint32_t nextMarlinLogId = 1;
uint32_t telemetryLastLogId = 0;
volatile bool telemetryLogSubscribed[WEBSOCKETS_SERVER_CLIENT_MAX] = {};
volatile bool telemetryClientConnected[WEBSOCKETS_SERVER_CLIENT_MAX] = {};
// Connect/disconnect/handshake edges are latched here by the network task and
// logged from loop() so the SD log is never written on the pinned network task.
volatile bool wsConnectLogPending = false;
volatile bool wsDisconnectLogPending = false;
volatile bool wsHandshakeLogPending = false;
// Detail line for the latest disconnect (ip/lifetime/heap), written by the
// network task before wsDisconnectLogPending is latched and read by loop().
char wsDisconnectDetail[112] = {0};

// WebSocket command transport crosses from the pinned network task to Arduino loop().
struct WsCommandEntry {
  uint8_t  clientId;
  uint32_t connectionGeneration;
  uint32_t commandClientSeq;
  char     commandId[kWsCommandIdMaxLength + 1];
  char     action[kWsCommandActionMaxLength + 1];
  char     payloadJson[kWsCommandPayloadMaxBytes + 1];
  char     payloadDigest[65];
  uint32_t epoch;
  char     socketCommandToken[41];
};
static constexpr uint8_t kWsCommandQueueCapacity = 8;

struct WsCommandResponseEntry {
  uint8_t clientId;
  uint32_t connectionGeneration;
  bool ok;
  char commandId[kWsCommandIdMaxLength + 1];
  char code[33];
  char message[129];
};
static constexpr uint8_t kWsCommandResponseQueueCapacity = 16;

// Session-scoped idempotency / result-recovery ledger.
struct WsCommandLedgerEntry {
  bool valid;
  uint32_t epoch;
  uint32_t order;
  char commandId[kWsCommandIdMaxLength + 1];
  char action[kWsCommandActionMaxLength + 1];
  char payloadDigest[65];
  bool completed;
  bool ok;
  char code[33];       // short error code e.g. EXECUTION_FAILED
  char message[129];   // human-readable outcome
};
static constexpr uint8_t kWsCommandLedgerCapacity = 32;
static WsCommandLedgerEntry wsCommandLedger[kWsCommandLedgerCapacity];
static uint32_t wsCommandLedgerOrder = 0;
TaskHandle_t telemetryTaskHandle = nullptr;
SemaphoreHandle_t telemetryStateMutex = nullptr;
SemaphoreHandle_t logRingMutex = nullptr;
SemaphoreHandle_t wsCommandLedgerMutex = nullptr;
QueueHandle_t motionEventQueue = nullptr;
QueueHandle_t moveEventQueue = nullptr;
QueueHandle_t logEventQueue = nullptr;
QueueHandle_t wsCommandQueue = nullptr;
QueueHandle_t wsCommandResponseQueue = nullptr;
static portMUX_TYPE telemetryDropMux = portMUX_INITIALIZER_UNLOCKED;
static bool volatile telemetryStartedFlag = false;

inline bool isTelemetryStarted() {
  portENTER_CRITICAL(&telemetryDropMux);
  bool ready = telemetryStartedFlag;
  portEXIT_CRITICAL(&telemetryDropMux);
  return ready;
}

inline void setTelemetryStarted(bool ready) {
  portENTER_CRITICAL(&telemetryDropMux);
  telemetryStartedFlag = ready;
  portEXIT_CRITICAL(&telemetryDropMux);
}

uint32_t telemetryLastBroadcastMs = 0;
uint32_t telemetryLastJobProgressMs = 0;
uint32_t motionTelemetryDropped = 0;
uint32_t logTelemetryDropped = 0;

inline void incrementMotionTelemetryDropped() {
  portENTER_CRITICAL(&telemetryDropMux);
  motionTelemetryDropped++;
  portEXIT_CRITICAL(&telemetryDropMux);
}

inline uint32_t fetchAndResetMotionTelemetryDropped() {
  portENTER_CRITICAL(&telemetryDropMux);
  uint32_t count = motionTelemetryDropped;
  motionTelemetryDropped = 0;
  portEXIT_CRITICAL(&telemetryDropMux);
  return count;
}

inline void incrementLogTelemetryDropped() {
  portENTER_CRITICAL(&telemetryDropMux);
  logTelemetryDropped++;
  portEXIT_CRITICAL(&telemetryDropMux);
}

inline uint32_t fetchAndResetLogTelemetryDropped() {
  portENTER_CRITICAL(&telemetryDropMux);
  uint32_t count = logTelemetryDropped;
  logTelemetryDropped = 0;
  portEXIT_CRITICAL(&telemetryDropMux);
  return count;
}

inline uint32_t getLogTelemetryDroppedCount() {
  portENTER_CRITICAL(&telemetryDropMux);
  uint32_t count = logTelemetryDropped;
  portEXIT_CRITICAL(&telemetryDropMux);
  return count;
}

struct StagedWallClockState {
  bool valid = false;
  int64_t offsetMs = 0;
  int timezoneOffsetMinutes = 0;
  char timeZone[64] = {};
  uint32_t syncUptimeMs = 0;
  char source[16] = "browser";
};

String jsonEscape(const String &value);

struct BoundedLogRingBuffer {
  static const size_t CAPACITY = 32;
  LogTelemetryEvent entries[CAPACITY];
  size_t count = 0;
  size_t head = 0;
  uint32_t oldestId = 0;
  uint32_t latestId = 0;
  uint32_t nextId = 1;
  char lastCritical[128] = {};

  void add(const LogTelemetryEvent &ev) {
    size_t idx = (head + count) % CAPACITY;
    if (count == CAPACITY) {
      head = (head + 1) % CAPACITY;
      oldestId = entries[head].id;
    } else {
      if (count == 0) oldestId = ev.id;
      count++;
    }
    entries[idx] = ev;
    latestId = ev.id;
    nextId = ev.id + 1;
    if (ev.lastCriticalMessage[0] != '\0') {
      snprintf(lastCritical, sizeof(lastCritical), "%s", ev.lastCriticalMessage);
    }
  }

  String buildJson(uint32_t dropped) const {
    String json = "{\"entries\":[";
    for (size_t i = 0; i < count; i++) {
      size_t idx = (head + i) % CAPACITY;
      if (i > 0) json += ",";
      json += "{\"id\":";
      json += String(entries[idx].id);
      json += ",\"time\":\"";
      json += String(entries[idx].timeMs);
      json += "\",\"direction\":\"";
      json += jsonEscape(entries[idx].direction);
      json += "\",\"priority\":";
      json += entries[idx].priority ? "true" : "false";
      json += ",\"level\":\"";
      json += jsonEscape(entries[idx].level);
      json += "\",\"text\":\"";
      json += jsonEscape(entries[idx].text);
      json += "\"}";
    }
    json += "],\"oldestId\":";
    json += String(oldestId);
    json += ",\"latestId\":";
    json += String(latestId);
    json += ",\"nextId\":";
    json += String(nextId);
    json += ",\"lastCritical\":";
    json += lastCritical[0] != '\0' ? "\"" + jsonEscape(lastCritical) + "\"" : "null";
    json += ",\"dropped\":";
    json += String(dropped);
    json += "}";
    return json;
  }
};

BoundedLogRingBuffer boundedLogRing;
// Snapshot scratch is global so the telemetry task never places the full ring on its stack.
BoundedLogRingBuffer boundedLogSnapshotScratch;

String buildBoundedLogSnapshotJson() {
  if (logRingMutex == nullptr) {
    return boundedLogRing.buildJson(getLogTelemetryDroppedCount());
  }
  if (xSemaphoreTake(logRingMutex, pdMS_TO_TICKS(20)) != pdTRUE) {
    return "";
  }
  boundedLogSnapshotScratch = boundedLogRing;
  const uint32_t dropped = getLogTelemetryDroppedCount();
  xSemaphoreGive(logRingMutex);
  return boundedLogSnapshotScratch.buildJson(dropped);
}

struct StagedTelemetryState {
  uint32_t globalRevision = 1;
  bool dirtySystem = false;
  bool dirtyController = false;
  bool dirtyMachine = false;
  bool dirtyJob = false;
  bool dirtyJog = false;
  bool dirtyControl = false;
  bool dirtyMachineProfile = false;

  StagedWallClockState wallClock;

  String systemBaseJson;
  String controllerJson;
  String machineJson;
  String jobJson;
  String jogJson;
  String controlJson;
  String machineProfileJson;
};

StagedTelemetryState stagedState;

inline void resetMotionTelemetry() {
  if (motionEventQueue != nullptr) {
    xQueueReset(motionEventQueue);
  }
}
uint8_t marlinAutoreportSeconds = 0;
String marlinAsyncLine;
String streamMotionMode = "G0";
MotionTimingState motionTimingState;
uint32_t marlinPlannerDrainDeadlineMs = 0;
uint32_t marlinPlannerWaitAllowanceMs = 0;
PositionTelemetry marlinPosition;
MachineFrameState machineFrame;
String bootSessionId;
bool jobCheckpointTracking = false;
bool jobCheckpointDirty = false;
bool recoveryCheckpointRequiresReview = false;
bool bootInterruptedJobDetected = false;
String recoveryCheckpointGcodePath;
String recoveryCheckpointJobPath;
String recoveryCheckpointActiveRunPath;
String recoveryCheckpointResetReason;
uint32_t jobCheckpointLastWriteMs = 0;
size_t jobCheckpointLastAcknowledgedOffset = 0;
JobRunnerState jobCheckpointLastState = JobRunnerState::Idle;
String jobCheckpointLastToolChangePhase = "NONE";
MachineProfile machineProfile;
MachineDiscoveryState machineDiscoveryState = MachineDiscoveryState::Idle;
String machineDiscoveryResponse;
uint32_t machineDiscoveryStartedAtMs = 0;
bool machineDiscoveryPending = true;

String extractWorkspaceCommand(const String &line);
bool handleWorkspaceCommand(const String &line);
bool runJobStartPreamble(int requestedFeedOverridePercent);
bool responseContainsToken(const String &response, const char *token);
bool extractGcodeIntegerWord(const String &line, char wanted, int &value);
bool extractGcodeWordValue(const String &line, char wanted, float &value);
bool gcodeHasM6(const String &line);
bool gcodeIsStandaloneToolSelect(const String &line, int &toolNumber);
bool beginToolChange(const String &line);
void setJobError(const String &message, bool resetFeedOverride = true);
void setJobCommunicationLost(const String &message, const String &failedCommandOverride = "");
void sendImmediateJobSafetyM5(const String &reason);
void stopLaserBeamForSafety(const char *reason);
bool beginPersistentJobCheckpoint();
void processPersistentJobCheckpoint();
void clearPersistentJobCheckpoint();
void resetFeedOverrideAfterJobIfNeeded();
void updatePositionFromMarlinResponse(const String &response);
String machineFrameJson();
uint32_t currentControllerBaudrate();
const char *currentControllerTypeName();
void drainMarlinInput();
MarlinCommandResult readMarlinResponseFor(const String &cmd, uint32_t timeoutMs, ControllerCommandClass cmdClass = ControllerCommandClass::OrdinarySync, bool promoteConnectedOnTerminal = true);
MarlinCommandResult executeSynchronousCommand(const String &cmd, uint32_t timeoutMs, ControllerCommandClass cmdClass = ControllerCommandClass::OrdinarySync, bool promoteConnectedOnTerminal = true);
bool sendMarlinControlCommand(const String &cmd, String &response);
void sendJsonError(int status, const String &message);
String bytesToHex(const uint8_t *bytes, size_t length);
void logSystemEvent(const String &message);
void touchJobStatus();
void touchJogStatus();
void touchPositionStatus();
void resetMotionTelemetry();

String marlinMessageLevel(String text) {
  text.toLowerCase();
  if (text.indexOf("error:") >= 0 || text.indexOf("alarm") >= 0 || text.indexOf("kill") >= 0 ||
      text.indexOf("printer halted") >= 0 || text.indexOf("endstops hit") >= 0 ||
      text.indexOf("resend") >= 0 || text.indexOf("timeout") >= 0) {
    return "error";
  }
  if (text.indexOf("busy:") >= 0) {
    return "info";
  }
  return "info";
}

void addMarlinLog(const String &direction, bool priority, const String &text, const String &level) {
  if (text.length() == 0) {
    return;
  }

  MarlinLogEntry &entry = marlinLog[marlinLogNext];
  entry.id = nextMarlinLogId++;
  entry.timeMs = millis();
  entry.direction = direction;
  entry.priority = priority;
  entry.text = text;
  entry.level = level.length() > 0 ? level : marlinMessageLevel(text);

  if (entry.level == "error" || entry.level == "warning") {
    lastCriticalMarlinMessage = entry.text;
  }

  marlinLogNext = (marlinLogNext + 1) % kMarlinLogSize;
  if (marlinLogCount < kMarlinLogSize) {
    marlinLogCount += 1;
  }

  LogTelemetryEvent ev;
  ev.id = entry.id;
  ev.timeMs = entry.timeMs;
  snprintf(ev.direction, sizeof(ev.direction), "%s", entry.direction.c_str());
  ev.priority = entry.priority;
  snprintf(ev.level, sizeof(ev.level), "%s", entry.level.c_str());
  snprintf(ev.text, sizeof(ev.text), "%s", entry.text.c_str());
  snprintf(ev.lastCriticalMessage, sizeof(ev.lastCriticalMessage), "%s", lastCriticalMarlinMessage.c_str());

  if (logRingMutex != nullptr) {
    xSemaphoreTake(logRingMutex, portMAX_DELAY);
    boundedLogRing.add(ev);
    xSemaphoreGive(logRingMutex);
  } else {
    // Telemetry has not started yet, so no other task can access the ring.
    boundedLogRing.add(ev);
  }

  if (isTelemetryStarted() && logEventQueue != nullptr) {
    if (xQueueSend(logEventQueue, &ev, 0) != pdTRUE) {
      incrementLogTelemetryDropped();
    }
  }
}

String jsonEscape(const String &value) {
  String out;
  out.reserve(value.length() + 8);

  for (size_t i = 0; i < value.length(); ++i) {
    const char c = value[i];
    switch (c) {
    case '\\':
      out += "\\\\";
      break;
    case '"':
      out += "\\\"";
      break;
    case '\n':
      out += "\\n";
      break;
    case '\r':
      out += "\\r";
      break;
    case '\t':
      out += "\\t";
      break;
    default:
      if (static_cast<uint8_t>(c) < 0x20) {
        out += ' ';
      } else {
        out += c;
      }
      break;
    }
  }

  return out;
}

String htmlEscape(const String &value) {
  String out;
  out.reserve(value.length() + 8);

  for (size_t i = 0; i < value.length(); ++i) {
    const char c = value[i];
    switch (c) {
    case '&':
      out += "&amp;";
      break;
    case '<':
      out += "&lt;";
      break;
    case '>':
      out += "&gt;";
      break;
    case '"':
      out += "&quot;";
      break;
    default:
      out += c;
      break;
    }
  }

  return out;
}

bool isAllowedRoot(const String &path) {
  for (const char *root : kSdRoots) {
    if (path == root) {
      return true;
    }

    String prefix = String(root) + "/";
    if (path.startsWith(prefix)) {
      return true;
    }
  }

  return false;
}

String normalizeSdPath(String path) {
  path.trim();
  while (path.length() > 1 && path.endsWith("/")) {
    path.remove(path.length() - 1);
  }
  return path;
}

bool isRootDirectory(const String &path) {
  for (const char *root : kSdRoots) {
    if (path == root) {
      return true;
    }
  }

  return false;
}

bool isSafeSdPath(const String &path) {
  if (!path.startsWith("/") || path.indexOf("..") >= 0 || path.indexOf("//") >= 0 ||
      path.indexOf('\\') >= 0) {
    return false;
  }

  return isAllowedRoot(path);
}

bool isPathUnderRoot(const String &path, const char *root) {
  if (!isSafeSdPath(path)) {
    return false;
  }

  const String prefix = String(root) + "/";
  return path.startsWith(prefix);
}

bool isSafeFileName(const String &name) {
  return name.length() > 0 && name.indexOf("..") < 0 && name.indexOf('/') < 0 &&
         name.indexOf('\\') < 0;
}

String extractJsonString(const String &body, const char *field) {
  String key = "\"";
  key += field;
  key += "\"";

  const int keyIndex = body.indexOf(key);
  if (keyIndex < 0) {
    return "";
  }

  const int colon = body.indexOf(':', keyIndex);
  if (colon < 0) {
    return "";
  }

  const int firstQuote = body.indexOf('"', colon + 1);
  if (firstQuote < 0) {
    return "";
  }

  String value;
  bool escaped = false;
  for (int i = firstQuote + 1; i < body.length(); ++i) {
    const char c = body[i];
    if (escaped) {
      value += c;
      escaped = false;
    } else if (c == '\\') {
      escaped = true;
    } else if (c == '"') {
      break;
    } else {
      value += c;
    }
  }

  value.trim();
  return value;
}

float extractJsonFloat(const String &body, const char *field, float fallback) {
  String key = "\"";
  key += field;
  key += "\"";

  const int keyIndex = body.indexOf(key);
  if (keyIndex < 0) {
    return fallback;
  }

  const int colon = body.indexOf(':', keyIndex);
  if (colon < 0) {
    return fallback;
  }

  int end = colon + 1;
  while (end < body.length() && (body[end] == ' ' || body[end] == '\t')) {
    ++end;
  }

  String number;
  while (end < body.length()) {
    const char c = body[end];
    if ((c >= '0' && c <= '9') || c == '-' || c == '+' || c == '.') {
      number += c;
      ++end;
    } else {
      break;
    }
  }

  number.trim();
  return number.length() > 0 ? number.toFloat() : fallback;
}

float extractJsonObjectFloat(const String &body, const char *objectField, const char *subField, float fallback) {
  String key = "\"";
  key += objectField;
  key += "\"";
  const int keyIndex = body.indexOf(key);
  if (keyIndex < 0) return fallback;
  const int braceIndex = body.indexOf('{', keyIndex);
  if (braceIndex < 0) return fallback;
  const int closeBrace = body.indexOf('}', braceIndex);
  if (closeBrace < 0) return fallback;
  const String subBody = body.substring(braceIndex, closeBrace + 1);
  return extractJsonFloat(subBody, subField, fallback);
}

int extractJsonInt(const String &body, const char *field, int fallback) {
  return static_cast<int>(extractJsonFloat(body, field, static_cast<float>(fallback)));
}

bool extractJsonBool(const String &body, const char *field, bool fallback) {
  String key = "\"";
  key += field;
  key += "\"";

  const int keyIndex = body.indexOf(key);
  if (keyIndex < 0) {
    return fallback;
  }

  const int colon = body.indexOf(':', keyIndex);
  if (colon < 0) {
    return fallback;
  }

  String tail = body.substring(colon + 1);
  tail.trim();
  if (tail.startsWith("true")) {
    return true;
  }
  if (tail.startsWith("false")) {
    return false;
  }
  return fallback;
}

void skipJsonWhitespace(const String &json, size_t &index) {
  while (index < json.length()) {
    const char c = json[index];
    if (c != ' ' && c != '\t' && c != '\r' && c != '\n') break;
    ++index;
  }
}

bool consumeJsonCharacter(const String &json, size_t &index, char expected) {
  skipJsonWhitespace(json, index);
  if (index >= json.length() || json[index] != expected) return false;
  ++index;
  return true;
}

bool parseJsonStringValue(const String &json, size_t &index, String &value) {
  skipJsonWhitespace(json, index);
  if (index >= json.length() || json[index] != '"') return false;
  ++index;
  value = "";

  bool escaped = false;
  while (index < json.length()) {
    const char c = json[index++];
    if (escaped) {
      switch (c) {
      case 'n': value += '\n'; break;
      case 'r': value += '\r'; break;
      case 't': value += '\t'; break;
      case '"':
      case '\\':
      case '/': value += c; break;
      default: return false;
      }
      escaped = false;
    } else if (c == '\\') {
      escaped = true;
    } else if (c == '"') {
      return true;
    } else if (static_cast<uint8_t>(c) < 0x20) {
      return false;
    } else {
      value += c;
    }
  }

  return false;
}

bool parseJsonBoolValue(const String &json, size_t &index, bool &value) {
  skipJsonWhitespace(json, index);
  if (json.startsWith("true", index)) {
    index += 4;
    value = true;
    return true;
  }
  if (json.startsWith("false", index)) {
    index += 5;
    value = false;
    return true;
  }
  return false;
}

bool parseDeviceConfigObject(const String &json, size_t &index, String &hostname,
                             String &friendlyName) {
  if (!consumeJsonCharacter(json, index, '{')) return false;
  bool hostnameFound = false;
  bool friendlyNameFound = false;
  while (true) {
    skipJsonWhitespace(json, index);
    if (index < json.length() && json[index] == '}') {
      ++index;
      break;
    }

    String key;
    String value;
    if (!parseJsonStringValue(json, index, key) || !consumeJsonCharacter(json, index, ':') ||
        !parseJsonStringValue(json, index, value)) {
      return false;
    }
    if (key == "hostname") {
      hostname = value;
      hostnameFound = true;
    } else if (key == "friendlyName") {
      friendlyName = value;
      friendlyNameFound = true;
    } else {
      return false;
    }

    skipJsonWhitespace(json, index);
    if (index < json.length() && json[index] == ',') {
      ++index;
      continue;
    }
    if (index < json.length() && json[index] == '}') {
      ++index;
      return hostnameFound && friendlyNameFound;
    }
    return false;
  }
  return hostnameFound && friendlyNameFound;
}

bool parseBluetoothConfigObject(const String &json, size_t &index, bool &enabled,
                                bool &advertiseName) {
  if (!consumeJsonCharacter(json, index, '{')) return false;
  bool enabledFound = false;
  bool advertiseNameFound = false;
  while (true) {
    skipJsonWhitespace(json, index);
    if (index < json.length() && json[index] == '}') {
      ++index;
      return enabledFound && advertiseNameFound;
    }

    String key;
    bool value = false;
    if (!parseJsonStringValue(json, index, key) || !consumeJsonCharacter(json, index, ':') ||
        !parseJsonBoolValue(json, index, value)) {
      return false;
    }
    if (key == "enabled") {
      enabled = value;
      enabledFound = true;
    } else if (key == "advertiseName") {
      advertiseName = value;
      advertiseNameFound = true;
    } else {
      return false;
    }

    skipJsonWhitespace(json, index);
    if (index < json.length() && json[index] == ',') {
      ++index;
      continue;
    }
    if (index < json.length() && json[index] == '}') {
      ++index;
      return enabledFound && advertiseNameFound;
    }
    return false;
  }
}

bool parseDeviceConfigJson(const String &json, String &hostname, String &friendlyName,
                           bool &bluetoothEnabled, bool &bluetoothAdvertiseName) {
  size_t index = 0;
  if (!consumeJsonCharacter(json, index, '{')) return false;

  bool deviceFound = false;
  bool bluetoothFound = false;
  while (true) {
    skipJsonWhitespace(json, index);
    if (index < json.length() && json[index] == '}') {
      ++index;
      break;
    }

    String key;
    if (!parseJsonStringValue(json, index, key) || !consumeJsonCharacter(json, index, ':')) {
      return false;
    }
    if (key == "device" && !deviceFound) {
      if (!parseDeviceConfigObject(json, index, hostname, friendlyName)) return false;
      deviceFound = true;
    } else if (key == "bluetooth" && !bluetoothFound) {
      if (!parseBluetoothConfigObject(json, index, bluetoothEnabled, bluetoothAdvertiseName)) {
        return false;
      }
      bluetoothFound = true;
    } else {
      return false;
    }

    skipJsonWhitespace(json, index);
    if (index < json.length() && json[index] == ',') {
      ++index;
      continue;
    }
    if (index < json.length() && json[index] == '}') {
      ++index;
      break;
    }
    return false;
  }

  skipJsonWhitespace(json, index);
  hostname.trim();
  friendlyName.trim();
  return index == json.length() && deviceFound && hostname.length() > 0 &&
         friendlyName.length() > 0;
}

String deviceIdFromMac() {
  char suffix[7];
  const uint64_t mac = ESP.getEfuseMac();
  snprintf(suffix, sizeof(suffix), "%06llX", mac & 0xFFFFFFULL);
  return String(suffix);
}

String chipIdFromMac() {
  char buf[13];
  const uint64_t mac = ESP.getEfuseMac();
  snprintf(buf, sizeof(buf), "%012llX", mac & 0xFFFFFFFFFFFFULL);
  return String(buf);
}

String normalizeHardwareId(const String &raw) {
  String out;
  out.reserve(raw.length());
  for (size_t i = 0; i < raw.length(); ++i) {
    char c = raw[i];
    if (c == ':' || c == '-' || c == ' ' || c == '\t' || c == '\r' || c == '\n') continue;
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    out += c;
  }
  return out;
}

String safeDeviceHostnameFallback(const String &deviceId) {
  String fallback = "esp32-cnc-" + deviceId;
  fallback.toLowerCase();
  return fallback;
}

String sanitizeDeviceHostname(String hostname, const String &deviceId) {
  hostname.trim();
  hostname.toLowerCase();
  if (hostname.endsWith(".local")) {
    hostname.remove(hostname.length() - 6);
    hostname.trim();
  }

  String sanitized;
  sanitized.reserve(min(static_cast<size_t>(63), hostname.length()));
  bool previousWasHyphen = false;
  for (size_t i = 0; i < hostname.length() && sanitized.length() < 63; ++i) {
    const char c = hostname[i];
    const bool alphaNumeric = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
    if (alphaNumeric) {
      sanitized += c;
      previousWasHyphen = false;
    } else if (!previousWasHyphen && sanitized.length() > 0) {
      sanitized += '-';
      previousWasHyphen = true;
    }
  }

  while (sanitized.endsWith("-")) sanitized.remove(sanitized.length() - 1);
  return sanitized.length() > 0 ? sanitized : safeDeviceHostnameFallback(deviceId);
}

bool readDeviceConfigFile(const String &path, String &hostname, String &friendlyName,
                          bool &bluetoothEnabled, bool &bluetoothAdvertiseName) {
  File file = SD_MMC.open(path, FILE_READ);
  if (!file || file.isDirectory() || file.size() == 0 || file.size() > kMaxDeviceConfigBytes) {
    if (file) file.close();
    return false;
  }

  String json;
  json.reserve(file.size());
  while (file.available()) json += static_cast<char>(file.read());
  file.close();
  return parseDeviceConfigJson(json, hostname, friendlyName, bluetoothEnabled,
                               bluetoothAdvertiseName);
}

void saveDeviceIdentityToNvs() {
  devicePrefs.begin(kDevicePrefsNamespace, false);
  devicePrefs.putString(kDevicePrefsHostnameKey, deviceIdentity.hostname);
  devicePrefs.putString(kDevicePrefsFriendlyNameKey, deviceIdentity.friendlyName);
  devicePrefs.putBool(kDevicePrefsBleEnabledKey, deviceIdentity.bluetoothEnabled);
  devicePrefs.putBool(kDevicePrefsBleNameKey, deviceIdentity.bluetoothAdvertiseName);
  devicePrefs.end();
}

void saveDeviceIdentityToNvs(const String &hostname, const String &friendlyName) {
  devicePrefs.begin(kDevicePrefsNamespace, false);
  devicePrefs.putString(kDevicePrefsHostnameKey, hostname);
  devicePrefs.putString(kDevicePrefsFriendlyNameKey, friendlyName);
  devicePrefs.putBool(kDevicePrefsBleEnabledKey, deviceIdentity.bluetoothEnabled);
  devicePrefs.putBool(kDevicePrefsBleNameKey, deviceIdentity.bluetoothAdvertiseName);
  devicePrefs.end();
}

bool writeDeviceConfigToSd(const String &hostname, const String &friendlyName, String &error) {
  if (!sdMounted) {
    error = "SD card is not mounted; identity was saved to NVS only.";
    return false;
  }

  SD_MMC.mkdir("/esp32-cnc");
  const String tempPath = "/esp32-cnc/config.tmp";
  SD_MMC.remove(tempPath);

  String json = "{\n  \"device\": {\n    \"hostname\": \"" + jsonEscape(hostname);
  json += "\",\n    \"friendlyName\": \"" + jsonEscape(friendlyName);
  json += "\"\n  },\n  \"bluetooth\": {\n    \"enabled\": ";
  json += deviceIdentity.bluetoothEnabled ? "true" : "false";
  json += ",\n    \"advertiseName\": ";
  json += deviceIdentity.bluetoothAdvertiseName ? "true" : "false";
  json += "\n  }\n}\n";

  File file = SD_MMC.open(tempPath, FILE_WRITE);
  if (!file) {
    error = "SD config is not writable; identity was saved to NVS only.";
    return false;
  }
  const size_t written = file.print(json);
  file.flush();
  file.close();
  if (written != json.length()) {
    SD_MMC.remove(tempPath);
    error = "SD config write was incomplete; identity was saved to NVS only.";
    return false;
  }

  const String backupPath = "/esp32-cnc/config.bak";
  SD_MMC.remove(backupPath);
  const bool hadExistingConfig = SD_MMC.exists(kPrimaryDeviceConfigPath);
  if (hadExistingConfig && !SD_MMC.rename(kPrimaryDeviceConfigPath, backupPath)) {
    SD_MMC.remove(tempPath);
    error = "Existing SD config could not be preserved; identity was saved to NVS only.";
    return false;
  }
  if (!SD_MMC.rename(tempPath, kPrimaryDeviceConfigPath)) {
    SD_MMC.remove(tempPath);
    if (hadExistingConfig) SD_MMC.rename(backupPath, kPrimaryDeviceConfigPath);
    error = "SD config could not be installed; identity was saved to NVS only.";
    return false;
  }
  SD_MMC.remove(backupPath);
  return true;
}

void loadDeviceIdentity() {
  deviceIdentity = DeviceIdentity{};
  deviceIdentity.deviceId = deviceIdFromMac();
  deviceIdentity.chipId = chipIdFromMac();

  String configPath;
  if (sdMounted && SD_MMC.exists(kPrimaryDeviceConfigPath)) {
    configPath = kPrimaryDeviceConfigPath;
  } else if (sdMounted && SD_MMC.exists(kFallbackDeviceConfigPath)) {
    configPath = kFallbackDeviceConfigPath;
  }

  String hostname;
  String friendlyName;
  bool bluetoothEnabled = true;
  bool bluetoothAdvertiseName = true;
  if (configPath.length() > 0 &&
      readDeviceConfigFile(configPath, hostname, friendlyName, bluetoothEnabled,
                           bluetoothAdvertiseName)) {
    deviceIdentity.hostname = sanitizeDeviceHostname(hostname, deviceIdentity.deviceId);
    deviceIdentity.friendlyName = friendlyName;
    deviceIdentity.bluetoothEnabled = bluetoothEnabled;
    deviceIdentity.bluetoothAdvertiseName = bluetoothAdvertiseName;
    deviceIdentity.source = "sd";
    saveDeviceIdentityToNvs();
    return;
  }

  devicePrefs.begin(kDevicePrefsNamespace, true);
  hostname = devicePrefs.getString(kDevicePrefsHostnameKey, "");
  friendlyName = devicePrefs.getString(kDevicePrefsFriendlyNameKey, "");
  bluetoothEnabled = devicePrefs.getBool(kDevicePrefsBleEnabledKey, true);
  bluetoothAdvertiseName = devicePrefs.getBool(kDevicePrefsBleNameKey, true);
  devicePrefs.end();
  hostname.trim();
  friendlyName.trim();
  if (hostname.length() > 0 && friendlyName.length() > 0) {
    deviceIdentity.hostname = sanitizeDeviceHostname(hostname, deviceIdentity.deviceId);
    deviceIdentity.friendlyName = friendlyName;
    deviceIdentity.bluetoothEnabled = bluetoothEnabled;
    deviceIdentity.bluetoothAdvertiseName = bluetoothAdvertiseName;
    deviceIdentity.source = "nvs";
  }
}

float clampFloat(float value, float minValue, float maxValue) {
  if (value < minValue) {
    return minValue;
  }
  if (value > maxValue) {
    return maxValue;
  }
  return value;
}

String sdCardTypeName() {
  if (!sdMounted) {
    return "none";
  }

  switch (SD_MMC.cardType()) {
  case CARD_MMC:
    return "MMC";
  case CARD_SD:
    return "SDSC";
  case CARD_SDHC:
    return "SDHC";
  default:
    return "unknown";
  }
}

String sdStatusJson() {
  const uint64_t total = sdMounted ? SD_MMC.totalBytes() : 0;
  const uint64_t used = sdMounted ? SD_MMC.usedBytes() : 0;
  String json = "{";
  json += "\"mounted\":";
  json += sdMounted ? "true" : "false";
  json += ",\"cardType\":\"";
  json += sdCardTypeName();
  json += "\",\"totalBytes\":";
  json += String(total);
  json += ",\"usedBytes\":";
  json += String(used);
  json += ",\"freeBytes\":";
  json += String(total > used ? total - used : 0);
  json += "}";
  return json;
}

const char *jobStateName(JobRunnerState state) {
  switch (state) {
  case JobRunnerState::Idle:
    return "IDLE";
  case JobRunnerState::Preparing:
    return "PREPARING";
  case JobRunnerState::Running:
    return "RUNNING";
  case JobRunnerState::Pausing:
    return "PAUSING";
  case JobRunnerState::PausedIntact:
    return "PAUSED_INTACT";
  case JobRunnerState::Paused:
    return "PAUSED";
  case JobRunnerState::Resuming:
    return "RESUMING";
  case JobRunnerState::RecoveryRequired:
    return "RECOVERY_REQUIRED";
  case JobRunnerState::Completed:
    return "COMPLETED";
  case JobRunnerState::Stopping:
    return "STOPPING";
  case JobRunnerState::Stopped:
    return "STOPPED";
  case JobRunnerState::Error:
    return "ERROR";
  }

  return "ERROR";
}

bool jobIsActive() {
  return jobStatus.state == JobRunnerState::Preparing || jobStatus.state == JobRunnerState::Running ||
         jobStatus.state == JobRunnerState::Pausing || jobStatus.state == JobRunnerState::PausedIntact ||
         jobStatus.state == JobRunnerState::Paused ||
         jobStatus.state == JobRunnerState::Resuming || jobStatus.state == JobRunnerState::Stopping;
}

struct CachedAuthoritativeSlices {
  float positionX = -9999.0f;
  float positionY = -9999.0f;
  float positionZ = -9999.0f;
  float machineX = -9999.0f;
  float machineY = -9999.0f;
  float machineZ = -9999.0f;
  bool homedX = false;
  bool homedY = false;
  bool homedZ = false;
  uint32_t homingEpoch = 0;
  String machineOpJson;

  String systemBaseJson;
  String controllerJson;
  String jobJson;
  String jogJson;
  String controlJson;
  String machineProfileJson;
};
extern CachedAuthoritativeSlices cachedSlices;

void touchJobStatus() {
  jobStatus.updatedAtMs = millis();
  if (jobCheckpointTracking) jobCheckpointDirty = true;
  cachedSlices.jobJson = "";
}

void touchJobProgress() {
  const uint32_t now = millis();
  jobStatus.updatedAtMs = now;
  if (jobCheckpointTracking) jobCheckpointDirty = true;
  if (now - telemetryLastJobProgressMs >= kJobProgressBroadcastMs) {
    touchJobStatus();
    telemetryLastJobProgressMs = now;
  }
}

bool streamLineIsMotion(const String &line) {
  bool hasAxis = false;
  int start = 0;
  while (start < line.length()) {
    while (start < line.length() && line[start] == ' ') ++start;
    int end = line.indexOf(' ', start);
    if (end < 0) end = line.length();
    String token = line.substring(start, end);
    token.toUpperCase();
    if (token == "G0" || token == "G00") streamMotionMode = "G0";
    else if (token == "G1" || token == "G01") streamMotionMode = "G1";
    else if (token == "G2" || token == "G02") streamMotionMode = "G2";
    else if (token == "G3" || token == "G03") streamMotionMode = "G3";
    if (token.length() > 1 && (token[0] == 'X' || token[0] == 'Y' || token[0] == 'Z')) hasAxis = true;
    start = end + 1;
  }
  return hasAxis && (streamMotionMode == "G0" || streamMotionMode == "G1" ||
                     streamMotionMode == "G2" || streamMotionMode == "G3");
}

void queueMotionTelemetry(const String &command, uint32_t sequence) {
  if (!streamLineIsMotion(command)) return;
  MotionTelemetryEvent ev;
  ev.sequence = sequence;
  ev.sentAtMs = millis();
  snprintf(ev.command, sizeof(ev.command), "%s", command.c_str());
  ev.feedOverridePercent = jobStatus.feedOverridePercent;

  if (isTelemetryStarted() && motionEventQueue != nullptr) {
    if (xQueueSend(motionEventQueue, &ev, 0) != pdTRUE) {
      incrementMotionTelemetryDropped();
    }
  }
}

void logJobEvent(const String &event) {
  if (!sdMounted) {
    return;
  }

  SD_MMC.mkdir("/logs");
  File logFile = SD_MMC.open(kSdJobLogPath, FILE_APPEND);
  if (!logFile) {
    return;
  }

  logFile.print(millis());
  logFile.print(" ");
  logFile.println(event);
  logFile.close();
}

const char *resetReasonName(esp_reset_reason_t reason) {
  switch (reason) {
  case ESP_RST_POWERON: return "POWER_ON";
  case ESP_RST_EXT: return "EXTERNAL";
  case ESP_RST_SW: return "SOFTWARE";
  case ESP_RST_PANIC: return "PANIC";
  case ESP_RST_INT_WDT: return "INTERRUPT_WATCHDOG";
  case ESP_RST_TASK_WDT: return "TASK_WATCHDOG";
  case ESP_RST_WDT: return "OTHER_WATCHDOG";
  case ESP_RST_DEEPSLEEP: return "DEEP_SLEEP";
  case ESP_RST_BROWNOUT: return "BROWNOUT";
  case ESP_RST_SDIO: return "SDIO";
  default: return "UNKNOWN";
  }
}

void setPersistentActiveJobMarker(bool active) {
  recoveryPrefs.begin(kRecoveryPrefsNamespace, false);
  recoveryPrefs.putBool(kRecoveryPrefsActiveJobKey, active);
  recoveryPrefs.end();
}

bool persistentActiveJobMarker() {
  recoveryPrefs.begin(kRecoveryPrefsNamespace, true);
  const bool active = recoveryPrefs.getBool(kRecoveryPrefsActiveJobKey, false);
  recoveryPrefs.end();
  return active;
}

bool readPersistentJobCheckpoint(String &body) {
  body = "";
  if (!sdMounted || !SD_MMC.exists(kSdActiveJobCheckpointPath)) return false;
  File file = SD_MMC.open(kSdActiveJobCheckpointPath, FILE_READ);
  if (!file || file.isDirectory() || file.size() == 0 || file.size() > kMaxJobCheckpointBytes) {
    if (file) file.close();
    return false;
  }
  body.reserve(file.size() + 1);
  while (file.available()) body += static_cast<char>(file.read());
  file.close();
  return body.length() > 0;
}

void updateRecoveryCheckpointMetadata(const String &body) {
  recoveryCheckpointGcodePath = normalizeSdPath(extractJsonString(body, "gcodePath"));
  recoveryCheckpointJobPath = normalizeSdPath(extractJsonString(body, "jobPath"));
  recoveryCheckpointActiveRunPath = normalizeSdPath(extractJsonString(body, "authorizationActiveRunPath"));
}

bool writePersistentJobCheckpoint(bool activeJob, bool interrupted, const String &reason) {
  if (!sdMounted) return false;
  SD_MMC.mkdir("/logs");
  SD_MMC.remove(kSdActiveJobCheckpointTempPath);
  File file = SD_MMC.open(kSdActiveJobCheckpointTempPath, FILE_WRITE);
  if (!file) return false;

  file.print("{\"schemaVersion\":3,\"activeJob\":");
  file.print(activeJob ? "true" : "false");
  file.print(",\"interrupted\":");
  file.print(interrupted ? "true" : "false");
  file.print(",\"state\":\""); file.print(jobStateName(jobStatus.state)); file.print("\"");
  file.print(",\"reason\":\""); file.print(jsonEscape(reason)); file.print("\"");
  file.print(",\"bootSessionId\":\""); file.print(jsonEscape(bootSessionId)); file.print("\"");
  file.print(",\"updatedAtMs\":"); file.print(millis());
  file.print(",\"gcodePath\":\""); file.print(jsonEscape(jobStatus.gcodePath)); file.print("\"");
  file.print(",\"jobPath\":\""); file.print(jsonEscape(jobStatus.jobPath)); file.print("\"");
  file.print(",\"activeRunMode\":\""); file.print(jsonEscape(jobStatus.activeRunMode)); file.print("\"");
  file.print(",\"activeRunFingerprint\":\""); file.print(jsonEscape(jobStatus.activeRunFingerprint)); file.print("\"");
  file.print(",\"authorizationActiveRunPath\":\""); file.print(jsonEscape(jobStatus.authorizationActiveRunPath)); file.print("\"");
  file.print(",\"streamMode\":\""); file.print(jsonEscape(jobStatus.streamMode)); file.print("\"");
  file.print(",\"startMode\":\""); file.print(jsonEscape(jobStatus.startMode)); file.print("\"");
  file.print(",\"fileSize\":"); file.print(jobStatus.fileSize);
  file.print(",\"currentByteOffset\":"); file.print(jobStatus.currentByteOffset);
  file.print(",\"lastAcknowledgedByteOffset\":"); file.print(jobStatus.lastAcknowledgedByteOffset);
  file.print(",\"currentLineNumber\":"); file.print(jobStatus.currentLineNumber);
  file.print(",\"lastAcknowledgedLineNumber\":"); file.print(jobStatus.lastAcknowledgedLineNumber);
  file.print(",\"sentLineCount\":"); file.print(jobStatus.sentLineCount);
  file.print(",\"acknowledgedLineCount\":"); file.print(jobStatus.acknowledgedLineCount);
  file.print(",\"lastCommand\":\""); file.print(jsonEscape(jobStatus.lastCommand)); file.print("\"");
  file.print(",\"lastResponse\":\""); file.print(jsonEscape(jobStatus.lastResponse)); file.print("\"");
  file.print(",\"lastError\":\""); file.print(jsonEscape(jobStatus.lastError)); file.print("\"");
  file.print(",\"errorCode\":\""); file.print(jsonEscape(jobStatus.errorCode)); file.print("\"");
  file.print(",\"feedOverridePercent\":"); file.print(jobStatus.feedOverridePercent);
  file.print(",\"workZeroId\":\""); file.print(jsonEscape(jobStatus.workZeroId)); file.print("\"");
  file.print(",\"homingEpoch\":"); file.print(jobStatus.homingEpoch);
  file.print(",\"homingSessionId\":\""); file.print(jsonEscape(jobStatus.homingSessionId)); file.print("\"");
  file.print(",\"pause\":{\"mode\":\""); file.print(jsonEscape(jobStatus.pauseMode)); file.print("\"");
  file.print(",\"directResumeValid\":"); file.print(jobStatus.directResumeValid ? "true" : "false");
  file.print(",\"cutterState\":\"");
  file.print(jobStatus.state == JobRunnerState::PausedIntact || jobStatus.state == JobRunnerState::Pausing
                 ? "running_assumed"
                 : jobStatus.state == JobRunnerState::Stopping &&
                           jobStatus.pauseInterruptedForManualMotion
                       ? "stopping_pending_m5"
                       : "stopped");
  file.print("\"}");
  file.print(",\"projectSafeZSnapshot\":{\"effectiveSafeZ\":"); file.print(jobStatus.safeStartZ, 3);
  file.print("}");
  file.print(",\"workZeroMachine\":");
  if (machineFrame.workZeroValid) {
    file.print("{\"x\":"); file.print(machineFrame.workZeroMachineX, 3);
    file.print(",\"y\":"); file.print(machineFrame.workZeroMachineY, 3);
    file.print(",\"z\":"); file.print(machineFrame.workZeroMachineZ, 3); file.print("}");
  } else {
    file.print("null");
  }
  file.print(",\"selectedToolNumber\":"); file.print(jobStatus.selectedToolNumber);
  file.print(",\"activeToolNumber\":"); file.print(jobStatus.activeToolNumber);
  file.print(",\"toolChange\":{\"pending\":"); file.print(jobStatus.toolChangePending ? "true" : "false");
  file.print(",\"phase\":\""); file.print(jsonEscape(jobStatus.toolChangePhase)); file.print("\"");
  file.print(",\"ready\":"); file.print(jobStatus.toolChangeReady ? "true" : "false");
  file.print(",\"zZeroCompleted\":"); file.print(jobStatus.toolChangeZZeroCompleted ? "true" : "false");
  file.print(",\"parked\":"); file.print(jobStatus.toolChangeParked ? "true" : "false");
  file.print(",\"toolConfirmed\":"); file.print(jobStatus.toolChangeToolConfirmed ? "true" : "false");
  file.print(",\"routerReadyConfirmed\":"); file.print(jobStatus.toolChangeRouterReadyConfirmed ? "true" : "false");
  file.print(",\"toolNumber\":"); file.print(jobStatus.toolChangeToolNumber);
  file.print(",\"line\":"); file.print(jobStatus.toolChangeLine);
  file.print(",\"nextLineNumber\":"); file.print(jobStatus.toolChangeLine + 1);
  file.print(",\"nextByteOffset\":"); file.print(jobStatus.currentByteOffset);
  file.print(",\"command\":\""); file.print(jsonEscape(jobStatus.toolChangeCommand)); file.print("\"");
  file.print(",\"handling\":\""); file.print(jsonEscape(jobStatus.toolChangeHandling)); file.print("\"");
  file.print(",\"zZeroMethod\":\""); file.print(jsonEscape(jobStatus.toolChangeZZeroMethod)); file.print("\"");
  file.print(",\"returnPosition\":");
  if (jobStatus.toolChangeReturnPositionCaptured) {
    file.print("{\"x\":"); file.print(jobStatus.toolChangeReturnWorkX, 3);
    file.print(",\"y\":"); file.print(jobStatus.toolChangeReturnWorkY, 3);
    file.print(",\"z\":"); file.print(jobStatus.toolChangeReturnWorkZ, 3); file.print("}");
  } else {
    file.print("null");
  }
  file.print("}");
  file.print(",\"workPosition\":");
  if (marlinPosition.valid) {
    file.print("{\"x\":"); file.print(marlinPosition.x, 3);
    file.print(",\"y\":"); file.print(marlinPosition.y, 3);
    file.print(",\"z\":"); file.print(marlinPosition.z, 3); file.print("}");
  } else {
    file.print("null");
  }
  file.print(",\"machinePosition\":");
  if (machineFrame.machineValid) {
    file.print("{\"x\":"); file.print(machineFrame.machineX, 3);
    file.print(",\"y\":"); file.print(machineFrame.machineY, 3);
    file.print(",\"z\":"); file.print(machineFrame.machineZ, 3); file.print("}");
  } else {
    file.print("null");
  }
  file.print("}");
  file.close();

  SD_MMC.remove(kSdActiveJobCheckpointPath);
  if (!SD_MMC.rename(kSdActiveJobCheckpointTempPath, kSdActiveJobCheckpointPath)) return false;
  jobCheckpointLastWriteMs = millis();
  jobCheckpointLastAcknowledgedOffset = jobStatus.lastAcknowledgedByteOffset;
  jobCheckpointLastState = jobStatus.state;
  jobCheckpointLastToolChangePhase = jobStatus.toolChangePhase;
  jobCheckpointDirty = false;
  recoveryCheckpointGcodePath = jobStatus.gcodePath;
  recoveryCheckpointJobPath = jobStatus.jobPath;
  if (interrupted) recoveryCheckpointRequiresReview = true;
  return true;
}

bool beginPersistentJobCheckpoint() {
  setPersistentActiveJobMarker(true);
  jobCheckpointTracking = true;
  jobCheckpointDirty = true;
  if (writePersistentJobCheckpoint(true, false, "")) return true;
  jobCheckpointTracking = false;
  setPersistentActiveJobMarker(false);
  return false;
}

bool persistToolChangeTransition() {
  touchJobStatus();
  if (!jobCheckpointTracking) return true;
  return writePersistentJobCheckpoint(true, false, "");
}

void clearPersistentJobCheckpoint() {
  setPersistentActiveJobMarker(false);
  if (sdMounted) {
    SD_MMC.remove(kSdActiveJobCheckpointTempPath);
    SD_MMC.remove(kSdActiveJobCheckpointPath);
  }
  jobCheckpointTracking = false;
  jobCheckpointDirty = false;
  recoveryCheckpointRequiresReview = false;
  bootInterruptedJobDetected = false;
  recoveryCheckpointGcodePath = "";
  recoveryCheckpointJobPath = "";
  recoveryCheckpointActiveRunPath = "";
  recoveryCheckpointResetReason = "";
}

void processPersistentJobCheckpoint() {
  if (!jobCheckpointTracking) return;
  if (jobStatus.state == JobRunnerState::Completed) {
    clearPersistentJobCheckpoint();
    return;
  }
  if (jobStatus.state == JobRunnerState::Stopped ||
      jobStatus.state == JobRunnerState::RecoveryRequired ||
      jobStatus.state == JobRunnerState::Error) {
    const String reason = jobStatus.lastError.length() > 0 ? jobStatus.lastError : jobStatus.streamingPausedReason;
    if (writePersistentJobCheckpoint(false, true, reason)) {
      setPersistentActiveJobMarker(false);
      jobCheckpointTracking = false;
    }
    return;
  }
  if (!jobIsActive() || !jobCheckpointDirty) return;
  const bool stateChanged = jobStatus.state != jobCheckpointLastState;
  const bool toolChangePhaseChanged = jobStatus.toolChangePhase != jobCheckpointLastToolChangePhase;
  const bool intervalElapsed = millis() - jobCheckpointLastWriteMs >= kJobCheckpointIntervalMs;
  const bool bytesAdvanced = jobStatus.lastAcknowledgedByteOffset >= jobCheckpointLastAcknowledgedOffset +
                                                                  kJobCheckpointByteInterval;
  if (stateChanged || toolChangePhaseChanged || intervalElapsed || bytesAdvanced) {
    writePersistentJobCheckpoint(true, false, "");
  }
}

void loadPersistentJobCheckpointAtBoot() {
  String body;
  const bool checkpointAvailable = readPersistentJobCheckpoint(body);
  const bool activeMarker = persistentActiveJobMarker();
  const bool legacyTestMotion = checkpointAvailable &&
                                extractJsonString(body, "startMode") == "validated_test_motion";
  if (legacyTestMotion) {
    const String testPath = normalizeSdPath(extractJsonString(body, "gcodePath"));
    clearPersistentJobCheckpoint();
    logJobEvent("discarded legacy non-recoverable test-motion checkpoint: " + testPath);
    return;
  }
  const bool checkpointActive = checkpointAvailable && extractJsonBool(body, "activeJob", false);
  const bool checkpointInterrupted = checkpointAvailable && extractJsonBool(body, "interrupted", false);
  if (checkpointAvailable) updateRecoveryCheckpointMetadata(body);
  recoveryCheckpointRequiresReview = checkpointInterrupted || activeMarker || checkpointActive;
  if (!activeMarker && !checkpointActive) return;

  bootInterruptedJobDetected = true;
  recoveryCheckpointResetReason = resetReasonName(esp_reset_reason());
  invalidateMachineFrame(FrameInvalidationScope::Full, FrameInvalidationReason::BootInterruptedJob);
  sendImmediateJobSafetyM5("active job marker found during boot; position invalidated");
  logJobEvent("boot interrupted job: reset=" + recoveryCheckpointResetReason +
              " gcode=" + recoveryCheckpointGcodePath +
              " acknowledgedOffset=" + String(extractJsonInt(body, "lastAcknowledgedByteOffset", 0)));
}

String jobStatusJson(bool authoritativeState = false) {
  const float progress = jobStatus.fileSize > 0
                             ? (static_cast<float>(jobStatus.lastAcknowledgedByteOffset) * 100.0f) /
                                   static_cast<float>(jobStatus.fileSize)
                             : 0.0f;
  String json = "{";
  json += "\"state\":\"";
  json += jobStateName(jobStatus.state);
  json += "\",\"controllerState\":\"" + controllerCommunicationStateToString(controllerCommStatus.state) + "\"";
  json += ",\"controllerCommunication\":{";
  json += "\"state\":\"" + controllerCommunicationStateToString(controllerCommStatus.state) + "\"";
  json += ",\"lastSuccessfulResponseMs\":" + String(controllerCommStatus.lastSuccessfulResponseMs);
  json += ",\"lastTimeoutMs\":" + String(controllerCommStatus.lastTimeoutMs);
  json += ",\"lastFailedCommand\":" + (controllerCommStatus.lastFailedCommand.length() > 0 ? ("\"" + jsonEscape(controllerCommStatus.lastFailedCommand.c_str()) + "\"") : "null");
  json += ",\"lastError\":" + (controllerCommStatus.lastError.length() > 0 ? ("\"" + jsonEscape(controllerCommStatus.lastError.c_str()) + "\"") : "null");
  json += "}";
  json += ",\"gcodePath\":\"";
  json += jsonEscape(jobStatus.gcodePath);
  json += "\",\"jobPath\":\"";
  json += jsonEscape(jobStatus.jobPath);
  json += "\",\"selectedGcodePath\":\"";
  json += jsonEscape(selectedJobGcodePath);
  json += "\",\"selectedJobPath\":\"";
  json += jsonEscape(selectedJobMetaPath);
  json += "\",\"activeRunMode\":\"";
  json += jsonEscape(jobStatus.activeRunMode);
  json += "\",\"activeRunFingerprint\":\"";
  json += jsonEscape(jobStatus.activeRunFingerprint);
  json += "\",\"workZeroId\":\"";
  json += jsonEscape(jobStatus.workZeroId);
  json += "\",\"homingSessionId\":\"";
  json += jsonEscape(jobStatus.homingSessionId);
  json += "\",\"homingEpoch\":" + String(jobStatus.homingEpoch);
  json += ",\"startMode\":\"";
  json += jsonEscape(jobStatus.startMode);
  json += "\",\"streamMode\":\"";
  json += jsonEscape(jobStatus.streamMode);
  json += "\",\"safeStartZ\":";
  json += String(jobStatus.safeStartZ, 3);
  json += ",\"travelFeedMmMin\":";
  json += String(jobStatus.travelFeedMmMin, 0);
  json += ",\"allowedWorkspaceCommands\":";
  json += jobStatus.allowedWorkspaceCommands ? "true" : "false";
  json += ",\"fileSize\":";
  json += String(jobStatus.fileSize);
  json += ",\"currentByteOffset\":";
  json += String(jobStatus.currentByteOffset);
  json += ",\"lastAcknowledgedByteOffset\":";
  json += String(jobStatus.lastAcknowledgedByteOffset);
  json += ",\"progressPercent\":";
  json += String(progress, 1);
  json += ",\"sentLineCount\":";
  json += String(jobStatus.sentLineCount);
  json += ",\"acknowledgedLineCount\":";
  json += String(jobStatus.acknowledgedLineCount);
  json += ",\"currentLineNumber\":";
  json += String(jobStatus.currentLineNumber);
  json += ",\"lastAcknowledgedLineNumber\":";
  json += String(jobStatus.lastAcknowledgedLineNumber);
  json += ",\"pauseRequested\":";
  json += jobStatus.pauseRequested ? "true" : "false";
  json += ",\"pauseMode\":\"" + jsonEscape(jobStatus.pauseMode) + "\"";
  json += ",\"realtimeHoldSupported\":";
  json += machineProfile.capRealtimeReporting ? "true" : "false";
  json += ",\"realtimeHoldActive\":";
  json += jobStatus.pauseRealtimeHold ? "true" : "false";
  json += ",\"directResumeValid\":";
  json += jobStatus.directResumeValid ? "true" : "false";
  json += ",\"recoveryRequired\":";
  // Derived from the canonical enum (state-ownership audit F-12): only a cutting
  // job (never Bounds/Aircut test motion) that ended Stopped or RecoveryRequired
  // keeps asking the operator for a recovery review.
  json += (jobStatus.startMode != "validated_test_motion" &&
            (jobStatus.state == JobRunnerState::Stopped ||
             jobStatus.state == JobRunnerState::RecoveryRequired)) ? "true" : "false";
  json += ",\"cutterState\":\"";
  json += (jobStatus.state == JobRunnerState::PausedIntact || jobStatus.state == JobRunnerState::Pausing)
              ? "running_assumed"
              : "unknown";
  json += "\"";
  json += ",\"stopRequested\":";
  json += jobStatus.stopRequested ? "true" : "false";
  json += ",\"priorityCommandInProgress\":";
  json += jobStatus.priorityCommandInProgress ? "true" : "false";
  json += ",\"feedOverridePercent\":";
  json += String(jobStatus.feedOverridePercent);
  json += ",\"toolChangePending\":";
  json += jobStatus.toolChangePending ? "true" : "false";
  json += ",\"toolChangeReady\":";
  json += jobStatus.toolChangeReady ? "true" : "false";
  json += ",\"toolChangeZZeroCompleted\":";
  json += jobStatus.toolChangeZZeroCompleted ? "true" : "false";
  json += ",\"toolChangeParked\":";
  json += jobStatus.toolChangeParked ? "true" : "false";
  json += ",\"toolChangeToolConfirmed\":";
  json += jobStatus.toolChangeToolConfirmed ? "true" : "false";
  json += ",\"toolChangeRouterReadyConfirmed\":";
  json += jobStatus.toolChangeRouterReadyConfirmed ? "true" : "false";
  json += ",\"toolChangePhase\":\"" + jsonEscape(jobStatus.toolChangePhase) + "\"";
  json += ",\"selectedToolNumber\":" + String(jobStatus.selectedToolNumber);
  json += ",\"activeToolNumber\":" + String(jobStatus.activeToolNumber);
  json += ",\"toolChangeToolNumber\":" + String(jobStatus.toolChangeToolNumber);
  json += ",\"toolChangeLine\":" + String(jobStatus.toolChangeLine);
  json += ",\"toolChangeReturnPositionCaptured\":";
  json += jobStatus.toolChangeReturnPositionCaptured ? "true" : "false";
  json += ",\"toolChangeReturnPosition\":";
  if (jobStatus.toolChangeReturnPositionCaptured) {
    json += "{\"x\":" + String(jobStatus.toolChangeReturnWorkX, 3) +
            ",\"y\":" + String(jobStatus.toolChangeReturnWorkY, 3) +
            ",\"z\":" + String(jobStatus.toolChangeReturnWorkZ, 3) + "}";
  } else {
    json += "null";
  }
  json += ",\"toolChangeCommand\":\"" + jsonEscape(jobStatus.toolChangeCommand) + "\"";
  json += ",\"toolChangeHandling\":\"" + jsonEscape(jobStatus.toolChangeHandling) + "\"";
  json += ",\"toolChangeZZeroMethod\":\"" + jsonEscape(jobStatus.toolChangeZZeroMethod) + "\"";
  json += ",\"lastCommand\":\"";
  json += jsonEscape(jobStatus.lastCommand);
  json += "\",\"lastSentCommand\":\"";
  json += jsonEscape(jobStatus.lastCommand);
  json += "\",\"lastResponse\":\"";
  json += jsonEscape(jobStatus.lastResponse);
  json += "\",\"lastMarlinResponse\":\"";
  json += jsonEscape(jobStatus.lastResponse);
  json += "\",\"lastError\":\"";
  json += jsonEscape(jobStatus.lastError);
  json += "\",\"errorCode\":\"";
  json += jsonEscape(jobStatus.errorCode);
  const bool waitingForMarlinAck = jobWaitingForOk || jobStatus.priorityCommandInProgress;
  const uint32_t activeAckStartedAtMs = jobStatus.priorityCommandInProgress
                                            ? priorityCommandStartedAtMs
                                            : (jobWaitingForOk ? jobCommandStartedAtMs : 0);
  const uint32_t activeAckTimeoutMs = jobStatus.priorityCommandInProgress
                                         ? priorityCommandAckTimeoutMs
                                         : (jobWaitingForOk ? jobCommandAckTimeoutMs : 0);
  const uint32_t activeAckHardTimeoutMs = jobStatus.priorityCommandInProgress
                                             ? priorityCommandHardTimeoutMs
                                             : (jobWaitingForOk ? jobCommandHardTimeoutMs : 0);
  const uint32_t activeEstimatedDurationMs = jobStatus.priorityCommandInProgress
                                                 ? priorityCommandEstimatedDurationMs
                                                 : (jobWaitingForOk ? jobCommandEstimatedDurationMs : 0);
  const uint32_t activePlannerWaitMs = jobStatus.priorityCommandInProgress
                                           ? priorityCommandPlannerWaitMs
                                           : (jobWaitingForOk ? jobCommandPlannerWaitMs : 0);
  json += "\",\"ackWatchdog\":{\"waiting\":";
  json += waitingForMarlinAck ? "true" : "false";
  json += ",\"timeoutMs\":" + String(activeAckTimeoutMs);
  json += ",\"inactivityTimeoutMs\":" + String(activeAckTimeoutMs);
  json += ",\"hardTimeoutMs\":" + String(activeAckHardTimeoutMs);
  json += ",\"estimatedCommandDurationMs\":" + String(activeEstimatedDurationMs);
  json += ",\"plannerWaitAllowanceMs\":" + String(activePlannerWaitMs);
  json += ",\"elapsedMs\":" + String((!authoritativeState && activeAckStartedAtMs > 0) ? millis() - activeAckStartedAtMs : 0);
  json += "}";
  json += ",\"communicationLoss\":";
  if (jobStatus.communicationLostAtMs > 0) {
    json += "{\"atMs\":" + String(jobStatus.communicationLostAtMs);
    json += ",\"command\":\"" + jsonEscape(jobStatus.communicationLostCommand) + "\"";
    json += ",\"sentByteOffset\":" + String(jobStatus.currentByteOffset);
    json += ",\"acknowledgedByteOffset\":" + String(jobStatus.lastAcknowledgedByteOffset);
    json += ",\"workPosition\":";
    if (jobStatus.communicationLostWorkPositionValid) {
      json += "{\"x\":" + String(jobStatus.communicationLostWorkX, 3) +
              ",\"y\":" + String(jobStatus.communicationLostWorkY, 3) +
              ",\"z\":" + String(jobStatus.communicationLostWorkZ, 3) + "}";
    } else {
      json += "null";
    }
    json += ",\"machinePosition\":";
    if (jobStatus.communicationLostMachinePositionValid) {
      json += "{\"x\":" + String(jobStatus.communicationLostMachineX, 3) +
              ",\"y\":" + String(jobStatus.communicationLostMachineY, 3) +
              ",\"z\":" + String(jobStatus.communicationLostMachineZ, 3) + "}";
    } else {
      json += "null";
    }
    json += "}";
  } else {
    json += "null";
  }
  json += ",\"recoveryCheckpoint\":{\"requiresReview\":";
  json += recoveryCheckpointRequiresReview ? "true" : "false";
  json += ",\"bootInterrupted\":";
  json += bootInterruptedJobDetected ? "true" : "false";
  json += ",\"gcodePath\":\"" + jsonEscape(recoveryCheckpointGcodePath) + "\"";
  json += ",\"jobPath\":\"" + jsonEscape(recoveryCheckpointJobPath) + "\"";
  json += ",\"resetReason\":\"" + jsonEscape(recoveryCheckpointResetReason) + "\"}";
  json += ",\"lastPriorityCommand\":\"";
  json += jsonEscape(jobStatus.lastPriorityCommand);
  json += "\",\"lastPriorityResponse\":\"";
  json += jsonEscape(jobStatus.lastPriorityResponse);
  json += "\",\"lastPriorityError\":\"";
  json += jsonEscape(jobStatus.lastPriorityError);
  json += "\",\"stopEmergencyParserDetected\":";
  json += jobStatus.stopEmergencyParserDetected ? "true" : "false";
  json += ",\"stopWarning\":\"";
  json += jsonEscape(jobStatus.stopWarning);
  json += "\",\"lastFeedOverrideCommand\":\"";
  json += jsonEscape(jobStatus.lastFeedOverrideCommand);
  json += "\",\"lastFeedOverrideResponse\":\"";
  json += jsonEscape(jobStatus.lastFeedOverrideResponse);
  json += "\",\"lastFeedOverrideError\":\"";
  json += jsonEscape(jobStatus.lastFeedOverrideError);
  json += "\",\"streamingPausedReason\":\"";
  json += jsonEscape(jobStatus.streamingPausedReason);
  json += "\",\"position\":";
  if (marlinPosition.valid) {
    json += "{\"x\":" + String(marlinPosition.x, 3) + ",\"y\":" + String(marlinPosition.y, 3) +
            ",\"z\":" + String(marlinPosition.z, 3) + "}";
  } else {
    json += "null";
  }
  json += ",\"machinePosition\":";
  if (machineFrame.machineValid) {
    json += "{\"x\":" + String(machineFrame.machineX, 3) + ",\"y\":" + String(machineFrame.machineY, 3) +
            ",\"z\":" + String(machineFrame.machineZ, 3) + "}";
  } else {
    json += "null";
  }
  json += ",\"uptimeMs\":";
  json += String(authoritativeState ? 0 : millis());
  json += "}";
  return json;
}

String buildAuthoritativeJobSliceJson() {
  return jobStatusJson(true);
}

String jobStatusJsonWithMessage(const String &message) {
  String json = jobStatusJson();
  json.remove(json.length() - 1);
  json += ",\"ok\":true,\"message\":\"";
  json += jsonEscape(message);
  json += "\"}";
  return json;
}

const char *jogStateName(JogState state) {
  switch (state) {
  case JogState::Idle:
    return "IDLE";
  case JogState::PreparingSafeZ:
    return "PREPARING_SAFE_Z";
  case JogState::Jogging:
    return "JOGGING";
  case JogState::Stopping:
    return "STOPPING";
  case JogState::Error:
    return "ERROR";
  }
  return "ERROR";
}

bool jogIsActive() {
  return jogStatus.state == JogState::PreparingSafeZ || jogStatus.state == JogState::Jogging ||
         jogStatus.state == JogState::Stopping;
}

// ── Canonical motion-stream admission (state-ownership audit F-3) ────────────
// One shared machine-exclusivity policy for every motion-producing entry point:
// exactly one motion owner at a time (job-runner stream / jog / machine operation),
// derived from the canonical FSMs, never stored. Stream-specific requirements (frame
// echo, authorization, safe-Z, file/identity validation) stay in each handler, as do
// the controller-comm and SD gates (they already differ deliberately between
// OrdinarySync permission and stream comm checks). Machine operations keep their own
// superset ladder (machineFrameControlBusy: OTA + discovery + priority) because frame
// commands must also exclude OTA and discovery windows.
enum class MotionStreamKind : uint8_t {
  Job,
  TestMotion,
  ProductionResume,
  Jog,
};

struct MotionAdmissionResult {
  bool allowed;
  int httpStatus;
  const char *code;
  String message;
};

MotionAdmissionResult admitMotionStream(MotionStreamKind kind) {
  if (operatorStopLatchBlocksMotion()) {
    return {false, 409, "STOP_LATCHED",
            operatorStopLatch == OperatorStopLatch::EmergencyStopped
                ? "EMERGENCY STOPPED. Restart the controller and Home All."
                : "Stop is latched. Return to controls to continue."};
  }
  // Deliberate domain exception: a jog start during an intact pause is not admitted
  // as motion - the caller converts the pause into a RecoveryRequired interruption.
  if (kind == MotionStreamKind::Jog && jobStatus.state == JobRunnerState::PausedIntact &&
      jobStatus.directResumeValid) {
    return {true, 200, "OK", String()};
  }
  if (machineOperationActive()) {
    if (kind == MotionStreamKind::Job) {
      return {false, 409, "MACHINE_STATE_CONFLICT",
              "a machine operation is in progress; start the job after it completes"};
    }
    return {false, 409, "MACHINE_OPERATION_ACTIVE", "a machine operation is in progress"};
  }
  if (jogIsActive()) {
    return {false, 409, "JOG_ACTIVE", "previous jog is active or stopping; wait for confirmed Idle"};
  }
  if (jobIsActive()) {
    if (kind == MotionStreamKind::Jog) {
      return {false, 409, "JOB_STATE_CONFLICT", "jog rejected while a job is active"};
    }
    return {false, 409, "JOB_STATE_CONFLICT",
            kind == MotionStreamKind::Job
                ? "another job is already active"
                : "another job or motion stream is already active"};
  }
  return {true, 200, "OK", String()};
}

String jogStatusJson(bool authoritativeState = false) {
  const uint32_t now = millis();
  String json = "{";
  json += "\"state\":\"";
  json += jogStateName(jogStatus.state);
  json += "\",\"zLiftedForJog\":";
  json += jogStatus.zLiftedForJog ? "true" : "false";
  json += ",\"safeJog\":";
  json += jogStatus.safeJog ? "true" : "false";
  json += ",\"safeLiftZ\":";
  json += String(jogStatus.safeLiftZ, 2);
  json += ",\"originalZCaptured\":";
  json += jogStatus.originalZCaptured ? "true" : "false";
  json += ",\"originalZ\":";
  json += jogStatus.originalZCaptured ? String(jogStatus.originalZ, 3) : "null";
  json += ",\"safeLiftWorkZ\":";
  json += jogStatus.safeLiftWorkZCaptured ? String(jogStatus.safeLiftWorkZ, 3) : "null";
  json += ",\"zChangedDuringJog\":";
  json += jogStatus.zChangedDuringJog ? "true" : "false";
  json += ",\"zRestoreAvailable\":";
  json += jogStatus.zRestoreAvailable ? "true" : "false";
  json += ",\"commandedPositionCaptured\":";
  json += jogStatus.commandedPositionCaptured ? "true" : "false";
  json += ",\"commandedWorkX\":";
  json += jogStatus.commandedPositionCaptured ? String(jogStatus.commandedWorkX, 3) : "null";
  json += ",\"commandedWorkY\":";
  json += jogStatus.commandedPositionCaptured ? String(jogStatus.commandedWorkY, 3) : "null";
  json += ",\"commandedWorkZ\":";
  json += jogStatus.commandedPositionCaptured ? String(jogStatus.commandedWorkZ, 3) : "null";
  json += ",\"xyFeedMax\":";
  json += String(jogStatus.xyFeedMax, 0);
  json += ",\"zFeedMax\":";
  json += String(jogStatus.zFeedMax, 0);
  json += ",\"tickIntervalMs\":";
  json += String(kJogTickIntervalMs);
  json += ",\"pendingMoveAcks\":";
  json += String(jogStatus.pendingMoveAcks);
  json += ",\"lastCommand\":\"";
  json += jsonEscape(jogStatus.lastCommand);
  json += "\",\"lastError\":\"";
  json += jsonEscape(jogStatus.lastError);
  json += "\",\"heartbeatAgeMs\":";
  json += String((!authoritativeState && jogStatus.lastUpdateMs > 0) ? now - jogStatus.lastUpdateMs : 0);
  json += ",\"uptimeMs\":";
  json += String(authoritativeState ? 0 : now);
  json += "}";
  return json;
}

String buildAuthoritativeJogSliceJson() {
  return jogStatusJson(true);
}
String currentIpAddress();
bool wifiStaConnected();
String healthStatusJson(bool quantizedForAuthoritativeState = false);
String machineFrameJson();
uint32_t currentControllerBaudrate();
const char *currentControllerTypeName();

String healthStatusJson(bool quantizedForAuthoritativeState) {
  String json = "{";
  json += "\"firmware\":\"";
  json += kFirmwareName;
  json += "\",\"firmwareVersion\":\"";
  json += firmwareVersion;
  json += "\",\"buildDate\":\"";
  json += buildDate;
  json += "\",\"buildTime\":\"";
  json += buildTime;
  json += "\",\"uptimeMs\":";
  json += String(quantizedForAuthoritativeState ? 0 : millis());
  json += ",\"freeHeap\":";
  json += String(quantizedForAuthoritativeState ? 0 : ESP.getFreeHeap());
  json += ",\"flashSize\":";
  json += String(ESP.getFlashChipSize());
  json += ",\"sketchSize\":";
  json += String(ESP.getSketchSize());
  json += ",\"freeSketchSpace\":";
  json += String(ESP.getFreeSketchSpace());
  json += ",\"baudrate\":";
  json += String(currentControllerBaudrate());
  json += ",\"controllerType\":\"";
  json += currentControllerTypeName();
  json += "\"";
  json += ",\"wifiMode\":\"";
  json += activeWifiMode;
  json += "\",\"ipAddress\":\"";
  json += currentIpAddress();
  json += "\",\"ssid\":\"";
  json += jsonEscape(activeWifiSsid);
  json += "\",\"staConnected\":";
  json += wifiStaConnected() ? "true" : "false";
  json += ",\"staIp\":\"";
  json += wifiStaConnected() ? WiFi.localIP().toString() : "";
  json += "\",\"hostname\":\"";
  json += jsonEscape(deviceIdentity.hostname);
  json += "\"";
  if (!quantizedForAuthoritativeState && wifiStaConnected()) {
    json += ",\"rssi\":";
    json += String(WiFi.RSSI());
  }
  json += ",\"sdMounted\":";
  json += sdMounted ? "true" : "false";
  json += ",\"sdCardType\":\"";
  json += sdCardTypeName();
  json += "\",\"sdTotalBytes\":";
  json += String((!quantizedForAuthoritativeState && sdMounted) ? SD_MMC.totalBytes() : 0);
  json += ",\"sdUsedBytes\":";
  json += String((!quantizedForAuthoritativeState && sdMounted) ? SD_MMC.usedBytes() : 0);
  json += ",\"sdFreeBytes\":";
  if (!quantizedForAuthoritativeState && sdMounted) {
    const uint64_t total = SD_MMC.totalBytes();
    const uint64_t used = SD_MMC.usedBytes();
    json += String(total >= used ? total - used : 0);
  } else {
    json += "0";
  }
  json += "}";
  return json;
}

struct ControllerConfigState {
  ControllerSelectionMode mode = ControllerSelectionMode::Manual;
  ControllerType selectedType = ControllerType::Marlin;
  ControllerType activeType = ControllerType::Marlin;
  ControllerType detectedType = ControllerType::Auto;
  uint32_t configuredBaudrate = 0;
  uint32_t activeBaudrate = kMarlinBaudrate;
  String identity = "Marlin 2.1.1";
  ControllerMotionState motionState = ControllerMotionState::Unknown;
  bool commandAcknowledged = false;
  bool motionComplete = true;
  ControllerPosition lastWco;
  bool autoDetectInProgress = false;
  String lastDetectResult;
};
ControllerConfigState controllerConfigState;
Preferences controllerPrefs;
WcsSlot activeWcsSlot = WcsSlot::G54;
WcsTable grblWcsTable;
WorkOffsetMethod lastWorkOffsetMethod = WorkOffsetMethod::Auto;
String lastFrameInvalidationReason;
bool controllerResetFlag = false;

uint32_t currentControllerBaudrate() {
  return controllerConfigState.activeBaudrate > 0 ? controllerConfigState.activeBaudrate : kMarlinBaudrate;
}

const char *currentControllerTypeName() {
  return controllerTypeToCStr(controllerConfigState.activeType);
}

const IControllerAdapter &activeControllerAdapter() {
  return getControllerAdapter(controllerConfigState.activeType);
}

ControllerCapabilities activeControllerCapabilities() {
  const IControllerAdapter &adapter = activeControllerAdapter();
  ControllerCapabilities caps = adapter.defaultCapabilities();
  if (adapter.type() == ControllerType::Marlin) {
    if (machineProfile.available) {
      caps.arcs = machineProfile.capArcs;
      caps.eepromSettings = machineProfile.capEeprom;
      caps.pause = true;
      caps.resume = true;
    }
  }
  return caps;
}

uint32_t resolveControllerBaudrate(ControllerType type, uint32_t configured) {
  if (configured == 115200 || configured == 250000) {
    return configured;
  }
  return getControllerAdapter(type).defaultBaudrate();
}

void saveControllerConfig() {
  if (controllerPrefs.begin(kControllerPrefsNamespace, false)) {
    controllerPrefs.putString("mode", controllerSelectionModeToCStr(controllerConfigState.mode));
    controllerPrefs.putString("type", controllerTypeToCStr(controllerConfigState.selectedType));
    controllerPrefs.putUInt("baud", controllerConfigState.configuredBaudrate);
    controllerPrefs.end();
  }
  if (sdMounted) {
    if (!SD_MMC.exists("/esp32-cnc")) {
      SD_MMC.mkdir("/esp32-cnc");
    }
    JsonDocument doc;
    doc["mode"] = controllerSelectionModeToCStr(controllerConfigState.mode);
    doc["type"] = controllerTypeToCStr(controllerConfigState.selectedType);
    doc["baudrate"] = controllerConfigState.configuredBaudrate;
    File file = SD_MMC.open(kControllerConfigPath, FILE_WRITE);
    if (file) {
      serializeJson(doc, file);
      file.close();
    }
  }
}

void loadControllerConfig() {
  String modeStr = "manual";
  String typeStr = "marlin";
  uint32_t baud = 0;

  if (controllerPrefs.begin(kControllerPrefsNamespace, true)) {
    modeStr = controllerPrefs.getString("mode", "manual");
    typeStr = controllerPrefs.getString("type", "marlin");
    baud = controllerPrefs.getUInt("baud", 0);
    controllerPrefs.end();
  }

  if (sdMounted && SD_MMC.exists(kControllerConfigPath)) {
    File file = SD_MMC.open(kControllerConfigPath, FILE_READ);
    if (file) {
      JsonDocument doc;
      if (deserializeJson(doc, file) == DeserializationError::Ok) {
        if (doc["mode"].is<const char *>()) modeStr = doc["mode"].as<const char *>();
        if (doc["type"].is<const char *>()) typeStr = doc["type"].as<const char *>();
        if (doc["baudrate"].is<uint32_t>()) baud = doc["baudrate"].as<uint32_t>();
      }
      file.close();
    }
  }

  controllerConfigState.mode = parseControllerSelectionMode(modeStr.c_str());
  controllerConfigState.selectedType = parseControllerType(typeStr.c_str());
  if (controllerConfigState.selectedType == ControllerType::Auto) {
    controllerConfigState.mode = ControllerSelectionMode::Auto;
    controllerConfigState.activeType = ControllerType::Marlin;
  } else {
    controllerConfigState.activeType = controllerConfigState.selectedType;
  }
  controllerConfigState.configuredBaudrate = baud;
  controllerConfigState.activeBaudrate = resolveControllerBaudrate(controllerConfigState.activeType, baud);
  controllerConfigState.identity = activeControllerAdapter().defaultIdentity();
}

String controllerCapabilitiesJson(const ControllerCapabilities &caps) {
  String json = "{";
  json += "\"homing\":"; json += caps.homing ? "true" : "false";
  json += ",\"absoluteMachineMove\":"; json += caps.absoluteMachineMove ? "true" : "false";
  json += ",\"positionReports\":"; json += caps.positionReports ? "true" : "false";
  json += ",\"pause\":"; json += caps.pause ? "true" : "false";
  json += ",\"resume\":"; json += caps.resume ? "true" : "false";
  json += ",\"stop\":"; json += caps.stop ? "true" : "false";
  json += ",\"feedOverride\":"; json += caps.feedOverride ? "true" : "false";
  json += ",\"arcs\":"; json += caps.arcs ? "true" : "false";
  json += ",\"toolChange\":"; json += caps.toolChange ? "true" : "false";
  json += ",\"realtimeStatus\":"; json += caps.realtimeStatus ? "true" : "false";
  json += ",\"workCoordinateSystems\":"; json += caps.workCoordinateSystems ? "true" : "false";
  json += ",\"g92Offset\":"; json += caps.g92Offset ? "true" : "false";
  json += ",\"nativeProbe\":"; json += caps.nativeProbe ? "true" : "false";
  json += ",\"eepromSettings\":"; json += caps.eepromSettings ? "true" : "false";
  json += ",\"marlinMotionConfig\":"; json += caps.marlinMotionConfig ? "true" : "false";
  json += ",\"grblSettings\":"; json += caps.grblSettings ? "true" : "false";
  json += ",\"laserMode\":"; json += caps.laserMode ? "true" : "false";
  json += ",\"alarmUnlock\":"; json += caps.alarmUnlock ? "true" : "false";
  json += "}";
  return json;
}

struct TelemetryClientState {
  bool connected = false;
  bool handshakeComplete = false;
  bool snapshotPending = false;
  bool resyncPending = false;
  uint32_t connectionGeneration = 0;
  uint32_t connectedAtMs = 0;
  // Captured at connect: by the DISCONNECTED event the client record is gone
  // and remoteIP() would only answer 0.0.0.0.
  char remoteIp[20] = {0};
  uint32_t nextServerSeq = 1;
  uint32_t highestServerSeqSuccessfullySent = 0;
  uint32_t lastContiguousClientSeq = 0;
  uint32_t lastServerSeqAcknowledgedByClient = 0;
  uint32_t lastOutboundAtMs = 0;
};

struct TelemetryProtocolState {
  uint32_t protocolVersion = 1;
  TelemetryClientState clients[WEBSOCKETS_SERVER_CLIENT_MAX];
};
TelemetryProtocolState protocolState;

CachedAuthoritativeSlices cachedSlices;

inline void touchJogStatus() { cachedSlices.jogJson = ""; }
inline void touchPositionStatus() { cachedSlices.positionX = -999999.0f; }

String controllerStateNormalized() {
  switch (jobStatus.state) {
  case JobRunnerState::Idle: return "idle";
  case JobRunnerState::Preparing: return "preparing";
  case JobRunnerState::Running: return "running";
  case JobRunnerState::Pausing: return "pausing";
  case JobRunnerState::PausedIntact:
  case JobRunnerState::Paused: return "paused";
  case JobRunnerState::Resuming: return "resuming";
  case JobRunnerState::Stopping: return "stopping";
  case JobRunnerState::Stopped: return "stopped";
  case JobRunnerState::Completed: return "completed";
  case JobRunnerState::RecoveryRequired: return "recovery_required";
  case JobRunnerState::Error: return "error";
  }
  return "idle";
}

String makeProtocolEnvelope(const char *type, uint32_t seq, uint32_t ack, uint32_t revision, const String &bodyFieldKey, const String &bodyJson) {
  String json = "{\"protocolVersion\":1,\"type\":\"";
  json += type;
  json += "\",\"seq\":";
  json += String(seq);
  json += ",\"ack\":";
  json += String(ack);
  json += ",\"bootId\":\"esp-";
  json += bootSessionId;
  json += "\",\"stateRevision\":";
  json += String(revision);
  if (bodyFieldKey.length() > 0 && bodyJson.length() > 0) {
    json += ",\"";
    json += bodyFieldKey;
    json += "\":";
    json += bodyJson;
  }
  json += "}";
  return json;
}

static uint32_t netLastObservedRevision = 1;

uint32_t getStagedStateRevision() {
  if (telemetryStateMutex != nullptr && xSemaphoreTake(telemetryStateMutex, pdMS_TO_TICKS(5)) == pdTRUE) {
    if (stagedState.globalRevision > netLastObservedRevision) {
      netLastObservedRevision = stagedState.globalRevision;
    }
    xSemaphoreGive(telemetryStateMutex);
  }
  return netLastObservedRevision;
}

bool sendClientPacket(uint8_t client, const char *type, const String &bodyFieldKey, const String &bodyJson, uint32_t overrideRevision = 0) {
  if (client >= WEBSOCKETS_SERVER_CLIENT_MAX) return false;
  TelemetryClientState &cs = protocolState.clients[client];
  if (!cs.connected) return false;

  uint32_t seq = cs.nextServerSeq;
  uint32_t ack = cs.lastContiguousClientSeq;
  uint32_t revision = overrideRevision > 0 ? overrideRevision : getStagedStateRevision();

  String packet = makeProtocolEnvelope(type, seq, ack, revision, bodyFieldKey, bodyJson);

  bool sentOK = telemetrySocket.sendTXT(client, packet);
  if (sentOK) {
    cs.highestServerSeqSuccessfullySent = seq;
    cs.nextServerSeq++;
    cs.lastOutboundAtMs = millis();
    return true;
  }
  return false;
}

bool sendClientEvent(uint8_t client, const char *channel, const String &dataJson, uint32_t overrideRevision = 0) {
  if (client >= WEBSOCKETS_SERVER_CLIENT_MAX) return false;
  TelemetryClientState &cs = protocolState.clients[client];
  if (!cs.connected || !cs.handshakeComplete) return false;

  uint32_t seq = cs.nextServerSeq;
  uint32_t ack = cs.lastContiguousClientSeq;
  uint32_t revision = overrideRevision > 0 ? overrideRevision : getStagedStateRevision();

  String packet = "{\"protocolVersion\":1,\"type\":\"event\",\"seq\":";
  packet += String(seq);
  packet += ",\"ack\":" + String(ack);
  packet += ",\"bootId\":\"esp-" + bootSessionId + "\"";
  packet += ",\"stateRevision\":" + String(revision);
  packet += ",\"channel\":\"" + jsonEscape(channel) + "\"";
  packet += ",\"data\":" + dataJson + "}";

  bool sentOK = telemetrySocket.sendTXT(client, packet);
  if (sentOK) {
    cs.highestServerSeqSuccessfullySent = seq;
    cs.nextServerSeq++;
    cs.lastOutboundAtMs = millis();
    return true;
  }
  return false;
}

void broadcastMoveStartEvent(const char *source,
                             float fromX, float fromY, float fromZ,
                             float toX, float toY, float toZ,
                             float feedMmMin) {
  if (!isTelemetryStarted() || moveEventQueue == nullptr) return;
  if (!isfinite(fromX) || !isfinite(fromY) || !isfinite(fromZ) ||
      !isfinite(toX) || !isfinite(toY) || !isfinite(toZ)) {
    return;
  }
  const float dx = toX - fromX;
  const float dy = toY - fromY;
  const float dz = toZ - fromZ;
  const float dist = sqrtf(dx * dx + dy * dy + dz * dz);
  if (dist < 0.0005f) return;
  const float effectiveFeed = (isfinite(feedMmMin) && feedMmMin > 0.0f) ? feedMmMin : 3000.0f;
  const float speedMmS = fmaxf(1.0f, effectiveFeed / 60.0f);
  const uint32_t durationMs = max<uint32_t>(80, static_cast<uint32_t>(roundf((dist / speedMmS) * 1000.0f)));

  MoveTelemetryEvent ev;
  ev.isStart = true;
  snprintf(ev.status, sizeof(ev.status), "%s", "moving");
  snprintf(ev.source, sizeof(ev.source), "%s", source ? source : "jog");
  ev.fromX = fromX;
  ev.fromY = fromY;
  ev.fromZ = fromZ;
  ev.toX = toX;
  ev.toY = toY;
  ev.toZ = toZ;
  ev.feedMmMin = effectiveFeed;
  ev.durationMs = durationMs;
  xQueueSend(moveEventQueue, &ev, 0);
}

void broadcastMoveEndEvent(const char *status, const char *source, float x, float y, float z) {
  if (!isTelemetryStarted() || moveEventQueue == nullptr) return;

  MoveTelemetryEvent ev;
  ev.isStart = false;
  snprintf(ev.status, sizeof(ev.status), "%s", status ? status : "settled");
  snprintf(ev.source, sizeof(ev.source), "%s", source ? source : "jog");
  if (isfinite(x) && isfinite(y) && isfinite(z)) {
    ev.hasPosition = true;
    ev.toX = x;
    ev.toY = y;
    ev.toZ = z;
  }
  if (xQueueSend(moveEventQueue, &ev, 0) != pdTRUE) {
    MoveTelemetryEvent discarded;
    xQueueReceive(moveEventQueue, &discarded, 0);
    xQueueSend(moveEventQueue, &ev, 0);
  }
}

String buildSystemBaseJson() {
  String patchJson = "{\"bootId\":\"esp-";
  patchJson += bootSessionId;
  patchJson += "\",\"protocolVersion\":1,\"health\":";
  patchJson += healthStatusJson(true);
  patchJson += "}";
  return patchJson;
}

String buildSystemSliceJsonFromBaseAndClock(const String &baseJson, const StagedWallClockState &clock) {
  if (baseJson.length() < 2 || baseJson.charAt(baseJson.length() - 1) != '}') {
    return "{}";
  }
  String json = baseJson.substring(0, baseJson.length() - 1);
  json += ",\"time\":{\"utcMs\":";
  if (clock.valid) {
    uint64_t nowUtc = static_cast<uint64_t>(static_cast<int64_t>(millis()) + clock.offsetMs);
    json += String(nowUtc);
  } else {
    json += "null";
  }
  json += ",\"timezoneOffsetMinutes\":";
  json += String(clock.timezoneOffsetMinutes);
  json += ",\"timeZone\":\"";
  json += jsonEscape(clock.timeZone);
  json += "\",\"valid\":";
  json += clock.valid ? "true" : "false";
  json += "}}";
  return json;
}

String buildControllerSliceJson() {
  const bool isConnected = (controllerCommStatus.state == ControllerCommunicationState::Connected);
  const IControllerAdapter &adapter = activeControllerAdapter();
  const ControllerCapabilities caps = activeControllerCapabilities();
  const String activeIdentity = machineProfile.firmwareName.length() > 0
                                    ? machineProfile.firmwareName
                                    : controllerConfigState.identity;
  String patchJson = "{\"type\":\"";
  patchJson += adapter.typeName();
  patchJson += "\",\"mode\":\"";
  patchJson += controllerSelectionModeToCStr(controllerConfigState.mode);
  patchJson += "\",\"selectedType\":\"";
  patchJson += controllerTypeToCStr(controllerConfigState.selectedType);
  patchJson += "\",\"detectedType\":\"";
  patchJson += controllerConfigState.detectedType == ControllerType::Auto
                   ? "unknown"
                   : controllerTypeToCStr(controllerConfigState.detectedType);
  patchJson += "\",\"baudrate\":";
  patchJson += String(controllerConfigState.activeBaudrate);
  patchJson += ",\"configuredBaudrate\":";
  patchJson += String(controllerConfigState.configuredBaudrate);
  patchJson += ",\"identity\":\"";
  patchJson += jsonEscape(activeIdentity);
  patchJson += "\",\"connected\":";
  patchJson += isConnected ? "true" : "false";
  patchJson += ",\"state\":\"";
  patchJson += controllerCommunicationStateToString(controllerCommStatus.state);
  patchJson += "\",\"motionState\":\"";
  patchJson += controllerMotionStateToCStr(controllerConfigState.motionState);
  patchJson += "\",\"commandAcknowledged\":";
  patchJson += controllerConfigState.commandAcknowledged ? "true" : "false";
  patchJson += ",\"motionComplete\":";
  patchJson += controllerConfigState.motionComplete ? "true" : "false";
  patchJson += ",\"communication\":{";
  patchJson += "\"state\":\"" + controllerCommunicationStateToString(controllerCommStatus.state) + "\"";
  patchJson += ",\"lastSuccessfulResponseMs\":" + String(controllerCommStatus.lastSuccessfulResponseMs);
  patchJson += ",\"lastTimeoutMs\":" + String(controllerCommStatus.lastTimeoutMs);
  patchJson += ",\"lastFailedCommand\":" + (controllerCommStatus.lastFailedCommand.length() > 0 ? ("\"" + jsonEscape(controllerCommStatus.lastFailedCommand.c_str()) + "\"") : "null");
  patchJson += ",\"lastError\":" + (controllerCommStatus.lastError.length() > 0 ? ("\"" + jsonEscape(controllerCommStatus.lastError.c_str()) + "\"") : "null");
  patchJson += "}";
  patchJson += ",\"lastError\":";
  patchJson += jobStatus.lastError.length() > 0 ? "\"" + jsonEscape(jobStatus.lastError) + "\"" : "null";
  patchJson += ",\"capabilities\":";
  patchJson += controllerCapabilitiesJson(caps);
  patchJson += "}";
  return patchJson;
}

String buildMachineSliceJson() {
  String patchJson = "{\"position\":{\"work\":{\"x\":";
  patchJson += String(marlinPosition.x, 3);
  patchJson += ",\"y\":";
  patchJson += String(marlinPosition.y, 3);
  patchJson += ",\"z\":";
  patchJson += String(marlinPosition.z, 3);
  patchJson += "},\"machine\":{\"x\":";
  patchJson += String(machineFrame.machineX, 3);
  patchJson += ",\"y\":";
  patchJson += String(machineFrame.machineY, 3);
  patchJson += ",\"z\":";
  patchJson += String(machineFrame.machineZ, 3);
  patchJson += "}},\"frame\":";
  patchJson += machineFrameJson();
  patchJson += ",\"homedAxes\":{\"x\":";
  patchJson += machineFrame.homedX ? "true" : "false";
  patchJson += ",\"y\":";
  patchJson += machineFrame.homedY ? "true" : "false";
  patchJson += ",\"z\":";
  patchJson += machineFrame.homedZ ? "true" : "false";
  patchJson += "},\"homingEpoch\":";
  patchJson += String(machineFrame.homingEpoch);
  patchJson += ",\"operation\":";
  patchJson += machineOperationStateJson();
  patchJson += "}";
  return patchJson;
}

String buildControlSliceJson() {
  const bool active = operatorSessionActive();
  String patchJson = "{\"configured\":";
  patchJson += operatorPinHash.length() > 0 ? "true" : "false";
  patchJson += ",\"claimRequired\":";
  patchJson += operatorClaimRequiredSetting ? "true" : "false";
  patchJson += ",\"active\":";
  patchJson += active ? "true" : "false";
  patchJson += ",\"owner\":";
  patchJson += active ? "\"" + jsonEscape(operatorSessionOwner) + "\"" : "null";
  patchJson += ",\"leaseMs\":";
  patchJson += String(kOperatorLeaseMs);
  patchJson += ",\"leaseExpiresAtUptimeMs\":";
  patchJson += active ? String(operatorSessionLastSeenMs + kOperatorLeaseMs) : "0";
  patchJson += ",\"controlSessionEpoch\":";
  patchJson += active ? String(operatorControlSessionEpoch) : "0";
  patchJson += ",\"canClaim\":";
  patchJson += active ? "false" : "true";
  patchJson += "}";
  return patchJson;
}

String buildMachineProfileSliceJson() {
  String json = "{\"name\":\"LowRider3\",\"firmwareName\":\"";
  json += jsonEscape(machineProfile.firmwareName.length() > 0 ? machineProfile.firmwareName : controllerConfigState.identity);
  json += "\",\"machineType\":\"";
  json += jsonEscape(machineProfile.machineType.length() > 0 ? machineProfile.machineType : "CNC");
  json += "\",\"capabilities\":";
  json += controllerCapabilitiesJson(activeControllerCapabilities());
  json += "}";
  return json;
}

void initializeStagedState() {
  stagedState.wallClock = StagedWallClockState{};
  stagedState.systemBaseJson = buildSystemBaseJson();
  stagedState.controllerJson = buildControllerSliceJson();
  stagedState.machineJson = buildMachineSliceJson();
  stagedState.jobJson = buildAuthoritativeJobSliceJson();
  stagedState.jogJson = buildAuthoritativeJogSliceJson();
  stagedState.controlJson = buildControlSliceJson();
  stagedState.machineProfileJson = buildMachineProfileSliceJson();
  stagedState.globalRevision = 1;
  stagedState.dirtySystem = false;
  stagedState.dirtyController = false;
  stagedState.dirtyMachine = false;
  stagedState.dirtyJob = false;
  stagedState.dirtyJog = false;
  stagedState.dirtyControl = false;
  stagedState.dirtyMachineProfile = false;

  cachedSlices.systemBaseJson = stagedState.systemBaseJson;
  cachedSlices.positionX = marlinPosition.x;
  cachedSlices.positionY = marlinPosition.y;
  cachedSlices.positionZ = marlinPosition.z;
  cachedSlices.machineX = machineFrame.machineX;
  cachedSlices.machineY = machineFrame.machineY;
  cachedSlices.machineZ = machineFrame.machineZ;
  cachedSlices.homedX = machineFrame.homedX;
  cachedSlices.homedY = machineFrame.homedY;
  cachedSlices.homedZ = machineFrame.homedZ;
  cachedSlices.homingEpoch = machineFrame.homingEpoch;
  cachedSlices.machineOpJson = machineOperationStateJson();
  cachedSlices.controllerJson = stagedState.controllerJson;
  cachedSlices.jobJson = stagedState.jobJson;
  cachedSlices.jogJson = stagedState.jogJson;
  cachedSlices.controlJson = stagedState.controlJson;
  cachedSlices.machineProfileJson = stagedState.machineProfileJson;
}

String buildSnapshotFromStagedState(uint32_t &outRevision) {
  outRevision = 0;
  if (telemetryStateMutex == nullptr) return "";

  String sysBase, ctrl, mach, job, jog, cntrl, logStr, machProf;
  StagedWallClockState wallClock;
  if (xSemaphoreTake(telemetryStateMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
    sysBase = stagedState.systemBaseJson;
    wallClock = stagedState.wallClock;
    ctrl = stagedState.controllerJson;
    mach = stagedState.machineJson;
    job = stagedState.jobJson;
    jog = stagedState.jogJson;
    cntrl = stagedState.controlJson;
    machProf = stagedState.machineProfileJson;
    outRevision = stagedState.globalRevision;
    if (outRevision > netLastObservedRevision) {
      netLastObservedRevision = outRevision;
    }
    xSemaphoreGive(telemetryStateMutex);
  } else {
    return "";
  }

  logStr = buildBoundedLogSnapshotJson();
  if (logStr.length() == 0) return "";

  String sysJson = buildSystemSliceJsonFromBaseAndClock(sysBase, wallClock);
  String json = "{\"system\":" + sysJson + ",\"controller\":" + ctrl + ",\"machine\":" + mach + ",\"job\":" + job + ",\"jog\":" + jog + ",\"control\":" + cntrl + ",\"log\":" + logStr + ",\"machineProfile\":" + machProf + "}";
  return json;
}

void stageTelemetryUpdates() {
  if (!isTelemetryStarted() || telemetryStateMutex == nullptr) return;

  bool diffSystem = false;
  bool diffMachine = false;
  bool diffController = false;
  bool diffJob = false;
  bool diffJog = false;
  bool diffControl = false;
  bool diffMachineProfile = false;

  static uint32_t lastSystemCheckMs = 0;
  const uint32_t now = millis();
  String sysBaseStr = cachedSlices.systemBaseJson;
  if (wifiSystemSliceDirty || now - lastSystemCheckMs >= 10000 || cachedSlices.systemBaseJson.length() == 0) {
    wifiSystemSliceDirty = false;
    lastSystemCheckMs = now;
    String sysBaseCandidate = buildSystemBaseJson();
    if (sysBaseCandidate != cachedSlices.systemBaseJson) {
      sysBaseStr = sysBaseCandidate;
      diffSystem = true;
    }
  }

  String machineOpStr = machineOperationStateJson();
  if (machineOpStr != cachedSlices.machineOpJson ||
      fabs(marlinPosition.x - cachedSlices.positionX) > 0.0005f ||
      fabs(marlinPosition.y - cachedSlices.positionY) > 0.0005f ||
      fabs(marlinPosition.z - cachedSlices.positionZ) > 0.0005f ||
      fabs(machineFrame.machineX - cachedSlices.machineX) > 0.0005f ||
      fabs(machineFrame.machineY - cachedSlices.machineY) > 0.0005f ||
      fabs(machineFrame.machineZ - cachedSlices.machineZ) > 0.0005f ||
      machineFrame.homedX != cachedSlices.homedX ||
      machineFrame.homedY != cachedSlices.homedY ||
      machineFrame.homedZ != cachedSlices.homedZ ||
      machineFrame.homingEpoch != cachedSlices.homingEpoch) {
    diffMachine = true;
  }

  String controllerStr = buildControllerSliceJson();
  if (controllerStr != cachedSlices.controllerJson) {
    diffController = true;
  }

  String jobStr = buildAuthoritativeJobSliceJson();
  if (jobStr != cachedSlices.jobJson) {
    diffJob = true;
  }

  String jogStr = buildAuthoritativeJogSliceJson();
  if (jogStr != cachedSlices.jogJson) {
    diffJog = true;
  }

  String controlStr = buildControlSliceJson();
  if (controlStr != cachedSlices.controlJson) {
    diffControl = true;
  }

  String machineProfileStr = buildMachineProfileSliceJson();
  if (machineProfileStr != cachedSlices.machineProfileJson) {
    diffMachineProfile = true;
  }

  if (!diffSystem && !diffMachine && !diffController && !diffJob && !diffJog && !diffControl && !diffMachineProfile) {
    return;
  }

  String machineStr = diffMachine ? buildMachineSliceJson() : "";

  if (xSemaphoreTake(telemetryStateMutex, 0) != pdTRUE) {
    return; // Lock busy! Retries on next loop iteration without losing state.
  }

  if (diffSystem) {
    stagedState.systemBaseJson = sysBaseStr;
    stagedState.dirtySystem = true;
  }
  if (diffMachine) {
    stagedState.machineJson = machineStr;
    stagedState.dirtyMachine = true;
  }
  if (diffController) {
    stagedState.controllerJson = controllerStr;
    stagedState.dirtyController = true;
  }
  if (diffJob) {
    stagedState.jobJson = jobStr;
    stagedState.dirtyJob = true;
  }
  if (diffJog) {
    stagedState.jogJson = jogStr;
    stagedState.dirtyJog = true;
  }
  if (diffControl) {
    stagedState.controlJson = controlStr;
    stagedState.dirtyControl = true;
  }
  if (diffMachineProfile) {
    stagedState.machineProfileJson = machineProfileStr;
    stagedState.dirtyMachineProfile = true;
  }

  stagedState.globalRevision++;

  xSemaphoreGive(telemetryStateMutex);

  // Commit to cachedSlices ONLY AFTER successfully updating stagedState under mutex:
  if (diffSystem) {
    cachedSlices.systemBaseJson = sysBaseStr;
  }
  if (diffMachine) {
    cachedSlices.positionX = marlinPosition.x;
    cachedSlices.positionY = marlinPosition.y;
    cachedSlices.positionZ = marlinPosition.z;
    cachedSlices.machineX = machineFrame.machineX;
    cachedSlices.machineY = machineFrame.machineY;
    cachedSlices.machineZ = machineFrame.machineZ;
    cachedSlices.homedX = machineFrame.homedX;
    cachedSlices.homedY = machineFrame.homedY;
    cachedSlices.homedZ = machineFrame.homedZ;
    cachedSlices.homingEpoch = machineFrame.homingEpoch;
    cachedSlices.machineOpJson = machineOpStr;
  }
  if (diffController) {
    cachedSlices.controllerJson = controllerStr;
  }
  if (diffJob) {
    cachedSlices.jobJson = jobStr;
  }
  if (diffJog) {
    cachedSlices.jogJson = jogStr;
  }
  if (diffControl) {
    cachedSlices.controlJson = controlStr;
  }
  if (diffMachineProfile) {
    cachedSlices.machineProfileJson = machineProfileStr;
  }
}

bool sendWsCommandPacket(uint8_t client, const std::string &packet) {
  if (client >= WEBSOCKETS_SERVER_CLIENT_MAX) return false;
  TelemetryClientState &cs = protocolState.clients[client];
  if (!cs.connected || !cs.handshakeComplete) return false;
  String payload(packet.c_str());
  const bool sentOK = telemetrySocket.sendTXT(client, payload);
  if (sentOK) cs.lastOutboundAtMs = millis();
  return sentOK;
}

bool sendWsCommandAck(uint8_t client, const char *commandId, bool accepted, bool inProgress,
                      const char *code = "", const char *message = "") {
  return sendWsCommandPacket(client,
      buildWsCommandAckJson(commandId, accepted, inProgress, code, message));
}

bool sendWsCommandResult(uint8_t client, const char *commandId, bool ok,
                         const char *code, const char *message) {
  return sendWsCommandPacket(client,
      buildWsCommandResultJson(commandId, ok, code, message));
}

bool wsCommandAuthorizationMatchesLocked(uint32_t epoch, const char *token) {
  // Open control mode (claimRequired=false): commands are accepted without a
  // claimed operator session, so packets may carry epoch 0 and no token.
  if (!operatorClaimRequiredSetting) return true;
  const bool matches = token != nullptr && operatorSocketCommandToken.length() == 40 &&
                       epoch == operatorControlSessionEpoch &&
                       strcmp(token, operatorSocketCommandToken.c_str()) == 0 &&
                       millis() - operatorSessionLastSeenMs <= kOperatorLeaseMs;
  // Authenticated WebSocket activity (command admission or commandQuery)
  // refreshes the operator lease like an authorized HTTP request, so a long
  // machine operation with live queries cannot expire its own session. Stale
  // epochs and foreign tokens never reach this refresh.
  if (matches) operatorSessionLastSeenMs = millis();
  return matches;
}

int findWsCommandLedgerEntryLocked(uint32_t epoch, const char *commandId) {
  for (uint8_t i = 0; i < kWsCommandLedgerCapacity; ++i) {
    if (wsCommandLedger[i].valid && wsCommandLedger[i].epoch == epoch &&
        strcmp(wsCommandLedger[i].commandId, commandId) == 0) return i;
  }
  return -1;
}

int allocateWsCommandLedgerEntryLocked() {
  int oldestIndex = 0;
  uint32_t oldestOrder = UINT32_MAX;
  for (uint8_t i = 0; i < kWsCommandLedgerCapacity; ++i) {
    if (!wsCommandLedger[i].valid) return i;
    if (wsCommandLedger[i].order < oldestOrder) {
      oldestOrder = wsCommandLedger[i].order;
      oldestIndex = i;
    }
  }
  return oldestIndex;
}

void clearWsCommandTransportLocked() {
  memset(wsCommandLedger, 0, sizeof(wsCommandLedger));
  wsCommandLedgerOrder = 0;
  if (wsCommandQueue != nullptr) xQueueReset(wsCommandQueue);
  if (wsCommandResponseQueue != nullptr) xQueueReset(wsCommandResponseQueue);
}

enum class WsCommandRegistration : uint8_t {
  Accepted,
  DuplicateInProgress,
  DuplicateCompleted,
  IdempotencyConflict,
  Unauthorized,
  QueueFull,
  Unavailable,
};

WsCommandRegistration registerAndQueueWsCommand(const WsCommandEntry &entry,
                                                 WsCommandLedgerEntry &existing) {
  if (wsCommandLedgerMutex == nullptr || wsCommandQueue == nullptr) return WsCommandRegistration::Unavailable;
  if (xSemaphoreTake(wsCommandLedgerMutex, pdMS_TO_TICKS(10)) != pdTRUE) {
    return WsCommandRegistration::Unavailable;
  }
  if (!wsCommandAuthorizationMatchesLocked(entry.epoch, entry.socketCommandToken)) {
    xSemaphoreGive(wsCommandLedgerMutex);
    return WsCommandRegistration::Unauthorized;
  }
  const int found = findWsCommandLedgerEntryLocked(entry.epoch, entry.commandId);
  if (found >= 0) {
    existing = wsCommandLedger[found];
    const bool sameRequest = strcmp(existing.action, entry.action) == 0 &&
                             strcmp(existing.payloadDigest, entry.payloadDigest) == 0;
    xSemaphoreGive(wsCommandLedgerMutex);
    if (!sameRequest) return WsCommandRegistration::IdempotencyConflict;
    return existing.completed ? WsCommandRegistration::DuplicateCompleted
                              : WsCommandRegistration::DuplicateInProgress;
  }

  const int slot = allocateWsCommandLedgerEntryLocked();
  WsCommandLedgerEntry &ledger = wsCommandLedger[slot];
  const WsCommandLedgerEntry previousLedger = ledger;
  const uint32_t previousLedgerOrder = wsCommandLedgerOrder;
  memset(&ledger, 0, sizeof(ledger));
  ledger.valid = true;
  ledger.epoch = entry.epoch;
  ledger.order = ++wsCommandLedgerOrder;
  if (ledger.order == 0) ledger.order = ++wsCommandLedgerOrder;
  strncpy(ledger.commandId, entry.commandId, kWsCommandIdMaxLength);
  strncpy(ledger.action, entry.action, kWsCommandActionMaxLength);
  strncpy(ledger.payloadDigest, entry.payloadDigest, sizeof(ledger.payloadDigest) - 1);

  if (xQueueSend(wsCommandQueue, &entry, 0) != pdTRUE) {
    ledger = previousLedger;
    wsCommandLedgerOrder = previousLedgerOrder;
    xSemaphoreGive(wsCommandLedgerMutex);
    return WsCommandRegistration::QueueFull;
  }
  xSemaphoreGive(wsCommandLedgerMutex);
  return WsCommandRegistration::Accepted;
}

enum class WsCommandQueryStatus : uint8_t { Completed, InProgress, NotFound, Unauthorized, Unavailable };

WsCommandQueryStatus queryWsCommandLedger(uint32_t epoch, const char *token,
                                          const char *commandId, WsCommandLedgerEntry &entry) {
  if (wsCommandLedgerMutex == nullptr) return WsCommandQueryStatus::Unavailable;
  if (xSemaphoreTake(wsCommandLedgerMutex, pdMS_TO_TICKS(10)) != pdTRUE) {
    return WsCommandQueryStatus::Unavailable;
  }
  if (!wsCommandAuthorizationMatchesLocked(epoch, token)) {
    xSemaphoreGive(wsCommandLedgerMutex);
    return WsCommandQueryStatus::Unauthorized;
  }
  const int found = findWsCommandLedgerEntryLocked(epoch, commandId);
  if (found < 0) {
    xSemaphoreGive(wsCommandLedgerMutex);
    return WsCommandQueryStatus::NotFound;
  }
  entry = wsCommandLedger[found];
  xSemaphoreGive(wsCommandLedgerMutex);
  return entry.completed ? WsCommandQueryStatus::Completed : WsCommandQueryStatus::InProgress;
}

void finishWsCommand(const char *commandId, uint32_t epoch, bool ok,
                     const char *code, const char *message) {
  if (wsCommandLedgerMutex == nullptr) return;
  if (xSemaphoreTake(wsCommandLedgerMutex, pdMS_TO_TICKS(20)) != pdTRUE) return;
  const int found = findWsCommandLedgerEntryLocked(epoch, commandId);
  if (found >= 0) {
    WsCommandLedgerEntry &entry = wsCommandLedger[found];
    entry.completed = true;
    entry.ok = ok;
    strncpy(entry.code, code != nullptr ? code : "", sizeof(entry.code) - 1);
    entry.code[sizeof(entry.code) - 1] = '\0';
    strncpy(entry.message, message != nullptr ? message : "", sizeof(entry.message) - 1);
    entry.message[sizeof(entry.message) - 1] = '\0';
  }
  xSemaphoreGive(wsCommandLedgerMutex);
}

bool wsQueuedCommandStillAuthorized(const WsCommandEntry &entry) {
  if (wsCommandLedgerMutex == nullptr) return false;
  if (xSemaphoreTake(wsCommandLedgerMutex, pdMS_TO_TICKS(20)) != pdTRUE) return false;
  const bool authorized = wsCommandAuthorizationMatchesLocked(entry.epoch, entry.socketCommandToken);
  xSemaphoreGive(wsCommandLedgerMutex);
  return authorized;
}

void queueWsCommandResult(uint8_t clientId, uint32_t connectionGeneration,
                          const char *commandId, bool ok,
                          const char *code, const char *message) {
  if (wsCommandResponseQueue == nullptr) return;
  WsCommandResponseEntry response = {};
  response.clientId = clientId;
  response.connectionGeneration = connectionGeneration;
  response.ok = ok;
  strncpy(response.commandId, commandId != nullptr ? commandId : "", kWsCommandIdMaxLength);
  strncpy(response.code, code != nullptr ? code : "", sizeof(response.code) - 1);
  strncpy(response.message, message != nullptr ? message : "", sizeof(response.message) - 1);
  xQueueSend(wsCommandResponseQueue, &response, 0);
}

void processWsCommandResponses() {
  if (wsCommandResponseQueue == nullptr) return;
  WsCommandResponseEntry response = {};
  while (xQueueReceive(wsCommandResponseQueue, &response, 0) == pdTRUE) {
    // A failed/disconnected write remains recoverable through the ledger.
    if (response.clientId >= WEBSOCKETS_SERVER_CLIENT_MAX) continue;
    TelemetryClientState &cs = protocolState.clients[response.clientId];
    if (!cs.connected || !cs.handshakeComplete ||
        cs.connectionGeneration != response.connectionGeneration) continue;
    sendWsCommandResult(response.clientId, response.commandId, response.ok,
                        response.code, response.message);
  }
}

void handleTelemetrySocket(uint8_t client, WStype_t type, uint8_t *payload, size_t length) {
  if (client >= WEBSOCKETS_SERVER_CLIENT_MAX) return;
  TelemetryClientState &cs = protocolState.clients[client];

  if (type == WStype_CONNECTED) {
    ++cs.connectionGeneration;
    if (cs.connectionGeneration == 0) ++cs.connectionGeneration;
    cs.connected = true;
    cs.handshakeComplete = false;
    cs.snapshotPending = false;
    cs.resyncPending = false;
    cs.connectedAtMs = millis();
    strlcpy(cs.remoteIp, telemetrySocket.remoteIP(client).toString().c_str(), sizeof(cs.remoteIp));
    cs.nextServerSeq = 1;
    cs.highestServerSeqSuccessfullySent = 0;
    cs.lastContiguousClientSeq = 0;
    cs.lastServerSeqAcknowledgedByClient = 0;
    cs.lastOutboundAtMs = millis();
    telemetryLogSubscribed[client] = false;
    telemetryClientConnected[client] = true;
    wsConnectLogPending = true;
  } else if (type == WStype_DISCONNECTED) {
    // Disconnect diagnostics ride through a plain buffer under the same
    // pending-flag hand-off as the other WS log lines: the telemetry task is
    // the only writer, loop() the only reader, and SD writes stay off the
    // socket task. Details answer whether the bouncing client sits on the AP
    // or the STA path and whether heap is collapsing.
    char detail[112];
    const uint32_t lifetimeMs = cs.connectedAtMs != 0 ? millis() - cs.connectedAtMs : 0;
    snprintf(detail, sizeof(detail), "ws client disconnected ip=%s lifetimeMs=%lu heap=%lu",
             cs.remoteIp, static_cast<unsigned long>(lifetimeMs),
             static_cast<unsigned long>(ESP.getFreeHeap()));
    strlcpy(wsDisconnectDetail, detail, sizeof(wsDisconnectDetail));
    cs.connected = false;
    cs.handshakeComplete = false;
    cs.snapshotPending = false;
    cs.resyncPending = false;
    cs.connectedAtMs = 0;
    telemetryLogSubscribed[client] = false;
    telemetryClientConnected[client] = false;
    wsDisconnectLogPending = true;
  } else if (type == WStype_TEXT) {
    if (length > kWsCommandMessageMaxBytes) {
      sendWsCommandAck(client, "", false, false, "PAYLOAD_TOO_LARGE",
                       "WebSocket message exceeds 6144 bytes");
      return;
    }
    String message;
    message.reserve(length);
    for (size_t i = 0; i < length; ++i) message += static_cast<char>(payload[i]);

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, message);
    if (err) {
      sendWsCommandAck(client, "", false, false, "INVALID_JSON", "Malformed JSON message");
      return;
    }

    int versionVal = doc["protocolVersion"] | 1;
    String msgType = doc["type"] | "";
    uint32_t seqVal = doc["seq"] | 0;
    uint32_t ackVal = doc["ack"] | 0;

    if (ackVal > 0) {
      if (ackVal > cs.highestServerSeqSuccessfullySent) {
        sendClientPacket(client, "protocol-error", "error", "\"future sequence ack received\"");
        cs.resyncPending = true;
        return;
      } else if (ackVal >= cs.lastServerSeqAcknowledgedByClient) {
        cs.lastServerSeqAcknowledgedByClient = ackVal;
      }
    }

    if (versionVal != 1) {
      sendClientPacket(client, "protocol-error", "error", "\"unsupported protocol version\"");
      return;
    }

    if (seqVal > 0) {
      if (seqVal == cs.lastContiguousClientSeq + 1) {
        cs.lastContiguousClientSeq = seqVal;
      } else if (seqVal <= cs.lastContiguousClientSeq) {
        return; // Duplicate packet; ignore without executing or advancing ACK.
      } else {
        sendClientPacket(client, "protocol-error", "error", "\"sequence gap detected\"");
        cs.resyncPending = true;
        return;
      }
    }

    if (msgType == "hello") {
      if (seqVal != 1) {
        sendClientPacket(client, "protocol-error", "error", "\"hello must have seq 1\"");
        return;
      }

      uint64_t utcMs = doc["utcMs"] | 0ULL;
      int tzOffset = doc["timezoneOffsetMinutes"] | 0;
      String timeZoneStr = doc["timeZone"] | "";

      if (utcMs > 1000000000000ULL && telemetryStateMutex != nullptr) {
        int64_t newOffset = static_cast<int64_t>(utcMs) - static_cast<int64_t>(millis());
        if (xSemaphoreTake(telemetryStateMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
          if (!stagedState.wallClock.valid) {
            stagedState.wallClock.valid = true;
            stagedState.wallClock.offsetMs = newOffset;
            stagedState.wallClock.timezoneOffsetMinutes = tzOffset;
            snprintf(stagedState.wallClock.timeZone, sizeof(stagedState.wallClock.timeZone), "%s", timeZoneStr.c_str());
            stagedState.wallClock.syncUptimeMs = millis();
            snprintf(stagedState.wallClock.source, sizeof(stagedState.wallClock.source), "browser");

            stagedState.dirtySystem = true;
            stagedState.globalRevision++;
          }
          xSemaphoreGive(telemetryStateMutex);
        }
      }

      uint32_t snapshotRev = 0;
      String snapshotData = buildSnapshotFromStagedState(snapshotRev);
      if (snapshotData.length() > 0) {
        bool sentOK = sendClientPacket(client, "snapshot", "state", snapshotData, snapshotRev);
        if (sentOK) {
          cs.handshakeComplete = true;
          cs.snapshotPending = false;
          wsHandshakeLogPending = true;
        } else {
          cs.handshakeComplete = false;
          cs.snapshotPending = true;
        }
      } else {
        cs.handshakeComplete = false;
        cs.snapshotPending = true;
      }
    } else if (!cs.handshakeComplete) {
      sendClientPacket(client, "protocol-error", "error", "\"handshake incomplete; send hello first\"");
    } else if (msgType == "resync") {
      uint32_t snapshotRev = 0;
      String snapshotData = buildSnapshotFromStagedState(snapshotRev);
      if (snapshotData.length() > 0) {
        bool sentOK = sendClientPacket(client, "snapshot", "state", snapshotData, snapshotRev);
        if (sentOK) {
          cs.resyncPending = false;
        } else {
          cs.resyncPending = true;
        }
      } else {
        cs.resyncPending = true;
      }
    } else if (msgType == "log") {
      telemetryLogSubscribed[client] = doc["log"] == true || doc["subscribe"]["log"] == true;
    } else if (msgType == "command") {
      const char *cmdId = doc["commandId"] | "";
      const char *action = doc["action"] | "";
      if (!validWsCommandId(cmdId) || !validWsCommandAction(action)) {
        sendWsCommandAck(client, cmdId, false, false, "INVALID_COMMAND",
                         "commandId or action contains invalid characters or length");
        return;
      }
      WsCommandEntry entry = {};
      entry.clientId = client;
      entry.connectionGeneration = cs.connectionGeneration;
      entry.commandClientSeq = seqVal;
      entry.epoch = doc["authorization"]["controlSessionEpoch"] | 0;
      const char *token = doc["authorization"]["socketCommandToken"] | "";
      // Open control mode (claimRequired=false) admits token-less packets;
      // wsCommandAuthorizationMatchesLocked() is the single gate in that case.
      if (strlen(token) != 40 && operatorClaimRequiredSetting) {
        sendWsCommandAck(client, cmdId, false, false, "UNAUTHORIZED",
                         "Command authorization invalid or expired");
        return;
      }
      strncpy(entry.commandId, cmdId, kWsCommandIdMaxLength);
      strncpy(entry.action, action, kWsCommandActionMaxLength);
      strncpy(entry.socketCommandToken, token, sizeof(entry.socketCommandToken) - 1);
      JsonVariant payloadVar = doc["payload"];
      if (!payloadVar.isNull()) {
        String payloadJson;
        serializeJson(payloadVar, payloadJson);
        if (payloadJson.length() > kWsCommandPayloadMaxBytes) {
          sendWsCommandAck(client, cmdId, false, false, "PAYLOAD_TOO_LARGE",
                           "Command payload exceeds 4096 bytes");
          return;
        }
        strncpy(entry.payloadJson, payloadJson.c_str(), kWsCommandPayloadMaxBytes);
      }
      const String digest = wsCommandPayloadDigest(String(entry.action) + "\n" + entry.payloadJson);
      strncpy(entry.payloadDigest, digest.c_str(), sizeof(entry.payloadDigest) - 1);

      WsCommandLedgerEntry existing = {};
      const WsCommandRegistration registration = registerAndQueueWsCommand(entry, existing);
      if (registration == WsCommandRegistration::Accepted) {
        sendWsCommandAck(client, cmdId, true, false, "ACCEPTED", "Command accepted");
      } else if (registration == WsCommandRegistration::DuplicateInProgress) {
        sendWsCommandAck(client, cmdId, true, true, "IN_PROGRESS", "Command is still in progress");
      } else if (registration == WsCommandRegistration::DuplicateCompleted) {
        sendWsCommandResult(client, cmdId, existing.ok, existing.code, existing.message);
      } else if (registration == WsCommandRegistration::IdempotencyConflict) {
        sendWsCommandAck(client, cmdId, false, false, "IDEMPOTENCY_CONFLICT",
                         "commandId was already used with a different action or payload");
      } else if (registration == WsCommandRegistration::Unauthorized) {
        sendWsCommandAck(client, cmdId, false, false, "UNAUTHORIZED",
                         "Command authorization invalid or expired");
      } else if (registration == WsCommandRegistration::QueueFull) {
        sendWsCommandAck(client, cmdId, false, false, "QUEUE_FULL", "Command queue is full");
      } else {
        sendWsCommandAck(client, cmdId, false, false, "TRANSPORT_UNAVAILABLE",
                         "Command transport is unavailable");
      }
    } else if (msgType == "commandQuery") {
      const char *queryId = doc["commandId"] | "";
      const uint32_t queryEpoch = doc["authorization"]["controlSessionEpoch"] | 0;
      const char *queryToken = doc["authorization"]["socketCommandToken"] | "";
      if (!validWsCommandId(queryId)) {
        sendWsCommandAck(client, queryId, false, false, "INVALID_COMMAND", "Valid commandId is required");
        return;
      }
      if (strlen(queryToken) != 40 && operatorClaimRequiredSetting) {
        sendWsCommandAck(client, queryId, false, false, "UNAUTHORIZED",
                         "Command query authorization invalid or expired");
        return;
      }
      WsCommandLedgerEntry entry = {};
      const WsCommandQueryStatus status = queryWsCommandLedger(queryEpoch, queryToken, queryId, entry);
      if (status == WsCommandQueryStatus::Completed) {
        sendWsCommandResult(client, queryId, entry.ok, entry.code, entry.message);
      } else if (status == WsCommandQueryStatus::InProgress) {
        sendWsCommandAck(client, queryId, true, true, "IN_PROGRESS", "Command is still in progress");
      } else if (status == WsCommandQueryStatus::Unauthorized) {
        sendWsCommandAck(client, queryId, false, false, "UNAUTHORIZED",
                         "Command query authorization invalid or expired");
      } else if (status == WsCommandQueryStatus::NotFound) {
        sendWsCommandAck(client, queryId, false, false, "INVALID_COMMAND",
                         "Command not found in this control session");
      } else {
        sendWsCommandAck(client, queryId, false, false, "TRANSPORT_UNAVAILABLE",
                         "Command ledger is unavailable");
      }
    }
  }
}

// Process one queued WS command per loop() tick (NOT in WS ISR).
void processWsCommandQueue() {
  if (wsCommandQueue == nullptr) return;
  WsCommandEntry entry = {};
  if (xQueueReceive(wsCommandQueue, &entry, 0) != pdTRUE) return;

  if (!wsQueuedCommandStillAuthorized(entry)) {
    finishWsCommand(entry.commandId, entry.epoch, false, "STALE_CONTROL_SESSION",
                    "Command authorization expired before execution");
    queueWsCommandResult(entry.clientId, entry.connectionGeneration, entry.commandId,
                         false, "STALE_CONTROL_SESSION",
                         "Command authorization expired before execution");
    return;
  }

  MachineOperationResult result;
  bool completionDeferred = false;
  if (strcmp(entry.action, "safety.stop") == 0 || strcmp(entry.action, "job.stop") == 0) {
    result = performJobStop();
  } else if (strcmp(entry.action, "job.pause") == 0) {
    result = performJobPause();
  } else if (strcmp(entry.action, "job.resume") == 0) {
    result = performJobResume();
  } else if (strcmp(entry.action, "job.setFeedOverride") == 0) {
    JsonDocument payload;
    const DeserializationError payloadError = deserializeJson(payload, entry.payloadJson);
    result = payloadError
      ? MachineOperationResult{false, true, true, 400, "INVALID_PAYLOAD", "Malformed feed override payload"}
      : performJobFeedOverride(payload["percent"] | -1);
  } else if (strcmp(entry.action, "job.start") == 0) {
    // Shared admission core with the HTTP route (validation, checkpoint-before-
    // motion, preamble enqueue). The terminal result is deferred: it is
    // published by the cooperative preparation hooks when the preamble reaches
    // RUNNING, fails, or is cancelled by Stop.
    result = admitJobStart(String(entry.payloadJson), &entry);
    completionDeferred = result.ok;
  } else if (strcmp(entry.action, "machine.home") == 0) {
    JsonDocument payload;
    const DeserializationError payloadError = deserializeJson(payload, entry.payloadJson);
    if (payloadError) {
      result = MachineOperationResult{false, true, true, 400, "INVALID_PAYLOAD", "Malformed home payload"};
    } else {
      // Cooperative execution: admission validates and writes the first Marlin
      // step here; loop() advances the transaction and completeMachineOperation
      // publishes the terminal commandResult. The ledger entry stays in-progress.
      result = admitMachineOperation(MachineOpKind::Home, String(payload["axes"] | "all"), &entry);
      completionDeferred = result.ok;
    }
  } else if (strcmp(entry.action, "machine.setWorkZero") == 0) {
    JsonDocument payload;
    const DeserializationError payloadError = deserializeJson(payload, entry.payloadJson);
    if (payloadError) {
      result = MachineOperationResult{false, true, true, 400, "INVALID_PAYLOAD", "Malformed setWorkZero payload"};
    } else {
      result = admitMachineOperation(MachineOpKind::SetWorkZero, String(payload["axes"] | "xyz"), &entry);
      completionDeferred = result.ok;
    }
  } else if (strcmp(entry.action, "machine.setZZero") == 0) {
    // No payload expected for setZZero
    result = admitMachineOperation(MachineOpKind::SetZZero, "", &entry);
    completionDeferred = result.ok;
  } else {
    result = {false, true, true, 400, "INVALID_COMMAND", String("Unknown action: ") + entry.action};
  }

  if (completionDeferred) return;

  finishWsCommand(entry.commandId, entry.epoch, result.ok, result.code.c_str(), result.message.c_str());
  queueWsCommandResult(entry.clientId, entry.connectionGeneration, entry.commandId, result.ok,
                       result.code.c_str(), result.message.c_str());
}

bool telemetryHasLogSubscriber() {
  if (!isTelemetryStarted()) return false;
  for (uint8_t client = 0; client < WEBSOCKETS_SERVER_CLIENT_MAX; ++client) {
    if (telemetryLogSubscribed[client]) return true;
  }
  return false;
}

void checkClientIdleSync(uint32_t now) {
  for (uint8_t i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; ++i) {
    TelemetryClientState &cs = protocolState.clients[i];
    if (cs.connected && cs.handshakeComplete) {
      if (now - cs.lastOutboundAtMs >= 3000) {
        sendClientPacket(i, "sync", "", "");
      }
    }
  }
}

void processNetworkTelemetry() {
  const uint32_t now = millis();
  if (now - telemetryLastBroadcastMs < kTelemetryMinBroadcastMs) {
    return;
  }
  telemetryLastBroadcastMs = now;

  for (uint8_t i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; ++i) {
    TelemetryClientState &cs = protocolState.clients[i];
    if (cs.connected && (cs.snapshotPending || cs.resyncPending)) {
      uint32_t snapshotRev = 0;
      String snapshotData = buildSnapshotFromStagedState(snapshotRev);
      if (snapshotData.length() > 0) {
        bool sentOK = sendClientPacket(i, "snapshot", "state", snapshotData, snapshotRev);
        if (sentOK) {
          if (cs.snapshotPending) {
            cs.handshakeComplete = true;
            cs.snapshotPending = false;
            wsHandshakeLogPending = true;
          }
          cs.resyncPending = false;
        }
      }
    }
  }

  StagedTelemetryState snapshotCopy;
  bool hasPatch = false;

  if (telemetryStateMutex != nullptr && xSemaphoreTake(telemetryStateMutex, pdMS_TO_TICKS(5)) == pdTRUE) {
    if (stagedState.dirtySystem || stagedState.dirtyController || stagedState.dirtyMachine ||
        stagedState.dirtyJob || stagedState.dirtyJog || stagedState.dirtyControl ||
        stagedState.dirtyMachineProfile) {
      snapshotCopy = stagedState;
      stagedState.dirtySystem = false;
      stagedState.dirtyController = false;
      stagedState.dirtyMachine = false;
      stagedState.dirtyJob = false;
      stagedState.dirtyJog = false;
      stagedState.dirtyControl = false;
      stagedState.dirtyMachineProfile = false;
      hasPatch = true;
    }
    xSemaphoreGive(telemetryStateMutex);
  }

  if (hasPatch) {
    String patchJson = "{";
    bool first = true;
    if (snapshotCopy.dirtySystem) {
      String sysJson = buildSystemSliceJsonFromBaseAndClock(snapshotCopy.systemBaseJson, snapshotCopy.wallClock);
      patchJson += "\"system\":" + sysJson;
      first = false;
    }
    if (snapshotCopy.dirtyController) {
      if (!first) patchJson += ',';
      patchJson += "\"controller\":" + snapshotCopy.controllerJson;
      first = false;
    }
    if (snapshotCopy.dirtyMachine) {
      if (!first) patchJson += ',';
      patchJson += "\"machine\":" + snapshotCopy.machineJson;
      first = false;
    }
    if (snapshotCopy.dirtyJob) {
      if (!first) patchJson += ',';
      patchJson += "\"job\":" + snapshotCopy.jobJson;
      first = false;
    }
    if (snapshotCopy.dirtyJog) {
      if (!first) patchJson += ',';
      patchJson += "\"jog\":" + snapshotCopy.jogJson;
      first = false;
    }
    if (snapshotCopy.dirtyControl) {
      if (!first) patchJson += ',';
      patchJson += "\"control\":" + snapshotCopy.controlJson;
      first = false;
    }
    if (snapshotCopy.dirtyMachineProfile) {
      if (!first) patchJson += ',';
      patchJson += "\"machineProfile\":" + snapshotCopy.machineProfileJson;
      first = false;
    }
    patchJson += "}";

    for (uint8_t i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; ++i) {
      TelemetryClientState &cs = protocolState.clients[i];
      if (cs.connected && cs.handshakeComplete && !cs.snapshotPending && !cs.resyncPending) {
        const bool ok = sendClientPacket(i, "patch", "patch", patchJson, snapshotCopy.globalRevision);
        if (!ok) {
          cs.resyncPending = true;
        }
      }
    }
  }

  if (motionEventQueue != nullptr && uxQueueMessagesWaiting(motionEventQueue) > 0) {
    MotionTelemetryEvent events[4];
    size_t count = 0;
    MotionTelemetryEvent ev;
    while (count < 4 && xQueueReceive(motionEventQueue, &ev, 0) == pdTRUE) {
      events[count++] = ev;
    }
    if (count > 0) {
      uint32_t dropped = fetchAndResetMotionTelemetryDropped();
      String data = "{\"events\":[";
      for (size_t i = 0; i < count; ++i) {
        if (i > 0) data += ',';
        data += "{\"sequence\":" + String(events[i].sequence);
        data += ",\"sentAtMs\":" + String(events[i].sentAtMs);
        data += ",\"command\":\"" + jsonEscape(events[i].command) + "\"}";
      }
      data += "],\"dropped\":" + String(dropped);
      data += ",\"feedOverridePercent\":" + String(events[count - 1].feedOverridePercent) + "}";

      uint32_t activeRev = snapshotCopy.globalRevision > 0 ? snapshotCopy.globalRevision : getStagedStateRevision();
      for (uint8_t c = 0; c < WEBSOCKETS_SERVER_CLIENT_MAX; ++c) {
        TelemetryClientState &cs = protocolState.clients[c];
        if (cs.connected && cs.handshakeComplete) {
          sendClientEvent(c, "motion", data, activeRev);
        }
      }
    }
  }

  if (moveEventQueue != nullptr && uxQueueMessagesWaiting(moveEventQueue) > 0) {
    MoveTelemetryEvent moveEv;
    uint32_t activeRev = snapshotCopy.globalRevision > 0 ? snapshotCopy.globalRevision : getStagedStateRevision();
    while (xQueueReceive(moveEventQueue, &moveEv, 0) == pdTRUE) {
      String data;
      if (moveEv.isStart) {
        data = "{\"status\":\"moving\",\"source\":\"";
        data += jsonEscape(moveEv.source);
        data += "\",\"from\":{\"x\":" + String(moveEv.fromX, 3) + ",\"y\":" + String(moveEv.fromY, 3) + ",\"z\":" + String(moveEv.fromZ, 3);
        data += "},\"to\":{\"x\":" + String(moveEv.toX, 3) + ",\"y\":" + String(moveEv.toY, 3) + ",\"z\":" + String(moveEv.toZ, 3);
        data += "},\"feedMmMin\":" + String(moveEv.feedMmMin, 1);
        data += ",\"durationMs\":" + String(moveEv.durationMs) + "}";
      } else {
        data = "{\"status\":\"";
        data += jsonEscape(moveEv.status);
        data += "\",\"source\":\"";
        data += jsonEscape(moveEv.source);
        data += "\"";
        if (moveEv.hasPosition) {
          data += ",\"position\":{\"x\":" + String(moveEv.toX, 3) + ",\"y\":" + String(moveEv.toY, 3) + ",\"z\":" + String(moveEv.toZ, 3) + "}";
        }
        data += "}";
      }
      for (uint8_t c = 0; c < WEBSOCKETS_SERVER_CLIENT_MAX; ++c) {
        TelemetryClientState &cs = protocolState.clients[c];
        if (cs.connected && cs.handshakeComplete) {
          if (!sendClientEvent(c, "move", data, activeRev)) {
            cs.resyncPending = true;
          }
        }
      }
    }
  }

  if (logEventQueue != nullptr && uxQueueMessagesWaiting(logEventQueue) > 0 && telemetryHasLogSubscriber()) {
    LogTelemetryEvent logEv;
    uint32_t droppedLogs = fetchAndResetLogTelemetryDropped();
    while (xQueueReceive(logEventQueue, &logEv, 0) == pdTRUE) {
      String data = "{\"entries\":[{\"id\":";
      data += String(logEv.id);
      data += ",\"time\":\"";
      data += String(logEv.timeMs);
      data += "\",\"direction\":\"";
      data += jsonEscape(logEv.direction);
      data += "\",\"priority\":";
      data += logEv.priority ? "true" : "false";
      data += ",\"text\":\"";
      data += jsonEscape(logEv.text);
      data += "\",\"level\":\"";
      data += jsonEscape(logEv.level);
      data += "\"}],\"latestId\":";
      data += String(logEv.id);
      data += ",\"nextId\":";
      data += String(logEv.id + 1);
      data += ",\"lastCritical\":";
      data += logEv.lastCriticalMessage[0] != '\0' ? "\"" + jsonEscape(logEv.lastCriticalMessage) + "\"" : "null";
      data += ",\"dropped\":" + String(droppedLogs);
      data += "}";
      droppedLogs = 0;

      uint32_t activeRev = snapshotCopy.globalRevision > 0 ? snapshotCopy.globalRevision : getStagedStateRevision();
      for (uint8_t c = 0; c < WEBSOCKETS_SERVER_CLIENT_MAX; ++c) {
        TelemetryClientState &cs = protocolState.clients[c];
        if (telemetryLogSubscribed[c] && cs.connected && cs.handshakeComplete) {
          if (!sendClientEvent(c, "log", data, activeRev)) {
            cs.resyncPending = true;
          }
        }
      }
    }
  }

  checkClientIdleSync(now);
}

void telemetryNetworkTask(void *arg) {
  (void)arg;
  telemetrySocket.begin();
  telemetrySocket.onEvent(handleTelemetrySocket);
  setTelemetryStarted(true);

  for (;;) {
    telemetrySocket.loop();
    processWsCommandResponses();
    processNetworkTelemetry();
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

void rotateSystemLogIfNeeded() {
  if (!sdMounted || !SD_MMC.exists(kSdSystemLogPath)) return;
  File current = SD_MMC.open(kSdSystemLogPath, FILE_READ);
  if (!current) return;
  const size_t size = current.size();
  current.close();
  if (size < kMaxSystemLogBytes) return;

  SD_MMC.remove(kSdSystemLogPreviousPath);
  SD_MMC.rename(kSdSystemLogPath, kSdSystemLogPreviousPath);
}

void logSystemEvent(const String &message) {
  // UART0 is reserved for Marlin, so boot/network diagnostics are persisted to SD instead.
  if (!sdMounted) return;
  rotateSystemLogIfNeeded();
  File logFile = SD_MMC.open(kSdSystemLogPath, FILE_APPEND);
  if (!logFile) return;
  logFile.print(millis());
  logFile.print(" ");
  logFile.print(bootSessionId);
  logFile.print(" ");
  logFile.println(message);
  logFile.close();
}

const char *httpMethodName(HTTPMethod method) {
  switch (method) {
  case HTTP_GET: return "GET";
  case HTTP_HEAD: return "HEAD";
  case HTTP_POST: return "POST";
  case HTTP_PUT: return "PUT";
  case HTTP_PATCH: return "PATCH";
  case HTTP_DELETE: return "DELETE";
  case HTTP_OPTIONS: return "OPTIONS";
  default: return "OTHER";
  }
}

void logHttpRequest() {
  const String signature = String(httpMethodName(server.method())) + " " + server.uri();
  const uint32_t now = millis();
  if (signature == lastLoggedHttpRequest && now - lastLoggedHttpRequestAtMs < kRepeatedHttpLogIntervalMs) {
    return;
  }
  lastLoggedHttpRequest = signature;
  lastLoggedHttpRequestAtMs = now;
  logSystemEvent("HTTP " + signature + " from=" + server.client().remoteIP().toString());
}

void httpRoute(const char *uri, HTTPMethod method, WebServer::THandlerFunction handler) {
  server.on(uri, method, [handler]() {
    logHttpRequest();
    handler();
  });
}

bool initializeSdCard() {
  if (!sdMounted) {
    sdMounted = SD_MMC.begin("/sdcard", true);
  }

  if (!sdMounted) {
    return false;
  }

  for (const char *root : kSdRoots) {
    SD_MMC.mkdir(root);
  }

  if (!systemLogMountRecorded) {
    systemLogMountRecorded = true;
    logSystemEvent("SD mounted type=" + sdCardTypeName() + " totalBytes=" + String(SD_MMC.totalBytes()) +
                   " usedBytes=" + String(SD_MMC.usedBytes()));
  }

  return true;
}

void logSdUpdate(const String &message) {
  // UART0 is reserved exclusively for Marlin commands and responses.
  SD_MMC.mkdir("/logs");
  File logFile = SD_MMC.open(kSdUpdateLogPath, FILE_APPEND);
  if (!logFile) {
    return;
  }

  logFile.print(millis());
  logFile.print(" ");
  logFile.println(message);
  logFile.close();
}

void markSdUpdateFailed(const String &message, bool removeInstallMarker = true) {
  logSdUpdate("SD rescue update failed: " + message);
  if (removeInstallMarker) SD_MMC.remove(kSdInstallMarkerPath);

  File failed = SD_MMC.open(kSdFailedMarkerPath, FILE_WRITE);
  if (failed) {
    failed.println(message);
    failed.close();
  }
}

bool checkForSdRescueUpdate() {
  if (!initializeSdCard()) {
    return false;
  }

  if (!SD_MMC.exists(kSdInstallMarkerPath)) {
    return false;
  }

  if (!SD_MMC.exists(kSdUpdateBinPath)) {
    markSdUpdateFailed("INSTALL.NOW exists but /firmware/update.bin is missing");
    return false;
  }

  logSdUpdate("SD rescue update marker and firmware found");
  return true;
}

bool checkForRootFirmwareUpdate() {
  if (!initializeSdCard() || !SD_MMC.exists(kSdRootUpdateBinPath)) return false;
  logSdUpdate("Root firmware update found at /firmware.bin");
  return true;
}

bool performSdFirmwareUpdate(const char *sourcePath, const char *donePath,
                             bool removeInstallMarker, const String &label) {
  File updateFile = SD_MMC.open(sourcePath, FILE_READ);
  if (!updateFile) {
    markSdUpdateFailed("Could not open " + String(sourcePath), removeInstallMarker);
    return false;
  }

  const size_t fileSize = updateFile.size();
  const size_t maxSketchSpace = ESP.getFreeSketchSpace();

  if (fileSize == 0) {
    updateFile.close();
    markSdUpdateFailed(String(sourcePath) + " is empty", removeInstallMarker);
    return false;
  }

  if (fileSize > maxSketchSpace) {
    updateFile.close();
    markSdUpdateFailed(String(sourcePath) + " is larger than free sketch space", removeInstallMarker);
    return false;
  }

  logSdUpdate("Starting " + label + " update, bytes: " + String(fileSize));
  if (!Update.begin(fileSize)) {
    const String error = Update.errorString();
    updateFile.close();
    markSdUpdateFailed("Update.begin failed: " + error, removeInstallMarker);
    return false;
  }

  const size_t written = Update.writeStream(updateFile);
  updateFile.close();
  logSdUpdate(label + " update bytes written: " + String(written));

  if (written != fileSize) {
    const String error = Update.errorString();
    Update.abort();
    markSdUpdateFailed("Update.writeStream wrote " + String(written) + " of " + String(fileSize) + ": " + error,
                       removeInstallMarker);
    return false;
  }

  if (!Update.end()) {
    const String error = Update.errorString();
    markSdUpdateFailed("Update.end failed: " + error, removeInstallMarker);
    return false;
  }

  if (!Update.isFinished()) {
    markSdUpdateFailed("Update did not finish", removeInstallMarker);
    return false;
  }

  if (removeInstallMarker) SD_MMC.remove(kSdInstallMarkerPath);
  SD_MMC.remove(donePath);
  if (!SD_MMC.rename(sourcePath, donePath)) {
    logSdUpdate(label + " update succeeded, but firmware could not be renamed to " + String(donePath));
  } else {
    logSdUpdate(label + " update renamed " + String(sourcePath) + " to " + String(donePath));
  }

  logSdUpdate(label + " update succeeded; rebooting");
  return true;
}

bool performSdRescueUpdate() {
  return performSdFirmwareUpdate(kSdUpdateBinPath, kSdDoneBinPath, true, "SD rescue");
}

bool performRootFirmwareUpdate() {
  return performSdFirmwareUpdate(kSdRootUpdateBinPath, kSdRootDoneBinPath, false, "Root firmware");
}

String extractCmdFromJson(const String &body) {
  const int key = body.indexOf("\"cmd\"");
  if (key < 0) {
    return "";
  }

  const int colon = body.indexOf(':', key);
  if (colon < 0) {
    return "";
  }

  const int firstQuote = body.indexOf('"', colon + 1);
  if (firstQuote < 0) {
    return "";
  }

  String cmd;
  bool escaped = false;
  for (int i = firstQuote + 1; i < body.length(); ++i) {
    const char c = body[i];
    if (escaped) {
      cmd += c;
      escaped = false;
    } else if (c == '\\') {
      escaped = true;
    } else if (c == '"') {
      break;
    } else {
      cmd += c;
    }
  }

  cmd.trim();
  return cmd;
}

bool marlinResponseIsTerminal(const String &response) {
  int lineStart = 0;
  while (lineStart < response.length()) {
    int lineEnd = response.indexOf('\n', lineStart);
    if (lineEnd < 0) {
      lineEnd = response.length();
    }

    String line = response.substring(lineStart, lineEnd);
    line.trim();
    line.toUpperCase();
    if (line == "OK" || line.startsWith("OK ") || line.startsWith("ERROR:") ||
        line.startsWith("ALARM:") || line == "!!") {
      return true;
    }
    if (controllerConfigState.activeType == ControllerType::Grbl &&
        line.startsWith("<") && line.endsWith(">")) {
      return true;
    }
    lineStart = lineEnd + 1;
  }
  return false;
}

MarlinCommandResult readMarlinResponseFor(const String &cmd, uint32_t timeoutMs, ControllerCommandClass cmdClass, bool promoteConnectedOnTerminal, uint32_t transactionToken) {
  MarlinCommandResult result;
  const uint32_t start = millis();

  if (cmdClass == ControllerCommandClass::SafetyStop) {
    promoteConnectedOnTerminal = false;
  }

  while (millis() - start < timeoutMs) {
    bool received = false;
    while (Serial.available() > 0) {
      result.response += static_cast<char>(Serial.read());
      received = true;
    }
    if (received && marlinResponseIsTerminal(result.response)) {
      result.terminalReceived = true;
      break;
    }
    delay(1);
  }

  addMarlinLog("rx", cmdClass != ControllerCommandClass::OrdinarySync, result.response);
  updatePositionFromMarlinResponse(result.response);

  if (result.terminalReceived) {
    const bool isErr = marlinResponseHasError(result.response.c_str());
    if (isErr) {
      result.controllerError = true;
      result.success = false;
      result.error = "Marlin returned error or alarm: " + result.response;
    } else {
      result.success = true;
    }
    controllerCommManager.onTerminalResponse(transactionToken, isErr, millis());
    stageTelemetryUpdates();
  } else {
    result.timeout = true;
    result.error = "Marlin did not respond within timeout.";
    invalidateControllerSessionSafetyCapabilities();
    controllerCommManager.onTimeout(transactionToken, cmd.c_str(), result.error.c_str(), millis());
    stageTelemetryUpdates();
  }

  return result;
}

MarlinCommandResult readMarlinResponseFor(const String &cmd, uint32_t timeoutMs, ControllerCommandClass cmdClass, bool promoteConnectedOnTerminal) {
  return readMarlinResponseFor(cmd, timeoutMs, cmdClass, promoteConnectedOnTerminal, 0);
}

MarlinCommandResult executeSynchronousCommand(const String &cmd, uint32_t timeoutMs, ControllerCommandClass cmdClass, bool promoteConnectedOnTerminal) {
  MarlinCommandResult result;
  controllerCommManager.activeJobRunning = jobIsActive();
  controllerCommManager.activeJogRunning = jogIsActive();

  std::string reserveErr;
  uint32_t token = 0;

  if (!controllerCommManager.reserveTransaction(cmdClass, cmd.c_str(), promoteConnectedOnTerminal, token, reserveErr)) {
    result.error = reserveErr.c_str();
    result.success = false;
    return result;
  }
  stageTelemetryUpdates();

  drainMarlinInput();

  String writeErr;
  if (!writeControllerLine(cmd, cmdClass, token, cmdClass != ControllerCommandClass::OrdinarySync, writeErr)) {
    controllerCommManager.onPreWriteFailure(token);
    stageTelemetryUpdates();
    result.error = writeErr;
    result.success = false;
    return result;
  }

  result = readMarlinResponseFor(cmd, timeoutMs, cmdClass, promoteConnectedOnTerminal, token);
  return result;
}

bool telemetryHasClient() {
  for (uint8_t client = 0; client < WEBSOCKETS_SERVER_CLIENT_MAX; ++client) {
    if (telemetryClientConnected[client]) return true;
  }
  return false;
}

String responseField(const String &response, const char *field, const char *nextField = nullptr) {
  const String key = String(field) + ":";
  const int start = response.indexOf(key);
  if (start < 0) return "";
  int end = nextField ? response.indexOf(String(" ") + nextField + ":", start + key.length()) : -1;
  if (end < 0) end = response.indexOf('\n', start + key.length());
  if (end < 0) end = response.length();
  String value = response.substring(start + key.length(), end);
  value.trim();
  return value;
}

bool responseCapability(const String &response, const char *name) {
  return response.indexOf(String("Cap:") + name + ":1") >= 0;
}

void saveMachineProfile() {
  machinePrefs.begin(kMachinePrefsNamespace, false);
  machinePrefs.putBool("available", machineProfile.available);
  machinePrefs.putString("fw", machineProfile.firmwareName);
  machinePrefs.putString("type", machineProfile.machineType);
  machinePrefs.putString("url", machineProfile.sourceCodeUrl);
  machinePrefs.putFloat("fx0", machineProfile.fullXMin);
  machinePrefs.putFloat("fx1", machineProfile.fullXMax);
  machinePrefs.putFloat("fy0", machineProfile.fullYMin);
  machinePrefs.putFloat("fy1", machineProfile.fullYMax);
  machinePrefs.putFloat("fz0", machineProfile.fullZMin);
  machinePrefs.putFloat("fz1", machineProfile.fullZMax);
  machinePrefs.putFloat("wx0", machineProfile.workXMin);
  machinePrefs.putFloat("wx1", machineProfile.workXMax);
  machinePrefs.putFloat("wy0", machineProfile.workYMin);
  machinePrefs.putFloat("wy1", machineProfile.workYMax);
  machinePrefs.putFloat("wz0", machineProfile.workZMin);
  machinePrefs.putFloat("wz1", machineProfile.workZMax);
  machinePrefs.putUChar("caps", (machineProfile.capArcs ? 2 : 0) |
                                    (machineProfile.capAutoreportPos ? 4 : 0) |
                                    (machineProfile.capEeprom ? 8 : 0) |
                                    (machineProfile.capSdCard ? 16 : 0) |
                                    (machineProfile.capMotionModes ? 32 : 0));
  machinePrefs.end();
}

void loadMachineProfile() {
  machinePrefs.begin(kMachinePrefsNamespace, true);
  machineProfile.available = machinePrefs.getBool("available", false);
  machineProfile.firmwareName = machinePrefs.getString("fw", "");
  machineProfile.machineType = machinePrefs.getString("type", "");
  machineProfile.sourceCodeUrl = machinePrefs.getString("url", "");
  machineProfile.fullXMin = machinePrefs.getFloat("fx0", 0.0f);
  machineProfile.fullXMax = machinePrefs.getFloat("fx1", kMachineXMaxMm);
  machineProfile.fullYMin = machinePrefs.getFloat("fy0", 0.0f);
  machineProfile.fullYMax = machinePrefs.getFloat("fy1", kMachineYMaxMm);
  machineProfile.fullZMin = machinePrefs.getFloat("fz0", 0.0f);
  machineProfile.fullZMax = machinePrefs.getFloat("fz1", kMachineZMaxMm);
  machineProfile.workXMin = machinePrefs.getFloat("wx0", machineProfile.fullXMin);
  machineProfile.workXMax = machinePrefs.getFloat("wx1", machineProfile.fullXMax);
  machineProfile.workYMin = machinePrefs.getFloat("wy0", machineProfile.fullYMin);
  machineProfile.workYMax = machinePrefs.getFloat("wy1", machineProfile.fullYMax);
  machineProfile.workZMin = machinePrefs.getFloat("wz0", machineProfile.fullZMin);
  machineProfile.workZMax = machinePrefs.getFloat("wz1", machineProfile.fullZMax);
  const uint8_t caps = machinePrefs.getUChar("caps", 0);
  machinePrefs.end();
  // Safety capabilities are trusted only after M115 succeeds in this controller session.
  machineProfile.capEmergencyParser = false;
  machineProfile.capArcs = caps & 2;
  machineProfile.capAutoreportPos = caps & 4;
  machineProfile.capEeprom = caps & 8;
  machineProfile.capSdCard = caps & 16;
  machineProfile.capMotionModes = caps & 32;
  machineProfile.capRealtimeReporting = false;
}

void invalidateControllerSessionSafetyCapabilities() {
  machineProfile.capEmergencyParser = false;
  machineProfile.capRealtimeReporting = false;
}

String toolChangeSettingsJson() {
  String json = "{\"handling\":\"" + jsonEscape(toolChangeSettings.handling) + "\"";
  json += ",\"parkMachineX\":" + String(toolChangeSettings.parkMachineX, 3);
  json += ",\"parkMachineY\":" + String(toolChangeSettings.parkMachineY, 3);
  json += ",\"parkMachineZ\":" + String(toolChangeSettings.parkMachineZ, 3);
  json += ",\"zZeroMethod\":\"" + jsonEscape(toolChangeSettings.zZeroMethod) + "\"";
  json += ",\"touchPlateEnabled\":";
  json += toolChangeSettings.touchPlateEnabled ? "true" : "false";
  json += ",\"touchPlateThickness\":" + String(toolChangeSettings.touchPlateThickness, 3);
  json += ",\"touchPlateProbeDistance\":" + String(toolChangeSettings.touchPlateProbeDistance, 3);
  json += ",\"touchPlateProbeFeed\":" + String(toolChangeSettings.touchPlateProbeFeed, 1);
  json += ",\"touchPlateRetractDistance\":" + String(toolChangeSettings.touchPlateRetractDistance, 3);
  json += ",\"safeOffCommands\":\"" + jsonEscape(toolChangeSettings.safeOffCommands) + "\"";
  json += "}";
  return json;
}

void saveToolChangeSettings() {
  toolChangePrefs.begin(kToolChangePrefsNamespace, false);
  toolChangePrefs.putString("handling", toolChangeSettings.handling);
  toolChangePrefs.putFloat("parkX", toolChangeSettings.parkMachineX);
  toolChangePrefs.putFloat("parkY", toolChangeSettings.parkMachineY);
  toolChangePrefs.putFloat("parkZ", toolChangeSettings.parkMachineZ);
  toolChangePrefs.putString("zMethod", toolChangeSettings.zZeroMethod);
  toolChangePrefs.putBool("tpEnabled", toolChangeSettings.touchPlateEnabled);
  toolChangePrefs.putFloat("tpThick", toolChangeSettings.touchPlateThickness);
  toolChangePrefs.putFloat("tpDist", toolChangeSettings.touchPlateProbeDistance);
  toolChangePrefs.putFloat("tpFeed", toolChangeSettings.touchPlateProbeFeed);
  toolChangePrefs.putFloat("tpRetract", toolChangeSettings.touchPlateRetractDistance);
  toolChangePrefs.putString("safeOff", toolChangeSettings.safeOffCommands);
  toolChangePrefs.end();
}

String sanitizeSafeOffCommands(const String &raw) {
  String out = "";
  String token = "";
  uint8_t count = 0;
  bool lastSpace = false;
  auto flushToken = [&]() {
    token.trim();
    if (token.length() == 0 || count >= 4) {
      token = "";
      lastSpace = false;
      return;
    }
    const String candidate = out.length() > 0 ? (out + "; " + token) : token;
    if (candidate.length() <= 160) {
      out = candidate;
      count += 1;
    }
    token = "";
    lastSpace = false;
  };
  for (size_t i = 0; i < raw.length(); ++i) {
    const char c = raw[i];
    if (c == ';' || c == '\r' || c == '\n') {
      flushToken();
      if (count >= 4) break;
      continue;
    }
    if (c == ' ' || c == '\t') {
      if (token.length() > 0 && !lastSpace) {
        token += ' ';
        lastSpace = true;
      }
      continue;
    }
    const bool allowed = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                         (c >= '0' && c <= '9') || c == '.' || c == '+' || c == '-';
    if (allowed) {
      token += c;
      lastSpace = false;
    }
  }
  flushToken();
  return out;
}

bool isConfiguredSafeOffCommand(const String &upperCmd) {
  if (toolChangeSettings.safeOffCommands.length() == 0 || upperCmd.length() == 0) return false;
  const String &list = toolChangeSettings.safeOffCommands;
  int start = 0;
  while (start <= static_cast<int>(list.length())) {
    const int sep = list.indexOf(';', start);
    String tok = sep >= 0 ? list.substring(start, sep) : list.substring(start);
    tok.trim();
    tok.toUpperCase();
    if (tok.length() > 0 && tok == upperCmd) return true;
    if (sep < 0) break;
    start = sep + 1;
  }
  return false;
}

void loadToolChangeSettings() {
  toolChangePrefs.begin(kToolChangePrefsNamespace, true);
  toolChangeSettings.handling = toolChangePrefs.getString("handling", "pause");
  toolChangeSettings.parkMachineX = toolChangePrefs.getFloat("parkX", 0.0f);
  toolChangeSettings.parkMachineY = toolChangePrefs.getFloat("parkY", 0.0f);
  toolChangeSettings.parkMachineZ = toolChangePrefs.getFloat("parkZ", kMachineZMaxMm);
  toolChangeSettings.zZeroMethod = toolChangePrefs.getString("zMethod", "manual");
  toolChangeSettings.touchPlateEnabled = toolChangePrefs.getBool("tpEnabled", false);
  toolChangeSettings.touchPlateThickness = toolChangePrefs.getFloat("tpThick", 15.0f);
  toolChangeSettings.touchPlateProbeDistance = toolChangePrefs.getFloat("tpDist", 30.0f);
  toolChangeSettings.touchPlateProbeFeed = toolChangePrefs.getFloat("tpFeed", 100.0f);
  toolChangeSettings.touchPlateRetractDistance = toolChangePrefs.getFloat("tpRetract", 3.0f);
  toolChangeSettings.safeOffCommands = sanitizeSafeOffCommands(toolChangePrefs.getString("safeOff", ""));
  toolChangePrefs.end();
  if (toolChangeSettings.handling != "park") toolChangeSettings.handling = "pause";
  if (toolChangeSettings.zZeroMethod != "touchplate" || !toolChangeSettings.touchPlateEnabled) {
    toolChangeSettings.zZeroMethod = "manual";
  }
}

bool parseMachineProfile(const String &response) {
  machineProfile.firmwareName = responseField(response, "FIRMWARE_NAME", "SOURCE_CODE_URL");
  machineProfile.sourceCodeUrl = responseField(response, "SOURCE_CODE_URL", "PROTOCOL_VERSION");
  machineProfile.machineType = responseField(response, "MACHINE_TYPE", "EXTRUDER_COUNT");
  machineProfile.capEmergencyParser = responseCapability(response, "EMERGENCY_PARSER");
  machineProfile.capArcs = responseCapability(response, "ARCS");
  machineProfile.capAutoreportPos = responseCapability(response, "AUTOREPORT_POS");
  machineProfile.capEeprom = responseCapability(response, "EEPROM");
  machineProfile.capSdCard = responseCapability(response, "SDCARD");
  machineProfile.capMotionModes = responseCapability(response, "MOTION_MODES");
  machineProfile.capRealtimeReporting =
      machineProfile.capEmergencyParser &&
      (responseCapability(response, "REALTIME_REPORTING") ||
       responseCapability(response, "REALTIME_REPORTING_COMMANDS") ||
       response.indexOf("REALTIME_REPORTING_COMMANDS:1") >= 0);

  const int areaStart = response.indexOf("area:{full:");
  int parsed = 0;
  if (areaStart >= 0) {
    parsed = sscanf(response.c_str() + areaStart,
                    "area:{full:{min:{x:%f,y:%f,z:%f},max:{x:%f,y:%f,z:%f}},work:{min:{x:%f,y:%f,z:%f},max:{x:%f,y:%f,z:%f}}}",
                    &machineProfile.fullXMin, &machineProfile.fullYMin, &machineProfile.fullZMin,
                    &machineProfile.fullXMax, &machineProfile.fullYMax, &machineProfile.fullZMax,
                    &machineProfile.workXMin, &machineProfile.workYMin, &machineProfile.workZMin,
                    &machineProfile.workXMax, &machineProfile.workYMax, &machineProfile.workZMax);
  }
  const bool saneArea = parsed == 12 && machineProfile.fullXMax > machineProfile.fullXMin &&
                        machineProfile.fullYMax > machineProfile.fullYMin &&
                        machineProfile.fullZMax > machineProfile.fullZMin &&
                        machineProfile.fullXMax <= 10000.0f && machineProfile.fullYMax <= 10000.0f &&
                        machineProfile.fullZMax <= 1000.0f;
  machineProfile.available = machineProfile.firmwareName.length() > 0 && saneArea;
  machineProfile.refreshedAtMs = millis();
  machineProfile.lastError = machineProfile.available ? "" : "M115 did not contain a usable area.full profile";
  logSystemEvent("Marlin EMERGENCY_PARSER detected=" +
                 String(machineProfile.capEmergencyParser ? "true" : "false"));
  logSystemEvent("Marlin realtime hold detected=" +
                 String(machineProfile.capRealtimeReporting ? "true" : "false"));
  if (machineProfile.available) saveMachineProfile();
  return machineProfile.available;
}

String machineProfileJson() {
  String json = "{\"available\":";
  json += machineProfile.available ? "true" : "false";
  json += ",\"refreshing\":";
  json += (machineDiscoveryState != MachineDiscoveryState::Idle || machineDiscoveryPending) ? "true" : "false";
  json += ",\"firmwareName\":\"" + jsonEscape(machineProfile.firmwareName) + "\"";
  json += ",\"machineType\":\"" + jsonEscape(machineProfile.machineType) + "\"";
  json += ",\"sourceCodeUrl\":\"" + jsonEscape(machineProfile.sourceCodeUrl) + "\"";
  json += ",\"full\":{\"xMin\":" + String(machineProfile.fullXMin, 3) + ",\"xMax\":" + String(machineProfile.fullXMax, 3);
  json += ",\"yMin\":" + String(machineProfile.fullYMin, 3) + ",\"yMax\":" + String(machineProfile.fullYMax, 3);
  json += ",\"zMin\":" + String(machineProfile.fullZMin, 3) + ",\"zMax\":" + String(machineProfile.fullZMax, 3) + "}";
  json += ",\"work\":{\"xMin\":" + String(machineProfile.workXMin, 3) + ",\"xMax\":" + String(machineProfile.workXMax, 3);
  json += ",\"yMin\":" + String(machineProfile.workYMin, 3) + ",\"yMax\":" + String(machineProfile.workYMax, 3);
  json += ",\"zMin\":" + String(machineProfile.workZMin, 3) + ",\"zMax\":" + String(machineProfile.workZMax, 3) + "}";
  json += ",\"capabilities\":{\"emergencyParser\":" + String(machineProfile.capEmergencyParser ? "true" : "false");
  json += ",\"arcs\":" + String(machineProfile.capArcs ? "true" : "false");
  json += ",\"autoreportPosition\":" + String(machineProfile.capAutoreportPos ? "true" : "false");
  json += ",\"eeprom\":" + String(machineProfile.capEeprom ? "true" : "false");
  json += ",\"sdCard\":" + String(machineProfile.capSdCard ? "true" : "false");
  json += ",\"motionModes\":" + String(machineProfile.capMotionModes ? "true" : "false");
  json += ",\"realtimeHold\":" + String(machineProfile.capRealtimeReporting ? "true" : "false") + "}";
  json += ",\"refreshedAtMs\":" + String(machineProfile.refreshedAtMs);
  json += ",\"lastError\":\"" + jsonEscape(machineProfile.lastError) + "\"}";
  return json;
}

bool machineDiscoveryTransportBusy() {
  return otaActive || jobIsActive() || jobWaitingForOk || priorityCommandCount > 0 || jogIsActive();
}

float machineXMin() { return machineProfile.available ? machineProfile.fullXMin : 0.0f; }
float machineXMax() { return machineProfile.available ? machineProfile.fullXMax : kMachineXMaxMm; }
float machineYMin() { return machineProfile.available ? machineProfile.fullYMin : 0.0f; }
float machineYMax() { return machineProfile.available ? machineProfile.fullYMax : kMachineYMaxMm; }
float machineZMin() { return machineProfile.available ? machineProfile.fullZMin : -30.0f; }
float machineZMax() { return machineProfile.available ? machineProfile.fullZMax : kMachineZMaxMm; }

void safeWorkZRange(float &minimum, float &maximum, bool &mappedToMachine) {
  mappedToMachine = machineFrame.absoluteFromHome && machineFrame.workZeroValid;
  if (mappedToMachine) {
    minimum = machineZMin() - machineFrame.workZeroMachineZ;
    maximum = machineZMax() - machineFrame.workZeroMachineZ;
    return;
  }
  minimum = machineProfile.available ? machineProfile.workZMin : machineZMin();
  maximum = machineProfile.available ? machineProfile.workZMax : machineZMax();
}

bool validateSafeWorkZ(float safeWorkZ, bool requireLift, String &error) {
  float minimum = 0.0f;
  float maximum = 0.0f;
  bool mappedToMachine = false;
  safeWorkZRange(minimum, maximum, mappedToMachine);
  if (!isfinite(safeWorkZ) || safeWorkZ < minimum - 0.001f || safeWorkZ > maximum + 0.001f) {
    error = "Safe Z " + String(safeWorkZ, 3) + " is outside the active work-frame range " +
            String(minimum, 3) + ".." + String(maximum, 3) + " mm";
    return false;
  }
  if (requireLift && marlinPosition.valid && safeWorkZ < marlinPosition.z - 0.01f) {
    error = "Safe Z would move downward from current work Z " + String(marlinPosition.z, 3) + " mm";
    return false;
  }
  if (mappedToMachine) {
    const float targetMachineZ = machineFrame.workZeroMachineZ + safeWorkZ;
    if (targetMachineZ < machineZMin() - 0.001f || targetMachineZ > machineZMax() + 0.001f) {
      error = "Safe Z maps outside the machine Z limits";
      return false;
    }
  }
  return true;
}

bool toolChangeParkIsWithinMachine(String &error) {
  if (!isfinite(toolChangeSettings.parkMachineX) || !isfinite(toolChangeSettings.parkMachineY) ||
      !isfinite(toolChangeSettings.parkMachineZ) ||
      toolChangeSettings.parkMachineX < machineXMin() || toolChangeSettings.parkMachineX > machineXMax() ||
      toolChangeSettings.parkMachineY < machineYMin() || toolChangeSettings.parkMachineY > machineYMax() ||
      toolChangeSettings.parkMachineZ < machineZMin() || toolChangeSettings.parkMachineZ > machineZMax()) {
    error = "configured tool-change park position is outside the current machine limits";
    return false;
  }
  return true;
}

uint32_t machineDiscoveryToken = 0;
// Boot-spew poisoning recovery: one newline flush per boot, up to 3 probe
// attempts (only parse failures retry; a silent Marlin stays Unresponsive and
// keeps the explicit /api/controller/recover path).
uint32_t machineDiscoveryNextAttemptAtMs = 5000;
uint8_t machineDiscoveryAttempts = 0;
bool machineDiscoveryLineFlushed = false;

// One-line, printable-ASCII snippet of a Marlin response for the SD log: CR/LF
// become '|', anything non-printable becomes '.', capped to 200 characters.
String sanitizeMarlinLogSnippet(const String &response) {
  String snippet;
  const unsigned int cap = response.length() < 200 ? response.length() : 200;
  snippet.reserve(cap + 1);
  for (unsigned int i = 0; i < cap; ++i) {
    const char c = response[i];
    if (c == '\r' || c == '\n') {
      snippet += '|';
    } else {
      snippet += (c >= 32 && c <= 126) ? c : '.';
    }
  }
  return snippet;
}

void processMachineDiscovery() {
  if (machineDiscoveryState == MachineDiscoveryState::Idle) {
    if (!machineDiscoveryPending || millis() < machineDiscoveryNextAttemptAtMs ||
        machineDiscoveryTransportBusy()) {
      return;
    }

    // After a soft restart the ESP boot spew leaves Marlin's RX line buffer
    // full of wrong-baud garbage; the first real command gets glued to it and
    // Marlin answers "Unknown command". Terminate that partial line with a
    // bare newline and drain the error reply once per boot. 50 ms once is
    // acceptable inside loop().
    if (!machineDiscoveryLineFlushed) {
      machineDiscoveryLineFlushed = true;
      Serial.print(F("\r\n"));
      delay(50);
      drainMarlinInput();
    }

    std::string err;
    uint32_t token = 0;
    const ControllerCommand idCmd = activeControllerAdapter().identify();
    const char *idCmdStr = idCmd.text.empty() ? "M115" : idCmd.text.c_str();
    if (!controllerCommManager.reserveTransaction(ControllerCommandClass::OrdinarySync, idCmdStr, true, token, err)) {
      return;
    }
    machineDiscoveryToken = token;
    stageTelemetryUpdates();

    machineDiscoveryPending = false;
    machineDiscoveryResponse = "";
    machineDiscoveryStartedAtMs = millis();
    machineDiscoveryNextAttemptAtMs = millis() + 3000;
    machineProfile.refreshing = true;
    machineProfile.lastError = "";
    drainMarlinInput();

    String writeErr;
    if (!writeControllerLine(idCmdStr, ControllerCommandClass::OrdinarySync, token, false, writeErr)) {
      controllerCommManager.onPreWriteFailure(token);
      stageTelemetryUpdates();
      machineDiscoveryToken = 0;
      machineProfile.lastError = writeErr;
      machineProfile.refreshing = false;
      return;
    }
    machineDiscoveryState = MachineDiscoveryState::WaitingM115;
    return;
  }

  while (Serial.available() > 0) machineDiscoveryResponse += static_cast<char>(Serial.read());
  if (marlinResponseIsTerminal(machineDiscoveryResponse)) {
    addMarlinLog("rx", false, machineDiscoveryResponse);
    if (controllerConfigState.activeType == ControllerType::Grbl) {
      machineProfile.available = true;
      machineProfile.firmwareName = "Grbl 1.1";
      machineProfile.machineType = "GRBL";
      machineProfile.capRealtimeReporting = true;
      machineProfile.capArcs = true;
      machineProfile.capEeprom = true;
      machineProfile.refreshedAtMs = millis();
      int verIdx = machineDiscoveryResponse.indexOf("[VER:");
      if (verIdx >= 0) {
        int endIdx = machineDiscoveryResponse.indexOf(']', verIdx);
        if (endIdx > verIdx + 5) {
          machineProfile.firmwareName = "Grbl " + machineDiscoveryResponse.substring(verIdx + 5, endIdx);
        }
      }
      controllerConfigState.identity = machineProfile.firmwareName;
      controllerConfigState.detectedType = ControllerType::Grbl;
    } else {
      parseMachineProfile(machineDiscoveryResponse);
    }
    machineProfile.refreshing = false;
    // The M115 answer lives only in the RAM log ring otherwise; persist what
    // Marlin actually said so an unparseable profile is diagnosable from SD.
    // A poisoned first line ("Unknown command") is retried: after the newline
    // flush the retry parses cleanly, so the profile survives soft restarts.
    if (!machineProfile.available) {
      machineDiscoveryAttempts++;
      if (machineDiscoveryAttempts < 3) machineDiscoveryPending = true;
      logSystemEvent("M115 profile unavailable (attempt " + String(machineDiscoveryAttempts) +
                     "/3); raw response: " + sanitizeMarlinLogSnippet(machineDiscoveryResponse));
    }
    machineDiscoveryState = MachineDiscoveryState::Idle;
    String upper = machineDiscoveryResponse;
    upper.toUpperCase();
    bool isErr = upper.indexOf("ERROR:") >= 0 || upper.indexOf("ALARM:") >= 0 || upper.indexOf("!!") >= 0;
    controllerCommManager.onTerminalResponse(machineDiscoveryToken, isErr, millis());
    stageTelemetryUpdates();
    machineDiscoveryToken = 0;
  } else if (millis() - machineDiscoveryStartedAtMs > 12000) {
    invalidateControllerSessionSafetyCapabilities();
    machineProfile.lastError = "M115 discovery timed out";
    machineProfile.refreshing = false;
    machineDiscoveryState = MachineDiscoveryState::Idle;
    controllerCommManager.onTimeout(machineDiscoveryToken, "M115", "M115 discovery timed out", millis());
    stageTelemetryUpdates();
    machineDiscoveryToken = 0;
  }
}

void drainMarlinInput() {
  while (Serial.available() > 0) {
    Serial.read();
  }
}

void sendMarlinSafetyCommand(const char *cmd) {
  drainMarlinInput();
  String writeErr;
  writeControllerLine(cmd, ControllerCommandClass::SafetyStop, true, writeErr);
  readMarlinResponseFor(cmd, 250, ControllerCommandClass::SafetyStop, false);
}

bool sendMarlinControlCommand(const String &cmd, String &response) {
  const MarlinCommandResult res = executeSynchronousCommand(cmd, 500, ControllerCommandClass::OrdinarySync, true);
  response = res.response;
  return res.success;
}

bool isFeedOverrideCommand(const String &cmd) {
  String upper = cmd;
  upper.toUpperCase();
  upper.trim();
  return upper.startsWith("M220");
}

bool feedOverridePercentFromCommand(const String &cmd, int &percent) {
  String upper = cmd;
  upper.toUpperCase();
  upper.trim();
  if (!upper.startsWith("M220 S")) return false;
  String value = upper.substring(6);
  value.trim();
  if (value.length() == 0) return false;
  for (size_t i = 0; i < value.length(); ++i) {
    if (value[i] < '0' || value[i] > '9') return false;
  }
  const int parsed = value.toInt();
  if (parsed < 10 || parsed > 200) return false;
  percent = parsed;
  return true;
}

void noteFeedOverrideResult(const String &cmd, const String &response, const String &error = "") {
  if (!isFeedOverrideCommand(cmd)) {
    return;
  }

  jobStatus.lastFeedOverrideCommand = cmd;
  jobStatus.lastFeedOverrideResponse = response;
  jobStatus.lastFeedOverrideError = error;
  int acknowledgedPercent = 0;
  if (error.length() == 0 && responseContainsToken(response, "ok") &&
      !responseContainsToken(response, "Error:") &&
      feedOverridePercentFromCommand(cmd, acknowledgedPercent)) {
    jobStatus.feedOverridePercent = acknowledgedPercent;
  }
}

String feedOverrideCommand(int percent) {
  String cmd = "M220 S";
  cmd += String(percent);
  return cmd;
}

bool sendFeedOverrideImmediate(int percent) {
  const String cmd = feedOverrideCommand(percent);
  const MarlinCommandResult res = executeSynchronousCommand(cmd, 250, ControllerCommandClass::OrdinarySync, true);
  if (!res.success) {
    noteFeedOverrideResult(cmd, res.response, res.error);
    logJobEvent("feed override failed: " + cmd + " error: " + res.error);
    touchJobStatus();
    return false;
  }
  noteFeedOverrideResult(cmd, res.response, "");
  logJobEvent("feed override: " + cmd);
  touchJobStatus();
  return true;
}

uint32_t marlinAckTimeoutForCommand(const String &command, bool toolChangeSequence = false) {
  String upper = command;
  upper.toUpperCase();
  upper.trim();
  const int separator = upper.indexOf(' ');
  const String code = separator >= 0 ? upper.substring(0, separator) : upper;
  if (code == "M400") {
    return toolChangeSequence ? kMarlinToolChangeAckTimeoutMs : kMarlinMotionDrainAckTimeoutMs;
  }
  if (code == "G28" || code == "G29" || code.startsWith("G38.")) {
    return kMarlinHomingAckTimeoutMs;
  }
  return kMarlinCommandAckTimeoutMs;
}

void resetMotionTimingState() {
  motionTimingState = MotionTimingState();
  marlinPlannerDrainDeadlineMs = 0;
  marlinPlannerWaitAllowanceMs = 0;
  if (marlinPosition.valid) {
    motionTimingState.xValid = true;
    motionTimingState.yValid = true;
    motionTimingState.zValid = true;
    motionTimingState.x = marlinPosition.x;
    motionTimingState.y = marlinPosition.y;
    motionTimingState.z = marlinPosition.z;
  }
}

void syncMotionTimingPosition(float x, float y, float z) {
  motionTimingState.xValid = true;
  motionTimingState.yValid = true;
  motionTimingState.zValid = true;
  motionTimingState.x = x;
  motionTimingState.y = y;
  motionTimingState.z = z;
}

bool commandHasToken(const String &upper, const String &wanted) {
  int start = 0;
  while (start < upper.length()) {
    while (start < upper.length() && upper[start] == ' ') ++start;
    int end = upper.indexOf(' ', start);
    if (end < 0) end = upper.length();
    if (upper.substring(start, end) == wanted) return true;
    start = end + 1;
  }
  return false;
}

float normalizedArcSweep(float startAngle, float endAngle, bool clockwise, bool fullCircle) {
  if (fullCircle) return 2.0f * kPi;
  float sweep = clockwise ? startAngle - endAngle : endAngle - startAngle;
  while (sweep < 0.0f) sweep += 2.0f * kPi;
  while (sweep >= 2.0f * kPi) sweep -= 2.0f * kPi;
  return sweep;
}

float estimatedArcDistance(float startA, float startB, float endA, float endB,
                           float centerOffsetA, float centerOffsetB, bool hasCenterA,
                           bool hasCenterB, float radiusWord, bool hasRadius,
                           bool clockwise, float linearDelta) {
  const float chord = hypotf(endA - startA, endB - startB);
  float planarDistance = 0.0f;
  if (hasRadius && fabsf(radiusWord) > 0.0001f) {
    const float radius = fabsf(radiusWord);
    const float ratio = min(1.0f, chord / (2.0f * radius));
    float sweep = 2.0f * asinf(ratio);
    if (radiusWord < 0.0f) sweep = 2.0f * kPi - sweep;
    planarDistance = radius * sweep;
  } else if (hasCenterA || hasCenterB) {
    const float centerA = startA + (hasCenterA ? centerOffsetA : 0.0f);
    const float centerB = startB + (hasCenterB ? centerOffsetB : 0.0f);
    const float radius = hypotf(startA - centerA, startB - centerB);
    const bool fullCircle = chord < 0.0001f;
    const float sweep = normalizedArcSweep(atan2f(startB - centerB, startA - centerA),
                                           atan2f(endB - centerB, endA - centerA),
                                           clockwise, fullCircle);
    planarDistance = radius * sweep;
  } else {
    planarDistance = chord;
  }
  return hypotf(planarDistance, linearDelta);
}

MotionTimingEstimate estimateAndApplyMotionTiming(const String &command) {
  MotionTimingEstimate estimate;
  String upper = command;
  upper.toUpperCase();
  upper.trim();

  if (commandHasToken(upper, "G20")) motionTimingState.unitScale = 25.4f;
  if (commandHasToken(upper, "G21")) motionTimingState.unitScale = 1.0f;
  if (commandHasToken(upper, "G90")) motionTimingState.absolute = true;
  if (commandHasToken(upper, "G91")) motionTimingState.absolute = false;
  if (commandHasToken(upper, "G17")) motionTimingState.plane = "G17";
  if (commandHasToken(upper, "G18")) motionTimingState.plane = "G18";
  if (commandHasToken(upper, "G19")) motionTimingState.plane = "G19";
  if (commandHasToken(upper, "G0") || commandHasToken(upper, "G00")) motionTimingState.motionMode = "G0";
  if (commandHasToken(upper, "G1") || commandHasToken(upper, "G01")) motionTimingState.motionMode = "G1";
  if (commandHasToken(upper, "G2") || commandHasToken(upper, "G02")) motionTimingState.motionMode = "G2";
  if (commandHasToken(upper, "G3") || commandHasToken(upper, "G03")) motionTimingState.motionMode = "G3";

  float feedWord = 0.0f;
  if (extractGcodeWordValue(upper, 'F', feedWord) && feedWord > 0.0f) {
    motionTimingState.feedMmMin = feedWord * motionTimingState.unitScale;
  }

  if (commandHasToken(upper, "G28")) {
    motionTimingState.xValid = false;
    motionTimingState.yValid = false;
    motionTimingState.zValid = false;
    return estimate;
  }

  float xWord = 0.0f;
  float yWord = 0.0f;
  float zWord = 0.0f;
  float i = 0.0f, j = 0.0f, k = 0.0f, r = 0.0f;
  const bool hasX = extractGcodeWordValue(upper, 'X', xWord);
  const bool hasY = extractGcodeWordValue(upper, 'Y', yWord);
  const bool hasZ = extractGcodeWordValue(upper, 'Z', zWord);
  const bool hasI = extractGcodeWordValue(upper, 'I', i);
  const bool hasJ = extractGcodeWordValue(upper, 'J', j);
  const bool hasK = extractGcodeWordValue(upper, 'K', k);
  const bool hasR = extractGcodeWordValue(upper, 'R', r);
  const bool arcMode = motionTimingState.motionMode == "G2" || motionTimingState.motionMode == "G3";
  if (!hasX && !hasY && !hasZ && !(arcMode && (hasI || hasJ || hasK || hasR))) return estimate;
  estimate.motion = motionTimingState.motionMode == "G0" || motionTimingState.motionMode == "G1" ||
                    motionTimingState.motionMode == "G2" || motionTimingState.motionMode == "G3";
  if (!estimate.motion) return estimate;

  const float scale = motionTimingState.unitScale;
  const float startX = motionTimingState.x;
  const float startY = motionTimingState.y;
  const float startZ = motionTimingState.z;
  const bool startXValid = motionTimingState.xValid;
  const bool startYValid = motionTimingState.yValid;
  const bool startZValid = motionTimingState.zValid;
  auto target = [&](float start, bool valid, float word, bool present, bool &targetValid) {
    if (!present) {
      targetValid = valid;
      return start;
    }
    if (motionTimingState.absolute) {
      targetValid = true;
      return word * scale;
    }
    targetValid = valid;
    return valid ? start + word * scale : 0.0f;
  };
  bool targetXValid = false;
  bool targetYValid = false;
  bool targetZValid = false;
  const float endX = target(startX, startXValid, xWord, hasX, targetXValid);
  const float endY = target(startY, startYValid, yWord, hasY, targetYValid);
  const float endZ = target(startZ, startZValid, zWord, hasZ, targetZValid);

  bool neededStartsValid = (!hasX || startXValid) && (!hasY || startYValid) && (!hasZ || startZValid);
  if (arcMode && motionTimingState.plane == "G18") neededStartsValid = neededStartsValid && startXValid && startZValid;
  if (arcMode && motionTimingState.plane == "G19") neededStartsValid = neededStartsValid && startYValid && startZValid;
  if (arcMode && motionTimingState.plane == "G17") neededStartsValid = neededStartsValid && startXValid && startYValid;
  const bool machineCoordinateMove = commandHasToken(upper, "G53");
  if (neededStartsValid && !machineCoordinateMove) {
    const float dx = hasX ? endX - startX : 0.0f;
    const float dy = hasY ? endY - startY : 0.0f;
    const float dz = hasZ ? endZ - startZ : 0.0f;
    if (motionTimingState.motionMode == "G2" || motionTimingState.motionMode == "G3") {
      i *= scale; j *= scale; k *= scale; r *= scale;
      const bool clockwise = motionTimingState.motionMode == "G2";
      if (motionTimingState.plane == "G18") {
        estimate.distanceMm = estimatedArcDistance(startX, startZ, endX, endZ, i, k, hasI, hasK,
                                                   r, hasR, clockwise, dy);
      } else if (motionTimingState.plane == "G19") {
        estimate.distanceMm = estimatedArcDistance(startY, startZ, endY, endZ, j, k, hasJ, hasK,
                                                   r, hasR, clockwise, dx);
      } else {
        estimate.distanceMm = estimatedArcDistance(startX, startY, endX, endY, i, j, hasI, hasJ,
                                                   r, hasR, clockwise, dz);
      }
    } else {
      estimate.distanceMm = sqrtf(dx * dx + dy * dy + dz * dz);
    }
    const float overrideScale = max(0.1f, static_cast<float>(jobStatus.feedOverridePercent) / 100.0f);
    estimate.effectiveFeedMmMin = motionTimingState.feedMmMin * overrideScale;
    if (estimate.effectiveFeedMmMin > 0.0f && isfinite(estimate.distanceMm)) {
      const double duration = static_cast<double>(estimate.distanceMm) * 60000.0 /
                              static_cast<double>(estimate.effectiveFeedMmMin);
      estimate.durationMs = static_cast<uint32_t>(min(duration, static_cast<double>(UINT32_MAX)));
      estimate.durationKnown = true;
    }
  }

  if (hasX) { motionTimingState.x = endX; motionTimingState.xValid = targetXValid; }
  if (hasY) { motionTimingState.y = endY; motionTimingState.yValid = targetYValid; }
  if (hasZ) { motionTimingState.z = endZ; motionTimingState.zValid = targetZValid; }
  if (machineCoordinateMove) {
    motionTimingState.xValid = false;
    motionTimingState.yValid = false;
    motionTimingState.zValid = false;
  }
  return estimate;
}

uint32_t marlinHardAckTimeoutForCommand(const String &command, const MotionTimingEstimate &estimate,
                                        bool toolChangeSequence = false,
                                        uint32_t plannerWaitAllowanceMs = 0) {
  const uint32_t specialTimeout = marlinAckTimeoutForCommand(command, toolChangeSequence);
  if (specialTimeout != kMarlinCommandAckTimeoutMs) {
    return min(kMarlinMaxMotionHardAckTimeoutMs, specialTimeout * 2U);
  }
  if (!estimate.motion) return kMarlinDefaultHardAckTimeoutMs;
  if (!estimate.durationKnown) return kMarlinUnknownMotionHardAckTimeoutMs;
  const double calculated = static_cast<double>(plannerWaitAllowanceMs) +
                            static_cast<double>(estimate.durationMs) * kMotionAckDurationMultiplier +
                            static_cast<double>(kMotionAckOverheadMs);
  return static_cast<uint32_t>(max(static_cast<double>(kMarlinDefaultHardAckTimeoutMs),
                                   min(calculated, static_cast<double>(kMarlinMaxMotionHardAckTimeoutMs))));
}

void noteAcknowledgedPlannerTiming(const String &command, uint32_t estimatedDurationMs) {
  String upper = command;
  upper.toUpperCase();
  upper.trim();
  if (commandHasToken(upper, "M400")) {
    marlinPlannerDrainDeadlineMs = 0;
    marlinPlannerWaitAllowanceMs = 0;
    return;
  }
  const uint32_t now = millis();
  if (estimatedDurationMs > 0) {
    const uint32_t base = (marlinPlannerDrainDeadlineMs > now) ? marlinPlannerDrainDeadlineMs : now;
    const uint32_t cappedAdd = min(estimatedDurationMs, kMarlinMaxMotionHardAckTimeoutMs);
    marlinPlannerDrainDeadlineMs = base + cappedAdd;
  }
  marlinPlannerWaitAllowanceMs =
      (marlinPlannerDrainDeadlineMs > now)
          ? min(marlinPlannerDrainDeadlineMs - now, kMarlinMaxMotionHardAckTimeoutMs)
          : 0;
}

bool marlinAckWatchdogExpired(uint32_t startedAtMs, uint32_t livenessAtMs,
                              uint32_t inactivityTimeoutMs, uint32_t hardTimeoutMs) {
  const uint32_t now = millis();
  const bool knownLivenessExpired = livenessAtMs > 0 && now - livenessAtMs > inactivityTimeoutMs;
  return knownLivenessExpired || now - startedAtMs > hardTimeoutMs;
}

void clearPriorityCommands() {
  priorityCommandCount = 0;
  priorityCommandIndex = 0;
  priorityResponseBuffer = "";
  priorityCommandStartedAtMs = 0;
  priorityCommandLivenessAtMs = 0;
  priorityCommandAckTimeoutMs = kMarlinCommandAckTimeoutMs;
  priorityCommandHardTimeoutMs = kMarlinDefaultHardAckTimeoutMs;
  priorityCommandEstimatedDurationMs = 0;
  priorityCommandPlannerWaitMs = 0;
  jobStatus.priorityCommandInProgress = false;
}

bool appendPriorityCommand(const String &command) {
  if (priorityCommandCount >= kMaxPriorityCommands) {
    return false;
  }
  priorityCommands[priorityCommandCount++] = command;
  return true;
}

void queuePriorityCommands(const char *first, const char *second = nullptr) {
  clearPriorityCommands();
  appendPriorityCommand(first);
  if (second != nullptr) {
    appendPriorityCommand(second);
  }
  jobStatus.lastPriorityCommand = "";
  jobStatus.lastPriorityResponse = "";
  jobStatus.lastPriorityError = "";
}

void appendSafeOffPriorityCommands() {
  if (toolChangeSettings.safeOffCommands.length() == 0) return;
  const String &list = toolChangeSettings.safeOffCommands;
  int start = 0;
  while (start <= static_cast<int>(list.length())) {
    const int sep = list.indexOf(';', start);
    String tok = sep >= 0 ? list.substring(start, sep) : list.substring(start);
    tok.trim();
    if (tok.length() > 0) appendPriorityCommand(tok.c_str());
    if (sep < 0) break;
    start = sep + 1;
  }
}

void startNextPriorityCommand() {
  if (priorityCommandIndex >= priorityCommandCount) {
    jobStatus.priorityCommandInProgress = false;
    return;
  }

  const String &cmd = priorityCommands[priorityCommandIndex];
  ControllerCommandClass priorityClass = ControllerCommandClass::OrdinarySync;
  String upperCmd = cmd;
  upperCmd.toUpperCase();
  upperCmd.trim();

  if (upperCmd == "M410" || upperCmd == "M5" || isConfiguredSafeOffCommand(upperCmd)) {
    priorityClass = ControllerCommandClass::SafetyStop;
  } else if (jobIsActive() || jobStatus.state == JobRunnerState::Resuming || jobStatus.state == JobRunnerState::Pausing) {
    priorityClass = ControllerCommandClass::ManagedJobStream;
  }

  const MotionTimingEstimate timing = estimateAndApplyMotionTiming(cmd);
  if (jobStatus.toolChangePending && jobStatus.toolChangeHandling == "park" &&
      cmd.startsWith("G53 G0") && jobStatus.toolChangePhase != "PARKING_FOR_TOOL_CHANGE") {
    jobStatus.toolChangePhase = "PARKING_FOR_TOOL_CHANGE";
    if (!persistToolChangeTransition()) {
      setJobError("could not persist tool-change parking state");
      return;
    }
  }

  String writeErr;
  if (!writeControllerLine(cmd, priorityClass, true, writeErr)) {
    logJobEvent("priority command rejected: " + cmd + " error: " + writeErr);
    if (jobIsActive()) {
      setJobCommunicationLost(writeErr);
    }
    jobStatus.priorityCommandInProgress = false;
    return;
  }

  jobStatus.lastPriorityCommand = cmd;
  if (isFeedOverrideCommand(cmd)) {
    jobStatus.lastFeedOverrideCommand = cmd;
    jobStatus.lastFeedOverrideResponse = "";
    jobStatus.lastFeedOverrideError = "";
  }
  jobStatus.priorityCommandInProgress = true;
  priorityResponseBuffer = "";
  priorityCommandStartedAtMs = millis();
  priorityCommandLivenessAtMs = 0;
  priorityCommandAckTimeoutMs = marlinAckTimeoutForCommand(cmd, jobStatus.toolChangePending);
  priorityCommandPlannerWaitMs = marlinPlannerWaitAllowanceMs;
  priorityCommandHardTimeoutMs = marlinHardAckTimeoutForCommand(
      cmd, timing, jobStatus.toolChangePending, priorityCommandPlannerWaitMs);
  priorityCommandEstimatedDurationMs = timing.durationKnown ? timing.durationMs : 0;
  logJobEvent("priority: " + cmd + " estimatedMs=" + String(priorityCommandEstimatedDurationMs) +
              " plannerWaitMs=" + String(priorityCommandPlannerWaitMs) +
              " hardTimeoutMs=" + String(priorityCommandHardTimeoutMs));
}

void invalidateMachineFrame(FrameInvalidationScope scope, FrameInvalidationReason reason) {
  // A frame-trust change invalidates any outstanding start grant (F-5): the
  // grant is bound to the homing/work-zero identity the frame carried.
  clearJobStartGrant();
  const uint32_t invalidatedRevision = machineFrame.revision + 1;
  if (scope == FrameInvalidationScope::Full) {
    // A quickstop interrupts motion mid-segment regardless of which entry point fired,
    // so the homing reference is dropped wholesale: this is the documented post-quickstop
    // policy (Home All re-establishes trust; absoluteFromHome/homed drop is by design).
    machineFrame = MachineFrameState();
    machineFrame.revision = invalidatedRevision;
  } else {
    // Baseline loss keeps the homing reference and epoch untouched.
    machineFrame.machineValid = false;
    machineFrame.workZeroValid = false;
  }
  machineFrame.updatedAtMs = millis();
  marlinPosition = PositionTelemetry();
  touchPositionStatus();
  static const char *const kFrameInvalidationReasonLabels[] = {
      "job-quickstop", "jog-quickstop", "paused-manual-interruption",
      "machine-operation-failure", "controller-reset", "boot-interrupted-job", "jog-unconfirmed",
  };
  lastFrameInvalidationReason = kFrameInvalidationReasonLabels[static_cast<uint8_t>(reason)];
  controllerResetFlag = (reason == FrameInvalidationReason::ControllerReset ||
                         reason == FrameInvalidationReason::BootInterruptedJob);
  logJobEvent(String("machine frame invalidated: scope=") +
              (scope == FrameInvalidationScope::Full ? "full" : "baseline") +
              " reason=" + kFrameInvalidationReasonLabels[static_cast<uint8_t>(reason)]);
}

void resetJobSubstates(JobSubstateResetScope scope) {
  jobStatus.pauseRequested = false;
  jobStatus.stopRequested = scope == JobSubstateResetScope::StopInitiated;
  jobStatus.directResumeValid = false;
  jobStatus.pauseRealtimeHold = false;
  jobStatus.pauseMode = "none";
  jobStatus.toolChangePending = false;
  jobStatus.toolChangeReady = false;
  jobStatus.toolChangeZZeroCompleted = false;
  jobStatus.toolChangeParked = false;
  jobStatus.toolChangeToolConfirmed = false;
  jobStatus.toolChangeRouterReadyConfirmed = false;
  jobStatus.toolChangePhase = "NONE";
}

void startGrblStopPrioritySequence() {
  stopLaserBeamForSafety("stop");
  String writeErr;
  writeControllerRealtimeByte(0x18, ControllerCommandClass::SafetyStop, 0, true, writeErr);
  queuePriorityCommands("M5");
  appendSafeOffPriorityCommands();
  drainMarlinInput();
  startNextPriorityCommand();
}

void startImmediateStopPrioritySequence() {
  stopLaserBeamForSafety("stop");
  // Stop owns the UART immediately: discard any buffered response and replace lower-priority
  // controls (including M220 or a boundary-pause M400) before writing M410 here.
  queuePriorityCommands("M410", "M5");
  appendSafeOffPriorityCommands();
  drainMarlinInput();
  startNextPriorityCommand();
}

// Homing emergency stop (field failure 2026-09-15, session 0F4DC42C): an
// M410 injected while the G28 homing sequence is in flight wedges this
// Marlin build - the homing routine stops observing the serial queue, so no
// ok and no further command ever completes. Operator requirement: physical
// motion stops FIRST, preserving the Marlin session is secondary. M112 alone
// goes out first on the wire: the emergency parser injects it instantly,
// Marlin kills (steppers and outputs disabled; a belt-suspended gantry may
// drop), and the controller stays killed until M999 or a power cycle.
void startHomingEmergencyStopSequence() {
  stopLaserBeamForSafety("emergency stop");
  controllerKilledByEmergencyStop = true;
  queuePriorityCommands("M112");
  drainMarlinInput();
  startNextPriorityCommand();
}

uint32_t priorityAckTimeoutMs() {
  return priorityCommandAckTimeoutMs;
}

void finishPrioritySequence() {
  clearPriorityCommands();
  if (jobStatus.state == JobRunnerState::Preparing) {
    if (machineProfile.capAutoreportPos) marlinAutoreportSeconds = 1;
    jobStatus.state = JobRunnerState::Running;
    logJobEvent("start preamble complete: " + jobStatus.gcodePath);
    // The WS job.start command completes when the job actually reaches RUNNING.
    completeJobStartCommand(true, "OK", "start preamble complete; job is RUNNING");
  } else if (jobStatus.state == JobRunnerState::Pausing) {
    if (jobStatus.toolChangePending && jobStatus.toolChangeHandling == "park" &&
        !jobStatus.toolChangeReturnPositionCaptured) {
      setJobError("Tool-change position was not captured before parking; automatic resume is blocked");
      return;
    }
    if (jobFile) {
      jobFile.close();
    }
    jobWaitingForOk = false;
    jobResponseBuffer = "";
    jobStatus.pauseRequested = false;
    jobStatus.pausedAtMs = millis();
    if (jobStatus.toolChangePending) {
      jobStatus.state = JobRunnerState::Paused;
      jobStatus.toolChangeReady = true;
      jobStatus.toolChangeParked = jobStatus.toolChangeHandling == "park";
      jobStatus.toolChangePhase = "WAITING_FOR_TOOL";
      const String toolLabel = jobStatus.toolChangeToolNumber >= 0
                                   ? "T" + String(jobStatus.toolChangeToolNumber)
                                   : "the requested tool";
      jobStatus.streamingPausedReason = "M6 tool change: install " + toolLabel +
                                        ", set Z zero, then confirm the change.";
      logJobEvent("tool change ready: " + toolLabel + " line=" + String(jobStatus.toolChangeLine));
      if (!persistToolChangeTransition()) {
        setJobError("could not persist ready tool-change state");
        return;
      }
    } else {
      jobStatus.state = JobRunnerState::PausedIntact;
      jobStatus.directResumeValid = true;
      jobStatus.streamingPausedReason =
          "Motion held — cutter remains running. Direct Resume is valid until any manual movement.";
      logJobEvent("paused: " + jobStatus.gcodePath);
    }
  } else if (jobStatus.state == JobRunnerState::Stopping) {
    if (jobFile) {
      jobFile.close();
    }
    jobWaitingForOk = false;
    jobResponseBuffer = "";
    const bool recoveryInterruption =
        jobStatus.pauseInterruptedForManualMotion && jobStatus.startMode != "validated_test_motion";
    jobStatus.state = recoveryInterruption
                          ? JobRunnerState::RecoveryRequired
                          : JobRunnerState::Stopped;
    resetJobSubstates(JobSubstateResetScope::Terminal);
    jobStatus.streamingPausedReason =
        jobStatus.stopDuringHomingLeg
            ? "Homing interrupted by Stop. Home All is required before further motion."
            : recoveryInterruption
                ? "Manual movement invalidated direct Resume. Review Recovery before continuing."
                : "Stopped now with M410 quickstop. Home All and verify recovery before further motion.";
    jobStatus.stopDuringHomingLeg = false;
    if (recoveryInterruption) {
      setPersistentActiveJobMarker(false);
    }
    resetFeedOverrideAfterJobIfNeeded();
    logJobEvent("stopped: " + jobStatus.gcodePath);
  }
  touchJobStatus();
}

void processPriorityCommands() {
  if (priorityCommandCount == 0) {
    return;
  }

  String receivedChunk;
  while (Serial.available() > 0) {
    const char c = static_cast<char>(Serial.read());
    priorityResponseBuffer += c;
    receivedChunk += c;
  }
  if (responseContainsToken(receivedChunk, "busy:")) {
    priorityCommandLivenessAtMs = millis();
  }

  if (!jobStatus.priorityCommandInProgress) {
    startNextPriorityCommand();
    touchJobStatus();
    return;
  }

  if (responseContainsToken(priorityResponseBuffer, "Error:")) {
    addMarlinLog("rx", true, priorityResponseBuffer);
    jobStatus.lastPriorityResponse = priorityResponseBuffer;
    jobStatus.lastPriorityError = "Marlin reported Error for priority command";
    const bool startPreparation = jobStatus.state == JobRunnerState::Preparing;
    noteFeedOverrideResult(jobStatus.lastPriorityCommand, priorityResponseBuffer, jobStatus.lastPriorityError);
    clearPriorityCommands();
    if (jobStatus.state == JobRunnerState::Preparing || jobStatus.state == JobRunnerState::Pausing ||
        jobStatus.state == JobRunnerState::Stopping) {
      jobStatus.state = JobRunnerState::Error;
      jobStatus.lastError = jobStatus.lastPriorityError;
      if (jobFile) jobFile.close();
      if (startPreparation) {
        completeJobStartCommand(false, "EXECUTION_FAILED",
                                "start preamble failed: " + jobStatus.lastPriorityError);
      }
    }
    touchJobStatus();
    logJobEvent("priority error: " + jobStatus.lastPriorityError);
    return;
  }

  if (!responseContainsToken(priorityResponseBuffer, "ok")) {
    if (marlinAckWatchdogExpired(priorityCommandStartedAtMs, priorityCommandLivenessAtMs,
                                 priorityAckTimeoutMs(), priorityCommandHardTimeoutMs)) {
      jobStatus.lastPriorityResponse = priorityResponseBuffer;
      jobStatus.lastPriorityError = "Priority command acknowledgement timed out";
      addMarlinLog("rx", true, priorityResponseBuffer.length() > 0 ? priorityResponseBuffer : "timeout", "error");
      noteFeedOverrideResult(jobStatus.lastPriorityCommand, priorityResponseBuffer, jobStatus.lastPriorityError);
      setJobCommunicationLost("Marlin acknowledgement timed out for priority command: " +
                              jobStatus.lastPriorityCommand);
      if (controllerKilledByEmergencyStop && jobStatus.lastPriorityCommand == "M112") {
        jobStatus.stopWarning =
            "EMERGENCY STOP. Controller killed. Restart required: power-cycle the printer, then Home All.";
        jobStatus.streamingPausedReason = jobStatus.stopWarning;
        jobStatus.lastError = jobStatus.stopWarning;
        touchJobStatus();
      }
    }
    return;
  }

  jobStatus.lastPriorityResponse = priorityResponseBuffer;
  addMarlinLog("rx", true, priorityResponseBuffer);
  updatePositionFromMarlinResponse(priorityResponseBuffer);
  if (jobStatus.toolChangePending && jobStatus.toolChangeHandling == "park" &&
      jobStatus.lastPriorityCommand == "M114" && marlinPosition.valid &&
      !jobStatus.toolChangeReturnPositionCaptured) {
    jobStatus.toolChangeReturnPositionCaptured = true;
    jobStatus.toolChangeReturnWorkX = marlinPosition.x;
    jobStatus.toolChangeReturnWorkY = marlinPosition.y;
    jobStatus.toolChangeReturnWorkZ = marlinPosition.z;
  }
  noteFeedOverrideResult(jobStatus.lastPriorityCommand, priorityResponseBuffer);
  noteAcknowledgedPlannerTiming(jobStatus.lastPriorityCommand, priorityCommandEstimatedDurationMs);
  priorityCommandIndex += 1;
  jobStatus.priorityCommandInProgress = false;
  priorityResponseBuffer = "";
  priorityCommandStartedAtMs = 0;
  priorityCommandLivenessAtMs = 0;
  priorityCommandHardTimeoutMs = kMarlinDefaultHardAckTimeoutMs;
  priorityCommandEstimatedDurationMs = 0;
  priorityCommandPlannerWaitMs = 0;

  if (priorityCommandIndex >= priorityCommandCount) {
    finishPrioritySequence();
  } else {
    startNextPriorityCommand();
  }
  touchJobStatus();
}

void sendJogCommand(const String &cmd) {
  jogStatus.lastCommand = cmd;
  executeSynchronousCommand(cmd, 80, ControllerCommandClass::OrdinarySync, true);
  touchJogStatus();
}

String sendJogCommandForResponse(const String &cmd, uint32_t timeoutMs) {
  jogStatus.lastCommand = cmd;
  const MarlinCommandResult res = executeSynchronousCommand(cmd, timeoutMs, ControllerCommandClass::OrdinarySync, true);
  touchJogStatus();
  return res.response;
}

bool parseAxisFromM114(const String &response, char axis, float &value) {
  String key;
  key += axis;
  key += ":";
  const int index = response.indexOf(key);
  if (index < 0) {
    return false;
  }

  int start = index + key.length();
  while (start < response.length() && response[start] == ' ') {
    ++start;
  }

  String number;
  while (start < response.length()) {
    const char c = response[start];
    if ((c >= '0' && c <= '9') || c == '-' || c == '+' || c == '.') {
      number += c;
      ++start;
    } else {
      break;
    }
  }

  if (number.length() == 0) {
    return false;
  }

  value = number.toFloat();
  return true;
}

bool parseAxisAfter(const String &response, int offset, char axis, float &value) {
  String key;
  key += axis;
  key += ":";
  const int index = response.indexOf(key, offset);
  if (index < 0) return false;
  int start = index + key.length();
  while (start < response.length() && response[start] == ' ') ++start;
  String number;
  while (start < response.length()) {
    const char c = response[start];
    if ((c >= '0' && c <= '9') || c == '-' || c == '+' || c == '.') {
      number += c;
      ++start;
    } else {
      break;
    }
  }
  if (number.length() == 0) return false;
  value = number.toFloat();
  return true;
}

bool parseM114Counts(const String &response, int32_t &x, int32_t &y, int32_t &z) {
  const int countOffset = response.lastIndexOf("Count X:");
  if (countOffset < 0) return false;
  float parsedX = 0;
  float parsedY = 0;
  float parsedZ = 0;
  if (!parseAxisAfter(response, countOffset + 6, 'X', parsedX) ||
      !parseAxisAfter(response, countOffset + 6, 'Y', parsedY) ||
      !parseAxisAfter(response, countOffset + 6, 'Z', parsedZ)) return false;
  x = static_cast<int32_t>(lroundf(parsedX));
  y = static_cast<int32_t>(lroundf(parsedY));
  z = static_cast<int32_t>(lroundf(parsedZ));
  return true;
}

bool parseWordAfter(const String &response, int offset, char letter, float &value) {
  int index = offset;
  while (index < response.length()) {
    index = response.indexOf(letter, index);
    if (index < 0) return false;
    if (index == 0 || response[index - 1] == ' ' || response[index - 1] == '\t') break;
    ++index;
  }
  int start = index + 1;
  String number;
  while (start < response.length()) {
    const char c = response[start];
    if ((c >= '0' && c <= '9') || c == '-' || c == '+' || c == '.') {
      number += c;
      ++start;
    } else {
      break;
    }
  }
  if (number.length() == 0) return false;
  value = number.toFloat();
  return true;
}

bool parseM92Steps(const String &response, float &x, float &y, float &z) {
  const int m92Offset = response.indexOf("M92");
  if (m92Offset < 0) return false;
  return parseWordAfter(response, m92Offset, 'X', x) &&
         parseWordAfter(response, m92Offset, 'Y', y) &&
         parseWordAfter(response, m92Offset, 'Z', z) && x > 0 && y > 0 && z > 0;
}

void updatePositionFromMarlinResponse(const String &response) {
  if (controllerConfigState.activeType == ControllerType::Grbl) {
    if (responseIndicatesGrblReset(response.c_str()) &&
        (machineFrame.machineValid || machineFrame.workZeroValid)) {
      invalidateMachineFrame(FrameInvalidationScope::Full, FrameInvalidationReason::ControllerReset);
      stageTelemetryUpdates();
      return;
    }
    ControllerStatusReport report;
    if (activeControllerAdapter().parseStatus(response.c_str(), report, &controllerConfigState.lastWco)) {
      if (report.position.hasWco) {
        controllerConfigState.lastWco = report.position;
      }
      controllerConfigState.motionState = report.motionState;
      controllerConfigState.commandAcknowledged = report.commandAcknowledged;
      controllerConfigState.motionComplete = report.motionComplete;
      if (report.position.valid && report.position.hasWork) {
        syncMotionTimingPosition(report.position.workX, report.position.workY, report.position.workZ);
        marlinPosition.valid = true;
        marlinPosition.x = report.position.workX;
        marlinPosition.y = report.position.workY;
        marlinPosition.z = report.position.workZ;
        if (report.position.hasMachine) {
          machineFrame.machineValid = true;
          machineFrame.machineX = report.position.machineX;
          machineFrame.machineY = report.position.machineY;
          machineFrame.machineZ = report.position.machineZ;
        }
        if (report.position.hasWco) {
          machineFrame.workZeroValid = true;
          machineFrame.workZeroMachineX = report.position.wcoX;
          machineFrame.workZeroMachineY = report.position.wcoY;
          machineFrame.workZeroMachineZ = report.position.wcoZ;
        }
        machineFrame.updatedAtMs = millis();
        ++machineFrame.revision;
        touchPositionStatus();
      }
      stageTelemetryUpdates();
      return;
    }
  }

  float x = 0;
  float y = 0;
  float z = 0;
  if (!parseAxisFromM114(response, 'X', x) || !parseAxisFromM114(response, 'Y', y) ||
      !parseAxisFromM114(response, 'Z', z)) {
    return;
  }
  syncMotionTimingPosition(x, y, z);
  const bool workChanged = !marlinPosition.valid || fabs(marlinPosition.x - x) > 0.0005f ||
      fabs(marlinPosition.y - y) > 0.0005f || fabs(marlinPosition.z - z) > 0.0005f;
  int32_t countX = 0;
  int32_t countY = 0;
  int32_t countZ = 0;
  const bool countsAvailable = machineFrame.absoluteFromHome &&
      parseM114Counts(response, countX, countY, countZ);
  const bool countsChanged = countsAvailable && (!machineFrame.machineValid || countX != machineFrame.countX ||
      countY != machineFrame.countY || countZ != machineFrame.countZ);
  if (workChanged || countsChanged) {
    marlinPosition.valid = true;
    marlinPosition.x = x;
    marlinPosition.y = y;
    marlinPosition.z = z;
    if (countsAvailable) {
      machineFrame.countX = countX;
      machineFrame.countY = countY;
      machineFrame.countZ = countZ;
      machineFrame.machineValid = true;
      machineFrame.machineX = machineProfile.fullXMin +
          static_cast<float>(countX - machineFrame.homeCountX) / machineFrame.stepsX;
      machineFrame.machineY = machineProfile.fullYMin +
          static_cast<float>(countY - machineFrame.homeCountY) / machineFrame.stepsY;
      machineFrame.machineZ = machineProfile.fullZMax +
          static_cast<float>(countZ - machineFrame.homeCountZ) / machineFrame.stepsZ;
    } else if (machineFrame.workZeroValid && !machineFrame.manualWorkFrameValid) {
      machineFrame.machineValid = true;
      machineFrame.machineX = machineFrame.workZeroMachineX + x;
      machineFrame.machineY = machineFrame.workZeroMachineY + y;
      machineFrame.machineZ = machineFrame.workZeroMachineZ + z;
    }
    machineFrame.updatedAtMs = millis();
    ++machineFrame.revision;
    touchPositionStatus();
  }
}

String machineFrameJson() {
  String json = "{\"x\":" + String(marlinPosition.x, 3) +
                ",\"y\":" + String(marlinPosition.y, 3) +
                ",\"z\":" + String(marlinPosition.z, 3);
  json += ",\"positionValid\":" + String(marlinPosition.valid ? "true" : "false");
  json += ",\"workZeroValid\":" + String(machineFrame.workZeroValid ? "true" : "false");
  json += ",\"zeroRevision\":" + String(machineFrame.zeroRevision);
  json += ",\"work\":{\"x\":" + String(marlinPosition.x, 3) +
          ",\"y\":" + String(marlinPosition.y, 3) +
          ",\"z\":" + String(marlinPosition.z, 3) + "}";
  if (machineFrame.machineValid) {
    json += ",\"machine\":{\"x\":" + String(machineFrame.machineX, 3) +
            ",\"y\":" + String(machineFrame.machineY, 3) +
            ",\"z\":" + String(machineFrame.machineZ, 3) + "}";
  } else {
    json += ",\"machine\":null";
  }
  if (machineFrame.workZeroValid && machineFrame.absoluteFromHome) {
    json += ",\"workZeroMachine\":{\"x\":" + String(machineFrame.workZeroMachineX, 3) +
            ",\"y\":" + String(machineFrame.workZeroMachineY, 3) +
            ",\"z\":" + String(machineFrame.workZeroMachineZ, 3) + "}";
  } else {
    json += ",\"workZeroMachine\":null";
  }
  json += ",\"homedAxes\":{\"x\":" + String(machineFrame.homedX ? "true" : "false") +
          ",\"y\":" + String(machineFrame.homedY ? "true" : "false") +
          ",\"z\":" + String(machineFrame.homedZ ? "true" : "false") + "}";
  json += ",\"homingEpoch\":" + String(machineFrame.homingEpoch);
  json += ",\"homingSessionId\":\"" + jsonEscape(machineFrame.homingSessionId) + "\"";
  json += ",\"bootSessionId\":\"" + jsonEscape(bootSessionId) + "\"";
  json += ",\"absoluteFromHome\":" + String(machineFrame.absoluteFromHome ? "true" : "false");
  json += ",\"manualWorkFrameValid\":" + String(machineFrame.manualWorkFrameValid ? "true" : "false");
  json += ",\"frameMode\":\"";
  if (machineFrame.absoluteFromHome && machineFrame.homedX && machineFrame.homedY && machineFrame.homedZ) {
    json += "homed";
  } else if (machineFrame.manualWorkFrameValid) {
    json += "manual-unhomed";
  } else {
    json += "untrusted";
  }
  json += "\"";
  if (machineFrame.absoluteFromHome) {
    json += ",\"homeReference\":{\"counts\":{\"x\":" + String(machineFrame.homeCountX) +
            ",\"y\":" + String(machineFrame.homeCountY) + ",\"z\":" + String(machineFrame.homeCountZ) + "}";
    json += ",\"stepsPerMm\":{\"x\":" + String(machineFrame.stepsX, 6) +
            ",\"y\":" + String(machineFrame.stepsY, 6) + ",\"z\":" + String(machineFrame.stepsZ, 6) + "}}";
  } else {
    json += ",\"homeReference\":null";
  }
  json += ",\"revision\":" + String(machineFrame.revision);
  json += ",\"updatedAtMs\":" + String(machineFrame.updatedAtMs);
  json += ",\"trusted\":" + String(machineFrame.machineValid && machineFrame.absoluteFromHome &&
      machineFrame.homedX && machineFrame.homedY && machineFrame.homedZ ? "true" : "false");
  float safeZMinimum = 0.0f;
  float safeZMaximum = 0.0f;
  bool safeZMappedToMachine = false;
  safeWorkZRange(safeZMinimum, safeZMaximum, safeZMappedToMachine);
  const float safeZLiftMinimum = marlinPosition.valid && marlinPosition.z > safeZMinimum
                                    ? marlinPosition.z
                                    : safeZMinimum;
  json += ",\"safeZ\":{\"workMin\":" + String(safeZMinimum, 3) +
          ",\"workMax\":" + String(safeZMaximum, 3) +
          ",\"liftMin\":" + String(safeZLiftMinimum, 3) +
          ",\"machineMin\":" + String(machineZMin(), 3) +
          ",\"machineMax\":" + String(machineZMax(), 3) +
          ",\"mappedToMachine\":" + String(safeZMappedToMachine ? "true" : "false") +
          ",\"toolLengthReference\":\"active-work-zero\"";
  json += ",\"toolChangeParkMachineZ\":" + String(toolChangeSettings.parkMachineZ, 3) + "}";
  json += ",\"activeWcs\":\"";
  json += wcsSlotToCStr(activeWcsSlot);
  json += "\",\"coordinateMethod\":\"";
  json += workOffsetMethodToCStr(lastWorkOffsetMethod);
  json += "\",\"controllerResetDetected\":";
  json += controllerResetFlag ? "true" : "false";
  json += ",\"invalidationReason\":\"";
  json += jsonEscape(lastFrameInvalidationReason);
  json += "\"}";
  return json;
}

bool applyMarlinAutoreportInterval(uint8_t seconds) {
  if (!machineProfile.capAutoreportPos) return false;
  String response;
  if (!sendMarlinControlCommand("M154 S" + String(seconds), response)) return false;
  marlinAutoreportSeconds = seconds;
  return true;
}

uint8_t desiredMarlinAutoreportInterval() {
  if (!machineProfile.capAutoreportPos || !telemetryHasClient()) return 0;
  return (jobIsActive() || jogIsActive()) ? 1 : 2;
}

void processMarlinAutoreportControl() {
  const uint8_t desired = desiredMarlinAutoreportInterval();
  if (desired == marlinAutoreportSeconds) return;
  if (jobIsActive() || jobWaitingForOk || priorityCommandCount > 0 || jogIsActive() ||
      machineDiscoveryState != MachineDiscoveryState::Idle || otaActive || machineOperationActive()) return;
  applyMarlinAutoreportInterval(desired);
}

void processIdleMarlinAutoreport() {
  if (jobIsActive() || jobWaitingForOk || priorityCommandCount > 0 || jogIsActive() ||
      machineDiscoveryState != MachineDiscoveryState::Idle || machineOperationActive()) return;
  while (Serial.available() > 0) {
    const char c = static_cast<char>(Serial.read());
    if (c == '\n') {
      updatePositionFromMarlinResponse(marlinAsyncLine);
      marlinAsyncLine = "";
    } else if (c != '\r' && marlinAsyncLine.length() < 256) {
      marlinAsyncLine += c;
    }
  }
}

bool captureJogOriginalZ() {
  const String waitResponse = sendJogCommandForResponse("M400", 120000);
  if (!responseContainsToken(waitResponse, "ok") || responseContainsToken(waitResponse, "Error:")) {
    jogStatus.originalZCaptured = false;
    jogStatus.lastError = "Marlin did not finish motion before capturing jog Z";
    return false;
  }
  const String response = sendJogCommandForResponse("M114", 300);
  jogStatus.lastM114 = response;
  float z = 0.0f;
  if (!parseAxisFromM114(response, 'Z', z)) {
    jogStatus.originalZCaptured = false;
    jogStatus.lastError = "could not read current Z from M114 before safe jog";
    return false;
  }

  jogStatus.originalZ = z;
  jogStatus.originalZCaptured = true;
  return true;
}

bool captureJogSafeLiftWorkZ() {
  const String waitResponse = sendJogCommandForResponse("M400", 120000);
  if (!responseContainsToken(waitResponse, "ok") || responseContainsToken(waitResponse, "Error:")) {
    jogStatus.safeLiftWorkZCaptured = false;
    jogStatus.commandedPositionCaptured = false;
    jogStatus.lastError = "Marlin did not finish the Safe Z lift";
    return false;
  }
  const String response = sendJogCommandForResponse("M114", 300);
  jogStatus.lastM114 = response;
  float x = 0.0f;
  float y = 0.0f;
  float z = 0.0f;
  if (!parseAxisFromM114(response, 'X', x) || !parseAxisFromM114(response, 'Y', y) ||
      !parseAxisFromM114(response, 'Z', z)) {
    jogStatus.safeLiftWorkZCaptured = false;
    jogStatus.commandedPositionCaptured = false;
    jogStatus.lastError = "could not verify Safe Z work position with M114";
    return false;
  }

  jogStatus.safeLiftWorkZ = z;
  jogStatus.safeLiftWorkZCaptured = true;
  jogStatus.commandedWorkX = x;
  jogStatus.commandedWorkY = y;
  jogStatus.commandedWorkZ = z;
  jogStatus.commandedPositionCaptured = true;
  return true;
}

bool captureJogCommandedWorkPosition() {
  const String waitResponse = sendJogCommandForResponse("M400", 120000);
  if (!responseContainsToken(waitResponse, "ok") || responseContainsToken(waitResponse, "Error:")) {
    jogStatus.commandedPositionCaptured = false;
    jogStatus.lastError = "Marlin did not finish motion before starting absolute jog";
    return false;
  }
  const String response = sendJogCommandForResponse("M114", 300);
  jogStatus.lastM114 = response;
  float x = 0.0f;
  float y = 0.0f;
  float z = 0.0f;
  if (!parseAxisFromM114(response, 'X', x) || !parseAxisFromM114(response, 'Y', y) ||
      !parseAxisFromM114(response, 'Z', z)) {
    jogStatus.commandedPositionCaptured = false;
    jogStatus.lastError = "could not capture absolute jog position with M114";
    return false;
  }

  jogStatus.commandedWorkX = x;
  jogStatus.commandedWorkY = y;
  jogStatus.commandedWorkZ = z;
  jogStatus.commandedPositionCaptured = true;
  return true;
}

void offerJogZRestore() {
  if (!jogStatus.safeJog || !jogStatus.zLiftedForJog ||
      !jogStatus.originalZCaptured || !jogStatus.safeLiftWorkZCaptured || jogStatus.zChangedDuringJog) {
    return;
  }

  jogStatus.zRestoreAvailable = true;
  touchJogStatus();
}

void updateJogMotionHorizon(uint32_t now) {
  if (jogStatus.lastHorizonUpdateMs == 0) {
    jogStatus.lastHorizonUpdateMs = now;
    return;
  }
  const uint32_t elapsed = now - jogStatus.lastHorizonUpdateMs;
  jogStatus.lastHorizonUpdateMs = now;
  jogStatus.queuedMotionHorizonMs = elapsed >= jogStatus.queuedMotionHorizonMs
                                          ? 0
                                          : jogStatus.queuedMotionHorizonMs - elapsed;
}

void finishGracefulJogStop() {
  jogStatus.pendingMoveAcks = 0;
  jogStatus.responseLine = "";
  jogStatus.queuedMotionHorizonMs = 0;
  jogStatus.lastHorizonUpdateMs = 0;
  jogStatus.state = JogState::Idle;
  logJobEvent("jog stop confirmed: M400 complete; fresh M114 position received");
  offerJogZRestore();
  touchJogStatus();
}

void stopJogInternal(bool emergencyStop) {
  if (!emergencyStop && (!jogIsActive() || jogStatus.state == JogState::Stopping)) {
    return;
  }

  jogStatus.state = JogState::Stopping;
  jogStatus.x = 0;
  jogStatus.y = 0;
  jogStatus.z = 0;
  jogStatus.speed = 0;
  jogStatus.appliedX = 0;
  jogStatus.appliedY = 0;
  jogStatus.appliedZ = 0;
  jogStatus.appliedSpeed = 0;
  if (emergencyStop) {
    sendJogCommand("M410");
    sendJogCommand("M5");
    sendJogCommand("G90");
    float sx = marlinPosition.valid ? marlinPosition.x : NAN;
    float sy = marlinPosition.valid ? marlinPosition.y : NAN;
    float sz = marlinPosition.valid ? marlinPosition.z : NAN;
    const String m114 = sendJogCommandForResponse("M114", 250);
    float px = NAN, py = NAN, pz = NAN;
    if (parseAxisFromM114(m114, 'X', px) &&
        parseAxisFromM114(m114, 'Y', py) &&
        parseAxisFromM114(m114, 'Z', pz)) {
      sx = px;
      sy = py;
      sz = pz;
    }
    invalidateMachineFrame(FrameInvalidationScope::Full, FrameInvalidationReason::JogQuickstop);
    jogStatus.commandedPositionCaptured = false;
    jogStatus.pendingMoveAcks = 0;
    jogStatus.responseLine = "";
    jogStatus.queuedMotionHorizonMs = 0;
    jogStatus.lastHorizonUpdateMs = 0;
    jogStatus.zRestoreAvailable = false;
    jogStatus.state = JogState::Idle;
    touchJogStatus();
    broadcastMoveEndEvent("stopped", "stop", sx, sy, sz);
    return;
  }

  // Normal pointer release: stop adding absolute targets and let the short
  // planner horizon drain naturally. Confirm M400/M114 before releasing UART.
  jogStatus.drain.begin(millis());
  logJobEvent("jog draining: pending=" + String(jogStatus.pendingMoveAcks) +
              " lastTx=" + jogStatus.lastCommand +
              " txAgeMs=" + String(millis() - jogStatus.lastMoveSentAtMs));
  touchJogStatus();
}

void setJogError(const String &message) {
  jogStatus.lastError = message;
  jogStatus.state = JogState::Error;
  jogStatus.commandedPositionCaptured = false;
  jogStatus.x = 0;
  jogStatus.y = 0;
  jogStatus.z = 0;
  jogStatus.speed = 0;
  logJobEvent("jog error: " + message);
  touchJogStatus();
}

void failJogCompletion(const String &message) {
  // No M410 on an automatic timeout: stop feeding moves and leave the finite
  // queue to decelerate normally. Do not report Idle/trusted position without proof.
  logJobEvent("jog completion unconfirmed: phase=" + String(static_cast<int>(jogStatus.drain.phase)) +
              " pending=" + String(jogStatus.pendingMoveAcks) +
              " tx=" + jogStatus.lastCommand +
              " rxAgeMs=" + String(millis() - jogStatus.lastResponseAtMs) +
              " rx=" + jogStatus.lastResponseLine);
  String error;
  writeControllerLine("M5", ControllerCommandClass::SafetyStop, true, error);
  markControllerUnresponsive(jogStatus.lastCommand, message);
  invalidateMachineFrame(FrameInvalidationScope::Full, FrameInvalidationReason::JogUnconfirmed);
  jogStatus.zRestoreAvailable = false;
  jogStatus.drain.phase = JogDrain::Phase::Failed;
  setJogError(message);
}

bool prepareSafeJogLift() {
  if (!jogStatus.safeJog) {
    jogStatus.zLiftedForJog = false;
    return true;
  }

  if (!isfinite(jogStatus.safeLiftZ) || jogStatus.safeLiftZ < machineZMin() ||
      jogStatus.safeLiftZ > machineZMax() || jogStatus.zFeedMax <= 0) {
    setJogError("invalid safe jog settings");
    return false;
  }

  if (!jogStatus.originalZCaptured && !captureJogOriginalZ()) {
    setJogError(jogStatus.lastError);
    return false;
  }

  jogStatus.state = JogState::PreparingSafeZ;
  sendJogCommand("M5");
  sendJogCommand("G90");
  const String liftResponse = sendJogCommandForResponse(
      "G53 G0 Z" + String(jogStatus.safeLiftZ, 3) + " F" + String(jogStatus.zFeedMax, 0), 300);
  if (responseContainsToken(liftResponse, "Error:") || responseContainsToken(liftResponse, "Unknown command")) {
    setJogError("Marlin rejected machine-coordinate safe Z move");
    return false;
  }
  sendJogCommand("G90");
  if (!captureJogSafeLiftWorkZ()) {
    setJogError(jogStatus.lastError);
    return false;
  }
  jogStatus.zLiftedForJog = true;
  touchJogStatus();
  return true;
}

float approachJogValue(float current, float target) {
  const float delta = target - current;
  if (fabs(delta) <= kJogVectorRampPerTick) return target;
  return current + (delta > 0 ? kJogVectorRampPerTick : -kJogVectorRampPerTick);
}

void processJogResponses() {
  while (Serial.available() > 0) {
    const char c = static_cast<char>(Serial.read());
    if (c == '\n') {
      String line = jogStatus.responseLine;
      jogStatus.responseLine = "";
      line.trim();
      if (line.length() == 0) continue;
      jogStatus.lastResponseAtMs = millis();
      jogStatus.lastResponseLine = line;
      updatePositionFromMarlinResponse(line);
      float x, y, z;
      if (parseAxisFromM114(line, 'X', x) && parseAxisFromM114(line, 'Y', y) &&
          parseAxisFromM114(line, 'Z', z) && isfinite(x) && isfinite(y) && isfinite(z)) {
        jogStatus.drain.notePosition();
      }
      String upper = line;
      upper.toUpperCase();
      if (upper == "OK" || upper.startsWith("OK ")) {
        jogStatus.drain.acknowledge(jogStatus.pendingMoveAcks);
      } else if (upper.startsWith("ERROR:") || upper.startsWith("ALARM:") || upper == "!!") {
        addMarlinLog("rx", true, line, "error");
        failJogCompletion("Marlin rejected jog movement: " + line);
        return;
      }
    } else if (c != '\r' && jogStatus.responseLine.length() < 256) {
      jogStatus.responseLine += c;
    }
  }
}

void processJogRunner() {
  if (jogStatus.state != JogState::Jogging && jogStatus.state != JogState::Stopping) {
    return;
  }

  processJogResponses();
  const uint32_t now = millis();
  updateJogMotionHorizon(now);
  if (jogStatus.state == JogState::Stopping) {
    if (jogStatus.drain.timedOut(now) || jogStatus.drain.phase == JogDrain::Phase::Failed) {
      failJogCompletion("Jog stop could not be confirmed. Controller recovery and Home All required.");
      return;
    }
    if (jogStatus.drain.phase == JogDrain::Phase::Complete) {
      finishGracefulJogStop();
      return;
    }
    const char *command = jogStatus.drain.nextCommand(jogStatus.pendingMoveAcks);
    if (command != nullptr) {
      String error;
      if (!writeControllerLine(command, ControllerCommandClass::ManagedJogStream, true, error)) {
        failJogCompletion(error);
        return;
      }
      jogStatus.lastCommand = command;
      jogStatus.drain.commandSent(now);
      logJobEvent("jog drain tx=" + String(command));
    }
    return;
  }
  if (jogStatus.state != JogState::Jogging) return;
  if (jogStatus.pendingMoveAcks > 0 && now - jogStatus.lastMoveSentAtMs > 1000) {
    logJobEvent("jog acknowledgement delayed; stopping new moves without quickstop");
    stopJogInternal(false);
    return;
  }
  // Motion grant: stream new moves only while updates are fresh. An expired
  // grant drains the <=80 ms horizon and the machine stands still - a network
  // stall pauses jogging instead of triggering a quickstop. A fresh update
  // clears the flag and streaming resumes seamlessly.
  const bool grantExpired = jogStatus.lastUpdateMs != 0 &&
                            now - jogStatus.lastUpdateMs > kJogMotionGrantMs;
  if (grantExpired != jogStatus.motionGrantExpired) {
    jogStatus.motionGrantExpired = grantExpired;
    if (grantExpired) {
      String paused = "jog motion paused: no updates for ";
      paused += String(now - jogStatus.lastUpdateMs);
      paused += " ms";
      logJobEvent(paused);
    }
  }

  if (jogStatus.lastUpdateMs == 0 || now - jogStatus.lastUpdateMs > kJogSessionResetMs) {
    // Vanished client: stop feeding and confirm completion through the same drain.
    String resetDetail = "jog session reset: no updates for ";
    resetDetail += jogStatus.lastUpdateMs == 0
        ? String("never")
        : String(now - jogStatus.lastUpdateMs);
    resetDetail += " ms; confirming motion completion";
    String error;
    if (!writeControllerLine("M5", ControllerCommandClass::ManagedJogStream, true, error)) {
      failJogCompletion(error);
      return;
    }
    ++jogStatus.pendingMoveAcks; // M5 reply belongs to the drain, not a new reader.
    jogStatus.zRestoreAvailable = false;
    jogStatus.motionGrantExpired = false;
    jogStatus.lastError = resetDetail;
    logJobEvent(resetDetail);
    stopJogInternal(false);
    return;
  }

  if (grantExpired) return;

  if (now - jogStatus.lastTickMs < kJogTickIntervalMs) {
    return;
  }

  if (jogStatus.pendingMoveAcks >= kJogPlannerLookahead) return;
  if (jogStatus.queuedMotionHorizonMs > kJogHorizonRefillMs) return;

  jogStatus.appliedX = approachJogValue(jogStatus.appliedX, clampFloat(jogStatus.x, -1.0f, 1.0f));
  jogStatus.appliedY = approachJogValue(jogStatus.appliedY, clampFloat(jogStatus.y, -1.0f, 1.0f));
  jogStatus.appliedZ = approachJogValue(jogStatus.appliedZ, clampFloat(jogStatus.z, -1.0f, 1.0f));
  jogStatus.appliedSpeed = approachJogValue(jogStatus.appliedSpeed, clampFloat(jogStatus.speed, 0.0f, 1.0f));
  const float x = jogStatus.appliedX;
  const float y = jogStatus.appliedY;
  const float z = jogStatus.appliedZ;
  const float speed = jogStatus.appliedSpeed;
  // Cover slightly more motion than one send interval so Marlin receives the next
  // adjacent G1 before the current segment should finish.
  const float segmentSeconds = kJogSegmentDurationMs / 1000.0f;
  const float xyMaxStep = min(kJogMaxXyStepMm, (jogStatus.xyFeedMax / 60.0f) * segmentSeconds);
  const float xyScale = xyMaxStep;
  const float zMaxStep = min(kJogMaxZStepMm, (jogStatus.zFeedMax / 60.0f) * segmentSeconds);
  const float zScale = zMaxStep * speed;
  const float dx = x * xyScale;
  const float dy = y * xyScale;
  const float dz = z * zScale;
  const float xyDistance = sqrt(dx * dx + dy * dy);
  const float zDistance = fabs(dz);
  jogStatus.lastTickMs = now;
  if (fabs(dx) < 0.01f && fabs(dy) < 0.01f && fabs(dz) < 0.005f) {
    return;
  }
  if (jogStatus.safeJog && (fabs(dx) >= 0.01f || fabs(dy) >= 0.01f) && !jogStatus.zLiftedForJog) {
    setJogError("safe jog Z lift is required before X/Y jogging");
    return;
  }
  if (!jogStatus.commandedPositionCaptured) {
    setJogError("absolute jog position is unavailable");
    return;
  }

  // G1 keeps adjacent jog vectors in Marlin's coordinated-motion planner instead of
  // treating every small joystick tick as a separate rapid positioning move. Each
  // target is absolute, so dropped UI updates cannot accumulate coordinate drift.
  String cmd = "G1";
  if (fabs(dx) >= 0.01f) {
    jogStatus.commandedWorkX += dx;
    cmd += " X";
    cmd += String(jogStatus.commandedWorkX, 3);
  }
  if (fabs(dy) >= 0.01f) {
    jogStatus.commandedWorkY += dy;
    cmd += " Y";
    cmd += String(jogStatus.commandedWorkY, 3);
  }
  if (fabs(dz) >= 0.005f) {
    jogStatus.commandedWorkZ += dz;
    cmd += " Z";
    cmd += String(jogStatus.commandedWorkZ, 3);
    jogStatus.zChangedDuringJog = true;
    jogStatus.zRestoreAvailable = false;
  }
  const float feed = zDistance >= 0.005f && xyDistance < 0.01f
                         ? clampFloat((zDistance / segmentSeconds) * 60.0f, 1.0f, jogStatus.zFeedMax)
                         : clampFloat((xyDistance / segmentSeconds) * 60.0f, 1.0f, jogStatus.xyFeedMax);
  cmd += " F";
  cmd += String(feed, 0);
  String writeErr;
  if (!writeControllerLine(cmd, ControllerCommandClass::ManagedJogStream, true, writeErr)) {
    failJogCompletion(writeErr);
    return;
  }
  jogStatus.lastCommand = cmd;
  ++jogStatus.pendingMoveAcks;
  jogStatus.lastMoveSentAtMs = now;
  jogStatus.queuedMotionHorizonMs = min(kJogMaxHorizonMs,
                                        jogStatus.queuedMotionHorizonMs + kJogSegmentDurationMs);
  touchJogStatus();
}

bool restoreJogZNow(String &error) {
  if (jogStatus.state != JogState::Idle || !jogStatus.zRestoreAvailable ||
      !jogStatus.originalZCaptured || jogStatus.zChangedDuringJog) {
    error = "saved jog Z is not available";
    return false;
  }

  const String waitResponse = sendJogCommandForResponse("M400", 120000);
  if (!responseContainsToken(waitResponse, "ok") || responseContainsToken(waitResponse, "Error:")) {
    error = "Marlin did not finish motion before checking restored jog Z";
    jogStatus.lastError = error;
    return false;
  }
  const String response = sendJogCommandForResponse("M114", 300);
  jogStatus.lastM114 = response;
  float currentZ = 0.0f;
  if (!parseAxisFromM114(response, 'Z', currentZ)) {
    error = "could not read current Z before restoring jog Z";
    jogStatus.lastError = error;
    return false;
  }

  if (!jogStatus.safeLiftWorkZCaptured || fabs(currentZ - jogStatus.safeLiftWorkZ) > 0.5f) {
    jogStatus.zRestoreAvailable = false;
    error = "Z changed after jog; saved restore was cancelled";
    jogStatus.lastError = error;
    touchJogStatus();
    return false;
  }

  jogStatus.zRestoreAvailable = false;
  const float fromX = marlinPosition.valid ? marlinPosition.x : 0.0f;
  const float fromY = marlinPosition.valid ? marlinPosition.y : 0.0f;
  sendJogCommand("G90");
  sendJogCommand("G0 Z" + String(jogStatus.originalZ, 3) + " F" + String(jogStatus.zFeedMax, 0));
  broadcastMoveStartEvent("restore-z", fromX, fromY, currentZ, fromX, fromY, jogStatus.originalZ, jogStatus.zFeedMax);
  const String finishResponse = sendJogCommandForResponse("M400", 120000);
  sendJogCommand("G90");
  if (!responseContainsToken(finishResponse, "ok") || responseContainsToken(finishResponse, "Error:")) {
    broadcastMoveEndEvent("stopped", "restore-z", NAN, NAN, NAN);
    error = "Marlin did not confirm restored Z movement";
    jogStatus.lastError = error;
    touchJogStatus();
    return false;
  }
  const String finalM114 = sendJogCommandForResponse("M114", 300);
  float finalX = fromX, finalY = fromY, finalZ = jogStatus.originalZ;
  parseAxisFromM114(finalM114, 'X', finalX);
  parseAxisFromM114(finalM114, 'Y', finalY);
  parseAxisFromM114(finalM114, 'Z', finalZ);
  broadcastMoveEndEvent("settled", "restore-z", finalX, finalY, finalZ);
  jogStatus.zLiftedForJog = false;
  jogStatus.commandedWorkZ = jogStatus.originalZ;
  jogStatus.commandedPositionCaptured = true;
  jogStatus.originalZCaptured = false;
  jogStatus.safeLiftWorkZCaptured = false;
  jogStatus.lastError = "";
  touchJogStatus();
  return true;
}

String stripParenComments(const String &line) {
  String out;
  bool inComment = false;

  for (size_t i = 0; i < line.length(); ++i) {
    const char c = line[i];
    if (c == '(') {
      inComment = true;
      continue;
    }
    if (c == ')' && inComment) {
      inComment = false;
      continue;
    }
    if (!inComment) {
      out += c;
    }
  }

  return out;
}

String cleanGcodeLine(String line) {
  line.replace("\r", "");
  const int semicolon = line.indexOf(';');
  if (semicolon >= 0) {
    line = line.substring(0, semicolon);
  }
  line = stripParenComments(line);
  line.trim();
  return line;
}

bool testMotionWordAllowed(const String &word, const String &motionCode) {
  if (word.length() < 2) {
    return false;
  }
  const char letter = word[0];
  if (letter == 'G') {
    return word == motionCode;
  }
  bool digitSeen = false;
  bool decimalSeen = false;
  for (int i = 1; i < word.length(); ++i) {
    const char c = word[i];
    if (c >= '0' && c <= '9') {
      digitSeen = true;
      continue;
    }
    if ((c == '+' || c == '-') && i == 1) {
      continue;
    }
    if (c == '.' && !decimalSeen) {
      decimalSeen = true;
      continue;
    }
    return false;
  }
  if (!digitSeen) {
    return false;
  }
  if (letter == 'X' || letter == 'Y' || letter == 'Z' || letter == 'F') {
    return true;
  }
  return (motionCode == "G2" || motionCode == "G3") &&
         (letter == 'I' || letter == 'J' || letter == 'R');
}

bool extractGcodeWordValue(const String &line, char wanted, float &value) {
  String upper = line;
  upper.toUpperCase();
  for (int i = 0; i < upper.length(); ++i) {
    if (upper[i] != wanted) {
      continue;
    }
    int end = i + 1;
    while (end < upper.length() && upper[end] != ' ') {
      ++end;
    }
    const String number = upper.substring(i + 1, end);
    if (number.length() == 0) {
      return false;
    }
    value = number.toFloat();
    return true;
  }
  return false;
}

bool validateTestMotionCommand(const String &line, const String &mode, float safeZ, String &error) {
  String upper = line;
  upper.toUpperCase();
  upper.trim();
  if (upper == "M5" || upper == "M400" || upper == "G21" || upper == "G90" || upper == "G54") {
    return true;
  }

  const int separator = upper.indexOf(' ');
  const String code = separator >= 0 ? upper.substring(0, separator) : upper;
  if (code != "G0" && code != "G1" && code != "G2" && code != "G3") {
    error = "test motion contains forbidden or unsupported command: " + code;
    return false;
  }

  int start = 0;
  while (start < upper.length()) {
    while (start < upper.length() && upper[start] == ' ') {
      ++start;
    }
    if (start >= upper.length()) {
      break;
    }
    int end = upper.indexOf(' ', start);
    if (end < 0) {
      end = upper.length();
    }
    if (!testMotionWordAllowed(upper.substring(start, end), code)) {
      error = "test motion contains unsupported word";
      return false;
    }
    start = end + 1;
  }

  if (mode == "aircut") {
    float z = 0.0f;
    if (extractGcodeWordValue(upper, 'Z', z) && fabsf(z - safeZ) > 0.01f) {
      error = "aircut Z command differs from configured Safe Z";
      return false;
    }
  } else if (mode == "bounds") {
    float z = 0.0f;
    if (extractGcodeWordValue(upper, 'Z', z)) {
      String safeZError;
      // Bounds sequences validate their one intentional descent separately: the
      // exact captured start Z, after return XY and M400. Keep work-frame and
      // machine limits here, but do not compare that restore with the lifted Z.
      if (!validateSafeWorkZ(z, mode != "bounds", safeZError)) {
        error = "bounds Z command exceeds safe work range: " + safeZError;
        return false;
      }
    }
  }
  return true;
}

bool validateBoundsSequence(const String &path, float safeZ, float startX, float startY, float startZ, String &error) {
  File file = SD_MMC.open(path, FILE_READ);
  if (!file || file.isDirectory()) {
    if (file) file.close();
    error = "could not open bounds file";
    return false;
  }

  bool g21Seen = false;
  bool g90Seen = false;
  bool g54Seen = false;
  bool firstMotionSeen = false;
  bool returnXySeen = false;
  bool m400BeforeZRestorationSeen = false;
  bool startZRestored = false;
  bool finalM400Seen = false;

  String raw;
  while (file.available()) {
    const char c = static_cast<char>(file.read());
    if (c != '\n') {
      raw += c;
      if (raw.length() > kMaxGcodeLineLength) {
        file.close();
        error = "bounds file line is too long";
        return false;
      }
      continue;
    }

    const String line = cleanGcodeLine(raw);
    raw = "";
    if (line.length() == 0) continue;

    if (finalM400Seen) {
      file.close();
      error = "bounds file contains additional commands after final M400";
      return false;
    }

    const int commentIdx = line.indexOf(';');
    const String upper = (commentIdx >= 0 ? line.substring(0, commentIdx) : line);
    String trimmed = upper;
    trimmed.trim();
    if (trimmed.length() == 0) continue;

    if (trimmed == "G21") g21Seen = true;
    else if (trimmed == "G90") g90Seen = true;
    else if (trimmed == "G54") g54Seen = true;

    if (trimmed.startsWith("G0 ") || trimmed.startsWith("G1 ") || trimmed.startsWith("G2 ") || trimmed.startsWith("G3 ")) {
      if (!g21Seen || !g90Seen || !g54Seen) {
        file.close();
        error = "bounds motion requires G21, G90, and G54 established before motion";
        return false;
      }

      float valX = NAN;
      float valY = NAN;
      float valZ = NAN;
      const bool hasX = extractGcodeWordValue(trimmed, 'X', valX);
      const bool hasY = extractGcodeWordValue(trimmed, 'Y', valY);
      const bool hasZ = extractGcodeWordValue(trimmed, 'Z', valZ);

      if (!firstMotionSeen) {
        if (!trimmed.startsWith("G0 ") || !hasZ || hasX || hasY || fabsf(valZ - safeZ) > 0.001f) {
          file.close();
          error = "first bounds motion must be Safe Z lift G0 Z" + String(safeZ, 3) + " without XY movement";
          return false;
        }
        firstMotionSeen = true;
        continue;
      }

      if (startZRestored) {
        file.close();
        error = "bounds file contains motion after start Z restoration";
        return false;
      }

      if (m400BeforeZRestorationSeen) {
        if (!trimmed.startsWith("G0 ") || !hasZ || hasX || hasY || fabsf(valZ - startZ) > 0.001f) {
          file.close();
          error = "bounds Z restoration command must be G0 Z" + String(startZ, 3) + " without XY movement";
          return false;
        }
        startZRestored = true;
        continue;
      }

      if (hasZ && valZ < safeZ - 0.001f) {
        file.close();
        error = "bounds motion Z descends below Safe Z before start position restoration";
        return false;
      }

      if (hasX || hasY) {
        returnXySeen = hasX && hasY && fabsf(valX - startX) <= 0.001f &&
                       fabsf(valY - startY) <= 0.001f;
      }
    } else if (trimmed == "M400") {
      if (startZRestored) {
        finalM400Seen = true;
      } else if (returnXySeen) {
        m400BeforeZRestorationSeen = true;
      }
    }
  }

  if (raw.length() > 0) {
    const String line = cleanGcodeLine(raw);
    if (line.length() > 0 && finalM400Seen) {
      file.close();
      error = "bounds file contains additional commands after final M400";
      return false;
    }
  }
  file.close();

  if (!firstMotionSeen) {
    error = "bounds file must contain initial Safe Z lift motion";
    return false;
  }
  if (!returnXySeen) {
    error = "bounds file must return to start X/Y before Z restoration";
    return false;
  }
  if (!m400BeforeZRestorationSeen) {
    error = "bounds file must separate return X/Y motion and Z restoration with M400";
    return false;
  }
  if (!startZRestored) {
    error = "bounds file must restore starting Z position";
    return false;
  }
  if (!finalM400Seen) {
    error = "bounds file must end with M400";
    return false;
  }

  return true;
}

bool validateTestMotionFile(const String &path, const String &mode, float safeZ,
                            uint32_t &commandCount, String &error,
                            float startX = NAN, float startY = NAN, float startZ = NAN) {
  File file = SD_MMC.open(path, FILE_READ);
  if (!file || file.isDirectory()) {
    if (file) file.close();
    error = "could not open test motion file";
    return false;
  }
  if (file.size() == 0 || file.size() > kMaxTestMotionFileSize) {
    file.close();
    error = "test motion file size is invalid";
    return false;
  }

  commandCount = 0;
  String raw;
  String firstCommand;
  String lastCommand;
  bool hasMotion = false;
  while (file.available()) {
    const char c = static_cast<char>(file.read());
    if (c != '\n') {
      raw += c;
      if (raw.length() > kMaxGcodeLineLength) {
        file.close();
        error = "test motion line is too long";
        return false;
      }
      continue;
    }

    const String line = cleanGcodeLine(raw);
    raw = "";
    if (line.length() == 0) continue;
    if (!validateTestMotionCommand(line, mode, safeZ, error)) {
      file.close();
      return false;
    }
    if (firstCommand.length() == 0) firstCommand = line;
    lastCommand = line;
    hasMotion = hasMotion || line.startsWith("G0 ") || line.startsWith("G1 ") ||
                line.startsWith("G2 ") || line.startsWith("G3 ");
    commandCount += 1;
    if (commandCount > kMaxTestMotionCommands) {
      file.close();
      error = "test motion command limit exceeded";
      return false;
    }
  }
  if (raw.length() > 0) {
    const String line = cleanGcodeLine(raw);
    if (line.length() > 0) {
      if (!validateTestMotionCommand(line, mode, safeZ, error)) {
        file.close();
        return false;
      }
      if (firstCommand.length() == 0) firstCommand = line;
      lastCommand = line;
      hasMotion = hasMotion || line.startsWith("G0 ") || line.startsWith("G1 ") ||
                  line.startsWith("G2 ") || line.startsWith("G3 ");
      commandCount += 1;
    }
  }
  file.close();

  if (commandCount == 0 || commandCount > kMaxTestMotionCommands || firstCommand != "M5" ||
      lastCommand != "M400" || !hasMotion) {
    error = "test motion file must start with M5, contain motion, and end with M400";
    return false;
  }

  if (mode == "bounds") {
    if (!validateBoundsSequence(path, safeZ, startX, startY, startZ, error)) {
      return false;
    }
  }

  return true;
}

bool validateProductionResumeCommand(const String &line, String &error) {
  if (!validateTestMotionCommand(line, "production-resume", 0.0f, error)) {
    error.replace("test motion", "Production Resume");
    return false;
  }

  float value = 0.0f;
  if (extractGcodeWordValue(line, 'X', value) && (value < machineXMin() || value > machineXMax())) {
    error = "Production Resume X is outside configured limits";
    return false;
  }
  if (extractGcodeWordValue(line, 'Y', value) && (value < machineYMin() || value > machineYMax())) {
    error = "Production Resume Y is outside configured limits";
    return false;
  }
  if (extractGcodeWordValue(line, 'Z', value) && (value < machineZMin() || value > machineZMax())) {
    error = "Production Resume Z is outside configured limits";
    return false;
  }
  return true;
}

bool validateProductionResumeFile(const String &path, uint32_t &commandCount, String &error) {
  File file = SD_MMC.open(path, FILE_READ);
  if (!file || file.isDirectory()) {
    if (file) file.close();
    error = "could not open Production Resume file";
    return false;
  }
  if (file.size() == 0 || file.size() > kMaxTestMotionFileSize) {
    file.close();
    error = "Production Resume file size is invalid";
    return false;
  }

  commandCount = 0;
  String raw;
  String first[3];
  String lastCommand;
  bool hasCuttingMove = false;
  auto validateLine = [&](const String &line) {
    if (line.length() == 0) return true;
    if (!validateProductionResumeCommand(line, error)) return false;
    if (commandCount < 3) first[commandCount] = line;
    lastCommand = line;
    hasCuttingMove = hasCuttingMove || line.startsWith("G1 ") || line.startsWith("G2 ") || line.startsWith("G3 ");
    commandCount += 1;
    if (commandCount > kMaxTestMotionCommands) {
      error = "Production Resume command limit exceeded";
      return false;
    }
    return true;
  };

  while (file.available()) {
    const char c = static_cast<char>(file.read());
    if (c != '\n') {
      raw += c;
      if (raw.length() > kMaxGcodeLineLength) {
        file.close();
        error = "Production Resume line is too long";
        return false;
      }
      continue;
    }
    const String line = cleanGcodeLine(raw);
    raw = "";
    if (!validateLine(line)) {
      file.close();
      return false;
    }
  }
  if (!validateLine(cleanGcodeLine(raw))) {
    file.close();
    return false;
  }
  file.close();

  if (commandCount < 5 || first[0] != "G21" || first[1] != "G90" || first[2] != "G54" ||
      lastCommand != "M400" || !hasCuttingMove) {
    error = "Production Resume must start G21/G90/G54, contain cutting motion, and end M400";
    return false;
  }
  return true;
}

void setJobError(const String &message, bool resetFeedOverride) {
  if (jobFile) {
    jobFile.close();
  }
  if (resetFeedOverride) {
    resetFeedOverrideAfterJobIfNeeded();
  }
  clearPriorityCommands();
  jobWaitingForOk = false;
  jobCommandStartedAtMs = 0;
  jobCommandLivenessAtMs = 0;
  jobCommandAckTimeoutMs = kMarlinCommandAckTimeoutMs;
  jobCommandHardTimeoutMs = kMarlinDefaultHardAckTimeoutMs;
  jobCommandEstimatedDurationMs = 0;
  jobCommandPlannerWaitMs = 0;
  resetJobSubstates(JobSubstateResetScope::Terminal);
  jobStatus.state = JobRunnerState::Error;
  jobStatus.lastError = message;
  if (jobStartCommandActive()) {
    completeJobStartCommand(false,
                            jobStatus.errorCode.length() > 0 ? jobStatus.errorCode.c_str() : "EXECUTION_FAILED",
                            message);
  }
  touchJobStatus();
  logJobEvent("error: " + message);
}

void sendImmediateJobSafetyM5(const String &reason) {
  // This intentionally bypasses the normal queue: the pending command may never
  // acknowledge, but spindle shutdown must still be attempted immediately.
  String writeErr;
  writeControllerLine("M5", ControllerCommandClass::SafetyStop, true, writeErr);
  if (toolChangeSettings.safeOffCommands.length() > 0) {
    const String &list = toolChangeSettings.safeOffCommands;
    int start = 0;
    while (start <= static_cast<int>(list.length())) {
      const int sep = list.indexOf(';', start);
      String tok = sep >= 0 ? list.substring(start, sep) : list.substring(start);
      tok.trim();
      if (tok.length() > 0) {
        writeControllerLine(tok, ControllerCommandClass::SafetyStop, true, writeErr);
      }
      if (sep < 0) break;
      start = sep + 1;
    }
  }
  logJobEvent("immediate M5: " + reason);
}

void setJobCommunicationLost(const String &message, const String &failedCommandOverride) {
  invalidateControllerSessionSafetyCapabilities();
  const String failedCommand = failedCommandOverride.length() > 0
                                   ? failedCommandOverride
                                   : (jobStatus.priorityCommandInProgress
                                          ? jobStatus.lastPriorityCommand
                                          : jobStatus.lastCommand);
  jobStatus.errorCode = "COMMUNICATION_LOST";
  jobStatus.communicationLostAtMs = millis();
  jobStatus.communicationLostCommand = failedCommand;
  if (marlinPosition.valid) {
    jobStatus.communicationLostWorkPositionValid = true;
    jobStatus.communicationLostWorkX = marlinPosition.x;
    jobStatus.communicationLostWorkY = marlinPosition.y;
    jobStatus.communicationLostWorkZ = marlinPosition.z;
  }
  if (machineFrame.machineValid) {
    jobStatus.communicationLostMachinePositionValid = true;
    jobStatus.communicationLostMachineX = machineFrame.machineX;
    jobStatus.communicationLostMachineY = machineFrame.machineY;
    jobStatus.communicationLostMachineZ = machineFrame.machineZ;
  }

  String checkpoint = "communication_lost command=" + failedCommand;
  checkpoint += " sentOffset=" + String(jobStatus.currentByteOffset);
  checkpoint += " acknowledgedOffset=" + String(jobStatus.lastAcknowledgedByteOffset);
  checkpoint += " line=" + String(jobStatus.currentLineNumber);
  checkpoint += " acknowledgedLine=" + String(jobStatus.lastAcknowledgedLineNumber);
  checkpoint += " estimatedMs=" + String(jobStatus.priorityCommandInProgress
                                               ? priorityCommandEstimatedDurationMs
                                               : jobCommandEstimatedDurationMs);
  checkpoint += " inactivityTimeoutMs=" + String(jobStatus.priorityCommandInProgress
                                                       ? priorityCommandAckTimeoutMs
                                                       : jobCommandAckTimeoutMs);
  checkpoint += " hardTimeoutMs=" + String(jobStatus.priorityCommandInProgress
                                                 ? priorityCommandHardTimeoutMs
                                                 : jobCommandHardTimeoutMs);
  checkpoint += " plannerWaitMs=" + String(jobStatus.priorityCommandInProgress
                                                 ? priorityCommandPlannerWaitMs
                                                 : jobCommandPlannerWaitMs);
  if (jobStatus.communicationLostMachinePositionValid) {
    checkpoint += " machine=" + String(jobStatus.communicationLostMachineX, 3) + "," +
                  String(jobStatus.communicationLostMachineY, 3) + "," +
                  String(jobStatus.communicationLostMachineZ, 3);
  }
  if (jobStatus.communicationLostWorkPositionValid) {
    checkpoint += " work=" + String(jobStatus.communicationLostWorkX, 3) + "," +
                  String(jobStatus.communicationLostWorkY, 3) + "," +
                  String(jobStatus.communicationLostWorkZ, 3);
  }
  logJobEvent(checkpoint);

  // Do not wait for another acknowledgement on a transport that just timed out.
  // M410 is deliberately not automatic: an abrupt planner stop requires an explicit
  // operator policy because it can lose position and stress the machine.
  sendImmediateJobSafetyM5("communication lost; M410 not requested");
  setJobError(message, false);
}

bool openJobFileAtOffset() {
  if (jobFile) {
    jobFile.close();
  }

  jobFile = SD_MMC.open(jobStatus.gcodePath, FILE_READ);
  if (!jobFile || jobFile.isDirectory()) {
    setJobError("could not open G-code file");
    return false;
  }

  if (jobStatus.currentByteOffset > 0 && !jobFile.seek(jobStatus.currentByteOffset)) {
    setJobError("could not seek G-code file");
    return false;
  }

  return true;
}

bool readNextCleanJobLine(String &cleanedLine) {
  cleanedLine = "";
  String raw;

  while (jobFile && jobFile.available()) {
    const char c = static_cast<char>(jobFile.read());
    jobStatus.currentByteOffset = jobFile.position();

    if (c == '\n') {
      cleanedLine = cleanGcodeLine(raw);
      if (cleanedLine.length() == 0) {
        raw = "";
        continue;
      }
      return true;
    }

    raw += c;
    if (raw.length() > kMaxGcodeLineLength) {
      setJobError("G-code line is too long");
      return false;
    }
  }

  if (raw.length() > 0) {
    cleanedLine = cleanGcodeLine(raw);
    return cleanedLine.length() > 0;
  }

  return false;
}

bool responseContainsToken(const String &response, const char *token) {
  String lowerResponse = response;
  String lowerToken = token;
  lowerResponse.toLowerCase();
  lowerToken.toLowerCase();
  return lowerResponse.indexOf(lowerToken) >= 0;
}

void completeJob() {
  if (jobFile) {
    jobFile.close();
  }
  resetFeedOverrideAfterJobIfNeeded();
  clearPriorityCommands();
  jobWaitingForOk = false;
  jobCommandStartedAtMs = 0;
  jobCommandLivenessAtMs = 0;
  jobCommandAckTimeoutMs = kMarlinCommandAckTimeoutMs;
  jobCommandHardTimeoutMs = kMarlinDefaultHardAckTimeoutMs;
  jobCommandEstimatedDurationMs = 0;
  jobCommandPlannerWaitMs = 0;
  jobStatus.lastAcknowledgedByteOffset = jobStatus.currentByteOffset;
  jobStatus.lastAcknowledgedLineNumber = jobStatus.currentLineNumber;
  resetJobSubstates(JobSubstateResetScope::Terminal);
  jobStatus.streamingPausedReason = "";
  jobStatus.state = JobRunnerState::Completed;
  jobStatus.completedAtMs = millis();
  clearPersistentJobCheckpoint();
  touchJobStatus();
  logJobEvent("completed: " + jobStatus.gcodePath);
}

void processJobRunner() {
  if (priorityCommandCount > 0) {
    processPriorityCommands();
    if (priorityCommandCount > 0) return;
  }

  if (jobStatus.state == JobRunnerState::Stopping) {
    return;
  }

  if (jobStatus.state == JobRunnerState::Resuming) {
    jobStatus.state = JobRunnerState::Running;
    resetJobSubstates(JobSubstateResetScope::Terminal);
    touchJobStatus();
  }

  if (jobStatus.state != JobRunnerState::Running &&
      jobStatus.state != JobRunnerState::Pausing) {
    return;
  }

  if (jobStatus.state == JobRunnerState::Running &&
      (jobStatus.pauseRequested || jobStatus.stopRequested)) {
    return;
  }

  if (jobStatus.state == JobRunnerState::Pausing && !jobWaitingForOk) {
    queuePriorityCommands("M400");
    appendSafeOffPriorityCommands();
    jobStatus.streamingPausedReason =
        "Pause pending at the next command boundary; waiting for Marlin motion to finish.";
    touchJobStatus();
    return;
  }

  String receivedChunk;
  while (Serial.available() > 0) {
    const char c = static_cast<char>(Serial.read());
    jobResponseBuffer += c;
    receivedChunk += c;
    if (c == '\n') {
      updatePositionFromMarlinResponse(marlinAsyncLine);
      marlinAsyncLine = "";
    } else if (c != '\r' && marlinAsyncLine.length() < 256) {
      marlinAsyncLine += c;
    }
  }
  if (responseContainsToken(receivedChunk, "busy:")) {
    jobCommandLivenessAtMs = millis();
  }

  if (jobWaitingForOk) {
    if (responseContainsToken(jobResponseBuffer, "Error:")) {
      jobStatus.lastResponse = jobResponseBuffer;
      addMarlinLog("rx", false, jobResponseBuffer);
      jobStatus.errorCode = "MARLIN_COMMAND_REJECTED";
      sendImmediateJobSafetyM5("Marlin rejected streamed command");
      setJobError("Marlin reported Error", false);
      return;
    }
    if (responseContainsToken(jobResponseBuffer, "Resend:")) {
      jobStatus.lastResponse = jobResponseBuffer;
      addMarlinLog("rx", false, jobResponseBuffer);
      jobStatus.errorCode = "RESEND_UNSUPPORTED";
      sendImmediateJobSafetyM5("Marlin requested unsupported Resend");
      setJobError("Marlin requested Resend; line-numbered replay is not supported", false);
      return;
    }
    if (!responseContainsToken(jobResponseBuffer, "ok")) {
      if (marlinAckWatchdogExpired(jobCommandStartedAtMs, jobCommandLivenessAtMs,
                                   jobCommandAckTimeoutMs, jobCommandHardTimeoutMs)) {
        jobStatus.lastResponse = jobResponseBuffer;
        addMarlinLog("rx", false, jobResponseBuffer.length() > 0 ? jobResponseBuffer : "timeout", "error");
        setJobCommunicationLost("Marlin acknowledgement timed out; command was not resent: " +
                                jobStatus.lastCommand);
      }
      return;
    }

    jobStatus.acknowledgedLineCount += 1;
    jobStatus.lastResponse = jobResponseBuffer;
    addMarlinLog("rx", false, jobResponseBuffer);
    updatePositionFromMarlinResponse(jobResponseBuffer);
    noteAcknowledgedPlannerTiming(jobStatus.lastCommand, jobCommandEstimatedDurationMs);
    jobResponseBuffer = "";
    jobWaitingForOk = false;
    jobCommandStartedAtMs = 0;
    jobCommandLivenessAtMs = 0;
    jobCommandAckTimeoutMs = kMarlinCommandAckTimeoutMs;
    jobCommandHardTimeoutMs = kMarlinDefaultHardAckTimeoutMs;
    jobCommandEstimatedDurationMs = 0;
    jobCommandPlannerWaitMs = 0;
    jobStatus.lastAcknowledgedByteOffset = jobStatus.currentByteOffset;
    jobStatus.lastAcknowledgedLineNumber = jobStatus.currentLineNumber;
    touchJobProgress();
    if (jobStatus.state == JobRunnerState::Pausing) {
      queuePriorityCommands("M400");
      appendSafeOffPriorityCommands();
      jobStatus.streamingPausedReason =
          "Pause pending at the next command boundary; waiting for Marlin motion to finish.";
      touchJobStatus();
      return;
    }
  }

  if (!jobFile) {
    if (!openJobFileAtOffset()) {
      return;
    }
  }

  String line;
  if (!readNextCleanJobLine(line)) {
    if (jobStatus.state == JobRunnerState::Running) {
      completeJob();
    }
    return;
  }

  if (line.length() > kMaxGcodeLineLength) {
    setJobError("cleaned G-code line is too long");
    return;
  }
  if (!handleWorkspaceCommand(line)) {
    return;
  }
  if (jobStatus.streamMode != "job") {
    String validationError;
    const bool valid = jobStatus.streamMode == "production-resume"
                           ? validateProductionResumeCommand(line, validationError)
                           : validateTestMotionCommand(line, jobStatus.streamMode, jobStatus.safeStartZ, validationError);
    if (!valid) {
      setJobError(validationError);
      return;
    }
  }

  if (jobStatus.streamMode == "job") {
    int toolNumber = -1;
    if (gcodeHasM6(line)) {
      jobStatus.currentLineNumber += 1;
      jobStatus.lastCommand = line;
      touchJobProgress();
      beginToolChange(line);
      return;
    }
    if (gcodeIsStandaloneToolSelect(line, toolNumber)) {
      jobStatus.selectedToolNumber = toolNumber;
      jobStatus.currentLineNumber += 1;
      jobStatus.lastAcknowledgedByteOffset = jobStatus.currentByteOffset;
      jobStatus.lastAcknowledgedLineNumber = jobStatus.currentLineNumber;
      jobStatus.lastCommand = line;
      logJobEvent("tool selected by G-code: T" + String(toolNumber));
      touchJobProgress();
      return;
    }
  }

  jobStatus.lastCommand = line;
  const MotionTimingEstimate timing = estimateAndApplyMotionTiming(line);
  jobResponseBuffer = "";
  String writeErr;
  if (!writeControllerLine(line, ControllerCommandClass::ManagedJobStream, false, writeErr)) {
    setJobCommunicationLost(writeErr);
    return;
  }
  jobStatus.sentLineCount += 1;
  jobStatus.currentLineNumber += 1;
  queueMotionTelemetry(line, jobStatus.currentLineNumber);
  jobWaitingForOk = true;
  jobCommandStartedAtMs = millis();
  jobCommandLivenessAtMs = 0;
  jobCommandAckTimeoutMs = marlinAckTimeoutForCommand(line);
  jobCommandPlannerWaitMs = marlinPlannerWaitAllowanceMs;
  jobCommandHardTimeoutMs = marlinHardAckTimeoutForCommand(
      line, timing, false, jobCommandPlannerWaitMs);
  jobCommandEstimatedDurationMs = timing.durationKnown ? timing.durationMs : 0;
  if (timing.motion && jobCommandHardTimeoutMs > kMarlinDefaultHardAckTimeoutMs) {
    logJobEvent("motion ACK timing command=" + line + " distanceMm=" + String(timing.distanceMm, 3) +
                " effectiveFeed=" + String(timing.effectiveFeedMmMin, 1) +
                " estimatedMs=" + String(jobCommandEstimatedDurationMs) +
                " plannerWaitMs=" + String(jobCommandPlannerWaitMs) +
                " hardTimeoutMs=" + String(jobCommandHardTimeoutMs));
  }
  touchJobProgress();
}

String htmlPage(const String &title, const String &body) {
  String html = "<!doctype html><html lang=\"en\"><head><meta charset=\"utf-8\">";
  html += "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">";
  html += "<title>";
  html += title;
  html += "</title><link rel=\"stylesheet\" href=\"/style.css\"></head><body><main class=\"app\">";
  html += body;
  html += "</main><script src=\"/telemetry.js\"></script>";
  html += "<script src=\"/machine-bar.js\"></script></body></html>";
  return html;
}

String formValue(const char *name) {
  if (!server.hasArg(name)) {
    return "";
  }

  String value = server.arg(name);
  value.trim();
  return value;
}

bool wifiStaConnected() {
  return (activeWifiMode == "sta" || activeWifiMode == "ap+sta") && WiFi.status() == WL_CONNECTED;
}

String currentIpAddress() {
  if (wifiStaConnected()) {
    return WiFi.localIP().toString();
  }

  return WiFi.softAPIP().toString();
}

String setupApIpAddress() {
  return WiFi.softAPIP().toString();
}

String selectedBluetoothName() {
  if (activeWifiMode == "ap") {
    const String apName = "CNC " + currentIpAddress();
    if (apName.length() <= kMaxBleAdvertisementNameBytes) return apName;
  }

  const String localName = "CNC " + deviceIdentity.hostname + ".local";
  if (localName.length() <= kMaxBleAdvertisementNameBytes) return localName;

  const String shortHostname = "CNC " + deviceIdentity.hostname;
  if (shortHostname.length() <= kMaxBleAdvertisementNameBytes) return shortHostname;

  return "CNC-" + deviceIdentity.deviceId;
}

String pendingBluetoothName(const String &hostname) {
  const String localName = "CNC " + hostname + ".local";
  if (localName.length() <= kMaxBleAdvertisementNameBytes) return localName;
  const String shortHostname = "CNC " + hostname;
  return shortHostname.length() <= kMaxBleAdvertisementNameBytes
             ? shortHostname
             : "CNC-" + deviceIdentity.deviceId;
}

void startBluetoothAdvertisement() {
  deviceIdentity.bluetoothName = selectedBluetoothName();
#if ESP32CNC_ENABLE_BLE
  if (!deviceIdentity.bluetoothEnabled || !deviceIdentity.bluetoothAdvertiseName) return;

  // WiFi and the CNC control path take priority over this optional discovery label.
  if (ESP.getFreeHeap() < 70000) return;

  if (!NimBLEDevice::init(std::string(deviceIdentity.bluetoothName.c_str()))) return;
  NimBLEAdvertising *advertising = NimBLEDevice::getAdvertising();
  if (advertising == nullptr ||
      !advertising->setName(std::string(deviceIdentity.bluetoothName.c_str())) ||
      !advertising->setConnectableMode(BLE_GAP_CONN_MODE_NON) ||
      !advertising->setDiscoverableMode(BLE_GAP_DISC_MODE_GEN)) {
    NimBLEDevice::deinit(true);
    return;
  }

  advertising->enableScanResponse(false);
  advertising->setMinInterval(0x640);
  advertising->setMaxInterval(0x800);
  deviceIdentity.bluetoothStarted = advertising->start();
  if (!deviceIdentity.bluetoothStarted) NimBLEDevice::deinit(true);
#else
  deviceIdentity.bluetoothEnabled = false;
  deviceIdentity.bluetoothAdvertiseName = false;
#endif
}

String deviceInfoJson() {
  String json = "{\"deviceId\":\"" + jsonEscape(deviceIdentity.deviceId);
  json += "\",\"chipId\":\"" + jsonEscape(deviceIdentity.chipId);
  json += "\",\"hostname\":\"" + jsonEscape(deviceIdentity.hostname);
  json += "\",\"friendlyName\":\"" + jsonEscape(deviceIdentity.friendlyName);
  json += "\",\"localUrl\":\"http://" + jsonEscape(deviceIdentity.hostname) + ".local";
  json += "\",\"ip\":\"" + jsonEscape(currentIpAddress());
  json += "\",\"mode\":\"" + jsonEscape(activeWifiMode);
  json += "\",\"mdnsEnabled\":";
  json += deviceIdentity.mdnsEnabled ? "true" : "false";
  json += ",\"bluetooth\":{\"enabled\":";
  json += deviceIdentity.bluetoothEnabled ? "true" : "false";
  json += ",\"advertiseName\":";
  json += deviceIdentity.bluetoothAdvertiseName ? "true" : "false";
  json += ",\"started\":";
  json += deviceIdentity.bluetoothStarted ? "true" : "false";
  json += ",\"name\":\"" + jsonEscape(deviceIdentity.bluetoothName) + "\"}";
  json += ",\"configSource\":\"" + jsonEscape(deviceIdentity.source) + "\"}";
  return json;
}

void handleDeviceInfo() {
  server.send(200, "application/json", deviceInfoJson());
}

bool base64UrlDecodeToBuffer(const String &b64url, uint8_t *outBuf, size_t maxOutLen, size_t &outLen) {
  outLen = 0;
  if (b64url.length() == 0) return false;
  String b64;
  b64.reserve(b64url.length() + 4);
  for (size_t i = 0; i < b64url.length(); i++) {
    char c = b64url[i];
    if (c == '-') c = '+';
    else if (c == '_') c = '/';
    b64 += c;
  }
  while ((b64.length() % 4) != 0) {
    b64 += '=';
  }
  return mbedtls_base64_decode(
             outBuf, maxOutLen, &outLen,
             reinterpret_cast<const unsigned char *>(b64.c_str()), b64.length()) == 0;
}

bool verifyOfflineLicenseKey(const String &rawKeyIn, const String &expectedChipId, const String &legacyDeviceId, LicenseState &out) {
  out = LicenseState{};
  String rawKey = rawKeyIn;
  rawKey.trim();
  if (rawKey.length() == 0) {
    out.error = "License key is empty";
    return false;
  }
  if (!rawKey.startsWith("CNC1-")) {
    out.error = "Invalid license prefix";
    return false;
  }
  const String body = rawKey.substring(5);
  const int dotIdx = body.indexOf('.');
  if (dotIdx <= 0 || dotIdx != body.lastIndexOf('.')) {
    out.error = "Malformed license key format";
    return false;
  }
  const String payloadB64 = body.substring(0, dotIdx);
  const String sigB64 = body.substring(dotIdx + 1);

  uint8_t sigBytes[64];
  size_t sigLen = 0;
  if (!base64UrlDecodeToBuffer(sigB64, sigBytes, sizeof(sigBytes), sigLen) || sigLen != 64) {
    out.error = "Invalid ECDSA signature length";
    return false;
  }

  uint8_t hash[32];
  if (mbedtls_sha256_ret(reinterpret_cast<const unsigned char *>(payloadB64.c_str()),
                         payloadB64.length(), hash, 0) != 0) {
    out.error = "SHA-256 hashing failed";
    return false;
  }

  mbedtls_ecp_group grp;
  mbedtls_ecp_point Q;
  mbedtls_mpi r;
  mbedtls_mpi s;
  mbedtls_ecp_group_init(&grp);
  mbedtls_ecp_point_init(&Q);
  mbedtls_mpi_init(&r);
  mbedtls_mpi_init(&s);

  bool sigOk = false;
  if (mbedtls_ecp_group_load(&grp, MBEDTLS_ECP_DP_SECP256R1) == 0 &&
      mbedtls_ecp_point_read_binary(&grp, &Q, kLicensePublicKeyUncompressed, sizeof(kLicensePublicKeyUncompressed)) == 0 &&
      mbedtls_mpi_read_binary(&r, sigBytes, 32) == 0 &&
      mbedtls_mpi_read_binary(&s, sigBytes + 32, 32) == 0 &&
      mbedtls_ecdsa_verify(&grp, hash, sizeof(hash), &Q, &r, &s) == 0) {
    sigOk = true;
  }

  mbedtls_mpi_free(&s);
  mbedtls_mpi_free(&r);
  mbedtls_ecp_point_free(&Q);
  mbedtls_ecp_group_free(&grp);

  if (!sigOk) {
    out.error = "Invalid license signature";
    return false;
  }

  uint8_t payloadBuf[512];
  size_t payloadLen = 0;
  if (!base64UrlDecodeToBuffer(payloadB64, payloadBuf, sizeof(payloadBuf) - 1, payloadLen) || payloadLen == 0) {
    out.error = "Invalid license payload encoding";
    return false;
  }
  payloadBuf[payloadLen] = '\0';

  JsonDocument doc;
  if (deserializeJson(doc, reinterpret_cast<const char *>(payloadBuf)) != DeserializationError::Ok) {
    out.error = "Invalid license JSON payload";
    return false;
  }

  String keyDeviceId = normalizeHardwareId(String(doc["id"] | ""));
  String chipUpper = normalizeHardwareId(expectedChipId);
  String legacyUpper = normalizeHardwareId(legacyDeviceId);
  const bool matchesChip = chipUpper.length() > 0 && keyDeviceId == chipUpper;
  const bool matchesLegacy = legacyUpper.length() > 0 && keyDeviceId == legacyUpper;
  if (keyDeviceId.length() == 0 || (!matchesChip && !matchesLegacy)) {
    out.error = "License is bound to another device (" + (keyDeviceId.length() ? keyDeviceId : String("unknown")) + ")";
    return false;
  }

  const uint32_t upd = doc["upd"] | 0UL;
  const uint32_t buildYmd = cncParseBuildDateYmd(__DATE__);
  if (!cncLicenseUpdateWindowAllows(upd, buildYmd)) {
    out.updatesUntilYmd = upd;
    out.error = "Firmware build (" + String(buildYmd) + ") is newer than license update window (" + String(upd) + ")";
    return false;
  }

  const uint64_t exp = doc["exp"] | 0ULL;
  if (exp > 0) {
    bool clockValid = false;
    int64_t offsetMs = 0;
    if (xSemaphoreTake(telemetryStateMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
      clockValid = stagedState.wallClock.valid;
      offsetMs = stagedState.wallClock.offsetMs;
      xSemaphoreGive(telemetryStateMutex);
    }
    if (clockValid) {
      const uint64_t nowSec = static_cast<uint64_t>((static_cast<int64_t>(millis()) + offsetMs) / 1000LL);
      if (nowSec > exp) {
        out.expiresAt = exp;
        out.error = "License has expired";
        return false;
      }
    }
  }

  String featuresJson = "[";
  bool hasPro = false;
  bool hasAnyFeature = false;
  JsonArray fArr = doc["f"].as<JsonArray>();
  for (JsonVariant v : fArr) {
    String feat = String(v.as<const char *>() ? v.as<const char *>() : "");
    feat.trim();
    if (feat.length() == 0) continue;
    if (feat == "pro") hasPro = true;
    if (hasAnyFeature) featuresJson += ",";
    featuresJson += "\"" + jsonEscape(feat) + "\"";
    hasAnyFeature = true;
  }
  featuresJson += "]";

  out.valid = true;
  out.rawKey = rawKey;
  out.featuresJson = featuresJson;
  out.tier = hasPro ? "pro" : (hasAnyFeature ? "custom" : "free");
  out.expiresAt = exp;
  out.updatesUntilYmd = upd;
  out.error = "";
  return true;
}

void saveLicenseKeyToStorage(const String &rawKey) {
  licensePrefs.begin(kLicensePrefsNamespace, false);
  licensePrefs.putString(kLicensePrefsKey, rawKey);
  licensePrefs.end();
  if (sdMounted) {
    if (!SD_MMC.exists("/esp32-cnc")) {
      SD_MMC.mkdir("/esp32-cnc");
    }
    File f = SD_MMC.open(kLicenseSdPath, FILE_WRITE);
    if (f) {
      f.print(rawKey);
      f.close();
    }
  }
}

void clearLicenseKeyFromStorage() {
  licensePrefs.begin(kLicensePrefsNamespace, false);
  licensePrefs.remove(kLicensePrefsKey);
  licensePrefs.end();
  if (sdMounted && SD_MMC.exists(kLicenseSdPath)) {
    SD_MMC.remove(kLicenseSdPath);
  }
}

void loadLicenseState() {
  String storedKey;
  String source = "none";
  if (sdMounted && SD_MMC.exists(kLicenseSdPath)) {
    File f = SD_MMC.open(kLicenseSdPath, FILE_READ);
    if (f && !f.isDirectory()) {
      storedKey = f.readString();
      storedKey.trim();
      if (storedKey.length() > 0) source = "sd";
    }
    if (f) f.close();
  }
  if (storedKey.length() == 0) {
    licensePrefs.begin(kLicensePrefsNamespace, true);
    storedKey = licensePrefs.getString(kLicensePrefsKey, "");
    licensePrefs.end();
    storedKey.trim();
    if (storedKey.length() > 0) source = "nvs";
  }

  LicenseState verified;
  if (storedKey.length() > 0 && verifyOfflineLicenseKey(storedKey, deviceIdentity.chipId, deviceIdentity.deviceId, verified)) {
    verified.source = source;
    licenseState = verified;
    if (source == "sd") {
      licensePrefs.begin(kLicensePrefsNamespace, false);
      licensePrefs.putString(kLicensePrefsKey, storedKey);
      licensePrefs.end();
    }
  } else {
    licenseState = LicenseState{};
    licenseState.error = verified.error;
    licenseState.source = "none";
  }
}

String licenseStatusJson() {
  const uint32_t buildYmd = cncParseBuildDateYmd(__DATE__);
  String json = "{\"ok\":true,\"deviceId\":\"" + jsonEscape(deviceIdentity.deviceId) + "\"";
  json += ",\"chipId\":\"" + jsonEscape(deviceIdentity.chipId) + "\"";
  json += ",\"valid\":";
  json += licenseState.valid ? "true" : "false";
  json += ",\"tier\":\"" + jsonEscape(licenseState.tier) + "\"";
  json += ",\"features\":" + (licenseState.featuresJson.length() ? licenseState.featuresJson : String("[]"));
  json += ",\"expiresAt\":";
  json += licenseState.expiresAt > 0 ? String(static_cast<unsigned long>(licenseState.expiresAt)) : "null";
  json += ",\"updatesUntil\":";
  json += licenseState.updatesUntilYmd > 0 ? String(static_cast<unsigned long>(licenseState.updatesUntilYmd)) : "null";
  json += ",\"firmwareBuildYmd\":" + String(static_cast<unsigned long>(buildYmd));
  json += ",\"source\":\"" + jsonEscape(licenseState.source) + "\"";
  json += ",\"mockMode\":false";
  if (licenseState.error.length() > 0) {
    json += ",\"error\":\"" + jsonEscape(licenseState.error) + "\"";
  }
  json += "}";
  return json;
}

void handleLicenseGet() {
  server.send(200, "application/json", licenseStatusJson());
}

void handleLicensePost() {
  const String body = server.arg("plain");
  JsonDocument doc;
  if (deserializeJson(doc, body) != DeserializationError::Ok) {
    sendJsonError(400, "Invalid JSON payload");
    return;
  }
  String key = String(doc["key"] | "");
  key.trim();
  LicenseState candidate;
  if (!verifyOfflineLicenseKey(key, deviceIdentity.chipId, deviceIdentity.deviceId, candidate)) {
    sendJsonError(400, candidate.error.length() ? candidate.error : "Invalid license key");
    return;
  }
  saveLicenseKeyToStorage(candidate.rawKey);
  candidate.source = sdMounted ? "sd+nvs" : "nvs";
  licenseState = candidate;
  logSystemEvent("License activated tier=" + licenseState.tier);
  server.send(200, "application/json", licenseStatusJson());
}

void handleLicenseDelete() {
  clearLicenseKeyFromStorage();
  licenseState = LicenseState{};
  logSystemEvent("License cleared");
  server.send(200, "application/json", licenseStatusJson());
}

CncModuleRegistry cncModuleRegistry;

bool requireProFeature(const char *featureId) {
  if (cncLicenseFeaturesJsonGrants(licenseState.featuresJson.c_str(), licenseState.valid, featureId)) {
    return true;
  }
  JsonDocument doc;
  doc["ok"] = false;
  doc["code"] = "LICENSE_REQUIRED";
  doc["feature"] = featureId ? featureId : "";
  doc["error"] = String("Pro license required for feature: ") + (featureId ? featureId : "");
  String out;
  serializeJson(doc, out);
  server.send(403, "application/json", out);
  return false;
}

void handleModulesGet() {
  JsonDocument doc;
  const bool isProBuild = cncModuleRegistry.count() > 0;
  doc["ok"] = true;
  doc["edition"] = isProBuild ? "pro" : "core";
  doc["licenseValid"] = licenseState.valid;
  doc["tier"] = licenseState.tier;
  JsonArray arr = doc["modules"].to<JsonArray>();
  for (size_t i = 0; i < cncModuleRegistry.count(); ++i) {
    const ICncModule *mod = cncModuleRegistry.at(i);
    if (!mod) continue;
    const char *reqFeature = mod->requiredFeature();
    JsonObject o = arr.add<JsonObject>();
    o["id"] = mod->id() ? mod->id() : "";
    o["tier"] = reqFeature ? "pro" : "core";
    o["unlocked"] = !reqFeature || cncLicenseFeaturesJsonGrants(licenseState.featuresJson.c_str(), licenseState.valid, reqFeature);
  }
  String out;
  serializeJson(doc, out);
  server.send(200, "application/json", out);
}

void stopLaserBeamForSafety(const char *reason) {
  if (!laserFocusActive && !laserTestFireActive) return;
  laserFocusActive = false;
  laserFocusEndMs = 0;
  laserTestFireActive = false;
  laserTestFireEndMs = 0;
  String writeErr;
  const String offCmd = laserActiveOffCommand.length() > 0 ? laserActiveOffCommand : String("M5");
  writeControllerLine(offCmd, ControllerCommandClass::SafetyStop, true, writeErr);
  if (offCmd != "M5") {
    writeControllerLine("M5", ControllerCommandClass::SafetyStop, true, writeErr);
  }
  if (laserActiveAirAssist) {
    writeControllerLine("M9", ControllerCommandClass::SafetyStop, true, writeErr);
    laserActiveAirAssist = false;
  }
  laserLastCommand = offCmd;
  logSystemEvent(String("laser beam off: ") + (reason ? reason : "safety"));
}

void processLaserBeamSafety() {
  if (!laserFocusActive && !laserTestFireActive) return;
  const unsigned long now = millis();
  if (jobIsActive() || jogIsActive()) {
    stopLaserBeamForSafety("motion active");
    return;
  }
  if (laserTestFireActive && static_cast<long>(now - laserTestFireEndMs) >= 0) {
    stopLaserBeamForSafety("test-fire complete");
    return;
  }
  if (laserFocusActive && static_cast<long>(now - laserFocusEndMs) >= 0) {
    stopLaserBeamForSafety("focus timeout");
  }
}

String laserStatusJson() {
  processLaserBeamSafety();
  const unsigned long now = millis();
  unsigned long testRemainingMs = 0;
  if (laserTestFireActive && static_cast<long>(laserTestFireEndMs - now) > 0) {
    testRemainingMs = laserTestFireEndMs - now;
  }
  JsonDocument doc;
  doc["ok"] = true;
  doc["focusActive"] = laserFocusActive;
  doc["testFireActive"] = laserTestFireActive;
  doc["testFireRemainingMs"] = testRemainingMs;
  doc["lastCommand"] = laserLastCommand;
  String out;
  serializeJson(doc, out);
  return out;
}

bool checkLaserIdlePermission() {
  String commError;
  if (!checkCommandPermission(ControllerCommandClass::OrdinarySync, commError)) {
    sendJsonError(503, commError);
    return false;
  }
  if (otaActive || jobIsActive() || jogIsActive() ||
      jobStatus.state == JobRunnerState::RecoveryRequired ||
      operatorStopLatchBlocksMotion()) {
    sendJsonError(409, "Laser beam control requires an idle, unlocked controller");
    return false;
  }
  return true;
}

void handleLaserStatusGet() {
  server.send(200, "application/json", laserStatusJson());
}

void handleLaserOffPost() {
  if (!requireProFeature("laser")) return;
  if (laserFocusActive || laserTestFireActive) {
    stopLaserBeamForSafety("operator off");
  } else {
    String writeErr;
    writeControllerLine("M5", ControllerCommandClass::SafetyStop, true, writeErr);
    laserLastCommand = "M5";
  }
  server.send(200, "application/json", laserStatusJson());
}

void handleLaserFocusPost() {
  if (!requireProFeature("laser")) return;
  if (!server.hasArg("plain")) {
    sendJsonError(400, "missing JSON body");
    return;
  }
  const String body = server.arg("plain");
  if (body.indexOf("\"active\"") < 0) {
    sendJsonError(400, "missing active boolean field");
    return;
  }
  const bool activate = extractJsonBool(body, "active", false);
  if (!activate) {
    stopLaserBeamForSafety("focus off");
    if (laserLastCommand.length() == 0) {
      String writeErr;
      writeControllerLine("M5", ControllerCommandClass::SafetyStop, true, writeErr);
      laserLastCommand = "M5";
    }
    server.send(200, "application/json", laserStatusJson());
    return;
  }
  if (!checkLaserIdlePermission()) return;
  int powerS = extractJsonInt(body, "powerS", 3);
  if (powerS < 0) powerS = 0;
  if (powerS > 10000) powerS = 10000;
  String command = extractJsonString(body, "command");
  command.toUpperCase();
  command.trim();
  if (command != "M106") command = "M3";
  const bool autoAirAssist = extractJsonBool(body, "autoAirAssist", false);
  String focusMode = extractJsonString(body, "focusMode");
  focusMode.toLowerCase();
  const float focusHeightMm = extractJsonFloat(body, "focusHeightMm", 0.0f);

  String resp;
  if (focusMode == "auto" && isfinite(focusHeightMm) && fabsf(focusHeightMm) > 0.001f) {
    sendMarlinControlCommand("G90", resp);
    sendMarlinControlCommand("G0 Z" + String(focusHeightMm, 2) + " F600", resp);
  }
  laserActiveOffCommand = (command == "M106") ? "M107" : "M5";
  laserActiveAirAssist = autoAirAssist;
  if (autoAirAssist) {
    sendMarlinControlCommand("M8", resp);
  }
  const String beamCmd = command + " S" + String(powerS);
  if (!sendMarlinControlCommand(beamCmd, resp)) {
    stopLaserBeamForSafety("focus send failed");
    sendJsonError(502, "Failed to send laser focus command to controller");
    return;
  }
  laserFocusActive = true;
  laserFocusEndMs = millis() + kLaserFocusMaxDurationMs;
  laserTestFireActive = false;
  laserTestFireEndMs = 0;
  laserLastCommand = beamCmd;
  server.send(200, "application/json", laserStatusJson());
}

void handleLaserTestFirePost() {
  if (!requireProFeature("laser")) return;
  if (!checkLaserIdlePermission()) return;
  const String body = server.hasArg("plain") ? server.arg("plain") : String("{}");
  int powerS = extractJsonInt(body, "powerS", 5);
  if (powerS < 0) powerS = 0;
  if (powerS > 10000) powerS = 10000;
  int durationMs = extractJsonInt(body, "durationMs", 250);
  if (durationMs < 50) durationMs = 50;
  if (durationMs > static_cast<int>(kLaserTestFireMaxDurationMs)) {
    durationMs = static_cast<int>(kLaserTestFireMaxDurationMs);
  }
  String command = extractJsonString(body, "command");
  command.toUpperCase();
  command.trim();
  if (command != "M106") command = "M3";

  laserActiveOffCommand = (command == "M106") ? "M107" : "M5";
  laserActiveAirAssist = false;
  const String beamCmd = command + " S" + String(powerS);
  String resp;
  if (!sendMarlinControlCommand(beamCmd, resp)) {
    stopLaserBeamForSafety("test-fire send failed");
    sendJsonError(502, "Failed to send laser test-fire command to controller");
    return;
  }
  laserTestFireActive = true;
  laserTestFireEndMs = millis() + static_cast<unsigned long>(durationMs);
  laserFocusActive = false;
  laserFocusEndMs = 0;
  laserLastCommand = beamCmd;
  server.send(200, "application/json", laserStatusJson());
}

String sanitizeVendorId(const String &raw) {
  String out;
  for (size_t i = 0; i < raw.length() && out.length() < 32; ++i) {
    char c = raw[i];
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_') {
      out += c;
    }
  }
  return out;
}

String sanitizeApSsid(const String &raw) {
  String s = raw;
  s.trim();
  String out;
  for (size_t i = 0; i < s.length() && out.length() < 31; ++i) {
    const unsigned char c = static_cast<unsigned char>(s[i]);
    if (c >= 0x20 && c <= 0x7E) out += static_cast<char>(c);
  }
  return out.length() > 0 ? out : String(kSetupApSsid);
}

String sanitizeHexColor(const String &raw) {
  String s = raw;
  s.trim();
  if (s.length() != 4 && s.length() != 7) return "";
  if (s[0] != '#') return "";
  for (size_t i = 1; i < s.length(); ++i) {
    const char c = s[i];
    const bool ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
    if (!ok) return "";
  }
  return s;
}

void loadBrandConfig() {
  brandConfig = BrandConfig{};
  if (!sdMounted || !SD_MMC.exists(kBrandConfigPath)) {
    return;
  }
  File f = SD_MMC.open(kBrandConfigPath, FILE_READ);
  if (!f || f.isDirectory()) {
    if (f) f.close();
    return;
  }
  JsonDocument doc;
  const DeserializationError err = deserializeJson(doc, f);
  f.close();
  if (err != DeserializationError::Ok) {
    return;
  }
  brandConfig.vendorId = sanitizeVendorId(String(doc["vendorId"] | ""));
  String name = String(doc["brandName"] | "");
  name.trim();
  if (name.length() > 0) brandConfig.brandName = name.substring(0, 64);
  String tag = String(doc["tagline"] | "");
  tag.trim();
  brandConfig.tagline = tag.substring(0, 96);
  brandConfig.accentColor = sanitizeHexColor(String(doc["accentColor"] | ""));
  String skin = String(doc["defaultSkin"] | "");
  skin.trim();
  brandConfig.defaultSkin = skin.substring(0, 32);
  brandConfig.defaultApSsid = sanitizeApSsid(String(doc["defaultApSsid"] | kSetupApSsid));
  String sup = String(doc["supportUrl"] | "");
  sup.trim();
  brandConfig.supportUrl = sup.substring(0, 200);
  String upg = String(doc["upgradeUrl"] | "");
  upg.trim();
  if (upg.length() > 0) brandConfig.upgradeUrl = upg.substring(0, 200);
  brandConfig.source = "sd";
}

String brandConfigJson() {
  JsonDocument doc;
  doc["ok"] = true;
  doc["vendorId"] = brandConfig.vendorId;
  doc["brandName"] = brandConfig.brandName;
  doc["tagline"] = brandConfig.tagline;
  doc["accentColor"] = brandConfig.accentColor;
  doc["defaultSkin"] = brandConfig.defaultSkin;
  doc["defaultApSsid"] = brandConfig.defaultApSsid;
  doc["supportUrl"] = brandConfig.supportUrl;
  doc["upgradeUrl"] = brandConfig.upgradeUrl;
  doc["source"] = brandConfig.source;
  String out;
  serializeJson(doc, out);
  return out;
}

void handleBrandGet() {
  server.send(200, "application/json", brandConfigJson());
}

void handleDeviceUpdate() {
  if (jobIsActive()) {
    sendJsonError(409, "Device address can be changed only when the machine is idle.");
    return;
  }

  const String body = server.arg("plain");
  String hostname = extractJsonString(body, "hostname");
  String friendlyName = extractJsonString(body, "friendlyName");
  hostname.trim();
  friendlyName.trim();
  if (hostname.length() == 0 || friendlyName.length() == 0 || friendlyName.length() > 64) {
    sendJsonError(400, "hostname and friendlyName are required; friendlyName is limited to 64 characters");
    return;
  }

  hostname = sanitizeDeviceHostname(hostname, deviceIdentity.deviceId);
  const bool requiresRestart = hostname != deviceIdentity.hostname ||
                               friendlyName != deviceIdentity.friendlyName;
  saveDeviceIdentityToNvs(hostname, friendlyName);

  String sdWarning;
  const bool sdConfigWritten = writeDeviceConfigToSd(hostname, friendlyName, sdWarning);
  String json = "{\"ok\":true,\"requiresRestart\":";
  json += requiresRestart ? "true" : "false";
  json += ",\"sdConfigWritten\":";
  json += sdConfigWritten ? "true" : "false";
  if (sdWarning.length() > 0) json += ",\"warning\":\"" + jsonEscape(sdWarning) + "\"";
  json += ",\"device\":{\"hostname\":\"" + jsonEscape(hostname);
  json += "\",\"friendlyName\":\"" + jsonEscape(friendlyName);
  json += "\",\"localUrl\":\"http://" + jsonEscape(hostname) + ".local";
  json += "\",\"bleName\":\"" + jsonEscape(pendingBluetoothName(hostname)) + "\"}}";
  server.send(200, "application/json", json);
}

void handleSystemRestart() {
  if (jobIsActive() || jobWaitingForOk || jogIsActive() || otaActive || priorityCommandCount > 0) {
    sendJsonError(409, "Restart is allowed only when the machine is idle.");
    return;
  }
  rebootAtMs = millis() + 1000;
  server.send(202, "application/json", "{\"ok\":true,\"restarting\":true}");
}

void handleHealth() {
  String json = "{";
  json += "\"firmware\":\"";
  json += kFirmwareName;
  json += "\",\"firmwareVersion\":\"";
  json += firmwareVersion;
  json += "\",\"buildDate\":\"";
  json += buildDate;
  json += "\",\"buildTime\":\"";
  json += buildTime;
  json += "\",\"uptimeMs\":";
  json += String(millis());
  json += ",\"freeHeap\":";
  json += String(ESP.getFreeHeap());
  json += ",\"flashSize\":";
  json += String(ESP.getFlashChipSize());
  json += ",\"sketchSize\":";
  json += String(ESP.getSketchSize());
  json += ",\"freeSketchSpace\":";
  json += String(ESP.getFreeSketchSpace());
  json += ",\"baudrate\":";
  json += String(currentControllerBaudrate());
  json += ",\"controllerType\":\"";
  json += currentControllerTypeName();
  json += "\"";
  json += ",\"wifiMode\":\"";
  json += activeWifiMode;
  json += "\",\"ipAddress\":\"";
  json += currentIpAddress();
  json += "\",\"ssid\":\"";
  json += jsonEscape(activeWifiSsid);
  json += "\",\"staConnected\":";
  json += wifiStaConnected() ? "true" : "false";
  json += ",\"staIp\":\"";
  json += wifiStaConnected() ? WiFi.localIP().toString() : "";
  json += "\",\"hostname\":\"";
  json += jsonEscape(deviceIdentity.hostname);
  json += "\"";
  if (wifiStaConnected()) {
    json += ",\"rssi\":";
    json += String(WiFi.RSSI());
  }
  json += ",\"sdMounted\":";
  json += sdMounted ? "true" : "false";
  json += ",\"sdCardType\":\"";
  json += sdCardTypeName();
  json += "\",\"sdTotalBytes\":";
  json += String(sdMounted ? SD_MMC.totalBytes() : 0);
  json += ",\"sdUsedBytes\":";
  json += String(sdMounted ? SD_MMC.usedBytes() : 0);
  json += ",\"sdFreeBytes\":";
  if (sdMounted) {
    const uint64_t total = SD_MMC.totalBytes();
    const uint64_t used = SD_MMC.usedBytes();
    json += String(total > used ? total - used : 0);
  } else {
    json += "0";
  }
  json += "}";

  server.send(200, "application/json", json);
}

bool extractGcodeIntegerWord(const String &line, char wanted, int &value) {
  String upper = line;
  upper.toUpperCase();
  for (int i = 0; i < upper.length(); ++i) {
    if (upper[i] != wanted) continue;
    if (i > 0 && upper[i - 1] >= 'A' && upper[i - 1] <= 'Z') continue;
    int cursor = i + 1;
    while (cursor < upper.length() && upper[cursor] == ' ') ++cursor;
    const int numberStart = cursor;
    while (cursor < upper.length() && upper[cursor] >= '0' && upper[cursor] <= '9') ++cursor;
    if (cursor == numberStart) continue;
    if (cursor < upper.length() && (upper[cursor] == '.' || upper[cursor] == '+' || upper[cursor] == '-')) continue;
    value = upper.substring(numberStart, cursor).toInt();
    return true;
  }
  return false;
}

bool gcodeHasM6(const String &line) {
  String upper = line;
  upper.toUpperCase();
  for (int i = 0; i < upper.length(); ++i) {
    if (upper[i] != 'M') continue;
    int cursor = i + 1;
    while (cursor < upper.length() && upper[cursor] == ' ') ++cursor;
    const int numberStart = cursor;
    while (cursor < upper.length() && upper[cursor] >= '0' && upper[cursor] <= '9') ++cursor;
    if (cursor == numberStart) continue;
    if (cursor < upper.length() && upper[cursor] == '.') continue;
    if (upper.substring(numberStart, cursor).toInt() == 6) return true;
  }
  return false;
}

bool gcodeIsStandaloneToolSelect(const String &line, int &toolNumber) {
  String upper = line;
  upper.trim();
  upper.toUpperCase();
  if (!upper.startsWith("T") || !extractGcodeIntegerWord(upper, 'T', toolNumber)) return false;
  int cursor = 1;
  while (cursor < upper.length() && upper[cursor] == ' ') ++cursor;
  while (cursor < upper.length() && upper[cursor] >= '0' && upper[cursor] <= '9') ++cursor;
  while (cursor < upper.length() && upper[cursor] == ' ') ++cursor;
  return cursor == upper.length();
}

bool beginToolChange(const String &line) {
  int requestedTool = jobStatus.selectedToolNumber;
  extractGcodeIntegerWord(line, 'T', requestedTool);
  jobStatus.selectedToolNumber = requestedTool;
  jobStatus.toolChangeToolNumber = requestedTool;
  jobStatus.toolChangePending = true;
  jobStatus.toolChangeReady = false;
  jobStatus.toolChangeZZeroCompleted = false;
  jobStatus.toolChangeParked = false;
  jobStatus.toolChangeToolConfirmed = false;
  jobStatus.toolChangeRouterReadyConfirmed = false;
  jobStatus.toolChangePhase = "TOOL_CHANGE_REQUESTED";
  jobStatus.toolChangeReturnPositionCaptured = false;
  jobStatus.toolChangeLine = jobStatus.currentLineNumber;
  jobStatus.toolChangeCommand = line;
  jobStatus.toolChangeHandling = toolChangeSettings.handling;
  jobStatus.toolChangeZZeroMethod = toolChangeSettings.zZeroMethod;
  jobStatus.pauseRequested = true;
  jobStatus.stopRequested = false;
  jobStatus.state = JobRunnerState::Pausing;
  jobStatus.streamingPausedReason = "M6 received. Finishing queued motion before tool change.";
  if (jobFile) jobFile.close();
  jobWaitingForOk = false;
  jobResponseBuffer = "";

  clearPriorityCommands();
  if (!appendPriorityCommand("M400") || !appendPriorityCommand("M5")) {
    setJobError("Tool-change stop sequence is too large for priority queue");
    return false;
  }
  appendSafeOffPriorityCommands();

  if (toolChangeSettings.handling == "park") {
    String parkError;
    if (!machineFrame.absoluteFromHome || !machineFrame.machineValid) {
      jobStatus.toolChangeHandling = "pause";
      logJobEvent("tool change park skipped: absolute machine frame is unavailable");
    } else if (!toolChangeParkIsWithinMachine(parkError)) {
      jobStatus.toolChangeHandling = "pause";
      logJobEvent("tool change park skipped: " + parkError);
    } else {
      const String parkCommands[] = {
          "M114", "G21", "G90",
          "G53 G0 Z" + String(toolChangeSettings.parkMachineZ, 3) + " F" + String(kJobStartZFeed, 0),
          "M400",
          "G53 G0 X" + String(toolChangeSettings.parkMachineX, 3) +
              " Y" + String(toolChangeSettings.parkMachineY, 3) +
              " F" + String(jobStatus.travelFeedMmMin, 0),
          "M400", "G54",
      };
      for (const String &command : parkCommands) {
        if (!appendPriorityCommand(command)) {
          setJobError("Tool-change park sequence is too large for priority queue");
          return false;
        }
      }
    }
  }
  jobStatus.lastPriorityCommand = "";
  jobStatus.lastPriorityResponse = "";
  jobStatus.lastPriorityError = "";
  if (!persistToolChangeTransition()) {
    setJobError("could not persist requested tool-change state");
    return false;
  }
  logJobEvent("tool change requested: " + line + " line=" + String(jobStatus.toolChangeLine));
  touchJobStatus();
  return true;
}

void handleToolChangeSettingsGet() {
  server.send(200, "application/json", "{\"ok\":true,\"settings\":" + toolChangeSettingsJson() + "}");
}

void handleToolChangeSettingsPut() {
  if (jobIsActive() || jobWaitingForOk || jogIsActive() || priorityCommandCount > 0) {
    sendJsonError(409, "Tool-change settings can be changed only when the machine is idle.");
    return;
  }
  if (!server.hasArg("plain")) {
    sendJsonError(400, "missing JSON body");
    return;
  }
  const String body = server.arg("plain");
  String handling = extractJsonString(body, "handling");
  String zZeroMethod = extractJsonString(body, "zZeroMethod");
  handling.toLowerCase();
  zZeroMethod.toLowerCase();
  const bool touchPlateEnabled = extractJsonBool(body, "touchPlateEnabled", false);
  const float parkX = extractJsonFloat(body, "parkMachineX", NAN);
  const float parkY = extractJsonFloat(body, "parkMachineY", NAN);
  const float parkZ = extractJsonFloat(body, "parkMachineZ", NAN);
  const float plateThickness = extractJsonFloat(body, "touchPlateThickness", NAN);
  const float probeDistance = extractJsonFloat(body, "touchPlateProbeDistance", NAN);
  const float probeFeed = extractJsonFloat(body, "touchPlateProbeFeed", NAN);
  const float retractDistance = extractJsonFloat(body, "touchPlateRetractDistance", NAN);
  if (handling != "pause" && handling != "park") {
    sendJsonError(400, "handling must be pause or park");
    return;
  }
  if (zZeroMethod != "manual" && zZeroMethod != "touchplate") {
    sendJsonError(400, "zZeroMethod must be manual or touchplate");
    return;
  }
  if (zZeroMethod == "touchplate" && !touchPlateEnabled) {
    sendJsonError(400, "touchplate Z zero requires an enabled touch plate");
    return;
  }
  if (!isfinite(parkX) || !isfinite(parkY) || !isfinite(parkZ) ||
      parkX < machineXMin() || parkX > machineXMax() ||
      parkY < machineYMin() || parkY > machineYMax() ||
      parkZ < machineZMin() || parkZ > machineZMax()) {
    sendJsonError(400, "tool-change position is outside configured machine limits");
    return;
  }
  if (!isfinite(plateThickness) || plateThickness < 0.01f || plateThickness > 100.0f ||
      !isfinite(probeDistance) || probeDistance < 0.1f || probeDistance > 200.0f ||
      !isfinite(probeFeed) || probeFeed < 1.0f || probeFeed > 1000.0f ||
      !isfinite(retractDistance) || retractDistance < 0.1f || retractDistance > 20.0f) {
    sendJsonError(400, "touch-plate values are outside allowed limits");
    return;
  }
  toolChangeSettings.handling = handling;
  toolChangeSettings.parkMachineX = parkX;
  toolChangeSettings.parkMachineY = parkY;
  toolChangeSettings.parkMachineZ = parkZ;
  toolChangeSettings.zZeroMethod = zZeroMethod;
  toolChangeSettings.touchPlateEnabled = touchPlateEnabled;
  toolChangeSettings.touchPlateThickness = plateThickness;
  toolChangeSettings.touchPlateProbeDistance = probeDistance;
  toolChangeSettings.touchPlateProbeFeed = probeFeed;
  toolChangeSettings.touchPlateRetractDistance = retractDistance;
  if (body.indexOf("\"safeOffCommands\"") >= 0) {
    toolChangeSettings.safeOffCommands = sanitizeSafeOffCommands(extractJsonString(body, "safeOffCommands"));
  }
  saveToolChangeSettings();
  server.send(200, "application/json", "{\"ok\":true,\"settings\":" + toolChangeSettingsJson() + "}");
}

void handleMachineInfo() {
  server.send(200, "application/json", machineProfileJson());
}

String controllerConfigJson() {
  const IControllerAdapter &adapter = activeControllerAdapter();
  const ControllerCapabilities caps = activeControllerCapabilities();
  const String activeIdentity = machineProfile.firmwareName.length() > 0
                                    ? machineProfile.firmwareName
                                    : controllerConfigState.identity;
  String json = "{\"ok\":true,\"mode\":\"";
  json += controllerSelectionModeToCStr(controllerConfigState.mode);
  json += "\",\"selectedType\":\"";
  json += controllerTypeToCStr(controllerConfigState.selectedType);
  json += "\",\"activeType\":\"";
  json += adapter.typeName();
  json += "\",\"type\":\"";
  json += adapter.typeName();
  json += "\",\"detectedType\":\"";
  json += controllerConfigState.detectedType == ControllerType::Auto
              ? "unknown"
              : controllerTypeToCStr(controllerConfigState.detectedType);
  json += "\",\"identity\":\"";
  json += jsonEscape(activeIdentity);
  json += "\",\"baudrate\":";
  json += String(controllerConfigState.activeBaudrate);
  json += ",\"configuredBaudrate\":";
  json += String(controllerConfigState.configuredBaudrate);
  json += ",\"motionState\":\"";
  json += controllerMotionStateToCStr(controllerConfigState.motionState);
  json += "\",\"commandAcknowledged\":";
  json += controllerConfigState.commandAcknowledged ? "true" : "false";
  json += ",\"motionComplete\":";
  json += controllerConfigState.motionComplete ? "true" : "false";
  json += ",\"capabilities\":";
  json += controllerCapabilitiesJson(caps);
  json += ",\"supportedControllers\":[\"marlin\",\"grbl\"]";
  json += "}";
  return json;
}

bool probeControllerBaud(uint32_t baud, ControllerType expected, String &outResponse) {
  Serial.updateBaudRate(baud);
  delay(20);
  drainMarlinInput();
  if (expected == ControllerType::Grbl) {
    Serial.write('?');
    delay(40);
    String qResp;
    while (Serial.available() > 0) qResp += static_cast<char>(Serial.read());
    if (detectControllerTypeFromResponse(qResp.c_str()) == ControllerType::Grbl) {
      outResponse = qResp;
      return true;
    }
    const char *idLine = "$I\n";
    Serial.write(reinterpret_cast<const uint8_t *>(idLine), 3);
  } else {
    const char *idLine = "M115\n";
    Serial.write(reinterpret_cast<const uint8_t *>(idLine), 5);
  }
  const uint32_t start = millis();
  String resp;
  while (millis() - start < 900) {
    while (Serial.available() > 0) {
      resp += static_cast<char>(Serial.read());
    }
    if (detectControllerTypeFromResponse(resp.c_str()) == expected) {
      outResponse = resp;
      return true;
    }
    delay(5);
  }
  return false;
}

ControllerType performControllerAutoDetect(uint32_t &detectedBaud) {
  controllerConfigState.autoDetectInProgress = true;
  const uint32_t origBaud = controllerConfigState.activeBaudrate;
  String resp;
  ControllerType found = ControllerType::Auto;
  if (probeControllerBaud(115200, ControllerType::Grbl, resp)) {
    found = ControllerType::Grbl;
    detectedBaud = 115200;
  } else if (probeControllerBaud(250000, ControllerType::Marlin, resp)) {
    found = ControllerType::Marlin;
    detectedBaud = 250000;
  } else {
    Serial.updateBaudRate(origBaud);
    detectedBaud = origBaud;
  }
  controllerConfigState.autoDetectInProgress = false;
  controllerConfigState.detectedType = found;
  return found;
}

void handleControllerGet() {
  server.send(200, "application/json", controllerConfigJson());
}

void handleControllerPost() {
  if (machineDiscoveryState != MachineDiscoveryState::Idle || machineDiscoveryTransportBusy()) {
    sendJsonError(409, "controller configuration requires idle transport");
    return;
  }
  if (!server.hasArg("plain")) {
    sendJsonError(400, "missing JSON body");
    return;
  }
  JsonDocument doc;
  if (deserializeJson(doc, server.arg("plain")) != DeserializationError::Ok) {
    sendJsonError(400, "invalid JSON body");
    return;
  }
  if (doc["mode"].is<const char *>()) {
    controllerConfigState.mode = parseControllerSelectionMode(doc["mode"].as<const char *>());
  }
  if (doc["type"].is<const char *>()) {
    controllerConfigState.selectedType = parseControllerType(doc["type"].as<const char *>());
    if (controllerConfigState.selectedType == ControllerType::Auto) {
      controllerConfigState.mode = ControllerSelectionMode::Auto;
    }
  }
  if (doc["baudrate"].is<uint32_t>()) {
    const uint32_t reqBaud = doc["baudrate"].as<uint32_t>();
    if (reqBaud != 0 && reqBaud != 115200 && reqBaud != 250000) {
      sendJsonError(400, "baudrate must be 0 (auto), 115200, or 250000");
      return;
    }
    controllerConfigState.configuredBaudrate = reqBaud;
  }
  if (controllerConfigState.selectedType != ControllerType::Auto) {
    controllerConfigState.activeType = controllerConfigState.selectedType;
  }
  const uint32_t nextBaud = resolveControllerBaudrate(
      controllerConfigState.activeType, controllerConfigState.configuredBaudrate);
  if (nextBaud != controllerConfigState.activeBaudrate) {
    controllerConfigState.activeBaudrate = nextBaud;
    Serial.updateBaudRate(nextBaud);
  }
  controllerConfigState.identity = activeControllerAdapter().defaultIdentity();
  machineProfile.available = false;
  machineProfile.firmwareName = "";
  machineDiscoveryPending = true;
  saveControllerConfig();
  stageTelemetryUpdates();
  server.send(200, "application/json", controllerConfigJson());
}

void handleControllerDetect() {
  if (machineDiscoveryState != MachineDiscoveryState::Idle || machineDiscoveryTransportBusy()) {
    sendJsonError(409, "controller detection requires idle transport");
    return;
  }
  uint32_t detectedBaud = controllerConfigState.activeBaudrate;
  const ControllerType detected = performControllerAutoDetect(detectedBaud);
  if (detected != ControllerType::Auto) {
    controllerConfigState.activeType = detected;
    controllerConfigState.activeBaudrate = resolveControllerBaudrate(
        detected, controllerConfigState.configuredBaudrate);
    Serial.updateBaudRate(controllerConfigState.activeBaudrate);
    controllerConfigState.identity = activeControllerAdapter().defaultIdentity();
    machineDiscoveryPending = true;
    saveControllerConfig();
  }
  stageTelemetryUpdates();
  server.send(200, "application/json", controllerConfigJson());
}

void handleMachineRefresh() {
  if (machineDiscoveryState != MachineDiscoveryState::Idle) {
    server.send(202, "application/json", machineProfileJson());
    return;
  }
  if (machineDiscoveryTransportBusy()) {
    sendJsonError(409, "machine discovery requires idle Marlin transport");
    return;
  }
  machineDiscoveryPending = true;
  machineProfile.refreshing = true;
  server.send(202, "application/json", "{\"ok\":true,\"message\":\"M115 discovery queued\"}");
}

bool machineConfigurationBusy() {
  return machineDiscoveryState != MachineDiscoveryState::Idle || machineDiscoveryTransportBusy();
}

bool validatedMachineValue(float value, float minimum, float maximum) {
  return isfinite(value) && value >= minimum && value <= maximum;
}

void handleMachineApply() {
  if (machineConfigurationBusy()) {
    sendJsonError(409, "machine configuration requires idle Marlin transport");
    return;
  }
  if (!server.hasArg("plain")) {
    sendJsonError(400, "missing JSON body");
    return;
  }
  const String body = server.arg("plain");
  String group = extractJsonString(body, "group");
  group.toUpperCase();
  String command;
  if (group == "M92" || group == "M203" || group == "M201") {
    const float x = extractJsonFloat(body, "x", NAN);
    const float y = extractJsonFloat(body, "y", NAN);
    const float z = extractJsonFloat(body, "z", NAN);
    const float minimum = group == "M201" ? 1.0f : 0.01f;
    const float maximum = group == "M92" ? 100000.0f : (group == "M203" ? 2000.0f : 100000.0f);
    if (!validatedMachineValue(x, minimum, maximum) || !validatedMachineValue(y, minimum, maximum) ||
        !validatedMachineValue(z, minimum, maximum)) {
      sendJsonError(400, group + " X/Y/Z values are missing or outside allowed range");
      return;
    }
    command = group + " X" + String(x, 4) + " Y" + String(y, 4) + " Z" + String(z, 4);
  } else if (group == "M204") {
    const float p = extractJsonFloat(body, "p", NAN);
    const float r = extractJsonFloat(body, "r", NAN);
    const float t = extractJsonFloat(body, "t", NAN);
    if (!validatedMachineValue(p, 1.0f, 100000.0f) || !validatedMachineValue(r, 1.0f, 100000.0f) ||
        !validatedMachineValue(t, 1.0f, 100000.0f)) {
      sendJsonError(400, "M204 P/R/T values are missing or outside allowed range");
      return;
    }
    command = "M204 P" + String(p, 2) + " R" + String(r, 2) + " T" + String(t, 2);
  } else {
    sendJsonError(400, "editable group must be M92, M203, M201, or M204");
    return;
  }

  drainMarlinInput();
  const MarlinCommandResult res = executeSynchronousCommand(command, 3000, ControllerCommandClass::OrdinarySync, true);
  if (!res.success) {
    sendJsonError(502, "Marlin rejected " + command + ": " + res.response);
    return;
  }
  String json = "{\"ok\":true,\"command\":\"" + jsonEscape(command) + "\",\"response\":\"" + jsonEscape(res.response) + "\"}";
  server.send(200, "application/json", json);
}

void handleMachineSave() {
  if (machineConfigurationBusy()) {
    sendJsonError(409, "M500 requires idle Marlin transport");
    return;
  }
  drainMarlinInput();
  const MarlinCommandResult res = executeSynchronousCommand("M500", 5000, ControllerCommandClass::OrdinarySync, true);
  if (!res.success) {
    sendJsonError(502, "M500 failed: " + res.response);
    return;
  }
  server.send(200, "application/json", "{\"ok\":true,\"command\":\"M500\",\"message\":\"Changes saved to Marlin EEPROM\"}");
}

String marlinLogEntryJson(const MarlinLogEntry &entry) {
  String json = "{\"id\":";
  json += String(entry.id);
  json += ",\"time\":\"";
  json += String(entry.timeMs);
  json += "\",\"direction\":\"";
  json += jsonEscape(entry.direction);
  json += "\",\"priority\":";
  json += entry.priority ? "true" : "false";
  json += ",\"text\":\"";
  json += jsonEscape(entry.text);
  json += "\",\"level\":\"";
  json += jsonEscape(entry.level);
  json += "\"}";
  return json;
}

void handleMarlinLog() {
  const uint32_t afterId = server.hasArg("after") ? static_cast<uint32_t>(server.arg("after").toInt()) : 0;
  String json = "{\"ok\":true,\"entries\":[";
  bool first = true;
  for (size_t i = 0; i < marlinLogCount; ++i) {
    const size_t index = (marlinLogNext + kMarlinLogSize - marlinLogCount + i) % kMarlinLogSize;
    const MarlinLogEntry &entry = marlinLog[index];
    if (entry.id <= afterId) continue;
    if (!first) json += ",";
    json += marlinLogEntryJson(entry);
    first = false;
  }
  const uint32_t latestId = nextMarlinLogId > 0 ? nextMarlinLogId - 1 : 0;
  json += "],\"latestId\":";
  json += String(latestId);
  json += ",\"nextId\":";
  json += String(latestId + 1);
  json += ",\"lastCritical\":";
  if (lastCriticalMarlinMessage.length() > 0) {
    json += "\"";
    json += jsonEscape(lastCriticalMarlinMessage);
    json += "\"";
  } else {
    json += "null";
  }
  json += "}";
  server.send(200, "application/json", json);
}

void sendJsonError(int status, const String &message) {
  String json = "{\"ok\":false,\"error\":\"";
  json += jsonEscape(message);
  json += "\"}";
  server.send(status, "application/json", json);
}

String wsCommandPayloadDigest(const String &payloadJson) {
  uint8_t digest[32];
  mbedtls_sha256_ret(reinterpret_cast<const unsigned char *>(payloadJson.c_str()),
                     payloadJson.length(), digest, 0);
  return bytesToHex(digest, sizeof(digest));
}

String operatorPinDigest(const String &pin) {
  const String material = deviceIdentity.deviceId + ":" + pin;
  uint8_t digest[32];
  mbedtls_sha256_ret(reinterpret_cast<const unsigned char *>(material.c_str()),
                     material.length(), digest, 0);
  return bytesToHex(digest, sizeof(digest));
}

String operatorBrowserDigest(const String &browserId) {
  const String material = deviceIdentity.deviceId + ":browser:" + browserId;
  uint8_t digest[32];
  mbedtls_sha256_ret(reinterpret_cast<const unsigned char *>(material.c_str()),
                     material.length(), digest, 0);
  return bytesToHex(digest, sizeof(digest));
}

bool validOperatorBrowserId(const String &browserId) {
  if (browserId.length() != 64) return false;
  for (size_t i = 0; i < browserId.length(); ++i) {
    const char value = browserId[i];
    if (!((value >= '0' && value <= '9') || (value >= 'a' && value <= 'f'))) return false;
  }
  return true;
}

bool validOperatorPin(const String &pin) {
  if (pin.length() < 6 || pin.length() > 12) return false;
  for (size_t i = 0; i < pin.length(); ++i) {
    if (pin[i] < '0' || pin[i] > '9') return false;
  }
  return true;
}

bool operatorSessionActive() {
  if (operatorSessionToken.length() == 0) return false;
  if (millis() - operatorSessionLastSeenMs <= kOperatorLeaseMs) return true;
  operatorOtaUnlockedUntilMs = 0;
  return false;
}

String operatorRequestToken() {
  String cookie = server.header("Cookie");
  const String marker = "cnc_operator=";
  int start = cookie.indexOf(marker);
  if (start < 0) return "";
  start += marker.length();
  int end = cookie.indexOf(';', start);
  if (end < 0) end = cookie.length();
  String token = cookie.substring(start, end);
  token.trim();
  return token;
}

bool operatorRequestAuthorized(bool refreshLease = true) {
  const String token = operatorRequestToken();
  if (token.length() == 0 || operatorSessionToken.length() == 0 || token != operatorSessionToken) return false;
  if (!operatorSessionActive()) return false;
  if (refreshLease) operatorSessionLastSeenMs = millis();
  return true;
}

bool operatorOtaUnlocked() {
  return operatorRequestAuthorized() && operatorOtaUnlockedUntilMs != 0 &&
         static_cast<int32_t>(operatorOtaUnlockedUntilMs - millis()) > 0;
}

String operatorStatusJson(bool assumeController = false) {
  const bool active = operatorSessionActive();
  const String requestToken = operatorRequestToken();
  const bool controller = active && operatorSessionToken.length() > 0 &&
                          (assumeController || requestToken == operatorSessionToken);
  const uint32_t remaining = active ? kOperatorLeaseMs - (millis() - operatorSessionLastSeenMs) : 0;
  String json = "{\"ok\":true,\"configured\":";
  json += operatorPinHash.length() > 0 ? "true" : "false";
  json += ",\"claimRequired\":" + String(operatorClaimRequiredSetting ? "true" : "false");
  json += ",\"active\":" + String(active ? "true" : "false");
  json += ",\"controller\":" + String(controller ? "true" : "false");
  json += ",\"readOnly\":" + String((!controller && operatorClaimRequiredSetting) ? "true" : "false");
  json += ",\"canClaim\":" + String(active ? "false" : "true");
  json += ",\"owner\":";
  json += active || controller ? "\"" + jsonEscape(operatorSessionOwner) + "\"" : "null";
  json += ",\"leaseRemainingMs\":" + String(remaining);
  json += ",\"leaseMs\":" + String(kOperatorLeaseMs);
  json += ",\"controlSessionEpoch\":" + String(active ? operatorControlSessionEpoch : 0);
  const bool otaUnlocked = controller && operatorOtaUnlockedUntilMs != 0 &&
                           static_cast<int32_t>(operatorOtaUnlockedUntilMs - millis()) > 0;
  json += ",\"otaUnlocked\":" + String(otaUnlocked ? "true" : "false");
  json += "}";
  // Return the WS command token ONLY to the active controller (assumeController=true).
  // It must never appear in regular status polls or broadcasts.
  if (assumeController && controller && operatorSocketCommandToken.length() > 0) {
    json.remove(json.length() - 1); // strip trailing }
    json += ",\"socketCommandToken\":\"";
    json += operatorSocketCommandToken;
    json += "\"}";
  }
  return json;
}

void sendOperatorLocked() {
  String json = operatorStatusJson();
  json.remove(json.length() - 1);
  json.replace("{\"ok\":true", "{\"ok\":false");
  json += ",\"error\":\"Operator control is locked. Claim the controller session with the device PIN.\"}";
  server.send(423, "application/json", json);
}

bool requireOperatorControl() {
  if (operatorRequestAuthorized()) return true;
  sendOperatorLocked();
  return false;
}

bool operatorPinAttemptsAllowed() {
  const uint32_t now = millis();
  if (now - operatorFailedPinWindowStartedAtMs > kOperatorFailedPinWindowMs) {
    operatorFailedPinWindowStartedAtMs = now;
    operatorFailedPinAttempts = 0;
  }
  return operatorFailedPinAttempts < kOperatorMaxPinAttempts;
}

void noteOperatorPinFailure() {
  if (operatorFailedPinAttempts == 0) operatorFailedPinWindowStartedAtMs = millis();
  if (operatorFailedPinAttempts < 255) ++operatorFailedPinAttempts;
}

bool verifyOperatorPin(const String &pin) {
  if (!operatorPinAttemptsAllowed()) return false;
  if (operatorPinHash.length() > 0 && operatorPinDigest(pin) == operatorPinHash) {
    operatorFailedPinAttempts = 0;
    return true;
  }
  noteOperatorPinFailure();
  return false;
}

String newOperatorToken() {
  char token[41];
  snprintf(token, sizeof(token), "%08lX%08lX%08lX%08lX%08lX",
           static_cast<unsigned long>(esp_random()), static_cast<unsigned long>(esp_random()),
           static_cast<unsigned long>(esp_random()), static_cast<unsigned long>(esp_random()),
           static_cast<unsigned long>(esp_random()));
  return String(token);
}

void beginOperatorControlSession() {
  const bool locked = wsCommandLedgerMutex != nullptr &&
                      xSemaphoreTake(wsCommandLedgerMutex, portMAX_DELAY) == pdTRUE;
  ++operatorControlSessionEpoch;
  if (operatorControlSessionEpoch == 0) ++operatorControlSessionEpoch;
  // Generate a new opaque WS command-authorization secret for each new session.
  char cmdToken[41];
  snprintf(cmdToken, sizeof(cmdToken), "%08lX%08lX%08lX%08lX%08lX",
           static_cast<unsigned long>(esp_random()), static_cast<unsigned long>(esp_random()),
           static_cast<unsigned long>(esp_random()), static_cast<unsigned long>(esp_random()),
           static_cast<unsigned long>(esp_random()));
  operatorSocketCommandToken = cmdToken;
  if (locked) {
    clearWsCommandTransportLocked();
    xSemaphoreGive(wsCommandLedgerMutex);
  }
}

void saveOperatorPin(const String &pin) {
  operatorPinHash = operatorPinDigest(pin);
  operatorPrefs.begin(kOperatorPrefsNamespace, false);
  operatorPrefs.putString(kOperatorPrefsPinHashKey, operatorPinHash);
  operatorPrefs.end();
}

void saveOperatorClaimRequired(bool required) {
  operatorClaimRequiredSetting = required;
  operatorPrefs.begin(kOperatorPrefsNamespace, false);
  operatorPrefs.putBool(kOperatorPrefsClaimRequiredKey, required);
  operatorPrefs.end();
}

void rememberOperatorBrowser(const String &browserId, const String &owner) {
  operatorRememberedBrowserHash = operatorBrowserDigest(browserId);
  operatorRememberedOwner = owner;
  operatorPrefs.begin(kOperatorPrefsNamespace, false);
  operatorPrefs.putString(kOperatorPrefsBrowserHashKey, operatorRememberedBrowserHash);
  operatorPrefs.putString(kOperatorPrefsOwnerKey, operatorRememberedOwner);
  operatorPrefs.end();
}

void forgetOperatorBrowser() {
  operatorRememberedBrowserHash = "";
  operatorRememberedOwner = "";
  operatorPrefs.begin(kOperatorPrefsNamespace, false);
  operatorPrefs.remove(kOperatorPrefsBrowserHashKey);
  operatorPrefs.remove(kOperatorPrefsOwnerKey);
  operatorPrefs.end();
}

void provisionOperatorFromSdConfig() {
  if (!sdMounted || !SD_MMC.exists(kPrimaryDeviceConfigPath)) return;
  File file = SD_MMC.open(kPrimaryDeviceConfigPath, FILE_READ);
  if (!file || file.isDirectory() || file.size() == 0 || file.size() > kMaxDeviceConfigBytes) {
    if (file) file.close();
    return;
  }
  String json;
  json.reserve(file.size());
  while (file.available()) json += static_cast<char>(file.read());
  file.close();

  JsonDocument doc;
  if (deserializeJson(doc, json) != DeserializationError::Ok || !doc["operator"].is<JsonObject>()) {
    return;
  }

  JsonObject op = doc["operator"].as<JsonObject>();
  bool configModified = false;

  if (op["claimRequired"].is<bool>()) {
    saveOperatorClaimRequired(op["claimRequired"].as<bool>());
  }

  if (op["pin"].is<const char *>()) {
    String pin = op["pin"].as<const char *>();
    pin.trim();
    if (validOperatorPin(pin)) {
      saveOperatorPin(pin);
      forgetOperatorBrowser();
      operatorFailedPinAttempts = 0;
      operatorFailedPinWindowStartedAtMs = 0;
      op.remove("pin");
      if (op.size() == 0) doc.remove("operator");
      configModified = true;
      logSystemEvent("Operator PIN provisioned from SD config and removed from config file");
    } else {
      logSystemEvent("Ignored invalid operator.pin in SD config (must be 6-12 digits)");
    }
  }

  if (!configModified) return;

  String updatedJson;
  serializeJsonPretty(doc, updatedJson);
  updatedJson += "\n";

  const String tempPath = "/esp32-cnc/config.tmp";
  const String backupPath = "/esp32-cnc/config.bak";
  SD_MMC.remove(tempPath);
  File out = SD_MMC.open(tempPath, FILE_WRITE);
  if (!out) return;
  const size_t written = out.print(updatedJson);
  out.flush();
  out.close();
  if (written != updatedJson.length()) {
    SD_MMC.remove(tempPath);
    return;
  }
  SD_MMC.remove(backupPath);
  if (!SD_MMC.rename(kPrimaryDeviceConfigPath, backupPath)) {
    SD_MMC.remove(tempPath);
    return;
  }
  if (!SD_MMC.rename(tempPath, kPrimaryDeviceConfigPath)) {
    SD_MMC.remove(tempPath);
    SD_MMC.rename(backupPath, kPrimaryDeviceConfigPath);
    return;
  }
  SD_MMC.remove(backupPath);
}

void loadOperatorSettings() {
  operatorPrefs.begin(kOperatorPrefsNamespace, true);
  operatorPinHash = operatorPrefs.getString(kOperatorPrefsPinHashKey, "");
  operatorRememberedBrowserHash = operatorPrefs.getString(kOperatorPrefsBrowserHashKey, "");
  operatorRememberedOwner = operatorPrefs.getString(kOperatorPrefsOwnerKey, "");
  operatorClaimRequiredSetting = operatorPrefs.getBool(kOperatorPrefsClaimRequiredKey, false);
  operatorPrefs.end();
  provisionOperatorFromSdConfig();
}

void handleOperatorStatus() {
  server.send(200, "application/json", operatorStatusJson());
}

// Toggles the optional operator-claim requirement. The route is registered via
// operatorRoute(), so with claimRequired=true only the claimed controller can
// change it, and with claimRequired=false it is open (enabling security must
// never require existing security). Toggling leaves any active operator
// session untouched: no epoch bump and no token clearing.
void handleOperatorSettingsUpdate() {
  const String body = server.hasArg("plain") ? server.arg("plain") : "";
  JsonDocument doc;
  const DeserializationError err = deserializeJson(doc, body);
  // Strict parse: the top-level field must be a real JSON boolean.
  if (err || !doc["claimRequired"].is<bool>()) {
    sendJsonError(400, "claimRequired must be a JSON boolean");
    return;
  }
  saveOperatorClaimRequired(doc["claimRequired"].as<bool>());
  server.send(200, "application/json", operatorStatusJson());
}

void handleOperatorClaim() {
  const String body = server.hasArg("plain") ? server.arg("plain") : "";
  String owner = extractJsonString(body, "owner");
  String pin = extractJsonString(body, "pin");
  String browserId = extractJsonString(body, "browserId");
  owner.trim();
  pin.trim();
  browserId.trim();
  if (owner.length() == 0 || owner.length() > 32 || !validOperatorPin(pin) ||
      !validOperatorBrowserId(browserId)) {
    sendJsonError(400, "owner, browser identity, and a 6-12 digit PIN are required");
    return;
  }
  if (operatorSessionActive() && !operatorRequestAuthorized(false)) {
    sendOperatorLocked();
    return;
  }
  if (operatorPinHash.length() == 0) {
    if (server.client().localIP() != WiFi.softAPIP()) {
      sendJsonError(403, "initial operator PIN must be set through the device Setup AP at 192.168.4.1");
      return;
    }
    saveOperatorPin(pin);
  } else if (!verifyOperatorPin(pin)) {
    sendJsonError(operatorPinAttemptsAllowed() ? 403 : 429,
                  operatorPinAttemptsAllowed() ? "incorrect operator PIN"
                                               : "too many PIN attempts; wait 30 seconds");
    return;
  }
  operatorSessionToken = newOperatorToken();
  beginOperatorControlSession();
  operatorSessionOwner = owner;
  operatorSessionBrowserHash = operatorBrowserDigest(browserId);
  rememberOperatorBrowser(browserId, owner);
  operatorSessionClaimedAtMs = millis();
  operatorSessionLastSeenMs = operatorSessionClaimedAtMs;
  operatorOtaUnlockedUntilMs = 0;
  server.sendHeader("Set-Cookie", "cnc_operator=" + operatorSessionToken +
                                  "; Path=/; SameSite=Strict; HttpOnly; Max-Age=" +
                                  String(kOperatorCookieMaxAgeSeconds));
  server.send(200, "application/json", operatorStatusJson(true));
}

void handleOperatorReconnect() {
  String browserId = extractJsonString(server.hasArg("plain") ? server.arg("plain") : "", "browserId");
  browserId.trim();
  if (!validOperatorBrowserId(browserId)) {
    sendJsonError(400, "valid browser identity is required");
    return;
  }
  const String browserHash = operatorBrowserDigest(browserId);
  if (operatorRememberedBrowserHash.length() == 0 || browserHash != operatorRememberedBrowserHash) {
    sendJsonError(403, "this browser is not the remembered controller");
    return;
  }
  const bool activeSession = operatorSessionActive();
  if (activeSession && operatorSessionBrowserHash.length() > 0 &&
      browserHash != operatorSessionBrowserHash) {
    sendOperatorLocked();
    return;
  }
  if (activeSession) {
    operatorSessionLastSeenMs = millis();
  } else {
    operatorSessionToken = newOperatorToken();
    beginOperatorControlSession();
    operatorSessionOwner = operatorRememberedOwner.length() > 0
                             ? operatorRememberedOwner : "Remembered controller";
    operatorSessionBrowserHash = browserHash;
    operatorSessionClaimedAtMs = millis();
    operatorSessionLastSeenMs = operatorSessionClaimedAtMs;
    operatorOtaUnlockedUntilMs = 0;
  }
  server.sendHeader("Set-Cookie", "cnc_operator=" + operatorSessionToken +
                                  "; Path=/; SameSite=Strict; HttpOnly; Max-Age=" +
                                  String(kOperatorCookieMaxAgeSeconds));
  server.send(200, "application/json", operatorStatusJson(true));
}

void handleOperatorHeartbeat() {
  if (!requireOperatorControl()) return;
  server.send(200, "application/json", operatorStatusJson());
}

void handleOperatorRelease() {
  if (!requireOperatorControl()) return;
  operatorSessionToken = "";
  operatorSessionOwner = "";
  operatorSessionBrowserHash = "";
  if (wsCommandLedgerMutex != nullptr &&
      xSemaphoreTake(wsCommandLedgerMutex, portMAX_DELAY) == pdTRUE) {
    operatorSocketCommandToken = "";
    clearWsCommandTransportLocked();
    xSemaphoreGive(wsCommandLedgerMutex);
  } else {
    operatorSocketCommandToken = "";
  }
  operatorOtaUnlockedUntilMs = 0;
  forgetOperatorBrowser();
  server.sendHeader("Set-Cookie", "cnc_operator=; Path=/; SameSite=Strict; HttpOnly; Max-Age=0");
  server.send(200, "application/json", operatorStatusJson());
}

void handleOperatorPinUpdate() {
  if (!requireOperatorControl()) return;
  const String body = server.hasArg("plain") ? server.arg("plain") : "";
  const String currentPin = extractJsonString(body, "currentPin");
  const String newPin = extractJsonString(body, "newPin");
  if (!verifyOperatorPin(currentPin)) {
    sendJsonError(403, "current operator PIN is incorrect");
    return;
  }
  if (!validOperatorPin(newPin)) {
    sendJsonError(400, "new PIN must contain 6-12 digits");
    return;
  }
  saveOperatorPin(newPin);
  operatorOtaUnlockedUntilMs = 0;
  server.send(200, "application/json", "{\"ok\":true,\"message\":\"Operator PIN updated.\"}");
}

void handleOperatorOtaUnlock() {
  if (!requireOperatorControl()) return;
  if (jobIsActive() || jobWaitingForOk || jogIsActive() || priorityCommandCount > 0 ||
      machineOperationActive()) {
    sendJsonError(409, "OTA unlock is allowed only while the machine is idle");
    return;
  }
  const String pin = extractJsonString(server.hasArg("plain") ? server.arg("plain") : "", "pin");
  if (!verifyOperatorPin(pin)) {
    sendJsonError(403, "operator PIN is incorrect");
    return;
  }
  operatorOtaUnlockedUntilMs = millis() + kOperatorOtaUnlockMs;
  server.send(200, "application/json",
              "{\"ok\":true,\"message\":\"OTA unlocked for 2 minutes.\"}");
}

void operatorRoute(const char *uri, HTTPMethod method, void (*handler)()) {
  httpRoute(uri, method, [handler]() {
    // Open control mode (claimRequired=false): mutating operator routes are
    // ungated. The claim-flow handlers that call requireOperatorControl()
    // directly (heartbeat, release, PIN update, OTA unlock) stay gated so a
    // claimed session and OTA unlock still require the claim + PIN.
    if (!operatorClaimRequiredSetting || requireOperatorControl()) handler();
  });
}

String contentTypeForPath(const String &path) {
  String lower = path;
  lower.toLowerCase();
  if (lower.endsWith(".html")) {
    return "text/html";
  }
  if (lower.endsWith(".js")) {
    return "application/javascript";
  }
  if (lower.endsWith(".css")) {
    return "text/css";
  }
  if (lower.endsWith(".json")) {
    return "application/json";
  }
  if (lower.endsWith(".svg")) {
    return "image/svg+xml";
  }
  if (lower.endsWith(".png")) {
    return "image/png";
  }
  if (lower.endsWith(".jpg") || lower.endsWith(".jpeg")) {
    return "image/jpeg";
  }
  if (lower.endsWith(".ico")) {
    return "image/x-icon";
  }
  if (lower.endsWith(".gcode") || lower.endsWith(".gc") || lower.endsWith(".nc") ||
      lower.endsWith(".txt")) {
    return "text/plain";
  }

  return "application/octet-stream";
}

bool shouldDisableCache(const String &path) {
  String lower = path;
  lower.toLowerCase();
  return lower.endsWith(".html") || lower.endsWith(".js") || lower.endsWith(".css");
}

void sendCacheHeadersFor(const String &path) {
  if (shouldDisableCache(path)) {
    // Revalidate via ETag on every navigation so SD UI updates take effect
    // immediately while unchanged assets return 304 Not Modified in ~2 ms.
    server.sendHeader("Cache-Control", "no-cache");
  } else {
    server.sendHeader("Cache-Control", "public, max-age=3600");
  }
}

void streamSdFileBuffered(File &file, const String &contentType, size_t totalBytes) {
  constexpr size_t kStreamBufSize = 16384;
  std::unique_ptr<uint8_t[]> buf(new (std::nothrow) uint8_t[kStreamBufSize]);
  if (!buf) {
    server.streamFile(file, contentType);
    return;
  }
  server.setContentLength(totalBytes);
  server.send(200, contentType, "");
  WiFiClient client = server.client();
  size_t remaining = totalBytes;
  while (remaining > 0 && client.connected()) {
    const size_t toRead = remaining < kStreamBufSize ? remaining : kStreamBufSize;
    const size_t bytesRead = file.read(buf.get(), toRead);
    if (bytesRead == 0) break;
    size_t offset = 0;
    while (offset < bytesRead && client.connected()) {
      const size_t written = client.write(buf.get() + offset, bytesRead - offset);
      if (written == 0) {
        delay(1);
        continue;
      }
      offset += written;
    }
    remaining -= bytesRead;
    yield();
  }
}

bool isSafeWwwUri(const String &uri) {
  if (!uri.startsWith("/") || uri.indexOf("..") >= 0 || uri.indexOf("//") >= 0 ||
      uri.indexOf('\\') >= 0) {
    return false;
  }

  return !uri.startsWith("/api/") && uri != "/wifi" && uri != "/update" && uri != "/files";
}

bool serveSdWwwFile(const String &uri) {
  if (!sdMounted || !isSafeWwwUri(uri)) {
    return false;
  }

  const String sdPath = "/www" + uri;
  File file = SD_MMC.open(sdPath, FILE_READ);
  if (!file || file.isDirectory()) {
    if (file) {
      file.close();
    }
    return false;
  }

  const size_t servedBytes = file.size();
  const String etag = "\"" + String(servedBytes) + "-" +
                      String(static_cast<unsigned long>(file.getLastWrite())) + "\"";
  sendCacheHeadersFor(sdPath);
  server.sendHeader("ETag", etag);
  if (server.hasHeader("If-None-Match") && server.header("If-None-Match") == etag) {
    file.close();
    server.send(304, "text/plain", "");
    return true;
  }
  streamSdFileBuffered(file, contentTypeForPath(sdPath), servedBytes);
  file.close();
  // Field diagnostics: fingerprint which UI build the browser receives. First
  // serve of a file logs its size; a size change (new deploy) logs again.
  // Skins/icons are excluded to keep the ring small.
  if (!uri.startsWith("/skins/")) {
    static String servedUiFingerprint = "";
    const String marker = uri + "=" + String(servedBytes) + "B";
    if (servedUiFingerprint.indexOf(marker) < 0) {
      servedUiFingerprint += marker + " ";
      logSystemEvent("UI served " + marker);
    }
  }
  return true;
}

bool serveSpiiffsFile(const String &path) {
  File file = SPIFFS.open(path, FILE_READ);
  if (!file || file.isDirectory()) {
    if (file) {
      file.close();
    }
    return false;
  }

  sendCacheHeadersFor(path);
  String fileName = path.substring(path.lastIndexOf('/') + 1);
  fileName.replace("\"", "_");
  fileName.replace("\r", "_");
  fileName.replace("\n", "_");
  server.sendHeader("Content-Disposition", "attachment; filename=\"" + fileName + "\"");
  server.streamFile(file, contentTypeForPath(path));
  file.close();
  return true;
}

bool sdUiAvailable() {
  return sdMounted && SD_MMC.exists("/www/index.html");
}

void handleSdStatus() {
  server.send(200, "application/json", sdStatusJson());
}

void handleUiStatus() {
  String json = "{\"sdUiAvailable\":";
  json += sdUiAvailable() ? "true" : "false";
  json += ",\"indexFromSd\":";
  json += sdUiAvailable() ? "true" : "false";
  json += ",\"wwwPath\":\"/www\"}";
  server.send(200, "application/json", json);
}

void handleFilesList() {
  if (!sdMounted) {
    sendJsonError(503, "SD card is not mounted");
    return;
  }

  String path = normalizeSdPath(server.hasArg("path") ? server.arg("path") : "/gcode");
  if (!isSafeSdPath(path)) {
    sendJsonError(400, "unsafe path");
    return;
  }

  File dir = SD_MMC.open(path, FILE_READ);
  if (!dir || !dir.isDirectory()) {
    if (dir) {
      dir.close();
    }
    sendJsonError(404, "directory not found");
    return;
  }

  String json = "{\"path\":\"";
  json += jsonEscape(path);
  json += "\",\"items\":[";

  bool first = true;
  File item = dir.openNextFile();
  while (item) {
    String name = String(item.name());
    const int slash = name.lastIndexOf('/');
    if (slash >= 0) {
      name = name.substring(slash + 1);
    }
    const String itemPath = path == "/" ? "/" + name : path + "/" + name;
    if (!first) {
      json += ",";
    }
    first = false;
    json += "{\"name\":\"";
    json += jsonEscape(name);
    json += "\",\"path\":\"";
    json += jsonEscape(itemPath);
    json += "\",\"type\":\"";
    json += item.isDirectory() ? "dir" : "file";
    json += "\",\"size\":";
    json += String(item.isDirectory() ? 0 : item.size());
    json += "}";
    item.close();
    item = dir.openNextFile();
  }

  dir.close();
  json += "]}";
  server.send(200, "application/json", json);
}

void handleDownload() {
  if (!sdMounted) {
    server.send(503, "text/plain", "SD card is not mounted");
    return;
  }

  const String path = normalizeSdPath(server.hasArg("path") ? server.arg("path") : "");
  if (!isSafeSdPath(path) || isRootDirectory(path)) {
    server.send(400, "text/plain", "unsafe path");
    return;
  }

  File file = SD_MMC.open(path, FILE_READ);
  if (!file || file.isDirectory()) {
    if (file) {
      file.close();
    }
    server.send(404, "text/plain", "file not found");
    return;
  }

  server.streamFile(file, contentTypeForPath(path));
  file.close();
}

bool recoveryJobMetadataImportAllowed(const String &path) {
  if (jobIsActive() || jobCheckpointTracking || !recoveryCheckpointRequiresReview) return false;
  const String normalized = normalizeSdPath(path);
  // Recovery import must durably add the interrupted run to its job metadata before
  // acknowledging the firmware checkpoint. This exception is used only by upload;
  // delete and rename remain locked with every motion file.
  const String recoveryJob = normalizeSdPath(recoveryCheckpointJobPath);
  return recoveryJob.endsWith(".job.json") && normalized == recoveryJob;
}

bool mutationPathTouchesLockedFile(const String &path) {
  if (!(jobIsActive() || jobCheckpointTracking || recoveryCheckpointRequiresReview)) return false;
  const String normalized = normalizeSdPath(path);
  const String lockedPaths[] = {
      jobStatus.gcodePath, jobStatus.jobPath, jobStatus.authorizationActiveRunPath,
      recoveryCheckpointGcodePath, recoveryCheckpointJobPath, recoveryCheckpointActiveRunPath,
  };
  for (const String &lockedRaw : lockedPaths) {
    const String locked = normalizeSdPath(lockedRaw);
    if (locked.length() == 0 || locked == "/") continue;
    if (normalized == locked || locked.startsWith(normalized + "/")) return true;
  }
  return false;
}

void rejectLockedFileMutation(const String &path) {
  sendJsonError(423, "file is locked by the active or interrupted job: " + path);
}

void resetUploadState() {
  if (uploadFile) {
    uploadFile.close();
  }
  uploadError = "";
  uploadTargetPath = "";
  uploadSeen = false;
  uploadOk = false;
  uploadTargetOpened = false;
}

void handleUploadComplete() {
  if (!uploadSeen) {
    sendJsonError(400, "no file provided");
    return;
  }

  if (!uploadOk) {
    const int status = uploadError.indexOf("locked") >= 0 ? 423 : 400;
    sendJsonError(status, uploadError.length() > 0 ? uploadError : "upload failed");
    return;
  }

  String json = "{\"ok\":true,\"path\":\"";
  json += jsonEscape(uploadTargetPath);
  json += "\"}";
  server.send(200, "application/json", json);
}

void handleUploadData() {
  HTTPUpload &upload = server.upload();

  if (upload.status == UPLOAD_FILE_START) {
    resetUploadState();
    uploadSeen = true;

    if (!sdMounted) {
      uploadError = "SD card is not mounted";
      return;
    }

    String dir = normalizeSdPath(server.hasArg("path") ? server.arg("path") : "/gcode");
    if (!isSafeSdPath(dir) || !SD_MMC.exists(dir)) {
      uploadError = "unsafe or missing target directory";
      return;
    }

    File targetDir = SD_MMC.open(dir, FILE_READ);
    if (!targetDir || !targetDir.isDirectory()) {
      if (targetDir) {
        targetDir.close();
      }
      uploadError = "target path is not a directory";
      return;
    }
    targetDir.close();

    if (!isSafeFileName(upload.filename)) {
      uploadError = "unsafe file name";
      return;
    }

    uploadTargetPath = dir + "/" + upload.filename;
    if (mutationPathTouchesLockedFile(uploadTargetPath) &&
        !recoveryJobMetadataImportAllowed(uploadTargetPath)) {
      uploadError = "file is locked by the active or interrupted job";
      return;
    }
    if (SD_MMC.exists(uploadTargetPath) && server.arg("overwrite") != "true") {
      uploadError = "file exists";
      return;
    }

    uploadFile = SD_MMC.open(uploadTargetPath, FILE_WRITE);
    if (!uploadFile) {
      uploadError = "could not create file";
    } else {
      uploadTargetOpened = true;
    }
  } else if (upload.status == UPLOAD_FILE_WRITE) {
    if (uploadError.length() > 0 || !uploadFile) {
      return;
    }

    if (uploadFile.write(upload.buf, upload.currentSize) != upload.currentSize) {
      uploadError = "write failed";
    }
  } else if (upload.status == UPLOAD_FILE_END) {
    if (uploadFile) {
      uploadFile.close();
    }

    if (upload.totalSize == 0 && uploadError.length() == 0) {
      if (uploadTargetOpened) SD_MMC.remove(uploadTargetPath);
      uploadError = "empty upload";
      return;
    }

    uploadOk = uploadError.length() == 0;
  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    if (uploadFile) {
      uploadFile.close();
    }
    if (uploadTargetOpened && uploadTargetPath.length() > 0) {
      SD_MMC.remove(uploadTargetPath);
    }
    uploadError = "upload aborted";
  }
}

void handleDelete() {
  if (!sdMounted) {
    sendJsonError(503, "SD card is not mounted");
    return;
  }

  const String path = normalizeSdPath(extractJsonString(server.arg("plain"), "path"));
  if (!isSafeSdPath(path) || isRootDirectory(path)) {
    sendJsonError(400, "unsafe path");
    return;
  }
  if (mutationPathTouchesLockedFile(path)) {
    rejectLockedFileMutation(path);
    return;
  }

  File target = SD_MMC.open(path, FILE_READ);
  if (!target) {
    sendJsonError(404, "path not found");
    return;
  }

  const bool isDir = target.isDirectory();
  target.close();
  const bool ok = isDir ? SD_MMC.rmdir(path) : SD_MMC.remove(path);
  if (!ok) {
    sendJsonError(400, "delete failed; directory may not be empty");
    return;
  }

  server.send(200, "application/json", "{\"ok\":true}");
}

void handleMkdir() {
  if (!sdMounted) {
    sendJsonError(503, "SD card is not mounted");
    return;
  }

  const String path = normalizeSdPath(extractJsonString(server.arg("plain"), "path"));
  if (!isSafeSdPath(path) || isRootDirectory(path)) {
    sendJsonError(400, "unsafe path");
    return;
  }

  if (SD_MMC.exists(path)) {
    sendJsonError(409, "path already exists");
    return;
  }

  if (!SD_MMC.mkdir(path)) {
    sendJsonError(400, "mkdir failed");
    return;
  }

  server.send(200, "application/json", "{\"ok\":true}");
}

void handleRename() {
  if (!sdMounted) {
    sendJsonError(503, "SD card is not mounted");
    return;
  }

  const String body = server.arg("plain");
  const String from = normalizeSdPath(extractJsonString(body, "from"));
  const String to = normalizeSdPath(extractJsonString(body, "to"));
  if (!isSafeSdPath(from) || !isSafeSdPath(to) || isRootDirectory(from) || isRootDirectory(to)) {
    sendJsonError(400, "unsafe path");
    return;
  }
  if (mutationPathTouchesLockedFile(from) || mutationPathTouchesLockedFile(to)) {
    rejectLockedFileMutation(mutationPathTouchesLockedFile(from) ? from : to);
    return;
  }

  if (!SD_MMC.exists(from)) {
    sendJsonError(404, "source not found");
    return;
  }

  if (SD_MMC.exists(to)) {
    sendJsonError(409, "target exists");
    return;
  }

  if (!SD_MMC.rename(from, to)) {
    sendJsonError(400, "rename failed");
    return;
  }

  server.send(200, "application/json", "{\"ok\":true}");
}

// ── F-2: firmware-owned recovery-motion authority ───────────────────────────
// Recovery motion is authorized exclusively by canonical firmware state
// (RECOVERY_REQUIRED + trusted homed frame + valid work zero + no competing
// motion owner). Browser-reported trust values are untrusted input and never
// participate in admission; the browser recovery planner is early-rejection UX.
struct RecoveryMotionAdmission {
  bool allowed;
  int httpStatus;
  const char *code;
  String message;
};

// Strict recovery command class, derived from the recovery planner's emitted
// sequence (M5, G21, G90, G54, G0 X/Y/Z/F, M400). One command per request;
// comments, multiple commands, unknown words, and non-finite numbers are
// rejected. Homing, machine-coordinate, work-offset, and spindle commands fall
// outside the class.
bool recoveryMotionCommandAllowed(const String &cmd) {
  String upper = cmd;
  upper.toUpperCase();
  upper.trim();
  if (upper.length() == 0) return false;
  if (upper.indexOf(';') >= 0 || upper.indexOf('(') >= 0 || upper.indexOf(',') >= 0 ||
      upper.indexOf('\n') >= 0 || upper.indexOf('\r') >= 0) {
    return false;
  }
  if (upper == "M5" || upper == "M400" || upper == "G21" || upper == "G90" || upper == "G54") {
    return true;
  }
  if (!upper.startsWith("G0 ")) {
    return false;
  }
  bool sawAxis = false;
  bool sawFeed = false;
  uint32_t index = 3;
  const uint32_t length = upper.length();
  while (index < length) {
    while (index < length && upper[index] == ' ') index++;
    if (index >= length) break;
    const char letter = upper[index];
    if (letter != 'X' && letter != 'Y' && letter != 'Z' && letter != 'F') return false;
    const uint32_t numberStart = index + 1;
    uint32_t numberEnd = numberStart;
    if (numberEnd < length && (upper[numberEnd] == '-' || upper[numberEnd] == '+')) numberEnd++;
    while (numberEnd < length && ((upper[numberEnd] >= '0' && upper[numberEnd] <= '9') || upper[numberEnd] == '.')) numberEnd++;
    if (numberEnd == numberStart) return false;
    const float value = upper.substring(numberStart, numberEnd).toFloat();
    if (!isfinite(value)) return false;
    if (letter == 'F') {
      if (sawFeed || value <= 0) return false;
      sawFeed = true;
    } else {
      sawAxis = true;
    }
    index = numberEnd;
  }
  return sawAxis;
}

bool recoveryMoveTargetWithinLimits(const String &upper) {
  // upper is an already-validated "G0 X.. Y.. Z.. F.." command in work
  // coordinates. Axes that are present must land inside the discovered machine
  // envelope after the work-zero transform; omitted axes keep their position.
  if (!machineProfile.available) return true;
  float target[3] = {NAN, NAN, NAN};
  uint32_t index = 3;
  const uint32_t length = upper.length();
  while (index < length) {
    while (index < length && upper[index] == ' ') index++;
    if (index >= length) break;
    const char letter = upper[index];
    const uint32_t numberStart = index + 1;
    uint32_t numberEnd = numberStart;
    if (numberEnd < length && (upper[numberEnd] == '-' || upper[numberEnd] == '+')) numberEnd++;
    while (numberEnd < length && ((upper[numberEnd] >= '0' && upper[numberEnd] <= '9') || upper[numberEnd] == '.')) numberEnd++;
    const float value = upper.substring(numberStart, numberEnd).toFloat();
    if (letter == 'X') target[0] = value;
    else if (letter == 'Y') target[1] = value;
    else if (letter == 'Z') target[2] = value;
    index = numberEnd;
  }
  const float workZero[3] = {machineFrame.workZeroMachineX, machineFrame.workZeroMachineY,
                             machineFrame.workZeroMachineZ};
  const float fullMin[3] = {machineProfile.fullXMin, machineProfile.fullYMin, machineProfile.fullZMin};
  const float fullMax[3] = {machineProfile.fullXMax, machineProfile.fullYMax, machineProfile.fullZMax};
  for (int axis = 0; axis < 3; axis++) {
    if (!isfinite(target[axis])) continue;
    const float machineTarget = workZero[axis] + target[axis];
    if (machineTarget < fullMin[axis] - 0.5f || machineTarget > fullMax[axis] + 0.5f) return false;
  }
  return true;
}

RecoveryMotionAdmission admitRecoveryMotion(const String &cmd) {
  if (operatorStopLatchBlocksMotion()) {
    return {false, 409, "STOP_LATCHED",
            operatorStopLatch == OperatorStopLatch::EmergencyStopped
                ? "EMERGENCY STOPPED. Restart the controller and Home All."
                : "Stop is latched. Return to controls to continue."};
  }
  if (jobStatus.state != JobRunnerState::RecoveryRequired) {
    return {false, 409, "RECOVERY_STATE_REQUIRED",
            "recovery motion is only available while the job is in RECOVERY_REQUIRED"};
  }
  if (machineOperationActive()) {
    return {false, 409, "MACHINE_OPERATION_ACTIVE", "a machine operation is in progress"};
  }
  if (jogIsActive()) {
    return {false, 409, "JOG_ACTIVE", "jog motion is active; release it before recovery motion"};
  }
  if (priorityCommandCount > 0) {
    return {false, 409, "BUSY", "a stop sequence is in progress"};
  }
  String commError;
  if (!ensureControllerCommunicationActive(commError)) {
    return {false, 503, "COMM_ERROR", commError};
  }
  const bool frameTrusted = machineFrame.machineValid && machineFrame.absoluteFromHome &&
                            machineFrame.homedX && machineFrame.homedY && machineFrame.homedZ;
  if (!frameTrusted || !machineFrame.workZeroValid) {
    return {false, 409, "FRAME_UNTRUSTED",
            "recovery motion requires a trusted homed frame and a valid work zero; Home All and restore the work zero first"};
  }
  String upper = cmd;
  upper.toUpperCase();
  upper.trim();
  if (!recoveryMotionCommandAllowed(upper)) {
    return {false, 400, "COMMAND_FORBIDDEN", "command is not part of the recovery motion command class"};
  }
  if (!recoveryMoveTargetWithinLimits(upper)) {
    return {false, 409, "TARGET_OUT_OF_LIMITS", "recovery move target is outside the discovered machine envelope"};
  }
  return {true, 200, "OK", String()};
}

void handleRecoveryMove() {
  String commError;
  if (!checkCommandPermission(ControllerCommandClass::OrdinarySync, commError)) {
    sendJsonError(503, commError);
    return;
  }
  if (!server.hasArg("plain")) {
    sendJsonError(400, "missing JSON body");
    return;
  }
  const String cmd = extractCmdFromJson(server.arg("plain"));
  const RecoveryMotionAdmission admission = admitRecoveryMotion(cmd);
  if (!admission.allowed) {
    sendJsonError(admission.httpStatus, admission.message);
    return;
  }

  const MarlinCommandResult result = executeSynchronousCommand(cmd, kMarlinTimeoutMs, ControllerCommandClass::OrdinarySync, true);
  if (result.timeout) {
    String json = "{\"ok\":false,\"error\":\"Marlin did not respond within timeout.\",\"controllerState\":\"unresponsive\",\"failedCommand\":\"" + jsonEscape(cmd) + "\"}";
    server.send(503, "application/json", json);
    return;
  }
  if (result.controllerError) {
    String json = "{\"ok\":false,\"error\":\"" + jsonEscape(result.error) + "\",\"response\":\"" + jsonEscape(result.response) + "\",\"controllerState\":\"connected\"}";
    server.send(400, "application/json", json);
    return;
  }
  if (!result.success && result.error.length() > 0) {
    sendJsonError(503, result.error);
    return;
  }
  String json = "{\"ok\":true,\"response\":\"";
  json += jsonEscape(result.response);
  json += "\"}";
  server.send(200, "application/json", json);
}

void handleStopLatchRelease() {
  if (operatorStopLatch == OperatorStopLatch::EmergencyStopped) {
    sendJsonError(409,
                  "EMERGENCY STOPPED. Restart the controller and Home All before returning to controls.");
    return;
  }
  if (operatorStopLatch == OperatorStopLatch::HomeRequired) {
    sendJsonError(409, "Home All is required before returning to controls.");
    return;
  }
  if (operatorStopLatch != OperatorStopLatch::Stopped) {
    sendJsonError(409, "Stop is not latched");
    return;
  }
  operatorStopLatch = OperatorStopLatch::None;
  logJobEvent("Stop latch released by operator");
  server.send(200, "application/json", "{\"ok\":true}");
}

void handleCommand() {
  String commError;
  if (!checkCommandPermission(ControllerCommandClass::OrdinarySync, commError)) {
    sendJsonError(503, commError);
    return;
  }
  if (otaActive) {
    server.send(409, "application/json", "{\"ok\":false,\"error\":\"OTA update in progress\"}");
    return;
  }

  if (!server.hasArg("plain")) {
    server.send(400, "application/json", "{\"ok\":false,\"error\":\"missing JSON body\"}");
    return;
  }

  const String cmd = extractCmdFromJson(server.arg("plain"));
  if (cmd.length() == 0) {
    server.send(400, "application/json", "{\"ok\":false,\"error\":\"missing cmd\"}");
    return;
  }

  String upper = cmd;
  upper.toUpperCase();
  upper.trim();

  if (jobStatus.state == JobRunnerState::RecoveryRequired || operatorStopLatchBlocksMotion()) {
    // F-2/F-4-phase stop latch: during recovery review or a latched stop, the
    // generic terminal may not move or re-program the machine. Only read-only
    // diagnostics pass; M5 stays reserved for the safety flow.
    static const char *const kRecoveryDiagnostics[] = {"M114", "M115", "M503", "M119", "M105"};
    bool diagnostic = false;
    for (const char *allowed : kRecoveryDiagnostics) {
      if (upper == allowed) {
        diagnostic = true;
        break;
      }
    }
    if (!diagnostic) {
      sendJsonError(409, upper == "M5"
                             ? "standalone M5 is unavailable while interrupted-job Recovery is required"
                             : "Marlin transport is locked; motion commands are not available while stopped");
      return;
    }
  }
  if (jobIsActive() || jobWaitingForOk || priorityCommandCount > 0) {
    sendJsonError(409, "Marlin transport is busy with the active job; retry diagnostics when idle");
    return;
  }

  if (jogIsActive()) {
    sendJsonError(409, "Marlin transport is busy with safe jog; retry diagnostics after releasing jog");
    return;
  }

  if (machineDiscoveryState != MachineDiscoveryState::Idle) {
    sendJsonError(409, "Marlin transport is busy discovering machine information");
    return;
  }

  if (controllerConfigState.activeType == ControllerType::Grbl &&
      (cmd == "?" || cmd == "!" || cmd == "~")) {
    const uint8_t rtByte = static_cast<uint8_t>(cmd[0]);
    String writeErr;
    if (!writeControllerRealtimeByte(rtByte, ControllerCommandClass::OrdinarySync, 0, false, writeErr)) {
      sendJsonError(503, writeErr);
      return;
    }
    String rtResp;
    if (rtByte == '?') {
      const uint32_t start = millis();
      while (millis() - start < 250) {
        while (Serial.available() > 0) {
          rtResp += static_cast<char>(Serial.read());
        }
        if (rtResp.indexOf('>') >= 0) break;
        delay(1);
      }
      if (rtResp.length() > 0) {
        addMarlinLog("rx", false, rtResp);
        updatePositionFromMarlinResponse(rtResp);
      }
    } else if (rtByte == '!') {
      controllerConfigState.motionState = ControllerMotionState::Hold;
      controllerConfigState.motionComplete = false;
      stageTelemetryUpdates();
    } else if (rtByte == '~') {
      controllerConfigState.motionState = ControllerMotionState::AcknowledgedMoving;
      stageTelemetryUpdates();
    }
    String json = "{\"ok\":true,\"response\":\"";
    json += jsonEscape(rtResp);
    json += "\"}";
    server.send(200, "application/json", json);
    return;
  }

  const uint32_t timeoutMs = (upper == "M115" ? 12000 : (upper == "M503" || upper == "$$" ? 5000 : kMarlinTimeoutMs));
  const MarlinCommandResult result = executeSynchronousCommand(cmd, timeoutMs, ControllerCommandClass::OrdinarySync, true);

  if (result.timeout) {
    String json = "{\"ok\":false,\"error\":\"Marlin did not respond within timeout.\",\"controllerState\":\"unresponsive\",\"failedCommand\":\"" + jsonEscape(cmd) + "\"}";
    server.send(503, "application/json", json);
    return;
  }

  if (result.controllerError) {
    String json = "{\"ok\":false,\"error\":\"" + jsonEscape(result.error) + "\",\"response\":\"" + jsonEscape(result.response) + "\",\"controllerState\":\"connected\"}";
    server.send(400, "application/json", json);
    return;
  }

  if (!result.success && result.error.length() > 0) {
    sendJsonError(503, result.error);
    return;
  }

  if (upper == "M115") parseMachineProfile(result.response);

  String json = "{\"ok\":true,\"response\":\"";
  json += jsonEscape(result.response);
  json += "\"}";
  server.send(200, "application/json", json);
}

struct JobExecutionAuthorization {
  int schemaVersion = 0;
  String activeRunMode;
  String activeRunPath;
  String activeRunFingerprint;
  size_t activeRunSizeBytes = 0;
  String authorizationRunMode;
  String authorizationRunPath;
  String authorizationRunFingerprint;
  size_t authorizationRunSizeBytes = 0;
  String authorizationWorkZeroId;
  uint32_t authorizationHomingEpoch = 0;
  String authorizationHomingSessionId;
  String activeWorkZeroId;
  String verificationResult;
  String verificationType;
  String verificationRunPath;
  String verificationRunFingerprint;
  size_t verificationRunSizeBytes = 0;
  String generatedValidationStatus;
  bool allowedWorkspaceCommands = false;
  int feedStartPercent = 100;
  bool resetFeedAfterJob = true;
};

String jsonVariantString(JsonVariantConst value) {
  const char *text = value | "";
  return String(text);
}

bool loadProjectSafeZ(const String &jobPath, float &effectiveSafeZ, String &error) {
  File file = SD_MMC.open(jobPath, FILE_READ);
  if (!file || file.isDirectory()) {
    if (file) file.close();
    error = "job JSON not found for Project Safe Z";
    return false;
  }
  JsonDocument filter;
  for (const char *key : {"version", "programSafeZ", "extraClearanceMm", "effectiveSafeZ", "resolved",
                          "workpieceHeightMm", "workZeroReference", "stockTopWorkZ", "safeZClearanceMm"}) {
    filter["projectSafeZ"][key] = true;
  }
  JsonDocument doc;
  const DeserializationError parseError =
      deserializeJson(doc, file, DeserializationOption::Filter(filter));
  file.close();
  if (parseError) {
    error = "invalid Project Safe Z metadata";
    return false;
  }
  JsonObjectConst safeZ = doc["projectSafeZ"];
  const int version = safeZ["version"] | 1;

  if (version >= 2) {
    const bool resolved = safeZ["resolved"] | false;
    if (!resolved) {
      error = "Project Safe Z is unresolved";
      return false;
    }
    const float programSafeZ = safeZ["programSafeZ"] | NAN;
    const float extraClearanceMm = safeZ["extraClearanceMm"] | NAN;
    const float storedEffective = safeZ["effectiveSafeZ"] | NAN;

    if (!isfinite(programSafeZ)) {
      error = "programSafeZ is missing or invalid";
      return false;
    }
    if (!isfinite(extraClearanceMm) || extraClearanceMm < 0.0f) {
      error = "extraClearanceMm must be non-negative";
      return false;
    }
    if (!isfinite(storedEffective)) {
      error = "effectiveSafeZ is missing or invalid";
      return false;
    }

    const bool cappedToMachineMax = safeZ["cappedToMachineMax"] | false;
    const float expectedEffective = programSafeZ + extraClearanceMm;
    if (cappedToMachineMax) {
      if (storedEffective <= 0.0f || storedEffective > expectedEffective + 0.001f) {
        error = "Project Safe Z capped effectiveSafeZ is out of range";
        return false;
      }
      effectiveSafeZ = storedEffective;
    } else {
      if (fabsf(storedEffective - expectedEffective) > 0.001f) {
        error = "Project Safe Z effectiveSafeZ does not match programSafeZ + extraClearanceMm";
        return false;
      }
      effectiveSafeZ = expectedEffective;
    }
    return true;
  }

  // Version 1 fallback if version == 1
  const bool resolved = safeZ["resolved"] | false;
  const String reference = jsonVariantString(safeZ["workZeroReference"]);
  const float clearance = safeZ["safeZClearanceMm"] | (safeZ["extraClearanceMm"] | NAN);
  float stockTop = NAN;
  if (reference == "top") {
    stockTop = 0.0f;
  } else if (reference == "bottom") {
    stockTop = safeZ["workpieceHeightMm"] | NAN;
  } else if (reference == "custom") {
    stockTop = safeZ["stockTopWorkZ"] | NAN;
  }
  if (resolved && isfinite(stockTop) && isfinite(clearance) && clearance >= 0.0f) {
    effectiveSafeZ = stockTop + clearance;
    const float storedEffective = safeZ["effectiveSafeZ"] | NAN;
    if (isfinite(storedEffective) && fabsf(storedEffective - effectiveSafeZ) > 0.001f) {
      error = "Project Safe Z derived value is stale";
      return false;
    }
    return true;
  }

  error = "Project Safe Z Version 1 metadata is unresolved or invalid";
  return false;
}

bool loadJobExecutionAuthorization(const String &jobPath, JobExecutionAuthorization &authorization,
                                   String &error) {
  File file = SD_MMC.open(jobPath, FILE_READ);
  if (!file || file.isDirectory()) {
    if (file) file.close();
    error = "job JSON not found";
    return false;
  }

  JsonDocument filter;
  filter["schemaVersion"] = true;
  filter["activeWorkZeroId"] = true;
  filter["allowedWorkspaceCommands"] = true;
  for (const char *key : {"mode", "path", "sizeBytes", "sourceFingerprint", "generatedFingerprint"}) {
    filter["activeRun"][key] = true;
  }
  for (const char *key : {"activeRunMode", "activeRunPath", "activeRunFingerprint",
                          "activeRunSizeBytes", "workZeroId", "homingEpoch", "homingSessionId"}) {
    filter["startAuthorization"][key] = true;
  }
  for (const char *key : {"result", "type", "activeRunPath", "activeRunFingerprint",
                          "activeRunSizeBytes"}) {
    filter["verificationDecision"][key] = true;
  }
  filter["generatedValidation"]["status"] = true;
  filter["feedOverride"]["startPercent"] = true;
  filter["feedOverride"]["resetTo100AfterJob"] = true;

  JsonDocument doc;
  const DeserializationError parseError =
      deserializeJson(doc, file, DeserializationOption::Filter(filter));
  file.close();
  if (parseError) {
    error = "invalid job JSON: " + String(parseError.c_str());
    return false;
  }

  authorization.schemaVersion = doc["schemaVersion"] | 0;
  authorization.activeWorkZeroId = jsonVariantString(doc["activeWorkZeroId"]);
  authorization.allowedWorkspaceCommands = doc["allowedWorkspaceCommands"] | false;

  JsonObjectConst activeRun = doc["activeRun"];
  authorization.activeRunMode = jsonVariantString(activeRun["mode"]);
  authorization.activeRunPath = normalizeSdPath(jsonVariantString(activeRun["path"]));
  authorization.activeRunSizeBytes = activeRun["sizeBytes"] | 0;
  authorization.activeRunFingerprint = authorization.activeRunMode == "generated"
                                           ? jsonVariantString(activeRun["generatedFingerprint"])
                                           : jsonVariantString(activeRun["sourceFingerprint"]);

  JsonObjectConst start = doc["startAuthorization"];
  authorization.authorizationRunMode = jsonVariantString(start["activeRunMode"]);
  authorization.authorizationRunPath = normalizeSdPath(jsonVariantString(start["activeRunPath"]));
  authorization.authorizationRunFingerprint = jsonVariantString(start["activeRunFingerprint"]);
  authorization.authorizationRunSizeBytes = start["activeRunSizeBytes"] | 0;
  authorization.authorizationWorkZeroId = jsonVariantString(start["workZeroId"]);
  authorization.authorizationHomingEpoch = start["homingEpoch"] | 0;
  authorization.authorizationHomingSessionId = jsonVariantString(start["homingSessionId"]);

  JsonObjectConst verification = doc["verificationDecision"];
  authorization.verificationResult = jsonVariantString(verification["result"]);
  authorization.verificationType = jsonVariantString(verification["type"]);
  authorization.verificationRunPath = normalizeSdPath(jsonVariantString(verification["activeRunPath"]));
  authorization.verificationRunFingerprint = jsonVariantString(verification["activeRunFingerprint"]);
  authorization.verificationRunSizeBytes = verification["activeRunSizeBytes"] | 0;
  authorization.generatedValidationStatus = jsonVariantString(doc["generatedValidation"]["status"]);
  authorization.feedStartPercent = doc["feedOverride"]["startPercent"] | 100;
  authorization.resetFeedAfterJob = doc["feedOverride"]["resetTo100AfterJob"] | true;
  return true;
}

bool isHexSha256(const String &value) {
  if (value.length() != 64) return false;
  for (size_t i = 0; i < value.length(); ++i) {
    const char c = value[i];
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) return false;
  }
  return true;
}

String bytesToHex(const uint8_t *bytes, size_t length) {
  static const char hex[] = "0123456789abcdef";
  String result;
  result.reserve(length * 2);
  for (size_t i = 0; i < length; ++i) {
    result += hex[(bytes[i] >> 4) & 0x0f];
    result += hex[bytes[i] & 0x0f];
  }
  return result;
}

String fingerprintPart(const String &fingerprint, const String &name) {
  const String marker = name + ":";
  const int start = fingerprint.indexOf(marker);
  if (start < 0) return "";
  const int valueStart = start + marker.length();
  const int end = fingerprint.indexOf(':', valueStart);
  return end < 0 ? fingerprint.substring(valueStart) : fingerprint.substring(valueStart, end);
}

bool activeRunFileMatches(const String &path, size_t expectedSize, const String &expectedFingerprint,
                          String &error) {
  if (expectedSize == 0 || expectedFingerprint.length() == 0) {
    error = "active run size and fingerprint are required";
    return false;
  }
  File file = SD_MMC.open(path, FILE_READ);
  if (!file || file.isDirectory()) {
    if (file) file.close();
    error = "active run file not found";
    return false;
  }
  if (file.size() != expectedSize) {
    file.close();
    error = "active run file size changed after authorization";
    return false;
  }

  uint8_t buffer[512];
  if (isHexSha256(expectedFingerprint)) {
    mbedtls_sha256_context context;
    uint8_t digest[32];
    mbedtls_sha256_init(&context);
    mbedtls_sha256_starts_ret(&context, 0);
    while (file.available()) {
      const size_t count = file.read(buffer, sizeof(buffer));
      if (count > 0) mbedtls_sha256_update_ret(&context, buffer, count);
    }
    mbedtls_sha256_finish_ret(&context, digest);
    mbedtls_sha256_free(&context);
    file.close();
    String expected = expectedFingerprint;
    expected.toLowerCase();
    if (bytesToHex(digest, sizeof(digest)) != expected) {
      error = "active run SHA-256 changed after authorization";
      return false;
    }
    return true;
  }

  const String expectedSizePart = fingerprintPart(expectedFingerprint, "size");
  const String expectedFnv = fingerprintPart(expectedFingerprint, "fnv1a");
  if (expectedSizePart.length() == 0 || expectedFnv.length() == 0 ||
      static_cast<size_t>(strtoull(expectedSizePart.c_str(), nullptr, 10)) != expectedSize) {
    file.close();
    error = "unsupported active run fingerprint";
    return false;
  }
  uint32_t hash = 0x811c9dc5u;
  while (file.available()) {
    const size_t count = file.read(buffer, sizeof(buffer));
    for (size_t i = 0; i < count; ++i) {
      hash ^= buffer[i];
      hash *= 0x01000193u;
    }
  }
  file.close();
  char actualFnv[9];
  snprintf(actualFnv, sizeof(actualFnv), "%08lx", static_cast<unsigned long>(hash));
  String expectedFnvLower = expectedFnv;
  expectedFnvLower.toLowerCase();
  if (String(actualFnv) != expectedFnvLower) {
    error = "active run fingerprint changed after authorization";
    return false;
  }
  return true;
}

bool validateJobExecutionAuthorization(const JobExecutionAuthorization &authorization,
                                       const String &gcodePath, const String &activeRunMode,
                                       const String &activeRunFingerprint, size_t activeRunSizeBytes,
                                       const String &workZeroId, uint32_t homingEpoch,
                                       const String &homingSessionId, String &error) {
  if (authorization.schemaVersion != 3) {
    // Evidence only: the sidecar is browser-writable and can never authorize a
    // start. Authority is the firmware-issued one-time grant checked in
    // admitJobStart (state-ownership audit F-5).
    error = "job JSON is not v3 execution evidence";
    return false;
  }
  if (activeRunMode != "source" && activeRunMode != "generated") {
    error = "activeRunMode must be source or generated";
    return false;
  }
  if (authorization.activeRunMode != activeRunMode || authorization.activeRunPath != gcodePath ||
      authorization.activeRunFingerprint != activeRunFingerprint ||
      authorization.activeRunSizeBytes != activeRunSizeBytes) {
    error = "requested file does not match job activeRun identity";
    return false;
  }
  if (authorization.authorizationRunMode != activeRunMode ||
      authorization.authorizationRunPath != gcodePath ||
      authorization.authorizationRunFingerprint != activeRunFingerprint ||
      authorization.authorizationRunSizeBytes != activeRunSizeBytes) {
    error = "start authorization does not match the active run";
    return false;
  }
  const bool verificationTypeValid = authorization.verificationType == "bounds" ||
                                     authorization.verificationType == "aircut" ||
                                     authorization.verificationType == "skipped";
  if (authorization.verificationResult != "complete" || !verificationTypeValid ||
      authorization.verificationRunPath != gcodePath ||
      authorization.verificationRunFingerprint != activeRunFingerprint ||
      authorization.verificationRunSizeBytes != activeRunSizeBytes) {
    error = "physical verification identity is stale or incomplete";
    return false;
  }
  if (authorization.activeWorkZeroId != workZeroId ||
      authorization.authorizationWorkZeroId != workZeroId ||
      authorization.authorizationHomingEpoch != homingEpoch ||
      authorization.authorizationHomingSessionId != homingSessionId) {
    error = "authorized work-zero or homing identity changed";
    return false;
  }
  if (activeRunMode == "generated" && authorization.generatedValidationStatus != "valid") {
    error = "generated active run is not validated";
    return false;
  }
  return activeRunFileMatches(gcodePath, activeRunSizeBytes, activeRunFingerprint, error);
}

struct ProductionResumeIdentity {
  bool authorized = false;
  String eventId;
  String interruptedRunId;
  String activeRunPath;
  String activeRunMode;
  String activeRunFingerprint;
  String streamPath;
  String streamFingerprint;
  size_t streamSizeBytes = 0;
  bool eventMatches = false;
  int feedStartPercent = 100;
  bool resetFeedAfterJob = true;
};

bool loadProductionResumeIdentity(const String &jobPath, const String &wantedEventId,
                                  ProductionResumeIdentity &identity, String &error) {
  File file = SD_MMC.open(jobPath, FILE_READ);
  if (!file || file.isDirectory()) {
    if (file) file.close();
    error = "job JSON not found";
    return false;
  }
  JsonDocument filter;
  for (const char *key : {"authorized", "eventId", "interruptedRunId", "activeRunPath",
                          "activeRunMode", "activeRunFingerprint", "streamPath",
                          "streamFingerprint", "streamSizeBytes"}) {
    filter["productionResumeAuthorization"][key] = true;
  }
  for (const char *key : {"id", "type", "state", "runId", "activeRunPath", "activeRunMode",
                          "activeRunFingerprint", "phase1CompletedAt", "manualRouterConfirmedAt",
                          "streamPath"}) {
    filter["recoveryHistory"][0][key] = true;
  }
  filter["feedOverride"]["startPercent"] = true;
  filter["feedOverride"]["resetTo100AfterJob"] = true;

  JsonDocument doc;
  const DeserializationError parseError =
      deserializeJson(doc, file, DeserializationOption::Filter(filter));
  file.close();
  if (parseError) {
    error = "invalid job JSON: " + String(parseError.c_str());
    return false;
  }

  JsonObjectConst auth = doc["productionResumeAuthorization"];
  identity.authorized = auth["authorized"] | false;
  identity.eventId = jsonVariantString(auth["eventId"]);
  identity.interruptedRunId = jsonVariantString(auth["interruptedRunId"]);
  identity.activeRunPath = normalizeSdPath(jsonVariantString(auth["activeRunPath"]));
  identity.activeRunMode = jsonVariantString(auth["activeRunMode"]);
  identity.activeRunFingerprint = jsonVariantString(auth["activeRunFingerprint"]);
  identity.streamPath = normalizeSdPath(jsonVariantString(auth["streamPath"]));
  identity.streamFingerprint = jsonVariantString(auth["streamFingerprint"]);
  identity.streamSizeBytes = auth["streamSizeBytes"] | 0;
  identity.feedStartPercent = doc["feedOverride"]["startPercent"] | 100;
  identity.resetFeedAfterJob = doc["feedOverride"]["resetTo100AfterJob"] | true;

  for (JsonObjectConst event : doc["recoveryHistory"].as<JsonArrayConst>()) {
    if (jsonVariantString(event["id"]) != wantedEventId) continue;
    identity.eventMatches = jsonVariantString(event["type"]) == "production-resume" &&
                            jsonVariantString(event["state"]) == "started" &&
                            jsonVariantString(event["runId"]) == identity.interruptedRunId &&
                            normalizeSdPath(jsonVariantString(event["activeRunPath"])) == identity.activeRunPath &&
                            jsonVariantString(event["activeRunMode"]) == identity.activeRunMode &&
                            jsonVariantString(event["activeRunFingerprint"]) == identity.activeRunFingerprint &&
                            jsonVariantString(event["phase1CompletedAt"]).length() > 0 &&
                            jsonVariantString(event["manualRouterConfirmedAt"]).length() > 0 &&
                            normalizeSdPath(jsonVariantString(event["streamPath"])) == identity.streamPath;
    break;
  }
  return true;
}

bool validateProductionResumeIdentity(const ProductionResumeIdentity &identity,
                                      const String &path, const String &activeRunPath,
                                      const String &activeRunMode, const String &activeRunFingerprint,
                                      const String &eventId, const String &interruptedRunId,
                                      const String &streamFingerprint, size_t streamSizeBytes,
                                      String &error) {
  if (!identity.authorized || !identity.eventMatches || identity.eventId != eventId ||
      identity.interruptedRunId != interruptedRunId || identity.activeRunPath != activeRunPath ||
      identity.activeRunMode != activeRunMode || identity.activeRunFingerprint != activeRunFingerprint ||
      identity.streamPath != path || identity.streamFingerprint != streamFingerprint ||
      identity.streamSizeBytes != streamSizeBytes) {
    error = "Production Resume metadata or stream identity is stale";
    return false;
  }
  return activeRunFileMatches(path, streamSizeBytes, streamFingerprint, error);
}

void resetFeedOverrideAfterJobIfNeeded() {
  if (!jobStatus.resetFeedOverrideAfterJob || jobStatus.feedOverridePercent == 100) {
    return;
  }

  if (sendFeedOverrideImmediate(100)) {
    logJobEvent("feed override reset to 100 after job");
  }
}

String extractWorkspaceCommand(const String &line) {
  String upper = line;
  upper.toUpperCase();

  for (int i = 0; i < upper.length(); ++i) {
    if (upper[i] != 'G') {
      continue;
    }

    String token = "G";
    int j = i + 1;
    while (j < upper.length()) {
      const char c = upper[j];
      if ((c >= '0' && c <= '9') || c == '.') {
        token += c;
        ++j;
      } else {
        break;
      }
    }

    if (token == "G54" || token == "G55" || token == "G56" || token == "G57" ||
        token == "G58" || token == "G59" || token == "G59.1" || token == "G59.2" ||
        token == "G59.3") {
      return token;
    }
  }

  return "";
}

bool handleWorkspaceCommand(const String &line) {
  const String workspace = extractWorkspaceCommand(line);
  if (workspace.length() == 0) {
    return true;
  }

  if (workspace == "G54") {
    logJobEvent("info: G54 default workspace command found.");
    return true;
  }

  const String warning = "Non-default workspace command found. This may conflict with captured work zero.";
  if (!jobStatus.allowedWorkspaceCommands) {
    setJobError(warning);
    return false;
  }

  logJobEvent("warning: " + warning + " (" + workspace + ")");
  return true;
}

bool runJobStartPreamble(int requestedFeedOverridePercent) {
  clearPriorityCommands();
  const String commands[] = {
      "M5", "G21", "G90", "G54", feedOverrideCommand(requestedFeedOverridePercent), "M400", "M114",
      "G0 Z" + String(jobStatus.safeStartZ, 3) + " F" + String(kJobStartZFeed, 0), "M400",
      "G0 F" + String(jobStatus.travelFeedMmMin, 0),
  };
  for (const String &command : commands) {
    if (!appendPriorityCommand(command)) {
      clearPriorityCommands();
      setJobError("Start preamble is too large for priority queue");
      return false;
    }
  }
  if (machineProfile.capAutoreportPos && !appendPriorityCommand("M154 S1")) {
    clearPriorityCommands();
    setJobError("Start preamble is too large for priority queue");
    return false;
  }
  jobStatus.lastPriorityCommand = "";
  jobStatus.lastPriorityResponse = "";
  jobStatus.lastPriorityError = "";
  return true;
}

void handleJobStatus() {
  server.send(200, "application/json", jobStatusJson());
}

void handleJobSelect() {
  if (!sdMounted) {
    sendJsonError(503, "SD card not mounted");
    return;
  }
  const String body = server.arg("plain");
  const String gcodePath = normalizeSdPath(extractJsonString(body, "gcodePath"));
  const String jobPath = normalizeSdPath(extractJsonString(body, "jobPath"));
  if (gcodePath.length() == 0) {
    selectedJobGcodePath = "";
    selectedJobMetaPath = "";
    server.send(200, "application/json", jobStatusJson());
    return;
  }
  if (!isSafeSdPath(gcodePath) || !SD_MMC.exists(gcodePath)) {
    sendJsonError(404, "gcode file not found");
    return;
  }
  selectedJobGcodePath = gcodePath;
  selectedJobMetaPath = jobPath;
  server.send(200, "application/json", jobStatusJson());
}

void handleRecoveryCheckpointGet() {
  String body;
  const bool available = readPersistentJobCheckpoint(body);
  String json = "{\"available\":";
  json += available ? "true" : "false";
  json += ",\"requiresReview\":";
  json += recoveryCheckpointRequiresReview ? "true" : "false";
  json += ",\"bootInterrupted\":";
  json += bootInterruptedJobDetected ? "true" : "false";
  json += ",\"requiresHoming\":";
  json += bootInterruptedJobDetected ? "true" : "false";
  json += ",\"resetReason\":\"" + jsonEscape(recoveryCheckpointResetReason) + "\"";
  json += ",\"checkpoint\":";
  json += available ? body : "null";
  json += "}";
  server.send(200, "application/json", json);
}

void handleRecoveryCheckpointAcknowledge() {
  if (jobIsActive() || jobCheckpointTracking) {
    sendJsonError(409, "cannot clear recovery evidence while a job or motion stream is active");
    return;
  }
  if (!server.hasArg("plain") || !extractJsonBool(server.arg("plain"), "confirmed", false)) {
    sendJsonError(400, "confirmed true is required after importing or deliberately dismissing recovery evidence");
    return;
  }
  clearPersistentJobCheckpoint();
  logJobEvent("recovery checkpoint acknowledged by operator");
  server.send(200, "application/json", "{\"ok\":true,\"message\":\"Recovery checkpoint cleared. Machine position remains untrusted until Home All.\"}");
}

void handleTestMotionStart() {
  String commError;
  if (!ensureControllerCommunicationActive(commError)) {
    sendJsonError(503, commError);
    return;
  }
  if (!sdMounted) {
    sendJsonError(503, "SD card is not mounted");
    return;
  }
  const MotionAdmissionResult admission = admitMotionStream(MotionStreamKind::TestMotion);
  if (!admission.allowed) {
    sendJsonError(admission.httpStatus, admission.message);
    return;
  }
  if (!server.hasArg("plain")) {
    sendJsonError(400, "missing JSON body");
    return;
  }

  const String body = server.arg("plain");
  const String path = normalizeSdPath(extractJsonString(body, "path"));
  const String jobPath = normalizeSdPath(extractJsonString(body, "jobPath"));
  const String mode = extractJsonString(body, "mode");
  const float safeZ = extractJsonFloat(body, "safeZ", NAN);
  if (!isPathUnderRoot(path, "/jobs/generated")) {
    sendJsonError(400, "test motion path must be under /jobs/generated");
    return;
  }
  if (mode != "aircut" && mode != "toolless" && mode != "bounds") {
    sendJsonError(400, "test motion mode must be aircut, toolless, or bounds");
    return;
  }
  float projectSafeZ = NAN;
  String projectSafeZError;
  if (!isPathUnderRoot(jobPath, "/jobs") ||
      !loadProjectSafeZ(jobPath, projectSafeZ, projectSafeZError) ||
      fabsf(projectSafeZ - safeZ) > 0.001f) {
    sendJsonError(409, projectSafeZError.length() > 0
                           ? projectSafeZError
                           : "test motion Safe Z does not match project metadata");
    return;
  }
  String safeZError;
  if (!validateSafeWorkZ(safeZ, true, safeZError)) {
    sendJsonError(400, safeZError);
    return;
  }

  float startX = NAN;
  float startY = NAN;
  float startZ = NAN;
  if (mode == "bounds") {
    startX = extractJsonObjectFloat(body, "startPosition", "x", NAN);
    startY = extractJsonObjectFloat(body, "startPosition", "y", NAN);
    startZ = extractJsonObjectFloat(body, "startPosition", "z", NAN);
    if (isnan(startX) || isnan(startY) || isnan(startZ)) {
      sendJsonError(400, "bounds startPosition (x, y, z) is required and must be finite");
      return;
    }
  }

  uint32_t commandCount = 0;
  String validationError;
  if (!validateTestMotionFile(path, mode, safeZ, commandCount, validationError, startX, startY, startZ)) {
    sendJsonError(400, validationError);
    return;
  }

  jobStatus = JobRunnerStatus();
  marlinAsyncLine = "";
  streamMotionMode = "G0";
  resetMotionTimingState();
  resetMotionTelemetry();
  motionTelemetryDropped = 0;
  clearPriorityCommands();
  jobStatus.state = JobRunnerState::Preparing;
  jobStatus.gcodePath = path;
  jobStatus.activeRunMode = "generated";
  jobStatus.authorizationActiveRunPath = path;
  jobStatus.startMode = "validated_test_motion";
  jobStatus.streamMode = mode;
  jobStatus.safeStartZ = safeZ;
  jobStatus.resetFeedOverrideAfterJob = false;
  jobStatus.startedAtMs = millis();
  touchJobStatus();

  File sizeFile = SD_MMC.open(path, FILE_READ);
  jobStatus.fileSize = sizeFile ? sizeFile.size() : 0;
  if (sizeFile) sizeFile.close();
  if (!openJobFileAtOffset()) {
    sendJsonError(500, jobStatus.lastError);
    return;
  }
  logJobEvent("test motion start: " + mode + " " + path + " commands=" + String(commandCount));
  jobStatus.state = JobRunnerState::Running;
  touchJobStatus();
  server.send(200, "application/json", jobStatusJson());
}

void handleProductionResumeStart() {
  String commError;
  if (!checkCommandPermission(ControllerCommandClass::OrdinarySync, commError)) {
    sendJsonError(503, commError);
    return;
  }
  if (!sdMounted) {
    sendJsonError(503, "SD card is not mounted");
    return;
  }
  const MotionAdmissionResult admission = admitMotionStream(MotionStreamKind::ProductionResume);
  if (!admission.allowed) {
    sendJsonError(admission.httpStatus, admission.message);
    return;
  }
  const bool frameTrusted = machineFrame.machineValid && machineFrame.absoluteFromHome &&
                            machineFrame.homedX && machineFrame.homedY && machineFrame.homedZ;
  if ((!frameTrusted && !machineFrame.manualWorkFrameValid) || !machineFrame.workZeroValid) {
    sendJsonError(409,
                  "production resume requires a trusted machine frame; Home All and restore the work zero first");
    return;
  }
  if (!server.hasArg("plain")) {
    sendJsonError(400, "missing JSON body");
    return;
  }

  const String body = server.arg("plain");
  const String path = normalizeSdPath(extractJsonString(body, "path"));
  const String jobPath = normalizeSdPath(extractJsonString(body, "jobPath"));
  const String activeRunPath = normalizeSdPath(extractJsonString(body, "activeRunPath"));
  const String activeRunMode = extractJsonString(body, "activeRunMode");
  const String activeRunFingerprint = extractJsonString(body, "activeRunFingerprint");
  const String streamFingerprint = extractJsonString(body, "streamFingerprint");
  const int requestedStreamSize = extractJsonInt(body, "streamSizeBytes", -1);
  const String eventId = extractJsonString(body, "eventId");
  const String interruptedRunId = extractJsonString(body, "interruptedRunId");
  const float requestedSafeZ = extractJsonFloat(body, "safeZ", NAN);

  if (!isPathUnderRoot(path, "/jobs/generated") || !path.endsWith(".production-resume.gc")) {
    sendJsonError(400, "Production Resume path must be a generated .production-resume.gc file");
    return;
  }
  if (!isPathUnderRoot(jobPath, "/jobs") || !SD_MMC.exists(jobPath)) {
    sendJsonError(404, "job JSON not found");
    return;
  }
  ProductionResumeIdentity identity;
  String identityError;
  if (!loadProductionResumeIdentity(jobPath, eventId, identity, identityError)) {
    sendJsonError(400, identityError);
    return;
  }
  float projectSafeZ = NAN;
  String projectSafeZError;
  if (!loadProjectSafeZ(jobPath, projectSafeZ, projectSafeZError) ||
      !isfinite(requestedSafeZ) || fabsf(projectSafeZ - requestedSafeZ) > 0.001f ||
      !validateSafeWorkZ(projectSafeZ, true, projectSafeZError)) {
    sendJsonError(409, projectSafeZError.length() > 0
                           ? projectSafeZError
                           : "Production Resume Safe Z does not match project metadata");
    return;
  }
  if (requestedStreamSize <= 0 ||
      !validateProductionResumeIdentity(identity, path, activeRunPath, activeRunMode,
                                        activeRunFingerprint, eventId, interruptedRunId,
                                        streamFingerprint, static_cast<size_t>(requestedStreamSize),
                                        identityError)) {
    sendJsonError(409, identityError.length() > 0 ? identityError
                                                  : "Production Resume identity is invalid");
    return;
  }

  uint32_t commandCount = 0;
  String validationError;
  if (!validateProductionResumeFile(path, commandCount, validationError)) {
    sendJsonError(400, validationError);
    return;
  }

  const int appliedFeedOverridePercent = jobStatus.feedOverridePercent;
  const int requestedFeedOverridePercent =
      identity.feedStartPercent >= 10 && identity.feedStartPercent <= 200
          ? identity.feedStartPercent
          : 100;
  jobStatus = JobRunnerStatus();
  jobStatus.feedOverridePercent = appliedFeedOverridePercent;
  streamMotionMode = "G0";
  resetMotionTimingState();
  resetMotionTelemetry();
  motionTelemetryDropped = 0;
  clearPriorityCommands();
  jobStatus.state = JobRunnerState::Preparing;
  jobStatus.gcodePath = path;
  jobStatus.jobPath = jobPath;
  jobStatus.activeRunMode = activeRunMode;
  jobStatus.activeRunFingerprint = activeRunFingerprint;
  jobStatus.authorizationActiveRunPath = activeRunPath;
  jobStatus.startMode = "prepared_production_resume";
  jobStatus.streamMode = "production-resume";
  jobStatus.allowedWorkspaceCommands = false;
  jobStatus.resetFeedOverrideAfterJob = identity.resetFeedAfterJob;
  jobStatus.startedAtMs = millis();
  touchJobStatus();

  File sizeFile = SD_MMC.open(path, FILE_READ);
  jobStatus.fileSize = sizeFile ? sizeFile.size() : 0;
  if (sizeFile) sizeFile.close();
  if (!openJobFileAtOffset()) {
    sendJsonError(500, jobStatus.lastError);
    return;
  }
  if (!beginPersistentJobCheckpoint()) {
    setJobError("could not persist the active-job checkpoint");
    sendJsonError(500, jobStatus.lastError);
    return;
  }

  if (!sendFeedOverrideImmediate(requestedFeedOverridePercent)) {
    const String failedCmd = jobStatus.lastFeedOverrideCommand;
    const String failedResp = jobStatus.lastFeedOverrideResponse;
    const String exactErr = jobStatus.lastFeedOverrideError;
    const String preambleError = exactErr.length() > 0 ? exactErr : (failedResp.length() > 0 ? failedResp : "M220 feed override command failed");

    if (jobFile) jobFile.close();
    clearPersistentJobCheckpoint();
    jobStatus = JobRunnerStatus();
    jobStatus.feedOverridePercent = appliedFeedOverridePercent;
    touchJobStatus();
    sendJsonError(503, "Production Resume failed during preamble M220 feed override (" + failedCmd + "): " + preambleError);
    return;
  }
  logJobEvent("Production Resume stream start: " + path + " commands=" + String(commandCount));
  jobStatus.state = JobRunnerState::Running;
  touchJobStatus();
  server.send(200, "application/json", jobStatusJson());
}

MachineOperationResult performJobFeedOverride(int percent) {
  String commError;
  if (!checkCommandPermission(ControllerCommandClass::OrdinarySync, commError)) {
    return {false, false, true, 503, "COMM_ERROR", commError};
  }
  if (percent < 10 || percent > 200) {
    return {false, false, true, 400, "INVALID_PAYLOAD",
            "feed override percent must be between 10 and 200"};
  }
  if (jobStatus.state == JobRunnerState::Preparing || jobStatus.state == JobRunnerState::Stopping) {
    return {false, false, true, 409, "JOB_STATE_CONFLICT",
            "feed override rejected while job is preparing or stopping"};
  }
  if (priorityCommandCount > 0 || jobStatus.priorityCommandInProgress) {
    return {false, false, true, 409, "BUSY", "higher priority command is in progress"};
  }

  const String cmd = feedOverrideCommand(percent);
  jobStatus.lastFeedOverrideCommand = cmd;
  jobStatus.lastFeedOverrideResponse = "";
  jobStatus.lastFeedOverrideError = "";
  queuePriorityCommands(cmd.c_str());
  touchJobStatus();
  logJobEvent("feed override requested: " + cmd);
  return {true, true, true, 200, "OK", "Feed override requested."};
}

void handleJobFeedOverride() {
  if (!server.hasArg("plain")) {
    sendJsonError(400, "missing JSON body");
    return;
  }
  const MachineOperationResult result =
      performJobFeedOverride(extractJsonInt(server.arg("plain"), "percent", -1));
  if (!result.ok) {
    sendJsonError(result.httpStatus, result.message);
    return;
  }
  server.send(200, "application/json", jobStatusJsonWithMessage(result.message));
}

bool jobStartCommandActive() {
  return jobStartCommand.active;
}

// Exactly-once terminal completion for the bound WS job.start command. Guarded
// by the active flag so the success, priority-error, setJobError, and Stop
// hooks can never double-publish.
void completeJobStartCommand(bool ok, const char *code, const String &message) {
  if (!jobStartCommand.active) return;
  finishWsCommand(jobStartCommand.commandId, jobStartCommand.epoch, ok, code, message.c_str());
  queueWsCommandResult(jobStartCommand.clientId, jobStartCommand.connectionGeneration,
                       jobStartCommand.commandId, ok, code, message.c_str());
  jobStartCommand = JobStartCommandState();
}

// Shared Job Start admission for the HTTP route and the authenticated WS
// command: identical validation order, error semantics, jobStatus setup,
// checkpoint-before-motion ordering, and preamble enqueue. The WS binding
// completes later from the cooperative preparation hooks; the HTTP route
// answers immediately as it always has.
// ── F-5: firmware-issued one-time job-start capability ──────────────────────
// Authorization lives only in firmware RAM. The sidecar carries evidence
// (identity records the browser asks firmware to validate); the grant is the
// only permission to start, issued once per validated evidence set, bound to
// the exact run/frame identity, and consumed by any start attempt that
// presents it. Not persisted, not mirrored into the sidecar.
struct JobStartGrant {
  bool valid = false;
  bool consumed = false;
  String token;
  String gcodePath;
  String jobPath;
  String activeRunMode;
  String activeRunFingerprint;
  size_t activeRunSizeBytes = 0;
  String workZeroId;
  uint32_t homingEpoch = 0;
  String homingSessionId;
  uint32_t issuedAtMs = 0;
};

JobStartGrant jobStartGrant;
constexpr uint32_t kJobStartGrantTtlMs = 60000;

enum class JobGrantCheck : uint8_t {
  Granted,
  NotFound,
  Consumed,
  Expired,
  IdentityChanged,
};

void clearJobStartGrant() {
  jobStartGrant = JobStartGrant();
}

void issueJobStartGrant(const String &token, const String &gcodePath, const String &jobPath,
                        const String &activeRunMode, const String &activeRunFingerprint,
                        size_t activeRunSizeBytes, const String &workZeroId,
                        uint32_t homingEpoch, const String &homingSessionId) {
  jobStartGrant.valid = true;
  jobStartGrant.consumed = false;
  jobStartGrant.token = token;
  jobStartGrant.gcodePath = gcodePath;
  jobStartGrant.jobPath = jobPath;
  jobStartGrant.activeRunMode = activeRunMode;
  jobStartGrant.activeRunFingerprint = activeRunFingerprint;
  jobStartGrant.activeRunSizeBytes = activeRunSizeBytes;
  jobStartGrant.workZeroId = workZeroId;
  jobStartGrant.homingEpoch = homingEpoch;
  jobStartGrant.homingSessionId = homingSessionId;
  jobStartGrant.issuedAtMs = millis();
}

// Any job.start attempt presenting the token consumes the grant, whether or not
// the attempt succeeds: retry always requires fresh authorization.
JobGrantCheck checkAndConsumeJobStartGrant(const String &token, const String &gcodePath,
                                           const String &jobPath, const String &activeRunMode,
                                           const String &activeRunFingerprint,
                                           size_t activeRunSizeBytes, const String &workZeroId,
                                           uint32_t homingEpoch, const String &homingSessionId) {
  if (!jobStartGrant.valid || jobStartGrant.consumed || jobStartGrant.token != token) {
    return jobStartGrant.consumed ? JobGrantCheck::Consumed : JobGrantCheck::NotFound;
  }
  jobStartGrant.consumed = true;
  if (millis() - jobStartGrant.issuedAtMs > kJobStartGrantTtlMs) {
    return JobGrantCheck::Expired;
  }
  if (jobStartGrant.gcodePath != gcodePath || jobStartGrant.jobPath != jobPath ||
      jobStartGrant.activeRunMode != activeRunMode ||
      jobStartGrant.activeRunFingerprint != activeRunFingerprint ||
      jobStartGrant.activeRunSizeBytes != activeRunSizeBytes ||
      jobStartGrant.workZeroId != workZeroId || jobStartGrant.homingEpoch != homingEpoch ||
      jobStartGrant.homingSessionId != homingSessionId) {
    return JobGrantCheck::IdentityChanged;
  }
  return JobGrantCheck::Granted;
}

// Authorize-start: validate the exact objective evidence against the live
// frame, then mint an opaque 128-bit capability. No browser value participates
// in the decision.
void handleJobAuthorizeStart() {
  String commError;
  if (!ensureControllerCommunicationActive(commError)) {
    sendJsonError(503, commError);
    return;
  }
  if (!server.hasArg("plain")) {
    sendJsonError(400, "missing JSON body");
    return;
  }
  const MotionAdmissionResult admission = admitMotionStream(MotionStreamKind::Job);
  if (!admission.allowed) {
    sendJsonError(admission.httpStatus, admission.message);
    return;
  }
  const String body = server.arg("plain");
  const String gcodePath = normalizeSdPath(extractJsonString(body, "gcodePath"));
  const String jobPath = normalizeSdPath(extractJsonString(body, "jobPath"));
  const String activeRunMode = extractJsonString(body, "activeRunMode");
  const String activeRunFingerprint = extractJsonString(body, "activeRunFingerprint");
  const int requestedActiveRunSize = extractJsonInt(body, "activeRunSizeBytes", -1);
  const String requestedWorkZeroId = extractJsonString(body, "workZeroId");
  const int requestedHomingEpoch = extractJsonInt(body, "homingEpoch", -1);
  const String requestedHomingSessionId = extractJsonString(body, "homingSessionId");
  String startMode = extractJsonString(body, "startMode");
  if (startMode.length() == 0) startMode = "use_active_work_zero";

  if (startMode == "use_manual_work_frame") {
    const String requestedBootSessionId = extractJsonString(body, "bootSessionId");
    if (!machineFrame.manualWorkFrameValid || !machineFrame.workZeroValid ||
        requestedBootSessionId.length() == 0 || requestedBootSessionId != bootSessionId) {
      sendJsonError(409,
                    "manual work frame expired; confirm Continue without homing and work zero again");
      return;
    }
  } else {
    if (!machineFrame.machineValid || !machineFrame.absoluteFromHome || !machineFrame.workZeroValid ||
        requestedWorkZeroId.length() == 0 || requestedHomingEpoch < 0 ||
        requestedHomingSessionId.length() == 0 ||
        static_cast<uint32_t>(requestedHomingEpoch) != machineFrame.homingEpoch ||
        requestedHomingSessionId != machineFrame.homingSessionId) {
      sendJsonError(409,
                    "active work zero does not match this absolute Home All session; restore or set work zero again");
      return;
    }
  }

  JobExecutionAuthorization authorization;
  String authorizationError;
  if (!loadJobExecutionAuthorization(jobPath, authorization, authorizationError)) {
    sendJsonError(400, authorizationError);
    return;
  }
  if (requestedActiveRunSize <= 0 ||
      !validateJobExecutionAuthorization(authorization, gcodePath, activeRunMode,
                                         activeRunFingerprint,
                                         static_cast<size_t>(requestedActiveRunSize),
                                         requestedWorkZeroId,
                                         static_cast<uint32_t>(requestedHomingEpoch),
                                         requestedHomingSessionId, authorizationError)) {
    sendJsonError(409, authorizationError.length() > 0 ? authorizationError
                                                       : String("active run authorization is invalid"));
    return;
  }

  String token;
  for (int block = 0; block < 4; ++block) {
    char hex[9];
    snprintf(hex, sizeof(hex), "%08lx", static_cast<unsigned long>(esp_random()));
    token += hex;
  }
  issueJobStartGrant(token, gcodePath, jobPath, activeRunMode, activeRunFingerprint,
                     static_cast<size_t>(requestedActiveRunSize), requestedWorkZeroId,
                     static_cast<uint32_t>(requestedHomingEpoch), requestedHomingSessionId);
  String json = "{\"ok\":true,\"startGrant\":\"" + jsonEscape(token) +
                "\",\"expiresInSeconds\":" + String(kJobStartGrantTtlMs / 1000) + "}";
  server.send(200, "application/json", json);
}

MachineOperationResult admitJobStart(const String &body, const WsCommandEntry *entry) {
  String commError;
  if (!ensureControllerCommunicationActive(commError)) {
    return {false, false, true, 503, "COMM_ERROR", commError};
  }
  if (!sdMounted) {
    return {false, false, true, 503, "PRECONDITION_FAILED", "SD card is not mounted"};
  }
  const MotionAdmissionResult admission = admitMotionStream(MotionStreamKind::Job);
  if (!admission.allowed) {
    return {false, false, true, admission.httpStatus, admission.code, admission.message};
  }
  if (body.length() == 0) {
    return {false, false, true, 400, "INVALID_PAYLOAD", "missing JSON body"};
  }

  const String gcodePath = normalizeSdPath(extractJsonString(body, "gcodePath"));
  const String jobPath = normalizeSdPath(extractJsonString(body, "jobPath"));
  const String activeRunMode = extractJsonString(body, "activeRunMode");
  const String activeRunFingerprint = extractJsonString(body, "activeRunFingerprint");
  const int requestedActiveRunSize = extractJsonInt(body, "activeRunSizeBytes", -1);
  String startMode = extractJsonString(body, "startMode");
  if (startMode.length() == 0) startMode = "use_active_work_zero";
  if (startMode != "use_active_work_zero" && startMode != "use_manual_work_frame") {
    return {false, false, true, 400, "INVALID_PAYLOAD",
            "startMode must use an active homed or manually confirmed work frame"};
  }
  const String requestedBootSessionId = extractJsonString(body, "bootSessionId");
  const int requestedHomingEpoch = extractJsonInt(body, "homingEpoch", -1);
  const String requestedHomingSessionId = extractJsonString(body, "homingSessionId");
  const String requestedWorkZeroId = extractJsonString(body, "workZeroId");
  const float requestedZeroX = extractJsonFloat(body, "workZeroMachineX", NAN);
  const float requestedZeroY = extractJsonFloat(body, "workZeroMachineY", NAN);
  const float requestedZeroZ = extractJsonFloat(body, "workZeroMachineZ", NAN);
  if (startMode == "use_manual_work_frame") {
    if (!machineFrame.manualWorkFrameValid || !machineFrame.workZeroValid ||
        requestedBootSessionId.length() == 0 || requestedBootSessionId != bootSessionId) {
      return {false, false, true, 409, "FRAME_STATE_CONFLICT",
              "manual work frame expired; confirm Continue without homing and work zero again"};
    }
  } else {
    if (!machineFrame.machineValid || !machineFrame.absoluteFromHome || !machineFrame.workZeroValid ||
        requestedWorkZeroId.length() == 0 || requestedHomingEpoch < 0 || requestedHomingSessionId.length() == 0 ||
        static_cast<uint32_t>(requestedHomingEpoch) != machineFrame.homingEpoch ||
        requestedHomingSessionId != machineFrame.homingSessionId ||
        !isfinite(requestedZeroX) || !isfinite(requestedZeroY) || !isfinite(requestedZeroZ) ||
        fabs(requestedZeroX - machineFrame.workZeroMachineX) > 0.05f ||
        fabs(requestedZeroY - machineFrame.workZeroMachineY) > 0.05f ||
        fabs(requestedZeroZ - machineFrame.workZeroMachineZ) > 0.05f) {
      return {false, false, true, 409, "FRAME_STATE_CONFLICT",
              "active work zero does not match this absolute Home All session; restore or set work zero again"};
    }
  }
  const float safeStartZ = extractJsonFloat(body, "safeStartZ", NAN);
  String safeZError;
  if (!validateSafeWorkZ(safeStartZ, true, safeZError)) {
    return {false, false, true, 400, "INVALID_PAYLOAD", safeZError};
  }
  const uint32_t normalizedHomingEpoch =
      requestedHomingEpoch >= 0 ? static_cast<uint32_t>(requestedHomingEpoch) : 0;
  const String requestedStartGrant = extractJsonString(body, "startGrant");
  const JobGrantCheck grantCheck = checkAndConsumeJobStartGrant(
      requestedStartGrant, gcodePath, jobPath, activeRunMode, activeRunFingerprint,
      static_cast<size_t>(requestedActiveRunSize > 0 ? requestedActiveRunSize : 0),
      requestedWorkZeroId, normalizedHomingEpoch, requestedHomingSessionId);
  if (grantCheck != JobGrantCheck::Granted) {
    const char *grantCode = grantCheck == JobGrantCheck::NotFound      ? "START_GRANT_REQUIRED"
                            : grantCheck == JobGrantCheck::Consumed   ? "START_GRANT_INVALID"
                            : grantCheck == JobGrantCheck::Expired    ? "START_GRANT_EXPIRED"
                                                                      : "START_GRANT_IDENTITY_CHANGED";
    const char *grantMessage = grantCheck == JobGrantCheck::NotFound
                                   ? "job start requires a fresh firmware-issued start grant (/api/job/authorize-start)"
                               : grantCheck == JobGrantCheck::Expired
                                   ? "start grant expired; request a new one"
                               : grantCheck == JobGrantCheck::IdentityChanged
                                   ? "start grant no longer matches the run or machine identity"
                                   : "start grant was already used";
    return {false, false, true, 403, grantCode, grantMessage};
  }
  const float travelFeedMmMin = clampFloat(
      extractJsonFloat(body, "travelFeedMmMin", kDefaultTravelFeed), 600.0f, 6000.0f);
  const bool sourceRunPath = isPathUnderRoot(gcodePath, "/gcode");
  const bool generatedRunPath = isPathUnderRoot(gcodePath, "/jobs/generated");
  if (!sourceRunPath && !generatedRunPath) {
    return {false, false, true, 400, "INVALID_PAYLOAD",
            "gcodePath must be under /gcode or explicit /jobs/generated"};
  }
  if (!isPathUnderRoot(jobPath, "/jobs")) {
    return {false, false, true, 400, "INVALID_PAYLOAD", "jobPath must be under /jobs"};
  }
  if (!SD_MMC.exists(gcodePath)) {
    return {false, false, true, 404, "FILE_NOT_FOUND", "G-code file not found"};
  }
  if (!SD_MMC.exists(jobPath)) {
    return {false, false, true, 404, "FILE_NOT_FOUND", "job JSON not found"};
  }
  JobExecutionAuthorization authorization;
  String authorizationError;
  if (!loadJobExecutionAuthorization(jobPath, authorization, authorizationError)) {
    return {false, false, true, 400, "INVALID_PAYLOAD", authorizationError};
  }
  float projectSafeZ = NAN;
  if (!loadProjectSafeZ(jobPath, projectSafeZ, authorizationError) ||
      fabsf(projectSafeZ - safeStartZ) > 0.001f) {
    return {false, false, true, 409, "PRECONDITION_FAILED",
            authorizationError.length() > 0 ? authorizationError
                                            : String("job start Safe Z does not match project metadata")};
  }
  if (requestedActiveRunSize <= 0 ||
      !validateJobExecutionAuthorization(authorization, gcodePath, activeRunMode,
                                         activeRunFingerprint,
                                         static_cast<size_t>(requestedActiveRunSize),
                                         requestedWorkZeroId, normalizedHomingEpoch,
                                         requestedHomingSessionId, authorizationError)) {
    return {false, false, true, 409, "PRECONDITION_FAILED",
            authorizationError.length() > 0 ? authorizationError
                                            : String("active run authorization is invalid")};
  }

  const int appliedFeedOverridePercent = jobStatus.feedOverridePercent;
  const int requestedFeedOverridePercent =
      authorization.feedStartPercent >= 10 && authorization.feedStartPercent <= 200
          ? authorization.feedStartPercent
          : 100;
  jobStatus = JobRunnerStatus();
  jobStatus.feedOverridePercent = appliedFeedOverridePercent;
  marlinAsyncLine = "";
  streamMotionMode = "G0";
  resetMotionTimingState();
  resetMotionTelemetry();
  motionTelemetryDropped = 0;
  clearPriorityCommands();
  jobStatus.state = JobRunnerState::Preparing;
  jobStatus.gcodePath = gcodePath;
  jobStatus.jobPath = jobPath;
  jobStatus.activeRunMode = activeRunMode;
  jobStatus.activeRunFingerprint = activeRunFingerprint;
  jobStatus.authorizationActiveRunPath = gcodePath;
  jobStatus.workZeroId = requestedWorkZeroId;
  jobStatus.homingEpoch = normalizedHomingEpoch;
  jobStatus.homingSessionId = requestedHomingSessionId;
  jobStatus.startMode = startMode;
  jobStatus.safeStartZ = safeStartZ;
  jobStatus.travelFeedMmMin = travelFeedMmMin;
  jobStatus.allowedWorkspaceCommands = authorization.allowedWorkspaceCommands;
  jobStatus.resetFeedOverrideAfterJob = authorization.resetFeedAfterJob;
  jobStatus.startedAtMs = millis();
  touchJobStatus();

  File sizeFile = SD_MMC.open(gcodePath, FILE_READ);
  if (!sizeFile || sizeFile.isDirectory()) {
    if (sizeFile) {
      sizeFile.close();
    }
    setJobError("could not open G-code file");
    return {false, true, true, 500, "EXECUTION_FAILED", jobStatus.lastError};
  }
  jobStatus.fileSize = sizeFile.size();
  sizeFile.close();

  if (!openJobFileAtOffset()) {
    return {false, true, true, 500, "EXECUTION_FAILED", jobStatus.lastError};
  }
  // Checkpoint-before-motion invariant: the persistent active-job checkpoint is
  // established BEFORE the first Marlin preamble command is enqueued. On
  // failure the job errors terminally and no preamble command is ever sent.
  if (!beginPersistentJobCheckpoint()) {
    setJobError("could not persist the active-job checkpoint");
    return {false, true, true, 500, "PERSISTENCE_ERROR", jobStatus.lastError};
  }

  logJobEvent("start: " + gcodePath);
  if (!runJobStartPreamble(requestedFeedOverridePercent)) {
    return {false, true, true, 500, "EXECUTION_FAILED", jobStatus.lastError};
  }
  if (entry != nullptr) {
    // Bind the WS command: the terminal result is published by the cooperative
    // preparation hooks (RUNNING / failure / Stop), never here.
    jobStartCommand = JobStartCommandState();
    jobStartCommand.active = true;
    jobStartCommand.epoch = entry->epoch;
    strncpy(jobStartCommand.commandId, entry->commandId, kWsCommandIdMaxLength);
    jobStartCommand.clientId = entry->clientId;
    jobStartCommand.connectionGeneration = entry->connectionGeneration;
  }
  touchJobStatus();
  return {true, true, true, 200, "OK", "Job start admitted; preparation in progress"};
}

void handleJobStart() {
  const MachineOperationResult result = admitJobStart(server.hasArg("plain") ? server.arg("plain") : "", nullptr);
  if (!result.ok) {
    sendJsonError(result.httpStatus, result.message);
    return;
  }
  server.send(200, "application/json", jobStatusJson());
}

MachineOperationResult performJobPause() {
  if (jobStatus.state != JobRunnerState::Running) {
    return {false, false, true, 409, "JOB_STATE_CONFLICT", "job is not running"};
  }

  String message;
  const bool isGrbl = (controllerConfigState.activeType == ControllerType::Grbl);
  if (isGrbl || machineProfile.capRealtimeReporting) {
    String writeErr;
    const bool sent = isGrbl
                          ? writeControllerRealtimeByte('!', ControllerCommandClass::ManagedJobStream, 0, true, writeErr)
                          : writeControllerLine("P000", ControllerCommandClass::ManagedJobStream, true, writeErr);
    if (!sent) {
      const String error = String(isGrbl ? "GRBL realtime pause (!)" : "P000 realtime pause") + " rejected: " +
                           (writeErr.length() > 0 ? writeErr : "UART write failed");
      if (isGrbl) {
        setJobCommunicationLost(error, "!");
      } else {
        setJobCommunicationLost(error, "P000");
      }
      touchJobStatus();
      return {false, true, true, 503, "COMM_ERROR", jobStatus.lastError};
    }
    if (isGrbl) {
      controllerConfigState.motionState = ControllerMotionState::Hold;
      controllerConfigState.motionComplete = false;
    }
    jobStatus.pauseRequested = true;
    jobStatus.stopRequested = false;
    jobStatus.directResumeValid = true;
    jobStatus.pauseInterruptedForManualMotion = false;
    jobStatus.pauseRealtimeHold = true;
    jobStatus.pauseMode = "realtime";
    jobStatus.state = JobRunnerState::PausedIntact;
    jobStatus.pauseRequested = false;
    jobStatus.pausedAtMs = millis();
    jobStatus.streamingPausedReason = isGrbl
        ? "GRBL feed hold (!) active. Direct Resume (~) is valid until any manual movement."
        : "Motion held — cutter remains running. Direct Resume is valid until any manual movement.";
    message = isGrbl
        ? "GRBL realtime feed hold requested with '!'."
        : "Realtime hold requested with P000. Motion held — cutter remains running.";
  } else {
    jobStatus.pauseRequested = true;
    jobStatus.stopRequested = false;
    jobStatus.directResumeValid = true;
    jobStatus.pauseInterruptedForManualMotion = false;
    jobStatus.pauseRealtimeHold = false;
    jobStatus.pauseMode = "boundary";
    jobStatus.state = JobRunnerState::Pausing;
    jobStatus.streamingPausedReason =
        "Pause pending at the next safely resumable command boundary; cutter remains running.";
    message = "Pause pending. The current command will finish before PAUSED_INTACT.";
  }
  touchJobStatus();
  logJobEvent("pause requested: " + jobStatus.gcodePath + " mode=" + jobStatus.pauseMode);
  return {true, true, true, 200, "OK", message};
}

void handleJobPause() {
  const MachineOperationResult result = performJobPause();
  if (!result.ok) {
    sendJsonError(result.httpStatus, result.message);
    return;
  }
  server.send(200, "application/json", jobStatusJsonWithMessage(result.message));
}

MachineOperationResult performJobResume() {
  if (jobStatus.state == JobRunnerState::Paused && jobStatus.toolChangePending) {
    return {false, false, true, 409, "JOB_STATE_CONFLICT",
            "complete the pending tool change before resuming"};
  }
  if (jobStatus.state != JobRunnerState::PausedIntact || !jobStatus.directResumeValid) {
    return {false, false, true, 409, "JOB_STATE_CONFLICT",
            "direct Resume is unavailable; review Recovery"};
  }
  if (jobStatus.stopRequested) {
    return {false, false, true, 409, "JOB_STATE_CONFLICT", "job stop has been requested"};
  }

  const bool realtimeHold = jobStatus.pauseRealtimeHold;
  if (!realtimeHold && !openJobFileAtOffset()) {
    return {false, true, true, 500, "IO_ERROR", jobStatus.lastError};
  }
  if (realtimeHold) {
    String writeErr;
    const bool sent = (controllerConfigState.activeType == ControllerType::Grbl)
                          ? writeControllerRealtimeByte('~', ControllerCommandClass::ManagedJobStream, 0, true, writeErr)
                          : writeControllerLine("R000", ControllerCommandClass::ManagedJobStream, true, writeErr);
    if (!sent) {
      jobStatus.lastError = String(controllerConfigState.activeType == ControllerType::Grbl ? "~" : "R000") +
                            " realtime resume rejected: " +
                            (writeErr.length() > 0 ? writeErr : "UART write failed");
      touchJobStatus();
      return {false, true, true, 503, "COMM_ERROR", jobStatus.lastError};
    }
  } else {
    jobResponseBuffer = "";
    jobWaitingForOk = false;
  }

  jobStatus.pauseRequested = false;
  jobStatus.streamingPausedReason = "";
  jobStatus.state = JobRunnerState::Resuming;
  jobStatus.pauseRealtimeHold = false;
  jobStatus.directResumeValid = false;
  jobStatus.pauseMode = "none";
  touchJobStatus();
  logJobEvent("resume: " + jobStatus.gcodePath);
  return {true, true, true, 200, "OK", "Resume requested."};
}

void handleJobResume() {
  const MachineOperationResult result = performJobResume();
  if (!result.ok) {
    sendJsonError(result.httpStatus, result.message);
    return;
  }
  server.send(200, "application/json", jobStatusJsonWithMessage(result.message));
}

void handleToolChangeComplete() {
  if (jobStatus.state != JobRunnerState::Paused || !jobStatus.toolChangePending ||
      !jobStatus.toolChangeReady) {
    sendJsonError(409, "no completed M6 stop is waiting for confirmation");
    return;
  }
  if (!server.hasArg("plain") || !extractJsonBool(server.arg("plain"), "confirmed", false)) {
    sendJsonError(400, "confirmed true is required after the tool has been installed");
    return;
  }
  if (!extractJsonBool(server.arg("plain"), "routerReady", false)) {
    sendJsonError(400, "routerReady true is required after verifying the router or spindle state");
    return;
  }
  if (jogIsActive() || priorityCommandCount > 0 || jobStatus.priorityCommandInProgress ||
      machineOperationActive()) {
    sendJsonError(409, "stop jog motion before completing the tool change");
    return;
  }
  if (!jobStatus.toolChangeZZeroCompleted) {
    sendJsonError(409, "set Z zero manually or with the configured touch plate before continuing");
    return;
  }
  if (!openJobFileAtOffset()) {
    sendJsonError(500, jobStatus.lastError);
    return;
  }
  if (jobStatus.toolChangeHandling == "park") {
    if (!jobStatus.toolChangeReturnPositionCaptured || !machineFrame.absoluteFromHome) {
      sendJsonError(409, "the pre-park return position is unavailable; stop and recover the job manually");
      return;
    }
    String parkError;
    if (!toolChangeParkIsWithinMachine(parkError)) {
      sendJsonError(409, parkError + "; update tool-change settings before continuing");
      return;
    }
    clearPriorityCommands();
    const String returnCommands[] = {
        "G21", "G90",
        "G53 G0 Z" + String(toolChangeSettings.parkMachineZ, 3) + " F" + String(kJobStartZFeed, 0),
        "M400", "G54",
        "G0 X" + String(jobStatus.toolChangeReturnWorkX, 3) +
            " Y" + String(jobStatus.toolChangeReturnWorkY, 3) +
            " F" + String(jobStatus.travelFeedMmMin, 0),
        "M400",
        "G0 Z" + String(jobStatus.toolChangeReturnWorkZ, 3) + " F" + String(kJobStartZFeed, 0),
        "M400", "M114",
    };
    for (const String &command : returnCommands) {
      if (!appendPriorityCommand(command)) {
        setJobError("Tool-change return sequence is too large for priority queue");
        sendJsonError(500, jobStatus.lastError);
        return;
      }
    }
    jobStatus.lastPriorityCommand = "";
    jobStatus.lastPriorityResponse = "";
    jobStatus.lastPriorityError = "";
  }

  jobStatus.activeToolNumber = jobStatus.toolChangeToolNumber;
  jobStatus.toolChangeToolConfirmed = true;
  jobStatus.toolChangeRouterReadyConfirmed = true;
  jobStatus.toolChangePhase = "RESUMING";
  jobStatus.toolChangePending = false;
  jobStatus.toolChangeReady = false;
  jobStatus.pauseRequested = false;
  jobStatus.streamingPausedReason = "";
  jobStatus.state = JobRunnerState::Resuming;
  jobResponseBuffer = "";
  jobWaitingForOk = false;
  jobStatus.lastAcknowledgedByteOffset = jobStatus.currentByteOffset;
  jobStatus.lastAcknowledgedLineNumber = jobStatus.currentLineNumber;
  if (!persistToolChangeTransition()) {
    setJobError("could not persist confirmed tool-change state");
    sendJsonError(500, jobStatus.lastError);
    return;
  }
  logJobEvent("tool change confirmed: T" + String(jobStatus.activeToolNumber));
  server.send(200, "application/json", jobStatusJsonWithMessage("Tool change confirmed. Resume requested."));
}

bool beginPausedManualInterruption() {
  if (jobStatus.state != JobRunnerState::PausedIntact || !jobStatus.directResumeValid) return false;
  if (jobFile) jobFile.close();
  jobWaitingForOk = false;
  jobResponseBuffer = "";
  jobStatus.directResumeValid = false;
  const bool isTestMotion = jobStatus.startMode == "validated_test_motion";
  jobStatus.pauseInterruptedForManualMotion = !isTestMotion;
  jobStatus.state = JobRunnerState::Stopping;
  jobStatus.stopEmergencyParserDetected = machineProfile.capEmergencyParser;
  jobStatus.stopWarning = machineProfile.capEmergencyParser
                              ? ""
                              : "Marlin EMERGENCY_PARSER was not detected. Held motion cancellation may not be immediate.";
  jobStatus.streamingPausedReason =
      isTestMotion
          ? "Manual movement requested during test motion. Stopping test motion cleanly."
          : "Manual movement requested. Cancelling direct Resume with M410; M5 follows only after motion stops.";
  startImmediateStopPrioritySequence();
  if (!isTestMotion) {
    if (writePersistentJobCheckpoint(false, true, "manual movement invalidated intact pause")) {
      jobCheckpointTracking = false;
    } else {
      logJobEvent("warning: could not persist paused manual-movement evidence");
    }
  }
  resetJobSubstates(JobSubstateResetScope::StopInitiated);
  invalidateMachineFrame(FrameInvalidationScope::Full, FrameInvalidationReason::PausedManualInterruption);
  touchJobStatus();
  logJobEvent(isTestMotion ? "paused test motion stopped for manual movement"
                           : "paused direct Resume invalidated for manual movement");
  return true;
}

void handlePausedManualInterruption() {
  if (jobStatus.state == JobRunnerState::RecoveryRequired) {
    server.send(200, "application/json",
                jobStatusJsonWithMessage("Direct Resume is invalid. Manual movement may proceed through Recovery."));
    return;
  }
  if (!beginPausedManualInterruption()) {
    sendJsonError(409, "job is not in PAUSED_INTACT");
    return;
  }
  server.send(202, "application/json",
              jobStatusJsonWithMessage(
                  "Direct Resume invalidated. Wait for RECOVERY_REQUIRED before manual movement."));
}

void applyAllGpioHardwareSafe();
void abortActiveProbe(const char *reason);

MachineOperationResult performJobStop() {
  applyAllGpioHardwareSafe();
  abortActiveProbe("Aborted by Stop");
  if (jobStartCommandActive()) {
    // Stop during PREPARING: cancel the in-flight job.start with one terminal
    // ABORTED_BY_STOP result. The stop sequence below replaces the preamble
    // queue, so no further start step runs and the job can never reach RUNNING.
    completeJobStartCommand(false, "ABORTED_BY_STOP", "Job start cancelled by Stop during preparation");
  }
  if (machineOperationActive()) {
    // Stop preempts a running Home/Zero transaction from ANY job state: no
    // later phase may run, the operation gets exactly one terminal
    // ABORTED_BY_STOP disposition. For an in-flight Home G28 the emergency
    // stop sequence (M112 alone) replaces the UART — M410 is withheld because
    // a quickstop injected mid-homing wedges this Marlin build. Cancellation
    // applies no frame mutations, so an interrupted Home can never publish a
    // trusted frame; the emergency stop invalidates the previous frame as
    // untrusted as well.
    const bool homeOperationInterrupted = homeOperationInFlight();
    cancelMachineOperation("ABORTED_BY_STOP", "Machine operation cancelled by Stop");
    if (jobFile) jobFile.close();
    jobWaitingForOk = false;
    jobResponseBuffer = "";
    resetJobSubstates(JobSubstateResetScope::StopInitiated);
    jobStatus.pauseInterruptedForManualMotion = false;
    jobStatus.stopDuringHomingLeg = homeOperationInterrupted;
    jobStatus.state = JobRunnerState::Stopping;
    jobStatus.stopEmergencyParserDetected = machineProfile.capEmergencyParser;
    if (homeOperationInterrupted) {
      // Emergency kill: M112 alone, first on the wire. Physical motion stops
      // immediately (steppers disabled); preserving the Marlin session is
      // secondary. Restart (M999 attempt or power cycle) + Home All required.
      jobStatus.stopWarning =
          "EMERGENCY STOPPING: M112 sent to kill the controller. Steppers are disabled - the gantry may drop. Controller restart and Home All will be required.";
      jobStatus.streamingPausedReason = "EMERGENCY STOPPING...";
      startHomingEmergencyStopSequence();
    } else {
      jobStatus.stopWarning = machineProfile.capEmergencyParser
                                  ? ""
                                  : "Marlin EMERGENCY_PARSER was not detected. M410 was sent first, but immediate interruption cannot be guaranteed.";
      jobStatus.streamingPausedReason =
          "Stop cancelled a machine operation with M410 quickstop. Position is untrusted until Home All.";
      startImmediateStopPrioritySequence();
    }
    invalidateMachineFrame(FrameInvalidationScope::Full, FrameInvalidationReason::JobQuickstop);
    touchJobStatus();
    logJobEvent(homeOperationInterrupted
        ? String("stop cancelled the active homing operation; M410 withheld")
        : String("stop cancelled an active machine operation"));
    return {
      true, true, true, 200, "OK",
      "Stop now cancelled the running machine operation with M410 quickstop. Position and recovery must be verified after the quickstop."
    };
  }
  if (jogIsActive()) {
    // Stop also halts an active machine jog. The M410/M5 quickstop issued by
    // stopJogInternal(true) matches the existing /api/jog/stop emergency path,
    // so the software Stop covers jog motion instead of leaving an enabled
    // button whose firmware action targets only job/operation motion.
    stopJogInternal(true);
    logJobEvent("stop cancelled an active jog with M410 quickstop");
    return {
      true, true, true, 200, "OK",
      "Stop cancelled the active jog with M410 quickstop. Position is untrusted until Home All."
    };
  }
  if (jobStatus.state == JobRunnerState::Stopping) {
    return {true, true, true, 200, "OK",
            "Stop now already requested. M410 quickstop is in progress."};
  }
  const bool communicationLostStop =
      jobStatus.state == JobRunnerState::Error && jobStatus.errorCode == "COMMUNICATION_LOST";
  if (controllerKilledByEmergencyStop) {
    // Idempotent emergency stop: the controller is already killed; nothing
    // further can or should be sent until it restarts.
    return {true, true, true, 200, "OK",
            "EMERGENCY STOP already sent. The controller is killed; restart the printer (power cycle), then Home All."};
  }
  if (jobStatus.state != JobRunnerState::Preparing && jobStatus.state != JobRunnerState::Running &&
      jobStatus.state != JobRunnerState::Pausing &&
      jobStatus.state != JobRunnerState::PausedIntact &&
      jobStatus.state != JobRunnerState::Paused &&
      jobStatus.state != JobRunnerState::Resuming && !communicationLostStop) {
    return {false, false, true, 409, "JOB_STATE_CONFLICT", "job is not active"};
  }

  if (jobFile) jobFile.close();
  jobWaitingForOk = false;
  jobResponseBuffer = "";
  resetJobSubstates(JobSubstateResetScope::StopInitiated);
  jobStatus.pauseInterruptedForManualMotion = false;
  jobStatus.state = JobRunnerState::Stopping;
  jobStatus.stopEmergencyParserDetected = machineProfile.capEmergencyParser;
  jobStatus.stopWarning = communicationLostStop
                              ? "Controller communication is lost. M410 and M5 are being attempted, but receipt cannot be confirmed. Use the physical emergency stop."
                              : machineProfile.capEmergencyParser
                                    ? ""
                                    : "Marlin EMERGENCY_PARSER was not detected. M410 was sent first, but immediate interruption cannot be guaranteed.";
  jobStatus.streamingPausedReason = communicationLostStop
                                        ? jobStatus.stopWarning
                                        : machineProfile.capEmergencyParser
                                              ? "Stop now requested. M410 quickstop was sent; M5 output shutdown will follow. Position is untrusted until Home All."
                                              : jobStatus.stopWarning + " Position is untrusted until Home All.";
  startImmediateStopPrioritySequence();
  invalidateMachineFrame(FrameInvalidationScope::Full, FrameInvalidationReason::JobQuickstop);
  touchJobStatus();
  logJobEvent("stop requested: " + jobStatus.gcodePath +
              " emergencyParser=" + String(machineProfile.capEmergencyParser ? "detected" : "not-detected"));
  return {
    true, true, true, 200, "OK",
    communicationLostStop
      ? "Best-effort remote Stop requested during communication loss. Controller receipt cannot be confirmed; use the physical emergency stop."
      : machineProfile.capEmergencyParser
      ? "Stop now requested. Position and recovery must be verified after M410 quickstop."
      : "Stop now requested, but Marlin EMERGENCY_PARSER was not detected; immediate interruption cannot be guaranteed. Home All before further motion."
  };
}

void handleJobStop() {
  const MachineOperationResult result = performJobStop();
  if (!result.ok) {
    sendJsonError(result.httpStatus, result.message);
    return;
  }
  server.send(200, "application/json", jobStatusJsonWithMessage(result.message));
}

void handleJogStatus() {
  server.send(200, "application/json", jogStatusJson());
}

void handleJogStart() {
  String commError;
  if (!checkCommandPermission(ControllerCommandClass::OrdinarySync, commError)) {
    sendJsonError(503, commError);
    return;
  }
  if (jobStatus.state == JobRunnerState::PausedIntact) {
    beginPausedManualInterruption();
    sendJsonError(409, "direct Resume was invalidated; wait for RECOVERY_REQUIRED before jogging");
    return;
  }
  const MotionAdmissionResult admission = admitMotionStream(MotionStreamKind::Jog);
  if (!admission.allowed) {
    sendJsonError(admission.httpStatus, admission.message);
    return;
  }
  if (!server.hasArg("plain")) {
    sendJsonError(400, "missing JSON body");
    return;
  }

  const String body = server.arg("plain");
  const bool continuePendingRestore = jogStatus.zRestoreAvailable && jogStatus.originalZCaptured &&
                                      !jogStatus.zChangedDuringJog;
  const float pendingOriginalZ = jogStatus.originalZ;
  const String projectJobPath = normalizeSdPath(extractJsonString(body, "jobPath"));
  const float requestedSafeWorkZ = extractJsonFloat(body, "safeWorkZ", NAN);
  jogStatus = JogStatus();
  jogStatus.safeJog = extractJsonBool(body, "safeJog", true);
  jogStatus.safeLiftZ = extractJsonFloat(body, "safeLiftZ", machineZMax());
  if (jogStatus.safeJog && projectJobPath.length() > 0) {
    float projectSafeZ = NAN;
    String projectSafeZError;
    if (!isPathUnderRoot(projectJobPath, "/jobs") ||
        !machineFrame.absoluteFromHome || !machineFrame.workZeroValid ||
        !loadProjectSafeZ(projectJobPath, projectSafeZ, projectSafeZError) ||
        !isfinite(requestedSafeWorkZ) || fabsf(projectSafeZ - requestedSafeWorkZ) > 0.001f ||
        fabsf((machineFrame.workZeroMachineZ + projectSafeZ) - jogStatus.safeLiftZ) > 0.001f) {
      sendJsonError(409, projectSafeZError.length() > 0
                             ? projectSafeZError
                             : "safe jog does not match the trusted project Safe Z");
      return;
    }
  }
  if (jogStatus.safeJog && (!isfinite(jogStatus.safeLiftZ) || jogStatus.safeLiftZ < machineZMin() ||
                            jogStatus.safeLiftZ > machineZMax())) {
    sendJsonError(400, "safe jog machine Z is outside the current machine limits");
    return;
  }
  jogStatus.xyFeedMax = clampFloat(extractJsonFloat(body, "xyFeedMax", 3000.0f), 600.0f, 6000.0f);
  jogStatus.zFeedMax = clampFloat(extractJsonFloat(body, "zFeedMax", 400.0f), 20.0f, 800.0f);
  jogStatus.startedAtMs = millis();
  jogStatus.lastUpdateMs = millis();
  jogStatus.lastTickMs = 0;
  if (continuePendingRestore && jogStatus.safeJog) {
    jogStatus.originalZ = pendingOriginalZ;
    jogStatus.originalZCaptured = true;
  }

  // TODO: Add a future physical enable/arm button input before allowing jog movement.
  if (!prepareSafeJogLift()) {
    sendJsonError(400, jogStatus.lastError);
    return;
  }
  if (!jogStatus.commandedPositionCaptured && !captureJogCommandedWorkPosition()) {
    setJogError(jogStatus.lastError);
    sendJsonError(502, jogStatus.lastError);
    return;
  }

  const String absoluteResponse = sendJogCommandForResponse("G90", 300);
  if (!responseContainsToken(absoluteResponse, "ok") || responseContainsToken(absoluteResponse, "Error:") ||
      responseContainsToken(absoluteResponse, "Unknown command")) {
    setJogError("Marlin did not enter absolute mode for jog");
    sendJsonError(502, jogStatus.lastError);
    return;
  }

  jogStatus.state = JogState::Jogging;
  logSystemEvent("HTTP Jog start accepted safeJog=" + String(jogStatus.safeJog ? "true" : "false") + " safeLiftZ=" + String(jogStatus.safeLiftZ, 2) + " state=Jogging");
  touchJogStatus();
  server.send(200, "application/json", jogStatusJson());
}

void handleJogUpdate() {
  String commError;
  if (!checkCommandPermission(ControllerCommandClass::ManagedJogStream, commError)) {
    sendJsonError(503, commError);
    return;
  }
  if (jogStatus.state != JogState::Jogging) {
    logSystemEvent("HTTP Jog update rejected reason=jog is not active");
    sendJsonError(409, "jog is not active");
    return;
  }
  if (!server.hasArg("plain")) {
    logSystemEvent("HTTP Jog update rejected reason=missing JSON body");
    sendJsonError(400, "missing JSON body");
    return;
  }

  const String body = server.arg("plain");
  const float x = clampFloat(extractJsonFloat(body, "x", 0.0f), -1.0f, 1.0f);
  const float y = clampFloat(extractJsonFloat(body, "y", 0.0f), -1.0f, 1.0f);
  const float z = clampFloat(extractJsonFloat(body, "z", 0.0f), -1.0f, 1.0f);
  const float speed = clampFloat(extractJsonFloat(body, "speed", 0.0f), 0.0f, 1.0f);
  if (jogStatus.safeJog && (fabs(x) > 0.01f || fabs(y) > 0.01f) && !jogStatus.zLiftedForJog) {
    logSystemEvent("HTTP Jog update rejected reason=safe Z lift has not completed");
    sendJsonError(409, "safe Z lift has not completed");
    return;
  }

  static uint32_t lastJogLogMs = 0;
  if (millis() - lastJogLogMs > 1000) {
    lastJogLogMs = millis();
    logSystemEvent("HTTP Jog update x=" + String(x, 2) + " y=" + String(y, 2) + " z=" + String(z, 2) + " speed=" + String(speed, 2));
  }

  jogStatus.x = x;
  jogStatus.y = y;
  jogStatus.z = z;
  jogStatus.speed = speed;
  jogStatus.lastUpdateMs = millis();
  server.send(200, "application/json", jogStatusJson());
}

void handleJogStop() {
  const bool emergencyStop = !server.hasArg("plain") || extractJsonBool(server.arg("plain"), "emergency", true);
  if (emergencyStop && jogIsActive()) logJobEvent("jog emergency stop requested");
  logSystemEvent("HTTP Jog stop reason=" + String(emergencyStop ? "emergency" : "normal") + " state=" + jogStateName(jogStatus.state));
  stopJogInternal(emergencyStop);
  server.send(200, "application/json", jogStatusJson());
}

void handleJogRestoreZ() {
  if (otaActive || jobIsActive() || jogStatus.state != JogState::Idle) {
    sendJsonError(409, "restoring jog Z requires an idle machine");
    return;
  }
  String error;
  if (!restoreJogZNow(error)) {
    sendJsonError(409, error);
    return;
  }
  server.send(200, "application/json", jogStatusJson());
}

bool validateManualJogRequest(String &error, int &httpStatus) {
  String commError;
  if (!checkCommandPermission(ControllerCommandClass::OrdinarySync, commError)) {
    error = commError;
    httpStatus = 503;
    return false;
  }
  if (operatorStopLatchBlocksMotion()) {
    error = operatorStopLatch == OperatorStopLatch::EmergencyStopped
                ? "EMERGENCY STOPPED. Restart the controller and Home All."
                : "Stop is latched. Return to controls to continue.";
    httpStatus = 409;
    return false;
  }
  if (otaActive) {
    error = "OTA update in progress";
    httpStatus = 409;
    return false;
  }
  if (jobStatus.state == JobRunnerState::PausedIntact) {
    beginPausedManualInterruption();
    error = "direct Resume was invalidated; wait for RECOVERY_REQUIRED before moving";
    httpStatus = 409;
    return false;
  }
  if (jobIsActive()) {
    error = "manual move rejected while a job is active";
    httpStatus = 409;
    return false;
  }
  if (jogIsActive()) {
    error = "previous jog is active or stopping; wait for confirmed Idle";
    httpStatus = 409;
    return false;
  }
  if (machineDiscoveryState != MachineDiscoveryState::Idle) {
    error = "Marlin transport is busy discovering machine information";
    httpStatus = 409;
    return false;
  }
  if (!server.hasArg("plain")) {
    error = "missing JSON body";
    httpStatus = 400;
    return false;
  }
  return true;
}

bool validateAndApplyJogSafeLift(const String &body, bool safeJog, bool needsXyLift,
                                 float xyFeedMax, float zFeedMax,
                                 String &error, int &httpStatus) {
  const bool continuePendingRestore = jogStatus.zRestoreAvailable && jogStatus.originalZCaptured &&
                                      !jogStatus.zChangedDuringJog;
  const float pendingOriginalZ = jogStatus.originalZ;
  const String projectJobPath = normalizeSdPath(extractJsonString(body, "jobPath"));
  const float requestedSafeWorkZ = extractJsonFloat(body, "safeWorkZ", NAN);
  const float requestedSafeLiftZ = extractJsonFloat(body, "safeLiftZ", machineZMax());

  if (safeJog && needsXyLift && projectJobPath.length() > 0) {
    float projectSafeZ = NAN;
    String projectSafeZError;
    if (!isPathUnderRoot(projectJobPath, "/jobs") ||
        !machineFrame.absoluteFromHome || !machineFrame.workZeroValid ||
        !loadProjectSafeZ(projectJobPath, projectSafeZ, projectSafeZError) ||
        !isfinite(requestedSafeWorkZ) || fabsf(projectSafeZ - requestedSafeWorkZ) > 0.001f ||
        fabsf((machineFrame.workZeroMachineZ + projectSafeZ) - requestedSafeLiftZ) > 0.001f) {
      error = projectSafeZError.length() > 0
                  ? projectSafeZError
                  : "safe jog does not match the trusted project Safe Z";
      httpStatus = 409;
      return false;
    }
  }
  if (safeJog && needsXyLift && (!isfinite(requestedSafeLiftZ) || requestedSafeLiftZ < machineZMin() ||
                                 requestedSafeLiftZ > machineZMax())) {
    error = "safe jog machine Z is outside the current machine limits";
    httpStatus = 400;
    return false;
  }

  jogStatus.safeJog = safeJog;
  jogStatus.safeLiftZ = requestedSafeLiftZ;
  jogStatus.xyFeedMax = xyFeedMax;
  jogStatus.zFeedMax = zFeedMax;
  if (continuePendingRestore && safeJog && needsXyLift) {
    jogStatus.originalZ = pendingOriginalZ;
    jogStatus.originalZCaptured = true;
  }

  if (safeJog && needsXyLift && !prepareSafeJogLift()) {
    error = jogStatus.lastError;
    httpStatus = 400;
    return false;
  }
  return true;
}

bool checkJogResponseOk(const String &response, const String &failMessage, String &error) {
  if (!responseContainsToken(response, "ok") || responseContainsToken(response, "Error:") ||
      responseContainsToken(response, "Unknown command")) {
    error = failMessage;
    return false;
  }
  return true;
}

bool finishJogSingleMove(String &error, const char *source = "jog") {
  const String waitResponse = sendJogCommandForResponse("M400", 120000);
  if (!checkJogResponseOk(waitResponse, "Marlin did not confirm move completion", error)) {
    broadcastMoveEndEvent("stopped", source, NAN, NAN, NAN);
    return false;
  }
  const String m114Response = sendJogCommandForResponse("M114", 300);
  jogStatus.lastM114 = m114Response;
  float x = NAN, y = NAN, z = NAN;
  if (parseAxisFromM114(m114Response, 'X', x) &&
      parseAxisFromM114(m114Response, 'Y', y) &&
      parseAxisFromM114(m114Response, 'Z', z)) {
    jogStatus.commandedWorkX = x;
    jogStatus.commandedWorkY = y;
    jogStatus.commandedWorkZ = z;
    jogStatus.commandedPositionCaptured = true;
    broadcastMoveEndEvent("settled", source, x, y, z);
  } else {
    broadcastMoveEndEvent("settled", source, NAN, NAN, NAN);
  }
  jogStatus.lastError = "";
  touchJogStatus();
  return true;
}

void handleJogStep() {
  String error;
  int httpStatus = 400;
  if (!validateManualJogRequest(error, httpStatus)) {
    sendJsonError(httpStatus, error);
    return;
  }

  const String body = server.arg("plain");
  const float dx = extractJsonFloat(body, "dx", 0.0f);
  const float dy = extractJsonFloat(body, "dy", 0.0f);
  const float dz = extractJsonFloat(body, "dz", 0.0f);
  if (!isfinite(dx) || !isfinite(dy) || !isfinite(dz) ||
      fabsf(dx) > 100.0f || fabsf(dy) > 100.0f || fabsf(dz) > 100.0f ||
      (fabsf(dx) < 0.0005f && fabsf(dy) < 0.0005f && fabsf(dz) < 0.0005f)) {
    sendJsonError(400, "step delta must be non-zero and within +/-100 mm");
    return;
  }

  const bool hasXy = fabsf(dx) >= 0.0005f || fabsf(dy) >= 0.0005f;
  const bool hasZ = fabsf(dz) >= 0.0005f;
  const bool safeJog = extractJsonBool(body, "safeJog", false);
  const float xyFeedMax = clampFloat(extractJsonFloat(body, "xyFeedMax", 3000.0f), 600.0f, 6000.0f);
  const float zFeedMax = clampFloat(extractJsonFloat(body, "zFeedMax", 400.0f), 20.0f, 800.0f);

  if (machineFrame.absoluteFromHome && machineFrame.machineValid) {
    const float nextMachineX = machineFrame.machineX + dx;
    const float nextMachineY = machineFrame.machineY + dy;
    const float nextMachineZ = machineFrame.machineZ + dz;
    if ((fabsf(dx) >= 0.0005f && (nextMachineX < machineXMin() - 0.001f || nextMachineX > machineXMax() + 0.001f)) ||
        (fabsf(dy) >= 0.0005f && (nextMachineY < machineYMin() - 0.001f || nextMachineY > machineYMax() + 0.001f)) ||
        (hasZ && (nextMachineZ < machineZMin() - 0.001f || nextMachineZ > machineZMax() + 0.001f))) {
      sendJsonError(400, "step target is outside the current machine limits");
      return;
    }
  }

  if (!validateAndApplyJogSafeLift(body, safeJog, hasXy && !hasZ, xyFeedMax, zFeedMax, error, httpStatus)) {
    sendJsonError(httpStatus, error);
    return;
  }

  if (hasZ) {
    jogStatus.zChangedDuringJog = true;
    jogStatus.zRestoreAvailable = false;
    jogStatus.zLiftedForJog = false;
  }

  if (!checkJogResponseOk(sendJogCommandForResponse("G21", 300), "Marlin rejected G21", error) ||
      !checkJogResponseOk(sendJogCommandForResponse("G91", 300), "Marlin rejected G91", error)) {
    sendJogCommandForResponse("G90", 300);
    jogStatus.lastError = error;
    touchJogStatus();
    sendJsonError(502, error);
    return;
  }

  String cmd = "G1";
  if (fabsf(dx) >= 0.0005f) cmd += " X" + String(dx, 3);
  if (fabsf(dy) >= 0.0005f) cmd += " Y" + String(dy, 3);
  if (hasZ) cmd += " Z" + String(dz, 3);
  cmd += " F" + String(hasXy ? xyFeedMax : zFeedMax, 0);

  const float fromX = marlinPosition.valid ? marlinPosition.x : NAN;
  const float fromY = marlinPosition.valid ? marlinPosition.y : NAN;
  const float fromZ = marlinPosition.valid ? marlinPosition.z : NAN;

  const String moveResponse = sendJogCommandForResponse(cmd, 15000);
  const String absResponse = sendJogCommandForResponse("G90", 300);
  if (!checkJogResponseOk(moveResponse, "Marlin rejected step move: " + cmd, error) ||
      !checkJogResponseOk(absResponse, "Marlin did not restore G90 after step move", error)) {
    jogStatus.lastError = error;
    touchJogStatus();
    sendJsonError(502, error);
    return;
  }

  broadcastMoveStartEvent("step", fromX, fromY, fromZ, fromX + dx, fromY + dy, fromZ + dz, hasXy ? xyFeedMax : zFeedMax);

  if (!finishJogSingleMove(error, "step")) {
    jogStatus.lastError = error;
    touchJogStatus();
    sendJsonError(502, error);
    return;
  }

  if (safeJog && hasXy && !hasZ && jogStatus.zLiftedForJog && jogStatus.originalZCaptured) {
    jogStatus.zRestoreAvailable = true;
    touchJogStatus();
  }
  logSystemEvent("HTTP Jog step dx=" + String(dx, 3) + " dy=" + String(dy, 3) + " dz=" + String(dz, 3));
  server.send(200, "application/json", jogStatusJson());
}

void handleJogGoto() {
  String error;
  int httpStatus = 400;
  if (!validateManualJogRequest(error, httpStatus)) {
    sendJsonError(httpStatus, error);
    return;
  }

  const String body = server.arg("plain");
  const float x = extractJsonFloat(body, "x", NAN);
  const float y = extractJsonFloat(body, "y", NAN);
  const float z = extractJsonFloat(body, "z", NAN);
  const bool hasX = isfinite(x);
  const bool hasY = isfinite(y);
  const bool hasZ = isfinite(z);
  if (!hasX && !hasY && !hasZ) {
    sendJsonError(400, "at least one target coordinate (x, y, or z) is required");
    return;
  }

  const bool safeJog = extractJsonBool(body, "safeJog", true);
  const float xyFeedMax = clampFloat(extractJsonFloat(body, "xyFeedMax", 3000.0f), 600.0f, 6000.0f);
  const float zFeedMax = clampFloat(extractJsonFloat(body, "zFeedMax", 400.0f), 20.0f, 800.0f);

  if (machineFrame.absoluteFromHome && machineFrame.workZeroValid) {
    const float targetMachineX = machineFrame.workZeroMachineX + x;
    const float targetMachineY = machineFrame.workZeroMachineY + y;
    const float targetMachineZ = machineFrame.workZeroMachineZ + z;
    if ((hasX && (targetMachineX < machineXMin() - 0.001f || targetMachineX > machineXMax() + 0.001f)) ||
        (hasY && (targetMachineY < machineYMin() - 0.001f || targetMachineY > machineYMax() + 0.001f)) ||
        (hasZ && (targetMachineZ < machineZMin() - 0.001f || targetMachineZ > machineZMax() + 0.001f))) {
      sendJsonError(400, "target coordinate is outside the current machine limits");
      return;
    }
  }

  const bool hasXy = hasX || hasY;
  if (!validateAndApplyJogSafeLift(body, safeJog, hasXy, xyFeedMax, zFeedMax, error, httpStatus)) {
    sendJsonError(httpStatus, error);
    return;
  }

  if (!checkJogResponseOk(sendJogCommandForResponse("G21", 300), "Marlin rejected G21", error) ||
      !checkJogResponseOk(sendJogCommandForResponse("G90", 300), "Marlin rejected G90", error)) {
    jogStatus.lastError = error;
    touchJogStatus();
    sendJsonError(502, error);
    return;
  }

  float curX = marlinPosition.valid ? marlinPosition.x : NAN;
  float curY = marlinPosition.valid ? marlinPosition.y : NAN;
  float curZ = marlinPosition.valid ? marlinPosition.z : NAN;
  if ((!isfinite(curX) || !isfinite(curY) || !isfinite(curZ)) || (!safeJog && hasXy && hasZ && !isfinite(curZ))) {
    const String m114 = sendJogCommandForResponse("M114", 300);
    parseAxisFromM114(m114, 'X', curX);
    parseAxisFromM114(m114, 'Y', curY);
    parseAxisFromM114(m114, 'Z', curZ);
  }
  const float currentWorkZ = curZ;
  const bool raiseZFirst = !safeJog && hasXy && hasZ && isfinite(currentWorkZ) && z > currentWorkZ + 0.001f;

  bool moveStarted = false;
  auto runXyMove = [&]() -> bool {
    if (!hasXy) return true;
    String xyCmd = "G0";
    if (hasX) xyCmd += " X" + String(x, 3);
    if (hasY) xyCmd += " Y" + String(y, 3);
    xyCmd += " F" + String(xyFeedMax, 0);
    if (!checkJogResponseOk(sendJogCommandForResponse(xyCmd, 15000), "Marlin rejected goto XY: " + xyCmd, error)) {
      if (moveStarted) broadcastMoveEndEvent("stopped", "goto", curX, curY, curZ);
      jogStatus.lastError = error;
      touchJogStatus();
      sendJsonError(502, error);
      return false;
    }
    const float nextX = hasX ? x : curX;
    const float nextY = hasY ? y : curY;
    broadcastMoveStartEvent("goto", curX, curY, curZ, nextX, nextY, curZ, xyFeedMax);
    moveStarted = true;
    curX = nextX;
    curY = nextY;
    return true;
  };
  auto runZMove = [&]() -> bool {
    if (!hasZ) return true;
    jogStatus.zChangedDuringJog = true;
    jogStatus.zRestoreAvailable = false;
    jogStatus.zLiftedForJog = false;
    const String zCmd = "G0 Z" + String(z, 3) + " F" + String(zFeedMax, 0);
    if (!checkJogResponseOk(sendJogCommandForResponse(zCmd, 15000), "Marlin rejected goto Z: " + zCmd, error)) {
      if (moveStarted) broadcastMoveEndEvent("stopped", "goto", curX, curY, curZ);
      jogStatus.lastError = error;
      touchJogStatus();
      sendJsonError(502, error);
      return false;
    }
    broadcastMoveStartEvent("goto", curX, curY, curZ, curX, curY, z, zFeedMax);
    moveStarted = true;
    curZ = z;
    return true;
  };
  auto waitBetweenAxes = [&](const char *msg) -> bool {
    if (!hasXy || !hasZ) return true;
    if (!checkJogResponseOk(sendJogCommandForResponse("M400", 120000), msg, error)) {
      if (moveStarted) broadcastMoveEndEvent("stopped", "goto", curX, curY, curZ);
      jogStatus.lastError = error;
      touchJogStatus();
      sendJsonError(502, error);
      return false;
    }
    return true;
  };

  if (raiseZFirst) {
    if (!runZMove() || !waitBetweenAxes("Marlin did not finish Z raise before XY") || !runXyMove()) return;
  } else {
    if (!runXyMove() || !waitBetweenAxes("Marlin did not finish XY move before Z") || !runZMove()) return;
  }

  if (!finishJogSingleMove(error, "goto")) {
    jogStatus.lastError = error;
    touchJogStatus();
    sendJsonError(502, error);
    return;
  }

  if (safeJog && hasXy && !hasZ && jogStatus.zLiftedForJog && jogStatus.originalZCaptured) {
    jogStatus.zRestoreAvailable = true;
    touchJogStatus();
  }
  logSystemEvent("HTTP Jog goto" +
                 (hasX ? (" X=" + String(x, 3)) : "") +
                 (hasY ? (" Y=" + String(y, 3)) : "") +
                 (hasZ ? (" Z=" + String(z, 3)) : ""));
  server.send(200, "application/json", jogStatusJson());
}

// ── Cooperative machine-operation engine (Phase 3C) ──────────────────────────
// Long-running Home / Work Zero / Z Zero operations initiated over the WebSocket
// command channel must not block loop(): admission validates the request, binds
// the command to its ledger entry, and writes the first Marlin step; every later
// loop() tick advances the current step in processMachineOperation(). The
// terminal commandResult is published only when the whole transaction finished,
// failed, or was cancelled. The legacy HTTP routes keep their synchronous
// behavior (they run the same engine to completion inside the handler) because
// the restored HTTP API answers with the final frame only.

enum class MachineOpPhase : uint8_t { Idle, AwaitResponse, Finalize };

enum class MachineOpCapture : uint8_t { None = 0, Before, After, Counts, Steps };
enum class MachineOpInvalidation : uint8_t { None = 0, BaselineFrame };

struct MachineOpStep {
  String command;
  uint32_t timeoutMs;
  const char *failMessage;
  MachineOpCapture capture;
  MachineOpInvalidation failInvalidation;
};

struct MachineOperation {
  bool active = false;
  MachineOpKind kind = MachineOpKind::Home;
  MachineOpPhase phase = MachineOpPhase::Idle;
  String axes;
  MachineOpStep steps[8];
  uint8_t stepCount = 0;
  uint8_t stepIndex = 0;
  // Controller-communication ownership held for the whole transaction.
  uint32_t commToken = 0;
  // WebSocket binding (empty commandId for synchronous HTTP execution).
  bool fromWebSocket = false;
  uint32_t epoch = 0;
  char commandId[kWsCommandIdMaxLength + 1] = {};
  uint8_t clientId = 0;
  uint32_t connectionGeneration = 0;
  // Per-step runtime state.
  String responseBuffer;
  uint32_t stepStartedAtMs = 0;
  // Frame mode captured at admission; zero targets come from the settled Before M114.
  bool homedFrame = false;
  bool toolChangeZZero = false;
  float targetMachineX = 0;
  float targetMachineY = 0;
  float targetMachineZ = 0;
  // Marlin evidence captured from step responses.
  String before;
  String after;
  String countsResponse;
  String stepsResponse;
};

MachineOperation machineOp;

MachineOpKind machineOperationKind() {
  return machineOp.kind;
}

bool homeOperationInFlight() {
  // Homing motion is in flight only while the G28 leg is unacknowledged.
  return machineOperationActive() && machineOp.kind == MachineOpKind::Home &&
         machineOp.stepIndex == 0;
}
MachineOperationResult machineOpResult;
// Snapshots of the last completed operation's captured evidence, read by the
// legacy synchronous HTTP wrappers after the engine resets the live operation.
String machineOpLastAxes;
String machineOpLastBefore;
String machineOpLastAfter;

enum class MachineOpCompletion : uint8_t { Success, ControllerError, Timeout, Cancelled, PreWriteFailure };

bool machineOperationActive();
bool processMachineOperation();
void completeMachineOperation(const MachineOperationResult &result, MachineOpCompletion completion,
                              bool publishResult = true);
void cancelMachineOperation(const char *code, const String &message);
MachineOperationResult admitMachineOperation(MachineOpKind kind, const String &axesParam,
                                             const WsCommandEntry *entry);

bool machineFrameControlBusy() {
  return otaActive || jobIsActive() || jogIsActive() || priorityCommandCount > 0 ||
         machineDiscoveryState != MachineDiscoveryState::Idle || machineOperationActive();
}

bool runFrameCommand(const String &command, String &response, uint32_t timeoutMs = 3000) {
  const MarlinCommandResult res = executeSynchronousCommand(command, timeoutMs, ControllerCommandClass::OrdinarySync, true);
  response = res.response;
  return res.success;
}

bool machineOperationActive() {
  return machineOp.active;
}

const char *machineOpKindName(MachineOpKind kind) {
  switch (kind) {
    case MachineOpKind::Home: return "home";
    case MachineOpKind::SetWorkZero: return "setWorkZero";
    case MachineOpKind::SetZZero: return "setZZero";
  }
  return "unknown";
}

const char *machineOpPhaseName(MachineOpPhase phase) {
  switch (phase) {
    case MachineOpPhase::Idle: return "idle";
    case MachineOpPhase::AwaitResponse: return "await-response";
    case MachineOpPhase::Finalize: return "finalize";
  }
  return "unknown";
}

// Canonical, minimal machine-operation state for the telemetry "machine" slice.
// The browser derives software-availability (notably the safety Stop control)
// from this authoritative active/kind signal rather than from job.state, which
// stays IDLE while a Home/Zero operation is physically in progress.
String machineOperationStateJson() {
  if (!machineOp.active) {
    return String("{\"active\":false,\"kind\":null,\"axes\":null,\"phase\":\"idle\",\"stepIndex\":0,\"stepCount\":0}");
  }
  String json = "{\"active\":true,\"kind\":\"";
  json += machineOpKindName(machineOp.kind);
  json += "\",\"axes\":\"";
  json += jsonEscape(machineOp.axes);
  json += "\",\"phase\":\"";
  json += machineOpPhaseName(machineOp.phase);
  json += "\",\"stepIndex\":";
  json += String(static_cast<unsigned>(machineOp.stepIndex));
  json += ",\"stepCount\":";
  json += String(static_cast<unsigned>(machineOp.stepCount));
  json += "}";
  return json;
}

String machineOpStepLogPrefix() {
  return String("machine-op ") + machineOpKindName(machineOp.kind) +
         " step=" + String(static_cast<unsigned>(machineOp.stepIndex) + 1) +
         "/" + String(static_cast<unsigned>(machineOp.stepCount));
}

String boundedMachineOpResponse(const String &response) {
  String cleaned = response;
  cleaned.replace("\r", " ");
  cleaned.replace("\n", " ");
  cleaned.trim();
  const size_t max = 96;
  if (cleaned.length() > max) {
    cleaned = cleaned.substring(0, max);
    cleaned += "...";
  }
  return cleaned;
}

void appendMachineOpStep(const char *command, uint32_t timeoutMs, const char *failMessage,
                         MachineOpCapture capture = MachineOpCapture::None,
                         MachineOpInvalidation failInvalidation = MachineOpInvalidation::None) {
  MachineOpStep &step = machineOp.steps[machineOp.stepCount++];
  step.command = command;
  step.timeoutMs = timeoutMs;
  step.failMessage = failMessage;
  step.capture = capture;
  step.failInvalidation = failInvalidation;
}

void startMachineOperationStep() {
  const MachineOpStep &step = machineOp.steps[machineOp.stepIndex];
  // Drain any stale FIFO bytes before the write so the next step's response
  // buffer cannot consume a leftover "ok" or V1CNC line from a prior command.
  // The old synchronous executor drained before every command; the cooperative
  // engine must do the same to keep step responses correctly aligned.
  drainMarlinInput();
  String writeErr;
  const bool written = (controllerConfigState.activeType == ControllerType::Grbl && step.command == "?")
                           ? writeControllerRealtimeByte('?', ControllerCommandClass::OrdinarySync,
                                                         machineOp.commToken, false, writeErr)
                           : writeControllerLine(step.command, ControllerCommandClass::OrdinarySync,
                                                 machineOp.commToken, false, writeErr);
  if (!written) {
    machineOpResult = {false, true, true, 503, "COMM_ERROR", writeErr};
    // Admission-time write failure: the dispatch tail publishes this result once.
    completeMachineOperation(machineOpResult, MachineOpCompletion::PreWriteFailure, false);
    return;
  }
  machineOp.phase = MachineOpPhase::AwaitResponse;
  machineOp.responseBuffer = "";
  machineOp.stepStartedAtMs = millis();
  logJobEvent(machineOpStepLogPrefix() + " tx=\"" + machineOp.steps[machineOp.stepIndex].command + "\"");
}

void completeMachineOperation(const MachineOperationResult &result, MachineOpCompletion completion,
                              bool publishResult) {
  if (!machineOp.active) return;
  machineOpResult = result;
  machineOpLastAxes = machineOp.axes;
  machineOpLastBefore = machineOp.before;
  machineOpLastAfter = machineOp.after;
  logJobEvent(String("machine-op ") + machineOpKindName(machineOp.kind) + " " +
              (completion == MachineOpCompletion::Cancelled ? "cancel" : "complete") +
              " ok=" + (result.ok ? "true" : "false") + " code=" + result.code);
  switch (completion) {
    case MachineOpCompletion::Success:
    case MachineOpCompletion::ControllerError:
      controllerCommManager.onTerminalResponse(machineOp.commToken, !result.ok, millis());
      break;
    case MachineOpCompletion::Timeout:
      controllerCommManager.onTimeout(machineOp.commToken, machineOp.steps[machineOp.stepIndex].command.c_str(),
                                      result.message.c_str(), millis());
      break;
    case MachineOpCompletion::Cancelled:
      controllerCommManager.onPreWriteFailure(machineOp.commToken);
      break;
    case MachineOpCompletion::PreWriteFailure:
      controllerCommManager.onPreWriteFailure(machineOp.commToken);
      break;
  }
  // publishResult=false is used when admission itself already failed before the
  // operation started: the WS dispatch tail then publishes the single result.
  if (publishResult && machineOp.fromWebSocket) {
    finishWsCommand(machineOp.commandId, machineOp.epoch, result.ok, result.code.c_str(),
                    result.message.c_str());
    queueWsCommandResult(machineOp.clientId, machineOp.connectionGeneration, machineOp.commandId,
                         result.ok, result.code.c_str(), result.message.c_str());
  }
  machineOp = MachineOperation();
  stageTelemetryUpdates();
}

void cancelMachineOperation(const char *code, const String &message) {
  if (!machineOp.active) return;
  completeMachineOperation({false, true, true, 409, code, message}, MachineOpCompletion::Cancelled);
}

// Applies the frame mutations that the synchronous handlers applied after their
// final ack. Runs only when every step of the transaction acknowledged cleanly.
MachineOperationResult finalizeMachineOperation() {
  const String axes = machineOp.axes;
  if (machineOp.kind == MachineOpKind::Home) {
    if (axes == "x" || axes == "xy" || axes == "all") {
      machineFrame.homedX = true;
      machineFrame.machineX = machineProfile.fullXMin;
    }
    if (axes == "y" || axes == "xy" || axes == "all") {
      machineFrame.homedY = true;
      machineFrame.machineY = machineProfile.fullYMin;
    }
    if (axes == "z" || axes == "all") {
      machineFrame.homedZ = true;
      machineFrame.machineZ = machineProfile.fullZMax;
    }
    machineFrame.machineValid = machineFrame.homedX && machineFrame.homedY && machineFrame.homedZ;

    if (axes == "all") {
      controllerResetFlag = false;
      lastFrameInvalidationReason = "";
      if (controllerConfigState.activeType == ControllerType::Grbl) {
        if (operatorStopLatch == OperatorStopLatch::HomeRequired) {
          operatorStopLatch = OperatorStopLatch::None;
          operatorStopLatchRestartRequested = false;
          logJobEvent("GRBL Home complete; stop latch cleared. Normal controls restored.");
        }
        machineFrame.absoluteFromHome = true;
        machineFrame.manualWorkFrameValid = false;
        machineFrame.workZeroValid = true;
        ++machineFrame.homingEpoch;
        char session[24];
        snprintf(session, sizeof(session), "%08lX-%lu", static_cast<unsigned long>(esp_random()),
                 static_cast<unsigned long>(machineFrame.homingEpoch));
        machineFrame.homingSessionId = session;
      } else {
      int32_t homeCountX = 0;
      int32_t homeCountY = 0;
      int32_t homeCountZ = 0;
      const bool countsValid = parseM114Counts(machineOp.countsResponse, homeCountX, homeCountY, homeCountZ);
      float stepsX = 0;
      float stepsY = 0;
      float stepsZ = 0;
      const bool stepsValid = parseM92Steps(machineOp.stepsResponse, stepsX, stepsY, stepsZ);
      if (!countsValid || !stepsValid) {
        machineFrame.machineValid = false;
        machineFrame.workZeroValid = false;
        machineFrame.absoluteFromHome = false;
        return {false, true, true, 502, "EXECUTION_FAILED",
                "Homing completed but absolute machine coordinates could not be established from M114 Count and M503 M92"};
      }
      machineFrame.stepsX = stepsX;
      machineFrame.stepsY = stepsY;
      machineFrame.stepsZ = stepsZ;
      if (operatorStopLatch == OperatorStopLatch::HomeRequired) {
        operatorStopLatch = OperatorStopLatch::None;
        operatorStopLatchRestartRequested = false;
        logJobEvent("Home All complete; stop latch cleared. Normal controls restored.");
      }
      machineFrame.homeCountX = homeCountX;
      machineFrame.homeCountY = homeCountY;
      machineFrame.homeCountZ = homeCountZ;
      machineFrame.countX = homeCountX;
      machineFrame.countY = homeCountY;
      machineFrame.countZ = homeCountZ;
      machineFrame.absoluteFromHome = true;
      machineFrame.manualWorkFrameValid = false;
      machineFrame.workZeroValid = true;
      machineFrame.workZeroMachineX = machineFrame.machineX;
      machineFrame.workZeroMachineY = machineFrame.machineY;
      machineFrame.workZeroMachineZ = machineFrame.machineZ;
      ++machineFrame.homingEpoch;
      char session[24];
      snprintf(session, sizeof(session), "%08lX-%lu", static_cast<unsigned long>(esp_random()),
               static_cast<unsigned long>(machineFrame.homingEpoch));
      machineFrame.homingSessionId = session;
      }
    } else {
      machineFrame.workZeroValid = false;
      machineFrame.absoluteFromHome = false;
      machineFrame.manualWorkFrameValid = false;
      machineFrame.homingSessionId = "";
    }
    machineFrame.updatedAtMs = millis();
    ++machineFrame.revision;
    touchPositionStatus();
    return {true, true, true, 200, "OK", "Machine homing completed successfully"};
  }

  if (machineOp.kind == MachineOpKind::SetWorkZero) {
    if (machineOp.homedFrame) {
      if (axes == "x" || axes == "xyz") machineFrame.workZeroMachineX = machineOp.targetMachineX;
      if (axes == "y" || axes == "xyz") machineFrame.workZeroMachineY = machineOp.targetMachineY;
      if (axes == "xyz") machineFrame.workZeroMachineZ = machineOp.targetMachineZ;
    }
    machineFrame.workZeroValid = true;
    marlinPosition.valid = true;
    if (axes == "x" || axes == "xyz") marlinPosition.x = 0;
    if (axes == "y" || axes == "xyz") marlinPosition.y = 0;
    if (axes == "xyz") marlinPosition.z = 0;
    machineFrame.updatedAtMs = millis();
    ++machineFrame.revision;
    machineFrame.zeroRevision = machineFrame.revision;
    touchPositionStatus();
    return {true, true, true, 200, "OK", "Work zero set successfully for axes: " + axes};
  }

  // SetZZero
  if (machineFrame.absoluteFromHome) {
    machineFrame.workZeroMachineZ = machineOp.targetMachineZ;
  }
  marlinPosition.z = 0;
  machineFrame.updatedAtMs = millis();
  ++machineFrame.revision;
  if (machineOp.toolChangeZZero) {
    jobStatus.toolChangeZZeroCompleted = true;
    jobStatus.toolChangeZZeroMethod = "manual";
    jobStatus.toolChangePhase = "READY_TO_CONTINUE";
    if (!persistToolChangeTransition()) {
      setJobError("could not persist manual tool-change Z-zero state");
      return {false, true, true, 500, "PERSISTENCE_ERROR", jobStatus.lastError};
    }
    logJobEvent("tool change Z zero completed manually");
  }
  machineFrame.zeroRevision = machineFrame.revision;
  touchPositionStatus();
  return {true, true, true, 200, "OK", "Z zero set successfully"};
}

// One cooperative tick: consume Marlin input for the active step, advance the
// transaction, and finalize it when the last step acknowledged. Returns true
// while an operation is still in flight.
bool processMachineOperation() {
  if (!machineOp.active) return false;

  if (machineOp.phase == MachineOpPhase::Finalize) {
    const MachineOperationResult result = finalizeMachineOperation();
    completeMachineOperation(result, result.ok ? MachineOpCompletion::Success
                                               : MachineOpCompletion::ControllerError);
    return false;
  }
  if (machineOp.phase != MachineOpPhase::AwaitResponse) return machineOp.active;

  const MachineOpStep &step = machineOp.steps[machineOp.stepIndex];
  while (Serial.available() > 0) {
    machineOp.responseBuffer += static_cast<char>(Serial.read());
  }
  updatePositionFromMarlinResponse(machineOp.responseBuffer);

  const bool isError = marlinResponseHasError(machineOp.responseBuffer.c_str());
  if (isError) {
    addMarlinLog("rx", false, machineOp.responseBuffer, "error");
    logJobEvent(machineOpStepLogPrefix() + " error=\"" +
                boundedMachineOpResponse(machineOp.responseBuffer) + "\"");
    const bool invalidateBaseline = step.failInvalidation == MachineOpInvalidation::BaselineFrame;
    completeMachineOperation(
        {false, true, true, 502, "EXECUTION_FAILED", String(step.failMessage) + machineOp.responseBuffer},
        MachineOpCompletion::ControllerError);
    if (invalidateBaseline) {
      invalidateMachineFrame(FrameInvalidationScope::Baseline, FrameInvalidationReason::MachineOperationFailure);
    }
    return false;
  }
  if (marlinResponseIsTerminal(machineOp.responseBuffer)) {
    addMarlinLog("rx", false, machineOp.responseBuffer);
    logJobEvent(machineOpStepLogPrefix() + " rx-terminal=\"" +
                boundedMachineOpResponse(machineOp.responseBuffer) + "\"");
    switch (step.capture) {
      case MachineOpCapture::Before: {
        machineOp.before = machineOp.responseBuffer;
        if (controllerConfigState.activeType == ControllerType::Grbl) {
          ControllerStatusReport report;
          if (!activeControllerAdapter().parseStatus(machineOp.before.c_str(), report, &controllerConfigState.lastWco) ||
              !report.position.valid || !report.position.hasMachine) {
            completeMachineOperation(
                {false, true, true, 502, "POSITION_CAPTURE_FAILED",
                 "Zero was not changed: GRBL status position is missing or invalid"},
                MachineOpCompletion::ControllerError);
            return false;
          }
          if (machineOp.homedFrame) {
            machineOp.targetMachineX = report.position.machineX;
            machineOp.targetMachineY = report.position.machineY;
            machineOp.targetMachineZ = report.position.machineZ;
          }
          break;
        }
        float x = 0, y = 0, z = 0;
        int32_t cx = 0, cy = 0, cz = 0;
        // M400 has completed. Require a complete fresh position before issuing
        // G92, including counts in the absolute frame (a joystick may have moved).
        const int countOffset = machineOp.before.indexOf("Count X:");
        const String workPosition = countOffset >= 0
            ? machineOp.before.substring(0, countOffset) : machineOp.before;
        const bool positionReady = parseAxisFromM114(workPosition, 'X', x) &&
            parseAxisFromM114(workPosition, 'Y', y) &&
            parseAxisFromM114(workPosition, 'Z', z) &&
            isfinite(x) && isfinite(y) && isfinite(z);
        const bool absoluteReady = !machineOp.homedFrame ||
            (parseM114Counts(machineOp.before, cx, cy, cz) &&
             zeroAxisFromCounts(cx, machineFrame.homeCountX, machineFrame.stepsX,
                                machineProfile.fullXMin, machineOp.targetMachineX) &&
             zeroAxisFromCounts(cy, machineFrame.homeCountY, machineFrame.stepsY,
                                machineProfile.fullYMin, machineOp.targetMachineY) &&
             zeroAxisFromCounts(cz, machineFrame.homeCountZ, machineFrame.stepsZ,
                                machineProfile.fullZMax, machineOp.targetMachineZ));
        if (!positionReady || !absoluteReady) {
          completeMachineOperation(
              {false, true, true, 502, "POSITION_CAPTURE_FAILED",
               "Zero was not changed: fresh M114 position/counts are missing or invalid"},
              MachineOpCompletion::ControllerError);
          return false;
        }
        break;
      }
      case MachineOpCapture::After: machineOp.after = machineOp.responseBuffer; break;
      case MachineOpCapture::Counts: machineOp.countsResponse = machineOp.responseBuffer; break;
      case MachineOpCapture::Steps: machineOp.stepsResponse = machineOp.responseBuffer; break;
      case MachineOpCapture::None: break;
    }
    machineOp.stepIndex += 1;
    if (machineOp.stepIndex >= machineOp.stepCount) {
      machineOp.phase = MachineOpPhase::Finalize;
      return true;
    }
    startMachineOperationStep();
    return machineOp.active;
  }
  if (millis() - machineOp.stepStartedAtMs >= step.timeoutMs) {
    addMarlinLog("rx", false, machineOp.responseBuffer.length() > 0 ? machineOp.responseBuffer : "timeout", "error");
    logJobEvent(machineOpStepLogPrefix() + " timeout" +
                (machineOp.responseBuffer.length() > 0
                     ? " partial=\"" + boundedMachineOpResponse(machineOp.responseBuffer) + "\""
                     : ""));
    const bool invalidateBaseline = step.failInvalidation == MachineOpInvalidation::BaselineFrame;
    completeMachineOperation(
        {false, true, true, 502, "EXECUTION_FAILED",
         String(step.failMessage) + (machineOp.responseBuffer.length() > 0
                                         ? machineOp.responseBuffer
                                         : String("Marlin did not respond within timeout."))},
        MachineOpCompletion::Timeout);
    if (invalidateBaseline) {
      invalidateMachineFrame(FrameInvalidationScope::Baseline, FrameInvalidationReason::MachineOperationFailure);
    }
    return false;
  }
  return true;
}

// Validates the request, captures pre-state, builds the Marlin step list, and
// writes the first step. For WebSocket commands the ledger entry stays
// in-progress; completeMachineOperation publishes the terminal result.
MachineOperationResult admitMachineOperation(MachineOpKind kind, const String &axesParam,
                                             const WsCommandEntry *entry) {
  if (operatorStopLatch == OperatorStopLatch::EmergencyStopped ||
      operatorStopLatch == OperatorStopLatch::Stopped) {
    return {false, false, true, 409, "STOP_LATCHED",
            operatorStopLatch == OperatorStopLatch::EmergencyStopped
                ? "EMERGENCY STOPPED. Restart the controller and Home All."
                : "Stop is latched. Return to controls to continue."};
  }
  if (operatorStopLatch == OperatorStopLatch::HomeRequired && kind != MachineOpKind::Home) {
    return {false, false, true, 409, "HOME_REQUIRED",
            "Home All is required before other operations after an emergency stop"};
  }
  if (machineOp.active) {
    return {false, false, true, 409, "MACHINE_STATE_CONFLICT",
            "another machine operation is already in progress"};
  }
  String commError;
  if (!checkCommandPermission(ControllerCommandClass::OrdinarySync, commError)) {
    return {false, false, true, 503, "COMM_ERROR", commError};
  }

  String axes = axesParam;
  axes.toLowerCase();
  machineOp = MachineOperation();
  machineOp.kind = kind;

  if (kind == MachineOpKind::Home) {
    if (machineFrameControlBusy()) {
      return {false, false, true, 409, "MACHINE_STATE_CONFLICT", "homing requires idle Marlin transport"};
    }
    if (axes.length() == 0) axes = "all";
    if (axes != "x" && axes != "y" && axes != "z" && axes != "xy" && axes != "all") {
      return {false, false, true, 400, "INVALID_PAYLOAD", "axes must be x, y, z, xy, or all"};
    }
    if (controllerConfigState.activeType == ControllerType::Grbl) {
      appendMachineOpStep("$H", 120000, "GRBL homing failed: ");
      appendMachineOpStep("?", 3000, "GRBL homing status check failed: ",
                          MachineOpCapture::Counts, MachineOpInvalidation::BaselineFrame);
    } else {
      String command = "G28";
      if (axes == "x") command += " X";
      else if (axes == "y") command += " Y";
      else if (axes == "z") command += " Z";
      else if (axes == "xy") command += " X Y";
      appendMachineOpStep(command.c_str(), 120000, "Marlin homing failed: ");
      appendMachineOpStep("M400", 120000, "Marlin homing failed: ");
      if (axes == "all") {
        appendMachineOpStep("G54", 3000, "Homing completed but the baseline work frame failed: ",
                            MachineOpCapture::None, MachineOpInvalidation::BaselineFrame);
        appendMachineOpStep("G92 X0 Y0 Z0", 3000, "Homing completed but the baseline work frame failed: ",
                            MachineOpCapture::None, MachineOpInvalidation::BaselineFrame);
        appendMachineOpStep("M114", 3000, "Homing completed but the baseline work frame failed: ",
                            MachineOpCapture::Counts, MachineOpInvalidation::BaselineFrame);
        appendMachineOpStep("M503", 10000,
                            "Homing completed but absolute machine coordinates could not be established from M114 Count and M503 M92",
                            MachineOpCapture::Steps);
      } else {
        appendMachineOpStep("M114", 3000, "Marlin homing failed: ");
      }
    }
  } else if (kind == MachineOpKind::SetWorkZero) {
    if (machineFrameControlBusy()) {
      return {false, false, true, 409, "MACHINE_STATE_CONFLICT", "setting work zero requires idle Marlin transport"};
    }
    const bool homedFrame = machineFrame.machineValid && machineFrame.absoluteFromHome &&
        machineFrame.homedX && machineFrame.homedY && machineFrame.homedZ;
    if (!homedFrame && !machineFrame.manualWorkFrameValid) {
      return {false, false, true, 409, "FRAME_STATE_CONFLICT",
              "Home All or a confirmed manual work frame is required before setting work zero"};
    }
    if (axes.length() == 0) axes = "xyz";
    if (axes != "x" && axes != "y" && axes != "xyz") {
      return {false, false, true, 400, "INVALID_PAYLOAD", "axes must be x, y, or xyz"};
    }
    machineOp.homedFrame = homedFrame;
    if (controllerConfigState.activeType == ControllerType::Grbl) {
      appendMachineOpStep("G4 P0", 120000, "GRBL work-zero wait failed: ");
      appendMachineOpStep("?", 3000, "GRBL work-zero capture failed: ", MachineOpCapture::Before);
      const ControllerCommand zeroCmd = activeControllerAdapter().setWorkZero(axes.c_str());
      appendMachineOpStep(zeroCmd.text.c_str(), 3000, "GRBL work-zero transaction failed: ");
      appendMachineOpStep("?", 3000, "GRBL work-zero transaction failed: ", MachineOpCapture::After);
    } else {
      appendMachineOpStep("M400", 120000, "Marlin work-zero capture failed: ");
      appendMachineOpStep("M114", 3000, "Marlin work-zero capture failed: ", MachineOpCapture::Before);
      String zeroCommand = "G92";
      if (axes == "x" || axes == "xyz") zeroCommand += " X0";
      if (axes == "y" || axes == "xyz") zeroCommand += " Y0";
      if (axes == "xyz") zeroCommand += " Z0";
      appendMachineOpStep(zeroCommand.c_str(), 3000, "Marlin work-zero transaction failed: ");
      appendMachineOpStep("M114", 3000, "Marlin work-zero transaction failed: ", MachineOpCapture::After);
    }
  } else {
    machineOp.toolChangeZZero = toolChangeZZeroWindowOpen();
    if (machineFrameControlBusy() && !machineOp.toolChangeZZero) {
      return {false, false, true, 409, "MACHINE_STATE_CONFLICT",
              "setting Z zero requires idle Marlin transport"};
    }
    if ((!machineFrame.machineValid && !machineFrame.manualWorkFrameValid) || !machineFrame.workZeroValid) {
      return {false, false, true, 409, "FRAME_STATE_CONFLICT",
              "an active homed or manually confirmed work frame is required before setting Z zero"};
    }
    machineOp.homedFrame = machineFrame.absoluteFromHome;
    if (controllerConfigState.activeType == ControllerType::Grbl) {
      appendMachineOpStep("G4 P0", 120000, "GRBL Z-zero wait failed: ");
      appendMachineOpStep("?", 3000, "GRBL Z-zero capture failed: ", MachineOpCapture::Before);
      const ControllerCommand zeroCmd = activeControllerAdapter().setWorkZero("z");
      appendMachineOpStep(zeroCmd.text.c_str(), 3000, "GRBL Z-zero transaction failed: ");
      appendMachineOpStep("?", 3000, "GRBL Z-zero transaction failed: ", MachineOpCapture::After);
    } else {
      appendMachineOpStep("M400", 120000, "Marlin Z-zero capture failed: ");
      appendMachineOpStep("M114", 3000, "Marlin Z-zero capture failed: ", MachineOpCapture::Before);
      appendMachineOpStep("G92 Z0", 3000, "Marlin Z-zero transaction failed: ");
      appendMachineOpStep("M114", 3000, "Marlin Z-zero transaction failed: ", MachineOpCapture::After);
    }
  }

  std::string reserveErr;
  if (!controllerCommManager.reserveTransaction(ControllerCommandClass::OrdinarySync,
                                                machineOp.steps[0].command.c_str(), true,
                                                machineOp.commToken, reserveErr)) {
    machineOp = MachineOperation();
    return {false, false, true, 503, "COMM_ERROR", reserveErr.c_str()};
  }
  machineOp.axes = axes;
  machineOp.active = true;
  if (entry != nullptr) {
    machineOp.fromWebSocket = true;
    machineOp.epoch = entry->epoch;
    strncpy(machineOp.commandId, entry->commandId, kWsCommandIdMaxLength);
    machineOp.clientId = entry->clientId;
    machineOp.connectionGeneration = entry->connectionGeneration;
  }
  logJobEvent(String("machine operation start: kind=") + machineOpKindName(kind) +
              " axes=" + axes + " steps=" + String(static_cast<unsigned>(machineOp.stepCount)) +
              (entry != nullptr ? " ws=" + String(machineOp.commandId) : " http"));
  startMachineOperationStep();
  if (!machineOp.active) {
    // The first-step write failed and the engine completed without publishing;
    // return the failure so the dispatch tail publishes exactly one result.
    return machineOpResult;
  }
  return {true, true, true, 200, "OK", "Machine operation accepted"};
}

// Legacy HTTP execution: runs the same cooperative engine to completion inside
// the handler so the restored HTTP API can answer with the final frame. The
// authenticated WS path never enters here; it advances via loop() ticks.
MachineOperationResult runMachineOperationToCompletion(MachineOpKind kind, const String &axesParam) {
  MachineOperationResult admission = admitMachineOperation(kind, axesParam, nullptr);
  if (!admission.ok) return admission;
  while (machineOp.active) {
    processMachineOperation();
    if (machineOp.active) delay(1);
  }
  return machineOpResult;
}

void handleMachineFrame() {
  server.send(200, "application/json", machineFrameJson());
}

bool toolChangeZZeroWindowOpen() {
  return jobStatus.state == JobRunnerState::Paused && jobStatus.toolChangePending &&
         jobStatus.toolChangeReady && !jogIsActive() && priorityCommandCount == 0 &&
         !jobStatus.priorityCommandInProgress && machineDiscoveryState == MachineDiscoveryState::Idle &&
         !otaActive;
}

void handleManualMachineFrame() {
  if (machineFrameControlBusy()) {
    sendJsonError(409, "confirming a manual work frame requires idle Marlin transport");
    return;
  }
  if (!server.hasArg("plain")) {
    sendJsonError(400, "missing JSON body");
    return;
  }
  String mode = extractJsonString(server.arg("plain"), "mode");
  mode.toLowerCase();
  if (mode != "confirm" && mode != "preserve" && mode != "set-zero") {
    sendJsonError(400, "mode must be confirm, preserve, or set-zero");
    return;
  }

  String before;
  String after;
  if (!runFrameCommand("M400", before, 120000) || !runFrameCommand("M114", before)) {
    sendJsonError(502, "Marlin did not accept the manual work frame: " + before);
    return;
  }
  if (mode != "confirm" && !runFrameCommand("G54", after)) {
    sendJsonError(502, "Marlin did not select G54: " + after);
    return;
  }
  if (mode == "set-zero" && !runFrameCommand("G92 X0 Y0 Z0", after)) {
    sendJsonError(502, "Marlin did not set the current position as work zero: " + after);
    return;
  }
  if (!runFrameCommand("M114", after)) {
    sendJsonError(502, "Marlin position could not be captured: " + after);
    return;
  }

  machineFrame.machineValid = false;
  machineFrame.absoluteFromHome = false;
  machineFrame.manualWorkFrameValid = true;
  machineFrame.workZeroValid = mode != "confirm";
  machineFrame.homedX = false;
  machineFrame.homedY = false;
  machineFrame.homedZ = false;
  machineFrame.homingSessionId = "";
  machineFrame.updatedAtMs = millis();
  ++machineFrame.revision;
  touchPositionStatus();
  String json = "{\"ok\":true,\"mode\":\"" + mode + "\",\"before\":\"" +
                jsonEscape(before) + "\",\"after\":\"" + jsonEscape(after) +
                "\",\"frame\":" + machineFrameJson() + "}";
  server.send(200, "application/json", json);
}

void handleMachineHome() {
  if (!server.hasArg("plain")) {
    sendJsonError(400, "missing JSON body");
    return;
  }
  const MachineOperationResult result =
      performMachineHome(extractJsonString(server.arg("plain"), "axes"));
  if (!result.ok) {
    sendJsonError(result.httpStatus, result.message);
    return;
  }
  server.send(200, "application/json", machineFrameJson());
}

MachineOperationResult performMachineHome(const String& axes) {
  // Legacy HTTP execution: the same cooperative engine as the WS command path,
  // driven to completion synchronously so the handler answers with the final
  // frame (the restored HTTP API has no intermediate representation).
  return runMachineOperationToCompletion(MachineOpKind::Home, axes);
}

void handleSetWorkZero() {
  if (operatorStopLatchBlocksMotion()) {
    sendJsonError(409, operatorStopLatch == OperatorStopLatch::EmergencyStopped
                           ? "EMERGENCY STOPPED. Restart the controller and Home All."
                           : "Stop is latched. Return to controls to continue.");
    return;
  }
  // The body is optional and defaults to XYZ, matching the documented HTTP contract.
  const String axesParam = server.hasArg("plain")
                               ? extractJsonString(server.arg("plain"), "axes")
                               : "";
  String axes;
  String before;
  String after;
  const MachineOperationResult result = performSetWorkZero(axesParam, &axes, &before, &after);
  if (!result.ok) {
    sendJsonError(result.httpStatus, result.message);
    return;
  }
  String json = "{\"ok\":true,\"axes\":\"" + axes + "\",\"before\":\"" +
                jsonEscape(before) + "\",\"after\":\"" + jsonEscape(after) +
                "\",\"frame\":" + machineFrameJson() + "}";
  server.send(200, "application/json", json);
}

MachineOperationResult performSetWorkZero(const String& axesParam, String* axesOut,
                                          String* beforeOut, String* afterOut) {
  // Legacy HTTP execution via the cooperative engine (see performMachineHome).
  const MachineOperationResult result = runMachineOperationToCompletion(MachineOpKind::SetWorkZero, axesParam);
  if (result.ok) {
    if (axesOut != nullptr) *axesOut = machineOpLastAxes;
    if (beforeOut != nullptr) *beforeOut = machineOpLastBefore;
    if (afterOut != nullptr) *afterOut = machineOpLastAfter;
  }
  return result;
}

void handleSetZZero() {
  if (operatorStopLatchBlocksMotion()) {
    sendJsonError(409, operatorStopLatch == OperatorStopLatch::EmergencyStopped
                           ? "EMERGENCY STOPPED. Restart the controller and Home All."
                           : "Stop is latched. Return to controls to continue.");
    return;
  }
  String before;
  String after;
  const MachineOperationResult result = performSetZZero(&before, &after);
  if (!result.ok) {
    sendJsonError(result.httpStatus, result.message);
    return;
  }
  String json = "{\"ok\":true,\"before\":\"" + jsonEscape(before) +
                "\",\"after\":\"" + jsonEscape(after) +
                "\",\"frame\":" + machineFrameJson() + "}";
  server.send(200, "application/json", json);
}

MachineOperationResult performSetZZero(String* beforeOut, String* afterOut) {
  // Legacy HTTP execution via the cooperative engine (see performMachineHome).
  const MachineOperationResult result = runMachineOperationToCompletion(MachineOpKind::SetZZero, "");
  if (result.ok) {
    if (beforeOut != nullptr) *beforeOut = machineOpLastBefore;
    if (afterOut != nullptr) *afterOut = machineOpLastAfter;
  }
  return result;
}

const ProbeConfig &activeProbeConfig();
int resolveTouchPlateInputPin();
bool readTouchPlateSensorActive(int pin);
void syncHybridProbeOutput();
void pollGpioInputs();
void recordTouchPlateProbeResult(ProbeMode mode, float startWorkZ, float triggerWorkZ,
                                 float triggerMachineZ, float travelUsedMm, uint8_t stages);

void handleTouchPlateZZero() {
  if (operatorStopLatchBlocksMotion()) {
    sendJsonError(409, operatorStopLatch == OperatorStopLatch::EmergencyStopped
                           ? "EMERGENCY STOPPED. Restart the controller and Home All."
                           : "Stop is latched. Return to controls to continue.");
    return;
  }
  const bool toolChangeZZero = toolChangeZZeroWindowOpen();
  if (machineFrameControlBusy() && !toolChangeZZero) {
    sendJsonError(409, "touch-plate Z zero requires idle Marlin transport or a ready M6 stop");
    return;
  }
  bool forceEnable = false;
  float thicknessMm = toolChangeSettings.touchPlateThickness;
  float probeFeedMmMin = toolChangeSettings.touchPlateProbeFeed;
  float probeDistanceMm = toolChangeSettings.touchPlateProbeDistance;
  float retractDistanceMm = toolChangeSettings.touchPlateRetractDistance;
  String requestedMode = "auto";
  if (server.hasArg("plain") && server.arg("plain").length() > 0) {
    JsonDocument reqDoc;
    if (deserializeJson(reqDoc, server.arg("plain")) == DeserializationError::Ok) {
      forceEnable = reqDoc["forceEnable"] | false;
      if (reqDoc["thicknessMm"].is<float>() || reqDoc["thicknessMm"].is<int>()) {
        thicknessMm = reqDoc["thicknessMm"] | thicknessMm;
      }
      if (reqDoc["probeFeedMmMin"].is<float>() || reqDoc["probeFeedMmMin"].is<int>()) {
        probeFeedMmMin = reqDoc["probeFeedMmMin"] | probeFeedMmMin;
      }
      if (reqDoc["probeDistanceMm"].is<float>() || reqDoc["probeDistanceMm"].is<int>()) {
        probeDistanceMm = reqDoc["probeDistanceMm"] | probeDistanceMm;
      }
      if (reqDoc["retractDistanceMm"].is<float>() || reqDoc["retractDistanceMm"].is<int>()) {
        retractDistanceMm = reqDoc["retractDistanceMm"] | retractDistanceMm;
      }
      if (reqDoc["mode"].is<const char *>()) {
        requestedMode = String(reqDoc["mode"].as<const char *>());
      }
    }
  }
  if (!toolChangeSettings.touchPlateEnabled && !forceEnable) {
    sendJsonError(409, "touch plate is not enabled in Tool Change settings");
    return;
  }
  if (thicknessMm < 0.1f || thicknessMm > 100.0f ||
      probeFeedMmMin < 5.0f || probeFeedMmMin > 1000.0f ||
      probeDistanceMm < 1.0f || probeDistanceMm > 150.0f ||
      retractDistanceMm < 0.5f || retractDistanceMm > 50.0f) {
    sendJsonError(400, "touch-plate values are outside allowed limits");
    return;
  }
  ProbeMode effectiveMode = activeProbeConfig().mode;
  if (requestedMode != "auto") {
    if (!ProbeEngine::parseMode(requestedMode.c_str(), effectiveMode)) {
      sendJsonError(400, "Unsupported touch-plate probe mode");
      return;
    }
  }
  if ((!machineFrame.machineValid && !machineFrame.manualWorkFrameValid) || !machineFrame.workZeroValid) {
    sendJsonError(409, "an active homed or manually confirmed work frame is required before probing Z zero");
    return;
  }

  String before;
  String response;
  String contact;
  String after;
  auto failProbe = [&](const String &message, int statusCode = 502) {
    String restoreResponse;
    runFrameCommand("G90", restoreResponse);
    sendJsonError(statusCode, message + (response.length() > 0 ? ": " + response : ""));
  };
  const bool isGrbl = (controllerConfigState.activeType == ControllerType::Grbl);
  const char *waitCmd = isGrbl ? "G4 P0" : "M400";
  auto runPosQuery = [&](String &out) -> bool {
    if (!isGrbl) return runFrameCommand("M114", out);
    String writeErr;
    if (!writeControllerRealtimeByte('?', ControllerCommandClass::OrdinarySync, 0, false, writeErr)) {
      response = writeErr;
      return false;
    }
    const uint32_t start = millis();
    out = "";
    while (millis() - start < 500) {
      while (Serial.available() > 0) out += static_cast<char>(Serial.read());
      if (out.indexOf('>') >= 0) break;
      delay(1);
    }
    if (out.length() > 0) {
      addMarlinLog("rx", false, out);
      updatePositionFromMarlinResponse(out);
    }
    return out.indexOf('<') >= 0;
  };

  int tpPin = -1;
  if (effectiveMode == ProbeMode::External || effectiveMode == ProbeMode::Hybrid) {
    tpPin = resolveTouchPlateInputPin();
    if (tpPin < 0) {
      sendJsonError(400, "External/Hybrid touch-plate probing requires a configured Touch Plate GPIO input");
      return;
    }
    pollGpioInputs();
    if (effectiveMode == ProbeMode::Hybrid) {
      syncHybridProbeOutput();
    }
    if (readTouchPlateSensorActive(tpPin)) {
      sendJsonError(409, "Touch plate sensor is already triggered before probing starts");
      return;
    }
  }

  if (!runFrameCommand("M5", response) || !runFrameCommand(waitCmd, response, 120000) ||
      !runFrameCommand("G21", response) || !runFrameCommand("G90", response) ||
      !runFrameCommand(wcsSlotToCStr(activeWcsSlot), response) || !runPosQuery(before)) {
    failProbe("Controller did not prepare touch-plate probing");
    return;
  }

  const float startWorkZ = marlinPosition.z;
  String probeCommand;
  uint8_t stagesCompleted = 1;
  float travelUsedMm = 0.0f;

  if (effectiveMode == ProbeMode::External) {
    ProbeConfig extCfg = activeProbeConfig();
    extCfg.mode = ProbeMode::External;
    extCfg.maxTravelMm = probeDistanceMm;
    extCfg.probeFeedMmMin = probeFeedMmMin;
    ProbeEngine tpEngine;
    std::string engErr;
    if (!tpEngine.start(extCfg, 'Z', marlinPosition.z, machineFrame.machineZ,
                        readTouchPlateSensorActive(tpPin), false, isGrbl, millis(), engErr)) {
      sendJsonError(409, String(engErr.c_str()));
      return;
    }
    probeCommand = "EXTERNAL_GPIO_STEP_PROBE";
    while (tpEngine.isActive()) {
      const ProbeStepAction act = tpEngine.nextAction();
      if (act.type != ProbeActionType::SendGcode) break;
      bool stepOk = true;
      int pos = 0;
      while (pos < static_cast<int>(act.gcode.size())) {
        const int nl = act.gcode.find('\n', pos);
        const std::string line = (nl == std::string::npos)
                                     ? act.gcode.substr(pos)
                                     : act.gcode.substr(pos, nl - pos);
        if (!line.empty() && !runFrameCommand(line.c_str(), response, 120000)) {
          stepOk = false;
          break;
        }
        if (nl == std::string::npos) break;
        pos = nl + 1;
      }
      if (stepOk) stepOk = runFrameCommand(waitCmd, response, 120000) && runPosQuery(contact);
      pollGpioInputs();
      tpEngine.onStepResult(stepOk, readTouchPlateSensorActive(tpPin),
                            marlinPosition.z, machineFrame.machineZ, response.c_str(), millis());
    }
    if (tpEngine.state() != ProbeState::Succeeded) {
      response = tpEngine.result().errorMessage.c_str();
      failProbe("External touch-plate probing failed", 409);
      return;
    }
    stagesCompleted = tpEngine.result().stagesCompleted;
    travelUsedMm = tpEngine.result().travelUsedMm;
  } else {
    if (!runFrameCommand("G91", response)) {
      failProbe("Controller did not enter relative mode for touch-plate probing");
      return;
    }
    probeCommand = "G38.2 Z-" + String(probeDistanceMm, 3) +
                   " F" + String(probeFeedMmMin, 1);
    if (!runFrameCommand(probeCommand, response, 120000) || !runFrameCommand("G90", response) ||
        !runFrameCommand(waitCmd, response, 120000) || !runPosQuery(contact)) {
      failProbe("Touch plate was not reached within the configured probe distance");
      return;
    }
    travelUsedMm = fabsf(startWorkZ - marlinPosition.z);
  }

  const float contactMachineZ = machineFrame.machineZ;
  const String zeroCommand = isGrbl
      ? ("G10 L20 P" + String(wcsSlotToPNumber(activeWcsSlot)) + " Z" + String(thicknessMm, 3))
      : ("G92 Z" + String(thicknessMm, 3));
  const float retractTarget = thicknessMm + retractDistanceMm;
  const String retractCommand = "G0 Z" + String(retractTarget, 3) + " F" +
                                String(probeFeedMmMin, 1);
  if (!runFrameCommand(zeroCommand, response) || !runFrameCommand(retractCommand, response, 120000) ||
      !runFrameCommand(waitCmd, response, 120000) || !runPosQuery(after)) {
    failProbe("Touch-plate Z zero or retract failed");
    return;
  }

  const float workZeroMachineZ = contactMachineZ - thicknessMm;
  if (machineFrame.absoluteFromHome) {
    machineFrame.workZeroMachineZ = workZeroMachineZ;
  }
  machineFrame.workZeroValid = true;
  machineFrame.updatedAtMs = millis();
  ++machineFrame.revision;
  if (toolChangeZZero) {
    jobStatus.toolChangeZZeroCompleted = true;
    jobStatus.toolChangeZZeroMethod = "touchplate";
    jobStatus.toolChangePhase = "READY_TO_CONTINUE";
    if (!persistToolChangeTransition()) {
      setJobError("could not persist touch-plate tool-change Z-zero state");
      sendJsonError(500, jobStatus.lastError);
      return;
    }
    logJobEvent("tool change Z zero completed with touch plate");
  }
  machineFrame.zeroRevision = machineFrame.revision;
  recordTouchPlateProbeResult(effectiveMode, startWorkZ, thicknessMm, contactMachineZ,
                              travelUsedMm, stagesCompleted);
  touchPositionStatus();
  String json = "{\"ok\":true,\"method\":\"touchplate\",\"probeMode\":\"" +
                String(ProbeEngine::modeToString(effectiveMode)) +
                "\",\"plateThicknessMm\":" + String(thicknessMm, 3) +
                ",\"contactMachineZ\":" + String(contactMachineZ, 4) +
                ",\"workZeroMachineZ\":" + String(workZeroMachineZ, 4) +
                ",\"retractTargetZ\":" + String(retractTarget, 3) +
                ",\"stagesCompleted\":" + String(stagesCompleted) +
                ",\"travelUsedMm\":" + String(travelUsedMm, 4) +
                ",\"probeCommand\":\"" + jsonEscape(probeCommand) +
                "\",\"before\":\"" + jsonEscape(before) +
                "\",\"contact\":\"" + jsonEscape(contact) +
                "\",\"after\":\"" + jsonEscape(after) +
                "\",\"frame\":" + machineFrameJson() + "}";
  server.send(200, "application/json", json);
}

void handleGoToWorkZero() {
  if (operatorStopLatchBlocksMotion()) {
    sendJsonError(409, operatorStopLatch == OperatorStopLatch::EmergencyStopped
                           ? "EMERGENCY STOPPED. Restart the controller and Home All."
                           : "Stop is latched. Return to controls to continue.");
    return;
  }
  if (jobStatus.state == JobRunnerState::PausedIntact) {
    beginPausedManualInterruption();
    sendJsonError(409, "direct Resume was invalidated; wait for RECOVERY_REQUIRED before moving");
    return;
  }
  if (otaActive) {
    sendJsonError(409, "OTA update in progress");
    return;
  }
  if (jobIsActive()) {
    sendJsonError(409, "go to work zero rejected while job is active");
    return;
  }
  if (jogIsActive()) {
    sendJsonError(409, "go to work zero rejected while jog is active");
    return;
  }
  if (!machineFrame.workZeroValid) {
    sendJsonError(409, "go to work zero requires an active work zero; set it or restore one from history first");
    return;
  }
  if (!server.hasArg("plain")) {
    sendJsonError(400, "missing JSON body");
    return;
  }

  const String body = server.arg("plain");
  String axes = extractJsonString(body, "axes");
  axes.toLowerCase();
  if (axes != "x" && axes != "y" && axes != "xy") {
    sendJsonError(400, "axes must be x, y, or xy");
    return;
  }
  const bool safeMove = extractJsonBool(body, "safeMove", true);
  const float safeZ = extractJsonFloat(body, "safeZ", 70.0f);
  const String projectJobPath = normalizeSdPath(extractJsonString(body, "jobPath"));
  const float travelFeedMmMin = clampFloat(
      extractJsonFloat(body, "travelFeedMmMin", kDefaultTravelFeed), 600.0f, 6000.0f);
  if (safeMove) {
    String safeZError;
    if (projectJobPath.length() > 0) {
      float projectSafeZ = NAN;
      if (!isPathUnderRoot(projectJobPath, "/jobs") ||
          !loadProjectSafeZ(projectJobPath, projectSafeZ, safeZError) ||
          fabsf(projectSafeZ - safeZ) > 0.001f) {
        sendJsonError(409, safeZError.length() > 0
                               ? safeZError
                               : "work-zero move Safe Z does not match project metadata");
        return;
      }
    }
    if (!validateSafeWorkZ(safeZ, true, safeZError)) {
      sendJsonError(400, safeZError);
      return;
    }
  }

  String response;
  auto sendChecked = [&](const String &cmd) {
    if (sendMarlinControlCommand(cmd, response)) {
      return true;
    }
    sendJsonError(502, "Marlin rejected or did not acknowledge: " + cmd);
    return false;
  };

  if (!sendChecked("M5") || !sendChecked("G21") || !sendChecked("G90") ||
      !sendChecked(wcsSlotToCStr(activeWcsSlot))) {
    return;
  }
  if (safeMove) {
    if (!sendChecked("G0 Z" + String(safeZ, 3) + " F" + String(kGotoWorkZeroZFeed, 0))) {
      return;
    }
  }

  String move = "G0";
  if (axes == "x" || axes == "xy") move += " X0";
  if (axes == "y" || axes == "xy") move += " Y0";
  move += " F";
  move += String(travelFeedMmMin, 0);
  if (!sendChecked(move) || !sendChecked("G90")) {
    return;
  }

  logJobEvent("go to work zero: " + axes + (safeMove ? " safe" : " direct"));
  String json = "{\"ok\":true,\"axes\":\"";
  json += axes;
  json += "\",\"safeMove\":";
  json += safeMove ? "true" : "false";
  json += ",\"safeZ\":";
  json += String(safeZ, 3);
  json += ",\"message\":\"Work-zero move accepted. Z will remain at safe height after XY movement.\"}";
  server.send(200, "application/json", json);
}

void handleRestoreWorkZero() {
  if (operatorStopLatchBlocksMotion()) {
    sendJsonError(409, operatorStopLatch == OperatorStopLatch::EmergencyStopped
                           ? "EMERGENCY STOPPED. Restart the controller and Home All."
                           : "Stop is latched. Return to controls to continue.");
    return;
  }
  if (otaActive) {
    sendJsonError(409, "OTA update in progress");
    return;
  }
  if (jobIsActive() || jogIsActive()) {
    sendJsonError(409, "work-zero restore rejected while motion is active");
    return;
  }
  if (!machineFrame.machineValid || !machineFrame.absoluteFromHome || !machineFrame.homedX ||
      !machineFrame.homedY || !machineFrame.homedZ) {
    sendJsonError(409, "Home All is required before restoring a saved zero");
    return;
  }
  if (!server.hasArg("plain")) {
    sendJsonError(400, "missing JSON body");
    return;
  }

  const String body = server.arg("plain");
  const float machineX = extractJsonFloat(body, "machineX", NAN);
  const float machineY = extractJsonFloat(body, "machineY", NAN);
  const float machineZ = extractJsonFloat(body, "machineZ", NAN);
  const float safeMachineZ = extractJsonFloat(body, "safeMachineZ", kMachineZMaxMm);
  const bool moveToZ = extractJsonBool(body, "moveToZ", false);
  String axes = extractJsonString(body, "axes");
  axes.toLowerCase();
  if (axes.length() == 0) axes = "xy";
  if (axes != "x" && axes != "y" && axes != "z" && axes != "xy" && axes != "xyz") {
    sendJsonError(400, "axes must be x, y, z, xy, or xyz");
    return;
  }
  const float travelFeedMmMin = clampFloat(
      extractJsonFloat(body, "travelFeedMmMin", kDefaultTravelFeed), 600.0f, 6000.0f);
  if (!isfinite(machineX) || !isfinite(machineY) || machineX < machineXMin() || machineX > machineXMax() ||
      machineY < machineYMin() || machineY > machineYMax()) {
    sendJsonError(400, "saved work-zero XY is outside configured machine limits");
    return;
  }
  if (!isfinite(safeMachineZ) || safeMachineZ <= machineZMin() || safeMachineZ > machineZMax()) {
    sendJsonError(400, "Safe machine Z is outside configured limits");
    return;
  }
  if (moveToZ && (!isfinite(machineZ) || machineZ < machineZMin() || machineZ > machineZMax())) {
    sendJsonError(400, "saved zero Z is outside configured machine limits");
    return;
  }
  if (moveToZ && machineZ > safeMachineZ) {
    sendJsonError(400, "saved zero Z cannot be above Safe machine Z");
    return;
  }

  String response;
  auto sendChecked = [&](const String &cmd) {
    if (sendMarlinControlCommand(cmd, response)) return true;
    sendJsonError(502, "Marlin rejected or did not acknowledge: " + cmd);
    return false;
  };

  if (controllerConfigState.activeType == ControllerType::Grbl) {
    if (!sendChecked("M5") || !sendChecked("G21") || !sendChecked("G90") || !sendChecked("G4 P0")) {
      return;
    }
    const std::string offsetCmd = buildSetCoordinateCommand(
        ControllerType::Grbl, activeWcsSlot, WorkOffsetMethod::G10L2,
        (axes == "x" || axes == "xy" || axes == "xyz"), machineX,
        (axes == "y" || axes == "xy" || axes == "xyz"), machineY,
        (axes == "z" || axes == "xyz"), machineZ);
    if (!sendChecked(wcsSlotToCStr(activeWcsSlot)) ||
        (offsetCmd.length() > 0 && !sendChecked(offsetCmd.c_str()))) {
      return;
    }
    String qErr;
    if (writeControllerRealtimeByte('?', ControllerCommandClass::OrdinarySync, 0, false, qErr)) {
      const uint32_t start = millis();
      String qResp;
      while (millis() - start < 400) {
        while (Serial.available() > 0) qResp += static_cast<char>(Serial.read());
        if (qResp.indexOf('>') >= 0) break;
        delay(1);
      }
      if (qResp.length() > 0) {
        addMarlinLog("rx", false, qResp);
        updatePositionFromMarlinResponse(qResp);
        response = qResp;
      }
    }
  } else {
    if (!sendChecked("M5") || !sendChecked("G21") || !sendChecked("G90") ||
        !sendChecked("M400") ||
        !sendChecked("G53 G0 Z" + String(safeMachineZ, 3) + " F" + String(kGotoWorkZeroZFeed, 0)) ||
        !sendChecked("M400") ||
        !sendChecked("G53 G0 X" + String(machineX, 3) + " Y" + String(machineY, 3) +
                     " F" + String(travelFeedMmMin, 0)) ||
        !sendChecked("M400")) {
      return;
    }

    if (moveToZ && (!sendChecked("G53 G0 Z" + String(machineZ, 3) + " F" +
                                 String(kGotoWorkZeroZFeed, 0)) || !sendChecked("M400"))) return;

    String zeroCommand = "G92";
    if (axes == "x" || axes == "xy" || axes == "xyz") zeroCommand += " X0";
    if (axes == "y" || axes == "xy" || axes == "xyz") zeroCommand += " Y0";
    if (axes == "z" || axes == "xyz") zeroCommand += " Z0";
    if (!sendChecked("G54") || !sendChecked(zeroCommand) || !sendChecked("M114")) return;
  }

  if (axes == "x" || axes == "xy" || axes == "xyz") machineFrame.workZeroMachineX = machineX;
  if (axes == "y" || axes == "xy" || axes == "xyz") machineFrame.workZeroMachineY = machineY;
  if (axes == "z" || axes == "xyz") machineFrame.workZeroMachineZ = machineZ;
  machineFrame.workZeroValid = true;
  machineFrame.updatedAtMs = millis();
  ++machineFrame.revision;
  touchPositionStatus();

  logJobEvent("restored saved " + axes + " zero at machine X" + String(machineX, 3) +
              " Y" + String(machineY, 3) + (moveToZ ? " Z" + String(machineZ, 3) : ""));
  String json = "{\"ok\":true,\"machineX\":";
  json += String(machineX, 3);
  json += ",\"machineY\":";
  json += String(machineY, 3);
  json += ",\"machineZ\":";
  json += isfinite(machineZ) ? String(machineZ, 3) : "null";
  json += ",\"axes\":\"" + axes + "\"";
  json += ",\"moveToZ\":";
  json += moveToZ ? "true" : "false";
  json += ",\"safeMachineZ\":";
  json += String(safeMachineZ, 3);
  json += ",\"response\":\"";
  json += jsonEscape(response);
  json += "\",\"frame\":" + machineFrameJson();
  json += ",\"message\":\"Saved zero restored and activated.\"}";
  server.send(200, "application/json", json);
}

bool queryControllerPositionNow(String &outResp) {
  if (controllerConfigState.activeType == ControllerType::Grbl) {
    String qErr;
    if (!writeControllerRealtimeByte('?', ControllerCommandClass::OrdinarySync, 0, false, qErr)) {
      return false;
    }
    const uint32_t start = millis();
    outResp = "";
    while (millis() - start < 400) {
      while (Serial.available() > 0) outResp += static_cast<char>(Serial.read());
      if (outResp.indexOf('>') >= 0) break;
      delay(1);
    }
    if (outResp.length() > 0) {
      addMarlinLog("rx", false, outResp);
      updatePositionFromMarlinResponse(outResp);
    }
    return outResp.indexOf('<') >= 0;
  }
  return sendMarlinControlCommand("M114", outResp);
}

void handleWcsGet() {
  if (server.hasArg("refresh") && server.arg("refresh") == "1" &&
      controllerConfigState.activeType == ControllerType::Grbl &&
      !machineFrameControlBusy()) {
    String resp;
    if (sendMarlinControlCommand("$#", resp)) {
      parseGrblParametersResponse(resp.c_str(), grblWcsTable);
    }
  }
  const ControllerCapabilities caps = activeControllerCapabilities();
  JsonDocument doc;
  doc["ok"] = true;
  doc["activeWcs"] = wcsSlotToCStr(activeWcsSlot);
  doc["supportsWcs"] = caps.workCoordinateSystems;
  doc["method"] = workOffsetMethodToCStr(lastWorkOffsetMethod);
  JsonArray supported = doc["supportedWcs"].to<JsonArray>();
  for (int i = 1; i <= 6; ++i) {
    supported.add(wcsSlotToCStr(static_cast<WcsSlot>(i)));
  }
  JsonObject offsets = doc["offsets"].to<JsonObject>();
  for (int i = 0; i < 6; ++i) {
    JsonObject slotObj = offsets[wcsSlotToCStr(static_cast<WcsSlot>(i + 1))].to<JsonObject>();
    slotObj["valid"] = grblWcsTable.slots[i].valid;
    slotObj["x"] = grblWcsTable.slots[i].x;
    slotObj["y"] = grblWcsTable.slots[i].y;
    slotObj["z"] = grblWcsTable.slots[i].z;
  }
  JsonObject g92Obj = offsets["G92"].to<JsonObject>();
  g92Obj["valid"] = grblWcsTable.g92.valid;
  g92Obj["x"] = grblWcsTable.g92.x;
  g92Obj["y"] = grblWcsTable.g92.y;
  g92Obj["z"] = grblWcsTable.g92.z;
  String out;
  serializeJson(doc, out);
  server.send(200, "application/json", out);
}

void handleWcsSelect() {
  if (machineFrameControlBusy()) {
    sendJsonError(409, "WCS selection requires idle controller transport");
    return;
  }
  if (!server.hasArg("plain")) {
    sendJsonError(400, "missing JSON body");
    return;
  }
  JsonDocument doc;
  if (deserializeJson(doc, server.arg("plain")) != DeserializationError::Ok) {
    sendJsonError(400, "invalid JSON body");
    return;
  }
  WcsSlot slot = WcsSlot::G54;
  const char *wcsRaw = doc["wcs"] | "";
  if (!parseWcsSlot(wcsRaw, slot)) {
    sendJsonError(400, "wcs must be G54, G55, G56, G57, G58, or G59");
    return;
  }
  const ControllerCapabilities caps = activeControllerCapabilities();
  if (!caps.workCoordinateSystems && slot != WcsSlot::G54) {
    sendJsonError(400, "active controller only supports G54");
    return;
  }
  String resp;
  if (!sendMarlinControlCommand(wcsSlotToCStr(slot), resp)) {
    sendJsonError(502, "Controller rejected WCS selection: " + resp);
    return;
  }
  activeWcsSlot = slot;
  String posResp;
  queryControllerPositionNow(posResp);
  ++machineFrame.revision;
  machineFrame.updatedAtMs = millis();
  touchPositionStatus();
  stageTelemetryUpdates();
  server.send(200, "application/json",
              String("{\"ok\":true,\"activeWcs\":\"") + wcsSlotToCStr(activeWcsSlot) +
                  "\",\"frame\":" + machineFrameJson() + "}");
}

void handleSetWorkCoordinate() {
  if (operatorStopLatchBlocksMotion()) {
    sendJsonError(409, "Stop is latched. Return to controls to continue.");
    return;
  }
  if (machineFrameControlBusy()) {
    sendJsonError(409, "setting work coordinate requires idle controller transport");
    return;
  }
  const bool homedFrame = machineFrame.machineValid && machineFrame.absoluteFromHome &&
      machineFrame.homedX && machineFrame.homedY && machineFrame.homedZ;
  if (!homedFrame && !machineFrame.manualWorkFrameValid) {
    sendJsonError(409, "Home All or a confirmed manual work frame is required before setting coordinates");
    return;
  }
  if (!server.hasArg("plain")) {
    sendJsonError(400, "missing JSON body");
    return;
  }
  JsonDocument doc;
  if (deserializeJson(doc, server.arg("plain")) != DeserializationError::Ok) {
    sendJsonError(400, "invalid JSON body");
    return;
  }
  const bool hasX = doc["x"].is<float>() || doc["x"].is<int>();
  const bool hasY = doc["y"].is<float>() || doc["y"].is<int>();
  const bool hasZ = doc["z"].is<float>() || doc["z"].is<int>();
  if (!hasX && !hasY && !hasZ) {
    sendJsonError(400, "at least one coordinate (x, y, or z) is required");
    return;
  }
  const float xVal = hasX ? doc["x"].as<float>() : 0.0f;
  const float yVal = hasY ? doc["y"].as<float>() : 0.0f;
  const float zVal = hasZ ? doc["z"].as<float>() : 0.0f;
  WcsSlot targetSlot = activeWcsSlot;
  if (doc["wcs"].is<const char *>()) {
    if (!parseWcsSlot(doc["wcs"].as<const char *>(), targetSlot)) {
      sendJsonError(400, "invalid wcs slot");
      return;
    }
  }
  WorkOffsetMethod method = doc["method"].is<const char *>()
                                ? parseWorkOffsetMethod(doc["method"].as<const char *>())
                                : WorkOffsetMethod::Auto;
  const ControllerType ctrlType = controllerConfigState.activeType;
  const std::string cmd = buildSetCoordinateCommand(ctrlType, targetSlot, method, hasX, xVal, hasY, yVal, hasZ, zVal);
  if (cmd.empty()) {
    sendJsonError(400, "unable to build coordinate command");
    return;
  }
  String resp;
  const char *waitCmd = (ctrlType == ControllerType::Grbl) ? "G4 P0" : "M400";
  if (!sendMarlinControlCommand(waitCmd, resp) ||
      !sendMarlinControlCommand(cmd.c_str(), resp)) {
    sendJsonError(502, "Controller rejected coordinate command: " + resp);
    return;
  }
  String posResp;
  queryControllerPositionNow(posResp);
  activeWcsSlot = targetSlot;
  lastWorkOffsetMethod = (ctrlType == ControllerType::Grbl && method == WorkOffsetMethod::Auto)
                             ? WorkOffsetMethod::G10L20
                             : (ctrlType == ControllerType::Marlin ? WorkOffsetMethod::G92 : method);
  machineFrame.workZeroValid = true;
  if (homedFrame && ctrlType == ControllerType::Marlin) {
    if (hasX) machineFrame.workZeroMachineX = machineFrame.machineX - xVal;
    if (hasY) machineFrame.workZeroMachineY = machineFrame.machineY - yVal;
    if (hasZ) machineFrame.workZeroMachineZ = machineFrame.machineZ - zVal;
  }
  machineFrame.updatedAtMs = millis();
  ++machineFrame.revision;
  touchPositionStatus();
  stageTelemetryUpdates();
  String out = "{\"ok\":true,\"command\":\"";
  out += jsonEscape(cmd.c_str());
  out += "\",\"activeWcs\":\"";
  out += wcsSlotToCStr(activeWcsSlot);
  out += "\",\"method\":\"";
  out += workOffsetMethodToCStr(lastWorkOffsetMethod);
  out += "\",\"frame\":";
  out += machineFrameJson();
  out += "}";
  server.send(200, "application/json", out);
}

bool loadWorkAreasJson(JsonDocument &doc) {
  doc.clear();
  if (!sdMounted || !SD_MMC.exists(kWorkAreasPath)) {
    doc["version"] = 1;
    doc["areas"].to<JsonArray>();
    return true;
  }
  File file = SD_MMC.open(kWorkAreasPath, FILE_READ);
  if (!file) return false;
  DeserializationError err = deserializeJson(doc, file);
  file.close();
  if (err != DeserializationError::Ok || !doc["areas"].is<JsonArray>()) {
    doc.clear();
    doc["version"] = 1;
    doc["areas"].to<JsonArray>();
  }
  return true;
}

bool saveWorkAreasJson(JsonDocument &doc) {
  if (!sdMounted) return false;
  if (!SD_MMC.exists("/esp32-cnc")) SD_MMC.mkdir("/esp32-cnc");
  const String tmpPath = String(kWorkAreasPath) + ".tmp";
  File file = SD_MMC.open(tmpPath, FILE_WRITE);
  if (!file) return false;
  serializeJson(doc, file);
  file.close();
  if (SD_MMC.exists(kWorkAreasPath)) SD_MMC.remove(kWorkAreasPath);
  return SD_MMC.rename(tmpPath, kWorkAreasPath);
}

void annotateWorkAreaTrust(JsonObject areaObj) {
  WorkAreaTrustInput in;
  in.frameTrusted = machineFrame.machineValid && machineFrame.absoluteFromHome &&
      machineFrame.homedX && machineFrame.homedY && machineFrame.homedZ;
  in.frameAbsoluteFromHome = machineFrame.absoluteFromHome;
  in.frameWorkZeroValid = machineFrame.workZeroValid;
  in.controllerReset = controllerResetFlag;
  in.frameHomingEpoch = machineFrame.homingEpoch;
  in.frameHomingSessionId = machineFrame.homingSessionId.c_str();
  in.frameBootSessionId = bootSessionId.c_str();
  in.savedHomingEpoch = areaObj["homingEpoch"] | 0U;
  in.savedHomingSessionId = areaObj["homingSessionId"] | "";
  in.savedBootSessionId = areaObj["bootSessionId"] | "";
  in.method = parseWorkOffsetMethod(areaObj["method"] | "auto");
  in.hasMachineCoords = areaObj["machineX"].is<float>() && areaObj["machineY"].is<float>();

  WorkAreaTrustResult res = evaluateWorkCoordinateTrust(in);
  JsonObject trust = areaObj["trust"].to<JsonObject>();
  trust["trusted"] = res.trusted;
  trust["canRestore"] = res.canRestore;
  trust["status"] = workCoordTrustStatusToCStr(res.status);
  trust["reason"] = res.reason.c_str();
}

void handleWorkAreasList() {
  JsonDocument doc;
  loadWorkAreasJson(doc);
  JsonArray areas = doc["areas"].as<JsonArray>();
  for (JsonObject area : areas) {
    annotateWorkAreaTrust(area);
  }
  doc["ok"] = true;
  String out;
  serializeJson(doc, out);
  server.send(200, "application/json", out);
}

void handleWorkAreasSave() {
  if (!sdMounted) {
    sendJsonError(503, "SD card is required to store named work areas");
    return;
  }
  if (!server.hasArg("plain")) {
    sendJsonError(400, "missing JSON body");
    return;
  }
  JsonDocument reqDoc;
  if (deserializeJson(reqDoc, server.arg("plain")) != DeserializationError::Ok) {
    sendJsonError(400, "invalid JSON body");
    return;
  }
  String name = reqDoc["name"] | "";
  name.trim();
  if (name.length() == 0 || name.length() > 48) {
    sendJsonError(400, "name must be 1..48 characters");
    return;
  }
  WcsSlot slot = activeWcsSlot;
  if (reqDoc["wcs"].is<const char *>()) {
    if (!parseWcsSlot(reqDoc["wcs"].as<const char *>(), slot)) {
      sendJsonError(400, "invalid wcs slot");
      return;
    }
  }
  const bool hasExplicitCoords = reqDoc["machineX"].is<float>() && reqDoc["machineY"].is<float>();
  if (!hasExplicitCoords && (!machineFrame.workZeroValid || !machineFrame.absoluteFromHome)) {
    sendJsonError(409, "Home All and an active work zero are required to save current area");
    return;
  }
  const float mx = hasExplicitCoords ? reqDoc["machineX"].as<float>() : machineFrame.workZeroMachineX;
  const float my = hasExplicitCoords ? reqDoc["machineY"].as<float>() : machineFrame.workZeroMachineY;
  const float mz = reqDoc["machineZ"].is<float>() ? reqDoc["machineZ"].as<float>() : machineFrame.workZeroMachineZ;

  JsonDocument storeDoc;
  loadWorkAreasJson(storeDoc);
  JsonArray areas = storeDoc["areas"].as<JsonArray>();
  String id = reqDoc["id"] | "";
  id.trim();
  if (id.length() == 0) {
    char idBuf[24];
    snprintf(idBuf, sizeof(idBuf), "wa-%08lx", static_cast<unsigned long>(esp_random()));
    id = idBuf;
  }

  JsonObject target;
  for (JsonObject existing : areas) {
    if (String(existing["id"] | "") == id) {
      target = existing;
      break;
    }
  }
  if (target.isNull()) {
    if (areas.size() >= kMaxWorkAreas) {
      sendJsonError(409, "maximum number of saved work areas reached");
      return;
    }
    target = areas.add<JsonObject>();
    target["id"] = id;
  }
  target["name"] = name;
  target["wcs"] = wcsSlotToCStr(slot);
  target["method"] = workOffsetMethodToCStr(
      reqDoc["method"].is<const char *>() ? parseWorkOffsetMethod(reqDoc["method"].as<const char *>())
                                          : lastWorkOffsetMethod);
  target["machineX"] = mx;
  target["machineY"] = my;
  target["machineZ"] = mz;
  target["notes"] = reqDoc["notes"] | "";
  target["homingEpoch"] = machineFrame.homingEpoch;
  target["homingSessionId"] = machineFrame.homingSessionId;
  target["bootSessionId"] = bootSessionId;
  target["updatedAtMs"] = millis();

  if (!saveWorkAreasJson(storeDoc)) {
    sendJsonError(500, "failed to persist work areas to SD");
    return;
  }
  annotateWorkAreaTrust(target);
  JsonDocument respDoc;
  respDoc["ok"] = true;
  respDoc["area"] = target;
  String out;
  serializeJson(respDoc, out);
  server.send(200, "application/json", out);
}

void handleWorkAreasDelete() {
  if (!sdMounted) {
    sendJsonError(503, "SD card is required");
    return;
  }
  String id = server.hasArg("id") ? server.arg("id") : "";
  if (id.length() == 0 && server.hasArg("plain")) {
    id = extractJsonString(server.arg("plain"), "id");
  }
  id.trim();
  if (id.length() == 0) {
    sendJsonError(400, "work area id is required");
    return;
  }
  JsonDocument storeDoc;
  loadWorkAreasJson(storeDoc);
  JsonArray areas = storeDoc["areas"].as<JsonArray>();
  bool removed = false;
  for (size_t i = 0; i < areas.size(); ++i) {
    if (String(areas[i]["id"] | "") == id) {
      areas.remove(i);
      removed = true;
      break;
    }
  }
  if (!removed) {
    sendJsonError(404, "work area not found");
    return;
  }
  if (!saveWorkAreasJson(storeDoc)) {
    sendJsonError(500, "failed to persist work areas to SD");
    return;
  }
  server.send(200, "application/json", "{\"ok\":true}");
}

void handleWorkAreasActivate() {
  if (operatorStopLatchBlocksMotion() || machineFrameControlBusy()) {
    sendJsonError(409, "activating a work area requires idle controller transport");
    return;
  }
  if (!machineFrame.machineValid || !machineFrame.absoluteFromHome ||
      !machineFrame.homedX || !machineFrame.homedY || !machineFrame.homedZ) {
    sendJsonError(409, "Home All is required before activating a saved work area");
    return;
  }
  if (!server.hasArg("plain")) {
    sendJsonError(400, "missing JSON body");
    return;
  }
  const String id = extractJsonString(server.arg("plain"), "id");
  JsonDocument storeDoc;
  loadWorkAreasJson(storeDoc);
  JsonArray areas = storeDoc["areas"].as<JsonArray>();
  JsonObject found;
  for (JsonObject a : areas) {
    if (String(a["id"] | "") == id) {
      found = a;
      break;
    }
  }
  if (found.isNull()) {
    sendJsonError(404, "work area not found");
    return;
  }
  WcsSlot slot = WcsSlot::G54;
  parseWcsSlot(found["wcs"] | "G54", slot);
  const float mx = found["machineX"] | 0.0f;
  const float my = found["machineY"] | 0.0f;
  const float mz = found["machineZ"] | 0.0f;

  String resp;
  if (controllerConfigState.activeType == ControllerType::Grbl) {
    const std::string offsetCmd = buildSetCoordinateCommand(
        ControllerType::Grbl, slot, WorkOffsetMethod::G10L2, true, mx, true, my, true, mz);
    if (!sendMarlinControlCommand("G4 P0", resp) ||
        !sendMarlinControlCommand(wcsSlotToCStr(slot), resp) ||
        !sendMarlinControlCommand(offsetCmd.c_str(), resp)) {
      sendJsonError(502, "Controller rejected work area activation: " + resp);
      return;
    }
  } else {
    if (!sendMarlinControlCommand("M5", resp) ||
        !sendMarlinControlCommand("M400", resp) ||
        !sendMarlinControlCommand("G53 G0 Z" + String(machineZMax(), 3) + " F" + String(kGotoWorkZeroZFeed, 0), resp) ||
        !sendMarlinControlCommand("M400", resp) ||
        !sendMarlinControlCommand("G53 G0 X" + String(mx, 3) + " Y" + String(my, 3) + " F" + String(kDefaultTravelFeed, 0), resp) ||
        !sendMarlinControlCommand("M400", resp) ||
        !sendMarlinControlCommand("G54", resp) ||
        !sendMarlinControlCommand("G92 X0 Y0", resp)) {
      sendJsonError(502, "Marlin rejected work area activation: " + resp);
      return;
    }
  }
  activeWcsSlot = slot;
  machineFrame.workZeroMachineX = mx;
  machineFrame.workZeroMachineY = my;
  machineFrame.workZeroMachineZ = mz;
  machineFrame.workZeroValid = true;
  machineFrame.updatedAtMs = millis();
  ++machineFrame.revision;
  queryControllerPositionNow(resp);
  touchPositionStatus();
  stageTelemetryUpdates();

  server.send(200, "application/json",
              String("{\"ok\":true,\"activeWcs\":\"") + wcsSlotToCStr(activeWcsSlot) +
                  "\",\"frame\":" + machineFrameJson() + "}");
}

GpioManager gpioManager;
Preferences gpioPrefs;
uint32_t lastGpioPollMs = 0;

uint8_t gpioPwmChannelForPin(uint8_t pin) {
  uint8_t ch = 0;
  for (const auto &cfg : gpioManager.getConfigurations()) {
    if (cfg.mode == GpioPinMode::PwmOutput) {
      if (cfg.pin == pin) return ch;
      if (ch < 15) ++ch;
    }
  }
  return 0;
}

void applyGpioPinHardware(const GpioPinConfig &cfg, bool logicalActive, uint16_t pwmDuty) {
  if (cfg.mode == GpioPinMode::DigitalOutput) {
    const int level = GpioManager::computePhysicalOutputLevel(cfg, logicalActive) ? HIGH : LOW;
    digitalWrite(cfg.pin, level);
    pinMode(cfg.pin, OUTPUT);
    digitalWrite(cfg.pin, level);
  } else if (cfg.mode == GpioPinMode::PwmOutput) {
    const uint8_t ch = gpioPwmChannelForPin(cfg.pin);
    ledcSetup(ch, cfg.pwmFreqHz, cfg.pwmResolutionBits);
    ledcAttachPin(cfg.pin, ch);
    ledcWrite(ch, logicalActive ? pwmDuty : 0);
  } else if (cfg.mode == GpioPinMode::DigitalInput) {
    uint8_t arduinoMode = INPUT;
    if (cfg.pull == GpioPullMode::PullUp) arduinoMode = INPUT_PULLUP;
    else if (cfg.pull == GpioPullMode::PullDown) arduinoMode = INPUT_PULLDOWN;
    pinMode(cfg.pin, arduinoMode);
  } else if (cfg.mode == GpioPinMode::AnalogInput) {
    pinMode(cfg.pin, INPUT);
  }
}

void applyAllGpioHardwareSafe() {
  gpioManager.applyAllSafeDefaults();
  for (const auto &cfg : gpioManager.getConfigurations()) {
    applyGpioPinHardware(cfg, cfg.safeDefault, cfg.pwmSafeDuty);
  }
}

void serializeGpioConfigToDoc(JsonDocument &doc) {
  doc["boardProfile"] = GpioManager::boardProfileToString(gpioManager.getBoardProfile());
  JsonArray pins = doc["pins"].to<JsonArray>();
  for (const auto &cfg : gpioManager.getConfigurations()) {
    JsonObject obj = pins.add<JsonObject>();
    obj["pin"] = cfg.pin;
    obj["function"] = GpioManager::functionToString(cfg.function);
    obj["mode"] = GpioManager::pinModeToString(cfg.mode);
    obj["pull"] = GpioManager::pullModeToString(cfg.pull);
    obj["activeLow"] = cfg.activeLow;
    obj["safeDefault"] = cfg.safeDefault;
    obj["debounceMs"] = cfg.debounceMs;
    obj["analogAlpha"] = cfg.analogAlpha;
    obj["pwmFreqHz"] = cfg.pwmFreqHz;
    obj["pwmResolutionBits"] = cfg.pwmResolutionBits;
    obj["pwmSafeDuty"] = cfg.pwmSafeDuty;
    if (!cfg.customName.empty()) {
      obj["customName"] = cfg.customName.c_str();
    }
  }
}

bool applyGpioConfigFromDoc(const JsonDocument &doc, std::string &errOut) {
  BoardProfileId profile = gpioManager.getBoardProfile();
  if (doc["boardProfile"].is<const char *>()) {
    if (!GpioManager::parseBoardProfile(doc["boardProfile"].as<const char *>(), profile)) {
      errOut = "Unsupported boardProfile";
      return false;
    }
  }
  gpioManager.setBoardProfile(profile);

  std::vector<GpioPinConfig> nextConfigs;
  if (doc["pins"].is<JsonArrayConst>()) {
    for (JsonObjectConst item : doc["pins"].as<JsonArrayConst>()) {
      GpioPinConfig cfg;
      cfg.pin = static_cast<uint8_t>(item["pin"] | 0);
      if (item["function"].is<const char *>()) {
        if (!GpioManager::parseFunction(item["function"].as<const char *>(), cfg.function)) {
          errOut = "Unsupported GPIO function";
          return false;
        }
      }
      if (item["mode"].is<const char *>()) {
        if (!GpioManager::parsePinMode(item["mode"].as<const char *>(), cfg.mode)) {
          errOut = "Unsupported GPIO mode";
          return false;
        }
      }
      if (item["pull"].is<const char *>()) {
        if (!GpioManager::parsePullMode(item["pull"].as<const char *>(), cfg.pull)) {
          errOut = "Unsupported pull mode";
          return false;
        }
      }
      cfg.activeLow = item["activeLow"] | false;
      cfg.safeDefault = item["safeDefault"] | false;
      cfg.debounceMs = static_cast<uint16_t>(item["debounceMs"] | 20);
      cfg.analogAlpha = static_cast<uint8_t>(item["analogAlpha"] | 32);
      cfg.pwmFreqHz = static_cast<uint32_t>(item["pwmFreqHz"] | 5000);
      cfg.pwmResolutionBits = static_cast<uint8_t>(item["pwmResolutionBits"] | 8);
      cfg.pwmSafeDuty = static_cast<uint16_t>(item["pwmSafeDuty"] | 0);
      if (item["customName"].is<const char *>()) {
        cfg.customName = item["customName"].as<const char *>();
      }
      nextConfigs.push_back(cfg);
    }
  }

  if (!gpioManager.setConfigurations(nextConfigs, errOut)) {
    return false;
  }
  applyAllGpioHardwareSafe();
  return true;
}

bool saveGpioConfig() {
  JsonDocument doc;
  serializeGpioConfigToDoc(doc);
  String serialized;
  serializeJson(doc, serialized);

  if (gpioPrefs.begin(kGpioPrefsNamespace, false)) {
    gpioPrefs.putString("cfg", serialized);
    gpioPrefs.end();
  }
  if (sdMounted) {
    if (!SD_MMC.exists("/esp32-cnc")) SD_MMC.mkdir("/esp32-cnc");
    File f = SD_MMC.open(kGpioConfigPath, FILE_WRITE);
    if (f) {
      f.print(serialized);
      f.close();
    }
  }
  return true;
}

void loadGpioConfig() {
  String raw;
  if (gpioPrefs.begin(kGpioPrefsNamespace, true)) {
    raw = gpioPrefs.getString("cfg", "");
    gpioPrefs.end();
  }
  if (raw.length() == 0 && sdMounted && SD_MMC.exists(kGpioConfigPath)) {
    File f = SD_MMC.open(kGpioConfigPath, FILE_READ);
    if (f) {
      raw = f.readString();
      f.close();
    }
  }
  if (raw.length() > 0) {
    JsonDocument doc;
    if (deserializeJson(doc, raw) == DeserializationError::Ok) {
      std::string err;
      if (applyGpioConfigFromDoc(doc, err)) {
        return;
      }
      logSystemEvent("GPIO config rejected on load: " + String(err.c_str()));
    }
  }
  gpioManager.setBoardProfile(BoardProfileId::Esp32Cam);
  gpioManager.clearConfigurations();
}

void syncHybridProbeOutput();

void pollGpioInputs() {
  const uint32_t nowMs = millis();
  if (static_cast<uint32_t>(nowMs - lastGpioPollMs) < kGpioPollIntervalMs) {
    return;
  }
  lastGpioPollMs = nowMs;
  for (const auto &cfg : gpioManager.getConfigurations()) {
    if (cfg.mode == GpioPinMode::DigitalInput) {
      gpioManager.updateDigitalInput(cfg.pin, digitalRead(cfg.pin) == HIGH, nowMs);
    } else if (cfg.mode == GpioPinMode::AnalogInput) {
      gpioManager.updateAnalogInput(cfg.pin, static_cast<uint16_t>(analogRead(cfg.pin)));
    }
  }
  syncHybridProbeOutput();
}

String gpioStateJson() {
  JsonDocument doc;
  doc["ok"] = true;
  doc["boardProfile"] = GpioManager::boardProfileToString(gpioManager.getBoardProfile());

  size_t pinCount = 0;
  const GpioPinDescriptor *descriptors =
      GpioManager::getBoardPins(gpioManager.getBoardProfile(), pinCount);
  JsonArray boardPins = doc["boardPins"].to<JsonArray>();
  for (size_t i = 0; i < pinCount; ++i) {
    JsonObject p = boardPins.add<JsonObject>();
    p["pin"] = descriptors[i].pin;
    p["label"] = descriptors[i].label;
    p["reserved"] = descriptors[i].reserved;
    if (descriptors[i].reserveReason) p["reserveReason"] = descriptors[i].reserveReason;
    p["canInput"] = descriptors[i].canInput;
    p["canOutput"] = descriptors[i].canOutput;
    p["canPwm"] = descriptors[i].canPwm;
    p["canAnalog"] = descriptors[i].canAnalog;
    p["hasInternalPull"] = descriptors[i].hasInternalPull;
    p["activeLowHardware"] = descriptors[i].activeLowHardware;
    if (descriptors[i].warning) p["warning"] = descriptors[i].warning;
  }

  JsonArray configs = doc["pins"].to<JsonArray>();
  for (const auto &cfg : gpioManager.getConfigurations()) {
    JsonObject c = configs.add<JsonObject>();
    c["pin"] = cfg.pin;
    c["function"] = GpioManager::functionToString(cfg.function);
    c["mode"] = GpioManager::pinModeToString(cfg.mode);
    c["pull"] = GpioManager::pullModeToString(cfg.pull);
    c["activeLow"] = cfg.activeLow;
    c["safeDefault"] = cfg.safeDefault;
    c["debounceMs"] = cfg.debounceMs;
    c["analogAlpha"] = cfg.analogAlpha;
    c["pwmFreqHz"] = cfg.pwmFreqHz;
    c["pwmResolutionBits"] = cfg.pwmResolutionBits;
    c["pwmSafeDuty"] = cfg.pwmSafeDuty;
    if (!cfg.customName.empty()) c["customName"] = cfg.customName.c_str();
    const GpioRuntimeState *st = gpioManager.getRuntimeState(cfg.pin);
    if (st) {
      JsonObject s = c["state"].to<JsonObject>();
      s["rawLevel"] = st->rawLevel;
      s["debouncedLevel"] = st->debouncedLevel;
      s["logicalState"] = st->logicalState;
      s["rawAnalog"] = st->rawAnalog;
      s["filteredAnalog"] = st->filteredAnalog;
      s["outputLogical"] = st->outputLogical;
      s["pwmDuty"] = st->pwmDuty;
    }
  }
  String out;
  serializeJson(doc, out);
  return out;
}

void handleGpioGet() {
  server.send(200, "application/json", gpioStateJson());
}

void handleGpioConfigPost() {
  if (!server.hasArg("plain")) {
    sendJsonError(400, "missing JSON body");
    return;
  }
  JsonDocument doc;
  if (deserializeJson(doc, server.arg("plain")) != DeserializationError::Ok) {
    sendJsonError(400, "invalid JSON");
    return;
  }
  std::string err;
  if (!applyGpioConfigFromDoc(doc, err)) {
    sendJsonError(400, String(err.c_str()));
    return;
  }
  saveGpioConfig();
  server.send(200, "application/json", gpioStateJson());
}

void handleGpioTestPost() {
  if (!server.hasArg("plain")) {
    sendJsonError(400, "missing JSON body");
    return;
  }
  JsonDocument doc;
  if (deserializeJson(doc, server.arg("plain")) != DeserializationError::Ok) {
    sendJsonError(400, "invalid JSON");
    return;
  }
  const uint8_t pin = static_cast<uint8_t>(doc["pin"] | 0);
  const GpioPinConfig *cfg = gpioManager.findConfigByPin(pin);
  if (!cfg) {
    sendJsonError(404, "GPIO pin is not configured");
    return;
  }
  if (cfg->mode != GpioPinMode::DigitalOutput && cfg->mode != GpioPinMode::PwmOutput) {
    sendJsonError(400, "Pin is not configured as output");
    return;
  }
  const bool active = doc["active"] | false;
  const uint16_t pwmDuty = static_cast<uint16_t>(doc["pwmDuty"] | 0);
  if (!gpioManager.setOutputLogical(pin, active, pwmDuty)) {
    sendJsonError(400, "Failed to set GPIO output state");
    return;
  }
  const GpioRuntimeState *st = gpioManager.getRuntimeState(pin);
  applyGpioPinHardware(*cfg, active, st ? st->pwmDuty : 0);
  server.send(200, "application/json", gpioStateJson());
}

void handleGpioSafePost() {
  applyAllGpioHardwareSafe();
  server.send(200, "application/json", gpioStateJson());
}

ProbeConfig probeConfig = ProbeEngine::defaultConfig();
ProbeEngine probeEngine;
ProbeResult lastProbeResult;
ProbeRepeatabilityReport lastRepeatabilityReport;
Preferences probePrefs;
uint8_t probeRepeatabilityRemaining = 0;
uint8_t probeRepeatabilityRequested = 0;
std::vector<float> probeRepeatabilitySamples;

const ProbeConfig &activeProbeConfig() {
  return probeConfig;
}

int resolveProbeInputPin();

int resolveTouchPlateInputPin() {
  const GpioPinConfig *tp = gpioManager.findConfigByFunction(GpioFunction::TouchPlate);
  if (tp) return static_cast<int>(tp->pin);
  return resolveProbeInputPin();
}

bool readTouchPlateSensorActive(int pin) {
  if (pin < 0) return false;
  const GpioRuntimeState *st = gpioManager.getRuntimeState(static_cast<uint8_t>(pin));
  if (st) return st->logicalState;
  return digitalRead(static_cast<uint8_t>(pin)) == HIGH;
}

void recordTouchPlateProbeResult(ProbeMode mode, float startWorkZ, float triggerWorkZ,
                                 float triggerMachineZ, float travelUsedMm, uint8_t stages) {
  lastProbeResult = ProbeResult();
  lastProbeResult.valid = true;
  lastProbeResult.ok = true;
  lastProbeResult.mode = mode;
  lastProbeResult.axis = 'Z';
  lastProbeResult.startWorkZ = startWorkZ;
  lastProbeResult.triggerWorkZ = triggerWorkZ;
  lastProbeResult.triggerMachineZ = triggerMachineZ;
  lastProbeResult.travelUsedMm = travelUsedMm;
  lastProbeResult.stagesCompleted = stages;
  lastProbeResult.timestampMs = millis();
  lastProbeResult.errorCode = ProbeErrorCode::None;
}

int resolveProbeInputPin() {
  if (probeConfig.signalSource == ProbeSignalSource::TouchPlate) {
    const GpioPinConfig *c = gpioManager.findConfigByFunction(GpioFunction::TouchPlate);
    return c ? static_cast<int>(c->pin) : -1;
  }
  if (probeConfig.signalSource == ProbeSignalSource::ToolSetter) {
    const GpioPinConfig *c = gpioManager.findConfigByFunction(GpioFunction::ToolSetter);
    return c ? static_cast<int>(c->pin) : -1;
  }
  if (probeConfig.signalSource == ProbeSignalSource::CustomGpio) {
    return probeConfig.customInputPin > 0 ? static_cast<int>(probeConfig.customInputPin) : -1;
  }
  return -1;
}

bool readProbeSensorActive() {
  const int pin = resolveProbeInputPin();
  if (pin < 0) return false;
  const GpioRuntimeState *st = gpioManager.getRuntimeState(static_cast<uint8_t>(pin));
  if (st) return st->logicalState;
  return digitalRead(static_cast<uint8_t>(pin)) == HIGH;
}

void syncHybridProbeOutput() {
  if (probeConfig.mode != ProbeMode::Hybrid || probeConfig.hybridOutputPin == 0) {
    return;
  }
  const bool active = readProbeSensorActive();
  const bool level = probeConfig.hybridOutputActiveLow ? !active : active;
  digitalWrite(probeConfig.hybridOutputPin, level ? HIGH : LOW);
  pinMode(probeConfig.hybridOutputPin, OUTPUT);
}

void abortActiveProbe(const char *reason) {
  probeRepeatabilityRemaining = 0;
  probeRepeatabilitySamples.clear();
  if (probeEngine.isActive()) {
    probeEngine.abort(reason ? reason : "Aborted", millis());
    lastProbeResult = probeEngine.result();
  }
}

void serializeProbeConfigToDoc(JsonDocument &doc) {
  doc["mode"] = ProbeEngine::modeToString(probeConfig.mode);
  doc["signalSource"] = ProbeEngine::signalSourceToString(probeConfig.signalSource);
  doc["customInputPin"] = probeConfig.customInputPin;
  doc["hybridOutputPin"] = probeConfig.hybridOutputPin;
  doc["hybridOutputActiveLow"] = probeConfig.hybridOutputActiveLow;
  doc["probeFeedMmMin"] = probeConfig.probeFeedMmMin;
  doc["retractFeedMmMin"] = probeConfig.retractFeedMmMin;
  doc["maxTravelMm"] = probeConfig.maxTravelMm;
  doc["retractMm"] = probeConfig.retractMm;
  doc["releaseRetractMm"] = probeConfig.releaseRetractMm;
  doc["repeatabilityToleranceMm"] = probeConfig.repeatabilityToleranceMm;
  JsonArray stages = doc["stages"].to<JsonArray>();
  for (const auto &st : probeConfig.stages) {
    JsonObject s = stages.add<JsonObject>();
    s["stepMm"] = st.stepMm;
    s["feedMmMin"] = st.feedMmMin;
    s["retractMm"] = st.retractMm;
  }
}

bool applyProbeConfigFromDoc(const JsonDocument &doc, std::string &errOut) {
  ProbeConfig next = probeConfig;
  if (doc["mode"].is<const char *>()) {
    if (!ProbeEngine::parseMode(doc["mode"].as<const char *>(), next.mode)) {
      errOut = "Unsupported probe mode";
      return false;
    }
  }
  if (doc["signalSource"].is<const char *>()) {
    if (!ProbeEngine::parseSignalSource(doc["signalSource"].as<const char *>(), next.signalSource)) {
      errOut = "Unsupported probe signalSource";
      return false;
    }
  }
  if (doc["customInputPin"].is<int>()) next.customInputPin = static_cast<uint8_t>(doc["customInputPin"] | 0);
  if (doc["hybridOutputPin"].is<int>()) next.hybridOutputPin = static_cast<uint8_t>(doc["hybridOutputPin"] | 0);
  if (doc["hybridOutputActiveLow"].is<bool>()) next.hybridOutputActiveLow = doc["hybridOutputActiveLow"] | false;
  if (doc["probeFeedMmMin"].is<float>() || doc["probeFeedMmMin"].is<int>()) next.probeFeedMmMin = doc["probeFeedMmMin"] | 100.0f;
  if (doc["retractFeedMmMin"].is<float>() || doc["retractFeedMmMin"].is<int>()) next.retractFeedMmMin = doc["retractFeedMmMin"] | 200.0f;
  if (doc["maxTravelMm"].is<float>() || doc["maxTravelMm"].is<int>()) next.maxTravelMm = doc["maxTravelMm"] | 30.0f;
  if (doc["retractMm"].is<float>() || doc["retractMm"].is<int>()) next.retractMm = doc["retractMm"] | 2.0f;
  if (doc["releaseRetractMm"].is<float>() || doc["releaseRetractMm"].is<int>()) next.releaseRetractMm = doc["releaseRetractMm"] | 1.5f;
  if (doc["repeatabilityToleranceMm"].is<float>() || doc["repeatabilityToleranceMm"].is<int>()) {
    next.repeatabilityToleranceMm = doc["repeatabilityToleranceMm"] | 0.05f;
  }
  if (doc["stages"].is<JsonArrayConst>()) {
    next.stages.clear();
    for (JsonObjectConst s : doc["stages"].as<JsonArrayConst>()) {
      next.stages.push_back(ProbeStage(
          s["stepMm"] | 0.5f,
          s["feedMmMin"] | 100.0f,
          s["retractMm"] | 1.0f));
    }
  }
  if (!ProbeEngine::validateConfig(next, errOut)) {
    return false;
  }
  probeConfig = next;
  return true;
}

void saveProbeConfig() {
  JsonDocument doc;
  serializeProbeConfigToDoc(doc);
  String serialized;
  serializeJson(doc, serialized);
  if (probePrefs.begin(kProbePrefsNamespace, false)) {
    probePrefs.putString("cfg", serialized);
    probePrefs.end();
  }
  if (sdMounted) {
    if (!SD_MMC.exists("/esp32-cnc")) SD_MMC.mkdir("/esp32-cnc");
    File f = SD_MMC.open(kProbeConfigPath, FILE_WRITE);
    if (f) {
      f.print(serialized);
      f.close();
    }
  }
}

void loadProbeConfig() {
  String raw;
  if (probePrefs.begin(kProbePrefsNamespace, true)) {
    raw = probePrefs.getString("cfg", "");
    probePrefs.end();
  }
  if (raw.length() == 0 && sdMounted && SD_MMC.exists(kProbeConfigPath)) {
    File f = SD_MMC.open(kProbeConfigPath, FILE_READ);
    if (f) {
      raw = f.readString();
      f.close();
    }
  }
  if (raw.length() > 0) {
    JsonDocument doc;
    if (deserializeJson(doc, raw) == DeserializationError::Ok) {
      std::string err;
      if (applyProbeConfigFromDoc(doc, err)) {
        return;
      }
      logSystemEvent("Probe config rejected on load: " + String(err.c_str()));
    }
  }
  probeConfig = ProbeEngine::defaultConfig();
}

void processProbeEngine() {
  if (!probeEngine.isActive()) return;
  const ProbeStepAction act = probeEngine.nextAction();
  if (act.type != ProbeActionType::SendGcode) return;

  String resp;
  bool commOk = true;
  int startIdx = 0;
  while (startIdx < static_cast<int>(act.gcode.size())) {
    const int nl = act.gcode.find('\n', startIdx);
    const std::string line = (nl == std::string::npos)
                                 ? act.gcode.substr(startIdx)
                                 : act.gcode.substr(startIdx, nl - startIdx);
    if (!line.empty()) {
      String cmdResp;
      if (!sendMarlinControlCommand(line.c_str(), cmdResp)) {
        commOk = false;
        resp = cmdResp;
        break;
      }
      resp += cmdResp + "\n";
    }
    if (nl == std::string::npos) break;
    startIdx = nl + 1;
  }

  if (commOk && controllerConfigState.activeType != ControllerType::Grbl) {
    String m400Resp;
    if (!sendMarlinControlCommand("M400", m400Resp)) {
      commOk = false;
    }
  }
  if (commOk) {
    String posResp;
    queryControllerPositionNow(posResp);
    touchPositionStatus();
  }

  pollGpioInputs();
  const bool sensorActive = readProbeSensorActive();
  probeEngine.onStepResult(commOk, sensorActive, marlinPosition.z,
                           machineFrame.machineZ, resp.c_str(), millis());

  if (!probeEngine.isActive()) {
    lastProbeResult = probeEngine.result();
    if (probeRepeatabilityRemaining > 0) {
      if (lastProbeResult.ok) {
        probeRepeatabilitySamples.push_back(lastProbeResult.triggerWorkZ);
        --probeRepeatabilityRemaining;
        if (probeRepeatabilityRemaining > 0) {
          std::string nextErr;
          const bool isGrbl = controllerConfigState.activeType == ControllerType::Grbl;
          if (!probeEngine.start(probeConfig, 'Z', marlinPosition.z, machineFrame.machineZ,
                                 readProbeSensorActive(), activeControllerAdapter().defaultCapabilities().nativeProbe,
                                 isGrbl, millis(), nextErr)) {
            probeRepeatabilityRemaining = 0;
            lastRepeatabilityReport = ProbeEngine::computeRepeatabilityStats(
                probeRepeatabilitySamples, probeConfig.repeatabilityToleranceMm);
            lastRepeatabilityReport.requestedRuns = probeRepeatabilityRequested;
            lastRepeatabilityReport.passed = false;
            lastRepeatabilityReport.errorMessage = nextErr;
          }
        } else {
          lastRepeatabilityReport = ProbeEngine::computeRepeatabilityStats(
              probeRepeatabilitySamples, probeConfig.repeatabilityToleranceMm);
          lastRepeatabilityReport.requestedRuns = probeRepeatabilityRequested;
        }
      } else {
        probeRepeatabilityRemaining = 0;
        lastRepeatabilityReport = ProbeEngine::computeRepeatabilityStats(
            probeRepeatabilitySamples, probeConfig.repeatabilityToleranceMm);
        lastRepeatabilityReport.requestedRuns = probeRepeatabilityRequested;
        lastRepeatabilityReport.passed = false;
        lastRepeatabilityReport.errorMessage = lastProbeResult.errorMessage;
      }
    }
  }
}

String probeStateJson() {
  JsonDocument doc;
  doc["ok"] = true;
  doc["state"] = ProbeEngine::stateToString(probeEngine.state());
  doc["sensorActive"] = readProbeSensorActive();
  doc["resolvedPin"] = resolveProbeInputPin();
  JsonObject cfgObj = doc["config"].to<JsonObject>();
  cfgObj["mode"] = ProbeEngine::modeToString(probeConfig.mode);
  cfgObj["signalSource"] = ProbeEngine::signalSourceToString(probeConfig.signalSource);
  cfgObj["customInputPin"] = probeConfig.customInputPin;
  cfgObj["hybridOutputPin"] = probeConfig.hybridOutputPin;
  cfgObj["hybridOutputActiveLow"] = probeConfig.hybridOutputActiveLow;
  cfgObj["probeFeedMmMin"] = probeConfig.probeFeedMmMin;
  cfgObj["retractFeedMmMin"] = probeConfig.retractFeedMmMin;
  cfgObj["maxTravelMm"] = probeConfig.maxTravelMm;
  cfgObj["retractMm"] = probeConfig.retractMm;
  cfgObj["releaseRetractMm"] = probeConfig.releaseRetractMm;
  cfgObj["repeatabilityToleranceMm"] = probeConfig.repeatabilityToleranceMm;
  JsonArray stages = cfgObj["stages"].to<JsonArray>();
  for (const auto &st : probeConfig.stages) {
    JsonObject s = stages.add<JsonObject>();
    s["stepMm"] = st.stepMm;
    s["feedMmMin"] = st.feedMmMin;
    s["retractMm"] = st.retractMm;
  }

  if (lastProbeResult.valid) {
    JsonObject lr = doc["lastResult"].to<JsonObject>();
    lr["ok"] = lastProbeResult.ok;
    lr["mode"] = ProbeEngine::modeToString(lastProbeResult.mode);
    lr["axis"] = String(lastProbeResult.axis);
    lr["startWorkZ"] = lastProbeResult.startWorkZ;
    lr["triggerWorkZ"] = lastProbeResult.triggerWorkZ;
    lr["triggerMachineZ"] = lastProbeResult.triggerMachineZ;
    lr["travelUsedMm"] = lastProbeResult.travelUsedMm;
    lr["stagesCompleted"] = lastProbeResult.stagesCompleted;
    lr["errorCode"] = ProbeEngine::errorCodeToString(lastProbeResult.errorCode);
    lr["errorMessage"] = lastProbeResult.errorMessage.c_str();
  }
  if (lastRepeatabilityReport.valid) {
    JsonObject rep = doc["repeatability"].to<JsonObject>();
    rep["passed"] = lastRepeatabilityReport.passed;
    rep["requestedRuns"] = lastRepeatabilityReport.requestedRuns;
    rep["completedRuns"] = lastRepeatabilityReport.completedRuns;
    rep["minMm"] = lastRepeatabilityReport.minMm;
    rep["maxMm"] = lastRepeatabilityReport.maxMm;
    rep["meanMm"] = lastRepeatabilityReport.meanMm;
    rep["spreadMm"] = lastRepeatabilityReport.spreadMm;
    rep["stdDevMm"] = lastRepeatabilityReport.stdDevMm;
    rep["toleranceMm"] = lastRepeatabilityReport.toleranceMm;
    if (!lastRepeatabilityReport.errorMessage.empty()) {
      rep["errorMessage"] = lastRepeatabilityReport.errorMessage.c_str();
    }
  }
  String out;
  serializeJson(doc, out);
  return out;
}

void handleProbeGet() {
  server.send(200, "application/json", probeStateJson());
}

void handleProbeConfigPost() {
  if (!server.hasArg("plain")) {
    sendJsonError(400, "missing JSON body");
    return;
  }
  JsonDocument doc;
  if (deserializeJson(doc, server.arg("plain")) != DeserializationError::Ok) {
    sendJsonError(400, "invalid JSON");
    return;
  }
  std::string err;
  if (!applyProbeConfigFromDoc(doc, err)) {
    sendJsonError(400, String(err.c_str()));
    return;
  }
  saveProbeConfig();
  server.send(200, "application/json", probeStateJson());
}

void handleProbeRunPost() {
  if (operatorStopLatchBlocksMotion() || machineFrameControlBusy() || probeEngine.isActive()) {
    sendJsonError(409, "probing requires idle controller transport");
    return;
  }
  if ((probeConfig.mode == ProbeMode::External || probeConfig.mode == ProbeMode::Hybrid) &&
      resolveProbeInputPin() < 0) {
    sendJsonError(400, "External/Hybrid probe requires a configured GPIO input pin");
    return;
  }
  std::string err;
  const bool isGrbl = controllerConfigState.activeType == ControllerType::Grbl;
  if (!probeEngine.start(probeConfig, 'Z', marlinPosition.z, machineFrame.machineZ,
                         readProbeSensorActive(), activeControllerAdapter().defaultCapabilities().nativeProbe,
                         isGrbl, millis(), err)) {
    lastProbeResult = probeEngine.result();
    sendJsonError(409, String(err.c_str()));
    return;
  }
  server.send(202, "application/json", probeStateJson());
}

void handleProbeAbortPost() {
  abortActiveProbe("Aborted by user");
  server.send(200, "application/json", probeStateJson());
}

void handleProbeRepeatabilityPost() {
  if (operatorStopLatchBlocksMotion() || machineFrameControlBusy() || probeEngine.isActive()) {
    sendJsonError(409, "repeatability test requires idle controller transport");
    return;
  }
  uint8_t runs = 3;
  if (server.hasArg("plain")) {
    JsonDocument doc;
    if (deserializeJson(doc, server.arg("plain")) == DeserializationError::Ok) {
      runs = static_cast<uint8_t>(doc["runs"] | 3);
    }
  }
  if (runs < 2 || runs > 10) {
    sendJsonError(400, "runs must be between 2 and 10");
    return;
  }
  probeRepeatabilitySamples.clear();
  probeRepeatabilityRequested = runs;
  probeRepeatabilityRemaining = runs;
  std::string err;
  const bool isGrbl = controllerConfigState.activeType == ControllerType::Grbl;
  if (!probeEngine.start(probeConfig, 'Z', marlinPosition.z, machineFrame.machineZ,
                         readProbeSensorActive(), activeControllerAdapter().defaultCapabilities().nativeProbe,
                         isGrbl, millis(), err)) {
    probeRepeatabilityRemaining = 0;
    lastProbeResult = probeEngine.result();
    sendJsonError(409, String(err.c_str()));
    return;
  }
  server.send(202, "application/json", probeStateJson());
}

void handleUpdatePage() {
  String body;
  body += "<header class=\"panel maintenance-header\"><h1>Firmware Update</h1>";
  body += "<p>Current firmware: ";
  body += firmwareVersion;
  body += " (";
  body += buildDate;
  body += " ";
  body += buildTime;
  body += ")</p></header>";
  body += "<section class=\"panel maintenance-panel\">";
  body += "<p class=\"warning\">Do not update while the CNC is moving or cutting.</p>";
  body += "<label for=\"ota-pin\">Operator PIN</label>";
  body += "<input id=\"ota-pin\" type=\"password\" inputmode=\"numeric\" autocomplete=\"current-password\">";
  body += "<button id=\"ota-unlock\" type=\"button\">Unlock OTA for 2 minutes</button>";
  body += "<p id=\"ota-unlock-status\" class=\"form-hint\">OTA upload stays locked until the active operator confirms the PIN.</p>";
  body += "<form method=\"post\" action=\"/api/update\" enctype=\"multipart/form-data\">";
  body += "<input type=\"file\" name=\"firmware\" accept=\".bin\" required>";
  body += "<button type=\"submit\">Upload Firmware</button>";
  body += "</form>";
  body += "<a class=\"maintenance-link\" href=\"/\">Back to pendant</a>";
  body += "<script>document.querySelector('#ota-unlock').addEventListener('click',async()=>{";
  body += "const status=document.querySelector('#ota-unlock-status');";
  body += "const pin=document.querySelector('#ota-pin').value;";
  body += "try{const response=await fetch('/api/operator/ota-unlock',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({pin})});";
  body += "const data=await response.json();if(!response.ok)throw new Error(data.error||'Unlock failed');status.textContent=data.message;}";
  body += "catch(error){status.textContent=error.message;}}</script>";
  body += "</section>";

  server.send(200, "text/html", htmlPage("Firmware Update", body));
}

void handleWifiPage() {
  String body;
  body += "<header class=\"panel maintenance-header\"><h1>WiFi Settings</h1>";
  body += "<p>Mode: ";
  body += activeWifiMode;
  body += " | IP: ";
  body += currentIpAddress();
  body += " | SSID: ";
  body += htmlEscape(activeWifiSsid);
  if (activeWifiMode == "ap+sta") {
    body += " | Setup AP: ";
    body += htmlEscape(kSetupApSsid);
    body += " @ ";
    body += setupApIpAddress();
  }
  body += "</p></header>";
  body += "<section class=\"panel maintenance-panel\">";
  body += "<form method=\"post\" action=\"/api/wifi/save\">";
  body += "<label for=\"ssid\">SSID</label>";
  body += "<input id=\"ssid\" name=\"ssid\" type=\"text\" autocomplete=\"off\" required>";
  body += "<label for=\"pass\">Password</label>";
  body += "<input id=\"pass\" name=\"pass\" type=\"password\" autocomplete=\"current-password\">";
  body += "<button type=\"submit\">Save WiFi</button>";
  body += "</form>";
  body += "<form method=\"post\" action=\"/api/wifi/forget\">";
  body += "<button type=\"submit\" class=\"secondary-button\">Forget Saved WiFi</button>";
  body += "</form>";
  body += "<a class=\"maintenance-link\" href=\"/\">Back to pendant</a>";
  body += "</section>";

  server.send(200, "text/html", htmlPage("WiFi Settings", body));
}

void handleWifiSave() {
  const String ssid = formValue("ssid");
  const String pass = server.hasArg("pass") ? server.arg("pass") : "";

  if (ssid.length() == 0) {
    server.send(400, "text/html",
                htmlPage("WiFi Save Failed", "<section class=\"panel\"><h1>WiFi Save Failed</h1><p>SSID is required.</p><a class=\"maintenance-link\" href=\"/wifi\">Try again</a></section>"));
    return;
  }

  wifiPrefs.begin(kWifiPrefsNamespace, false);
  wifiPrefs.putString(kWifiPrefsSsidKey, ssid);
  wifiPrefs.putString(kWifiPrefsPassKey, pass);
  wifiPrefs.end();

  rebootAtMs = millis() + 1000;
  server.send(200, "text/html",
              htmlPage("WiFi Saved", "<section class=\"panel\"><h1>WiFi Saved</h1><p>Credentials saved. Rebooting...</p></section>"));
}

void handleWifiForget() {
  wifiPrefs.begin(kWifiPrefsNamespace, false);
  wifiPrefs.remove(kWifiPrefsSsidKey);
  wifiPrefs.remove(kWifiPrefsPassKey);
  wifiPrefs.end();

  rebootAtMs = millis() + 1000;
  server.send(200, "text/html",
              htmlPage("WiFi Forgotten", "<section class=\"panel\"><h1>WiFi Forgotten</h1><p>Saved credentials removed. Rebooting into setup AP...</p></section>"));
}

void resetOtaState() {
  otaActive = false;
  otaUploadSeen = false;
  otaUploadOk = false;
  otaError = "";
}

bool prepareForOta() {
  if (jobIsActive()) {
    otaError = "CNC job is marked as running";
    return false;
  }

  otaActive = true;
  sendMarlinSafetyCommand("M5");
  sendMarlinSafetyCommand("M400");
  return true;
}

void handleUpdateComplete() {
  if (!otaUploadSeen) {
    resetOtaState();
    server.send(400, "text/html",
                htmlPage("Update Failed", "<section class=\"panel\"><h1>Update Failed</h1><p>No firmware file was provided.</p><a class=\"maintenance-link\" href=\"/update\">Try again</a></section>"));
    return;
  }

  if (!otaUploadOk) {
    const String message = otaError.length() > 0 ? otaError : Update.errorString();
    resetOtaState();
    String body = "<section class=\"panel\"><h1>Update Failed</h1><p>";
    body += jsonEscape(message);
    body += "</p><a class=\"maintenance-link\" href=\"/update\">Try again</a></section>";
    server.send(500, "text/html", htmlPage("Update Failed", body));
    return;
  }

  otaActive = false;
  rebootAtMs = millis() + 1000;
  server.send(200, "text/html",
              htmlPage("Update Complete", "<section class=\"panel\"><h1>Update Complete</h1><p>Firmware uploaded successfully. Rebooting...</p></section>"));
}

void handleUpdateUpload() {
  HTTPUpload &upload = server.upload();

  if (upload.status == UPLOAD_FILE_START) {
    resetOtaState();
    otaUploadSeen = true;

    if (!operatorOtaUnlocked()) {
      otaError = "OTA is locked. Confirm the operator PIN on the update page.";
      return;
    }
    operatorOtaUnlockedUntilMs = 0;
    if (upload.filename.length() == 0) {
      otaError = "No firmware file was provided.";
      return;
    }

    if (!prepareForOta()) {
      return;
    }

    if (!Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)) {
      otaError = Update.errorString();
      otaActive = false;
      return;
    }
  } else if (upload.status == UPLOAD_FILE_WRITE) {
    if (otaError.length() > 0) {
      return;
    }

    if (Update.write(upload.buf, upload.currentSize) != upload.currentSize) {
      otaError = Update.errorString();
      Update.abort();
      otaActive = false;
    }
  } else if (upload.status == UPLOAD_FILE_END) {
    if (otaError.length() > 0) {
      return;
    }

    if (Update.end(true)) {
      otaUploadOk = true;
    } else {
      otaError = Update.errorString();
      otaActive = false;
    }
  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    otaError = "Firmware upload was aborted.";
    Update.abort();
    otaActive = false;
  }
}

void handleNotFound() {
  logHttpRequest();
  if (server.method() == HTTP_GET && serveSdWwwFile(server.uri())) {
    return;
  }

  server.send(404, "application/json", "{\"ok\":false,\"error\":\"not found\"}");
}

void handleIndex() {
  if (serveSdWwwFile("/index.html")) {
    return;
  }

  if (!serveSpiiffsFile("/index.html")) {
    server.send(500, "text/plain", "index.html not found");
  }
}

void handleFilesPage() {
  if (serveSdWwwFile("/files.html")) {
    return;
  }

  if (!serveSpiiffsFile("/files.html")) {
    server.send(500, "text/plain", "files.html not found");
  }
}

void handleAppJs() {
  if (!serveSdWwwFile("/app.js") && !serveSpiiffsFile("/app.js")) {
    server.send(404, "text/plain", "app.js not found");
  }
}

void handleFilesJs() {
  if (!serveSdWwwFile("/files.js") && !serveSpiiffsFile("/files.js")) {
    server.send(404, "text/plain", "files.js not found");
  }
}

void handleStyleCss() {
  if (!serveSdWwwFile("/style.css") && !serveSpiiffsFile("/style.css")) {
    server.send(404, "text/plain", "style.css not found");
  }
}

void startWifiAp(wifi_mode_t mode = WIFI_AP) {
  WiFi.mode(mode);
  WiFi.softAPsetHostname(deviceIdentity.hostname.c_str());
  WiFi.softAPConfig(IPAddress(192, 168, 4, 1), IPAddress(192, 168, 4, 1),
                    IPAddress(255, 255, 255, 0));
  const bool started = WiFi.softAP(brandConfig.defaultApSsid.c_str(), kSetupApPassword);
  activeWifiMode = mode == WIFI_AP_STA ? "ap+sta" : "ap";
  activeWifiSsid = brandConfig.defaultApSsid;
  logSystemEvent("WiFi AP started=" + String(started ? "true" : "false") + " mode=" + activeWifiMode +
                 " ssid=" + activeWifiSsid + " ip=" + WiFi.softAPIP().toString() +
                 " stations=" + String(WiFi.softAPgetStationNum()));
}

bool tryWifiSta(const String &ssid, const String &pass) {
  configuredStaSsid = ssid;
  configuredStaPass = pass;
  startWifiAp(WIFI_AP_STA);
  WiFi.begin(ssid.c_str(), pass.c_str());
  WiFi.setSleep(false);

  const uint32_t start = millis();
  while (millis() - start < kStaConnectTimeoutMs) {
    if (WiFi.status() == WL_CONNECTED) {
      activeWifiMode = "ap+sta";
      activeWifiSsid = ssid;
      wifiStaReconnectPending = false;
      wifiStaWasConnected = true;
      wifiStaDisconnectedAtMs = 0;
      wifiStaConnectedAtMs = millis();
      wifiApShutdownPending = true;
      logSystemEvent("WiFi STA connected ssid=" + ssid + " ip=" + WiFi.localIP().toString());
      return true;
    }
    delay(250);
  }

  activeWifiMode = "ap+sta";
  activeWifiSsid = kSetupApSsid;
  wifiStaReconnectPending = true;
  wifiApShutdownPending = false;
  lastWifiStaRetryAtMs = millis();
  logSystemEvent("WiFi STA timeout ssid=" + ssid + "; leaving AP+STA active and retrying in background");
  return true;
}

void onWifiEvent(WiFiEvent_t event, WiFiEventInfo_t info) {
  if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
    portENTER_CRITICAL(&wifiEventMux);
    wifiDisconnectEventReason = info.wifi_sta_disconnected.reason;
    wifiDisconnectEventPending = true;
    portEXIT_CRITICAL(&wifiEventMux);
  } else if (event == ARDUINO_EVENT_WIFI_STA_GOT_IP) {
    portENTER_CRITICAL(&wifiEventMux);
    wifiGotIpEventPending = true;
    portEXIT_CRITICAL(&wifiEventMux);
  }
}

void startWifi() {
  WiFi.setHostname(deviceIdentity.hostname.c_str());
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(true);
  if (!wifiEventsRegistered) {
    WiFi.onEvent(onWifiEvent);
    wifiEventsRegistered = true;
  }
  wifiPrefs.begin(kWifiPrefsNamespace, true);
  const String ssid = wifiPrefs.getString(kWifiPrefsSsidKey, "");
  const String pass = wifiPrefs.getString(kWifiPrefsPassKey, "");
  wifiPrefs.end();

  if (ssid.length() > 0 && tryWifiSta(ssid, pass)) {
    return;
  }

  startWifiAp();
  WiFi.setSleep(false);
}

void startMdns() {
  deviceIdentity.mdnsEnabled = MDNS.begin(deviceIdentity.hostname.c_str());
  if (!deviceIdentity.mdnsEnabled) {
    logSystemEvent("mDNS start failed hostname=" + deviceIdentity.hostname);
    return;
  }

  MDNS.addService("http", "tcp", 80);
  MDNS.addService("esp32cnc", "tcp", 80);
  MDNS.addServiceTxt("http", "tcp", "name", deviceIdentity.friendlyName);
  MDNS.addServiceTxt("esp32cnc", "tcp", "id", deviceIdentity.deviceId);
  MDNS.addServiceTxt("esp32cnc", "tcp", "name", deviceIdentity.friendlyName);
  logSystemEvent("mDNS started hostname=" + deviceIdentity.hostname + ".local");
}

// Shared by the manual /api/controller/recover route and the auto-recovery
// scheduler. Returns true when Marlin answered the identity and position
// probes and the controller session is restored; on failure the controller is
// left Unresponsive with lastError describing the failed probe. Worst-case
// duration is bounded by the two probe timeouts.
bool attemptControllerRecoverySequence() {
  if (jobIsActive() || jogIsActive()) {
    return false;
  }

  // Auto-recovery is suppressed while the operator has latched an emergency
  // stop: only the explicit Restart Controller action may attempt recovery.
  if (operatorStopLatch == OperatorStopLatch::EmergencyStopped &&
      !operatorStopLatchRestartRequested) {
    return false;
  }

  invalidateControllerSessionSafetyCapabilities();
  markControllerRecovering();

  drainMarlinInput();
  delay(50);
  drainMarlinInput();

  if (controllerKilledByEmergencyStop) {
    // Best-effort: ask the killed Marlin to reboot. If this build honors
    // post-kill M999 the controller returns; otherwise it stays silent and
    // the operator power-cycles. The M115 probe below verifies either way.
    executeSynchronousCommand("M999", 5000, ControllerCommandClass::RecoveryProbe, false);
    delay(1000);
    drainMarlinInput();
  }

  const MarlinCommandResult m115Res = executeSynchronousCommand("M115", 5000, ControllerCommandClass::RecoveryProbe, false);
  String m115Upper = m115Res.response;
  m115Upper.toUpperCase();

  if (!m115Res.terminalReceived || !m115Res.success || (m115Upper.indexOf("FIRMWARE_NAME") < 0 && m115Upper.indexOf("MARLIN") < 0)) {
    markControllerUnresponsive("M115", "M115 recovery probe failed to return Marlin identity content");
    return false;
  }

  parseMachineProfile(m115Res.response);

  if (m115Upper.indexOf("START") >= 0 || m115Upper.indexOf("RESET") >= 0) {
    invalidateMachineFrame(FrameInvalidationScope::Full, FrameInvalidationReason::ControllerReset);
    stageTelemetryUpdates();
    logJobEvent("Controller reset detected during M115 recovery. Complete machine and work frame invalidated.");
  }

  const MarlinCommandResult m114Res = executeSynchronousCommand("M114", 3000, ControllerCommandClass::RecoveryProbe, false);
  float x = 0, y = 0, z = 0;
  if (!m114Res.terminalReceived || !m114Res.success || !parseAxisFromM114(m114Res.response, 'X', x) ||
      !parseAxisFromM114(m114Res.response, 'Y', y) || !parseAxisFromM114(m114Res.response, 'Z', z)) {
    markControllerUnresponsive("M114", "M114 position probe failed during recovery");
    return false;
  }

  markControllerResponseSuccess();
  controllerCommStatus.lastError = "";
  controllerKilledByEmergencyStop = false;
      return true;
    }

void handleControllerRecover() {
  if (jobIsActive() || jogIsActive()) {
    sendJsonError(409, "Controller recovery cannot be started while a job or jog is active.");
    return;
  }
  if (attemptControllerRecoverySequence()) {
    server.send(200, "application/json", "{\"ok\":true,\"message\":\"Controller communication restored.\",\"controllerState\":\"connected\"}");
  } else {
    sendJsonError(503, controllerCommStatus.lastError.c_str());
  }
}

// Self-healing: while the controller is Unresponsive, periodically re-run the
// recovery probe sequence so a Marlin that starts answering again is picked up
// without a manual Retry press or a reboot. A failed probe leaves the
// controller Unresponsive (the state observer logs each transition); probe
// work blocks loop() for up to ~8 s, so it is skipped whenever a
// safety-relevant flow (stop, job, jog, machine operation) owns the transport.
constexpr uint32_t kControllerAutoRecoveryFirstProbeDelayMs = 3000;
constexpr uint32_t kControllerAutoRecoveryProbeIntervalMs = 5000;
uint32_t controllerAutoRecoveryNextAttemptMs = 0;

void processControllerAutoRecovery() {
  if (controllerCommStatus.state != ControllerCommunicationState::Unresponsive) {
    controllerAutoRecoveryNextAttemptMs = 0;
    return;
  }
  const uint32_t now = millis();
  if (controllerAutoRecoveryNextAttemptMs == 0) {
    controllerAutoRecoveryNextAttemptMs = now + kControllerAutoRecoveryFirstProbeDelayMs;
    return;
  }
  if (now < controllerAutoRecoveryNextAttemptMs) return;
  if (jobIsActive() || jogIsActive() || machineOperationActive() ||
      priorityCommandCount > 0 || jobWaitingForOk) {
    // A stop or safety flow is in flight; probing would delay it. Retry soon.
    controllerAutoRecoveryNextAttemptMs = now + 1000;
    return;
  }
  attemptControllerRecoverySequence();
  controllerAutoRecoveryNextAttemptMs = millis() + kControllerAutoRecoveryProbeIntervalMs;
}

void startHttpServer() {
  logSystemEvent("HTTP setup starting port=80");
  const char *collectedHeaders[] = {"Cookie", "If-None-Match"};
  server.collectHeaders(collectedHeaders, 2);
  httpRoute("/", HTTP_GET, handleIndex);
  httpRoute("/index.html", HTTP_GET, handleIndex);
  httpRoute("/files", HTTP_GET, handleFilesPage);
  httpRoute("/app.js", HTTP_GET, handleAppJs);
  httpRoute("/files.js", HTTP_GET, handleFilesJs);
  httpRoute("/style.css", HTTP_GET, handleStyleCss);
  operatorRoute("/api/stop-latch/release", HTTP_POST, handleStopLatchRelease);
  operatorRoute("/api/controller/recover", HTTP_POST, handleControllerRecover);
  httpRoute("/api/operator/status", HTTP_GET, handleOperatorStatus);
  httpRoute("/api/operator/claim", HTTP_POST, handleOperatorClaim);
  httpRoute("/api/operator/reconnect", HTTP_POST, handleOperatorReconnect);
  httpRoute("/api/operator/heartbeat", HTTP_POST, handleOperatorHeartbeat);
  httpRoute("/api/operator/release", HTTP_POST, handleOperatorRelease);
  httpRoute("/api/operator/pin", HTTP_PUT, handleOperatorPinUpdate);
  operatorRoute("/api/operator/settings", HTTP_PUT, handleOperatorSettingsUpdate);
  httpRoute("/api/operator/ota-unlock", HTTP_POST, handleOperatorOtaUnlock);
  httpRoute("/api/health", HTTP_GET, handleHealth);
  httpRoute("/api/tool-change/settings", HTTP_GET, handleToolChangeSettingsGet);
  operatorRoute("/api/tool-change/settings", HTTP_PUT, handleToolChangeSettingsPut);
  httpRoute("/api/device", HTTP_GET, handleDeviceInfo);
  operatorRoute("/api/device", HTTP_PATCH, handleDeviceUpdate);
  httpRoute("/api/brand", HTTP_GET, handleBrandGet);
  httpRoute("/api/modules", HTTP_GET, handleModulesGet);
  httpRoute("/api/laser", HTTP_GET, handleLaserStatusGet);
  operatorRoute("/api/laser/focus", HTTP_POST, handleLaserFocusPost);
  operatorRoute("/api/laser/test-fire", HTTP_POST, handleLaserTestFirePost);
  operatorRoute("/api/laser/off", HTTP_POST, handleLaserOffPost);
  httpRoute("/api/license", HTTP_GET, handleLicenseGet);
  operatorRoute("/api/license", HTTP_POST, handleLicensePost);
  operatorRoute("/api/license", HTTP_DELETE, handleLicenseDelete);
  operatorRoute("/api/system/restart", HTTP_POST, handleSystemRestart);
  httpRoute("/api/machine/info", HTTP_GET, handleMachineInfo);
  httpRoute("/api/controller", HTTP_GET, handleControllerGet);
  operatorRoute("/api/controller", HTTP_POST, handleControllerPost);
  operatorRoute("/api/controller/detect", HTTP_POST, handleControllerDetect);
  operatorRoute("/api/machine/refresh", HTTP_POST, handleMachineRefresh);
  operatorRoute("/api/machine/apply", HTTP_POST, handleMachineApply);
  operatorRoute("/api/machine/save", HTTP_POST, handleMachineSave);
  httpRoute("/api/machine/frame", HTTP_GET, handleMachineFrame);
  operatorRoute("/api/machine/home", HTTP_POST, handleMachineHome);
  operatorRoute("/api/machine/manual-frame", HTTP_POST, handleManualMachineFrame);
  httpRoute("/api/marlin/log", HTTP_GET, handleMarlinLog);
  operatorRoute("/api/cmd", HTTP_POST, handleCommand);
  httpRoute("/api/ui/status", HTTP_GET, handleUiStatus);
  httpRoute("/api/sd/status", HTTP_GET, handleSdStatus);
  httpRoute("/api/files", HTTP_GET, handleFilesList);
  httpRoute("/api/download", HTTP_GET, handleDownload);
  server.on("/api/upload", HTTP_POST,
            []() { logHttpRequest(); if (!operatorClaimRequiredSetting || requireOperatorControl()) handleUploadComplete(); },
            []() { if (!operatorClaimRequiredSetting || operatorRequestAuthorized()) handleUploadData(); });
  operatorRoute("/api/delete", HTTP_POST, handleDelete);
  operatorRoute("/api/mkdir", HTTP_POST, handleMkdir);
  operatorRoute("/api/rename", HTTP_POST, handleRename);
  operatorRoute("/api/job/start", HTTP_POST, handleJobStart);
  operatorRoute("/api/job/select", HTTP_POST, handleJobSelect);
  httpRoute("/api/job/status", HTTP_GET, handleJobStatus);
  operatorRoute("/api/test-motion/start", HTTP_POST, handleTestMotionStart);
  operatorRoute("/api/recovery/production/start", HTTP_POST, handleProductionResumeStart);
  httpRoute("/api/recovery/checkpoint", HTTP_GET, handleRecoveryCheckpointGet);
  operatorRoute("/api/recovery/checkpoint/acknowledge", HTTP_POST, handleRecoveryCheckpointAcknowledge);
  operatorRoute("/api/recovery/move", HTTP_POST, handleRecoveryMove);
  operatorRoute("/api/job/authorize-start", HTTP_POST, handleJobAuthorizeStart);
  operatorRoute("/api/job/pause", HTTP_POST, handleJobPause);
  operatorRoute("/api/job/resume", HTTP_POST, handleJobResume);
  operatorRoute("/api/job/interrupt-for-manual-motion", HTTP_POST, handlePausedManualInterruption);
  operatorRoute("/api/job/tool-change/complete", HTTP_POST, handleToolChangeComplete);
  operatorRoute("/api/job/stop", HTTP_POST, handleJobStop);
  operatorRoute("/api/job/feed-override", HTTP_POST, handleJobFeedOverride);
  operatorRoute("/api/jog/start", HTTP_POST, handleJogStart);
  operatorRoute("/api/jog/update", HTTP_POST, handleJogUpdate);
  operatorRoute("/api/jog/stop", HTTP_POST, handleJogStop);
  operatorRoute("/api/jog/step", HTTP_POST, handleJogStep);
  operatorRoute("/api/jog/goto", HTTP_POST, handleJogGoto);
  operatorRoute("/api/jog/restore-z", HTTP_POST, handleJogRestoreZ);
  httpRoute("/api/jog/status", HTTP_GET, handleJogStatus);
  operatorRoute("/api/work-zero/goto", HTTP_POST, handleGoToWorkZero);
  operatorRoute("/api/work-zero/set", HTTP_POST, handleSetWorkZero);
  operatorRoute("/api/work-zero/set-z", HTTP_POST, handleSetZZero);
  operatorRoute("/api/work-zero/touch-plate", HTTP_POST, handleTouchPlateZZero);
  operatorRoute("/api/work-zero/restore", HTTP_POST, handleRestoreWorkZero);
  httpRoute("/api/wcs", HTTP_GET, handleWcsGet);
  operatorRoute("/api/wcs/select", HTTP_POST, handleWcsSelect);
  operatorRoute("/api/work-zero/set-coordinate", HTTP_POST, handleSetWorkCoordinate);
  httpRoute("/api/work-areas", HTTP_GET, handleWorkAreasList);
  operatorRoute("/api/work-areas", HTTP_POST, handleWorkAreasSave);
  operatorRoute("/api/work-areas", HTTP_DELETE, handleWorkAreasDelete);
  operatorRoute("/api/work-areas/activate", HTTP_POST, handleWorkAreasActivate);
  httpRoute("/api/gpio", HTTP_GET, handleGpioGet);
  operatorRoute("/api/gpio/config", HTTP_POST, handleGpioConfigPost);
  operatorRoute("/api/gpio/test", HTTP_POST, handleGpioTestPost);
  operatorRoute("/api/gpio/safe", HTTP_POST, handleGpioSafePost);
  httpRoute("/api/probe", HTTP_GET, handleProbeGet);
  operatorRoute("/api/probe/config", HTTP_POST, handleProbeConfigPost);
  operatorRoute("/api/probe/run", HTTP_POST, handleProbeRunPost);
  operatorRoute("/api/probe/abort", HTTP_POST, handleProbeAbortPost);
  operatorRoute("/api/probe/repeatability", HTTP_POST, handleProbeRepeatabilityPost);
  httpRoute("/update", HTTP_GET, handleUpdatePage);
  server.on("/api/update", HTTP_POST,
            []() { logHttpRequest(); if (!operatorClaimRequiredSetting || requireOperatorControl()) handleUpdateComplete(); },
            // Deliberately NOT opened in open mode: handleUpdateUpload enforces
            // operatorOtaUnlocked() (claim + PIN) internally, in both modes.
            []() { if (operatorRequestAuthorized()) handleUpdateUpload(); });
  httpRoute("/wifi", HTTP_GET, handleWifiPage);
  operatorRoute("/api/wifi/save", HTTP_POST, handleWifiSave);
  operatorRoute("/api/wifi/forget", HTTP_POST, handleWifiForget);
  server.onNotFound(handleNotFound);
  server.begin();
  logSystemEvent("HTTP server started port=80 apIp=" + WiFi.softAPIP().toString() +
                 " staIp=" + WiFi.localIP().toString());

  logSystemEvent("[CHECKPOINT] Telemetry mutex creation starting");
  telemetryStateMutex = xSemaphoreCreateMutex();
  logRingMutex = xSemaphoreCreateMutex();
  wsCommandLedgerMutex = xSemaphoreCreateMutex();
  logSystemEvent("[CHECKPOINT] Telemetry mutex creation complete");

  logSystemEvent("[CHECKPOINT] Queue creation starting");
  motionEventQueue = xQueueCreate(16, sizeof(MotionTelemetryEvent));
  moveEventQueue = xQueueCreate(16, sizeof(MoveTelemetryEvent));
  logEventQueue = xQueueCreate(32, sizeof(LogTelemetryEvent));
  wsCommandQueue = xQueueCreate(kWsCommandQueueCapacity, sizeof(WsCommandEntry));
  wsCommandResponseQueue = xQueueCreate(kWsCommandResponseQueueCapacity, sizeof(WsCommandResponseEntry));
  logSystemEvent("[CHECKPOINT] Queue creation complete");

  if (telemetryStateMutex == nullptr || logRingMutex == nullptr || wsCommandLedgerMutex == nullptr ||
      motionEventQueue == nullptr || logEventQueue == nullptr ||
      wsCommandQueue == nullptr || wsCommandResponseQueue == nullptr || moveEventQueue == nullptr) {
    logSystemEvent("[CHECKPOINT] Telemetry initialization failed: allocation error");
    logSystemEvent("Telemetry initialization failed: allocation error");
    if (telemetryStateMutex) { vSemaphoreDelete(telemetryStateMutex); telemetryStateMutex = nullptr; }
    if (logRingMutex) { vSemaphoreDelete(logRingMutex); logRingMutex = nullptr; }
    if (wsCommandLedgerMutex) { vSemaphoreDelete(wsCommandLedgerMutex); wsCommandLedgerMutex = nullptr; }
    if (motionEventQueue) { vQueueDelete(motionEventQueue); motionEventQueue = nullptr; }
    if (moveEventQueue) { vQueueDelete(moveEventQueue); moveEventQueue = nullptr; }
    if (logEventQueue) { vQueueDelete(logEventQueue); logEventQueue = nullptr; }
    if (wsCommandQueue) { vQueueDelete(wsCommandQueue); wsCommandQueue = nullptr; }
    if (wsCommandResponseQueue) { vQueueDelete(wsCommandResponseQueue); wsCommandResponseQueue = nullptr; }
    setTelemetryStarted(false);
    return;
  }

  initializeStagedState();

  logSystemEvent("[CHECKPOINT] Task creation starting");
  BaseType_t taskRes = xTaskCreatePinnedToCore(telemetryNetworkTask, "ws-telemetry", 12288, nullptr, 1, &telemetryTaskHandle, 0);
  logSystemEvent("[CHECKPOINT] Task creation complete res=" + String((int)taskRes));
  if (taskRes != pdPASS) {
    logSystemEvent("[CHECKPOINT] Telemetry initialization failed: task creation error");
    logSystemEvent("Telemetry initialization failed: task creation error");
    telemetryTaskHandle = nullptr;
    vSemaphoreDelete(telemetryStateMutex); telemetryStateMutex = nullptr;
    vSemaphoreDelete(logRingMutex); logRingMutex = nullptr;
    vSemaphoreDelete(wsCommandLedgerMutex); wsCommandLedgerMutex = nullptr;
    vQueueDelete(motionEventQueue); motionEventQueue = nullptr;
    vQueueDelete(moveEventQueue); moveEventQueue = nullptr;
    vQueueDelete(logEventQueue); logEventQueue = nullptr;
    vQueueDelete(wsCommandQueue); wsCommandQueue = nullptr;
    vQueueDelete(wsCommandResponseQueue); wsCommandResponseQueue = nullptr;
    setTelemetryStarted(false);
    return;
  }

  logSystemEvent("Telemetry started port=81 queue=ready task=ready");
}
} // namespace

void setup() {
  loadControllerConfig();
  Serial.begin(controllerConfigState.activeBaudrate, SERIAL_8N1, kMarlinRxPin, kMarlinTxPin);
  // Persist controller health transitions (unresponsive / recovering /
  // restored) to the SD system log; routine Waiting round-trips stay silent.
  controllerCommManager.onStateChange =
      [](ControllerCommunicationState from, ControllerCommunicationState to, const std::string &reason) {
        logSystemEvent(String("Controller state ") + controllerCommunicationStateToString(from) + " -> " +
                       controllerCommunicationStateToString(to) + ": " + reason.c_str());
      };
  char bootSession[24];
  snprintf(bootSession, sizeof(bootSession), "%08lX-%08lX",
           static_cast<unsigned long>(esp_random()), static_cast<unsigned long>(esp_random()));
  bootSessionId = bootSession;
  loadMachineProfile();
  loadToolChangeSettings();

  bool sdFirmwareUpdated = false;
  if (checkForSdRescueUpdate()) {
    sdFirmwareUpdated = performSdRescueUpdate();
  } else if (checkForRootFirmwareUpdate()) {
    sdFirmwareUpdated = performRootFirmwareUpdate();
  }
  if (sdFirmwareUpdated) {
    logSystemEvent("Firmware update completed; rebooting");
    delay(1000);
    ESP.restart();
  }

  logSystemEvent("BOOT firmware=" + String(firmwareVersion) + " build=" + String(buildDate) + " " +
                 String(buildTime) + " reset=" + resetReasonName(esp_reset_reason()));
  logSystemEvent("Persistent job checkpoint load starting");
  loadPersistentJobCheckpointAtBoot();
  logSystemEvent("Persistent job checkpoint load complete review=" +
                 String(recoveryCheckpointRequiresReview ? "true" : "false"));

  logSystemEvent("SPIFFS mount starting");
  const bool spiffsMounted = SPIFFS.begin(true);
  logSystemEvent("SPIFFS mount complete mounted=" + String(spiffsMounted ? "true" : "false"));
  logSystemEvent("Device identity load starting");
  loadDeviceIdentity();
  loadBrandConfig();
  logSystemEvent("Device identity load complete hostname=" + deviceIdentity.hostname +
                 " source=" + deviceIdentity.source);
  loadLicenseState();
  logSystemEvent("License load complete valid=" + String(licenseState.valid ? "true" : "false") +
                 " tier=" + licenseState.tier);
  loadOperatorSettings();
  loadGpioConfig();
  loadProbeConfig();
  registerProModules(cncModuleRegistry);
  cncModuleRegistry.dispatchSetup();
  const bool operatorSecurityConfigured = operatorPinHash.length() > 0;
  logSystemEvent("Operator settings loaded configured=" +
                 String(operatorSecurityConfigured ? "true" : "false"));
  logSystemEvent("WiFi setup starting");
  startWifi();
  logSystemEvent("WiFi setup complete mode=" + activeWifiMode + " ssid=" + activeWifiSsid +
                 " apIp=" + WiFi.softAPIP().toString() + " staIp=" + WiFi.localIP().toString());
  logSystemEvent("mDNS setup starting");
  startMdns();
  logSystemEvent("HTTP setup dispatching");
  startHttpServer();
  logSystemEvent("Bluetooth setup starting");
  logSystemEvent("[CHECKPOINT] Bluetooth setup start");
  startBluetoothAdvertisement();
  logSystemEvent("[CHECKPOINT] Bluetooth setup completion");
  logSystemEvent("BOOT complete bluetooth=" + String(deviceIdentity.bluetoothStarted ? "started" : "stopped"));
}

void flushWsConnectionLog() {
  if (wsConnectLogPending) {
    wsConnectLogPending = false;
    logSystemEvent("ws client connected");
  }
  if (wsHandshakeLogPending) {
    wsHandshakeLogPending = false;
    logSystemEvent("ws handshake synchronized");
  }
  if (wsDisconnectLogPending) {
    wsDisconnectLogPending = false;
    logSystemEvent(wsDisconnectDetail);
  }
}

void processWifiStaReconnect() {
  const uint32_t now = millis();

  bool disconnectEv = false;
  uint8_t disconnectReason = 0;
  bool gotIpEv = false;
  portENTER_CRITICAL(&wifiEventMux);
  if (wifiDisconnectEventPending) {
    disconnectEv = true;
    disconnectReason = wifiDisconnectEventReason;
    wifiDisconnectEventPending = false;
  }
  if (wifiGotIpEventPending) {
    gotIpEv = true;
    wifiGotIpEventPending = false;
  }
  portEXIT_CRITICAL(&wifiEventMux);

  if (disconnectEv) {
    wifiSystemSliceDirty = true;
    if (wifiStaWasConnected && wifiStaDisconnectedAtMs == 0) {
      wifiStaDisconnectedAtMs = now;
      lastWifiStaRetryAtMs = now;
    }
    logSystemEvent("WiFi STA disconnected reason=" + String(disconnectReason) +
                   " heap=" + String(ESP.getFreeHeap()));
  }

  if (gotIpEv) {
    WiFi.setSleep(false);
    const bool recovered = wifiStaWasConnected && wifiStaDisconnectedAtMs != 0;
    wifiStaWasConnected = true;
    wifiStaDisconnectedAtMs = 0;
    wifiStaReconnectPending = false;
    wifiStaConnectedAtMs = now;
    if (configuredStaSsid.length() > 0) {
      activeWifiSsid = configuredStaSsid;
    }
    if (activeWifiMode == "ap+sta") {
      wifiApShutdownPending = true;
    }
    wifiSystemSliceDirty = true;
    if (recovered) {
      MDNS.end();
      startMdns();
      logSystemEvent("WiFi STA reconnected ssid=" + configuredStaSsid +
                     " ip=" + WiFi.localIP().toString() +
                     " heap=" + String(ESP.getFreeHeap()));
      stageTelemetryUpdates();
    }
  }

  // Runtime STA drop recovery (asynchronous WiFi.reconnect() is safe during active jobs/jogs;
  // AP fallback is deferred until idle so radio mode switching never stalls motion streaming).
  if (configuredStaSsid.length() > 0 && activeWifiMode == "sta") {
    if (WiFi.status() != WL_CONNECTED) {
      if (wifiStaDisconnectedAtMs == 0) {
        wifiStaDisconnectedAtMs = now;
        lastWifiStaRetryAtMs = now;
      }
      if (now - lastWifiStaRetryAtMs >= 15000) {
        lastWifiStaRetryAtMs = now;
        logSystemEvent("WiFi STA reconnect retry ssid=" + configuredStaSsid +
                       " heap=" + String(ESP.getFreeHeap()));
        WiFi.reconnect();
      }
      if (!jobIsActive() && !jogIsActive() && (now - wifiStaDisconnectedAtMs >= 45000)) {
        startWifiAp(WIFI_AP_STA);
        WiFi.setSleep(false);
        activeWifiMode = "ap+sta";
        wifiStaReconnectPending = true;
        wifiApShutdownPending = false;
        lastWifiStaRetryAtMs = now;
        wifiSystemSliceDirty = true;
        logSystemEvent("WiFi AP re-enabled after prolonged STA disconnect");
        stageTelemetryUpdates();
      }
      return;
    } else if (wifiStaDisconnectedAtMs != 0) {
      wifiStaDisconnectedAtMs = 0;
      wifiStaWasConnected = true;
      MDNS.end();
      startMdns();
      wifiSystemSliceDirty = true;
      logSystemEvent("WiFi STA reconnected ssid=" + configuredStaSsid +
                     " ip=" + WiFi.localIP().toString() +
                     " heap=" + String(ESP.getFreeHeap()));
      stageTelemetryUpdates();
    }
  }

  if (jobIsActive() || jogIsActive()) {
    return;
  }

  if (wifiStaReconnectPending) {
    if (WiFi.status() == WL_CONNECTED) {
      WiFi.setSleep(false);
      wifiStaReconnectPending = false;
      wifiStaWasConnected = true;
      wifiStaDisconnectedAtMs = 0;
      activeWifiMode = "ap+sta";
      activeWifiSsid = configuredStaSsid;
      wifiStaConnectedAtMs = now;
      wifiApShutdownPending = true;
      wifiSystemSliceDirty = true;
      MDNS.end();
      startMdns();
      logSystemEvent("WiFi STA connected in background ssid=" + configuredStaSsid + " ip=" + WiFi.localIP().toString());
      stageTelemetryUpdates();
      return;
    }
    if (now - lastWifiStaRetryAtMs >= 20000) {
      lastWifiStaRetryAtMs = now;
      logSystemEvent("WiFi STA background retry ssid=" + configuredStaSsid);
      WiFi.begin(configuredStaSsid.c_str(), configuredStaPass.c_str());
      WiFi.setSleep(false);
    }
    return;
  }

  if (wifiApShutdownPending) {
    const uint32_t elapsed = now - wifiStaConnectedAtMs;
    const uint8_t stations = WiFi.softAPgetStationNum();
    if (elapsed >= 12000 || (stations == 0 && elapsed >= 3000)) {
      wifiApShutdownPending = false;
      WiFi.softAPdisconnect(true);
      WiFi.mode(WIFI_STA);
      WiFi.setSleep(false);
      activeWifiMode = "sta";
      wifiSystemSliceDirty = true;
      logSystemEvent("WiFi AP stopped after STA connection ssid=" + activeWifiSsid + " ip=" + WiFi.localIP().toString());
      stageTelemetryUpdates();
    }
  }
}

void loop() {
  server.handleClient();
  pollGpioInputs();
  processProbeEngine();
  processWsCommandQueue();
  processMachineOperation();
  stageTelemetryUpdates();
  processWifiStaReconnect();
  processMachineDiscovery();
  processControllerAutoRecovery();
  processJobRunner();
  processPersistentJobCheckpoint();
  processJogRunner();
  processMarlinAutoreportControl();
  processIdleMarlinAutoreport();
  flushWsConnectionLog();
  processLaserBeamSafety();
  cncModuleRegistry.dispatchLoop(millis());

  if (rebootAtMs > 0 && millis() >= rebootAtMs) {
    logSystemEvent("Scheduled reboot executing");
    ESP.restart();
  }
}
