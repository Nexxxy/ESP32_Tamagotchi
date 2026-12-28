// Konfiguration: Uebertragung von normalize(), coerce(), snap(), migrateDifficulty() und
// configFromYaml() aus dem JS-Simulator (pflege_sim.html, sim-core). Meldungstexte gleich.

#include "tools/sim/config.h"

#include <cmath>
#include <unordered_map>

#include "src/core/rng/jsmath.h"
#include "tools/sim/jsfmt.h"
#include "tools/sim/yaml.h"

namespace tama {
namespace sim {

namespace {

using schema::Param;
using schema::Type;

const std::unordered_map<std::string, const Param*>& paramMap() {
    static const std::unordered_map<std::string, const Param*> map = [] {
        std::unordered_map<std::string, const Param*> m;
        for (int i = 0; i < schema::kParamCount; i++) m[schema::kParams[i].path] = &schema::kParams[i];
        return m;
    }();
    return map;
}

// Eigenschaften von Object.prototype: BY_PATH[k] ist im JS fuer diese Namen "wahr"; unbekannte
// Schluessel dieses Namens auf oberster Ebene meldet das JS deshalb nicht.
bool isProtoName(const std::string& k) {
    static const char* const kNames[] = {"constructor",      "__defineGetter__", "__defineSetter__",     "hasOwnProperty",
                                         "__lookupGetter__", "__lookupSetter__", "isPrototypeOf",        "propertyIsEnumerable",
                                         "toString",         "valueOf",          "__proto__",            "toLocaleString"};
    for (const char* n : kNames) {
        if (k == n) return true;
    }
    return false;
}

struct Info {
    std::string reason, hint;
};

bool isDigit(char c) { return c >= '0' && c <= '9'; }

std::string fmtNum(double v) {
    std::string s = js::numberToString(v);
    const size_t p = s.find('.');
    if (p != std::string::npos) s[p] = ',';
    return s;
}

std::string fmtPlain(const Param& e, double v) {
    if (e.type == Type::Time) return hhmm(v);
    // JS: WEEKDAYS[v] bzw. e.choices[v] (Index nur fuer ganze Zahlen im Bereich; -0 wie 0)
    const bool isIndex = v == std::floor(v) && v >= 0;
    if (e.type == Type::Weekday) {
        const std::string wd = isIndex && v < 7 ? schema::kWeekdays[static_cast<int>(v)] : "undefined";
        return js::numberToString(v) + " (" + wd + ")";
    }
    if (e.type == Type::Choice) {
        if (isIndex && v < e.choiceCount) return js::numberToString(v) + " (" + e.choices[static_cast<int>(v)] + ")";
        return js::numberToString(v);
    }
    return js::numberToString(v);
}

std::string fmtDefault(const Param& e) {
    if (e.type == Type::Text) return e.defText;
    return fmtPlain(e, e.def);
}

// Rohwert fuer Meldungen: "kein Wert" statt [object Object] bzw. leer.
std::string rawText(const Value* raw) {
    if (!raw || raw->isNull() || (raw->isStr() && js::trim(raw->asStr()).empty())) return "kein Wert";
    if (raw->isObj()) return raw->size() ? "Abschnitt statt Wert" : "kein Wert";
    return "ungültiger Wert „" + raw->toJsString() + "“";
}

bool clockMin(double h, double mi, Info& info, const std::string& what, double& out) {
    if (h >= 24 || mi >= 60) {
        info.reason = what + " ist keine gültige Uhrzeit (Stunde 0–23, Minute 0–59)";
        return false;
    }
    out = h * 60 + mi;
    return true;
}

bool numToTime(double n, Info& info, const std::string& what, double& out) {
    if (!std::isfinite(n) || n < 0) return false;
    if (n == std::floor(n) && n >= 24) {
        info.hint = "Zahl " + what + " als Minuten seit Mitternacht gelesen (" + hhmm(n) +
                    ") – Uhrzeiten bitte als \"HH:MM\" schreiben.";
        out = n;
        return true;
    }
    const double h = std::floor(n), f = (n - h) * 100, mi = js::round(f);
    if (std::fabs(f - mi) > 1e-6) {
        info.reason = what + " ist keine gültige Uhrzeit (höchstens zwei Nachkommastellen = Minuten)";
        return false;
    }
    double v = 0;
    if (!clockMin(h, mi, info, what, v)) return false;
    info.hint = "Zahl " + what + " als Uhrzeit " + hhmm(v) + " gelesen (H.MM) – Uhrzeiten bitte als \"HH:MM\" schreiben.";
    out = v;
    return true;
}

// /^\s*(\d{1,2})[:.](\d{2})\s*$/
bool matchClock(const std::string& s, double& h, double& mi) {
    size_t i = 0;
    while (i < s.size() && js::spaceAt(s, i)) i += js::spaceAt(s, i);
    const size_t a = i;
    while (i < s.size() && isDigit(s[i])) i++;
    if (i - a < 1 || i - a > 2) return false;
    if (i >= s.size() || (s[i] != ':' && s[i] != '.')) return false;
    const std::string hs = s.substr(a, i - a);
    i++;
    if (i + 2 > s.size() || !isDigit(s[i]) || !isDigit(s[i + 1])) return false;
    const std::string ms = s.substr(i, 2);
    i += 2;
    while (i < s.size() && js::spaceAt(s, i)) i += js::spaceAt(s, i);
    if (i != s.size()) return false;
    h = js::stringToNumber(hs);
    mi = js::stringToNumber(ms);
    return true;
}

// /^\d+(\.\d+)?$/
bool matchDecimal(const std::string& s) {
    size_t i = 0;
    while (i < s.size() && isDigit(s[i])) i++;
    if (i == 0) return false;
    if (i == s.size()) return true;
    if (s[i] != '.') return false;
    const size_t b = ++i;
    while (i < s.size() && isDigit(s[i])) i++;
    return i > b && i == s.size();
}

std::string replaceFirstComma(std::string s) {
    const size_t p = s.find(',');
    if (p != std::string::npos) s[p] = '.';
    return s;
}

enum class Coerced { None, Num, Text };

// Rohwert -> Zahl bzw. Text (JS coerce); None = ungueltig (info.reason ggf. gesetzt).
Coerced coerce(const Param& e, const Value& raw, Info& info, double& num, std::string& text) {
    if (raw.isNull() || raw.isObj() || (raw.isStr() && js::trim(raw.asStr()).empty())) {
        info.reason = rawText(&raw);
        return Coerced::None;
    }
    if (e.type == Type::Text) {
        if (raw.isArr()) return Coerced::None;
        text = js::sliceUtf16(js::trim(js::collapseSpaces(raw.toJsString())), 24);
        return text.empty() ? Coerced::None : Coerced::Text;
    }
    if (raw.isBool() || raw.isArr()) return Coerced::None;
    if (e.type == Type::Time) {
        if (raw.isStr()) {
            const std::string t = js::trim(raw.asStr());
            const std::string what = "„" + t + "“";
            double h = 0, mi = 0;
            if (matchClock(raw.asStr(), h, mi)) return clockMin(h, mi, info, what, num) ? Coerced::Num : Coerced::None;
            const std::string ns = replaceFirstComma(t);
            if (!matchDecimal(ns)) return Coerced::None;
            return numToTime(js::stringToNumber(ns), info, what, num) ? Coerced::Num : Coerced::None;
        }
        return numToTime(raw.asNum(), info, raw.toJsString(), num) ? Coerced::Num : Coerced::None;
    }
    if (e.type == Type::Weekday && raw.isStr()) {
        const std::string k = js::lowerAscii(js::sliceUtf16(js::trim(raw.asStr()), 2));
        for (int i = 0; i < 7; i++) {
            if (k == js::lowerAscii(schema::kWeekdays[i])) {
                num = i;
                return Coerced::Num;
            }
        }
    }
    if (e.type == Type::Choice && raw.isStr()) {
        const std::string k = js::lowerAscii(js::trim(raw.asStr()));
        for (int i = 0; i < e.choiceCount; i++) {
            if (k == js::lowerAscii(e.choices[i])) {
                num = i;
                return Coerced::Num;
            }
        }
    }
    const double n = raw.isNum() ? raw.asNum() : js::stringToNumber(replaceFirstComma(js::trim(raw.toJsString())));
    if (!std::isfinite(n)) return Coerced::None;
    num = n;
    return Coerced::Num;
}

double snap(const Param& e, double v) {
    double r = e.min + js::round((v - e.min) / e.step) * e.step;
    // JS: Math.min(e.max, Math.max(e.min, r)); v ist endlich, -0 faellt mit toFixed weg
    r = e.min > r ? e.min : r;
    r = e.max < r ? e.max : r;
    return js::stringToNumber(js::toFixed(r, e.decimals));
}

bool contains(const std::vector<std::string>& v, const std::string& s) {
    for (const std::string& x : v) {
        if (x == s) return true;
    }
    return false;
}

// Alte Einstellung simulation.schwierigkeit -> naechstliegende Stufe (JS migrateDifficulty).
bool migrateDifficulty(const Value& input, SimConfig& out, std::vector<std::string>& missing, std::vector<std::string>& warnings) {
    const Value* raw = input.getPath("simulation.schwierigkeit");
    if (!raw) return false;
    const std::string what = "simulation.schwierigkeit (alte Einstellung: ein Faktor für alle Strafen)";
    if (!contains(missing, "schwierigkeit.stufe")) {
        warnings.push_back(what + ": ignoriert, weil schwierigkeit.stufe gesetzt ist.");
        return false;
    }
    Param numParam{};
    numParam.type = Type::Num;
    Info info;
    double n = 0;
    std::string text;
    if (coerce(numParam, *raw, info, n, text) != Coerced::Num) {
        const Param* st = findParam("schwierigkeit.stufe");
        warnings.push_back(what + ": " + (info.reason.empty() ? rawText(raw) : info.reason) + " – ignoriert, es gilt Stufe " +
                           schema::findLevel(static_cast<int>(st->def))->label + ".");
        return false;
    }
    // only the levels that had a factor in the old setting (Leicht has none)
    const schema::Level* best = nullptr;
    for (const schema::Level& l : schema::kLevels) {
        if (l.legacy > 0 && (!best || std::fabs(n - l.legacy) < std::fabs(n - best->legacy))) best = &l;
    }
    setNum(out, "schwierigkeit.stufe", best->number);
    for (size_t i = 0; i < missing.size(); i++) {
        if (missing[i] == "schwierigkeit.stufe") {
            missing.erase(missing.begin() + static_cast<long>(i));
            break;
        }
    }
    const std::string k = best->key;
    const std::string fp[3] = {"schwierigkeit." + k + ".abbau", "schwierigkeit." + k + ".hp_verlust",
                               "schwierigkeit." + k + ".krankheit"};
    bool stdVals = true;
    for (const std::string& p : fp) stdVals = stdVals && contains(missing, p);
    warnings.push_back("simulation.schwierigkeit: " + fmtNum(n) +
                       " % ist die alte Einstellung (ein Faktor für alle Strafen) – übernommen als " +
                       (n == best->legacy ? "" : "nächstliegende ") + "Stufe " + best->label +
                       " (schwierigkeit.stufe: " + std::to_string(best->number) + ") mit " +
                       (stdVals ? "deren Standardwerten " : "den Faktoren ") + "Abbau " + js::numberToString(getNum(out, fp[0])) +
                       " %, HP-Verlust " + js::numberToString(getNum(out, fp[1])) + " %, Krankheit " +
                       js::numberToString(getNum(out, fp[2])) +
                       " %; der alte Faktor selbst gilt nicht mehr. Beim Speichern entfällt der alte Schlüssel.");
    return true;
}

// Alte Einstellung hygiene.haeufchen_kosten (einmaliger Hygiene-Verlust beim Erscheinen eines
// Haeufchens): ersetzt durch den laufenden Schmutz je liegendem Haeufchen
// (hygiene.haeufchen_abbau); der alte Wert wird nicht umgerechnet, nur gemeldet
// (JS migratePoopCost).
void migratePoopCost(const Value& input, const SimConfig& out, std::vector<std::string>& warnings) {
    if (!input.getPath("hygiene.haeufchen_kosten")) return;
    warnings.push_back(
        "hygiene.haeufchen_kosten: alte Regel (einmaliger Hygiene-Verlust je Häufchen) – ignoriert; jetzt kostet jedes "
        "liegende Häufchen laufend Hygiene (hygiene.haeufchen_abbau: " +
        js::numberToString(getNum(out, "hygiene.haeufchen_abbau")) + " Pkt./h). Beim Speichern entfällt der alte Schlüssel.");
}

// Alte Schluessel, die normalize() umsetzt bzw. gesondert meldet statt als unbekannt (JS LEGACY_PATHS).
bool isLegacyPath(const std::string& path) { return path == "simulation.schwierigkeit" || path == "hygiene.haeufchen_kosten"; }

// Uhrzeit v ins Fenster [from, to] klemmen (JS fitWindow).
double fitWindow(const SimConfig& cfg, const schema::WindowRule& rule, double v) {
    const double a = getNum(cfg, rule.from), b = getNum(cfg, rule.to);
    const double len = std::fmod(b - a + 1440, 1440), off = std::fmod(v - a + 1440, 1440);
    if (off <= len) return v;
    return 1440 - off <= off - len ? a : b;
}

void walkUnknown(const Value& o, const std::string& prefix, std::vector<std::string>& warnings) {
    for (const std::string& k : o.keys()) {
        const std::string path = prefix.empty() ? k : prefix + "." + k;
        if (path == "version") continue;
        if (findParam(path) || isLegacyPath(path)) continue;
        if (prefix.empty() && isProtoName(k)) continue;
        bool known = false;
        const std::string pre = path + ".";
        for (int i = 0; i < schema::kParamCount && !known; i++) {
            known = std::string(schema::kParams[i].path).compare(0, pre.size(), pre) == 0;
        }
        const Value* child = o.get(k);
        if (known && child->isObj()) walkUnknown(*child, path, warnings);
        else warnings.push_back("Unbekannter Schlüssel „" + path + "“ – ignoriert.");
    }
}

}  // namespace

const schema::Param* findParam(const std::string& path) {
    const auto& m = paramMap();
    const auto it = m.find(path);
    return it == m.end() ? nullptr : it->second;
}

double getNum(const SimConfig& cfg, const std::string& path) {
    const Param* p = findParam(path);
    return *p->num(const_cast<SimConfig&>(cfg));
}

void setNum(SimConfig& cfg, const std::string& path, double v) { *findParam(path)->num(cfg) = v; }

std::string hhmm(double m) {
    m = js::round(m);
    const double h = std::fmod(std::floor(m / 60), 24), mi = std::fmod(m, 60);
    return std::string(h < 10 ? "0" : "") + js::numberToString(h) + ":" + (mi < 10 ? "0" : "") + js::numberToString(mi);
}

NormResult normalize(const Value& input, SimConfig& out) {
    NormResult res;
    std::vector<std::string>& warnings = res.warnings;
    std::vector<std::string>& missing = res.missing;
    out = SimConfig{};
    if (!input.isObj()) {
        warnings.push_back("Keine Konfiguration gefunden – Standardwerte verwendet.");
        for (int i = 0; i < schema::kParamCount; i++) missing.push_back(schema::kParams[i].path);
        return res;
    }
    // version: 1 und "1" sind gleichwertig; alles andere wird als Version 1 gelesen
    if (const Value* ver = input.get("version")) {
        const bool okType = ver->isNum() || (ver->isStr() && !js::trim(ver->asStr()).empty());
        const double vn = ver->isNum() ? ver->asNum() : js::stringToNumber(ver->asStr());
        if (!(okType && vn == schema::kVersion)) {
            const std::string vr = rawText(ver);
            warnings.push_back("version: " +
                               (vr.compare(0, std::string("ungültiger Wert").size(), "ungültiger Wert") == 0
                                    ? "Version „" + ver->toJsString() + "“ unbekannt"
                                    : vr) +
                               " – gelesen als Version " + std::to_string(schema::kVersion) + ".");
        }
    }
    for (int i = 0; i < schema::kParamCount; i++) {
        const Param& e = schema::kParams[i];
        const Value* raw = input.getPath(e.path);
        if (!raw) {
            missing.push_back(e.path);
            continue;
        }
        Info info;
        double v = 0;
        std::string text;
        const Coerced c = coerce(e, *raw, info, v, text);
        if (c == Coerced::None) {
            warnings.push_back(std::string(e.path) + ": " + (info.reason.empty() ? rawText(raw) : info.reason) + " – Standard " +
                               fmtDefault(e) + " verwendet.");
            continue;
        }
        if (!info.hint.empty()) warnings.push_back(std::string(e.path) + ": " + info.hint);
        if (c == Coerced::Text) {
            *e.text(out) = text;
            continue;
        }
        const double s = snap(e, v);
        if (v < e.min || v > e.max) {
            warnings.push_back(std::string(e.path) + ": " + fmtPlain(e, v) + " liegt außerhalb " + fmtPlain(e, e.min) + "–" +
                               fmtPlain(e, e.max) + " – geklemmt auf " + fmtPlain(e, s) + ".");
        } else if (std::fabs(s - v) > 1e-9) {
            warnings.push_back(std::string(e.path) + ": " + fmtPlain(e, v) + " auf Schrittweite " + js::numberToString(e.step) +
                               " gerundet → " + fmtPlain(e, s) + ".");
        }
        *e.num(out) = s;
    }
    const bool migrated = migrateDifficulty(input, out, missing, warnings);
    migratePoopCost(input, out, warnings);
    for (int c = 0; c < schema::kOrderChainCount; c++) {
        const schema::OrderChain& chain = schema::kOrderChains[c];
        for (int i = 1; i < chain.count; i++) {
            const double a = getNum(out, chain.paths[i - 1]), b = getNum(out, chain.paths[i]);
            if (b < a) {
                setNum(out, chain.paths[i], a);
                const Param& e = *findParam(chain.paths[i]);
                warnings.push_back(std::string(chain.paths[i]) + ": " + fmtPlain(e, b) + " kleiner als " + chain.paths[i - 1] +
                                   " – angehoben auf " + fmtPlain(e, a) + ".");
            }
        }
    }
    for (int r = 0; r < schema::kWindowRuleCount; r++) {
        const schema::WindowRule& rule = schema::kWindowRules[r];
        const double v = getNum(out, rule.path), w = fitWindow(out, rule, v);
        if (w != v) {
            setNum(out, rule.path, w);
            warnings.push_back(std::string(rule.path) + ": " + hhmm(v) + " liegt außerhalb " + rule.from + "–" + rule.to + " (" +
                               hhmm(getNum(out, rule.from)) + "–" + hhmm(getNum(out, rule.to)) + ") – geklemmt auf " + hhmm(w) +
                               ".");
        }
    }
    walkUnknown(input, "", warnings);
    // nach der Umsetzung der alten Schwierigkeit sind deren Stufen-Faktoren schon im Hinweis genannt
    std::vector<std::string> shown;
    for (const std::string& p : missing) {
        if (!migrated || p.compare(0, 14, "schwierigkeit.") != 0) shown.push_back(p);
    }
    if (!shown.empty() && missing.size() < static_cast<size_t>(schema::kParamCount)) {
        std::string list;
        for (size_t i = 0; i < shown.size() && i < 6; i++) list += (i ? ", " : "") + shown[i];
        warnings.push_back(std::to_string(shown.size()) + " Schlüssel fehlten – Standardwerte eingesetzt: " + list +
                           (shown.size() > 6 ? ", …" : "") + ".");
    }
    return res;
}

LoadResult configFromValue(const Value& input) {
    LoadResult lr;
    NormResult n = normalize(input, lr.cfg);
    lr.warnings = std::move(n.warnings);
    lr.empty = !input.isObj() || input.size() == 0;
    return lr;
}

LoadResult configFromYaml(const std::string& text) {
    yaml::ParseResult r = yaml::parse(text);
    LoadResult lr = configFromValue(r.data);
    std::vector<std::string> warnings;
    for (const yaml::Message& m : r.errors) lr.errors.push_back("Zeile " + std::to_string(m.line) + ": " + m.msg);
    for (const yaml::Message& m : r.warnings) warnings.push_back("Zeile " + std::to_string(m.line) + ": " + m.msg);
    warnings.insert(warnings.end(), lr.warnings.begin(), lr.warnings.end());
    lr.warnings = std::move(warnings);
    return lr;
}

LoadResult configFromJson(const std::string& text) {
    Value v;
    std::string err;
    if (!parseJson(text, v, err)) {
        LoadResult lr = configFromValue(Value::object());
        lr.errors.push_back("JSON: " + err);
        return lr;
    }
    return configFromValue(v);
}

Value configToValue(const SimConfig& cfg) {
    Value o = Value::object();
    o.set("version", Value::number(schema::kVersion));
    SimConfig& c = const_cast<SimConfig&>(cfg);
    for (int i = 0; i < schema::kParamCount; i++) {
        const Param& e = schema::kParams[i];
        if (e.type == Type::Text) o.setPath(e.path, Value::string(*e.text(c)));
        else o.setPath(e.path, Value::number(*e.num(c)));
    }
    return o;
}

}  // namespace sim
}  // namespace tama
