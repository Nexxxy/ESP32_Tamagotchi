// level_sim - analysis helper (not part of the product build): the direct simulator run (kid model + game::Pet,
// exactly like pflege_sim) for ANY game level, including "Leicht" (game::kLevelEasy), which pflege_sim --level
// does not accept. Links the unchanged sources of tools/sim and src/core; built by helper/analysis/level_sim.py
// (or from a source snapshot, see normal_thrill.py).
//
//   level_sim --level <0|1|2|4> [--runs n] [--seed n] [--config file] [--set path=value ...]
//             [--raw-abbau percent] [--raw-hp-verlust percent] [--raw-baby-portion percent] [--school profile]
//             [--profiles aktiv,normal,faul] [--per-life 1] [--curve profile] [--mornings n]
//
// Writes one JSON object to stdout: {"level":n,"start_uhrzeit":m,"factors":{..},"profiles":{"aktiv":{"summary":..,"agg":..},..}}
// with summary/agg in the format of pflege_sim --json --agg plus the summary hash testkind prints
// and "hp" (HP and sickness minutes after hatching, over all lives).
//
// --raw-abbau / --raw-hp-verlust set the factor of the level (Leicht uses the factors of Normal) AFTER the
// configuration was normalized, so values outside the schema range (below 50) can be calculated.
// --raw-baby-portion does the same for alter.baby.portion (schema step 10).
// --school <profile> adds "school" for that profile: the values of the pet on Monday to Friday in the last minute
// before school starts and before the midday section starts (tagesabschnitte.schule_ab / mittag_ab), per life stage,
// from every life (no sampling).
// --profiles restricts the computed profiles (default: all three).
// --per-life 1 adds "lives" per profile: per life the lowest HP after hatching, whether it died, and the number of
// HP episodes below 50 / 30 / 20 (an episode starts when HP falls below the value and ends when HP is 60 or more).
// --curve <profile> adds "curve": histograms (bins of 0.1) of HP, Satt, Spass, Hygiene per clock hour over all
// minutes in the stage "Erwachsen" of all lives.
// --mornings <n> is a mode of its own: no statistics, but the states after 07:29 on Monday to Friday from life 0 of
// the seeds seed .. seed+n-1, profile normal (the same rows as echt.py sampleReal takes from pflege_sim traces).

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

// HP episodes and lowest HP of one life.
struct LifeStats {
    std::vector<float> minHp;
    std::vector<int> died, ep50, ep30, ep20;
};

void addLife(const sim::Trace& t, bool died, LifeStats& out) {
    const size_t len = std::min(static_cast<size_t>(t.len), t.hp.size());
    const float limits[3] = {50, 30, 20};
    bool in[3] = {false, false, false};
    int count[3] = {0, 0, 0};
    float low = 100;
    for (size_t i = static_cast<size_t>(t.ends[0]); i < len; i++) {
        const float hp = t.hp[i];
        low = std::min(low, hp);
        for (int k = 0; k < 3; k++) {
            if (!in[k] && hp < limits[k]) {
                in[k] = true;
                count[k]++;
            } else if (in[k] && hp >= 60) {
                in[k] = false;
            }
        }
    }
    out.minHp.push_back(low);
    out.died.push_back(died ? 1 : 0);
    out.ep50.push_back(count[0]);
    out.ep30.push_back(count[1]);
    out.ep20.push_back(count[2]);
}

std::string integers(const std::vector<int>& v) {
    std::string s = "[";
    for (size_t i = 0; i < v.size(); i++) s += (i ? "," : "") + std::to_string(v[i]);
    return s + "]";
}

std::string toJson(const LifeStats& a) {
    return "{\"min_hp\":" + numbers(a.minHp) + ",\"died\":" + integers(a.died) + ",\"ep50\":" + integers(a.ep50) +
           ",\"ep30\":" + integers(a.ep30) + ",\"ep20\":" + integers(a.ep20) + "}";
}

// Histograms of the day course: [value 0..3 = hp, satt, spass, hyg][clock hour][bin of 0.1]
constexpr int kBins = 1001;
struct Curve {
    std::vector<long> h = std::vector<long>(4 * 24 * kBins, 0);
};

void addCurve(const sim::Trace& t, Curve& c) {
    const size_t len = std::min(static_cast<size_t>(t.len), t.hp.size());
    const int adult = 3;  // life stage index 0 = Baby .. 3 = Erwachsen, 4 = Alt; ends[0] = end of the egg
    const size_t from = static_cast<size_t>(t.ends[adult]);
    const size_t to = std::min(len, static_cast<size_t>(t.ends[adult + 1]));
    for (size_t i = from; i < to; i++) {
        const int hour = static_cast<int>(((static_cast<long>(t.startMin) + static_cast<long>(i)) % 1440) / 60);
        const float v[4] = {t.hp[i], t.satt[i], t.spass[i], t.hyg[i]};
        for (int k = 0; k < 4; k++) {
            int bin = static_cast<int>(v[k] * 10 + 0.5f);
            bin = bin < 0 ? 0 : bin >= kBins ? kBins - 1 : bin;
            c.h[static_cast<size_t>((k * 24 + hour) * kBins + bin)]++;
        }
    }
}

// sparse form: for every value and hour a flat list bin,count,bin,count...
std::string toJson(const Curve& c) {
    const char* names[4] = {"hp", "satt", "spass", "hyg"};
    std::string s = "{";
    for (int k = 0; k < 4; k++) {
        s += std::string(k ? "," : "") + "\"" + names[k] + "\":[";
        for (int hour = 0; hour < 24; hour++) {
            s += hour ? ",[" : "[";
            bool first = true;
            for (int bin = 0; bin < kBins; bin++) {
                const long n = c.h[static_cast<size_t>((k * 24 + hour) * kBins + bin)];
                if (!n) continue;
                s += (first ? "" : ",") + std::to_string(bin) + "," + std::to_string(n);
                first = false;
            }
            s += "]";
        }
        s += "]";
    }
    return s + "}";
}

// The states after 07:29 on school days, the same selection and fields as echt.py sampleReal.
void appendMornings(const sim::Trace& t, long seed, std::string& out) {
    const long len = std::min(static_cast<long>(t.len), static_cast<long>(t.hp.size()));
    const long startMin = static_cast<long>(t.startMin);
    auto inSchonzeit = [](long mod) { return mod >= 1080 || mod < 420; };
    for (long i = 1; i < len; i++) {
        const long abs = startMin + i;
        if (abs % 1440 != 449) continue;
        const long dow = (static_cast<long>(t.startDow) + abs / 1440) % 7;
        if (dow > 4) continue;
        int stage = -1;
        for (size_t k = 0; k < t.ends.size(); k++) {
            if (i < t.ends[k]) {
                stage = static_cast<int>(k);
                break;
            }
        }
        if (stage < 1) continue;
        const int st = t.state[static_cast<size_t>(i)];
        int h = 0;
        long oldest = -1;
        for (size_t k = 0; k + 1 < t.poops.size(); k += 2) {
            if (t.poops[k] <= i && i < t.poops[k + 1]) {
                h++;
                if (oldest < 0 || t.poops[k] < oldest) oldest = t.poops[k];
            }
        }
        long age = 0, ageRaw = 0;
        if (h) {
            ageRaw = i - oldest;
            for (long j = oldest + 1; j <= i; j++) {
                const bool prot = (t.state[static_cast<size_t>(j)] & 7) == 1 && inSchonzeit((startMin + j) % 1440);
                if (!prot) age++;
            }
        }
        const size_t x = static_cast<size_t>(i);
        if (out.back() != '[') out += ",";
        out += "{\"seed\":" + std::to_string(seed) + ",\"stage\":" + std::to_string(stage) + ",\"dow\":" + std::to_string(dow) +
               ",\"mode\":" + std::to_string(st & 7) + ",\"lamp\":" + std::to_string((st >> 3) & 1) + ",\"krank\":" + std::to_string((st >> 4) & 1) +
               ",\"hp\":" + js::floatToString(t.hp[x]) + ",\"satt\":" + js::floatToString(t.satt[x]) + ",\"fit\":" + js::floatToString(t.fit[x]) +
               ",\"spass\":" + js::floatToString(t.spass[x]) + ",\"hyg\":" + js::floatToString(t.hyg[x]) + ",\"h\":" + std::to_string(h) +
               ",\"age\":" + std::to_string(age) + ",\"ageRaw\":" + std::to_string(ageRaw) + "}";
    }
}

}  // namespace

int main(int argc, char** argv) {
    sim::CliConfig cli;
    int level = 0;
    double rawAbbau = -1, rawHpVerlust = -1, rawBabyPortion = -1;
    std::string school, profiles, curve;
    bool perLife = false;
    int mornings = 0;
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
        } else if (a == "--raw-baby-portion") {
            rawBabyPortion = std::atof(v.c_str());
        } else if (a == "--school") {
            school = v;
        } else if (a == "--profiles") {
            profiles = "," + v + ",";
        } else if (a == "--per-life") {
            perLife = std::atoi(v.c_str()) != 0;
        } else if (a == "--curve") {
            curve = v;
        } else if (a == "--mornings") {
            mornings = std::atoi(v.c_str());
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
    if (rawBabyPortion >= 0) cfg.bal.alter.baby.portion = rawBabyPortion;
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
                      // the factors used and the compiled rates (satiety decay per minute, HP loss by hunger per minute,
                      // satiety per meal of the baby)
                      ",\"factors\":{\"abbau\":" + std::to_string(factors.abbau) + ",\"hp_verlust\":" + std::to_string(factors.hp_verlust) +
                      ",\"rSatt\":" + std::to_string(rules.rSatt) + ",\"lossHunger\":" + std::to_string(rules.loss[game::kCauseHunger]) +
                      ",\"babyMealSatt\":" + std::to_string(rules.fishSatt * rules.portion[1]) + "}";
    if (mornings > 0) {
        sim::KidRules kid;
        sim::compileKid(cfg, rules, 1, kid);
        sim::Agg agg;
        sim::Trace trace;
        std::string rows = "[";
        for (int s = 0; s < mornings; s++) {
            const long seed = static_cast<long>(base) + s;
            sim::runLife(rules, kid, rng::seedFor(static_cast<double>(seed), 0), agg, &trace);
            appendMornings(trace, seed, rows);
        }
        out += ",\"mornings\":" + rows + "]}\n";
        std::fwrite(out.data(), 1, out.size(), stdout);
        return 0;
    }
    out += ",\"profiles\":{";
    const int schoolMinutes[2] = {static_cast<int>(cfg.sim.tagesabschnitte.schule_ab) - 1, static_cast<int>(cfg.sim.tagesabschnitte.mittag_ab) - 1};
    bool firstProfile = true;
    for (int pk = 0; pk < schema::kProfileCount; pk++) {
        const std::string key = schema::kProfileKeys[pk];
        if (!profiles.empty() && profiles.find("," + key + ",") == std::string::npos) continue;
        sim::KidRules kid;
        sim::compileKid(cfg, rules, pk, kid);
        sim::Agg agg;
        // HP statistics over all lives (the aggregate has none): minutes after hatching, from the per-life trace
        double minutes = 0, hpSum = 0, below50 = 0, below20 = 0, atMost10 = 0, sick = 0;
        sim::Trace trace;
        const bool wantSchool = school == key;
        const bool wantCurve = curve == key;
        SchoolSample samples[2];
        LifeStats lives;
        Curve day;
        for (int r = 0; r < runs; r++) {
            const sim::RunResult res = sim::runLife(rules, kid, rng::seedFor(base, r), agg, &trace);
            if (wantSchool) sampleSchool(trace, schoolMinutes, samples);
            if (perLife) addLife(trace, !res.angel, lives);
            if (wantCurve) addCurve(trace, day);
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
        if (!firstProfile) out += ",";
        firstProfile = false;
        // hash = the same value testkind prints per profile (cross check over the protocol)
        out += "\"" + key + "\":{\"hash\":\"" + js::hashText(summary) + "\",\"summary\":" + summary +
               ",\"agg\":" + sim::aggToValue(agg).toJson() + ",\"hp\":{\"minutes\":" + std::to_string(minutes) +
               ",\"hpSum\":" + std::to_string(hpSum) + ",\"below50\":" + std::to_string(below50) + ",\"below20\":" + std::to_string(below20) +
               ",\"atMost10\":" + std::to_string(atMost10) + ",\"sick\":" + std::to_string(sick) + "}";
        if (wantSchool) out += ",\"school\":{\"before_school\":" + toJson(samples[0]) + ",\"before_midday\":" + toJson(samples[1]) + "}";
        if (perLife) out += ",\"lives\":" + toJson(lives);
        if (wantCurve) out += ",\"curve\":" + toJson(day);
        out += "}";
    }
    out += "}}\n";
    std::fwrite(out.data(), 1, out.size(), stdout);
    return 0;
}
