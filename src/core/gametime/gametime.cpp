// Game clock (see gametime.h).
#include "src/core/gametime/gametime.h"

namespace gametime {

uint64_t GameClock::pendingAt(uint64_t nowUs) const {
    const uint64_t elapsed = nowUs > lastUs_ ? nowUs - lastUs_ : 0;
    if (factor_ == 0 || elapsed == 0) return pendingUs_;
    // saturate instead of wrapping (weeks at factor 1440 are far below the limit; this only guards absurd values)
    const uint64_t room = UINT64_MAX - pendingUs_;
    if (elapsed > room / factor_) return UINT64_MAX;
    return pendingUs_ + elapsed * factor_;
}

void GameClock::accrue(uint64_t nowUs) {
    pendingUs_ = pendingAt(nowUs);
    if (nowUs > lastUs_) lastUs_ = nowUs;
}

void GameClock::reset(uint64_t nowUs) {
    lastUs_ = nowUs;
    pendingUs_ = 0;
}

void GameClock::setFactor(uint32_t factor, uint64_t nowUs) {
    accrue(nowUs);  // the time up to now counts with the old factor
    factor_ = factor > kMaxFactor ? kMaxFactor : factor;
}

uint32_t GameClock::take(uint64_t nowUs) {
    accrue(nowUs);
    const uint64_t minutes = pendingUs_ / kGameUsPerMinute;
    pendingUs_ %= kGameUsPerMinute;
    return minutes > UINT32_MAX ? UINT32_MAX : static_cast<uint32_t>(minutes);
}

uint64_t GameClock::usToNextMinute(uint64_t nowUs) const {
    if (factor_ == 0) return kNever;
    const uint64_t pending = pendingAt(nowUs);
    if (pending >= kGameUsPerMinute) return 0;  // a whole minute is due already
    const uint64_t needGameUs = kGameUsPerMinute - pending;
    return (needGameUs + factor_ - 1) / factor_;  // round up to whole real microseconds
}

}  // namespace gametime
