// Waiting between scheduler runs. Awake waiting only for now (the CPU rests in
// vTaskDelay); light sleep comes later (F12).
#pragma once

#include <cstdint>

namespace power {

// Longest single wait. Keeps the main loop responsive even if nothing is scheduled.
constexpr uint32_t kMaxIdleMs = 100;

// Waits up to ms (capped to kMaxIdleMs). Below one RTOS tick it only yields the CPU.
void idle(uint32_t ms);

}  // namespace power
