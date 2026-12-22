// The time the device was off (Pet::restOff): the needs sink with protective rates, nothing else happens. Platform neutral.
//
// The game minute (minute_) stands still in the off time: no aging, no stage change, the timers of the pet (minute-based) stand. Only
// the clock (clockOffset_) runs on. The needs are calculated in blocks of up to 60 minutes; a block ends at every phase boundary:
// start and end of the quiet time (Schonzeit), Taghell, the end of the daycare by its maximum duration, satiety or fun reaching the
// floor of 20, and the time of a heap (the heap clock runs on in the off time with the rules of the minute step, the only dice).
// Rules (docs: konzept_spiel_tag "Wenn das Gerät aus ist"):
//   - satiety, hygiene (with the dirt of each lying heap) and fun sink with the day rate, in the quiet time with the quiet time rate
//     (brake, brakeSpass; hygiene dirt of the heaps: not with poopRest); satiety and fun not below kOffFloor (a lower value stays);
//   - HP stays, no illness, no death, no aging; fitness never sinks, but a pet that slept when the device went off regains it in the
//     blocks of the quiet time like in night sleep (gNight);
//   - the lamp goes on at Taghell by itself (also in the egg);
//   - in the daycare its rules apply (floors of the hand-over or "sinks slowly") until its maximum duration, counted in real time
//     (betrStart_ moves forward by the minutes spent in it), afterwards the off rules;
//   - egg: only the clock and the lamp;
//   - at the end: outside the quiet time the pet is awake (night sleep and nap end), inside it sleeps on; then kGraceMinutes game
//     minutes without HP loss from deficits (graceUntil_).

#include <cmath>

#include "src/core/game/game.h"

namespace tama {
namespace game {

namespace {

constexpr int32_t kBlockMax = 60;

int32_t modDay(int32_t minute) { return ((minute % kMinPerDay) + kMinPerDay) % kMinPerDay; }

// Smallest k >= 1 with value - k * rate <= kOffFloor (the block in which the floor is reached); 0 = not reached (already at or below
// the floor, or no rate).
int32_t minutesToFloor(double value, double rate) {
    if (!(value > kOffFloor) || !(rate > 0)) return 0;
    const double k = std::ceil((value - kOffFloor) / rate);
    return k < 1 ? 1 : (k > 1e9 ? 1000000000 : static_cast<int32_t>(k));
}

// Value after k minutes of the rate, not below the floor kOffFloor (a value at or below it does not change).
double sinkToFloor(double value, double rate, int32_t k) {
    if (!(value > kOffFloor)) return value;
    const double v = value - rate * k;
    return v < kOffFloor ? kOffFloor : v;
}

}  // namespace

OffReport Pet::restOff(int32_t minutes) {
    OffReport rep;
    if (r_ == nullptr || !alive() || minutes <= 0) return rep;
    const Rules& K = *r_;
    // clock of the last minute step; the off minute k (1..minutes) has the clock base + k and the virtual game minute minute_ + k
    const int32_t base = startMin_ + minute_ + clockOffset_;
    const int32_t taghell = static_cast<int32_t>(K.taghell);
    rep.minutes = minutes;

    if (mode_ == kEgg) {
        // egg: only the clock and the lamp (it goes on at Taghell if that minute lies in the off time)
        int32_t k0 = modDay(taghell - base);  // off minute of the first Taghell
        if (k0 == 0) k0 = kMinPerDay;
        if (k0 <= minutes) lampOn_ = true;
    } else {
        const bool slept = asleep();
        const double fitF = hp < K.sterbenU ? K.fSterben : (hp < K.krankU ? K.fSchwach : 1);
        const double dS = K.rSatt * K.hungerF[stage_], dP = K.rSpass * K.spielF[stage_], dH = K.rHyg * K.hygF[stage_];
        // game minutes in the daycare that are left (the minute step that ends it is not one of them), see tick()
        int32_t dcLeft = mode_ == kDaycare ? K.betrMax - (minute_ - betrStart_) - 1 : 0;
        int32_t dcSpent = 0;
        int32_t lampFrom = lampOn_ ? 0 : -1;  // off minutes already passed when the lamp went on (-1: it did not)
        int32_t t = 0;
        while (t < minutes) {
            if (mode_ == kDaycare && dcLeft <= 0) {  // the maximum duration is over: like tick() (awake, counts as an activity)
                mode_ = kAwake;
                lastAct_ = minute_;
                rep.daycareEnded = true;
            }
            const bool dc = mode_ == kDaycare;
            int32_t len = minutes - t < kBlockMax ? minutes - t : kBlockMax;
            if (dc && len > dcLeft) len = dcLeft;
            // the block keeps one quiet time class and ends at Taghell (that minute is its last one)
            const bool schon = K.schon.has(modDay(base + t + 1));
            for (int32_t k = 1; k <= len; k++) {
                const int32_t m = modDay(base + t + k);
                if (K.schon.has(m) != schon) {
                    len = k - 1;
                    break;
                }
                if (m == taghell) {
                    len = k;
                    break;
                }
            }
            // the heap clock: the block ends in the off minute it runs out (not while a heap waits for a meal)
            int32_t dueAt = -1;  // off minute in which the clock runs out (-1: none)
            if (!poopWait_) {
                const double due = std::ceil(poopDue_ - minute_);  // the virtual game minute is minute_ + off minute
                dueAt = due < static_cast<double>(t) + 1 ? t + 1 : static_cast<int32_t>(due);
                if (dueAt - t < len) len = dueAt - t;
            }
            // satiety or fun reach the floor: the block ends there
            const double rSatt = dS * (schon ? K.brake : 1), rSpass = dP * (schon ? K.brakeSpass : 1);
            if (!dc) {
                const int32_t a = minutesToFloor(satt, rSatt), b = minutesToFloor(spass, rSpass);
                if (a > 0 && a < len) len = a;
                if (b > 0 && b < len) len = b;
            }
            // needs of the block
            if (dc) {
                if (K.betrMode == 1) {  // sinks slowly down to the floors of the hand-over
                    const double f = K.betrAbbau;
                    satt = satt - dS * f * len < betrFloor_[0] ? betrFloor_[0] : satt - dS * f * len;
                    spass = spass - dP * f * len < betrFloor_[2] ? betrFloor_[2] : spass - dP * f * len;
                    fit = fit - K.rFit * fitF * f * len < betrFloor_[1] ? betrFloor_[1] : fit - K.rFit * fitF * f * len;
                } else {  // lower limits
                    satt = satt - dS * len < K.bSatt ? K.bSatt : satt - dS * len;
                    spass = spass - dP * len < K.bSpass ? K.bSpass : spass - dP * len;
                    fit = fit - K.rFit * fitF * len < K.bFit ? K.bFit : fit - K.rFit * fitF * len;
                }
                dcLeft -= len;
                dcSpent += len;
            } else {
                satt = sinkToFloor(satt, rSatt, len);
                spass = sinkToFloor(spass, rSpass, len);
                const double dD = K.poopDrain * poopCount_;
                const double hygRate = schon ? dH * K.brake + (K.poopRest ? 0 : dD * K.brake) : dH + dD;
                hyg -= hygRate * len;
                if (hyg < 0) hyg = 0;
                if (slept && schon) {
                    fit += K.gNight * len;
                    if (fit > 100) fit = 100;
                }
            }
            t += len;
            // the heap clock ran out in the last minute of the block (rules of step 3 of tick())
            if (dueAt == t) {
                // in the daycare the heap expires; otherwise a heap lying below the limits appears (the quiet time counts as the
                // protected night sleep: poopNightMax), the clock starts anew after a heap, an omitted one or an expired one; without
                // a meal since the last heap it waits for the next one
                if (!dc && poopFed_ && poopCount_ < K.poopMax && !(schon && K.poopNightMax > 0 && poopCount_ >= K.poopNightMax)) {
                    poopAge_[poopCount_] = 0;
                    poops_[poopCount_++] = minute_;  // the game minute stands: the heap has the age 0 when the device is on again
                    rep.poops++;
                }
                if (poopFed_ || dc) {
                    poopFed_ = false;
                    planPoop();
                    poopDue_ += t;  // from the virtual game minute minute_ + t
                } else {
                    poopWait_ = true;
                }
            }
            // Taghell was the last minute of the block: the lamp goes on by itself
            if (modDay(base + t) == taghell) {
                if (!lampOn_) {
                    lampOn_ = true;
                    lampFrom = t - 1;
                }
                if (sleepLit_) sleepLit_ = false;
            }
        }
        // the daycare went on while the device was off: its maximum duration counts in real time
        if (mode_ == kDaycare) betrStart_ -= dcSpent;
        // the heap clock goes on from here with the game minute: back from the virtual minutes to minute_
        if (!poopWait_) poopDue_ -= minutes;
        if (lampOn_) {
            const int32_t onMin = minutes - (lampFrom > 0 ? lampFrom : 0);
            lightOnMin_ = lightOnMin_ > 2000000000 - onMin ? 2000000000 : lightOnMin_ + onMin;
        }
        // the end: outside the quiet time the pet is awake, inside it sleeps on
        if (asleep() && !K.schon.has(modDay(base + minutes))) {
            mode_ = kAwake;
            sleepLit_ = false;
        }
        rep.woke = slept && !asleep();
        const int32_t until = minute_ + kGraceMinutes;
        if (until > graceUntil_) graceUntil_ = until;
    }

    clockOffset_ += minutes;
    if (minute_ >= 0) {  // what the console reads between two minute steps: the clock and the state of the last step
        const int32_t abs = startMin_ + minute_ + clockOffset_;
        const int32_t mod = abs % kMinPerDay;
        MinuteInfo n{};
        n.minute = info_.minute;
        n.abs = abs;
        n.mod = mod;
        n.day = (abs - mod) / kMinPerDay;
        n.egg = mode_ == kEgg;
        n.mode0 = mode_;
        n.schon = K.schon.has(mod);
        info_ = n;
    }
    return rep;
}

}  // namespace game
}  // namespace tama
