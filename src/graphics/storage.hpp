#pragma once
#include <glad/gl.h>

#include <math.hpp>
#include <span>
#include <systems/logger.hpp>

namespace gl {
template <typename T> class Storage {
  const GLenum type;
  GLuint id = 0;
  T *ptr;

public:
  Storage(GLenum type) : type(type) {};
  inline operator GLuint() const { return this->id; }

  void init(std::initializer_list<T> data) { init(std::span<const T>(data)); }
  void init(std::span<const T> data) {
    glGenBuffers(1, &id);
    glBindBuffer(type, id);
    glBufferStorage(type, data.size_bytes(), data.data(), GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT);
    ptr = static_cast<T *>(glMapBufferRange(type, 0, data.size_bytes(), GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_FLUSH_EXPLICIT_BIT));
    LOG_INFO("Graphics/GL/Storage", "Initialized Storage {} with {} elements", id, data.size());
  }
  void init(u32 capacity) {
    glGenBuffers(1, &id);
    glBindBuffer(type, id);
    glBufferStorage(type, capacity * sizeof(T), nullptr, GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT);
    ptr = static_cast<T *>(glMapBufferRange(type, 0, capacity * sizeof(T), GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_FLUSH_EXPLICIT_BIT));
    LOG_INFO("Graphics/GL/Storage", "Initialized Storage {} with {} reserved", id, capacity);
  }

  void destroy() {
    glBindBuffer(type, id);
    glUnmapBuffer(type);
    glDeleteBuffers(1, &id);
    LOG_INFO("Graphics/GL/Storage", "Deleted Storage {}", id);
  }

  void bind() { glBindBuffer(type, id); }
  inline T *data() { return ptr; }
};
} // namespace gl
