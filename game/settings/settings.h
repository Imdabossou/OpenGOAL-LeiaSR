#pragma once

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
enum class StereoMode { OFF = 0, LEIASR = 1, SIDE_BY_SIDE = 2, ANAGLYPH = 3, MAX = 4 };
// how far things come out of the screen, with the automatic convergence
enum class StereoPopOut { NONE = 0, LITTLE = 1, MORE = 2, MAX = 3 };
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
  static constexpr float MAX_STEREO_SEPARATION = 0.08f;
  static constexpr float MIN_STEREO_CONVERGENCE = 0.5f;
  static constexpr float MAX_STEREO_CONVERGENCE = 50.f;
  static constexpr float DEFAULT_STEREO_SEPARATION = 0.02f;
  static constexpr float DEFAULT_STEREO_CONVERGENCE = 5.f;
  static constexpr float MIN_STEREO_SCALE = 0.25f;
  static constexpr float MAX_STEREO_SCALE = 4.f;
  static constexpr float MIN_STEREO_LIMIT = 0.01f;
  static constexpr float MAX_STEREO_HUD_DEPTH = 0.03f;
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
  bool stereo_hide_edges = false;  // zoom in, to hide the parts that only one eye can see
  float stereo_hud_depth = 0.f;    // shift of the HUD and menus. Positive is behind the screen.
  bool stereo_head_tracking = false;
  float stereo_head_strength = 0.5f;  // 1 is like looking through a real window
  bool stereo_swap_eyes = false;      // not used for LeiaSR
  StereoGhosting stereo_ghosting = StereoGhosting::AUTO;
  float stereo_ghosting_strength = 1.f;  // multiplies the values from LeiaSR
  bool stereo_controller = true;         // use R3 and the d-pad to change 3D
  bool stereo_setup_done = false;

  u32 hide_imgui_key = SDLK_LALT;

  KeyWithModifiers toggle_fullscreen_key =
      KeyWithModifiers(SDLK_RETURN, InputModifiers(SDL_KMOD_ALT));

  void load_settings();
  void save_settings();
};

void to_json(json& j, const DebugSettings& obj);
void from_json(const json& j, DebugSettings& obj);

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
