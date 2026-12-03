#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

// Canonical list of the 12 atomic Pro feature IDs.
extern const char* const kProAtomicFeatures[12];
constexpr size_t kProAtomicFeatureCount = 12;

struct ProBundleDef {
  const char* bundleId;
  const char* const* features;
  size_t count;
};

// Bundle aliases ("pro" expands to all 12 atomic features; others expand to subsets).
extern const ProBundleDef kProBundles[3];
constexpr size_t kProBundleCount = 3;

// Returns true if `featureId` is granted by `grantedToken` (exact match, "pro", or bundle).
bool cncFeatureBelongsToToken(const char* featureId, const char* grantedToken);

// Parses a JSON string array such as `["tool-pro","macros"]` without ArduinoJson
// and returns true if `requiredFeature` is nullptr/empty (Core) or granted when `licenseValid` is true.
bool cncLicenseFeaturesJsonGrants(const char* featuresJson, bool licenseValid, const char* requiredFeature);

// Parses C `__DATE__` ("Mmm dd yyyy") into YYYYMMDD integer (returns 0 on invalid input).
uint32_t cncParseBuildDateYmd(const char* dateStr);

// Returns true when `updatesUntilYmd == 0` (unlimited), `firmwareBuildYmd == 0`, or `firmwareBuildYmd <= updatesUntilYmd`.
bool cncLicenseUpdateWindowAllows(uint32_t updatesUntilYmd, uint32_t firmwareBuildYmd);

// Pure C++11 lifecycle contract for Core/Pro extension modules.
class ICncModule {
 public:
  virtual ~ICncModule() = default;
  virtual const char* id() const = 0;
  virtual const char* requiredFeature() const { return nullptr; }
  virtual void onSetup() {}
  virtual void onLoop(uint32_t /*nowMs*/) {}
  virtual void onBeforeToolChange() {}
  virtual bool onBeforeToolPowerOn(std::string& /*reasonOut*/) { return true; }
  virtual void onGcodeLine(const char* /*line*/) {}
  virtual void onJobError() {}
};

class CncModuleRegistry {
 public:
  static constexpr size_t kMaxModules = 16;

  CncModuleRegistry() = default;

  bool registerModule(ICncModule* mod);
  size_t count() const { return count_; }
  ICncModule* at(size_t idx) const { return (idx < count_) ? modules_[idx] : nullptr; }
  ICncModule* find(const char* id) const;

  void dispatchSetup();
  void dispatchLoop(uint32_t nowMs);
  void dispatchBeforeToolChange();
  bool dispatchBeforeToolPowerOn(std::string& reasonOut);
  void dispatchGcodeLine(const char* line);
  void dispatchJobError();

 private:
  ICncModule* modules_[kMaxModules] = {nullptr};
  size_t count_ = 0;
};

// Weak hook implemented as a no-op in Core; overridden by esp32cnc-pro at link time.
void registerProModules(CncModuleRegistry& registry);
