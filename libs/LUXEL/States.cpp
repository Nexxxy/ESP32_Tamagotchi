// LUXEL - life stages and states of the Creature (see LUXEL/States.h).

#include "LUXEL/Creature.h"
#include "LUXEL/Raster.h"
#include "LUXEL/Species.h"

namespace luxel {

namespace {

constexpr int W = PetCanvas::kWidth;
constexpr int H = PetCanvas::kHeight;
constexpr uint8_t kNoGroup = 0xFF;

// Fixed colors for accessories and egg (palette from kPalFx).
enum Fx : uint8_t {
    kFxWhite = kPalFx,
    kFxDark,
    kFxRed,
    kFxYellow,
    kFxBlue,
    kFxBrown,
    kFxGreen,
    kFxGray,
    kFxShell,
    kFxShellShadow,
    kFxSpot,
};
static_assert(kFxSpot < PetCanvas::kPaletteSize, "palette too small for the effects");

constexpr StateDef kStates[] = {
    {1, 0, true},     // Normal
    {2, 900, true},   // Lying
    {2, 600, true},   // Sick
    {2, 900, true},   // Tired
    {2, 1100, true},  // Bored
    {2, 600, true},   // Hungry
    {2, 900, true},   // Sleeping
    {3, 600, false},  // FallingAsleep
    {3, 600, false},  // WakingUp
    {2, 500, true},   // Eating
    {4, 220, false},  // HeadShake
    {2, 350, true},   // Happy
    {3, 600, false},  // TakingPill
    {2, 500, true},   // Bathing
    {3, 700, false},  // Evolving
    {3, 700, false},  // Hatching
    {1, 0, true},     // Dead
    {3, 700, false},  // Ascending
    {2, 700, true},   // Angel
};
static_assert(sizeof(kStates) / sizeof(kStates[0]) == static_cast<size_t>(PetState::Count), "kStates");

// Accessories as character patterns: '.' free, otherwise color.
void sprite(uint8_t* pixels, bool mirror, int x, int y, const char* const* rows, int n) {
    for (int j = 0; j < n; ++j) {
        for (int i = 0; rows[j][i] != '\0'; ++i) {
            uint8_t c = 0;
            switch (rows[j][i]) {
                case 'w':
                    c = kFxWhite;
                    break;
                case 'k':
                    c = kFxDark;
                    break;
                case 'r':
                    c = kFxRed;
                    break;
                case 'y':
                    c = kFxYellow;
                    break;
                case 'b':
                    c = kFxBlue;
                    break;
                case 'n':
                    c = kFxBrown;
                    break;
                case 'g':
                    c = kFxGray;
                    break;
                default:
                    break;
            }
            const int px = mirror ? (W - 1 - (x + i)) : (x + i);
            // Letter-like accessories (Z) are not mirrored internally: keep the column order within the sprite.
            if (c != 0 && px >= 0 && px < W && y + j >= 0 && y + j < H) pixels[(y + j) * W + px] = c;
        }
    }
}

const char* const kZ[] = {"wwww", "..w.", ".w..", "wwww"};
const char* const kHeart[] = {"r.r", "rrr", ".r."};
const char* const kDrop[] = {".b", "bb"};
const char* const kBubble[] = {".w.", "w.w", ".w."};
const char* const kSpark[] = {".y.", "ywy", ".y."};
const char* const kDots[] = {"w.w.w"};
const char* const kPill[] = {"rw"};
const char* const kHalo[] = {".yyy.", "y...y", ".yyy."};
const char* const kFoodFish[] = {"b.bb.", ".bbkb", "b.bb."};
const char* const kFoodBone[] = {"w...w", "wwwww", "w...w"};
const char* const kFoodCake[] = {"..r..", "wwwww", "nnnnn"};
const char* const kBowl[] = {"rrrrrr", ".rrrr."};
const char* const kThought[] = {".wwwwwww.", "w.......w", "w.......w", "w.......w", ".wwwwwww."};

const char* const* foodRows(Food f) {
    return f == Food::Bone ? kFoodBone : (f == Food::Cake ? kFoodCake : kFoodFish);
}

uint16_t mix565(uint16_t c, Rgb t, int k256) {
    int r = ((c >> 11) & 31) * 255 / 31, g = ((c >> 5) & 63) * 255 / 63, b = (c & 31) * 255 / 31;
    r += (t.r - r) * k256 / 256;
    g += (t.g - g) * k256 / 256;
    b += (t.b - b) * k256 / 256;
    return toRgb565(Rgb{static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b)});
}

int headPart(const Anatomy& a) {
    for (int i = 0; i < a.count; ++i) {
        if (a.parts[i].id == PartId::Head) return i;
    }
    return 0;
}

}  // namespace

const StateDef& stateDef(PetState s) {
    const int i = static_cast<int>(s);
    return kStates[i < static_cast<int>(PetState::Count) ? i : 0];
}

void Creature::setStage(LifeStage stage) {
    if (stage >= LifeStage::Count || stage == stage_) return;
    stage_ = stage;
    const int32_t ground = groundOffset_;
    rebuild();
    groundOffset_ = ground;
}

void Creature::setState(PetState s) {
    if (s >= PetState::Count) return;
    state_ = s;
    stateMs_ = 0;
    animator_.setAnimation(s == PetState::Normal ? AnimationId::Idle : AnimationId::None, 0);
    refreshPalette();
    applyAnimation();
}

int Creature::statePhase() const {
    const StateDef& d = stateDef(state_);
    if (d.phases <= 1 || d.phaseMs == 0) return 0;
    const uint32_t p = stateMs_ / d.phaseMs;
    if (d.loop) return static_cast<int>(p % d.phases);
    return static_cast<int>(p < d.phases ? p : d.phases - 1u);
}

bool Creature::stateFinished() const {
    const StateDef& d = stateDef(state_);
    return !d.loop && stateMs_ >= static_cast<uint32_t>(d.phases) * d.phaseMs;
}

uint32_t Creature::nextChangeMs() const {
    if (state_ == PetState::Normal) {
        if (stage_ == LifeStage::Egg || animator_.animation() == AnimationId::None) return kNeverMs;
        return kAnimFrameMs;
    }
    const StateDef& d = stateDef(state_);
    if (d.phases <= 1 || d.phaseMs == 0 || stateFinished()) return kNeverMs;
    return d.phaseMs - stateMs_ % d.phaseMs;
}

Creature::StatePose Creature::statePose() const {
    StatePose p;
    const int ph = statePhase();
    constexpr fx px = kFxOne;
    if (stage_ == LifeStage::Senior) p.headDy = px / 2;
    switch (state_) {
        case PetState::Lying:
            p.lie = true;
            p.lid = ph ? EyeLid::Closed : EyeLid::Half;
            p.lidSet = true;
            break;
        case PetState::Sick:
            p.headDy = px;
            p.lid = EyeLid::Half;
            p.lidSet = true;
            break;
        case PetState::Tired:
            p.headDy = ph ? -px : px / 2;
            p.lid = ph ? EyeLid::Closed : EyeLid::Half;
            p.lidSet = true;
            p.yawn = ph != 0;
            break;
        case PetState::Bored:
            p.headDy = px;
            p.lid = EyeLid::Half;
            p.lidSet = true;
            break;
        case PetState::Hungry:
            p.headDy = ph ? px / 2 : 0;
            p.earAngle = 6;
            break;
        case PetState::Sleeping:
            p.lie = true;
            p.headDy = px;
            p.lid = EyeLid::Closed;
            p.lidSet = true;
            break;
        case PetState::FallingAsleep:
            p.headDy = ph == 0 ? px / 2 : px;
            p.lie = ph >= 1;
            p.lid = ph == 2 ? EyeLid::Closed : EyeLid::Half;
            p.lidSet = true;
            break;
        case PetState::WakingUp:
            p.lie = ph == 0;
            p.headDy = ph == 1 ? -px : 0;
            p.lid = ph == 2 ? EyeLid::Open : (ph == 1 ? EyeLid::Closed : EyeLid::Half);
            p.lidSet = true;
            p.yawn = ph == 1;
            break;
        case PetState::Eating:
            p.headDy = ph ? 2 * px : px;
            p.headDx = px / 2;
            p.lid = ph ? EyeLid::Closed : EyeLid::Open;
            p.lidSet = true;
            break;
        case PetState::HeadShake:
            p.headDx = (ph & 1) ? px : -px;
            p.lid = EyeLid::Closed;
            p.lidSet = true;
            break;
        case PetState::Happy:
            p.lift = ph ? px : 0;
            p.earAngle = -5;
            p.tailAngle = ph ? 14 : -6;
            break;
        case PetState::TakingPill:
            p.headDy = ph == 1 ? -px : 0;
            p.lid = ph == 2 ? EyeLid::Closed : EyeLid::Open;
            p.lidSet = true;
            break;
        case PetState::Bathing:
            p.lid = ph ? EyeLid::Closed : EyeLid::Open;
            p.lidSet = true;
            break;
        case PetState::Dead:
            p.lie = true;
            p.headDy = 2 * px;
            p.lid = EyeLid::Closed;
            p.lidSet = true;
            break;
        case PetState::Ascending:
            p.lift = ph == 0 ? px : (ph == 1 ? 3 * px : 6 * px);
            break;
        case PetState::Angel:
            p.lift = ph ? 3 * px : 2 * px;
            p.lid = EyeLid::Closed;
            p.lidSet = true;
            break;
        default:
            break;
    }
    return p;
}

void Creature::applyStatePose() {
    const StatePose p = statePose();
    Skeleton& s = anatomy_.skeleton;
    const int body = static_cast<int>(QuadBone::Body);
    const int head = static_cast<int>(QuadBone::Head);
    if (p.lie) {
        // Lower the body to just above the ground; the anchored paws stay in place.
        const fx drop = pvMax<fx>(0, -anatomy_.legTopY - kFxHalf);
        s.pose(body).y = static_cast<int16_t>(s.pose(body).y + drop);
    }
    s.pose(head).x = static_cast<int16_t>(s.pose(head).x + p.headDx);
    s.pose(head).y = static_cast<int16_t>(s.pose(head).y + p.headDy);
    const int tail = static_cast<int>(QuadBone::TailBase);
    s.pose(tail).angle = static_cast<int16_t>(s.pose(tail).angle + p.tailAngle);
    const int earFar = static_cast<int>(QuadBone::EarFar), earNear = static_cast<int>(QuadBone::EarNear);
    s.pose(earFar).angle = static_cast<int16_t>(s.pose(earFar).angle + p.earAngle);
    s.pose(earNear).angle = static_cast<int16_t>(s.pose(earNear).angle - p.earAngle);
}

void Creature::refreshPalette() {
    PetCanvas tmp;
    buildPalette(dna_, tmp, eyeDark_);
    setPalette(tmp);

    if (stage_ == LifeStage::Senior) {
        for (int i = kPalPrimaryShadow; i <= kPalInnerLineSecondary; ++i) {
            if (i <= kPalSecondaryLight || i >= kPalInnerLinePrimary) palette_[i] = mix565(palette_[i], Rgb{178, 176, 182}, 80);
        }
    }
    int k = 0;
    Rgb t{0, 0, 0};
    if (state_ == PetState::Sick) {
        t = Rgb{130, 196, 96};
        k = 90;
    } else if (state_ == PetState::Angel || state_ == PetState::Ascending) {
        t = Rgb{255, 255, 255};
        k = 80;
    }
    for (int i = 1; i < kPalCount; ++i) {
        if (i == kPalGroundShadow) continue;
        if (k != 0) palette_[i] = mix565(palette_[i], t, k);
        if (state_ == PetState::Dead) {
            const uint8_t l = static_cast<uint8_t>(luminance565(palette_[i]));
            palette_[i] = mix565(palette_[i], Rgb{l, l, l}, 220);
        }
    }

    for (int i = kPalFx; i < PetCanvas::kPaletteSize; ++i) palette_[i] = 0;
    if (state_ == PetState::Normal && stage_ != LifeStage::Egg) return;
    static constexpr Rgb kFx[] = {{255, 255, 255}, {52, 42, 58},   {226, 74, 92}, {250, 208, 72},
                                  {110, 180, 236}, {150, 102, 66}, {96, 172, 96}, {168, 166, 176}};
    for (int i = 0; i < 8; ++i) palette_[kFxWhite + i] = toRgb565(kFx[i]);
    // Egg: shell per species, spots in the coat color.
    static constexpr Rgb kShell[static_cast<int>(SpeciesId::Count)] = {
        {236, 214, 170}, {244, 200, 164}, {240, 206, 220}, {240, 170, 108}, {200, 220, 236}};
    const Rgb shell = kShell[static_cast<int>(dna_.species)];
    palette_[kFxShell] = toRgb565(shell);
    palette_[kFxShellShadow] = mix565(toRgb565(shell), Rgb{90, 60, 90}, 70);
    palette_[kFxSpot] = mix565(palette_[kPalPrimaryBase], shell, 60);
}

PetRect Creature::eggBounds() const {
    const int x = fxFloor(posX_), y = fxFloor(posY_);
    return PetRect{static_cast<int16_t>(x - 7), static_cast<int16_t>(y - 15), 15, 16};
}

void Creature::renderEgg(PetCanvas& canvas) {
    const int ph = statePhase();
    const fx cx = posX_;
    const fx cy = posY_ - 13 * kFxOne / 2;
    int angle = 0;
    if (state_ == PetState::Lying) angle = ph ? 12 : -12;
    if (state_ == PetState::Hatching && ph == 1) angle = 8;
    const bool open = state_ == PetState::Hatching && ph == 2;
    const int split = fxFloor(cy);  // break line

    const RasterTarget target{canvas.pixels, group_, W, H};
    raster::ellipseRot(W, H, cx, posY_, 6 * kFxOne, kFxOne, 0,
                       [&](int x, int y, int, int) { raster::put(target, x, y, kPalGroundShadow, kNoGroup); });
    auto shell = [&](int x, int y, int nx, int ny) {
        int yy = y;
        if (open) {
            const int zig = (x & 1);
            if (y < split + zig) yy = y - 3;  // lid lifted off
        }
        const uint8_t c = (nx * 110 + ny * 228) / 256 > 120 ? kFxShellShadow : kFxShell;
        raster::put(target, x, yy, c, static_cast<uint8_t>(PartGroup::Body));
    };
    // Two ellipses: wide at the bottom, narrower at the top.
    raster::ellipseRot(W, H, cx, cy + kFxOne, 5 * kFxOne, 11 * kFxOne / 2, angle, shell);
    raster::ellipseRot(W, H, cx, cy - kFxOne, 4 * kFxOne, 11 * kFxOne / 2, angle, shell);

    auto dot = [&](int x, int y, uint8_t c) {
        if (x >= 0 && y >= 0 && x < W && y < H && group_[y * W + x] != kNoGroup) canvas.pixels[y * W + x] = c;
    };
    const int ox = fxFloor(cx), oy = fxFloor(cy);
    const uint32_t seed = dna_.seed;
    for (int i = 0; i < 4; ++i) {
        static constexpr int8_t kSpots[8][2] = {{-3, -2}, {2, -4}, {3, 2}, {-2, 3}, {0, -5}, {-4, 1}, {1, 4}, {3, -1}};
        const int8_t* s = kSpots[(seed + static_cast<uint32_t>(i) * 3u) % 8u];
        dot(ox + s[0], oy + s[1], kFxSpot);
        dot(ox + s[0] + 1, oy + s[1], kFxSpot);
    }
    if (state_ == PetState::Hatching && !open) {
        for (int i = -4; i <= (ph ? 4 : 0); ++i) dot(ox + i, oy + (i & 1), kFxDark);
    }
    if (open) {
        // Gap: dark, with two eyes inside.
        for (int x = ox - 4; x <= ox + 4; ++x) {
            for (int y = split - 3; y <= split; ++y) {
                if (x < 0 || y < 0 || x >= W || y >= H) continue;
                canvas.pixels[y * W + x] = kFxDark;
                group_[y * W + x] = static_cast<uint8_t>(PartGroup::Body);
            }
        }
        dot(ox - 2, split - 2, kFxWhite);
        dot(ox + 2, split - 2, kFxWhite);
    }
}

// Wings of the angel: only on free pixels (so they lie behind the creature).
void Creature::drawBehind(PetCanvas& canvas, fx ox, fx oy, bool mirror) {
    if (state_ != PetState::Angel && state_ != PetState::Ascending) return;
    const int flap = statePhase() & 1;
    const int bx = fxFloor(ox + anatomy_.bodyCx - anatomy_.bodyRx / 2);
    const int by = fxFloor(oy + anatomy_.bodyCy - anatomy_.bodyRy) - 1 + flap;
    static const char* const kWing[] = {"ww....", "wwww..", ".wwww.", "..wwww", "...ww."};
    for (int j = 0; j < 5; ++j) {
        for (int i = 0; i < 6; ++i) {
            if (kWing[j][i] != 'w') continue;
            int x = bx - 5 + i;
            const int y = by - 2 + j;
            if (mirror) x = W - 1 - x;
            if (x < 0 || y < 0 || x >= W || y >= H || group_[y * W + x] != kNoGroup) continue;
            canvas.pixels[y * W + x] = kFxWhite;
            group_[y * W + x] = static_cast<uint8_t>(PartGroup::EarFar);
        }
    }
}

void Creature::drawEffects(PetCanvas& canvas, const BoneWorld* world, fx ox, fx oy, bool mirror) {
    if (state_ == PetState::Normal) return;
    const int ph = statePhase();
    const Part& hp = anatomy_.parts[headPart(anatomy_)];
    fx wx, wy;
    Skeleton::toWorld(world[hp.bone], hp.p[0], hp.p[1], wx, wy);
    const int hx = fxFloor(ox + wx), hy = fxFloor(oy + wy);
    const int rx = fxFloor(hp.p[2] + kFxHalf), ry = fxFloor(hp.p[3] + kFxHalf);
    const bool bird = speciesDef(dna_.species).family == SkeletonFamily::Bird;
    const int mx = bird ? hx : hx + rx;  // mouth
    const int my = hy + ry / 2;
    const int top = hy - ry;
    uint8_t* out = canvas.pixels;
    auto put = [&](int x, int y, const char* const* rows, int n) { sprite(out, mirror, x, y, rows, n); };
    auto pixel = [&](int x, int y, uint8_t c) {
        if (mirror) x = W - 1 - x;
        if (x >= 0 && y >= 0 && x < W && y < H) out[y * W + x] = c;
    };
    const int ground = fxFloor(posY_);

    switch (state_) {
        case PetState::Sleeping:
            put(pvMin(hx + 1, W - 4), pvMax(top - 4 - ph, 0), kZ, 4);
            if (ph) put(pvMin(hx + 6, W - 4), pvMax(top - 9, 0), kZ, 4);
            break;
        case PetState::Sick:
            put(hx - rx - 1, pvMax(top + ph, 0), kDrop, 2);
            break;
        case PetState::Tired:
        case PetState::WakingUp:
            if (statePose().yawn) {
                for (int i = 0; i < 2; ++i) {
                    pixel(mx - 1 + i, my, kFxDark);
                    pixel(mx - 1 + i, my + 1, kFxRed);
                }
            }
            break;
        case PetState::Bored:
            if (ph) put(pvMin(hx, W - 5), pvMax(top - 2, 0), kDots, 1);
            break;
        case PetState::Hungry: {
            const int bx = pvMin(hx + 1, W - 9), by = pvMax(top - 6, 0);
            put(bx, by, kThought, 5);
            put(bx + 2, by + 1, foodRows(food_), 3);
            pixel(bx + 1, by + 5 + ph, kFxWhite);
            break;
        }
        case PetState::Eating: {
            const int bx = pvMin(mx - 1, W - 6);
            put(bx, ground - 2, kBowl, 2);
            // Second phase: a part has been eaten.
            put(bx, ground - 5 + ph, foodRows(food_), ph ? 2 : 3);
            break;
        }
        case PetState::Happy:
            put(pvMin(hx + 3, W - 3), pvMax(top - 3 - ph, 0), kHeart, 3);
            if (ph) put(pvMax(hx - rx - 3, 0), pvMax(top - 1, 0), kHeart, 3);
            break;
        case PetState::TakingPill:
            if (ph == 0) put(pvMin(mx + 3, W - 2), my - 1, kPill, 1);
            if (ph == 1) put(pvMin(mx, W - 2), my, kPill, 1);
            if (ph == 2) put(pvMin(hx + 3, W - 3), pvMax(top - 3, 0), kHeart, 3);
            break;
        case PetState::Bathing: {
            // Tub across the bottom rows, soap bubbles.
            for (int y = ground - 4; y <= ground; ++y) {
                for (int x = 3; x < W - 3; ++x) {
                    const bool rim = y == ground - 4;
                    if (y == ground && (x == 3 || x == W - 4)) continue;
                    out[y * W + x] = rim ? kFxWhite : kFxBlue;
                }
            }
            put(3, ground - 7 - ph, kBubble, 3);
            put(W - 7, ground - 9 + ph, kBubble, 3);
            pixel(W - 4, ground - 12 + ph, kFxWhite);
            break;
        }
        case PetState::Evolving:
            if (ph == 1) {
                for (int i = 0; i < PetCanvas::kPixels; ++i) {
                    if (group_[i] != kNoGroup && group_[i] < static_cast<uint8_t>(PartGroup::Count) &&
                        group_[i] != static_cast<uint8_t>(PartGroup::Shadow)) {
                        out[i] = kFxWhite;
                    }
                }
            } else {
                put(1, 3 + ph, kSpark, 3);
                put(W - 5, 1 + ph, kSpark, 3);
                put(W - 4, ground - 5 - ph, kSpark, 3);
                put(2, ground - 4, kSpark, 3);
            }
            break;
        case PetState::Angel:
        case PetState::Ascending:
            put(hx - 2, pvMax(top - 3, 0), kHalo, 3);
            break;
        default:
            break;
    }
}

}  // namespace luxel
