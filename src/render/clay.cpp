#include <phc/phc.hpp>

#include "clay.hpp"

#include <meta.hpp>

#include <render/sub_alloc.hpp>

#include <betr/vector.hpp>

#include <graphics/gltypes.hpp>
#include <graphics/storage.hpp>
#include <graphics/systems/shader.hpp>
#include <graphics/systems/texture.hpp>
#include <systems/logger.hpp>

static char *clay_data;
static vec2 frame_size(1.0f);

struct SpaceUBO {
  vec2 space;
  float y;
};

struct RectVertex {
  Clay_BoundingBox bounding_box;
  u8vec4 color;
};

struct BorderVertex {
  Clay_BoundingBox bounding_box;
  u8vec4 color;
  u16vec4 width;
};

struct TextVertex {
  vec2 pos;

  struct {
    u16 count;
    u16 scale;
  } count_scale;

  i32 offset;
  u8vec4 color;
};

struct TextureVertex {
  vec2 pos;
  vec2 size;
  int id;
};

static gl::UniformBuffer<SpaceUBO> space_ubo;
static gl::Array<vec2> base_vertex(GL_ARRAY_BUFFER);

static SubAlloc rect_alloc;
static gl::VertexArray rect_vao;
static gl::Storage<RectVertex> rect_vertex(GL_ARRAY_BUFFER);

static SubAlloc border_alloc;
static gl::VertexArray border_vao;
static gl::Storage<BorderVertex> border_vertex(GL_ARRAY_BUFFER);

static SubAlloc texture_alloc;
static gl::VertexArray texture_vao;
static gl::Storage<TextureVertex> texture_vertex(GL_ARRAY_BUFFER);

static SubAlloc text_alloc;
static SubAlloc char_alloc;
static gl::VertexArray text_vao;
static gl::Storage<char> char_buffer(GL_TEXTURE_BUFFER);
static gl::Storage<TextVertex> text_vertex(GL_ARRAY_BUFFER);
static gl::TextureBuffer text_tbo;

constexpr u32 INITIAL_STORAGE = 128;
constexpr u32 INITIAL_SLOTS = 4;

static void advance_allocs() {
  rect_alloc.advance();
  border_alloc.advance();
  texture_alloc.advance();
  char_alloc.advance();
  text_alloc.advance();
};

static void sync_allocs(float delta_time) {
  rect_alloc.sync(delta_time);
  border_alloc.sync(delta_time);
  texture_alloc.sync(delta_time);
  char_alloc.sync(delta_time);
  text_alloc.sync(delta_time);
};

static void setup_base_attribs() {
  glVertexAttribBinding(0, 0);
  glVertexAttribFormat(0, 2, GL_FLOAT, false, 0);
  glEnableVertexAttribArray(0);

  glBindVertexBuffer(0, base_vertex, 0, sizeof(vec2));
};

static clay::Guard init_renderers() {
  space_ubo.init({frame_size, -1.0f});

  base_vertex.init({
      {1.0f, 1.0f},
      {0.0f, 1.0f},
      {0.0f, 0.0f},
      {1.0f, 0.0f}
  });

  rect_alloc.init(INITIAL_STORAGE, INITIAL_SLOTS);
  rect_vertex.init(INITIAL_STORAGE * INITIAL_SLOTS);

  border_alloc.init(INITIAL_STORAGE, INITIAL_SLOTS);
  border_vertex.init(INITIAL_STORAGE * INITIAL_SLOTS);

  texture_alloc.init(INITIAL_STORAGE, INITIAL_SLOTS);
  texture_vertex.init(INITIAL_STORAGE * INITIAL_SLOTS);

  text_alloc.init(INITIAL_STORAGE, INITIAL_SLOTS);
  char_alloc.init(INITIAL_STORAGE, INITIAL_SLOTS);
  text_vertex.init(INITIAL_STORAGE * INITIAL_SLOTS);
  char_buffer.init(INITIAL_STORAGE * INITIAL_SLOTS);
  text_tbo.init(char_buffer, GL_R32UI);

  // Rect

  rect_vao.init();
  setup_base_attribs();

  glVertexAttribBinding(1, 1);
  glVertexAttribFormat(1, 2, GL_FLOAT, false, offsetof(RectVertex, bounding_box.x));
  glEnableVertexAttribArray(1);

  glVertexAttribBinding(2, 1);
  glVertexAttribFormat(2, 2, GL_FLOAT, false, offsetof(RectVertex, bounding_box.width));
  glEnableVertexAttribArray(2);

  glVertexAttribBinding(3, 1);
  glVertexAttribIFormat(3, 1, GL_UNSIGNED_INT, offsetof(RectVertex, color));
  glEnableVertexAttribArray(3);

  glVertexBindingDivisor(1, 1);
  glBindVertexBuffer(1, rect_vertex, 0, sizeof(RectVertex));

  //  Border

  border_vao.init();
  setup_base_attribs();

  glVertexAttribBinding(1, 1);
  glVertexAttribFormat(1, 2, GL_FLOAT, false, offsetof(BorderVertex, bounding_box.x));
  glEnableVertexAttribArray(1);

  glVertexAttribBinding(2, 1);
  glVertexAttribFormat(2, 2, GL_FLOAT, false, offsetof(BorderVertex, bounding_box.width));
  glEnableVertexAttribArray(2);

  glVertexAttribBinding(3, 1);
  glVertexAttribIFormat(3, 1, GL_UNSIGNED_INT, offsetof(BorderVertex, color));
  glEnableVertexAttribArray(3);

  glVertexAttribBinding(4, 1);
  glVertexAttribIFormat(4, 4, GL_UNSIGNED_SHORT, offsetof(BorderVertex, width));
  glEnableVertexAttribArray(4);

  glVertexBindingDivisor(1, 1);
  glBindVertexBuffer(1, border_vertex, 0, sizeof(BorderVertex));

  // Texture
  texture_vao.init();
  setup_base_attribs();

  glVertexAttribBinding(1, 1);
  glVertexAttribFormat(1, 2, GL_FLOAT, false, offsetof(TextureVertex, pos));
  glEnableVertexAttribArray(1);

  glVertexAttribBinding(2, 1);
  glVertexAttribFormat(2, 2, GL_FLOAT, false, offsetof(TextureVertex, size));
  glEnableVertexAttribArray(2);

  glVertexAttribBinding(3, 1);
  glVertexAttribIFormat(3, 1, GL_INT, offsetof(TextureVertex, id));
  glEnableVertexAttribArray(3);

  glVertexBindingDivisor(1, 1);
  glBindVertexBuffer(1, texture_vertex, 0, sizeof(TextureVertex));

  // Text

  text_vao.init();
  setup_base_attribs();

  glVertexAttribBinding(1, 1);
  glVertexAttribFormat(1, 2, GL_FLOAT, false, offsetof(TextVertex, pos));
  glEnableVertexAttribArray(1);

  glVertexAttribBinding(2, 1);
  glVertexAttribIFormat(2, 1, GL_UNSIGNED_INT, offsetof(TextVertex, count_scale));
  glEnableVertexAttribArray(2);

  glVertexAttribBinding(3, 1);
  glVertexAttribIFormat(3, 1, GL_UNSIGNED_INT, offsetof(TextVertex, offset));
  glEnableVertexAttribArray(3);

  glVertexAttribBinding(4, 1);
  glVertexAttribIFormat(4, 1, GL_UNSIGNED_INT, offsetof(TextVertex, color));
  glEnableVertexAttribArray(4);

  glVertexBindingDivisor(1, 1);
  glBindVertexBuffer(1, text_vertex, 0, sizeof(TextVertex));

  return clay::Guard {true};
}

static void clean_renderers() {
  space_ubo.destroy();

  base_vertex.destroy();

  rect_vertex.destroy();
  border_vertex.destroy();
  texture_vertex.destroy();
  text_vertex.destroy();
  char_buffer.destroy();

  text_tbo.destroy();

  rect_alloc.clean();
  border_alloc.clean();
  texture_alloc.clean();
  char_alloc.clean();
  text_alloc.clean();

  rect_vao.destroy();
  border_vao.destroy();
  texture_vao.destroy();
  text_vao.destroy();
}

namespace clay {
float scale = 1.0f;
vec2 dpi(1.0f);

void update_viewport(vec2 size) {
  frame_size = size / (dpi * scale);

  if (Clay_GetCurrentContext()) {
    Clay_SetLayoutDimensions({frame_size.x, frame_size.y});

    space_ubo.bind();
    space_ubo.set({frame_size, -1.0f});
  }
}

void update_dpi(vec2 dpi) {
  frame_size = frame_size * clay::dpi / dpi;
  clay::dpi = dpi;

  if (Clay_GetCurrentContext()) {
    Clay_SetLayoutDimensions({frame_size.x, frame_size.y});

    space_ubo.bind();
    space_ubo.set({frame_size, -1.0f});
  }
}
void update_scale(float scale) {
  frame_size = frame_size * clay::scale / scale;
  clay::scale = scale;

  Clay_SetLayoutDimensions({frame_size.x, frame_size.y});

  space_ubo.bind();
  space_ubo.set({frame_size, -1.0f});
}

Guard init(const uvec2 &size) {
  const int clay_data_size = Clay_MinMemorySize();
  clay_data = new char[clay_data_size];
  static Clay_Arena arena = Clay_CreateArenaWithCapacityAndMemory(clay_data_size, clay_data);

  Clay_Initialize(
      arena, {(float)size.x, (float)size.y},
      {[](Clay_ErrorData error) {
         switch (error.errorType) {
         case CLAY_ERROR_TYPE_ELEMENTS_CAPACITY_EXCEEDED: Clay_SetMaxElementCount(Clay_GetMaxElementCount() * 2); break;
         case CLAY_ERROR_TYPE_TEXT_MEASUREMENT_CAPACITY_EXCEEDED:
           Clay_SetMaxMeasureTextCacheWordCount(Clay_GetMaxMeasureTextCacheWordCount() * 2);
           break;
         default: LOG_ERROR("Renderer/UI/Clay", "{}", error.errorText.chars); return;
         }

         delete[] clay_data;
         const int clay_data_size = Clay_MinMemorySize();
         clay_data = new char[clay_data_size];
         arena = Clay_CreateArenaWithCapacityAndMemory(clay_data_size, clay_data);
       },
       nullptr}
  );

  Clay_SetMeasureTextFunction(
      [](Clay_StringSlice text, Clay_TextElementConfig *config, void *user_data) -> Clay_Dimensions {
        const texture::Meta &font_meta = texture::get(texture::font);
        return {(float)text.length * config->fontSize, config->fontSize * font_meta.size.y * meta::font_glyph_count / (float)font_meta.size.x};
      },
      nullptr
  );

  LOG_INFO("Renderer/UI", "Clay Initialized");

  return init_renderers();
}

void clean() {
  delete[] clay_data;
  clean_renderers();
  LOG_INFO("Renderer/UI", "Completed Clay Cleanup");
}

void render(const Clay_RenderCommandArray &cmds, float delta_time) {
  struct BatchCount {
    i32 rect = 0;
    i32 border = 0;
    i32 char_c = 0;
    i32 text = 0;
    i32 texture = 0;
  };

  BatchCount count;
  BatchCount offset;
  static Vector<Clay_BoundingBox> scissor_boxes;
  scissor_boxes.clear();

  RectVertex *rect_ptr = rect_vertex.data() + rect_alloc.offset();
  BorderVertex *border_ptr = border_vertex.data() + border_alloc.offset();
  TextureVertex *texture_ptr = texture_vertex.data() + texture_alloc.offset();
  TextVertex *text_ptr = text_vertex.data() + text_alloc.offset();
  char *char_ptr = char_buffer.data() + char_alloc.offset();

  auto render_batches = [&]() {
    if (count.rect) {
      rect_vertex.bind();
      glFlushMappedBufferRange(GL_ARRAY_BUFFER, (rect_alloc.offset() + offset.rect) * sizeof(RectVertex), count.rect * sizeof(RectVertex));
      rect_vao.bind();
      glUseProgram(shader::get(shader::rect));
      glDrawArraysInstancedBaseInstance(GL_TRIANGLE_FAN, 0, 4, count.rect, offset.rect + rect_alloc.offset());
      rect_alloc.update();
    }

    if (count.border) {
      border_vertex.bind();
      glFlushMappedBufferRange(GL_ARRAY_BUFFER, (border_alloc.offset() + offset.border) * sizeof(BorderVertex), count.border * sizeof(BorderVertex));
      border_vao.bind();
      glUseProgram(shader::get(shader::border));
      glDrawArraysInstancedBaseInstance(GL_TRIANGLE_FAN, 0, 4, count.border, offset.border + border_alloc.offset());
      border_alloc.update();
    }

    if (count.texture) {
      texture_vertex.bind();
      glFlushMappedBufferRange(
          GL_ARRAY_BUFFER, (texture_alloc.offset() + offset.texture) * sizeof(TextureVertex), count.texture * sizeof(TextureVertex)
      );
      texture_vao.bind();
      texture::tbo.bind(0);
      glUseProgram(shader::get(shader::texture));
      glDrawArraysInstancedBaseInstance(GL_TRIANGLE_FAN, 0, 4, count.texture, offset.texture + texture_alloc.offset());
      texture_alloc.update();
    }

    if (count.text) {
      text_vertex.bind();
      char_buffer.bind();
      glFlushMappedBufferRange(GL_ARRAY_BUFFER, (text_alloc.offset() + offset.text) * sizeof(TextVertex), count.text * sizeof(TextVertex));
      glFlushMappedBufferRange(GL_TEXTURE_BUFFER, char_alloc.offset() + offset.char_c, count.char_c);
      text_vao.bind();
      texture::tbo.bind(0);
      text_tbo.bind(1);
      glUseProgram(shader::get(shader::text));
      glUniform1i(0, texture::font);
      glUniform1i(1, char_alloc.offset() + offset.char_c);
      glDrawArraysInstancedBaseInstance(GL_TRIANGLE_FAN, 0, 4, count.text, offset.text + text_alloc.offset());
      text_alloc.update();
    }
  };

  space_ubo.bind_base(0);
  glBindBufferBase(GL_UNIFORM_BUFFER, 1, texture::meta_ubo);
  sync_allocs(delta_time);

  for (int i = 0; i < cmds.length; i++) {
    const Clay_RenderCommand &cmd = cmds.internalArray[i];

    switch (cmd.commandType) {
    case CLAY_RENDER_COMMAND_TYPE_RECTANGLE:
      if (!rect_alloc.check_capacity(offset.rect + count.rect + 1)) {
        advance_allocs();
        rect_vertex.destroy();
        rect_vertex.init(rect_alloc.capacity());
        rect_vao.bind();
        glBindVertexBuffer(1, rect_vertex, 0, sizeof(RectVertex));
        return;
      }
      rect_ptr[offset.rect + count.rect++] = {cmd.boundingBox, clay_col_to_u8(cmd.renderData.rectangle.backgroundColor)};
      break;

    case CLAY_RENDER_COMMAND_TYPE_BORDER:
      if (!border_alloc.check_capacity(offset.border + count.border + 1)) {
        advance_allocs();
        border_vertex.destroy();
        border_vertex.init(border_alloc.capacity());
        border_vao.bind();
        glBindVertexBuffer(1, border_vertex, 0, sizeof(BorderVertex));
        return;
      }
      border_ptr[offset.border + count.border++] = {
          cmd.boundingBox,
          clay_col_to_u8(cmd.renderData.rectangle.backgroundColor),
          {cmd.renderData.border.width.left, cmd.renderData.border.width.top, cmd.renderData.border.width.right, cmd.renderData.border.width.bottom}
      };
      break;
    case CLAY_RENDER_COMMAND_TYPE_IMAGE:
      if (!texture_alloc.check_capacity(offset.texture + count.texture + 1)) {
        advance_allocs();
        texture_vertex.destroy();
        texture_vertex.init(texture_alloc.capacity());
        texture_vao.bind();
        glBindVertexBuffer(1, texture_vertex, 0, sizeof(TextureVertex));
        return;
      }
      texture_ptr[offset.texture + count.texture++] = {
          {    cmd.boundingBox.x,      cmd.boundingBox.y},
          {cmd.boundingBox.width, cmd.boundingBox.height},
          static_cast<int>(reinterpret_cast<uintptr_t>(cmd.renderData.image.imageData))
      };
      break;

    case CLAY_RENDER_COMMAND_TYPE_TEXT:
      if (!text_alloc.check_capacity(offset.text + count.text + 1)) {
        advance_allocs();
        text_vertex.destroy();
        text_vertex.init(text_alloc.capacity());
        text_vao.bind();
        glBindVertexBuffer(1, text_vertex, 0, sizeof(TextVertex));
        return;
      }
      if (!char_alloc.check_capacity(offset.char_c + count.char_c + cmd.renderData.text.stringContents.length)) {
        advance_allocs();
        char_buffer.destroy();
        char_buffer.init(char_alloc.capacity());
        glBindTexture(GL_TEXTURE_BUFFER, text_tbo);
        glTexBuffer(GL_TEXTURE_BUFFER, GL_R32UI, char_buffer);
        return;
      }

      memcpy(char_ptr + offset.char_c + count.char_c, cmd.renderData.text.stringContents.chars, cmd.renderData.text.stringContents.length);
      text_ptr[offset.text + count.text++] = {
          {                             cmd.boundingBox.x,            cmd.boundingBox.y},
          {(u16)cmd.renderData.text.stringContents.length, cmd.renderData.text.fontSize},
          count.char_c,
          clay_col_to_u8(cmd.renderData.text.textColor)
      };
      count.char_c += cmd.renderData.text.stringContents.length;
      break;

    case CLAY_RENDER_COMMAND_TYPE_SCISSOR_START:
      if (!scissor_boxes.size()) {
        render_batches();
      } else {
        glEnable(GL_SCISSOR_TEST);
        vec2 scale = clay::dpi * clay::scale;

        Clay_BoundingBox scaled_scissor = scissor_boxes.back();
        scaled_scissor.x *= scale.x;
        scaled_scissor.y *= scale.y;
        scaled_scissor.width *= scale.x;
        scaled_scissor.height *= scale.y;

        glScissor(scaled_scissor.x, frame_size.y * scale.y - (scaled_scissor.y + scaled_scissor.height), scaled_scissor.width, scaled_scissor.height);

        render_batches();
        glDisable(GL_SCISSOR_TEST);
      }

      offset.rect += count.rect;
      offset.border += count.border;
      offset.texture += count.texture;
      offset.char_c += count.char_c;
      offset.text += count.text;
      count = {};

      scissor_boxes.push_back(cmd.boundingBox);
      break;

    case CLAY_RENDER_COMMAND_TYPE_SCISSOR_END: {
      if (!scissor_boxes.size()) { return; }

      glEnable(GL_SCISSOR_TEST);
      vec2 scale = clay::dpi * clay::scale;

      Clay_BoundingBox scaled_scissor = scissor_boxes.back();
      scaled_scissor.x *= scale.x;
      scaled_scissor.y *= scale.y;
      scaled_scissor.width *= scale.x;
      scaled_scissor.height *= scale.y;

      glScissor(scaled_scissor.x, frame_size.y * scale.y - (scaled_scissor.y + scaled_scissor.height), scaled_scissor.width, scaled_scissor.height);

      scissor_boxes.pop_back();
      render_batches();
      glDisable(GL_SCISSOR_TEST);

      offset.rect += count.rect;
      offset.border += count.border;
      offset.texture += count.texture;
      offset.char_c += count.char_c;
      offset.text += count.text;
      count = {};
      break;
    }

    default: break;
    }
  }

  render_batches();
  advance_allocs();
}
} // namespace clay
