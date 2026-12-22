// Runs the game's code for older LeiaSR installs against stand-ins for LeiaSR's libraries, which
// were built with Microsoft's compiler and the headers of the LeiaSR SDK.
// Usage: main <expected error, or "works">
#include <cstdio>
#include <cstring>

#include "../../../game/graphics/opengl_renderer/leiasr_legacy.h"

#define CHECK(c)                                                      \
  do {                                                                \
    if (!(c)) {                                                       \
      printf("FAIL line %d: %s | %s\n", __LINE__, #c, error.c_str()); \
      return 1;                                                       \
    }                                                                 \
  } while (0)

int main(int argc, char** argv) {
  setvbuf(stdout, nullptr, _IONBF, 0);
  const char* expected = argc > 1 ? argv[1] : "works";
  std::string error;
  auto sr = stereo::LegacyLeiaSr::create((void*)42, error);
  printf("create: %s\n", sr ? "ok" : error.c_str());
  if (strcmp(expected, "works") != 0) {
    CHECK(!sr && error.find(expected) != std::string::npos);
    return 0;
  }
  CHECK(sr);
  auto state = sr->state();
  CHECK(state.error.empty() && state.has_lens && !state.lens_on && !state.lens_wanted);
  CHECK(state.display_found && state.left == -3840 && state.top == 12 && state.right == 77 &&
        state.bottom == 2172);
  CHECK(sr->enable_lens(error));
  CHECK(sr->state().lens_on);
  CHECK(sr->weave(7, 7680, 2160, 0x8058, error));
  CHECK(sr->weave(7, 7680, 2160, 0x8058, error));
  float left[3] = {}, right[3] = {};
  CHECK(sr->eyes(left, right) && left[0] == 1234 && left[2] == 1236 && right[1] == -1235);
  CHECK(!sr->weave(7, 7680, 2160, 0x8058, error) && error == "test: weave failed");
  printf("version: %s\n", sr->version().c_str());
  sr.reset();
  printf("finished\n");
  return 0;
}
