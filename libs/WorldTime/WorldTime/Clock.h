// WorldTime core: delivers world_time (UTC) from the best available source and counts on with esp_time in between.
// Platform neutral (no Arduino/IDF, no heap, no logging); the sources are injected (Sources.h). The library knows no
// network management: NTP is a separate step (syncFromNtp) that the caller runs while it holds a network connection
// (it brings the connection up and down itself). The caller decides when to sync (at boot and then once a day) and
// logs the results and events.
//
//   worldtime::Clock clock(espTimer, {&rtc, &ntp, &systemTime}, config);
//   clock.setEventHandler(&onEvent, nullptr);
//   auto rep = clock.sync();                  // boot: rtc_time, else retained system time; no network needed
//   if (rep.wantsNtp) {                       // no valid RTC: NTP would help
//       /* bring the network up */            // the caller's job
//       clock.syncFromNtp();
//       /* release the network */
//   }
//   auto now = clock.now();                   // now.utc, now.quality; cheap, no bus access
//   auto lt = worldtime::toLocal(worldtime::kEuropeBerlin, now.utc);
//
// Source order of sync() (no network):
//   1. rtc_time, if the RTC answers with a valid time (oscillator-stop flag clear, time plausible)
//   2. else the retained system time (only if nothing was known before, it is plausible, and the SystemTime accepts it)
//   3. else nothing new: the old anchor keeps counting, or quality None if there never was one.
// If the RTC did not deliver a valid time, SyncReport::wantsNtp is set (when an NtpSource is configured): the caller
// may then call syncFromNtp() with the network up. ntp_time becomes the world_time (quality ntp), and a present but invalid RTC
// is written with it (that clears its oscillator-stop flag).
//
// Internally a sync remembers "world second X == esp_time Y" (the anchor); now() computes from esp_time only, so no
// bus access per query. The anchor is not part of the interface. A sync that moves world_time by more than
// Config::jumpThresholdS reports a Jump event; esp_time never jumps. The RTC is probed again at every sync().
#pragma once

#include <cstdint>

#include <WorldTime/Civil.h>
#include <WorldTime/Sources.h>

namespace worldtime {

// 2024-01-01 00:00:00 UTC: anything before is "not set" (an unset RTC or system time reads 1970 or 2000).
constexpr Seconds kDefaultMinPlausible = 1704067200;

struct Config {
    uint32_t jumpThresholdS = 2;       // a sync that changes world_time by more than this reports a Jump event
    uint32_t ntpTimeoutMs = 10000;     // limit for one NTP query (without connecting)
    Seconds minPlausible = kDefaultMinPlausible;  // times before this are rejected (RTC, NTP, retained)
    // Identifies this boot in time stamps so durations within one boot come from esp_time and are always known. The
    // caller must make it differ between boots (e.g. a random number); 0 = unknown, no such shortcut.
    uint32_t bootId = 0;
};

// The sources the clock uses. Any of them may be null: no RTC, no NTP, no retained system time.
struct Sources {
    RtcSource* rtc = nullptr;
    NtpSource* ntp = nullptr;
    SystemTime* system = nullptr;
};

struct Now {
    Seconds utc = 0;              // valid only if isReal(quality)
    Quality quality = Quality::None;
    bool valid() const { return isReal(quality); }
};

// Result of setRtcFromNtp().
enum class SetRtcResult : uint8_t { Ok, NoNtpSource, NoRtc, Timeout, Error };
// "ok", "no_ntp_source", "no_rtc", "timeout", "error".
const char* setRtcResultName(SetRtcResult r);

// What happened with the NTP query of syncFromNtp(); NotTried in the report of sync() and pollRtc().
enum class NtpOutcome : uint8_t {
    NotTried,   // no NTP query was made
    NoSource,   // no NtpSource configured
    Ok,
    Timeout,
    Error,      // the NtpSource failed, or its time is implausible
};
// "not_tried", "no_source", "ok", "timeout", "error".
const char* ntpOutcomeName(NtpOutcome o);

struct SyncReport {
    Quality before = Quality::None;
    Quality after = Quality::None;
    RtcState rtc = RtcState::Absent;   // as seen by the sync (for syncFromNtp(): by the last sync())
    NtpOutcome ntp = NtpOutcome::NotTried;
    bool rtcWritten = false;      // the RTC was set from ntp_time
    bool jumped = false;
    Seconds jumpS = 0;            // new minus old world_time if jumped
    // Set by sync() and pollRtc(): the RTC gave no valid time (absent or invalid) and an NtpSource is configured, so
    // syncFromNtp() (with the network up) would improve or confirm the time. Always false in the report of syncFromNtp().
    bool wantsNtp = false;
};

// Events during sync(), syncFromNtp() and setRtcFromNtp(); delivered to the handler, called synchronously after the state changed.
struct Event {
    enum class Kind : uint8_t {
        SourceChanged,  // the quality changed (from -> to); delta is 0
        Jump,           // world_time moved by deltaS seconds (new minus old) beyond the threshold
    };
    Kind kind = Kind::SourceChanged;
    Quality from = Quality::None;
    Quality to = Quality::None;
    Seconds deltaS = 0;
};
using EventHandler = void (*)(void* ctx, const Event& e);

// A time stamp for persistence (plain data, no pointers). Take one with Clock::stamp(), store it, and later ask
// elapsedSeconds() for the duration between two stamps.
struct Stamp {
    Seconds world = 0;            // world_time when taken, 0 if quality is None
    uint64_t uptimeMs = 0;        // esp_time when taken (milliseconds since that boot)
    uint32_t bootId = 0;          // Config::bootId of that boot (0 = unknown)
    uint8_t quality = 0;          // Quality
    uint8_t reserved[3] = {0, 0, 0};
};

// Duration from `earlier` to `later` in whole seconds (negative if the world times run backwards). Known if both stamps
// are from the same boot (bootId equal and not 0): then esp_time decides. Otherwise known only if both have a real world
// time (quality rtc, ntp or retained). Returns false ("unknown") if not known; out is untouched then.
bool elapsedSeconds(const Stamp& earlier, const Stamp& later, Seconds& out);

// For the status display.
struct Status {
    Quality quality = Quality::None;
    RtcState rtc = RtcState::Absent;   // as seen at the last sync (Absent before the first)
    bool rtcPresent() const { return rtc != RtcState::Absent; }
    bool synced = false;               // at least one sync gave a world time
    Seconds lastSyncUtc = 0;           // world_time set by the last sync that gave one
    Quality lastSyncQuality = Quality::None;
    uint32_t lastSyncAgoS = 0;         // seconds (esp_time) since that sync
    uint32_t syncCount = 0;            // sync() calls so far
    uint32_t uptimeS = 0;              // esp_time in seconds
};

class Clock {
public:
    Clock(MonotonicClock& esp, const Sources& sources, const Config& config = Config()) : esp_(esp), src_(sources), cfg_(config) {}

    void setEventHandler(EventHandler handler, void* ctx) {
        handler_ = handler;
        handlerCtx_ = ctx;
    }

    // Syncs with the source order above (rtc_time, else retained system time). Uses no network; may block for the RTC bus
    // transfer. Check SyncReport::wantsNtp afterwards. Call at boot and then once a day.
    SyncReport sync();

    // Takes ntp_time from the NtpSource and adopts it as world_time (quality ntp, events and system time as in sync()). A
    // present but invalid RTC (state of the last sync()) is written with it (rtcWritten). On failure (no NtpSource, timeout,
    // error, implausible time) nothing changes; the report says why (ntp). PRECONDITION: the caller holds a network connection
    // for the whole call (the library neither checks nor manages it). May block up to Config::ntpTimeoutMs. Does not count as a
    // sync() in Status::syncCount.
    SyncReport syncFromNtp();

    // Cheap probe for an RTC that was missing at the last sync (call e.g. once a minute). Acts only if the RTC state known from
    // the last sync() is Absent, a RTC source is configured and at least one sync() has run; otherwise returns false at once
    // without any bus access (an RTC that is present but invalid is left to the daily sync, so there is no NTP every minute).
    // Then it reads the RTC once (one bus transfer); if it still does not answer, returns false. If it answers (Valid or
    // Invalid) it runs a normal sync() (RTC read again inside) so the usual rules and events apply: a valid RTC is adopted
    // (SourceChanged / Jump). Returns true if a sync ran; `report` (optional) receives its result: if the RTC appeared but is
    // invalid, report->wantsNtp is set and the caller may fix it with syncFromNtp() (network needed). An RTC that vanishes
    // later is only noticed by the next sync().
    bool pollRtc(SyncReport* report = nullptr);

    // Takes ntp_time from the NtpSource and writes it into the RTC (clears its oscillator-stop flag), then adopts it as
    // world_time (quality ntp). Needs an RTC that answers (else NoRtc, no NTP query is made). PRECONDITION: as for
    // syncFromNtp(), the caller holds a network connection.
    SetRtcResult setRtcFromNtp();

    // world_time from esp_time and the anchor. No bus access.
    Now now() const;
    // esp_time since boot in milliseconds.
    uint64_t uptimeMs() const { return esp_.nowUs() / 1000; }

    Stamp stamp() const;
    Status status() const;

private:
    struct NtpTry {
        NtpOutcome outcome = NtpOutcome::NotTried;
        Seconds utc = 0;
        uint64_t atUs = 0;    // esp_time when the answer arrived
    };

    bool plausible(Seconds utc) const { return utc >= cfg_.minPlausible; }
    NtpTry fetchNtp();
    // Takes a world time that was current at esp_time atUs from a source: re-anchors, reports Jump / SourceChanged,
    // sets the system time.
    void adopt(Seconds utc, Quality q, uint64_t atUs, SyncReport* report);
    void emit(const Event& e) const;

    MonotonicClock& esp_;
    Sources src_;
    Config cfg_;
    EventHandler handler_ = nullptr;
    void* handlerCtx_ = nullptr;

    Quality quality_ = Quality::None;
    Seconds anchorWorld_ = 0;      // world second ...
    uint64_t anchorUs_ = 0;        // ... that was current at this esp_time
    RtcState rtcState_ = RtcState::Absent;
    uint32_t syncCount_ = 0;
    bool synced_ = false;
    Seconds lastSyncUtc_ = 0;
    Quality lastSyncQuality_ = Quality::None;
    uint64_t lastSyncUs_ = 0;
};

}  // namespace worldtime
