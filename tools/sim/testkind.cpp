// testkind - Test-Kind ueber das Konsolen-Protokoll (nur PC, SIL).
//
//   bz run //tools/sim:testkind '--' --profile normal --runs 100 --compare
//
// Spielt Leben mit dem Kind-Modell des Simulators (Profile aktiv, normal, faul; kid.h) gegen
// ein Ziel, das das Konsolen-Protokoll spricht (src/core/console/PROTOCOL.md): Standard ist
// pflege_sim.exe --console als eigener Prozess (Pipes), --loopback rechnet die Kern-Konsole
// im selben Prozess. Lockstep: Das Ziel rechnet nur mit time run bis zum naechsten Halt des
// Kindes. Gleicher Startwert und gleiches Profil ergeben dieselben Kennzahlen wie der direkte
// Lauf (--compare prueft das). Hilfe: --help.

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "src/core/rng/rng.h"
#include "tools/sim/cli.h"
#include "tools/sim/config.h"
#include "tools/sim/jsfmt.h"
#include "tools/sim/kid.h"
#include "tools/sim/proto.h"
#include "tools/sim/sim.h"
#include "tools/sim/sim_console.h"

using namespace tama;

namespace {

const char* const kUsage =
    "testkind - Test-Kind ueber das Konsolen-Protokoll (SIL gegen pflege_sim --console)\n"
    "\n"
    "Aufruf: testkind [Optionen]\n"
    "  --target <exe>       Ziel-Programm (Standard: pflege_sim.exe neben testkind.exe);\n"
    "                       gestartet als <exe> --console\n"
    "  --loopback           Ziel im selben Prozess (Kern-Konsole ohne Pipes)\n"
    "  --config <datei>     Konfiguration wie pflege_sim (Werte des Tieres gehen per set ans Ziel)\n"
    "  --runs <n>           Leben je Profil (simulation.laeufe)\n"
    "  --seed <n>           Startwert (simulation.seed); Leben r spielt mit seedFor(seed, r)\n"
    "  --level <stufe>      0-3 bzw. normal, schwer, ultra, alle\n"
    "  --profile <name>     nur dieses Profil (aktiv, normal, faul; mit Komma mehrere)\n"
    "  --set <pfad>=<wert>  einzelnen Parameter setzen\n"
    "  --log <datei>        gesendete Befehle mitschreiben (Replay: pflege_sim --console < datei)\n"
    "  --compare            dieselben Leben zusaetzlich direkt rechnen und vergleichen\n"
    "  --quiet              keine Zeile je Leben\n"
    "  --help               diese Hilfe\n"
    "\n"
    "Ausgabe: je Leben Alter, Tod (Ursache) bzw. Engel und Pflegeaufwand; am Ende dieselbe\n"
    "Zusammenfassung wie pflege_sim, je Profil der Hash der Kennzahlen.\n"
    "Exit-Code: 0 ok, 1 Aufruf- bzw. Lesefehler, 2 Fehler in der Konfiguration,\n"
    "3 Protokollfehler, 4 Abweichung vom direkten Lauf (--compare).\n";

const char* const kCauses[] = {"Verhungern", "Muedigkeit", "Langeweile", "Haeufchen", "Schmutz"};

std::string exeDir() {
    char buf[MAX_PATH * 2];
    const DWORD n = GetModuleFileNameA(nullptr, buf, sizeof buf);
    std::string p(buf, n);
    const size_t s = p.find_last_of("\\/");
    return s == std::string::npos ? std::string(".") : p.substr(0, s);
}

bool fileExists(const std::string& p) {
    const DWORD a = GetFileAttributesA(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

std::string defaultTarget() {
    const std::string d = exeDir();
    for (const char* n : {"pflege_sim.exe", "pflege_sim_bin.exe"}) {
        if (fileExists(d + "\\" + n)) return d + "\\" + n;
    }
    return "";
}

std::string profileHash(const Value& summary) { return js::hashText(summary.toJson()); }

}  // namespace

int main(int argc, char** argv) {
    SetConsoleOutputCP(CP_UTF8);
    sim::CliConfig cli;
    std::string target, logPath;
    bool profileSel[schema::kProfileCount] = {false, false, false};
    bool anyProfile = false, loopback = false, compare = false, quiet = false;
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
        } else if (a == "--target") {
            value(target);
        } else if (a == "--loopback") {
            loopback = true;
        } else if (a == "--config") {
            value(cli.configPath);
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
        } else if (a == "--log") {
            value(logPath);
        } else if (a == "--compare") {
            compare = true;
        } else if (a == "--quiet") {
            quiet = true;
        } else {
            std::fprintf(stderr, "Unbekannte Option: %s (--help)\n", a.c_str());
            return 1;
        }
    }

    sim::LoadResult lr;
    std::string ioError;
    if (!sim::loadCliConfig(cli, lr, ioError)) {
        std::fprintf(stderr, "%s\n", ioError.c_str());
        return 1;
    }
    for (const std::string& e : lr.errors) std::fprintf(stderr, "Fehler: %s\n", e.c_str());
    for (const std::string& w : lr.warnings) std::fprintf(stderr, "Hinweis: %s\n", w.c_str());
    if (!lr.errors.empty()) return 2;
    SimConfig& cfg = lr.cfg;

    std::FILE* log = nullptr;
    if (!logPath.empty()) {
        log = std::fopen(logPath.c_str(), "wb");
        if (!log) {
            std::fprintf(stderr, "Datei nicht schreibbar: %s\n", logPath.c_str());
            return 1;
        }
    }

    // Ziel: eigener Prozess bzw. Kern-Konsole im selben Prozess (mit eigener Konfiguration,
    // die setupTarget wie beim Prozess per set fuellt)
    SimConfig targetCfg;
    sim::ConfigHost targetHost(targetCfg);
    std::unique_ptr<sim::Transport> transport;
    try {
        if (loopback) {
            transport.reset(new sim::LoopbackTransport(targetCfg.bal, &targetHost));
        } else {
            if (target.empty()) target = defaultTarget();
            if (target.empty()) {
                std::fprintf(stderr, "pflege_sim.exe nicht gefunden (neben %s); --target angeben\n", exeDir().c_str());
                return 1;
            }
            transport = sim::startProcess(target, {"--console"});
        }
    } catch (const sim::ProtoError& e) {
        std::fprintf(stderr, "Ziel nicht gestartet: %s\n", e.what());
        return 3;
    }

    sim::Client client(*transport);
    client.setLog(log);
    const double N = cfg.sim.simulation.laeufe, base = cfg.sim.simulation.seed;
    const double sel = cfg.bal.schwierigkeit.stufe;
    sim::JobResult job, direct;
    job.all = direct.all = sel == schema::kLevelCount;
    std::vector<int> levels;
    if (job.all) {
        for (int l = 0; l < schema::kLevelCount; l++) levels.push_back(l);
    } else {
        levels.push_back(static_cast<int>(sel));
    }
    bool mismatch = false;
    long long msTotal = 0;
    long runs = 0;
    try {
        const auto tSetup = std::chrono::steady_clock::now();
        sim::setupTarget(client, cfg);
        msTotal += std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - tSetup).count();
        std::printf("Ziel: %s\n", loopback ? "Kern-Konsole im selben Prozess (--loopback)" : (target + " --console").c_str());
        for (int level : levels) {
            job.levels.emplace_back();
            direct.levels.emplace_back();
            sim::LevelResult& L = job.levels.back();
            sim::LevelResult& D = direct.levels.back();
            L.level = D.level = level;
            SimConfig lcfg = cfg;
            if (job.all) lcfg.bal.schwierigkeit.stufe = level;
            game::Rules R;
            game::compile(lcfg.bal, R);
            for (int pk = 0; pk < schema::kProfileCount; pk++) {
                if (anyProfile && !profileSel[pk]) continue;
                sim::KidRules K;
                sim::compileKid(lcfg, R, pk, K);
                sim::ProfileResult& pr = L.profiles[pk];
                sim::ProtoPet pet(client);
                pet.setLevel(level);
                const long c0 = client.commands(), rt0 = client.roundTrips();
                const auto t0 = std::chrono::steady_clock::now();
                for (int r = 0; r < N; r++) {
                    const uint32_t seed = rng::seedFor(base, r);
                    client.comment("Stufe " + std::string(schema::kLevelLabels[level]) + ", Profil " +
                                   schema::kProfileKeys[pk] + ", Leben " + std::to_string(r) + ", seed " + std::to_string(seed));
                    sim::KidLife<sim::ProtoPet> life(pet, K, seed, pr.agg, nullptr);
                    const sim::RunResult res = life.run();
                    runs++;
                    if (!quiet) {
                        std::string end = res.angel ? std::string("Engel") : std::string("Tod (") + kCauses[res.cause] + ")";
                        std::printf("  %-6s Leben %3d  seed %10u  %-20s Alter %5.1f d  Stufe %d  Pflege %6.0f min\n",
                                    schema::kProfileKeys[pk], r, seed, end.c_str(), res.minutes / 1440.0, res.stage, res.careMin);
                    }
                }
                const long long ms =
                    std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
                msTotal += ms;
                pr.summary = sim::summarize(pr.agg);
                pr.done = true;
                std::printf("%s: %ld Leben in %lld ms (%.1f ms/Leben), %ld Befehle, %ld Rundlaeufe; Hash %s\n",
                            schema::kProfileKeys[pk], static_cast<long>(N), ms, ms / N, client.commands() - c0,
                            client.roundTrips() - rt0, profileHash(pr.summary).c_str());
                if (compare) {
                    sim::ProfileResult& dr = D.profiles[pk];
                    for (int r = 0; r < N; r++) sim::runLife(R, K, rng::seedFor(base, r), dr.agg, nullptr);
                    dr.summary = sim::summarize(dr.agg);
                    dr.done = true;
                    const bool sameSummary = dr.summary.toJson() == pr.summary.toJson();
                    const bool sameAgg = sim::aggToValue(dr.agg).toJson() == sim::aggToValue(pr.agg).toJson();
                    std::printf("  Vergleich mit dem direkten Lauf: Kennzahlen %s, Aggregat %s (direkt: Hash %s)\n",
                                sameSummary ? "gleich" : "ABWEICHUNG", sameAgg ? "gleich" : "ABWEICHUNG",
                                profileHash(dr.summary).c_str());
                    mismatch = mismatch || !sameSummary || !sameAgg;
                }
            }
        }
    } catch (const sim::ProtoError& e) {
        std::fprintf(stderr, "Protokollfehler: %s\n", e.what());
        if (log) std::fclose(log);
        return 3;
    }
    if (log) std::fclose(log);
    std::printf("\nUeber das Protokoll:\n");
    sim::printSummary(stdout, cfg, job, msTotal, runs);
    if (compare) {
        std::printf("Direkt:\n");
        sim::printSummary(stdout, cfg, direct, 0, runs);
        std::printf("%s\n", mismatch ? "ABWEICHUNG vom direkten Lauf" : "Ergebnis gleich dem direkten Lauf");
    }
    return mismatch ? 4 : 0;
}
