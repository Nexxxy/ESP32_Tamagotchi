// LUXEL - Creature: render pipeline (see LUXEL/Creature.h).

#include "LUXEL/Creature.h"

#include "LUXEL/Raster.h"
#include "LUXEL/Species.h"
#include "LUXEL/Stamps.h"

namespace luxel {

namespace {

constexpr uint8_t kNoGroup = 0xFF;
constexpr uint8_t kOutlineGroup = 0xFE;

// The creature is modelled in logical pixels (25x20, fixed point) and rasterized S times finer: all
// geometry (bones, parts, radii, poses) stays in logical units, only the coordinates and radii that go
// into the rasterizer are multiplied by S. W and H are the canvas size in (fine) canvas pixels.
constexpr int S = PetCanvas::kDetail;
constexpr int W = PetCanvas::kWidth;
constexpr int H = PetCanvas::kHeight;
constexpr int LW = PetCanvas::kLogicalWidth;

bool isCreatureGroup(uint8_t g) {
    return g < static_cast<uint8_t>(PartGroup::Count) && g != static_cast<uint8_t>(PartGroup::Shadow);
}

// Tone from the position within the part (nx, ny in Q8): light from the top left.
Tone toneFor(uint8_t flags, int nx, int ny) {
    if (flags & kPartNoShade) return Tone::Base;
    if (flags & kPartFar) return Tone::Shadow;
    Tone t;
    const int light = (-nx * 110 - ny * 228) / 256;
    if (ny > 150) {
        t = Tone::Shadow;
    } else if (light > 158) {
        t = Tone::Light;
    } else {
        t = Tone::Base;
    }
    if (flags & kPartDarker) {
        t = (t == Tone::Light) ? Tone::Base : Tone::Shadow;
    }
    return t;
}

bool isPrimaryTone(uint8_t c) {
    return c >= kPalPrimaryShadow && c <= kPalPrimaryLight;
}
bool isSecondaryTone(uint8_t c) {
    return c >= kPalSecondaryShadow && c <= kPalSecondaryLight;
}
bool isEyeIndex(uint8_t c) {
    return c == kPalEyeDark || c == kPalEyeIris || c == kPalEyeGlint;
}

// Mean brightness of the coat around the eye below which the eye variants for dark
// coats apply (below it the pupil no longer stands out enough).
constexpr int kDarkEyeGround = 100;

}  // namespace

Creature::Creature()
    : dna_(generateDNA(SpeciesId::Dog, 0)),
      posX_(kDefaultAnchorX),
      posY_(kDefaultAnchorY),
      groundOffset_(0),
      facing_(Facing::Right),
      eyeDark_(false),
      darkCoat_(0) {
    rebuild();
}

void Creature::generate(SpeciesId species, uint32_t seed) {
    dna_ = generateDNA(species, seed);
    rebuild();
}

void Creature::setDNA(const PetDNA& dna) {
    dna_ = dna;
    validateDNA(dna_);
    rebuild();
}

void Creature::equip(const Outfit& outfit) {
    outfit_ = outfit;
    validateOutfit(outfit_);
    buildOutfitParts(outfit_, anatomy_, outfitParts_);
    applyOutfitPalette(outfit_, palette_);
}

void Creature::setPalette(const uint16_t* src) {
    for (int i = 0; i < kPalCount; ++i) palette_[i] = src[i];
    applyOutfitPalette(outfit_, palette_);
    darkCoat_ = static_cast<uint8_t>((luminance565(palette_[kPalPrimaryBase]) < kDarkCoatLum ? 1u : 0u) |
                                     (luminance565(palette_[kPalSecondaryBase]) < kDarkCoatLum ? 2u : 0u));
}

void Creature::rebuild() {
    groundOffset_ = 0;  // new creature: treadmill restarts (locomotion starts at standstill)
    {
        // Life stage: proportions of the genes and overall size (the DNA itself is unchanged).
        PetDNA d = dna_;
        int size = 256;
        auto part = [](uint8_t v, int k) { return static_cast<uint8_t>(v * k / 256); };
        if (stage_ == LifeStage::Baby) {
            size = 176;
            d.headSize = 255;
            d.legLength = part(d.legLength, 70);
            d.bodyLength = part(d.bodyLength, 60);
            d.tailLength = part(d.tailLength, 90);
            d.earLength = part(d.earLength, 160);
        } else if (stage_ == LifeStage::Child) {
            size = 208;
            d.headSize = static_cast<uint8_t>(d.headSize + (255 - d.headSize) * 2 / 3);
            d.legLength = part(d.legLength, 140);
            d.bodyLength = part(d.bodyLength, 140);
        } else if (stage_ == LifeStage::Teen) {
            size = 236;
            d.bodyShape = part(d.bodyShape, 150);
        }
        buildAnatomy(d, anatomy_, size);
    }
    buildOutfitParts(outfit_, anatomy_, outfitParts_);
    pattern_ = makePatternContext(dna_, anatomy_);
    animator_.setup(dna_, anatomy_);
    uint16_t pal[kPalCount];
    buildPalette(dna_, pal, false);
    setPalette(pal);
    eyeDark_ = false;
    // Measurement image (once per DNA): too big for the stack at high detail, and the creatures are never rebuilt
    // from two threads, so one shared buffer is enough.
    static PetCanvas probe;
    if (measureDarkEyeGround(probe)) eyeDark_ = true;
    refreshPalette();
    applyAnimation();
}

// Renders the rest pose (facing right, default anchor, lid open) and measures the mean
// brightness of the creature pixels around the eye (8-neighborhood of the eye pixels).
bool Creature::measureDarkEyeGround(PetCanvas& probe) {
    const fx px = posX_, py = posY_;
    const Facing f = facing_;
    posX_ = kDefaultAnchorX;
    posY_ = kDefaultAnchorY;
    facing_ = Facing::Right;
    anatomy_.skeleton.resetPose();
    renderImpl(probe, true);
    posX_ = px;
    posY_ = py;
    facing_ = f;

    int sum = 0, n = 0;
    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            if (!isEyeIndex(probe.pixels[y * W + x])) continue;
            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    const uint8_t c = probe.at(x + dx, y + dy);
                    if (c == kPalTransparent || isEyeIndex(c) || c == kPalGroundShadow) continue;
                    sum += luminance565(palette_[c]);
                    ++n;
                }
            }
        }
    }
    return n > 0 && sum < kDarkEyeGround * n;
}

void Creature::setPosition(fx x, fx y) {
    posX_ = pvClamp<fx>(x, -fxFromInt(1000), fxFromInt(1000));
    posY_ = pvClamp<fx>(y, -fxFromInt(1000), fxFromInt(1000));
}

void Creature::setAnimation(AnimationId id, uint32_t fadeMs) {
    if (state_ != PetState::Normal) {
        state_ = PetState::Normal;
        refreshPalette();
    }
    animator_.setAnimation(id, fadeMs);
    applyAnimation();
}

int Creature::update(uint32_t dtMs) {
    const uint32_t before = animator_.travel();
    const int n = animator_.update(dtMs);
    if (state_ != PetState::Normal) {
        const uint32_t add = pvMin<uint32_t>(dtMs, 60000u);
        // Looping: keep the time within the cycle (no overflow).
        const StateDef& sd = stateDef(state_);
        stateMs_ += add;
        const uint32_t cycle = static_cast<uint32_t>(sd.phases) * sd.phaseMs;
        if (cycle != 0 && stateMs_ >= cycle) stateMs_ = sd.loop ? stateMs_ % cycle : cycle;
    }
    // Treadmill: distance in the facing direction (the difference is exact even across the overflow).
    const int32_t d = static_cast<int32_t>(animator_.travel() - before);
    groundOffset_ = static_cast<int32_t>(static_cast<uint32_t>(groundOffset_) + static_cast<uint32_t>(facing_ == Facing::Left ? -d : d));
    applyAnimation();
    return n;
}

void Creature::applyAnimation() {
    PoseDelta d;
    animator_.mix(d);
    applyPose(anatomy_.skeleton, d, speciesDef(dna_.species).family);
    animator_.applyLegs(anatomy_.skeleton);  // locomotion: set the legs after the torso
    if (state_ != PetState::Normal || stage_ == LifeStage::Senior) applyStatePose();
}

void Creature::render(PetCanvas& canvas) {
    renderImpl(canvas, false);
}

void Creature::renderImpl(PetCanvas& canvas, bool probe) {
    canvas.clear();
    for (int i = 0; i < PetCanvas::kPaletteSize; ++i) canvas.palette[i] = palette_[i];
    for (int i = 0; i < PetCanvas::kPixels; ++i) group_[i] = kNoGroup;
    if (!probe && stage_ == LifeStage::Egg) {
        renderEgg(canvas);
        measureBox();
        outlinePass(canvas);
        return;
    }
    const StatePose pose = probe ? StatePose{} : statePose();

    BoneWorld world[kMaxBones];
    BoneWorld rest[kMaxBones];
    anatomy_.skeleton.evaluate(world);
    anatomy_.skeleton.evaluateRest(rest);
    const EyeLid lid = probe ? EyeLid::Open : (pose.lidSet ? pose.lid : animator_.eyeLid());
    const OutfitItem& top = outfit_.at(OutfitSlot::Top);
    const bool dressed = !probe && top.type != static_cast<uint8_t>(TopItem::None);
    const bool sweater = top.type == static_cast<uint8_t>(TopItem::Sweater);
    const bool bird = speciesDef(dna_.species).family == SkeletonFamily::Bird;
    // Rear hem (quadruped) or neckline (bird) of the top, rest coordinates.
    const fx hemX = anatomy_.bodyCx - (anatomy_.bodyRx * (sweater ? 80 : 40) / 100) * (192 + top.size / 2) / 256;
    const fx collarY = anatomy_.headCy + anatomy_.headR * 70 / 100;
    // Whether the top covers the point of a part.
    auto covered = [&](PartId id, fx lx, fx ly) {
        if (bird) {
            if (id == PartId::Wing) return sweater && ly < anatomy_.bodyCy + kFxOne;
            return (id == PartId::Body || id == PartId::Chest) && ly > collarY;
        }
        if (id == PartId::LegFarFront || id == PartId::LegNearFront) {
            return sweater && ly < anatomy_.legTopY + kFxOne;
        }
        return (id == PartId::Body || id == PartId::Chest || id == PartId::Neck) && lx >= hemX;
    };
    const RasterTarget target{canvas.pixels, group_, W, H};
    // Mirroring is pixel-exact: rasterization always happens facing right around the
    // mirrored anchor (W - x), and the column is mirrored on write (W-1-x). This makes the
    // silhouette exactly mirror-symmetric; the light stays in world direction via -nx.
    const bool mirror = (facing_ == Facing::Left);
    const fx ox = mirror ? fxFromInt(LW) - posX_ : posX_;  // logical units
    fx oy = posY_;  // per part: lifted (state), the ground shadow is not

    // Creature system -> raster space (facing right), canvas pixels.
    auto toCanvas = [&](const Part& p, fx lx, fx ly, fx& cx, fx& cy) {
        fx wx, wy;
        Skeleton::toWorld(world[p.bone], lx, ly, wx, wy);
        cx = (ox + wx) * S;
        cy = (oy + wy) * S;
    };
    auto plot = [&](int x, int y, uint8_t c, uint8_t g) { raster::put(target, mirror ? (W - 1 - x) : x, y, c, g); };

    // Draw one part; paint != 0: accessory in this clothing color.
    auto draw = [&](const Part& p, uint8_t paint) {
        oy = (p.id == PartId::GroundShadow) ? posY_ : posY_ - pose.lift;
        // Lying down: no legs, only the paws.
        if (pose.lie && (p.id == PartId::LegFarBack || p.id == PartId::LegFarFront || p.id == PartId::LegNearBack || p.id == PartId::LegNearFront)) {
            return;
        }
        const uint8_t groupId = static_cast<uint8_t>(p.group);
        const BoneWorld& bw = world[p.bone];
        const BoneWorld& br = rest[p.bone];
        // Pattern in the bone's rest coordinates: pixel -> bone system (current pose) ->
        // creature system of the rest pose. This way the coat moves with the part and does not "swim".
        const bool moved = bw.x != br.x || bw.y != br.y || bw.angle != br.angle;
        const int relAngle = (br.angle - bw.angle) & 255;
        auto restCoords = [&](int x, int y, fx& lx, fx& ly) {
            lx = (static_cast<fx>(x) * kFxOne + kFxHalf) / S - ox;  // canvas pixel center -> logical units
            ly = (static_cast<fx>(y) * kFxOne + kFxHalf) / S - oy;
            if (!moved) return;
            fx rx, ry;
            rotateFx(lx - bw.x, ly - bw.y, relAngle, rx, ry);
            lx = br.x + rx;
            ly = br.y + ry;
        };

        // Tone of a coat pixel. On a dark coat the near ear is drawn entirely in the light tone instead
        // of one tone darker: this makes it stand out from the head as a shape (floppy and ram ears,
        // dark ears next to the eye), where a dark inner line would not be visible in the dark coat.
        const bool earNear = (p.id == PartId::EarNear);
        auto coatTone = [&](Coat coat, int nx, int ny) {
            const bool dark = coat != Coat::Accent && (darkCoat_ & (coat == Coat::Primary ? 1u : 2u)) != 0;
            if (earNear && dark) return coatIndex(coat, Tone::Light);
            return coatIndex(coat, toneFor(p.flags, nx, ny));
        };

        // Color of a covered pixel (material, pattern, tone).
        auto shade = [&](int x, int y, int nx, int ny) {
            if (mirror) nx = -nx;  // light in world direction (top left), not mirrored along
            uint8_t c;
            if (paint != 0) {
                const int s = (paint - kPalCloth) / 3;
                c = paint;
                if (paint < kPalClothTag && paint == kPalCloth + 3 * s) {
                    fx lx, ly;
                    restCoords(x, y, lx, ly);
                    c = clothIndex(static_cast<OutfitSlot>(s), outfit_.item[s].pattern, fxFloor(lx - anatomy_.headCx), fxFloor(ly - anatomy_.headCy),
                                   toneFor(p.flags, nx, ny) == Tone::Shadow);
                }
                plot(x, y, c, groupId);
                return;
            }
            if (dressed) {
                fx lx, ly;
                restCoords(x, y, lx, ly);
                if (covered(p.id, lx, ly)) {
                    const bool hem = bird ? ly <= collarY + kFxOne : lx < hemX + kFxOne;
                    c = hem ? static_cast<uint8_t>(kPalCloth + 2)
                            : clothIndex(OutfitSlot::Top, top.pattern, fxFloor(lx - anatomy_.bodyCx), fxFloor(ly - anatomy_.bodyCy),
                                         toneFor(p.flags, nx, ny) == Tone::Shadow);
                    plot(x, y, c, groupId);
                    return;
                }
            }
            switch (p.material) {
                case MaterialSlot::GroundShadow:
                    c = kPalGroundShadow;
                    break;
                case MaterialSlot::Secondary:
                    c = coatTone(Coat::Secondary, nx, ny);
                    break;
                case MaterialSlot::Muzzle:
                    c = coatTone(muzzleCoat(pattern_), nx, ny);
                    break;
                case MaterialSlot::Eye:
                    c = kPalEyeDark;
                    break;
                case MaterialSlot::Nose:
                    c = kPalNose;
                    break;
                case MaterialSlot::Tongue:
                    c = kPalAccent;
                    break;
                case MaterialSlot::Fur:
                default: {
                    // Pattern in the creature system (raster space is unmirrored): mirrors with the animal.
                    fx lx, ly;
                    restCoords(x, y, lx, ly);
                    c = coatTone(furCoat(pattern_, p.id, lx, ly), nx, ny);
                    break;
                }
            }
            plot(x, y, c, groupId);
        };

        switch (p.shape) {
            case ShapeType::Ellipse: {
                fx cx, cy;
                toCanvas(p, p.p[0], p.p[1], cx, cy);
                raster::ellipseRot(W, H, cx, cy, (p.p[2] + bw.grow) * S, (p.p[3] + bw.grow) * S, bw.angle, shade);
                break;
            }
            case ShapeType::Capsule: {
                fx x0, y0, x1, y1;
                capsuleEnds(p, world, x0, y0, x1, y1);
                raster::capsule(W, H, (ox + x0) * S, (oy + y0) * S, (ox + x1) * S, (oy + y1) * S, (p.p[4] + bw.grow) * S,
                                (p.p[5] + bw.grow) * S, shade);
                break;
            }
            case ShapeType::Polygon: {
                fx xy[8];
                const int n = pvClamp<int>(p.aux, 0, 4);
                for (int v = 0; v < n; ++v) toCanvas(p, p.p[2 * v], p.p[2 * v + 1], xy[2 * v], xy[2 * v + 1]);
                raster::polygon(W, H, xy, n, shade);
                break;
            }
            case ShapeType::Stamp: {
                fx ax, ay;
                toCanvas(p, p.p[0], p.p[1], ax, ay);
                const int px = fxFloor(ax);
                const int py = fxFloor(ay);
                if (paint != 0) {
                    if (p.id == PartId::Eye) {
                        drawGlasses(canvas, world, ox, oy, mirror, paint);
                    } else {
                        // A single logical pixel of the accessory: an S x S block of canvas pixels.
                        const int bx = fxFloor(ax / S) * S, by = fxFloor(ay / S) * S;
                        for (int j = 0; j < S; ++j) {
                            for (int i = 0; i < S; ++i) plot(bx + i, by + j, paint, groupId);
                        }
                    }
                    break;
                }
                const bool isEye = (p.id == PartId::Eye);
                // Eyes on a dark ground: variant for dark coats (Stamps.h).
                const StampDef& s0 = stampDef(static_cast<StampId>(p.aux));
                const StampDef& s = (isEye && eyeDark_) ? stampDef(s0.dark) : s0;
                // Inner ear: only on pixels that already belong to the near ear (never beside it).
                const bool clipToGroup = (p.id == PartId::InnerEar);
                // Blink: half = top row is lid (coat), closed = lid above and a lid line in the
                // bottom row across the full eye width: inner line of the coat color, on a
                // dark ground its light tone (otherwise the closed eye would vanish).
                const bool eye = isEye && lid != EyeLid::Open;
                for (int j = 0; j < s.h; ++j) {
                    for (int i = 0; i < s.w; ++i) {
                        const uint8_t code = s.code[j * s.w + i];
                        if (eye) {
                            bool column = false;
                            for (int jj = 0; jj < s.h; ++jj) column = column || s.code[jj * s.w + i] != kStampNone;
                            // The lid works on rows of S canvas pixels (one logical row).
                            const bool bottom = (j >= s.h - S);
                            const bool lidPx = (lid == EyeLid::Closed) ? (!bottom && code != kStampNone) : (j < S && s.h > S && code != kStampNone);
                            const bool linePx = (lid == EyeLid::Closed) && bottom && column;
                            if (lidPx || linePx) {
                                const int x = px + i - s.ox;
                                const int y = py + j - s.oy;
                                fx lx, ly;
                                restCoords(x, y, lx, ly);
                                const Coat coat = furCoat(pattern_, PartId::Head, lx, ly);
                                uint8_t c;
                                if (lidPx) {
                                    c = coatIndex(coat, Tone::Base);
                                } else if (eyeDark_) {
                                    c = coatIndex(coat, Tone::Light);
                                } else {
                                    c = (coat == Coat::Primary) ? kPalInnerLinePrimary : kPalInnerLineSecondary;
                                }
                                plot(x, y, c, groupId);
                                continue;
                            }
                        }
                        if (code == kStampNone) continue;
                        uint8_t c = kPalEyeDark;
                        switch (code) {
                            case kStampIris:
                                c = kPalEyeIris;
                                break;
                            case kStampGlint:
                                c = kPalEyeGlint;
                                break;
                            case kStampNose:
                                c = kPalNose;
                                break;
                            case kStampTongue:
                                c = kPalAccent;
                                break;
                            case kStampDark:
                            default:
                                c = kPalEyeDark;
                                break;
                        }
                        const int x = px + i - s.ox;
                        const int y = py + j - s.oy;
                        if (clipToGroup) {
                            const int wx = mirror ? (W - 1 - x) : x;
                            if (wx < 0 || y < 0 || wx >= W || y >= H || group_[y * W + wx] != groupId) continue;
                        }
                        plot(x, y, c, groupId);
                    }
                }
                break;
            }
        }
    };

    // Anatomy and accessories interleaved by layer (both are sorted; on a tie the anatomy
    // goes first).
    const int extra = probe ? 0 : outfitParts_.count;
    int e = 0;
    for (int k = 0; k < anatomy_.count; ++k) {
        const Part& p = anatomy_.parts[anatomy_.order[k]];
        while (e < extra && outfitParts_.parts[e].layer < p.layer) {
            draw(outfitParts_.parts[e], outfitParts_.paint[e]);
            ++e;
        }
        draw(p, 0);
    }
    for (; e < extra; ++e) draw(outfitParts_.parts[e], outfitParts_.paint[e]);

    // Inner contours: pixels adjacent to a group further in front get the inner line of
    // their coat color (the front shape keeps its full size).
    static const int kDx[4] = {1, -1, 0, 0};
    static const int kDy[4] = {0, 0, 1, -1};
    measureBox();
    for (int y = box_[1]; y <= box_[3]; ++y) {
        for (int x = box_[0]; x <= box_[2]; ++x) {
            const int i = y * W + x;
            const uint8_t g = group_[i];
            if (!isCreatureGroup(g)) continue;
            const uint8_t c = canvas.pixels[i];
            // Dark legs (accent) are separated by the outline itself: far legs behind the
            // near ones get the outer outline as their inner line.
            const bool accent = pattern_.darkLegs && c == kPalAccent;
            const bool cloth = c >= kPalCloth && c < kPalClothTag;
            if (!isPrimaryTone(c) && !isSecondaryTone(c) && !accent && !cloth) continue;
            for (int d = 0; d < 4; ++d) {
                const int nx = x + kDx[d];
                const int ny = y + kDy[d];
                if (nx < 0 || ny < 0 || nx >= W || ny >= H) continue;
                const uint8_t g2 = group_[ny * W + nx];
                if (isCreatureGroup(g2) && g2 > g) {
                    if (cloth) {
                        canvas.pixels[i] = static_cast<uint8_t>(kPalCloth + (c - kPalCloth) / 3 * 3 + 1);
                    } else {
                        canvas.pixels[i] = accent ? kPalOutline : (isPrimaryTone(c) ? kPalInnerLinePrimary : kPalInnerLineSecondary);
                    }
                    break;
                }
            }
        }
    }

    oy = posY_ - pose.lift;
    if (!probe) drawBehind(canvas, ox, oy, mirror);
    measureBox();
    outlinePass(canvas);
#ifndef LUXEL_NO_LIGHTING_PASS  // switch for comparisons and tests: without the pass the picture is the one of the flat tones
    if (!probe) lightingPass(canvas);
#endif
    if (!probe) drawEffects(canvas, world, ox, oy, mirror);
}

// Rectangle around the pixels the parts have drawn (one pixel more on every side, for the outline): the passes that look at
// neighbours only visit this box, at high detail most of the canvas is empty.
void Creature::measureBox() {
    int x0 = W, y0 = H, x1 = -1, y1 = -1;
    for (int y = 0; y < H; ++y) {
        const uint8_t* row = group_ + y * W;
        int a = 0;
        while (a < W && row[a] == kNoGroup) ++a;
        if (a == W) continue;
        int b = W - 1;
        while (row[b] == kNoGroup) --b;
        if (y0 == H) y0 = y;
        y1 = y;
        x0 = pvMin(x0, a);
        x1 = pvMax(x1, b);
    }
    box_[0] = static_cast<int16_t>(pvMax(x0 - 1, 0));
    box_[1] = static_cast<int16_t>(pvMax(y0 - 1, 0));
    box_[2] = static_cast<int16_t>(x1 < 0 ? -1 : pvMin(x1 + 1, W - 1));
    box_[3] = static_cast<int16_t>(y1 < 0 ? -1 : pvMin(y1 + 1, H - 1));
}

// Tone of a coat pixel moved by d steps (shadow 0, base 1, light 2) within its coat; other pixels are returned unchanged.
static uint8_t shiftTone(uint8_t c, int d) {
    if (!isPrimaryTone(c) && !isSecondaryTone(c)) return c;
    const uint8_t base = isPrimaryTone(c) ? kPalPrimaryShadow : kPalSecondaryShadow;
    int t = c - base + d;
    t = t < 0 ? 0 : (t > 2 ? 2 : t);
    return static_cast<uint8_t>(base + t);
}

// What the flat tones of the parts do not give: the outline takes the colour of the coat it borders (dark secondary next to the
// secondary coat), the silhouette edges that face the light (top and left) get a rim of the light tone, and where a part in front
// overlaps another the covered one is shaded on the far side of the contact line (the light comes from the top left). Only coat
// pixels change, never eyes, nose, clothing or the ground shadow. The decisions use the group buffer, not the changing pixels.
void Creature::lightingPass(PetCanvas& canvas) {
    static const int kDx[4] = {-1, 0, 1, 0};
    static const int kDy[4] = {0, -1, 0, 1};
    auto groupAt = [&](int x, int y) -> uint8_t { return (x < 0 || y < 0 || x >= W || y >= H) ? kNoGroup : group_[y * W + x]; };
    for (int y = box_[1]; y <= box_[3]; ++y) {
        for (int x = box_[0]; x <= box_[2]; ++x) {
            const int i = y * W + x;
            const uint8_t g = group_[i];
            uint8_t c = canvas.pixels[i];
            if (g == kOutlineGroup) {
                int sec = 0, other = 0;
                for (int d = 0; d < 4; ++d) {
                    if (!isCreatureGroup(groupAt(x + kDx[d], y + kDy[d]))) continue;
                    const uint8_t n = canvas.pixels[(y + kDy[d]) * W + x + kDx[d]];
                    (isSecondaryTone(n) || n == kPalInnerLineSecondary ? sec : other)++;
                }
                if (sec > other) canvas.pixels[i] = kPalOutlineSecondary;
                continue;
            }
            if (!isCreatureGroup(g) || (!isPrimaryTone(c) && !isSecondaryTone(c))) continue;
            const bool light = (c == kPalPrimaryLight || c == kPalSecondaryLight);
            const bool shadow = (c == kPalPrimaryShadow || c == kPalSecondaryShadow);
            // Rim light on the edges that face the light.
            if (S >= 2 && !shadow && !light && (groupAt(x, y - 1) == kOutlineGroup || groupAt(x - 1, y) == kOutlineGroup)) {
                canvas.pixels[i] = shiftTone(c, 1);
                continue;
            }
            // Contact shadow: the contour line of a front part lies just up or left of this pixel.
            if (S >= 2 && !shadow) {
                const uint8_t up = canvas.pixels[(y > 0 ? y - 1 : y) * W + x], left = canvas.pixels[y * W + (x > 0 ? x - 1 : x)];
                const bool contour = up == kPalInnerLinePrimary || up == kPalInnerLineSecondary || left == kPalInnerLinePrimary ||
                                     left == kPalInnerLineSecondary;
                if (contour && up != c && left != c) canvas.pixels[i] = shiftTone(c, -1);
            }
        }
    }
}

void Creature::outlinePass(PetCanvas& canvas) {
    static const int kDx[4] = {1, -1, 0, 0};
    static const int kDy[4] = {0, 0, 1, -1};
    // Outer outline: 1 px around the silhouette (4-neighborhood), also over the
    // ground shadow. The group kOutlineGroup prevents the outline from growing further.
    for (int y = box_[1]; y <= box_[3]; ++y) {
        for (int x = box_[0]; x <= box_[2]; ++x) {
            const int i = y * W + x;
            if (isCreatureGroup(group_[i]) || group_[i] == kOutlineGroup) continue;
            for (int d = 0; d < 4; ++d) {
                const int nx = x + kDx[d];
                const int ny = y + kDy[d];
                if (nx < 0 || ny < 0 || nx >= W || ny >= H) continue;
                if (isCreatureGroup(group_[ny * W + nx])) {
                    canvas.pixels[i] = kPalOutline;
                    group_[i] = kOutlineGroup;
                    break;
                }
            }
        }
    }
}

// Frame around the eyes: sides and bottom edge, a bridge between two eyes, and for a single
// eye a temple arm to the back. Only on creature pixels, never on eyes or nose.
void Creature::drawGlasses(PetCanvas& canvas, const BoneWorld* world, fx ox, fx oy, bool mirror, uint8_t paint) {
    auto plot = [&](int x, int y) {
        const int wx = mirror ? (W - 1 - x) : x;
        if (wx < 0 || y < 0 || wx >= W || y >= H) return;
        const int i = y * W + wx;
        const uint8_t c = canvas.pixels[i];
        if (!isCreatureGroup(group_[i]) || isEyeIndex(c) || c == kPalNose) return;
        canvas.pixels[i] = paint;
        group_[i] = static_cast<uint8_t>(PartGroup::EarNear);
    };
    int eyes = 0, firstRight = 0, lastLeft = 0, row = 0;
    for (int k = 0; k < anatomy_.count; ++k) {
        const Part& p = anatomy_.parts[k];
        if (p.id != PartId::Eye || p.shape != ShapeType::Stamp) continue;
        const StampDef& s0 = stampDef(static_cast<StampId>(p.aux));
        const StampDef& s = eyeDark_ ? stampDef(s0.dark) : s0;
        fx wx, wy;
        Skeleton::toWorld(world[p.bone], p.p[0], p.p[1], wx, wy);
        const int x0 = fxFloor((ox + wx) * S) - s.ox, y0 = fxFloor((oy + wy) * S) - s.oy;
        const int x1 = x0 + s.w - 1, y1 = y0 + s.h - 1;
        for (int y = y0; y <= y1; ++y) {
            plot(x0 - 1, y);
            plot(x1 + 1, y);
        }
        for (int x = x0; x <= x1; ++x) plot(x, y1 + 1);
        if (eyes == 0) {
            firstRight = x1;
            lastLeft = x0;
            row = y0;
        } else if (x0 > firstRight) {
            for (int x = firstRight + 2; x < x0 - 1; ++x) plot(x, row);
        } else {
            for (int x = x1 + 2; x < lastLeft - 1; ++x) plot(x, row);
        }
        ++eyes;
    }
    if (eyes == 1) {
        plot(lastLeft - 2, row);
        plot(lastLeft - 3, row);
    }
}

PetRect Creature::getBounds() const {
    if (stage_ == LifeStage::Egg) return eggBounds();
    // Envelope over all idle poses (includes the rest envelope) so that the rectangle size
    // stays constant during the animation.
    FxBox b = unionBox(unionBox(anatomy_.bounds, animator_.envelope()), animator_.locoEnvelope());
    if (outfitParts_.count > 0) {
        // Accessories: extend by their overhang beyond the rest envelope.
        BoneWorld rest[kMaxBones];
        anatomy_.skeleton.evaluateRest(rest);
        FxBox o = anatomy_.bounds;
        for (int i = 0; i < outfitParts_.count; ++i) {
            const Part& p = outfitParts_.parts[i];
            if (p.shape == ShapeType::Stamp && p.id == PartId::Eye) continue;  // frame: only on the creature
            o = unionBox(o, partBounds(p, rest));
        }
        b.x0 -= anatomy_.bounds.x0 - o.x0;
        b.y0 -= anatomy_.bounds.y0 - o.y0;
        b.x1 += o.x1 - anatomy_.bounds.x1;
        b.y1 += o.y1 - anatomy_.bounds.y1;
    }
    // Like render(): compute in raster space facing right, swap the columns when mirrored.
    const bool mirror = (facing_ == Facing::Left);
    const fx ox = mirror ? fxFromInt(LW) - posX_ : posX_;
    // Canvas pixels whose center lies in the envelope, plus 1 px outline.
    int px0 = fxCeil((ox + b.x0) * S - kFxHalf) - 1;
    int px1 = fxFloor((ox + b.x1) * S - kFxHalf) + 1;
    if (mirror) {
        const int t = px0;
        px0 = W - 1 - px1;
        px1 = W - 1 - t;
    }
    int py0 = fxCeil((posY_ + b.y0) * S - kFxHalf) - 1;
    int py1 = fxFloor((posY_ + b.y1) * S - kFxHalf) + 1;
    px0 = pvMax(px0, 0);
    py0 = pvMax(py0, 0);
    px1 = pvMin(px1, W - 1);
    py1 = pvMin(py1, H - 1);
    if (px1 < px0 || py1 < py0) return PetRect{0, 0, 0, 0};
    return PetRect{static_cast<int16_t>(px0), static_cast<int16_t>(py0), static_cast<int16_t>(px1 - px0 + 1), static_cast<int16_t>(py1 - py0 + 1)};
}

uint32_t canvasHash(const PetCanvas& canvas) {
    uint32_t h = 2166136261u;
    for (int i = 0; i < PetCanvas::kPixels; ++i) {
        h ^= canvas.pixels[i];
        h *= 16777619u;
    }
    for (int i = 0; i < PetCanvas::kPaletteSize; ++i) {
        if (i >= kPalCount && canvas.palette[i] == 0) continue;  // without clothing as before
        h ^= static_cast<uint8_t>(canvas.palette[i] & 0xFF);
        h *= 16777619u;
        h ^= static_cast<uint8_t>(canvas.palette[i] >> 8);
        h *= 16777619u;
    }
    return h;
}

}  // namespace luxel
