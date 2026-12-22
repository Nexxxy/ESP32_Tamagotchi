// Host side of the PC simulator (namespace pchost): the state that the PC versions of the platform seam (src/platform) and of the
// hardware layer (src/hal/pc) share with the simulator program (tools/pcsim): simulated time, key state, console queue, and the hook
// by which the window (or the script runner) is served while the application waits. Windows only. Not part of the firmware.
//
// Time: two modes.
//   real time   simulated time runs with the PC clock times the speed factor (--speed N); it can be paused and stepped. The
//               application waits really (power::idle / lightSleep call pump()).
//   virtual     simulated time moves only when the application waits (power::idle / lightSleep): the wait advances it at once. Used
//               for headless scripts: deterministic and as fast as the PC computes.
// Everything is called from one thread (the application thread), except pushConsoleLine(), which the console reader thread calls.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace pchost {

// ---- time ----

// Sets the mode and speed (>0; only used in real time) and the world time that the simulated RTC shows at simulated time 0
// (UTC seconds). Call before the application boots.
void configureTime(bool virtualTime, double speed, int64_t startUtcSeconds);
bool isVirtual();
double speed();
int64_t startUtcSeconds();

uint64_t nowUs();   // simulated monotonic time since start
uint64_t realUs();  // real monotonic time (QueryPerformanceCounter)

// Real time: pause the simulated time / move it on by ms while paused or not. Virtual time: pause has no meaning (it only
// moves when waiting).
void setPaused(bool paused);
bool paused();
void stepMs(uint32_t ms);

// Virtual time: move on by us, but not past the deadline (if one is set). Returns how far it moved.
uint64_t advanceVirtual(uint64_t us);
// Virtual time: the simulated time that advanceVirtual() must not pass (0 = none). The script runner sets the time of its next step.
void setDeadlineUs(uint64_t us);
uint64_t deadlineUs();

// ---- keys (the three buttons) and wake flags ----

// A key of a button (0 = L, 1 = M, 2 = R) goes down or up. A key going down is a wake source of the light sleep.
void setKey(int button, bool down);
bool keyDown(int button);
uint8_t keyMask();  // bit i set while button i is down

// Wake sources of the light sleep, set by the producers and cleared by waitForWake()/clearWake().
bool wakeByKey();
bool wakeByConsole();
void clearWake();

// ---- console (stands for the serial port) ----

// A line typed on the console (or taken from a script) is appended to the input of the serial port (with a line end). Thread safe.
void pushConsoleLine(const std::string& line);
int consoleAvailable();
int consoleRead();  // -1 if empty
// Starts the thread that reads stdin line by line into the console queue (once).
void startConsoleReader();
// Windows event handle (HANDLE as void*) that is signalled when the console queue gets a line; for the window's wait.
void* consoleEvent();

// ---- waiting ----

// The hook that the application's waiting calls to serve the outside world: it waits at most realMs real milliseconds, may return
// earlier (on any event), and handles window messages. Without a hook pump() just sleeps.
using PumpFn = void (*)(uint32_t realMs);
void setPump(PumpFn fn);
void pump(uint32_t realMs);

// ---- log output ----

// Called with every finished log line (without color codes and line end) that goes to the serial console.
using LineTap = void (*)(const char* line);
void setLineTap(LineTap fn);
void deliverLine(const char* line);
// Color codes of the logger on stdout: on if stdout is a console that understands them (set by initOutput()).
void initOutput();
bool colorOutput();
// Makes the logger write its color codes also to a stdout that is no console: the simulator reads the level of a line from them
// (tools/pcsim/capture.h).
void forceColorOutput();

// ---- reset, restart, files ----

// Reason of the last reset as the value of esp_reset_reason_t: 1 = power on (first start), 3 = software (after the command "reboot").
int resetReason();
void setResetReason(int reason);
// Starts the program again (same command line, reset reason 3) and ends this one. [[noreturn]]. In a headless script run it only
// logs to stderr and ends with exit code 4 (the script cannot go on).
[[noreturn]] void restartProcess(bool headless);
void setHeadless(bool headless);
bool headless();

// Folder of the emulated persistent state (NVS): <workspace>/_build/pcsim (created). The workspace is BUILD_WORKSPACE_DIRECTORY (set by
// "bz run") or the current folder. setStateDir() overrides it.
std::string stateDir();
void setStateDir(const std::string& dir);
// The file for the game's save data (option --save, src/hal/pc/storage_pc.cpp): empty = none, the save data then stay in memory and are
// gone when the simulator ends. The path is used as given (the caller resolves it).
std::string saveFile();
void setSaveFile(const std::string& path);
// A path as typed on the command line: absolute stays, a relative one is looked up in the current folder first, then in the
// workspace (the working folder of "bz run" is not the folder where the user typed the command).
std::string resolveInputPath(const std::string& path);
// An output path: relative to the workspace folder (or the current folder).
std::string resolveOutputPath(const std::string& path);
std::string workspaceDir();
// Creates the folder and its parents; true if it exists afterwards.
bool makeDirs(const std::string& dir);

}  // namespace pchost
