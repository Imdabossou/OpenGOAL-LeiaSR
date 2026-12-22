// A stand-in for SimulatedRealityDisplays.dll, built with the headers of the LeiaSR SDK.
#include <cstdio>
#include <cstdlib>

#define COMPILING_DLL_SimulatedRealityDisplays
#include "sr/displays_c.h"
#undef COMPILING_DLL_SimulatedRealityDisplays
#include "sr/world/display/display.h"

static bool g_lens = false;

SR_switchableLensHint createSwitchableLensHint(SRContext) {
  return &g_lens;
}
bool isLensEnabled(SR_switchableLensHint lens) {
  return *(bool*)lens;
}
bool isLensEnabledByPreference(SR_switchableLensHint lens) {
  return *(bool*)lens;
}
void lensEnableHint(SR_switchableLensHint lens) {
  *(bool*)lens = true;
}

// OpenCV isn't linked. The headers need this, but it is never called.
void cv::String::deallocate() {}

namespace {
[[noreturn]] void wrong() {
  printf("WRONG FUNCTION\n");
  exit(9);
}

class FakeDisplay : public SR::IDisplay {
 public:
  bool isValid() const override { return true; }
  uint64_t identifier() const override { wrong(); }
  int getResolutionHeight() const override { wrong(); }
  int getResolutionWidth() const override { wrong(); }
  int getPhysicalResolutionHeight() const override { wrong(); }
  int getPhysicalResolutionWidth() const override { wrong(); }
  float getPhysicalSizeHeight() const override { wrong(); }
  float getPhysicalSizeWidth() const override { wrong(); }
  float getDotPitch() const override { wrong(); }
  SR_recti getLocation() override {
    SR_recti r;
    r.left = -3840;
    r.top = 12;
    r.right = m_check;
    r.bottom = 2172;
    return r;
  }
  int getRecommendedViewsTextureWidth() const override { wrong(); }
  int getRecommendedViewsTextureHeight() const override { wrong(); }
  void getDefaultViewingPosition(float&, float&, float&) const override { wrong(); }

 protected:
  void* queryInterface(std::type_index) override { wrong(); }

 private:
  int m_check = 77;  // proves that "this" is right
};

class FakeManager : public SR::IDisplayManager {
 public:
  SR::IDisplay* getPrimaryActiveSRDisplay() override { return &m_display; }

 protected:
  void* queryInterface(std::type_index) override { wrong(); }

 private:
  FakeDisplay m_display;
};
}  // namespace

// The real declaration can't be used, because it also exports classes which are not here.
static_assert(std::is_same_v<decltype(&SR::GetDisplayManagerInstance),
                             SR::IDisplayManager* (*)(SR::SRContext&)>);
#pragma comment(linker, "/EXPORT:GetDisplayManagerInstance=fake_get_display_manager")
extern "C" SR::IDisplayManager* fake_get_display_manager(SR::SRContext&) {
  static FakeManager manager;
  return &manager;
}
