// LUXEL - graphics of the actor catalog (see LUXEL/ActorArt.h): runner, crate, bird, stone, meadow, splash, HUD and result.

#include "LUXEL/ActorArt.h"

#include <string.h>

#include "LUXEL/FixedMath.h"

namespace luxel {

namespace {

// ---- Shape list ----------------------------------------------------------------------------------------------------

constexpr uint8_t cBlack = 0, cWhite = 1, cDkGray = 2, cLtGray = 3, cRed = 4, cDkRed = 5, cOrange = 6, cYellow = 7;
constexpr uint8_t cDkBlue = 11, cBrown = 14, cPink = 15;

// Collects the shapes of a figure. Coordinates are signed, relative to a base point inside the element and scaled by k/256;
// what would lie outside the element is cut off.
struct Pen {
    ArtShape* out;
    int max;
    int ox, oy;  // base point in the element
    int k = 256;
    int n = 0;

    int sx(int x) const { return ox + (x * k + 128) / 256; }
    int sy(int y) const { return oy + (y * k + 128) / 256; }

    void put(uint8_t op, uint8_t color, int x, int y, int w, int h, uint8_t fx = 0, uint8_t color2 = 0) {
        if (n >= max) return;
        out[n++] = ArtShape{op, color, static_cast<uint8_t>(pvClamp(x, 0, 255)), static_cast<uint8_t>(pvClamp(y, 0, 255)),
                            static_cast<uint8_t>(pvClamp(w, 0, 255)), static_cast<uint8_t>(pvClamp(h, 0, 255)), fx, color2};
    }
    // A shape in the box from (x, y) with the size (w, h).
    void box(ShapeKind kind, uint8_t color, int x, int y, int w, int h, uint8_t fx = 0) {
        int x0 = sx(x), y0 = sy(y);
        int x1 = sx(x + w), y1 = sy(y + h);
        if (x0 < 0) x0 = 0;
        if (y0 < 0) y0 = 0;
        if (x1 <= x0 || y1 <= y0) return;
        put(static_cast<uint8_t>(kind), color, x0, y0, x1 - x0, y1 - y0, fx);
    }
    void rect(uint8_t color, int x, int y, int w, int h, uint8_t fx = 0) { box(ShapeKind::Rect, color, x, y, w, h, fx); }
    void ell(uint8_t color, int cx, int cy, int rx, int ry, uint8_t fx = 0) { box(ShapeKind::Ellipse, color, cx - rx, cy - ry, 2 * rx, 2 * ry, fx); }
    void line(uint8_t color, int x0, int y0, int x1, int y1, int thick = 1, uint8_t fx = 0) {
        const int t = pvClamp((thick * k + 128) / 256, 1, 4);
        put(static_cast<uint8_t>(static_cast<uint8_t>(ShapeKind::Line) | ((t - 1) << 5)), color, sx(x0), sy(y0), sx(x1), sy(y1), fx);
    }
};

// len units in the direction of angle (256 per turn), 0 = down, 64 = forward (right).
int along(int len, int angle) {
    return (len * sinQ14(angle & 255) + 8192) >> 14;
}
int down(int len, int angle) {
    return (len * cosQ14(angle & 255) + 8192) >> 14;
}
// A swing of the amplitude amp with the phase t.
int swing(int amp, int t) {
    return along(amp, t);
}

uint32_t size(int w, int h) {
    return static_cast<uint32_t>(w) | (static_cast<uint32_t>(h) << 16);
}

bool is(const char* a, const char* b) {
    return strcmp(a, b) == 0;
}

// An element around a box with a margin for what overhangs it.
void figureAround(Scene& scene, const SceneRect& b, int margin, FigureFn fn, uint32_t p0, uint32_t p1, int scale = 1) {
    const int w = b.w + 2 * margin, h = b.h + 2 * margin;
    if (w > 255 || h > 255 || b.w <= 0 || b.h <= 0) return;
    scene.figure(b.x - margin * scale, b.y - margin * scale, w * scale, h * scale, fn, p0, p1, scale);
}

// ---- Runner: a small skeleton --------------------------------------------------------------------------------------

enum class Run : uint8_t { Run, Jump, Land, Duck, Brake, CatchUp, Hit, Win, Lose };
constexpr const char* kRunActions[] = {"Run", "Jump", "Land", "Duck", "Brake", "CatchUp", "Hit", "Win", "Lose"};

// Margin around the box for what overhangs it: tight, because it is redrawn with the figure; wider with dust or circling stars.
constexpr int kRunnerMargin = 8, kRunnerWideMargin = 14;
constexpr int kRunnerH = 48, kDuckH = 24;  // nominal height of the box, standing and ducked
constexpr int kThigh = 8, kShin = 8, kUpperArm = 7, kForeArm = 6;
constexpr int kStridePixels = 44;  // ground covered by one stride: the feet do not slide

// Joint angles: index 0 is the near limb (in front of the body), 1 the far one.
struct Pose {
    int torsoX = 1, torsoY = -13;  // hip -> neck
    int headX = 1, headY = -8, headR = 9;
    int thigh[2] = {6, -6}, shin[2] = {2, -10};
    int arm[2] = {10, -14}, fore[2] = {28, 4};
    int armExtra = 0;  // longer arms for cheering: they have to show beside the big head
    int lift = 0;  // bob above the ground
    int face = 0;  // 0 looking, 1 knocked out, 2 laughing, 3 eyes closed
};

void strideLegs(Pose& p, int t, int amp, int bend) {
    for (int i = 0; i < 2; ++i) {
        const int u = t + i * 128;
        p.thigh[i] = swing(amp, u);
        const int forward = down(64, u);  // > 0 while the leg swings forward: it is bent then
        p.shin[i] = p.thigh[i] - 8 - (forward > 0 ? forward * bend / 64 : 0);
        p.arm[i] = swing(-amp, u);
        p.fore[i] = p.arm[i] + 46;
    }
}

int mix(int a, int b, int t) {
    return a + (b - a) * t / 255;
}

Pose runnerPose(Run action, int t) {
    Pose p;
    switch (action) {
        case Run::Run:
            strideLegs(p, t, 34, 44);
            p.torsoX = 3;
            p.lift = pvMax(0, swing(2, 2 * t));
            break;
        case Run::CatchUp:
            strideLegs(p, t, 42, 52);
            p.torsoX = 6;
            p.torsoY = -12;
            p.lift = pvMax(0, swing(3, 2 * t));
            break;
        case Run::Jump: {
            // Push off (0..40), tucked in the air, legs stretched for landing (from 200 on).
            const int tuck = t < 48 ? t * 255 / 48 : (t > 180 ? pvMax(0, (255 - t) * 255 / 75) : 255);
            p.thigh[0] = mix(-18, 50, tuck);
            p.shin[0] = mix(-26, -20, tuck);
            p.thigh[1] = mix(14, -6, tuck);
            p.shin[1] = mix(4, -60, tuck);
            p.arm[0] = mix(30, 96, tuck);
            p.fore[0] = mix(56, 124, tuck);
            p.arm[1] = mix(-30, -62, tuck);
            p.fore[1] = mix(0, -88, tuck);
            p.torsoX = 3;
            p.face = 2;
            break;
        }
        case Run::Land: {
            const int k = 255 - t;  // deep at the touch down, up again
            p.thigh[0] = mix(8, 50, k);
            p.shin[0] = mix(0, -34, k);
            p.thigh[1] = mix(-6, 30, k);
            p.shin[1] = mix(-8, -52, k);
            p.arm[0] = mix(10, 56, k);
            p.fore[0] = mix(30, 80, k);
            p.arm[1] = mix(-14, -44, k);
            p.fore[1] = mix(4, -20, k);
            p.torsoX = mix(2, 5, k);
            p.torsoY = mix(-13, -11, k);
            break;
        }
        case Run::Duck:
            p.torsoX = 12;
            p.torsoY = -3;
            p.headX = 5;
            p.headY = -2;
            p.headR = 8;
            for (int i = 0; i < 2; ++i) {
                p.thigh[i] = 62 + swing(20, t + i * 128);
                p.shin[i] = -30 + swing(18, t + i * 128 + 64);
                p.arm[i] = -52 + swing(12, t + i * 128);
                p.fore[i] = -34;
            }
            break;
        case Run::Brake:
            p.torsoX = -6;
            p.torsoY = -12;
            p.headX = -2;
            p.thigh[0] = 42;
            p.shin[0] = 34;
            p.thigh[1] = 14;
            p.shin[1] = -36;
            p.arm[0] = 52 + swing(6, 2 * t);
            p.fore[0] = 70 + swing(10, 2 * t);
            p.arm[1] = 28 + swing(6, 2 * t + 128);
            p.fore[1] = 60;
            break;
        case Run::Hit:
            p.torsoX = -7;
            p.torsoY = -11;
            p.headX = -3;
            p.headY = -7;
            p.thigh[0] = 34;
            p.shin[0] = 14;
            p.thigh[1] = -18;
            p.shin[1] = -44;
            p.arm[0] = 80 + swing(28, 2 * t);
            p.fore[0] = 112 + swing(28, 2 * t);
            p.arm[1] = -80 + swing(28, 2 * t + 128);
            p.fore[1] = -112;
            p.face = 1;
            break;
        case Run::Win:  // both arms stretched out and up, waving
            p.torsoX = 0;
            p.headX = 0;
            p.thigh[0] = 16;
            p.shin[0] = 6;
            p.thigh[1] = -16;
            p.shin[1] = -6;
            p.arm[0] = 74 + swing(8, t);
            p.fore[0] = 104 + swing(14, t);
            p.arm[1] = -74 - swing(8, t);
            p.fore[1] = -104 - swing(14, t);
            p.armExtra = 2;
            p.lift = pvMax(0, swing(3, t));
            p.face = 2;
            break;
        case Run::Lose:  // sits on the ground, legs forward, head hanging
            p.torsoX = -3;
            p.torsoY = -12;
            p.headX = 4 + swing(1, t);
            p.headY = -6;
            p.thigh[0] = 62;
            p.shin[0] = 60;
            p.thigh[1] = 50;
            p.shin[1] = 70;
            p.arm[0] = 8;
            p.fore[0] = 34;
            p.arm[1] = -26;
            p.fore[1] = -12;
            p.face = 3;
            break;
    }
    return p;
}

// Small four point star, circling around a head that has been hit.
void dizzy(Pen& pen, int cx, int cy, int t) {
    for (int i = 0; i < 3; ++i) {
        const int a = t + i * 85;
        const int x = cx + along(10, a), y = cy + down(3, a);
        pen.line(cYellow, x - 2, y, x + 2, y, 1);
        pen.line(cYellow, x, y - 2, x, y + 2, 1);
    }
}

void dust(Pen& pen, int x, int y, int grow) {  // grow 0..255: further, larger, fainter
    const uint8_t alpha = afx::Alpha(pvMax(2, 10 - grow / 32));
    pen.ell(ac::Cream, x, y - 2 - grow / 80, 2 + grow / 70, 2 + grow / 90, alpha);
}

// p0 = action | phase << 8 | pale << 16 | margin << 24, p1 = size of the hit box.
int runnerShapes(uint32_t p0, uint32_t p1, ArtShape* out, int max) {
    const Run action = static_cast<Run>(p0 & 0xFF);
    const int t = static_cast<int>((p0 >> 8) & 0xFF);
    const bool pale = ((p0 >> 16) & 0xFF) != 0;  // blinking: the light half
    const int margin = static_cast<int>(p0 >> 24);
    const int w = static_cast<int>(p1 & 0xFFFF), h = static_cast<int>(p1 >> 16);
    const Pose p = runnerPose(action, t);

    Pen pen{out, max, margin + w / 2, margin + h};
    pen.k = h * 256 / (action == Run::Duck ? kDuckH : kRunnerH);

    const uint8_t skin = pale ? cWhite : +ac::Cream;
    const uint8_t skinFar = pale ? cLtGray : +ac::CreamShade;
    const uint8_t shirt = pale ? +ac::OrangeLight : cOrange;
    const uint8_t trousers = pale ? ac::BlueLight : ac::BlueDark;
    const uint8_t trousersFar = pale ? +ac::BlueLight : cDkBlue;
    const uint8_t cap = pale ? cPink : cRed;
    const uint8_t shoe = pale ? ac::BrownLight : ac::BrownDark;

    // The hip stands as high as the longer leg needs: the lowest foot is on the ground.
    int reach = 3;
    for (int i = 0; i < 2; ++i) reach = pvMax(reach, down(kThigh, p.thigh[i]) + down(kShin, p.shin[i]));
    if (action == Run::Duck) reach = pvMax(reach, 7);
    const int hx = -1 - p.torsoX / 2, hy = -reach - p.lift;
    const int nx = hx + p.torsoX, ny = hy + p.torsoY;
    const int sx = hx + p.torsoX * 3 / 4, sy = hy + p.torsoY * 3 / 4;  // shoulder
    const int headX = nx + p.headX, headY = ny + p.headY, r = p.headR;

    auto leg = [&](int i, uint8_t color) {
        const int kx = hx + along(kThigh, p.thigh[i]), ky = hy + down(kThigh, p.thigh[i]);
        const int fx = kx + along(kShin, p.shin[i]), fy = ky + down(kShin, p.shin[i]);
        pen.line(color, hx, hy, kx, ky, 4);
        pen.line(color, kx, ky, fx, fy, 4);
        pen.ell(shoe, fx + 2, fy - 2, 4, 2);
    };
    auto arm = [&](int i, uint8_t sleeve, uint8_t hand) {
        const int ex = sx + along(kUpperArm + p.armExtra, p.arm[i]), ey = sy + down(kUpperArm + p.armExtra, p.arm[i]);
        const int fx = ex + along(kForeArm + p.armExtra, p.fore[i]), fy = ey + down(kForeArm + p.armExtra, p.fore[i]);
        pen.line(sleeve, sx, sy, ex, ey, 4);
        pen.line(hand, ex, ey, fx, fy, 3);
        pen.ell(hand, fx, fy, 2, 2);
    };

    arm(1, ac::OrangeLight, skinFar);
    leg(1, trousersFar);
    // Torso: a thick spine with round ends, a belt at the hip.
    pen.ell(shirt, (hx + nx) / 2, (hy + ny) / 2, 6, 6);
    pen.line(shirt, hx, hy - 1, nx, ny, 4);
    pen.line(shirt, hx - 3, hy - 1, nx - 3, ny + 3, 4);
    pen.line(shirt, hx + 3, hy - 1, nx + 2, ny + 3, 4);
    pen.ell(trousers, hx, hy - 1, 5, 3);
    leg(0, trousers);

    // Head with cap (the peak points forward) and face.
    pen.ell(skin, headX, headY, r, r);
    pen.ell(cap, headX - 1, headY - r + 3, r - 1, 4);
    pen.line(cap, headX, headY - r + 5, headX + r + 2, headY - r + 5, 2);
    pen.ell(cWhite, headX - 2, headY - r - 1, 2, 2);  // pompom
    const int ex = headX + 4, ey = headY;
    if (p.face == 1) {
        pen.line(cBlack, ex - 2, ey - 2, ex + 2, ey + 2, 1);
        pen.line(cBlack, ex - 2, ey + 2, ex + 2, ey - 2, 1);
        pen.ell(cDkRed, ex, ey + 5, 2, 2);
    } else if (p.face == 2) {
        pen.line(cBlack, ex - 2, ey + 1, ex, ey - 1, 1);
        pen.line(cBlack, ex, ey - 1, ex + 2, ey + 1, 1);
        pen.ell(cDkRed, ex, ey + 4, 2, 2);
    } else if (p.face == 3) {
        pen.line(cBlack, ex - 2, ey, ex + 2, ey, 1);
        pen.line(cBlack, ex - 1, ey + 5, ex + 2, ey + 4, 1);
    } else {
        pen.ell(cBlack, ex, ey, 2, 2);
        pen.line(cBlack, ex - 1, ey + 5, ex + 2, ey + 4, 1);
    }
    pen.ell(cPink, headX, headY + 3, 2, 1, afx::Alpha(10));
    arm(0, shirt, skin);

    if (action == Run::Brake) {
        for (int i = 0; i < 3; ++i) {
            const int g = (t * 2 + i * 85) & 255;
            dust(pen, 12 + g / 30, 0, g);
        }
    } else if (action == Run::Land && t < 224) {
        dust(pen, -10 - t / 24, 0, t);
        dust(pen, 10 + t / 24, 0, t);
    } else if (action == Run::Hit || action == Run::Lose) {
        dizzy(pen, headX, headY - r - 4, t);
    }
    return pen.n;
}

// ---- Crate, bird, stone --------------------------------------------------------------------------------------------

int crateShapes(uint32_t, uint32_t p1, ArtShape* out, int max) {
    const int w = static_cast<int>(p1 & 0xFFFF), h = static_cast<int>(p1 >> 16);
    Pen pen{out, max, 0, 0};
    pen.rect(ac::BrownDark, 0, 0, w, h);
    pen.rect(ac::BrownLight, 2, 2, w - 4, h - 4);
    pen.line(cBrown, 4, h - 5, w - 5, 4, 4);
    pen.rect(ac::WoodHandle, 2, 2, w - 4, 4);
    pen.rect(ac::WoodHandle, 2, h - 6, w - 4, 4);
    pen.rect(ac::WoodHandle, 2, 6, 4, h - 12);
    pen.rect(ac::WoodHandle, w - 6, 6, 4, h - 12);
    pen.rect(cWhite, 1, 1, w - 2, 1, afx::Alpha(5));
    pen.rect(cBlack, 2, h - 2, w - 4, 1, afx::Alpha(6));
    for (int i = 0; i < 4; ++i) pen.rect(cDkGray, (i & 1) ? w - 5 : 3, (i & 2) ? h - 5 : 3, 2, 2);
    return pen.n;
}

constexpr int kBirdMargin = 6;

// Flies to the left, towards the runner. p0 = wing phase.
int birdShapes(uint32_t p0, uint32_t p1, ArtShape* out, int max) {
    const int w = static_cast<int>(p1 & 0xFFFF), h = static_cast<int>(p1 >> 16);
    Pen pen{out, max, kBirdMargin + w / 2, kBirdMargin + h / 2};
    pen.k = w * 256 / 36;
    const int flap = swing(11, static_cast<int>(p0));
    pen.line(cDkBlue, 2, -2, 10, -2 - flap, 4);  // far wing
    pen.box(ShapeKind::TriRight, cDkBlue, 9, -5, 9, 9);
    pen.ell(cDkBlue, 2, 2, 13, 9);
    pen.ell(ac::BlueDark, 2, 1, 12, 8);
    pen.ell(ac::PurpleLight, 0, 5, 8, 4);  // belly
    pen.ell(ac::BlueDark, -8, -2, 9, 9);
    pen.box(ShapeKind::TriLeft, cOrange, -21, -3, 8, 7);
    pen.ell(cWhite, -10, -4, 3, 3);
    pen.ell(cBlack, -11, -4, 2, 2);
    pen.line(cBlack, -13, -9, -7, -7, 1);  // frown
    pen.line(ac::BlueLight, 1, 0, 6, flap - 1, 4);  // near wing
    pen.line(ac::BlueLight, 6, flap - 1, 13, flap + flap / 3, 3);
    pen.line(cDkBlue, 4, 1, 10, flap, 1);
    return pen.n;
}

constexpr int kStoneMargin = 3, kShatterMargin = 22;

// p0 = spin angle, p1 = size of the hit box.
int stoneShapes(uint32_t p0, uint32_t p1, ArtShape* out, int max) {
    const int w = static_cast<int>(p1 & 0xFFFF), h = static_cast<int>(p1 >> 16);
    const int a = static_cast<int>(p0);
    const int rx = w / 2, ry = h / 2;
    Pen pen{out, max, kStoneMargin + rx, kStoneMargin + ry};
    pen.ell(cDkGray, 0, 0, rx, ry);
    for (int i = 0; i < 3; ++i) pen.ell(cDkGray, along(rx - 3, a + i * 85), down(ry - 3, a + i * 85), rx / 3 + 1, ry / 3 + 1);  // corners
    pen.ell(ac::Gray, -1, -1, rx - 2, ry - 2);
    pen.ell(ac::GrayLight, -rx / 3, -ry / 3, rx / 3, ry / 4 + 1);
    pen.ell(cDkGray, along(rx / 2, a + 40), down(ry / 2, a + 40), 3, 3);  // craters turn with the stone
    pen.ell(cDkGray, along(rx / 2, a + 170), down(ry / 2, a + 170), 2, 2);
    pen.line(cDkGray, along(rx - 2, a + 100), down(ry - 2, a + 100), along(rx / 4, a + 140), down(ry / 4, a + 140), 1);
    return pen.n;
}

// The pieces of a stone that hit. p0 = progress 0..255.
int shatterShapes(uint32_t p0, uint32_t p1, ArtShape* out, int max) {
    const int w = static_cast<int>(p1 & 0xFFFF), h = static_cast<int>(p1 >> 16);
    const int t = static_cast<int>(p0);
    Pen pen{out, max, kShatterMargin + w / 2, kShatterMargin + h};
    const uint8_t fade = static_cast<uint8_t>(t < 170 ? 0 : afx::Alpha(pvMax(1, (255 - t) * 15 / 85)));
    for (int i = 0; i < 3; ++i) {
        const int dir = i - 1;
        pen.ell(ac::Cream, dir * (4 + t / 14), -3, 4 + t / 40, 3 + t / 60, afx::Alpha(pvMax(1, 9 - t / 30)));
    }
    static constexpr int8_t kDir[6][2] = {{-16, 5}, {-10, 15}, {-3, 10}, {4, 17}, {11, 12}, {17, 4}};  // sideways, up
    for (int i = 0; i < 6; ++i) {
        const int x = kDir[i][0] * t / 200;
        const int y = -3 - kDir[i][1] * t * (290 - t) / 17000;
        const int r = (i % 3) + 2;
        pen.ell(cDkGray, x, pvMin(y, -r), r + 1, r, fade);
        pen.ell(ac::Gray, x - 1, pvMin(y, -r) - 1, r - 1, r - 1, fade);
    }
    return pen.n;
}

// The warning of a falling stone: a red sign with "!" (16 x 18). p0 = 1 lit.
int warningShapes(uint32_t p0, uint32_t, ArtShape* out, int max) {
    Pen pen{out, max, 0, 0};
    pen.box(ShapeKind::TriUp, cDkRed, 0, 0, 18, 18);
    pen.box(ShapeKind::TriUp, p0 != 0 ? cYellow : +ac::OrangeLight, 2, 3, 14, 13);
    pen.rect(cDkRed, 8, 7, 2, 5);
    pen.rect(cDkRed, 8, 13, 2, 2);
    return pen.n;
}

void groundShadow(Scene& scene, const ActorStage& stage, int cx, int rx, int alpha) {
    if (rx <= 0 || cx + rx <= 0 || cx - rx >= scene.width()) return;
    scene.glow(cx, stage.groundY + 2, rx, 5, Color::Black, alpha);
}

// ---- Meadow --------------------------------------------------------------------------------------------------------

int sunShapes(uint32_t, uint32_t, ArtShape* out, int max) {
    Pen pen{out, max, 0, 0};
    pen.ell(ac::SunCore, 17, 17, 17, 17, afx::Alpha(4));
    pen.ell(ac::SunEdge, 17, 17, 12, 12);
    pen.ell(ac::SunCore, 16, 16, 10, 10);
    return pen.n;
}

int cloudShapes(uint32_t, uint32_t, ArtShape* out, int max) {
    Pen pen{out, max, 0, 0};
    pen.ell(ac::CloudShade, 26, 15, 24, 7);
    pen.ell(cWhite, 16, 12, 11, 8);
    pen.ell(cWhite, 29, 10, 12, 10);
    pen.ell(cWhite, 40, 14, 9, 6);
    pen.ell(cWhite, 25, 14, 20, 6);
    return pen.n;
}

// Distant hills, still. Scale 2: the element is 140 x 36 units, its lower edge is the ground line.
int hillShapes(uint32_t, uint32_t, ArtShape* out, int max) {
    Pen pen{out, max, 0, 0};
    pen.ell(ac::GreenLight, 26, 40, 46, 30);
    pen.ell(ac::GreenLight, 112, 42, 52, 36);
    pen.ell(cWhite, 112, 42, 52, 36, afx::Alpha(2));
    pen.ell(ac::GreenLight, 68, 46, 40, 24);
    pen.ell(ac::GreenDark, 68, 47, 40, 24, afx::Alpha(5));
    return pen.n;
}

int tuftShapes(uint32_t, uint32_t, ArtShape* out, int max) {
    Pen pen{out, max, 0, 0};
    pen.line(ac::GreenDark, 2, 7, 1, 2, 2);
    pen.line(ac::GreenDark, 5, 7, 6, 0, 2);
    pen.line(ac::GreenDark, 8, 7, 11, 3, 2);
    return pen.n;
}

int pebbleShapes(uint32_t, uint32_t, ArtShape* out, int max) {
    Pen pen{out, max, 0, 0};
    pen.ell(ac::BrownDark, 5, 3, 5, 3);
    pen.ell(ac::BrownLight, 4, 2, 3, 2);
    return pen.n;
}

// ---- Stars and hearts ----------------------------------------------------------------------------------------------

// Five pointed star of the outer radius p1, filled row by row (two units high). p0 = art colour.
int starShapes(uint32_t p0, uint32_t p1, ArtShape* out, int max) {
    const int r = static_cast<int>(p1);
    int px[10], py[10];
    for (int i = 0; i < 10; ++i) {
        const int len = (i & 1) ? r * 48 / 100 : r;
        const int a = 128 + (i * 256 + 5) / 10;  // the first point is at the top
        px[i] = r * 16 + ((len * 16 * sinQ14(a & 255)) >> 14);
        py[i] = r * 16 + ((len * 16 * cosQ14(a & 255)) >> 14);
    }
    Pen pen{out, max, 0, 0};
    for (int row = 0; row < 2 * r; row += 2) {
        const int y = row * 16 + 16;
        int cut[10], n = 0;
        for (int i = 0; i < 10; ++i) {
            const int j = (i + 1) % 10;
            if ((py[i] <= y) == (py[j] <= y)) continue;
            const int x = px[i] + (px[j] - px[i]) * (y - py[i]) / (py[j] - py[i]);
            int k = n++;
            for (; k > 0 && cut[k - 1] > x; --k) cut[k] = cut[k - 1];
            cut[k] = x;
        }
        for (int k = 0; k + 1 < n; k += 2) {
            const int x0 = (cut[k] + 8) / 16, x1 = (cut[k + 1] + 8) / 16;
            pen.rect(static_cast<uint8_t>(p0), x0, row, x1 - x0, 2);
        }
    }
    return pen.n;
}

void star(Scene& scene, int cx, int cy, int r, uint8_t color) {
    if (r >= 4) scene.figure(cx - r, cy - r, 2 * r, 2 * r, starShapes, color, static_cast<uint32_t>(r));
}

// p0 = 1 full.
int heartShapes(uint32_t p0, uint32_t, ArtShape* out, int max) {
    Pen pen{out, max, 0, 0};
    const uint8_t rim = p0 != 0 ? cDkRed : cBlack;
    pen.ell(rim, 4, 4, 4, 4);
    pen.ell(rim, 10, 4, 4, 4);
    pen.box(ShapeKind::TriDown, rim, 0, 4, 14, 8);
    const uint8_t fill = p0 != 0 ? cRed : cDkGray;
    pen.ell(fill, 4, 4, 3, 3);
    pen.ell(fill, 10, 4, 3, 3);
    pen.box(ShapeKind::TriDown, fill, 2, 4, 10, 6);
    if (p0 != 0) pen.rect(cWhite, 3, 2, 2, 2, afx::Alpha(10));
    return pen.n;
}

}  // namespace

// ---- Catalog functions ---------------------------------------------------------------------------------------------

namespace art {

void drawRunner(Scene& scene, const Actor& actor, const ActorStage& stage) {
    int action = 0;  // an unknown action: running
    for (int i = 0; i < static_cast<int>(sizeof(kRunActions) / sizeof(kRunActions[0])); ++i) {
        if (is(actor.action, kRunActions[i])) action = i;
    }
    int t = 0;
    switch (static_cast<Run>(action)) {
        case Run::Run:
        case Run::Duck:
        case Run::CatchUp:
            t = static_cast<int>(stage.scroll % kStridePixels) * 256 / kStridePixels;
            break;
        case Run::Jump:
        case Run::Land:
            t = actor.progress;
            break;
        default:  // loops with their own clock, in steps: fewer changed pictures
            t = static_cast<int>(actor.actionMs * 256 / 700) & 0xF8;
            break;
    }
    const bool pale = (actor.flags & kActorInvulnerable) != 0 && (stage.ms / 100) % 2 != 0;
    const Run a = static_cast<Run>(action);
    const bool wide = a == Run::Land || a == Run::Brake || a == Run::Hit || a == Run::Lose;
    const int margin = wide ? kRunnerWideMargin : kRunnerMargin;
    const uint32_t p0 = static_cast<uint32_t>(action) | (static_cast<uint32_t>(t & 0xFF) << 8) | (pale ? 1u << 16 : 0) | (static_cast<uint32_t>(margin) << 24);
    figureAround(scene, actor.box, margin, runnerShapes, p0, size(actor.box.w, actor.box.h));
}

void shadowRunner(Scene& scene, const Actor& actor, const ActorStage& stage) {
    const int lift = pvClamp(stage.groundY - (actor.box.y + actor.box.h), 0, 64);
    groundShadow(scene, stage, actor.box.x + actor.box.w / 2, actor.box.w * 2 / 3 - lift / 8, 120 - lift);
}

void drawCrate(Scene& scene, const Actor& actor, const ActorStage&) {
    figureAround(scene, actor.box, 0, crateShapes, 0, size(actor.box.w, actor.box.h));
}

void shadowCrate(Scene& scene, const Actor& actor, const ActorStage& stage) {
    groundShadow(scene, stage, actor.box.x + actor.box.w / 2, actor.box.w * 3 / 4, 130);
}

void drawBird(Scene& scene, const Actor& actor, const ActorStage&) {
    const uint32_t wing = (actor.actionMs * 256 / 420) & 0xF0;
    figureAround(scene, actor.box, kBirdMargin, birdShapes, wing, size(actor.box.w, actor.box.h));
}

void shadowBird(Scene& scene, const Actor& actor, const ActorStage& stage) {
    groundShadow(scene, stage, actor.box.x + actor.box.w / 2, actor.box.w / 3, 70);
}

void drawStone(Scene& scene, const Actor& actor, const ActorStage& stage) {
    const SceneRect& b = actor.box;
    if (is(actor.action, "Announce")) {
        // The box is where it will land; the sign blinks high above that place (in a preview, groundY < 0, in the box itself).
        const int y = stage.groundY < 0 ? b.y : pvMin(32, b.y - 24);
        const uint32_t lit = (actor.actionMs / 140) % 2 == 0;
        scene.figure(b.x + b.w / 2 - 9, y, 18, 18, warningShapes, lit);
    } else if (is(actor.action, "Shatter")) {
        figureAround(scene, b, kShatterMargin, shatterShapes, actor.progress, size(b.w, b.h));
    } else {
        const uint32_t spin = is(actor.action, "Fall") ? (actor.progress * 3u / 2) & 0xFF : 0;
        figureAround(scene, b, kStoneMargin, stoneShapes, spin, size(b.w, b.h));
    }
}

void shadowStone(Scene& scene, const Actor& actor, const ActorStage& stage) {
    if (stage.groundY < 0 || is(actor.action, "Shatter")) return;
    // Grows while the stone is announced, then stays and darkens as it comes down.
    const bool announce = is(actor.action, "Announce");
    const int rx = announce ? 4 + (actor.box.w * 3 / 4 - 4) * actor.progress / 255 : actor.box.w * 3 / 4;
    groundShadow(scene, stage, actor.box.x + actor.box.w / 2, rx, announce ? 120 + actor.progress / 3 : 210);
}

// Sky, sun, hills and ground stand still (they cost nothing); two clouds drift slowly, tufts and pebbles move with the ground.
void drawMeadow(Scene& scene, const ActorStage& stage) {
    const int w = scene.width(), h = scene.height();
    const int ground = pvClamp<int>(stage.groundY, 72, h - 24);
    scene.rect(0, 0, w, ground, Color::None, Color::LightBlue);
    scene.figure(222, 30, 34, 34, sunShapes);
    scene.figure(0, ground - 70, w, 70, hillShapes, 0, 0, 2);
    constexpr int kCloudSpan = 344;
    for (int i = 0; i < 2; ++i) {
        const int moved = static_cast<int>((stage.scroll / 8 + stage.ms / 500 + i * 172u + 90u) % kCloudSpan);
        scene.figure(w - moved, 40 + i * 30, 52, 22, cloudShapes);
    }
    scene.rect(0, ground, w, 9, Color::None, Color::Green);
    scene.rect(0, ground + 9, w, h - ground - 9, Color::None, Color::Brown);
    scene.rect(0, ground + 9, w, 2, Color::None, Color::DarkGreen);
    constexpr int kSpan = 336;
    for (int i = 0; i < 6; ++i) {
        const int x = static_cast<int>((i * 56u + i % 3 * 9u + kSpan - stage.scroll % kSpan) % kSpan) - 20;
        scene.figure(x, ground - 6, 12, 8, tuftShapes);
    }
    for (int i = 0; i < 5; ++i) {
        const int x = static_cast<int>((i * 67u + 30u + kSpan - stage.scroll % kSpan) % kSpan) - 20;
        scene.figure(x, ground + 17 + (i * 13) % 20, 10, 6, pebbleShapes);
    }
}

// The runner jumps over a crate, a bird and a stone come along: no text.
void drawObstacleRunSplash(Scene& scene) {
    const ActorStage stage{0, 0, 196};
    drawMeadow(scene, stage);
    scene.glow(146, 198, 40, 8, Color::Black, 120);
    scene.figure(122, 140, 48, 56, crateShapes, 0, size(24, 28), 2);
    figureAround(scene, SceneRect{94, 42, 28, 48}, kRunnerMargin, runnerShapes,
                 static_cast<uint32_t>(Run::Jump) | (128u << 8) | (static_cast<uint32_t>(kRunnerMargin) << 24), size(28, 48), 2);
    figureAround(scene, SceneRect{188, 96, 36, 24}, kBirdMargin, birdShapes, 200, size(36, 24), 2);
    figureAround(scene, SceneRect{34, 72, 22, 22}, kStoneMargin, stoneShapes, 30, size(22, 22), 2);
    for (int i = 0; i < 3; ++i) scene.shade(30 + i * 14, 34 + (i & 1) * 8, 3, 30, Color::White, 0, 200);  // speed lines of the stone
}

}  // namespace art

// ---- HUD and result ------------------------------------------------------------------------------------------------

void buildHud(Scene& scene, int hearts, int maxHearts, int timePercent) {
    for (int i = 0; i < pvMin(maxHearts, 5); ++i) scene.figure(32 + i * 20, 10, 14, 12, heartShapes, i < hearts ? 1u : 0u);
    if (timePercent >= 0) scene.bar(150, 11, 100, 10, timePercent, Color::Yellow, Color::DarkGray, Color::Black);
}

void buildResult(Scene& scene, int stars, uint32_t ms) {
    scene.rect(0, 0, scene.width(), scene.height(), Color::None, Color::DarkBlue);
    scene.glow(scene.width() / 2, 116, 140, 90, Color::LightBlue, 90);
    static constexpr int kPos[3][2] = {{62, 134}, {140, 104}, {218, 134}};
    for (int i = 0; i < 3; ++i) {
        const int cx = kPos[i][0], cy = kPos[i][1];
        const int age = static_cast<int>(ms > 100000u ? 100000u : ms) - 300 - i * 400;
        const bool earned = i < stars && age >= 0;
        star(scene, cx, cy, 36, earned ? +ac::BrownDark : cBlack);
        star(scene, cx, cy, 32, cDkGray);
        if (!earned) continue;
        const int r = age < 180 ? 8 + age * 28 / 180 : (age < 300 ? 36 - (age - 180) / 30 : 32);  // pops in, settles
        star(scene, cx, cy, r, ac::Gold);
        star(scene, cx - 2, cy, r / 2, cYellow);
        if (age > 180 && (ms / 250 + i) % 3 == 0) star(scene, cx + 26, cy - 28, 7, cWhite);  // twinkle
    }
}

}  // namespace luxel
