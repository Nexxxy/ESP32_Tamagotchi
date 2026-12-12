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

    bool started() const { return started_; }
    const game::Pet& pet() const { return pet_; }
    uint32_t rngState() const { return rng_.state(); }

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

    void startLife();
    void runMinutes(const RunOpts& o);
    uint32_t stateWord() const;
    void emitEvents(const game::MinuteInfo& in, int stageBefore, uint32_t word);
    void status(Writer& w);
    void canLetters(Writer& w);
    bool value(const char* name, Writer& w);  // Wert nach Namen (state/get); false = unbekannt
    bool needLife(const char* cmd);
    bool needMinute(const char* cmd);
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
    uint32_t seed_ = 1;      // Startwert des laufenden bzw. naechsten Lebens
    int32_t clock_ = 0;      // Startuhrzeit (Minute des Tages)
    int level_ = 0;          // Schwierigkeitsstufe 0-2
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
};

}  // namespace console
}  // namespace tama
