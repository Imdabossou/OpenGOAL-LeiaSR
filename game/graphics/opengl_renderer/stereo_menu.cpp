#include "stereo_menu.h"

#include "game/graphics/gfx.h"
#include "game/graphics/opengl_renderer/stereo.h"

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
  enum_combo("Pop-Out", s.stereo_pop_out, "None\0A Little\0More\0");
  hint("How far near things come out of the screen, with the automatic distance.");
}

void hud_slider(Settings& s) {
  ImGui::SliderFloat("HUD Depth", &s.stereo_hud_depth, -s.MAX_STEREO_HUD_DEPTH,
                     s.MAX_STEREO_HUD_DEPTH, "%.3f", CLAMP);
  hint("0 is on the screen. Lower is in front of it, and higher is behind it.");
}

void head_tracking(Settings& s) {
  ImGui::BeginDisabled(!g_output.has_head_tracking());
  ImGui::Checkbox("Head Tracking (experimental)", &s.stereo_head_tracking);
  ImGui::EndDisabled();
  hint("Move your head to look around things, like through a window. Needs LeiaSR.");
  if (s.stereo_head_tracking) {
    ImGui::SliderFloat("Head Tracking Strength", &s.stereo_head_strength, 0.f, 1.f, "%.2f", CLAMP);
    if (g_output.has_head_tracking()) {
      ImGui::TextUnformatted(g_output.sees_eyes() ? "LeiaSR is following your eyes"
                                                  : "LeiaSR can't tell where your eyes are");
    }
  }
}

void ghosting(Settings& s) {
  ImGui::BeginDisabled(!g_output.has_ghosting_control());
  enum_combo("Ghosting Reduction", s.stereo_ghosting, "Automatic\0Off\0Fixed\0Follow Eyes\0");
  hint("For faint double images. Needs LeiaSR 1.39 or newer.");
  if (s.stereo_ghosting == StereoGhosting::FIXED ||
      s.stereo_ghosting == StereoGhosting::FOLLOW_EYES) {
    ImGui::BeginDisabled(!g_output.has_ghosting_strength());
    ImGui::SliderFloat("Reduction Strength", &s.stereo_ghosting_strength, 0.f, 2.f, "%.2f", CLAMP);
    ImGui::EndDisabled();
  }
  ImGui::EndDisabled();
}

void reset(Settings& s) {
  const Settings defaults;
  s.stereo_steady_scale = defaults.stereo_steady_scale;
  s.stereo_scale = defaults.stereo_scale;
  s.stereo_limit = defaults.stereo_limit;
  s.stereo_separation = defaults.stereo_separation;
  s.stereo_convergence = defaults.stereo_convergence;
  s.stereo_auto_convergence = defaults.stereo_auto_convergence;
  s.stereo_pop_out = defaults.stereo_pop_out;
  s.stereo_hide_edges = defaults.stereo_hide_edges;
  s.stereo_hud_depth = defaults.stereo_hud_depth;
  s.stereo_head_tracking = defaults.stereo_head_tracking;
  s.stereo_head_strength = defaults.stereo_head_strength;
  s.stereo_swap_eyes = defaults.stereo_swap_eyes;
  s.stereo_ghosting = defaults.stereo_ghosting;
  s.stereo_ghosting_strength = defaults.stereo_ghosting_strength;
  s.stereo_controller = defaults.stereo_controller;
}

}  // namespace

void draw_menu() {
  auto& s = Gfx::g_debug_settings;
  enum_combo("Mode", s.stereo_mode, "Off\0LeiaSR (glasses-free)\0Side-by-Side\0Red/Cyan Glasses\0");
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
    reset(s);
  }

  ImGui::SeparatorText("Depth");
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
    hint("The depth never gets stronger than this. Lower it if distant things look double.");
    ImGui::Text("Depth now: %.3f%s", g_output.separation(),
                g_output.is_limited() ? " (at the limit)" : "");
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
  ImGui::EndDisabled();
  ImGui::BeginDisabled(s.stereo_auto_convergence);
  float automatic = g_output.convergence();
  ImGui::SliderFloat("Screen Distance (m)",
                     s.stereo_auto_convergence ? &automatic : &s.stereo_convergence,
                     s.MIN_STEREO_CONVERGENCE, s.MAX_STEREO_CONVERGENCE, "%.1f",
                     CLAMP | ImGuiSliderFlags_Logarithmic);
  hint("Things at this distance are on the screen. Nearer things come out of it.");
  ImGui::EndDisabled();

  ImGui::SeparatorText("Picture");
  hud_slider(s);
  ImGui::Checkbox("Hide Edges (zooms in)", &s.stereo_hide_edges);
  hint("Zooms in to hide the left and right edges, where things can be missing for one eye.");
  if (s.stereo_mode != Mode::LEIASR) {
    ImGui::Checkbox("Swap Eyes", &s.stereo_swap_eyes);
  }

  ImGui::SeparatorText("LeiaSR");
  head_tracking(s);
  ghosting(s);
  if (s.stereo_mode == Mode::LEIASR) {
    if (ImGui::Button("Reconnect LeiaSR")) {
      g_output.retry_leiasr();
    }
    ImGui::SameLine();
    if (ImGui::Button("Copy Report")) {
      ImGui::SetClipboardText(g_output.report().c_str());
    }
  }

  ImGui::SeparatorText("Shortcuts");
  ImGui::TextUnformatted("F6 3D on/off, F7 less depth, F8 more depth, F9 3D screenshot");
  ImGui::Checkbox("Controller Shortcuts", &s.stereo_controller);
  ImGui::TextUnformatted(
      "Hold R3 and press the d-pad: up/down depth, left on/off, right 3D screenshot");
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
          head_tracking(s);
          ImGui::Separator();
          ImGui::TextUnformatted(
              "While you play: F6 3D on/off, F7 and F8 depth, F9 3D screenshot.\n"
              "Controller: hold R3 and press the d-pad.");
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
