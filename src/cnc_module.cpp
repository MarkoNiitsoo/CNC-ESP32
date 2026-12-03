#include "cnc_module.h"

#include <cstring>

const char* const kProAtomicFeatures[12] = {
    "cam-designer",
    "bit-catalog",
    "helper-scripts",
    "cut-simulator",
    "tool-setter",
    "tool-library",
    "semi-auto-m6",
    "tool-power",
    "laser",
    "aux-devices",
    "tool-id",
    "macros",
};

namespace {

const char* const kCamSuiteFeatures[] = {
    "cam-designer",
    "bit-catalog",
    "helper-scripts",
    "cut-simulator",
};

const char* const kToolProFeatures[] = {
    "tool-setter",
    "tool-library",
    "semi-auto-m6",
    "tool-power",
    "laser",
};

const char* const kAutomationProFeatures[] = {
    "aux-devices",
    "tool-id",
    "macros",
};

}  // namespace

const ProBundleDef kProBundles[3] = {
    {"cam-suite", kCamSuiteFeatures, sizeof(kCamSuiteFeatures) / sizeof(kCamSuiteFeatures[0])},
    {"tool-pro", kToolProFeatures, sizeof(kToolProFeatures) / sizeof(kToolProFeatures[0])},
    {"automation-pro", kAutomationProFeatures, sizeof(kAutomationProFeatures) / sizeof(kAutomationProFeatures[0])},
};

bool cncFeatureBelongsToToken(const char* featureId, const char* grantedToken) {
  if (!featureId || featureId[0] == '\0') return true;
  if (!grantedToken || grantedToken[0] == '\0') return false;
  if (std::strcmp(grantedToken, "pro") == 0) return true;
  if (std::strcmp(grantedToken, featureId) == 0) return true;
  for (size_t i = 0; i < kProBundleCount; ++i) {
    if (std::strcmp(grantedToken, kProBundles[i].bundleId) == 0) {
      for (size_t j = 0; j < kProBundles[i].count; ++j) {
        if (std::strcmp(kProBundles[i].features[j], featureId) == 0) {
          return true;
        }
      }
      return false;
    }
  }
  return false;
}

bool cncLicenseFeaturesJsonGrants(const char* featuresJson, bool licenseValid, const char* requiredFeature) {
  if (!requiredFeature || requiredFeature[0] == '\0') return true;
  if (!licenseValid || !featuresJson || featuresJson[0] == '\0') return false;

  const char* p = featuresJson;
  while (*p != '\0') {
    if (*p == '"') {
      ++p;
      const char* start = p;
      while (*p != '\0' && *p != '"') {
        if (*p == '\\' && *(p + 1) != '\0') p += 2;
        else ++p;
      }
      if (*p == '"') {
        std::string token(start, static_cast<size_t>(p - start));
        if (cncFeatureBelongsToToken(requiredFeature, token.c_str())) {
          return true;
        }
        ++p;
      }
    } else {
      ++p;
    }
  }
  return false;
}

bool CncModuleRegistry::registerModule(ICncModule* mod) {
  if (!mod || !mod->id() || mod->id()[0] == '\0') return false;
  if (count_ >= kMaxModules) return false;
  if (find(mod->id()) != nullptr) return false;
  modules_[count_++] = mod;
  return true;
}

ICncModule* CncModuleRegistry::find(const char* id) const {
  if (!id || id[0] == '\0') return nullptr;
  for (size_t i = 0; i < count_; ++i) {
    if (modules_[i] && std::strcmp(modules_[i]->id(), id) == 0) {
      return modules_[i];
    }
  }
  return nullptr;
}

void CncModuleRegistry::dispatchSetup() {
  for (size_t i = 0; i < count_; ++i) {
    if (modules_[i]) modules_[i]->onSetup();
  }
}

void CncModuleRegistry::dispatchLoop(uint32_t nowMs) {
  for (size_t i = 0; i < count_; ++i) {
    if (modules_[i]) modules_[i]->onLoop(nowMs);
  }
}

void CncModuleRegistry::dispatchBeforeToolChange() {
  for (size_t i = 0; i < count_; ++i) {
    if (modules_[i]) modules_[i]->onBeforeToolChange();
  }
}

bool CncModuleRegistry::dispatchBeforeToolPowerOn(std::string& reasonOut) {
  for (size_t i = 0; i < count_; ++i) {
    if (modules_[i] && !modules_[i]->onBeforeToolPowerOn(reasonOut)) {
      return false;
    }
  }
  return true;
}

void CncModuleRegistry::dispatchGcodeLine(const char* line) {
  for (size_t i = 0; i < count_; ++i) {
    if (modules_[i]) modules_[i]->onGcodeLine(line);
  }
}

void CncModuleRegistry::dispatchJobError() {
  for (size_t i = 0; i < count_; ++i) {
    if (modules_[i]) modules_[i]->onJobError();
  }
}

#if defined(__GNUC__) || defined(__clang__)
__attribute__((weak))
#endif
void registerProModules(CncModuleRegistry& /*registry*/) {}
