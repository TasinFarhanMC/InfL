#pragma once
#include "systems/logger.hpp"
#include <betr/chrono.hpp>
#include <betr/vector.hpp>
#include <glad/gl.h>
#include <math.hpp>

class SubAlloc {
  betr::Vector<GLsync> syncs;
  u32 index = 0;
  double stall = 0;

  static constexpr float ALPHA = 0.95;
  static constexpr float BETA = 0.50;
  static constexpr float GAMMA = 0.20;
  static constexpr float DELTA = 0;

public:
  u32 item_count;

  void init(u32 item_count, u32 slot_count) {
    this->item_count = item_count;
    syncs.resize(slot_count);
    for (GLsync &sync : syncs) { sync = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0); }
  }

  void clean() {
    for (GLsync sync : syncs) { glDeleteSync(sync); }
    syncs.clear();
  }

  void sync(float delta_time) {
    if (delta_time == 0) { return; }

    HighResClock::time_point start = HighResClock::now();
    glClientWaitSync(syncs[index], GL_SYNC_FLUSH_COMMANDS_BIT, GL_TIMEOUT_IGNORED);
    HighResClock::time_point end = HighResClock::now();
    HighResClock::duration time = end - start;
    if (time < HighResClock::duration(0)) { time = HighResClock::duration(0); }
    stall = (1 - ALPHA) * duration_cast<Duration<double, Unit>>(time).count() / delta_time + ALPHA * stall;
  }

  bool check_capacity(u32 count) {
    if (stall >= BETA) {
      syncs.emplace_back(glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0));
      LOG_INFO("SubAlloc", "Stall [{:.0f}%] > {:.0f}%. New slot count {}", stall * 100, BETA * 100, syncs.size());
      stall *= DELTA;
      return false;
    }

    if (count <= item_count) { return true; }

    LOG_INFO("SubAlloc", "Reallocating to [{}]. Count [{}] > Capacity [{}]", item_count * 2, count, item_count);

    if (stall >= GAMMA) {
      syncs.emplace_back(glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0));
      LOG_INFO("SubAlloc", "Stall [{:.0f}%] > {:.0f}%. New slot count {}", stall * 100, GAMMA * 100, syncs.size());
      stall *= DELTA;
    }

    item_count *= 2;
    return false;
  }

  void update() {
    glDeleteSync(syncs[index]);
    syncs[index] = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
  }

  void advance() { index = (index + 1) % syncs.size(); }

  u64 capacity() { return syncs.size() * item_count; }
  inline uintptr_t offset() { return static_cast<uintptr_t>(index * item_count); }
};
