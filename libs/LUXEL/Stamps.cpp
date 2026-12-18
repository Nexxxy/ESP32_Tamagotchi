// LUXEL - stamp tables (see LUXEL/Stamps.h). Facing right; mirroring
// happens during rasterization.
//
// One table per detail (PetCanvas::kDetail): 1 = classic 25x20 art, 2 = redrawn for the finer canvas
// (every classic pixel is a 2x2 block there; the hand-drawn shapes round off the corners),
// 3 = redrawn for the three times finer canvas (same footprint as the classic art enlarged by 3, rounded),
// 4..6 = that art resampled.

#include "LUXEL/Stamps.h"

namespace luxel {

namespace {

constexpr uint8_t N = kStampNone;
constexpr uint8_t D = kStampDark;
constexpr uint8_t I = kStampIris;
constexpr uint8_t G = kStampGlint;
constexpr uint8_t O = kStampNose;
constexpr uint8_t U = kStampTongue;

constexpr int kStampCount = static_cast<int>(StampId::Count);

#if LUXEL_PET_DETAIL == 2

// Rows are always a multiple of 2 high (the blink logic works on pairs of rows).
constexpr StampDef kStamps[kStampCount] = {
    // EyeRound
    {4, 4, 0, 0, {N, D, D, N, D, G, I, D, D, I, I, D, N, D, D, N}, StampId::EyeRoundDark},
    // EyeDot
    {2, 2, 0, 0, {D, D, D, D}, StampId::EyeDotDark},
    // EyeTall
    {2, 4, 0, 0, {D, D, D, D, I, I, I, I}, StampId::EyeTallDark},
    // EyeHappy
    {6, 4, 2, 0, {N, N, D, D, N, N, N, D, N, N, D, N, D, N, N, N, N, D, N, N, N, N, N, N}, StampId::EyeHappyDark},
    // Nose
    {2, 2, 0, 0, {O, O, O, O}, StampId::Nose},
    // NoseWide
    {4, 2, 2, 0, {O, O, O, O, N, O, O, N}, StampId::NoseWide},
    // Tongue
    {2, 4, 0, 0, {U, U, U, U, U, U, U, U}, StampId::Tongue},
    // EyeSlit
    {4, 4, 0, 0, {N, I, D, N, I, I, D, I, I, I, D, I, N, I, D, N}, StampId::EyeSlitDark},
    // EyeRoundDark
    {4, 4, 0, 0, {N, I, I, N, I, G, I, I, I, I, D, D, N, I, D, N}, StampId::EyeRoundDark},
    // EyeDotDark
    {2, 2, 0, 0, {G, I, I, I}, StampId::EyeDotDark},
    // EyeTallDark
    {2, 4, 0, 0, {G, I, I, I, I, I, I, I}, StampId::EyeTallDark},
    // EyeHappyDark
    {6, 4, 2, 0, {N, N, I, I, N, N, N, I, N, N, I, N, I, N, N, N, N, I, N, N, N, N, N, N}, StampId::EyeHappyDark},
    // EyeSlitDark
    {5, 4, 0, 0, {N, I, D, I, N, I, I, D, I, I, I, I, D, I, I, N, I, D, I, N}, StampId::EyeSlitDark},
};

#elif LUXEL_PET_DETAIL >= 3

// Redrawn for the three times finer canvas: the same footprint as the classic art enlarged by 3, but with rounded
// corners, a rim around the eye and a glint of its own. Rows are always a multiple of 3 high (blink logic).
// Detail 4 to 6 resample this art (nearest neighbour, exact at 3 and 6), see resample() below.
struct BaseStamp {
    uint8_t w, h, ox, oy;
    uint8_t code[54];
    StampId dark;
};

constexpr BaseStamp kBase[kStampCount] = {
    // EyeRound
    {6, 6, 0, 0, {N, D, D, D, D, N,
                  D, G, G, I, I, D,
                  D, G, I, I, I, D,
                  D, I, I, I, I, D,
                  D, I, I, I, I, D,
                  N, D, D, D, D, N}, StampId::EyeRoundDark},
    // EyeDot
    {3, 3, 0, 0, {N, D, N,
                  D, D, D,
                  N, D, N}, StampId::EyeDotDark},
    // EyeTall
    {3, 6, 0, 0, {N, D, N,
                  D, D, D,
                  D, D, D,
                  I, I, I,
                  I, I, I,
                  N, I, N}, StampId::EyeTallDark},
    // EyeHappy
    {9, 6, 3, 0, {N, N, D, D, D, D, D, N, N,
                  N, D, D, N, N, N, D, D, N,
                  D, D, N, N, N, N, N, D, D,
                  N, N, N, N, N, N, N, N, N,
                  N, N, N, N, N, N, N, N, N,
                  N, N, N, N, N, N, N, N, N}, StampId::EyeHappyDark},
    // Nose
    {3, 3, 0, 0, {O, O, O,
                  O, O, O,
                  N, O, N}, StampId::Nose},
    // NoseWide
    {6, 3, 3, 0, {O, O, O, O, O, O,
                  N, O, O, O, O, N,
                  N, N, O, O, N, N}, StampId::NoseWide},
    // Tongue
    {3, 6, 0, 0, {U, U, U,
                  U, U, U,
                  U, U, U,
                  U, U, U,
                  U, U, U,
                  N, U, N}, StampId::Tongue},
    // EyeSlit
    {6, 6, 0, 0, {N, I, I, D, I, N,
                  I, I, I, D, D, I,
                  I, I, I, D, D, I,
                  I, I, I, D, D, I,
                  I, I, I, D, D, I,
                  N, I, I, D, I, N}, StampId::EyeSlitDark},
    // EyeRoundDark
    {6, 6, 0, 0, {N, I, I, I, I, N,
                  I, G, G, I, I, I,
                  I, G, I, I, I, I,
                  I, I, I, D, D, I,
                  I, I, I, D, D, I,
                  N, I, I, I, I, N}, StampId::EyeRoundDark},
    // EyeDotDark
    {3, 3, 0, 0, {N, G, N,
                  G, G, I,
                  N, I, N}, StampId::EyeDotDark},
    // EyeTallDark
    {3, 6, 0, 0, {N, G, N,
                  G, G, I,
                  G, I, I,
                  I, I, I,
                  I, I, I,
                  N, I, N}, StampId::EyeTallDark},
    // EyeHappyDark
    {9, 6, 3, 0, {N, N, I, I, I, I, I, N, N,
                  N, I, I, N, N, N, I, I, N,
                  I, I, N, N, N, N, N, I, I,
                  N, N, N, N, N, N, N, N, N,
                  N, N, N, N, N, N, N, N, N,
                  N, N, N, N, N, N, N, N, N}, StampId::EyeHappyDark},
    // EyeSlitDark
    {9, 6, 0, 0, {N, N, I, I, D, I, I, N, N,
                  N, I, I, I, D, I, I, I, N,
                  I, I, I, I, D, I, I, I, I,
                  I, I, I, I, D, I, I, I, I,
                  N, I, I, I, D, I, I, I, N,
                  N, N, I, I, D, I, I, N, N}, StampId::EyeSlitDark},
};

struct StampTable {
    StampDef def[kStampCount];
};

// The base art scaled to S / 3 of its size (every size of the base art is a multiple of 3, so the result is a whole
// number of pixels, and a multiple of S high).
constexpr StampTable resample(const BaseStamp (&src)[kStampCount], int s) {
    StampTable t{};
    for (int n = 0; n < kStampCount; ++n) {
        const BaseStamp& b = src[n];
        StampDef& d = t.def[n];
        d.w = static_cast<uint8_t>(b.w / 3 * s);
        d.h = static_cast<uint8_t>(b.h / 3 * s);
        d.ox = static_cast<uint8_t>(b.ox / 3 * s);
        d.oy = static_cast<uint8_t>(b.oy / 3 * s);
        d.dark = b.dark;
        for (int j = 0; j < d.h; ++j) {
            for (int i = 0; i < d.w; ++i) {
                // Source pixel under the centre of this pixel.
                const int sx = (2 * i + 1) * 3 / (2 * s), sy = (2 * j + 1) * 3 / (2 * s);
                d.code[j * d.w + i] = b.code[sy * b.w + sx];
            }
        }
    }
    return t;
}

constexpr StampTable kTable = resample(kBase, PetCanvas::kDetail);
constexpr const StampDef* kStamps = kTable.def;

#else

// Classic art (detail 1).
constexpr int kK = 1;  // enlargement of the classic art

struct ClassicStamp {
    uint8_t w, h, ox, oy;
    uint8_t code[9];
    StampId dark;
};

constexpr ClassicStamp kClassic[kStampCount] = {
    {2, 2, 0, 0, {D, G, I, D}, StampId::EyeRoundDark},  // EyeRound
    {1, 1, 0, 0, {D}, StampId::EyeDotDark},             // EyeDot
    {1, 2, 0, 0, {D, I}, StampId::EyeTallDark},         // EyeTall
    {3, 2, 1, 0, {N, D, N, D, N, D}, StampId::EyeHappyDark},  // EyeHappy
    {1, 1, 0, 0, {O}, StampId::Nose},                   // Nose
    {2, 1, 1, 0, {O, O}, StampId::NoseWide},            // NoseWide
    {1, 2, 0, 0, {U, U}, StampId::Tongue},              // Tongue
    {2, 2, 0, 0, {I, D, I, D}, StampId::EyeSlitDark},   // EyeSlit
    {2, 2, 0, 0, {I, G, I, D}, StampId::EyeRoundDark},  // EyeRoundDark
    {1, 1, 0, 0, {G}, StampId::EyeDotDark},             // EyeDotDark
    {1, 2, 0, 0, {G, I}, StampId::EyeTallDark},         // EyeTallDark
    {3, 2, 1, 0, {N, I, N, I, N, I}, StampId::EyeHappyDark},  // EyeHappyDark
    {3, 2, 0, 0, {I, D, I, I, D, I}, StampId::EyeSlitDark},   // EyeSlitDark
};

struct StampTable {
    StampDef def[kStampCount];
};

constexpr StampTable enlarge(const ClassicStamp (&src)[kStampCount], int k) {
    StampTable t{};
    for (int n = 0; n < kStampCount; ++n) {
        const ClassicStamp& s = src[n];
        StampDef& d = t.def[n];
        d.w = static_cast<uint8_t>(s.w * k);
        d.h = static_cast<uint8_t>(s.h * k);
        d.ox = static_cast<uint8_t>(s.ox * k);
        d.oy = static_cast<uint8_t>(s.oy * k);
        d.dark = s.dark;
        for (int j = 0; j < d.h; ++j) {
            for (int i = 0; i < d.w; ++i) d.code[j * d.w + i] = s.code[(j / k) * s.w + i / k];
        }
    }
    return t;
}

constexpr StampTable kTable = enlarge(kClassic, kK);
constexpr const StampDef* kStamps = kTable.def;

#endif

}  // namespace

const StampDef& stampDef(StampId id) {
    const uint8_t i = static_cast<uint8_t>(id);
    return kStamps[i < static_cast<uint8_t>(StampId::Count) ? i : 0];
}

}  // namespace luxel
