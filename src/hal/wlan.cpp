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
#include <Log/Log.h>

#include <atomic>
#include <cctype>
#include <cstring>

#include "src/core/cmdline/cmdline.h"
#include "src/hal/system.h"

namespace wlan {

namespace {

constexpr const char* kNvsNamespace = "wlan";
constexpr const char* kKeySsid = "ssid";
constexpr const char* kKeyPass = "pass";
constexpr size_t kSsidMax = 32;   // 802.11 limit
constexpr size_t kPassMax = 64;   // 8..63 characters: WPA2 passphrase; exactly 64 hex digits: raw PSK
constexpr size_t kPassPhraseMax = 63;
constexpr int kMaxRetries = 3;    // attempts to the access point before the connect is given up
constexpr EventBits_t kBitGotIp = BIT0;    // set on an IP address, cleared again on a disconnect (= "connected")
constexpr EventBits_t kBitFailed = BIT1;

struct Credentials {
    char ssid[kSsidMax + 1];
    char pass[kPassMax + 1];
};

// State of the main task only: the event handler never touches it.
struct State {
    bool up = false;                // WiFi initialised and started, handlers registered
    bool netifInited = false;       // esp_netif_init() done (cannot be undone)
    bool ownEventLoop = false;      // we created the default event loop
    EventGroupHandle_t events = nullptr;   // the handler gets the handle as its argument
    esp_netif_t* netif = nullptr;
    esp_event_handler_instance_t wifiHandler = nullptr;
    esp_event_handler_instance_t ipHandler = nullptr;
};

// The only state shared with the event handler (runs in the event loop task), besides the bits of the event group.
// The main task sets `connecting`, the handler counts `retries` and reports `lastReason` and `ipAddr`; the main task reads
// the latter two only after the event bits (kBitGotIp / kBitFailed) signalled the end of the attempt.
struct Shared {
    std::atomic<bool> connecting{false};
    std::atomic<int> retries{0};
    std::atomic<int> lastReason{0};     // wifi_err_reason_t of the last STA_DISCONNECTED event (0 = none yet)
    std::atomic<uint32_t> ipAddr{0};    // network byte order = first octet in the lowest byte
};

State g;
Shared sh;

// IP address obtained and still held (the handler clears the bit on a disconnect).
bool isConnected() { return g.events != nullptr && (xEventGroupGetBits(g.events) & kBitGotIp) != 0; }

// Passphrase of 0 (open network) to 63 characters, or a raw PSK of exactly 64 hex digits.
bool passValid(const char* pass) {
    const size_t len = strlen(pass);
    if (len <= kPassPhraseMax) return true;
    if (len != kPassMax) return false;
    for (size_t i = 0; i < len; ++i) {
        if (!isxdigit(static_cast<unsigned char>(pass[i]))) return false;
    }
    return true;
}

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

// Event handler (event loop task). `arg` is the event group of the attempt; the handler talks to the main task only through
// its bits and the atomics in `sh`, never through `g`.
void onEvent(void* arg, esp_event_base_t base, int32_t id, void* data) {
    EventGroupHandle_t events = static_cast<EventGroupHandle_t>(arg);
    if (base == WIFI_EVENT) {
        if (id == WIFI_EVENT_STA_START) {
            esp_wifi_connect();
        } else if (id == WIFI_EVENT_STA_DISCONNECTED) {
            xEventGroupClearBits(events, kBitGotIp);
            if (!sh.connecting.load()) return;
            if (data != nullptr) sh.lastReason.store(static_cast<const wifi_event_sta_disconnected_t*>(data)->reason);
            if (sh.retries.fetch_add(1) + 1 < kMaxRetries) {
                esp_wifi_connect();
            } else {
                xEventGroupSetBits(events, kBitFailed);
            }
        }
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        const ip_event_got_ip_t* ev = static_cast<const ip_event_got_ip_t*>(data);
        sh.ipAddr.store(ev->ip_info.ip.addr);
        xEventGroupSetBits(events, kBitGotIp);
    }
}

// ---- credentials in the NVS -----------------------------------------------------------------------------------------

bool loadCredentials(Credentials& c) {
    if (!sys::nvsReady()) return false;   // the NVS is initialised once by the system module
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
    if (!sys::nvsReady()) return false;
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
    if (tooLong || !passValid(pass)) {
        Log::warn << "WLAN: Passwort zu lang (max. " << ul(kPassPhraseMax) << " Zeichen, oder genau " << ul(kPassMax)
                  << " Hex-Ziffern als PSK), abgebrochen" << Log::endd;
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
    sh.connecting.store(false);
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
}

// Brings WiFi up as station and waits for an IP address. False (everything stopped again) on any failure or timeout.
bool connectTo(const Credentials& c) {
    esp_log_level_set("wifi", ESP_LOG_WARN);   // the driver is chatty at info level
    esp_log_level_set("phy_init", ESP_LOG_WARN);
    esp_log_level_set("esp_netif_handlers", ESP_LOG_WARN);

    Log::info << "WLAN: connecting to '" << c.ssid << "' ..." << Log::endd;
    sh.retries.store(0);
    sh.lastReason.store(0);
    sh.ipAddr.store(0);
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
    cfg.nvs_enable = 0;   // the driver keeps its configuration in RAM only (the credentials live in our own NVS namespace)
    if (g.netif == nullptr || esp_wifi_init(&cfg) != ESP_OK) {
        if (g.netif != nullptr) esp_netif_destroy_default_wifi(g.netif);
        g.netif = nullptr;
        stopWifi();
        return false;
    }
    g.up = true;

    wifi_config_t wc = {};
    // ssid[32] / password[64] need no terminating NUL: a 32 character SSID and a 64 digit raw PSK fit completely.
    memcpy(wc.sta.ssid, c.ssid, strnlen(c.ssid, sizeof(wc.sta.ssid)));
    memcpy(wc.sta.password, c.pass, strnlen(c.pass, sizeof(wc.sta.password)));
    wc.sta.threshold.authmode = c.pass[0] == '\0' ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA_PSK;   // minimum: WPA, WPA2/WPA3 accepted
    wc.sta.pmf_cfg.capable = true;
    wc.sta.pmf_cfg.required = false;

    sh.connecting.store(true);
    const bool ok = esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &onEvent, g.events, &g.wifiHandler) == ESP_OK &&
                    esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &onEvent, g.events, &g.ipHandler) == ESP_OK &&
                    esp_wifi_set_mode(WIFI_MODE_STA) == ESP_OK && esp_wifi_set_config(WIFI_IF_STA, &wc) == ESP_OK && esp_wifi_start() == ESP_OK;
    if (!ok) {
        stopWifi();
        return false;
    }

    const EventBits_t bits = xEventGroupWaitBits(g.events, kBitGotIp | kBitFailed, pdFALSE, pdFALSE,
                                                 pdMS_TO_TICKS(static_cast<uint32_t>(APP_WLAN_CONNECT_TIMEOUT_S) * 1000));
    sh.connecting.store(false);
    if ((bits & kBitGotIp) == 0) {
        const int reason = sh.lastReason.load();
        auto& out = Log::warn << "WLAN: connecting to '" << c.ssid << "' failed" << ((bits & kBitFailed) ? " (refused" : " (timeout");
        if (reason != 0) out << ", reason " << reason << " " << reasonName(reason);
        out << ")" << Log::endd;
        stopWifi();
        return false;
    }
    const uint32_t addr = sh.ipAddr.load();   // network byte order = first octet in the lowest byte
    Log::info << "WLAN: connected, ip=" << ((addr >> 0) & 0xFFu) << "." << ((addr >> 8) & 0xFFu) << "." << ((addr >> 16) & 0xFFu) << "."
              << ((addr >> 24) & 0xFFu) << " heap=" << freeHeap() << Log::endd;
    return true;
}

}  // namespace

bool Link::available() { return true; }

bool Link::connected() { return isConnected(); }

bool Link::acquire(bool interactive) {
    if (isConnected()) return true;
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
    const bool ok = connectTo(c);
    if (!ok) {
        Log::info << "WLAN: connecting to '" << c.ssid << "' failed, the entered credentials are not stored" << Log::endd;
    } else if (!storeCredentials(c)) {
        Log::warn << "WLAN: storing the credentials in the NVS failed" << Log::endd;
    } else {
        Log::info << "WLAN: SSID '" << c.ssid << "' stored in the NVS" << Log::endd;
    }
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
