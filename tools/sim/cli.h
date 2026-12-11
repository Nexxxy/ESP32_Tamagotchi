// Gemeinsame Kommandozeilen-Teile von pflege_sim und testkind (nur PC): Konfiguration aus
// Datei plus --set-Werten laden, Profil-Auswahl, Text-Zusammenfassung.
#pragma once

#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#include "tools/sim/config.h"
#include "tools/sim/sim.h"

namespace tama {
namespace sim {

// Datei bzw. stdin ("-") vollstaendig lesen (binaer).
bool readAll(const std::string& path, std::string& out);

struct CliConfig {
    std::string configPath;                                  // --config (leer = Standardwerte)
    std::vector<std::pair<std::string, std::string>> sets;   // --set, --runs, --seed, --level
};

// Konfiguration lesen (YAML bzw. JSON), Kommandozeilen-Werte einsetzen, normalisieren.
// false = Datei nicht lesbar (ioError); Fehler und Hinweise der Konfiguration in out.
bool loadCliConfig(const CliConfig& in, LoadResult& out, std::string& ioError);

// Profil-Liste "aktiv,normal" in sel eintragen; false = unbekanntes Profil (Name in bad).
bool parseProfiles(const std::string& list, bool sel[schema::kProfileCount], std::string& bad);

// Anzeigename des Profils pk (profile.<key>.name).
const std::string& profileName(const SimConfig& c, int pk);

// Text-Zusammenfassung wie pflege_sim: Laeufe und Zeit, je Stufe eine Zeile je Profil und der
// Hash ueber alle drei Profile (nur wenn alle drei gerechnet sind).
void printSummary(std::FILE* f, const SimConfig& cfg, const JobResult& job, long long ms, long runs);

}  // namespace sim
}  // namespace tama
