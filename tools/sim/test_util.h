// Hilfen der Tests des C++-Simulators (nur PC, //tools/sim:test).
//
// Ein Testfall ist eine Funktion, die check() aufruft; runCase() fuehrt sie aus und meldet
// "ok   <Name>" bzw. "FAIL <Name>" mit den ersten fehlgeschlagenen Pruefungen. note() gibt
// eine Zusatzzeile aus (Aussagekraft eines Falls, z. B. Anzahl gepruefter Naechte).
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "tools/sim/config.h"
#include "tools/sim/sim.h"
#include "tools/sim/value.h"

namespace tama {
namespace test {

// Eine Pruefung; bei Fehler zaehlt sie zum laufenden Fall.
void check(bool ok, const std::string& what);
// Testfall ausfuehren und Ergebnis ausgeben.
void runCase(const std::string& name, const std::function<void()>& fn);
// Zusatzzeile zum laufenden Fall.
void note(const std::string& text);
// Gesamtzahl der Pruefungen (ok, fehlgeschlagen) und der Faelle.
void totals(long& passed, long& failed, int& cases, int& failedCases);

// Text-Hilfen
bool contains(const std::string& s, const std::string& sub);
bool startsWith(const std::string& s, const std::string& prefix);
bool anyContains(const std::vector<std::string>& v, const std::string& sub);
std::string join(const std::vector<std::string>& v, const std::string& sep = " | ");
std::string num(double x);

// Konfiguration als JSON (Vergleich zweier Konfigurationen wie eq(config, ...) im JS).
std::string cfgJson(const SimConfig& c);
// Text-Parameter lesen (z. B. profile.aktiv.name).
std::string getText(const SimConfig& c, const std::string& path);

// Standardwerte vor dem Balancing (Paket A) setzen: Schwellen Verhungern/Langeweile 10, keine
// mittlere Zone, Erholung blockiert, Heil-Buff immer, Spielen ab 80 HP ohne ruhiges Spiel,
// Allein-Schutz 360 min/Tag, Haeufchen nachts wie am Tag, Spass in der Schonzeit wie Abbau,
// Aufwachen nach 1 min Licht, Betreuung Untergrenzen 40/40/10 und hoechstens 8 h, kein
// Morgen-Ritual, kein Kontroll-Blick, Schwierigkeit 100/100/100, 110/165/200, 115/200/200, Jugend
// Hunger und Spieltrieb je 200 % (vor Runde K); Regeln
// aus Runde J aus (Langeweile zaehlt immer, keine Medizin-Ablehnung, unruhige Nacht nur wach,
// Medizin weckt nicht, Wiedereinschlafen wie Einschlafen bzw. bei Licht an nie). The random
// illness costs 60 % of the HP (default before the medicine rework). Das
// Licht-Fenster (Licht aus bis Taghell) und die Heil-Buff-Dauer (Bugfix N1) sind keine Regler und
// bleiben neu.
void setPreBalancing(SimConfig& c);

// Testfaelle je Bereich
void configCases();  // test_config.cpp: Laden, Normalisieren, YAML-Leser
void ruleCases();    // test_rules.cpp: Regeln, Laeufe, Statistik, Beispiel-Laeufe
void reglerCases();  // test_regler.cpp: Regeln aus Runde G als Regler (S9)
void consoleCases(); // test_console.cpp: Konsolen-Protokoll, Test-Kind ueber das Protokoll, Replay
void saveCases();    // test_save.cpp: Spielstand (Console::save / restore)
void offCases();     // test_off.cpp: Aus-Zeit (Pet::restOff, Console::catchUp, time off)
void easyCases();    // test_easy.cpp: Stufe Leicht

}  // namespace test
}  // namespace tama
