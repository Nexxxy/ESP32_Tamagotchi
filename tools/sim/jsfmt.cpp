#include "tools/sim/jsfmt.h"

#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <system_error>

namespace tama {
namespace js {

namespace {

// Ziffern und Exponent aus der wissenschaftlichen kuerzesten Darstellung ("1.25e+02").
template <class F>
void shortestDigits(F x, std::string& digits, int& exp10) {
    char buf[64];
    const auto r = std::to_chars(buf, buf + sizeof buf, x, std::chars_format::scientific);
    const std::string s(buf, r.ptr);
    const size_t e = s.find('e');
    digits.clear();
    for (size_t i = 0; i < e; i++) {
        if (s[i] != '.') digits += s[i];
    }
    exp10 = std::stoi(s.substr(e + 1));
    while (digits.size() > 1 && digits.back() == '0') digits.pop_back();
}

// Number::toString nach ECMAScript (k Ziffern, n = Exponent + 1).
template <class F>
std::string formatShortest(F x) {
    if (std::isnan(x)) return "NaN";
    if (x == 0) return "0";
    std::string out;
    if (x < 0) {
        out = "-";
        x = -x;
    }
    if (std::isinf(x)) return out + "Infinity";
    std::string digits;
    int e = 0;
    shortestDigits(x, digits, e);
    const int k = static_cast<int>(digits.size());
    const int n = e + 1;
    if (k <= n && n <= 21) {
        out += digits;
        out.append(static_cast<size_t>(n - k), '0');
    } else if (0 < n && n <= 21) {
        out += digits.substr(0, static_cast<size_t>(n));
        out += '.';
        out += digits.substr(static_cast<size_t>(n));
    } else if (-6 < n && n <= 0) {
        out += "0.";
        out.append(static_cast<size_t>(-n), '0');
        out += digits;
    } else {
        out += digits[0];
        if (k > 1) {
            out += '.';
            out += digits.substr(1);
        }
        out += 'e';
        out += (n - 1 >= 0) ? '+' : '-';
        out += std::to_string(std::abs(n - 1));
    }
    return out;
}

uint32_t decodeUtf8(const std::string& s, size_t pos, size_t& len) {
    const unsigned char c = static_cast<unsigned char>(s[pos]);
    auto cont = [&](size_t i) -> uint32_t {
        return (pos + i < s.size()) ? (static_cast<unsigned char>(s[pos + i]) & 0x3Fu) : 0u;
    };
    if (c < 0x80) {
        len = 1;
        return c;
    }
    if ((c & 0xE0) == 0xC0 && pos + 1 < s.size()) {
        len = 2;
        return ((c & 0x1Fu) << 6) | cont(1);
    }
    if ((c & 0xF0) == 0xE0 && pos + 2 < s.size()) {
        len = 3;
        return ((c & 0x0Fu) << 12) | (cont(1) << 6) | cont(2);
    }
    if ((c & 0xF8) == 0xF0 && pos + 3 < s.size()) {
        len = 4;
        return ((c & 0x07u) << 18) | (cont(1) << 12) | (cont(2) << 6) | cont(3);
    }
    len = 1;
    return 0xFFFD;
}

bool isJsSpaceCp(uint32_t cp) {
    switch (cp) {
        case 0x09: case 0x0A: case 0x0B: case 0x0C: case 0x0D: case 0x20: case 0xA0: case 0x1680:
        case 0x2028: case 0x2029: case 0x202F: case 0x205F: case 0x3000: case 0xFEFF:
            return true;
        default:
            return cp >= 0x2000 && cp <= 0x200A;
    }
}

bool allDigits(const std::string& s, size_t from, size_t to, int base) {
    if (from >= to) return false;
    for (size_t i = from; i < to; i++) {
        const char c = s[i];
        int v;
        if (c >= '0' && c <= '9') v = c - '0';
        else if (c >= 'a' && c <= 'f') v = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') v = c - 'A' + 10;
        else return false;
        if (v >= base) return false;
    }
    return true;
}

}  // namespace

std::string numberToString(double x) {
    return formatShortest(x);
}

std::string floatToString(float x) {
    return formatShortest(x);
}

std::string jsonNumber(double x) {
    if (!std::isfinite(x)) return "null";
    return formatShortest(x);
}

std::string toFixed(double x, int digits) {
    if (std::isnan(x)) return "NaN";
    if (std::fabs(x) >= 1e21) return numberToString(x);
    std::string sign;
    if (x < 0) {
        sign = "-";
        x = -x;
    }
    if (x == 0) x = 0.0;  // -0 wie 0 (JS: kein Vorzeichen)
    // exakte Dezimaldarstellung (ein double hat hoechstens 1074 Nachkommastellen)
    char buf[1200];
    const auto r = std::to_chars(buf, buf + sizeof buf, x, std::chars_format::fixed, 1100);
    const std::string s(buf, r.ptr);
    const size_t dot = s.find('.');
    std::string num = s.substr(0, dot) + s.substr(dot + 1, static_cast<size_t>(digits));
    const char next = s[dot + 1 + static_cast<size_t>(digits)];
    if (next >= '5') {  // Rest >= 1/2: aufrunden (bei Gleichstand das groessere n)
        int i = static_cast<int>(num.size()) - 1;
        while (i >= 0 && num[static_cast<size_t>(i)] == '9') {
            num[static_cast<size_t>(i)] = '0';
            i--;
        }
        if (i < 0) num.insert(num.begin(), '1');
        else num[static_cast<size_t>(i)]++;
    }
    const size_t intLen = num.size() - static_cast<size_t>(digits);
    std::string out = sign + num.substr(0, intLen);
    if (digits > 0) out += "." + num.substr(intLen);
    return out;
}

double stringToNumber(const std::string& raw) {
    const std::string t = trim(raw);
    const double nan = std::numeric_limits<double>::quiet_NaN();
    if (t.empty()) return 0;
    if (t == "Infinity" || t == "+Infinity") return std::numeric_limits<double>::infinity();
    if (t == "-Infinity") return -std::numeric_limits<double>::infinity();
    if (t.size() > 2 && t[0] == '0') {
        int base = 0;
        const char p = t[1];
        if (p == 'x' || p == 'X') base = 16;
        else if (p == 'o' || p == 'O') base = 8;
        else if (p == 'b' || p == 'B') base = 2;
        if (base) {
            if (!allDigits(t, 2, t.size(), base)) return nan;
            double v = 0;
            for (size_t i = 2; i < t.size(); i++) {
                const char c = t[i];
                const int d = (c <= '9') ? c - '0' : ((c | 0x20) - 'a' + 10);
                v = v * base + d;
            }
            return v;
        }
    }
    // StrDecimalLiteral: [+-] (Ziffern [. Ziffern] | . Ziffern) [e [+-] Ziffern]
    size_t i = 0;
    bool neg = false;
    if (t[i] == '+' || t[i] == '-') {
        neg = t[i] == '-';
        i++;
    }
    const size_t start = i;
    size_t intDigits = 0, fracDigits = 0;
    while (i < t.size() && t[i] >= '0' && t[i] <= '9') {
        i++;
        intDigits++;
    }
    if (i < t.size() && t[i] == '.') {
        i++;
        while (i < t.size() && t[i] >= '0' && t[i] <= '9') {
            i++;
            fracDigits++;
        }
    }
    if (intDigits + fracDigits == 0) return nan;
    bool negExp = false;
    if (i < t.size() && (t[i] == 'e' || t[i] == 'E')) {
        size_t j = i + 1;
        if (j < t.size() && (t[j] == '+' || t[j] == '-')) {
            negExp = t[j] == '-';
            j++;
        }
        size_t expDigits = 0;
        while (j < t.size() && t[j] >= '0' && t[j] <= '9') {
            j++;
            expDigits++;
        }
        if (expDigits == 0) return nan;
        i = j;
    }
    if (i != t.size()) return nan;
    double v = 0;
    const auto r = std::from_chars(t.data() + start, t.data() + t.size(), v, std::chars_format::general);
    if (r.ec == std::errc::result_out_of_range) {
        v = negExp ? 0.0 : std::numeric_limits<double>::infinity();
    } else if (r.ec != std::errc() || r.ptr != t.data() + t.size()) {
        return nan;
    }
    return neg ? -v : v;
}

size_t spaceAt(const std::string& s, size_t pos) {
    if (pos >= s.size()) return 0;
    size_t len = 1;
    const uint32_t cp = decodeUtf8(s, pos, len);
    return isJsSpaceCp(cp) ? len : 0;
}

std::string trim(const std::string& s) {
    size_t a = 0;
    while (a < s.size()) {
        const size_t l = spaceAt(s, a);
        if (!l) break;
        a += l;
    }
    std::string rest = s.substr(a);
    return trimEnd(rest);
}

std::string trimEnd(const std::string& s) {
    // Ende der letzten Nicht-Leerraum-Folge suchen (vorwaerts, wegen UTF-8)
    size_t end = 0, i = 0;
    while (i < s.size()) {
        const size_t l = spaceAt(s, i);
        if (l) {
            i += l;
        } else {
            size_t len = 1;
            decodeUtf8(s, i, len);
            i += len;
            end = i;
        }
    }
    return s.substr(0, end);
}

std::string collapseSpaces(const std::string& s) {
    std::string out;
    size_t i = 0;
    bool inSpace = false;
    while (i < s.size()) {
        const size_t l = spaceAt(s, i);
        if (l) {
            if (!inSpace) out += ' ';
            inSpace = true;
            i += l;
        } else {
            size_t len = 1;
            decodeUtf8(s, i, len);
            out.append(s, i, len);
            i += len;
            inSpace = false;
        }
    }
    return out;
}

std::string sliceUtf16(const std::string& s, size_t n) {
    size_t units = 0, i = 0;
    while (i < s.size()) {
        size_t len = 1;
        const uint32_t cp = decodeUtf8(s, i, len);
        const size_t u = cp > 0xFFFF ? 2 : 1;
        if (units + u > n) break;
        units += u;
        i += len;
    }
    return s.substr(0, i);
}

std::string lowerAscii(const std::string& s) {
    std::string out = s;
    for (char& c : out) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return out;
}

void appendJsonString(std::string& out, const std::string& s) {
    static const char* hex = "0123456789abcdef";
    out += '"';
    for (const char ch : s) {
        const unsigned char c = static_cast<unsigned char>(ch);
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    out += "\\u00";
                    out += hex[c >> 4];
                    out += hex[c & 15];
                } else {
                    out += ch;
                }
        }
    }
    out += '"';
}

std::string hashText(const std::string& s) {
    uint32_t h = 0x811c9dc5u;
    auto mix = [&h](uint32_t unit) {
        h ^= unit;
        h *= 0x01000193u;
    };
    size_t i = 0;
    while (i < s.size()) {
        size_t len = 1;
        const uint32_t cp = decodeUtf8(s, i, len);
        if (cp > 0xFFFF) {
            const uint32_t v = cp - 0x10000;
            mix(0xD800 + (v >> 10));
            mix(0xDC00 + (v & 0x3FF));
        } else {
            mix(cp);
        }
        i += len;
    }
    char buf[16];
    std::snprintf(buf, sizeof buf, "%08x", h);
    return buf;
}

}  // namespace js
}  // namespace tama
