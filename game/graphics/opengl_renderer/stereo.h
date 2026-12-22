#pragma once

/*!
 * @file stereo.h
 * Stereoscopic 3D output: renders the scene once per eye and presents the pair, either woven for a
 * glasses-free LeiaSR display or as plain side-by-side.
 */

#include <memory>
#include <string>

#include "common/math/Vector.h"

#include "game/graphics/opengl_renderer/leiasr_legacy.h"
#include "game/graphics/pipelines/opengl.h"
#include "game/settings/settings.h"

struct SDL_Window;
struct GoalBackgroundCameraData;

namespace stereo {

using Mode = game_settings::StereoMode;

/*!
 * How the game's projection maps distance to depth buffer values: ndc_z = a + b / w.
 */
struct Projection {
  bool valid = false;
  float a = 0;
  float b = 0;
  float w_per_meter = 0;
};

Projection projection_from_camera(const GoalBackgroundCameraData& camera);

/*!
 * Compute the values used by stereo_scene and stereo_screen in the vertex shaders.
 * eye is -1 for left, 1 for right. separation is the shift of infinitely far objects in NDC, and
 * convergence is the distance, in meters, that appears to be on the surface of the screen.
 *  x: multiplies clip w, y: multiplies clip z, z: vertical zoom,
 *  w: horizontal zoom, which hides the edge that would be uncovered by the shift.
 * keep_proportions uses the same zoom vertically. If not, things are stretched horizontally.
 */
math::Vector4f shader_params(const Projection& proj,
                             float eye,
                             float separation,
                             float convergence,
                             bool keep_proportions);

// GLSL inserted in vertex shaders which use stereo.
extern const char* const SHADER_SOURCE;
constexpr int UNIFORM_BINDING = 8;

/*!
 * Owns the GL and LeiaSR objects. Must only be used on the graphics thread.
 */
class StereoOutput {
 public:
  void set_window(SDL_Window* window) { m_window = window; }

  // Call once per frame. Returns true if this frame should be rendered once per eye.
  bool begin_frame(int window_w, int window_h, bool allow);
  // Call before drawing the scene for an eye (0 = left, 1 = right)
  void begin_eye(int eye);
  // Turn the shift on/off within an eye. Things drawn without it appear on the screen's surface.
  void set_scene_shift(bool enable);
  // Remember the projection used by the game.
  void set_projection(const GoalBackgroundCameraData& camera);
  // Call after an eye was drawn, with the framebuffer it was drawn to. Used to find out how far
  // away things are, for the automatic convergence.
  void capture_depth(GLuint fbo, int w, int h, bool multisampled);
  // Show the finished pair in the window.
  void present();
  // Must be called while the GL context still exists.
  void shutdown();

  bool active() const { return m_active; }
  bool is_left_eye() const { return m_active && m_eye == 0; }
  // where the current eye's finished image should go
  GLuint output_fbo() const { return m_active ? m_fbo : 0; }
  int output_x() const { return m_active ? m_eye * m_width : 0; }

  const std::string& status() const { return m_status; }
  // details for a bug report
  const std::string& report() const { return m_report; }
  void retry_leiasr();

  // for the keys
  void toggle();
  void change_separation(float amount);
  // what a key did, shown for a short time. Empty if there is nothing to show.
  std::string message() const;
  // the convergence that is being used, in meters
  float convergence() const { return m_convergence; }

 private:
  void upload_params(const math::Vector4f& params);
  bool update_target(int w, int h);
  bool init_leiasr();
  bool init_legacy_leiasr(void* window);
  bool leiasr_running() const { return m_sr_weaver || m_sr_legacy; }
  void shutdown_leiasr();
  void weave();
  void check_lens();
  void blit_side_by_side();
  void update_convergence();
  void read_depth();
  void set_message(const std::string& text);

  SDL_Window* m_window = nullptr;
  bool m_active = false;
  int m_eye = 0;
  bool m_shift_enabled = true;
  Projection m_projection;

  GLuint m_ubo = 0;
  GLuint m_fbo = 0;
  GLuint m_tex = 0;
  int m_width = 0;  // for a single eye
  int m_height = 0;

  void* m_sr_instance = nullptr;
  void* m_sr_weaver = nullptr;
  void* m_sr_display = nullptr;
  void* m_sr_lens = nullptr;
  std::unique_ptr<LegacyLeiaSr> m_sr_legacy;  // used instead of the ones above, for old installs
  bool m_sr_failed = false;
  int m_sr_restarts = 0;
  u64 m_next_lens_check = 0;  // in ms

  // automatic convergence
  static constexpr int DEPTH_W = 64;
  static constexpr int DEPTH_H = 36;
  GLuint m_depth_fbo[2] = {};  // small copy, and a full size one if a multisample resolve is needed
  GLuint m_depth_rbo[2] = {};
  int m_depth_resolve_w = 0;
  int m_depth_resolve_h = 0;
  GLuint m_depth_pbo = 0;
  GLsync m_depth_fence = nullptr;  // set while a copy is on its way
  Projection m_depth_projection;
  float m_convergence = 5.f;
  float m_convergence_target = 0.f;  // 0 if not known yet
  bool m_was_auto = false;
  u64 m_convergence_time = 0;

  std::string m_message;
  u64 m_message_end = 0;
  std::string m_report;
  std::string m_status = "Off";
};

extern StereoOutput g_output;

/*!
 * Draw something flat, for as long as this object exists.
 */
class ScopedFlat {
 public:
  ScopedFlat() { g_output.set_scene_shift(false); }
  ~ScopedFlat() { g_output.set_scene_shift(true); }
  ScopedFlat(const ScopedFlat&) = delete;
  ScopedFlat& operator=(const ScopedFlat&) = delete;
};

}  // namespace stereo
