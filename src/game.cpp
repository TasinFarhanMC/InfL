#include <phc/phc.hpp>

#include "game.hpp"

#include <graphics/gltypes.hpp>
#include <graphics/systems/shader.hpp>
#include <math.hpp>
#include <systems/mouse.hpp>

static gl::VertexArray grid_vao;
static gl::Array<vec2> base_vertex(GL_ARRAY_BUFFER);

static gl::UniformBuffer<vec2> space_ubo;
static vec2 frame_size(1.0f);

static bool initialized = false;

namespace game {
vec2 dpi(1.0f);
float scale = 1.0f;

Guard init() {
  grid_vao.init();

  base_vertex.init({
      {1.0f, 1.0f},
      {0.0f, 1.0f},
      {0.0f, 0.0f},
      {1.0f, 0.0f}
  });

  glVertexAttribBinding(0, 0);
  glVertexAttribFormat(0, 2, GL_FLOAT, false, 0);
  glEnableVertexAttribArray(0);
  glBindVertexBuffer(0, base_vertex, 0, sizeof(vec2));

  space_ubo.init(frame_size);

  initialized = true;
  return (Guard) {true};
}

void update(float delta_time) {}

static vec2 drag_last(0);
static vec2 drag_delta(0);
static vec2 drag_target(0);
static bool mouse_last = false;
static constexpr float drag_vel = 20;

void render(float delta_time) {
  bool mouse_now = mouse::has_state(GLFW_MOUSE_BUTTON_LEFT, mouse::State::Press);
  if (mouse_now) {
    if (mouse_last) { drag_target += (drag_last - mouse::pos) / (dpi * scale); }
    drag_last = mouse::pos;
  }
  mouse_last = mouse_now;
  drag_delta += (drag_target - drag_delta) * drag_vel * delta_time;

  space_ubo.bind();
  space_ubo.bind_base(0);

  grid_vao.bind();
  glUseProgram(shader::get(shader::grid));
  glUniform1ui(0, 0xFFFFFFFF);
  glUniform2f(1, drag_delta.x, drag_delta.y);
  glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
}

void clean() {
  grid_vao.destroy();
  base_vertex.destroy();
  space_ubo.destroy();
}

void update_viewport(vec2 size) {
  frame_size = size / (dpi * scale);
  if (initialized) {
    space_ubo.bind();
    space_ubo.set(frame_size);
  }
}
void update_dpi(vec2 dpi) {
  frame_size = frame_size * game::dpi / dpi;
  game::dpi = dpi;

  if (initialized) {
    space_ubo.bind();
    space_ubo.set(frame_size);
  }
}
void update_scale(float scale) {
  frame_size = frame_size * game::scale / scale;
  game::scale = scale;

  space_ubo.bind();
  space_ubo.set(frame_size);
}
} // namespace game
