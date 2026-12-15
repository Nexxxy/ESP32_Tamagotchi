// LUXEL - stamp tables (see LUXEL/Stamps.h). Facing right; mirroring
// happens during rasterization.

#include "LUXEL/Stamps.h"

namespace luxel {

namespace {

constexpr uint8_t N = kStampNone;
constexpr uint8_t D = kStampDark;
constexpr uint8_t I = kStampIris;
constexpr uint8_t G = kStampGlint;
constexpr uint8_t O = kStampNose;
constexpr uint8_t U = kStampTongue;

constexpr StampDef kStamps[static_cast<int>(StampId::Count)] = {
    {2, 2, 0, 0, {D, G, I, D, N, N, N, N, N}, StampId::EyeRoundDark},  // EyeRound
    {1, 1, 0, 0, {D, N, N, N, N, N, N, N, N}, StampId::EyeDotDark},    // EyeDot
    {1, 2, 0, 0, {D, I, N, N, N, N, N, N, N}, StampId::EyeTallDark},   // EyeTall
    {3, 2, 1, 0, {N, D, N, D, N, D, N, N, N}, StampId::EyeHappyDark},  // EyeHappy
    {1, 1, 0, 0, {O, N, N, N, N, N, N, N, N}, StampId::Nose},          // Nose
    {2, 1, 1, 0, {O, O, N, N, N, N, N, N, N}, StampId::NoseWide},      // NoseWide
    {1, 2, 0, 0, {U, U, N, N, N, N, N, N, N}, StampId::Tongue},        // Tongue
    {2, 2, 0, 0, {I, D, I, D, N, N, N, N, N}, StampId::EyeSlitDark},   // EyeSlit
    {2, 2, 0, 0, {I, G, I, D, N, N, N, N, N}, StampId::EyeRoundDark},  // EyeRoundDark
    {1, 1, 0, 0, {G, N, N, N, N, N, N, N, N}, StampId::EyeDotDark},    // EyeDotDark
    {1, 2, 0, 0, {G, I, N, N, N, N, N, N, N}, StampId::EyeTallDark},   // EyeTallDark
    {3, 2, 1, 0, {N, I, N, I, N, I, N, N, N}, StampId::EyeHappyDark},  // EyeHappyDark
    {3, 2, 0, 0, {I, D, I, I, D, I, N, N, N}, StampId::EyeSlitDark},   // EyeSlitDark
};

}  // namespace

const StampDef& stampDef(StampId id) {
    const uint8_t i = static_cast<uint8_t>(id);
    return kStamps[i < static_cast<uint8_t>(StampId::Count) ? i : 0];
}

}  // namespace luxel
