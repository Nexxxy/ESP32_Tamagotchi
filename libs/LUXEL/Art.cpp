// LUXEL - procedural images (see LUXEL/Art.h).

#include "LUXEL/Art.h"

#include <stddef.h>

namespace luxel {

namespace {

// Data tables: aligned by hand, clang-format must not rewrap them.
// clang-format off
// Short names for the tables: shape kinds, thickness (1 unit is the default), animation phases, base colours.
constexpr uint8_t RECT = 0, ELL = 1, TRIU = 2, TRID = 3, TRIL = 4, TRIR = 5, LINE = 6, RING = 7;
constexpr uint8_t TH2 = 1 << 5, TH3 = 2 << 5, TH4 = 3 << 5;
constexpr uint8_t PH0 = 1 << 3, PH1 = 2 << 3, PH2 = 3 << 3;
constexpr uint8_t cBlack = 0, cWhite = 1, cDkGray = 2, cLtGray = 3, cRed = 4, cDkRed = 5, cOrange = 6, cYellow = 7;
constexpr uint8_t cGreen = 8, cDkGreen = 9, cBlue = 10, cDkBlue = 11, cLtBlue = 12, cPurple = 13, cBrown = 14, cPink = 15;

constexpr ArtShape kRoomBackground[] = {
    // Wall: gradient, wallpaper stripes, ceiling shade, wainscot with rail and panels, skirting board.
    {RECT, ac::WallTop, 0, 0, 140, 80, afx::GradV, ac::WallBottom},
    {RECT, cWhite, 6, 0, 8, 76, afx::Alpha(2)},
    {RECT, cWhite, 14, 0, 1, 76, afx::Alpha(4)},
    {RECT, cWhite, 26, 0, 8, 76, afx::Alpha(2)},
    {RECT, cWhite, 34, 0, 1, 76, afx::Alpha(4)},
    {RECT, cWhite, 46, 0, 8, 76, afx::Alpha(2)},
    {RECT, cWhite, 54, 0, 1, 76, afx::Alpha(4)},
    {RECT, cWhite, 66, 0, 8, 76, afx::Alpha(2)},
    {RECT, cWhite, 74, 0, 1, 76, afx::Alpha(4)},
    {RECT, cWhite, 86, 0, 8, 76, afx::Alpha(2)},
    {RECT, cWhite, 94, 0, 1, 76, afx::Alpha(4)},
    {RECT, cWhite, 106, 0, 8, 76, afx::Alpha(2)},
    {RECT, cWhite, 114, 0, 1, 76, afx::Alpha(4)},
    {RECT, cWhite, 126, 0, 8, 76, afx::Alpha(2)},
    {RECT, cWhite, 134, 0, 1, 76, afx::Alpha(4)},
    {RECT, cBlack, 0, 0, 140, 12, afx::FadeDown | afx::Alpha(4)},
    {RECT, cDkBlue, 0, 57, 140, 19, afx::Alpha(3)},
    {RECT, ac::SkirtLight, 0, 55, 140, 2},
    {RECT, cBlack, 0, 57, 140, 1, afx::Alpha(5)},
    {RECT, cBlack, 0, 58, 1, 17, afx::Alpha(3)},
    {RECT, cWhite, 1, 58, 1, 17, afx::Alpha(3)},
    {RECT, cBlack, 35, 58, 1, 17, afx::Alpha(3)},
    {RECT, cWhite, 36, 58, 1, 17, afx::Alpha(3)},
    {RECT, cBlack, 70, 58, 1, 17, afx::Alpha(3)},
    {RECT, cWhite, 71, 58, 1, 17, afx::Alpha(3)},
    {RECT, cBlack, 105, 58, 1, 17, afx::Alpha(3)},
    {RECT, cWhite, 106, 58, 1, 17, afx::Alpha(3)},
    {RECT, cBlack, 138, 58, 1, 17, afx::Alpha(3)},
    {RECT, cWhite, 139, 58, 1, 17, afx::Alpha(3)},
    {RECT, ac::SkirtLight, 0, 75, 140, 5, afx::GradV, ac::SkirtDark},
    {RECT, cWhite, 0, 75, 140, 1, afx::Alpha(9)},
    // Floor: wood gradient, three rows of planks with seams and joints, a lighter and a darker plank, shadow under the skirting.
    {RECT, ac::WoodFar, 0, 80, 140, 40, afx::GradV, ac::WoodNear},
    {RECT, cWhite, 30, 80, 54, 12, afx::Alpha(1)},
    {RECT, cBlack, 60, 93, 44, 13, afx::Alpha(1)},
    {RECT, cWhite, 90, 107, 50, 13, afx::Alpha(1)},
    {RECT, ac::WoodLine, 0, 92, 140, 1, afx::Alpha(10)},
    {RECT, ac::WoodLight, 0, 93, 140, 1, afx::Alpha(4)},
    {RECT, ac::WoodLine, 0, 106, 140, 1, afx::Alpha(10)},
    {RECT, ac::WoodLight, 0, 107, 140, 1, afx::Alpha(4)},
    {RECT, ac::WoodLine, 30, 80, 1, 12, afx::Alpha(10)},
    {RECT, ac::WoodLine, 84, 80, 1, 12, afx::Alpha(10)},
    {RECT, ac::WoodLine, 122, 80, 1, 12, afx::Alpha(10)},
    {RECT, ac::WoodLine, 14, 93, 1, 13, afx::Alpha(10)},
    {RECT, ac::WoodLine, 60, 93, 1, 13, afx::Alpha(10)},
    {RECT, ac::WoodLine, 104, 93, 1, 13, afx::Alpha(10)},
    {RECT, ac::WoodLine, 40, 107, 1, 13, afx::Alpha(10)},
    {RECT, ac::WoodLine, 90, 107, 1, 13, afx::Alpha(10)},
    {RECT, cBlack, 0, 80, 140, 10, afx::FadeDown | afx::Alpha(6)},
    // Rug under the pet: soft shadow, body, light border ring, inner field.
    {ELL, cBlack, 50, 93, 88, 24, afx::Alpha(3)},
    {ELL, ac::Rug, 52, 91, 84, 24},
    {RING, ac::RugLight, 55, 93, 78, 20, afx::Alpha(8)},
    {ELL, ac::RugLight, 62, 97, 64, 12, afx::Alpha(2)},
};
#include "ArtRooms.inc"

constexpr ArtShape kWindowSun[] = {
    // Frame with a bevel, sky gradient, sun with a halo that pulses (phases 1, 2), a cloud with a shaded belly that drifts and bobs
    // (phases 0..2), glass reflection, cross bars.
    {RECT, cWhite, 0, 0, 32, 32},
    {RECT, ac::FrameShade, 1, 1, 30, 30},
    {RECT, ac::SkyDayTop, 2, 2, 28, 28, afx::GradV, ac::SkyDayLow},
    {ELL, ac::SunCore, 14, 2, 16, 16, afx::Alpha(3)},
    {ELL | PH1, ac::SunCore, 13, 2, 17, 17, afx::Alpha(2)},
    {ELL | PH2, ac::SunCore, 12, 2, 18, 18, afx::Alpha(2)},
    {ELL, ac::SunCore, 17, 5, 10, 10, afx::GradV, ac::SunEdge},
    {ELL, cWhite, 19, 6, 3, 2, afx::Alpha(10)},
    {ELL | PH0, ac::CloudShade, 4, 22, 11, 6},
    {ELL | PH0, ac::CloudShade, 8, 19, 9, 9},
    {ELL | PH0, cWhite, 4, 21, 11, 6},
    {ELL | PH0, cWhite, 8, 18, 9, 9},
    {ELL | PH1, ac::CloudShade, 5, 22, 11, 6},
    {ELL | PH1, ac::CloudShade, 9, 19, 9, 9},
    {ELL | PH1, cWhite, 5, 21, 11, 6},
    {ELL | PH1, cWhite, 9, 18, 9, 9},
    {ELL | PH2, ac::CloudShade, 5, 23, 11, 6},
    {ELL | PH2, ac::CloudShade, 9, 20, 9, 9},
    {ELL | PH2, cWhite, 5, 22, 11, 6},
    {ELL | PH2, cWhite, 9, 19, 9, 9},
    {RECT, cWhite, 15, 2, 2, 28},
    {RECT, cWhite, 2, 15, 28, 2},
    {RECT, ac::FrameShade, 17, 2, 1, 28},
    {RECT, ac::FrameShade, 2, 17, 28, 1},
    {LINE | TH2, cWhite, 5, 13, 13, 5, afx::Alpha(3)},
    {LINE, cWhite, 5, 9, 9, 5, afx::Alpha(3)},
};
constexpr ArtShape kWindowMoon[] = {
    // Frame, night sky gradient, full moon with halo and craters, three stars that twinkle in turn (phases 0..2), a night cloud that
    // drifts and bobs, cross bars.
    {RECT, cWhite, 0, 0, 32, 32},
    {RECT, ac::FrameShade, 1, 1, 30, 30},
    {RECT, ac::SkyNightTop, 2, 2, 28, 28, afx::GradV, ac::SkyNightLow},
    {ELL, ac::Moon, 14, 2, 16, 16, afx::Alpha(2)},
    {ELL, ac::Moon, 18, 4, 10, 10},
    {ELL, ac::MoonShade, 21, 6, 3, 3},
    {ELL, ac::MoonShade, 24, 10, 2, 2},
    {ELL, ac::MoonShade, 20, 10, 2, 2},
    {RECT, cWhite, 6, 6, 1, 1},
    {RECT, cWhite, 10, 22, 1, 1},
    {RECT, cWhite, 24, 24, 1, 1},
    {RECT, cWhite, 8, 11, 1, 1},
    {RECT | PH0, cWhite, 5, 6, 1, 1},
    {RECT | PH0, cWhite, 7, 6, 1, 1},
    {RECT | PH0, cWhite, 6, 5, 1, 1},
    {RECT | PH0, cWhite, 6, 7, 1, 1},
    {RECT | PH1, cWhite, 23, 24, 1, 1},
    {RECT | PH1, cWhite, 25, 24, 1, 1},
    {RECT | PH1, cWhite, 24, 23, 1, 1},
    {RECT | PH1, cWhite, 24, 25, 1, 1},
    {RECT | PH2, cWhite, 9, 22, 1, 1},
    {RECT | PH2, cWhite, 11, 22, 1, 1},
    {RECT | PH2, cWhite, 10, 21, 1, 1},
    {RECT | PH2, cWhite, 10, 23, 1, 1},
    {ELL | PH0, ac::SteelDark, 3, 25, 11, 5, afx::Alpha(11)},
    {ELL | PH0, ac::SteelDark, 7, 23, 9, 7, afx::Alpha(11)},
    {ELL | PH1, ac::SteelDark, 4, 25, 11, 5, afx::Alpha(11)},
    {ELL | PH1, ac::SteelDark, 8, 23, 9, 7, afx::Alpha(11)},
    {ELL | PH2, ac::SteelDark, 4, 26, 11, 5, afx::Alpha(11)},
    {ELL | PH2, ac::SteelDark, 8, 24, 9, 7, afx::Alpha(11)},
    {RECT, cWhite, 15, 2, 2, 28},
    {RECT, cWhite, 2, 15, 28, 2},
    {RECT, ac::FrameShade, 17, 2, 1, 28},
    {RECT, ac::FrameShade, 2, 17, 28, 1},
    {LINE | TH2, cWhite, 5, 13, 13, 5, afx::Alpha(2)},
};
constexpr ArtShape kStar[] = {
    {  0,  7,   3,   0,   2,   8},
    {  0,  7,   0,   3,   8,   2},
    {  0,  7,   2,   2,   4,   4},
    {  0,  1,   3,   3,   2,   2},
};
constexpr ArtShape kLampOn[] = {
    // Cord, halo, bulb, shade (lit from below, lighter to the right) with a rim, rays.
    {RECT, cDkGray, 7, 0, 2, 14},
    {ELL, ac::LampGlow, 0, 17, 16, 15, afx::Alpha(3)},
    {ELL, ac::SunCore, 4, 19, 8, 8, afx::GradV, cYellow},
    {TRIU, cOrange, 1, 12, 14, 11, afx::GradH, ac::OrangeLight},
    {RECT, ac::OrangeLight, 1, 21, 14, 1},
    {RECT, cBrown, 1, 22, 14, 1},
    {LINE, cYellow, 3, 26, 1, 29},
    {LINE, cYellow, 8, 28, 8, 31},
    {LINE, cYellow, 12, 26, 14, 29},
};
constexpr ArtShape kLampOff[] = {
    {RECT, cDkGray, 7, 0, 2, 14},
    {ELL, ac::SteelLight, 4, 19, 8, 8, afx::GradV, ac::Steel},
    {TRIU, ac::Gray, 1, 12, 14, 11, afx::GradH, ac::GrayLight},
    {RECT, ac::GrayLight, 1, 21, 14, 1},
    {RECT, ac::SteelDark, 1, 22, 14, 1},
};
// Door on a 40x68 grid: dark frame, wooden leaf with two inset panels, brass handle.
constexpr ArtShape kDoor[] = {
    {RECT, ac::BrownDark, 0, 0, 40, 68},
    {RECT, ac::BrownLight, 1, 1, 38, 67},
    {RECT, ac::BrownDark, 3, 3, 34, 65},
    {RECT, ac::BrownLight, 4, 4, 32, 64, afx::GradV, cBrown},
    {RECT, ac::BrownDark, 8, 9, 24, 22, afx::Alpha(10)},
    {RECT, ac::BrownLight, 9, 10, 23, 21},
    {RECT, cBrown, 9, 10, 22, 20},
    {RECT, ac::BrownDark, 8, 39, 24, 23, afx::Alpha(10)},
    {RECT, ac::BrownLight, 9, 40, 23, 22},
    {RECT, cBrown, 9, 40, 22, 21},
    {ELL, ac::BrownDark, 29, 32, 6, 6},
    {ELL, ac::Gold, 30, 33, 4, 4},
    {ELL, cWhite, 31, 34, 2, 1},
};
// The same door with the note of the day care pinned to it.
constexpr ArtShape kDoorNote[] = {
    {RECT, ac::BrownDark, 0, 0, 40, 68},
    {RECT, ac::BrownLight, 1, 1, 38, 67},
    {RECT, ac::BrownDark, 3, 3, 34, 65},
    {RECT, ac::BrownLight, 4, 4, 32, 64, afx::GradV, cBrown},
    {RECT, ac::BrownDark, 8, 39, 24, 23, afx::Alpha(10)},
    {RECT, ac::BrownLight, 9, 40, 23, 22},
    {RECT, cBrown, 9, 40, 22, 21},
    {ELL, ac::BrownDark, 29, 32, 6, 6},
    {ELL, ac::Gold, 30, 33, 4, 4},
    {ELL, cWhite, 31, 34, 2, 1},
    {RECT, cBlack, 10, 11, 23, 24, afx::Alpha(5)},
    {RECT, ac::Cream, 8, 9, 23, 24},
    {ELL, cRed, 17, 7, 6, 6},
    {ELL, cWhite, 18, 8, 2, 2},
    {RECT, cDkGray, 11, 16, 17, 2},
    {RECT, cDkGray, 11, 20, 17, 2},
    {RECT, cDkGray, 11, 24, 11, 2},
    {ELL, cRed, 22, 26, 4, 4},
    {ELL, cRed, 25, 26, 4, 4},
    {TRID, cRed, 22, 28, 7, 4},
};
// The open door: the dark hall behind it, warm light on the threshold, the leaf swung inwards at the left.
constexpr ArtShape kDoorOpen[] = {
    {RECT, ac::BrownDark, 0, 0, 40, 68},
    {RECT, ac::BrownLight, 1, 1, 38, 67},
    {RECT, ac::BrownDark, 3, 3, 34, 65},
    {RECT, ac::NightBlack, 4, 4, 32, 64, afx::GradV, cDkBlue},
    {RECT, ac::LampGlow, 4, 52, 32, 16, afx::FadeUp | afx::Alpha(6)},
    {RECT, ac::BrownDark, 4, 4, 9, 64},
    {RECT, cBrown, 5, 5, 6, 62},
    {TRIR, ac::BrownDark, 12, 4, 4, 10},
    {ELL, ac::Gold, 8, 33, 3, 4},
};
constexpr ArtShape kPoop[] = {
    // Three tiers of the heap (light on top, dark below) with outline, eyes and the animated steam.
    {1, 0, 0, 11, 20, 9},
    {1, 0, 2, 7, 16, 9},
    {1, 0, 5, 3, 11, 9},
    {2, 0, 7, 0, 7, 7},
    {ELL, ac::BrownLight, 1, 12, 18, 7, afx::GradV, cBrown},
    {ELL, ac::BrownLight, 3, 8, 14, 7, afx::GradV, cBrown},
    {ELL, ac::BrownLight, 6, 4, 9, 7, afx::GradV, cBrown},
    {TRIU, ac::BrownLight, 8, 1, 5, 5, afx::GradV, cBrown},
    {ELL, cWhite, 6, 11, 3, 3},
    {ELL, cWhite, 11, 11, 3, 3},
    {RECT, cBlack, 7, 12, 1, 1},
    {RECT, cBlack, 12, 12, 1, 1},
    {ELL, cWhite, 5, 13, 4, 2, afx::Alpha(6)},
    {14, 3, 3, 8, 1, 5},
    {14, 3, 1, 5, 3, 2},
    {22, 3, 17, 8, 19, 5},
    {22, 3, 19, 5, 17, 2},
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
// Refusal "not possible": a red badge with a white cross.
constexpr ArtShape kSymCross[] = {
    {ELL, cDkRed, 0, 0, 16, 16},
    {ELL, cRed, 1, 1, 14, 14},
    {ELL, ac::RedLight, 3, 2, 8, 5, afx::Alpha(7)},
    {LINE | TH3, cWhite, 5, 5, 11, 11},
    {LINE | TH3, cWhite, 11, 5, 5, 11},
};
constexpr ArtShape kMenuPlay[] = {
    // Ball: ground shadow, body shaded from light to dark, white seam, dark outline, soft highlight and glint.
    {ELL, cBlack, 7, 41, 34, 5, afx::Alpha(4)},
    {ELL, ac::RedLight, 4, 3, 40, 40, afx::GradV, cDkRed},
    {RING | TH2, cWhite, 14, 3, 20, 40, afx::GradV, ac::GrayLight},
    {RING, cDkRed, 4, 3, 40, 40, afx::Alpha(12)},
    {ELL, cWhite, 11, 8, 10, 6, afx::Alpha(11)},
    {ELL, cWhite, 12, 9, 4, 2},
};
constexpr ArtShape kMenuFeed[] = {
    // Bowl with a mound of kibbles: shadow, mound, kibbles with highlights, rim, tapering body in rows (lit from the left).
    {ELL, cBlack, 5, 43, 38, 4, afx::Alpha(4)},
    {ELL, ac::BrownLight, 10, 8, 28, 22, afx::GradV, cBrown},
    {ELL, cOrange, 16, 11, 8, 6},
    {ELL, ac::OrangeLight, 17, 11, 4, 2},
    {ELL, cOrange, 26, 14, 8, 6},
    {ELL, ac::OrangeLight, 27, 14, 4, 2},
    {ELL, cOrange, 20, 19, 7, 5},
    {ELL, ac::OrangeLight, 21, 19, 3, 2},
    {ELL, cOrange, 13, 18, 6, 5},
    {ELL, ac::OrangeLight, 14, 18, 3, 2},
    {RECT, ac::RedLight, 5, 27, 38, 5, afx::GradV, cRed},
    {RECT, cWhite, 8, 27, 32, 1, afx::Alpha(8)},
    {RECT, ac::RedLight, 7, 32, 34, 3, afx::GradH, cDkRed},
    {RECT, ac::RedLight, 8, 35, 32, 3, afx::GradH, cDkRed},
    {RECT, ac::RedLight, 9, 38, 30, 3, afx::GradH, cDkRed},
    {RECT, ac::RedLight, 11, 41, 26, 3, afx::GradH, cDkRed},
    {RECT, ac::RedLight, 13, 44, 22, 2, afx::GradH, cDkRed},
    {RECT, cWhite, 9, 34, 30, 2, afx::Alpha(4)},
};
constexpr ArtShape kMenuClean[] = {
    // Broom: handle in two tones, ferrule, straw head with bristles, soap bubbles.
    {LINE | TH3, ac::BrownDark, 37, 4, 22, 25},
    {LINE, ac::BrownLight, 36, 4, 21, 24},
    {RECT, ac::SteelLight, 16, 23, 12, 5, afx::GradV, ac::SteelDark},
    {RECT, ac::Straw, 9, 28, 26, 9, afx::GradV, ac::StrawDark},
    {RECT, cWhite, 10, 28, 24, 1, afx::Alpha(8)},
    {LINE, ac::StrawDark, 12, 37, 11, 44},
    {LINE, ac::StrawDark, 18, 37, 18, 44},
    {LINE, ac::StrawDark, 24, 37, 24, 44},
    {LINE, ac::StrawDark, 30, 37, 31, 44},
    {ELL, ac::Bubble, 37, 22, 8, 8, afx::Alpha(3)},
    {RING, ac::Bubble, 37, 22, 8, 8},
    {ELL, cWhite, 39, 24, 2, 2},
    {ELL, ac::Bubble, 40, 32, 6, 6, afx::Alpha(3)},
    {RING, ac::Bubble, 40, 32, 6, 6},
    {ELL, cWhite, 41, 33, 1, 1},
    {ELL, ac::Bubble, 36, 40, 5, 5, afx::Alpha(3)},
    {RING, ac::Bubble, 36, 40, 5, 5},
};
constexpr ArtShape kMenuBathe[] = {
    // Tub with feet, glossy body, rim and a heap of foam with bubbles.
    {ELL, cBlack, 4, 42, 40, 4, afx::Alpha(4)},
    {ELL, ac::SteelDark, 8, 38, 8, 5},
    {ELL, ac::SteelDark, 32, 38, 8, 5},
    {ELL, ac::GrayLight, 4, 10, 40, 30, afx::GradV, ac::Steel},
    {RECT, cWhite, 10, 27, 3, 8, afx::Alpha(8)},
    {RECT, cWhite, 2, 19, 44, 5, afx::GradV, ac::GrayLight},
    {RECT, ac::Steel, 2, 24, 44, 1},
    {ELL, cWhite, 7, 9, 14, 13, afx::GradV, ac::GrayLight},
    {ELL, cWhite, 17, 4, 16, 15, afx::GradV, ac::GrayLight},
    {ELL, cWhite, 29, 9, 13, 12, afx::GradV, ac::GrayLight},
    {ELL, cWhite, 13, 13, 12, 9, afx::GradV, ac::GrayLight},
    {ELL, cWhite, 24, 14, 13, 8, afx::GradV, ac::GrayLight},
    {ELL, ac::Bubble, 6, 3, 6, 6, afx::Alpha(3)},
    {RING, ac::Bubble, 6, 3, 6, 6},
    {RING, ac::Bubble, 36, 4, 5, 5},
    {RING, ac::Bubble, 2, 12, 4, 4},
    {ELL, cWhite, 7, 4, 2, 2},
};
constexpr ArtShape kMenuMedicine[] = {
    // Bottle: shadow, cap, neck, outline, white glass body with a red cross, glint and a shaded bottom.
    {ELL, cBlack, 8, 44, 32, 3, afx::Alpha(4)},
    {RECT, ac::BlueLight, 14, 3, 20, 8, afx::GradH, ac::BlueDark},
    {RECT, cWhite, 15, 4, 18, 1, afx::Alpha(8)},
    {RECT, ac::GrayLight, 17, 10, 14, 4},
    {RECT, ac::SteelDark, 7, 13, 34, 32},
    {RECT, cWhite, 8, 14, 32, 30, afx::GradH, ac::GrayLight},
    {RECT, cRed, 20, 20, 8, 20},
    {RECT, cRed, 14, 26, 20, 8},
    {RECT, ac::RedLight, 20, 20, 8, 1},
    {RECT, ac::RedLight, 14, 26, 20, 1},
    {RECT, cWhite, 10, 16, 2, 24, afx::Alpha(10)},
    {RECT, cBlack, 8, 38, 32, 6, afx::FadeUp | afx::Alpha(3)},
};
// Day care: a house with a heart under its roof.
constexpr ArtShape kMenuCare[] = {
    {ELL, cBlack, 8, 62, 56, 8, afx::Alpha(3)},
    {RECT, ac::BrownDark, 50, 8, 10, 20},
    {RECT, cBrown, 52, 10, 6, 18},
    {RECT, ac::BrownDark, 11, 31, 50, 35},
    {RECT, ac::Cream, 13, 33, 46, 31},
    {RECT, ac::CreamShade, 13, 33, 46, 6},
    {TRIU, cDkRed, 1, 1, 70, 36},
    {TRIU, cRed, 7, 5, 58, 29},
    {ELL, cWhite, 27, 15, 10, 10},
    {ELL, cWhite, 35, 15, 10, 10},
    {TRID, cWhite, 27, 20, 18, 12},
    {RECT, ac::BrownDark, 28, 43, 16, 23},
    {RECT, cBrown, 30, 45, 12, 21},
    {ELL, ac::Gold, 37, 54, 4, 4},
    {RECT, ac::BrownDark, 16, 43, 10, 10},
    {RECT, cLtBlue, 17, 44, 8, 8},
    {RECT, ac::BrownDark, 46, 43, 10, 10},
    {RECT, cLtBlue, 47, 44, 8, 8},
};
constexpr ArtShape kMenuBack[] = {
    // Arrow to the left: soft shadow, dark outline, white body.
    {TRIL, cBlack, 6, 10, 22, 32, afx::Alpha(4)},
    {RECT, cBlack, 26, 21, 20, 10, afx::Alpha(4)},
    {TRIL, ac::SteelDark, 3, 7, 24, 34},
    {RECT, ac::SteelDark, 23, 18, 22, 12},
    {TRIL, cWhite, 4, 8, 22, 32},
    {RECT, cWhite, 24, 19, 20, 10},
};
constexpr ArtShape kMenuSelect[] = {
    // Corner brackets of the selection frame in gold, with a soft shadow.
    {RECT, cBlack, 1, 1, 16, 3, afx::Alpha(6)},
    {RECT, cBlack, 1, 1, 3, 16, afx::Alpha(6)},
    {RECT, cBlack, 33, 1, 16, 3, afx::Alpha(6)},
    {RECT, cBlack, 46, 1, 3, 16, afx::Alpha(6)},
    {RECT, cBlack, 1, 46, 16, 3, afx::Alpha(6)},
    {RECT, cBlack, 1, 33, 3, 16, afx::Alpha(6)},
    {RECT, cBlack, 33, 46, 16, 3, afx::Alpha(6)},
    {RECT, cBlack, 46, 33, 3, 16, afx::Alpha(6)},
    {RECT, ac::Gold, 0, 0, 16, 3},
    {RECT, ac::Gold, 0, 0, 3, 16},
    {RECT, ac::Gold, 32, 0, 16, 3},
    {RECT, ac::Gold, 45, 0, 3, 16},
    {RECT, ac::Gold, 0, 45, 16, 3},
    {RECT, ac::Gold, 0, 32, 3, 16},
    {RECT, ac::Gold, 32, 45, 16, 3},
    {RECT, ac::Gold, 45, 32, 3, 16},
};
// The cat's meal: a blue fish, looking left.
constexpr ArtShape kFoodFish[] = {
    {ELL, cBlack, 10, 60, 52, 8, afx::Alpha(3)},
    {TRIL, cDkBlue, 44, 16, 26, 40},
    {TRIL, cLtBlue, 48, 21, 19, 30},
    {TRIU, cDkBlue, 22, 6, 24, 18},
    {TRIU, cLtBlue, 26, 10, 16, 14},
    {ELL, cDkBlue, 4, 16, 54, 40},
    {ELL, cLtBlue, 6, 18, 50, 36},
    {ELL, cWhite, 10, 36, 40, 16, afx::Alpha(10)},
    {ELL, cWhite, 16, 21, 24, 7, afx::Alpha(5)},
    {LINE, cDkBlue, 28, 26, 28, 46, afx::Alpha(8)},
    {ELL, cWhite, 13, 26, 12, 12},
    {ELL, cBlack, 15, 29, 7, 7},
    {ELL, cWhite, 16, 30, 3, 3},
    {LINE, cDkBlue, 6, 42, 13, 44},
    {RING, cWhite, 2, 3, 10, 10},
    {RING, cWhite, 13, 1, 7, 7},
};
// The owl's meal: a taller orange fish with yellow stripes.
constexpr ArtShape kFoodOwlFish[] = {
    {ELL, cBlack, 10, 61, 52, 8, afx::Alpha(3)},
    {TRIL, cBrown, 42, 14, 28, 44},
    {TRIL, cOrange, 46, 20, 21, 32},
    {TRIU, cBrown, 18, 2, 26, 20},
    {TRIU, cOrange, 22, 6, 18, 16},
    {TRID, cBrown, 20, 50, 22, 16},
    {TRID, cOrange, 23, 50, 16, 12},
    {ELL, cBrown, 6, 12, 48, 48},
    {ELL, cOrange, 8, 14, 44, 44},
    {ELL, cYellow, 27, 15, 7, 42},
    {ELL, cYellow, 39, 19, 6, 34},
    {ELL, ac::OrangeLight, 14, 18, 18, 8, afx::Alpha(9)},
    {ELL, cWhite, 13, 25, 13, 13},
    {ELL, cBlack, 15, 28, 8, 8},
    {ELL, cWhite, 16, 29, 3, 3},
    {LINE, cBrown, 8, 43, 16, 46},
};
// The dog's meal: a bone with four knobs.
constexpr ArtShape kFoodBone[] = {
    {ELL, cBlack, 8, 58, 56, 8, afx::Alpha(3)},
    {ELL, ac::StrawDark, 3, 15, 24, 24},
    {ELL, ac::StrawDark, 3, 33, 24, 24},
    {ELL, ac::StrawDark, 45, 15, 24, 24},
    {ELL, ac::StrawDark, 45, 33, 24, 24},
    {RECT, ac::StrawDark, 16, 25, 40, 22},
    {ELL, ac::Cream, 5, 17, 20, 20},
    {ELL, ac::Cream, 5, 35, 20, 20},
    {ELL, ac::Cream, 47, 17, 20, 20},
    {ELL, ac::Cream, 47, 35, 20, 20},
    {RECT, ac::Cream, 15, 27, 42, 18},
    {RECT, ac::CreamShade, 18, 40, 36, 4},
    {RECT, cWhite, 18, 29, 36, 5},
    {ELL, cWhite, 8, 19, 9, 8},
    {ELL, cWhite, 50, 19, 9, 8},
};
// Cake: sponge with a jam layer, pink icing with drips and a burning candle, on a plate.
constexpr ArtShape kFoodCake[] = {
    {ELL, cBlack, 6, 60, 60, 10, afx::Alpha(3)},
    {ELL, ac::SteelDark, 4, 50, 64, 17},
    {ELL, ac::SteelLight, 6, 51, 60, 13},
    {RECT, ac::BrownDark, 12, 30, 48, 30},
    {RECT, ac::BrownLight, 14, 32, 44, 26},
    {RECT, ac::PinkDark, 14, 45, 44, 5},
    {RECT, cPink, 12, 27, 48, 11},
    {ELL, cPink, 12, 21, 48, 12},
    {ELL, ac::PinkLight, 17, 23, 38, 7},
    {ELL, cPink, 16, 33, 8, 10},
    {ELL, cPink, 30, 33, 8, 12},
    {ELL, cPink, 47, 33, 8, 9},
    {RECT, ac::BlueDark, 33, 9, 7, 18},
    {RECT, cLtBlue, 34, 10, 5, 17},
    {LINE, cWhite, 34, 16, 38, 13},
    {LINE, cWhite, 34, 23, 38, 20},
    {ELL, cOrange, 32, 0, 9, 11},
    {ELL, cYellow, 34, 3, 5, 7},
};
// Status icons: red heart, meat drumstick with bone, lightning bolt, pair of music notes, three dirt spots.
constexpr ArtShape kStatHp[] = {
    {ELL, cDkRed, 1, 2, 12, 12},
    {ELL, cDkRed, 10, 2, 12, 12},
    {TRID, cDkRed, 1, 8, 22, 15},
    {ELL, cRed, 2, 3, 10, 10},
    {ELL, cRed, 11, 3, 10, 10},
    {TRID, cRed, 2, 9, 20, 13},
    {ELL, ac::RedLight, 4, 5, 5, 4, afx::Alpha(9)},
    {ELL, cWhite, 5, 5, 2, 1},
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
// "Yes": a green badge with a white check mark.
constexpr ArtShape kAnswerYes[] = {
    {ELL, cBlack, 8, 64, 56, 8, afx::Alpha(3)},
    {ELL, cDkGreen, 4, 4, 64, 64},
    {ELL, cGreen, 7, 7, 58, 58},
    {ELL, ac::GreenLight, 15, 11, 34, 18, afx::Alpha(6)},
    {LINE | TH4, cWhite, 19, 35, 31, 47},
    {LINE | TH4, cWhite, 19, 38, 31, 50},
    {LINE | TH4, cWhite, 31, 47, 53, 25},
    {LINE | TH4, cWhite, 31, 50, 53, 28},
};
// "No": a red badge with a white cross.
constexpr ArtShape kAnswerNo[] = {
    {ELL, cBlack, 8, 64, 56, 8, afx::Alpha(3)},
    {ELL, cDkRed, 4, 4, 64, 64},
    {ELL, cRed, 7, 7, 58, 58},
    {ELL, ac::RedLight, 15, 11, 34, 18, afx::Alpha(6)},
    {LINE | TH4, cWhite, 23, 23, 49, 49},
    {LINE | TH4, cWhite, 26, 23, 52, 49},
    {LINE | TH4, cWhite, 49, 23, 23, 49},
    {LINE | TH4, cWhite, 46, 23, 20, 49},
};
// Lock code: a filled and an empty dot on a 12x12 grid.
constexpr ArtShape kCodeDot[] = {
    {ELL, ac::BrownDark, 0, 0, 12, 12},
    {ELL, ac::Gold, 1, 1, 10, 10},
    {ELL, cWhite, 3, 2, 4, 3, afx::Alpha(10)},
};
constexpr ArtShape kCodeDotEmpty[] = {
    {ELL, cBlack, 0, 0, 12, 12, afx::Alpha(7)},
    {RING, cLtGray, 0, 0, 12, 12},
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

constexpr ArtShape kDiffEasy[] = {
    {ELL, cBlack, 8, 63, 56, 8, afx::Alpha(3)},
    {ELL, ac::GreenDark, 3, 1, 66, 66},
    {ELL, ac::GreenLight, 6, 4, 60, 60, afx::GradV, cDkGreen},
    {ELL, cWhite, 17, 6, 38, 15, afx::Alpha(3)},
    {RING, cWhite, 8, 6, 56, 56, afx::Alpha(7)},
    {ELL, ac::CreamShade, 24, 41, 24, 7},
    {RECT, cWhite, 34, 22, 4, 23},
    {ELL, cWhite, 19, 22, 17, 11},
    {ELL, cWhite, 36, 13, 19, 13},
    {LINE, ac::GreenLight, 23, 27, 35, 28},
    {LINE, ac::GreenLight, 53, 18, 37, 23},
    {ELL, ac::GreenDark, 31, 50, 10, 10},
    {ELL, cWhite, 32, 51, 8, 8},
};
constexpr ArtShape kDiffEasySmall[] = {
    {ELL, ac::GreenDark, 0, 0, 24, 24},
    {ELL, ac::GreenLight, 1, 1, 22, 22, afx::GradV, cDkGreen},
    {RECT, cWhite, 11, 9, 2, 10},
    {ELL, cWhite, 4, 8, 8, 5},
    {ELL, cWhite, 12, 4, 9, 6},
};
constexpr ArtShape kDiffNormal[] = {
    {ELL, cBlack, 8, 63, 56, 8, afx::Alpha(3)},
    {ELL, ac::BrownDark, 3, 1, 66, 66},
    {ELL, cYellow, 6, 4, 60, 60, afx::GradV, ac::YellowDark},
    {ELL, cWhite, 17, 6, 38, 15, afx::Alpha(3)},
    {RING, cWhite, 8, 6, 56, 56, afx::Alpha(7)},
    {ELL, ac::BrownDark, 23, 28, 26, 19},
    {ELL, ac::BrownDark, 15, 23, 11, 13},
    {ELL, ac::BrownDark, 23, 11, 12, 15},
    {ELL, ac::BrownDark, 37, 11, 12, 15},
    {ELL, ac::BrownDark, 46, 23, 11, 13},
    {ELL, cWhite, 29, 31, 10, 5, afx::Alpha(5)},
    {ELL, ac::BrownDark, 26, 50, 10, 10},
    {ELL, cWhite, 27, 51, 8, 8},
    {ELL, ac::BrownDark, 36, 50, 10, 10},
    {ELL, cWhite, 37, 51, 8, 8},
};
constexpr ArtShape kDiffNormalSmall[] = {
    {ELL, ac::BrownDark, 0, 0, 24, 24},
    {ELL, cYellow, 1, 1, 22, 22, afx::GradV, ac::YellowDark},
    {ELL, ac::BrownDark, 7, 11, 10, 8},
    {ELL, ac::BrownDark, 3, 8, 5, 5},
    {ELL, ac::BrownDark, 7, 3, 5, 6},
    {ELL, ac::BrownDark, 12, 3, 5, 6},
    {ELL, ac::BrownDark, 16, 8, 5, 5},
};
constexpr ArtShape kDiffHard[] = {
    {ELL, cBlack, 8, 63, 56, 8, afx::Alpha(3)},
    {ELL, cDkRed, 3, 1, 66, 66},
    {ELL, ac::OrangeLight, 6, 4, 60, 60, afx::GradV, cRed},
    {ELL, cWhite, 17, 6, 38, 15, afx::Alpha(3)},
    {RING, cWhite, 8, 6, 56, 56, afx::Alpha(7)},
    {TRIU, cYellow, 26, 8, 22, 28},
    {TRIU, cYellow, 19, 17, 14, 20},
    {TRIU, cYellow, 42, 19, 11, 18},
    {ELL, cYellow, 19, 22, 34, 27},
    {TRIU, cOrange, 29, 20, 16, 20},
    {ELL, cOrange, 26, 30, 20, 18},
    {ELL, cYellow, 32, 36, 9, 11},
    {ELL, cDkRed, 21, 50, 10, 10},
    {ELL, cWhite, 22, 51, 8, 8},
    {ELL, cDkRed, 31, 50, 10, 10},
    {ELL, cWhite, 32, 51, 8, 8},
    {ELL, cDkRed, 41, 50, 10, 10},
    {ELL, cWhite, 42, 51, 8, 8},
};
constexpr ArtShape kDiffHardSmall[] = {
    {ELL, cDkRed, 0, 0, 24, 24},
    {ELL, ac::OrangeLight, 1, 1, 22, 22, afx::GradV, cRed},
    {TRIU, cYellow, 8, 2, 9, 11},
    {TRIU, cYellow, 5, 6, 6, 9},
    {ELL, cYellow, 5, 8, 14, 13},
    {ELL, cOrange, 8, 12, 8, 9},
    {ELL, cWhite, 10, 15, 4, 4},
};
constexpr ArtShape kDiffUltra[] = {
    {ELL, cBlack, 8, 63, 56, 8, afx::Alpha(3)},
    {ELL, ac::NightBlack, 3, 1, 66, 66},
    {ELL, ac::PurpleLight, 6, 4, 60, 60, afx::GradV, cPurple},
    {ELL, cWhite, 17, 6, 38, 15, afx::Alpha(3)},
    {RING, cWhite, 8, 6, 56, 56, afx::Alpha(7)},
    {TRIU, ac::Gold, 14, 15, 18, 24},
    {TRIU, ac::Gold, 27, 9, 18, 30},
    {TRIU, ac::Gold, 40, 15, 18, 24},
    {RECT, ac::Gold, 15, 34, 42, 11, afx::GradV, ac::YellowDark},
    {ELL, cWhite, 20, 12, 6, 6},
    {ELL, cWhite, 33, 6, 6, 6},
    {ELL, cWhite, 46, 12, 6, 6},
    {ELL, cRed, 21, 36, 6, 6},
    {ELL, cLtBlue, 33, 36, 6, 6},
    {ELL, cRed, 45, 36, 6, 6},
    {ELL, ac::NightBlack, 16, 50, 10, 10},
    {ELL, cWhite, 17, 51, 8, 8},
    {ELL, ac::NightBlack, 26, 50, 10, 10},
    {ELL, cWhite, 27, 51, 8, 8},
    {ELL, ac::NightBlack, 36, 50, 10, 10},
    {ELL, cWhite, 37, 51, 8, 8},
    {ELL, ac::NightBlack, 46, 50, 10, 10},
    {ELL, cWhite, 47, 51, 8, 8},
};
constexpr ArtShape kDiffUltraSmall[] = {
    {ELL, ac::NightBlack, 0, 0, 24, 24},
    {ELL, ac::PurpleLight, 1, 1, 22, 22, afx::GradV, cPurple},
    {TRIU, ac::Gold, 3, 5, 7, 10},
    {TRIU, ac::Gold, 8, 3, 8, 12},
    {TRIU, ac::Gold, 14, 5, 7, 10},
    {RECT, ac::Gold, 4, 13, 16, 6},
    {ELL, cRed, 11, 14, 3, 3},
};
// Key caps of the reset screen: idle, and to be held (the letter is text on top).
constexpr ArtShape kKeyIdle[] = {
    {ELL, cBlack, 2, 4, 21, 20, afx::Alpha(5)},
    {ELL, ac::SteelDark, 1, 1, 22, 22},
    {ELL, ac::Steel, 3, 2, 18, 18, afx::GradV, ac::SteelDark},
};
constexpr ArtShape kKeyHold[] = {
    {ELL, cBlack, 2, 4, 21, 20, afx::Alpha(5)},
    {ELL, ac::YellowDark, 0, 0, 24, 24},
    {ELL, cYellow, 1, 1, 22, 22},
    {ELL, cWhite, 4, 3, 16, 17, afx::GradV, ac::Cream},
};
// Status view: the medicine works (on dark blue, beside the thermometer).
constexpr ArtShape kHealPlus[] = {
    {RECT, cWhite, 7, 0, 10, 24},
    {RECT, cWhite, 0, 7, 24, 10},
    {RECT, cDkGreen, 8, 1, 8, 22},
    {RECT, cDkGreen, 1, 8, 22, 8},
    {RECT, cGreen, 9, 2, 6, 20},
    {RECT, cGreen, 2, 9, 20, 6},
    {RECT, ac::GreenLight, 9, 2, 2, 9},
    {RECT, ac::GreenLight, 2, 9, 9, 2},
};
// The lit fluorescent lamp of the sickroom, over the unlit one of the room picture: its top left corner is at (100, 0).
constexpr ArtShape kSickLampOn[] = {
    {ELL, ac::LampGlow, 0, 2, 40, 14, afx::Alpha(3)},
    {ELL, ac::LampGlow, 5, 4, 30, 10, afx::Alpha(4)},
    {RECT, ac::SteelDark, 19, 0, 2, 5},
    {RECT, ac::SteelLight, 8, 5, 24, 3},
    {RECT, ac::LampGlow, 9, 8, 22, 3},
    {RECT, cWhite, 10, 8, 20, 2},
};

#define LUXEL_ART(id, gw, gh) {k##id, sizeof(k##id) / sizeof(k##id[0]), gw, gh}
constexpr ArtDef kArt[] = {
    LUXEL_ART(RoomBackground,  140, 120),
    LUXEL_ART(RoomKitchen,      140, 120),
    LUXEL_ART(RoomBathroom,     140, 120),
    LUXEL_ART(RoomSickroom,     140, 120),
    LUXEL_ART(RoomPlayroom,     140, 120),
    LUXEL_ART(RoomUtility,      140, 120),
    LUXEL_ART(WindowSun,        32, 32),
    LUXEL_ART(WindowMoon,       32, 32),
    LUXEL_ART(Star,              8,  8),
    LUXEL_ART(LampOn,           16, 32),
    LUXEL_ART(LampOff,          16, 32),
    LUXEL_ART(Door,             40, 68),
    LUXEL_ART(DoorNote,         40, 68),
    LUXEL_ART(DoorOpen,         40, 68),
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
    LUXEL_ART(SymCross,         16, 16),
    LUXEL_ART(MenuPlay,         48, 48),
    LUXEL_ART(MenuFeed,         48, 48),
    LUXEL_ART(MenuClean,        48, 48),
    LUXEL_ART(MenuBathe,        48, 48),
    LUXEL_ART(MenuMedicine,     48, 48),
    LUXEL_ART(MenuCare,         72, 72),
    LUXEL_ART(MenuBack,         48, 48),
    LUXEL_ART(MenuSelect,       48, 48),
    LUXEL_ART(FoodFish,         72, 72),
    LUXEL_ART(FoodOwlFish,      72, 72),
    LUXEL_ART(FoodBone,         72, 72),
    LUXEL_ART(FoodCake,         72, 72),
    LUXEL_ART(DiffEasy,         72, 72),
    LUXEL_ART(DiffEasySmall,    24, 24),
    LUXEL_ART(DiffNormal,         72, 72),
    LUXEL_ART(DiffNormalSmall,    24, 24),
    LUXEL_ART(DiffHard,         72, 72),
    LUXEL_ART(DiffHardSmall,    24, 24),
    LUXEL_ART(DiffUltra,         72, 72),
    LUXEL_ART(DiffUltraSmall,    24, 24),
    LUXEL_ART(KeyIdle,          24, 24),
    LUXEL_ART(KeyHold,          24, 24),
    LUXEL_ART(StatHp,           24, 24),
    LUXEL_ART(StatSatiety,      24, 24),
    LUXEL_ART(StatFitness,      24, 24),
    LUXEL_ART(StatFun,          24, 24),
    LUXEL_ART(StatHygiene,      24, 24),
    LUXEL_ART(LevelNormal,      24, 24),
    LUXEL_ART(LevelHard,        24, 24),
    LUXEL_ART(LevelUltra,       24, 24),
    LUXEL_ART(AnswerYes,        72, 72),
    LUXEL_ART(AnswerNo,         72, 72),
    LUXEL_ART(CodeDot,          12, 12),
    LUXEL_ART(CodeDotEmpty,     12, 12),
    LUXEL_ART(ScreenTitle,      70, 60),
    LUXEL_ART(ScreenComingSoon, 70, 60),
    LUXEL_ART(ScreenReset,      70, 60),
    LUXEL_ART(HealPlus,         24, 24),
    LUXEL_ART(SickLampOn,       40, 16),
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
