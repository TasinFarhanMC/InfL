#include <phc/phc.hpp>

#include <GLFW/glfw3.h>

#include <betr/namespace.hpp>

#include <betr/chrono.hpp>
#include <betr/def.hpp>
#include <betr/filesystem.hpp>
#include <betr/vector.hpp>
#include <glad/gl.h>
#include <iostream>
#include <lyra/lyra.hpp>
#include <math.hpp>
#include <meta.hpp>
#include <render/clay.hpp>

#include <graphics/systems/shader.hpp>
#include <graphics/systems/texture.hpp>

#include <game.hpp>
#include <systems/audio.hpp>
#include <systems/key.hpp>
#include <systems/logger.hpp>
#include <systems/mouse.hpp>
#include <systems/text.hpp>
#include <systems/window.hpp>

namespace meta {
Path program_path = fs::current_path();
Path runtime_path = fs::current_path();
} // namespace meta

static Path bin_path;
Path expand_path(std::string const &input) {
  if (input == "%bin") return bin_path;
  return Path(input);
}

static GLFWwindow *window;

static void render_ui(float delta_time);
static String fps_str = "0";

int main(int argc, const char **argv) noexcept {
  bool show_help = false;
  bool console = false;
  bool disable_log = false;
  vec2 window_percent = {2.0f / 3, 2.0f / 3};

  lyra::cli cli;

#ifdef __linux__
  bin_path = fs::read_symlink("/proc/self/exe").parent_path();
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
  char buf[PATH_MAX];
  uint32_t size = sizeof(buf);
  if (_NSGetExecutablePath(buf, &size) == 0) { bin_path = Path(buf).parent_path(); }
#elif defined(_WIN32)
#include <windows.h>
  char buf[MAX_PATH];
  GetModuleFileNameA(NULL, buf, MAX_PATH);
  bin_path = Path(buf).parent_path();
#endif
  try {
    // clang-format off
  cli |= lyra::help(show_help)
        | lyra::opt([](String const& s) { meta::program_path = expand_path(s); }, "path")
            ["-p"]["--program"]("Path to program directory or %bin to use binary path")
        | lyra::opt([](String const& s) { meta::runtime_path = expand_path(s); }, "path")
            ["-r"]["--runtime"]("Path to runtime directory or %bin to use binary path")
        | (lyra::group() 
          | lyra::opt([&](String const& s) { 
              if (!s.empty() && s.back() == '%') {
                window_percent.x = std::stof(s.substr(0, s.size() - 1)) / 100.0f;
                glfw::size.x = 0;
              } else {
                window_percent.x = 0;
                glfw::size.x = std::stoi(s);
              }
          }, "width")["-w"]["--width"]("Window Width, Use % for screen percentage (default: 67%)").required()
          | lyra::opt([&](String const& s) { 
              if (!s.empty() && s.back() == '%') {
                window_percent.y = std::stof(s.substr(0, s.size() - 1)) / 100.0f;
                glfw::size.y = 0;
              } else {
                window_percent.y = 0;
                glfw::size.y = std::stoi(s);
              }
          }, "height")["-h"]["--height"]("Window Height, Use % for screen percentage (default: 67%)").required())
        | lyra::opt(console)["-c"]["--console"]("Print log to console")
        | lyra::opt(disable_log)["-n"]["--no-log"]("Disable logging");
    // clang-format on
  } catch (const std::exception &e) {
    std::cerr << "Unable to Parse Arguments: " << e.what() << std::endl;
    return 1;
  }

  lyra::parse_result result = cli.parse({argc, argv});

  if (!result) {
    std::cout << cli << std::endl;
    std::cerr << "Error: " << result.message() << std::endl;
    return 1;
  }

  if (show_help) {
    std::cout << cli << std::endl;
    return 0;
  }

  try {
    meta::program_path = fs::canonical(meta::program_path);
    meta::runtime_path = fs::weakly_canonical(meta::runtime_path);
  } catch (const fs::filesystem_error &e) {
    LOG_FALLBACK("Init/Filesystem", "{}", e.what());
    return 1;
  }

  std::error_code ec;
  fs::create_directories(get_runtime_path(), ec);
  if (ec) {
    LOG_FALLBACK("Init/Filesystem", "Failed to create runtime directory `{}`: {}", get_runtime_path().string(), ec.message());
    return 1;
  }

  const logger::Guard log_guard = logger::start(disable_log, console);
  if (!log_guard) { return 1; }

  LOG_INFO("Logger", "Logger Initialized");

  const glfw::Guard glfw_guard = glfw::init(window_percent, window);
  if (!glfw_guard) { return 1; }

  LOG_INFO(
      "Init/CLI", "Parsed Arguments, program: {}, runtime: {}, width: {}, height: {}, console: {}, disable_log: {}", get_program_path().string(),
      get_runtime_path().string(), glfw::size.x, glfw::size.y, console, disable_log
  );

  shader::Guard shader_guard = shader::init();
  if (!shader_guard) { return 1; }

  const clay::Guard clay_guard = clay::init(glfw::size);
  if (!clay_guard) { return 1; }
  Clay__debugViewWidth = 600;
  text::code_end = 'Z';
  text::case_trans = text::Case::Upper;

  audio::Guard audio_guard = audio::init();
  if (!audio_guard) { return 1; }

  texture::Guard texture_guard = texture::init();
  if (!texture_guard) { return 1; }

  game::Guard game_guard = game::init();
  if (!game_guard) { return 1; }

  TimePoint<HighResClock> end;
  TimePoint<HighResClock> start = HighResClock::now();
  auto tick_accumulator = HighResClock::duration(0);
  auto fps_accumulator = HighResClock::duration(0);
  float delta_time = 0;
  const HighResClock::duration FPS_UPDATE_TIME = HighResClock::duration(MilliSeconds(250));

  glfwSwapInterval(0);

  while (!glfwWindowShouldClose(window)) {
    glfwPollEvents();
    Clay_SetPointerState(
        {mouse::pos.x / (clay::scale * clay::dpi.x), mouse::pos.y / (clay::scale * clay::dpi.y)},
        mouse::has_state(GLFW_MOUSE_BUTTON_LEFT, mouse::State::Press)
    );
    Clay_UpdateScrollContainers(true, as_clay2(mouse::scroll * meta::scroll_speed), delta_time);
    mouse::scroll = {0, 0};

    glClear(GL_COLOR_BUFFER_BIT);
    game::render(delta_time);
    render_ui(delta_time);
    glfwSwapBuffers(window);

    end = HighResClock::now();
    const HighResClock::duration delta = end - start;
    start = end;
    tick_accumulator += delta;
    fps_accumulator += delta;
    delta_time = Duration<float>(delta).count();

    while (fps_accumulator >= FPS_UPDATE_TIME) {
      fps_str.clear();
      fmt::format_to(std::back_inserter(fps_str), "{:.0f}", 1.0f / delta_time);
      fps_accumulator -= FPS_UPDATE_TIME;
    }

    while (tick_accumulator >= meta::TICK_TIME) {
      if (key::had_state(GLFW_KEY_ESCAPE, key::State::Press)) { glfwSetWindowShouldClose(window, true); }

      if (key::had_state(GLFW_KEY_R, key::State::Press)) {
        LOG_INFO("Shader", "Reloading shaders...");
        shader_guard = shader::init(true);

        if (!shader_guard) { LOG_ERROR("Shader", "Failed to reload shaders!"); }
      }

      if (key::had_state(GLFW_KEY_EQUAL, GLFW_MOD_SHIFT | GLFW_MOD_CONTROL, key::State::Press, key::State::Repeat)) {
        clay::update_scale(clay::scale + 0.1);
      }
      if (key::had_state(GLFW_KEY_MINUS, GLFW_MOD_SHIFT | GLFW_MOD_CONTROL, key::State::Press, key::State::Repeat)) {
        clay::update_scale(clay::scale - 0.1);
      }
      if (key::had_state(GLFW_KEY_BACKSPACE, GLFW_MOD_SHIFT | GLFW_MOD_CONTROL, key::State::Press)) { clay::update_scale(1.0); }

      if (key::had_state(GLFW_KEY_Z, GLFW_MOD_CONTROL, key::State::Press, key::State::Repeat)) { game::update_scale(game::scale + 0.1); }
      if (key::had_state(GLFW_KEY_X, GLFW_MOD_CONTROL, key::State::Press, key::State::Repeat)) { game::update_scale(game::scale - 0.1); }
      if (key::had_state(GLFW_KEY_C, GLFW_MOD_CONTROL, key::State::Press)) { game::update_scale(1.0); }

      if (key::had_state(GLFW_KEY_Q, key::State::Press)) {
        static bool debug_mode = false;
        debug_mode = !debug_mode;
        Clay_SetDebugModeEnabled(debug_mode);
      }

      if (key::had_state(GLFW_KEY_SPACE, key::State::Press)) {
        static bool play = false;
        if (!ma_sound_at_end(audio::get(audio::otherside))) { play = !play; }

        if (play) {
          ma_sound_start(audio::get(audio::otherside));
        } else {
          ma_sound_stop(audio::get(audio::otherside));
        }
      }

      if (key::had_state(GLFW_KEY_F1, key::State::Press)) {
        static bool vsync = false;
        vsync = !vsync;
        glfwSwapInterval(vsync);
      }

      if (key::had_state(GLFW_KEY_F11, key::State::Press)) {
        static int mode = (int)glfw::Mode::Borderless;
        glfw::set_mode(window, static_cast<glfw::Mode>(mode));
        mode = (mode + 1) % 3;
      }

      game::update(delta_time);
      logger::flush();

      tick_accumulator -= meta::TICK_TIME;
    }
  }
  return 0;
}

static void render_ui(float delta_time) {
  Clay_BeginLayout();
  Clay_TextElementConfig str_config = {
      .textColor = {0, 255, 0, 255},
        .fontSize = 10, .lineHeight = 15
  };

  CLAY({
      .id = clay::id("Root"),
      .layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0)}, .padding = {20, 20, 20, 20}},
  }) {
    CLAY_TEXT(clay_string(fps_str), &str_config);
  }

  clay::render(Clay_EndLayout(), delta_time);
}
