#include <unity.h>

#include "../../src/cnc_module.cpp"

namespace {

class DummyProModule : public ICncModule {
 public:
  DummyProModule(const char* modId, const char* feature, bool allowPower = true)
      : id_(modId), feature_(feature), allowPower_(allowPower) {}

  const char* id() const override { return id_; }
  const char* requiredFeature() const override { return feature_; }
  void onSetup() override { setupCalls++; }
  void onLoop(uint32_t nowMs) override { lastLoopMs = nowMs; }
  void onBeforeToolChange() override { toolChangeCalls++; }
  bool onBeforeToolPowerOn(std::string& reasonOut) override {
    if (!allowPower_) {
      reasonOut = "Blocked by dummy module";
      return false;
    }
    return true;
  }
  void onGcodeLine(const char* line) override { lastLine = line ? line : ""; }
  void onJobError() override { errorCalls++; }

  int setupCalls = 0;
  uint32_t lastLoopMs = 0;
  int toolChangeCalls = 0;
  int errorCalls = 0;
  std::string lastLine;

 private:
  const char* id_;
  const char* feature_;
  bool allowPower_;
};

}  // namespace

void setUp() {}
void tearDown() {}

void test_feature_tokens_and_bundle_expansion() {
  // Core (nullptr / empty) is always granted even without a license
  TEST_ASSERT_TRUE(cncLicenseFeaturesJsonGrants("[]", false, nullptr));
  TEST_ASSERT_TRUE(cncLicenseFeaturesJsonGrants("[]", false, ""));

  // Invalid license blocks Pro features
  TEST_ASSERT_FALSE(cncLicenseFeaturesJsonGrants("[\"pro\"]", false, "laser"));

  // "pro" wildcard grants every atomic feature
  for (size_t i = 0; i < kProAtomicFeatureCount; ++i) {
    TEST_ASSERT_TRUE(cncLicenseFeaturesJsonGrants("[\"pro\"]", true, kProAtomicFeatures[i]));
  }

  // Atomic feature grants only itself
  TEST_ASSERT_TRUE(cncLicenseFeaturesJsonGrants("[\"laser\"]", true, "laser"));
  TEST_ASSERT_FALSE(cncLicenseFeaturesJsonGrants("[\"laser\"]", true, "macros"));

  // Bundle aliases expand accurately
  TEST_ASSERT_TRUE(cncLicenseFeaturesJsonGrants("[\"cam-suite\"]", true, "cam-designer"));
  TEST_ASSERT_TRUE(cncLicenseFeaturesJsonGrants("[\"cam-suite\"]", true, "cut-simulator"));
  TEST_ASSERT_FALSE(cncLicenseFeaturesJsonGrants("[\"cam-suite\"]", true, "laser"));

  TEST_ASSERT_TRUE(cncLicenseFeaturesJsonGrants("[\"tool-pro\"]", true, "tool-setter"));
  TEST_ASSERT_TRUE(cncLicenseFeaturesJsonGrants("[\"tool-pro\"]", true, "laser"));
  TEST_ASSERT_FALSE(cncLicenseFeaturesJsonGrants("[\"tool-pro\"]", true, "aux-devices"));

  TEST_ASSERT_TRUE(cncLicenseFeaturesJsonGrants("[\"automation-pro\"]", true, "aux-devices"));
  TEST_ASSERT_TRUE(cncLicenseFeaturesJsonGrants("[\"automation-pro\"]", true, "tool-id"));
  TEST_ASSERT_TRUE(cncLicenseFeaturesJsonGrants("[\"automation-pro\"]", true, "macros"));
  TEST_ASSERT_FALSE(cncLicenseFeaturesJsonGrants("[\"automation-pro\"]", true, "tool-power"));
}

void test_module_registry_and_lifecycle_dispatch() {
  CncModuleRegistry reg;
  DummyProModule modA("laser", "laser", true);
  DummyProModule modB("tool-id", "tool-id", false);
  DummyProModule dupA("laser", "laser", true);

  TEST_ASSERT_TRUE(reg.registerModule(&modA));
  TEST_ASSERT_TRUE(reg.registerModule(&modB));
  TEST_ASSERT_FALSE(reg.registerModule(&dupA));
  TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(reg.count()));
  TEST_ASSERT_EQUAL_PTR(&modA, reg.find("laser"));
  TEST_ASSERT_NULL(reg.find("nonexistent"));

  reg.dispatchSetup();
  reg.dispatchLoop(1234);
  reg.dispatchBeforeToolChange();
  reg.dispatchGcodeLine("M7");
  reg.dispatchJobError();

  TEST_ASSERT_EQUAL_INT(1, modA.setupCalls);
  TEST_ASSERT_EQUAL_UINT32(1234, modA.lastLoopMs);
  TEST_ASSERT_EQUAL_INT(1, modA.toolChangeCalls);
  TEST_ASSERT_EQUAL_STRING("M7", modA.lastLine.c_str());
  TEST_ASSERT_EQUAL_INT(1, modB.errorCalls);

  std::string reason;
  TEST_ASSERT_FALSE(reg.dispatchBeforeToolPowerOn(reason));
  TEST_ASSERT_EQUAL_STRING("Blocked by dummy module", reason.c_str());

  // Default weak hook compiles & runs cleanly
  registerProModules(reg);
}

void test_build_date_and_update_window() {
  TEST_ASSERT_EQUAL_UINT32(20261203, cncParseBuildDateYmd("Dec  3 2026"));
  TEST_ASSERT_EQUAL_UINT32(20270115, cncParseBuildDateYmd("Jan 15 2027"));
  TEST_ASSERT_EQUAL_UINT32(0, cncParseBuildDateYmd("bad"));
  TEST_ASSERT_TRUE(cncLicenseUpdateWindowAllows(0, 20271231));
  TEST_ASSERT_TRUE(cncLicenseUpdateWindowAllows(20271203, 20271203));
  TEST_ASSERT_FALSE(cncLicenseUpdateWindowAllows(20271203, 20271204));
}

int main(int argc, char** argv) {
  UNITY_BEGIN();
  RUN_TEST(test_feature_tokens_and_bundle_expansion);
  RUN_TEST(test_module_registry_and_lifecycle_dispatch);
  RUN_TEST(test_build_date_and_update_window);
  return UNITY_END();
}
