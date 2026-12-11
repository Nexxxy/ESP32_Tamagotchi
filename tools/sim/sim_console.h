// pflege_sim --console (nur PC): Konsolen-Protokoll des Kerns (src/core/console) auf
// stdin/stdout. Der Gastgeber ConfigHost stellt die Balancing-Parameter der Konfiguration
// nach Pfad bereit (set/get mit den Grenzen aus dem Parameter-Schema).
#pragma once

#include <cstddef>
#include <cstdio>

#include "src/core/console/console.h"
#include "tools/sim/sim_params_gen.h"

namespace tama {
namespace sim {

class ConfigHost : public console::Host {
public:
    explicit ConfigHost(SimConfig& cfg) : cfg_(cfg) {}
    virtual ~ConfigHost() = default;

    SetResult setParam(const char* name, const char* value, char* msg, size_t msgLen) override;
    bool getParam(const char* name, bool exact, char* out, size_t outLen) override;

    // Zeiger auf den Balancing-Parameter path in cfg (nullptr: unbekannt bzw. kein
    // Balancing-Parameter, z. B. simulation.*, profile.*).
    static double* balanceParam(SimConfig& cfg, const char* path);

private:
    SimConfig& cfg_;
};

// Ausgabe der Konsole in eine Datei (stdout).
class FileOutput : public console::Output {
public:
    explicit FileOutput(std::FILE* f) : f_(f) {}
    virtual ~FileOutput() = default;
    void write(const char* data, size_t len) override { std::fwrite(data, 1, len, f_); }

private:
    std::FILE* f_;
};

// Befehle zeilenweise von in lesen, Antworten nach out (nach jedem Befehl geleert), bis
// Dateiende. Vorgaben fuer start: Startwert seedFor(simulation.seed, 0) (= erster Lauf des
// Simulators), Startuhrzeit simulation.start_uhrzeit, Schwierigkeit schwierigkeit.stufe.
// Rueckgabe: Exit-Code 0.
int runConsole(SimConfig& cfg, std::FILE* in, std::FILE* out);

}  // namespace sim
}  // namespace tama
