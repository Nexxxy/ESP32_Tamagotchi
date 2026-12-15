#include "src/hal/wlan.h"

#include "app_config.h"  // APP_WLAN_* (h/app_config.h)

#if APP_WLAN_STATUS

#include <Arduino.h>
#include <esp_event.h>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_netif.h>
#include <esp_system.h>
#include <esp_wifi.h>
#include <esp_wifi_default.h>
#include <freertos/FreeRTOS.h>
#include <freertos/event_groups.h>
#include <nvs.h>
#include <nvs_flash.h>
#include <Log/Log.h>

#include <cstring>

#include "src/core/cmdline/cmdline.h"

namespace wlan {

namespace {

constexpr const char* kNvsNamespace = "wlan";
constexpr const char* kKeySsid = "ssid";
constexpr const char* kKeyPass = "pass";
constexpr size_t kSsidMax = 32;   // 802.11 limit
constexpr size_t kPassMax = 63;   // WPA2 passphrase limit
constexpr int kMaxRetries = 3;    // attempts to the access point before the connect is given up
constexpr EventBits_t kBitGotIp = BIT0;
constexpr EventBits_t kBitFailed = BIT1;

struct Credentials {
    char ssid[kSsidMax + 1];
    char pass[kPassMax + 1];
};

struct State {
    bool up = false;                // WiFi initialised and started, handlers registered
    bool connected = false;         // IP address obtained
    bool netifInited = false;       // esp_netif_init() done (cannot be undone)
    bool ownEventLoop = false;      // we created the default event loop
    volatile bool connecting = false;
    volatile int retries = 0;
    volatile int lastReason = 0;    // wifi_err_reason_t of the last STA_DISCONNECTED event (0 = none yet)
    EventGroupHandle_t events = nullptr;
    esp_netif_t* netif = nullptr;
    esp_event_handler_instance_t wifiHandler = nullptr;
    esp_event_handler_instance_t ipHandler = nullptr;
    uint8_t ip[4] = {0, 0, 0, 0};
};

State g;

unsigned long ul(size_t v) { return static_cast<unsigned long>(v); }

unsigned long freeHeap() { return static_cast<unsigned long>(esp_get_free_heap_size()); }

// Short name of a wifi_err_reason_t (IDF 4.4) for the log; "?" for codes not listed.
const char* reasonName(int reason) {
    switch (reason) {
        case WIFI_REASON_UNSPECIFIED: return "UNSPECIFIED";
        case WIFI_REASON_AUTH_EXPIRE: return "AUTH_EXPIRE";
        case WIFI_REASON_AUTH_LEAVE: return "AUTH_LEAVE";
        case WIFI_REASON_ASSOC_EXPIRE: return "ASSOC_EXPIRE";
        case WIFI_REASON_ASSOC_TOOMANY: return "ASSOC_TOOMANY";
        case WIFI_REASON_NOT_AUTHED: return "NOT_AUTHED";
        case WIFI_REASON_NOT_ASSOCED: return "NOT_ASSOCED";
        case WIFI_REASON_ASSOC_LEAVE: return "ASSOC_LEAVE";
        case WIFI_REASON_ASSOC_NOT_AUTHED: return "ASSOC_NOT_AUTHED";
        case WIFI_REASON_IE_INVALID: return "IE_INVALID";
        case WIFI_REASON_MIC_FAILURE: return "MIC_FAILURE";
        case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT: return "4WAY_HANDSHAKE_TIMEOUT";
        case WIFI_REASON_GROUP_KEY_UPDATE_TIMEOUT: return "GROUP_KEY_UPDATE_TIMEOUT";
        case WIFI_REASON_IE_IN_4WAY_DIFFERS: return "IE_IN_4WAY_DIFFERS";
        case WIFI_REASON_GROUP_CIPHER_INVALID: return "GROUP_CIPHER_INVALID";
        case WIFI_REASON_PAIRWISE_CIPHER_INVALID: return "PAIRWISE_CIPHER_INVALID";
        case WIFI_REASON_AKMP_INVALID: return "AKMP_INVALID";
        case WIFI_REASON_UNSUPP_RSN_IE_VERSION: return "UNSUPP_RSN_IE_VERSION";
        case WIFI_REASON_INVALID_RSN_IE_CAP: return "INVALID_RSN_IE_CAP";
        case WIFI_REASON_802_1X_AUTH_FAILED: return "802_1X_AUTH_FAILED";
        case WIFI_REASON_CIPHER_SUITE_REJECTED: return "CIPHER_SUITE_REJECTED";
        case WIFI_REASON_BEACON_TIMEOUT: return "BEACON_TIMEOUT";
        case WIFI_REASON_NO_AP_FOUND: return "NO_AP_FOUND";
        case WIFI_REASON_AUTH_FAIL: return "AUTH_FAIL";
        case WIFI_REASON_ASSOC_FAIL: return "ASSOC_FAIL";
        case WIFI_REASON_HANDSHAKE_TIMEOUT: return "HANDSHAKE_TIMEOUT";
        case WIFI_REASON_CONNECTION_FAIL: return "CONNECTION_FAIL";
        case WIFI_REASON_AP_TSF_RESET: return "AP_TSF_RESET";
        case WIFI_REASON_ROAMING: return "ROAMING";
        default: return "?";
    }
}

void onEvent(void*, esp_event_base_t base, int32_t id, void* data) {
    if (base == WIFI_EVENT) {
        if (id == WIFI_EVENT_STA_START) {
            esp_wifi_connect();
        } else if (id == WIFI_EVENT_STA_DISCONNECTED) {
            g.connected = false;
            if (!g.connecting) return;
            if (data != nullptr) g.lastReason = static_cast<const wifi_event_sta_disconnected_t*>(data)->reason;
            if (++g.retries < kMaxRetries) {
                esp_wifi_connect();
            } else if (g.events != nullptr) {
                xEventGroupSetBits(g.events, kBitFailed);
            }
        }
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        const ip_event_got_ip_t* ev = static_cast<const ip_event_got_ip_t*>(data);
        const uint32_t addr = ev->ip_info.ip.addr;   // network byte order = first octet in the lowest byte
        for (int i = 0; i < 4; ++i) g.ip[i] = static_cast<uint8_t>((addr >> (8 * i)) & 0xFF);
        g.connected = true;
        if (g.events != nullptr) xEventGroupSetBits(g.events, kBitGotIp);
    }
}

// ---- credentials in the NVS -----------------------------------------------------------------------------------------

bool loadCredentials(Credentials& c) {
    nvs_flash_init();   // already done by the Arduino core; returns ESP_OK then
    nvs_handle_t h;
    if (nvs_open(kNvsNamespace, NVS_READONLY, &h) != ESP_OK) return false;
    size_t ssidLen = sizeof(c.ssid);
    size_t passLen = sizeof(c.pass);
    bool ok = nvs_get_str(h, kKeySsid, c.ssid, &ssidLen) == ESP_OK && c.ssid[0] != '\0';
    if (ok && nvs_get_str(h, kKeyPass, c.pass, &passLen) != ESP_OK) c.pass[0] = '\0';   // open network
    nvs_close(h);
    return ok;
}

bool storeCredentials(const Credentials& c) {
    nvs_handle_t h;
    if (nvs_open(kNvsNamespace, NVS_READWRITE, &h) != ESP_OK) return false;
    const bool ok = nvs_set_str(h, kKeySsid, c.ssid) == ESP_OK && nvs_set_str(h, kKeyPass, c.pass) == ESP_OK && nvs_commit(h) == ESP_OK;
    nvs_close(h);
    return ok;
}

// ---- serial prompt (blocking, only for interactive requests) --------------------------------------------------------

// Reads one line from the serial port with the shared line assembler (CR, LF, CR LF and LF CR are one line end; the reader
// of the whole dialog is passed in, so the LF of the previous CR LF is not taken for an empty answer). Returns false on
// timeout (nothing was finished) and on a line that did not fit (`tooLong`). An empty line gives true with an empty string.
// The characters are not echoed and never logged (the password must not show up anywhere).
bool readLine(cmdline::LineReader& reader, char* out, size_t cap, uint32_t timeoutMs, bool& tooLong) {
    tooLong = false;
    const uint32_t start = millis();
    while (millis() - start < timeoutMs) {
        while (Serial.available() > 0) {
            const int c = Serial.read();
            if (c < 0) break;
            if (reader.feed(static_cast<char>(c))) {
                tooLong = reader.truncated() || strlen(reader.line()) + 1 > cap;
                strncpy(out, reader.line(), cap - 1);
                out[cap - 1] = '\0';
                return true;
            }
        }
        delay(10);
    }
    out[0] = '\0';
    return false;
}

void drainSerial() {
    delay(20);   // lets the rest of a line ending of the command that led here (CR LF) arrive
    while (Serial.available() > 0) Serial.read();
}

// Asks for SSID and password. True if both were entered (the SSID not empty).
bool promptCredentials(Credentials& c) {
    const uint32_t ms = static_cast<uint32_t>(APP_WLAN_PROMPT_S) * 1000;
    drainSerial();
    Log::info << "WLAN: SSID eingeben (" << static_cast<unsigned long>(APP_WLAN_PROMPT_S) << " s, Enter ohne Text = abbrechen)" << Log::endd;
    // One reader for the whole dialog: the LF of the CR LF that ended the SSID is swallowed, not read as an empty password.
    cmdline::LineReader reader(cmdline::LineReader::Mode::kPrompt);
    bool tooLong = false;
    char ssid[kSsidMax + 2];
    if (!readLine(reader, ssid, sizeof(ssid), ms, tooLong)) {
        Log::warn << "WLAN: keine Eingabe, weiter ohne WLAN" << Log::endd;
        return false;
    }
    if (ssid[0] == '\0' || tooLong || strlen(ssid) > kSsidMax) {
        Log::warn << "WLAN: SSID leer oder zu lang (max. " << ul(kSsidMax) << "), abgebrochen" << Log::endd;
        return false;
    }
    Log::info << "WLAN: Passwort eingeben (" << static_cast<unsigned long>(APP_WLAN_PROMPT_S) << " s, leer = offenes Netz)" << Log::endd;
    char pass[kPassMax + 2];
    const bool gotPass = readLine(reader, pass, sizeof(pass), ms, tooLong);
    reader.wipe();
    if (!gotPass) {
        Log::warn << "WLAN: keine Eingabe, weiter ohne WLAN" << Log::endd;
        memset(pass, 0, sizeof(pass));
        return false;
    }
    if (tooLong || strlen(pass) > kPassMax) {
        Log::warn << "WLAN: Passwort zu lang (max. " << ul(kPassMax) << "), abgebrochen" << Log::endd;
        memset(pass, 0, sizeof(pass));
        return false;
    }
    strcpy(c.ssid, ssid);
    strcpy(c.pass, pass);
    memset(pass, 0, sizeof(pass));
    return true;
}

// ---- WiFi up and down -----------------------------------------------------------------------------------------------

void stopWifi() {
    g.connecting = false;
    if (g.up) {
        esp_wifi_disconnect();
        esp_wifi_stop();
        if (g.wifiHandler != nullptr) esp_event_handler_instance_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID, g.wifiHandler);
        if (g.ipHandler != nullptr) esp_event_handler_instance_unregister(IP_EVENT, IP_EVENT_STA_GOT_IP, g.ipHandler);
        g.wifiHandler = nullptr;
        g.ipHandler = nullptr;
        esp_wifi_deinit();
        if (g.netif != nullptr) esp_netif_destroy_default_wifi(g.netif);
        g.netif = nullptr;
        g.up = false;
    }
    if (g.ownEventLoop) {
        esp_event_loop_delete_default();
        g.ownEventLoop = false;
    }
    if (g.events != nullptr) {
        vEventGroupDelete(g.events);
        g.events = nullptr;
    }
    g.connected = false;
}

// Brings WiFi up as station and waits for an IP address. False (everything stopped again) on any failure or timeout.
bool connectTo(const Credentials& c) {
    esp_log_level_set("wifi", ESP_LOG_WARN);   // the driver is chatty at info level
    esp_log_level_set("phy_init", ESP_LOG_WARN);
    esp_log_level_set("esp_netif_handlers", ESP_LOG_WARN);

    Log::info << "WLAN: connecting to '" << c.ssid << "' ..." << Log::endd;
    g.retries = 0;
    g.lastReason = 0;
    g.connected = false;
    g.events = xEventGroupCreate();
    if (g.events == nullptr) return false;

    if (!g.netifInited) {
        if (esp_netif_init() != ESP_OK) {
            stopWifi();
            return false;
        }
        g.netifInited = true;
    }
    const esp_err_t loop = esp_event_loop_create_default();
    if (loop == ESP_OK) g.ownEventLoop = true;
    else if (loop != ESP_ERR_INVALID_STATE) {   // INVALID_STATE: the loop exists already (not ours)
        stopWifi();
        return false;
    }

    g.netif = esp_netif_create_default_wifi_sta();
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    if (g.netif == nullptr || esp_wifi_init(&cfg) != ESP_OK) {
        if (g.netif != nullptr) esp_netif_destroy_default_wifi(g.netif);
        g.netif = nullptr;
        stopWifi();
        return false;
    }
    g.up = true;

    wifi_config_t wc = {};
    strncpy(reinterpret_cast<char*>(wc.sta.ssid), c.ssid, sizeof(wc.sta.ssid) - 1);
    strncpy(reinterpret_cast<char*>(wc.sta.password), c.pass, sizeof(wc.sta.password) - 1);
    wc.sta.threshold.authmode = c.pass[0] == '\0' ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA_PSK;   // minimum: WPA, WPA2/WPA3 accepted
    wc.sta.pmf_cfg.capable = true;
    wc.sta.pmf_cfg.required = false;

    g.connecting = true;
    const bool ok = esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &onEvent, nullptr, &g.wifiHandler) == ESP_OK &&
                    esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &onEvent, nullptr, &g.ipHandler) == ESP_OK &&
                    esp_wifi_set_storage(WIFI_STORAGE_RAM) == ESP_OK && esp_wifi_set_mode(WIFI_MODE_STA) == ESP_OK &&
                    esp_wifi_set_config(WIFI_IF_STA, &wc) == ESP_OK && esp_wifi_start() == ESP_OK;
    if (!ok) {
        stopWifi();
        return false;
    }

    const EventBits_t bits = xEventGroupWaitBits(g.events, kBitGotIp | kBitFailed, pdFALSE, pdFALSE,
                                                 pdMS_TO_TICKS(static_cast<uint32_t>(APP_WLAN_CONNECT_TIMEOUT_S) * 1000));
    g.connecting = false;
    if ((bits & kBitGotIp) == 0) {
        const int reason = g.lastReason;
        auto& out = Log::warn << "WLAN: connecting to '" << c.ssid << "' failed" << ((bits & kBitFailed) ? " (refused" : " (timeout");
        if (reason != 0) out << ", reason " << reason << " " << reasonName(reason);
        out << ")" << Log::endd;
        stopWifi();
        return false;
    }
    Log::info << "WLAN: connected, ip=" << static_cast<unsigned int>(g.ip[0]) << "." << static_cast<unsigned int>(g.ip[1]) << "."
              << static_cast<unsigned int>(g.ip[2]) << "." << static_cast<unsigned int>(g.ip[3]) << " heap=" << freeHeap() << Log::endd;
    return true;
}

}  // namespace

bool Link::available() { return true; }

bool Link::connected() { return g.connected; }

bool Link::acquire(bool interactive) {
    if (g.connected) return true;
    stopWifi();   // clean start (a half-open earlier attempt)
    Log::info << "WLAN: on, heap=" << freeHeap() << Log::endd;

    Credentials c = {};
    if (loadCredentials(c)) {
        if (connectTo(c)) return true;
    } else {
        Log::info << "WLAN: no credentials stored" << Log::endd;
    }
    if (!interactive) return false;

    if (!promptCredentials(c)) return false;
    if (!storeCredentials(c)) Log::warn << "WLAN: storing the credentials in the NVS failed" << Log::endd;
    else Log::info << "WLAN: SSID '" << c.ssid << "' stored in the NVS" << Log::endd;
    const bool ok = connectTo(c);
    memset(&c, 0, sizeof(c));
    return ok;
}

void Link::release() {
    const bool wasOn = g.up || g.events != nullptr;
    stopWifi();
    if (wasOn) Log::info << "WLAN: off, heap=" << freeHeap() << Log::endd;
}

Link& link() {
    static Link instance;
    return instance;
}

}  // namespace wlan

#else  // APP_WLAN_STATUS == 0: WLAN is never initialised

namespace wlan {

bool Link::available() { return false; }

bool Link::acquire(bool) { return false; }

void Link::release() {}

bool Link::connected() { return false; }

Link& link() {
    static Link instance;
    return instance;
}

}  // namespace wlan

#endif
