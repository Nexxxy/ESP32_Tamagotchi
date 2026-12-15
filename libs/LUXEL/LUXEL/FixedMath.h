/*
 * LUXEL - fixed-point math (Q8.8 in int32_t) and angles.
 *
 * All lengths in the engine are Q8.8: 256 = 1 pixel of the native buffer (25x20). This lets
 * ESP32 and PC compute bit-identically (no floating point in the render path, only integer
 * arithmetic with defined shifts), so the same DNA yields the same image on both.
 *
 * Angles: 256 units per revolution (0 = no rotation, 64 = 90 degrees clockwise on the
 * screen, because y points down). sinQ14/cosQ14 return Q1.14 from a quarter-wave table
 * in flash.
 */
#ifndef LUXEL_FIXEDMATH_H
#define LUXEL_FIXEDMATH_H

#include <stdint.h>

namespace luxel {

using fx = int32_t;  // Q8.8

constexpr int kFxShift = 8;
constexpr fx kFxOne = 1 << kFxShift;
constexpr fx kFxHalf = kFxOne / 2;

constexpr fx fxFromInt(int v) {
    return static_cast<fx>(v) * kFxOne;
}

// Tenths of a pixel -> Q8.8 (helper for readable tables: T(45) = 4.5 px).
constexpr int16_t T(int tenths) {
    return static_cast<int16_t>(tenths * kFxOne / 10);
}

// Product of two Q8.8 values (rounded toward minus infinity, same on both platforms).
constexpr fx fxMul(fx a, fx b) {
    return static_cast<fx>((static_cast<int64_t>(a) * b) >> kFxShift);
}

// Value times a factor in 1/256 (percent-like scaling: k = 256 means 1.0).
constexpr fx fxScale(fx a, int k256) {
    return static_cast<fx>((static_cast<int64_t>(a) * k256) >> 8);
}

// floor(a) as whole pixels (arithmetic shift = floor, also for negative values).
constexpr int fxFloor(fx a) {
    return a >> kFxShift;
}

// ceil(a) as whole pixels.
constexpr int fxCeil(fx a) {
    return -((-a) >> kFxShift);
}

// Linear interpolation between a and b with t in 0..255 (255 = b).
constexpr fx fxLerp(fx a, fx b, int t255) {
    return a + static_cast<fx>((static_cast<int64_t>(b - a) * t255) / 255);
}

template <class T_>
constexpr T_ pvMin(T_ a, T_ b) {
    return a < b ? a : b;
}
template <class T_>
constexpr T_ pvMax(T_ a, T_ b) {
    return a > b ? a : b;
}
template <class T_>
constexpr T_ pvClamp(T_ v, T_ lo, T_ hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

// Angle in 1/256 revolution; result Q1.14 (16384 = 1.0).
int32_t sinQ14(int angle);
int32_t cosQ14(int angle);

// Fine phase (Q16: 65536 = one revolution) -> sin in Q1.14, linearly interpolated between
// the table entries (animation: smooth oscillations without stair steps).
int32_t sinQ14Phase(uint16_t phase);

// Smooth transition 0..256 -> 0..256 (smoothstep 3t^2 - 2t^3, integer).
int32_t smoothQ8(int32_t t256);

// Rotates (x, y) by angle (Q8.8 in and out).
void rotateFx(fx x, fx y, int angle, fx& outX, fx& outY);

// Integer square root (floor) for 64-bit values.
uint32_t isqrt64(uint64_t v);

}  // namespace luxel

#endif /* LUXEL_FIXEDMATH_H */
