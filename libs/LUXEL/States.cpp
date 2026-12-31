// LUXEL - life stages and states of the Creature (see LUXEL/States.h).

#include "LUXEL/Creature.h"
#include "LUXEL/Raster.h"
#include "LUXEL/Species.h"

namespace luxel {

namespace {

constexpr int S = PetCanvas::kDetail;  // canvas pixels per logical pixel (the effects are placed on the 25x20 grid)
constexpr int W = PetCanvas::kWidth;
constexpr int H = PetCanvas::kHeight;
constexpr int LW = PetCanvas::kLogicalWidth;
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
static_assert(static_cast<int>(kPalOutlineSecondary) > static_cast<int>(kFxSpot) && kPalOutlineSecondary < PetCanvas::kPaletteSize, "outline entry must follow the effect colours");

// clang-format off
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
    {2, 600, true},   // Dirty
    {2, 700, true},   // Ghost
};
// clang-format on
static_assert(sizeof(kStates) / sizeof(kStates[0]) == static_cast<size_t>(PetState::Count), "kStates");

// Accessories as character patterns: '.' free, otherwise color. A sprite is drawn with its top-left corner
// at a logical pixel (the 25x20 grid of the modelling); `k` canvas pixels per character: the classic
// patterns (drawn for 25x20) are enlarged by the detail, hand-redrawn finer patterns (detail 2) use k = 1.
struct Sprite {
    const char* const* rows;
    int n;
    int k;
};

constexpr uint8_t spriteColor(char ch) {
    switch (ch) {
        case 'w':
            return kFxWhite;
        case 'k':
            return kFxDark;
        case 'r':
            return kFxRed;
        case 'y':
            return kFxYellow;
        case 'b':
            return kFxBlue;
        case 'n':
            return kFxBrown;
        case 'g':
            return kFxGray;
        case 'e':
            return kFxGreen;
        default:
            return 0;
    }
}

// Calls f(canvasX, canvasY, color) for every pixel of the sprite (not mirrored).
template <class F>
void forSprite(const Sprite& sp, int x, int y, F&& f) {
    for (int j = 0; j < sp.n; ++j) {
        for (int i = 0; sp.rows[j][i] != '\0'; ++i) {
            const uint8_t c = spriteColor(sp.rows[j][i]);
            if (c == 0) continue;
            for (int sj = 0; sj < sp.k; ++sj) {
                for (int si = 0; si < sp.k; ++si) f(x * S + i * sp.k + si, y * S + j * sp.k + sj, c);
            }
        }
    }
}

void sprite(uint8_t* pixels, bool mirror, int x, int y, const Sprite& sp) {
    forSprite(sp, x, y, [&](int cx, int cy, uint8_t c) {
        // Letter-like accessories (Z) are not mirrored internally: keep the column order within the sprite.
        const int px = mirror ? (W - 1 - cx) : cx;
        if (px >= 0 && px < W && cy >= 0 && cy < H) pixels[cy * W + px] = c;
    });
}

// Detail 2 draws the redrawn patterns 1:1, the even finer details enlarge them (S / 2 canvas pixels per character); the
// odd details (1, 3, 5) enlarge the classic patterns by S.
#define LUXEL_SPRITE(classic, fine) \
    ((S % 2 == 0) ? Sprite{fine, static_cast<int>(sizeof(fine) / sizeof(fine[0])), S / 2} \
                  : Sprite{classic, static_cast<int>(sizeof(classic) / sizeof(classic[0])), S})

// Classic patterns (25x20 grid) and their finer redrawn versions for detail 2.
const char* const kZ1[] = {"wwww", "..w.", ".w..", "wwww"};
const char* const kZ2[] = {"wwwwwwww", "......ww", ".....ww.", "....ww..", "...ww...", "..ww....", ".ww.....", "wwwwwwww"};
const char* const kHeart1[] = {"r.r", "rrr", ".r."};
const char* const kHeart2[] = {"rr..rr", "rrrrrr", "rrrrrr", ".rrrr.", "..rr..", "......"};
const char* const kDrop1[] = {".b", "bb"};
const char* const kDrop2[] = {"...b", "..bb", ".bbb", "bbbb"};
const char* const kBubble1[] = {".w.", "w.w", ".w."};
const char* const kBubble2[] = {".wwww.", "w....w", "w....w", "w....w", "w....w", ".wwww."};
const char* const kSpark1[] = {".y.", "ywy", ".y."};
const char* const kSpark2[] = {"..yy..", "..yy..", "yywwyy", "yywwyy", "..yy..", "..yy.."};
const char* const kDots1[] = {"w.w.w"};
const char* const kDots2[] = {"ww..ww..ww", "ww..ww..ww"};
const char* const kPill1[] = {"rw"};
const char* const kPill2[] = {"rrww", "rrww"};
const char* const kHalo1[] = {".yyy.", "y...y", ".yyy."};
const char* const kHalo2[] = {"..yyyyyy..", ".yy....yy.", "yy......yy", "yy......yy", ".yy....yy.", "..yyyyyy.."};
const char* const kFoodFish1[] = {"b.bb.", ".bbkb", "b.bb."};
const char* const kFoodFish2[] = {"b...bbbb..", "bb.bbbbbb.", ".bbbbbbkbb", ".bbbbbbbbb", "bb.bbbbbb.", "b...bbbb.."};
const char* const kFoodBone1[] = {"w...w", "wwwww", "w...w"};
const char* const kFoodBone2[] = {".w......w.", "ww......ww", "wwwwwwwwww", "wwwwwwwwww", "ww......ww", ".w......w."};
const char* const kFoodCake1[] = {"..r..", "wwwww", "yyyyy"};
const char* const kFoodCake2[] = {"....rr....", "....rr....", "wwwwwwwwww", "yyyyyyyyyy", "wwwwwwwwww", ".yyyyyyyy."};
const char* const kFoodOwlFish1[] = {"y.yy.", ".yyky", "y.yy."};
const char* const kFoodOwlFish2[] = {"k...kkkk..", "kyk.kyyyyk", ".kyyyyykyk", ".kyyyyyyyk", "kyk.kyyyyk", "k...kkkk.."};
const char* const kBowl1[] = {"rrrrrr", ".rrrr."};
const char* const kBowl2[] = {"rrrrrrrrrrrr", "rrrrrrrrrrrr", ".rrrrrrrrrr.", "..rrrrrrrr.."};
const char* const kThought1[] = {".wwwwwww.", "w.......w", "w.......w", "w.......w", ".wwwwwww."};
const char* const kThought2[] = {"...wwwwwwwwwwww...", ".ww............ww.", "ww..............ww", "w................w", "w................w",
                                 "w................w", "w................w", "ww..............ww", ".ww............ww.", "...wwwwwwwwwwww..."};
const char* const kWing1[] = {"ww....", "wwww..", ".wwww.", "..wwww", "...ww."};
const char* const kWing2[] = {"ww..........", "wwww........", "wwwwww......", ".wwwwwww....", "..wwwwwww...",
                              "...wwwwwwww.", "....wwwwwww.", ".....wwwww..", "......www...", "............"};
const char* const kStinkA1[] = {"e.e.e", "e.e.e", ".e.e."};
const char* const kStinkB1[] = {".e.e.", "e.e.e", "e.e.e"};
const char* const kStinkA2[] = {"e..e..e.", "e..e..e.", ".e..e..e", ".e..e..e", "e..e..e.", "e..e..e."};
const char* const kStinkB2[] = {".e..e..e", ".e..e..e", "e..e..e.", "e..e..e.", ".e..e..e", ".e..e..e"};
const char* const kFly1[] = {"w.w", ".k."};
const char* const kFly2[] = {"w..w", "wkkw", ".kk."};

const Sprite kZ = LUXEL_SPRITE(kZ1, kZ2);
const Sprite kHeart = LUXEL_SPRITE(kHeart1, kHeart2);
const Sprite kDrop = LUXEL_SPRITE(kDrop1, kDrop2);
const Sprite kBubble = LUXEL_SPRITE(kBubble1, kBubble2);
const Sprite kSpark = LUXEL_SPRITE(kSpark1, kSpark2);
const Sprite kDots = LUXEL_SPRITE(kDots1, kDots2);
const Sprite kPill = LUXEL_SPRITE(kPill1, kPill2);
const Sprite kHalo = LUXEL_SPRITE(kHalo1, kHalo2);
const Sprite kFoodFish = LUXEL_SPRITE(kFoodFish1, kFoodFish2);
const Sprite kFoodBone = LUXEL_SPRITE(kFoodBone1, kFoodBone2);
const Sprite kFoodCake = LUXEL_SPRITE(kFoodCake1, kFoodCake2);
const Sprite kFoodOwlFish = LUXEL_SPRITE(kFoodOwlFish1, kFoodOwlFish2);
const Sprite kBowl = LUXEL_SPRITE(kBowl1, kBowl2);
const Sprite kThought = LUXEL_SPRITE(kThought1, kThought2);
const Sprite kWing = LUXEL_SPRITE(kWing1, kWing2);
const Sprite kStinkA = LUXEL_SPRITE(kStinkA1, kStinkA2);
const Sprite kStinkB = LUXEL_SPRITE(kStinkB1, kStinkB2);
const Sprite kFly = LUXEL_SPRITE(kFly1, kFly2);

const Sprite& foodSprite(Food f) {
    if (f == Food::OwlFish) return kFoodOwlFish;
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
        case PetState::Dirty:
            p.headDy = ph ? px : px / 2;
            p.lid = EyeLid::Half;
            p.lidSet = true;
            break;
        case PetState::Ghost:
            p.lift = ph ? 5 * px / 2 : 4 * px;
            p.headDy = px / 2;
            p.lid = EyeLid::Open;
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
    uint16_t pal[kPalCount];
    buildPalette(dna_, pal, eyeDark_);
    setPalette(pal);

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
    } else if (state_ == PetState::Dirty) {
        t = Rgb{110, 88, 52};
        k = 56;
    } else if (state_ == PetState::Ghost) {
        t = Rgb{206, 226, 255};
        k = 160;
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
    // Outline next to the secondary coat: the same very dark tone as the primary outline, derived from the secondary base.
    palette_[kPalOutlineSecondary] = mix565(palette_[kPalSecondaryBase], Rgb{19, 13, 32}, 192);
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
    return PetRect{static_cast<int16_t>((x - 7) * S), static_cast<int16_t>((y - 15) * S), static_cast<int16_t>(15 * S),
                   static_cast<int16_t>(16 * S)};
}

void Creature::renderEgg(PetCanvas& canvas) {
    const int ph = statePhase();
    const fx cx = posX_;  // logical units
    const fx cy = posY_ - 13 * kFxOne / 2;
    int angle = 0;
    if (state_ == PetState::Lying) angle = ph ? 12 : -12;
    if (state_ == PetState::Hatching && ph == 1) angle = 8;
    const bool open = state_ == PetState::Hatching && ph == 2;
    const int split = fxFloor(cy);  // break line (logical)

    const RasterTarget target{canvas.pixels, group_, W, H};
    raster::ellipseRot(W, H, cx * S, posY_ * S, 6 * kFxOne * S, kFxOne * S, 0,
                       [&](int x, int y, int, int) { raster::put(target, x, y, kPalGroundShadow, kNoGroup); });
    auto shell = [&](int x, int y, int nx, int ny) {
        int yy = y;
        if (open) {
            const int zig = ((x / S) & 1) * S;  // teeth of one logical pixel
            if (y < split * S + zig) yy = y - 3 * S;  // lid lifted off
        }
        const uint8_t c = (nx * 110 + ny * 228) / 256 > 120 ? kFxShellShadow : kFxShell;
        raster::put(target, x, yy, c, static_cast<uint8_t>(PartGroup::Body));
    };
    // Two ellipses: wide at the bottom, narrower at the top.
    raster::ellipseRot(W, H, cx * S, (cy + kFxOne) * S, 5 * kFxOne * S, 11 * kFxOne * S / 2, angle, shell);
    raster::ellipseRot(W, H, cx * S, (cy - kFxOne) * S, 4 * kFxOne * S, 11 * kFxOne * S / 2, angle, shell);

    // One logical pixel (S x S canvas pixels), only on the shell.
    auto dot = [&](int lx, int ly, uint8_t c) {
        for (int j = 0; j < S; ++j) {
            for (int i = 0; i < S; ++i) {
                const int x = lx * S + i, y = ly * S + j;
                if (x >= 0 && y >= 0 && x < W && y < H && group_[y * W + x] != kNoGroup) canvas.pixels[y * W + x] = c;
            }
        }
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
        for (int y = (split - 3) * S; y < (split + 1) * S; ++y) {
            for (int x = (ox - 4) * S; x < (ox + 5) * S; ++x) {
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
    forSprite(kWing, bx - 5, by - 2, [&](int cx, int cy, uint8_t) {
        const int x = mirror ? W - 1 - cx : cx;
        if (x < 0 || cy < 0 || x >= W || cy >= H || group_[cy * W + x] != kNoGroup) return;
        canvas.pixels[cy * W + x] = kFxWhite;
        group_[cy * W + x] = static_cast<uint8_t>(PartGroup::EarFar);
    });
}

void Creature::drawEffects(PetCanvas& canvas, const BoneWorld* world, fx ox, fx oy, bool mirror) {
    if (state_ == PetState::Normal) return;
    const int ph = statePhase();
    const Part& hp = anatomy_.parts[headPart(anatomy_)];
    fx wx, wy;
    Skeleton::toWorld(world[hp.bone], hp.p[0], hp.p[1], wx, wy);
    // Positions in logical pixels (the 25x20 grid); sprites and blocks scale them to the canvas.
    const int hx = fxFloor(ox + wx), hy = fxFloor(oy + wy);
    const int rx = fxFloor(hp.p[2] + kFxHalf), ry = fxFloor(hp.p[3] + kFxHalf);
    const bool bird = speciesDef(dna_.species).family == SkeletonFamily::Bird;
    const int mx = bird ? hx : hx + rx;  // mouth
    const int my = hy + ry / 2;
    const int top = hy - ry;
    uint8_t* out = canvas.pixels;
    auto put = [&](int x, int y, const Sprite& sp, int rows) {
        Sprite part = sp;  // `rows` = number of classic rows to show (the food sprite while eating)
        if (rows < part.n / (part.k == 1 ? S : 1)) part.n = rows * (part.k == 1 ? S : 1);
        sprite(out, mirror, x, y, part);
    };
    auto putAll = [&](int x, int y, const Sprite& sp) { sprite(out, mirror, x, y, sp); };
    // One logical pixel (S x S canvas pixels).
    auto pixel = [&](int lx, int ly, uint8_t c) {
        for (int j = 0; j < S; ++j) {
            for (int i = 0; i < S; ++i) {
                const int cx = lx * S + i, y = ly * S + j;
                const int x = mirror ? W - 1 - cx : cx;
                if (x >= 0 && y >= 0 && x < W && y < H) out[y * W + x] = c;
            }
        }
    };
    const int ground = fxFloor(posY_);

    switch (state_) {
        case PetState::Sleeping:
            // The letters rise up and to the left: a second one further right would leave the screen for young pets.
            putAll(pvMin(hx + 1, LW - 4), pvMax(top - 4 - ph, 0), kZ);
            if (ph) putAll(pvClamp(hx - 3, 0, LW - 8), pvMax(top - 9, 0), kZ);
            break;
        case PetState::Sick:
            putAll(hx - rx - 1, pvMax(top + ph, 0), kDrop);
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
            if (ph) putAll(pvMin(hx, LW - 5), pvMax(top - 2, 0), kDots);
            break;
        case PetState::Hungry: {
            const int bx = pvMin(hx + 1, LW - 9), by = pvMax(top - 6, 0);
            putAll(bx, by, kThought);
            putAll(bx + 2, by + 1, foodSprite(food_));
            pixel(bx + 1, by + 5 + ph, kFxWhite);
            break;
        }
        case PetState::Eating: {
            // A bird faces the front: its bowl stands beside it, or the belly would hide the food.
            const int bx = pvMin(bird ? hx + rx - 1 : mx - 1, LW - 6);
            putAll(bx, ground - 2, kBowl);
            // Second phase: a part has been eaten (the classic food has 3 rows, then 2).
            put(bx, ground - 5 + ph, foodSprite(food_), ph ? 2 : 3);
            break;
        }
        case PetState::Happy:
            putAll(pvMin(hx + 3, LW - 3), pvMax(top - 3 - ph, 0), kHeart);
            if (ph) putAll(pvMax(hx - rx - 3, 0), pvMax(top - 1, 0), kHeart);
            break;
        case PetState::TakingPill:
            if (ph == 0) putAll(pvMin(mx + 3, LW - 2), my - 1, kPill);
            if (ph == 1) putAll(pvMin(mx, LW - 2), my, kPill);
            if (ph == 2) putAll(pvMin(hx + 3, LW - 3), pvMax(top - 3, 0), kHeart);
            break;
        case PetState::Bathing: {
            // Tub across the bottom rows, soap bubbles.
            for (int y = ground - 4; y <= ground; ++y) {
                for (int x = 3; x < LW - 3; ++x) {
                    const bool rim = y == ground - 4;
                    if (y == ground && (x == 3 || x == LW - 4)) continue;
                    for (int j = 0; j < S; ++j) {
                        for (int i = 0; i < S; ++i) {
                            const int cx = x * S + i, cy = y * S + j;
                            if (cx >= 0 && cy >= 0 && cx < W && cy < H) out[cy * W + cx] = rim ? kFxWhite : kFxBlue;
                        }
                    }
                }
            }
            putAll(3, ground - 7 - ph, kBubble);
            putAll(LW - 7, ground - 9 + ph, kBubble);
            pixel(LW - 4, ground - 12 + ph, kFxWhite);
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
                putAll(1, 3 + ph, kSpark);
                putAll(LW - 5, 1 + ph, kSpark);
                putAll(LW - 4, ground - 5 - ph, kSpark);
                putAll(2, ground - 4, kSpark);
            }
            break;
        case PetState::Angel:
        case PetState::Ascending:
            putAll(hx - 2, pvMax(top - 3, 0), kHalo);
            break;
        case PetState::Dirty: {
            // Dirt spots on the body (only on creature pixels, never on eyes or nose), stink lines and two flies.
            const int bx = fxFloor(ox + anatomy_.bodyCx), by = fxFloor(oy + anatomy_.bodyCy);
            const int brx = pvMax(fxFloor(anatomy_.bodyRx), 3), bry = pvMax(fxFloor(anatomy_.bodyRy), 3);
            auto spot = [&](int lx, int ly, int lw) {
                for (int j = 0; j < S; ++j) {
                    for (int i = 0; i < S * lw; ++i) {
                        const int cx = lx * S + i, cy = ly * S + j;
                        const int x = mirror ? W - 1 - cx : cx;
                        if (x < 0 || cy < 0 || x >= W || cy >= H) continue;
                        const int k = cy * W + x;
                        const uint8_t g = group_[k];
                        if (g == kNoGroup || g >= static_cast<uint8_t>(PartGroup::Count) || g == static_cast<uint8_t>(PartGroup::Shadow)) continue;
                        if (out[k] == kPalEyeDark || out[k] == kPalEyeIris || out[k] == kPalEyeGlint || out[k] == kPalNose) continue;
                        out[k] = kFxBrown;
                    }
                }
            };
            spot(bx - brx / 2, by, 2);
            spot(bx + brx / 3, by - bry / 3, 1);
            spot(bx, by + bry / 2, 2);
            spot(bx - brx + 2, by + bry / 3, 1);
            putAll(pvMin(hx + 1, LW - 6), pvMax(top - 4, 0), ph ? kStinkB : kStinkA);
            putAll(pvMax(hx - rx - 2 + ph, 0), pvMax(top - 1 + ph, 0), kFly);
            putAll(pvMin(hx + rx + 1 - ph, LW - 4), pvMax(top + 1 - ph, 0), kFly);
            break;
        }
        case PetState::Ghost: {
            // No transparency in the palette buffer: the lower part of the body fades out by a checkerboard dither
            // that gets coarser towards the bottom (and shimmers with the phase).
            int y0 = H, y1 = -1;
            for (int y = 0; y < H; ++y) {
                for (int x = 0; x < W; ++x) {
                    const uint8_t c = out[y * W + x];
                    if (c == 0 || c == kPalGroundShadow || c >= kPalFx) continue;
                    if (y < y0) y0 = y;
                    y1 = y;
                }
            }
            const int span = y1 - y0 + 1;
            for (int y = y0; y1 >= 0 && y <= y1; ++y) {
                const int t = (y - y0) * 8 / span;  // 0..7 from top to bottom
                if (t < 4) continue;
                for (int x = 0; x < W; ++x) {
                    const int k = y * W + x;
                    const uint8_t c = out[k];
                    if (c == 0 || c == kPalGroundShadow || c >= kPalFx) continue;
                    const bool even = ((x + y + ph) & 1) == 0;
                    if (t >= 6 ? !(((x & 1) != 0) && ((y & 1) != 0)) : even) out[k] = 0;
                }
            }
            break;
        }
        default:
            break;
    }
}

}  // namespace luxel
