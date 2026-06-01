#version 330 core

#extension GL_ARB_shading_language_packing : require
#extension GL_ARB_explicit_uniform_location : require

layout(location = 0) uniform uint uColor;
layout(location = 1) uniform vec2 uPos;

in vec2 uv;
out vec4 color;

const float SIZE = 40.0;
const float WIDTH = 1.0;

void main() {
  color = unpackUnorm4x8(uColor) * float(any(lessThanEqual(mod(uv + uPos, SIZE), vec2(WIDTH))));
}
