#include "src/gameplay.h"

#include <cstdio>
#include <cstring>

#include <Log/Log.h>

#include "app_config.h"
#include "src/commands.h"
#include "src/core/balance/balance_gen.h"
#include "src/core/console/console.h"
#include "src/core/gametime/gametime.h"
#include "src/core/pet/from_game.h"
#include "src/core/ui/death_symbol.h"
#include "src/core/ui/refusal.h"
#include "src/hal/storage.h"
#include "src/platform/platform.h"
#include "src/timekeeping.h"
#include "src/visu/image_id.h"

namespace gameplay {

namespace {

constexpr int32_t kMinPerDay = 1440;
// Default of the balancing parameter simulation.start_uhrzeit (tools/sim/schema/params.json): the start time without a
// world_time when APP_GAME_START_CLOCK is -1.
constexpr int32_t kFallbackStartClock = 900;
constexpr uint32_t kMaxTimerMs = 0xFFFFFFFEu;  // sched::kNever is 0xFFFFFFFF
// A hatching or an evolution ends when visu says its picture is done (imageDone()); if the app never says so, this guard ends it.
constexpr uint32_t kImageGuardMs = 10000;

// The save data (src/hal/storage.h): namespace "game", key "save" = tama::console::SaveData of the running life. The key "level" is the level
// chosen last in the difficulty menu, for the next life (chosenLevel()).
constexpr const char* kStorageNs = "game";
constexpr const char* kKeySave = "save";
constexpr const char* kKeyLevel = "level";  // the level chosen last (one byte), for the lives started with the buttons
// Host bits of SaveData::flags: bit 0 is tama::console::kSaveEvolutionPending (a stage change is kept until the player looks); the stage the
// picture still shows while it is kept, the species of the pet (the console does not know it) and the sickbed are ours.
constexpr uint32_t kSaveShownShift = 4;    // 3 bits: stage shown while the evolution is pending (0..5)
constexpr uint32_t kSaveSpeciesShift = 8;  // 2 bits: pet::Species
constexpr uint32_t kSaveSickbed = 1u << 10;  // the pet rests in the sickroom (g_sickbed); older save data have 0 here
constexpr uint32_t kSaveShownMask = 7;
constexpr uint32_t kSaveSpeciesMask = 3;

uint64_t nowUs() { return platform::nowUs(); }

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
bool g_waitingForArrival = false;            // a result overlay is set but its time has not started: the pet is on its way to the room
bool g_eatingCake = false;                   // the running Eating overlay comes from the action Cake (not Feed)
bool g_playWoke = false;                     // beginPlay() woke the sleeping pet (for the log line of the booking)
pet::Overlay g_refused = pet::Overlay::None;  // the running Refuse overlay: the overlay of the refused action (its room), None = Home
pet::Room g_room = pet::Room::Home;          // current_room as last logged and reported
bool g_sickbed = false;                      // the pet rests in the sickroom (pet::restsInSickroom()), followed minute by minute
pet::Room g_overlayRoom = pet::Room::Home;   // the room of a running hatching or evolution: it does not change during the animation
bool g_resultShown = false;                  // a result picture runs and the app knows it (act() reported picture = true)
visu::Symbol g_symbol = visu::Symbol::None;  // the symbol of the refusal whose result picture runs
int g_lastStage = 0;                         // stage of the core at the last refresh
pet::Look g_look;                            // the picture state shown (and logged) last
bool g_appliedLamp = true;                   // what the screen got last
int g_appliedPoo = 0;
int g_appliedPooHarmful = 0;
Status g_appliedStatus;
visu::Symbol g_appliedSymbol = visu::Symbol::None;
bool g_daycare = false;                      // the pet is in day care as last reported (see syncDaycare())
bool g_daycareChanged = false;               // a change of g_daycare has not been handed to the app yet (Change::kDaycareChange)
bool g_wasAlive = false;                     // the core's pet lived at the last refresh (the end of the life is a save point)
bool g_pending = false;                      // a stage change waits for the player's look (hatching, evolution): the picture keeps the old stage
int g_shownStage = 0;                        // the stage the picture shows while g_pending (0 = the egg)
bool g_saveFollows = false;                  // refresh() is about to write a save point (stage change, end of the life)
bool g_consoleLifeStarts = false;            // the app is told of a life of the console that is not tracked yet (see level())
uint32_t g_loadedFlags = 0;                  // flags of the save data loaded at the boot, until resume() has used them
int g_chosenLevel = 0;                       // the level of the lives started with the buttons (see chosenLevel())

uint8_t round100(double v) {
    if (!(v > 0)) return 0;
    if (v >= 100) return 100;
    return static_cast<uint8_t>(v + 0.5);
}

bool same(const Status& a, const Status& b) {
    return a.hp == b.hp && a.satiety == b.satiety && a.fitness == b.fitness && a.fun == b.fun && a.sick == b.sick && a.healing == b.healing;
}

// Keeps g_sickbed up to date; after every minute step (the console's hook) and after everything else that changes the core (refresh()).
void trackSickbed() { g_sickbed = pet::restsInSickroom(g_console.pet(), g_sickbed); }

// The room the pet rests in between the results.
pet::Room restingRoom() { return g_sickbed ? pet::Room::Sickroom : pet::Room::Home; }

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

const char* actionName(tama::console::Action action) {
    using tama::console::Action;
    switch (action) {
        case Action::Look: return "look";
        case Action::Feed: return "feed";
        case Action::Cake: return "cake";
        case Action::Play: return "play";
        case Action::Bath: return "bath";
        case Action::Clean: return "clean";
        case Action::CleanAll: return "clean_all";
        case Action::Medicine: return "medicine";
        case Action::LightOff: return "light_off";
        case Action::LightOn: return "light_on";
        case Action::LightToggle: return "light_toggle";
        case Action::DaycareIn: return "daycare_in";
        case Action::DaycareOut: return "daycare_out";
        case Action::Wake: return "wake";
    }
    return "?";
}

const char* refusalName(tama::console::Refusal reason) {
    using tama::console::Refusal;
    switch (reason) {
        case Refusal::None: return "none";
        case Refusal::NoLife: return "no_life";
        case Refusal::NoMinute: return "no_minute";
        case Refusal::Dead: return "dead";
        case Refusal::Egg: return "egg";
        case Refusal::Full: return "full";
        case Refusal::CakeWeak: return "cake_weak";
        case Refusal::PlayHp: return "play_hp";
        case Refusal::PlayFitness: return "play_fitness";
        case Refusal::PlayHungry: return "play_hungry";
        case Refusal::BathClean: return "bath_clean";
        case Refusal::NoPoop: return "no_poop";
        case Refusal::PoopIndex: return "poop_index";
        case Refusal::MedicineDeficit: return "medicine_deficit";
        case Refusal::MedicineNotSick: return "medicine_not_sick";
        case Refusal::MedicineActive: return "medicine_active";
        case Refusal::LightAlreadyOff: return "light_already_off";
        case Refusal::LightAlreadyOn: return "light_already_on";
        case Refusal::AlreadyInDaycare: return "already_in_daycare";
        case Refusal::NotInDaycare: return "not_in_daycare";
        case Refusal::DaycareTooShort: return "daycare_too_short";
        case Refusal::NoDaycare: return "no_daycare";
    }
    return "?";
}

const char* symbolName(visu::Symbol symbol) {
    using visu::Symbol;
    switch (symbol) {
        case Symbol::None: return "none";
        case Symbol::Hunger: return "hunger";
        case Symbol::Boredom: return "boredom";
        case Symbol::Dirt: return "dirt";
        case Symbol::Full: return "full";
        case Symbol::Tired: return "tired";
        case Symbol::Weak: return "weak";
        case Symbol::Clean: return "clean";
        case Symbol::NoPoo: return "no_poo";
        case Symbol::StillDay: return "still_day";
        case Symbol::Clock: return "clock";
        case Symbol::Disease: return "disease";
        case Symbol::Sick: return "sick";
        case Symbol::Zzz: return "zzz";
        case Symbol::Cross: return "cross";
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
    return platform::random32();
#endif
}

// Clock of the game now: the last game minute, before the first one the start time of the life.
int32_t currentClock() {
    const tama::game::Pet& core = g_console.pet();
    return core.minute() >= 0 ? core.info().mod : g_console.startClock();
}

// Name of the picture of the pet model ("CAT_BABY_NORMAL").
const char* petImageName() { return visu::imageName(pet::imageId(*g_pet)); }

// The stage the picture shows when it is not the core's (a pending stage change), else -1 (see pet::lookOf()).
int shownStageArg() { return g_pending ? g_shownStage : -1; }

// ---- save data ----

// world_time (UTC) in seconds for the time stamp of the save data; 0 = unknown (no world_time, or out of the 32 bit range).
uint32_t stampNow() {
    const worldtime::Now now = timekeeping::clock().now();
    if (!now.valid() || now.utc <= 0 || now.utc > 0xFFFFFFFFLL) return 0;
    return static_cast<uint32_t>(now.utc);
}

uint32_t saveFlags() {
    uint32_t flags = (static_cast<uint32_t>(g_pet->species()) & kSaveSpeciesMask) << kSaveSpeciesShift;
    if (g_pending) {
        flags |= tama::console::kSaveEvolutionPending;
        flags |= (static_cast<uint32_t>(g_shownStage) & kSaveShownMask) << kSaveShownShift;
    }
    if (g_sickbed) flags |= kSaveSickbed;
    return flags;
}

// Writes the running life to the storage. Without a life nothing is written (the save data of the life before stay until the reset
// removes them). A failure is a warning: the game goes on.
bool saveGame(const char* reason) {
    if (!g_running || !g_console.started()) return false;
    tama::console::SaveData data;
    g_console.save(data, saveFlags(), stampNow());
    if (storage::write(kStorageNs, kKeySave, &data, sizeof(data)) != storage::Result::Ok) {
        Log::warn << "game: save failed (" << reason << ")" << Log::endd;
        return false;
    }
    Log::debug << "game: save " << reason << " min=" << static_cast<long>(g_console.pet().minute()) << " stamp=" << ul(data.stamp) << Log::endd;
    return true;
}

const char* saveStatusName(tama::console::SaveStatus status) {
    using tama::console::SaveStatus;
    switch (status) {
        case SaveStatus::Ok: return "ok";
        case SaveStatus::BadMagic: return "bad_magic";
        case SaveStatus::BadVersion: return "bad_version";
        case SaveStatus::BadChecksum: return "bad_checksum";
        case SaveStatus::Invalid: return "invalid";
    }
    return "?";
}

// The console line starts a command that changes the state of the life without starting a new one (act, set, time run|warp|off): a save
// point. Reading commands (get, state, info, time, ...) are not.
bool changesLife(const char* line) {
    char word[8] = {};
    char sub[8] = {};
    std::sscanf(line, " %7s %7s", word, sub);
    if (std::strcmp(word, "act") == 0 || std::strcmp(word, "set") == 0) return true;
    return std::strcmp(word, "time") == 0 && (std::strcmp(sub, "run") == 0 || std::strcmp(sub, "warp") == 0 || std::strcmp(sub, "off") == 0);
}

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

// The result overlay of an executed action, None for actions without a result picture. A refused action takes place in the room of this
// overlay.
pet::Overlay actionOverlay(tama::console::Action action) {
    using tama::console::Action;
    switch (action) {
        case Action::Feed:
        case Action::Cake: return pet::Overlay::Eating;
        case Action::Bath: return pet::Overlay::Bath;
        case Action::Medicine: return pet::Overlay::Medicine;
        case Action::Play: return pet::Overlay::Play;
        case Action::CleanAll: return pet::Overlay::Clean;  // an executed cleaning wakes a sleeping pet: it is awake for the result
        default: return pet::Overlay::None;
    }
}

// The results of the actions (not hatching, evolution): they run in the room of the action (pet::roomOf()) and start their time
// when the pet has arrived there (petArrived()).
bool isResultOverlay(pet::Overlay overlay) {
    return overlay == pet::Overlay::Eating || overlay == pet::Overlay::Bath || overlay == pet::Overlay::Medicine ||
           overlay == pet::Overlay::Play || overlay == pet::Overlay::Clean || overlay == pet::Overlay::Refuse ||
           overlay == pet::Overlay::DaycareInfo || overlay == pet::Overlay::PlayWalk;
}

uint32_t overlayMs(pet::Overlay overlay) {
    switch (overlay) {
        case pet::Overlay::Hatching:
        case pet::Overlay::Evolution: return kImageGuardMs;
        case pet::Overlay::Eating:
        case pet::Overlay::Bath:
        case pet::Overlay::Medicine:
        case pet::Overlay::Play:
        case pet::Overlay::Clean:
        case pet::Overlay::DaycareInfo: return pet::kResultMs;
        case pet::Overlay::Refuse: return pet::kRefuseMs;
        case pet::Overlay::PlayWalk:  // no time of its own: the round of the minigame ends it (finishPlay(), cancelPlay())
        case pet::Overlay::None: break;
    }
    return 0;
}

// Starts the time of the running overlay (the timer "overlay").
void startOverlayTimer() {
    const uint32_t ms = overlayMs(g_overlay);
    if (g_sched->restart(g_overlayTimer, ms)) return;
    sched::Options opt;
    opt.name = "overlay";
    opt.wakes = false;
    g_overlayTimer = g_sched->after(ms, &onOverlay, nullptr, opt);
}

// A hatching or an evolution starts its guard time at once (the pet does not walk then, visu changes the room at once; it ends when
// visu says the picture is done, see imageDone()); the result of an action waits for the arrival of the pet in its room (no timer
// until petArrived()).
void startOverlay(pet::Overlay overlay) {
    if (overlay == pet::Overlay::Hatching || overlay == pet::Overlay::Evolution) g_overlayRoom = restingRoom();
    g_overlay = overlay;
    g_eatingCake = false;
    g_refused = pet::Overlay::None;
    if (isResultOverlay(overlay)) {
        g_sched->cancel(g_overlayTimer);  // a result that replaces a running one starts waiting again
        g_overlayTimer = sched::kInvalidHandle;
        g_waitingForArrival = true;
        return;
    }
    g_waitingForArrival = false;
    startOverlayTimer();
}

void stopOverlay() {
    g_sched->cancel(g_overlayTimer);
    g_overlayTimer = sched::kInvalidHandle;
    g_overlay = pet::Overlay::None;
    g_waitingForArrival = false;
    g_eatingCake = false;
    g_refused = pet::Overlay::None;
}

// ---- day care ----

// The day care scene is due: the core is in the day care mode and its life goes on (after the end of the life there is no scene; the
// core may be in the day care mode then because of a hand-over by the console, or may have just left it in the same step as the end).
bool coreInDaycare() {
    if (!g_running) return false;
    const tama::game::Pet& core = g_console.pet();
    return core.alive() && core.mode() == tama::game::kDaycare;
}

// Compares the core with the remembered state; a change is logged ("game: daycare=in|out by=<by>"), ends a running result (the
// pet is not where the result shows it) and is handed to the app with the next refresh() (kDaycareChange). Call it after every
// step of the core, before refresh().
void syncDaycare(const char* by) {
    if (!g_running) return;
    const bool now = coreInDaycare();
    if (now == g_daycare) return;
    g_daycare = now;
    g_daycareChanged = true;
    if (isResultOverlay(g_overlay)) stopOverlay();
    Log::info << "game: daycare=" << (now ? "in" : "out") << " by=" << by << Log::endd;
}

// The line of the console starts with the command "act" (a hand-over or pick-up by the console), not another one ("time warp ...").
bool isActCommand(const char* line) {
    while (*line == ' ' || *line == '\t') ++line;
    if (std::strncmp(line, "act", 3) != 0) return false;
    const char c = line[3];
    return c == '\0' || c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

// ---- the picture follows the core ----

// A stage change of the core is kept ("pending"), not shown: 0 -> 1 hatching, higher stage evolution. The picture stays on the old stage
// until the app says the player can see it (releaseEvolution(): the animation starts then, once). A change during day care is kept the same
// way: the pet comes back in the old stage and the animation runs in the room. A pending change is dropped at the end of the life (the ghost
// or the angel shows). True when the stage changed.
bool trackStage(const tama::game::Pet& core) {
    if (g_pending && !core.alive()) {
        g_pending = false;
        Log::info << "game: evolution pending dropped (end of life)" << Log::endd;
    }
    const int stage = core.stage();
    if (stage == g_lastStage) return false;
    if (stage > g_lastStage && core.alive()) {
        if (!g_pending) {  // a second change while one waits stays one animation, from the stage the picture still shows
            g_pending = true;
            g_shownStage = g_lastStage;
        }
        Log::info << "game: evolution pending stage=" << stage << " shown=" << g_shownStage << Log::endd;
    }
    g_lastStage = stage;
    return true;
}

// "game: death cause=hunger symbol=hunger": once at the death, and at the start with a saved life whose pet is dead.
void logDeath() {
    const tama::game::Pet& core = g_console.pet();
    Log::info << "game: death cause=" << tama::console::causeName(core.cause()) << " symbol=" << symbolName(ui::deathSymbol(core.cause()))
              << Log::endd;
}

// Sets the picture of the pet model from the core and tells the app what changed (and logs the changes).
void refresh() {
    if (!g_running) return;
    const tama::game::Pet& core = g_console.pet();
    const bool stageChanged = trackStage(core);
    const bool ended = g_wasAlive && !core.alive();
    g_wasAlive = core.alive();
    if (ended && core.dead()) logDeath();
    if (isResultOverlay(g_overlay) && !core.alive()) stopOverlay();  // the end of the pet cuts the result picture short
    trackSickbed();
    uint8_t changes = 0;
    char hhmm[8];

    // The result picture is over (its time ran out, a stage change replaced it, or the pet died): the symbol goes with it.
    const bool resultEnded = g_resultShown && !isResultOverlay(g_overlay);
    if (resultEnded) {
        g_resultShown = false;
        g_symbol = visu::Symbol::None;
    }

    const pet::Look look = pet::lookOf(core, g_overlay, shownStageArg());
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

    const int harmful = harmfulPoops();
    if (harmful != g_appliedPooHarmful) {
        g_appliedPooHarmful = harmful;
        changes |= kPoo;
        Log::info << "game: poo_harmful=" << harmful << " min=" << static_cast<long>(core.minute()) << Log::endd;
    }

    const Status st = status();
    if (!same(st, g_appliedStatus)) {
        g_appliedStatus = st;
        changes |= kStatus;
    }

    const visu::Symbol symbol = shownSymbol();  // the cause of death, or of a refusal (None while the pet is still on its way)
    if (symbol != g_appliedSymbol) {
        g_appliedSymbol = symbol;
        changes |= kSymbol;
        Log::debug << "game: symbol=" << symbolName(symbol) << Log::endd;
    }

    const pet::Room room = currentRoom();
    if (room != g_room) {
        g_room = room;
        changes |= kRoom;
        Log::info << "game: current_room=" << roomName(room) << Log::endd;
    }

    if (g_daycareChanged) {
        g_daycareChanged = false;
        changes |= kDaycareChange;
    }

    // A stage change that was only kept (the picture is the same) still tells the app: it may start the animation at once.
    if (ended || stageChanged) g_saveFollows = true;  // the save point below covers what the app does now (releaseEvolution())
    if (changes != 0 || stageChanged) g_hooks->changed(changes);
    if (resultEnded) g_hooks->resultEnded();

    // Save points of the life: the end (ghost, angel) and every stage change (after the app had its say: the animation may have started,
    // so the pending flag of the save data is the current one).
    if (ended || stageChanged) {
        g_saveFollows = false;
        saveGame(ended ? "end" : "stage");
    }
}

// A life has begun (own or by a console command): the pet model is an egg, the trackers start anew, the log line.
void beginTracking(bool byConsole) {
    g_running = g_pet->hasPet();
    stopOverlay();
    g_resultShown = false;
    g_symbol = visu::Symbol::None;
    g_appliedSymbol = visu::Symbol::None;
    g_room = pet::Room::Home;  // the pet starts at home (the app shows a new pet at home)
    g_sickbed = false;
    g_daycareChanged = false;
    g_daycare = false;
    g_pending = false;
    if (!g_running) return;
    const tama::game::Pet& core = g_console.pet();
    g_daycare = coreInDaycare();  // a new life is not in day care: no false "daycare=out" at its start
    g_lastStage = core.stage();
    g_wasAlive = core.alive();
    g_look = pet::lookOf(core, pet::Overlay::None);  // no game minute yet: egg
    g_pet->set(g_look.stage, g_look.state);
    g_appliedLamp = lampOn();
    g_appliedPoo = poopCount();
    g_appliedPooHarmful = harmfulPoops();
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
        g_console.catchUp(n > 0x7FFFFFFFu ? 0x7FFFFFFF : static_cast<int32_t>(n), true);
        syncDaycare("max");
        refresh();
    }
    replan();
}

void onOverlay(void*) {
    g_overlayTimer = sched::kInvalidHandle;  // one-shot: freed after this callback
    if (g_overlay == pet::Overlay::Hatching || g_overlay == pet::Overlay::Evolution) {
        Log::warn << "game: picture " << petImageName() << " not reported done within " << ul(kImageGuardMs) << " ms, overlay ended" << Log::endd;
    }
    g_overlay = pet::Overlay::None;
    g_eatingCake = false;
    g_refused = pet::Overlay::None;
    refresh();
}

// ---- actions ----

// The result picture and the log line of an action the core has just answered (r): the common part of act() and finishPlay(). wokeBefore:
// the pet was woken for this action already (beginPlay()), it counts in "woke=".
ActOutcome showResult(tama::console::Action action, const tama::console::ActResult& r, bool wokeBefore) {
    using tama::console::Action;
    ActOutcome out;
    out.done = r.done;
    out.reason = r.reason;

    pet::Overlay overlay = pet::Overlay::None;
    pet::Overlay refused = pet::Overlay::None;
    visu::Symbol symbol = visu::Symbol::None;
    if (r.done) {
        overlay = actionOverlay(action);
    } else {
        const ui::RefusalView view = ui::refusalView(r.reason, r.cause, r.asleep && !r.woke);  // a refusal that left the pet asleep shows nothing
        if (view.picture) {
            overlay = pet::Overlay::Refuse;
            symbol = view.symbol;
            refused = actionOverlay(action);
        }
    }
    // A running hatching or evolution is not replaced by a result picture (the other way round it is, see refresh()).
    if (overlay != pet::Overlay::None && (g_overlay == pet::Overlay::None || isResultOverlay(g_overlay))) {
        startOverlay(overlay);
        g_eatingCake = overlay == pet::Overlay::Eating && action == Action::Cake;
        g_refused = refused;
        g_resultShown = true;
        g_symbol = symbol;
        out.picture = true;
    }

    if (r.done) {
        const pet::Look look = pet::lookOf(g_console.pet(), g_overlay, shownStageArg());
        Log::info << "game: act=" << actionName(action) << " done woke=" << (r.woke || wokeBefore ? 1 : 0) << " -> " << pet::stateName(look.state)
                  << Log::endd;
    } else {
        Log::info << "game: act=" << actionName(action) << " refused=" << refusalName(r.reason)
                  << " symbol=" << symbolName(out.picture ? symbol : visu::Symbol::None) << (r.woke ? " woke=1" : "") << Log::endd;
    }
    return out;
}

}  // namespace

void init(sched::Scheduler& scheduler, pet::Pet& pet, Hooks& hooks) {
    g_sched = &scheduler;
    g_pet = &pet;
    g_hooks = &hooks;
    g_console.setEvents(true);
    g_console.setMinuteHook(&trackSickbed);
    g_clock.setFactor(APP_GAME_SPEED, nowUs());
    // The level chosen last (the storage is ready: sys::init() runs before): none or an invalid entry means Normal.
    uint8_t stored = 0;
    size_t len = 0;
    const storage::Result read = storage::read(kStorageNs, kKeyLevel, &stored, sizeof(stored), len);
    if (read == storage::Result::Ok && len == sizeof(stored) && tama::game::validLevel(stored)) {
        g_chosenLevel = stored;
        Log::info << "game: level=" << g_chosenLevel << " (stored)" << Log::endd;
    } else {
        g_chosenLevel = 0;
        if (read == storage::Result::Ok) {
            Log::warn << "game: stored level invalid (" << static_cast<unsigned long>(len) << " bytes), Normal" << Log::endd;
        } else {
            Log::info << "game: level=0 (default)" << Log::endd;
        }
    }
}

int chosenLevel() { return g_chosenLevel; }

bool setChosenLevel(int level) {
    if (!tama::game::validLevel(level)) return false;
    g_chosenLevel = level;
    const uint8_t value = static_cast<uint8_t>(level);
    const bool ok = storage::write(kStorageNs, kKeyLevel, &value, sizeof(value)) == storage::Result::Ok;
    if (ok) {
        Log::info << "game: level=" << level << " chosen" << Log::endd;
    } else {
        Log::warn << "game: level=" << level << " chosen, but not written to the storage" << Log::endd;
    }
    return ok;
}

int level() { return g_running || g_consoleLifeStarts ? g_console.level() : g_chosenLevel; }

void execute(const char* line) {
    const uint32_t lives = g_console.lifeCount();
    g_console.execute(line);
    if (g_console.lifeCount() != lives) {  // the command "start" or "reset": the console has a new life
        g_clock.reset(nowUs());
        g_consoleLifeStarts = true;
        g_hooks->lifeStartedByConsole();  // the screen machine starts the pet
        g_consoleLifeStarts = false;
        beginTracking(true);
        refresh();
        saveGame("life start (console)");
    } else {
        // "act abgabe" / "act abholen" are by=console; everything else that moves the core (time warp, time run, ...) is by=max
        syncDaycare(isActCommand(line) ? "console" : "max");
        refresh();
        if (changesLife(line)) saveGame("command");
    }
    replan();
}

void startLife() {
    g_console.setLevel(g_chosenLevel);  // valid by construction; begin() keeps the level of the console
    g_console.begin(seedValue(), startClockValue());
    g_clock.reset(nowUs());
    beginTracking(false);
    saveGame("life start");
    replan();
}

ActOutcome act(tama::console::Action action, double skill) {
    if (!g_running) return ActOutcome{};
    const tama::console::ActResult r = g_console.act(action, skill);
    const ActOutcome out = showResult(action, r, false);
    syncDaycare("buttons");  // a hand-over or a pick-up
    refresh();
    if (r.done || r.woke) saveGame("act");  // a refusal that changed nothing is no save point
    replan();
    return out;
}

ActOutcome beginPlay() {
    using tama::console::Action;
    if (!g_running) return ActOutcome{};
    const tama::console::ActResult allowed = g_console.check(Action::Play);
    if (!allowed.done) return act(Action::Play);  // refused like ever: head shake with the reason, it wakes a sleeping pet
    imageDone();  // a hatching or an evolution that still runs is over
    g_playWoke = allowed.asleep && g_console.act(Action::Wake).woke;
    startOverlay(pet::Overlay::PlayWalk);
    g_resultShown = true;
    g_symbol = visu::Symbol::None;
    Log::info << "game: play begin woke=" << (g_playWoke ? 1 : 0) << Log::endd;
    refresh();
    if (g_playWoke) saveGame("act");  // the wake counts, the game not yet
    replan();
    ActOutcome out;
    out.done = true;
    out.picture = true;
    return out;
}

bool playing() { return g_running && g_overlay == pet::Overlay::PlayWalk; }

bool playRoundDue() { return playing() && !g_waitingForArrival; }

void finishPlay(double skill) {
    if (!playing()) return;
    if (!(skill > 0)) skill = 0;
    if (skill > 1) skill = 1;
    Log::info << "game: play skill=" << static_cast<int>(skill * 100 + 0.5) << Log::endd;
    // What was allowed when "play" was chosen counts: the rules are not asked again (the wake, the walk and the round may have used up
    // what they need).
    showResult(tama::console::Action::Play, g_console.bookPlay(skill), g_playWoke);
    if (g_overlay == pet::Overlay::PlayWalk) stopOverlay();  // no result picture at all (only if the core had no pet to book on)
    // The game time went on during the round, the core did not: the due minutes now, after the booking.
    const uint32_t n = g_clock.take(nowUs());
    if (n > 0) {
        g_console.catchUp(n > 0x7FFFFFFFu ? 0x7FFFFFFF : static_cast<int32_t>(n), true);
        Log::info << "game: play catch-up min=" << ul(n) << Log::endd;
    }
    syncDaycare("max");
    refresh();
    saveGame("act");
    replan();
}

void cancelPlay(const char* reason) {
    if (!playing()) return;
    Log::info << "game: play cancelled " << reason << Log::endd;
    stopOverlay();
    refresh();  // the pet goes home, Hooks::resultEnded()
    replan();
}

void look() {
    if (!g_running) return;
    const tama::console::ActResult r = g_console.act(tama::console::Action::Look);
    if (r.done) Log::debug << "game: look" << Log::endd;  // debug level only: one line per press
}

bool inDaycare() { return g_running && g_daycare; }

void daycareReturnText(char* out, size_t size) {
    const long minutes = g_running ? static_cast<long>(g_console.pet().daycareMinutesToReturn()) : 0;
    std::snprintf(out, size, "%02ld:%02ld", minutes / 60, minutes % 60);
}

bool showDaycareInfo(DaycareInfoReason reason) {
    if (!g_running || !g_daycare) return false;
    char text[12];
    daycareReturnText(text, sizeof(text));
    Log::info << "game: daycare info=" << (reason == DaycareInfoReason::WrongCode ? "wrong_code" : "too_short") << " return_in=" << text
              << Log::endd;
    bool picture = false;
    // like an action: a running hatching or evolution is not replaced (not reachable in day care), a running result is
    if (g_overlay == pet::Overlay::None || isResultOverlay(g_overlay)) {
        startOverlay(pet::Overlay::DaycareInfo);
        g_resultShown = true;
        g_symbol = visu::Symbol::None;
        picture = true;
    }
    refresh();
    return picture;
}

bool daycareInfoShown() { return g_running && g_overlay == pet::Overlay::DaycareInfo; }

visu::Symbol shownSymbol() {
    if (g_running && g_console.pet().dead()) return ui::deathSymbol(g_console.pet().cause());  // beside the ghost, nothing to wait for
    return g_waitingForArrival ? visu::Symbol::None : g_symbol;
}

pet::Room currentRoom() {
    if (!g_running) return pet::Room::Home;
    // An egg does not walk: while the picture shows the egg (also with a pending hatching) every result stays in Home.
    if (pet::lookOf(g_console.pet(), pet::Overlay::None, shownStageArg()).stage == pet::Stage::Egg) return pet::Room::Home;
    if (g_overlay == pet::Overlay::Hatching || g_overlay == pet::Overlay::Evolution) return g_overlayRoom;
    return pet::roomOf(g_overlay, g_refused, restingRoom());
}

const char* roomName(pet::Room room) {
    switch (room) {
        case pet::Room::Playroom: return "playroom";
        case pet::Room::Kitchen: return "kitchen";
        case pet::Room::Home: return "home";
        case pet::Room::Utility: return "utility";
        case pet::Room::Bathroom: return "bathroom";
        case pet::Room::Sickroom: return "sickroom";
    }
    return "?";
}

bool roomFromName(const char* name, pet::Room& room) {
    const struct {
        const char* name;
        pet::Room room;
    } kRooms[] = {{"playroom", pet::Room::Playroom}, {"kitchen", pet::Room::Kitchen},   {"home", pet::Room::Home},
                  {"utility", pet::Room::Utility},   {"bathroom", pet::Room::Bathroom}, {"sickroom", pet::Room::Sickroom}};
    for (const auto& entry : kRooms) {
        if (std::strcmp(name, entry.name) != 0) continue;
        room = entry.room;
        return true;
    }
    return false;
}

bool waitingForArrival() { return g_waitingForArrival; }

void petArrived() {
    if (!g_waitingForArrival) return;
    g_waitingForArrival = false;
    Log::info << "game: arrived current_room=" << roomName(currentRoom()) << Log::endd;
    if (g_overlay == pet::Overlay::PlayWalk) return;  // no time of its own: the app starts the round (playRoundDue())
    startOverlayTimer();
    refresh();  // the symbol of a refusal shows from now on (Hooks::changed(kSymbol))
}

bool eatingCake() { return g_running && g_overlay == pet::Overlay::Eating && g_eatingCake; }

bool waitingForImage() { return g_running && (g_overlay == pet::Overlay::Hatching || g_overlay == pet::Overlay::Evolution); }

void imageDone() {
    if (!waitingForImage()) return;
    stopOverlay();
    refresh();
}

bool save(const char* reason) { return saveGame(reason); }

bool eraseSave(const char* reason) {
    const bool ok = storage::erase(kStorageNs, kKeySave) == storage::Result::Ok;
    if (ok) {
        Log::info << "game: save erased (" << reason << ")" << Log::endd;
    } else {
        Log::warn << "game: save erase failed (" << reason << ")" << Log::endd;
    }
    return ok;
}

bool eraseStoredLevel(const char* reason) {
    const bool ok = storage::erase(kStorageNs, kKeyLevel) == storage::Result::Ok;
    if (ok) {
        Log::info << "game: level erased (" << reason << ")" << Log::endd;
    } else {
        Log::warn << "game: level erase failed (" << reason << ")" << Log::endd;
    }
    return ok;
}

bool evolutionPending() { return g_running && g_pending; }

bool releaseEvolution() {
    if (!g_running || !g_pending || g_daycare) return false;
    if (g_overlay == pet::Overlay::Hatching || g_overlay == pet::Overlay::Evolution || isResultOverlay(g_overlay)) return false;
    const bool hatching = g_shownStage == 0;
    g_pending = false;
    startOverlay(hatching ? pet::Overlay::Hatching : pet::Overlay::Evolution);
    Log::info << "game: evolution start (" << (hatching ? "hatching" : "evolution") << ") stage=" << g_console.pet().stage() << Log::endd;
    refresh();
    if (!g_saveFollows) saveGame("evolution");  // the save data must not keep the change pending: it would run again after a restart
    return true;
}

LoadResult load() {
    LoadResult result;
    g_loadedFlags = 0;
    tama::console::SaveData data;
    size_t len = 0;
    const storage::Result read = storage::read(kStorageNs, kKeySave, &data, sizeof(data), len);
    if (read == storage::Result::NotFound) {
        Log::info << "game: load none" << Log::endd;
        return result;
    }
    if (read == storage::Result::Error) {
        Log::warn << "game: load failed (storage error), no life" << Log::endd;
        return result;  // the storage does not work: leave the save data alone
    }
    result.status = LoadStatus::Rejected;
    const uint32_t speciesBits = (data.flags >> kSaveSpeciesShift) & kSaveSpeciesMask;
    const uint32_t shownBits = (data.flags >> kSaveShownShift) & kSaveShownMask;
    const char* why = nullptr;
    if (read == storage::Result::TooBig || len != sizeof(data)) {
        why = "size";
    } else if (speciesBits > static_cast<uint32_t>(pet::Species::Owl) || shownBits > static_cast<uint32_t>(tama::game::kStageCount)) {
        why = "flags";
    } else {
        const tama::console::SaveStatus status = g_console.restore(data);
        if (status != tama::console::SaveStatus::Ok) why = saveStatusName(status);
    }
    if (why == nullptr && !g_console.started()) why = "no_life";
    if (why != nullptr) {
        Log::warn << "game: load rejected " << why << Log::endd;
        eraseSave("rejected");
        return result;
    }

    // How long the device was off: in whole minutes of real time (the time speed of the last run does not count), 0 when it cannot be
    // told: no world_time, no time stamp or a clock that went backwards (the pet is never punished for that).
    int32_t offMinutes = 0;
    const worldtime::Now now = timekeeping::clock().now();
    if (!now.valid()) {
        Log::warn << "game: load: no world_time, off time unknown (0 min)" << Log::endd;
    } else if (data.stamp == 0) {
        Log::warn << "game: load: no time stamp in the save data, off time unknown (0 min)" << Log::endd;
    } else if (now.utc < static_cast<worldtime::Seconds>(data.stamp)) {
        Log::warn << "game: load: world_time is before the time stamp of the save data, off time 0 min" << Log::endd;
    } else {
        const worldtime::Seconds minutes = (now.utc - static_cast<worldtime::Seconds>(data.stamp)) / 60;
        offMinutes = minutes > 0x7FFFFFFF ? 0x7FFFFFFF : static_cast<int32_t>(minutes);
    }
    const tama::game::Pet& core = g_console.pet();
    const int32_t ran = offMinutes > 0 ? g_console.catchUp(offMinutes, false) : 0;

    result.status = LoadStatus::Restored;
    result.species = static_cast<pet::Species>(speciesBits);
    result.inDaycare = core.alive() && core.mode() == tama::game::kDaycare;
    result.offMinutes = offMinutes;
    g_loadedFlags = data.flags;
    char hhmm[8];
    formatClock(hhmm, currentClock());
    Log::info << "game: load ok off=" << static_cast<long>(offMinutes) << " min (run " << static_cast<long>(ran) << ") species="
              << speciesName(result.species) << " level=" << g_console.level() << " stage=" << core.stage()
              << " min=" << static_cast<long>(core.minute()) << " clock=" << hhmm << (core.alive() ? "" : " ended")
              << (result.inDaycare ? " daycare" : "") << Log::endd;
    return result;
}

void resume() {
    g_running = g_pet->hasPet() && g_console.started();
    stopOverlay();
    g_resultShown = false;
    g_symbol = visu::Symbol::None;
    g_appliedSymbol = visu::Symbol::None;
    g_room = pet::Room::Home;
    g_sickbed = false;
    g_daycareChanged = false;
    g_daycare = false;
    g_pending = false;
    if (!g_running) return;
    const tama::game::Pet& core = g_console.pet();
    g_daycare = coreInDaycare();  // the scene starts as it is: no "daycare=in" line for a pet that was in day care already
    g_lastStage = core.stage();
    g_wasAlive = core.alive();
    const int shown = static_cast<int>((g_loadedFlags >> kSaveShownShift) & kSaveShownMask);
    if ((g_loadedFlags & tama::console::kSaveEvolutionPending) != 0 && g_wasAlive && shown < core.stage()) {
        g_pending = true;  // the change was not shown yet: the picture stays on the old stage, the app releases it (releaseEvolution())
        g_shownStage = shown;
        Log::info << "game: evolution pending stage=" << core.stage() << " shown=" << shown << Log::endd;
    }
    g_sickbed = (g_loadedFlags & kSaveSickbed) != 0;  // fell asleep in the sickroom before the device was off
    trackSickbed();                                    // ... and the off time may have woken it, or the medicine still works
    g_loadedFlags = 0;
    g_look = pet::lookOf(core, pet::Overlay::None, shownStageArg());
    g_pet->set(g_look.stage, g_look.state);
    g_appliedLamp = lampOn();
    g_appliedPoo = poopCount();
    g_appliedPooHarmful = harmfulPoops();
    g_appliedStatus = status();
    g_appliedSymbol = shownSymbol();  // a ghost of the save data: the app shows its symbol with the first screen
    g_clock.reset(nowUs());  // the time speed is APP_GAME_SPEED after the boot, the game minute timer starts like after a life start
    Log::info << "game: resume pet=" << petImageName() << " (" << pet::stateName(g_look.state) << ") speed=" << ul(g_clock.factor()) << Log::endd;
    if (core.dead()) logDeath();
    g_room = currentRoom();
    if (g_room != pet::Room::Home) Log::info << "game: current_room=" << roomName(g_room) << Log::endd;
    replan();
}

void stopLife() {
    eraseSave("reset");
    g_pending = false;
    g_running = false;
    stopOverlay();
    g_room = pet::Room::Home;
    g_sickbed = false;
    g_resultShown = false;
    g_symbol = visu::Symbol::None;
    g_appliedSymbol = visu::Symbol::None;
    g_daycare = false;
    g_daycareChanged = false;
    g_sched->cancel(g_minuteTimer);
    g_minuteTimer = sched::kInvalidHandle;
    g_appliedLamp = true;
    g_appliedPoo = 0;
    g_appliedPooHarmful = 0;
    g_hooks->changed(kLamp | kPoo | kStatus);
}

void catchUp(uint64_t elapsedMs) {
    if (!g_running) return;
    const uint32_t n = g_clock.take(nowUs());
    const int32_t ran = n > 0 ? g_console.catchUp(n > 0x7FFFFFFFu ? 0x7FFFFFFF : static_cast<int32_t>(n), true) : 0;
    syncDaycare("max");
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

int harmfulPoops() { return g_running ? g_console.pet().harmfulPoops() : 0; }

bool medicineActive() { return g_running && g_console.pet().medicineActive(); }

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
    s.healing = core.medicineActive();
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
