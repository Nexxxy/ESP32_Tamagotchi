// System module (namespace sys): the platform services of the firmware that are neither display, buttons, power nor
// network: the reason of the last reset, a boot counter, the restart, and the one place that makes sure the NVS is
// initialised. Other modules (src/timekeeping, src/commands, src/hal/wlan) use this instead of calling the IDF directly.
//
// NVS: init() initialises the flash storage once (the Arduino core already does it before setup(); then it only confirms,
// and if the storage is broken it is erased and set up again, like the core does). Whoever opens an NVS namespace calls
// nvsReady() first; the namespaces in use are "system" (this module: key "boot") and "wlan" (src/hal/wlan: "ssid", "pass") and "game" (src/hal/storage: "save", "level").
#pragma once

#include <cstdint>

namespace sys {

// Initialises the module once (NVS, boot counter); later calls do nothing. Called early from app::boot() after the logger
// is up (it logs a warning if something fails); every function below calls it by itself if it was not done yet.
void init();

// True if the NVS is initialised and usable.
bool nvsReady();

// Identifies this boot: a counter in the NVS (namespace "system", key "boot") that is increased and written once per boot,
// so it grows from boot to boot. Never 0 (0 means "unknown" in time stamps; the counter skips it when it wraps). If the NVS
// does not work, a random number (never 0) is used instead and a warning is logged once; bootIdFromNvs() tells which one it is.
uint32_t bootId();
// True if bootId() comes from the counter in the NVS, false if it is the random fallback.
bool bootIdFromNvs();

// Reason of the last reset: the value of esp_reset_reason_t of the IDF and its name ("ESP_RST_POWERON", "ESP_RST_SW",
// "ESP_RST_PANIC", ...; "ESP_RST_?" for a value that is not known).
int resetReason();
const char* resetReasonName(int reason);
inline const char* resetReasonName() { return resetReasonName(resetReason()); }

// Restarts the chip (software reset, reset reason ESP_RST_SW). Does not return. The caller flushes pending output first.
[[noreturn]] void restart();

}  // namespace sys
