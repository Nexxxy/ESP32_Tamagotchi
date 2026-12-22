#include "src/platform/pchost.h"

#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <deque>

#include <io.h>

namespace pchost {

namespace {

// ---- time ----
bool g_virtual = false;
double g_speed = 1.0;
int64_t g_startUtc = 0;
bool g_paused = false;
double g_simUs = 0;      // simulated time (real time mode: accumulated, so a fractional speed keeps its rest)
uint64_t g_lastRealUs = 0;
uint64_t g_virtualUs = 0;
uint64_t g_deadlineUs = 0;
bool g_timeStarted = false;

// ---- keys, wake ----
bool g_keys[3] = {false, false, false};
bool g_wakeKey = false;
bool g_wakeConsole = false;

// ---- console ----
CRITICAL_SECTION g_consoleLock;
bool g_consoleInit = false;
std::deque<char> g_console;
HANDLE g_consoleEvent = nullptr;
bool g_readerStarted = false;

// ---- misc ----
PumpFn g_pump = nullptr;
LineTap g_tap = nullptr;
bool g_color = false;
int g_resetReason = -1;
bool g_headless = false;
std::string g_stateDir;
std::string g_saveFile;

void ensureConsoleInit() {
    if (g_consoleInit) return;
    g_consoleInit = true;
    InitializeCriticalSection(&g_consoleLock);
    g_consoleEvent = CreateEventA(nullptr, FALSE, FALSE, nullptr);
}

DWORD WINAPI readerThread(LPVOID) {
    char buf[512];
    while (std::fgets(buf, sizeof(buf), stdin) != nullptr) {
        std::string line(buf);
        while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) line.pop_back();
        pushConsoleLine(line);
    }
    return 0;
}

bool isAbsolute(const std::string& p) {
    return (p.size() >= 2 && p[1] == ':') || (!p.empty() && (p[0] == '/' || p[0] == '\\'));
}

bool exists(const std::string& p) { return GetFileAttributesA(p.c_str()) != INVALID_FILE_ATTRIBUTES; }

}  // namespace

// ---- time ----

void configureTime(bool virtualTime, double speedFactor, int64_t startUtcSeconds) {
    g_virtual = virtualTime;
    g_speed = speedFactor > 0 ? speedFactor : 1.0;
    g_startUtc = startUtcSeconds;
    g_simUs = 0;
    g_virtualUs = 0;
    g_lastRealUs = realUs();
    g_timeStarted = true;
}

bool isVirtual() { return g_virtual; }
double speed() { return g_speed; }
int64_t startUtcSeconds() { return g_startUtc; }

uint64_t realUs() {
    static LARGE_INTEGER freq = {};
    if (freq.QuadPart == 0) QueryPerformanceFrequency(&freq);
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return static_cast<uint64_t>(now.QuadPart / freq.QuadPart * 1000000ULL + now.QuadPart % freq.QuadPart * 1000000ULL / freq.QuadPart);
}

uint64_t nowUs() {
    if (g_virtual) return g_virtualUs;
    const uint64_t r = realUs();
    if (!g_timeStarted) {  // not configured: real time, speed 1
        g_timeStarted = true;
        g_lastRealUs = r;
    }
    if (!g_paused) g_simUs += static_cast<double>(r - g_lastRealUs) * g_speed;
    g_lastRealUs = r;
    return static_cast<uint64_t>(g_simUs);
}

void setPaused(bool p) {
    if (p == g_paused) return;
    nowUs();  // take over the time up to now (while running) or note the moment of the resume
    g_paused = p;
    g_lastRealUs = realUs();
}

bool paused() { return g_paused; }

void stepMs(uint32_t ms) {
    if (g_virtual) {
        g_virtualUs += static_cast<uint64_t>(ms) * 1000;
        return;
    }
    nowUs();
    g_simUs += static_cast<double>(ms) * 1000.0;
}

uint64_t advanceVirtual(uint64_t us) {
    if (g_deadlineUs != 0) {
        if (g_virtualUs >= g_deadlineUs) return 0;
        if (g_virtualUs + us > g_deadlineUs) us = g_deadlineUs - g_virtualUs;
    }
    g_virtualUs += us;
    return us;
}

void setDeadlineUs(uint64_t us) { g_deadlineUs = us; }
uint64_t deadlineUs() { return g_deadlineUs; }

// ---- keys ----

void setKey(int button, bool down) {
    if (button < 0 || button > 2) return;
    if (down && !g_keys[button]) g_wakeKey = true;
    g_keys[button] = down;
}

bool keyDown(int button) { return button >= 0 && button <= 2 && g_keys[button]; }

uint8_t keyMask() {
    uint8_t m = 0;
    for (int i = 0; i < 3; ++i) {
        if (g_keys[i]) m = static_cast<uint8_t>(m | (1u << i));
    }
    return m;
}

bool wakeByKey() { return g_wakeKey || keyMask() != 0; }

bool wakeByConsole() {
    ensureConsoleInit();
    return g_wakeConsole;
}

void clearWake() {
    g_wakeKey = false;
    g_wakeConsole = false;
}

// ---- console ----

void pushConsoleLine(const std::string& line) {
    ensureConsoleInit();
    EnterCriticalSection(&g_consoleLock);
    for (char c : line) g_console.push_back(c);
    g_console.push_back('\n');
    g_wakeConsole = true;
    LeaveCriticalSection(&g_consoleLock);
    SetEvent(g_consoleEvent);
}

int consoleAvailable() {
    ensureConsoleInit();
    EnterCriticalSection(&g_consoleLock);
    const int n = static_cast<int>(g_console.size());
    LeaveCriticalSection(&g_consoleLock);
    return n;
}

int consoleRead() {
    ensureConsoleInit();
    int c = -1;
    EnterCriticalSection(&g_consoleLock);
    if (!g_console.empty()) {
        c = static_cast<unsigned char>(g_console.front());
        g_console.pop_front();
    }
    LeaveCriticalSection(&g_consoleLock);
    return c;
}

void startConsoleReader() {
    ensureConsoleInit();
    if (g_readerStarted) return;
    g_readerStarted = true;
    HANDLE h = CreateThread(nullptr, 0, &readerThread, nullptr, 0, nullptr);
    if (h != nullptr) CloseHandle(h);
}

void* consoleEvent() {
    ensureConsoleInit();
    return g_consoleEvent;
}

// ---- waiting ----

void setPump(PumpFn fn) { g_pump = fn; }

void pump(uint32_t realMs) {
    if (g_pump != nullptr) {
        g_pump(realMs);
    } else if (realMs > 0) {
        Sleep(realMs);
    }
}

// ---- log output ----

void setLineTap(LineTap fn) { g_tap = fn; }

void deliverLine(const char* line) {
    if (g_tap != nullptr) g_tap(line);
}

void initOutput() {
    // Binary stdout: the logger writes "\r\n" itself, text mode would turn that into "\r\r\n".
    _setmode(_fileno(stdout), 0x8000 /* _O_BINARY */);
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    g_color = false;
    if (out != INVALID_HANDLE_VALUE && GetConsoleMode(out, &mode) != 0) {
        g_color = SetConsoleMode(out, mode | 0x0004 /* ENABLE_VIRTUAL_TERMINAL_PROCESSING */) != 0;
    }
}

bool colorOutput() { return g_color; }
void forceColorOutput() { g_color = true; }

// ---- reset, restart, files ----

int resetReason() {
    if (g_resetReason < 0) {
        const char* env = std::getenv("TAMASIM_RESET_REASON");
        g_resetReason = env != nullptr ? std::atoi(env) : 1;  // 1 = ESP_RST_POWERON
    }
    return g_resetReason;
}

void setResetReason(int reason) { g_resetReason = reason; }

void setHeadless(bool h) { g_headless = h; }
bool headless() { return g_headless; }

void restartProcess(bool isHeadless) {
    std::fflush(stdout);
    if (isHeadless) {
        std::fprintf(stderr, "tamasim: the application asked for a restart; not possible in a headless script run, ending (exit code 4)\n");
        std::exit(4);
    }
    SetEnvironmentVariableA("TAMASIM_RESET_REASON", "3");  // ESP_RST_SW
    STARTUPINFOA si = {};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi = {};
    std::string cmd = GetCommandLineA();
    if (CreateProcessA(nullptr, &cmd[0], nullptr, nullptr, TRUE, 0, nullptr, nullptr, &si, &pi)) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        std::exit(0);
    }
    std::fprintf(stderr, "tamasim: restart failed (CreateProcess error %lu)\n", static_cast<unsigned long>(GetLastError()));
    std::exit(5);
}

std::string workspaceDir() {
    const char* ws = std::getenv("BUILD_WORKSPACE_DIRECTORY");
    if (ws != nullptr && ws[0] != '\0') return ws;
    char cwd[MAX_PATH];
    const DWORD n = GetCurrentDirectoryA(sizeof(cwd), cwd);
    return n > 0 && n < sizeof(cwd) ? std::string(cwd) : std::string(".");
}

bool makeDirs(const std::string& dir) {
    if (dir.empty()) return false;
    if (exists(dir)) return true;
    std::string parent;
    const size_t cut = dir.find_last_of("/\\");
    if (cut != std::string::npos && cut > 0) {
        parent = dir.substr(0, cut);
        if (parent.size() > 2 || (parent.size() == 2 && parent[1] != ':')) makeDirs(parent);
    }
    CreateDirectoryA(dir.c_str(), nullptr);
    return exists(dir);
}

std::string stateDir() {
    if (g_stateDir.empty()) g_stateDir = workspaceDir() + "/_build/pcsim";
    makeDirs(g_stateDir);
    return g_stateDir;
}

void setStateDir(const std::string& dir) { g_stateDir = dir; }

std::string saveFile() { return g_saveFile; }

void setSaveFile(const std::string& path) { g_saveFile = path; }

std::string resolveInputPath(const std::string& path) {
    if (isAbsolute(path) || exists(path)) return path;
    const std::string inWorkspace = workspaceDir() + "/" + path;
    return exists(inWorkspace) ? inWorkspace : path;
}

std::string resolveOutputPath(const std::string& path) {
    if (isAbsolute(path)) return path;
    return workspaceDir() + "/" + path;
}

}  // namespace pchost
