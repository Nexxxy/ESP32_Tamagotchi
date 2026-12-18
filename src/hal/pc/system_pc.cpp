// PC simulator version of the system module: the NVS is a text file (<state folder>/nvs.txt, lines "namespace/key=value", default
// folder _build/pcsim, see pchost::stateDir()); the boot counter is kept in it like in the flash. The reset reason is POWERON for
// the first start and SW after the command "reboot" (the simulator starts itself again, pchost::restartProcess()).
#include "src/hal/system.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <string>

#include <Log/Log.h>

#include "src/platform/pchost.h"

namespace sys {

namespace {

constexpr const char* kKeyBoot = "system/boot";

struct State {
    bool done = false;
    bool nvsOk = false;
    uint32_t bootId = 0;
    bool bootIdFromNvs = false;
};

State g;

std::string nvsPath() { return pchost::stateDir() + "/nvs.txt"; }

std::map<std::string, std::string> load() {
    std::map<std::string, std::string> kv;
    std::ifstream in(nvsPath());
    std::string line;
    while (std::getline(in, line)) {
        const size_t eq = line.find('=');
        if (eq != std::string::npos) kv[line.substr(0, eq)] = line.substr(eq + 1);
    }
    return kv;
}

bool store(const std::map<std::string, std::string>& kv) {
    std::ofstream out(nvsPath(), std::ios::trunc);
    for (const auto& e : kv) out << e.first << '=' << e.second << '\n';
    return static_cast<bool>(out);
}

// Counts this boot in the emulated NVS.
bool countBoot() {
    std::map<std::string, std::string> kv = load();
    uint32_t v = 0;
    auto it = kv.find(kKeyBoot);
    if (it != kv.end()) v = static_cast<uint32_t>(std::strtoul(it->second.c_str(), nullptr, 10));
    ++v;
    if (v == 0) v = 1;  // wrapped: 0 stays reserved for "unknown"
    kv[kKeyBoot] = std::to_string(v);
    if (!store(kv)) return false;
    g.bootId = v;
    return true;
}

}  // namespace

void init() {
    if (g.done) return;
    g.done = true;
    g.nvsOk = !pchost::stateDir().empty();
    if (g.nvsOk && countBoot()) {
        g.bootIdFromNvs = true;
    } else {
        g.bootId = static_cast<uint32_t>(std::rand()) | 1u;
        Log::warn << "sys: boot counter not available (NVS), using a random boot id " << static_cast<unsigned long>(g.bootId) << Log::endd;
    }
}

bool nvsReady() {
    init();
    return g.nvsOk;
}

uint32_t bootId() {
    init();
    return g.bootId;
}

bool bootIdFromNvs() {
    init();
    return g.bootIdFromNvs;
}

int resetReason() { return pchost::resetReason(); }

const char* resetReasonName(int reason) {
    switch (reason) {  // values of esp_reset_reason_t (IDF 4.4)
        case 0: return "ESP_RST_UNKNOWN";
        case 1: return "ESP_RST_POWERON";
        case 2: return "ESP_RST_EXT";
        case 3: return "ESP_RST_SW";
        case 4: return "ESP_RST_PANIC";
        case 5: return "ESP_RST_INT_WDT";
        case 6: return "ESP_RST_TASK_WDT";
        case 7: return "ESP_RST_WDT";
        case 8: return "ESP_RST_DEEPSLEEP";
        case 9: return "ESP_RST_BROWNOUT";
        case 10: return "ESP_RST_SDIO";
    }
    return "ESP_RST_?";
}

void restart() { pchost::restartProcess(pchost::headless()); }

}  // namespace sys
