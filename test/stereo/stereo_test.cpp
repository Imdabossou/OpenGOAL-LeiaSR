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
        set.stereo_keep_proportions = keep;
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
          float e = k ? 1 : -1, want = x[2] * 1.02f + e * .02f * (1 - 5 / m);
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
  set.stereo_keep_proportions = true;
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
        set.stereo_keep_proportions = k < 2;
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
        CHECK(std::fabs(r.y() - ((v * 2 - 1) * zoom + 1) / 2) < 1e-4, "screen v %f", r.y());
      }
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
