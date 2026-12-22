#pragma once

#include <array>
#include <string>

#include "common/util/FileUtil.h"
#include "common/util/json_util.h"

#include "SDL3/SDL.h"
#include "game/system/hid/input_bindings.h"
#include "game/system/hid/sdl_util.h"
#include "game/tools/filter_menu/filter_menu.h"

namespace game_settings {

struct KeyWithModifiers {
  u32 key;
  InputModifiers modifiers;

  KeyWithModifiers() = default;
  KeyWithModifiers(u32 k, const InputModifiers& m) : key(k), modifiers(m) {}
};

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(KeyWithModifiers, key, modifiers)

// saved in the settings file as a number, don't reorder.
enum class StereoMode {
  OFF = 0,
  LEIASR = 1,
  SIDE_BY_SIDE = 2,
  ANAGLYPH = 3,
  TOP_BOTTOM = 4,
  MAX = 5
};
// how far things come out of the screen, with the automatic convergence
enum class StereoPopOut { NONE = 0, LITTLE = 1, MORE = 2, CUSTOM = 3, MAX = 4 };
// the controller button to hold for shortcuts
enum class StereoHoldButton { R3 = 0, L3 = 1, SELECT = 2, MAX = 3 };
// AUTO is what LeiaSR chooses for the display
enum class StereoGhosting { AUTO = 0, OFF = 1, FIXED = 2, FOLLOW_EYES = 3, MAX = 4 };

struct DebugSettings {
  DebugSettings() = default;

  std::string current_version = "1.2";
  std::string version = current_version;

  bool show_imgui = false;
  float imgui_font_scale = 1.0f;
  bool monospaced_font = true;
  bool alternate_style = false;
  bool ignore_hide_imgui = false;
  bool treat_pad0_as_pad1 = false;

  std::vector<DebugTextFilter> text_filters = {};
  bool text_check_range = false;
  float text_max_range = 0;

  // stereoscopic 3D. separation is the shift of distant objects, as a fraction of half the screen's
  // width. convergence is the distance in meters of objects that appear on the screen's surface.
  static constexpr float MAX_STEREO_SEPARATION = 0.15f;
  static constexpr float MIN_STEREO_CONVERGENCE = 0.1f;
  static constexpr float MAX_STEREO_CONVERGENCE = 200.f;
  // the automatic one stays in a smaller range, because of the sky and things that are very close
  static constexpr float MIN_STEREO_AUTO_CONVERGENCE = 0.5f;
  static constexpr float MAX_STEREO_AUTO_CONVERGENCE = 50.f;
  static constexpr float DEFAULT_STEREO_SEPARATION = 0.02f;
  static constexpr float DEFAULT_STEREO_CONVERGENCE = 5.f;
  static constexpr float MIN_STEREO_SCALE = 0.05f;
  static constexpr float MAX_STEREO_SCALE = 10.f;
  static constexpr float MIN_STEREO_LIMIT = 0.01f;
  static constexpr float MAX_STEREO_HUD_DEPTH = 0.1f;
  static constexpr float MAX_STEREO_NEAR_LIMIT = 0.15f;
  static constexpr float MIN_STEREO_POP_OUT = 0.1f;
  static constexpr float MAX_STEREO_POP_OUT = 5.f;
  static constexpr float MIN_STEREO_AUTO_SPEED = 0.1f;
  static constexpr float MAX_STEREO_AUTO_SPEED = 10.f;
  static constexpr float MAX_STEREO_HEAD_SMOOTHING = 10.f;
  static constexpr float MAX_STEREO_HEAD_STRENGTH = 3.f;
  static constexpr float MIN_STEREO_HEAD_RANGE = 0.01f;
  static constexpr float MAX_STEREO_HEAD_RANGE = 0.15f;
  static constexpr float MIN_STEREO_CENTER_TIME = 2.f;
  static constexpr float MAX_STEREO_CENTER_TIME = 120.f;
  static constexpr float MAX_STEREO_GHOSTING_STRENGTH = 5.f;
  static constexpr float MAX_STEREO_CUTSCENE_DEPTH = 2.f;
  static constexpr int MIN_STEREO_STEP = 1;
  static constexpr int MAX_STEREO_STEP = 50;
  static constexpr int MIN_STEREO_RESOLUTION = 25;
  static constexpr int MAX_STEREO_RESOLUTION = 200;
  static constexpr int STEREO_EYE_DELAY_AUTO = -1;
  static constexpr int MAX_STEREO_EYE_DELAY = 8;
  static constexpr int STEREO_SLOTS = 5;
  StereoMode stereo_mode = StereoMode::OFF;
  StereoMode stereo_last_mode = StereoMode::LEIASR;  // used when 3D is turned on with the key
  // Keep the distance between the eyes in the game's world, so that its size always looks the same.
  // The separation is then calculated. If not, stereo_separation is used.
  bool stereo_steady_scale = true;
  // 1 has the default separation at the default convergence. Larger makes the world look bigger.
  float stereo_scale = 1.f;
  float stereo_limit = 0.05f;  // the highest separation that a steady scale may use
  float stereo_separation = DEFAULT_STEREO_SEPARATION;
  float stereo_convergence = DEFAULT_STEREO_CONVERGENCE;
  // choose the convergence from what is on the screen
  bool stereo_auto_convergence = false;
  StereoPopOut stereo_pop_out = StereoPopOut::NONE;
  // for CUSTOM: the distance to the screen, compared to the distance to the nearest things
  float stereo_pop_out_custom = 1.f;
  float stereo_auto_speed = 1.f;
  bool stereo_auto_cuts = true;  // jump when the camera cuts to another view
  // Limit how far things come out of the screen. The unit is the same as for the separation.
  bool stereo_limit_near = false;
  float stereo_near_limit = 0.03f;
  float stereo_cutscene_depth = 1.f;  // the separation in cutscenes is multiplied by this
  bool stereo_hide_edges = false;     // zoom in, to hide the parts that only one eye can see
  float stereo_hud_depth = 0.f;       // shift of the HUD and menus. Positive is behind the screen.
  bool stereo_head_tracking = false;
  float stereo_head_strength = 0.5f;  // 1 is like looking through a real window
  bool stereo_head_vertical = true;
  bool stereo_head_recenter = true;      // slowly get used to another way of sitting
  float stereo_head_center_time = 20.f;  // in seconds
  float stereo_head_range = 0.04f;       // the largest shift from moving the head
  float stereo_head_smoothing = 1.f;     // lower follows the head quicker, but shakes more
  bool stereo_swap_eyes = false;         // not used for LeiaSR
  // How many frames LeiaSR looks ahead to predict where the eyes will be
  int stereo_eye_delay = STEREO_EYE_DELAY_AUTO;
  int stereo_resolution = 100;  // percent of the game's resolution, while 3D is on
  StereoGhosting stereo_ghosting = StereoGhosting::AUTO;
  float stereo_ghosting_strength = 1.f;  // multiplies the values from LeiaSR
  bool stereo_controller = true;         // use R3 and the d-pad to change 3D
  StereoHoldButton stereo_hold_button = StereoHoldButton::R3;
  bool stereo_keyboard = true;
  // the number of the F key, or 0
  int stereo_key_toggle = 6;
  int stereo_key_less = 7;
  int stereo_key_more = 8;
  int stereo_key_screenshot = 9;
  int stereo_step = 10;         // percent that the depth changes for each press
  bool stereo_messages = true;  // show what a shortcut did
  bool stereo_setup_done = false;
  std::array<std::string, STEREO_SLOTS> stereo_slots;  // saved setups, see stereo_to_text

  u32 hide_imgui_key = SDLK_LALT;

  KeyWithModifiers toggle_fullscreen_key =
      KeyWithModifiers(SDLK_RETURN, InputModifiers(SDL_KMOD_ALT));

  void load_settings();
  void save_settings();
};

void to_json(json& j, const DebugSettings& obj);
void from_json(const json& j, DebugSettings& obj);

// The 3D settings that aren't about somebody's PC, as a short text to share. It only has the ones
// that are not the default.
std::string stereo_to_text(const DebugSettings& settings);
// Returns false, and changes nothing, if this isn't such a text.
bool stereo_from_text(const std::string& text, DebugSettings& settings);
// Copy all 3D settings, except for the mode, the saved setups, and if the setup was done.
void copy_stereo(const DebugSettings& from, DebugSettings& to);

struct DisplaySettings {
  enum class DisplayMode { Windowed = 0, Fullscreen = 1, Borderless = 2 };

  DisplaySettings();

  std::string current_version = "1.2";
  std::string version = current_version;

  int window_xpos = 50;
  int window_ypos = 50;
  int display_id = 0;
  DisplayMode display_mode = DisplayMode::Borderless;

  void load_settings();
  void save_settings();
};

void to_json(json& j, const DisplaySettings& obj);
void from_json(const json& j, DisplaySettings& obj);

struct InputSettings {
  InputSettings();

  std::string current_version = "1.0";
  std::string version = current_version;

  // NOTE - assumes only port 0
  std::string last_selected_controller_guid = "";
  std::unordered_map<std::string, int> controller_port_mapping;
  std::unordered_map<std::string, InputBindingGroups> controller_binds;
  InputBindingGroups keyboard_binds;
  InputBindingGroups mouse_binds;
  bool keyboard_enabled = false;
  bool enable_trigger_effects = false;
  bool enable_pressure_sensitivity = false;
  float axis_scale = 1.33f;     // multiplies analog stick axis input after reading from drivers.
  float pressure_scale = 1.0f;  // trigger and pressure sensitivity values.
  // not saved or restored, flips on if no controllers are detected
  bool _keyboard_temp_enabled = false;

  void load_settings();
  void save_settings();
};

void to_json(json& j, const InputSettings& obj);
void from_json(const json& j, InputSettings& obj);

}  // namespace game_settings
