#pragma once

/*!
 * @file stereo.h
 * Stereoscopic 3D output: renders the scene once per eye and presents the pair, either woven for a
 * glasses-free LeiaSR display, side-by-side, or for red/cyan glasses.
 */

#include <memory>
#include <string>
#include <string_view>

#include "common/math/Vector.h"

#include "SDL3/SDL.h"
#include "game/graphics/opengl_renderer/leiasr_legacy.h"
#include "game/graphics/pipelines/opengl.h"
#include "game/settings/settings.h"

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
  float tan_x = 0;  // of the angle from the middle of the view to its side
};

Projection projection_from_camera(const GoalBackgroundCameraData& camera);

// The contents of the ub_stereo uniform block
struct ShaderParams {
  // x: multiplies clip w, y: multiplies clip z. Both are added to clip x.
  // z: zoom, w: shift of 2D things
  math::Vector4f horizontal = {0.f, 0.f, 1.f, 0.f};
  // x and y: the same, for clip y. z: 1 if everything is 2D
  math::Vector4f vertical = {0.f, 0.f, 1.f, 0.f};
  // The most that near things may be moved, as a positive multiple of clip w, for x and y. z and w
  // are the direction in which far things move, or 0 for no limit.
  math::Vector4f limits = {0.f, 0.f, 0.f, 0.f};
};

/*!
 * Compute the values used by stereo_scene and stereo_screen in the vertex shaders.
 * shift_x and shift_y are the shift of infinitely far objects in NDC, and convergence is the
 * distance, in meters, that appears to be on the surface of the screen. zoom is for both
 * directions.
 */
ShaderParams shader_params(const Projection& proj,
                           float shift_x,
                           float shift_y,
                           float convergence,
                           float zoom);

// GLSL inserted in vertex shaders which use stereo.
extern const char* const SHADER_SOURCE;

// The ring in the menus of Jak 2 and 3 is a model in front of the camera, but its text and icons
// are 2D, so it has to be flat to line up with them.
inline bool is_menu_model(std::string_view name) {
  return name.starts_with("hud-ring");
}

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
  bool scene_shift() const { return m_shift_enabled; }
  // Call when a menu model is drawn. Its distance doesn't say anything about the scene.
  void set_menu_visible() { m_menu_visible = true; }
  // Remember the projection used by the game.
  void set_projection(const GoalBackgroundCameraData& camera);
  // How much further than the game's own view the eyes can see at the place of this sphere. All in
  // the game's units.
  float extra_view_radius(const math::Vector4f& sphere) const {
    return m_view_slope == 0.f
               ? 0.f
               : m_view_slope * ((sphere.xyz() - m_camera_pos).length() + m_view_convergence);
  }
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
  // the size of the image with both eyes
  int pair_width() const { return m_width * 2; }
  int pair_height() const { return m_height; }

  const std::string& status() const { return m_status; }
  // details for a bug report
  std::string report() const;
  void retry_leiasr();

  // for the keys
  void toggle();
  void change_depth(int steps);
  void request_screenshot();
  bool take_screenshot_request();
  void set_message(const std::string& text, int ms = 2000);
  // An F key was pressed, starting with 1
  void handle_function_key(int number, bool is_repeat);
  // Hold R3, or what was chosen, and press the d-pad. Returns true if the game shouldn't get this
  // event. It must see all events, also those where shortcuts are not allowed.
  bool handle_controller_event(const SDL_Event& event, bool allow);
  // The current position of the head becomes the middle
  void center_head() { m_head_started = false; }
  // what a key did, shown for a short time. Empty if there is nothing to show.
  std::string message() const;
  // the convergence that is being used, in meters
  float convergence() const { return m_convergence; }
  // the separation that is being used
  float separation() const;
  bool is_limited() const;  // the scale can't be kept, because the separation would be too high
  bool has_head_tracking() const { return m_active && leiasr_running(); }
  bool sees_eyes() const { return m_head_found; }
  bool has_ghosting_control() const { return m_sr_weaver && m_ghosting_error.empty(); }
  bool has_delay_control() const { return m_sr_weaver && m_delay_error.empty(); }
  // how long it takes to draw a frame
  std::string speed() const;
  // the resolution to draw a frame with, after begin_frame
  int scaled_resolution(int size) const;
  bool has_ghosting_strength() const { return has_ghosting_control() && m_ghosting_has_strength; }

  // shown instead of, or on top of the game, by the setup
  enum class TestPicture { NONE, EYES, HUD };
  void set_test_picture(TestPicture picture) { m_test_picture = picture; }

 private:
  void upload_params(const ShaderParams& params);
  bool update_target(int w, int h);
  bool init_leiasr();
  bool init_legacy_leiasr(void* window);
  bool leiasr_running() const { return m_sr_weaver || m_sr_legacy; }
  void shutdown_leiasr();
  void weave();
  void check_lens();
  void blit_pair();
  void update_convergence();
  void read_depth();
  void clear_depth_fence();
  void update_head();
  bool get_eyes(math::Vector3f& left, math::Vector3f& right);
  float steady_separation() const;
  void apply_ghosting();
  void apply_delay();
  void start_timer();
  void stop_timer();
  void draw_test_picture();
  void draw_anaglyph();

  SDL_Window* m_window = nullptr;
  bool m_active = false;
  int m_eye = 0;
  bool m_shift_enabled = true;
  bool m_menu_visible = false;  // in this frame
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
  bool m_convergence_snap = false;  // use the next target immediately
  u64 m_convergence_time = 0;

  // the game's camera, in the game's units
  math::Vector3f m_camera_pos = math::Vector3f::zero();
  math::Vector3f m_camera_dir = math::Vector3f::zero();
  float m_view_slope = 0.f;  // see extra_view_radius
  float m_view_convergence = 0.f;
  float m_zoom = 1.f;

  // Head tracking. In units of half the distance between the eyes, x to the right and y up.
  math::Vector2f m_head_center = math::Vector2f::zero();
  math::Vector2f m_head = math::Vector2f::zero();
  bool m_head_started = false;
  bool m_has_weaved = false;  // LeiaSR doesn't know where the eyes are before this
  bool m_head_found = false;
  u64 m_head_time = 0;

  // what LeiaSR uses to reduce ghosting, if we don't change it
  bool m_ghosting_read = false;
  bool m_ghosting_changed = false;
  bool m_ghosting_has_strength = false;
  int m_ghosting_mode = 0;
  float m_ghosting_fixed = 0.f;
  float m_ghosting_moving = 0.f;
  std::string m_ghosting_error;

  // how far ahead LeiaSR predicts, if we changed it
  int m_delay_applied = game_settings::DebugSettings::STEREO_EYE_DELAY_AUTO;
  std::string m_delay_error;

  float m_cutscene_depth = 1.f;  // changes smoothly
  u64 m_cutscene_time = 0;

  // drawing time, in ms
  GLuint m_time_queries[2] = {};
  bool m_time_pending = false;  // waiting for the graphics card
  bool m_time_measuring = false;
  u64 m_time_start = 0;  // in ns
  float m_time_cpu = 0.f;
  float m_time_gpu = 0.f;
  float m_time_frame = 0.f;

  TestPicture m_test_picture = TestPicture::NONE;
  bool m_want_screenshot = false;
  bool m_shown_hint = false;
  bool m_shortcut_held = false;
  SDL_JoystickID m_shortcut_controller = 0;
  u8 m_shortcut_hold_button = 0;  // the one that is held
  u32 m_shortcut_buttons = 0;     // pressed for a shortcut, so the game must not see their release
  GLuint m_anaglyph_program = 0;
  GLuint m_anaglyph_vao = 0;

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
