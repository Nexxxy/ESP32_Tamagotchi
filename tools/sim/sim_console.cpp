// pflege_sim --console: Gastgeber der Kern-Konsole auf dem PC.

#include "tools/sim/sim_console.h"

#include <cstring>
#include <string>

#include "src/core/rng/rng.h"
#include "tools/sim/config.h"
#include "tools/sim/jsfmt.h"

namespace tama {
namespace sim {

double* ConfigHost::balanceParam(SimConfig& cfg, const char* path) {
    const schema::Param* e = findParam(path);
    if (!e || !e->num) return nullptr;
    double* p = e->num(cfg);
    const char* b = reinterpret_cast<const char*>(&cfg.bal);
    const char* q = reinterpret_cast<const char*>(p);
    return (q >= b && q < b + sizeof(Balance)) ? p : nullptr;
}

console::Host::SetResult ConfigHost::setParam(const char* name, const char* value, char* msg, size_t msgLen) {
    double* p = balanceParam(cfg_, name);
    if (!p) return kSetUnknown;
    const schema::Param* e = findParam(name);
    double v = 0;
    bool ok = false;
    if (e->type == schema::Type::Time && std::strchr(value, ':')) {
        int32_t m = 0;
        ok = console::parseClock(value, m);
        v = m;
    } else {
        ok = console::parseNumber(value, v);
    }
    if (!ok) {
        std::snprintf(msg, msgLen, "%s: Zahl erwartet", name);
        return kSetInvalid;
    }
    if (!(v >= e->min && v <= e->max)) {
        std::snprintf(msg, msgLen, "%s: ausserhalb %s..%s", name, js::numberToString(e->min).c_str(),
                      js::numberToString(e->max).c_str());
        return kSetInvalid;
    }
    *p = v;
    return kSetOk;
}

bool ConfigHost::getParam(const char* name, bool exact, char* out, size_t outLen) {
    double* p = balanceParam(cfg_, name);
    if (!p) return false;
    char tmp[console::kNumberMax];
    console::formatNumber(*p, exact, tmp);
    std::snprintf(out, outLen, "%s", tmp);
    return true;
}

int runConsole(SimConfig& cfg, std::FILE* in, std::FILE* out) {
    FileOutput o(out);
    ConfigHost host(cfg);
    console::Console con(cfg.bal, o, &host);
    con.setSeed(rng::seedFor(cfg.sim.simulation.seed, 0));
    con.setStartClock(static_cast<int32_t>(cfg.sim.simulation.start_uhrzeit));
    std::string line;
    char buf[4096];
    while (std::fgets(buf, sizeof buf, in)) {
        line += buf;
        if (line.empty() || (line.back() != '\n' && !std::feof(in))) continue;  // Rest der Zeile folgt
        while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) line.pop_back();
        con.execute(line.c_str());  // zu lange Zeilen meldet die Konsole selbst
        line.clear();
        std::fflush(out);
    }
    if (!line.empty()) {
        con.execute(line.c_str());
        std::fflush(out);
    }
    return 0;
}

}  // namespace sim
}  // namespace tama
