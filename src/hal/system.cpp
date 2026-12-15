#include "src/hal/system.h"

#include <esp_random.h>
#include <esp_system.h>
#include <nvs.h>
#include <nvs_flash.h>
#include <Log/Log.h>

namespace sys {

namespace {

constexpr const char* kNvsNamespace = "system";
constexpr const char* kKeyBoot = "boot";

struct State {
    bool done = false;          // init() ran
    bool nvsOk = false;
    uint32_t bootId = 0;
    bool bootIdFromNvs = false;
};

State g;

unsigned long ul(uint32_t v) { return static_cast<unsigned long>(v); }

// The Arduino core initialises the NVS before setup(); then nvs_flash_init() returns ESP_OK at once. A broken or foreign-version
// storage is erased and set up again (all stored values are lost), like the core does.
bool initNvs() {
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        Log::warn << "sys: NVS cannot be used (" << esp_err_to_name(err) << "), erasing it" << Log::endd;
        err = nvs_flash_erase();
        if (err == ESP_OK) err = nvs_flash_init();
    }
    if (err != ESP_OK) Log::warn << "sys: NVS init failed (" << esp_err_to_name(err) << ")" << Log::endd;
    return err == ESP_OK;
}

// Counts this boot in the NVS. False (g.bootId untouched) on any NVS error.
bool countBoot() {
    nvs_handle_t h;
    if (nvs_open(kNvsNamespace, NVS_READWRITE, &h) != ESP_OK) return false;
    uint32_t v = 0;
    const esp_err_t got = nvs_get_u32(h, kKeyBoot, &v);
    bool ok = got == ESP_OK || got == ESP_ERR_NVS_NOT_FOUND;   // first boot: no counter yet
    if (ok) {
        ++v;
        if (v == 0) v = 1;   // wrapped: 0 stays reserved for "unknown"
        ok = nvs_set_u32(h, kKeyBoot, v) == ESP_OK && nvs_commit(h) == ESP_OK;
    }
    nvs_close(h);
    if (ok) g.bootId = v;
    return ok;
}

}  // namespace

void init() {
    if (g.done) return;
    g.done = true;
    g.nvsOk = initNvs();
    if (g.nvsOk && countBoot()) {
        g.bootIdFromNvs = true;
    } else {
        g.bootId = esp_random() | 1u;   // differs from boot to boot (probably), never 0
        Log::warn << "sys: boot counter not available (NVS), using a random boot id " << ul(g.bootId) << Log::endd;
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

int resetReason() { return static_cast<int>(esp_reset_reason()); }

const char* resetReasonName(int reason) {
    switch (static_cast<esp_reset_reason_t>(reason)) {
        case ESP_RST_POWERON: return "ESP_RST_POWERON";
        case ESP_RST_EXT: return "ESP_RST_EXT";
        case ESP_RST_SW: return "ESP_RST_SW";
        case ESP_RST_PANIC: return "ESP_RST_PANIC";
        case ESP_RST_INT_WDT: return "ESP_RST_INT_WDT";
        case ESP_RST_TASK_WDT: return "ESP_RST_TASK_WDT";
        case ESP_RST_WDT: return "ESP_RST_WDT";
        case ESP_RST_DEEPSLEEP: return "ESP_RST_DEEPSLEEP";
        case ESP_RST_BROWNOUT: return "ESP_RST_BROWNOUT";
        case ESP_RST_SDIO: return "ESP_RST_SDIO";
        case ESP_RST_UNKNOWN: return "ESP_RST_UNKNOWN";
    }
    return "ESP_RST_?";
}

void restart() { esp_restart(); }

}  // namespace sys
