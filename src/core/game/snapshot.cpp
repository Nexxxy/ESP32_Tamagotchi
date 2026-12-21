// Snapshot of the pet: Pet::snapshot() and Pet::restore(), field by field through one list of the fields (Pet::io).
// Platform neutral (no heap, no exceptions); the same words on every platform.

#include <cstring>

#include "src/core/game/game.h"

namespace tama {
namespace game {

namespace {

// Writes the fields of Pet::io as words into a PetSnapshot (the fields are only read).
class WordWriter {
public:
    explicit WordWriter(PetSnapshot& s) : s_(s) {
        s_.count = 0;
        for (uint32_t& w : s_.words) w = 0;  // unused words are zero: the same life gives the same bytes (checksum, comparison)
    }

    template <class T>
    void n(const T& v) {
        put(static_cast<uint32_t>(static_cast<int32_t>(v)));
    }
    void f64(const double& v) {
        uint64_t b = 0;
        std::memcpy(&b, &v, sizeof b);
        put(static_cast<uint32_t>(b));
        put(static_cast<uint32_t>(b >> 32));
    }
    // up to 32 booleans in one word
    void flags(bool* const* b, int count) {
        uint32_t w = 0;
        for (int k = 0; k < count; k++) w |= *b[k] ? 1u << k : 0u;
        put(w);
    }
    bool ok() const { return !overflow_; }

private:
    void put(uint32_t w) {
        if (s_.count < static_cast<uint32_t>(kPetSnapshotWords)) s_.words[s_.count++] = w;
        else overflow_ = true;
    }
    PetSnapshot& s_;
    bool overflow_ = false;
};

// Reads the fields of Pet::io from a PetSnapshot; reading beyond the words used marks the data bad.
class WordReader {
public:
    explicit WordReader(const PetSnapshot& s) : s_(s) {}

    template <class T>
    void n(T& v) {
        v = static_cast<T>(static_cast<int32_t>(get()));
    }
    void f64(double& v) {
        const uint64_t lo = get();
        const uint64_t hi = get();
        const uint64_t b = lo | (hi << 32);
        std::memcpy(&v, &b, sizeof v);
    }
    void flags(bool* const* b, int count) {
        const uint32_t w = get();
        for (int k = 0; k < count; k++) *b[k] = ((w >> k) & 1u) != 0;
    }
    // every word was read, none was missing
    bool ok() const { return !bad_ && pos_ == s_.count; }

private:
    uint32_t get() {
        if (pos_ < s_.count && pos_ < static_cast<uint32_t>(kPetSnapshotWords)) return s_.words[pos_++];
        bad_ = true;
        return 0;
    }
    const PetSnapshot& s_;
    uint32_t pos_ = 0;
    bool bad_ = false;
};

// The data members of Pet in their declaration order (types only): when Pet gets a field, sizeof(Pet) changes, the static_assert
// below breaks and points here: add the field to Pet::io and to this list, and raise kSaveVersion (console.h). Only a field that fits
// into the padding of the class would escape this check; the round trip test of the save data (tools/sim, test_save.cpp) catches a
// field that Pet::io forgot only if its value differs between two runs.
struct PetLayout {
    double hp, satt, fit, spass, hyg;
    const Rules* r;
    rng::Mulberry32* rng;
    MinuteInfo info;
    int32_t startMin, minute, total;
    int32_t ends[kStageCount + 1];
    uint8_t mode;
    int stage;
    bool lampOn;
    int32_t lampOffAt, lightOnMin, lastAct;
    bool nightWoke, sleepLit;
    int32_t poops[kMaxPoops];
    int32_t poopAge[kMaxPoops];
    int poopCount;
    double poopDue;
    bool poopFed, poopWait;
    bool sick;
    double buffUntil;
    int32_t betrStart;
    double betrFloor[3];
    double causeLoss[kCauseCount];
    bool defAct[kCauseCount];
    bool defStrong[kCauseCount];
    bool defMid[kCauseCount];
    bool dead;
    bool over;
    int32_t endMin;
    int8_t cause;
    int32_t day;
    bool ln, lnOn;
    double lnFloor;
    bool al, alOn;
    double alFloor;
    int32_t alUsed;
    int32_t lastLook;
    int32_t clockOffset;
    int32_t lastCare;
    int32_t graceUntil;
};
static_assert(sizeof(Pet) == sizeof(PetLayout),
              "Pet got a field (or lost one): add it to Pet::io and PetLayout in snapshot.cpp and raise kSaveVersion (console.h)");

}  // namespace

template <class A>
void Pet::io(A& a) {
    a.f64(hp);
    a.f64(satt);
    a.f64(fit);
    a.f64(spass);
    a.f64(hyg);
    a.n(startMin_);
    a.n(minute_);
    a.n(total_);
    for (int32_t& e : ends_) a.n(e);
    a.n(mode_);
    a.n(stage_);
    a.n(lampOffAt_);
    a.n(lightOnMin_);
    a.n(lastAct_);
    for (int32_t& p : poops_) a.n(p);
    for (int32_t& p : poopAge_) a.n(p);
    a.n(poopCount_);
    a.f64(poopDue_);
    a.f64(buffUntil_);
    a.n(betrStart_);
    for (double& f : betrFloor_) a.f64(f);
    for (double& l : causeLoss_) a.f64(l);
    a.n(endMin_);
    a.n(cause_);
    a.n(day_);
    a.f64(lnFloor_);
    a.f64(alFloor_);
    a.n(alUsed_);
    a.n(lastLook_);
    a.n(clockOffset_);
    a.n(lastCare_);
    a.n(graceUntil_);
    // MinuteInfo of the last minute step (the console reads it between two steps)
    a.n(info_.minute);
    a.n(info_.abs);
    a.n(info_.mod);
    a.n(info_.day);
    a.n(info_.mode0);
    a.n(info_.poopPlanned);
    bool* flags[] = {&lampOn_,
                     &nightWoke_,
                     &sleepLit_,
                     &poopFed_,
                     &poopWait_,
                     &sick_,
                     &dead_,
                     &over_,
                     &ln_,
                     &lnOn_,
                     &al_,
                     &alOn_,
                     &info_.newDay,
                     &info_.egg,
                     &info_.schon,
                     &info_.prot,
                     &info_.poopAppeared,
                     &info_.poopWaits,
                     &info_.poopExpired,
                     &info_.poopSkipped,
                     &info_.illness,
                     &info_.died,
                     &info_.napStart,
                     &info_.nightStart};
    static_assert(sizeof(flags) / sizeof(flags[0]) <= 32, "the flags are written in one word");
    a.flags(flags, static_cast<int>(sizeof(flags) / sizeof(flags[0])));
    bool* deficits[3 * kCauseCount];
    int k = 0;
    for (bool& b : defAct_) deficits[k++] = &b;
    for (bool& b : defStrong_) deficits[k++] = &b;
    for (bool& b : defMid_) deficits[k++] = &b;
    a.flags(deficits, k);
}

void Pet::snapshot(PetSnapshot& out) const {
    WordWriter w(out);
    const_cast<Pet*>(this)->io(w);  // the writer only reads the fields
}

bool Pet::restore(const PetSnapshot& in, const Rules& rules, rng::Mulberry32& rng) {
    Pet t;
    WordReader r(in);
    t.io(r);
    if (!r.ok()) return false;
    // values the rest of the code uses as indexes or cases
    const bool valid = t.mode_ <= kEgg && t.stage_ >= 0 && t.stage_ <= kStageCount && t.poopCount_ >= 0 && t.poopCount_ <= kMaxPoops &&
                       t.cause_ >= kCauseNone && t.cause_ < kCauseCount && t.minute_ >= -1 && t.clockOffset_ >= 0;
    if (!valid) return false;
    t.r_ = &rules;
    t.rng_ = &rng;
    *this = t;
    return true;
}

}  // namespace game
}  // namespace tama
