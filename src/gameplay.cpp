#include "src/gameplay.h"

#include <cstdio>

#include <esp_system.h>
#include <esp_timer.h>
#include <Log/Log.h>

#include "app_config.h"
#include "src/commands.h"
#include "src/core/balance/balance_gen.h"
#include "src/core/console/console.h"
#include "src/core/gametime/gametime.h"
#include "src/core/pet/from_game.h"
#include "src/timekeeping.h"
#include "src/visu/image_id.h"

namespace gameplay {

namespace {

constexpr int32_t kMinPerDay = 1440;
// Default of the balancing parameter simulation.start_uhrzeit (tools/sim/schema/params.json): the start time without a
// world_time when APP_GAME_START_CLOCK is -1.
constexpr int32_t kFallbackStartClock = 900;
constexpr uint32_t kMaxTimerMs = 0xFFFFFFFEu;  // sched::kNever is 0xFFFFFFFF

uint64_t nowUs() { return static_cast<uint64_t>(esp_timer_get_time()); }

unsigned long ul(uint64_t v) { return static_cast<unsigned long>(v); }

// The console writes its lines in pieces; every complete line becomes one info line of the log, exactly the protocol text
// ("> ok min=0 ...", "#evt 12 schlupf").
class LogOutput : public tama::console::Output {
public:
    void write(const char* data, size_t len) override {
        for (size_t i = 0; i < len; ++i) {
            const char c = data[i];
            if (c == '\n') {
                buf_[n_] = '\0';
                Log::info << buf_ << Log::endd;
                n_ = 0;
            } else if (c != '\r' && n_ + 1 < sizeof(buf_)) {
                buf_[n_++] = c;
            }
        }
    }

private:
    char buf_[512];
    size_t n_ = 0;
};

tama::Balance g_balance = tama::defaultBalance();  // the balance of the device: the schema defaults, difficulty normal
LogOutput g_out;
tama::console::Console g_console(g_balance, g_out, &commands::host());
gametime::GameClock g_clock;

sched::Scheduler* g_sched = nullptr;
pet::Pet* g_pet = nullptr;
Hooks* g_hooks = nullptr;
sched::Handle g_minuteTimer = sched::kInvalidHandle;
sched::Handle g_overlayTimer = sched::kInvalidHandle;

bool g_running = false;                      // a life runs (the pet exists and the life has begun)
pet::Overlay g_overlay = pet::Overlay::None;
int g_lastStage = 0;                         // stage of the core at the last refresh
pet::Look g_look;                            // the picture state shown (and logged) last
bool g_appliedLamp = true;                   // what the screen got last
int g_appliedPoo = 0;
Status g_appliedStatus;

uint8_t round100(double v) {
    if (!(v > 0)) return 0;
    if (v >= 100) return 100;
    return static_cast<uint8_t>(v + 0.5);
}

bool same(const Status& a, const Status& b) {
    return a.hp == b.hp && a.satiety == b.satiety && a.fitness == b.fitness && a.fun == b.fun && a.sick == b.sick;
}

// "35.2" for 35234 ms (one decimal, rounded down).
void formatSeconds(char* out, size_t size, uint64_t ms) { std::snprintf(out, size, "%lu.%lu", ul(ms / 1000), ul(ms % 1000 / 100)); }

const char* speciesName(pet::Species s) {
    switch (s) {
        case pet::Species::Cat: return "cat";
        case pet::Species::Dog: return "dog";
        case pet::Species::Owl: return "owl";
    }
    return "?";
}

// The minute of the day the next life starts at (APP_GAME_START_CLOCK).
int32_t startClockValue() {
#if APP_GAME_START_CLOCK >= 0
    return APP_GAME_START_CLOCK % kMinPerDay;
#else
    const worldtime::Now now = timekeeping::clock().now();
    if (!now.valid()) return kFallbackStartClock;
    const worldtime::LocalTime lt = worldtime::toLocal(worldtime::kEuropeBerlin, now.utc);
    return lt.time.hour * 60 + lt.time.minute;
#endif
}

uint32_t seedValue() {
#if APP_GAME_SEED >= 0
    return static_cast<uint32_t>(APP_GAME_SEED);
#else
    return esp_random();
#endif
}

// Clock of the game now: the last game minute, before the first one the start time of the life.
int32_t currentClock() {
    const tama::game::Pet& core = g_console.pet();
    return core.minute() >= 0 ? core.info().mod : g_console.startClock();
}

// Name of the picture of the pet model ("CAT_BABY_NORMAL").
const char* petImageName() { return visu::imageName(pet::imageId(*g_pet)); }

// ---- timers ----

void onMinute(void*);
void onOverlay(void*);

// Plans the timer "gameminute" at the next whole game minute (restarts it or creates it); none when nothing runs, the clock is
// paused or the life is over.
void replan() {
    const bool want = g_running && g_console.started() && g_console.pet().alive();
    const uint64_t us = want ? g_clock.usToNextMinute(nowUs()) : gametime::kNever;
    if (us == gametime::kNever) {
        g_sched->cancel(g_minuteTimer);
        g_minuteTimer = sched::kInvalidHandle;
        return;
    }
    uint64_t ms = (us + 999) / 1000;  // rounded up: at that time the minute is due
    if (ms > kMaxTimerMs) ms = kMaxTimerMs;
    const uint32_t delay = static_cast<uint32_t>(ms);
    if (g_sched->restart(g_minuteTimer, delay)) return;
    sched::Options opt;
    opt.name = "gameminute";
    opt.wakes = false;
    g_minuteTimer = g_sched->after(delay, &onMinute, nullptr, opt);
}

void startOverlay(pet::Overlay overlay) {
    g_overlay = overlay;
    const uint32_t ms = overlay == pet::Overlay::Hatching ? pet::kHatchMs : pet::kEvolutionMs;
    if (g_sched->restart(g_overlayTimer, ms)) return;
    sched::Options opt;
    opt.name = "overlay";
    opt.wakes = false;
    g_overlayTimer = g_sched->after(ms, &onOverlay, nullptr, opt);
}

void stopOverlay() {
    g_sched->cancel(g_overlayTimer);
    g_overlayTimer = sched::kInvalidHandle;
    g_overlay = pet::Overlay::None;
}

// ---- the picture follows the core ----

// A stage change of the core starts an overlay: 0 -> 1 hatching, higher stage evolution.
void trackStage(const tama::game::Pet& core) {
    const int stage = core.stage();
    if (stage == g_lastStage) return;
    if (stage > g_lastStage) startOverlay(g_lastStage == 0 ? pet::Overlay::Hatching : pet::Overlay::Evolution);
    g_lastStage = stage;
}

// Sets the picture of the pet model from the core and tells the app what changed (and logs the changes).
void refresh() {
    if (!g_running) return;
    const tama::game::Pet& core = g_console.pet();
    trackStage(core);
    uint8_t changes = 0;
    char hhmm[8];

    const pet::Look look = pet::lookOf(core, g_overlay);
    g_pet->set(look.stage, look.state);
    if (look.stage != g_look.stage || look.state != g_look.state) {
        g_look = look;
        changes |= kPicture;
        formatClock(hhmm, currentClock());
        Log::info << "game: pet=" << petImageName() << " (" << pet::stateName(look.state) << ") min=" << static_cast<long>(core.minute())
                  << " clock=" << hhmm << Log::endd;
    }

    const bool lamp = lampOn();
    if (lamp != g_appliedLamp) {
        g_appliedLamp = lamp;
        changes |= kLamp;
        Log::info << "game: lamp=" << (lamp ? "on" : "off") << " min=" << static_cast<long>(core.minute()) << Log::endd;
    }

    const int poo = poopCount();
    if (poo != g_appliedPoo) {
        g_appliedPoo = poo;
        changes |= kPoo;
        Log::info << "game: poo=" << poo << " min=" << static_cast<long>(core.minute()) << Log::endd;
    }

    const Status st = status();
    if (!same(st, g_appliedStatus)) {
        g_appliedStatus = st;
        changes |= kStatus;
    }

    if (changes != 0) g_hooks->changed(changes);
}

// A life has begun (own or by a console command): the pet model is an egg, the trackers start anew, the log line.
void beginTracking(bool byConsole) {
    g_running = g_pet->hasPet();
    stopOverlay();
    if (!g_running) return;
    const tama::game::Pet& core = g_console.pet();
    g_lastStage = core.stage();
    g_look = pet::lookOf(core, pet::Overlay::None);  // no game minute yet: egg
    g_pet->set(g_look.stage, g_look.state);
    g_appliedLamp = lampOn();
    g_appliedPoo = poopCount();
    g_appliedStatus = status();

    char hhmm[8];
    formatClock(hhmm, g_console.startClock());
    Log::info << "game: life start species=" << speciesName(g_pet->species()) << " seed=" << ul(g_console.seed()) << " clock=" << hhmm
              << " speed=" << ul(g_clock.factor()) << (byConsole ? " by=console" : "") << Log::endd;
    g_hooks->changed(kLamp | kPoo | kStatus);
}

void onMinute(void*) {
    const uint32_t n = g_clock.take(nowUs());
    if (n > 0 && g_running) {
        g_console.advance(n > 0x7FFFFFFFu ? 0x7FFFFFFF : static_cast<int32_t>(n));
        refresh();
    }
    replan();
}

void onOverlay(void*) {
    g_overlayTimer = sched::kInvalidHandle;  // one-shot: freed after this callback
    g_overlay = pet::Overlay::None;
    refresh();
}

}  // namespace

void init(sched::Scheduler& scheduler, pet::Pet& pet, Hooks& hooks) {
    g_sched = &scheduler;
    g_pet = &pet;
    g_hooks = &hooks;
    g_console.setEvents(true);
    g_clock.setFactor(1, nowUs());
}

void execute(const char* line) {
    const uint32_t lives = g_console.lifeCount();
    g_console.execute(line);
    if (g_console.lifeCount() != lives) {  // the command "start" or "reset": the console has a new life
        g_clock.reset(nowUs());
        g_hooks->lifeStartedByConsole();  // the screen machine starts the pet
        beginTracking(true);
    }
    refresh();
    replan();
}

void startLife() {
    g_console.begin(seedValue(), startClockValue());
    g_clock.reset(nowUs());
    beginTracking(false);
    replan();
}

void stopLife() {
    g_running = false;
    stopOverlay();
    g_sched->cancel(g_minuteTimer);
    g_minuteTimer = sched::kInvalidHandle;
    g_appliedLamp = true;
    g_appliedPoo = 0;
    g_hooks->changed(kLamp | kPoo);
}

void catchUp(uint64_t elapsedMs) {
    if (!g_running) return;
    const uint32_t n = g_clock.take(nowUs());
    const int32_t ran = n > 0 ? g_console.advance(n > 0x7FFFFFFFu ? 0x7FFFFFFF : static_cast<int32_t>(n)) : 0;
    refresh();
    char secs[16];
    formatSeconds(secs, sizeof(secs), elapsedMs);
    Log::info << "game: catch-up " << secs << " s, " << static_cast<long>(ran) << " min -> " << petImageName() << " ("
              << pet::stateName(g_pet->state()) << ")" << Log::endd;
    replan();
}

uint32_t speed() { return g_clock.factor(); }

void setSpeed(uint32_t factor) {
    g_clock.setFactor(factor, nowUs());
    Log::info << "game: speed=" << ul(g_clock.factor()) << Log::endd;
    replan();
}

bool running() { return g_running; }

bool lampOn() { return !g_running || g_console.pet().lampOn(); }

int poopCount() { return g_running ? g_console.pet().poopCount() : 0; }

bool gameMinuteOfDay(int& minuteOfDay) {
    if (!g_running || g_console.pet().minute() < 0) return false;
    minuteOfDay = static_cast<int>(g_console.pet().info().mod);
    return true;
}

Status status() {
    Status s;
    if (!g_running) return s;
    const tama::game::Pet& core = g_console.pet();
    s.hp = round100(core.hp);
    s.satiety = round100(core.satt);
    s.fitness = round100(core.fit);
    s.fun = round100(core.spass);
    s.sick = core.sick();
    return s;
}

bool info(Info& out) {
    if (!g_running) return false;
    const tama::game::Pet& core = g_console.pet();
    out.minute = core.minute();
    out.clock = currentClock();
    out.speed = g_clock.factor();
    out.hp = round100(core.hp);
    out.satt = round100(core.satt);
    out.fit = round100(core.fit);
    out.spass = round100(core.spass);
    out.hyg = round100(core.hyg);
    out.poo = core.poopCount();
    return true;
}

void formatClock(char* out, int32_t minuteOfDay) {
    const int32_t m = ((minuteOfDay % kMinPerDay) + kMinPerDay) % kMinPerDay;
    std::snprintf(out, 6, "%02d:%02d", static_cast<int>(m / 60), static_cast<int>(m % 60));
}

void startClockText(char* out, size_t size) {
#if APP_GAME_START_CLOCK >= 0
    char t[8];
    formatClock(t, APP_GAME_START_CLOCK);
    std::snprintf(out, size, "%s", t);
#else
    std::snprintf(out, size, "local");
#endif
}

void seedText(char* out, size_t size) {
#if APP_GAME_SEED >= 0
    std::snprintf(out, size, "%lu", static_cast<unsigned long>(APP_GAME_SEED));
#else
    std::snprintf(out, size, "hw");
#endif
}

}  // namespace gameplay
