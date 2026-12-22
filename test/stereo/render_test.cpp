// Runs the game's real OpenGLRenderer on made-up frames, and checks that the two eyes never mix.
// Most buckets are empty. One is replaced with a painter that has a different color for each eye.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <regex>
#include <set>
#include <vector>

#include "common/custom_data/Tfrag3Data.h"
#include "common/log/log.h"
#include "common/util/FileUtil.h"
#include "common/util/Serializer.h"
#include "common/util/compress.h"
#include "common/versions/versions.h"

#include "SDL3/SDL.h"
#include "game/graphics/gfx.h"
#include "game/graphics/opengl_renderer/BlitDisplays.h"
#include "game/graphics/opengl_renderer/OpenGLRenderer.h"
#include "game/graphics/opengl_renderer/foreground/Merc2.h"
#include "game/graphics/opengl_renderer/stereo.h"
#include "game/runtime.h"

static int fails = 0, checks = 0;
#define CHECK(c, ...)      \
  do {                     \
    checks++;              \
    if (!(c)) {            \
      fails++;             \
      printf("FAIL: ");    \
      printf(__VA_ARGS__); \
      printf("\n");        \
    }                      \
  } while (0)

using Rgb = std::array<int, 3>;
static Rgb g_colors[2];
static int g_paints = 0;

// Two models that are both a square: a part of the ring in the menus, and something in the scene.
static const char* const MODELS[] = {"hud-ring-part-lod0", "test-lod0"};
static Merc2* g_merc = nullptr;  // draw the models if set
static const float MODEL_METERS = 2, MODEL_X[] = {-.4f, .4f}, MODEL_SIZE = .05f;
static const stereo::Projection MODEL_PROJECTION{true, -1.f, 2048.f, 4096.f, .8332f};

static void add_models(tfrag3::Level& level) {
  auto& merc = level.merc_data;
  DrawMode draw_mode, shiny;
  for (auto* m : {&draw_mode, &shiny}) {
    m->enable_depth_write();
    m->enable_zt();
    m->set_depth_test(GsTest::ZTest::GEQUAL);
    m->set_alpha_test(DrawMode::AlphaTest::ALWAYS);
    m->set_alpha_blend(DrawMode::AlphaBlend::SRC_0_DST_DST);
  }
  shiny.enable_ab();
  for (int i = 0; i < 4; i++) {
    auto& v = merc.vertices.emplace_back();
    memset(&v, 0, sizeof(v));
    v.pos[0] = i & 1 ? 1 : -1;
    v.pos[1] = i & 2 ? 1 : -1;
    v.normal[2] = 1;
    v.weights[0] = 1;
    memset(v.rgba, 255, 4);
    merc.indices.push_back(i);
  }
  for (auto* name : MODELS) {
    auto& model = merc.models.emplace_back();
    model.name = name;
    model.max_draws = 1;
    model.max_bones = 1;
    model.st_vif_add = 0;
    model.xyz_scale = model.st_magic = 1;
    auto& effect = model.effects.emplace_back();
    effect.has_envmap = true;
    effect.envmap_mode = shiny;
    effect.envmap_texture = 0;
    auto& draw = effect.all_draws.emplace_back();
    draw.mode = draw_mode;
    draw.first_index = 0;
    draw.index_count = 4;
    draw.num_triangles = 2;
  }
}

// what the game sends for a model. The first one is red and the second one is green, and the part
// for reflections is blue.
static std::vector<u8> model_packet(int i) {
  std::vector<u8> mem(1024);
  strcpy((char*)mem.data(), MODELS[i]);
  u32 at = 128;
  Merc2::VuLights lights{};
  lights.ambient = math::Vector4f(i == 0, i == 1, 0, 1);
  memcpy(&mem[at], &lights, sizeof(lights));
  at += sizeof(lights);
  mem[at + 1] = 0xff;  // only bone 0
  at += 128;
  const u32 matrix_at = 768;
  memcpy(&mem[at], &matrix_at, 4);
  at += 16;
  mem[at] = mem[at + 8] = mem[at + 16] = 1;  // the only effect
  at += 32;
  memset(&mem[at], 255, 4);
  mem[at] = mem[at + 1] = 0;
  // see merc2.vert
  Merc2::MercMat mat{};
  const float w = MODEL_METERS * MODEL_PROJECTION.w_per_meter;
  mat.tmat[0].x() = -MODEL_SIZE * 256 * w;
  mat.tmat[1].y() = -20 * w;
  mat.tmat[3] = math::Vector4f(MODEL_X[i] * 256 * w, 0,
                               (MODEL_PROJECTION.a + MODEL_PROJECTION.b / w) * w * 8388608, w) *
                -1.f;
  for (int k = 0; k < 3; k++)
    mat.nmat[k][k] = 1;
  memcpy(&mem[matrix_at], &mat, sizeof(mat));
  return mem;
}

static void draw_models(SharedRenderState* rs, ScopedProfilerNode& prof) {
  glDepthMask(GL_TRUE);
  glClearDepth(0);
  glClear(GL_DEPTH_BUFFER_BIT);
  math::Vector4f matrix[4];
  for (int i = 0; i < 4; i++) {
    matrix[i] = math::Vector4f::zero();
    matrix[i][i] = 1;
  }
  g_merc->switch_to_emerc(rs);
  for (auto* u : {&g_merc->m_emerc_uniforms, &g_merc->m_merc_uniforms}) {
    if (u == &g_merc->m_merc_uniforms)
      g_merc->switch_to_merc2(rs);
    glUniform4f(u->hvdf_offset, 2048, 2048, 8388608, 0);
    glUniform4f(u->fog, 1, 255, 255, 0);
    glUniformMatrix4fv(u->perspective_matrix, 1, GL_FALSE, matrix[0].data());
  }
  MercDebugStats stats{};
  // the ring is first and last, so what comes after it is checked as well
  for (int i : {0, 1, 0}) {
    const auto mem = model_packet(i);
    DmaTransfer transfer;
    transfer.data = mem.data();
    g_merc->handle_pc_model(transfer, rs, prof, &stats);
  }
  g_merc->flush_draw_buckets(rs, prof, &stats);
  CHECK(stats.num_missing_models == 0 && stats.num_draw_flush == 1, "models: %d missing, %d parts",
        stats.num_missing_models, stats.num_draw_flush);
}

struct Painter : BucketRenderer {
  Painter(int id) : BucketRenderer("test-painter", id) {}
  void render(DmaFollower& dma, SharedRenderState* rs, ScopedProfilerNode& prof) override {
    while (dma.current_tag_offset() != rs->next_bucket)
      dma.read_and_advance();
    const auto& c = g_colors[stereo::g_output.active() ? stereo::g_output.m_eye : 0];
    glBindFramebuffer(GL_FRAMEBUFFER, rs->render_fb);
    glColorMask(1, 1, 1, 1);
    glClearColor(c[0] / 255.f, c[1] / 255.f, c[2] / 255.f, .5f);
    glClear(GL_COLOR_BUFFER_BIT);
    if (g_merc)
      draw_models(rs, prof);
    g_paints++;
  }
  void draw_debug_window() override {}
};

// a chain where all buckets are empty, except for one that can have a PC_PORT command.
static std::vector<u8> make_chain(bool jak1,
                                  int buckets,
                                  int cmd_bucket,
                                  int cmd,
                                  u32 vif1,
                                  const PcZoomBlur& v) {
  std::vector<u8> mem((3 * buckets + 60) * 16);
  auto tag = [&](u32 at, DmaTag::Kind k, u32 qwc, u32 addr, u32 v0 = 0, u32 v1 = 0) {
    u64 t = qwc | ((u64)k << 28) | ((u64)addr << 32), vif = v0 | ((u64)v1 << 32);
    memcpy(&mem[at], &t, 8);
    memcpy(&mem[at + 8], &vif, 8);
  };
  const u32 base = jak1 ? 16 : 0, extra = base + (buckets + 2) * 16;
  if (jak1) {
    tag(0, DmaTag::Kind::CALL, 0, extra);
    tag(extra, DmaTag::Kind::CNT, 10, 0);
    tag(extra + 176, DmaTag::Kind::RET, 0, 0);
  }
  // an empty bucket: see EmptyBucketRenderer
  for (int i = 0; i < buckets + 1; i++) {
    const u32 at = base + i * 16, out = extra + 512 + i * 32;
    if (jak1) {
      tag(at, DmaTag::Kind::NEXT, 0, out);
      tag(out, DmaTag::Kind::CALL, 0, extra);
      tag(out + 16, DmaTag::Kind::NEXT, 0, at + 16);
    } else {
      tag(at, DmaTag::Kind::CNT, 0, 0);
    }
  }
  if (cmd) {
    const u32 at = extra + 256;
    tag(base + cmd_bucket * 16, DmaTag::Kind::NEXT, 0, at);
    tag(at, DmaTag::Kind::NEXT, 4, base + (cmd_bucket + 1) * 16,
        ((u32)VifCode::Kind::PC_PORT << 24) | cmd, vif1);
    memcpy(&mem[at + 16], &v, sizeof(v));
  }
  return mem;
}

static Rgb pixel(GLuint fbo, int x, int y) {
  u8 p[4];
  glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
  if (fbo)
    glReadBuffer(GL_COLOR_ATTACHMENT0);
  glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, p);
  return {p[0], p[1], p[2]};
}
static bool near(const Rgb& a, const Rgb& b, int tol = 3) {
  for (int i = 0; i < 3; i++)
    if (std::abs(a[i] - b[i]) > tol)
      return false;
  return true;
}

// The texture animator looks up its textures by name, so add a small one for each name in its
// source.
static void add_dummy_textures(tfrag3::Level& level, const fs::path& dir) {
  std::set<std::string> names, suffixes{""}, levels;
  const std::regex quoted("\"([^\" {}]+)\"");
  for (auto* file :
       {"TextureAnimator.cpp", "TextureAnimatorDefs.cpp", "TextureAnimatorDefsJak2.cpp",
        "TextureAnimatorDefsJak3.cpp", "TextureAnimatorDefsJakX.cpp"}) {
    const auto text = file_util::read_text_file(dir / file);
    for (std::sregex_iterator it(text.begin(), text.end(), quoted), end; it != end; ++it) {
      const std::string s = (*it)[1];
      (s[0] == '-' ? suffixes : s.find(".DGO") != std::string::npos ? levels : names).insert(s);
    }
  }
  for (auto& name : names) {
    auto& tex = level.textures.emplace_back();
    tex.w = tex.h = 8;  // a size that the pool makes when needed
    tex.data.resize(64, 0x80808080);
    tex.debug_name = name;
    for (auto& suffix : suffixes) {
      if (!suffix.empty() && names.count(name + suffix))
        continue;
      auto& idx = level.index_textures.emplace_back();
      idx.w = idx.h = 8;
      idx.index_data.resize(64);
      idx.color_table.fill(math::Vector4<u8>(128, 128, 128, 128));
      idx.name = name + suffix;
      idx.level_names.assign(levels.begin(), levels.end());
    }
  }
}

int main(int, char** argv) {
  file_util::setup_project_path(fs::path(argv[1]));
  // the renderer always loads the common data file, so make one with only dummy textures.
  const fs::path work = argv[2];
  setenv("XDG_CONFIG_HOME", (work / "config").c_str(), 1);
  {
    tfrag3::Level empty;
    add_dummy_textures(empty, fs::path(argv[1]) / "game/graphics/opengl_renderer");
    add_models(empty);
    Serializer ser;
    empty.serialize(ser);
    auto data = ser.get_save_result();
    auto packed = compression::compress_zstd(data.first, data.second);
    file_util::write_binary_file(work / "GAME.fr3", packed.data(), packed.size());
  }
  lg::initialize();
  if (!SDL_Init(SDL_INIT_VIDEO))
    return printf("SDL: %s\n", SDL_GetError()), 2;
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
  auto* win = SDL_CreateWindow("t", 640, 360, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
  if (!win || !SDL_GL_CreateContext(win))
    return printf("GL: %s\n", SDL_GetError()), 2;
  gladLoadGLLoader((GLADloadproc)SDL_GL_GetProcAddress);
  std::vector<u8> ee(128 * 1024 * 1024);
  g_ee_main_mem = ee.data();
  auto& mode = Gfx::g_debug_settings.stereo_mode;
  const Rgb red{200, 0, 0}, blue{0, 0, 200}, green{0, 200, 0}, gray{100, 100, 100};

  for (auto version :
       {GameVersion::Jak1, GameVersion::Jak2, GameVersion::Jak3, GameVersion::JakX}) {
    g_game_version = version;
    const int game = (int)version;
    auto pool = std::make_shared<TexturePool>(version);
    auto loader = std::make_shared<Loader>(work, 3);
    auto r = std::make_unique<OpenGLRenderer>(pool, loader, version);
    const int n = r->m_bucket_renderers.size(), paint_at = n / 2;
    r->m_bucket_renderers[paint_at] = std::make_unique<Painter>(paint_at);
    int blit = -1;
    for (int i = 0; i < n; i++)
      if (dynamic_cast<BlitDisplays*>(r->m_bucket_renderers[i].get()))
        blit = i;
    RenderOptions o;
    o.game_res_w = 320;
    o.game_res_h = 180;
    o.window_framebuffer_width = o.draw_region_width = 640;
    o.window_framebuffer_height = o.draw_region_height = 360;
    o.msaa_samples = 1;
    o.pmode_alp_register = 1;
    auto frame = [&](int cmd = 0, const PcZoomBlur& v = {}) {
      auto mem =
          make_chain(version == GameVersion::Jak1, n, blit, cmd, cmd == 0x10 ? 0x3300 : 0, v);
      r->render(DmaFollower(mem.data(), 0), o, nullptr, 0);
    };
    auto eye = [&](int k) {
      return pixel(stereo::g_output.m_fbo, k * o.window_framebuffer_width + 200, 100);
    };
    auto expect = [&](const char* what, Rgb l, Rgb rr) {
      const Rgb a = eye(0), b = eye(1);
      CHECK(near(a, l) && near(b, rr), "game %d %s: left %d %d %d, right %d %d %d", game, what,
            a[0], a[1], a[2], b[0], b[1], b[2]);
    };

    for (int msaa : {1, 4}) {
      o.msaa_samples = msaa;
      // this must not change anything here
      Gfx::g_debug_settings.stereo_auto_convergence = msaa == 4;
      // normal 2D
      mode = stereo::Mode::OFF;
      g_colors[0] = green;
      g_paints = 0;
      frame();
      CHECK(g_paints == 1, "game %d 2D drawn %d times", game, g_paints);
      CHECK(near(pixel(0, 320, 180), green), "game %d 2D window", game);
      CHECK(!r->m_second_eye_fbo_state.render_fbo, "game %d second buffer exists in 2D", game);
      // both eyes
      mode = stereo::Mode::SIDE_BY_SIDE;
      g_colors[0] = red;
      g_colors[1] = blue;
      g_paints = 0;
      frame();
      frame();
      CHECK(g_paints == 4, "game %d 3D drawn %d times", game, g_paints);
      expect("3D", red, blue);
      CHECK(near(pixel(0, 160, 180), red) && near(pixel(0, 480, 180), blue), "game %d window",
            game);
      CHECK(r->m_fbo_state.render_fbo == &r->m_fbo_state.resources.render_buffer &&
                r->m_second_eye_fbo_state.render_fbo ==
                    &r->m_second_eye_fbo_state.resources.render_buffer &&
                r->m_fbo_state.render_fbo->fbo_id != r->m_second_eye_fbo_state.render_fbo->fbo_id,
            "game %d buffers", game);
      if (blit >= 0) {
        // these mix in the previous frame. The other eye's color must never appear.
        // (slow time's data is only a float at the start, which is pos.x)
        PcZoomBlur blur{};
        blur.pos.x() = .5f;
        blur.color.fill(128);
        blur.alpha_current = .5f;
        for (int cmd : {0x13, 0x15}) {
          for (int i = 0; i < 4; i++) {
            frame(cmd, blur);
            const Rgb a = eye(0), b = eye(1);
            CHECK(a[2] <= 3 && b[0] <= 3 && a[0] > 20 && b[2] > 20,
                  "game %d blur %x ghost: left %d %d %d, right %d %d %d", game, cmd, a[0], a[1],
                  a[2], b[0], b[1], b[2]);
          }
          frame();
        }
        // pause: save the picture, then show it for a few frames while something else is drawn
        frame();
        frame(0x10);
        g_colors[0] = g_colors[1] = gray;
        for (int i = 0; i < 3; i++) {
          frame(0x11);
          expect("paused", red, blue);
        }
        // turned off during the pause: one image, and no crash
        mode = stereo::Mode::OFF;
        frame(0x11);
        mode = stereo::Mode::SIDE_BY_SIDE;
        frame(0x11);
        expect("paused, off and on", red, blue);
        // saved in 2D, then turned on
        mode = stereo::Mode::OFF;
        g_colors[0] = green;
        frame();
        frame(0x10);
        mode = stereo::Mode::SIDE_BY_SIDE;
        g_colors[0] = gray;
        frame(0x11);
        expect("saved in 2D", green, green);
        g_colors[0] = red;
        g_colors[1] = blue;
        frame();
      }
      // drawn smaller or larger, but shown at the same size
      for (int percent : {50, 150, 100}) {
        Gfx::g_debug_settings.stereo_resolution = percent;
        frame();
        CHECK(r->m_fbo_state.render_fbo->width == 320 * percent / 100 &&
                  r->m_second_eye_fbo_state.render_fbo->height == 180 * percent / 100,
              "game %d is %d wide", game, r->m_fbo_state.render_fbo->width);
        expect("other resolution", red, blue);
        if (blit >= 0) {
          // changed while the game is paused
          frame(0x10);
          g_colors[0] = g_colors[1] = gray;
          frame(0x11);
          expect("paused", red, blue);
          Gfx::g_debug_settings.stereo_resolution = 80;
          frame(0x11);
          frame(0x11);
          expect("resolution changed during a pause", red, blue);
          mode = stereo::Mode::OFF;
          frame(0x11);
          CHECK(near(pixel(0, 320, 180), red) || near(pixel(0, 320, 180), blue),
                "game %d is black when 3D is turned off during a pause", game);
          CHECK(r->m_fbo_state.render_fbo->width == 320, "game %d 2D resolution", game);
          mode = stereo::Mode::SIDE_BY_SIDE;
          g_colors[0] = red;
          g_colors[1] = blue;
          Gfx::g_debug_settings.stereo_resolution = percent;
          frame();
        }
      }
      // new window size
      o.window_framebuffer_width = o.draw_region_width = 600;
      o.game_res_w = 300;
      frame();
      expect("resized", red, blue);
      o.window_framebuffer_width = o.draw_region_width = 640;
      o.game_res_w = 320;
      frame();
      // screenshot of the window: the left eye, over its whole width
      o.save_screenshot = o.quick_screenshot = true;
      o.internal_res_screenshot = false;
      o.screenshot_path =
          (work / "shot-").string() + std::to_string(game) + "-" + std::to_string(msaa) + ".png";
      frame();
      GLenum e = glGetError();
      CHECK(e == GL_NO_ERROR, "game %d GL error %x", game, e);
      // 3D screenshot: both eyes, at full size
      o.save_screenshot = o.quick_screenshot = false;
      const auto shots = file_util::get_user_screenshots_dir(version);
      // must be the test's own folder, and not the one of a real game
      CHECK(shots.string().starts_with(work.string()), "screenshots go to %s", shots.c_str());
      std::set<fs::path> old_shots;
      if (fs::exists(shots)) {
        for (auto& entry : fs::directory_iterator(shots)) {
          old_shots.insert(entry.path());
        }
      }
      stereo::g_output.request_screenshot();
      frame();
      int found = 0;
      for (auto& entry : fs::directory_iterator(shots)) {
        if (old_shots.count(entry.path()))
          continue;
        const auto data = file_util::read_binary_file(entry.path());
        const u32 w = data.at(18) << 8 | data.at(19), h = data.at(22) << 8 | data.at(23);
        CHECK(w == 1280 && h == 360, "game %d 3D screenshot is %dx%d", game, w, h);
        found++;
      }
      CHECK(found == 1, "game %d has %d 3D screenshots", game, found);
      expect("after 3D screenshot", red, blue);
      e = glGetError();
      CHECK(e == GL_NO_ERROR, "game %d GL error %x", game, e);
      o.save_screenshot = o.quick_screenshot = true;
      // high resolution screenshot: 2D, then back to 3D
      g_paints = 0;
      o.internal_res_screenshot = true;
      o.screenshot_path =
          (work / "shot-hi-").string() + std::to_string(game) + "-" + std::to_string(msaa) + ".png";
      frame();
      glGetError();  // without MSAA, this reads from GL_FRONT, which isn't valid here. Also in 2D.
      CHECK(g_paints == 1, "game %d high resolution screenshot drawn %d times", game, g_paints);
      o.save_screenshot = o.quick_screenshot = o.internal_res_screenshot = false;
      frame();
      expect("after screenshot", red, blue);
      e = glGetError();
      CHECK(e == GL_NO_ERROR, "game %d GL error %x at the end", game, e);
    }
    if (version == GameVersion::Jak2 || version == GameVersion::Jak3) {
      // the ring in the menus has to be where 2D things are, and not where the scene is
      auto& set = Gfx::g_debug_settings;
      const auto old = set;
      auto& out = stereo::g_output;
      set.stereo_auto_convergence = set.stereo_steady_scale = false;
      set.stereo_separation = .05f;
      set.stereo_convergence = 10;
      g_colors[0] = g_colors[1] = {0, 0, 0};
      out.m_projection = MODEL_PROJECTION;
      // the middle of what has this color, from -1 to 1
      auto middle = [&](int k, int color) {
        std::vector<u8> row(640 * 4);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, out.m_fbo);
        glReadBuffer(GL_COLOR_ATTACHMENT0);
        glReadPixels(k * 640, 180, 640, 1, GL_RGBA, GL_UNSIGNED_BYTE, row.data());
        int first = -1, last = -1;
        for (int x = 0; x < 640; x++) {
          // only one of the models, together with its reflection
          if (row[x * 4 + color] > 60 && row[x * 4 + 2] > 60) {
            first = first < 0 ? x : first;
            last = x;
          }
        }
        CHECK(first >= 0 && std::abs(last - first + 1 - MODEL_SIZE * 640) <= 6,
              "game %d model %d eye %d is from %d to %d", game, color, k, first, last);
        return (first + last + 1) / 640.f - 1;
      };
      for (int msaa : {1, 4}) {
        o.msaa_samples = msaa;
        for (float hud : {0.f, .04f, -.03f}) {
          set.stereo_hud_depth = hud;
          for (bool scene_moves : {true, false}) {
            set.stereo_hide_edges = scene_moves;  // this zooms the scene, but not the menu
            g_merc = r->m_merc2.get();
            frame();
            g_merc = nullptr;
            for (int k = 0; k < 2; k++) {
              const float side = k ? 1 : -1;
              const float ring = middle(k, 0), scene = middle(k, 1);
              const float zoom = scene_moves ? 1.05f : 1;
              CHECK(std::fabs(ring - (MODEL_X[0] + side * hud)) < .012f,
                    "game %d ring at %f in eye %d, HUD depth %f", game, ring, k, hud);
              CHECK(std::fabs(scene - (MODEL_X[1] * zoom + side * .05f * (1 - 10 / MODEL_METERS))) <
                        .012f,
                    "game %d scene model at %f in eye %d", game, scene, k);
            }
          }
        }
        // the ring says nothing about how far away the scene is
        set.stereo_auto_convergence = true;
        out.clear_depth_fence();
        g_merc = r->m_merc2.get();
        frame();
        CHECK(!out.m_depth_fence, "game %d measured the ring", game);
        g_merc = nullptr;
        frame();
        CHECK(out.m_depth_fence, "game %d doesn't measure after the menu", game);
        out.clear_depth_fence();
        set.stereo_auto_convergence = false;
      }
      const GLenum e = glGetError();
      CHECK(e == GL_NO_ERROR, "game %d GL error %x with models", game, e);
      set = old;
    }
    printf("game %d: %d buckets, blit bucket %d\n", game, n, blit);
    fflush(stdout);
  }
  SDL_Delay(1000);  // screenshots are saved by another thread
  stereo::g_output.shutdown();
  printf("%d checks, %d failed\n", checks, fails);
  fflush(stdout);
  _Exit(fails != 0);
}
