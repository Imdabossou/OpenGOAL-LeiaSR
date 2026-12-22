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
  set.stereo_steady_scale = false;
  set.stereo_auto_convergence = true;
  set.stereo_head_tracking = true;
  set.stereo_ghosting = game_settings::StereoGhosting::FIXED;
  for (int i = 0; i < 3; i++)
    frame(true);
  save("menu-other");
  CHECK(glGetError() == GL_NO_ERROR);
  printf("%d checks, %d failed\n", checks, fails);
  fflush(stdout);
  _Exit(fails != 0);
}
