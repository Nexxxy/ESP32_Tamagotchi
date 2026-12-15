#include <WorldTime/Clock.h>

namespace worldtime {

const char* qualityName(Quality q) {
    switch (q) {
        case Quality::None: return "none";
        case Quality::Retained: return "retained";
        case Quality::Ntp: return "ntp";
        case Quality::Rtc: return "rtc";
    }
    return "?";
}

const char* rtcStateName(RtcState s) {
    switch (s) {
        case RtcState::Absent: return "absent";
        case RtcState::Invalid: return "invalid";
        case RtcState::Valid: return "valid";
    }
    return "?";
}

const char* setRtcResultName(SetRtcResult r) {
    switch (r) {
        case SetRtcResult::Ok: return "ok";
        case SetRtcResult::NoNetwork: return "no_network";
        case SetRtcResult::NoRtc: return "no_rtc";
        case SetRtcResult::Timeout: return "timeout";
        case SetRtcResult::Error: return "error";
    }
    return "?";
}

const char* ntpOutcomeName(NtpOutcome o) {
    switch (o) {
        case NtpOutcome::NotTried: return "not_tried";
        case NtpOutcome::NoNetwork: return "no_network";
        case NtpOutcome::Ok: return "ok";
        case NtpOutcome::Timeout: return "timeout";
        case NtpOutcome::Error: return "error";
    }
    return "?";
}

bool elapsedSeconds(const Stamp& earlier, const Stamp& later, Seconds& out) {
    if (earlier.bootId != 0 && earlier.bootId == later.bootId) {
        out = (static_cast<Seconds>(later.uptimeMs) - static_cast<Seconds>(earlier.uptimeMs)) / 1000;
        return true;
    }
    if (earlier.quality != static_cast<uint8_t>(Quality::None) && later.quality != static_cast<uint8_t>(Quality::None)) {
        out = later.world - earlier.world;
        return true;
    }
    return false;
}

Now Clock::now() const {
    Now n;
    if (!isReal(quality_)) return n;
    const uint64_t us = esp_.nowUs();
    n.utc = anchorWorld_ + static_cast<Seconds>((us >= anchorUs_ ? us - anchorUs_ : 0) / 1000000);
    n.quality = quality_;
    return n;
}

Stamp Clock::stamp() const {
    const Now n = now();
    Stamp s;
    s.world = n.valid() ? n.utc : 0;
    s.uptimeMs = uptimeMs();
    s.bootId = cfg_.bootId;
    s.quality = static_cast<uint8_t>(n.quality);
    return s;
}

Status Clock::status() const {
    Status st;
    st.quality = quality_;
    st.rtc = rtcState_;
    st.synced = synced_;
    st.lastSyncUtc = lastSyncUtc_;
    st.lastSyncQuality = lastSyncQuality_;
    const uint64_t us = esp_.nowUs();
    if (synced_) st.lastSyncAgoS = static_cast<uint32_t>((us >= lastSyncUs_ ? us - lastSyncUs_ : 0) / 1000000);
    st.syncCount = syncCount_;
    st.uptimeS = static_cast<uint32_t>(us / 1000000);
    return st;
}

void Clock::emit(const Event& e) const {
    if (handler_ != nullptr) handler_(handlerCtx_, e);
}

void Clock::adopt(Seconds utc, Quality q, uint64_t atUs, SyncReport* report) {
    const Quality old = quality_;
    bool jumped = false;
    Seconds delta = 0;
    if (isReal(old)) {
        const Seconds predicted = anchorWorld_ + static_cast<Seconds>((atUs >= anchorUs_ ? atUs - anchorUs_ : 0) / 1000000);
        delta = utc - predicted;
        const Seconds mag = delta < 0 ? -delta : delta;
        jumped = mag > static_cast<Seconds>(cfg_.jumpThresholdS);
    }

    anchorWorld_ = utc;
    anchorUs_ = atUs;
    quality_ = q;
    synced_ = true;
    lastSyncUtc_ = utc;
    lastSyncQuality_ = q;
    lastSyncUs_ = atUs;

    if (report != nullptr) {
        report->jumped = jumped;
        report->jumpS = jumped ? delta : 0;
    }

    // Keep the platform's system time in step so it can be retained over a soft reset (not after reading it from there).
    if (q != Quality::Retained && src_.system != nullptr) src_.system->set(utc);

    if (q != old) {
        Event e;
        e.kind = Event::Kind::SourceChanged;
        e.from = old;
        e.to = q;
        emit(e);
    }
    if (jumped) {
        Event e;
        e.kind = Event::Kind::Jump;
        e.from = old;
        e.to = q;
        e.deltaS = delta;
        emit(e);
    }
}

Clock::NtpTry Clock::fetchNtp(bool interactive) {
    NtpTry t;
    if (src_.ntp == nullptr || src_.net == nullptr || !src_.net->available()) {
        t.outcome = NtpOutcome::NoNetwork;
        return t;
    }
    if (!src_.net->acquire(interactive)) {
        src_.net->release();
        t.outcome = NtpOutcome::NoNetwork;
        return t;
    }
    Seconds utc = 0;
    const NtpResult res = src_.ntp->fetch(cfg_.ntpTimeoutMs, utc);
    t.atUs = esp_.nowUs();  // before the connection is released (switching the radio off takes a while)
    src_.net->release();
    switch (res) {
        case NtpResult::Ok:
            if (plausible(utc)) {
                t.outcome = NtpOutcome::Ok;
                t.utc = utc;
            } else {
                t.outcome = NtpOutcome::Error;
            }
            break;
        case NtpResult::Timeout: t.outcome = NtpOutcome::Timeout; break;
        case NtpResult::Error: t.outcome = NtpOutcome::Error; break;
    }
    return t;
}

SyncReport Clock::sync(bool interactive) {
    SyncReport r;
    r.before = quality_;
    ++syncCount_;
    bool done = false;

    // 1. rtc_time
    rtcState_ = RtcState::Absent;
    if (src_.rtc != nullptr) {
        Seconds t = 0;
        RtcState st = src_.rtc->read(t);
        const uint64_t at = esp_.nowUs();
        if (st == RtcState::Valid && !plausible(t)) st = RtcState::Invalid;
        rtcState_ = st;
        if (st == RtcState::Valid) {
            adopt(t, Quality::Rtc, at, &r);
            done = true;
        }
    }
    r.rtc = rtcState_;

    // 2. ntp_time (also fixes a present but invalid RTC)
    if (!done && src_.ntp != nullptr && src_.net != nullptr) {
        const NtpTry n = fetchNtp(interactive);
        r.ntp = n.outcome;
        if (n.outcome == NtpOutcome::Ok) {
            adopt(n.utc, Quality::Ntp, n.atUs, &r);
            done = true;
            if (rtcState_ == RtcState::Invalid && src_.rtc != nullptr && src_.rtc->write(n.utc)) {
                r.rtcWritten = true;
                rtcState_ = RtcState::Valid;
            }
        }
    }

    // 3. retained system time, only while there is no world time at all
    if (!done && quality_ == Quality::None && src_.system != nullptr) {
        Seconds t = 0;
        if (src_.system->get(t) && plausible(t)) {
            adopt(t, Quality::Retained, esp_.nowUs(), &r);
            done = true;
        }
    }

    r.after = quality_;
    return r;
}

bool Clock::pollRtc(SyncReport* report) {
    if (src_.rtc == nullptr || syncCount_ == 0 || rtcState_ != RtcState::Absent) return false;
    Seconds ignored = 0;
    if (src_.rtc->read(ignored) == RtcState::Absent) return false;
    const SyncReport r = sync(false);
    if (report != nullptr) *report = r;
    return true;
}

SetRtcResult Clock::setRtcFromNtp(bool interactive) {
    if (src_.rtc == nullptr) return SetRtcResult::NoRtc;
    Seconds ignored = 0;
    rtcState_ = src_.rtc->read(ignored);
    if (rtcState_ == RtcState::Absent) return SetRtcResult::NoRtc;

    const NtpTry n = fetchNtp(interactive);
    switch (n.outcome) {
        case NtpOutcome::Ok: break;
        case NtpOutcome::Timeout: return SetRtcResult::Timeout;
        case NtpOutcome::Error: return SetRtcResult::Error;
        default: return SetRtcResult::NoNetwork;
    }
    adopt(n.utc, Quality::Ntp, n.atUs, nullptr);  // the NTP time is good whatever happens to the RTC
    if (!src_.rtc->write(n.utc)) return SetRtcResult::Error;
    rtcState_ = RtcState::Valid;
    return SetRtcResult::Ok;
}

}  // namespace worldtime
