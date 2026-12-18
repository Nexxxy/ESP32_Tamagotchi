#include "tools/pcsim/script.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <regex>

#include "src/platform/pchost.h"
#include "tools/pcsim/shot.h"

namespace pcsim {

namespace {

constexpr uint32_t kTapMs = 150;  // how long a "press" holds the keys down (debounce needs 30 ms)

std::vector<std::string> g_log;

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

bool logMatches(const std::string& pattern) {
    std::regex re(pattern, std::regex::ECMAScript);
    for (const std::string& line : g_log) {
        if (std::regex_search(line, re)) return true;
    }
    return false;
}

}  // namespace

void recordLogLine(const char* line) { g_log.emplace_back(line); }

bool Script::load(const std::string& path, std::string& err) {
    std::ifstream in(pchost::resolveInputPath(path));
    if (!in) {
        err = "cannot read " + path;
        return false;
    }
    std::string raw;
    int lineNo = 0;
    while (std::getline(in, raw)) {
        ++lineNo;
        const size_t hash = raw.find('#');
        const std::string line = trim(hash == std::string::npos ? raw : raw.substr(0, hash));
        if (line.empty()) continue;
        std::string cmd, rest;
        splitWord(line, cmd, rest);
        auto bad = [&](const char* why) {
            err = path + ":" + std::to_string(lineNo) + ": " + why + ": " + line;
            return false;
        };
        Op op;
        op.line = lineNo;
        if (cmd == "wait") {
            op.kind = Kind::Wait;
            if (!parseTime(rest, op.ms)) return bad("wait needs a time (2s, 300ms)");
            ops_.push_back(op);
        } else if (cmd == "press" || cmd == "hold") {
            std::string keysText, timeText;
            splitWord(rest, keysText, timeText);
            uint8_t keys = 0;
            if (!parseKeys(keysText, keys)) return bad("keys must be L, M, R or a combination like L+R");
            uint32_t ms = kTapMs;
            if (cmd == "hold" && !parseTime(timeText, ms)) return bad("hold needs keys and a time");
            if (cmd == "press" && !timeText.empty()) return bad("press takes only the keys");
            Op down = op, wait = op, up = op;
            down.kind = Kind::KeyDown;
            down.keys = keys;
            wait.kind = Kind::Wait;
            wait.ms = ms;
            up.kind = Kind::KeyUp;
            up.keys = keys;
            ops_.push_back(down);
            ops_.push_back(wait);
            ops_.push_back(up);
        } else if (cmd == "cmd") {
            op.kind = Kind::Cmd;
            op.text = rest;
            ops_.push_back(op);
        } else if (cmd == "shot") {
            if (rest.empty()) return bad("shot needs a file name");
            op.kind = Kind::Shot;
            op.text = rest;
            ops_.push_back(op);
        } else if (cmd == "expect") {
            std::string what, spec;
            splitWord(rest, what, spec);
            if (what != "log" && what != "nolog") return bad("expect log|nolog <regex>");
            op.kind = what == "log" ? Kind::ExpectLog : Kind::ExpectNoLog;
            const size_t within = spec.rfind(" within ");
            if (within != std::string::npos && op.kind == Kind::ExpectLog) {
                if (!parseTime(trim(spec.substr(within + 8)), op.ms)) return bad("bad time after within");
                spec = trim(spec.substr(0, within));
            }
            if (spec.empty()) return bad("expect needs a regular expression");
            try {
                std::regex check(spec, std::regex::ECMAScript);
            } catch (const std::regex_error&) {
                return bad("invalid regular expression");
            }
            op.text = spec;
            ops_.push_back(op);
        } else {
            return bad("unknown command");
        }
    }
    return true;
}

std::string Script::shotPath(const std::string& name) const {
    const bool absolute = (name.size() >= 2 && name[1] == ':') || name[0] == '/' || name[0] == '\\';
    return absolute || shotDir_.empty() ? name : shotDir_ + "/" + name;
}

void Script::fail(const Op& op, const char* what) {
    std::fprintf(stderr, "script: FAIL line %d: %s (%s)\n", op.line, what, op.text.c_str());
    failed_ = true;
}

bool Script::step() {
    if (failed_) return true;
    for (;;) {
        const uint64_t now = pchost::nowUs();
        if (pc_ >= ops_.size()) return true;
        const Op& op = ops_[pc_];
        if (waiting_) {
            if (op.kind == Kind::ExpectLog) {
                if (logMatches(op.text)) {
                    waiting_ = false;
                    ++pc_;
                    continue;
                }
                if (now >= until_) {
                    fail(op, "expected log line did not appear in time");
                    return true;
                }
                return false;
            }
            if (now < until_) return false;
            waiting_ = false;
            ++pc_;
            continue;
        }
        switch (op.kind) {
            case Kind::KeyDown:
                for (int i = 0; i < 3; ++i) {
                    if ((op.keys & (1u << i)) != 0) pchost::setKey(i, true);
                }
                break;
            case Kind::KeyUp:
                for (int i = 0; i < 3; ++i) {
                    if ((op.keys & (1u << i)) != 0) pchost::setKey(i, false);
                }
                break;
            case Kind::Cmd: pchost::pushConsoleLine(op.text); break;
            case Kind::Shot:
                if (!saveScreenshot(shotPath(op.text))) {
                    fail(op, "screenshot not written");
                    return true;
                }
                std::fprintf(stderr, "script: screenshot %s\n", shotPath(op.text).c_str());
                break;
            case Kind::ExpectNoLog:
                if (logMatches(op.text)) {
                    fail(op, "a log line matches that must not");
                    return true;
                }
                break;
            case Kind::ExpectLog:
                if (!logMatches(op.text)) {
                    if (op.ms == 0) {
                        fail(op, "expected log line not found");
                        return true;
                    }
                    waiting_ = true;
                    until_ = now + static_cast<uint64_t>(op.ms) * 1000;
                    if (pchost::isVirtual()) pchost::setDeadlineUs(until_);
                    return false;
                }
                break;
            case Kind::Wait:
                waiting_ = true;
                until_ = now + static_cast<uint64_t>(op.ms) * 1000;
                if (pchost::isVirtual()) pchost::setDeadlineUs(until_);
                if (op.ms == 0) continue;  // handled by the waiting branch at once
                return false;
        }
        ++pc_;
    }
}

}  // namespace pcsim
