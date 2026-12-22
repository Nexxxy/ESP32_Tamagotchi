// PC simulator of the Tamagotchi firmware (tamasim): runs the application wiring of the firmware (src/app.cpp with the game core
// src/core, the visualization src/visu and the library libs/LUXEL) on the PC, on the PC versions of the hardware layer (src/hal/pc) and
// of the platform seam (src/platform). The display shows what the 280x240 panel would show. NOT emulated: CPU speed and the SPI/DMA
// timing of the ESP32 (the game runs much faster here), RAM limits and the chip's light sleep; time is simulated (see --speed).
//
//   bz run //tools/pcsim:tamasim                                          window, keys Left/Down/Right or A/S/D = L/M/R
//   bz run //tools/pcsim:tamasim '--' --headless --script tools/pcsim/scripts/smoke.txt   no window, virtual time, script (exit code)
//
// Options (bz run needs a quoted '--' before them in PowerShell):
//   --scale N          window scale factor 1..8 (default 3)
//   --speed X          simulated time runs X times faster than real time (default 1; window mode only)
//   --utc "YYYY-MM-DD HH:MM:SS"   world time (UTC) at start (default: the PC clock); the room window follows Europe/Berlin local time
//   --headless         no window; time is virtual (moves only while the application waits), so runs are fast and repeatable
//   --script FILE      run a usecase file (see tools/pcsim/script.h); the program ends with it, exit code 0 = all expects held
//   --shot FILE        write a screenshot after --shot-after seconds (default 1) of simulated time and end
//   --run SEC          end after SEC seconds of simulated time
//   --out DIR          folder for relative screenshot names (default _build/pcsim/shots)
//   --state-dir DIR    folder of the emulated NVS (default _build/pcsim)
//   --save FILE        file of the save data of the game (a relative name is relative to the workspace): the life is written to it at the
//                      save points and found again by the next start with the same file ("game: load ok ..."); without the option the save
//                      data live in memory only and a new start begins at the egg selection. The off time is the world time (--utc, else
//                      the PC clock) of this start minus the one of the save: give a later --utc to simulate a pause, or use the console
//                      command "time off <duration>"
//   --no-console       do not read commands from stdin (window mode reads lines like ">R", ">L+R 5s", "time" from the console)
// With --script also:
//   --report FILE      machine readable result (lines "key<TAB>value...", see below)
//   --check            only parse the file and print the canonical instruction list (tools/pcsim/script.h), nothing runs
//   Without --save the run has its own temporary save file and NVS folder (removed at the end), with --save the file is emptied first;
//   without --utc the world time starts at 2026-03-02 09:00:00. "restart" starts the program again for the rest of the file (internal
//   options --part, --carry, --utc-s).
//   Exit codes: 0 = passed, 1 = failed, 2 = usage or parse error, 3 = window not opened, 4 = the application asked for a restart,
//   5 = skipped ("only hil").
//   Report: "title T", "covers C" (each), "result ok|failed|skipped", "step <n> ok|failed|notrun <text>" (each), on failure
//   "fail <file> <line> <step> <expected> <reason>", "state <name> <comparable 0|1> <exact get line>" (each), "comparable 0|1" (0 after
//   a "restart after"), "duration_sim_ms N"; fields separated by one tab.
// Keys in the window: P pause, . (period) single step of 50 ms while paused, F12 screenshot (--out folder).
#include <windows.h>

#include <io.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <memory>
#include <string>

#include <WorldTime/Civil.h>

#include "src/app.h"
#include "src/platform/pchost.h"
#include "tools/pcsim/capture.h"
#include "tools/pcsim/script.h"
#include "tools/pcsim/shot.h"
#include "tools/pcsim/usecase.h"
#include "tools/pcsim/window.h"

namespace {

struct Options {
    int scale = 3;
    double speed = 1.0;
    bool utcGiven = false;
    int64_t utc = 0;
    bool headless = false;
    std::string script;
    std::string shot;
    double shotAfterS = 1.0;
    double runS = 0;
    std::string outDir = "_build/pcsim/shots";
    std::string stateDir;
    std::string saveFile;
    bool noConsole = false;
    bool check = false;
    std::string reportFile;
    int part = 1;              // internal: parts of a usecase after a "restart"
    std::string carryFile;     // internal
};

void usage() {
    std::fprintf(stderr,
                 "usage: tamasim [--scale N] [--speed X] [--utc \"YYYY-MM-DD HH:MM:SS\"] [--headless] [--script FILE]\n"
                 "               [--shot FILE [--shot-after SEC]]\n"
                 "               [--run SEC] [--out DIR] [--state-dir DIR] [--save FILE] [--no-console]\n"
                 "               [--check] [--report FILE]   (with --script)\n"
                 "  --save FILE: the game's save data (the life) are kept in that file; a new start with the same file goes on with the life\n"
                 "  window: keys Left/Down/Right or A/S/D = buttons L/M/R, P pause, . step, F12 screenshot; console lines act like the serial port\n"
                 "  headless: needs --script, --shot or --run (virtual time, no window)\n");
}

bool parseUtc(const char* text, int64_t& out) {
    int y, mo, d, h, mi, s;
    if (std::sscanf(text, "%d-%d-%d%*[ T]%d:%d:%d", &y, &mo, &d, &h, &mi, &s) != 6) return false;
    worldtime::DateTime dt;
    dt.year = y;
    dt.month = static_cast<uint8_t>(mo);
    dt.day = static_cast<uint8_t>(d);
    dt.hour = static_cast<uint8_t>(h);
    dt.minute = static_cast<uint8_t>(mi);
    dt.second = static_cast<uint8_t>(s);
    if (!worldtime::isValid(dt)) return false;
    out = worldtime::toSeconds(dt);
    return true;
}

bool parseArgs(int argc, char** argv, Options& o) {
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        auto next = [&](const char* name) -> const char* {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "tamasim: %s needs a value\n", name);
                return nullptr;
            }
            return argv[++i];
        };
        const char* v = nullptr;
        if (a == "--help" || a == "-h") {
            usage();
            std::exit(0);
        } else if (a == "--headless") {
            o.headless = true;
        } else if (a == "--no-console") {
            o.noConsole = true;
        } else if (a == "--check") {
            o.check = true;
        } else if (a == "--report") {
            if ((v = next("--report")) == nullptr) return false;
            o.reportFile = v;
        } else if (a == "--part") {
            if ((v = next("--part")) == nullptr) return false;
            o.part = std::atoi(v);
        } else if (a == "--carry") {
            if ((v = next("--carry")) == nullptr) return false;
            o.carryFile = v;
        } else if (a == "--utc-s") {
            if ((v = next("--utc-s")) == nullptr) return false;
            o.utc = std::strtoll(v, nullptr, 10);
            o.utcGiven = true;
        } else if (a == "--scale") {
            if ((v = next("--scale")) == nullptr) return false;
            o.scale = std::atoi(v);
        } else if (a == "--speed") {
            if ((v = next("--speed")) == nullptr) return false;
            o.speed = std::atof(v);
            if (o.speed <= 0) {
                std::fprintf(stderr, "tamasim: --speed must be greater than 0\n");
                return false;
            }
        } else if (a == "--utc") {
            if ((v = next("--utc")) == nullptr) return false;
            if (!parseUtc(v, o.utc)) {
                std::fprintf(stderr, "tamasim: --utc wants \"YYYY-MM-DD HH:MM:SS\"\n");
                return false;
            }
            o.utcGiven = true;
        } else if (a == "--script") {
            if ((v = next("--script")) == nullptr) return false;
            o.script = v;
        } else if (a == "--shot") {
            if ((v = next("--shot")) == nullptr) return false;
            o.shot = v;
        } else if (a == "--shot-after") {
            if ((v = next("--shot-after")) == nullptr) return false;
            o.shotAfterS = std::atof(v);
        } else if (a == "--run") {
            if ((v = next("--run")) == nullptr) return false;
            o.runS = std::atof(v);
        } else if (a == "--out") {
            if ((v = next("--out")) == nullptr) return false;
            o.outDir = v;
        } else if (a == "--state-dir") {
            if ((v = next("--state-dir")) == nullptr) return false;
            o.stateDir = v;
        } else if (a == "--save") {
            if ((v = next("--save")) == nullptr) return false;
            o.saveFile = v;
        } else {
            std::fprintf(stderr, "tamasim: unknown option %s\n", a.c_str());
            return false;
        }
    }
    if (o.check && o.script.empty()) {
        std::fprintf(stderr, "tamasim: --check needs --script\n");
        return false;
    }
    if (o.headless && o.script.empty() && o.shot.empty() && o.runS <= 0) {
        std::fprintf(stderr, "tamasim: --headless needs --script, --shot or --run (it has no window to close)\n");
        return false;
    }
    return true;
}

constexpr const char* kUsecaseStart = "2026-03-02 09:00:00";  // world time (UTC) of a usecase without --utc

pcsim::UsecaseRunner* g_usecase = nullptr;  // the runner of a usecase file (for the line tap)

void usecaseTap(const char* line) {
    const pcsim::LogLevel level = pcsim::takeCapturedLine();
    g_usecase->record(line, level);
}

std::string quoted(const std::string& s) {
    std::string out = s;
    while (!out.empty() && out.back() == '\\') out.pop_back();
    return "\"" + out + "\"";
}

// The command line of the next part of a usecase (without --part, --carry, --utc-s).
std::string nextCommandLine(const Options& o, const std::string& save, const std::string& stateDir, const std::string& outDir,
                            const std::string& report) {
    char exe[MAX_PATH];
    GetModuleFileNameA(nullptr, exe, sizeof(exe));
    std::string cmd = quoted(exe) + " --script " + quoted(pchost::resolveInputPath(o.script)) + " --save " + quoted(save) + " --state-dir " +
                      quoted(stateDir) + " --out " + quoted(outDir) + " --scale " + std::to_string(o.scale) + " --speed " + std::to_string(o.speed);
    if (!report.empty()) cmd += " --report " + quoted(report);
    if (o.headless) cmd += " --headless";
    if (o.noConsole) cmd += " --no-console";
    cmd += " --carry " + quoted(save + ".part" + std::to_string(o.part + 1));
    return cmd;
}

void removeTree(const std::string& dir) {
    WIN32_FIND_DATAA found;
    const HANDLE h = FindFirstFileA((dir + "\\*").c_str(), &found);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            const std::string name = found.cFileName;
            if (name == "." || name == "..") continue;
            const std::string path = dir + "\\" + name;
            if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
                removeTree(path);
            } else {
                DeleteFileA(path.c_str());
            }
        } while (FindNextFileA(h, &found) != 0);
        FindClose(h);
    }
    RemoveDirectoryA(dir.c_str());
}

// A folder of its own for this run in the temp folder (runs at the same time do not meet).
std::string makeRunDir() {
    char temp[MAX_PATH];
    const DWORD n = GetTempPathA(sizeof(temp), temp);
    const std::string base = n > 0 && n < sizeof(temp) ? std::string(temp) : std::string(".\\");
    const std::string dir = base + "tamasim-" + std::to_string(GetCurrentProcessId()) + "-" + std::to_string(GetTickCount64());
    CreateDirectoryA(dir.c_str(), nullptr);
    return dir;
}

}  // namespace

int main(int argc, char** argv) {
    Options o;
    if (!parseArgs(argc, argv, o)) {
        usage();
        return 2;
    }
    const std::string outDir = pchost::resolveOutputPath(o.outDir);

    pcsim::Usecase usecase;
    const bool haveScript = !o.script.empty();
    pcsim::UcRunOptions run;
    std::string runDir;  // own temporary folder of this run, removed at the end
    std::string save = o.saveFile.empty() ? std::string() : pchost::resolveOutputPath(o.saveFile);
    std::string stateDir = o.stateDir.empty() ? std::string() : pchost::resolveOutputPath(o.stateDir);
    if (haveScript) {
        std::string err;
        if (!pcsim::parseUsecase(o.script, usecase, err)) {
            std::fprintf(stderr, "tamasim: %s\n", err.c_str());
            return 2;
        }
        if (o.check) {
            const std::string text = pcsim::canonicalForm(usecase);
            _setmode(_fileno(stdout), 0x8000 /* _O_BINARY */);
            std::fwrite(text.data(), 1, text.size(), stdout);
            return 0;
        }
        run.reportFile = o.reportFile.empty() ? std::string() : pchost::resolveOutputPath(o.reportFile);
        if (usecase.only == "hil") {
            pcsim::UsecaseRunner(usecase, run).writeSkipped();
            std::fprintf(stderr, "script: skipped (only hil)\n");
            return 5;
        }
        if (!o.utcGiven) parseUtc(kUsecaseStart, o.utc);
        o.utcGiven = true;
        if (save.empty() || stateDir.empty()) {
            runDir = makeRunDir();
            if (save.empty()) save = runDir + "/save.txt";
            if (stateDir.empty()) stateDir = runDir;
        }
        if (o.part == 1) DeleteFileA(save.c_str());  // a usecase starts with empty storage
        run.shotDir = outDir;
        run.part = o.part;
        run.carryFile = o.carryFile;
        run.startUtc = o.utc;
        run.nextCommandLine = nextCommandLine(o, save, stateDir, outDir, run.reportFile);
        run.nextCarryFile = save + ".part" + std::to_string(o.part + 1);
    }
    if (!stateDir.empty()) pchost::setStateDir(stateDir);
    if (!save.empty()) pchost::setSaveFile(save);

    pchost::initOutput();
    pchost::setHeadless(o.headless);
    pchost::configureTime(o.headless, o.headless ? 1.0 : o.speed, o.utcGiven ? o.utc : static_cast<int64_t>(std::time(nullptr)));

    std::unique_ptr<pcsim::UsecaseRunner> runner;
    if (haveScript) {
        runner = std::make_unique<pcsim::UsecaseRunner>(usecase, run);
        std::string err;
        if (!runner->init(err) || !pcsim::startCapture()) {
            std::fprintf(stderr, "tamasim: %s\n", err.empty() ? "cannot capture stdout" : err.c_str());
            return 2;
        }
        g_usecase = runner.get();
        pchost::setLineTap(&usecaseTap);
    }

    if (!o.headless) {
        pcsim::WindowOptions wo;
        wo.scale = o.scale;
        wo.shotDir = outDir;
        if (!pcsim::openWindow(wo)) return 3;
        if (!o.noConsole) pchost::startConsoleReader();
    }

    // Targets in simulated time for --shot and --run (virtual time must not run past them).
    const uint64_t shotAtUs = o.shot.empty() ? 0 : static_cast<uint64_t>(o.shotAfterS * 1e6);
    const uint64_t runUs = o.runS > 0 ? static_cast<uint64_t>(o.runS * 1e6) : 0;
    uint64_t firstTarget = 0;
    for (uint64_t t : {shotAtUs, runUs}) {
        if (t != 0 && (firstTarget == 0 || t < firstTarget)) firstTarget = t;
    }
    if (o.headless && firstTarget != 0 && !haveScript) pchost::setDeadlineUs(firstTarget);

    app::boot();

    bool shotDone = false;
    for (;;) {
        app::run();
        if (runner != nullptr && runner->step()) {
            const int code = runner->finish();
            if (!runDir.empty()) removeTree(runDir);
            return code;
        }
        const uint64_t now = pchost::nowUs();
        if (!o.shot.empty() && !shotDone && now >= shotAtUs) {
            shotDone = true;
            const bool absolute = o.shot.size() >= 2 && (o.shot[1] == ':' || o.shot[0] == '/' || o.shot[0] == '\\');
            const std::string path = absolute ? o.shot : outDir + "/" + o.shot;
            if (!pcsim::saveScreenshot(path)) return 1;
            std::fprintf(stderr, "tamasim: screenshot %s\n", path.c_str());
            if (runUs == 0) return 0;
            if (o.headless) pchost::setDeadlineUs(runUs);
        }
        if (runUs != 0 && now >= runUs) return 0;
    }
}
