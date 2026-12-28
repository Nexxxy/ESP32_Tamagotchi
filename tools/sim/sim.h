// Pflege-Simulator (nur PC): Kind-Modell, Auswertung und Job ueber Stufen, Profile und Laeufe.
//
// Das Tier rechnet die Spiellogik (src/core/game, Schritte 1-6); hier liegen das Kind
// (Schritt 8: Betreuung, Abend-Ritual, Blicke mit Aktionen), die Bedarfs-Ereignisse
// (Schritt 7), die Kennzahlen (Aggregat, summarize) und der Beispiel-Lauf (Trace).
// Uebertragung aus dem JS-Simulator (pflege_sim.html, sim-core: compile, runCompiled,
// summarize, createJob), bitgleich in Ergebnissen und Zufallsziehungen.
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "src/core/game/game.h"
#include "tools/sim/sim_params_gen.h"
#include "tools/sim/value.h"

namespace tama {
namespace sim {

// Kind-Teil der kompilierten Regeln (JS: compile(), Kind- und Auswertungsteil von K).
struct KidRules {
    double startMin = 0, startDow = 0;
    uint8_t sec[game::kMinPerDay] = {};  // Tagesabschnitt je Minute (0 Nacht .. 5 Abend)
    game::MinuteSet pastBed;             // nach dem Abend-Ritual bis "Morgen ab"
    game::MinuteSet lightWin;            // the kid switches the light off only here: "Licht aus ab" .. "Taghell ab"
    double bedtime = 0;
    double pLook[12] = {};               // Blick-Wahrscheinlichkeit je Minute: [Wochenende * 6 + Abschnitt]
    double pFeed = 0, pPlay = 0, pBaden = 0, pZiel = 0, rounds = 0, skillMean = 0, skillSd = 0;
    double verg = 0, medVerg = 0, lichtVerg = 0, betrP = 0, kuchenP = 0, respekt = 0;
    double lichtMorgen = 0;  // Morgen-Ritual: Licht an beim ersten Blick des Tages (0-1)
    double nachtLicht = 0;   // Kontroll-Blick: nachts Licht an, schauen, Licht aus (0-1 je Blick)
    bool betrKeep = false;   // Betreuung Modus 1: Abgabe raeumt keine Haeufchen weg
    double nSatt = 0, nSpass = 0, nHyg = 0;
    double cFeed = 0, cSauber = 0, cBaden = 0, cMed = 0, cPlay = 0, cLicht = 0, cBetr = 0, cDrauf = 0;
    double schuleAb = 0, morgenAb = 0, schonAb = 0;
};

void compileKid(const SimConfig& cfg, const game::Rules& rules, int profile, KidRules& out);

// Spalten von Agg::actStage (Anzahl Aktionen je Altersstufe). 0-8 wie die Aktions-Codes im
// Trace (0 Fuettern = Fisch/Knochen, 6 = nur Abgabe in die Betreuung, 8 Kuchen), dazu
// 9 Abholung aus der Betreuung. Spielen zaehlt je Runde, Sauber machen je Haeufchen.
enum ActCount : int {
    kActFeed = 0, kActPlay = 1, kActBath = 2, kActClean = 3, kActMed = 4, kActLight = 5,
    kActDaycareIn = 6, kActLook = 7, kActCake = 8, kActDaycareOut = 9,
};
constexpr int kActCountN = 10;
// Spalten von Agg::poopStage (Ausgang der Haeufchen-Uhr je Altersstufe).
enum PoopOutcome : int {
    kPoopAppeared = 0,  // Haeufchen erschienen
    kPoopWaits = 1,     // Ablauf ohne Mahlzeit seit dem letzten: wartet auf die naechste Mahlzeit
    kPoopExpired = 2,   // Ablauf (bzw. wartendes Haeufchen faellig) in der Betreuung: verfallen
    kPoopSkipped = 3,   // Ablauf mit Mahlzeit, aber hygiene.haeufchen_max liegen schon: uebersprungen
};
constexpr int kPoopOutcomeN = 4;

// Summierbares Aggregat (JS: newAgg); Zaehler als double wie im JS.
//
// Felder je Altersstufe (erster Index 0-5: 0 Ei, 1 Baby .. 5 Alt; summiert ueber alle Laeufe;
// im JSON von --agg als Liste von 6 Listen), ergaenzt fuer die Analyse-Skripte:
//   actStage[s][ActCount]       Anzahl Aktionen je Art (Spalten siehe ActCount)
//   eventsKindStage[s][5]       Bedarfs-Ereignisse je Art (Reihenfolge wie eventsKind: Hunger,
//                               Langeweile, Hygiene, Haeufchen, Krank)
//   defMinStage[s][5]           Minuten mit aktivem Mangel je Ursache (Reihenfolge wie
//                               deathCause: Verhungern, Muedigkeit, Langeweile, Haeufchen,
//                               Schmutz); gezaehlt, solange die Bedingung gilt, auch in Betreuung
//                               und Schonzeit-Schlaf ohne HP-Verlust; bei Satt, Spass, Hygiene
//                               starke und mittlere Zone (hp.mittel_unter)
//   defStrongMinStage[s][5]     davon Minuten in der starken Zone (Wert unter Verhungern/
//                               Langeweile/Dreckig unter); Spalten wie defMinStage, Muedigkeit
//                               und Haeufchen haben keine Zonen (Spalten 1 und 3 immer 0)
//   poopStage[s][PoopOutcome]   Ausgang der Haeufchen-Uhr (Spalten siehe PoopOutcome)
//   illnessStage[s]             Zufallskrankheiten
//   wokeStage[s]                schlafendes Tier durch eine Aktion geweckt
//   modeStage[s][5]             Minuten je Zustand am Minutenende (0 wach, 1 Nachtschlaf,
//                               2 Nickerchen, 3 Betreuung, 4 Ei); Summe s >= 1 = aliveStage[s]
//   napStartStage[s]            begonnene Nickerchen
//   nightStartStage[s]          begonnene Nachtschlaf-Phasen (auch aus dem Nickerchen)
struct Agg {
    double runs = 0, deaths = 0, angels = 0, lifeMin = 0, maxMin = 0, illness = 0, lightNights = 0, deathLightNight = 0;
    std::vector<double> deathTimes;
    double deathStage[6] = {}, deathCause[5] = {};
    double alive[12] = {}, aliveHour[48] = {}, aliveStage[6] = {};
    double events[12] = {}, eventsHour[48] = {}, eventsKind[5] = {}, eventsStage[6] = {};
    double looks[12] = {}, looksStage[6] = {}, kidAct[8] = {}, kidSec[12] = {}, kidStage[6] = {};
    double openMin[12] = {}, waitSum[12] = {}, waitCnt[12] = {};
    double aloneMin = 0;
    std::vector<double> morning[5];
    std::vector<double> morningDelay;
    double morningNoLook = 0;
    double dayMinStage[6] = {}, dayActStage[6] = {}, dayEvStage[6] = {};
    // je Altersstufe (siehe oben)
    double actStage[6][kActCountN] = {}, eventsKindStage[6][5] = {}, defMinStage[6][5] = {}, defStrongMinStage[6][5] = {};
    double poopStage[6][kPoopOutcomeN] = {}, illnessStage[6] = {}, wokeStage[6] = {};
    double modeStage[6][5] = {}, napStartStage[6] = {}, nightStartStage[6] = {};
};

// Beispiel-Lauf (JS: tr). Werte-Reihen als float wie Float32Array im JS.
struct Trace {
    int32_t len = 0;
    double startMin = 0, startDow = 0;
    std::vector<int32_t> ends;
    std::vector<float> satt, fit, spass, hyg, hp;
    std::vector<uint8_t> state;
    std::vector<int32_t> acts, poops, poopPlans, nights;
    std::vector<double> morning;
    bool angel = true;
    int cause = -1;
    int stage = 5;
};

struct RunResult {
    bool angel = true;
    int32_t minutes = 0;  // Todesminute bzw. Lebensende als Engel
    int stage = 0;
    int cause = -1;
    double careMin = 0;   // Pflegeaufwand des Kindes in diesem Leben (Minuten, Summe der Blicke)
};

// Ein Leben (JS: runCompiled), Tier im selben Prozess. Kind-Modell: kid.h (KidLife).
RunResult runLife(const game::Rules& rules, const KidRules& kid, uint32_t seed, Agg& agg, Trace* trace);

// Kennzahlen (JS: summarize).
Value summarize(const Agg& a);
Value aggToValue(const Agg& a);
// Trace als JSON (Float-Reihen in kuerzester float-Darstellung, auf len gekuerzt).
void appendTraceJson(std::string& out, const Trace& t);

struct ProfileResult {
    bool done = false;
    Agg agg;
    Value summary;
    bool hasFirst = false, hasDeath = false;
    Trace first, death;
    int deathRun = -1;
};

struct LevelResult {
    int level = 0;
    ProfileResult profiles[schema::kProfileCount];
};

struct JobOptions {
    bool profiles[schema::kProfileCount] = {true, true, true};
    bool traces = true;
    // Fortschritt: erledigte und gesamte Laeufe
    std::function<void(long done, long total)> progress;
};

struct JobResult {
    std::vector<LevelResult> levels;
    bool all = false;        // Stufe "Alle"
};

// The level numbers of schwierigkeit.stufe: the chosen one, with "Alle" every level in the order of schema::kLevels.
std::vector<int> levelsToRun(const SimConfig& cfg);

// Alle gewaehlten Stufen x Profile x Laeufe (JS: createJob(...).step(null)).
JobResult runJob(const SimConfig& cfg, const JobOptions& opt);

// Vergleich der Stufen bei "Alle" (JS: job.comparison()); Null bei einer Stufe.
Value comparison(const SimConfig& cfg, const JobResult& job);
// Hash ueber die Kennzahlen aller drei Profile einer Stufe (wie summaryHash im JS-Test).
std::string summaryHash(const LevelResult& lr);

}  // namespace sim
}  // namespace tama
