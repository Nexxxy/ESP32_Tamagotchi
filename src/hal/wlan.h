// WLAN module (namespace wlan): the network connection of the firmware (e.g. for NTP in src/timekeeping), on the
// IDF WiFi driver (station mode) directly; the Arduino WiFi library is not part of the vendored core.
//
// APP_WLAN_STATUS (per-machine setting, see h/app_config.h): 0 = disabled, WLAN is never initialised and available() is false; 1 = enabled.
//
// Enabled: the radio and the WiFi stack are only up while somebody has requested the connection: acquire() initialises
// and connects, release() disconnects, stops and de-initialises WiFi again so the heap is given back. Credentials
// (SSID, password) live in the NVS (namespace "wlan", keys "ssid" and "pass"), never in the image and never in the log.
// If they are missing or the connection fails and the request is interactive, acquire() blocks up to
// APP_WLAN_PROMPT_S seconds per input waiting on the serial port for the SSID and then the password (an empty SSID
// cancels, an empty password means an open network), stores them in the NVS and tries once more; without input it
// returns false and the firmware goes on without WLAN. An unattended (non-interactive) request never prompts.
#pragma once

namespace wlan {

class Link final {
public:
    // False if the connection can never be requested (disabled in the build); acquire() must not be called then.
    bool available();
    // Brings the connection up and blocks until it is usable or fails. `interactive` allows asking the user for missing
    // credentials (blocking); it is false for unattended background use. True if connected.
    bool acquire(bool interactive);
    // Gives the connection back (switches the radio off). Harmless if it is not up.
    void release();
    // True while the connection is up.
    bool connected();
};

// The one connection of the firmware.
Link& link();

}  // namespace wlan
