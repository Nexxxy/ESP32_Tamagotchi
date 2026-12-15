// Tests of the WorldTime library core (libs/WorldTime): calendar arithmetic, time zones with daylight saving time,
// and the Clock (source order, anchor arithmetic, quality, RTC appearing/disappearing, jumps, daily sync, set RTC from NTP,
// time stamps and durations) with fake sources and a fake esp_time.

#include <string>
#include <type_traits>
#include <vector>

#include <WorldTime/WorldTime.h>
#include "tools/fw/test_util.h"

namespace fwtest {

namespace {

using namespace worldtime;

std::string str(long long v) { return std::to_string(v); }

// 2026-12-15 12:00:00 UTC, a time every source can agree on in the tests.
constexpr Seconds kT0 = 1797336000;

Seconds utc(int y, int mo, int d, int h = 0, int mi = 0, int s = 0) {
    DateTime dt;
    dt.year = y;
    dt.month = static_cast<uint8_t>(mo);
    dt.day = static_cast<uint8_t>(d);
    dt.hour = static_cast<uint8_t>(h);
    dt.minute = static_cast<uint8_t>(mi);
    dt.second = static_cast<uint8_t>(s);
    return toSeconds(dt);
}

// ---- fakes -------------------------------------------------------------------------------------------------------

struct FakeEsp : MonotonicClock {
    uint64_t us = 0;
    uint64_t nowUs() override { return us; }
    void advanceMs(uint64_t ms) { us += ms * 1000; }
    void advanceS(uint64_t s) { us += s * 1000000; }
};

struct FakeRtc : RtcSource {
    RtcState state = RtcState::Valid;
    Seconds time = kT0;
    bool writeOk = true;
    int reads = 0;
    int writes = 0;
    Seconds lastWritten = 0;
    RtcState read(Seconds& out) override {
        ++reads;
        if (state != RtcState::Absent) out = time;
        return state;
    }
    bool write(Seconds t) override {
        ++writes;
        if (!writeOk) return false;
        lastWritten = t;
        time = t;
        state = RtcState::Valid;
        return true;
    }
};

struct FakeNtp : NtpSource {
    NtpResult result = NtpResult::Ok;
    Seconds time = kT0;
    int calls = 0;
    uint32_t lastTimeout = 0;
    NtpResult fetch(uint32_t timeoutMs, Seconds& out) override {
        ++calls;
        lastTimeout = timeoutMs;
        if (result == NtpResult::Ok) out = time;
        return result;
    }
};

struct FakeNet : NetworkLink {
    bool isAvailable = true;
    bool acquireOk = true;
    bool up = false;
    int acquires = 0;
    int releases = 0;
    bool lastInteractive = false;
    bool available() override { return isAvailable; }
    bool acquire(bool interactive) override {
        ++acquires;
        lastInteractive = interactive;
        up = acquireOk;
        return acquireOk;
    }
    void release() override {
        ++releases;
        up = false;
    }
    bool connected() override { return up; }
};

struct FakeSys : SystemTime {
    bool ok = false;
    Seconds time = 0;
    int sets = 0;
    Seconds lastSet = 0;
    bool get(Seconds& out) override {
        if (ok) out = time;
        return ok;
    }
    void set(Seconds t) override {
        ++sets;
        lastSet = t;
        time = t;
    }
};

struct Rig {
    FakeEsp esp;
    FakeRtc rtc;
    FakeNtp ntp;
    FakeNet net;
    FakeSys sys;
    std::vector<Event> events;
    Config cfg;
    Clock* clock = nullptr;

    explicit Rig(bool withRtc = true, bool withNet = true, bool withSys = true) : cfg() { build(withRtc, withNet, withSys); }
    ~Rig() { delete clock; }
    Rig(const Rig&) = delete;
    Rig& operator=(const Rig&) = delete;

    void build(bool withRtc, bool withNet, bool withSys) {
        delete clock;
        Sources s;
        s.rtc = withRtc ? &rtc : nullptr;
        s.ntp = withNet ? &ntp : nullptr;
        s.net = withNet ? &net : nullptr;
        s.system = withSys ? &sys : nullptr;
        clock = new Clock(esp, s, cfg);
        clock->setEventHandler(&Rig::onEvent, this);
    }
    static void onEvent(void* ctx, const Event& e) { static_cast<Rig*>(ctx)->events.push_back(e); }

    int count(Event::Kind k) const {
        int n = 0;
        for (const Event& e : events) n += e.kind == k ? 1 : 0;
        return n;
    }
};

}  // namespace

void worldtimeCases() {
    // ---- calendar -----------------------------------------------------------------------------------------------

    runCase("worldtime: civil conversion of known instants", [] {
        check(toSeconds(DateTime()) == 0, "epoch is 0");
        DateTime e = fromSeconds(0);
        check(e.year == 1970 && e.month == 1 && e.day == 1 && e.weekday == 4, "epoch is Thursday 1970-01-01");
        check(utc(2000, 2, 29) == 951782400, "2000-02-29");
        check(utc(2024, 1, 1) == kDefaultMinPlausible, "2024-01-01 is the plausibility limit");
        check(utc(2026, 12, 15, 12) == kT0, "test base time");
        const DateTime d = fromSeconds(kT0);
        check(d.year == 2026 && d.month == 12 && d.day == 15 && d.hour == 12 && d.weekday == 2, "2026-12-15 12:00 is a Tuesday");
        const DateTime before = fromSeconds(-1);
        check(before.year == 1969 && before.month == 12 && before.day == 31 && before.hour == 23 && before.second == 59, "-1 s");
        const DateTime far = fromSeconds(utc(2099, 12, 31, 23, 59, 59));
        check(far.year == 2099 && far.month == 12 && far.day == 31, "end of 2099");
    });

    runCase("worldtime: civil round trip over 1960..2110, every day", [] {
        int bad = 0;
        for (Seconds s = utc(1960, 1, 1) + 12345; s < utc(2110, 1, 1); s += 86400) {
            const DateTime d = fromSeconds(s);
            if (toSeconds(d) != s || !isValid(d)) ++bad;
        }
        check(bad == 0, "round trip failures: " + str(bad));
    });

    runCase("worldtime: leap years and month lengths", [] {
        check(isLeapYear(2024) && isLeapYear(2028) && isLeapYear(2000), "2024, 2028, 2000 are leap years");
        check(!isLeapYear(1900) && !isLeapYear(2100) && !isLeapYear(2026) && !isLeapYear(2027), "1900, 2100, 2026, 2027 are not");
        check(daysInMonth(2024, 2) == 29 && daysInMonth(2026, 2) == 28, "February");
        check(daysInMonth(2026, 4) == 30 && daysInMonth(2026, 12) == 31 && daysInMonth(2026, 13) == 0, "other months");
        check(utc(2028, 3, 1) - utc(2028, 2, 28) == 2 * 86400, "2028-02-28 + 2 days = 03-01 (leap)");
        check(utc(2027, 3, 1) - utc(2027, 2, 28) == 86400, "2027-02-28 + 1 day = 03-01");
        const DateTime d = fromSeconds(utc(2028, 2, 29, 23, 59, 59) + 1);
        check(d.year == 2028 && d.month == 3 && d.day == 1 && d.hour == 0, "leap day rolls over to March 1");
        check(utc(2100, 3, 1) - utc(2100, 2, 28) == 86400, "2100 is not a leap year");
        DateTime bad;
        bad.month = 2;
        bad.day = 29;
        bad.year = 2026;
        check(!isValid(bad), "2026-02-29 is invalid");
        bad.year = 2028;
        check(isValid(bad), "2028-02-29 is valid");
    });

    runCase("worldtime: formatDateTime", [] {
        char buf[32];
        const DateTime d = fromSeconds(utc(2026, 3, 9, 7, 5, 4));
        check(formatDateTime(buf, sizeof(buf), d) == 19 && std::string(buf) == "2026-03-09 07:05:04", "format");
        char small[10];
        check(formatDateTime(small, sizeof(small), d) == 0 && small[0] == '\0', "too small buffer");
    });

    // ---- time zone ----------------------------------------------------------------------------------------------

    runCase("worldtime: EU rule, last Sunday of March and October at 01:00 UTC, 2026..2030", [] {
        struct Year {
            int year, marchDay, octDay;
        };
        // Independently derived: last Sunday of March / October.
        const Year years[] = {{2026, 29, 25}, {2027, 28, 31}, {2028, 26, 29}, {2029, 25, 28}, {2030, 31, 27}};
        for (const Year& y : years) {
            const Seconds start = utc(y.year, 3, y.marchDay, 1);
            const Seconds end = utc(y.year, 10, y.octDay, 1);
            const std::string tag = str(y.year);
            check(fromSeconds(start).weekday == 0 && fromSeconds(end).weekday == 0, tag + ": both days are Sundays");
            check(dstStartUtc(kEuropeBerlin, y.year) == start, tag + ": dstStartUtc");
            check(dstEndUtc(kEuropeBerlin, y.year) == end, tag + ": dstEndUtc");

            LocalTime a = toLocal(kEuropeBerlin, start - 1);
            LocalTime b = toLocal(kEuropeBerlin, start);
            check(!a.dst && a.offsetS == 3600 && std::string(a.name) == "CET", tag + ": CET one second before the start");
            check(a.time.hour == 1 && a.time.minute == 59 && a.time.second == 59, tag + ": local 01:59:59 before the start");
            check(b.dst && b.offsetS == 7200 && std::string(b.name) == "CEST", tag + ": CEST at the start");
            check(b.time.hour == 3 && b.time.minute == 0 && b.time.day == y.marchDay, tag + ": local 03:00 (02:00 does not exist)");

            LocalTime c = toLocal(kEuropeBerlin, end - 1);
            LocalTime d = toLocal(kEuropeBerlin, end);
            check(c.dst && c.offsetS == 7200, tag + ": CEST one second before the end");
            check(c.time.hour == 2 && c.time.minute == 59 && c.time.second == 59, tag + ": local 02:59:59 before the end");
            check(!d.dst && d.offsetS == 3600, tag + ": CET at the end");
            check(d.time.hour == 2 && d.time.minute == 0 && d.time.day == y.octDay, tag + ": local 02:00 again (the hour repeats)");
        }
    });

    runCase("worldtime: local time in winter, summer and around New Year", [] {
        LocalTime w = toLocal(kEuropeBerlin, utc(2026, 1, 15, 12));
        check(!w.dst && w.time.hour == 13, "January: 12:00 UTC = 13:00");
        LocalTime s = toLocal(kEuropeBerlin, utc(2026, 7, 15, 12));
        check(s.dst && s.time.hour == 14, "July: 12:00 UTC = 14:00");
        LocalTime n = toLocal(kEuropeBerlin, utc(2026, 12, 31, 23, 30));
        check(n.time.year == 2027 && n.time.month == 1 && n.time.day == 1 && n.time.hour == 0 && n.time.minute == 30, "New Year in local time");
        LocalTime l = toLocal(kEuropeBerlin, utc(2028, 2, 28, 23, 30));
        check(l.time.month == 2 && l.time.day == 29 && l.time.hour == 0, "leap day in local time");
        LocalTime sep = toLocal(kEuropeBerlin, utc(2026, 10, 24, 23, 0));
        check(sep.dst && sep.time.day == 25 && sep.time.hour == 1, "October 25 01:00 CEST");
    });

    runCase("worldtime: POSIX TZ parser", [] {
        Zone z;
        check(parsePosixTz("CET-1CEST,M3.5.0,M10.5.0/3", z), "Berlin string parses");
        check(z.stdOffsetS == kEuropeBerlin.stdOffsetS && z.dstOffsetS == kEuropeBerlin.dstOffsetS && z.hasDst, "offsets");
        check(z.dstStart.month == 3 && z.dstStart.week == 5 && z.dstStart.weekday == 0 && z.dstStart.timeS == 7200, "start rule");
        check(z.dstEnd.month == 10 && z.dstEnd.week == 5 && z.dstEnd.weekday == 0 && z.dstEnd.timeS == 10800, "end rule");
        check(std::string(z.stdName) == "CET" && std::string(z.dstName) == "CEST", "names");
        bool same = true;
        for (int y = 2026; y <= 2030; ++y) same = same && dstStartUtc(z, y) == dstStartUtc(kEuropeBerlin, y) && dstEndUtc(z, y) == dstEndUtc(kEuropeBerlin, y);
        check(same, "same transitions as the preset");

        Zone us;
        check(parsePosixTz("EST5EDT,M3.2.0,M11.1.0", us), "US string parses");
        check(us.stdOffsetS == -18000 && us.dstOffsetS == -14400, "US offsets");
        check(dstStartUtc(us, 2026) == utc(2026, 3, 8, 7), "US start: 2026-03-08 02:00 EST = 07:00 UTC");
        check(dstEndUtc(us, 2026) == utc(2026, 11, 1, 6), "US end: 2026-11-01 02:00 EDT = 06:00 UTC");

        Zone au;
        check(parsePosixTz("AEST-10AEDT,M10.1.0,M4.1.0/3", au), "southern string parses");
        check(toLocal(au, utc(2026, 1, 15, 12)).dst && toLocal(au, utc(2026, 1, 15, 12)).offsetS == 39600, "southern summer in January");
        check(!toLocal(au, utc(2026, 7, 15, 12)).dst && toLocal(au, utc(2026, 7, 15, 12)).offsetS == 36000, "southern winter in July");

        Zone plain;
        check(parsePosixTz("UTC0", plain) && !plain.hasDst && plain.stdOffsetS == 0, "no DST");
        check(parsePosixTz("<+0530>-5:30", plain) && plain.stdOffsetS == 19800 && std::string(plain.stdName) == "+0530", "quoted name, minutes");
        check(parsePosixTz("EST5EDT", us) && us.hasDst && us.dstStart.month == 3, "DST without rules gets the US default");
        check(parsePosixTz("XXX-1YYY-2,M3.5.0/2:30,M10.5.0/3", z) && z.dstOffsetS == 7200 && z.dstStart.timeS == 9000, "explicit dst offset, rule time with minutes");

        Zone keep = kEuropeBerlin;
        check(!parsePosixTz("", keep) && !parsePosixTz("CET", keep) && !parsePosixTz("CET-1CEST,J60,J300", keep) &&
                  !parsePosixTz("CET-1CEST,M13.1.0,M10.5.0", keep) && !parsePosixTz("CET-1CEST,M3.5.0,M10.5.0 junk", keep) &&
                  !parsePosixTz(nullptr, keep),
              "rejects malformed strings");
        check(keep.stdOffsetS == 3600 && keep.hasDst, "zone untouched on failure");
    });

    // ---- clock: sources -----------------------------------------------------------------------------------------

    runCase("clock: without any source world_time is unknown, esp_time counts", [] {
        Rig r(false, false, false);
        r.esp.advanceMs(1500);
        const SyncReport rep = r.clock->sync(true);
        check(rep.after == Quality::None && rep.rtc == RtcState::Absent && rep.ntp == NtpOutcome::NotTried, "nothing found");
        check(!r.clock->now().valid() && r.clock->now().quality == Quality::None, "quality none");
        check(r.clock->uptimeMs() == 1500, "esp_time counts");
        check(r.events.empty(), "no events");
        const Status st = r.clock->status();
        check(!st.synced && st.syncCount == 1 && st.uptimeS == 1, "status");
    });

    runCase("clock: valid RTC wins, now() counts on esp_time without touching the RTC", [] {
        Rig r;
        r.esp.advanceMs(3300);
        const SyncReport rep = r.clock->sync(true);
        check(rep.after == Quality::Rtc && rep.rtc == RtcState::Valid && rep.ntp == NtpOutcome::NotTried, "rtc");
        check(r.net.acquires == 0 && r.ntp.calls == 0, "no network when the RTC is fine");
        check(r.clock->now().utc == kT0 && r.clock->now().quality == Quality::Rtc, "now = rtc time");
        r.esp.advanceMs(999);
        check(r.clock->now().utc == kT0, "999 ms later: same second");
        r.esp.advanceMs(1);
        check(r.clock->now().utc == kT0 + 1, "1000 ms later: +1 s");
        r.esp.advanceS(3600);
        check(r.clock->now().utc == kT0 + 3601, "an hour later");
        for (int i = 0; i < 100; ++i) r.clock->now();
        check(r.rtc.reads == 1, "the RTC was read once (at the sync), not per query");
        check(r.sys.sets == 1 && r.sys.lastSet == kT0, "system time set after the good sync");
        check(r.events.size() == 1 && r.events[0].kind == Event::Kind::SourceChanged && r.events[0].from == Quality::None &&
                  r.events[0].to == Quality::Rtc,
              "one SourceChanged event, no Jump for the first time");
    });

    runCase("clock: anchor arithmetic across a long uptime", [] {
        Rig r;
        r.esp.advanceS(1000000);          // 11.5 days of uptime before the first sync
        r.clock->sync(false);
        r.esp.advanceS(86400 * 400);      // 400 days later
        check(r.clock->now().utc == kT0 + 86400 * 400, "400 days");
        check(r.clock->status().uptimeS == 1000000u + 86400u * 400u, "status uptime in seconds");
        check(r.clock->status().lastSyncAgoS == 86400u * 400u, "last sync 400 days ago");
    });

    runCase("clock: invalid RTC (OSF) -> NTP, the RTC is written and fixed", [] {
        Rig r;
        r.rtc.state = RtcState::Invalid;
        r.rtc.time = utc(2000, 1, 1);
        r.ntp.time = kT0 + 5;
        r.esp.advanceMs(100);
        const SyncReport rep = r.clock->sync(true);
        check(rep.rtc == RtcState::Invalid && rep.ntp == NtpOutcome::Ok && rep.after == Quality::Ntp, "ntp used");
        check(rep.rtcWritten && r.rtc.writes == 1 && r.rtc.lastWritten == kT0 + 5, "RTC written with the NTP time");
        check(r.clock->status().rtc == RtcState::Valid, "RTC valid afterwards");
        check(r.net.acquires == 1 && r.net.releases == 1 && r.net.lastInteractive && r.ntp.lastTimeout == r.cfg.ntpTimeoutMs,
              "network requested and released, NTP timeout from the config");
        check(r.clock->now().utc == kT0 + 5 && r.clock->now().quality == Quality::Ntp, "world_time from NTP");
        check(r.sys.lastSet == kT0 + 5, "system time set");

        // next sync (e.g. the daily one): the RTC is valid now and wins; no network
        r.esp.advanceS(86400);
        const SyncReport rep2 = r.clock->sync(false);
        check(rep2.after == Quality::Rtc && r.net.acquires == 1, "next sync reads the RTC, no network");
    });

    runCase("clock: implausible RTC time (2000) counts as invalid", [] {
        Rig r;
        r.rtc.state = RtcState::Valid;
        r.rtc.time = utc(2000, 1, 1);
        const SyncReport rep = r.clock->sync(true);
        check(rep.rtc == RtcState::Invalid && rep.after == Quality::Ntp && rep.rtcWritten, "treated like OSF");
    });

    runCase("clock: no RTC -> NTP, daily retry, RTC appears later and is adopted", [] {
        Rig r;
        r.rtc.state = RtcState::Absent;
        const SyncReport a = r.clock->sync(true);
        check(a.after == Quality::Ntp && !a.rtcWritten && r.rtc.writes == 0 && r.net.lastInteractive, "boot: ntp, interactive allowed");
        check(r.clock->status().rtc == RtcState::Absent && !r.clock->status().rtcPresent(), "no RTC");

        r.esp.advanceS(86400);
        r.ntp.time = kT0 + 86400;
        const SyncReport b = r.clock->sync(false);
        check(b.after == Quality::Ntp && r.ntp.calls == 2 && !r.net.lastInteractive, "daily sync retries NTP without prompting");
        check(r.events.size() == 1, "no further events (same source, no jump)");

        r.esp.advanceS(86400);
        r.rtc.state = RtcState::Valid;
        r.rtc.time = kT0 + 2 * 86400;
        const SyncReport c = r.clock->sync(false);
        check(c.after == Quality::Rtc && r.ntp.calls == 2 && r.clock->status().rtcPresent(), "RTC appeared: adopted, no more NTP");
        check(r.count(Event::Kind::SourceChanged) == 2 && r.events.back().from == Quality::Ntp && r.events.back().to == Quality::Rtc, "SourceChanged ntp -> rtc");

        r.esp.advanceS(86400);
        r.rtc.state = RtcState::Absent;
        r.ntp.time = kT0 + 3 * 86400;
        r.net.isAvailable = false;
        const SyncReport d = r.clock->sync(false);
        check(d.rtc == RtcState::Absent && d.after == Quality::Rtc && d.ntp == NtpOutcome::NoNetwork, "RTC vanished, no network: the clock keeps counting");
        check(r.clock->now().utc == kT0 + 3 * 86400 && r.clock->now().quality == Quality::Rtc, "world_time still right (anchor)");
    });

    runCase("clock: pollRtc probes only while the RTC is absent and adopts it when it appears", [] {
        Rig r;
        r.rtc.state = RtcState::Absent;
        check(!r.clock->pollRtc(), "no sync yet: nothing to do");
        check(r.rtc.reads == 0, "no bus access before the first sync");

        r.clock->sync(true);   // boot: no RTC -> NTP
        check(r.clock->now().quality == Quality::Ntp && r.rtc.reads == 1 && r.ntp.calls == 1, "boot without RTC: ntp");

        for (int i = 0; i < 3; ++i) {
            r.esp.advanceS(60);
            check(!r.clock->pollRtc(), "RTC still missing: no sync");
        }
        check(r.rtc.reads == 4, "one read per poll while absent");
        check(r.ntp.calls == 1 && r.clock->status().syncCount == 1 && r.events.size() == 1, "no sync, no NTP, no event");

        // the RTC is plugged in (valid): adopted at the next poll
        r.esp.advanceS(60);
        r.rtc.state = RtcState::Valid;
        r.rtc.time = kT0 + 300;
        SyncReport rep;
        check(r.clock->pollRtc(&rep), "RTC appeared: sync ran");
        check(rep.rtc == RtcState::Valid && rep.after == Quality::Rtc && rep.before == Quality::Ntp, "report: adopted as rtc");
        check(r.clock->now().quality == Quality::Rtc && r.clock->now().utc == kT0 + 300, "quality rtc, time from the RTC");
        check(r.clock->status().rtcPresent() && r.clock->status().syncCount == 2 && r.ntp.calls == 1, "present, no NTP");
        check(r.count(Event::Kind::SourceChanged) == 2 && r.events[1].from == Quality::Ntp && r.events[1].to == Quality::Rtc, "SourceChanged ntp -> rtc");
        check(r.count(Event::Kind::Jump) == 1 && r.events.back().deltaS == 60, "Jump of the difference (RTC 300 s ahead of the start, 240 s elapsed)");
        check(r.net.acquires == 1, "the network was not touched by the poll");

        // present: polls make no bus access at all
        const int reads = r.rtc.reads;
        for (int i = 0; i < 3; ++i) {
            r.esp.advanceS(60);
            check(!r.clock->pollRtc(), "RTC present: nothing to do");
        }
        check(r.rtc.reads == reads, "no read while present");

        // a vanished RTC is not noticed by the poll, only by the next sync
        r.rtc.state = RtcState::Absent;
        check(!r.clock->pollRtc() && r.rtc.reads == reads && r.clock->status().rtcPresent(), "poll does not look for a vanished RTC");
        r.clock->sync(false);
        check(!r.clock->status().rtcPresent(), "sync notices it");
        const int afterSync = r.rtc.reads;
        check(!r.clock->pollRtc() && r.rtc.reads == afterSync + 1, "and the poll probes again");
    });

    runCase("clock: pollRtc with an RTC that appears invalid", [] {
        {   // with network: NTP, the RTC is written
            Rig r;
            r.rtc.state = RtcState::Absent;
            r.clock->sync(true);
            check(r.ntp.calls == 1 && r.clock->now().quality == Quality::Ntp, "boot: ntp");
            r.esp.advanceS(60);
            r.rtc.state = RtcState::Invalid;
            r.rtc.time = utc(2000, 1, 1);
            r.ntp.time = kT0 + 60;
            SyncReport rep;
            check(r.clock->pollRtc(&rep), "sync ran");
            check(rep.rtc == RtcState::Invalid && rep.ntp == NtpOutcome::Ok && rep.rtcWritten && r.ntp.calls == 2, "NTP asked, RTC written");
            check(r.rtc.writes == 1 && r.rtc.lastWritten == kT0 + 60 && r.rtc.state == RtcState::Valid, "RTC fixed");
            check(r.clock->status().rtcPresent(), "now present");
            const int reads = r.rtc.reads;
            r.esp.advanceS(60);
            check(!r.clock->pollRtc() && r.rtc.reads == reads && r.ntp.calls == 2, "later polls do nothing");
        }
        {   // without network: nothing to fix with; the RTC is present, the poll stays quiet from now on (daily sync handles it)
            Rig r;
            r.rtc.state = RtcState::Absent;
            r.net.isAvailable = false;
            r.clock->sync(true);
            check(r.clock->now().quality == Quality::None, "boot: nothing known");
            r.esp.advanceS(60);
            r.rtc.state = RtcState::Invalid;
            r.rtc.time = utc(2000, 1, 1);
            SyncReport rep;
            check(r.clock->pollRtc(&rep), "sync ran");
            check(rep.rtc == RtcState::Invalid && rep.ntp == NtpOutcome::NoNetwork && !rep.rtcWritten && r.rtc.writes == 0, "no network: not fixed");
            check(r.clock->now().quality == Quality::None && r.clock->status().rtcPresent(), "still no time, RTC present");
            const int reads = r.rtc.reads;
            const uint32_t syncs = r.clock->status().syncCount;
            for (int i = 0; i < 3; ++i) {
                r.esp.advanceS(60);
                check(!r.clock->pollRtc(), "present but invalid: left to the daily sync");
            }
            check(r.rtc.reads == reads && r.clock->status().syncCount == syncs, "no bus access, no sync");
            r.net.isAvailable = true;
            r.esp.advanceS(86400);
            const SyncReport daily = r.clock->sync(false);
            check(daily.after == Quality::Ntp && daily.rtcWritten, "the daily sync fixes it");
        }
    });

    runCase("clock: pollRtc without an RTC source does nothing", [] {
        Rig r(false, true, true);
        r.clock->sync(true);
        check(!r.clock->pollRtc() && r.rtc.reads == 0, "no RTC source");
    });

    runCase("clock: no RTC, no network available -> retained, then none", [] {
        Rig r;
        r.rtc.state = RtcState::Absent;
        r.net.isAvailable = false;
        r.sys.ok = true;
        r.sys.time = kT0 - 40;
        r.esp.advanceMs(2000);
        const SyncReport a = r.clock->sync(true);
        check(a.ntp == NtpOutcome::NoNetwork && r.net.acquires == 0, "unavailable network is not even requested");
        check(a.after == Quality::Retained && r.clock->now().utc == kT0 - 40, "retained system time");
        check(r.sys.sets == 0, "the retained time is not written back");
        r.esp.advanceS(10);
        check(r.clock->now().utc == kT0 - 30, "counts on");

        Rig n;
        n.rtc.state = RtcState::Absent;
        n.net.isAvailable = false;
        n.sys.ok = false;   // after a power-on reset
        check(n.clock->sync(true).after == Quality::None && !n.clock->now().valid(), "system time not trusted: none");
        Rig p;
        p.rtc.state = RtcState::Absent;
        p.net.isAvailable = false;
        p.sys.ok = true;
        p.sys.time = 12345;   // unset system time reads 1970
        check(p.clock->sync(true).after == Quality::None, "implausible system time is rejected");
    });

    runCase("clock: NTP failures fall through to retained", [] {
        Rig r;
        r.rtc.state = RtcState::Absent;
        r.sys.ok = true;
        r.sys.time = kT0;
        r.net.acquireOk = false;
        const SyncReport a = r.clock->sync(true);
        check(a.ntp == NtpOutcome::NoNetwork && r.net.releases == 1 && a.after == Quality::Retained, "connect failed: released anyway");
        r.net.acquireOk = true;
        r.ntp.result = NtpResult::Timeout;
        const SyncReport b = r.clock->sync(false);
        check(b.ntp == NtpOutcome::Timeout && b.after == Quality::Retained && r.net.releases == 2, "timeout: released, retained stays");
        r.ntp.result = NtpResult::Error;
        check(r.clock->sync(false).ntp == NtpOutcome::Error, "error");
        r.ntp.result = NtpResult::Ok;
        r.ntp.time = 1000;   // implausible answer
        check(r.clock->sync(false).ntp == NtpOutcome::Error, "implausible NTP time is an error");
    });

    runCase("clock: retained is only taken while nothing is known", [] {
        Rig r;
        r.sys.ok = true;
        r.sys.time = kT0 + 500;
        r.rtc.state = RtcState::Valid;
        check(r.clock->sync(true).after == Quality::Rtc && r.clock->now().utc == kT0, "RTC beats retained");
        r.rtc.state = RtcState::Absent;
        r.net.isAvailable = false;
        r.esp.advanceS(86400);
        check(r.clock->sync(false).after == Quality::Rtc, "RTC gone later: quality stays rtc, system time not re-read");
    });

    runCase("clock: retained first, then a real source corrects it (SourceChanged + Jump)", [] {
        Rig r;
        r.sys.ok = true;
        r.sys.time = kT0 - 100;
        r.rtc.state = RtcState::Absent;
        r.net.isAvailable = false;
        r.clock->sync(true);
        check(r.clock->now().quality == Quality::Retained && r.events.size() == 1, "retained, first event");
        r.esp.advanceS(60);
        r.rtc.state = RtcState::Valid;
        r.rtc.time = kT0;   // 40 s ahead of the retained time + 60 s
        const SyncReport rep = r.clock->sync(false);
        check(rep.after == Quality::Rtc && rep.jumped && rep.jumpS == 40, "jump of +40 s");
        check(r.events.size() == 3 && r.events[1].kind == Event::Kind::SourceChanged && r.events[2].kind == Event::Kind::Jump &&
                  r.events[2].deltaS == 40,
              "SourceChanged retained -> rtc, then Jump 40");
    });

    runCase("clock: jump detection with the 2 s threshold, both directions", [] {
        Rig r;
        r.clock->sync(true);
        check(r.events.size() == 1, "first sync: only SourceChanged");

        r.esp.advanceS(86400);   // the esp clock ran exactly one day; the RTC says the same
        r.rtc.time = kT0 + 86400;
        SyncReport a = r.clock->sync(false);
        check(!a.jumped && r.events.size() == 1, "no deviation: no jump");

        r.esp.advanceS(86400);
        r.rtc.time = kT0 + 2 * 86400 + 2;   // exactly 2 s: not beyond the threshold
        a = r.clock->sync(false);
        check(!a.jumped && r.clock->now().utc == kT0 + 2 * 86400 + 2, "+2 s: no jump, but re-anchored to the RTC");

        r.esp.advanceS(86400);
        r.rtc.time = kT0 + 3 * 86400 + 2 + 3;   // 3 s
        a = r.clock->sync(false);
        check(a.jumped && a.jumpS == 3 && r.events.back().kind == Event::Kind::Jump && r.events.back().deltaS == 3, "+3 s: jump");

        r.esp.advanceS(86400);
        r.rtc.time = kT0 + 4 * 86400 + 5 - 600;   // 10 minutes back
        a = r.clock->sync(false);
        check(a.jumped && a.jumpS == -600 && r.events.back().deltaS == -600, "-600 s: negative jump");
        check(r.clock->now().utc == r.rtc.time, "world_time follows the source");
        check(r.clock->uptimeMs() == 4ull * 86400 * 1000, "esp_time never jumps");
    });

    runCase("clock: jump threshold is configurable", [] {
        Rig r;
        r.cfg.jumpThresholdS = 10;
        r.build(true, true, true);
        r.clock->sync(true);
        r.rtc.time = kT0 + 8;
        check(!r.clock->sync(false).jumped, "8 s < 10 s");
        r.rtc.time = kT0 + 8 + 11;
        check(r.clock->sync(false).jumped, "11 s > 10 s");
    });

    runCase("clock: daily sync corrects the crystal drift without a jump report", [] {
        Rig r;
        r.clock->sync(true);
        for (int day = 1; day <= 5; ++day) {
            r.esp.advanceS(86400);
            r.rtc.time = kT0 + day * 86400 - day;   // esp runs 1 s per day fast against the RTC
            r.clock->sync(false);
            check(r.clock->now().utc == r.rtc.time, "re-anchored on day " + str(day));
        }
        check(r.count(Event::Kind::Jump) == 0, "no jumps for 1 s/day drift");
        check(r.clock->status().syncCount == 6 && r.clock->status().lastSyncQuality == Quality::Rtc, "status after 6 syncs");
    });

    runCase("clock: same quality again gives no SourceChanged", [] {
        Rig r;
        r.clock->sync(true);
        r.clock->sync(false);
        r.clock->sync(false);
        check(r.count(Event::Kind::SourceChanged) == 1, "only the first one");
    });

    // ---- set RTC from NTP ---------------------------------------------------------------------------------------

    runCase("clock: setRtcFromNtp ok", [] {
        Rig r;
        r.rtc.state = RtcState::Valid;
        r.rtc.time = kT0;
        r.ntp.time = kT0 + 30;
        r.esp.advanceS(5);
        check(r.clock->setRtcFromNtp(true) == SetRtcResult::Ok, "ok");
        check(r.rtc.writes == 1 && r.rtc.lastWritten == kT0 + 30, "RTC written");
        check(r.net.acquires == 1 && r.net.releases == 1 && r.net.lastInteractive, "network requested interactively, released");
        check(r.clock->now().utc == kT0 + 30 && r.clock->now().quality == Quality::Ntp, "adopted as ntp");
        check(r.clock->status().rtc == RtcState::Valid, "RTC valid");
        check(r.sys.lastSet == kT0 + 30, "system time set");
        check(r.count(Event::Kind::SourceChanged) == 1, "SourceChanged none -> ntp");
        r.ntp.time = kT0 + 100;
        r.esp.advanceS(2);
        check(r.clock->setRtcFromNtp(false) == SetRtcResult::Ok && r.count(Event::Kind::Jump) == 1, "second call corrects 68 s: Jump");
    });

    runCase("clock: setRtcFromNtp error cases", [] {
        {
            Rig r(false, true, true);
            check(r.clock->setRtcFromNtp(true) == SetRtcResult::NoRtc && r.net.acquires == 0, "no RTC source: no_rtc, network untouched");
        }
        {
            Rig r;
            r.rtc.state = RtcState::Absent;
            check(r.clock->setRtcFromNtp(true) == SetRtcResult::NoRtc && r.net.acquires == 0, "RTC not answering: no_rtc");
        }
        {
            Rig r;
            r.net.isAvailable = false;
            check(r.clock->setRtcFromNtp(true) == SetRtcResult::NoNetwork && r.net.acquires == 0, "network not available");
        }
        {
            Rig r;
            r.net.acquireOk = false;
            check(r.clock->setRtcFromNtp(true) == SetRtcResult::NoNetwork && r.net.releases == 1, "connect failed");
        }
        {
            Rig r(true, false, true);
            check(r.clock->setRtcFromNtp(true) == SetRtcResult::NoNetwork, "no NTP source");
        }
        {
            Rig r;
            r.ntp.result = NtpResult::Timeout;
            check(r.clock->setRtcFromNtp(true) == SetRtcResult::Timeout && r.rtc.writes == 0 && r.net.releases == 1, "timeout, network released");
        }
        {
            Rig r;
            r.ntp.result = NtpResult::Error;
            check(r.clock->setRtcFromNtp(true) == SetRtcResult::Error && r.rtc.writes == 0, "ntp error");
        }
        {
            Rig r;
            r.rtc.writeOk = false;
            check(r.clock->setRtcFromNtp(true) == SetRtcResult::Error, "RTC write failed");
            check(r.clock->now().quality == Quality::Ntp, "the NTP time is still adopted");
        }
        {
            Rig r;
            r.ntp.time = 5;
            check(r.clock->setRtcFromNtp(true) == SetRtcResult::Error && r.rtc.writes == 0, "implausible answer");
        }
        check(std::string(setRtcResultName(SetRtcResult::NoNetwork)) == "no_network" && std::string(setRtcResultName(SetRtcResult::Ok)) == "ok", "names");
    });

    // ---- stamps and durations -----------------------------------------------------------------------------------

    runCase("clock: durations within one boot come from esp_time, even without world time", [] {
        Rig r(false, false, false);
        r.cfg.bootId = 77;
        r.build(false, false, false);
        r.esp.advanceS(10);
        const Stamp a = r.clock->stamp();
        r.esp.advanceMs(90500);
        const Stamp b = r.clock->stamp();
        Seconds d = -1;
        check(a.quality == 0 && b.quality == 0, "quality none");
        check(elapsedSeconds(a, b, d) && d == 90, "90.5 s -> 90 s");
        check(elapsedSeconds(b, a, d) && d == -90, "reversed order is negative");
    });

    runCase("clock: durations across boots need a real world time on both ends", [] {
        Rig r1;
        r1.cfg.bootId = 1;
        r1.build(true, true, true);
        r1.clock->sync(true);
        r1.esp.advanceS(100);
        const Stamp early = r1.clock->stamp();
        check(early.quality == static_cast<uint8_t>(Quality::Rtc) && early.world == kT0 + 100, "stamp: world and quality");

        Rig r2;
        r2.cfg.bootId = 2;
        r2.build(true, true, true);
        r2.rtc.time = kT0 + 7200;
        r2.clock->sync(true);
        const Stamp late = r2.clock->stamp();
        Seconds d = 0;
        check(elapsedSeconds(early, late, d) && d == 7100, "rtc -> rtc across boots: 7100 s");

        // retained and ntp count as real
        Rig r3;
        r3.cfg.bootId = 3;
        r3.build(true, true, true);
        r3.rtc.state = RtcState::Absent;
        r3.net.isAvailable = false;
        r3.sys.ok = true;
        r3.sys.time = kT0 + 9000;
        r3.clock->sync(true);
        const Stamp ret = r3.clock->stamp();
        check(ret.quality == static_cast<uint8_t>(Quality::Retained) && elapsedSeconds(early, ret, d) && d == 8900, "retained counts");

        // none on one end: unknown
        Rig r4(false, false, false);
        r4.cfg.bootId = 4;
        r4.build(false, false, false);
        const Stamp none = r4.clock->stamp();
        d = 12345;
        check(!elapsedSeconds(early, none, d) && d == 12345, "later stamp without world time: unknown, out untouched");
        check(!elapsedSeconds(none, late, d), "earlier stamp without world time: unknown");
        Rig r5(false, false, false);
        r5.cfg.bootId = 5;
        r5.build(false, false, false);
        check(!elapsedSeconds(none, r5.clock->stamp(), d), "both without world time, different boots: unknown");
    });

    runCase("clock: bootId 0 gives no same-boot shortcut", [] {
        Rig r(false, false, false);   // bootId 0
        const Stamp a = r.clock->stamp();
        r.esp.advanceS(5);
        const Stamp b = r.clock->stamp();
        Seconds d = 0;
        check(!elapsedSeconds(a, b, d), "unknown without a boot id and without world time");

        Rig w;   // bootId 0, but world time
        w.clock->sync(true);
        const Stamp c = w.clock->stamp();
        w.esp.advanceS(5);
        const Stamp e = w.clock->stamp();
        check(elapsedSeconds(c, e, d) && d == 5, "known through the world time");
    });

    runCase("clock: stamp is plain data", [] {
        check(std::is_trivially_copyable<Stamp>::value, "trivially copyable");
        check(sizeof(Stamp) == 24, "24 bytes: " + str(static_cast<long long>(sizeof(Stamp))));
    });

    runCase("clock: quality names", [] {
        check(std::string(qualityName(Quality::Rtc)) == "rtc" && std::string(qualityName(Quality::Ntp)) == "ntp" &&
                  std::string(qualityName(Quality::Retained)) == "retained" && std::string(qualityName(Quality::None)) == "none",
              "names");
        check(!isReal(Quality::None) && isReal(Quality::Retained) && isReal(Quality::Ntp) && isReal(Quality::Rtc), "isReal");
        check(std::string(rtcStateName(RtcState::Invalid)) == "invalid" && std::string(ntpOutcomeName(NtpOutcome::Timeout)) == "timeout", "state names");
    });
}

}  // namespace fwtest
