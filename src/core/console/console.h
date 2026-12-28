// Konsolen-Protokoll der Spiellogik (Debug-Konsole, SIL und spaeter Firmware F2).
//
// Zeilenbasiert, ASCII: eine Befehlszeile hinein, genau eine Antwortzeile "> ok ..." bzw.
// "> err <befehl>: <meldung>" heraus; davor ggf. Ereignisse "#evt <spielminute> <name> ..."
// und Bloecke "#begin <name>" ... "#end". Befehle und Antworten: PROTOCOL.md (daneben).
//
// Plattformneutral (Firmware und PC): kein Heap, keine Exceptions, kein iostream/stdio.
// Ein- und Ausgabe laufen ueber Console::execute() bzw. feed() und die Schnittstelle
// Output; was nur der Gastgeber kann (Balancing-Parameter nach Namen, Tasten, weitere
// Befehle der Firmware), liefert er ueber Host.
#pragma once

#include <cstddef>
#include <cstdint>

#include "src/core/balance/balance_gen.h"
#include "src/core/game/game.h"
#include "src/core/rng/rng.h"

namespace tama {
namespace console {

constexpr int kProtocolVersion = 1;

// Senke der Antworten. write() bekommt Teilstuecke; Zeilen enden mit '\n'.
class Output {
public:
    virtual void write(const char* data, size_t len) = 0;

protected:
    ~Output() = default;
};

enum class Button : uint8_t { kL, kM, kR, kLR };

// --- Save data (the running life as a fixed structure) ----------------------------------------
// What the host stores to flash and loads again: the state of the life (Console::save / restore). Only 32-bit words, no padding, so
// the layout is the same on every platform. Not part of it: the balancing values the player changed with "set" (the rules are
// compiled anew from the balancing of the host and the saved level), the event settings, the speed of the game clock.
constexpr uint32_t kSaveMagic = 0x414D4154u;  // "TAMA" (little endian)
// Format version: raise it with every change of the layout, of Pet::io or of the meaning of a field. An older version is discarded.
constexpr uint32_t kSaveVersion = 1;
// Bits of SaveData::flags (set by the host, the console only stores them).
constexpr uint32_t kSaveEvolutionPending = 1u << 0;  // the hatching or evolution has not been shown to the player yet

struct SaveData {
    uint32_t magic;      // kSaveMagic
    uint32_t version;    // kSaveVersion
    uint32_t checksum;   // CRC-32 over all following words
    uint32_t flags;      // host flags (kSave*), stored as given
    uint32_t stamp;      // host time stamp (e.g. world_time in UTC seconds, 0 = unknown), stored as given
    uint32_t seed;       // seed of the running life
    uint32_t clock;      // start time of the life (minute of the day)
    uint32_t level;      // difficulty level of the life
    uint32_t rngState;   // state of the random generator
    uint32_t lifeCount;  // lives started so far
    uint32_t started;    // 1: a life is running
    uint32_t word;       // state word of the last minute step (status field zustand)
    uint32_t wordSent;   // state word reported last in the event stream (so the loaded life continues the stream exactly)
    uint32_t wordValid;  // 1: wordSent is valid
    game::PetSnapshot pet;
};
static_assert(sizeof(SaveData) == 4 * (14 + 1 + game::kPetSnapshotWords), "SaveData has padding");

// CRC-32 over the words of <d> after the checksum field (what Console::save stores and Console::restore checks).
uint32_t saveChecksum(const SaveData& d);

// Result of Console::restore().
enum class SaveStatus : uint8_t {
    Ok,
    BadMagic,     // not save data
    BadVersion,   // another format version
    BadChecksum,  // damaged
    Invalid,      // checksum fine but a value out of range
};

class Console;

// Gastgeber (PC-Programm bzw. Firmware). Alle Methoden sind optional.
class Host {
public:
    enum SetResult { kSetOk = 0, kSetUnknown = 1, kSetInvalid = 2 };

    // Balancing-Parameter <name> (Pfad wie in sim-config.yml) auf den Text <value> setzen,
    // mit Grenzen geprueft. Bei kSetInvalid steht der Grund in msg. Die Konsole rechnet die
    // Regeln danach neu (Stufendauern und Brutdauer gelten ab dem naechsten start).
    virtual SetResult setParam(const char* name, const char* value, char* msg, size_t msgLen) {
        (void)name, (void)value, (void)msg, (void)msgLen;
        return kSetUnknown;
    }
    // Wert eines Balancing-Parameters als Text nach out; false = unbekannt.
    virtual bool getParam(const char* name, bool exact, char* out, size_t outLen) {
        (void)name, (void)exact, (void)out, (void)outLen;
        return false;
    }
    // Tastendruck (ms = Dauer); false = nicht verfuegbar (SIL: kein Menue-Modell).
    virtual bool button(Button b, uint32_t ms) {
        (void)b, (void)ms;
        return false;
    }
    // Befehl, den die Konsole nicht kennt (Firmware: log, reboot, time set ...). true =
    // behandelt, die Antwort schreibt der Gastgeber selbst (Console::reply*).
    virtual bool command(int argc, char** argv, Console& c) {
        (void)argc, (void)argv, (void)c;
        return false;
    }
    // Zusatzzeilen fuer "help": der Gastgeber schreibt seine Befehle mit Console::line() in den Block
    // (vor "#end"). Standard: keine.
    virtual void help(Console& c) { (void)c; }

protected:
    ~Host() = default;
};

// --- Zahlen lesen und schreiben (auch fuer den Gastgeber) ---------------------------------

// Dezimalzahl ("-12.5", "3e2") bzw. Hex-Gleitkomma ("0x1.8p+3", verlustfrei).
bool parseNumber(const char* s, double& out);
// Ganzzahl ohne Vorzeichen, dezimal bzw. "0x..." hexadezimal.
bool parseU32(const char* s, uint32_t& out);
// Ganzzahl mit Vorzeichen, dezimal.
bool parseI32(const char* s, int32_t& out);
// Dauer in Minuten: "90", "90m", "+2h", "3d".
bool parseDuration(const char* s, int32_t& minutes);
// Uhrzeit "hh:mm" bzw. Minute des Tages 0-1439.
bool parseClock(const char* s, int32_t& minuteOfDay);
// Zahl als Text: exact = Hex-Gleitkomma (verlustfrei), sonst hoechstens zwei Nachkommastellen.
// out muss mindestens kNumberMax Zeichen fassen; Rueckgabe = Laenge.
constexpr size_t kNumberMax = 32;
size_t formatNumber(double v, bool exact, char* out);

// Bits des Zustandsworts (Ereignis "zustand", Feld zustand=). Stand nach dem Minuten-Schritt.
enum StateBits : uint32_t {
    kBitMode0 = 0,       // Bits 0-2: Zustand nach Schritt 1 (game::Mode)
    kBitMode = 3,        // Bits 3-5: Zustand nach dem Minuten-Schritt
    kBitSchon = 6,       // Uhrzeit in der Schonzeit
    kBitLight = 7,       // Licht an
    kBitRestless = 8,    // unruhige Nacht
    kBitAlone = 9,       // allein gelassen
    kBitDeficit = 10,    // Bits 10-14: Mangel je Ursache (game::Cause)
    kBitPoop = 15,       // Haeufchen liegen
    kBitMedicine = 16,   // Medizin moeglich (krank, keine Wirkung)
    kBitWatch = 17,      // Bits 17-20: Schwelle 0-3 unterschritten (evt unter)
    kBitStrong = 21,     // Bits 21-25: Mangel in der starken Zone je Ursache (nur 0, 2, 4)
    kBitMedRefused = 26, // Medizin abgelehnt (krank, keine Wirkung, starker Mangel: medizin_grund)
};
constexpr int kWatchMax = 4;

// Namen der Ursachen (game::Cause) im Protokoll (medizin_grund): hunger, muedigkeit,
// langeweile, haeufchen, schmutz; -1 = "-".
const char* causeName(int cause);
// Ursache zum Namen: 0-4, -1 fuer "-", -2 = unbekannt.
int causeIndex(const char* name);

// Werte des Tieres fuer set/get und evt unter.
enum PetValue : int { kValHp = 0, kValSatt, kValFit, kValSpass, kValHyg, kValCount };

// Care actions of the player (command "act" and the buttons of the firmware): Console::act().
enum class Action : uint8_t {
    Look,         // "blick": the player looks at the pet (resets the alone clock)
    Feed,         // "fuettern"
    Cake,         // "kuchen"
    Play,         // "spielen" (argument skill 0-1)
    Bath,         // "baden"
    Clean,        // "sauber": one heap (argument index, default the youngest)
    CleanAll,     // every heap, each time the youngest one (the buttons of the firmware)
    Medicine,     // "medizin"
    LightOff,     // "licht" / "licht_aus"
    LightOn,      // "licht_an"
    LightToggle,  // lamp on: LightOff, lamp off: LightOn (button R in the room)
    DaycareIn,    // "abgabe" / "betreuung"
    DaycareOut,   // "abholen"
    Wake,         // "wecken"
};

// Why an action was refused (None = done). Fine enough for the symbols of the firmware; the console texts of "act" are
// derived from it unchanged.
enum class Refusal : uint8_t {
    None = 0,
    NoLife,           // no life started (command "start")
    NoMinute,         // the life has no game minute yet
    Dead,             // the pet is dead
    Egg,              // still an egg: every action is refused except the lamp
    Full,             // Feed, Cake: satiety too high
    CakeWeak,         // Cake: HP too low (checked first; if satiety is too high as well this is the reason, not Full)
    PlayHp,           // Play: HP too low (first cause in the order HP, fitness, satiety)
    PlayFitness,      // Play: fitness too low
    PlayHungry,       // Play: satiety too low
    BathClean,        // Bath: clean enough
    NoPoop,           // Clean, CleanAll: no heap lying
    PoopIndex,        // Clean: index beyond the heaps
    MedicineDeficit,  // Medicine: a strong deficit (cause in ActResult::cause, game::Cause) blocks it
    MedicineNotSick,  // Medicine: not sick
    MedicineActive,   // Medicine: the healing buff still works
    LightAlreadyOff,  // LightOff: the lamp is off already
    LightAlreadyOn,   // LightOn: the lamp is on already
    AlreadyInDaycare, // DaycareIn
    NotInDaycare,     // DaycareOut: the pet is not in daycare
    DaycareTooShort,  // DaycareOut: before the minimum duration
    NoDaycare,        // DaycareIn: there is no daycare on the level Leicht
};

// Result of Console::act(). done = the action took effect; else reason says why not. woke: the pet was asleep and
// the action woke it (also a refused feed, cake, bath, play or medicine does: the awake pet then shakes its head).
// asleep: the pet was asleep when the action came (after it, woke tells whether it still is: asleep && !woke). cause:
// game::Cause for MedicineDeficit, else -1.
// Result of Console::check(): the same, but done = the action would be allowed and woke is always false (nothing is changed).
struct ActResult {
    bool done = false;
    Refusal reason = Refusal::None;
    bool woke = false;
    bool asleep = false;
    int8_t cause = -1;
};

class Console {
public:
    static constexpr size_t kLineMax = 200;  // Laenge einer Befehlszeile (ohne Zeilenende)
    static constexpr int kArgMax = 16;

    // bal: Balancing-Werte (gehoeren dem Gastgeber; set ueber Host schreibt hinein).
    Console(Balance& bal, Output& out, Host* host = nullptr);
    Console(const Console&) = delete;
    Console& operator=(const Console&) = delete;

    // Eine Befehlszeile ausfuehren (ohne Zeilenende). Leere Zeilen und Kommentare ("#...")
    // ergeben keine Antwort.
    void execute(const char* line);
    // Zeichenweise Eingabe (Firmware): fuehrt bei '\n' bzw. '\r' die Zeile aus.
    void feed(char c);

    // Vorgaben fuer start ohne Angabe.
    void setStartClock(int32_t minuteOfDay) { clock_ = minuteOfDay; }
    void setSeed(uint32_t seed) { seed_ = seed; }

    // --- Calls for the host (firmware): the console owns the life ---------------------------
    // New life like the command "start seed=<seed> uhr=<clock>" (keeps the difficulty), but writes no
    // reply line. clockMinute is the start time as minute of the day (taken modulo 1440).
    void begin(uint32_t seed, int32_t clockMinute);
    // The host reports time that passed: <minutes> real minutes.
    //   powered = true (the device was on, e.g. the minute timer or a light sleep): runs up to <minutes> game minutes like "time run"
    //   does per minute (clamp, tick, state word, "#evt" lines when the event stream is on), stops at death or at the end of the life;
    //   no stop conditions, no dice of the test kid, no reply line.
    //   powered = false (the device was off, the time is the off time; the command "time off"): the pet is spared, see
    //   Pet::restOff (src/core/game/off_time.cpp): the clock runs on, the game minute stands, the needs sink gently, heaps may
    //   appear, no illness, no death, no aging, then a grace period; one "#evt <minute> aus ..." line when events are on.
    // Returns the minutes handled (0 without a life or after its end; powered = true: fewer when the life ends).
    int32_t catchUp(int32_t minutes, bool powered);
    // Number of lives started so far (commands start/reset and begin()): the host sees a life started by
    // a command when this number changes.
    uint32_t lifeCount() const { return lifeCount_; }
    // Event stream on/off, like the command "evt on|off" but without a reply line.
    void setEvents(bool on) {
        evt_ = on;
        wordValid_ = false;
    }

    // One care action on the running life, the single way for the command "act" and the buttons of the firmware: checks the
    // refusal like "act" does (no life, no game minute yet, dead, egg - where the lamp actions LightOff/LightOn/LightToggle
    // are allowed - then the rules of the action) and carries the action out. Writes no reply line. skill: Play, the skill of
    // the mini game 0-1; index: Clean, the heap (-1 = the youngest). The caller refreshes the picture and replans.
    ActResult act(Action action, double skill = 1.0, int index = -1);
    // The checks of act() without carrying anything out: the same refusals in the same order with the same reason, cause and asleep;
    // done = act() would take effect. Changes nothing and wakes nobody (act() wakes a sleeping pet on some refusals).
    ActResult check(Action action, int index = -1) const;
    // Books a round of play that was allowed when it began (check(Action::Play)): only the gate of act() (a life, its first game minute, not
    // dead, no egg), not the rules of the action - the pet may have been woken for the round and time has passed since. Carries out like
    // act(Action::Play, skill) and limits the values to 0-100 at once (the fitness may not be enough for the round any more).
    ActResult bookPlay(double skill);

    // Seed and start time (minute of the day) of the running or next life.
    uint32_t seed() const { return seed_; }
    int32_t startClock() const { return clock_; }
    // Difficulty level of the running or next life (0 Normal, 1 Schwer, 2 Ultra, game::kLevelEasy Leicht; command stufe=).
    int level() const { return level_; }
    // Sets the level of the next life (like "start stufe="); false for an invalid number. Does not change a running life.
    bool setLevel(int level);

    // --- Save data ------------------------------------------------------------------------------
    // The running life (also none) into <out>: seed, start time, level, state of the random generator, life counter and the whole pet.
    // flags and stamp are the host's own words (kSaveEvolutionPending, time stamp), stored as given.
    void save(SaveData& out, uint32_t flags = 0, uint32_t stamp = 0) const;
    // Loads a life from <in>; the rules are compiled anew from the balancing and the saved level. Checks magic, version, checksum and
    // the ranges first: on any other result than Ok nothing was changed. The host reads flags and stamp from <in> itself.
    SaveStatus restore(const SaveData& in);

    bool started() const { return started_; }
    const game::Pet& pet() const { return pet_; }
    uint32_t rngState() const { return rng_.state(); }
    // Called after every minute step of the life (catchUp() with powered = true, "time run", "time warp"), for state the host derives from the
    // course of the minutes; nullptr (default) = none. It must not call back into the console.
    void setMinuteHook(void (*hook)()) { minuteHook_ = hook; }

    // --- Antworten fuer Host::command ----------------------------------------------------
    void replyOk(const char* text = nullptr);
    void replyErr(const char* cmd, const char* msg);
    void line(const char* text);  // beliebige Zeile (z. B. "#begin x", Datenzeilen, "#end")

private:
    class Writer {
    public:
        explicit Writer(Output& o) : o_(o) {}
        Writer& str(const char* s);
        Writer& ch(char c);
        Writer& i32(int32_t v);
        Writer& u32(uint32_t v);
        Writer& hex(uint32_t v);
        Writer& num(double v, bool exact);
        Writer& clock(int32_t minuteOfDay);
        Writer& key(const char* k);  // " k="
        void end();

    private:
        void flush();
        Output& o_;
        char buf_[256];
        size_t len_ = 0;
    };

    struct RunOpts {
        int32_t target = -1;     // letzte Minute (einschliesslich); -1 = keine
        uint32_t stopMask = 0;   // Bedingungen (Stop*)
        int32_t drawFrom = -1;   // Kind-Wuerfel ab dieser Minute; -1 = keiner
        bool silent = false;     // time warp: ohne Ereignisse und Bedingungen
    };

    void dispatch(int argc, char** argv);
    void cmdHelp();
    void cmdInfo();
    void cmdFmt(int argc, char** argv);
    void cmdStart(int argc, char** argv, bool reset);
    void cmdState();
    void cmdGet(int argc, char** argv);
    void cmdSet(int argc, char** argv);
    void cmdAct(int argc, char** argv);
    void cmdTime(int argc, char** argv);
    void cmdEvt(int argc, char** argv);
    void cmdButton(int argc, char** argv);

    // What one minute step left behind for the caller (runMinutes stop conditions).
    struct MinuteStep {
        int stageBefore = 0;
        uint32_t wordBefore = 0;
        bool drew = false;  // the minute drew random numbers
    };

    void emitOff(const game::OffReport& rep);  // the event "aus" (and the state word) after the off time
    void cmdTimeOff(int argc, char** argv);
    void beginLife();  // new life from seed_, clock_, level_ (no reply)
    void startLife();  // beginLife() and the reply line of start/reset
    MinuteStep stepMinute(bool silent);
    void runMinutes(const RunOpts& o);
    uint32_t stateWord() const;
    void emitEvents(const game::MinuteInfo& in, int stageBefore, uint32_t word);
    void status(Writer& w);
    void canLetters(Writer& w);
    bool value(const char* name, Writer& w);  // Wert nach Namen (state/get); false = unbekannt
    bool needLife(const char* cmd);
    bool needMinute(const char* cmd);
    Refusal gate(bool eggOk) const;  // NoLife, NoMinute, Dead, Egg (unless eggOk) or None
    ActResult refuse(Refusal reason, int cause = -1) const;
    double* petValue(int v);
    static int petValueIndex(const char* name);

    Balance& bal_;
    Output& out_;
    Host* host_;
    Writer w_;
    game::Rules rules_;
    rng::Mulberry32 rng_;
    game::Pet pet_;
    bool started_ = false;
    uint32_t lifeCount_ = 0;  // lives started so far
    uint32_t seed_ = 1;     // Startwert des laufenden bzw. naechsten Lebens
    int32_t clock_ = 0;      // Startuhrzeit (Minute des Tages)
    int level_ = 0;          // difficulty level (game::validLevel)
    bool evt_ = false;       // Ereignisstrom an
    bool exact_ = false;     // Zahlen als Hex-Gleitkomma
    uint32_t word_ = 0;      // Zustandswort der letzten Spielminute
    uint32_t wordSent_ = 0;  // zuletzt gemeldetes Zustandswort
    bool wordValid_ = false; // wordSent_ gueltig
    int watchVar_[kWatchMax] = {};
    double watchThr_[kWatchMax] = {};
    int watchCount_ = 0;
    char lineBuf_[kLineMax + 1] = {};  // execute: Kopie zum Zerlegen
    char feedBuf_[kLineMax + 1] = {};  // feed: Zeile im Aufbau
    size_t feedLen_ = 0;
    bool feedOverflow_ = false;
    void (*minuteHook_)() = nullptr;  // setMinuteHook()
};

}  // namespace console
}  // namespace tama
