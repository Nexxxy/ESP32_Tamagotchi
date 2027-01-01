// Spiellogik des Tamagotchi: Tierzustand, Minuten-Schritt und Aktionen.
//
// Uebertragung des frueheren JS-Simulators (pflege_sim.html, sim-core: compile und
// runCompiled), bitgleich: gleiche Reihenfolge der Rechnungen und Zufallsziehungen, double
// wie im JS, Rundung ueber js::round. Danach geaendert (nur hier): Haeufchen-Grenze
// (hygiene.haeufchen_max) und Schmutz je liegendem Haeufchen statt Einmalkosten
// (hygiene.haeufchen_abbau). Regeln aus Runde G als Regler (Standardwerte aus dem Balancing,
// die alten Regeln sind ueber die Regler einstellbar): mittlere Zone von Satt, Spass, Hygiene
// (hp.mittel_unter/mittel_faktor),
// Heil-Buff bei Maengeln (hp.medizin_modus), Haeufchen nachts (schlaf.haeufchen_nacht_max,
// schlaf.schonzeit_haeufchen), Spass-Abbau in der Schonzeit (schlaf.schonzeit_spass*),
// Licht an (lightOn) und Mindestdauer der Betreuung (betreuung.min_dauer; Standard 60 min),
// ruhiges Spiel unter der HP-Grenze (aktionen.spielen_krank_*), Erholung trotz mittlerer
// Zone (hp.mittel_erholung) und Betreuung "sinkt langsam" (betreuung.modus, betreuung.abbau).
// Licht aus geht jederzeit (das Fenster schlaf.licht_aus_ab bis schlaf.taghell_ab beschreibt nur
// den simulierten Spieler, tools/sim/kid.h). Regeln aus Runde J: Langeweile ruht bei Muedigkeit
// (hp.langeweile_muede_pause), Medizin-Ablehnung bei starkem Mangel (hp.medizin_ablehnen,
// medicineBlockedBy), unruhige Nacht auch im Nickerchen (schlaf.unruhig_nickerchen) und
// Wiedereinschlafen nach naechtlichem Wecken (schlaf.wieder_einschlafen_aus/_an).
// Wecken: Fuettern, Kuchen, Baden, Spielen und Medizin wecken ein schlafendes Tier (Fitness und
// Spass, schlaf.wecken_kosten/_spass), Sauber machen nie.
// Plattformneutral (Firmware und PC): kein Heap, keine Exceptions, keine Ein-/Ausgabe.
//
// Ablauf einer Spielminute (wie im JS):
//   tick()     Schritte 1-6: Kontext (Uhr, Stufe, Licht, Betreuung, unruhige Nacht), Abbau
//              (mit Schmutz je liegendem Haeufchen), Haeufchen-Uhr (mit Grenze), allein
//              gelassen und HP (ggf. Tod), Zufallskrankheit, Schlaf.
//   danach     Aktionen des Spielers in derselben Minute (Simulator: das Kind, Schritt 8).
// Auswertung und Kind liegen nicht hier (tools/sim); MinuteInfo liefert, was sie brauchen.
#pragma once

#include <cstdint>

#include "src/core/balance/balance_gen.h"
#include "src/core/rng/rng.h"

namespace tama {
namespace game {

constexpr int kStageCount = 5;  // Stufen 1-5 (Baby .. Alt); Stufe 0 = Ei
constexpr int kLevelCount = 3;  // Normal (0), Schwer (1), Ultra (2): the levels that can also be given by number
// Level "Leicht" (easy): factors of its own (schwierigkeit.leicht) plus the special rules (lamp without effect, no daycare, HP guard).
// Number 4 because 3 is "Alle" in the simulator (schwierigkeit.stufe: compiles like Normal) and the numbers are in saved
// configurations and save data.
constexpr int kLevelEasy = 4;
inline bool validLevel(int level) { return (level >= 0 && level < kLevelCount) || level == kLevelEasy; }
constexpr int kMinPerDay = 1440;
// Game minutes without a deficit costing HP after the device was off (grace period, fixed value, no parameter).
constexpr int32_t kGraceMinutes = 30;
// The floor of satiety and fun while the device is off (fixed value, no parameter): they do not fall below it.
constexpr double kOffFloor = 20;
// Plaetze der Haeufchen-Liste (Firmware und PC gleich) = Obergrenze des Reglers
// hygiene.haeufchen_max; mehr als Rules::poopMax Haeufchen liegen nie.
constexpr int kMaxPoops = 8;

// Zustand des Tieres (mode).
enum Mode : uint8_t {
    kAwake = 0,       // wach
    kNightSleep = 1,  // Nachtschlaf
    kNap = 2,         // Nickerchen
    kDaycare = 3,     // Betreuung
    kEgg = 4,         // Ei
};

// Todesursachen (Index in causeLoss); -1 = keine.
enum Cause : int8_t {
    kCauseNone = -1,
    kCauseHunger = 0,
    kCauseTired = 1,
    kCauseBored = 2,
    kCausePoop = 3,
    kCauseDirt = 4,
};
constexpr int kCauseCount = 5;

// Menge von Minuten des Tages (0..1439) als Bitfeld.
class MinuteSet {
public:
    bool has(int32_t m) const { return (bits_[m >> 5] >> (m & 31)) & 1u; }
    void set(int32_t m, bool on) {
        if (on) bits_[m >> 5] |= 1u << (m & 31);
        else bits_[m >> 5] &= ~(1u << (m & 31));
    }

private:
    uint32_t bits_[kMinPerDay / 32] = {};
};

// Uhrzeit m im (ggf. ueber Mitternacht laufenden) Fenster [a, b); a == b: leer (JS inWindow).
inline bool inWindow(double m, double a, double b) {
    if (a == b) return false;
    return a < b ? (m >= a && m < b) : (m >= a || m < b);
}

// Kompilierte Regeln (JS: compile(), Tierteil von K). Alle Werte wie im JS als double,
// Index der Stufen-Felder 1-5 (0 unbenutzt).
struct Rules {
    int level = 0;  // calculated level: 0 Normal, 1 Schwer, 2 Ultra, kLevelEasy (4) Leicht
    // Level Leicht (easy): sleep follows the clock (the lamp has no effect, no restless night), no daycare (the console refuses
    // it), HP does not fall below easyHpFloor unless the guard lapses: no care for easyDays days and satiety, fitness, fun and
    // hygiene all at most easyBelow.
    bool easy = false;
    double easyHpFloor = 0, easyDays = 0, easyBelow = 0;
    double eiMin = 0, eiMax = 0;
    int32_t stageDur[kStageCount + 1] = {};  // Minuten (gerundet)
    double hungerF[kStageCount + 1] = {}, spielF[kStageCount + 1] = {}, krankP[kStageCount + 1] = {};
    double portion[kStageCount + 1] = {}, poopEvery[kStageCount + 1] = {}, hygF[kStageCount + 1] = {};
    MinuteSet schon, unruhig;
    double rSatt = 0, rFit = 0, rSpass = 0, rHyg = 0;
    double brake = 0, gNight = 0, gNap = 0, fSchwach = 0, fSterben = 0;
    double brakeSpass = 0;  // Spass-Abbau im Schonzeit-Schlaf (Standard = brake)
    double krankU = 0, gesundAb = 0, sterbenU = 0;
    double hungerU = 0, muedeU = 0, lwU = 0, dreckU = 0;  // Schwellen (Satt, Spass, Hygiene: starke Zone)
    double loss[kCauseCount] = {};  // HP-Verlust je Minute, Reihenfolge wie Cause
    double midU = 0;   // mittlere Zone von Satt, Spass, Hygiene: unter midU (0 = aus)
    double midF = 0;   // Anteil des Verlusts in der mittleren Zone (0-1)
    int medMode = 0;   // Heil-Buff bei Maengeln: 0 immer, 1 hoechstens Stillstand
    int midHeal = 0;   // Erholung bei mittlerer Zone: 0 blockiert, 1 laeuft weiter (minus Verlust)
    int lwPause = 0;   // Langeweile ruht im Nickerchen bzw. bei Fitness unter napU (1) oder zaehlt (0)
    int medRefuse = 0; // Medizin bei starkem Mangel: 0 nimmt sie, 1 lehnt ab (medicineBlockedBy)
    double lnSatt = 0, lnSpass = 0, lnHyg = 0, lnFit = 0, lnHp = 0, lnBoden = 0;
    double alAb = 0, alHp = 0, alBoden = 0, alMax = 0;
    double heal = 0, medHp = 0, medDur = 0;
    double krankInt = 0, krankKeep = 0;
    double poopSpread = 0, poopAfterMeal = 0, poopTol = 0;
    double poopDrain = 0;  // Hygiene-Verlust je liegendem Haeufchen und Minute (x Abbau-Faktor)
    int poopMax = 0;       // hoechstens so viele Haeufchen liegen (1..kMaxPoops)
    int poopNightMax = 0;  // im Schonzeit-Schlaf erscheint ein Haeufchen nur unter dieser Zahl (0 = aus)
    bool poopRest = false; // Schonzeit-Schlaf: kein Schmutz je Haeufchen, Liegezeit ruht
    double sauberHyg = 0, badenHyg = 0, badenUnter = 0;
    double feedUnter = 0, fishSatt = 0;
    double kuchenSatt = 0, kuchenSpass = 0, kuchenHp = 0, kuchenAbHp = 0;
    double playCost = 0, playSpass = 0, playBonus = 0, playHp = 0, playFit = 0, playSatt = 0;
    double quietSpass = 0;  // ruhiges Spiel unter playHp: Anteil des Spasses (0 = aus)
    double quietFit = 0;    // ruhiges Spiel: Anteil der Fitness-Kosten
    double schonAb = 0, schonBis = 0, lichtAusAb = 0;
    double taghell = 0, einschlafen = 0, wakeFit = 0, wakeLight = 0;
    double napU = 0, napRuhe = 0, napBis = 0, weckFit = 0, weckSpass = 0;
    int lnNap = 0;          // unruhige Nacht auch im Nickerchen (1) bzw. nur wach (0)
    double reSleepOff = 0;  // nachts geweckt: wieder einschlafen bei Licht aus nach ... min (0 = alte Regel)
    double reSleepOn = 0;   // nachts geweckt: wieder einschlafen bei Licht an nach ... min (0 = aus)
    int32_t betrMax = 0;
    int32_t betrMin = 0;  // Abholen fruehestens nach so vielen Minuten
    double bSatt = 0, bFit = 0, bSpass = 0;
    int betrMode = 0;      // Betreuung: 0 Untergrenzen (anheben, Haeufchen weg), 1 sinkt langsam
    double betrAbbau = 0;  // Modus 1: Anteil der Tagesrate von Satt, Spass, Fitness (0-1)
    // Liegezeit der Haeufchen eigen gezaehlt (poopAge_): Schonzeit-Schlaf (poopRest) bzw.
    // Betreuung (Modus 1) halten sie an
    bool poopAgeOwn = false;
    double stHp = 0, stSatt = 0, stFit = 0, stSpass = 0, stHyg = 0;
};

// Regeln aus der Balancing-Struktur fuer die Stufe b.schwierigkeit.stufe (0-2 und kLevelEasy;
// 3 = "Alle" und andere Werte rechnen wie im JS mit Normal; jede Stufe hat ihre eigenen Faktoren, auch Leicht).
void compile(const Balance& b, Rules& out);

// Was in einer Minute passiert ist (fuer Auswertung, Trace und Kind).
struct MinuteInfo {
    int32_t minute = -1;     // Minute seit Spielstart (JS: i)
    int32_t abs = 0;         // Startuhrzeit + minute + Uhr-Versatz (Aus-Zeit)
    int32_t mod = 0;         // Uhrzeit (Minute des Tages)
    int32_t day = 0;         // Kalendertag seit Start
    bool newDay = false;     // erster Tick dieses Tages
    bool egg = false;        // noch Ei: Schritte 2-6 entfallen
    uint8_t mode0 = kEgg;    // Zustand nach Schritt 1 (vor den Schlafuebergaengen)
    bool schon = false;      // Uhrzeit in der Schonzeit
    bool prot = false;       // Nachtschlaf in der Schonzeit
    int32_t poopPlanned = 0; // > 0: Haeufchen-Uhr neu gestellt, gewuerfelter Abstand
    // Ausgang der Haeufchen-Uhr in dieser Minute (hoechstens einer gesetzt):
    bool poopAppeared = false;  // Haeufchen erschienen
    bool poopWaits = false;     // abgelaufen ohne Mahlzeit seit dem letzten: wartet auf die naechste
    bool poopExpired = false;   // abgelaufen in der Betreuung: verfaellt, Uhr startet neu
    bool poopSkipped = false;   // abgelaufen, aber Grenze poopMax erreicht: kein Haeufchen, Uhr startet neu
    bool illness = false;    // Zufallskrankheit
    bool died = false;       // Tod in dieser Minute (Schritte 5-6 entfallen)
    bool napStart = false;   // Schritt 6: Nickerchen beginnt
    bool nightStart = false; // Schritt 6: Nachtschlaf beginnt (auch aus dem Nickerchen)
};

// The state of a Pet as a stream of 32-bit words (everything except the pointers to the rules and the random generator, which
// restore() attaches anew): field by field in a fixed order (Pet::io in snapshot.cpp), doubles bit exact (two words). No padding, the
// same on every platform. Whoever adds a field to Pet adds it to Pet::io and PetLayout (snapshot.cpp) and raises the format version of
// the save data (console.h kSaveVersion).
constexpr int kPetSnapshotWords = 128;
struct PetSnapshot {
    uint32_t count;  // words used
    uint32_t words[kPetSnapshotWords];
};

// What Pet::restOff() did (the console reports it as the event "aus").
struct OffReport {
    int32_t minutes = 0;       // minutes the device was off (0: nothing was done)
    int32_t poops = 0;         // heaps that appeared
    bool woke = false;         // the pet slept when the device went off and is awake now
    bool daycareEnded = false; // the pet left the daycare (maximum duration over)
};

class Pet {
public:
    // Neues Leben: Ei; die Brutdauer wird sofort gewuerfelt (erste Zufallszahl).
    void start(const Rules& rules, rng::Mulberry32& rng, int32_t startMinute);

    // The device was off for <minutes> real minutes (Console::catchUp(minutes, false)): the clock offset grows, the game minute and
    // everything that hangs on it stand (age, stage ends, timers of the pet), see game_off.cpp for the rules. Needs a living pet.
    OffReport restOff(int32_t minutes);

    // Snapshot of the whole state and the way back. restore() attaches the rules and the random generator (the caller restores its
    // state); false (and nothing changed) when the data are not a valid state.
    void snapshot(PetSnapshot& out) const;
    bool restore(const PetSnapshot& in, const Rules& rules, rng::Mulberry32& rng);

    // Naechste Minute (Schritte 1-6). Nur aufrufen, solange alive().
    const MinuteInfo& tick();

    // The life is over (death or angel). The end of the life span (total_) waits while the pet is in the daycare: the
    // minute steps go on and the life ends in the first minute step in which the pet is not in the daycare any more
    // (picked up or maximum duration over), see tick().
    bool alive() const { return !dead_ && !over_; }
    const MinuteInfo& info() const { return info_; }

    // --- Aktionen in der aktuellen Minute (nach tick) ------------------------------------
    // Fuettern, Kuchen, Baden, Spielen, Medizin und eine ausgefuehrte Reinigung wecken ein
    // schlafendes Tier (Nickerchen und Nachtschlaf; Kosten: Fitness und Spass, wake()); Rueckgabe
    // true, wenn es dabei geweckt wurde. Licht weckt nicht sofort. Ein abgelehntes Fuettern usw.
    // weckt die Konsole ebenfalls (Console::act ruft wake()); eine abgelehnte Reinigung (kein
    // Haeufchen) weckt nicht.

    // Blick des Spielers (setzt die Allein-Uhr zurueck).
    void noteLook() { lastLook_ = minute_; }
    // Das Tier schlaeft (Nickerchen oder Nachtschlaf).
    bool asleep() const { return mode_ == kNightSleep || mode_ == kNap; }
    // Wecken bzw. Ruhe stoeren (setzt die Nickerchen-Ruhe zurueck). Ein schlafendes Tier verliert
    // Fitness (schlaf.wecken_kosten) und Spass (schlaf.wecken_spass, je nicht unter 0). Aus dem
    // Nachtschlaf geweckt: das Tier schlaeft in der Schonzeit von selbst wieder ein (Schritt 6).
    bool wake();

    // The medicine works: the healing buff still has minute steps to come (the pet may be healthy again already). False after the end.
    bool medicineActive() const { return alive() && buffUntil_ > minute_; }
    // Medizin moeglich: krank, kein Heil-Buff mehr und nicht abgelehnt (medicineBlockedBy).
    bool canMedicine() const { return sick_ && buffUntil_ <= minute_ && medicineBlockedBy() < 0; }
    // Grund, aus dem ein krankes Tier ohne Heil-Buff die Medizin ablehnt (hp.medizin_ablehnen):
    // starker Mangel als Ursache (kCauseDirt, kCauseHunger, kCauseBored, in dieser Reihenfolge
    // geprueft = Reihenfolge der Pflege Baden, Fuettern, Spielen); -1 = keiner bzw. Regel aus,
    // nicht krank oder Heil-Buff laeuft noch. Gerechnet aus den aktuellen Werten (nicht aus
    // dem Stand des letzten Minuten-Schritts), damit eine Aktion zwischen zwei Minuten (z. B.
    // Fuettern) die Ablehnung sofort aufhebt; Langeweile zaehlt nicht, solange sie ruht
    // (boredomPaused, ebenfalls aus dem aktuellen Zustand).
    int medicineBlockedBy() const;
    // Heil-Buff fuer hp.medizin_dauer Minuten ab der naechsten (nicht stapelbar; vorher
    // canMedicine). Weckt ein schlafendes Tier (Nickerchen und Nachtschlaf).
    bool giveMedicine();
    // Langeweile ruht (hp.langeweile_muede_pause): Nickerchen oder Fitness unter der
    // Nickerchen-Grenze. Kostet dann keine HP, blockiert nichts, bleibt als Mangel sichtbar.
    bool boredomPaused() const { return r_->lwPause == 1 && (mode_ == kNap || fit < r_->napU); }

    int poopCount() const { return poopCount_; }
    int32_t poopTime(int q) const { return poops_[q]; }
    // Heaps that have lain long enough to harm (hygiene.haeufchen_toleranz, Rules::poopTol): the same age rule as deficitNow(kCausePoop).
    // The list is in the order of age (index 0 = oldest), so these are always the first harmfulPoops() heaps. 0 without rules, before the
    // first game minute and in the egg. Read only.
    int harmfulPoops() const;
    // Haeufchen q wegmachen (Hygiene steigt um "Sauber machen: Hygiene", auf 100 begrenzt;
    // Standard 0). Damit endet auch der Schmutz dieses Haeufchens. Weckt ein schlafendes Tier wie
    // baden (wake(), Rueckgabe true, wenn es geweckt wurde); zaehlt als Aktivitaet (lastAct_).
    bool clean(int q);

    bool canBath() const { return hyg < r_->badenUnter; }
    bool bath();

    bool canFeed() const { return satt < r_->feedUnter; }
    // Fisch/Knochen: Satt nach Portion der Stufe (auf 100 begrenzt), zaehlt fuer die Haeufchen-Uhr.
    bool feed();

    // Spielen: Fitness und Satt reichen, HP ab "Spielen erst ab HP" bzw. darunter als ruhiges
    // Spiel (aktionen.spielen_krank_spass > 0).
    bool canPlay() const { return (hp >= r_->playHp || r_->quietSpass > 0) && fit >= r_->playFit && satt >= r_->playSatt; }
    // Eine Runde jetzt waere ein ruhiges Spiel (HP unter der Grenze, Regel an).
    bool playIsQuiet() const { return r_->quietSpass > 0 && hp < r_->playHp; }
    // Eine Minispiel-Runde mit Geschick 0-1 (ruhig: Anteile von Spass und Fitness-Kosten).
    // Begrenzt nicht (wie im JS): clampAll() danach.
    bool play(double skill);

    bool canCake() const { return hp >= r_->kuchenAbHp && satt < r_->feedUnter; }
    // Kuchen (zaehlt nicht als Mahlzeit). Begrenzt nicht: clampAll() danach.
    bool cake();

    // Werte auf 0-100 begrenzen (HP nur nach oben).
    void clampAll();

    // Licht aus: jederzeit, wenn es an ist (die Lampe ist ein Zustand des Zimmers, das Tier entscheidet nichts).
    // Das Zeitfenster [licht_aus_ab, taghell_ab) gehoert zum simulierten Spieler (tools/sim/kid.h).
    bool canLightOff() const { return lampOn_; }
    void lightOff();
    // Licht an: jederzeit, wenn es aus ist. Weckt nicht sofort; ein schlafendes Tier wacht wie
    // beim Tageslicht auf (Fitness ueber "Aufwachen ueber Fitness", Licht laenger als
    // "Aufwachen: Licht an"), auch in der Schonzeit; nicht, wenn es bei Licht an wieder
    // eingeschlafen ist (bis Licht aus und wieder an bzw. Taghell). Zaehlt wie Licht aus nicht
    // als Pflege.
    bool canLightOn() const { return !lampOn_; }
    void lightOn();

    // Abgabe, Zustand Betreuung. Modus 0: Haeufchen weg, auf die Untergrenzen anheben;
    // Modus 1 (betreuung.modus): nichts anheben, nichts wegraeumen, Boeden merken.
    void daycareStart();
    // Abholung erst nach der Mindestdauer (betreuung.min_dauer).
    bool canDaycareEnd() const { return mode_ == kDaycare && minute_ - betrStart_ >= r_->betrMin; }
    void daycareEnd();    // Abholung (ohne Pruefung; vorher canDaycareEnd)
    // Minutes until the maximum duration ends the daycare by itself (betreuung.max_dauer minus the minutes since the hand-over,
    // at least 0); 0 outside the daycare. Read only.
    int32_t daycareMinutesToReturn() const {
        if (mode_ != kDaycare) return 0;
        const int32_t left = r_->betrMax - (minute_ - betrStart_);
        return left > 0 ? left : 0;
    }

    // --- Zustand -----------------------------------------------------------------------
    double hp = 0, satt = 0, fit = 0, spass = 0, hyg = 0;

    uint8_t mode() const { return mode_; }
    int stage() const { return stage_; }
    int32_t minute() const { return minute_; }
    // Minutes the device was off so far: the clock (start time + game minute + offset) runs on in the off time, the game minute does not.
    int32_t clockOffset() const { return clockOffset_; }
    // Game minute of the last care (feed, cake, play, clean, bath, medicine; looking and the lamp do not count), for the level Leicht.
    int32_t lastCare() const { return lastCare_; }
    // The grace period after the off time ends with this game minute: until then no deficit costs HP (-1 = none).
    int32_t graceUntil() const { return graceUntil_; }
    bool lampOn() const { return lampOn_; }
    bool sick() const { return sick_; }
    // Heil-Buff wirkt in den Minuten-Schritten bis einschliesslich dieser Minute (-1 = nie).
    double buffUntil() const { return buffUntil_; }
    bool restlessNight() const { return ln_; }  // unruhige Nacht (diese Minute)
    bool alone() const { return al_; }          // allein gelassen (diese Minute)
    // Mangel c (Cause) in dieser Minute aktiv (Bedingung aus Schritt 4 erfuellt; auch in
    // Betreuung und Schonzeit-Schlaf, wo er kein HP kostet). Bei Satt, Spass und Hygiene
    // starke oder mittlere Zone.
    bool deficit(int c) const { return defAct_[c]; }
    // Mangel c aus den AKTUELLEN Werten: dieselben Bedingungen wie Schritt 4 des Minuten-Schritts, aber ohne den Stand des
    // letzten Schritts (eine Aktion zwischen zwei Minuten, z. B. Fuettern, hebt ihn sofort auf). Direkt nach tick() gleich
    // deficit(c); im Ei und vor der ersten Minute false. Aendert nichts.
    bool deficitNow(int c) const;
    // Mangel c in der starken Zone (nur Verhungern, Langeweile, Schmutz: Wert unter der
    // Schwelle); Muedigkeit und Haeufchen haben keine Zonen und sind hier nie gesetzt.
    bool deficitStrong(int c) const { return defStrong_[c]; }

    int32_t total() const { return total_; }            // Lebensende als Engel (Minuten)
    int32_t stageEnd(int s) const { return ends_[s]; }   // Ende der Stufe s (0 = Ei)
    bool dead() const { return dead_; }
    int32_t endMinute() const { return endMin_; }        // Todesminute bzw. total
    int8_t cause() const { return cause_; }              // Todesursache bzw. -1

private:
    void planPoop();
    void ate();
    void removePoop(int q);
    int32_t poopLyingTime(int q) const { return r_->poopAgeOwn ? poopAge_[q] : minute_ - poops_[q]; }  // minutes heap q counts as lying
    bool easyGuardOn(int32_t i) const;  // level Leicht: the HP guard works in minute i
    // All state fields in one fixed order, for snapshot() (A = writer) and restore() (A = reader), defined in snapshot.cpp.
    template <class A>
    void io(A& a);

    const Rules* r_ = nullptr;
    rng::Mulberry32* rng_ = nullptr;
    MinuteInfo info_{};
    int32_t startMin_ = 0;
    int32_t minute_ = -1;
    int32_t total_ = 0;
    int32_t ends_[kStageCount + 1] = {};
    uint8_t mode_ = kEgg;
    int stage_ = 0;
    bool lampOn_ = true;
    int32_t lampOffAt_ = -1000000000;
    int32_t lightOnMin_ = 1000000000;
    int32_t lastAct_ = 0;
    bool nightWoke_ = false;  // durch eine Aktion aus dem Nachtschlaf geweckt (wieder einschlafen)
    bool sleepLit_ = false;   // bei Licht an wieder eingeschlafen: Licht weckt nicht bis aus/an bzw. Taghell
    int32_t poops_[kMaxPoops] = {};
    int32_t poopAge_[kMaxPoops] = {};  // Liegezeit ohne angehaltene Minuten (nur mit Rules::poopAgeOwn)
    int poopCount_ = 0;
    double poopDue_ = -1;
    bool poopFed_ = false, poopWait_ = false;
    bool sick_ = false;
    double buffUntil_ = -1;
    int32_t betrStart_ = -1;
    double betrFloor_[3] = {};  // Betreuung Modus 1: Boeden von Satt, Fitness, Spass (seit der Abgabe)
    double causeLoss_[kCauseCount] = {};
    bool defAct_[kCauseCount] = {};
    bool defStrong_[kCauseCount] = {};  // starke Zone (Verhungern, Langeweile, Schmutz)
    bool defMid_[kCauseCount] = {};     // mittlere Zone (Verhungern, Langeweile, Schmutz)
    bool dead_ = false;
    bool over_ = true;  // the life span is over without a death (angel); true until start()
    int32_t endMin_ = 0;
    int8_t cause_ = kCauseNone;
    int32_t day_ = -1;
    bool ln_ = false, lnOn_ = false;
    double lnFloor_ = 0;
    bool al_ = false, alOn_ = false;
    double alFloor_ = 0;
    int32_t alUsed_ = 0;
    int32_t lastLook_ = 0;
    int32_t clockOffset_ = 0;   // minutes the device was off: part of the clock, not of the game minute
    int32_t lastCare_ = 0;      // game minute of the last care (level Leicht)
    int32_t graceUntil_ = -1;   // grace period after the off time: no HP loss from deficits up to this game minute
};

}  // namespace game
}  // namespace tama
