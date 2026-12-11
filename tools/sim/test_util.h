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

// Testfaelle je Bereich
void configCases();  // test_config.cpp: Laden, Normalisieren, YAML-Leser
void ruleCases();    // test_rules.cpp: Regeln, Laeufe, Statistik, Beispiel-Laeufe
void consoleCases(); // test_console.cpp: Konsolen-Protokoll, Test-Kind ueber das Protokoll, Replay

}  // namespace test
}  // namespace tama
