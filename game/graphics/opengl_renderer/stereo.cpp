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
  vec4 stereo_horizontal;
  vec4 stereo_vertical;
  vec4 stereo_limits;
};

// The game uses depths up to 16760631 for the scene (see update-math-camera), and larger ones to
// put 2D things on top of it.
const float STEREO_MAX_SCENE_Z = 16761000.0 / 8388608.0 - 1.0;

// Near things move against the direction of far ones, without a limit.
float stereo_limit_near(float shift, float w, float limit, float direction) {
  return direction == 0.0 ? shift : direction * max(direction * shift, -limit * w);
}

// for vertices in the scene
vec4 stereo_scene(vec4 pos) {
  float x = pos.w * stereo_horizontal.x + pos.z * stereo_horizontal.y;
  float y = pos.w * stereo_vertical.x + pos.z * stereo_vertical.y;
  pos.x = pos.x * stereo_horizontal.z + stereo_limit_near(x, pos.w, stereo_limits.x, stereo_limits.z);
  pos.y = pos.y * stereo_horizontal.z + stereo_limit_near(y, pos.w, stereo_limits.y, stereo_limits.w);
  return pos;
}

// for vertices of the HUD and menus. The sides of things that fill the screen have to stay there.
vec4 stereo_flat(vec4 pos) {
  if (abs(pos.x) < 0.995 * pos.w) {
    pos.x += pos.w * stereo_horizontal.w;
  }
  return pos;
}

// for vertices which the game has transformed. These may also be 2D things, drawn at the near plane.
vec4 stereo_screen(vec4 pos) {
  return stereo_vertical.z != 0.0 || pos.z > STEREO_MAX_SCENE_Z * pos.w ? stereo_flat(pos)
                                                                      : stereo_scene(pos);
}

// for texture coordinates which refer to a point on the screen, drawn by a vertex at pos.
float stereo_screen_u(float u, vec4 pos) {
  return stereo_scene(vec4(u * 2.0 - 1.0, 0.0, pos.z / pos.w, 1.0)).x * 0.5 + 0.5;
}

// The same, for the vertical one. It goes from 0 to 2 * half_size, which is negative if v is measured
// from the top.
float stereo_screen_v(float v, float half_size, vec4 pos) {
  float y = (v - abs(half_size)) / half_size;
  return stereo_scene(vec4(0.0, y, pos.z / pos.w, 1.0)).y * half_size + abs(half_size);
}
)";

namespace {
constexpr float METER = 4096.f;
constexpr float DEPTH_SCALE = 8388608.f;
// see STEREO_MAX_SCENE_Z
constexpr float MAX_SCENE_Z = 16761000.f / DEPTH_SCALE - 1.f;
const ShaderParams FLAT_PARAMS;
// half of the width of a 16:9 view, one meter away
constexpr float DEFAULT_TAN_X = 0.8332f;

// The scale of the world which gives this separation
float scale_to_separation(float scale, float convergence, float tan_x) {
  using S = game_settings::DebugSettings;
  return S::DEFAULT_STEREO_SEPARATION * (S::DEFAULT_STEREO_CONVERGENCE / convergence) *
         (DEFAULT_TAN_X / tan_x) / scale;
}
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
  // the shaders divide x by 256
  result.tan_x = std::abs(256.f * pzw / (fog * camera.perspective[0][0]));
  if (!std::isfinite(result.tan_x) || result.tan_x < 1e-3f) {
    result.tan_x = DEFAULT_TAN_X;
  }
  result.valid = std::isfinite(result.a) && std::isfinite(result.b) && result.b != 0.f;
  return result;
}

ShaderParams shader_params(const Projection& proj,
                           float shift_x,
                           float shift_y,
                           float convergence,
                           float zoom) {
  ShaderParams result;
  if (proj.valid) {
    // shift * (1 - convergence_w / w), with 1 / w = (ndc_z - a) / b
    const float scale = convergence * proj.w_per_meter / proj.b;
    const float by_w = 1.f + scale * proj.a;
    result.horizontal = math::Vector4f(shift_x * by_w, -shift_x * scale, zoom, 0.f);
    result.vertical = math::Vector4f(shift_y * by_w, -shift_y * scale, 0.f, 0.f);
  }
  return result;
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

void StereoOutput::upload_params(const ShaderParams& params) {
  if (!m_ubo) {
    glGenBuffers(1, &m_ubo);
  }
  glBindBuffer(GL_UNIFORM_BUFFER, m_ubo);
  glBufferData(GL_UNIFORM_BUFFER, sizeof(params), &params, GL_STREAM_DRAW);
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

  if (m_delay_applied >= 0 && Gfx::g_debug_settings.stereo_eye_delay < 0) {
    // LeiaSR has no way to return to its own value, so start it again.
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
      m_status = mode == Mode::ANAGLYPH     ? "Red/cyan glasses"
                 : mode == Mode::TOP_BOTTOM ? "Top-and-bottom"
                                            : "Side-by-side";
    }
    m_active = ready && update_target(window_w, window_h);
  }

  m_menu_visible = false;
  if (m_active) {
    start_timer();
  }
  // not in a single step, because the camera may stay where it is when a cutscene starts
  const u64 now = SDL_GetTicks();
  const float cutscene_change = std::min<u64>(now - m_cutscene_time, 100) / 500.f;
  m_cutscene_time = now;
  const float cutscene_depth =
      Gfx::g_in_cutscene ? Gfx::g_debug_settings.stereo_cutscene_depth : 1.f;
  m_cutscene_depth = std::clamp(cutscene_depth, m_cutscene_depth - cutscene_change,
                                m_cutscene_depth + cutscene_change);
  update_convergence();
  update_head();

  m_view_slope = 0.f;
  if (m_active) {
    const auto& settings = Gfx::g_debug_settings;
    const float head =
        settings.stereo_head_tracking && has_head_tracking() ? settings.stereo_head_range : 0.f;
    m_view_slope = separation() + head;
    // The separation for a steady scale changes all the time, but the zoom must not.
    const float most =
        (settings.stereo_steady_scale ? settings.stereo_limit : settings.stereo_separation) *
        std::max(1.f, settings.stereo_cutscene_depth);
    m_zoom = settings.stereo_hide_edges ? 1.f + most + head : 1.f;
    m_view_convergence = m_convergence * METER;
    if (!settings.stereo_setup_done && !m_shown_hint) {
      m_shown_hint = true;
      set_message("New: press Left Alt, then Settings > Stereoscopic 3D > Quick Setup", 8000);
    }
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
  const float eye = m_eye == 0 ? -1.f : 1.f;
  ShaderParams params;
  if (enable) {
    // Moving the head by half the distance between the eyes is the same as looking with one of
    // them.
    const float shift = separation();
    auto head_shift = [&](float head) {
      const float range = settings.stereo_head_range;
      return range * std::tanh(shift * settings.stereo_head_strength * head / range);
    };
    const float aspect = (float)m_width / (float)m_height;
    const float shift_x = eye * shift + head_shift(m_head.x());
    const float shift_y = head_shift(m_head.y()) * aspect;
    params = shader_params(m_projection, shift_x, shift_y, m_convergence, m_zoom);
    if (settings.stereo_limit_near && m_projection.valid && shift > 0.f) {
      // The same as not letting anything get nearer than some distance, so it also works for the
      // part of the shift that comes from the head.
      const float limit = settings.stereo_near_limit / shift;
      auto direction = [](float x) { return x > 0.f ? 1.f : x < 0.f ? -1.f : 0.f; };
      params.limits = math::Vector4f(std::abs(shift_x) * limit, std::abs(shift_y) * limit,
                                     direction(shift_x), direction(shift_y));
    }
  } else {
    // also for models that are part of the HUD
    params.horizontal.x() = eye * settings.stereo_hud_depth;
    params.vertical.z() = 1.f;
  }
  params.horizontal.w() = eye * settings.stereo_hud_depth;
  upload_params(params);
}

float StereoOutput::steady_separation() const {
  return scale_to_separation(Gfx::g_debug_settings.stereo_scale, m_convergence,
                             m_projection.valid ? m_projection.tan_x : DEFAULT_TAN_X);
}

float StereoOutput::separation() const {
  const auto& settings = Gfx::g_debug_settings;
  const float normal = settings.stereo_steady_scale
                           ? std::min(steady_separation(), settings.stereo_limit)
                           : settings.stereo_separation;
  return normal * m_cutscene_depth;
}

bool StereoOutput::is_limited() const {
  const auto& settings = Gfx::g_debug_settings;
  return settings.stereo_steady_scale && steady_separation() > settings.stereo_limit;
}

void StereoOutput::set_projection(const GoalBackgroundCameraData& camera) {
  // Used starting with the next eye or bucket. The projection only changes when the game zooms.
  const auto proj = projection_from_camera(camera);
  if (m_eye == 0 || !m_active) {
    // A camera that moves this much in a single frame is a cut to another one. Then the distance to
    // the screen should also jump, and a picture from before the cut must not be used for it.
    const auto pos = camera.trans.xyz();
    const math::Vector3f dir(camera.rot[0][2], camera.rot[1][2], camera.rot[2][2]);
    const bool is_cut =
        (pos - m_camera_pos).length() > 5.f * METER ||
        dir.dot(m_camera_dir) < 0.8f * dir.length() ||
        (proj.valid && m_projection.valid && std::abs(proj.tan_x / m_projection.tan_x - 1.f) > .3f);
    m_camera_pos = pos;
    m_camera_dir = dir.length() > 0.f ? dir / dir.length() : dir;
    if (is_cut && Gfx::g_debug_settings.stereo_auto_cuts) {
      clear_depth_fence();
      m_convergence_snap = true;
    }
  }
  if (proj.valid) {
    m_projection = proj;
  }
}

void StereoOutput::capture_depth(GLuint fbo, int w, int h, bool multisampled) {
  if (!m_active || !Gfx::g_debug_settings.stereo_auto_convergence || m_depth_fence ||
      !m_projection.valid || m_menu_visible) {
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
  // The nearest things. Skipping a larger part of them means that more is in front of the screen.
  float skip = 0.01f, factor = 0.9f;
  switch (Gfx::g_debug_settings.stereo_pop_out) {
    case game_settings::StereoPopOut::LITTLE:
      skip = 0.03f;
      factor = 1.f;
      break;
    case game_settings::StereoPopOut::MORE:
      skip = 0.1f;
      factor = 1.2f;
      break;
    case game_settings::StereoPopOut::CUSTOM:
      skip = 0.03f;
      factor = Gfx::g_debug_settings.stereo_pop_out_custom;
      break;
    default:
      break;
  }
  const auto near_it = distances.begin() + (size_t)(distances.size() * skip);
  std::nth_element(distances.begin(), near_it, distances.end());
  m_convergence_target =
      std::clamp(*near_it * factor, game_settings::DebugSettings::MIN_STEREO_AUTO_CONVERGENCE,
                 game_settings::DebugSettings::MAX_STEREO_AUTO_CONVERGENCE);
  if (m_convergence_snap) {
    m_convergence_snap = false;
    m_convergence = m_convergence_target;
  }
}

void StereoOutput::clear_depth_fence() {
  if (m_depth_fence) {
    glDeleteSync(m_depth_fence);
    m_depth_fence = nullptr;
  }
}

void StereoOutput::update_convergence() {
  const auto& settings = Gfx::g_debug_settings;
  const u64 now = SDL_GetTicks();
  const float seconds = std::min<u64>(now - m_convergence_time, 100) / 1000.f;
  m_convergence_time = now;

  if (!settings.stereo_auto_convergence) {
    clear_depth_fence();
    m_convergence = settings.stereo_convergence;
    m_was_auto = false;
    return;
  }
  if (!m_was_auto) {
    m_was_auto = true;
    m_convergence_target = 0.f;  // may be from a long time ago
    m_convergence_snap = true;
  }
  if (m_active) {
    read_depth();
  } else {
    // whatever is on the screen when 3D is turned on again is new
    clear_depth_fence();
    m_convergence_snap = true;
  }
  if (m_convergence_target <= 0.f) {
    return;
  }
  // Slow enough to not be noticed, but faster if something is uncomfortably close.
  const float change = std::log(m_convergence_target / m_convergence);
  const float time = (change < 0.f ? 0.25f : 0.8f) / settings.stereo_auto_speed;
  m_convergence *= std::exp(change * (1.f - std::exp(-seconds / time)));
}

// Find out where the player's head is, compared to where it usually is.
void StereoOutput::update_head() {
  const auto& settings = Gfx::g_debug_settings;
  const u64 now = SDL_GetTicks();
  const float seconds = std::min<u64>(now - m_head_time, 100) / 1000.f;
  m_head_time = now;

  math::Vector2f target = math::Vector2f::zero();
  m_head_found = false;
  if (!m_active || !settings.stereo_head_tracking) {
    m_head_started = false;
    m_head = target;
    return;
  }
  math::Vector3f left, right;
  if (get_eyes(left, right)) {
    const float half_distance = (right - left).length() / 2.f;
    const auto middle = (left + right) / 2.f;
    const math::Vector2f head(middle.x() / half_distance, middle.y() / half_distance);
    if (half_distance > 1e-3f && std::isfinite(head.x()) && std::isfinite(head.y())) {
      m_head_found = true;
      if (!m_head_started) {
        m_head_started = true;
        m_head_center = head;
      }
      if (settings.stereo_head_recenter) {
        // slowly get used to another way of sitting
        m_head_center +=
            (head - m_head_center) * (1.f - std::exp(-seconds / settings.stereo_head_center_time));
      }
      target = head - m_head_center;
      if (!settings.stereo_head_vertical) {
        target.y() = 0.f;
      }
    }
  }
  // Smooth when the head is still, and quick when it moves. If it's lost, return to the middle.
  const auto change = target - m_head;
  const float speed = std::min(change.length() / 0.5f, 1.f);
  const float time =
      m_head_found ? (0.12f + (0.03f - 0.12f) * speed) * settings.stereo_head_smoothing : 0.5f;
  m_head += time > 0.f ? change * (1.f - std::exp(-seconds / time)) : change;
}

void StereoOutput::toggle() {
  auto& settings = Gfx::g_debug_settings;
  const bool enable = settings.stereo_mode == Mode::OFF;
  settings.stereo_mode = enable ? settings.stereo_last_mode : Mode::OFF;
  set_message(enable ? "3D on" : "3D off");
}

void StereoOutput::change_depth(int steps) {
  auto& settings = Gfx::g_debug_settings;
  const char* off = settings.stereo_mode == Mode::OFF ? " (3D is off)" : "";
  if (settings.stereo_steady_scale) {
    settings.stereo_scale = std::clamp(
        settings.stereo_scale * std::pow(1.f + settings.stereo_step / 100.f, (float)-steps),
        settings.MIN_STEREO_SCALE, settings.MAX_STEREO_SCALE);
    set_message(fmt::format("{} depth, world scale {:.2f}{}{}", steps > 0 ? "More" : "Less",
                            settings.stereo_scale,
                            is_limited() ? " (held back by the Depth Limit)" : "", off));
  } else {
    settings.stereo_separation =
        std::clamp(settings.stereo_separation + .0002f * settings.stereo_step * steps, 0.f,
                   settings.MAX_STEREO_SEPARATION);
    set_message(fmt::format("3D depth: {:.3f}{}", settings.stereo_separation, off));
  }
}

void StereoOutput::request_screenshot() {
  m_want_screenshot = m_active;
  if (!m_active) {
    set_message("Turn 3D on to take a 3D screenshot");
  }
}

bool StereoOutput::take_screenshot_request() {
  const bool result = m_want_screenshot && m_active;
  m_want_screenshot = false;
  return result;
}

void StereoOutput::handle_function_key(int number, bool is_repeat) {
  const auto& settings = Gfx::g_debug_settings;
  if (!settings.stereo_keyboard) {
    return;
  }
  if (number == settings.stereo_key_less) {
    change_depth(-1);
  } else if (number == settings.stereo_key_more) {
    change_depth(1);
  } else if (number == settings.stereo_key_toggle && !is_repeat) {
    toggle();
  } else if (number == settings.stereo_key_screenshot && !is_repeat) {
    request_screenshot();
  }
}

bool StereoOutput::handle_controller_event(const SDL_Event& event, bool allow) {
  if (event.type == SDL_EVENT_GAMEPAD_REMOVED) {
    m_shortcut_held = false;
    m_shortcut_buttons = 0;
  }
  if (event.type != SDL_EVENT_GAMEPAD_BUTTON_DOWN && event.type != SDL_EVENT_GAMEPAD_BUTTON_UP) {
    return false;
  }
  const bool down = event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN;
  const auto button = event.gbutton.button;
  constexpr SDL_GamepadButton HOLD_BUTTONS[] = {
      SDL_GAMEPAD_BUTTON_RIGHT_STICK, SDL_GAMEPAD_BUTTON_LEFT_STICK, SDL_GAMEPAD_BUTTON_BACK};
  if (!down && m_shortcut_held && button == m_shortcut_hold_button) {
    // also if another button was chosen in the meantime
    m_shortcut_held = false;
    return false;
  }
  if (down && button == HOLD_BUTTONS[(int)Gfx::g_debug_settings.stereo_hold_button]) {
    m_shortcut_held = true;
    m_shortcut_hold_button = button;
    m_shortcut_controller = event.gbutton.which;
    return false;
  }
  if (button < SDL_GAMEPAD_BUTTON_DPAD_UP || button > SDL_GAMEPAD_BUTTON_DPAD_RIGHT) {
    return false;
  }
  const u32 bit = 1u << button;
  if (!down) {
    const bool ours = m_shortcut_buttons & bit;
    m_shortcut_buttons &= ~bit;
    return ours;
  }
  if (!allow || !m_shortcut_held || event.gbutton.which != m_shortcut_controller ||
      !Gfx::g_debug_settings.stereo_controller) {
    return false;
  }
  m_shortcut_buttons |= bit;
  switch (button) {
    case SDL_GAMEPAD_BUTTON_DPAD_UP:
      change_depth(1);
      break;
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
      change_depth(-1);
      break;
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
      toggle();
      break;
    default:
      request_screenshot();
      break;
  }
  return true;
}

void StereoOutput::set_message(const std::string& text, int ms) {
  m_message = text;
  m_message_end = SDL_GetTicks() + ms;
}

std::string StereoOutput::report() const {
  const auto& s = Gfx::g_debug_settings;
  return fmt::format(
      "{}\n3D: depth {:.4f}{}, steady scale {}, scale {:.2f}, limit {:.3f}, screen at {:.1f} m, "
      "automatic {}, pop-out {}, hide edges {}, HUD {:.3f}\n"
      "Head tracking: {}, sees eyes {}, strength {:.2f}, position {:.2f} {:.2f}\n"
      "Ghosting: setting {}, strength {:.2f}, can change strength {}, from LeiaSR: mode {}, "
      "{:.4f}, {:.4f} {}\n"
      "Eye prediction: {} {}\n{}, 3D resolution {}%\n{}",
      m_report, separation(), is_limited() ? " (limited)" : "", s.stereo_steady_scale,
      s.stereo_scale, s.stereo_limit, m_convergence, s.stereo_auto_convergence,
      (int)s.stereo_pop_out, s.stereo_hide_edges, s.stereo_hud_depth, s.stereo_head_tracking,
      m_head_found, s.stereo_head_strength, m_head.x(), m_head.y(), (int)s.stereo_ghosting,
      s.stereo_ghosting_strength, m_ghosting_has_strength, m_ghosting_mode, m_ghosting_fixed,
      m_ghosting_moving, m_ghosting_error, s.stereo_eye_delay, m_delay_error, speed(),
      s.stereo_resolution, game_settings::stereo_to_text(s));
}

std::string StereoOutput::message() const {
  return Gfx::g_debug_settings.stereo_messages && SDL_GetTicks() < m_message_end ? m_message : "";
}

void StereoOutput::present() {
  if (!m_active) {
    return;
  }
  upload_params(FLAT_PARAMS);
  draw_test_picture();
  if (leiasr_running()) {
    weave();
  } else if (Gfx::g_debug_settings.stereo_mode == Mode::ANAGLYPH) {
    draw_anaglyph();
  } else {
    blit_pair();
  }
  stop_timer();
}

int StereoOutput::scaled_resolution(int size) const {
  // what all graphics cards with OpenGL 4.3 can do
  constexpr int MOST = 16384;
  return m_active ? std::clamp(size * Gfx::g_debug_settings.stereo_resolution / 100, 1, MOST)
                  : size;
}

void StereoOutput::start_timer() {
  const u64 now = SDL_GetTicksNS();
  auto average = [](float& value, float next) {
    // a long pause, like loading, says nothing about the speed
    if (next < 500.f) {
      value = value == 0.f ? next : value + (next - value) * 0.05f;
    }
  };
  if (m_time_start) {
    average(m_time_frame, (now - m_time_start) / 1e6f);
  }
  m_time_start = now;
  if (m_time_pending) {
    GLint ready = 0;
    glGetQueryObjectiv(m_time_queries[1], GL_QUERY_RESULT_AVAILABLE, &ready);
    if (ready) {
      GLuint64 times[2] = {};
      for (int i = 0; i < 2; i++) {
        glGetQueryObjectui64v(m_time_queries[i], GL_QUERY_RESULT, &times[i]);
      }
      m_time_pending = false;
      if (times[1] > times[0]) {
        average(m_time_gpu, (times[1] - times[0]) / 1e6f);
      }
    }
  }
  if (!m_time_pending) {
    if (!m_time_queries[0]) {
      glGenQueries(2, m_time_queries);
    }
    glQueryCounter(m_time_queries[0], GL_TIMESTAMP);
    m_time_measuring = true;
  }
}

void StereoOutput::stop_timer() {
  const float ms = (SDL_GetTicksNS() - m_time_start) / 1e6f;
  m_time_cpu = m_time_cpu == 0.f ? ms : m_time_cpu + (ms - m_time_cpu) * 0.05f;
  if (m_time_measuring) {
    glQueryCounter(m_time_queries[1], GL_TIMESTAMP);
    m_time_measuring = false;
    m_time_pending = true;
  }
}

std::string StereoOutput::speed() const {
  if (!m_active || m_time_frame <= 0.f) {
    return "Speed: only measured while 3D is on";
  }
  return fmt::format(
      "Speed: {:.0f} fps. For each frame, graphics card {:.1f} ms, processor {:.1f} ms",
      1000.f / m_time_frame, m_time_gpu, m_time_cpu);
}

void StereoOutput::draw_test_picture() {
  if (m_test_picture == TestPicture::NONE) {
    return;
  }
  glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);
  glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
  glEnable(GL_SCISSOR_TEST);
  constexpr int BOTH = -1;
  // sizes are a part of the screen, from the bottom left. depth is positive behind the screen.
  auto rect = [&](int only_eye, float x, float y, float w, float h, float depth, int rgb) {
    for (int eye = 0; eye < 2; eye++) {
      if (only_eye != BOTH && only_eye != eye) {
        continue;
      }
      const float shift = (eye == 0 ? -.5f : .5f) * depth;
      const int x0 = std::clamp((int)((x + shift) * m_width), 0, m_width);
      const int x1 = std::clamp((int)((x + w + shift) * m_width), 0, m_width);
      glScissor(eye * m_width + x0, (int)(y * m_height), x1 - x0, (int)(h * m_height));
      glClearColor((rgb >> 16) / 255.f, (rgb >> 8 & 255) / 255.f, (rgb & 255) / 255.f, 1.f);
      glClear(GL_COLOR_BUFFER_BIT);
    }
  };
  if (m_test_picture == TestPicture::EYES) {
    rect(BOTH, 0, 0, 1, 1, 0, 0x20242c);
    // for only one eye
    rect(0, .08f, .62f, .16f, .28f, 0, 0x30c050);
    rect(1, .76f, .62f, .16f, .28f, 0, 0xc040c0);
    // for both: behind the screen, on it, and in front
    rect(BOTH, .14f, .1f, .16f, .28f, .02f, 0x4080e0);
    rect(BOTH, .42f, .1f, .16f, .28f, 0, 0xe0e0e0);
    rect(BOTH, .70f, .1f, .16f, .28f, -.02f, 0xf09030);
  } else {
    // something like a HUD
    const float depth = Gfx::g_debug_settings.stereo_hud_depth;
    for (int i = 0; i < 5; i++) {
      rect(BOTH, .06f + i * .05f, .84f, .04f, .07f, depth, 0x101010);
      rect(BOTH, .065f + i * .05f, .85f, .03f, .05f, depth, i < 3 ? 0xf0c030 : 0x606060);
    }
  }
  glDisable(GL_SCISSOR_TEST);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

namespace {
// Restores the state that the renderers expect
class ScopedPresentState {
 public:
  ScopedPresentState(int w, int h) {
    for (int i = 0; i < 4; i++) {
      m_enabled[i] = glIsEnabled(CAPS[i]);
    }
    glGetBooleanv(GL_DEPTH_WRITEMASK, &m_depth_mask);
    glGetIntegerv(GL_DEPTH_FUNC, &m_depth_func);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, w, h);
    glDisable(GL_SCISSOR_TEST);
    for (auto cap : CAPS) {
      glDisable(cap);
    }
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
  }
  ~ScopedPresentState() {
    for (int i = 0; i < 4; i++) {
      m_enabled[i] ? glEnable(CAPS[i]) : glDisable(CAPS[i]);
    }
    glDepthMask(m_depth_mask);
    glDepthFunc(m_depth_func);
    glDisable(GL_SCISSOR_TEST);
    glUseProgram(0);
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glBindSampler(0, 0);
  }

 private:
  static constexpr GLenum CAPS[4] = {GL_BLEND, GL_DEPTH_TEST, GL_CULL_FACE, GL_STENCIL_TEST};
  GLboolean m_enabled[4];
  GLboolean m_depth_mask = GL_TRUE;
  GLint m_depth_func = GL_GEQUAL;
};
}  // namespace

// For glasses with a red filter on the left eye, and a cyan one on the right.
void StereoOutput::draw_anaglyph() {
  ScopedPresentState state(m_width, m_height);
  if (!m_anaglyph_program) {
    const char* vert = R"(#version 410 core
out vec2 uv;
void main() {
  uv = vec2(gl_VertexID == 1 ? 2.0 : 0.0, gl_VertexID == 2 ? 2.0 : 0.0);
  gl_Position = vec4(uv * 2.0 - 1.0, 0.0, 1.0);
}
)";
    // Eric Dubois' matrices, which have less ghosting than using the color channels directly
    const char* frag = R"(#version 410 core
in vec2 uv;
out vec4 color;
uniform sampler2D tex;
uniform float swap;
const mat3 LEFT = mat3(0.4561, -0.0401, -0.0152, 0.5005, -0.0378, -0.0206, 0.1764, -0.0158, -0.0055);
const mat3 RIGHT = mat3(-0.0435, 0.3785, -0.0722, -0.0879, 0.7336, -0.1130, -0.0016, -0.0185, 1.2264);
void main() {
  vec3 a = texture(tex, vec2(uv.x * 0.5 + swap * 0.5, uv.y)).rgb;
  vec3 b = texture(tex, vec2(uv.x * 0.5 + 0.5 - swap * 0.5, uv.y)).rgb;
  color = vec4(clamp(LEFT * a + RIGHT * b, 0.0, 1.0), 1.0);
}
)";
    m_anaglyph_program = glCreateProgram();
    for (auto [type, source] :
         {std::pair(GL_VERTEX_SHADER, vert), std::pair(GL_FRAGMENT_SHADER, frag)}) {
      const GLuint shader = glCreateShader(type);
      glShaderSource(shader, 1, &source, nullptr);
      glCompileShader(shader);
      glAttachShader(m_anaglyph_program, shader);
      glDeleteShader(shader);
    }
    glLinkProgram(m_anaglyph_program);
    GLint ok = 0;
    glGetProgramiv(m_anaglyph_program, GL_LINK_STATUS, &ok);
    if (!ok) {
      lg::error("[stereo] the shader for red/cyan glasses didn't compile");
    }
    glGenVertexArrays(1, &m_anaglyph_vao);
  }
  glUseProgram(m_anaglyph_program);
  glUniform1i(glGetUniformLocation(m_anaglyph_program, "tex"), 0);
  glUniform1f(glGetUniformLocation(m_anaglyph_program, "swap"),
              Gfx::g_debug_settings.stereo_swap_eyes ? 1.f : 0.f);
  glActiveTexture(GL_TEXTURE0);
  glBindSampler(0, 0);
  glBindTexture(GL_TEXTURE_2D, m_tex);
  glBindVertexArray(m_anaglyph_vao);
  glDrawArrays(GL_TRIANGLES, 0, 3);
}

void StereoOutput::blit_pair() {
  glBindFramebuffer(GL_READ_FRAMEBUFFER, m_fbo);
  glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
  glDisable(GL_SCISSOR_TEST);
  const int swap = Gfx::g_debug_settings.stereo_swap_eyes ? 1 : 0;
  const int half = m_width / 2, half_height = m_height / 2;
  const bool top_bottom = Gfx::g_debug_settings.stereo_mode == Mode::TOP_BOTTOM;
  for (int side = 0; side < 2; side++) {
    const int from = (side ^ swap) * m_width;
    if (top_bottom) {
      // the left eye is at the top
      glBlitFramebuffer(from, 0, from + m_width, m_height, 0, side ? 0 : half_height, m_width,
                        side ? half_height : m_height, GL_COLOR_BUFFER_BIT, GL_LINEAR);
      continue;
    }
    glBlitFramebuffer(from, 0, from + m_width, m_height, side * half, 0, side ? m_width : half,
                      m_height, GL_COLOR_BUFFER_BIT, GL_LINEAR);
  }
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
  if (m_anaglyph_program) {
    glDeleteProgram(m_anaglyph_program);
    glDeleteVertexArrays(1, &m_anaglyph_vao);
    m_anaglyph_program = 0;
  }
  if (m_time_queries[0]) {
    glDeleteQueries(2, m_time_queries);
    m_time_queries[0] = m_time_queries[1] = 0;
  }
  m_time_pending = m_time_measuring = false;
  m_time_start = 0;
  clear_depth_fence();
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
  m_has_weaved = false;
  m_delay_applied = game_settings::DebugSettings::STEREO_EYE_DELAY_AUTO;
  m_delay_error.clear();
  m_ghosting_read = false;
  m_ghosting_changed = false;
  m_ghosting_error.clear();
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

// x to the right, and y up. The unit doesn't matter.
bool StereoOutput::get_eyes(math::Vector3f& left, math::Vector3f& right) {
  if (!m_has_weaved) {
    return false;
  }
  if (m_sr_legacy) {
    return m_sr_legacy->eyes(left.data(), right.data());
  }
  SrPoint3f l = {}, r = {};
  if (!m_sr_weaver || SR_FAILED(srWeaverGetPredictedEyePositions((SrWeaver)m_sr_weaver, &l, &r))) {
    return false;
  }
  left = math::Vector3f(l.x, l.y, l.z);
  right = math::Vector3f(r.x, r.y, r.z);
  return true;
}

// The values must be set for each frame, because LeiaSR can replace them.
void StereoOutput::apply_ghosting() {
  using Setting = game_settings::StereoGhosting;
  const auto& settings = Gfx::g_debug_settings;
  auto weaver = (SrWeaver)m_sr_weaver;
  auto check = [&](SrResult result) {
    if (SR_FAILED(result) && m_ghosting_error.empty()) {
      m_ghosting_error = fmt::format("not supported by this LeiaSR ({})", srResultToString(result));
      lg::warn("[stereo] ghosting reduction is {}", m_ghosting_error);
    }
  };
  if (!m_ghosting_read) {
    m_ghosting_read = true;
    SrACTMode mode = SR_ACT_MODE_OFF;
    check(srWeaverGetACTMode(weaver, &mode));
    m_ghosting_has_strength =
        SR_SUCCEEDED(srWeaverGetCrosstalkStaticFactor(weaver, &m_ghosting_fixed)) &&
        SR_SUCCEEDED(srWeaverGetCrosstalkDynamicFactor(weaver, &m_ghosting_moving));
    m_ghosting_mode = (int)mode;
  }
  const bool change = settings.stereo_ghosting != Setting::AUTO;
  if (!m_ghosting_error.empty() || (!change && !m_ghosting_changed)) {
    return;
  }
  m_ghosting_changed = change;
  SrACTMode mode = (SrACTMode)m_ghosting_mode;
  float strength = 1.f;
  if (change) {
    strength = settings.stereo_ghosting_strength;
    mode = settings.stereo_ghosting == Setting::OFF     ? SR_ACT_MODE_OFF
           : settings.stereo_ghosting == Setting::FIXED ? SR_ACT_MODE_STATIC
                                                        : SR_ACT_MODE_DYNAMIC;
  }
  check(srWeaverSetACTMode(weaver, mode));
  if (m_ghosting_has_strength) {
    m_ghosting_has_strength =
        SR_SUCCEEDED(srWeaverSetCrosstalkStaticFactor(weaver, m_ghosting_fixed * strength)) &&
        SR_SUCCEEDED(srWeaverSetCrosstalkDynamicFactor(weaver, m_ghosting_moving * strength));
  }
}

// Only call this if the setting was changed, because LeiaSR has its own value.
void StereoOutput::apply_delay() {
  const int frames = Gfx::g_debug_settings.stereo_eye_delay;
  if (frames == m_delay_applied || frames < 0 || !m_delay_error.empty()) {
    return;  // going back to the value of LeiaSR is done in begin_frame
  }
  const auto result = srWeaverSetLatencyInFrames((SrWeaver)m_sr_weaver, frames);
  if (SR_FAILED(result)) {
    m_delay_error = fmt::format("not supported by this LeiaSR ({})", srResultToString(result));
    lg::warn("[stereo] changing the prediction is {}", m_delay_error);
    return;
  }
  m_delay_applied = frames;
}

void StereoOutput::weave() {
  std::string error;
  {
    // the SDK doesn't promise to preserve GL state
    ScopedPresentState state(m_width, m_height);
    if (m_sr_legacy) {
      m_sr_legacy->weave(m_tex, m_width * 2, m_height, GL_RGBA8, error);
    } else {
      auto weaver = (SrWeaver)m_sr_weaver;
      auto result = srWeaverSetInputTextureGL(weaver, m_tex, m_width * 2, m_height, GL_RGBA8);
      if (SR_SUCCEEDED(result)) {
        apply_ghosting();
        apply_delay();
        result = srWeaverWeave(weaver);
      }
      if (SR_FAILED(result)) {
        error = srResultToString(result);
      }
    }
  }

  if (!error.empty()) {
    m_status = fmt::format("LeiaSR stopped: {}", error);
    lg::error("[stereo] {}", m_status);
    m_report = m_status;
    shutdown_leiasr();
    m_sr_failed = true;
  } else {
    m_has_weaved = true;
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
void StereoOutput::apply_ghosting() {}
void StereoOutput::apply_delay() {}
bool StereoOutput::get_eyes(math::Vector3f&, math::Vector3f&) {
  return false;
}
void StereoOutput::check_lens() {}

#endif

}  // namespace stereo
