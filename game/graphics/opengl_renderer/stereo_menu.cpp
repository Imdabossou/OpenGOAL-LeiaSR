#include "stereo_menu.h"

#include <string>
#include <utility>

#include "game/graphics/gfx.h"
#include "game/graphics/opengl_renderer/stereo.h"

#include "fmt/format.h"
#include "third-party/imgui/imgui.h"

namespace stereo {
namespace {

using Settings = game_settings::DebugSettings;
using game_settings::StereoGhosting;
using game_settings::StereoPopOut;

bool g_setup_open = false;
bool g_setup_offered = false;
int g_setup_step = 0;

// a choice between the values of an enum. items is separated by \0, and in the order of the enum.
template <typename T>
bool enum_combo(const char* name, T& value, const char* items) {
  int number = static_cast<int>(value);
  if (ImGui::Combo(name, &number, items)) {
    value = static_cast<T>(number);
    return true;
  }
  return false;
}

void hint(const char* text) {
  if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
    ImGui::SetTooltip("%s", text);
  }
}

constexpr auto CLAMP = ImGuiSliderFlags_AlwaysClamp;

void world_scale_slider(Settings& s) {
  ImGui::SliderFloat("World Scale", &s.stereo_scale, s.MIN_STEREO_SCALE, s.MAX_STEREO_SCALE, "%.2f",
                     CLAMP | ImGuiSliderFlags_Logarithmic);
  hint("Lower: more depth, and the world looks smaller.\nHigher: less depth, and it looks bigger.");
}

void pop_out_combo(Settings& s) {
  enum_combo("Pop-Out", s.stereo_pop_out, "None\0A Little\0More\0Custom\0");
  hint("How far near things come out of the screen, with the automatic distance.");
}

void hud_slider(Settings& s) {
  ImGui::SliderFloat("HUD Depth", &s.stereo_hud_depth, -s.MAX_STEREO_HUD_DEPTH,
                     s.MAX_STEREO_HUD_DEPTH, "%.3f", CLAMP);
  hint("0 is on the screen. Lower is in front of it, and higher is behind it.");
}

// with only the main settings in the setup
void head_tracking(Settings& s, bool all = true) {
  ImGui::BeginDisabled(!g_output.has_head_tracking());
  ImGui::Checkbox("Head Tracking (experimental)", &s.stereo_head_tracking);
  ImGui::EndDisabled();
  hint("Move your head to look around things, like through a window. Needs LeiaSR.");
  ImGui::BeginDisabled(!s.stereo_head_tracking);
  ImGui::SliderFloat("Head Tracking Strength", &s.stereo_head_strength, 0.f,
                     s.MAX_STEREO_HEAD_STRENGTH, "%.2f", CLAMP);
  if (all) {
    ImGui::SliderFloat("Smoothing", &s.stereo_head_smoothing, 0.f, s.MAX_STEREO_HEAD_SMOOTHING,
                       "%.2f", CLAMP);
    hint("Lower follows your head quicker, but can shake.");
    ImGui::SliderFloat("Movement Range", &s.stereo_head_range, s.MIN_STEREO_HEAD_RANGE,
                       s.MAX_STEREO_HEAD_RANGE, "%.3f", CLAMP);
    hint("How far moving your head can move the picture. Higher shows more gaps at the edges.");
    ImGui::Checkbox("Up and Down", &s.stereo_head_vertical);
    hint("Off: only follow your head to the left and right.");
    ImGui::Checkbox("Center Slowly", &s.stereo_head_recenter);
    hint("Gets used to another way of sitting.");
    ImGui::SameLine();
    if (ImGui::Button("Center Now")) {
      g_output.center_head();
    }
    ImGui::BeginDisabled(!s.stereo_head_recenter);
    ImGui::SliderFloat("Center Time (s)", &s.stereo_head_center_time, s.MIN_STEREO_CENTER_TIME,
                       s.MAX_STEREO_CENTER_TIME, "%.0f", CLAMP | ImGuiSliderFlags_Logarithmic);
    ImGui::EndDisabled();
  }
  ImGui::EndDisabled();
  ImGui::TextUnformatted(!s.stereo_head_tracking || !g_output.has_head_tracking() ? " "
                         : g_output.sees_eyes() ? "LeiaSR is following your eyes"
                                                : "LeiaSR can't tell where your eyes are");
}

void ghosting(Settings& s) {
  ImGui::BeginDisabled(!g_output.has_ghosting_control());
  enum_combo("Ghosting Reduction", s.stereo_ghosting, "Automatic\0Off\0Fixed\0Follow Eyes\0");
  hint("For faint double images. Needs LeiaSR 1.39 or newer.");
  ImGui::BeginDisabled(!g_output.has_ghosting_strength() ||
                       (s.stereo_ghosting != StereoGhosting::FIXED &&
                        s.stereo_ghosting != StereoGhosting::FOLLOW_EYES));
  ImGui::SliderFloat("Reduction Strength", &s.stereo_ghosting_strength, 0.f,
                     s.MAX_STEREO_GHOSTING_STRENGTH, "%.2f", CLAMP);
  hint("For Fixed and Follow Eyes. 1 is what LeiaSR uses.");
  ImGui::EndDisabled();
  ImGui::EndDisabled();
}

// Changes of many settings at once can be undone
Settings g_before;
const char* g_undo_name = nullptr;
bool g_undo_is_save = false;  // then only the saved setups were changed
std::string g_share_result;

void remember(const Settings& before, const char* name, bool is_save = false) {
  g_before = before;
  g_undo_name = name;
  g_undo_is_save = is_save;
}

void depth_tab(Settings& s) {
  int steady = s.stereo_steady_scale ? 0 : 1;
  if (ImGui::Combo("Keep Steady", &steady, "World Scale\0Depth\0")) {
    s.stereo_steady_scale = steady == 0;
  }
  hint(
      "World Scale: the world always looks the same size, and the depth follows.\n"
      "Depth: the depth is fixed, and the size can seem to change.");
  if (s.stereo_steady_scale) {
    world_scale_slider(s);
    ImGui::SliderFloat("Depth Limit", &s.stereo_limit, s.MIN_STEREO_LIMIT, s.MAX_STEREO_SEPARATION,
                       "%.3f", CLAMP);
    hint(
        "The depth never gets stronger than this. Lower it if distant things look double.\n"
        "Raise it if you want the world to look smaller than it allows.");
    ImGui::Text("Depth now: %.3f%s", g_output.separation(),
                g_output.is_limited() ? ". Raise the Depth Limit for a smaller world" : "");
  } else {
    ImGui::SliderFloat("Depth", &s.stereo_separation, 0.f, s.MAX_STEREO_SEPARATION, "%.3f", CLAMP);
    hint("Lower it if distant things look double.");
  }
  // For the scale, these are the values with the same depth at the default screen distance.
  constexpr struct {
    const char* name;
    float depth;
  } PRESETS[] = {
      {"Subtle", 0.01f}, {"Normal", Settings::DEFAULT_STEREO_SEPARATION}, {"Strong", 0.04f}};
  for (const auto& preset : PRESETS) {
    if (ImGui::Button(preset.name)) {
      s.stereo_separation = preset.depth;
      s.stereo_scale = s.DEFAULT_STEREO_SEPARATION / preset.depth;
    }
    ImGui::SameLine();
  }
  ImGui::TextUnformatted("Presets");

  ImGui::SeparatorText("Screen distance");
  ImGui::Checkbox("Automatic Screen Distance", &s.stereo_auto_convergence);
  ImGui::BeginDisabled(!s.stereo_auto_convergence);
  pop_out_combo(s);
  ImGui::BeginDisabled(s.stereo_pop_out != StereoPopOut::CUSTOM);
  ImGui::SliderFloat("Custom Pop-Out", &s.stereo_pop_out_custom, s.MIN_STEREO_POP_OUT,
                     s.MAX_STEREO_POP_OUT, "%.2f", CLAMP | ImGuiSliderFlags_Logarithmic);
  hint("1: near things are on the screen. Lower: behind it. Higher: in front of it.");
  ImGui::EndDisabled();
  ImGui::SliderFloat("Adjustment Speed", &s.stereo_auto_speed, s.MIN_STEREO_AUTO_SPEED,
                     s.MAX_STEREO_AUTO_SPEED, "%.2f", CLAMP | ImGuiSliderFlags_Logarithmic);
  ImGui::Checkbox("Jump When the Camera Cuts", &s.stereo_auto_cuts);
  hint("Off: also move smoothly to the new view.");
  ImGui::EndDisabled();
  ImGui::BeginDisabled(s.stereo_auto_convergence);
  float automatic = g_output.convergence();
  ImGui::SliderFloat("Screen Distance (m)",
                     s.stereo_auto_convergence ? &automatic : &s.stereo_convergence,
                     s.MIN_STEREO_CONVERGENCE, s.MAX_STEREO_CONVERGENCE, "%.1f",
                     CLAMP | ImGuiSliderFlags_Logarithmic);
  hint("Things at this distance are on the screen. Nearer things come out of it.");
  ImGui::EndDisabled();
}

void comfort_tab(Settings& s) {
  ImGui::Checkbox("Limit Close Objects", &s.stereo_limit_near);
  hint("Keeps things that fly at the camera from coming too far out of the screen.");
  ImGui::BeginDisabled(!s.stereo_limit_near);
  ImGui::SliderFloat("Closest", &s.stereo_near_limit, 0.f, s.MAX_STEREO_NEAR_LIMIT, "%.3f", CLAMP);
  hint("0: nothing comes out of the screen. Higher: things may come further out.");
  ImGui::EndDisabled();

  float percent = s.stereo_cutscene_depth * 100.f;
  if (ImGui::SliderFloat("Depth in Cutscenes", &percent, 0.f, s.MAX_STEREO_CUTSCENE_DEPTH * 100.f,
                         "%.0f%%", CLAMP)) {
    s.stereo_cutscene_depth = percent / 100.f;
  }
  hint("100%: the same as while you play. 0%: cutscenes are flat. Higher: more depth.");
  hud_slider(s);
  ImGui::Checkbox("Hide Edges (zooms in)", &s.stereo_hide_edges);
  hint("Zooms in to hide the left and right edges, where things can be missing for one eye.");
  ImGui::BeginDisabled(s.stereo_mode == Mode::LEIASR);
  ImGui::Checkbox("Swap Eyes", &s.stereo_swap_eyes);
  ImGui::EndDisabled();
  hint("For side-by-side and red/cyan, if the depth looks inside out.");
}

void eyes_tab(Settings& s) {
  head_tracking(s);
  ImGui::SeparatorText("Eye tracking");
  ImGui::BeginDisabled(!g_output.has_delay_control());
  int delay = s.stereo_eye_delay - s.STEREO_EYE_DELAY_AUTO;
  if (ImGui::Combo("Eye Prediction", &delay,
                   "Automatic\0Off\0001 Frame\0002 Frames\0003 Frames\0004 Frames\0"
                   "5 Frames\0006 Frames\0007 Frames\0008 Frames\0")) {
    s.stereo_eye_delay = delay + s.STEREO_EYE_DELAY_AUTO;
  }
  ImGui::EndDisabled();
  hint(
      "How far LeiaSR looks ahead while your head moves. Try another value if the picture\n"
      "flickers or looks double only while you move. Needs LeiaSR 1.39 or newer.");
  ghosting(s);
  ImGui::BeginDisabled(s.stereo_mode != Mode::LEIASR);
  if (ImGui::Button("Reconnect LeiaSR")) {
    g_output.retry_leiasr();
  }
  ImGui::EndDisabled();
}

void speed_tab(Settings& s) {
  ImGui::TextUnformatted(g_output.speed().c_str());
  // only used when the mouse is released, because changing it can take a moment
  static int resolution = 100;
  static bool is_changing = false;
  if (!is_changing) {
    resolution = s.stereo_resolution;
  }
  ImGui::SliderInt("3D Resolution", &resolution, s.MIN_STEREO_RESOLUTION, s.MAX_STEREO_RESOLUTION,
                   "%d%%", CLAMP);
  is_changing = ImGui::IsItemActive();
  if (ImGui::IsItemDeactivatedAfterEdit()) {
    s.stereo_resolution = resolution;
  }
  hint(
      "Lower is faster and less sharp. Higher is sharper, and needs a strong graphics card.\n"
      "It's only used while 3D is on, and compared to the resolution in the game's own menu.");
  ImGui::TextUnformatted(
      "If the graphics card is the slow part, lower this or MSAA. If the processor is, that\n"
      "doesn't help: lower the game's frame rate or draw distance instead.");
}

void shortcuts_tab(Settings& s) {
  ImGui::Checkbox("Keyboard Shortcuts", &s.stereo_keyboard);
  ImGui::BeginDisabled(!s.stereo_keyboard);
  const std::pair<const char*, int*> keys[] = {{"3D On/Off", &s.stereo_key_toggle},
                                               {"Less Depth", &s.stereo_key_less},
                                               {"More Depth", &s.stereo_key_more},
                                               {"3D Screenshot", &s.stereo_key_screenshot}};
  for (const auto& [name, key] : keys) {
    ImGui::Combo(name, key, "None\0F1\0F2\0F3\0F4\0F5\0F6\0F7\0F8\0F9\0F10\0F11\0F12\0");
  }
  ImGui::EndDisabled();
  ImGui::Checkbox("Controller Shortcuts", &s.stereo_controller);
  ImGui::BeginDisabled(!s.stereo_controller);
  enum_combo("Button to Hold", s.stereo_hold_button, "R3\0L3\0Select / Share / View\0");
  ImGui::TextUnformatted(
      "Hold it and press the d-pad: up/down depth, left on/off, right screenshot");
  ImGui::EndDisabled();
  ImGui::SliderInt("Depth Step", &s.stereo_step, s.MIN_STEREO_STEP, s.MAX_STEREO_STEP, "%d%%",
                   CLAMP);
  hint("How much the depth changes for each press.");
  ImGui::Checkbox("Show Messages", &s.stereo_messages);
  hint("Shows what a shortcut did, at the top left of the screen.");
}

void setups_tab(Settings& s) {
  if (ImGui::Button("Copy Settings")) {
    ImGui::SetClipboardText(game_settings::stereo_to_text(s).c_str());
    g_share_result = "Copied. Paste it in a message to share your settings.";
  }
  ImGui::SameLine();
  if (ImGui::Button("Paste Settings")) {
    const char* text = ImGui::GetClipboardText();
    const Settings old = s;
    if (text && game_settings::stereo_from_text(text, s)) {
      remember(old, "Paste");
      g_share_result = "The copied settings are now used.";
    } else {
      g_share_result = "There are no copied 3D settings to paste.";
    }
  }
  ImGui::TextUnformatted(g_share_result.empty()
                             ? "To share your settings, or to use someone else's."
                             : g_share_result.c_str());
  ImGui::SeparatorText("Saved setups");
  for (int i = 0; i < s.STEREO_SLOTS; i++) {
    auto& slot = s.stereo_slots[i];
    ImGui::PushID(i);
    ImGui::AlignTextToFramePadding();
    ImGui::Text("Setup %d", i + 1);
    ImGui::SameLine();
    if (ImGui::Button("Save")) {
      remember(s, "Save", true);
      slot = game_settings::stereo_to_text(s);
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(slot.empty());
    if (ImGui::Button("Load")) {
      const Settings old = s;
      if (game_settings::stereo_from_text(std::string(slot), s)) {
        remember(old, "Load");
      }
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::TextUnformatted(slot.empty() ? "Empty" : "Saved");
    ImGui::PopID();
  }
}

}  // namespace

void draw_menu() {
  auto& s = Gfx::g_debug_settings;
  enum_combo("Mode", s.stereo_mode,
             "Off\0LeiaSR (glasses-free)\0Side-by-Side\0Red/Cyan Glasses\0Top-and-Bottom\0");
  ImGui::TextUnformatted(g_output.status().c_str());
  ImGui::BeginDisabled(!g_output.active());
  if (ImGui::Button("Quick Setup")) {
    g_setup_open = true;
    g_setup_step = 0;
  }
  ImGui::SameLine();
  if (ImGui::Button("3D Screenshot")) {
    g_output.request_screenshot();
  }
  ImGui::EndDisabled();
  ImGui::SameLine();
  if (ImGui::Button("Reset 3D Settings")) {
    remember(s, "Reset");
    game_settings::copy_stereo(Settings(), s);
  }

  ImGui::SameLine();
  ImGui::BeginDisabled(!g_undo_name);
  // the longest text, so that the next button doesn't move
  const float undo_width =
      ImGui::CalcTextSize("Undo Reset").x + ImGui::GetStyle().FramePadding.x * 2.f;
  if (ImGui::Button(fmt::format("Undo {}###undo", g_undo_name ? g_undo_name : "").c_str(),
                    ImVec2(undo_width, 0))) {
    if (g_undo_is_save) {
      s.stereo_slots = g_before.stereo_slots;
    } else {
      game_settings::copy_stereo(g_before, s);
    }
    g_undo_name = nullptr;
  }
  ImGui::EndDisabled();
  ImGui::SameLine();
  if (ImGui::Button("Copy Report")) {
    ImGui::SetClipboardText(g_output.report().c_str());
  }
  hint("Copies the details of the connection and your settings, for when something is wrong.");

  constexpr struct {
    const char* name;
    void (*draw)(Settings&);
  } TABS[] = {{"Depth", depth_tab}, {"Comfort", comfort_tab},     {"Head and Eyes", eyes_tab},
              {"Speed", speed_tab}, {"Shortcuts", shortcuts_tab}, {"My Setups", setups_tab}};
  // the same size for all of them, so that nothing jumps when another one is chosen
  const float em = ImGui::GetFontSize();
  if (ImGui::BeginTabBar("3D settings")) {
    for (const auto& tab : TABS) {
      if (ImGui::BeginTabItem(tab.name)) {
        ImGui::BeginChild("tab", ImVec2(46 * em, 23 * em));
        ImGui::PushItemWidth(22 * em);
        tab.draw(s);
        ImGui::PopItemWidth();
        ImGui::EndChild();
        ImGui::EndTabItem();
      }
    }
    ImGui::EndTabBar();
  }
}

void hide_setup() {
  g_output.set_test_picture(StereoOutput::TestPicture::NONE);
}

void draw_setup() {
  using Picture = StereoOutput::TestPicture;
  auto& s = Gfx::g_debug_settings;
  if (!s.stereo_setup_done && !g_setup_offered && g_output.active()) {
    g_setup_offered = true;
    g_setup_open = true;
    g_setup_step = 0;
  }
  auto picture = Picture::NONE;
  if (g_setup_open && g_output.active()) {
    constexpr int STEPS = 5;
    const auto* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    // the same size for each step, so that the buttons don't move
    const float em = ImGui::GetFontSize();
    ImGui::SetNextWindowSize(ImVec2(48 * em, 19 * em));
    if (ImGui::Begin("3D Setup", &g_setup_open,
                     ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse)) {
      ImGui::Text("Step %d of %d", g_setup_step + 1, STEPS);
      ImGui::Separator();
      switch (g_setup_step) {
        case 0:
          picture = Picture::EYES;
          ImGui::TextUnformatted(
              "Close one eye at a time. The green box at the top must only be visible to your\n"
              "left eye, and the purple one only to your right eye.\n\n"
              "With both eyes, the blue box at the bottom is behind the screen, the white one\n"
              "is on it, and the orange one is in front of it.\n\n"
              "If you see everything with both eyes, the display isn't in 3D mode:");
          ImGui::TextUnformatted(g_output.status().c_str());
          if (s.stereo_mode != Mode::LEIASR) {
            ImGui::Checkbox("Swap Eyes", &s.stereo_swap_eyes);
          }
          break;
        case 1:
          ImGui::TextUnformatted(
              "How big should the world look? Lower gives more depth, but can make it look like\n"
              "a model. If distant things look double, choose a higher number.");
          s.stereo_steady_scale = true;
          world_scale_slider(s);
          break;
        case 2:
          ImGui::TextUnformatted(
              "What should come out of the screen? With None, it's like looking through a window.\n"
              "The automatic distance adjusts itself to what is close.");
          ImGui::Checkbox("Automatic Screen Distance", &s.stereo_auto_convergence);
          ImGui::BeginDisabled(!s.stereo_auto_convergence);
          pop_out_combo(s);
          ImGui::EndDisabled();
          break;
        case 3:
          picture = Picture::HUD;
          ImGui::TextUnformatted(
              "Where should the HUD and menus be? The boxes at the top left show it.\n"
              "Choose what is easy to read while you look at the game.");
          hud_slider(s);
          break;
        default:
          ImGui::TextUnformatted(
              "Head tracking lets you move your head to look around things a bit. Try it, and\n"
              "leave it off if it feels wrong.");
          head_tracking(s, false);
          ImGui::Separator();
          ImGui::TextUnformatted(
              "There are keys and controller buttons to change 3D while you play. You can see and\n"
              "change them under Settings > Stereoscopic 3D > Shortcuts.");
          break;
      }
      const float buttons = ImGui::GetFrameHeight();
      ImGui::SetCursorPosY(ImGui::GetWindowHeight() - ImGui::GetStyle().WindowPadding.y - buttons);
      ImGui::BeginDisabled(g_setup_step == 0);
      if (ImGui::Button("Back", ImVec2(9 * em, 0))) {
        g_setup_step--;
      }
      ImGui::EndDisabled();
      ImGui::SameLine();
      const bool is_last = g_setup_step == STEPS - 1;
      if (ImGui::Button(is_last ? "Finish###next" : "Next###next", ImVec2(9 * em, 0))) {
        if (is_last) {
          g_setup_open = false;
        } else {
          g_setup_step++;
        }
      }
    }
    ImGui::End();
    if (!g_setup_open) {
      s.stereo_setup_done = true;  // also if it was closed early
      picture = Picture::NONE;
    }
  }
  g_output.set_test_picture(picture);
}

}  // namespace stereo
