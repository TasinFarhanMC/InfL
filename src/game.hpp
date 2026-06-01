#pragma once

namespace game {
extern vec2 dpi;
extern float scale;

void clean();

struct Guard {
  bool initialized = false;

  explicit Guard(bool ok) : initialized(ok) {}

  ~Guard() {
    if (initialized) { clean(); }
  }

  Guard(const Guard &) = delete;
  Guard &operator=(const Guard &) = delete;

  Guard(Guard &&other) noexcept : initialized(other.initialized) { other.initialized = false; }

  Guard &operator=(Guard &&other) noexcept {
    if (this != &other) {
      initialized = other.initialized;
      other.initialized = false;
    }
    return *this;
  }

  operator bool() const { return initialized; }
};
Guard init();
void update(float delta_time);
void render(float delta_time);

void update_viewport(vec2 size);
void update_dpi(vec2 dpi);
void update_scale(float scale);
} // namespace game
