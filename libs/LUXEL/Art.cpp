// LUXEL - procedural images (see LUXEL/Art.h).

#include "LUXEL/Art.h"

#include <stddef.h>

namespace luxel {

namespace {

// Data tables: aligned by hand, clang-format must not rewrap them.
// clang-format off
constexpr ArtShape kRoomBackground[] = {
    {  0, 12,   0,   0,  70,  40},
    {  0,  3,   5,   0,   1,  39},
    {  0,  3,  15,   0,   1,  39},
    {  0,  3,  25,   0,   1,  39},
    {  0,  3,  35,   0,   1,  39},
    {  0,  3,  45,   0,   1,  39},
    {  0,  3,  55,   0,   1,  39},
    {  0,  3,  65,   0,   1,  39},
    {  0,  1,   0,  39,  70,   1},
    {  0, 14,   0,  40,  70,  20},
    {  0,  5,   0,  45,  70,   1},
    {  0,  5,   0,  52,  70,   1},
    {  0,  5,  18,  40,   1,   5},
    {  0,  5,  52,  40,   1,   5},
    {  0,  5,  34,  46,   1,   6},
    {  0,  5,  10,  53,   1,   7},
    {  0,  5,  60,  53,   1,   7},
};
constexpr ArtShape kWindowSun[] = {
    // Frame, sky, a glow ring around the sun that pulses (phases 1, 2), the sun, a cloud that drifts and bobs (phases 0..2), the cross bars.
    {  0,  1,   0,   0,  32,  32},
    {  0, 12,   2,   2,  28,  28},
    { 23,  7,  17,   3,  12,  12},
    { 31,  7,  16,   2,  14,  14},
    {  1,  7,  18,   4,  10,  10},
    {  9,  1,   4,  21,  11,   6},
    {  9,  1,   8,  18,   9,   9},
    { 17,  1,   5,  21,  11,   6},
    { 17,  1,   9,  18,   9,   9},
    { 25,  1,   5,  22,  11,   6},
    { 25,  1,   9,  19,   9,   9},
    {  0,  1,  15,   2,   2,  28},
    {  0,  1,   2,  15,  28,   2},
};
constexpr ArtShape kWindowMoon[] = {
    // Frame, sky, moon (crescent), three stars that twinkle in turn (phases 0..2) and a night cloud that drifts and bobs.
    {  0,  1,   0,   0,  32,  32},
    {  0, 11,   2,   2,  28,  28},
    {  1,  7,  18,   4,  10,  10},
    {  1, 11,  21,   2,  10,  10},
    {  0,  1,   6,   6,   1,   1},
    {  0,  1,  10,  22,   1,   1},
    {  0,  1,  24,  24,   1,   1},
    {  0,  1,   8,  11,   1,   1},
    {  8,  1,   5,   6,   1,   1},
    {  8,  1,   7,   6,   1,   1},
    {  8,  1,   6,   5,   1,   1},
    {  8,  1,   6,   7,   1,   1},
    { 16,  1,  23,  24,   1,   1},
    { 16,  1,  25,  24,   1,   1},
    { 16,  1,  24,  23,   1,   1},
    { 16,  1,  24,  25,   1,   1},
    { 24,  1,   9,  22,   1,   1},
    { 24,  1,  11,  22,   1,   1},
    { 24,  1,  10,  21,   1,   1},
    { 24,  1,  10,  23,   1,   1},
    {  9,  2,   3,  25,  11,   5},
    {  9,  2,   7,  23,   9,   7},
    { 17,  2,   4,  25,  11,   5},
    { 17,  2,   8,  23,   9,   7},
    { 25,  2,   4,  26,  11,   5},
    { 25,  2,   8,  24,   9,   7},
    {  0,  1,  15,   2,   2,  28},
    {  0,  1,   2,  15,  28,   2},
};
constexpr ArtShape kStar[] = {
    {  0,  7,   3,   0,   2,   8},
    {  0,  7,   0,   3,   8,   2},
    {  0,  7,   2,   2,   4,   4},
    {  0,  1,   3,   3,   2,   2},
};
constexpr ArtShape kLampOn[] = {
    {  0,  2,   7,   0,   2,  14},
    {  1,  7,   4,  19,   8,   8},
    {  2,  6,   1,  12,  14,  11},
    {  0,  6,   1,  21,  14,   2},
    {  6,  7,   3,  26,   1,  29},
    {  6,  7,   8,  28,   8,  31},
    {  6,  7,  12,  26,  14,  29},
};
constexpr ArtShape kLampOff[] = {
    {  0,  2,   7,   0,   2,  14},
    {  1,  2,   4,  19,   8,   8},
    {  2,  3,   1,  12,  14,  11},
    {  0,  3,   1,  21,  14,   2},
};
constexpr ArtShape kDoor[] = {
    {  0,  5,   0,   0,  24,  48},
    {  0, 14,   2,   2,  20,  46},
    {  0,  5,   5,   6,  14,  16},
    {  0, 14,   6,   7,  12,  14},
    {  0,  5,   5,  27,  14,  17},
    {  0, 14,   6,  28,  12,  15},
    {  1,  7,  17,  23,   3,   3},
};
constexpr ArtShape kDoorNote[] = {
    {  0,  5,   0,   0,  24,  48},
    {  0, 14,   2,   2,  20,  46},
    {  0,  5,   5,   6,  14,  16},
    {  0, 14,   6,   7,  12,  14},
    {  0,  5,   5,  27,  14,  17},
    {  0, 14,   6,  28,  12,  15},
    {  1,  7,  17,  23,   3,   3},
    {  0,  1,   5,   9,  14,  13},
    {  0,  2,   7,  13,  10,   1},
    {  0,  2,   7,  16,  10,   1},
    {  0,  2,   7,  19,   7,   1},
    {  1,  4,  11,   8,   3,   3},
};
constexpr ArtShape kPoop[] = {
    {  1,  0,   0,  11,  20,   9},
    {  1,  0,   2,   7,  16,   9},
    {  1,  0,   5,   3,  11,   9},
    {  2,  0,   7,   0,   7,   7},
    {  1, 14,   1,  12,  18,   7},
    {  1, 14,   3,   8,  14,   7},
    {  1, 14,   6,   4,   9,   7},
    {  2, 14,   8,   1,   5,   5},
    {  1,  1,   6,  11,   3,   3},
    {  1,  1,  11,  11,   3,   3},
    {  0,  0,   7,  12,   1,   1},
    {  0,  0,  12,  12,   1,   1},
    { 14,  3,   3,   8,   1,   5},
    { 14,  3,   1,   5,   3,   2},
    { 22,  3,  17,   8,  19,   5},
    { 22,  3,  19,   5,  17,   2},
};
constexpr ArtShape kStink[] = {
    {  9,  8,   1,   4,   8,   7},
    {  9,  8,   6,   1,   9,   9},
    {  9,  8,  11,   4,   8,   7},
    {  9,  9,   7,   5,   3,   3},
    { 17,  8,   2,   2,   8,   7},
    { 17,  8,   6,   3,   9,   9},
    { 17,  8,  11,   1,   8,   7},
    { 17,  9,  11,   6,   3,   3},
};
constexpr ArtShape kFlies[] = {
    {  9,  3,   1,   1,   2,   2},
    {  9,  3,   3,   1,   2,   2},
    {  9,  0,   1,   2,   4,   3},
    {  9,  3,  13,   3,   2,   2},
    {  9,  3,  15,   3,   2,   2},
    {  9,  0,  13,   4,   4,   3},
    {  9,  3,   7,   7,   2,   2},
    {  9,  3,   9,   7,   2,   2},
    {  9,  0,   7,   8,   4,   3},
    { 17,  3,   3,   4,   2,   2},
    { 17,  3,   5,   4,   2,   2},
    { 17,  0,   3,   5,   4,   3},
    { 17,  3,  11,   0,   2,   2},
    { 17,  3,  13,   0,   2,   2},
    { 17,  0,  11,   1,   4,   3},
    { 17,  3,   9,   8,   2,   2},
    { 17,  3,  11,   8,   2,   2},
    { 17,  0,   9,   9,   4,   3},
};
constexpr ArtShape kSymHunger[] = {
    {  1, 14,   6,   1,   9,   9},
    { 38,  1,   7,   9,   3,  13},
    {  1,  1,   0,  11,   4,   4},
    {  1,  1,   3,  12,   4,   4},
    {  1,  6,   8,   3,   3,   3},
};
constexpr ArtShape kSymBored[] = {
    {  1,  7,   1,   1,  14,  14},
    {  0,  0,   4,   6,   3,   1},
    {  0,  0,   9,   6,   3,   1},
    {  0,  0,   5,  11,   6,   1},
};
constexpr ArtShape kSymDirty[] = {
    {  1, 14,   3,   4,  10,   9},
    {  1, 14,   1,   8,   5,   5},
    {  1, 14,  10,   9,   6,   5},
    {  1, 14,   7,   0,   3,   3},
    {  1, 14,  12,   2,   3,   3},
    {  1, 14,   1,   2,   2,   2},
};
constexpr ArtShape kSymFull[] = {
    {  1,  6,   1,   2,  14,  13},
    {  1,  7,   4,   6,   8,   8},
    {  1,  0,   7,  10,   2,   2},
    {  1,  0,   5,   3,   2,   2},
    {  1,  0,   9,   3,   2,   2},
};
constexpr ArtShape kSymTired[] = {
    {  1,  7,   1,   1,  14,  14},
    {  0,  0,   3,   6,   4,   1},
    {  0,  0,   9,   6,   4,   1},
    {  1,  0,   6,   9,   4,   5},
};
constexpr ArtShape kSymWeak[] = {
    {  0,  1,   1,   4,  12,   8},
    {  0,  0,   2,   5,  10,   6},
    {  0,  1,  13,   6,   2,   4},
    {  0,  4,   3,   6,   2,   4},
};
constexpr ArtShape kSymAlreadyClean[] = {
    {  2, 12,   3,   0,   8,   8},
    {  1, 12,   2,   5,  10,  10},
    {  1,  1,   4,   8,   3,   3},
    { 38,  8,   8,  11,  10,  13},
    { 38,  8,  10,  13,  14,   7},
};
constexpr ArtShape kSymNoPoop[] = {
    {  1, 14,   3,   9,  10,   5},
    {  1, 14,   4,   6,   8,   5},
    {  1, 14,   6,   3,   4,   5},
    { 39,  4,   0,   0,  16,  16},
    { 38,  4,   3,   3,  13,  13},
};
constexpr ArtShape kSymStillDay[] = {
    {  1,  7,   4,   4,   8,   8},
    {  6,  7,   8,   0,   8,   2},
    {  6,  7,   8,  14,   8,  15},
    {  6,  7,   0,   8,   2,   8},
    {  6,  7,  14,   8,  15,   8},
    {  6,  7,   2,   2,   3,   3},
    {  6,  7,  13,  13,  14,  14},
    {  6,  7,  13,   3,  14,   2},
    {  6,  7,   2,  14,   3,  13},
};
constexpr ArtShape kSymClock[] = {
    {  1,  1,   1,   1,  14,  14},
    { 39,  2,   1,   1,  14,  14},
    {  6,  0,   8,   8,   8,   4},
    {  6,  0,   8,   8,  11,   8},
};
constexpr ArtShape kSymIllnessDeath[] = {
    {  1,  1,   2,   0,  12,  12},
    {  0,  1,   5,  10,   6,   5},
    {  1,  0,   4,   4,   3,   4},
    {  1,  0,   9,   4,   3,   4},
    {  2,  0,   7,   8,   2,   2},
    {  0,  0,   6,  12,   1,   3},
    {  0,  0,   9,  12,   1,   3},
};
constexpr ArtShape kSymSick[] = {
    {  0,  1,   6,   0,   4,  11},
    {  1,  1,   4,   8,   8,   8},
    {  0,  4,   7,   4,   2,   8},
    {  1,  4,   6,  10,   4,   4},
    {  0,  2,  10,   2,   2,   1},
    {  0,  2,  10,   5,   2,   1},
};
constexpr ArtShape kSymZzz[] = {
    {  6,  1,   1,   9,   6,   9},
    {  6,  1,   6,   9,   1,  14},
    {  6,  1,   1,  14,   6,  14},
    { 22,  1,   8,   1,  14,   1},
    { 22,  1,  14,   1,   8,   7},
    { 22,  1,   8,   7,  14,   7},
};
constexpr ArtShape kMenuPlay[] = {
    // Ball: red, white seam, dark ring, highlight.
    {  1,  4,   4,   4,  40,  40},
    { 39,  1,  14,   4,  20,  40},
    {  7,  5,   4,   4,  40,  40},
    {  1,  1,  11,   9,   8,   5},
};
constexpr ArtShape kMenuFeed[] = {
    // Bowl with a mound of food: mound, kibbles, rim, tapering body.
    {  1, 14,  10,   8,  28,  22},
    {  1,  6,  16,  11,   7,   6},
    {  1,  6,  26,  14,   7,   6},
    {  1,  6,  20,  19,   6,   5},
    {  1,  6,  13,  18,   5,   5},
    {  0,  4,   5,  27,  38,   5},
    {  0,  4,   7,  32,  34,   4},
    {  0,  4,   9,  36,  30,   4},
    {  0,  4,  12,  40,  24,   3},
    {  0,  5,  12,  43,  24,   2},
    {  0, 15,   9,  28,  10,   2},
};
constexpr ArtShape kMenuClean[] = {
    // Broom: handle, ferrule, head with bristles, soap bubbles.
    { 38, 14,  36,   4,  22,  24},
    {  0,  6,  16,  22,  12,   5},
    {  0,  7,   9,  27,  26,  10},
    {  6,  6,  12,  37,  12,  44},
    {  6,  6,  18,  37,  18,  44},
    {  6,  6,  24,  37,  24,  44},
    {  6,  6,  30,  37,  30,  44},
    {  7, 12,  37,  22,   8,   8},
    {  7, 12,  40,  32,   6,   6},
    {  7, 12,  36,  40,   5,   5},
};
constexpr ArtShape kMenuBathe[] = {
    // Tub with feet, bubbles above it.
    {  7,  1,  10,   5,  10,  10},
    {  7,  1,  22,   2,   8,   8},
    {  7,  1,  30,  10,   9,   9},
    {  0,  2,  10,  41,   6,   5},
    {  0,  2,  32,  41,   6,   5},
    {  1, 12,   6,  24,  36,  18},
    {  0,  1,   2,  22,  44,   5},
    {  0,  1,  10,  30,  10,   2},
};
constexpr ArtShape kMenuMedicine[] = {
    // Bottle: cap, neck, outline, white body with red cross and a shine.
    {  0,  2,  14,   3,  20,   8},
    {  0,  3,  17,  10,  14,   4},
    {  0,  2,   7,  13,  34,  32},
    {  0,  1,   9,  15,  30,  28},
    {  0,  4,  20,  20,   8,  20},
    {  0,  4,  14,  26,  20,   8},
    {  0,  3,  11,  17,   2,  22},
};
constexpr ArtShape kMenuCare[] = {
    // Heart with highlights.
    {  1,  4,   4,   6,  22,  22},
    {  1,  4,  22,   6,  22,  22},
    {  3,  4,   4,  18,  40,  26},
    {  1, 15,  10,  11,   8,   6},
    {  1,  1,  19,  10,   3,   3},
};
constexpr ArtShape kMenuBack[] = {
    // Arrow to the left.
    {  4,  1,   4,   8,  22,  32},
    {  0,  1,  24,  19,  20,  10},
};
constexpr ArtShape kMenuSelect[] = {
    // Corner brackets of the selection frame.
    {  0,  7,   0,   0,  16,   3},
    {  0,  7,   0,   0,   3,  16},
    {  0,  7,  32,   0,  16,   3},
    {  0,  7,  45,   0,   3,  16},
    {  0,  7,   0,  45,  16,   3},
    {  0,  7,   0,  32,   3,  16},
    {  0,  7,  32,  45,  16,   3},
    {  0,  7,  45,  32,   3,  16},
};
constexpr ArtShape kFoodFish[] = {
    {  4, 10,  14,   6,   9,  13},
    {  1, 10,   2,   7,  16,  11},
    {  1, 12,   6,  13,   8,   3},
    {  1,  1,   4,   9,   4,   4},
    {  0,  0,   5,  10,   2,   2},
};
constexpr ArtShape kFoodOwlFish[] = {
    {  4,  6,  14,   6,   9,  13},
    {  1,  6,   2,   7,  16,  11},
    { 38,  7,  10,   8,  10,  16},
    { 38,  7,  13,   9,  13,  15},
    {  1,  1,   4,   9,   4,   4},
    {  0,  0,   5,  10,   2,   2},
};
constexpr ArtShape kFoodBone[] = {
    {  0,  1,   6,  10,  12,   4},
    {  1,  1,   2,   6,   6,   7},
    {  1,  1,   2,  11,   6,   7},
    {  1,  1,  16,   6,   6,   7},
    {  1,  1,  16,  11,   6,   7},
};
constexpr ArtShape kFoodCake[] = {
    {  0, 14,   3,  12,  18,   9},
    {  0, 15,   3,   9,  18,   4},
    {  1, 15,   5,  11,   3,   4},
    {  1, 15,  11,  11,   3,   4},
    {  1, 15,  16,  11,   3,   4},
    {  0,  1,   3,  16,  18,   2},
    {  0, 12,  11,   4,   2,   5},
    {  2,  7,  10,   0,   4,   5},
};
// Status icons: red heart, meat drumstick with bone, lightning bolt, pair of music notes, three dirt spots.
constexpr ArtShape kStatHp[] = {
    {  1,  4,   2,   3,  11,  11},
    {  1,  4,  11,   3,  11,  11},
    {  3,  4,   2,   9,  20,  13},
    {  1, 15,   5,   6,   4,   4},
};
constexpr ArtShape kStatSatiety[] = {
    { 70,  1,   5,  19,  13,  11},
    {  1,  1,   2,  16,   5,   5},
    {  1,  1,   5,  18,   5,   5},
    {  1, 14,  10,   7,   8,   8},
    {  1, 14,  10,   2,  12,  12},
    {  1,  6,  15,   4,   4,   3},
};
constexpr ArtShape kStatFitness[] = {
    {  0,  7,  12,   2,   6,   2},
    {  0,  7,  11,   4,   6,   2},
    {  0,  7,  10,   6,   6,   2},
    {  0,  7,   9,   8,   6,   2},
    {  0,  7,   7,  10,  12,   2},
    {  0,  7,   6,  12,  12,   2},
    {  0,  7,  10,  14,   6,   2},
    {  0,  7,   9,  16,   5,   2},
    {  0,  7,   8,  18,   4,   2},
    {  0,  7,   7,  20,   3,   2},
};
constexpr ArtShape kStatFun[] = {
    { 70, 15,  10,   5,  20,   3},
    {  0, 15,   9,   4,   2,  14},
    {  0, 15,  19,   2,   2,  14},
    {  1, 15,   4,  15,   7,   6},
    {  1, 15,  14,  13,   7,   6},
};
constexpr ArtShape kStatHygiene[] = {
    {  1, 14,   3,   3,   8,   7},
    {  1, 14,   7,   6,   5,   5},
    {  1, 14,  14,   7,   7,   8},
    {  1, 14,  13,  11,   5,   5},
    {  1, 14,   5,  14,   9,   7},
    {  1, 14,   3,  16,   5,   4},
};
constexpr ArtShape kLevelNormal[] = {
    {  2,  8,   5,   5,  14,  10},
    {  3,  8,   5,   8,  14,  10},
};
constexpr ArtShape kLevelHard[] = {
    {  2,  6,   1,   6,  11,   8},
    {  3,  6,   1,   8,  11,   8},
    {  2,  6,  12,   6,  11,   8},
    {  3,  6,  12,   8,  11,   8},
};
constexpr ArtShape kLevelUltra[] = {
    {  2,  4,   7,   0,  10,   7},
    {  3,  4,   7,   2,  10,   7},
    {  2,  4,   1,  12,  10,   7},
    {  3,  4,   1,  14,  10,   7},
    {  2,  4,  13,  12,  10,   7},
    {  3,  4,  13,  14,  10,   7},
};
constexpr ArtShape kAnswerYes[] = {
    {102,  8,   3,  12,   9,  18},
    {102,  8,   9,  18,  20,   5},
};
constexpr ArtShape kAnswerNo[] = {
    {102,  4,   5,   5,  19,  19},
    {102,  4,  19,   5,   5,  19},
};
constexpr ArtShape kCodeDot[] = {
    {  1,  1,   1,   1,   6,   6},
};
constexpr ArtShape kScreenTitle[] = {
    {  0, 12,   0,   0,  70,  60},
    {  1,  7,  52,   5,  12,  12},
    {  1,  1,   6,   8,  16,   7},
    {  1,  1,  12,   5,  11,   9},
    {  1,  1,  32,  12,  13,   5},
    {  1,  8,   0,  40,  46,  34},
    {  1,  9,  32,  44,  44,  30},
    {  0,  8,   0,  52,  70,   8},
    {  1,  1,  13,  36,  11,  15},
    {  1,  3,  15,  40,   3,   3},
    {  1,  3,  20,  45,   2,   2},
    {  1,  3,  16,  47,   2,   2},
    {  1, 15,  29,  32,  13,  18},
    {  1,  4,  31,  36,   3,   3},
    {  1,  4,  38,  44,   2,   2},
    {  1,  4,  32,  46,   2,   2},
    {  1,  7,  47,  36,  11,  15},
    {  1,  6,  49,  40,   3,   3},
    {  1,  6,  54,  45,   2,   2},
    {  1,  6,  50,  47,   2,   2},
};
constexpr ArtShape kScreenComingSoon[] = {
    {  0,  2,   0,   0,  70,  60},
    {  3, 12,  24,  10,  22,  21},
    {  2, 12,  24,  30,  22,  21},
    {  3,  7,  29,  17,  12,  13},
    {  0,  7,  34,  29,   2,  16},
    {  2,  7,  28,  40,  14,  10},
    {  0, 14,  21,   7,  28,   4},
    {  0, 14,  21,  49,  28,   4},
    {  1,  3,   8,  12,   3,   3},
    {  1,  3,  59,  40,   3,   3},
    {  1,  3,  57,  14,   2,   2},
};
constexpr ArtShape kScreenReset[] = {
    {  0,  5,   0,   0,  70,  60},
    {103,  1,  18,  11,  34,  34},
    {  0,  5,  35,   6,  20,  19},
    {  5,  1,  34,   6,  11,  13},
    {  2,  7,  28,  21,  14,  13},
    {  0,  0,  34,  25,   2,   5},
    {  0,  0,  34,  31,   2,   2},
};

#define LUXEL_ART(id, gw, gh) {k##id, sizeof(k##id) / sizeof(k##id[0]), gw, gh}
constexpr ArtDef kArt[] = {
    LUXEL_ART(RoomBackground,   70, 60),
    LUXEL_ART(WindowSun,        32, 32),
    LUXEL_ART(WindowMoon,       32, 32),
    LUXEL_ART(Star,              8,  8),
    LUXEL_ART(LampOn,           16, 32),
    LUXEL_ART(LampOff,          16, 32),
    LUXEL_ART(Door,             24, 48),
    LUXEL_ART(DoorNote,         24, 48),
    LUXEL_ART(Poop,             20, 20),
    LUXEL_ART(Stink,            20, 12),
    LUXEL_ART(Flies,            20, 12),
    LUXEL_ART(SymHunger,        16, 16),
    LUXEL_ART(SymBored,         16, 16),
    LUXEL_ART(SymDirty,         16, 16),
    LUXEL_ART(SymFull,          16, 16),
    LUXEL_ART(SymTired,         16, 16),
    LUXEL_ART(SymWeak,          16, 16),
    LUXEL_ART(SymAlreadyClean,  16, 16),
    LUXEL_ART(SymNoPoop,        16, 16),
    LUXEL_ART(SymStillDay,      16, 16),
    LUXEL_ART(SymClock,         16, 16),
    LUXEL_ART(SymIllnessDeath,  16, 16),
    LUXEL_ART(SymSick,          16, 16),
    LUXEL_ART(SymZzz,           16, 16),
    LUXEL_ART(MenuPlay,         48, 48),
    LUXEL_ART(MenuFeed,         48, 48),
    LUXEL_ART(MenuClean,        48, 48),
    LUXEL_ART(MenuBathe,        48, 48),
    LUXEL_ART(MenuMedicine,     48, 48),
    LUXEL_ART(MenuCare,         48, 48),
    LUXEL_ART(MenuBack,         48, 48),
    LUXEL_ART(MenuSelect,       48, 48),
    LUXEL_ART(FoodFish,         24, 24),
    LUXEL_ART(FoodOwlFish,      24, 24),
    LUXEL_ART(FoodBone,         24, 24),
    LUXEL_ART(FoodCake,         24, 24),
    LUXEL_ART(StatHp,           24, 24),
    LUXEL_ART(StatSatiety,      24, 24),
    LUXEL_ART(StatFitness,      24, 24),
    LUXEL_ART(StatFun,          24, 24),
    LUXEL_ART(StatHygiene,      24, 24),
    LUXEL_ART(LevelNormal,      24, 24),
    LUXEL_ART(LevelHard,        24, 24),
    LUXEL_ART(LevelUltra,       24, 24),
    LUXEL_ART(AnswerYes,        24, 24),
    LUXEL_ART(AnswerNo,         24, 24),
    LUXEL_ART(CodeDot,           8,  8),
    LUXEL_ART(ScreenTitle,      70, 60),
    LUXEL_ART(ScreenComingSoon, 70, 60),
    LUXEL_ART(ScreenReset,      70, 60),
};
#undef LUXEL_ART
static_assert(sizeof(kArt) / sizeof(kArt[0]) == static_cast<size_t>(ImageId::Count), "kArt");

// clang-format on

}  // namespace

const ArtDef& imageArt(ImageId id) {
    const int i = static_cast<int>(id);
    return kArt[i < static_cast<int>(ImageId::Count) ? i : 0];
}

}  // namespace luxel
