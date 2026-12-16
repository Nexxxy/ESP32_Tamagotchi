// Waiting between scheduler runs (namespace power):
//   idle()        awake waiting: the CPU rests in vTaskDelay (capped).
//   lightSleep()  light sleep of the whole chip until a wake source fires: a button (GPIO wakeup, LOW =
//                 pressed), the serial port (UART wakeup) or a timer. Used while the display is off.
#pragma once

#include <cstdint>

namespace power {

// Longest single wait. Keeps the main loop responsive even if nothing is scheduled.
constexpr uint32_t kMaxIdleMs = 100;

// Waits up to ms (capped to kMaxIdleMs). Below one RTOS tick it only yields the CPU.
void idle(uint32_t ms);

// What woke the chip from light sleep. Other: anything else, also a sleep that did not start (error).
enum class WakeCause : uint8_t { Button, Uart, Timer, Other };

// lightSleep() without a timer wake source (the same value as sched::kNever).
constexpr uint32_t kNoTimer = 0xFFFFFFFFu;

// Name of the cause for the log: "button", "uart", "timer", "other".
const char* wakeCauseName(WakeCause cause);

// Light sleep until the first wake source fires, at most maxMs (kNoTimer: no timer wake source; 0: returns
// Timer at once without sleeping). Wake sources:
//   - the three buttons (buttons::pin(), GPIO wakeup on LOW level; a button already pressed wakes at once),
//   - the serial port UART0 (a few RX edges, uart_set_wakeup_threshold; the characters that wake the chip are
//     lost, the following ones arrive normally),
//   - the timer (maxMs).
// The serial output is flushed first. The GPIO wake sources are switched off again on return, so the normal
// button polling is not disturbed. esp_timer time keeps running during the sleep (the IDF adds the sleep time),
// so the caller can measure how long it slept with esp_timer_get_time(). Wakes only the main loop; call it from
// the Arduino loop task. Not used with the radio on (WLAN is only up while a sync runs).
WakeCause lightSleep(uint32_t maxMs);

}  // namespace power
