#include "tools/pcsim/script.h"

#include <cstdlib>

#include "src/platform/pchost.h"

namespace pcsim {

std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t')) ++a;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) --b;
    return s.substr(a, b - a);
}

// "2s", "0.5s", "300ms", "2" -> milliseconds.
bool parseTime(const std::string& text, uint32_t& ms) {
    if (text.empty()) return false;
    char* end = nullptr;
    const double v = std::strtod(text.c_str(), &end);
    if (end == text.c_str() || v < 0) return false;
    const std::string unit(end);
    double msv;
    if (unit.empty() || unit == "s") {
        msv = v * 1000.0;
    } else if (unit == "ms") {
        msv = v;
    } else {
        return false;
    }
    ms = static_cast<uint32_t>(msv + 0.5);
    return true;
}

// "L", "m+r", "L+M+R" -> bit mask (bit 0 = L, 1 = M, 2 = R).
bool parseKeys(const std::string& text, uint8_t& mask) {
    mask = 0;
    if (text.empty()) return false;
    for (size_t i = 0; i < text.size(); ++i) {
        if (i % 2 == 1) {
            if (text[i] != '+') return false;
            continue;
        }
        const char c = text[i];
        const int bit = (c == 'L' || c == 'l') ? 0 : (c == 'M' || c == 'm') ? 1 : (c == 'R' || c == 'r') ? 2 : -1;
        if (bit < 0 || (mask & (1u << bit)) != 0) return false;
        mask = static_cast<uint8_t>(mask | (1u << bit));
    }
    return text.size() % 2 == 1;
}

// First word of s (up to a blank) and the trimmed rest.
void splitWord(const std::string& s, std::string& word, std::string& rest) {
    const size_t sp = s.find_first_of(" \t");
    word = s.substr(0, sp);
    rest = sp == std::string::npos ? std::string() : trim(s.substr(sp));
}

std::string keysText(uint8_t mask) {
    std::string out;
    for (int i = 0; i < 3; ++i) {
        if ((mask & (1u << i)) == 0) continue;
        if (!out.empty()) out += '+';
        out += "LMR"[i];
    }
    return out;
}

std::string resolvePath(const std::string& path) { return pchost::resolveInputPath(path); }

}  // namespace pcsim
