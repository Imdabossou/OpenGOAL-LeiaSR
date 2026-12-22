#include "stereo.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "common/log/log.h"

#include "game/graphics/gfx.h"
#include "game/graphics/opengl_renderer/background/background_common.h"

#include "fmt/format.h"

#ifndef __APPLE__
#define STEREO_HAS_LEIASR
// not sr/sr.h, which includes the DirectX headers
#include "sr/sr_display.h"
#include "sr/sr_gl.h"
#include "sr/sr_instance.h"
#include "sr/sr_lens.h"
#include "sr/sr_weaver.h"
// from sr/sr_loader.h, which also includes the DirectX headers
extern "C" const char* SR_CALL srGetLastLoaderError(void);
#endif

namespace stereo {

StereoOutput g_output;

// All of the scene, no matter if the game or the shader did the perspective divide, ends up with
// ndc_z = a + b / w. This means that a shift proportional to (1 - convergence / w) is linear in
// clip z and w, so it is exact, is interpolated properly, and is the same for all renderers.
const char* const SHADER_SOURCE = R"(
layout (std140) uniform ub_stereo {
  vec4 stereo_params;
};

// The game uses depths up to 16760631 for the scene (see update-math-camera), and larger ones to
// put 2D things on top of it.
const float STEREO_MAX_SCENE_Z = 16761000.0 / 8388608.0 - 1.0;

// for vertices in the scene
vec4 stereo_scene(vec4 pos) {
  pos.x = pos.x * stereo_params.w + pos.w * stereo_params.x + pos.z * stereo_params.y;
  pos.y *= stereo_params.z;
  return pos;
}

// for vertices which the game has transformed. These may also be 2D things, drawn at the near plane.
vec4 stereo_screen(vec4 pos) {
  return pos.z > STEREO_MAX_SCENE_Z * pos.w ? pos : stereo_scene(pos);
}

// for texture coordinates which refer to a point on the screen, drawn by a vertex at pos.
float stereo_screen_u(float u, vec4 pos) {
  return stereo_scene(vec4(u * 2.0 - 1.0, 0.0, pos.z / pos.w, 1.0)).x * 0.5 + 0.5;
}

// the same, for the vertical one. center is the value of v at the middle of the screen.
float stereo_screen_v(float v, float center) {
  return v + (v - center) * (stereo_params.z - 1.0);
}
)";

namespace {
constexpr float METER = 4096.f;
constexpr float DEPTH_SCALE = 8388608.f;
// see STEREO_MAX_SCENE_Z
constexpr float MAX_SCENE_Z = 16761000.f / DEPTH_SCALE - 1.f;
constexpr math::Vector4f FLAT_PARAMS(0.f, 0.f, 1.f, 1.f);
}  // namespace

Projection projection_from_camera(const GoalBackgroundCameraData& camera) {
  // see make_new_cam_mat for the meaning of these.
  Projection result;
  const float fog = camera.fog.x();
  const float pzw = camera.perspective[2][3];
  if (pzw == 0.f || fog == 0.f) {
    return result;
  }
  result.a = fog * camera.perspective[2][2] / (DEPTH_SCALE * pzw) +
             (camera.hvdf_off.z() / DEPTH_SCALE - 1.f);
  result.b = -fog * camera.perspective[3][2] / DEPTH_SCALE;
  result.w_per_meter = std::abs(pzw) * METER;
  result.valid = std::isfinite(result.a) && std::isfinite(result.b) && result.b != 0.f;
  return result;
}

math::Vector4f shader_params(const Projection& proj,
                             float eye,
                             float separation,
                             float convergence,
                             bool keep_proportions) {
  if (!proj.valid) {
    return FLAT_PARAMS;
  }
  // shift = eye * separation * (1 - convergence_w / w), with 1 / w = (ndc_z - a) / b
  const float scale = convergence * proj.w_per_meter / proj.b;
  return math::Vector4f(eye * separation * (1.f + scale * proj.a), -eye * separation * scale,
                        keep_proportions ? 1.f + separation : 1.f, 1.f + separation);
}

bool StereoOutput::update_target(int w, int h) {
  if (m_tex && m_width == w && m_height == h) {
    return true;
  }
  if (!m_tex) {
    glGenTextures(1, &m_tex);
    glGenFramebuffers(1, &m_fbo);
  }
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, m_tex);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w * 2, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_tex, 0);
  const auto status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  m_width = w;
  m_height = h;
  if (status != GL_FRAMEBUFFER_COMPLETE) {
    lg::error("[stereo] could not create a {}x{} framebuffer: {}", w * 2, h, status);
    m_width = 0;
    return false;
  }
  return true;
}

void StereoOutput::upload_params(const math::Vector4f& params) {
  if (!m_ubo) {
    glGenBuffers(1, &m_ubo);
  }
  glBindBuffer(GL_UNIFORM_BUFFER, m_ubo);
  glBufferData(GL_UNIFORM_BUFFER, sizeof(params), params.data(), GL_STREAM_DRAW);
  glBindBuffer(GL_UNIFORM_BUFFER, 0);
  glBindBufferBase(GL_UNIFORM_BUFFER, UNIFORM_BINDING, m_ubo);
}

bool StereoOutput::begin_frame(int window_w, int window_h, bool allow) {
  const auto mode = Gfx::g_debug_settings.stereo_mode;
  m_active = false;
  m_shift_enabled = true;

  if (mode != Mode::LEIASR && (m_sr_instance || m_sr_legacy)) {
    // this also turns the lens off, so normal 2D is sharp again.
    shutdown_leiasr();
  }

  if (mode != Mode::OFF) {
    Gfx::g_debug_settings.stereo_last_mode = mode;
  }
  if (mode == Mode::OFF) {
    m_sr_failed = false;
    m_sr_restarts = 0;
    m_status = "Off";
  } else if (allow && window_w > 0 && window_h > 0) {
    bool ready = true;
    if (mode == Mode::LEIASR) {
      ready = !m_sr_failed && (leiasr_running() || init_leiasr());
    } else {
      m_sr_failed = false;
      m_status = "Side-by-side";
    }
    m_active = ready && update_target(window_w, window_h);
  }

  update_convergence();

  if (m_active) {
    glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0.f, 0.f, 0.f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
  } else {
    // the shaders always read this, so it needs to be set even if stereo is off.
    upload_params(FLAT_PARAMS);
  }
  return m_active;
}

void StereoOutput::begin_eye(int eye) {
  m_eye = eye;
  m_shift_enabled = false;
  set_scene_shift(true);
}

void StereoOutput::set_scene_shift(bool enable) {
  if (!m_active || enable == m_shift_enabled) {
    return;
  }
  m_shift_enabled = enable;
  const auto& settings = Gfx::g_debug_settings;
  upload_params(enable ? shader_params(m_projection, m_eye == 0 ? -1.f : 1.f,
                                       settings.stereo_separation, m_convergence,
                                       settings.stereo_keep_proportions)
                       : FLAT_PARAMS);
}

void StereoOutput::set_projection(const GoalBackgroundCameraData& camera) {
  // Used starting with the next eye or bucket. The projection only changes when the game zooms.
  const auto proj = projection_from_camera(camera);
  if (proj.valid) {
    m_projection = proj;
  }
}

void StereoOutput::capture_depth(GLuint fbo, int w, int h, bool multisampled) {
  if (!m_active || !Gfx::g_debug_settings.stereo_auto_convergence || m_depth_fence ||
      !m_projection.valid) {
    return;
  }
  GLint old_read = 0, old_draw = 0;
  glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &old_read);
  glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &old_draw);
  const GLboolean scissor = glIsEnabled(GL_SCISSOR_TEST);
  glDisable(GL_SCISSOR_TEST);

  // the format has to be the same as in make_fbo
  auto make_buffer = [&](int i, int buffer_w, int buffer_h) {
    if (!m_depth_fbo[i]) {
      glGenFramebuffers(1, &m_depth_fbo[i]);
      glGenRenderbuffers(1, &m_depth_rbo[i]);
    }
    glBindRenderbuffer(GL_RENDERBUFFER, m_depth_rbo[i]);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, buffer_w, buffer_h);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, m_depth_fbo[i]);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER,
                              m_depth_rbo[i]);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
  };
  if (!m_depth_pbo) {
    make_buffer(0, DEPTH_W, DEPTH_H);
    glGenBuffers(1, &m_depth_pbo);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, m_depth_pbo);
    glBufferData(GL_PIXEL_PACK_BUFFER, DEPTH_W * DEPTH_H * sizeof(float), nullptr, GL_STREAM_READ);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
  }

  // The things at the edges matter less, and the HUD is there.
  const int x0 = w * 3 / 20, x1 = w - x0, y0 = h * 3 / 20, y1 = h - y0;
  if (multisampled) {
    // can't be scaled in the same step
    if (m_depth_resolve_w != w || m_depth_resolve_h != h) {
      make_buffer(1, w, h);
      m_depth_resolve_w = w;
      m_depth_resolve_h = h;
    }
    glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, m_depth_fbo[1]);
    glBlitFramebuffer(x0, y0, x1, y1, x0, y0, x1, y1, GL_DEPTH_BUFFER_BIT, GL_NEAREST);
    fbo = m_depth_fbo[1];
  }
  glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
  glBindFramebuffer(GL_DRAW_FRAMEBUFFER, m_depth_fbo[0]);
  glBlitFramebuffer(x0, y0, x1, y1, 0, 0, DEPTH_W, DEPTH_H, GL_DEPTH_BUFFER_BIT, GL_NEAREST);

  // read it in a later frame, to not wait for the GPU
  glBindFramebuffer(GL_READ_FRAMEBUFFER, m_depth_fbo[0]);
  glBindBuffer(GL_PIXEL_PACK_BUFFER, m_depth_pbo);
  glReadPixels(0, 0, DEPTH_W, DEPTH_H, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
  glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
  m_depth_fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
  m_depth_projection = m_projection;

  glBindFramebuffer(GL_READ_FRAMEBUFFER, old_read);
  glBindFramebuffer(GL_DRAW_FRAMEBUFFER, old_draw);
  if (scissor) {
    glEnable(GL_SCISSOR_TEST);
  }
}

// Get the result of capture_depth, if it's there, and choose a new convergence.
void StereoOutput::read_depth() {
  if (!m_depth_fence) {
    return;
  }
  const GLenum state = glClientWaitSync(m_depth_fence, GL_SYNC_FLUSH_COMMANDS_BIT, 0);
  if (state == GL_TIMEOUT_EXPIRED) {
    return;
  }
  glDeleteSync(m_depth_fence);
  m_depth_fence = nullptr;

  std::vector<float> depth(DEPTH_W * DEPTH_H);
  glBindBuffer(GL_PIXEL_PACK_BUFFER, m_depth_pbo);
  glGetBufferSubData(GL_PIXEL_PACK_BUFFER, 0, depth.size() * sizeof(float), depth.data());
  glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);

  std::vector<float> distances;
  const auto& proj = m_depth_projection;
  for (float value : depth) {
    const float ndc = value * 2.f - 1.f;
    // skip the background, and 2D things
    if (value <= 0.f || ndc > MAX_SCENE_Z) {
      continue;
    }
    const float distance = proj.b / ((ndc - proj.a) * proj.w_per_meter);
    if (std::isfinite(distance) && distance > 0.25f) {
      distances.push_back(distance);
    }
  }
  if (distances.size() < depth.size() / 20) {
    return;  // a menu, a video, or the sky. Keep the last one.
  }
  // the nearest things, without small ones
  const auto near_it = distances.begin() + distances.size() / 10;
  std::nth_element(distances.begin(), near_it, distances.end());
  // They come out of the screen a bit, and most of the scene is behind it.
  m_convergence_target =
      std::clamp(*near_it * 1.2f, game_settings::DebugSettings::MIN_STEREO_CONVERGENCE,
                 game_settings::DebugSettings::MAX_STEREO_CONVERGENCE);
}

void StereoOutput::update_convergence() {
  const auto& settings = Gfx::g_debug_settings;
  const u64 now = SDL_GetTicks();
  const float seconds = std::min<u64>(now - m_convergence_time, 100) / 1000.f;
  m_convergence_time = now;

  read_depth();
  if (!settings.stereo_auto_convergence) {
    m_convergence = settings.stereo_convergence;
    m_was_auto = false;
    return;
  }
  if (!m_was_auto) {
    m_was_auto = true;
    m_convergence_target = 0.f;  // may be from a long time ago
  }
  if (m_convergence_target <= 0.f) {
    return;
  }
  // Slow enough to not be noticed, but faster if something is uncomfortably close.
  const float change = std::log(m_convergence_target / m_convergence);
  const float time = change < 0.f ? 0.25f : 0.8f;
  m_convergence *= std::exp(change * (1.f - std::exp(-seconds / time)));
}

void StereoOutput::toggle() {
  auto& settings = Gfx::g_debug_settings;
  const bool enable = settings.stereo_mode == Mode::OFF;
  settings.stereo_mode = enable ? settings.stereo_last_mode : Mode::OFF;
  set_message(enable ? "3D on" : "3D off");
}

void StereoOutput::change_separation(float amount) {
  auto& settings = Gfx::g_debug_settings;
  settings.stereo_separation =
      std::clamp(settings.stereo_separation + amount, 0.f, settings.MAX_STEREO_SEPARATION);
  set_message(fmt::format("3D depth: {:.3f}{}", settings.stereo_separation,
                          settings.stereo_mode == Mode::OFF ? " (3D is off)" : ""));
}

void StereoOutput::set_message(const std::string& text) {
  m_message = text;
  m_message_end = SDL_GetTicks() + 2000;
}

std::string StereoOutput::message() const {
  return SDL_GetTicks() < m_message_end ? m_message : "";
}

void StereoOutput::present() {
  if (!m_active) {
    return;
  }
  upload_params(FLAT_PARAMS);
  if (leiasr_running()) {
    weave();
  } else {
    blit_side_by_side();
  }
}

void StereoOutput::blit_side_by_side() {
  glBindFramebuffer(GL_READ_FRAMEBUFFER, m_fbo);
  glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
  glDisable(GL_SCISSOR_TEST);
  glBlitFramebuffer(0, 0, m_width * 2, m_height, 0, 0, m_width, m_height, GL_COLOR_BUFFER_BIT,
                    GL_LINEAR);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void StereoOutput::shutdown() {
  shutdown_leiasr();
  if (m_tex) {
    glDeleteTextures(1, &m_tex);
    glDeleteFramebuffers(1, &m_fbo);
  }
  if (m_ubo) {
    glDeleteBuffers(1, &m_ubo);
  }
  if (m_depth_fence) {
    glDeleteSync(m_depth_fence);
    m_depth_fence = nullptr;
  }
  for (int i = 0; i < 2; i++) {
    if (m_depth_fbo[i]) {
      glDeleteFramebuffers(1, &m_depth_fbo[i]);
      glDeleteRenderbuffers(1, &m_depth_rbo[i]);
    }
    m_depth_fbo[i] = 0;
    m_depth_rbo[i] = 0;
  }
  if (m_depth_pbo) {
    glDeleteBuffers(1, &m_depth_pbo);
    m_depth_pbo = 0;
  }
  m_depth_resolve_w = 0;
  m_depth_resolve_h = 0;
  m_tex = 0;
  m_fbo = 0;
  m_ubo = 0;
  m_width = 0;
  m_height = 0;
  m_active = false;
  m_window = nullptr;
}

void StereoOutput::retry_leiasr() {
  shutdown_leiasr();
  m_sr_failed = false;
  m_sr_restarts = 0;
}

#ifdef STEREO_HAS_LEIASR

bool StereoOutput::init_leiasr() {
  auto fail = [&](const char* step, SrResult result) {
    m_status = fmt::format("LeiaSR not available: {} ({})", step, srResultToString(result));
    m_report = fmt::format("{}\nLoader: {}", m_status, srGetLastLoaderError());
    lg::error("[stereo] {}", m_report);
    shutdown_leiasr();
    m_sr_failed = true;  // don't retry each frame, this can be slow.
    return false;
  };

  SrNativeWindowHandle window = 0;
  const auto props = SDL_GetWindowProperties(m_window);
#ifdef _WIN32
  window = (SrNativeWindowHandle)SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WIN32_HWND_POINTER,
                                                        nullptr);
#else
  window = (SrNativeWindowHandle)SDL_GetNumberProperty(props, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0);
#endif
  if (!window) {
    return fail("unsupported window type", SR_ERROR_FEATURE_NOT_SUPPORTED);
  }

  SrInstanceCreateInfo instance_info = {};
  instance_info.networkMode = SR_NETWORK_MODE_STANDALONE;
  instance_info.lensPreference = SR_TRUE;
  instance_info.applicationName = "OpenGOAL";
  SrInstance instance = nullptr;
  auto result = srCreateInstance(&instance_info, &instance);
  if (result == SR_ERROR_RUNTIME_UNAVAILABLE) {
    return init_legacy_leiasr((void*)window);
  }
  if (SR_FAILED(result)) {
    return fail("is the LeiaSR runtime installed and running?", result);
  }
  m_sr_instance = instance;

  SrWeaverCreateInfoGL weaver_info = {};
  weaver_info.window = window;
  SrWeaver weaver = nullptr;
  result = srCreateWeaverGL(instance, &weaver_info, &weaver);
  if (SR_FAILED(result)) {
    return fail("could not create the weaver", result);
  }
  m_sr_weaver = weaver;

  result = srInitialize(instance);
  if (SR_FAILED(result)) {
    return fail("could not start eye tracking", result);
  }

  m_status = "LeiaSR is starting";
  m_next_lens_check = SDL_GetTicks() + 1000;
  return true;
}

// For a LeiaSR which is too old to have the runtime that the SDK looks for.
bool StereoOutput::init_legacy_leiasr(void* window) {
  const std::string loader_error = srGetLastLoaderError();
  std::string error;
  m_sr_legacy = LegacyLeiaSr::create(window, error);
  if (!m_sr_legacy) {
    m_status = "LeiaSR not available: is LeiaSR installed and running?";
    m_report = fmt::format("{}\nNew runtime: {}\nOlder LeiaSR: {}", m_status, loader_error, error);
    lg::error("[stereo] {}", m_report);
    m_sr_failed = true;
    return false;
  }
  m_status = "LeiaSR is starting";
  m_next_lens_check = SDL_GetTicks() + 1000;
  return true;
}

// A running weaver doesn't mean that the display is in 3D mode. Check it, ask again if needed, and
// tell the user what is wrong.
void StereoOutput::check_lens() {
  const u64 now = SDL_GetTicks();
  if (now < m_next_lens_check) {
    return;
  }
  m_next_lens_check = now + 1000;
  int x = 0, y = 0, w = 0, h = 0;
  SDL_GetWindowPosition(m_window, &x, &y);
  SDL_GetWindowSizeInPixels(m_window, &w, &h);

  std::string runtime, last_result;
  LegacyLeiaSr::State state;
  auto is_on_display = [&] {
    return x < state.right && x + w > state.left && y < state.bottom && y + h > state.top;
  };
  auto should_enable = [&] {
    return state.has_lens && !state.lens_on && !state.lens_wanted && state.display_found &&
           is_on_display();
  };

  if (m_sr_legacy) {
    state = m_sr_legacy->state();
    last_result = state.error.empty() ? "OK" : state.error;
    if (should_enable()) {
      last_result = m_sr_legacy->enable_lens(state.error) ? "OK" : state.error;
    }
    runtime = m_sr_legacy->version() + ", older LeiaSR";
  } else {
    auto instance = (SrInstance)m_sr_instance;

    // the display
    if (!m_sr_display) {
      SrDisplayCreateInfo info = {};
      SrDisplay display = nullptr;
      if (SR_SUCCEEDED(srCreateDisplay(instance, &info, &display))) {
        m_sr_display = display;
      }
    }
    if (m_sr_display) {
      SrBool32 valid = SR_FALSE;
      SrRecti area = {};
      srDisplayIsValid((SrDisplay)m_sr_display, &valid);
      srDisplayGetLocation((SrDisplay)m_sr_display, &area);
      state.display_found = valid && area.right > area.left && area.bottom > area.top;
      state.left = area.left;
      state.top = area.top;
      state.right = area.right;
      state.bottom = area.bottom;
    }

    // the lens
    SrResult lens_result = SR_SUCCESS;
    if (!m_sr_lens) {
      SrLensCreateInfo info = {};
      SrLens lens = nullptr;
      lens_result = srCreateLens(instance, &info, &lens);
      if (SR_SUCCEEDED(lens_result)) {
        m_sr_lens = lens;
      }
    }
    if (m_sr_lens) {
      auto lens = (SrLens)m_sr_lens;
      SrBool32 wanted = SR_FALSE, on = SR_FALSE;
      srLensIsEnabled(lens, &on);
      srLensIsEnabledByPreference(lens, &wanted);
      state.has_lens = true;
      state.lens_on = on;
      state.lens_wanted = wanted;
      if (should_enable()) {
        lens_result = srLensEnable(lens);
      }
    }
    last_result = srResultToString(lens_result);

    char version[64] = {};
    srGetRuntimeVersion(instance, version, sizeof(version));
    SrConnectionState connection = (SrConnectionState)0;
    srInstanceGetConnectionState(instance, &connection);
    runtime = fmt::format("{}, connection {}", version, (int)connection);
  }

  std::string status;
  if (state.lens_on) {
    status = "LeiaSR is running, and the display is in 3D mode";
    m_next_lens_check = now + 10000;  // asking can take some time, so do it less often.
  } else if (!state.has_lens) {
    // If the service was too slow to answer, this instance never gets a lens: it needs a new one.
    constexpr int MAX_RESTARTS = 5;
    if (m_sr_restarts < MAX_RESTARTS) {
      m_sr_restarts++;
      lg::warn("[stereo] no lens ({}), restarting LeiaSR", last_result);
      shutdown_leiasr();
      return;
    }
    status =
        "LeiaSR can't control the 3D lens. Is its service running, and the USB cable connected?";
  } else if (!state.display_found) {
    status = "LeiaSR can't find the 3D display. Is its USB cable connected?";
  } else if (!is_on_display()) {
    status = "The game is on another screen. Move it to the 3D display";
  } else {
    status = "Asked the display to switch to 3D, but it is still in 2D mode";
  }

  auto report = fmt::format(
      "{}\nRuntime: {}\nLens: created {}, wanted {}, on {}, last result {}, restarts {}\n"
      "Display: found {}, {},{} to {},{}\nWindow: {},{} size {}x{}, flags 0x{:x}\n"
      "Image: {}x{} for each eye\nGraphics: {}",
      status, runtime, state.has_lens, state.lens_wanted, state.lens_on, last_result, m_sr_restarts,
      state.display_found, state.left, state.top, state.right, state.bottom, x, y, w, h,
      (u64)SDL_GetWindowFlags(m_window), m_width, m_height, (const char*)glGetString(GL_RENDERER));
  if (status != m_status) {
    lg::info("[stereo] {}", report);
  }
  m_status = status;
  m_report = report;
}

void StereoOutput::shutdown_leiasr() {
  m_sr_legacy.reset();
  if (m_sr_lens) {
    srDestroyLens((SrLens)m_sr_lens);
    m_sr_lens = nullptr;
  }
  if (m_sr_display) {
    srDestroyDisplay((SrDisplay)m_sr_display);
    m_sr_display = nullptr;
  }
  if (m_sr_weaver) {
    srDestroyWeaver((SrWeaver)m_sr_weaver);
    m_sr_weaver = nullptr;
  }
  if (m_sr_instance) {
    srDestroyInstance((SrInstance)m_sr_instance);
    m_sr_instance = nullptr;
  }
}

void StereoOutput::weave() {
  // the SDK doesn't promise to preserve GL state
  GLboolean blend = glIsEnabled(GL_BLEND), depth = glIsEnabled(GL_DEPTH_TEST),
            cull = glIsEnabled(GL_CULL_FACE), stencil = glIsEnabled(GL_STENCIL_TEST),
            depth_mask = GL_TRUE;
  GLint depth_func = GL_GEQUAL;
  glGetBooleanv(GL_DEPTH_WRITEMASK, &depth_mask);
  glGetIntegerv(GL_DEPTH_FUNC, &depth_func);

  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glViewport(0, 0, m_width, m_height);
  glDisable(GL_SCISSOR_TEST);
  glDisable(GL_BLEND);
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_CULL_FACE);
  glDisable(GL_STENCIL_TEST);
  glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

  std::string error;
  if (m_sr_legacy) {
    m_sr_legacy->weave(m_tex, m_width * 2, m_height, GL_RGBA8, error);
  } else {
    auto weaver = (SrWeaver)m_sr_weaver;
    auto result = srWeaverSetInputTextureGL(weaver, m_tex, m_width * 2, m_height, GL_RGBA8);
    if (SR_SUCCEEDED(result)) {
      result = srWeaverWeave(weaver);
    }
    if (SR_FAILED(result)) {
      error = srResultToString(result);
    }
  }

  auto restore = [](GLenum cap, GLboolean on) { on ? glEnable(cap) : glDisable(cap); };
  restore(GL_BLEND, blend);
  restore(GL_DEPTH_TEST, depth);
  restore(GL_CULL_FACE, cull);
  restore(GL_STENCIL_TEST, stencil);
  glDepthMask(depth_mask);
  glDepthFunc(depth_func);
  glDisable(GL_SCISSOR_TEST);
  glUseProgram(0);
  glBindVertexArray(0);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, 0);
  glBindSampler(0, 0);

  if (!error.empty()) {
    m_status = fmt::format("LeiaSR stopped: {}", error);
    lg::error("[stereo] {}", m_status);
    m_report = m_status;
    shutdown_leiasr();
    m_sr_failed = true;
  } else {
    check_lens();
  }
}

#else

bool StereoOutput::init_leiasr() {
  m_status = "LeiaSR is not supported on this platform";
  m_sr_failed = true;
  return false;
}
void StereoOutput::shutdown_leiasr() {}
void StereoOutput::weave() {}
void StereoOutput::check_lens() {}

#endif

}  // namespace stereo
