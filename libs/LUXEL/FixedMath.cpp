// LUXEL - fixed-point math (see LUXEL/FixedMath.h).

#include "LUXEL/FixedMath.h"

namespace luxel {

namespace {

// sin(i * 90 degrees / 64) * 16384, i = 0..64 (quarter wave, in flash).
constexpr int16_t kSinQuarter[65] = {
    0,     402,   804,   1205,  1606,  2006,  2404,  2801,  3196,  3590,  3981,  4370,  4756,  5139,  5520,  5897,  6270,
    6639,  7005,  7366,  7723,  8076,  8423,  8765,  9102,  9434,  9760,  10080, 10394, 10702, 11003, 11297, 11585, 11866,
    12140, 12406, 12665, 12916, 13160, 13395, 13623, 13842, 14053, 14256, 14449, 14635, 14811, 14978, 15137, 15286, 15426,
    15557, 15679, 15791, 15893, 15986, 16069, 16143, 16207, 16261, 16305, 16340, 16364, 16379, 16384,
};

}  // namespace

int32_t sinQ14(int angle) {
    const int a = angle & 255;
    if (a < 64) return kSinQuarter[a];
    if (a < 128) return kSinQuarter[128 - a];
    if (a < 192) return -kSinQuarter[a - 128];
    return -kSinQuarter[256 - a];
}

int32_t cosQ14(int angle) {
    return sinQ14(angle + 64);
}

int32_t sinQ14Phase(uint16_t phase) {
    const int a = phase >> 8;
    const int32_t f = phase & 255;
    const int32_t s0 = sinQ14(a);
    const int32_t s1 = sinQ14(a + 1);
    // Arithmetic shift: difference * f / 256, rounded toward minus infinity (same on both platforms).
    return s0 + (((s1 - s0) * f) >> 8);
}

int32_t smoothQ8(int32_t t) {
    if (t <= 0) return 0;
    if (t >= 256) return 256;
    return (t * t * (768 - 2 * t)) >> 16;
}

void rotateFx(fx x, fx y, int angle, fx& outX, fx& outY) {
    if ((angle & 255) == 0) {
        outX = x;
        outY = y;
        return;
    }
    const int64_t c = cosQ14(angle);
    const int64_t s = sinQ14(angle);
    outX = static_cast<fx>((x * c - y * s) >> 14);
    outY = static_cast<fx>((x * s + y * c) >> 14);
}

uint32_t isqrt64(uint64_t v) {
    uint64_t res = 0;
    uint64_t bit = static_cast<uint64_t>(1) << 62;
    while (bit > v) bit >>= 2;
    while (bit != 0) {
        if (v >= res + bit) {
            v -= res + bit;
            res = (res >> 1) + bit;
        } else {
            res >>= 1;
        }
        bit >>= 2;
    }
    return static_cast<uint32_t>(res);
}

}  // namespace luxel
