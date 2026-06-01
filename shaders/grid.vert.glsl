#version 330 core

#extension GL_ARB_shading_language_420pack : require

layout(std140, binding = 0) uniform Space {
  vec2 space;
};

layout(location = 0) in vec2 base_pos;

out vec2 uv;

void main() {
  uv = base_pos * space;
  gl_Position = vec4(base_pos * 2.0 - 1.0, 0.0, 1.0);
  gl_Position.y *= -1.0;
}
