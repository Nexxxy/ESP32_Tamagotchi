// level_sim - analysis helper (not part of the product build): the direct simulator run (kid model + game::Pet,
// exactly like pflege_sim) for ANY game level, including "Leicht" (game::kLevelEasy), which pflege_sim --level
// does not accept. Links the unchanged sources of tools/sim and src/core; built by helper/analysis/level_sim.py.
//
//   level_sim --level <0|1|2|4> [--runs n] [--seed n] [--config file] [--set path=value ...]
//             [--raw-abbau percent] [--raw-hp-verlust percent] [--school profile]
//
// Writes one JSON object to stdout: {"level":n,"start_uhrzeit":m,"factors":{..},"profiles":{"aktiv":{"summary":..,"agg":..},..}}
// with summary/agg in the format of pflege_sim --json --agg plus the summary hash testkind prints
// and "hp" (HP and sickness minutes after hatching, over all lives).
//
// --raw-abbau / --raw-hp-verlust set the factor of the level (Leicht uses the factors of Normal) AFTER the
// configuration was normalized, so values outside the schema range (below 50) can be calculated.
// --school <profile> adds "school" for that profile: the values of the pet on Monday to Friday in the last minute
// before school starts and before the midday section starts (tagesabschnitte.schule_ab / mittag_ab), per life stage,
// from every life (no sampling).

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "src/core/rng/rng.h"
#include "tools/sim/cli.h"
#include "tools/sim/config.h"
#include "tools/sim/jsfmt.h"
#include "tools/sim/sim.h"

using namespace tama;

namespace {

// Values of the pet at one time of day, per life stage (index 0 = Baby .. 4 = Alt), one entry per life and school day.
struct SchoolSample {
    std::vector<float> hp[5], satt[5], spass[5], hyg[5];
    long sick[5] = {0, 0, 0, 0, 0};
};

std::string numbers(const std::vector<float>& v) {
    std::string s = "[";
    char buf[32];
    for (size_t i = 0; i < v.size(); i++) {
        std::snprintf(buf, sizeof buf, "%s%.2f", i ? "," : "", static_cast<double>(v[i]));
        s += buf;
    }
    return s + "]";
}

std::string toJson(const SchoolSample& a) {
    std::string s = "[";
    for (int st = 0; st < 5; st++) {
        s += std::string(st ? "," : "") + "{\"sick\":" + std::to_string(a.sick[st]) + ",\"hp\":" + numbers(a.hp[st]) +
             ",\"satt\":" + numbers(a.satt[st]) + ",\"spass\":" + numbers(a.spass[st]) + ",\"hyg\":" + numbers(a.hyg[st]) + "}";
    }
    return s + "]";
}

void sampleSchool(const sim::Trace& t, const int minutes[2], SchoolSample out[2]) {
    const size_t len = std::min(static_cast<size_t>(t.len), t.hp.size());
    for (size_t i = static_cast<size_t>(t.ends[0]); i < len; i++) {
        const long abs = static_cast<long>(t.startMin) + static_cast<long>(i);
        const int mod = static_cast<int>(abs % 1440);
        if (mod != minutes[0] && mod != minutes[1]) continue;
        if ((static_cast<long>(t.startDow) + abs / 1440) % 7 >= 5) continue;  // Saturday, Sunday
        int stage = 0;
        while (stage < 4 && static_cast<long>(i) >= t.ends[stage + 1]) stage++;
        SchoolSample& a = out[mod == minutes[0] ? 0 : 1];
        a.hp[stage].push_back(t.hp[i]);
        a.satt[stage].push_back(t.satt[i]);
        a.spass[stage].push_back(t.spass[i]);
        a.hyg[stage].push_back(t.hyg[i]);
        if (t.state[i] & 16) a.sick[stage]++;
    }
}

}  // namespace

int main(int argc, char** argv) {
    sim::CliConfig cli;
    int level = 0;
    double rawAbbau = -1, rawHpVerlust = -1;
    std::string school;
    for (int i = 1; i < argc; i++) {
        const std::string a = argv[i];
        if (i + 1 >= argc) {
            std::fprintf(stderr, "missing value for %s\n", a.c_str());
            return 1;
        }
        const std::string v = argv[++i];
        if (a == "--level") {
            level = std::atoi(v.c_str());
        } else if (a == "--runs") {
            cli.sets.emplace_back("simulation.laeufe", v);
        } else if (a == "--seed") {
            cli.sets.emplace_back("simulation.seed", v);
        } else if (a == "--config") {
            cli.configPath = v;
        } else if (a == "--raw-abbau") {
            rawAbbau = std::atof(v.c_str());
        } else if (a == "--raw-hp-verlust") {
            rawHpVerlust = std::atof(v.c_str());
        } else if (a == "--school") {
            school = v;
        } else if (a == "--set") {
            const size_t eq = v.find('=');
            if (eq == std::string::npos || eq == 0) {
                std::fprintf(stderr, "--set expects path=value: %s\n", v.c_str());
                return 1;
            }
            cli.sets.emplace_back(v.substr(0, eq), v.substr(eq + 1));
        } else {
            std::fprintf(stderr, "unknown option %s\n", a.c_str());
            return 1;
        }
    }
    if (!game::validLevel(level)) {
        std::fprintf(stderr, "invalid level %d\n", level);
        return 1;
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
    SimConfig cfg = lr.cfg;
    cfg.bal.schwierigkeit.stufe = level;  // set after normalizing: the schema clamps to 0..3
    // the factors of the level: Schwer and Ultra have their own, Normal and Leicht use "normal"
    auto& factors = level == 1 ? cfg.bal.schwierigkeit.schwer : level == 2 ? cfg.bal.schwierigkeit.ultra : cfg.bal.schwierigkeit.normal;
    if (rawAbbau >= 0) factors.abbau = rawAbbau;
    if (rawHpVerlust >= 0) factors.hp_verlust = rawHpVerlust;
    game::Rules rules;
    game::compile(cfg.bal, rules);
    if (rules.level != level) {
        std::fprintf(stderr, "rules compiled for level %d instead of %d\n", rules.level, level);
        return 1;
    }
    const int runs = static_cast<int>(cfg.sim.simulation.laeufe);
    const double base = cfg.sim.simulation.seed;
    std::string out = "{\"level\":" + std::to_string(level) + ",\"easy\":" + (rules.easy ? "true" : "false") +
                      ",\"start_uhrzeit\":" + std::to_string(static_cast<int>(cfg.sim.simulation.start_uhrzeit)) +
                      // the factors used and the compiled rates (satiety decay per minute, HP loss by hunger per minute)
                      ",\"factors\":{\"abbau\":" + std::to_string(factors.abbau) + ",\"hp_verlust\":" + std::to_string(factors.hp_verlust) +
                      ",\"rSatt\":" + std::to_string(rules.rSatt) + ",\"lossHunger\":" + std::to_string(rules.loss[game::kCauseHunger]) +
                      "},\"profiles\":{";
    const int schoolMinutes[2] = {static_cast<int>(cfg.sim.tagesabschnitte.schule_ab) - 1, static_cast<int>(cfg.sim.tagesabschnitte.mittag_ab) - 1};
    for (int pk = 0; pk < schema::kProfileCount; pk++) {
        sim::KidRules kid;
        sim::compileKid(cfg, rules, pk, kid);
        sim::Agg agg;
        // HP statistics over all lives (the aggregate has none): minutes after hatching, from the per-life trace
        double minutes = 0, hpSum = 0, below50 = 0, below20 = 0, atMost10 = 0, sick = 0;
        sim::Trace trace;
        const bool wantSchool = school == schema::kProfileKeys[pk];
        SchoolSample samples[2];
        for (int r = 0; r < runs; r++) {
            sim::runLife(rules, kid, rng::seedFor(base, r), agg, &trace);
            if (wantSchool) sampleSchool(trace, schoolMinutes, samples);
            const size_t len = std::min(static_cast<size_t>(trace.len), trace.hp.size());
            for (size_t i = static_cast<size_t>(trace.ends[0]); i < len; i++) {
                const float hp = trace.hp[i];
                minutes++;
                hpSum += hp;
                if (hp < 50) below50++;
                if (hp < 20) below20++;
                if (hp <= 10) atMost10++;
                if (trace.state[i] & 16) sick++;
            }
        }
        const std::string summary = sim::summarize(agg).toJson();
        if (pk) out += ",";
        // hash = the same value testkind prints per profile (cross check over the protocol)
        out += std::string("\"") + schema::kProfileKeys[pk] + "\":{\"hash\":\"" + js::hashText(summary) + "\",\"summary\":" + summary +
               ",\"agg\":" + sim::aggToValue(agg).toJson() + ",\"hp\":{\"minutes\":" + std::to_string(minutes) +
               ",\"hpSum\":" + std::to_string(hpSum) + ",\"below50\":" + std::to_string(below50) + ",\"below20\":" + std::to_string(below20) +
               ",\"atMost10\":" + std::to_string(atMost10) + ",\"sick\":" + std::to_string(sick) + "}";
        if (wantSchool) out += ",\"school\":{\"before_school\":" + toJson(samples[0]) + ",\"before_midday\":" + toJson(samples[1]) + "}";
        out += "}";
    }
    out += "}}\n";
    std::fwrite(out.data(), 1, out.size(), stdout);
    return 0;
}
