// Konfiguration des Simulators (nur PC): Laden aus YAML bzw. JSON und Normalisieren wie
// normalize()/configFromYaml() im JS-Simulator (gleiche Meldungen, gleiche Klemm- und
// Rundungsregeln, Ordnungsketten, Zeitfenster, alte Schluessel, unbekannte Schluessel).
#pragma once

#include <string>
#include <vector>

#include "tools/sim/sim_params_gen.h"
#include "tools/sim/value.h"

namespace tama {
namespace sim {

// Parameter zum Pfad (nullptr, wenn unbekannt).
const schema::Param* findParam(const std::string& path);

// Zahl bzw. Text eines Parameters.
double getNum(const SimConfig& cfg, const std::string& path);
void setNum(SimConfig& cfg, const std::string& path, double v);

// Uhrzeit wie hhmm() im JS ("06:30").
std::string hhmm(double m);

struct NormResult {
    std::vector<std::string> warnings;
    std::vector<std::string> missing;
};

// normalize(input): Standardwerte, Klemmen/Runden, Ketten, Fenster, alte und unbekannte Schluessel.
NormResult normalize(const Value& input, SimConfig& out);

struct LoadResult {
    SimConfig cfg;
    std::vector<std::string> errors;
    std::vector<std::string> warnings;
    bool empty = true;  // keine Schluessel in der Datei
};

// configFromYaml(text) wie im JS ("Zeile N: ..." vor Parser-Meldungen).
LoadResult configFromYaml(const std::string& text);
// Gleiches aus einem JSON-Text (Fehler beim Lesen als Fehlermeldung).
LoadResult configFromJson(const std::string& text);
// Eingabe-Baum (z. B. YAML-Daten plus Kommandozeilen-Werte) normalisieren.
LoadResult configFromValue(const Value& input);

// Konfiguration als Werte-Baum wie das JS-Objekt (version zuerst, dann Schema-Reihenfolge;
// Uhrzeiten als Minuten).
Value configToValue(const SimConfig& cfg);

}  // namespace sim
}  // namespace tama
