// A stand-in for SimulatedRealityOpenGL.dll, built with the headers of the LeiaSR SDK.
#include <cstdio>
#include <cstdlib>
#include <stdexcept>

#define COMPILING_DLL_SimulatedRealityOpenGL
#include "sr/weaver/glweaver.h"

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
  void getPredictedEyePositions(float*, float*) override { wrong(); }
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

WeaverErrorCode SR::CreateGLWeaver(SRContext&, HWND window, IGLWeaver1** weaver) {
  printf("create_weaver %d\n", (int)(intptr_t)window);
  if (getenv("FAKE_SR_NO_WEAVER")) {
    return WeaverTextureNotFound;
  }
  *weaver = new FakeWeaver;
  return WeaverSuccess;
}
