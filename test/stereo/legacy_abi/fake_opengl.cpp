// A stand-in for SimulatedRealityOpenGL.dll, built with the headers of the LeiaSR SDK.
#include <cstdio>
#include <cstdlib>
#include <stdexcept>

#include "sr/weaver/glweaver.h"

// OpenCV isn't linked. The headers need this, but it is never called.
void cv::String::deallocate() {}

namespace {
[[noreturn]] void wrong() {
  printf("WRONG FUNCTION\n");
  exit(9);
}

class FakeWeaver : public SR::IGLWeaver1 {
 public:
  void destroy() override { printf("destroy %d\n", m_check); }
  void setWindowHandle(HWND) override { wrong(); }
  void weave() override {
    if (++m_weaves == 3) {
      throw std::runtime_error("test: weave failed");
    }
    printf("weave %d\n", m_check);
  }
  void enableLateLatching(bool) override { wrong(); }
  bool isLateLatchingEnabled() const override { wrong(); }
  void setShaderSRGBConversion(bool, bool) override { wrong(); }
  void setLatencyInFrames(uint64_t) override { wrong(); }
  void setLatency(uint64_t) override { wrong(); }
  uint64_t getLatency() const override { wrong(); }
  void getPredictedEyePositions(float* left, float* right) override {
    for (int i = 0; i < 3; i++) {
      left[i] = m_check + i;
      right[i] = -left[i];
    }
  }
  void setInputViewTexture(GLuint texture, int width, int height, GLenum format) override {
    printf("texture %u %dx%d %x\n", texture, width, height, format);
  }

 protected:
  void* queryInterface(std::type_index) override { wrong(); }

 private:
  int m_check = 1234;  // proves that "this" is right
  int m_weaves = 0;
};
}  // namespace

SR::IGLWeaver1::~IGLWeaver1() {}

// The real declaration can't be used, because it also exports classes which are not here.
static_assert(std::is_same_v<decltype(&SR::CreateGLWeaver),
                             WeaverErrorCode (*)(SR::SRContext&, HWND, SR::IGLWeaver1**)>);
#pragma comment(linker,                                                                    \
                "/EXPORT:?CreateGLWeaver@SR@@YA?AW4WeaverErrorCode@@AEAVSRContext@1@PEAUH" \
                "WND__@@PEAPEAVIGLWeaver1@1@@Z=fake_create_weaver")
extern "C" WeaverErrorCode fake_create_weaver(SR::SRContext&,
                                              HWND window,
                                              SR::IGLWeaver1** weaver) {
  printf("create_weaver %d\n", (int)(intptr_t)window);
  if (getenv("FAKE_SR_NO_WEAVER")) {
    return WeaverTextureNotFound;
  }
  *weaver = new FakeWeaver;
  return WeaverSuccess;
}
