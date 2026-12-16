#include "src/timekeeping.h"

#include <Log/Log.h>

#include <cstdlib>

#include <WorldTime/Ds3231.h>
#include <WorldTime/Esp32Sntp.h>
#include <WorldTime/Esp32SystemTime.h>
#include <WorldTime/Esp32Timer.h>

#include "app_config.h"
#include "src/hal/system.h"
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
sched::Scheduler* g_sched = nullptr;
sched::Handle g_syncTimer = sched::kInvalidHandle;   // one-shot timer "timesync", set again after every sync

// Added to the delay of the sync timer so it fires just after the target second, never just before (world_time counts whole
// seconds, the timer milliseconds): a sync that ran a moment early would set the next date to the same minute again.
constexpr uint32_t kSyncMarginMs = 1000;

unsigned long ul(uint64_t v) { return static_cast<unsigned long>(v); }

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

const char* const kNoNetwork = "no_network";

// Runs fn() while the network connection is up: only if WLAN is enabled in the build and available. The connection is released
// afterwards in every case (also when it could not be brought up). False (fn not called) if there is no connection.
template <typename Fn>
bool withNetwork(bool interactive, Fn fn) {
    if (!APP_WLAN_STATUS || !wlan::link().available()) return false;
    const bool up = wlan::link().acquire(interactive);
    if (up) fn();
    wlan::link().release();
    return up;
}

void logReport(const char* what, const SyncReport& r, const char* ntp) {
    TimeText t;
    describe(t);
    Log::info << "time: " << what << ": quality=" << qualityName(r.after) << " rtc=" << rtcStateName(r.rtc) << " ntp=" << ntp
              << (r.rtcWritten ? " rtc_written=yes" : "") << " utc=" << t.utc << " local=" << t.local << " reset=" << sys::resetReasonName()
              << Log::endd;
}

// Sync as the caller sees it: the RTC step (sync() / pollRtc()), then, if it wants NTP, the NTP step over the network. `ntp` is the
// outcome text for the log line: "not_tried" while no NTP was wanted, "no_network" if there was no connection, else the NTP result.
struct SyncResult {
    SyncReport report;
    const char* ntp = "not_tried";
};

// Follows up a sync report: if it wants NTP, queries it over the network (interactive: WLAN may ask for credentials).
void addNtp(bool interactive, SyncResult& s) {
    if (!s.report.wantsNtp) return;
    SyncReport n;
    if (!withNetwork(interactive, [&] { n = g_clock->syncFromNtp(); })) {
        s.ntp = kNoNetwork;
        return;
    }
    n.before = s.report.before;   // the whole sync, not just the NTP step
    s.report = n;
    s.ntp = ntpOutcomeName(n.ntp);
}

void dailySync(void*);

// Arms the one-shot timer "timesync" to fire in delayMs: re-arms it if it is alive, else creates it. The timer stays alive
// while its own callback runs, so this works from inside the callback, too.
void armSyncTimer(uint32_t delayMs) {
    if (g_sched == nullptr) return;
    if (g_sched->restart(g_syncTimer, delayMs)) return;
    sched::Options opt;
    opt.name = "timesync";
    opt.wakes = true;  // the one timer that wakes the device from light sleep (the nightly sync, src/app.cpp)
    g_syncTimer = g_sched->after(delayMs, &dailySync, nullptr, opt);
    if (g_syncTimer == sched::kInvalidHandle) Log::error << "time: no timer left for the next sync" << Log::endd;
}

// Works out the next sync date and arms the timer. With a world_time: the next local_time APP_TIME_SYNC_HOUR:APP_TIME_SYNC_MINUTE
// (see nextLocalTime(): the change to daylight saving time is accounted for); without: APP_TIME_SYNC_INTERVAL_S from now. Called
// after every sync and whenever a world_time becomes known later (RTC found, "time ntp").
void scheduleNextSync() {
    const Now n = g_clock->now();
    Seconds target = 0;
    if (n.valid() && nextLocalTime(n.utc, kEuropeBerlin, APP_TIME_SYNC_HOUR, APP_TIME_SYNC_MINUTE, target)) {
        const Seconds inS = target - n.utc;
        const Seconds ms = inS * 1000 + kSyncMarginMs;
        armSyncTimer(ms > 0xFFFFFFFELL ? 0xFFFFFFFEu : static_cast<uint32_t>(ms));
        char at[40];
        localText(at, sizeof(at), target);
        Log::info << "time: next sync at " << at << " (in " << ul(inS / 3600) << "h" << ul(inS % 3600 / 60) << "m)" << Log::endd;
    } else {
        const uint32_t s = APP_TIME_SYNC_INTERVAL_S;
        armSyncTimer(s * 1000u);
        auto& out = Log::info << "time: next sync in " << ul(s / 3600) << "h";
        if (s % 3600 != 0) out << ul(s % 3600 / 60) << "m";
        out << ", no world time" << Log::endd;
    }
}

// Timer "timesync" (one-shot): the nightly sync; then the next date.
void dailySync(void*) {
    SyncResult s;
    s.report = g_clock->sync();
    addNtp(false, s);
    logReport("daily sync", s.report, s.ntp);
    scheduleNextSync();
}

// Once per APP_RTC_PROBE_INTERVAL_S: a missing RTC is probed (one bus transfer); nothing is logged while it stays missing.
void rtcProbe(void*) {
    SyncResult s;
    if (!g_clock->pollRtc(&s.report)) return;
    addNtp(false, s);
    logReport("rtc found, sync", s.report, s.ntp);
    scheduleNextSync();   // a world_time may be known now: work out the night again
}

}  // namespace

Clock& clock() {
    if (g_clock == nullptr) {   // a programming error: used before init(); fail loudly like the other fatal cases
        Log::error << "time: clock() called before init()" << Log::endd;
        abort();
    }
    return *g_clock;
}

void describe(TimeText& out) {
    if (g_clock == nullptr) {   // before init(): no time
        out.quality = "none";
        out.utc[0] = '-';
        out.utc[1] = '\0';
        out.local[0] = '-';
        out.local[1] = '\0';
        return;
    }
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
    static Clock clockInstance(g_espTime, Sources{&g_rtc, &g_ntp, &g_systemTime}, [] {
        Config c;
        c.ntpTimeoutMs = APP_NTP_TIMEOUT_MS;
        c.jumpThresholdS = APP_TIME_JUMP_THRESHOLD_S;
        c.bootId = sys::bootId();   // counter in the NVS: differs from boot to boot, never 0
        return c;
    }());
    g_clock = &clockInstance;
    g_sched = &scheduler;
    g_clock->setEventHandler(&onEvent, nullptr);

    if (!g_rtc.begin()) Log::warn << "time: RTC bus setup failed, no RTC" << Log::endd;
    Log::info << "time: wlan=" << wlanSetting() << " rtc=I2C" << APP_RTC_I2C_PORT << " sda=" << APP_RTC_SDA << " scl=" << APP_RTC_SCL
              << " reset=" << sys::resetReasonName() << " boot_id=" << ul(sys::bootId()) << Log::endd;
    SyncResult boot;
    boot.report = g_clock->sync();
    addNtp(true, boot);   // interactive: the WLAN module may ask for credentials on the serial port
    logReport("boot sync", boot.report, boot.ntp);

    scheduleNextSync();   // timer "timesync": the next night, or the fallback interval without a world_time

    sched::Options probeOpt;
    probeOpt.name = "rtcpoll";
    scheduler.every(static_cast<uint32_t>(APP_RTC_PROBE_INTERVAL_S) * 1000u, &rtcProbe, nullptr, probeOpt);
}

void logStatus() {
    if (g_clock == nullptr) {   // before init()
        Log::info << "time: not initialised" << Log::endd;
        return;
    }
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
    const char* result = kNoNetwork;
    Seconds ignored = 0;
    if (g_rtc.read(ignored) == RtcState::Absent) {   // no point in bringing the network up for a missing RTC
        result = setRtcResultName(SetRtcResult::NoRtc);
    } else {
        SetRtcResult r = SetRtcResult::Error;
        if (withNetwork(true, [&] { r = clock().setRtcFromNtp(); })) result = setRtcResultName(r);
    }
    Log::info << "time: set RTC from NTP: " << result << Log::endd;
    scheduleNextSync();   // world_time may be known (or have moved) now
    logStatus();
}

}  // namespace timekeeping
