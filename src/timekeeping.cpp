#include "src/timekeeping.h"

#include <esp_random.h>
#include <esp_system.h>
#include <Log/Log.h>

#include <WorldTime/Ds3231.h>
#include <WorldTime/Esp32Sntp.h>
#include <WorldTime/Esp32SystemTime.h>
#include <WorldTime/Esp32Timer.h>

#include "app_config.h"
#include "src/hal/wlan.h"

namespace timekeeping {

namespace {

using namespace worldtime;

worldtime::Esp32Timer g_espTime;
worldtime::Esp32SystemTime g_systemTime;
worldtime::Esp32Sntp g_ntp(APP_NTP_SERVER_1, APP_NTP_SERVER_2);

Ds3231::Config rtcConfig() {
    Ds3231::Config c;
    c.port = APP_RTC_I2C_PORT;
    c.sdaPin = APP_RTC_SDA;
    c.sclPin = APP_RTC_SCL;
    c.address = APP_RTC_ADDR;
    c.speedHz = APP_RTC_I2C_HZ;
    c.timeoutMs = APP_RTC_TIMEOUT_MS;
    return c;
}

Ds3231 g_rtc(rtcConfig());

Clock* g_clock = nullptr;

unsigned long ul(uint64_t v) { return static_cast<unsigned long>(v); }

const char* resetName(esp_reset_reason_t r) {
    switch (r) {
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

void localText(char* buf, size_t cap, Seconds utc) {
    const LocalTime lt = toLocal(kEuropeBerlin, utc);
    char t[24];
    formatDateTime(t, sizeof(t), lt.time);
    size_t n = 0;
    for (; t[n] != '\0' && n + 1 < cap; ++n) buf[n] = t[n];
    if (n + 1 < cap) buf[n++] = ' ';
    for (const char* p = lt.name; *p != '\0' && n + 1 < cap; ++p) buf[n++] = *p;
    buf[n] = '\0';
}

const char* wlanSetting() { return APP_WLAN_STATUS ? "enabled" : "disabled"; }

void onEvent(void*, const Event& e) {
    if (e.kind == Event::Kind::SourceChanged) {
        Log::info << "time: source changed " << qualityName(e.from) << " -> " << qualityName(e.to) << Log::endd;
    } else {
        Log::warn << "time: jump " << (e.deltaS >= 0 ? "+" : "") << static_cast<long>(e.deltaS) << " s (" << qualityName(e.from) << " -> "
                  << qualityName(e.to) << ")" << Log::endd;
    }
}

void logReport(const char* what, const SyncReport& r) {
    TimeText t;
    describe(t);
    Log::info << "time: " << what << ": quality=" << qualityName(r.after) << " rtc=" << rtcStateName(r.rtc) << " ntp=" << ntpOutcomeName(r.ntp)
              << (r.rtcWritten ? " rtc_written=yes" : "") << " utc=" << t.utc << " local=" << t.local << " reset=" << resetReasonName()
              << Log::endd;
}

void dailySync(void*) {
    logReport("daily sync", g_clock->sync(false));
}

// Once per APP_RTC_PROBE_INTERVAL_S: a missing RTC is probed (one bus transfer); nothing is logged while it stays missing.
void rtcProbe(void*) {
    SyncReport r;
    if (g_clock->pollRtc(&r)) logReport("rtc found, sync", r);
}

}  // namespace

Clock& clock() { return *g_clock; }

const char* resetReasonName() { return resetName(esp_reset_reason()); }

void describe(TimeText& out) {
    const Now n = g_clock->now();
    out.quality = qualityName(n.quality);
    if (!n.valid()) {
        out.utc[0] = '-';
        out.utc[1] = '\0';
        out.local[0] = '-';
        out.local[1] = '\0';
        return;
    }
    formatDateTime(out.utc, sizeof(out.utc), fromSeconds(n.utc));
    localText(out.local, sizeof(out.local), n.utc);
}

void init(sched::Scheduler& scheduler) {
    static Clock clockInstance(g_espTime, Sources{&g_rtc, &g_ntp, &wlan::link(), &g_systemTime}, [] {
        Config c;
        c.ntpTimeoutMs = APP_NTP_TIMEOUT_MS;
        c.bootId = esp_random() | 1u;   // differs from boot to boot, never 0
        return c;
    }());
    g_clock = &clockInstance;
    g_clock->setEventHandler(&onEvent, nullptr);

    if (!g_rtc.begin()) Log::warn << "time: RTC bus setup failed, no RTC" << Log::endd;
    Log::info << "time: wlan=" << wlanSetting() << " rtc=I2C" << APP_RTC_I2C_PORT << " sda=" << APP_RTC_SDA << " scl=" << APP_RTC_SCL
              << " reset=" << resetReasonName() << Log::endd;
    logReport("boot sync", g_clock->sync(true));

    sched::Options opt;
    opt.name = "timesync";
    scheduler.every(static_cast<uint32_t>(APP_TIME_SYNC_INTERVAL_S) * 1000u, &dailySync, nullptr, opt);

    sched::Options probeOpt;
    probeOpt.name = "rtcpoll";
    scheduler.every(static_cast<uint32_t>(APP_RTC_PROBE_INTERVAL_S) * 1000u, &rtcProbe, nullptr, probeOpt);
}

void logStatus() {
    TimeText t;
    describe(t);
    const Status st = g_clock->status();
    Seconds rtcUtc = 0;
    const RtcState rtcNow = g_rtc.read(rtcUtc);   // read now, not the state of the last sync
    char rtcText[24] = "-";
    if (rtcNow != RtcState::Absent) formatDateTime(rtcText, sizeof(rtcText), fromSeconds(rtcUtc));

    Log::info << "time: utc=" << t.utc << " local=" << t.local << " quality=" << t.quality << " uptime=" << ul(st.uptimeS) << " s" << Log::endd;
    Log::info << "time: rtc=" << rtcStateName(rtcNow) << " rtc_time=" << rtcText << " wlan=" << wlanSetting() << Log::endd;
    if (st.synced) {
        char last[24];
        formatDateTime(last, sizeof(last), fromSeconds(st.lastSyncUtc));
        Log::info << "time: last sync " << ul(st.lastSyncAgoS) << " s ago via " << qualityName(st.lastSyncQuality) << " (" << last
                  << " UTC), syncs=" << ul(st.syncCount) << Log::endd;
    } else {
        Log::info << "time: no sync has given a world time yet, syncs=" << ul(st.syncCount) << Log::endd;
    }
}

void setRtcFromNtp() {
    Log::info << "time: setting the RTC from NTP ..." << Log::endd;
    const SetRtcResult r = g_clock->setRtcFromNtp(true);
    Log::info << "time: set RTC from NTP: " << setRtcResultName(r) << Log::endd;
    logStatus();
}

}  // namespace timekeeping
