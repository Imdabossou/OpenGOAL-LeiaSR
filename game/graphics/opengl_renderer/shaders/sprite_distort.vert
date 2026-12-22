#version 410 core

layout (location = 0) in vec3 xyz;
layout (location = 1) in vec2 st;

uniform vec4 u_color;

flat out vec4 fragment_color;
out vec2 tex_coord;

void main() {
  fragment_color = u_color;
  tex_coord = st;
  vec4 transformed = vec4(xyz, 1.0);

  // correct xy offset
  transformed.xy -= (2048.);
  // correct z scale
  transformed.z /= (8388608);
  transformed.z -= 1;
  // correct xy scale
  transformed.x /= (256);
  transformed.y /= -(128);
  transformed.y *= HEIGHT_SCALE;

  // read the framebuffer at the place that is being covered in this eye
  tex_coord.x = stereo_screen_u(tex_coord.x, transformed);
  // the fragment shader flips this and adds an offset, so it is measured downwards here
  tex_coord.y = stereo_screen_v(tex_coord.y, -SCISSOR_HEIGHT / 1024.0, transformed);
  gl_Position = stereo_scene(transformed);
}
