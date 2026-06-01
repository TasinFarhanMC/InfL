#include <phc/phc.hpp>

#include "texture.hpp"
#include <cstring>
#include <graphics/gltypes.hpp>
#include <graphics/storage.hpp>
#include <meta.hpp>
#include <stb_image.h>
#include <systems/logger.hpp>

namespace texture {
betr::Array<Meta, count> metas;
gl::Array<Meta> meta_ubo(GL_UNIFORM_BUFFER);
gl::TextureBuffer tbo;
GLuint tbo_buffer;

Guard init(bool clean) {
  i32 size = 0;

  stbi_set_flip_vertically_on_load(0);
  for (int i = 0; i < count; i++) {
    const String &link = links[i];
    const Path path = get_texture_path() / link;

    int width = 0, height = 0;
    bool success = stbi_info((get_texture_path() / path).c_str(), &width, &height, nullptr);
    if (!success) {
      LOG_ERROR("Graphics/Texture", "Failed to query texture [{}]", link);
      return (Guard) {false};
    }

    metas[i].size = {width, height};
    metas[i].offset = size;
    size += width * height;
  }
  meta_ubo.init(metas);

  glGenBuffers(1, &tbo_buffer);
  glBindBuffer(GL_TEXTURE_BUFFER, tbo_buffer);
  glBufferStorage(GL_TEXTURE_BUFFER, size * sizeof(u8vec4), nullptr, GL_MAP_WRITE_BIT);
  char *data = static_cast<char *>(glMapBufferRange(GL_TEXTURE_BUFFER, 0, size * sizeof(u8vec4), GL_MAP_WRITE_BIT));

  tbo.init(tbo_buffer, GL_R32UI);

  i32 offset = 0;
  for (int i = 0; i < count; i++) {
    const String &link = links[i];
    const Path path = get_texture_path() / link;

    int width = 0, height = 0, channels = 0;
    unsigned char *pixels = stbi_load((get_texture_path() / path).c_str(), &width, &height, &channels, 4);
    if (!pixels) {
      LOG_ERROR("Graphics/Texture", "Failed to load texture [{}]", link);
      return (Guard) {false};
    }

    const int img_size = width * height;
    memcpy(data + offset * sizeof(u8vec4), pixels, img_size * sizeof(u8vec4));
    stbi_image_free(pixels);
    LOG_INFO("Graphics/Texture", "Loaded texture [{}] ({}x{}, {} channels) at {:#010x}", link, width, height, channels, offset);

    offset += img_size;
  }

  glUnmapBuffer(GL_TEXTURE_BUFFER);
  return (Guard) {true};
}

void clean() {
  tbo.destroy();
  glDeleteBuffers(1, &tbo_buffer);
  LOG_INFO("Graphics/Texture", "Cleaned up all textures");
}
} // namespace texture
