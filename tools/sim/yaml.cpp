#include "tools/sim/yaml.h"

#include <deque>
#include <functional>

#include "tools/sim/jsfmt.h"

namespace tama {
namespace yaml {

namespace {

using ErrFn = std::function<void(const std::string&)>;

bool isSpace(const std::string& s, size_t pos) {
    return js::spaceAt(s, pos) != 0;
}

// Laenge des UTF-8-Zeichens ab pos.
size_t charLen(const std::string& s, size_t pos) {
    const unsigned char c = static_cast<unsigned char>(s[pos]);
    size_t len = 1;
    if (c >= 0xF0) len = 4;
    else if (c >= 0xE0) len = 3;
    else if (c >= 0xC0) len = 2;
    return pos + len <= s.size() ? len : 1;
}

// Kommentar entfernen; '#' zaehlt nur am Anfang oder nach Leerraum, nicht in Quotes.
std::string stripComment(const std::string& s) {
    char q = 0;
    bool prevSpace = false, prevColon = false, first = true;
    for (size_t i = 0; i < s.size();) {
        const char c = s[i];
        const size_t len = charLen(s, i);
        if (q) {
            if (q == '"' && c == '\\') {
                i += 1;
                if (i < s.size()) i += charLen(s, i);
                prevSpace = prevColon = false;
                first = false;
                continue;
            }
            if (q == '\'' && c == '\'' && i + 1 < s.size() && s[i + 1] == '\'') {
                i += 2;
                prevSpace = prevColon = false;
                first = false;
                continue;
            }
            if (c == q) q = 0;
        } else if ((c == '"' || c == '\'') && (first || prevSpace || prevColon)) {
            q = c;
        } else if (c == '#' && (first || prevSpace)) {
            return s.substr(0, i);
        }
        prevSpace = isSpace(s, i);
        prevColon = c == ':';
        first = false;
        i += len;
    }
    return s;
}

std::string unquoteDouble(const std::string& s, const ErrFn& err) {
    std::string out;
    for (size_t i = 1; i < s.size(); i++) {
        const char c = s[i];
        if (c == '\\') {
            ++i;
            const char n = i < s.size() ? s[i] : '\0';
            if (n == 'n') out += '\n';
            else if (n == 't') out += '\t';
            else if (n == '"' || n == '\\' || n == '/') out += n;
            else {
                out += '\\';
                if (n) out += n;
            }
            continue;
        }
        if (c == '"') {
            if (!js::trim(s.substr(i + 1)).empty()) err("Text nach dem schließenden Anführungszeichen");
            return out;
        }
        out += c;
    }
    err("Anführungszeichen nicht geschlossen");
    return out;
}

std::string unquoteSingle(const std::string& s, const ErrFn& err) {
    std::string out;
    for (size_t i = 1; i < s.size(); i++) {
        const char c = s[i];
        if (c == '\'') {
            if (i + 1 < s.size() && s[i + 1] == '\'') {
                out += '\'';
                i++;
                continue;
            }
            if (!js::trim(s.substr(i + 1)).empty()) err("Text nach dem schließenden Anführungszeichen");
            return out;
        }
        out += c;
    }
    err("Anführungszeichen nicht geschlossen");
    return out;
}

// NUM_RE = /^[-+]?(\d+(\.\d*)?|\.\d+)([eE][-+]?\d+)?$/
bool isNumber(const std::string& s) {
    size_t i = 0;
    if (i < s.size() && (s[i] == '-' || s[i] == '+')) i++;
    size_t a = 0, b = 0;
    while (i < s.size() && s[i] >= '0' && s[i] <= '9') {
        i++;
        a++;
    }
    bool dot = false;
    if (i < s.size() && s[i] == '.') {
        dot = true;
        i++;
        while (i < s.size() && s[i] >= '0' && s[i] <= '9') {
            i++;
            b++;
        }
    }
    if (a == 0 && !(dot && b > 0)) return false;
    if (i < s.size() && (s[i] == 'e' || s[i] == 'E')) {
        i++;
        if (i < s.size() && (s[i] == '-' || s[i] == '+')) i++;
        size_t e = 0;
        while (i < s.size() && s[i] >= '0' && s[i] <= '9') {
            i++;
            e++;
        }
        if (e == 0) return false;
    }
    return i == s.size();
}

Value parseScalar(const std::string& raw, const ErrFn& err) {
    const std::string s = js::trim(raw);
    if (s.empty()) return Value::null();
    const char c = s[0];
    if (c == '"') return Value::string(unquoteDouble(s, err));
    if (c == '\'') return Value::string(unquoteSingle(s, err));
    if (s == "true" || s == "True" || s == "TRUE") return Value::boolean(true);
    if (s == "false" || s == "False" || s == "FALSE") return Value::boolean(false);
    if (s == "null" || s == "Null" || s == "NULL" || s == "~") return Value::null();
    if (isNumber(s)) return Value::number(js::stringToNumber(s));
    if (c == '[' || c == '{') {
        err("Flow-Syntax ([…] / {…}) wird nicht unterstützt");
        return Value::null();
    }
    if (c == '|' || c == '>') {
        err("Block-Text (| / >) wird nicht unterstützt");
        return Value::null();
    }
    if (c == '&' || c == '*' || c == '!') {
        err("Anker, Aliase und Tags werden nicht unterstützt");
        return Value::null();
    }
    return Value::string(s);
}

// Rest nach dem Schluessel: \s*:(?:\s+(.*))?$ ab pos. hasRest = false: nichts nach dem ':'.
bool matchColon(const std::string& body, size_t pos, bool& hasRest, std::string& rest) {
    while (pos < body.size() && isSpace(body, pos)) pos += js::spaceAt(body, pos);
    if (pos >= body.size() || body[pos] != ':') return false;
    pos++;
    if (pos == body.size()) {
        hasRest = false;
        return true;
    }
    if (!isSpace(body, pos)) return false;
    while (pos < body.size() && isSpace(body, pos)) pos += js::spaceAt(body, pos);
    hasRest = true;
    rest = body.substr(pos);
    return true;
}

// Schluessel-Regex des JS: ("(?:[^"\\]|\\.)*"|'(?:[^']|'')*'|[^\s"'#][^:]*?)\s*:(?:\s+(.*))?$
bool matchKey(const std::string& body, std::string& key, bool& quoted, bool& hasRest, std::string& rest) {
    const char c0 = body[0];
    if (c0 == '"' || c0 == '\'') {
        // Stellen, an denen die Wiederholung enden kann (gierig, rueckwaerts probiert)
        std::vector<size_t> stops;
        size_t i = 1;
        stops.push_back(i);
        while (i < body.size()) {
            if (c0 == '"') {
                if (body[i] == '"') break;
                if (body[i] == '\\') {
                    if (i + 1 >= body.size()) break;
                    i += 1 + charLen(body, i + 1);
                } else {
                    i += charLen(body, i);
                }
            } else {
                if (body[i] == '\'') {
                    if (i + 1 < body.size() && body[i + 1] == '\'') i += 2;
                    else break;
                } else {
                    i += charLen(body, i);
                }
            }
            stops.push_back(i);
        }
        for (size_t k = stops.size(); k-- > 0;) {
            const size_t p = stops[k];
            if (p < body.size() && body[p] == c0 && matchColon(body, p + 1, hasRest, rest)) {
                key = body.substr(0, p + 1);
                quoted = true;
                return true;
            }
        }
        return false;
    }
    if (isSpace(body, 0) || c0 == '#') return false;
    const size_t first = charLen(body, 0);
    const size_t colon = body.find(':', first);
    if (colon == std::string::npos) return false;
    // Schluessel = alles bis zum ersten ':' (ab dem zweiten Zeichen), ohne Leerraum am Ende
    std::string k = js::trimEnd(body.substr(0, colon));
    if (k.size() < first) k = body.substr(0, first);
    if (!matchColon(body, k.size(), hasRest, rest)) return false;
    key = k;
    quoted = false;
    return true;
}

bool badKey(const std::string& k) {
    return k == "__proto__" || k == "constructor" || k == "prototype";
}

// /^\s*(#.*)?$/
bool blankOrComment(const std::string& line) {
    size_t i = 0;
    while (i < line.size() && isSpace(line, i)) i += js::spaceAt(line, i);
    return i == line.size() || line[i] == '#';
}

}  // namespace

ParseResult parse(const std::string& textIn) {
    ParseResult res;
    std::string text = textIn;
    if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF && static_cast<unsigned char>(text[1]) == 0xBB &&
        static_cast<unsigned char>(text[2]) == 0xBF) {
        text = text.substr(3);
    }
    std::vector<std::string> lines(1);
    for (size_t i = 0; i < text.size(); i++) {
        const char c = text[i];
        if (c == '\r') {
            if (i + 1 < text.size() && text[i + 1] == '\n') i++;
            lines.emplace_back();
        } else if (c == '\n') {
            lines.emplace_back();
        } else {
            lines.back() += c;
        }
    }

    struct Level {
        size_t indent;
        Value* obj;
    };
    std::deque<Value> scratch;  // Wegwerf-Objekte fuer verbotene Schluessel
    std::vector<Level> stack{{0, &res.data}};
    bool hasPending = false;
    Level pending{0, nullptr};

    for (size_t n = 0; n < lines.size(); n++) {
        const std::string& line = lines[n];
        const int no = static_cast<int>(n) + 1;
        if (blankOrComment(line)) continue;
        {
            const std::string t = js::trimEnd(line);
            if (t == "---" || t == "...") continue;
        }
        size_t indent = 0;
        while (indent < line.size() && line[indent] == ' ') indent++;
        if (indent < line.size() && line[indent] == '\t') {
            res.errors.push_back({no, "Tabulator in der Einrückung (nur Leerzeichen erlaubt)"});
            continue;
        }
        const std::string body = js::trimEnd(stripComment(line.substr(indent)));
        if (body.empty()) continue;
        if (body[0] == '-' && (body.size() == 1 || isSpace(body, 1))) {
            res.errors.push_back({no, "Listen werden nicht unterstützt"});
            continue;
        }
        std::string key, rest;
        bool quoted = false, hasRest = false;
        if (!matchKey(body, key, quoted, hasRest, rest)) {
            res.errors.push_back({no, "Erwartet „schlüssel: wert“"});
            continue;
        }
        if (quoted) key = parseScalar(key, [](const std::string&) {}).asStr();

        if (hasPending) {
            if (indent > pending.indent) stack.push_back({indent, pending.obj});
            hasPending = false;
        }
        while (stack.size() > 1 && indent < stack.back().indent) stack.pop_back();
        Level& top = stack.back();
        if (indent != top.indent) {
            res.errors.push_back({no, "Einrückung passt zu keiner Ebene (Zeile übersprungen)"});
            continue;
        }
        const bool noValue = !hasRest || js::trim(rest).empty();
        if (badKey(key)) {
            res.warnings.push_back({no, "Schlüssel „" + key + "“ ist nicht erlaubt – ignoriert" +
                                            std::string(noValue ? " (samt Unterschlüsseln)" : "")});
            if (noValue) {
                scratch.push_back(Value::object());
                pending = {indent, &scratch.back()};
                hasPending = true;
            }
            continue;
        }
        if (top.obj->has(key)) {
            res.warnings.push_back({no, "Schlüssel „" + key + "“ doppelt – der letzte Wert gilt"});
        }
        if (noValue) {
            Value& child = top.obj->set(key, Value::object());
            pending = {indent, &child};
            hasPending = true;
        } else {
            top.obj->set(key, parseScalar(rest, [&res, no](const std::string& m) { res.errors.push_back({no, m}); }));
        }
    }
    return res;
}

}  // namespace yaml
}  // namespace tama
