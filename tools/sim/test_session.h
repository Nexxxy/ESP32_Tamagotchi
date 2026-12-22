// Test helper: a console with a configuration (Session), shared by the console, save data, off time and level Leicht tests.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "src/core/console/console.h"
#include "tools/sim/config.h"
#include "tools/sim/sim_console.h"
#include "tools/sim/test_util.h"

namespace tama {
namespace test {

// Konsole mit Konfiguration; send() liefert alle Ausgabezeilen eines Befehls.
class Session {
public:
    Session() : host_(cfg_), con_(cfg_.bal, out_, &host_) {}

    std::vector<std::string> send(const std::string& cmd) {
        out_.text.clear();
        con_.execute(cmd.c_str());
        std::vector<std::string> lines;
        size_t p = 0;
        while (p < out_.text.size()) {
            const size_t nl = out_.text.find('\n', p);
            lines.push_back(out_.text.substr(p, nl - p));
            p = nl + 1;
        }
        return lines;
    }
    // Letzte Zeile (Antwort) eines Befehls; prueft, dass es genau eine Antwortzeile gibt.
    std::string reply(const std::string& cmd) {
        const std::vector<std::string> lines = send(cmd);
        int answers = 0;
        for (const std::string& l : lines) answers += startsWith(l, "> ") ? 1 : 0;
        check(answers == 1 && !lines.empty() && startsWith(lines.back(), "> "), "genau eine Antwort am Ende: " + cmd);
        return lines.empty() ? std::string() : lines.back();
    }
    bool ok(const std::string& cmd) { return startsWith(reply(cmd), "> ok"); }
    bool err(const std::string& cmd, const std::string& sub = "") {
        const std::string r = reply(cmd);
        return startsWith(r, "> err") && contains(r, sub);
    }
    console::Console& con() { return con_; }
    const game::Pet& pet() const { return con_.pet(); }
    // Everything written since the last send()/take(), and clears it (for calls that bypass execute()).
    std::string take() {
        std::string t;
        t.swap(out_.text);
        return t;
    }

private:
    struct Sink : console::Output {
        std::string text;
        virtual ~Sink() = default;
        void write(const char* d, size_t n) override { text.append(d, n); }
    };
    SimConfig cfg_;
    sim::ConfigHost host_;
    Sink out_;
    console::Console con_;
};

// Value of "key=" in a reply line ("" if missing).
inline std::string field(const std::string& line, const std::string& key) {
    const std::string k = " " + key + "=";
    const size_t p = line.find(k);
    if (p == std::string::npos) return "";
    const size_t s = p + k.size();
    const size_t e = line.find(' ', s);
    return line.substr(s, e == std::string::npos ? std::string::npos : e - s);
}

inline int32_t fieldInt(const std::string& line, const std::string& key) {
    int32_t v = -999999;
    console::parseI32(field(line, key).c_str(), v);
    return v;
}

}  // namespace test
}  // namespace tama
