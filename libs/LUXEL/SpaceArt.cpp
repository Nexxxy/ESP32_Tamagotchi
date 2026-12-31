// LUXEL - graphics of the space shooter in the actor catalog (see LUXEL/ActorArt.h): ship, enemies, rock, extras, boss, blast,
// the sky "Space" and the title picture.

#include "LUXEL/ActorArt.h"
#include "LUXEL/ArtPen.h"

namespace luxel {

namespace {

using namespace pen;

// Colour in figure parameters: an art colour number.
constexpr uint32_t pack(int low, int t, bool flag = false) {
    return static_cast<uint32_t>(low) | (static_cast<uint32_t>(t & 0xFF) << 8) | (flag ? 1u << 16 : 0);
}

constexpr uint8_t art(int color) {
    return static_cast<uint8_t>(color);
}

// Loop phase 0..255 of an actor's own clock, in steps (fewer changed pictures).
int cycle(uint32_t ms, uint32_t period, int step) {
    return static_cast<int>(ms % period * 256 / period) / step * step;
}

// Small four point star.
void twinkle(Pen& pen, uint8_t color, int x, int y, int r) {
    pen.line(color, x - r, y, x + r, y, 1);
    pen.line(color, x, y - r, x, y + r, 1);
}

// ---- Ship (32 x 20), looking right ---------------------------------------------------------------------------------

enum class ShipAction : uint8_t { Fly, Hit, Win, Lose };
constexpr int kShipMargin = 12;

// p0 = action | t << 8 | pale << 16.
int shipShapes(uint32_t p0, uint32_t p1, ArtShape* out, int max) {
    const ShipAction action = static_cast<ShipAction>(p0 & 0xFF);
    const int t = static_cast<int>((p0 >> 8) & 0xFF);
    const bool pale = ((p0 >> 16) & 1) != 0;
    const int w = static_cast<int>(p1 & 0xFFFF), h = static_cast<int>(p1 >> 16);
    Pen pen{out, max, kShipMargin + w / 2, kShipMargin + h / 2};
    pen.k = w * 256 / 32;
    if (action == ShipAction::Hit) pen.oy += (t / 24) % 2 != 0 ? 2 : -2;  // shakes

    const uint8_t hull = pale ? cWhite : art(ac::SteelLight);
    const uint8_t rim = pale ? art(ac::BlueLight) : art(ac::SteelDark);
    const uint8_t red = pale ? art(ac::PinkLight) : cRed;

    if (action != ShipAction::Lose) {  // the engine flame flickers; long and bright when the game is won
        const int len = (action == ShipAction::Win ? 14 : 8) + ((action == ShipAction::Fly ? t : t / 16) & 1) * 3;
        pen.box(ShapeKind::TriLeft, cOrange, -15 - len, -4, len + 2, 8);
        pen.box(ShapeKind::TriLeft, cYellow, -15 - len / 2, -2, len / 2 + 2, 4);
    }
    pen.box(ShapeKind::TriUp, red, -15, -12, 12, 9);  // fins
    pen.box(ShapeKind::TriDown, red, -15, 3, 12, 9);
    pen.rect(rim, -16, -5, 5, 10);  // nozzle
    pen.ell(rim, -1, 0, 14, 9);
    pen.box(ShapeKind::TriRight, red, 6, -7, 12, 14);  // nose
    pen.ell(hull, -1, -1, 13, 7);
    pen.rect(red, -9, -7, 3, 13);
    pen.ell(cDkBlue, 3, -1, 6, 6);
    pen.ell(cLtBlue, 3, -1, 5, 5);
    if (action == ShipAction::Lose) {
        pen.line(cDkBlue, 1, -3, 5, 1, 1);
        pen.line(cDkBlue, 1, 1, 5, -3, 1);
    } else {
        pen.ell(cWhite, 1, -3, 2, 2);
    }
    if (action == ShipAction::Hit || action == ShipAction::Lose) {  // smoke puffs drifting back
        for (int i = 0; i < 3; ++i) {
            const int g = (t * (action == ShipAction::Hit ? 1 : 2) + i * 85) & 255;
            pen.ell(cLtGray, -12 - g / 14, -2 - g / 18, 3 + g / 90, 3 + g / 90, afx::Alpha(pvMax(2, 11 - g / 24)));
        }
    }
    if (action == ShipAction::Hit) {
        twinkle(pen, cYellow, 12, -10 + (t & 31) / 8, 4);
        twinkle(pen, cOrange, -6, 11, 3);
    } else if (action == ShipAction::Win) {
        for (int i = 0; i < 4; ++i) {
            const int a = t * 2 + i * 64;
            twinkle(pen, (i & 1) != 0 ? cYellow : cWhite, along(22, a), down(12, a), 3);
        }
    }
    return pen.n;
}

// ---- Enemies -------------------------------------------------------------------------------------------------------

constexpr int kEnemyMargin = 4;

// A green one-eyed blob with two feelers (26 x 20). p0 = phase.
int flyerShapes(uint32_t p0, uint32_t p1, ArtShape* out, int max) {
    const int w = static_cast<int>(p1 & 0xFFFF), h = static_cast<int>(p1 >> 16);
    Pen pen{out, max, kEnemyMargin + w / 2, kEnemyMargin + h / 2};
    pen.k = w * 256 / 26;
    const int bob = swing(2, static_cast<int>(p0));
    pen.line(cDkGreen, -3, -4, -6 + bob, -11, 1);
    pen.line(cDkGreen, 4, -4, 7 + bob, -10, 1);
    pen.ell(cYellow, -6 + bob, -11, 2, 2);
    pen.ell(cYellow, 7 + bob, -10, 2, 2);
    pen.box(ShapeKind::TriRight, cDkGreen, 8, -2 + bob, 7, 8);  // tail fin
    pen.ell(cDkGreen, 0, 2, 13, 9);
    pen.ell(cGreen, 0, 1, 12, 8);
    pen.ell(art(ac::GreenLight), 1, 6, 7, 3);
    pen.ell(cWhite, -4, -1, 6, 6);
    pen.ell(cBlack, -6, -1, 3, 3);
    pen.ell(cWhite, -7, -2, 1, 1);
    pen.line(cBlack, -9, 6, -5, 8, 1);  // grin
    pen.line(cBlack, -5, 8, -1, 6, 1);
    pen.rect(cWhite, -5, 7, 2, 2);  // one tooth
    return pen.n;
}

// A purple jellyfish with waving arms (28 x 22).
int wobblerShapes(uint32_t p0, uint32_t p1, ArtShape* out, int max) {
    const int w = static_cast<int>(p1 & 0xFFFF), h = static_cast<int>(p1 >> 16);
    Pen pen{out, max, kEnemyMargin + w / 2, kEnemyMargin + h / 2};
    pen.k = w * 256 / 28;
    const int t = static_cast<int>(p0);
    for (int i = 0; i < 4; ++i) {
        const int x = -9 + i * 6;
        const int a = swing(3, t + i * 60), b = swing(3, t + i * 60 + 80);
        pen.line(cPurple, x, 2, x + a, 7, 3);
        pen.line(cPurple, x + a, 7, x + b, 11, 2);
    }
    pen.ell(cPurple, 0, -2, 14, 10);
    pen.ell(art(ac::PurpleLight), 0, -3, 12, 8);
    pen.ell(cWhite, -3, -8, 4, 2, afx::Alpha(8));
    pen.ell(cWhite, -6, -2, 4, 4);
    pen.ell(cWhite, 4, -2, 4, 4);
    pen.ell(cBlack, -7, -2, 2, 2);
    pen.ell(cBlack, 3, -2, 2, 2);
    pen.ell(cPink, -10, 3, 2, 1);
    pen.ell(cPink, 8, 3, 2, 1);
    pen.ell(cDkRed, -2, 3, 2, 2);  // round mouth
    return pen.n;
}

// An orange robot with a cannon to the left (32 x 24). p0 = shoot | t << 8: t = progress of the shot or the jet phase.
int gunnerShapes(uint32_t p0, uint32_t p1, ArtShape* out, int max) {
    const bool shoot = (p0 & 0xFF) != 0;
    const int t = static_cast<int>((p0 >> 8) & 0xFF);
    const int w = static_cast<int>(p1 & 0xFFFF), h = static_cast<int>(p1 >> 16);
    Pen pen{out, max, kEnemyMargin + w / 2, kEnemyMargin + h / 2};
    pen.k = w * 256 / 32;
    const int recoil = shoot ? 3 - t / 90 : 0;
    pen.box(ShapeKind::TriRight, cLtBlue, 13, -4, 5 + ((t / 32) & 1) * 3, 8);  // jet
    pen.line(cDkRed, 0, -9, 3, -12, 2);
    pen.ell(cRed, 3, -12, 2, 2);
    pen.ell(art(ac::BrownDark), 3, 1, 13, 11);
    pen.ell(cOrange, 3, 0, 12, 10);
    pen.ell(art(ac::OrangeLight), 4, -5, 7, 3);
    pen.rect(art(ac::SteelDark), -15 + recoil, 1, 14, 6);  // barrel
    pen.rect(art(ac::SteelLight), -14 + recoil, 2, 12, 2);
    pen.rect(cBlack, -16 + recoil, 0, 3, 8);
    pen.ell(cWhite, -3, -3, 4, 4);
    pen.ell(cWhite, 6, -3, 4, 4);
    pen.ell(cBlack, -4, -3, 2, 2);
    pen.ell(cBlack, 5, -3, 2, 2);
    pen.line(art(ac::BrownDark), -7, -8, -1, -6, 2);  // grumpy brows
    pen.line(art(ac::BrownDark), 4, -6, 10, -8, 2);
    pen.ell(art(ac::SteelDark), 6, 6, 5, 3);
    if (shoot && t < 170) {
        pen.ell(cYellow, -18, 4, 5, 5, afx::Alpha(11));
        twinkle(pen, cWhite, -18, 4, 4);
    }
    return pen.n;
}

// A lumpy brown asteroid without a face (28 x 28). p0 = angle.
int rockShapes(uint32_t p0, uint32_t p1, ArtShape* out, int max) {
    const int w = static_cast<int>(p1 & 0xFFFF), h = static_cast<int>(p1 >> 16);
    const int a = static_cast<int>(p0);
    Pen pen{out, max, kEnemyMargin + w / 2, kEnemyMargin + h / 2};
    pen.k = w * 256 / 28;
    pen.ell(art(ac::BrownDark), 0, 0, 13, 13);
    for (int i = 0; i < 4; ++i) pen.ell(art(ac::BrownDark), along(9, a + i * 64), down(9, a + i * 64), 5 + (i & 1), 5 + (i & 1));
    pen.ell(cBrown, -1, -1, 12, 12);
    pen.ell(art(ac::BrownLight), -4, -5, 6, 4);
    pen.ell(art(ac::BrownDark), along(7, a + 20), down(7, a + 20), 4, 4);
    pen.ell(art(ac::BrownDark), along(8, a + 120), down(8, a + 120), 3, 3);
    pen.ell(art(ac::BrownDark), along(5, a + 190), down(5, a + 190), 2, 2);
    pen.line(art(ac::BrownDark), along(12, a + 70), down(12, a + 70), along(3, a + 90), down(3, a + 90), 1);
    return pen.n;
}

// ---- Burst: something pops like a balloon --------------------------------------------------------------------------

constexpr int kBurstMargin = 12;

void pop(Pen& pen, uint8_t color, int cx, int cy, int r, int t) {  // t 0..255, r = radius of what popped
    if (t < 0 || t > 255) return;
    const uint8_t fade = art(t < 150 ? 0 : afx::Alpha(pvMax(1, (255 - t) * 15 / 105)));
    if (t < 90) pen.ell(cWhite, cx, cy, r - t / 12, r - t / 12, afx::Alpha(pvMax(2, 14 - t / 8)));
    const int ring = r / 2 + t * r / 200;
    pen.box(ShapeKind::Ring, cYellow, cx - ring, cy - ring, 2 * ring, 2 * ring, fade);
    for (int i = 0; i < 6; ++i) {
        const int a = i * 43 + 20;
        const int d = r / 3 + t * (r + 4) / 255;
        const int size = pvMax(1, 4 - t / 80);
        pen.ell((i & 1) != 0 ? color : cWhite, cx + along(d, a), cy + down(d, a), size + (i % 3 == 0), size + (i % 3 == 0), fade);
    }
}

// p0 = colour | progress << 8.
int burstShapes(uint32_t p0, uint32_t p1, ArtShape* out, int max) {
    const int w = static_cast<int>(p1 & 0xFFFF), h = static_cast<int>(p1 >> 16);
    Pen pen{out, max, kBurstMargin + w / 2, kBurstMargin + h / 2};
    pop(pen, static_cast<uint8_t>(p0 & 0xFF), 0, 0, pvMin(w, h) / 2 + 1, static_cast<int>((p0 >> 8) & 0xFF));
    return pen.n;
}

void burst(Scene& scene, const Actor& actor, uint8_t color) {
    figureAround(scene, actor.box, kBurstMargin, burstShapes, pack(color, actor.progress & 0xF8), size(actor.box.w, actor.box.h));
}

void enemy(Scene& scene, const Actor& actor, FigureFn fn, uint32_t p0) {
    figureAround(scene, actor.box, kEnemyMargin, fn, p0, size(actor.box.w, actor.box.h));
}

// ---- Extras: something good in a glowing bubble (24 x 24) ----------------------------------------------------------

enum class Extra : uint8_t { Shot, Bomb, Heart };
constexpr int kExtraMargin = 3;

// p0 = extra | lit << 8.
int extraShapes(uint32_t p0, uint32_t p1, ArtShape* out, int max) {
    const Extra extra = static_cast<Extra>(p0 & 0xFF);
    const bool lit = ((p0 >> 8) & 0xFF) != 0;
    const int w = static_cast<int>(p1 & 0xFFFF), h = static_cast<int>(p1 >> 16);
    Pen pen{out, max, kExtraMargin + w / 2, kExtraMargin + h / 2};
    pen.k = w * 256 / 24;
    const int r = lit ? 14 : 13;
    pen.ell(cGreen, 0, 0, r, r, afx::Alpha(lit ? 8 : 5));
    pen.ell(cWhite, 0, 0, 11, 11, afx::Alpha(5));
    pen.box(ShapeKind::Ring, lit ? cWhite : art(ac::GreenLight), -12, -12, 24, 24);
    pen.ell(cWhite, -6, -7, 3, 2, afx::Alpha(11));
    switch (extra) {
        case Extra::Shot:  // two shots side by side: double fire
            for (int y = -5; y <= 2; y += 7) {
                pen.rect(cBlack, -7, y - 1, 14, 6);
                pen.rect(cYellow, -6, y, 12, 4);
                pen.box(ShapeKind::TriRight, cOrange, 3, y, 4, 4);
            }
            break;
        case Extra::Bomb:  // as in the stock at the top
            pen.ell(cBlack, -1, 2, 7, 7);
            pen.ell(cOrange, -1, 2, 6, 6);
            pen.ell(art(ac::OrangeLight), -3, 0, 2, 2);
            pen.line(cBlack, 3, -3, 6, -6, 2);
            twinkle(pen, cYellow, 7, -7, 3);
            break;
        case Extra::Heart:  // as the hearts at the top
            pen.ell(cDkRed, -4, -2, 5, 5);
            pen.ell(cDkRed, 4, -2, 5, 5);
            pen.box(ShapeKind::TriDown, cDkRed, -9, -2, 18, 11);
            pen.ell(cRed, -4, -2, 4, 4);
            pen.ell(cRed, 4, -2, 4, 4);
            pen.box(ShapeKind::TriDown, cRed, -7, -1, 14, 8);
            pen.rect(cWhite, -6, -4, 2, 2);
            break;
    }
    return pen.n;
}

void extra(Scene& scene, const Actor& actor, Extra kind) {
    const uint32_t lit = (actor.actionMs / 300) % 2;
    figureAround(scene, actor.box, kExtraMargin, extraShapes, pack(static_cast<int>(kind), static_cast<int>(lit)), size(actor.box.w, actor.box.h));
}

// ---- Boss (64 x 56): a grumpy king in a saucer ---------------------------------------------------------------------

enum class BossAction : uint8_t { Fly, Announce, Shoot, Hit, Burst };
constexpr int kBossSide = 10, kBossBelow = 10;  // nothing above the box: the energy bar is there

// p0 = action | t << 8.
int bossShapes(uint32_t p0, uint32_t p1, ArtShape* out, int max) {
    const BossAction action = static_cast<BossAction>(p0 & 0xFF);
    const int t = static_cast<int>((p0 >> 8) & 0xFF);
    const int w = static_cast<int>(p1 & 0xFFFF), h = static_cast<int>(p1 >> 16);
    Pen pen{out, max, kBossSide + w / 2, h / 2};
    pen.k = w * 256 / 64;
    if (action == BossAction::Burst) {  // pops here and there, then one big one; the crown drops
        if (t < 120) {
            pen.ell(cPurple, (t / 10) % 2 != 0 ? 2 : -2, 4, 30 - t / 12, 22 - t / 12);
            pen.ell(cWhite, -10, -2, 6, 6);
            pen.ell(cWhite, 8, -2, 6, 6);
            pen.line(cBlack, -13, -5, -7, 1, 2);
            pen.line(cBlack, -13, 1, -7, -5, 2);
            pen.line(cBlack, 5, -5, 11, 1, 2);
            pen.line(cBlack, 5, 1, 11, -5, 2);
        }
        pop(pen, cPink, -18, -8, 14, t * 2);
        pop(pen, cOrange, 18, 8, 14, t * 2 - 70);
        pop(pen, art(ac::PurpleLight), 0, 0, 26, t * 2 - 250);
        const int y = -24 + pvMax(0, t - 100) / 4;
        if (y < 24) {
            pen.rect(art(ac::Gold), -10, y + 6, 20, 4);
            for (int i = -1; i <= 1; ++i) pen.box(ShapeKind::TriUp, art(ac::Gold), i * 7 - 4, y - 2, 8, 9);
        }
        return pen.n;
    }
    const bool hit = action == BossAction::Hit;
    const bool warn = action == BossAction::Announce && (t / 32) % 2 == 0;
    if (hit) pen.ox += (t / 24) % 2 != 0 ? 3 : -3;
    const uint8_t body = hit ? art(ac::PinkLight) : (warn ? cRed : cPurple);
    const uint8_t dome = hit ? cWhite : (warn ? art(ac::RedLight) : art(ac::PurpleLight));

    // Crown, body, saucer with lights.
    for (int i = -1; i <= 1; ++i) pen.box(ShapeKind::TriUp, art(ac::Gold), i * 8 - 5, -28, 10, 11);
    pen.rect(art(ac::Gold), -12, -20, 24, 5);
    pen.ell(cRed, 0, -18, 2, 2);
    pen.ell(body, 0, 2, 27, 20);
    pen.ell(dome, -3, -3, 20, 12, afx::Alpha(8));
    pen.ell(art(ac::SteelDark), 0, 18, 32, 9);
    pen.ell(art(ac::SteelLight), 0, 16, 29, 6);
    const int lamp = action == BossAction::Fly ? (t / 64) % 2 : 0;
    for (int i = 0; i < 5; ++i) pen.ell((i + lamp) % 2 != 0 ? cYellow : cRed, -20 + i * 10, 19, 3, 3);
    // Eyes looking left, at the ship.
    if (hit) {
        for (int x = -12; x <= 8; x += 20) {
            pen.line(cBlack, x - 5, -8, x + 5, 0, 3);
            pen.line(cBlack, x - 5, 0, x + 5, -8, 3);
        }
    } else {
        const int r = action == BossAction::Announce ? 9 : 7;
        for (int x = -12; x <= 8; x += 20) {
            pen.ell(cWhite, x, -4, r, r);
            pen.ell(action == BossAction::Announce ? cRed : cBlack, x - 3, -3, 3, 3);
            pen.ell(cWhite, x - 4, -4, 1, 1);
        }
        pen.line(cBlack, -21, -15, -5, -11, 3);  // brows
        pen.line(cBlack, 1, -11, 17, -15, 3);
    }
    // Mouth.
    if (action == BossAction::Announce) {
        const int r = 3 + t / 48;
        pen.ell(cDkRed, -8, 9, r + 1, r);
        pen.ell(cYellow, -8, 9, r / 2 + 1, r / 2);
        pen.box(ShapeKind::Ring, warn ? cYellow : cRed, -31, -24, 62, 50);
        pen.rect(cBlack, -41, -15, 8, 24);  // exclamation mark
        pen.rect(cYellow, -39, -13, 4, 13);
        pen.rect(cYellow, -39, 3, 4, 4);
    } else if (action == BossAction::Shoot) {
        pen.ell(cDkRed, -8, 9, 12, 7);
        pen.rect(cWhite, -14, 3, 4, 3);
        pen.rect(cWhite, -5, 3, 4, 3);
        if (t < 170) {
            pen.ell(cYellow, -33, 0, 8, 8, afx::Alpha(10));
            twinkle(pen, cWhite, -33, 0, 7);
        }
    } else if (hit) {
        pen.ell(cDkRed, -4, 9, 6, 6);
        twinkle(pen, cYellow, 24, -16, 5);
        twinkle(pen, cWhite, -28, 6, 4);
    } else {
        pen.line(cBlack, -18, 11, -10, 7, 2);
        pen.line(cBlack, -10, 7, 2, 7, 2);
        pen.line(cBlack, 2, 7, 9, 11, 2);
        pen.rect(cWhite, -8, 8, 3, 4);
    }
    return pen.n;
}

void bossFigure(Scene& scene, const SceneRect& b, uint32_t p0, int scale = 1) {
    if (b.w <= 0 || b.h <= 0 || b.w + 2 * kBossSide > 255 || b.h + kBossBelow > 255) return;
    scene.figure(b.x - kBossSide * scale, b.y, (b.w + 2 * kBossSide) * scale, (b.h + kBossBelow) * scale, bossShapes, p0, size(b.w, b.h), scale);
}

// ---- Blast: the wave of the super bomb (16 x 204) ------------------------------------------------------------------

// p0 = progress.
int blastShapes(uint32_t p0, uint32_t p1, ArtShape* out, int max) {
    const int w = static_cast<int>(p1 & 0xFFFF), h = static_cast<int>(p1 >> 16);
    const int t = static_cast<int>(p0);
    Pen pen{out, max, 0, 0};
    pen.ell(cBlue, w / 2, h / 2, w / 2, h / 2, afx::Alpha(7));
    pen.ell(cLtBlue, w * 5 / 8, h / 2, w * 3 / 8, h / 2 - 3, afx::Alpha(10));
    pen.ell(cWhite, w * 3 / 4, h / 2, w / 8 + 1, h / 2 - 12);
    for (int i = 0; i < 12; ++i) {
        const int y = (i * 37 + t) % (h - 8) + 4;
        twinkle(pen, (i & 1) != 0 ? cYellow : cWhite, 3 + (i * 5) % (w - 6), y, 2 + (i % 3 == 0));
    }
    return pen.n;
}

// ---- Sky -----------------------------------------------------------------------------------------------------------

// Stars that stand still, one unit = 2 px; fixed pseudo random places below the hearts and the time bar.
int starfieldShapes(uint32_t, uint32_t, ArtShape* out, int max) {
    Pen pen{out, max, 0, 0};
    for (int i = 0; i < 34; ++i) {
        const int x = (i * 73 + 11) % 138, y = 13 + (i * 47 + i * i * 5) % 105;
        const uint8_t color = i % 5 == 0 ? art(ac::BlueLight) : (i % 7 == 0 ? art(ac::SunCore) : cLtGray);
        pen.rect(color, x, y, 1, 1, art(i % 3 == 0 ? 0 : afx::Alpha(8)));
    }
    for (int i = 0; i < 3; ++i) twinkle(pen, cWhite, 30 + i * 41, 24 + (i * 37) % 80, 2);
    return pen.n;
}

// A dim ringed planet (64 x 44).
int planetShapes(uint32_t, uint32_t, ArtShape* out, int max) {
    Pen pen{out, max, 0, 0};
    pen.ell(cPurple, 32, 22, 18, 18, afx::Alpha(9));
    pen.ell(art(ac::PurpleLight), 27, 16, 9, 8, afx::Alpha(5));
    pen.ell(cBlack, 39, 28, 9, 9, afx::Alpha(5));
    pen.line(art(ac::BlueLight), 3, 32, 61, 12, 2, afx::Alpha(8));
    return pen.n;
}

void drawSky(Scene& scene, uint32_t scroll) {
    scene.rect(0, 0, scene.width(), scene.height(), Color::None, Color::Black);
    scene.figure(0, 0, scene.width(), scene.height(), starfieldShapes, 0, 0, 2);
    scene.figure(206, 184, 64, 44, planetShapes);
    static constexpr int kMoving[5][2] = {{20, 46}, {96, 88}, {170, 128}, {240, 170}, {60, 214}};
    constexpr int kSpan = 290;
    for (int i = 0; i < 5; ++i) {
        const int x = static_cast<int>((kMoving[i][0] + kSpan - scroll / 3 % kSpan) % kSpan) - 4;
        scene.rect(x, kMoving[i][1], 3, 2, Color::None, Color::White);
    }
}

}  // namespace

// ---- Catalog functions ---------------------------------------------------------------------------------------------

namespace art {

using ArtColor = uint8_t;

void drawShip(Scene& scene, const Actor& actor, const ActorStage& stage) {
    ShipAction action = ShipAction::Fly;
    if (is(actor.action, "Hit")) action = ShipAction::Hit;
    if (is(actor.action, "Win")) action = ShipAction::Win;
    if (is(actor.action, "Lose")) action = ShipAction::Lose;
    const int t = action == ShipAction::Fly ? static_cast<int>((actor.actionMs / 90) % 2) : actor.progress & 0xF8;
    const bool pale = (actor.flags & kActorInvulnerable) != 0 && (stage.ms / 100) % 2 != 0;
    figureAround(scene, actor.box, kShipMargin, shipShapes, pack(static_cast<int>(action), t, pale), size(actor.box.w, actor.box.h));
}

void drawFlyer(Scene& scene, const Actor& actor, const ActorStage&) {
    if (is(actor.action, "Burst")) return burst(scene, actor, cGreen);
    enemy(scene, actor, flyerShapes, static_cast<uint32_t>(cycle(actor.actionMs, 700, 32)));
}

void drawWobbler(Scene& scene, const Actor& actor, const ActorStage&) {
    if (is(actor.action, "Burst")) return burst(scene, actor, static_cast<ArtColor>(ac::PurpleLight));
    enemy(scene, actor, wobblerShapes, static_cast<uint32_t>(cycle(actor.actionMs, 800, 16)));
}

void drawGunner(Scene& scene, const Actor& actor, const ActorStage&) {
    if (is(actor.action, "Burst")) return burst(scene, actor, cOrange);
    const bool shoot = is(actor.action, "Shoot");
    enemy(scene, actor, gunnerShapes, pack(shoot ? 1 : 0, shoot ? actor.progress & 0xE0 : cycle(actor.actionMs, 400, 32)));
}

void drawRock(Scene& scene, const Actor& actor, const ActorStage&) {
    if (is(actor.action, "Burst")) return burst(scene, actor, static_cast<ArtColor>(ac::BrownLight));
    enemy(scene, actor, rockShapes, static_cast<uint32_t>(cycle(actor.actionMs, 4000, 8)));
}

void drawExtraShot(Scene& scene, const Actor& actor, const ActorStage&) {
    extra(scene, actor, Extra::Shot);
}
void drawExtraBomb(Scene& scene, const Actor& actor, const ActorStage&) {
    extra(scene, actor, Extra::Bomb);
}
void drawExtraHeart(Scene& scene, const Actor& actor, const ActorStage&) {
    extra(scene, actor, Extra::Heart);
}

void drawBoss(Scene& scene, const Actor& actor, const ActorStage&) {
    BossAction action = BossAction::Fly;
    if (is(actor.action, "Announce")) action = BossAction::Announce;
    if (is(actor.action, "Shoot")) action = BossAction::Shoot;
    if (is(actor.action, "Hit")) action = BossAction::Hit;
    if (is(actor.action, "Burst")) action = BossAction::Burst;
    const int t = action == BossAction::Fly ? cycle(actor.actionMs, 1200, 64) : actor.progress & 0xF8;
    bossFigure(scene, actor.box, pack(static_cast<int>(action), t));
}

void drawBlast(Scene& scene, const Actor& actor, const ActorStage&) {
    figureAround(scene, actor.box, 0, blastShapes, actor.progress, size(actor.box.w, actor.box.h));
}

void drawSpace(Scene& scene, const ActorStage& stage) {
    drawSky(scene, stage.scroll);
}

// The ship shoots at the king and his troop: no text.
void drawSpaceShooterSplash(Scene& scene) {
    drawSky(scene, 0);
    bossFigure(scene, SceneRect{142, 52, 64, 56}, pack(static_cast<int>(BossAction::Fly), 0), 2);
    figureAround(scene, SceneRect{22, 104, 32, 20}, kShipMargin, shipShapes, pack(static_cast<int>(ShipAction::Fly), 1), size(32, 20), 3);
    for (int i = 0; i < 2; ++i) scene.rect(126 + i * 34, 132, 16, 7, Color::Black, Color::Yellow);
    figureAround(scene, SceneRect{96, 30, 26, 20}, kEnemyMargin, flyerShapes, 48, size(26, 20), 2);
    figureAround(scene, SceneRect{36, 174, 28, 22}, kEnemyMargin, wobblerShapes, 40, size(28, 22), 2);
    figureAround(scene, SceneRect{136, 182, 24, 24}, kBurstMargin, burstShapes, pack(cGreen, 90), size(24, 24), 2);
}

}  // namespace art
}  // namespace luxel
