// Serial commands (namespace commands): a non-blocking line reader on the serial port, polled from a scheduler timer
// ("serial", every kPollMs), and the firmware commands. Parsing is src/core/cmdline (platform neutral).
//
// Every complete line goes to the game console (gameplay::execute, tama::console, protocol in src/core/console/PROTOCOL.md)
// first: it knows the game commands (help, info, start, reset, state, get, set, act, time, time run, time warp, evt,
// B_L/B_M/B_R/B_LR/btn). What it does not know reaches the Host of this module (host()): the firmware commands below. Every
// command gets exactly one reply line ("> ok ..." or "> err <command>: <text>", written as an info line of the log); a typed
// line is never echoed (an unknown command is answered with its length only: a password typed by mistake must not reach the
// log). A serial line also counts as activity: the idle time starts anew (app::noteActivity()).
//
//   time world    world_time (UTC), local time, quality, RTC state, last sync, WLAN setting (log lines "time: ...")
//   time ntp      set the RTC from NTP (may block: WLAN connect, prompt for SSID and password if needed)
//   time speed [n]  game speed factor 0-1440 (0 = pause, 1 = real time, the value after the boot); without n it shows it.
//                 The console command "time" alone is the game time (minute, day, clock), "time run/warp" run the game.
//   room [<name>|auto]  debug: shows the pet in a room (playroom, kitchen, home, utility, bathroom, sickroom) instead of current_room of the
//                 game, visu walks it there; "auto" gives the decision back to the game; without an argument it shows the state
//                 ("> ok room=<name|auto> current_room=<room> shown=<room> in_transit=<0|1>")
//   save now|erase  the save data of the game (src/gameplay.h): write the running life now, or delete the stored one (the life goes on,
//                 the next boot starts at the egg selection); reply "> ok save now" / "> ok save erase"
//   save erase all  like "save erase", and deletes the stored grade (the difficulty chosen last, key "level"), so the next start logs
//                 "game: level=0 (default)" and "game: load none"; the running program keeps its grade. Reply "> ok save erase all"
//   health        writes the line "health: ..." of the running window at once and starts a new window (src/app.cpp). Reply "> ok health"
//   alive on|off  writes the line "alive #n ..." once a second or not, until the restart (after the boot: APP_ALIVE_LOG, h/app_config.h).
//                 Reply "> ok alive on" / "> ok alive off"; else "> err alive: Aufruf alive on | off". The line "health: ..." once a
//                 minute is not affected (src/app.cpp)
//   minigame bench [s]  frame rate measurement of the minigame picture (src/minigame_bench), s seconds per detail level (1-20, default 6).
//                 Reply "> ok minigame bench s=6" at once, then the lines "minigame bench: ..."; "> err minigame: ..." without a display, with
//                 the display off or while a measurement runs
//   reboot        esp_restart() (software reset), for the proof of concept: does the system time survive? Saves the game first
//                 ("game: save reboot"), so the time since the last save point is not counted as off time
//   panic         deliberate abort() (panic reset), same purpose
//   >L >M >R      press a button virtually (same path as the real buttons: buttons::poll() -> events -> ui::Machine)
//   >L+R 5s       hold buttons virtually for n seconds (">M 6s", ">L+R" alone = 5 s; 0 < n <= 600, up to 3 decimals);
//                 keys case insensitive, any order; syntax in src/core/input/virtual_buttons.h
//   B_L B_M B_R B_LR [ms], btn <L|M|R|LR> [ms]
//                 console form of the buttons: up to 500 ms (default 100) a press, longer a hold for that time
//   wake          does nothing (debug line): the serial line itself wakes the device from light sleep; the characters that
//                 wake the chip are lost, so send a line like this first and the real commands after the wake
//   help          the console's list, with these commands at the end
#pragma once

#include <cstdint>

#include "src/core/console/console.h"
#include "src/core/sched/sched.h"

namespace commands {

constexpr uint32_t kPollMs = 50;

// The host of the game console: the firmware commands (above), the buttons and the help lines. Valid from the start of the
// program (a function-local object).
tama::console::Host& host();

// Starts the timer "serial" (it does not wake the device from light sleep).
void init(sched::Scheduler& scheduler);

// The device was just woken by the serial port: for 200 ms an unknown line (the cut rest of the line that woke the
// chip) gets an extra debug line saying so; a half line in the reader is dropped.
void noteUartWake();

}  // namespace commands
