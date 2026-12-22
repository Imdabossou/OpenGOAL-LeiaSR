#include "settings.h"

#include <algorithm>
#include <cmath>

#include "common/log/log.h"
#include "common/util/json_util.h"

#include "game/runtime.h"

namespace game_settings {

// for an enum with a MAX. Unknown values, which may be from a newer version, are ignored.
template <typename T>
static void json_deserialize_enum(const json& j, const char* name, T& value) {
  if (j.contains(name)) {
    const int number = j.at(name);
    if (number >= 0 && number < static_cast<int>(T::MAX)) {
      value = static_cast<T>(number);
    }
  }
}

void to_json(json& j, const DebugSettings& obj) {
  json_serialize(version);
  json_serialize(show_imgui);
  json_serialize(imgui_font_scale);
  json_serialize(monospaced_font);
  json_serialize(alternate_style);
  json_serialize(ignore_hide_imgui);
  json_serialize(text_filters);
  json_serialize(text_check_range);
  json_serialize(text_max_range);
  json_serialize(hide_imgui_key);
  j["stereo_mode"] = static_cast<int>(obj.stereo_mode);
  j["stereo_last_mode"] = static_cast<int>(obj.stereo_last_mode);
  json_serialize(stereo_steady_scale);
  json_serialize(stereo_scale);
  json_serialize(stereo_limit);
  json_serialize(stereo_separation);
  json_serialize(stereo_convergence);
  json_serialize(stereo_auto_convergence);
  json_serialize(stereo_hide_edges);
  json_serialize(stereo_hud_depth);
  json_serialize(stereo_head_tracking);
  json_serialize(stereo_head_strength);
  json_serialize(stereo_swap_eyes);
  json_serialize(stereo_ghosting_strength);
  json_serialize(stereo_controller);
  json_serialize(stereo_setup_done);
  json_serialize(stereo_pop_out_custom);
  json_serialize(stereo_auto_speed);
  json_serialize(stereo_limit_near);
  json_serialize(stereo_near_limit);
  json_serialize(stereo_cutscene_depth);
  json_serialize(stereo_head_vertical);
  json_serialize(stereo_head_recenter);
  json_serialize(stereo_head_smoothing);
  json_serialize(stereo_eye_delay);
  json_serialize(stereo_resolution);
  json_serialize(stereo_keyboard);
  json_serialize(stereo_auto_cuts);
  json_serialize(stereo_head_center_time);
  json_serialize(stereo_head_range);
  json_serialize(stereo_key_toggle);
  json_serialize(stereo_key_less);
  json_serialize(stereo_key_more);
  json_serialize(stereo_key_screenshot);
  json_serialize(stereo_step);
  json_serialize(stereo_messages);
  j["stereo_hold_button"] = static_cast<int>(obj.stereo_hold_button);
  json_serialize(stereo_slots);
  j["stereo_pop_out"] = static_cast<int>(obj.stereo_pop_out);
  j["stereo_ghosting"] = static_cast<int>(obj.stereo_ghosting);
  j["toggle_fullscreen_key"] = obj.toggle_fullscreen_key;
}

void from_json(const json& j, DebugSettings& obj) {
  json_deserialize_if_exists(version);
  json_deserialize_if_exists(show_imgui);
  json_deserialize_if_exists(imgui_font_scale);
  json_deserialize_if_exists(monospaced_font);
  json_deserialize_if_exists(alternate_style);
  json_deserialize_if_exists(ignore_hide_imgui);
  json_deserialize_if_exists(text_filters);
  json_deserialize_if_exists(text_check_range);
  json_deserialize_if_exists(text_max_range);
  json_deserialize_if_exists(hide_imgui_key);
  json_deserialize_enum(j, "stereo_mode", obj.stereo_mode);
  json_deserialize_enum(j, "stereo_last_mode", obj.stereo_last_mode);
  if (obj.stereo_last_mode == StereoMode::OFF) {
    obj.stereo_last_mode = StereoMode::LEIASR;
  }
  json_deserialize_enum(j, "stereo_pop_out", obj.stereo_pop_out);
  json_deserialize_enum(j, "stereo_ghosting", obj.stereo_ghosting);
  json_deserialize_if_exists(stereo_steady_scale);
  json_deserialize_if_exists(stereo_scale);
  json_deserialize_if_exists(stereo_limit);
  json_deserialize_if_exists(stereo_separation);
  json_deserialize_if_exists(stereo_convergence);
  json_deserialize_if_exists(stereo_auto_convergence);
  json_deserialize_if_exists(stereo_hide_edges);
  json_deserialize_if_exists(stereo_hud_depth);
  json_deserialize_if_exists(stereo_head_tracking);
  json_deserialize_if_exists(stereo_head_strength);
  json_deserialize_if_exists(stereo_swap_eyes);
  json_deserialize_if_exists(stereo_ghosting_strength);
  json_deserialize_if_exists(stereo_controller);
  json_deserialize_if_exists(stereo_setup_done);
  json_deserialize_if_exists(stereo_pop_out_custom);
  json_deserialize_if_exists(stereo_auto_speed);
  json_deserialize_if_exists(stereo_limit_near);
  json_deserialize_if_exists(stereo_near_limit);
  json_deserialize_if_exists(stereo_cutscene_depth);
  json_deserialize_if_exists(stereo_head_vertical);
  json_deserialize_if_exists(stereo_head_recenter);
  json_deserialize_if_exists(stereo_head_smoothing);
  json_deserialize_if_exists(stereo_eye_delay);
  json_deserialize_if_exists(stereo_resolution);
  json_deserialize_if_exists(stereo_keyboard);
  json_deserialize_if_exists(stereo_auto_cuts);
  json_deserialize_if_exists(stereo_head_center_time);
  json_deserialize_if_exists(stereo_head_range);
  json_deserialize_if_exists(stereo_key_toggle);
  json_deserialize_if_exists(stereo_key_less);
  json_deserialize_if_exists(stereo_key_more);
  json_deserialize_if_exists(stereo_key_screenshot);
  json_deserialize_if_exists(stereo_step);
  json_deserialize_if_exists(stereo_messages);
  json_deserialize_enum(j, "stereo_hold_button", obj.stereo_hold_button);
  if (j.contains("stereo_slots") && j.at("stereo_slots").is_array()) {
    // the number of them may change
    const auto& slots = j.at("stereo_slots");
    for (size_t i = 0; i < std::min(slots.size(), obj.stereo_slots.size()); i++) {
      obj.stereo_slots[i] = slots[i].is_string() ? slots[i].get<std::string>() : "";
    }
  }
  using S = DebugSettings;
  auto limit = [](float& value, float low, float high) { value = std::clamp(value, low, high); };
  limit(obj.stereo_separation, 0.f, S::MAX_STEREO_SEPARATION);
  limit(obj.stereo_convergence, S::MIN_STEREO_CONVERGENCE, S::MAX_STEREO_CONVERGENCE);
  if (j.contains("stereo_separation") && !j.contains("stereo_scale")) {
    // from a version that only had the separation: start with the same picture
    const float convergence =
        obj.stereo_auto_convergence ? S::DEFAULT_STEREO_CONVERGENCE : obj.stereo_convergence;
    obj.stereo_scale = S::DEFAULT_STEREO_SEPARATION * S::DEFAULT_STEREO_CONVERGENCE /
                       std::max(obj.stereo_separation * convergence, 0.001f);
    obj.stereo_limit = std::max(obj.stereo_limit, obj.stereo_separation);
  }
  limit(obj.stereo_scale, S::MIN_STEREO_SCALE, S::MAX_STEREO_SCALE);
  limit(obj.stereo_limit, S::MIN_STEREO_LIMIT, S::MAX_STEREO_SEPARATION);
  limit(obj.stereo_hud_depth, -S::MAX_STEREO_HUD_DEPTH, S::MAX_STEREO_HUD_DEPTH);
  limit(obj.stereo_head_strength, 0.f, S::MAX_STEREO_HEAD_STRENGTH);
  limit(obj.stereo_ghosting_strength, 0.f, S::MAX_STEREO_GHOSTING_STRENGTH);
  limit(obj.stereo_pop_out_custom, S::MIN_STEREO_POP_OUT, S::MAX_STEREO_POP_OUT);
  limit(obj.stereo_auto_speed, S::MIN_STEREO_AUTO_SPEED, S::MAX_STEREO_AUTO_SPEED);
  limit(obj.stereo_near_limit, 0.f, S::MAX_STEREO_NEAR_LIMIT);
  limit(obj.stereo_cutscene_depth, 0.f, S::MAX_STEREO_CUTSCENE_DEPTH);
  limit(obj.stereo_head_range, S::MIN_STEREO_HEAD_RANGE, S::MAX_STEREO_HEAD_RANGE);
  limit(obj.stereo_head_center_time, S::MIN_STEREO_CENTER_TIME, S::MAX_STEREO_CENTER_TIME);
  obj.stereo_step = std::clamp<int>(obj.stereo_step, S::MIN_STEREO_STEP, S::MAX_STEREO_STEP);
  for (int* key : {&obj.stereo_key_toggle, &obj.stereo_key_less, &obj.stereo_key_more,
                   &obj.stereo_key_screenshot}) {
    *key = std::clamp(*key, 0, 12);
  }
  limit(obj.stereo_head_smoothing, 0.f, S::MAX_STEREO_HEAD_SMOOTHING);
  obj.stereo_eye_delay =
      std::clamp<int>(obj.stereo_eye_delay, S::STEREO_EYE_DELAY_AUTO, S::MAX_STEREO_EYE_DELAY);
  obj.stereo_resolution =
      std::clamp<int>(obj.stereo_resolution, S::MIN_STEREO_RESOLUTION, S::MAX_STEREO_RESOLUTION);
  if (j.contains("toggle_fullscreen_key")) {
    j.at("toggle_fullscreen_key").get_to(obj.toggle_fullscreen_key);
  }
}

namespace {
const std::string STEREO_TEXT_START = "OpenGOAL 3D ";
const std::string STEREO_PREFIX = "stereo_";

// all 3D settings, except for what belongs to this install
json stereo_json(const DebugSettings& settings) {
  const json all = settings;
  json result = json::object();
  for (const auto& [name, value] : all.items()) {
    if (name.starts_with(STEREO_PREFIX)) {
      result[name] = value;
    }
  }
  for (const char* name :
       {"stereo_mode", "stereo_last_mode", "stereo_slots", "stereo_setup_done"}) {
    result.erase(name);
  }
  return result;
}

// what makes sense for somebody else
json shared_stereo_json(const DebugSettings& settings) {
  json result = stereo_json(settings);
  for (const char* name :
       {"stereo_swap_eyes", "stereo_resolution", "stereo_controller", "stereo_hold_button",
        "stereo_keyboard", "stereo_key_toggle", "stereo_key_less", "stereo_key_more",
        "stereo_key_screenshot", "stereo_step", "stereo_messages"}) {
    result.erase(name);
  }
  return result;
}
}  // namespace

std::string stereo_to_text(const DebugSettings& settings) {
  const json defaults = shared_stereo_json(DebugSettings());
  const json current = shared_stereo_json(settings);
  json changed = json::object();
  for (const auto& [name, value] : current.items()) {
    const auto short_name = name.substr(STEREO_PREFIX.size());
    if (value.is_number_float()) {
      // no 0.019999999552965164
      auto round = [](double x) { return std::round(x * 10000) / 10000; };
      const double rounded = round(value.get<double>());
      if (rounded != round(defaults.at(name).get<double>())) {
        changed[short_name] = rounded;
      }
    } else if (value != defaults.at(name)) {
      changed[short_name] = value;
    }
  }
  return STEREO_TEXT_START + changed.dump();
}

bool stereo_from_text(const std::string& text, DebugSettings& settings) {
  // it may have been copied together with something else
  const auto start = text.find(STEREO_TEXT_START + "{");
  if (start == std::string::npos) {
    return false;
  }
  const auto open = start + STEREO_TEXT_START.size(), close = text.find('}', open);
  if (close == std::string::npos) {
    return false;
  }
  const json given = json::parse(text.substr(open, close - open + 1), nullptr, false);
  if (!given.is_object()) {
    return false;
  }
  json result = shared_stereo_json(DebugSettings());
  int known = 0;
  for (const auto& [short_name, value] : given.items()) {
    const auto name = STEREO_PREFIX + short_name;
    // Skip what isn't known, it may be from another version. from_json checks the limits, but not
    // if a number can be converted.
    if (!result.contains(name)) {
      continue;
    }
    const auto& old = result.at(name);
    const bool right_type = old.is_boolean()          ? value.is_boolean()
                            : old.is_number_integer() ? value.is_number_integer()
                                                      : value.is_number();
    if (right_type && (value.is_boolean() || std::abs(value.get<double>()) < 1000)) {
      result[name] = value;
      known++;
    }
  }
  if (!given.empty() && known == 0) {
    return false;
  }
  from_json(result, settings);
  return true;
}

void copy_stereo(const DebugSettings& from, DebugSettings& to) {
  from_json(stereo_json(from), to);
}

void DebugSettings::load_settings() {
  try {
    std::string file_path =
        (file_util::get_user_misc_dir(g_game_version) / "debug-settings.json").string();
    if (!file_util::file_exists(file_path)) {
      return;
    }
    lg::info("Loading debug settings at {}", file_path);
    auto raw = file_util::read_text_file(file_path);
    from_json(parse_commented_json(raw, "debug-settings.json"), *this);
  } catch (std::exception& e) {
    // do nothing
    lg::error("Error encountered when attempting to load debug settings {}", e.what());
    // TODO - make sure a bad debug-settings.json is fine, check others below as well
  }
}

void DebugSettings::save_settings() {
  // Update the version string as we are now saving it back ground
  version = current_version;
  json data = *this;
  auto debug_settings_filename =
      file_util::get_user_misc_dir(g_game_version) / "debug-settings.json";
  file_util::create_dir_if_needed_for_file(debug_settings_filename);
  file_util::write_text_file(debug_settings_filename, data.dump(2));
}

void to_json(json& j, const DisplaySettings& obj) {
  json_serialize(version);
  json_serialize(display_id);
  json_serialize(window_xpos);
  json_serialize(window_ypos);
  json_serialize(display_mode);
}
void from_json(const json& j, DisplaySettings& obj) {
  json_deserialize_if_exists(version);
  json_deserialize_if_exists(display_id);
  json_deserialize_if_exists(window_xpos);
  json_deserialize_if_exists(window_ypos);
  if (j.contains("display_mode")) {
    int mode = j.at("display_mode");
    obj.display_mode = static_cast<DisplaySettings::DisplayMode>(mode);
  }
}

DisplaySettings::DisplaySettings() {}

void DisplaySettings::load_settings() {
  try {
    std::string file_path =
        (file_util::get_user_settings_dir(g_game_version) / "display-settings.json").string();
    if (!file_util::file_exists(file_path)) {
      return;
    }
    lg::info("Loading display settings at {}", file_path);
    auto raw = file_util::read_text_file(file_path);
    from_json(parse_commented_json(raw, "display-settings.json"), *this);
  } catch (std::exception& e) {
    // do nothing
    lg::error("Error encountered when attempting to load display settings {}", e.what());
  }
}

void DisplaySettings::save_settings() {
  // Update the version string as we are now saving it back ground
  version = current_version;
  json data = *this;
  auto file_path = file_util::get_user_settings_dir(g_game_version) / "display-settings.json";
  file_util::create_dir_if_needed_for_file(file_path);
  file_util::write_text_file(file_path, data.dump(2));
}

void to_json(json& j, const InputSettings& obj) {
  json_serialize(version);
  json_serialize(last_selected_controller_guid);
  json_serialize(controller_port_mapping);
  json_serialize(controller_binds);
  json_serialize(keyboard_binds);
  json_serialize(mouse_binds);
  json_serialize(keyboard_enabled);
  json_serialize(enable_pressure_sensitivity);
  json_serialize(enable_trigger_effects);
  json_serialize(axis_scale);
  json_serialize(pressure_scale);
}

void from_json(const json& j, InputSettings& obj) {
  json_deserialize_if_exists(version);
  json_deserialize_if_exists(last_selected_controller_guid);
  json_deserialize_if_exists(controller_port_mapping);
  json_deserialize_if_exists(controller_binds);
  json_deserialize_if_exists(keyboard_binds);
  json_deserialize_if_exists(mouse_binds);
  json_deserialize_if_exists(keyboard_enabled);
  json_deserialize_if_exists(enable_pressure_sensitivity);
  json_deserialize_if_exists(enable_trigger_effects);
  json_deserialize_if_exists(axis_scale);
  json_deserialize_if_exists(pressure_scale);
}

InputSettings::InputSettings() {}

void InputSettings::load_settings() {
  try {
    keyboard_binds = DEFAULT_KEYBOARD_BINDS;
    mouse_binds = DEFAULT_MOUSE_BINDS;
    std::string file_path =
        (file_util::get_user_settings_dir(g_game_version) / "input-settings.json").string();
    if (!file_util::file_exists(file_path)) {
      return;
    }
    lg::info("Loading input settings at {}", file_path);
    auto raw = file_util::read_text_file(file_path);
    from_json(parse_commented_json(raw, "input-settings.json"), *this);
  } catch (std::exception& e) {
    // do nothing
    lg::error("Error encountered when attempting to load input settings {}", e.what());
  }
}

void InputSettings::save_settings() {
  // Update the version string as we are now saving it back ground
  version = current_version;
  json data = *this;
  auto file_path = file_util::get_user_settings_dir(g_game_version) / "input-settings.json";
  file_util::create_dir_if_needed_for_file(file_path);
  file_util::write_text_file(file_path, data.dump(2));
}
}  // namespace game_settings
