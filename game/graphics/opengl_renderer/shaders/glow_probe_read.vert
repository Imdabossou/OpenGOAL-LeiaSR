#version 410 core

layout (location = 0) in vec4 position_in;
layout (location = 1) in vec4 rgba_in;
layout (location = 2) in vec2 uv;

out vec2 tex_coord;

void main() {
  gl_Position = vec4((position_in.xy * 2) - 1.f, 0.f, 1.f);
  // z is the depth of the probe, which gives the place that it covers in this eye
  tex_coord.x = stereo_screen_u(uv.x / 512, vec4(0, 0, position_in.z / 8388608.f - 1.f, 1));
  tex_coord.y = stereo_screen_v(1.f - (uv.y / SCISSOR_HEIGHT), 0.5, vec4(0, 0, position_in.z / 8388608.f - 1.f, 1));
}
