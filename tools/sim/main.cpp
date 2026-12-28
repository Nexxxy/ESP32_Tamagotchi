// pflege_sim - Pflege-Simulator auf der Kommandozeile (nur PC).
//
//   bz run //tools/sim:pflege_sim '--' [Optionen]
//
// Rechnet fuer die HTML-App (tools/html-helper/pflege_sim.html) alle Kinder-Profile ueber
// N Leben je Schwierigkeitsstufe und gibt die Kennzahlen als Text bzw. JSON aus. Mit
// --console spricht es stattdessen das Konsolen-Protokoll (src/core/console/PROTOCOL.md)
// auf stdin/stdout, z. B. fuer das Test-Kind (testkind) oder ein Replay.
// Hilfe: --help.

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#include "tools/sim/cli.h"
#include "tools/sim/config.h"
#include "tools/sim/jsfmt.h"
#include "tools/sim/sim.h"
#include "tools/sim/sim_console.h"

using namespace tama;

namespace {

const char* const kUsage =
    "pflege_sim - Pflege-Simulator ESP32-Tamagotchi (C++-Kern, rechnet für die HTML-App)\n"
    "\n"
    "Aufruf: pflege_sim [Optionen]\n"
    "  --config <datei|->   Konfiguration (sim-config.yml-Format bzw. JSON; - = stdin)\n"
    "  --runs <n>           Laeufe je Profil (simulation.laeufe)\n"
    "  --seed <n>           Startwert (simulation.seed)\n"
    "  --level <stufe>      0-4 bzw. leicht (4), normal (0), schwer (1), ultra (2), alle (3) (schwierigkeit.stufe)\n"
    "  --profile <name>     nur dieses Profil (aktiv, normal, faul; mehrfach bzw. mit Komma)\n"
    "  --set <pfad>=<wert>  einzelnen Parameter setzen (z. B. --set hp.erholung=3)\n"
    "  --json <datei|->     Ergebnis als JSON in Datei bzw. auf stdout (- )\n"
    "  --no-trace           ohne Beispiel-Laeufe (kleineres JSON)\n"
    "  --agg                Rohdaten-Aggregat je Profil ins JSON (auch je Altersstufe:\n"
    "                       Aktionen, Bedarfe, Mangel-Minuten auch der starken Zone,\n"
    "                       Haeufchen-Uhr, Zustaende)\n"
    "  --progress           Fortschritt auf stderr\n"
    "  --quiet              keine Text-Zusammenfassung\n"
    "  --console            Konsolen-Protokoll auf stdin/stdout statt Laeufen (Lockstep: die\n"
    "                       Zeit laeuft nur mit time run; Replay: pflege_sim --console < datei);\n"
    "                       Befehle: help bzw. src/core/console/PROTOCOL.md\n"
    "  --help               diese Hilfe\n"
    "\n"
    "Ohne --config gelten die Standardwerte. Kommandozeilen-Werte durchlaufen dieselbe Pruefung\n"
    "wie die Datei (Klemmen, Runden, Meldungen). Text-Zusammenfassung auf stdout, Meldungen auf stderr.\n"
    "Exit-Code: 0 ok, 1 Aufruf- bzw. Lesefehler, 2 Fehler in der Konfiguration.\n";

void appendStrings(std::string& out, const std::vector<std::string>& v) {
    out += '[';
    for (size_t i = 0; i < v.size(); i++) {
        if (i) out += ',';
        js::appendJsonString(out, v[i]);
    }
    out += ']';
}

std::string buildJson(const SimConfig& cfg, const sim::LoadResult& lr, const sim::JobResult* job, bool wantAgg, long long ms) {
    std::string out = "{\"format\":\"pflege_sim\",\"version\":1,\"config\":";
    sim::configToValue(cfg).appendJson(out);
    out += ",\"errors\":";
    appendStrings(out, lr.errors);
    out += ",\"warnings\":";
    appendStrings(out, lr.warnings);
    out += ",\"levels\":[";
    if (job) {
        for (size_t i = 0; i < job->levels.size(); i++) {
            if (i) out += ',';
            out += std::to_string(job->levels[i].level);
        }
    }
    out += "],\"profiles\":[";
    bool first = true;
    if (job && !job->levels.empty()) {
        for (int pk = 0; pk < schema::kProfileCount; pk++) {
            if (!job->levels[0].profiles[pk].done) continue;
            if (!first) out += ',';
            first = false;
            js::appendJsonString(out, schema::kProfileKeys[pk]);
        }
    }
    out += "],\"byLevel\":{";
    if (job) {
        for (size_t i = 0; i < job->levels.size(); i++) {
            const sim::LevelResult& L = job->levels[i];
            if (i) out += ',';
            out += "\"" + std::to_string(L.level) + "\":{";
            bool firstP = true;
            for (int pk = 0; pk < schema::kProfileCount; pk++) {
                const sim::ProfileResult& pr = L.profiles[pk];
                if (!pr.done) continue;
                if (!firstP) out += ',';
                firstP = false;
                js::appendJsonString(out, schema::kProfileKeys[pk]);
                out += ":{\"summary\":";
                pr.summary.appendJson(out);
                out += ",\"traces\":{\"first\":";
                if (pr.hasFirst) sim::appendTraceJson(out, pr.first);
                else out += "null";
                out += ",\"death\":";
                if (pr.hasDeath) sim::appendTraceJson(out, pr.death);
                else out += "null";
                out += ",\"deathRun\":" + std::to_string(pr.deathRun) + "}";
                if (wantAgg) {
                    out += ",\"agg\":";
                    sim::aggToValue(pr.agg).appendJson(out);
                }
                out += '}';
            }
            out += '}';
        }
    }
    out += "},\"comparison\":";
    if (job) sim::comparison(cfg, *job).appendJson(out);
    else out += "null";
    out += ",\"hashes\":{";
    if (job) {
        bool firstH = true;
        for (const sim::LevelResult& L : job->levels) {
            const std::string h = sim::summaryHash(L);
            if (h.empty()) continue;
            if (!firstH) out += ',';
            firstH = false;
            out += "\"" + std::to_string(L.level) + "\":\"" + h + "\"";
        }
    }
    out += "},\"ms\":" + std::to_string(ms) + "}\n";
    return out;
}

bool writeOut(const std::string& path, const std::string& text) {
    if (path == "-") {
#ifdef _WIN32
        _setmode(_fileno(stdout), _O_BINARY);
#endif
        std::fwrite(text.data(), 1, text.size(), stdout);
        std::fflush(stdout);
        return true;
    }
    std::FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    const bool ok = std::fwrite(text.data(), 1, text.size(), f) == text.size();
    return std::fclose(f) == 0 && ok;
}

}  // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif
    sim::CliConfig cli;
    std::string jsonPath;
    bool profileSel[schema::kProfileCount] = {false, false, false};
    bool anyProfile = false, traces = true, wantAgg = false, progress = false, quiet = false, console = false;
    for (int i = 1; i < argc; i++) {
        const std::string a = argv[i];
        auto value = [&](std::string& out) {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "Fehlender Wert fuer %s\n", a.c_str());
                std::exit(1);
            }
            out = argv[++i];
        };
        std::string v;
        if (a == "--help" || a == "-h") {
            std::fputs(kUsage, stdout);
            return 0;
        } else if (a == "--config") {
            value(cli.configPath);
        } else if (a == "--json") {
            value(jsonPath);
        } else if (a == "--runs") {
            value(v);
            cli.sets.emplace_back("simulation.laeufe", v);
        } else if (a == "--seed") {
            value(v);
            cli.sets.emplace_back("simulation.seed", v);
        } else if (a == "--level") {
            value(v);
            cli.sets.emplace_back("schwierigkeit.stufe", v);
        } else if (a == "--set") {
            value(v);
            const size_t eq = v.find('=');
            if (eq == std::string::npos || eq == 0) {
                std::fprintf(stderr, "--set erwartet pfad=wert: %s\n", v.c_str());
                return 1;
            }
            cli.sets.emplace_back(v.substr(0, eq), v.substr(eq + 1));
        } else if (a == "--profile") {
            value(v);
            std::string bad;
            if (!sim::parseProfiles(v, profileSel, bad)) {
                std::fprintf(stderr, "Unbekanntes Profil: %s (aktiv, normal, faul)\n", bad.c_str());
                return 1;
            }
            anyProfile = true;
        } else if (a == "--no-trace") {
            traces = false;
        } else if (a == "--agg") {
            wantAgg = true;
        } else if (a == "--progress") {
            progress = true;
        } else if (a == "--quiet") {
            quiet = true;
        } else if (a == "--console") {
            console = true;
        } else {
            std::fprintf(stderr, "Unbekannte Option: %s (--help)\n", a.c_str());
            return 1;
        }
    }

    // Eingabe lesen (YAML bzw. JSON), Kommandozeilen-Werte einsetzen, normalisieren
    sim::LoadResult lr;
    std::string ioError;
    if (!sim::loadCliConfig(cli, lr, ioError)) {
        std::fprintf(stderr, "%s\n", ioError.c_str());
        return 1;
    }
    SimConfig& cfg = lr.cfg;

    for (const std::string& e : lr.errors) std::fprintf(stderr, "Fehler: %s\n", e.c_str());
    for (const std::string& w : lr.warnings) std::fprintf(stderr, "Hinweis: %s\n", w.c_str());
    if (!lr.errors.empty()) {
        if (!jsonPath.empty()) writeOut(jsonPath, buildJson(cfg, lr, nullptr, false, 0));
        return 2;
    }

    if (console) {
#ifdef _WIN32
        _setmode(_fileno(stdin), _O_BINARY);
        _setmode(_fileno(stdout), _O_BINARY);
#endif
        std::setvbuf(stdout, nullptr, _IOFBF, 1 << 16);
        return sim::runConsole(cfg, stdin, stdout);
    }

    sim::JobOptions opt;
    for (int pk = 0; pk < schema::kProfileCount; pk++) opt.profiles[pk] = !anyProfile || profileSel[pk];
    opt.traces = traces && !jsonPath.empty();
    long lastPct = -1;
    if (progress) {
        opt.progress = [&lastPct](long done, long total) {
            const long pct = total ? done * 100 / total : 100;
            if (pct != lastPct) {
                lastPct = pct;
                std::fprintf(stderr, "\r%3ld %%", pct);
                if (done == total) std::fputc('\n', stderr);
            }
        };
    }
    const auto t0 = std::chrono::steady_clock::now();
    const sim::JobResult job = sim::runJob(cfg, opt);
    const long long ms =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
    long runs = 0;
    for (const sim::LevelResult& L : job.levels) {
        for (const sim::ProfileResult& pr : L.profiles) runs += pr.done ? static_cast<long>(pr.agg.runs) : 0;
    }

    if (!jsonPath.empty()) {
        if (!writeOut(jsonPath, buildJson(cfg, lr, &job, wantAgg, ms))) {
            std::fprintf(stderr, "Datei nicht schreibbar: %s\n", jsonPath.c_str());
            return 1;
        }
    }
    if (!quiet && jsonPath != "-") sim::printSummary(stdout, cfg, job, ms, runs);
    return 0;
}
