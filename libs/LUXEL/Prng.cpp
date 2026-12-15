// LUXEL - PCG32 and hashes (see LUXEL/Prng.h).

#include "LUXEL/Prng.h"

namespace luxel {

uint32_t hash32(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    x ^= x >> 16;
    return x;
}

uint32_t hashCombine(uint32_t a, uint32_t b) {
    return hash32(a ^ (hash32(b) + 0x9E3779B9u + (a << 6) + (a >> 2)));
}

uint32_t hash2d(int32_t x, int32_t y, uint32_t seed) {
    uint32_t h = seed ^ 0xA511E9B3u;
    h = hash32(h ^ static_cast<uint32_t>(x) * 0x27D4EB2Fu);
    h = hash32(h ^ static_cast<uint32_t>(y) * 0x165667B1u);
    return h;
}

uint32_t deriveSeed(uint32_t seed, SeedSalt salt) {
    return hashCombine(seed, static_cast<uint32_t>(salt));
}

Pcg32::Pcg32(uint32_t seed, uint32_t stream) : state_(0), inc_((static_cast<uint64_t>(stream) << 1) | 1u) {
    next();
    state_ += seed;
    next();
}

uint32_t Pcg32::next() {
    const uint64_t old = state_;
    state_ = old * 6364136223846793005ULL + inc_;
    const uint32_t xorshifted = static_cast<uint32_t>(((old >> 18) ^ old) >> 27);
    const uint32_t rot = static_cast<uint32_t>(old >> 59);
    return (xorshifted >> rot) | (xorshifted << ((32 - rot) & 31));
}

uint32_t Pcg32::below(uint32_t n) {
    if (n == 0) return 0;
    return static_cast<uint32_t>((static_cast<uint64_t>(next()) * n) >> 32);
}

int32_t Pcg32::range(int32_t lo, int32_t hi) {
    if (hi <= lo) return lo;
    return lo + static_cast<int32_t>(below(static_cast<uint32_t>(hi - lo) + 1u));
}

bool Pcg32::chance(uint32_t p256) {
    return (next() >> 24) < p256;
}

uint8_t Pcg32::weighted(const uint8_t* weights, uint8_t count) {
    uint32_t sum = 0;
    for (uint8_t i = 0; i < count; ++i) sum += weights[i];
    if (sum == 0) return 0;
    uint32_t r = below(sum);
    for (uint8_t i = 0; i < count; ++i) {
        if (r < weights[i]) return i;
        r -= weights[i];
    }
    return static_cast<uint8_t>(count - 1);
}

}  // namespace luxel
