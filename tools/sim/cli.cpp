// Gemeinsame Kommandozeilen-Teile von pflege_sim und testkind.

#include "tools/sim/cli.h"

#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

#include "tools/sim/jsfmt.h"
#include "tools/sim/yaml.h"

namespace tama {
namespace sim {

namespace {

bool looksLikeJson(const std::string& path, const std::string& text) {
    if (path.size() >= 5 && path.compare(path.size() - 5, 5, ".json") == 0) return true;
    size_t i = 0;
    if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF) i = 3;
    while (i < text.size() && (text[i] == ' ' || text[i] == '\t' || text[i] == '\r' || text[i] == '\n')) i++;
    return i < text.size() && (text[i] == '{' || text[i] == '[');
}

std::string padStart(const std::string& s, size_t n) { return s.size() >= n ? s : std::string(n - s.size(), ' ') + s; }
std::string padEnd(const std::string& s, size_t n) { return s.size() >= n ? s : s + std::string(n - s.size(), ' '); }
std::string fx(const Value* v, int d) { return v && v->isNum() ? js::toFixed(v->asNum(), d) : "-"; }

}  // namespace

bool readAll(const std::string& path, std::string& out) {
    if (path == "-") {
#ifdef _WIN32
        _setmode(_fileno(stdin), _O_BINARY);
#endif
        std::ostringstream ss;
        ss << std::cin.rdbuf();
        out = ss.str();
        return true;
    }
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return true;
}

bool loadCliConfig(const CliConfig& cli, LoadResult& lr, std::string& ioError) {
    Value input = Value::object();
    std::vector<std::string> errors, warnings;
    if (!cli.configPath.empty()) {
        std::string text;
        if (!readAll(cli.configPath, text)) {
            ioError = "Datei nicht lesbar: " + cli.configPath;
            return false;
        }
        if (looksLikeJson(cli.configPath, text)) {
            std::string err;
            if (!parseJson(text, input, err)) errors.push_back("JSON: " + err);
        } else {
            yaml::ParseResult r = yaml::parse(text);
            for (const yaml::Message& m : r.errors) errors.push_back("Zeile " + std::to_string(m.line) + ": " + m.msg);
            for (const yaml::Message& m : r.warnings) warnings.push_back("Zeile " + std::to_string(m.line) + ": " + m.msg);
            input = std::move(r.data);
        }
    }
    if (!cli.sets.empty() && !input.isObj()) input = Value::object();
    for (const auto& kv : cli.sets) {
        yaml::ParseResult r = yaml::parse("v: " + kv.second);
        const Value* val = r.data.get("v");
        if (!r.errors.empty() || !val) {
            errors.push_back(kv.first + ": Wert „" + kv.second + "“ nicht lesbar");
            continue;
        }
        input.setPath(kv.first, *val);
    }
    lr = configFromValue(input);
    if (cli.configPath.empty()) {
        // ohne Datei: nur Kommandozeilen-Werte, die Uebrigen sind gewollt Standard
        std::vector<std::string> kept;
        for (std::string& w : lr.warnings) {
            if (w.find(" Schlüssel fehlten – Standardwerte eingesetzt: ") == std::string::npos) kept.push_back(std::move(w));
        }
        lr.warnings = std::move(kept);
    }
    lr.errors.insert(lr.errors.begin(), errors.begin(), errors.end());
    warnings.insert(warnings.end(), lr.warnings.begin(), lr.warnings.end());
    lr.warnings = std::move(warnings);
    return true;
}

bool parseProfiles(const std::string& v, bool sel[schema::kProfileCount], std::string& bad) {
    size_t pos = 0;
    while (pos <= v.size()) {
        const size_t comma = v.find(',', pos);
        const std::string name = js::lowerAscii(js::trim(v.substr(pos, comma == std::string::npos ? std::string::npos : comma - pos)));
        int found = -1;
        for (int pk = 0; pk < schema::kProfileCount; pk++) {
            if (name == schema::kProfileKeys[pk]) found = pk;
        }
        if (found < 0) {
            bad = name;
            return false;
        }
        sel[found] = true;
        if (comma == std::string::npos) break;
        pos = comma + 1;
    }
    return true;
}

const std::string& profileName(const SimConfig& c, int pk) {
    return pk == 0 ? c.sim.profile.aktiv.name : pk == 1 ? c.sim.profile.normal.name : c.sim.profile.faul.name;
}

void printSummary(std::FILE* f, const SimConfig& cfg, const JobResult& job, long long ms, long runs) {
    std::fprintf(f, "%ld Laeufe in %lld ms\n", runs, ms);
    for (const LevelResult& lr : job.levels) {
        std::fprintf(f, "Stufe %s\n", schema::findLevel(lr.level)->label);
        for (int pk = 0; pk < schema::kProfileCount; pk++) {
            const ProfileResult& pr = lr.profiles[pk];
            if (!pr.done) continue;
            const Value& x = pr.summary;
            std::string line = "  " + padEnd(profileName(cfg, pk), 8) + " Tod " + padStart(fx(x.get("deathRate"), 0), 3) +
                               " %  Engel " + padStart(fx(x.get("angelRate"), 0), 3) + " %  Leben " +
                               padStart(fx(x.get("lifeDays"), 1), 4) + " d  " + padStart(fx(x.get("minPerDay"), 1), 5) +
                               " min/Tag  " + padStart(fx(x.get("looksPerDay"), 1), 5) + " Blicke/Tag  " +
                               padStart(fx(x.get("eventsPerDay"), 1), 5) + " Bedarfe/Tag  Tod nachts bei Licht " +
                               fx(x.get("deathLightNightRate"), 0) + " %";
            std::fprintf(f, "%s\n", line.c_str());
        }
        const std::string h = summaryHash(lr);
        if (!h.empty()) std::fprintf(f, "  Hash %s\n", h.c_str());
    }
}

}  // namespace sim
}  // namespace tama
