// Test-Kind ueber das Konsolen-Protokoll (nur PC): Transport, Client, Tier-Anbindung ProtoPet.
//
//   Transport       Zeilen hin und her: Prozess mit Pipes (pflege_sim --console, SIL),
//                   im selben Prozess (Tests), spaeter serielle Schnittstelle (Geraet, F15)
//   Client          Befehl senden, Antwort "> ok"/"> err" lesen, Ereignisse weiterreichen,
//                   gesendete Befehle als Replay-Datei mitschreiben
//   ProtoPet        Tier-Anbindung fuer KidLife (kid.h) ueber das Protokoll, Lockstep mit
//                   gemeinsamem Zufallsstrom (Halt bei "rng", Kind-Wuerfel mit "draw")
#pragma once

#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "src/core/console/console.h"
#include "src/core/game/game.h"
#include "src/core/rng/rng.h"
#include "tools/sim/kid.h"
#include "tools/sim/sim_params_gen.h"

namespace tama {
namespace sim {

// Fehler im Protokoll (Antwort "> err", Verbindung zu, Abweichung vom erwarteten Stand).
class ProtoError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

class Transport {
public:
    virtual ~Transport() = default;
    virtual void write(const std::string& data) = 0;  // gepuffert bis flush()
    virtual void flush() = 0;
    virtual bool readLine(std::string& line) = 0;     // ohne Zeilenende; false = Verbindung zu
};

// Ziel im selben Prozess: eine Kern-Konsole ueber den Balancing-Werten bal (Tests, Messung).
class LoopbackTransport : public Transport {
public:
    LoopbackTransport(Balance& bal, console::Host* host);
    void write(const std::string& data) override { in_ += data; }
    void flush() override;
    bool readLine(std::string& line) override;
    console::Console& console() { return con_; }
    // Alle Antworten zusaetzlich an t anhaengen (Replay-Vergleich); nullptr = aus.
    void keepTranscript(std::string* t) { out_.copy = t; }

private:
    struct Sink : console::Output {
        std::string text;
        std::string* copy = nullptr;
        virtual ~Sink() = default;
        void write(const char* d, size_t n) override {
            text.append(d, n);
            if (copy) copy->append(d, n);
        }
    };
    Sink out_;
    console::Console con_;
    std::string in_;
    size_t pos_ = 0;
};

// Prozess mit stdin/stdout ueber anonyme Pipes (Windows): exe args... (z. B. --console).
// Fehler: ProtoError.
std::unique_ptr<Transport> startProcess(const std::string& exe, const std::vector<std::string>& args);

class Client {
public:
    explicit Client(Transport& t) : t_(t) {}
    // Gesendete Befehle als Replay-Datei mitschreiben (abspielbar mit pflege_sim --console < datei).
    void setLog(std::FILE* f) { log_ = f; }
    void comment(const std::string& text);
    // Befehl senden, Antwort erst beim naechsten call() pruefen (muss "> ok" sein).
    void post(const std::string& cmd);
    // Befehl senden und auf die Antwort warten: Text hinter "> ok"; Ereignisse an onEvent.
    std::string call(const std::string& cmd, const std::function<void(const std::string&)>& onEvent = nullptr);
    long commands() const { return commands_; }
    long roundTrips() const { return roundTrips_; }

private:
    void send(const std::string& cmd);
    std::string reply(const std::string& cmd, const std::function<void(const std::string&)>* onEvent);

    Transport& t_;
    std::FILE* log_ = nullptr;
    std::vector<std::string> pending_;
    long commands_ = 0, roundTrips_ = 0;
};

// Statuszeile (Felder key=wert der Antworten von start, act, time run, get).
struct Status {
    int32_t min = -1;
    int stage = 0, mode = 0;
    double v[console::kValCount] = {};  // hp, satt, fit, spass, hyg
    int poops = 0;
    bool lamp = false, sick = false, dead = false, woke = false;
    std::string can, stop;
    uint32_t word = 0, rng = 0;
    int32_t end = 0, total = 0;
    int cause = -1;
    int medBlock = -1;  // medizin_grund: Ursache (game::Cause), -1 = keine Ablehnung
    int32_t ends[game::kStageCount + 1] = {};
};
Status parseStatus(const std::string& text);

// Ziel einrichten: Zahlen exakt, Ereignisstrom an, alle Balancing-Parameter aus cfg setzen.
void setupTarget(Client& c, SimConfig& cfg);

// Tier-Anbindung fuer KidLife ueber das Protokoll (Schnittstelle wie DirectPet in kid.h).
//
// Lockstep: tick() liefert Minute fuer Minute; fehlen Minuten, holt fetch() den naechsten
// Abschnitt mit "time run until <halt> rng [draw <ab>]" (Halt aus KidScheduler::plan). Die
// Minuten bis zum Halt baut ProtoPet aus den Ereignissen (#evt ... zustand/haeufchen/...);
// Werte des Tieres gibt es nur an der Halt-Minute und nach Aktionen (Statuszeile). Der
// Zufallsstrom des Kindes wird am Halt vom Ziel uebernommen und vor dem naechsten Abschnitt
// mit "set rng" zurueckgeschrieben.
class ProtoPet {
public:
    explicit ProtoPet(Client& c) : c_(c) {}

    void setLevel(int level) { level_ = level; }

    void attach(const KidScheduler* s) { sched_ = s; }
    void watch(int v, double thr) { wanted_.push_back({v, thr}); }
    void start(uint32_t seed, rng::Mulberry32& rng, int32_t startMin);
    const game::MinuteInfo& tick();
    // Like game::Pet::alive(): the end of the life span waits in the daycare, so the end is not derived from total_ but from the
    // event "engel" of the target (kept per minute in Rec, taken over in tick()).
    bool alive() const { return !dead_ && !ended_; }

    double hp() const { return value(console::kValHp); }
    double satt() const { return value(console::kValSatt); }
    double fit() const { return value(console::kValFit); }
    double spass() const { return value(console::kValSpass); }
    double hyg() const { return value(console::kValHyg); }
    bool below(int v, double thr) const;

    uint8_t mode() const { return mode_; }
    int stage() const;
    bool lampOn() const { return lamp_; }
    bool sick() const { throw ProtoError("Trace ueber das Protokoll nicht verfuegbar"); }
    double buffUntil() const { throw ProtoError("Trace ueber das Protokoll nicht verfuegbar"); }
    bool restlessNight() const { return bit(console::kBitRestless); }
    bool alone() const { return bit(console::kBitAlone); }
    bool deficit(int c) const { return bit(console::kBitDeficit + static_cast<uint32_t>(c)); }
    bool deficitStrong(int c) const { return bit(console::kBitStrong + static_cast<uint32_t>(c)); }
    int poopCount() const { return poops_; }
    int32_t total() const { return total_; }
    int32_t stageEnd(int s) const { return ends_[s]; }
    bool dead() const { return dead_; }
    int32_t endMinute() const { return endMin_; }
    int8_t cause() const { return static_cast<int8_t>(cause_); }

    bool canMedicine() const { return valid_ ? can('M') : bit(console::kBitMedicine); }
    // Ablehnung der Medizin: Grund nur am Halt bzw. nach Aktionen (Statuszeile medizin_grund),
    // ob abgelehnt auch zwischen den Halten (Zustandswort).
    int medicineBlockedBy() const;
    bool medicineRefused() const { return valid_ ? medBlock_ >= 0 : bit(console::kBitMedRefused); }
    bool canBath() const { return can('B'); }
    bool canFeed() const { return can('F'); }
    bool canPlay() const { return can('S'); }
    bool canCake() const { return can('K'); }
    bool canLightOff() const { return can('L'); }
    bool canLightOn() const { return can('E'); }
    bool canDaycareEnd() const { return can('H'); }

    void noteLook();
    bool giveMedicine() { return act("medizin"); }
    bool clean(int q) { return act("sauber " + std::to_string(q)); }
    bool bath() { return act("baden"); }
    bool feed() { return act("fuettern"); }
    bool play(double skill);
    bool cake() { return act("kuchen"); }
    void clampAll();
    void lightOff() { act("licht"); }
    void lightOn() { act("licht_an"); }
    void daycareStart() { act("abgabe"); }
    void daycareEnd() { act("abholen"); }

private:
    struct Rec {
        game::MinuteInfo info;
        uint32_t word = 0;
        int poops = 0;
        bool ended = false;  // event "engel" in this minute
    };

    void fetch();
    void onEvent(const std::string& line);
    Rec& rec(int32_t minute);  // Minute minute (legt fehlende an)
    void apply(const Status& s);
    bool act(const std::string& what);
    bool bit(uint32_t b) const { return (word_ >> b) & 1u; }
    double value(int v) const;
    bool can(char c) const;
    void needStop(const char* what) const;

    Client& c_;
    const KidScheduler* sched_ = nullptr;
    rng::Mulberry32* rng_ = nullptr;
    int level_ = 0;
    std::vector<std::pair<int, double>> wanted_, active_;
    bool watchesSent_ = false;

    int32_t startMin_ = 0, total_ = 0, cur_ = -1, lastDay_ = -1;
    int32_t ends_[game::kStageCount + 1] = {};
    uint32_t consoleRng_ = 0;  // Zufallsstrom des Ziels (Stand nach dem letzten Abschnitt bzw. set rng)

    std::vector<Rec> recs_;    // Minuten cur_+1 .. Halt des laufenden Abschnitts
    size_t pos_ = 0;
    uint32_t heldWord_ = 0;
    int heldPoops_ = 0;
    Status stop_;

    // Stand der aktuellen Minute
    game::MinuteInfo info_;
    uint32_t word_ = 0;
    uint8_t mode_ = game::kEgg;
    bool lamp_ = true, valid_ = false, atStop_ = false;
    double v_[console::kValCount] = {};
    std::string can_;
    int medBlock_ = -1;
    int poops_ = 0;
    bool dead_ = false, ended_ = false;
    int32_t endMin_ = 0;
    int cause_ = -1;
};

}  // namespace sim
}  // namespace tama
