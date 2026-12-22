// Runs the game's real shaders on the GPU and compares each eye with a real off-axis camera.
#include "game/graphics/opengl_renderer/stereo.h"

#include <array>
#include <cmath>
#include <cstdio>

#include "common/log/log.h"
#include "common/util/FileUtil.h"

#include "SDL3/SDL.h"
#include "game/graphics/gfx.h"
#include "game/graphics/opengl_renderer/Shader.h"
#include "game/graphics/opengl_renderer/background/background_common.h"
using math::Vector4f;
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
static GLuint tfbo, vao, vbo;
static Vector4f run(GLuint prog, const float* vtx, int comps, int stride_floats = 0) {
  glUseProgram(prog);
  glBindVertexArray(vao);
  glBindBuffer(GL_ARRAY_BUFFER, vbo);
  glBufferData(GL_ARRAY_BUFFER, 16, vtx, GL_STREAM_DRAW);
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0, comps, GL_FLOAT, GL_FALSE, 0, nullptr);
  glBindBufferBase(GL_TRANSFORM_FEEDBACK_BUFFER, 0, tfbo);
  glEnable(GL_RASTERIZER_DISCARD);
  glBeginTransformFeedback(GL_POINTS);
  glDrawArrays(GL_POINTS, 0, 1);
  glEndTransformFeedback();
  glDisable(GL_RASTERIZER_DISCARD);
  Vector4f r;
  glBindBuffer(GL_TRANSFORM_FEEDBACK_BUFFER, tfbo);
  glGetBufferSubData(GL_TRANSFORM_FEEDBACK_BUFFER, 0, 16, r.data());
  return r;
}
static GLuint capture(Shader& s) {
  GLuint p = s.id();
  const char* v = "gl_Position";
  glTransformFeedbackVaryings(p, 1, &v, GL_INTERLEAVED_ATTRIBS);
  glLinkProgram(p);
  GLint ok;
  glGetProgramiv(p, GL_LINK_STATUS, &ok);
  CHECK(ok, "relink");
  glUniformBlockBinding(p, glGetUniformBlockIndex(p, "ub_stereo"), stereo::UNIFORM_BINDING);
  glUseProgram(p);
  for (int i = 1; i < 30; i++) {
    char n[16];
    snprintf(n, 16, "tex_T%d", i);
    int l = glGetUniformLocation(p, n);
    if (l >= 0)
      glUniform1i(l, i);
  }
  return p;
}
std::array<math::Vector4f, 4> make_new_cam_mat(const Vector4f cam_T_w[4],
                                               const Vector4f persp[4],
                                               float fog_constant,
                                               float hvdf_z);
static void cam_uniforms(const GoalBackgroundCameraData& c, GLuint id) {
  glUseProgram(id);
  auto m = make_new_cam_mat(c.rot, c.perspective, c.fog.x(), c.hvdf_off.z());
  glUniformMatrix4fv(glGetUniformLocation(id, "pc_camera"), 1, GL_FALSE, m[0].data());
  glUniform4fv(glGetUniformLocation(id, "cam_trans"), 1, c.trans.data());
  glUniform4fv(glGetUniformLocation(id, "hvdf_offset"), 1, c.hvdf_off.data());
}
int main(int, char** argv) {
  file_util::setup_project_path(fs::path(argv[1]));
  lg::initialize();
  if (!SDL_Init(SDL_INIT_VIDEO)) {
    printf("SDL: %s\n", SDL_GetError());
    return 2;
  }
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
  auto* win = SDL_CreateWindow("t", 640, 360, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
  auto ctx = win ? SDL_GL_CreateContext(win) : nullptr;
  if (!ctx) {
    printf("GL: %s\n", SDL_GetError());
    return 2;
  }
  gladLoadGLLoader((GLADloadproc)SDL_GL_GetProcAddress);
  printf("GL %s | %s\n", glGetString(GL_VERSION), glGetString(GL_RENDERER));
  // 1. all shaders of all games compile and are bound to the right slot
  for (auto v : {GameVersion::Jak1, GameVersion::Jak2, GameVersion::Jak3, GameVersion::JakX}) {
    ShaderLibrary lib(v);
    int n = 0;
    for (int i = 0; i < (int)ShaderId::MAX_SHADERS; i++) {
      GLuint p = lib[(ShaderId)i].id(), idx = glGetUniformBlockIndex(p, "ub_stereo");
      if (idx == GL_INVALID_INDEX)
        continue;
      GLint b;
      glGetActiveUniformBlockiv(p, idx, GL_UNIFORM_BLOCK_BINDING, &b);
      n++;
      CHECK(b == stereo::UNIFORM_BINDING, "shader %d bound to %d", i, b);
    }
    printf("game %d: shaders ok, %d use stereo\n", (int)v, n);
  }
  glGenVertexArrays(1, &vao);
  glGenBuffers(1, &vbo);
  glGenBuffers(1, &tfbo);
  glBindBuffer(GL_TRANSFORM_FEEDBACK_BUFFER, tfbo);
  glBufferData(GL_TRANSFORM_FEEDBACK_BUFFER, 16, nullptr, GL_STREAM_READ);
  // 2. the camera, as in update-math-camera (jak 1)
  const float d = 1024, f = 40960000, xr = std::tan(0.5f * 64.f * M_PI / 180), yr = xr * .75f;
  const float fmin = 150, fmax = 255, fs = 40960, fe = 819200;
  const float half = -0.5f * (16760631.f - 100.f), slope = half / (d * (f - d)),
              fogs = d * (fmin - fmax) / (fe - fs);
  GoalBackgroundCameraData c{};
  for (int i = 0; i < 4; i++) {
    c.rot[i].fill(0);
    c.perspective[i].fill(0);
  }
  for (int i = 0; i < 4; i++)
    c.rot[i][i] = 1;
  c.trans = Vector4f(0, 0, 0, 1);
  const float FOG = fogs;  // pfog0 is the fog slope
  c.perspective[0][0] = -256.f / (xr * d);
  c.perspective[1][1] = -112.f / (yr * d);
  c.perspective[2][2] = (f + d) * slope;
  c.perspective[2][3] = fogs / d;
  c.perspective[3][2] = -2 * slope * f * d;
  c.hvdf_off =
      Vector4f(2048, 2048, 0.5f * (16760631.f + 100.f), (fe * fmax - fs * fmin) / (fe - fs));
  c.fog = Vector4f(FOG, fmin, fmax, 0);
  auto proj = stereo::projection_from_camera(c);
  CHECK(proj.valid, "projection");
  printf("a=%g b=%g w/m=%g\n", proj.a, proj.b, proj.w_per_meter);
  // 3. compare
  auto& set = Gfx::g_debug_settings;
  set.stereo_mode = stereo::Mode::SIDE_BY_SIDE;
  set.stereo_separation = .02f;
  set.stereo_convergence = 5;
  set.stereo_steady_scale = false;
  set.stereo_setup_done = true;
  CHECK(std::fabs(proj.tan_x - xr) < 1e-4, "tan %f", proj.tan_x);
  ShaderLibrary lib(GameVersion::Jak1);
  auto& out = stereo::g_output;
  GLuint world = capture(lib[ShaderId::TFRAG3]), pre = capture(lib[ShaderId::DIRECT_BASIC]),
         oce = capture(lib[ShaderId::OCEAN_COMMON]);
  CHECK(out.begin_frame(1280, 720, true), "begin_frame");
  out.set_projection(c);
  float worst = 0, worst_pre = 0;
  for (bool keep : {true, false})
    for (float m : {0.3f, 1.f, 5.f, 20.f, 300.f, 9000.f})
      for (float side : {-.6f, 0.f, .45f}) {
        float z = m * 4096.f, p[4] = {side * xr * z, .2f * yr * z, z, 0};
        set.stereo_hide_edges = keep;
        out.begin_frame(1280, 720, true);
        float x[3];
        for (int k = 0; k < 3; k++) {
          if (k == 2)
            out.set_scene_shift(false);
          else
            out.begin_eye(k);
          cam_uniforms(c, world);
          Vector4f r = run(world, p, 3);
          x[k] = r.x() / r.w();
          CHECK(r.w() > 0, "w>0");
          // what the game would send if it had transformed this itself
          float zg = (r.z() / r.w() + 1) / 2, q[4];
          out.set_scene_shift(false);
          Vector4f flat = run(world, p, 3);
          float fx = flat.x() / flat.w(), fy = flat.y() / flat.w();
          const float zoom = keep && k != 2 ? 1.02f : 1.f;
          const float y = r.y() / r.w();
          worst = std::max(worst, std::fabs(fy * zoom - y));
          if (k != 2)
            out.begin_eye(k);
          q[0] = fx / 16 + .5f;
          q[1] = -fy / 32 / (512.f / 448) + .5f;
          q[2] = zg;
          for (GLuint pr : {pre, oce}) {
            Vector4f o = run(pr, q, 3);
            worst_pre = std::max(worst_pre, std::fabs(o.x() / o.w() - x[k]));
            worst_pre = std::max(worst_pre, std::fabs(o.y() / o.w() - y));
          }
        }
        for (int k = 0; k < 2; k++) {
          float e = k ? 1 : -1, want = x[2] * (keep ? 1.02f : 1.f) + e * .02f * (1 - 5 / m);
          worst = std::max(worst, std::fabs(want - x[k]));
        }
        if (side == 0 && keep)
          printf("%7.1f m: disparity %+.4f %s\n", m, x[1] - x[0],
                 m < 5   ? "(in front)"
                 : m > 5 ? "(behind)"
                         : "(on screen)");
      }
  printf("max error, in 4K pixels: world %.4f, pre-transformed %.4f\n", worst * 1920,
         worst_pre * 1920);
  CHECK(worst * 1920 < .25f, "world error");
  CHECK(worst_pre * 1920 < .25f, "pre error");
  set.stereo_hide_edges = true;
  out.begin_frame(1280, 720, true);
  // 4. 2D things on top don't move, neither do flat buckets, and off means exactly unchanged
  out.begin_eye(1);
  float hud[4] = {.52f, .5f, 16777215.f / 16777216.f, 0};
  Vector4f h = run(pre, hud, 3);
  CHECK(std::fabs(h.x() - .32f) < 1e-5, "hud moved: %f", h.x());
  hud[1] = .51f;
  const float hud_y = run(pre, hud, 3).y();
  hud[2] = .5f;
  const float scene_y = run(pre, hud, 3).y();
  CHECK(std::fabs(hud_y) > .1f && std::fabs(scene_y - hud_y * 1.02f) < 1e-5, "hud %f, scene %f",
        hud_y, scene_y);
  out.set_scene_shift(false);
  float q[4] = {.52f, .5f, .3f, 0};
  CHECK(std::fabs(run(pre, q, 3).x() - .32f) < 1e-5, "flat moved");
  // 4b. screen texture coordinates land where the shifted object is
  {
    GLuint g = lib[ShaderId::GLOW_DEPTH_COPY].id();
    const char* v = "tex_coord";
    glTransformFeedbackVaryings(g, 1, &v, GL_INTERLEAVED_ATTRIBS);
    glLinkProgram(g);
    glUniformBlockBinding(g, glGetUniformBlockIndex(g, "ub_stereo"), stereo::UNIFORM_BINDING);
    for (float zn : {-.99f, -.5f, .3f})
      for (int k = 0; k < 4; k++) {
        set.stereo_hide_edges = k < 2;
        out.begin_frame(1280, 720, true);
        out.m_head = {.4f, -.7f};
        out.begin_eye(k % 2);
        float u = .7f;
        float a[4] = {0, 0, (zn + 1) * 8388608.f, 0};
        glUseProgram(g);
        glBindVertexArray(vao);
        glDisableVertexAttribArray(2);
        glVertexAttrib2f(2, u * 512, 100);
        Vector4f r = run(g, a, 3);
        float b[4] = {(u * 2 - 1) / 16 + .5f, .5f, (zn + 1) / 2, 0};
        Vector4f o = run(pre, b, 3);
        CHECK(std::fabs(r.x() - (o.x() + 1) / 2) < 1e-4, "screen u %f vs %f", r.x(),
              (o.x() + 1) / 2);
        const float v = 1 - 100 / 448.f, zoom = k < 2 ? 1.02f : 1.f;
        // the same point, as a vertex. The shader's own vertical scale is 512 / 448.
        float vb[4] = {.5f, .5f - (v * 2 - 1) / 32 / (512.f / 448), (zn + 1) / 2, 0};
        Vector4f vo = run(pre, vb, 3);
        CHECK(std::fabs(r.y() - (vo.y() + 1) / 2) < 1e-4, "screen v %f vs %f", r.y(),
              (vo.y() + 1) / 2);
        CHECK(std::fabs(vo.y() - (v * 2 - 1) * zoom) > 1e-4, "no vertical shift");
      }
    out.m_head = {0, 0};
    set.stereo_hide_edges = false;
  }
  // 5. each eye goes in its own half, and is shown on the correct side
  for (int k = 0; k < 2; k++) {
    out.begin_eye(k);
    glBindFramebuffer(GL_FRAMEBUFFER, out.output_fbo());
    glEnable(GL_SCISSOR_TEST);
    glScissor(out.output_x(), 0, 1280, 720);
    glClearColor(k ? 0 : 1, 0, k ? 1 : 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glDisable(GL_SCISSOR_TEST);
  }
  u8 px[2][4];
  glBindFramebuffer(GL_FRAMEBUFFER, out.output_fbo());
  glReadPixels(100, 100, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px[0]);
  glReadPixels(2000, 100, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px[1]);
  CHECK(px[0][0] == 255 && px[0][2] == 0 && px[1][0] == 0 && px[1][2] == 255, "eye halves");
  out.present();
  // 5b. automatic screen distance, on a picture with things at known distances
  {
    const auto depth_at = [&](float m) {
      return (proj.a + proj.b / (m * proj.w_per_meter) + 1) / 2;
    };
    GLuint fbo, rbo[2];
    glGenFramebuffers(1, &fbo);
    glGenRenderbuffers(2, rbo);
    // each part covers the full height, from x to 640
    struct Part {
      int x;
      double depth;
    };
    auto frames = [&](int samples, std::vector<Part> parts, int count) {
      glBindFramebuffer(GL_FRAMEBUFFER, fbo);
      glBindRenderbuffer(GL_RENDERBUFFER, rbo[samples > 1]);
      if (samples > 1)
        glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_DEPTH24_STENCIL8, 640, 360);
      else
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, 640, 360);
      glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER,
                                rbo[samples > 1]);
      glDrawBuffer(GL_NONE);
      glDepthMask(GL_TRUE);
      glEnable(GL_SCISSOR_TEST);
      for (auto& part : parts) {
        glScissor(part.x, 0, 640 - part.x, 360);
        glClearDepth(part.depth);
        glClear(GL_DEPTH_BUFFER_BIT);
      }
      for (int i = 0; i < count; i++) {
        out.m_convergence_time = SDL_GetTicks() - 50;  // 20 fps
        out.begin_frame(1280, 720, true);
        out.begin_eye(0);
        out.set_projection(c);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glScissor(3, 4, 5, 6);
        glEnable(GL_SCISSOR_TEST);
        out.capture_depth(fbo, 640, 360, samples > 1);
        GLint bound, box[4];
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &bound);
        glGetIntegerv(GL_SCISSOR_BOX, box);
        CHECK(bound == (GLint)fbo && glIsEnabled(GL_SCISSOR_TEST) && box[0] == 3, "state");
        glFinish();
      }
    };
    auto close_to = [&](float want) { return std::fabs(out.convergence() / want - 1) < .02f; };
    set.stereo_convergence = 7;
    frames(1, {{0, depth_at(20)}}, 5);
    CHECK(out.convergence() == 7 && !out.m_depth_fence, "manual %f", out.convergence());
    set.stereo_auto_convergence = true;
    set.stereo_pop_out = game_settings::StereoPopOut::MORE;
    for (int samples : {1, 4}) {
      // everything at one distance
      for (float m : {2.f, 10.f, 30.f}) {
        frames(samples, {{0, depth_at(m)}}, 150);
        CHECK(close_to(m * 1.2f), "auto %f for %f, %d samples", out.convergence(), m, samples);
      }
      // the near part is used, but not if it's tiny
      frames(samples, {{0, depth_at(30)}, {400, depth_at(5)}}, 150);
      CHECK(close_to(6), "near part: %f", out.convergence());
      frames(samples, {{0, depth_at(20)}, {535, depth_at(3)}}, 150);
      CHECK(close_to(24), "tiny part: %f", out.convergence());
      // only the background or 2D things: keep it
      frames(samples, {{0, 0.}}, 30);
      CHECK(close_to(24), "background: %f", out.convergence());
      frames(samples, {{0, 1.}}, 30);
      CHECK(close_to(24), "2D: %f", out.convergence());
      // limits
      frames(samples, {{0, depth_at(900)}}, 200);
      CHECK(close_to(50) && out.convergence() <= 50, "far limit: %f", out.convergence());
      frames(samples, {{0, depth_at(.3f)}}, 200);
      CHECK(close_to(.5f) && out.convergence() >= .5f, "near limit: %f", out.convergence());
    }
    // smooth: no jump, and quicker when something gets close
    frames(1, {{0, depth_at(10)}}, 200);
    // the distance is always from the frame before, so the first step still uses the old one
    frames(1, {{0, depth_at(2)}}, 1);
    float last = out.convergence(), biggest = 0;
    int steps_near = 0, steps_far = 0;
    for (; !close_to(2.4f) && steps_near < 300; steps_near++) {
      frames(1, {{0, depth_at(2)}}, 1);
      CHECK(out.convergence() <= last, "overshoot");
      biggest = std::max(biggest, last / out.convergence());
      last = out.convergence();
    }
    for (; !close_to(12) && steps_far < 300; steps_far++)
      frames(1, {{0, depth_at(10)}}, 1);
    printf("automatic: %.2f s to get closer, %.2f s to get further, biggest step %.0f%%\n",
           steps_near * .05f, steps_far * .05f, (biggest - 1) * 100);
    CHECK(biggest < 1.45f && steps_near < 30 && steps_far > steps_near && steps_far < 90, "speed");
    // a camera cut: jump there with the first picture after it, and not before
    frames(1, {{0, depth_at(10)}}, 200);
    CHECK(close_to(12), "before cut");
    c.trans.x() += 20 * 4096;
    frames(1, {{0, depth_at(2)}}, 1);
    CHECK(close_to(12), "cut used an old picture: %f", out.convergence());
    frames(1, {{0, depth_at(2)}}, 1);
    CHECK(close_to(2.4f), "cut: %f", out.convergence());
    // normal movement isn't a cut
    c.trans.x() += .8f * 4096;
    frames(1, {{0, depth_at(10)}}, 2);
    CHECK(out.convergence() < 4, "moving: %f", out.convergence());
    // turned around in one frame
    frames(1, {{0, depth_at(2)}}, 200);
    const auto old_rot = c.rot[2][2];
    c.rot[2][2] = -1;
    frames(1, {{0, depth_at(10)}}, 2);
    CHECK(close_to(12), "turned: %f", out.convergence());
    c.rot[2][2] = old_rot;
    // how far things come out: 2% of the picture at 3 m, and the rest at 20 m
    for (auto [pop, want] : {std::pair(game_settings::StereoPopOut::NONE, 2.7f),
                             std::pair(game_settings::StereoPopOut::LITTLE, 20.f),
                             std::pair(game_settings::StereoPopOut::MORE, 24.f)}) {
      set.stereo_pop_out = pop;
      frames(1, {{0, depth_at(20)}, {535, depth_at(3)}}, 200);
      CHECK(close_to(want), "pop-out %d: %f", (int)pop, out.convergence());
    }
    set.stereo_pop_out = game_settings::StereoPopOut::CUSTOM;
    set.stereo_pop_out_custom = .5f;
    frames(1, {{0, depth_at(20)}, {535, depth_at(3)}}, 200);
    CHECK(close_to(10), "custom: %f", out.convergence());
    // slower, and no jump for camera cuts
    set.stereo_pop_out_custom = 1;
    frames(1, {{0, depth_at(10)}}, 200);
    set.stereo_auto_speed = .1f;
    set.stereo_auto_cuts = false;
    c.trans.x() += 50 * 4096;
    frames(1, {{0, depth_at(2)}}, 4);
    CHECK(out.convergence() > 8, "slow: %f", out.convergence());
    set.stereo_auto_speed = 1;
    set.stereo_auto_cuts = true;
    // the nearest thing is never in front of the screen with None
    set.stereo_pop_out = game_settings::StereoPopOut::NONE;
    frames(1, {{0, depth_at(6)}}, 200);
    CHECK(out.convergence() < 6, "none: %f", out.convergence());
    // off again: exactly the manual value
    set.stereo_auto_convergence = false;
    out.begin_frame(1280, 720, true);
    CHECK(out.convergence() == 7, "manual again");
    set.stereo_convergence = 5;
    glDeleteFramebuffers(1, &fbo);
    glDeleteRenderbuffers(2, rbo);
    glDisable(GL_SCISSOR_TEST);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
  }
  // 5c. keys
  {
    out.toggle();
    CHECK(set.stereo_mode == stereo::Mode::OFF && out.message() == "3D off", "key off");
    out.begin_frame(1280, 720, true);
    out.toggle();
    CHECK(set.stereo_mode == stereo::Mode::SIDE_BY_SIDE && out.message() == "3D on", "key on");
    set.stereo_separation = .02f;
    out.change_depth(1);
    CHECK(std::fabs(set.stereo_separation - .022f) < 1e-6 && out.message() == "3D depth: 0.022",
          "key depth %s", out.message().c_str());
    out.change_depth(100);
    CHECK(set.stereo_separation == set.MAX_STEREO_SEPARATION, "key depth max");
    out.change_depth(-100);
    CHECK(set.stereo_separation == 0, "key depth min");
    set.stereo_separation = .02f;
    out.m_message_end = 0;
    CHECK(out.message().empty(), "message stays");
    set.stereo_steady_scale = true;
    out.change_depth(1);
    CHECK(std::fabs(set.stereo_scale - 1 / 1.1f) < 1e-5, "key scale %f", set.stereo_scale);
    out.change_depth(-1);
    CHECK(std::fabs(set.stereo_scale - 1) < 1e-5, "key scale back");
    // controller
    bool allow_shortcuts = true;
    auto pad = [&](int button, bool down) {
      SDL_Event e = {};
      e.type = down ? SDL_EVENT_GAMEPAD_BUTTON_DOWN : SDL_EVENT_GAMEPAD_BUTTON_UP;
      e.gbutton.button = button;
      return out.handle_controller_event(e, allow_shortcuts);
    };
    const int UP = SDL_GAMEPAD_BUTTON_DPAD_UP, LEFT = SDL_GAMEPAD_BUTTON_DPAD_LEFT,
              R3 = SDL_GAMEPAD_BUTTON_RIGHT_STICK;
    CHECK(!pad(UP, true) && !pad(R3, true) && !pad(UP, false), "pressed before R3");
    CHECK(set.stereo_scale == 1, "used without R3");
    CHECK(pad(UP, true) && set.stereo_scale < .95f, "R3 and up");
    CHECK(!pad(R3, false) && pad(UP, false) && !pad(UP, true) && !pad(UP, false), "after R3");
    pad(R3, true);
    CHECK(pad(LEFT, true) && set.stereo_mode == stereo::Mode::OFF && pad(LEFT, false), "toggle");
    CHECK(!pad(SDL_GAMEPAD_BUTTON_SOUTH, true), "other button");
    out.toggle();
    // another button to hold
    pad(R3, false);
    set.stereo_hold_button = game_settings::StereoHoldButton::SELECT;
    pad(R3, true);
    CHECK(!pad(UP, true) && !pad(UP, false), "R3 isn't used now");
    pad(R3, false);
    pad(SDL_GAMEPAD_BUTTON_BACK, true);
    CHECK(pad(UP, true) && pad(UP, false), "select");
    pad(SDL_GAMEPAD_BUTTON_BACK, false);
    set.stereo_hold_button = game_settings::StereoHoldButton::R3;
    pad(R3, true);
    // chosen while the old one is held
    set.stereo_hold_button = game_settings::StereoHoldButton::L3;
    pad(R3, false);
    CHECK(!pad(UP, true) && !pad(UP, false), "the old button is stuck");
    set.stereo_hold_button = game_settings::StereoHoldButton::R3;
    pad(R3, true);
    // function keys
    set.stereo_scale = 1;
    set.stereo_step = 25;
    out.handle_function_key(8, true);
    CHECK(std::fabs(set.stereo_scale - .8f) < 1e-5, "step %f", set.stereo_scale);
    set.stereo_key_more = 11;
    out.handle_function_key(8, false);
    CHECK(std::fabs(set.stereo_scale - .8f) < 1e-5, "old key");
    out.handle_function_key(11, false);
    CHECK(std::fabs(set.stereo_scale - .64f) < 1e-5, "new key");
    set.stereo_keyboard = false;
    out.handle_function_key(11, false);
    out.handle_function_key(6, false);
    CHECK(std::fabs(set.stereo_scale - .64f) < 1e-5 && set.stereo_mode != stereo::Mode::OFF,
          "keys are off");
    set.stereo_keyboard = true;
    out.handle_function_key(6, true);
    CHECK(set.stereo_mode != stereo::Mode::OFF, "3D flickers while the key is held");
    set.stereo_messages = false;
    out.set_message("test");
    CHECK(out.message().empty(), "messages are off");
    set.stereo_messages = true;
    set.stereo_key_more = 8;
    set.stereo_step = 10;
    // while a button is being assigned: not used, but R3 is still followed
    allow_shortcuts = false;
    CHECK(!pad(UP, true) && !pad(UP, false) && !pad(R3, false), "assigning");
    allow_shortcuts = true;
    CHECK(!pad(UP, true) && !pad(UP, false), "R3 was released");
    pad(R3, true);
    set.stereo_controller = false;
    CHECK(!pad(UP, true) && !pad(UP, false), "disabled");
    set.stereo_controller = true;
    pad(R3, false);
    set.stereo_scale = 1;
    // settings are kept
    const game_settings::DebugSettings before = set;
    set.stereo_auto_convergence = set.stereo_hide_edges = set.stereo_head_tracking = true;
    set.stereo_swap_eyes = true;
    set.stereo_steady_scale = set.stereo_controller = false;
    set.stereo_scale = 1.7f;
    set.stereo_limit = .033f;
    set.stereo_hud_depth = -.011f;
    set.stereo_head_strength = .8f;
    set.stereo_ghosting_strength = 1.3f;
    set.stereo_pop_out = game_settings::StereoPopOut::LITTLE;
    set.stereo_ghosting = game_settings::StereoGhosting::FOLLOW_EYES;
    set.stereo_last_mode = stereo::Mode::ANAGLYPH;
    set.stereo_limit_near = set.stereo_messages = true;
    set.stereo_near_limit = .071f;
    set.stereo_cutscene_depth = .4f;
    set.stereo_auto_cuts = set.stereo_head_vertical = set.stereo_keyboard = false;
    set.stereo_head_recenter = false;
    set.stereo_head_center_time = 44;
    set.stereo_head_range = .09f;
    set.stereo_head_smoothing = 2.5f;
    set.stereo_pop_out_custom = 3.1f;
    set.stereo_auto_speed = 2.2f;
    set.stereo_eye_delay = 3;
    set.stereo_resolution = 65;
    set.stereo_step = 7;
    set.stereo_key_toggle = 0;
    set.stereo_key_less = 1;
    set.stereo_key_more = 12;
    set.stereo_key_screenshot = 3;
    set.stereo_hold_button = game_settings::StereoHoldButton::SELECT;
    set.stereo_slots = {"a", "", "c", "", ""};
    const nlohmann::json j = set;
    // each 3D setting is different from the default, so none is forgotten here
    for (const nlohmann::json defaults = game_settings::DebugSettings();
         const auto& [name, value] : j.items()) {
      if (name.starts_with("stereo_") && name != "stereo_mode" && name != "stereo_separation" &&
          name != "stereo_convergence" && name != "stereo_setup_done" &&
          name != "stereo_messages") {
        CHECK(value != defaults.at(name), "%s is the default", name.c_str());
      }
    }

    const nlohmann::json again = j.get<game_settings::DebugSettings>();
    CHECK(j == again, "saved settings");
    // share them
    {
      using game_settings::stereo_from_text;
      using game_settings::stereo_to_text;
      set.stereo_separation = .031f;
      const game_settings::DebugSettings sender = set;
      const auto text = stereo_to_text(sender);
      printf("shared: %s\n", text.c_str());
      game_settings::DebugSettings other;
      other.stereo_mode = stereo::Mode::ANAGLYPH;
      other.stereo_swap_eyes = false;
      other.stereo_resolution = 150;
      other.stereo_slots[1] = "mine";
      other.stereo_head_range = .02f;
      other.imgui_font_scale = 2;
      CHECK(stereo_from_text("he says:\n" + text + "\n thanks {}", other), "paste");
      CHECK(stereo_to_text(other) == text, "after paste: %s", stereo_to_text(other).c_str());
      CHECK(other.stereo_mode == stereo::Mode::ANAGLYPH && !other.stereo_swap_eyes &&
                other.stereo_resolution == 150 && other.stereo_slots[1] == "mine" &&
                other.stereo_keyboard && other.imgui_font_scale == 2,
            "paste changed this PC's own settings");
      // the defaults are a very short text, and also undo other settings
      const auto plain = stereo_to_text(game_settings::DebugSettings());
      CHECK(plain == "OpenGOAL 3D {}", "defaults: %s", plain.c_str());
      CHECK(stereo_from_text(plain, other) && stereo_to_text(other) == plain, "paste defaults");
      // nonsense changes nothing
      const nlohmann::json untouched = other;
      for (const char* bad :
           {"", "hello", "{}", "OpenGOAL 3D", "OpenGOAL 3D {", "OpenGOAL 3D {\"scale\":", "}",
            "OpenGOAL 3D {scale}", "OpenGOAL 3D {\"nothing\":1}", "OpenGOAL 3D [1]",
            "OpenGOAL 3D {\"scale\":\"big\"}", "OpenGOAL 3D {\"scale\":1e99}",
            "OpenGOAL 3D {\"pop_out\":1.5}", "OpenGOAL 3D {\"eye_delay\":99999999999}",
            "OpenGOAL 3D {\"scale\":null}", "OpenGOAL 3D {\"mode\":1}",
            "OpenGOAL 3D {\"slots\":[1]}", "OpenGOAL 3D {\"limit_near\":1}"}) {
        CHECK(!stereo_from_text(bad, other) && nlohmann::json(other) == untouched, "accepted %s",
              bad);
      }
      // out of range, and something from a newer version
      CHECK(stereo_from_text("OpenGOAL 3D {\"scale\":-5,\"limit\":900,\"new\":[],\"pop_out\":77}",
                             other) &&
                other.stereo_scale == set.MIN_STEREO_SCALE &&
                other.stereo_limit == set.MAX_STEREO_SEPARATION &&
                other.stereo_pop_out == game_settings::StereoPopOut::NONE,
            "limits of a paste");
      // reset and undo
      game_settings::copy_stereo(sender, other);
      CHECK(other.stereo_resolution == 65 && other.stereo_swap_eyes &&
                other.stereo_mode == stereo::Mode::ANAGLYPH && other.stereo_slots[1] == "mine",
            "copy");
      // a settings file with a broken list of setups still loads
      nlohmann::json file = sender;
      file["stereo_slots"] = {"x", 5};
      set = file.get<game_settings::DebugSettings>();
      CHECK(set.stereo_slots[0] == "x" && set.stereo_slots[1].empty(), "slots");
    }
    // the friend's version, 0.2.0: must start with the same picture
    nlohmann::json old = {{"stereo_mode", 1},
                          {"stereo_last_mode", 1},
                          {"stereo_separation", .06f},
                          {"stereo_convergence", 4.f},
                          {"stereo_auto_convergence", false},
                          {"stereo_keep_proportions", true}};
    set = old.get<game_settings::DebugSettings>();
    CHECK(set.stereo_steady_scale && !set.stereo_hide_edges && !set.stereo_setup_done, "old");
    set.stereo_mode = stereo::Mode::SIDE_BY_SIDE;
    out.begin_frame(1280, 720, true);
    const float ratio = proj.tan_x / .8332f;  // the test camera is 4:3
    CHECK(std::fabs(out.steady_separation() * ratio - .06f) < 1e-4, "old depth: %f",
          out.steady_separation() * ratio);
    // nonsense in the file
    old["stereo_scale"] = -3;
    old["stereo_pop_out"] = 99;
    old["stereo_ghosting"] = -1;
    old["stereo_limit"] = 5;
    set = old.get<game_settings::DebugSettings>();
    CHECK(set.stereo_scale == set.MIN_STEREO_SCALE &&
              set.stereo_limit == set.MAX_STEREO_SEPARATION &&
              set.stereo_pop_out == game_settings::StereoPopOut::NONE &&
              set.stereo_ghosting == game_settings::StereoGhosting::AUTO,
          "bad values");
    set = before;
    set.stereo_mode = stereo::Mode::SIDE_BY_SIDE;
  }
  // 5d. steady scale and head movement: the same as cameras at a fixed place in the world
  {
    set.stereo_steady_scale = true;
    set.stereo_limit = .08f;
    set.stereo_auto_convergence = false;
    set.stereo_hide_edges = false;
    set.stereo_head_strength = 1;
    const float half_eyes = .02f * .8332f * 5;  // meters, at scale 1
    float worst_eye = 0, worst_head = 0;
    for (float scale : {.8f, 1.f, 2.5f})
      for (float conv : {2.f, 5.f, 20.f}) {
        set.stereo_scale = scale;
        set.stereo_convergence = conv;
        out.begin_frame(1280, 720, true);
        const bool limited = half_eyes / scale / (xr * conv) > .08f;
        CHECK(out.is_limited() == limited, "limit at %f %f", scale, conv);
        if (limited) {
          CHECK(out.separation() == .08f, "limit value");
          continue;
        }
        for (int k = 0; k < 2; k++)
          for (float hx : {0.f, .3f})
            for (float m : {1.f, 7.f, 200.f}) {
              const float hy = hx * -.5f;
              out.m_head = {hx, hy};
              out.begin_eye(k);
              cam_uniforms(c, world);
              const float px = .3f, py = -.2f;  // meters
              float p[4] = {c.trans.x() + px * 4096, c.trans.y() + py * 4096,
                            c.trans.z() + m * 4096, 0};
              Vector4f r = run(world, p, 3);
              out.set_scene_shift(false);
              Vector4f flat = run(world, p, 3);
              // the off-axis camera: moved sideways, with the picture moved back by the same amount
              // for things at the distance of the screen.
              const float at_x = ((k ? 1 : -1) + hx) * half_eyes / scale,
                          at_y = hy * half_eyes / scale;
              const float want_x = flat.x() / flat.w() - at_x / (m * xr) + at_x / (conv * xr);
              const float want_y = flat.y() / flat.w() + (-at_y / m + at_y / conv) / (xr * 9 / 16);
              worst_eye = std::max(worst_eye, hx == 0 ? std::fabs(r.x() / r.w() - want_x) : 0.f);
              worst_head = std::max({worst_head, std::fabs(r.x() / r.w() - want_x),
                                     std::fabs(r.y() / r.w() - want_y)});
            }
      }
    printf("steady scale: max error %.4f, with head %.4f, in 4K pixels\n", worst_eye * 1920,
           worst_head * 1920);
    CHECK(worst_eye * 1920 < .25f, "scale error");
    // moving the head is limited softly, so it isn't exact
    CHECK(worst_head * 1920 < 6.f, "head error");
    // the zoom doesn't change with the screen distance
    set.stereo_hide_edges = true;
    float zooms[2];
    for (int i = 0; i < 2; i++) {
      set.stereo_convergence = i ? 3.f : 12.f;
      out.begin_frame(1280, 720, true);
      zooms[i] = out.m_zoom;
      CHECK(zooms[i] >= 1 + out.separation(), "zoom hides the edges");
    }
    CHECK(zooms[0] == zooms[1], "zoom %f %f", zooms[0], zooms[1]);
    set.stereo_hide_edges = false;
    set.stereo_convergence = 20;
    out.begin_frame(1280, 720, true);
    out.m_head = {100, 100};
    out.begin_eye(0);
    GLfloat ubo[8];
    glBindBuffer(GL_UNIFORM_BUFFER, out.m_ubo);
    glGetBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(ubo), ubo);
    // at an infinite distance, ndc z is a
    CHECK(ubo[0] + ubo[1] * proj.a <= .0401f, "head limit %f", ubo[0] + ubo[1] * proj.a);
    out.m_head = {0, 0};
    set.stereo_scale = 1;
    set.stereo_convergence = 5;
  }
  // 5e. everything that an eye can see is drawn
  {
    set.stereo_steady_scale = false;
    set.stereo_separation = .06f;
    out.begin_frame(1280, 720, true);
    out.m_view_slope += .04f;  // as with head tracking, which needs LeiaSR
    out.begin_eye(0);
    out.set_projection(c);
    // planes of the test camera, as unit vectors that point inside
    const float lx = 1 / std::sqrt(1 + xr * xr), ly = 1 / std::sqrt(1 + yr * yr);
    const float n[4][3] = {
        {lx, 0, lx * xr}, {-lx, 0, lx * xr}, {0, ly, ly * yr}, {0, -ly, ly * yr}};
    Vector4f planes[4];
    for (int i = 0; i < 4; i++) {
      planes[0][i] = n[i][0];
      planes[1][i] = n[i][1];
      planes[2][i] = n[i][2];
      planes[3][i] = n[i][0] * c.trans.x() + n[i][1] * c.trans.y() + n[i][2] * c.trans.z();
    }
    int missing = 0, seen = 0, kept = 0, needed = 0, total = 0;
    const float shift = .1f;  // the depth, and the most that the head adds
    for (float m = .4f; m < 400; m *= 1.3f)
      for (float x = -1.6f; x <= 1.6f; x += .01f)
        for (float y : {-.9f, 0.f, .9f}) {
          const Vector4f sphere(c.trans.x() + x * xr * m * 4096, c.trans.y() + y * yr * m * 4096,
                                c.trans.z() + m * 4096, 1);
          const float move = std::fabs(shift * (1 - 5 / m));
          const bool visible = std::fabs(x) < 1 + move;
          const bool drawn = sphere_in_view_ref(sphere, planes);
          total++;
          seen += visible;
          missing += visible && !drawn;
          kept += drawn;
          set.stereo_mode = stereo::Mode::SIDE_BY_SIDE;
          needed += std::fabs(x) < 1;
        }
    printf("culling: %d of %d visible, %d drawn, %d in 2D, %d missing\n", seen, total, kept, needed,
           missing);
    CHECK(missing == 0 && kept < total, "culling");
    set.stereo_mode = stereo::Mode::OFF;
    out.begin_frame(1280, 720, true);
    CHECK(!sphere_in_view_ref(
              Vector4f(c.trans.x() + 1.02f * xr * 40960, c.trans.y(), c.trans.z() + 40960, 1),
              planes),
          "2D culling changed");
    set.stereo_mode = stereo::Mode::SIDE_BY_SIDE;
    set.stereo_separation = .02f;
    set.stereo_head_tracking = false;
  }
  // 5h. a limit for close things, and cutscenes
  {
    set.stereo_steady_scale = false;
    set.stereo_separation = .03f;
    set.stereo_convergence = 5;
    set.stereo_limit_near = true;
    float worst = 0;
    auto x_at = [&](GLuint program, float m, bool pre_transformed) {
      cam_uniforms(c, world);
      float p[4] = {c.trans.x(), c.trans.y(), c.trans.z() + m * 4096, 0};
      if (pre_transformed) {
        const float ndc = proj.a + proj.b / (m * proj.w_per_meter);
        p[0] = p[1] = .5f;
        p[2] = (ndc + 1) / 2;
      }
      const Vector4f r = run(program, p, 3);
      CHECK(r.w() > 0, "limit w");
      return math::Vector2f(r.x() / r.w(), r.y() / r.w());
    };
    for (float limit : {0.f, .02f, .15f})
      for (math::Vector2f head : {math::Vector2f(0, 0), math::Vector2f(2.5f, -.6f)})
        for (float m : {.3f, 1.f, 2.f, 4.9f, 5.f, 30.f, 5000.f}) {
          set.stereo_near_limit = limit;
          set.stereo_head_strength = 1;
          set.stereo_head_range = .15f;
          out.begin_frame(1280, 720, true);
          out.m_head = head;
          // nothing gets nearer than the distance where the eyes alone reach the limit
          const float part = std::max(1 - 5 / m, -limit / .03f);
          for (int k = 0; k < 2; k++) {
            out.begin_eye(k);
            const float moved = .15f * std::tanh(.03f * head.x() / .15f) + (k ? .03f : -.03f);
            const float moved_y = .15f * std::tanh(.03f * head.y() / .15f) * 16 / 9;
            for (auto [program, is_pre] : {std::pair(world, false), std::pair(pre, true)}) {
              const auto at = x_at(program, m, is_pre);
              worst = std::max(
                  {worst, std::fabs(at.x() - moved * part), std::fabs(at.y() - moved_y * part)});
            }
          }
        }
    printf("near limit: max error %.4f, in 4K pixels\n", worst * 1920);
    CHECK(worst * 1920 < .5f, "near limit");
    out.m_head = {0, 0};
    // the HUD isn't limited
    set.stereo_near_limit = 0;
    set.stereo_hud_depth = -.02f;
    out.begin_frame(1280, 720, true);
    out.begin_eye(1);
    out.set_scene_shift(false);
    CHECK(std::fabs(x_at(world, 2, false).x() + .02f) < 1e-5, "limited HUD");
    set.stereo_hud_depth = 0;
    set.stereo_limit_near = false;

    // cutscenes: less depth, reached smoothly
    set.stereo_cutscene_depth = 0;
    Gfx::g_in_cutscene = true;
    out.m_cutscene_time = SDL_GetTicks() - 16;
    out.begin_frame(1280, 720, true);
    CHECK(out.separation() < .03f && out.separation() > .025f, "cutscene starts: %f",
          out.separation());
    auto wait = [&] {
      for (int i = 0; i < 12; i++) {
        out.m_cutscene_time = SDL_GetTicks() - 200;
        out.begin_frame(1280, 720, true);
      }
    };
    wait();
    CHECK(out.separation() == 0, "flat cutscene");
    out.begin_eye(0);
    CHECK(std::fabs(x_at(world, 40, false).x()) < 1e-6, "flat");
    set.stereo_cutscene_depth = 2;
    wait();
    CHECK(std::fabs(out.separation() - .06f) < 1e-6, "more depth");
    set.stereo_hide_edges = true;
    out.begin_frame(1280, 720, true);
    CHECK(out.m_zoom >= 1.0599f, "zoom in cutscenes %f", out.m_zoom);
    set.stereo_hide_edges = false;
    Gfx::g_in_cutscene = false;
    wait();
    CHECK(std::fabs(out.separation() - .03f) < 1e-6, "after the cutscene");
    set.stereo_cutscene_depth = 1;
    set.stereo_separation = .02f;
    set.stereo_head_range = .04f;
    set.stereo_head_strength = .5f;
  }
  // 5i. a very small world
  {
    set.stereo_steady_scale = true;
    set.stereo_limit = set.MAX_STEREO_SEPARATION;
    set.stereo_scale = set.MIN_STEREO_SCALE;
    set.stereo_convergence = 20;
    out.begin_frame(1280, 720, true);
    const float want = .02f * 5 / 20 / .05f * .8332f / proj.tan_x;
    CHECK(std::fabs(out.separation() - std::min(want, .15f)) < 1e-5, "small world %f, not %f",
          out.separation(), want);
    set.stereo_scale = 1;
    set.stereo_limit = .05f;
    set.stereo_convergence = 5;
    set.stereo_steady_scale = false;
  }
  // 5f. the HUD can be moved, but not things that fill the screen
  {
    set.stereo_hud_depth = .01f;
    out.begin_frame(1280, 720, true);
    for (int k = 0; k < 2; k++) {
      const float want = k ? .01f : -.01f;
      for (bool flat_bucket : {false, true}) {
        out.begin_eye(k);
        out.set_scene_shift(!flat_bucket);
        float v[4] = {.52f, .5f, 16777215.f / 16777216.f, 0};
        CHECK(std::fabs(run(pre, v, 3).x() - .32f - want) < 1e-5, "hud depth");
        v[0] = .5f + 1 / 16.f;
        CHECK(run(pre, v, 3).x() == 1, "right side of the screen moved");
        v[0] = .5f - 1 / 16.f;
        CHECK(run(pre, v, 3).x() == -1, "left side of the screen moved");
        if (flat_bucket) {
          float w[4] = {.52f, .5f, .3f, 0};
          CHECK(std::fabs(run(pre, w, 3).x() - .32f - want) < 1e-5, "menu depth");
          // a model
          cam_uniforms(c, world);
          float p[4] = {c.trans.x(), c.trans.y(), c.trans.z() + 8192, 0};
          Vector4f model = run(world, p, 3);
          CHECK(std::fabs(model.x() / model.w() - want) < 1e-5, "HUD model depth");
        }
      }
    }
    set.stereo_hud_depth = 0;
  }
  // 5g. what is shown in the window
  {
    auto window = [&](float x) {
      std::array<u8, 4> p;
      glBindFramebuffer(GL_FRAMEBUFFER, 0);
      glReadPixels((int)(x * 640), 180, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, p.data());
      return p;
    };
    auto show = [&] {
      out.begin_frame(640, 360, true);
      glBindFramebuffer(GL_FRAMEBUFFER, out.m_fbo);
      glEnable(GL_SCISSOR_TEST);
      for (int k = 0; k < 2; k++) {
        glScissor(k * 640, 0, 640, 360);
        glClearColor(k ? 0 : 1, 0, k ? 1 : 0, 1);
        glClear(GL_COLOR_BUFFER_BIT);
      }
      out.present();
    };
    show();
    CHECK(window(.25f)[0] == 255 && window(.75f)[2] == 255, "side-by-side");
    set.stereo_swap_eyes = true;
    show();
    CHECK(window(.25f)[2] == 255 && window(.75f)[0] == 255, "swapped");
    set.stereo_swap_eyes = false;
    set.stereo_mode = stereo::Mode::TOP_BOTTOM;
    show();
    auto at_height = [&](int y) {
      std::array<u8, 4> p;
      glBindFramebuffer(GL_FRAMEBUFFER, 0);
      glReadPixels(600, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, p.data());
      return p;
    };
    CHECK(at_height(350)[0] == 255 && at_height(190)[0] == 255 && at_height(170)[2] == 255 &&
              at_height(5)[2] == 255,
          "top and bottom");
    set.stereo_mode = stereo::Mode::ANAGLYPH;
    glEnable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    show();
    CHECK(glIsEnabled(GL_BLEND) && glIsEnabled(GL_DEPTH_TEST), "state after red/cyan");
    // left is red, and right is blue
    auto p = window(.5f);
    CHECK(std::abs(p[0] - 116) < 3 && p[1] == 0 && p[2] > 250, "red/cyan: %d %d %d", p[0], p[1],
          p[2]);
    set.stereo_swap_eyes = true;
    show();
    p = window(.5f);
    CHECK(p[0] < 60 && std::abs(p[1] - 92) < 3 && p[2] < 3, "red/cyan swapped: %d %d %d", p[0],
          p[1], p[2]);
    set.stereo_swap_eyes = false;
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    // test pictures
    set.stereo_mode = stereo::Mode::SIDE_BY_SIDE;
    out.set_test_picture(stereo::StereoOutput::TestPicture::EYES);
    show();
    auto pair = [&](int eye, float x, float y) {
      std::array<u8, 4> q;
      glBindFramebuffer(GL_READ_FRAMEBUFFER, out.m_fbo);
      glReadPixels((int)((eye + x) * 640), (int)(y * 360), 1, 1, GL_RGBA, GL_UNSIGNED_BYTE,
                   q.data());
      glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
      return q[0] << 16 | q[1] << 8 | q[2];
    };
    CHECK(pair(0, .16f, .75f) == 0x30c050 && pair(1, .16f, .75f) == 0x20242c, "left box");
    CHECK(pair(0, .84f, .75f) == 0x20242c && pair(1, .84f, .75f) == 0xc040c0, "right box");
    CHECK(pair(0, .135f, .2f) == 0x4080e0 && pair(1, .135f, .2f) == 0x20242c, "behind");
    CHECK(pair(0, .705f, .2f) == 0x20242c && pair(1, .695f, .2f) == 0xf09030, "in front");
    out.set_test_picture(stereo::StereoOutput::TestPicture::NONE);
    // drawing time
    show();
    glFinish();
    out.m_time_gpu = out.m_time_cpu = out.m_time_frame = 0;
    out.m_time_start = 0;
    for (int i = 0; i < 5; i++) {
      show();
      glFinish();
      SDL_Delay(5);
    }
    CHECK(out.m_time_gpu > 0 && out.m_time_cpu > 0 && out.m_time_frame > 4, "times %f %f %f",
          out.m_time_gpu, out.m_time_cpu, out.m_time_frame);
    CHECK(out.speed().find("fps") != std::string::npos, "%s", out.speed().c_str());
    // 3D screenshots
    out.request_screenshot();
    CHECK(out.take_screenshot_request() && !out.take_screenshot_request(), "screenshot");
    set.stereo_mode = stereo::Mode::OFF;
    out.begin_frame(640, 360, true);
    out.request_screenshot();
    CHECK(!out.take_screenshot_request() && !out.message().empty(), "screenshot in 2D");
    set.stereo_steady_scale = false;
  }
  // 6. LeiaSR without a runtime: must fall back to normal 2D
  set.stereo_mode = stereo::Mode::LEIASR;
  Uint64 t = SDL_GetTicks();
  bool a1 = out.begin_frame(1280, 720, true);
  Uint64 dt = SDL_GetTicks() - t;
  CHECK(!a1 && out.output_fbo() == 0 && out.output_x() == 0, "fallback");
  printf("LeiaSR: \"%s\" after %d ms\n", out.status().c_str(), (int)dt);
  t = SDL_GetTicks();
  out.begin_frame(1280, 720, true);
  CHECK(SDL_GetTicks() - t < 5, "retries each frame");
  set.stereo_mode = stereo::Mode::OFF;
  CHECK(!out.begin_frame(1280, 720, true), "off");
  CHECK(std::fabs(run(pre, q, 3).x() - .32f) < 1e-5, "off moved");
  GLenum e = glGetError();
  CHECK(e == GL_NO_ERROR, "GL error %x", e);
  out.shutdown();
  printf("%d checks, %d failed\n", checks, fails);
  return fails != 0;
}
