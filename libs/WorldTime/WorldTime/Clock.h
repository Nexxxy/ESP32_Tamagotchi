// WorldTime core: delivers world_time (UTC) from the best available source and counts on with esp_time in between.
// Platform neutral (no Arduino/IDF, no heap, no logging); sources and the network are injected (Sources.h). The
// caller decides when to sync (at boot and then once a day) and logs the results and events.
//
//   worldtime::Clock clock(espTimer, {&rtc, &ntp, &net, &systemTime}, config);
//   clock.setEventHandler(&onEvent, nullptr);
//   clock.sync(true);                         // boot: source order below
//   auto now = clock.now();                   // now.utc, now.quality; cheap, no bus access
//   auto lt = worldtime::toLocal(worldtime::kEuropeBerlin, now.utc);
//
// Source order of sync():
//   1. rtc_time, if the RTC answers with a valid time (oscillator-stop flag clear, time plausible)
//   2. else ntp_time over the NetworkLink (only if the link is available); a present but invalid RTC is written with
//      it (that clears its oscillator-stop flag)
//   3. else the retained system time (only if nothing was known before, it is plausible, and the SystemTime accepts it)
//   4. else nothing new: the old anchor keeps counting, or quality None if there never was one.
//
// Internally a sync remembers "world second X == esp_time Y" (the anchor); now() computes from esp_time only, so no
// bus access per query. The anchor is not part of the interface. A sync that moves world_time by more than
// Config::jumpThresholdS reports a Jump event; esp_time never jumps. The RTC is probed again at every sync.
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

// The sources the clock uses. Any of them may be null: no RTC, no NTP/network, no retained system time.
struct Sources {
    RtcSource* rtc = nullptr;
    NtpSource* ntp = nullptr;
    NetworkLink* net = nullptr;   // needed together with ntp
    SystemTime* system = nullptr;
};

struct Now {
    Seconds utc = 0;              // valid only if isReal(quality)
    Quality quality = Quality::None;
    bool valid() const { return isReal(quality); }
};

// Result of setRtcFromNtp().
enum class SetRtcResult : uint8_t { Ok, NoNetwork, NoRtc, Timeout, Error };
// "ok", "no_network", "no_rtc", "timeout", "error".
const char* setRtcResultName(SetRtcResult r);

// What happened with NTP in a sync().
enum class NtpOutcome : uint8_t {
    NotTried,   // not needed (RTC valid), or no NTP source
    NoNetwork,  // link missing, not available, or the connection failed
    Ok,
    Timeout,
    Error,
};
const char* ntpOutcomeName(NtpOutcome o);

struct SyncReport {
    Quality before = Quality::None;
    Quality after = Quality::None;
    RtcState rtc = RtcState::Absent;
    NtpOutcome ntp = NtpOutcome::NotTried;
    bool rtcWritten = false;      // the RTC was set from ntp_time
    bool jumped = false;
    Seconds jumpS = 0;            // new minus old world_time if jumped
};

// Events during sync() and setRtcFromNtp(); delivered to the handler, called synchronously after the state changed.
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

    // Syncs with the source order above. May block (RTC bus transfer, network connect, NTP query). `interactive` is
    // passed to NetworkLink::acquire(). Call at boot and then once a day.
    SyncReport sync(bool interactive);

    // Cheap probe for an RTC that was missing at the last sync (call e.g. once a minute). Acts only if the RTC state known from
    // the last sync() is Absent, a RTC source is configured and at least one sync() has run; otherwise returns false at once
    // without any bus access (an RTC that is present but invalid is left to the daily sync, so there is no NTP every minute).
    // Then it reads the RTC once (one bus transfer); if it still does not answer, returns false. If it answers (Valid or
    // Invalid) it runs a normal sync(false) (RTC read again inside, no prompt) so the usual rules and events apply: a valid
    // RTC is adopted (SourceChanged / Jump), an invalid one is fixed from NTP if a network is available. Returns true if a
    // sync ran; `report` (optional) receives its result. An RTC that vanishes later is only noticed by the next sync().
    bool pollRtc(SyncReport* report = nullptr);

    // Takes ntp_time over the network and writes it into the RTC (clears its oscillator-stop flag), then adopts it as
    // world_time (quality ntp). Needs an RTC that answers (else NoRtc, no network is used) and an available network.
    SetRtcResult setRtcFromNtp(bool interactive);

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
    NtpTry fetchNtp(bool interactive);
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
