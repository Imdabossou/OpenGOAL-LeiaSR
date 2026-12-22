// Checks how the game reacts to the state of a LeiaSR display, with a stand-in for the LeiaSR SDK.
#include <cmath>
#include <cstdio>
#include <cstring>

#include "common/log/log.h"

#include "SDL3/SDL.h"
#include "game/graphics/gfx.h"
#include "game/graphics/opengl_renderer/stereo.h"
#include "sr/sr_display.h"
#include "sr/sr_gl.h"
#include "sr/sr_instance.h"
#include "sr/sr_lens.h"
#include "sr/sr_weaver.h"

// the simulated display
static struct {
  int slow_starts = 0;  // the service doesn't answer for this many instances
  bool found = true, stuck = false, vote = true, loader_ok = true;
  SrRecti area{0, 0, 3840, 2160};
  bool wanted = false;
  int instances = 0, enables = 0, alive = 0, weaves = 0;
  bool has_lens = true;
  bool act = true, tracked = true;
  bool act_modes = true;
  bool eyes_too_early = false;
  bool can_delay = true;
  int delay = -1, delay_calls = 0;
  int act_mode = SR_ACT_MODE_DYNAMIC;
  float act_fixed = .02f, act_moving = .01f;
  SrPoint3f left{-32, 10, 600}, right{32, 10, 600};
} sim;

extern "C" {
const char* SR_CALL srGetLastLoaderError() {
  return "test loader error";
}
const char* SR_CALL srResultToString(SrResult r) {
  return r == SR_SUCCESS ? "OK" : "ERROR";
}
SrResult SR_CALL srCreateInstance(const SrInstanceCreateInfo* i, SrInstance* o) {
  if (!sim.loader_ok)
    return SR_ERROR_RUNTIME_UNAVAILABLE;
  sim.instances++;
  sim.alive++;
  sim.has_lens = sim.instances > sim.slow_starts;
  sim.wanted = sim.has_lens && sim.vote && i->lensPreference;
  *o = (SrInstance)1;
  return SR_SUCCESS;
}
SrResult SR_CALL srDestroyInstance(SrInstance) {
  sim.alive--;
  sim.wanted = false;
  return SR_SUCCESS;
}
SrResult SR_CALL srInitialize(SrInstance) {
  return SR_SUCCESS;
}
SrResult SR_CALL srGetRuntimeVersion(SrInstance, char* b, uint32_t n) {
  snprintf(b, n, "test");
  return SR_SUCCESS;
}
SrResult SR_CALL srInstanceGetConnectionState(SrInstance, SrConnectionState* s) {
  *s = SR_CONNECTION_STATE_CONNECTED;
  return SR_SUCCESS;
}
SrResult SR_CALL srCreateWeaverGL(SrInstance, const SrWeaverCreateInfoGL*, SrWeaver* o) {
  sim.alive++;
  *o = (SrWeaver)1;
  return SR_SUCCESS;
}
SrResult SR_CALL srDestroyWeaver(SrWeaver) {
  sim.alive--;
  return SR_SUCCESS;
}
SrResult SR_CALL srWeaverSetInputTextureGL(SrWeaver, SrGLuint, int32_t, int32_t, SrGLenum) {
  return SR_SUCCESS;
}
SrResult SR_CALL srWeaverWeave(SrWeaver) {
  sim.weaves++;
  return SR_SUCCESS;
}
SrResult SR_CALL srWeaverGetPredictedEyePositions(SrWeaver, SrPoint3f* l, SrPoint3f* r) {
  sim.eyes_too_early |= sim.weaves == 0;
  *l = sim.left;
  *r = sim.right;
  return sim.tracked ? SR_SUCCESS : SR_ERROR_PLATFORM_DISCONNECTED;
}
static SrResult act() {
  return sim.act ? SR_SUCCESS : SR_ERROR_FEATURE_NOT_SUPPORTED;
}
SrResult SR_CALL srWeaverSetLatencyInFrames(SrWeaver, uint64_t frames) {
  sim.delay_calls++;
  if (sim.can_delay)
    sim.delay = frames;
  return sim.can_delay ? SR_SUCCESS : SR_ERROR_FEATURE_NOT_SUPPORTED;
}
SrResult SR_CALL srWeaverGetACTMode(SrWeaver, SrACTMode* m) {
  *m = (SrACTMode)sim.act_mode;
  return sim.act_modes ? SR_SUCCESS : SR_ERROR_FEATURE_NOT_SUPPORTED;
}
SrResult SR_CALL srWeaverSetACTMode(SrWeaver, SrACTMode m) {
  sim.act_mode = m;
  return SR_SUCCESS;
}
SrResult SR_CALL srWeaverGetCrosstalkStaticFactor(SrWeaver, float* f) {
  *f = sim.act_fixed;
  return act();
}
SrResult SR_CALL srWeaverSetCrosstalkStaticFactor(SrWeaver, float f) {
  sim.act_fixed = f;
  return act();
}
SrResult SR_CALL srWeaverGetCrosstalkDynamicFactor(SrWeaver, float* f) {
  *f = sim.act_moving;
  return act();
}
SrResult SR_CALL srWeaverSetCrosstalkDynamicFactor(SrWeaver, float f) {
  sim.act_moving = f;
  return act();
}
SrResult SR_CALL srCreateDisplay(SrInstance, const SrDisplayCreateInfo*, SrDisplay* o) {
  sim.alive++;
  *o = (SrDisplay)1;
  return SR_SUCCESS;
}
SrResult SR_CALL srDestroyDisplay(SrDisplay) {
  sim.alive--;
  return SR_SUCCESS;
}
SrResult SR_CALL srDisplayIsValid(SrDisplay, SrBool32* v) {
  *v = sim.found;
  return SR_SUCCESS;
}
SrResult SR_CALL srDisplayGetLocation(SrDisplay, SrRecti* r) {
  *r = sim.found ? sim.area : SrRecti{};
  return SR_SUCCESS;
}
SrResult SR_CALL srCreateLens(SrInstance, const SrLensCreateInfo*, SrLens* o) {
  if (!sim.has_lens)
    return SR_ERROR_LENS_NOT_AVAILABLE;
  sim.alive++;
  *o = (SrLens)1;
  return SR_SUCCESS;
}
SrResult SR_CALL srDestroyLens(SrLens) {
  sim.alive--;
  return SR_SUCCESS;
}
SrResult SR_CALL srLensEnable(SrLens) {
  sim.enables++;
  sim.wanted = true;
  return SR_SUCCESS;
}
SrResult SR_CALL srLensIsEnabled(SrLens, SrBool32* e) {
  *e = sim.wanted && sim.found && !sim.stuck;
  return SR_SUCCESS;
}
SrResult SR_CALL srLensIsEnabledByPreference(SrLens, SrBool32* e) {
  *e = sim.wanted;
  return SR_SUCCESS;
}
}

// the same, for older LeiaSR installs
static struct {
  bool installed = false, throws = false, vote = true, lens = true;
  int64_t left = 0;
  float eyes[2][3] = {{-3.2f, 1, 60}, {3.2f, 1, 60}};  // in another unit
  int alive = 0, created = 0, enables = 0, weaves = 0;
  bool wanted = false;
} old_sim;

namespace stereo {
std::unique_ptr<LegacyLeiaSr> LegacyLeiaSr::create(void*, std::string& error) {
  if (!old_sim.installed) {
    error = "test legacy error";
    return nullptr;
  }
  old_sim.alive++;
  old_sim.created++;
  old_sim.wanted = old_sim.vote;
  return std::unique_ptr<LegacyLeiaSr>(new LegacyLeiaSr);
}
LegacyLeiaSr::~LegacyLeiaSr() {
  old_sim.alive--;
}
bool LegacyLeiaSr::weave(unsigned texture, int w, int h, unsigned, std::string& error) {
  if (old_sim.throws || !texture || w != 1280 || h != 360) {
    error = "test weave error";
    return false;
  }
  old_sim.weaves++;
  return true;
}
bool LegacyLeiaSr::eyes(float left[3], float right[3]) {
  memcpy(left, old_sim.eyes[0], 12);
  memcpy(right, old_sim.eyes[1], 12);
  return true;
}
LegacyLeiaSr::State LegacyLeiaSr::state() {
  State s;
  s.has_lens = old_sim.lens;
  s.lens_wanted = s.lens_on = old_sim.lens && old_sim.wanted;
  s.display_found = true;
  s.left = old_sim.left;
  s.right = old_sim.left + 3840;
  s.bottom = 2160;
  return s;
}
bool LegacyLeiaSr::enable_lens(std::string&) {
  old_sim.enables++;
  old_sim.wanted = true;
  return true;
}
std::string LegacyLeiaSr::version() {
  return "1.34.test";
}
}  // namespace stereo

static int fails = 0, checks = 0;
#define CHECK(c)                                                                  \
  do {                                                                            \
    checks++;                                                                     \
    if (!(c)) {                                                                   \
      fails++;                                                                    \
      printf("FAIL line %d: %s | %s\n", __LINE__, #c, g_output.status().c_str()); \
    }                                                                             \
  } while (0)

int main() {
  using stereo::g_output;
  lg::initialize();
  SDL_Init(SDL_INIT_VIDEO);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
  auto* win = SDL_CreateWindow("t", 640, 360, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
  if (!win || !SDL_GL_CreateContext(win))
    return printf("GL: %s\n", SDL_GetError()), 2;
  gladLoadGLLoader((GLADloadproc)SDL_GL_GetProcAddress);
  SDL_SetNumberProperty(SDL_GetWindowProperties(win), SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 1);
  g_output.set_window(win);
  auto& mode = Gfx::g_debug_settings.stereo_mode;
  auto frame = [&](bool check = true) {
    if (check)
      g_output.m_next_lens_check = 0;  // don't wait for the next check
    if (g_output.begin_frame(640, 360, true)) {
      if (check)
        g_output.m_next_lens_check = 0;
      g_output.present();
    }
  };
  auto start = [&](auto&& setup) {
    mode = stereo::Mode::OFF;
    frame();
    CHECK(sim.alive == 0 && old_sim.alive == 0);  // everything was destroyed
    sim = {};
    old_sim = {};
    setup();
    mode = stereo::Mode::LEIASR;
    frame();
  };
  auto says = [&](const char* text) { return g_output.status().find(text) != std::string::npos; };

  // everything works
  start([] {});
  CHECK(says("in 3D mode") && sim.enables == 0 && sim.instances == 1);
  // checks are not done for each frame
  g_output.m_next_lens_check = SDL_GetTicks() + 10000;
  sim.found = false;
  frame(false);
  CHECK(says("in 3D mode"));
  // the service is slow to start: must try again until there is a lens
  start([] { sim.slow_starts = 3; });
  for (int i = 0; i < 3; i++)
    frame();
  CHECK(says("in 3D mode") && sim.instances == 4);
  // the service never starts: stop trying, and say so
  start([] { sim.slow_starts = 1000; });
  for (int i = 0; i < 20; i++)
    frame();
  CHECK(says("can't control the 3D lens") && sim.instances == 6);
  // ...until the user asks
  sim.slow_starts = 0;
  g_output.retry_leiasr();
  frame();
  CHECK(says("in 3D mode"));
  // nothing asked for 3D: ask, and it's on at the next check
  start([] { sim.vote = false; });
  CHECK(sim.enables == 1);
  frame();
  CHECK(says("in 3D mode") && sim.enables == 1);
  // no display, which is found later
  start([] {
    sim.found = false;
    sim.vote = false;
  });
  CHECK(says("can't find the 3D display") && sim.enables == 0);
  sim.found = true;
  frame();
  frame();
  CHECK(says("in 3D mode"));
  // on another screen: don't switch the lens
  start([] {
    sim.vote = false;
    sim.area = {10000, 0, 13840, 2160};
  });
  CHECK(says("another screen") && sim.enables == 0);
  // the display doesn't react
  start([] { sim.stuck = true; });
  CHECK(says("still in 2D mode") && sim.instances == 1);
  CHECK(g_output.report().find("wanted true, on false") != std::string::npos);
  printf("--- report\n%s\n---\n", g_output.report().c_str());
  // no runtime
  start([] { sim.loader_ok = false; });
  CHECK(says("LeiaSR not available"));
  CHECK(g_output.report().find("test loader error") != std::string::npos);
  CHECK(g_output.report().find("test legacy error") != std::string::npos);
  printf("--- report\n%s\n---\n", g_output.report().c_str());
  // an older LeiaSR
  start([] {
    sim.loader_ok = false;
    old_sim.installed = true;
  });
  CHECK(says("in 3D mode") && old_sim.weaves == 1 && old_sim.enables == 0 && sim.weaves == 0);
  CHECK(g_output.report().find("1.34.test, older LeiaSR") != std::string::npos);
  printf("--- report\n%s\n---\n", g_output.report().c_str());
  frame();
  CHECK(old_sim.created == 1 && old_sim.weaves == 2);
  // ...where nothing asked for 3D
  start([] {
    sim.loader_ok = false;
    old_sim.installed = true;
    old_sim.vote = false;
  });
  CHECK(old_sim.enables == 1);
  frame();
  CHECK(says("in 3D mode") && old_sim.enables == 1);
  // ...on another screen
  start([] {
    sim.loader_ok = false;
    old_sim.installed = true;
    old_sim.vote = false;
    old_sim.left = 10000;
  });
  CHECK(says("another screen") && old_sim.enables == 0);
  // ...without a lens
  start([] {
    sim.loader_ok = false;
    old_sim.installed = true;
    old_sim.lens = false;
  });
  for (int i = 0; i < 20; i++)
    frame();
  CHECK(says("can't control the 3D lens") && old_sim.created == 6 && old_sim.alive == 1);
  // ...which stops working
  start([] {
    sim.loader_ok = false;
    old_sim.installed = true;
  });
  old_sim.throws = true;
  frame();
  frame();
  CHECK(says("LeiaSR stopped: test weave error") && old_sim.alive == 0 && old_sim.created == 1);
  // the new runtime is preferred
  start([] { old_sim.installed = true; });
  CHECK(says("in 3D mode") && old_sim.created == 0 && sim.weaves == 1);
  start([] {});
  CHECK(sim.weaves > 0);

  // head tracking
  auto& set = Gfx::g_debug_settings;
  auto frames = [&](int count) {
    for (int i = 0; i < count; i++) {
      g_output.m_head_time = SDL_GetTicks() - 16;
      frame(false);
    }
  };
  frames(10);
  CHECK(!g_output.sees_eyes() && g_output.m_head.length() == 0);  // off
  for (bool old : {false, true}) {
    start([&] {
      sim.loader_ok = !old;
      old_sim.installed = old;
    });
    set.stereo_head_tracking = true;
    frames(20);
    CHECK(g_output.sees_eyes() && g_output.m_head.length() < 1e-3f);  // sitting still
    // 32 mm to the right, and 16 mm up
    sim.left = {0, 26, 600};
    sim.right = {64, 26, 600};
    const float moved[2][3] = {{0, 2.6f, 60}, {6.4f, 2.6f, 60}};
    memcpy(old_sim.eyes, moved, sizeof(moved));
    frames(3);
    CHECK(g_output.m_head.x() > .2f && g_output.m_head.x() < .95f);  // no jump
    frames(60);
    CHECK(std::abs(g_output.m_head.x() - 1) < .08f && std::abs(g_output.m_head.y() - .5f) < .05f);
    // small noise is reduced
    const float before = g_output.m_head.x();
    sim.left.x = 2;
    sim.right.x = 66;
    old_sim.eyes[0][0] = .2f;
    old_sim.eyes[1][0] = 6.6f;
    frames(1);
    CHECK(g_output.m_head.x() - before < .02f);
    // stays like this: this becomes the middle
    frames(6000);
    CHECK(g_output.m_head.length() < .02f);
    set.stereo_head_tracking = false;
    frames(1);
    CHECK(g_output.m_head.length() == 0);
  }
  // lost: back to the middle, slowly
  start([] {});
  set.stereo_head_tracking = true;
  frames(5);
  sim.left.x += 60;
  sim.right.x += 60;
  frames(40);
  const float far_right = g_output.m_head.x();
  sim.tracked = false;
  frames(3);
  CHECK(!g_output.sees_eyes() && g_output.m_head.x() > far_right * .8f);
  frames(300);
  CHECK(g_output.m_head.x() < .01f);
  // already on when LeiaSR starts
  start([] {});
  frames(3);
  CHECK(!sim.eyes_too_early && g_output.sees_eyes());
  // nonsense from the tracker
  sim.tracked = true;
  sim.left = sim.right = {0, 0, 0};
  frames(3);
  sim.left.x = NAN;
  frames(3);
  CHECK(std::isfinite(g_output.m_head.x()) && !g_output.sees_eyes());
  set.stereo_head_tracking = false;

  // ghosting: nothing is changed, unless the user wants it
  using Ghosting = game_settings::StereoGhosting;
  start([] {});
  frames(2);
  CHECK(sim.act_mode == SR_ACT_MODE_DYNAMIC && g_output.has_ghosting_control());
  set.stereo_ghosting = Ghosting::FIXED;
  set.stereo_ghosting_strength = 1.5f;
  frames(3);
  CHECK(sim.act_mode == SR_ACT_MODE_STATIC && std::abs(sim.act_fixed - .03f) < 1e-6f);
  set.stereo_ghosting = Ghosting::AUTO;
  frames(1);
  CHECK(sim.act_mode == SR_ACT_MODE_DYNAMIC && sim.act_fixed == .02f && sim.act_moving == .01f);
  sim.act_fixed = .05f;  // LeiaSR changed it
  frames(2);
  CHECK(sim.act_fixed == .05f);
  // only the mode can be changed
  start([] { sim.act = false; });
  set.stereo_ghosting = Ghosting::OFF;
  frames(2);
  CHECK(g_output.has_ghosting_control() && !g_output.has_ghosting_strength());
  CHECK(sim.act_mode == SR_ACT_MODE_OFF);
  set.stereo_ghosting = Ghosting::AUTO;
  // not supported
  start([] { sim.act = sim.act_modes = false; });
  frames(2);
  CHECK(!g_output.has_ghosting_control() && says("in 3D mode"));
  CHECK(g_output.report().find("not supported") != std::string::npos);
  start([] {});
  CHECK(g_output.has_ghosting_control());
  // prediction: LeiaSR keeps its own value, unless the user wants another one
  start([] {});
  frames(3);
  CHECK(sim.delay_calls == 0 && g_output.has_delay_control());
  set.stereo_eye_delay = 2;
  frames(3);
  CHECK(sim.delay == 2 && sim.delay_calls == 1);
  set.stereo_eye_delay = 0;
  frames(2);
  CHECK(sim.delay == 0 && sim.delay_calls == 2);
  const int instances = sim.instances;
  set.stereo_eye_delay = set.STEREO_EYE_DELAY_AUTO;
  frames(5);
  // only a new instance has LeiaSR's value again
  CHECK(sim.instances == instances + 1 && sim.delay_calls == 2 && sim.weaves > 0);
  start([] { sim.can_delay = false; });
  set.stereo_eye_delay = 1;
  frames(5);
  CHECK(sim.delay_calls == 1 && !g_output.has_delay_control());
  CHECK(g_output.report().find("changing") == std::string::npos);
  set.stereo_eye_delay = set.STEREO_EYE_DELAY_AUTO;

  // head tracking options
  start([] {});
  set.stereo_head_tracking = true;
  set.stereo_head_recenter = set.stereo_head_vertical = false;
  set.stereo_head_smoothing = 0;
  frames(3);
  sim.left = {0, 26, 600};
  sim.right = {64, 26, 600};
  frames(1);
  CHECK(std::abs(g_output.m_head.x() - 1) < 1e-3f && g_output.m_head.y() == 0);
  frames(3000);
  CHECK(std::abs(g_output.m_head.x() - 1) < 1e-3f);  // doesn't become the middle
  g_output.center_head();
  frames(1);
  CHECK(g_output.m_head.length() < 1e-3f);
  set.stereo_head_tracking = false;
  set.stereo_head_recenter = set.stereo_head_vertical = true;
  set.stereo_head_smoothing = 1;
  g_output.shutdown();
  CHECK(sim.alive == 0 && old_sim.alive == 0);
  CHECK(glGetError() == GL_NO_ERROR);
  printf("%d checks, %d failed\n", checks, fails);
  return fails != 0;
}
