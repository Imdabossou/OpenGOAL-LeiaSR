// Draws the 3D menu and goes through the setup by clicking its buttons. Saves pictures to look at.
#include <cstdio>
#include <vector>

#include "common/log/log.h"
#include "common/util/FileUtil.h"

#include "SDL3/SDL.h"
#include "game/graphics/gfx.h"
#include "game/graphics/opengl_renderer/stereo.h"
#include "game/graphics/opengl_renderer/stereo_menu.h"

#include "third-party/imgui/imgui.h"
#include "third-party/imgui/imgui_impl_opengl3.h"
#include "third-party/imgui/imgui_internal.h"

static int fails = 0, checks = 0;
#define CHECK(c)                                  \
  do {                                            \
    checks++;                                     \
    if (!(c)) {                                   \
      fails++;                                    \
      printf("FAIL line %d: %s\n", __LINE__, #c); \
    }                                             \
  } while (0)

int main(int, char** argv) {
  constexpr int W = 1280, H = 960;
  const fs::path work = argv[2];
  file_util::setup_project_path(fs::path(argv[1]));
  lg::initialize();
  SDL_Init(SDL_INIT_VIDEO);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
  auto* win = SDL_CreateWindow("t", W, H, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
  if (!win || !SDL_GL_CreateContext(win))
    return printf("GL: %s\n", SDL_GetError()), 2;
  gladLoadGLLoader((GLADloadproc)SDL_GL_GetProcAddress);
  ImGui::CreateContext();
  auto& io = ImGui::GetIO();
  io.IniFilename = nullptr;
  io.DisplaySize = ImVec2(W, H);
  ImGui_ImplOpenGL3_Init("#version 410 core");
  auto& set = Gfx::g_debug_settings;
  auto& out = stereo::g_output;

  auto frame = [&](bool menu) {
    out.begin_frame(W, H, true);
    out.present();
    ImGui_ImplOpenGL3_NewFrame();
    io.DeltaTime = 1 / 60.f;
    ImGui::NewFrame();
    stereo::draw_setup();
    if (menu) {
      ImGui::SetNextWindowPos(ImVec2(10, 10));
      ImGui::Begin("menu", nullptr, ImGuiWindowFlags_AlwaysAutoResize);
      stereo::draw_menu();
      ImGui::End();
    }
    ImGui::Render();
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, W, H);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
  };
  auto save = [&](const std::string& name) {
    std::vector<u32> data(W * H), flipped(W * H);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, data.data());
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++)
        flipped[y * W + x] = data[(H - 1 - y) * W + x] | 0xff000000;
    file_util::write_rgba_png(work / (name + ".png"), flipped.data(), W, H);
  };
  // the window, and the position of its last row of buttons
  auto window = [] {
    auto* w = ImGui::FindWindowByName("3D Setup");
    return w && w->WasActive ? w : nullptr;
  };
  // 0 is Back, and 1 is Next
  auto click = [&](int button) {
    auto* w = window();
    const auto pad = ImGui::GetStyle().WindowPadding;
    io.AddMousePosEvent(w->Pos.x + pad.x + (button * 9.5f + 4) * ImGui::GetFontSize(),
                        w->Pos.y + w->Size.y - pad.y - ImGui::GetFrameHeight() / 2);
    frame(false);
    io.AddMouseButtonEvent(0, true);
    frame(false);
    io.AddMouseButtonEvent(0, false);
    frame(false);
    frame(false);
  };

  using Picture = stereo::StereoOutput::TestPicture;
  frame(false);
  CHECK(!window());  // not in 2D
  set.stereo_mode = stereo::Mode::SIDE_BY_SIDE;
  for (int i = 0; i < 3; i++)
    frame(false);
  CHECK(window());  // opens by itself, the first time
  CHECK(out.message().find("Quick Setup") != std::string::npos);
  for (int step = 0; step < 5; step++) {
    CHECK(window());
    CHECK(out.m_test_picture == (step == 0   ? Picture::EYES
                                 : step == 3 ? Picture::HUD
                                             : Picture::NONE));
    save("setup-" + std::to_string(step + 1));
    CHECK(!set.stereo_setup_done);
    if (step == 2) {
      // there and back
      click(0);
      CHECK(window());
      click(1);
    }
    click(1);
  }
  frame(false);
  CHECK(!window() && set.stereo_setup_done && out.m_test_picture == Picture::NONE);
  for (int i = 0; i < 3; i++)
    frame(true);
  CHECK(!window());  // doesn't open again
  save("menu-steady");
  // each tab, by clicking on it. The buttons at the top must stay in the same place.
  {
    auto* menu = ImGui::FindWindowByName("menu");
    const auto size = menu->Size;
    auto* bar = ImGui::GetCurrentContext()->TabBars.TryGetMapData(0);
    CHECK(bar && bar->Tabs.Size == 6);
    for (int i = 0; bar && i < bar->Tabs.Size; i++) {
      const auto& tab = bar->Tabs[i];
      const ImVec2 at(bar->BarRect.Min.x + tab.Offset + tab.Width / 2, bar->BarRect.GetCenter().y);
      for (int step = 0; step < 4; step++) {
        io.AddMousePosEvent(at.x, at.y);
        if (step == 1 || step == 2)
          io.AddMouseButtonEvent(0, step == 1);
        frame(true);
      }
      CHECK(bar->SelectedTabId == bar->Tabs[i].ID);
      CHECK(menu->Size.x == size.x && menu->Size.y == size.y);
      auto* child = menu->DC.ChildWindows.Size ? menu->DC.ChildWindows[0] : nullptr;
      CHECK(child && child->ScrollMax.y == 0 && child->ScrollMax.x == 0);  // everything fits
      if (child)
        printf("tab %d uses %.0f x %.0f of %.0f x %.0f\n", i, child->ContentSize.x,
               child->ContentSize.y, child->Size.x, child->Size.y);
      save("menu-tab-" + std::to_string(i + 1));
    }
  }
  set.stereo_steady_scale = false;
  set.stereo_auto_convergence = true;
  set.stereo_head_tracking = true;
  set.stereo_ghosting = game_settings::StereoGhosting::FIXED;
  for (int i = 0; i < 3; i++)
    frame(true);
  save("menu-other");
  // the way the game shows it: a menu in a menu. It has to stay open while it's used.
  {
    bool shown = false;
    ImVec2 tabs[6], reset, undo;
    auto real_frame = [&](ImVec2 mouse, int button = -1) {
      io.AddMousePosEvent(mouse.x, mouse.y);
      if (button >= 0)
        io.AddMouseButtonEvent(0, button);
      out.begin_frame(W, H, true);
      out.present();
      ImGui_ImplOpenGL3_NewFrame();
      io.DeltaTime = 1 / 60.f;
      ImGui::NewFrame();
      shown = false;
      if (ImGui::BeginMainMenuBar()) {
        if (ImGui::BeginMenu("Settings")) {
          if (ImGui::BeginMenu("Stereoscopic 3D")) {
            shown = true;
            stereo::draw_menu();
            auto* bar = ImGui::GetCurrentContext()->TabBars.TryGetMapData(1);
            for (int i = 0; bar && i < std::min(bar->Tabs.Size, 6); i++) {
              tabs[i] = ImVec2(bar->BarRect.Min.x + bar->Tabs[i].Offset + bar->Tabs[i].Width / 2,
                               bar->BarRect.GetCenter().y);
            }
            // from the row of buttons above the tabs
            const float y = tabs[0].y - ImGui::GetFrameHeightWithSpacing();
            const float left = ImGui::GetWindowPos().x, em = ImGui::GetFontSize();
            reset = ImVec2(left + 20 * em, y);
            undo = ImVec2(left + 28.5f * em, y);
            ImGui::EndMenu();
          }
          ImGui::EndMenu();
        }
        ImGui::EndMainMenuBar();
      }
      ImGui::Render();
      glBindFramebuffer(GL_FRAMEBUFFER, 0);
      glClear(GL_COLOR_BUFFER_BIT);
      ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    };
    auto real_click = [&](ImVec2 at) {
      for (int button : {-1, 1, 0, -1})
        real_frame(at, button);
    };
    io.AddMousePosEvent(-1, -1);
    real_click(ImVec2(30, 8));
    for (int i = 0; i < 40 && !shown; i++)
      real_frame(ImVec2(40, 30));
    CHECK(shown);
    const ImVec2 first = tabs[0];
    for (int i : {1, 2, 3, 4, 5, 0}) {
      real_click(tabs[i]);
      CHECK(shown && tabs[0].x == first.x && tabs[0].y == first.y);
    }
    // a slider in the tab: World Scale or Depth is right below the first line
    const float before = set.stereo_separation;
    const float below = tabs[0].y + 2.1f * ImGui::GetFrameHeightWithSpacing();
    real_click(ImVec2(first.x + 60, below));
    CHECK(shown && set.stereo_separation != before);
    save("menu-real");
    // reset, and undo it
    const float changed = set.stereo_separation;
    set.stereo_slots[2] = "kept";
    real_click(reset);
    CHECK(shown && set.stereo_separation == set.DEFAULT_STEREO_SEPARATION);
    CHECK(set.stereo_slots[2] == "kept" && set.stereo_mode != stereo::Mode::OFF);
    real_click(undo);
    CHECK(shown && set.stereo_separation == changed);
    // save a setup, change something, and undo saving: the change must stay
    real_click(tabs[5]);
    const float em = ImGui::GetFontSize();
    const ImVec2 save_button(tabs[0].x + 4.5f * em,
                             tabs[0].y + 4 * ImGui::GetFrameHeightWithSpacing());
    real_click(save_button);
    CHECK(set.stereo_slots[0].starts_with("OpenGOAL 3D {"));
    set.stereo_separation = .055f;
    real_click(undo);
    CHECK(set.stereo_slots[0].empty() && set.stereo_slots[2] == "kept");
    CHECK(set.stereo_separation == .055f);
    save("menu-setups");
  }
  CHECK(glGetError() == GL_NO_ERROR);
  printf("%d checks, %d failed\n", checks, fails);
  fflush(stdout);
  _Exit(fails != 0);
}
