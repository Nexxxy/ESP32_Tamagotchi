// Serial commands (namespace commands): a non-blocking line reader on the serial port, polled from a scheduler timer
// ("serial", every kPollMs), and the dispatch of the commands. Parsing is src/core/cmdline (platform neutral). Meant to
// grow into the debug console.
//
//   time        world_time (UTC), local time, quality, RTC state, last sync, WLAN setting
//   time ntp    set the RTC from NTP (may block: WLAN connect, prompt for SSID and password if needed)
//   reboot      esp_restart() (software reset), for the proof of concept: does the system time survive?
//   panic       deliberate abort() (panic reset), same purpose
//   >L >M >R    press a button virtually (same path as the real buttons: buttons::poll() -> events -> ui::Machine)
//   >L+R 5s     hold buttons virtually for n seconds (">M 6s", ">L+R" alone = 5 s; 0 < n <= 600, up to 3 decimals);
//               keys case insensitive, any order; syntax in src/core/input/virtual_buttons.h
//   help        list of the commands
#pragma once

#include <cstdint>

#include "src/core/sched/sched.h"

namespace commands {

constexpr uint32_t kPollMs = 50;

// Starts the timer "serial".
void init(sched::Scheduler& scheduler);

}  // namespace commands
