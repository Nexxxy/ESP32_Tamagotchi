// LUXEL - anatomy of the quadruped family (see LUXEL/Anatomy.h).
//
// Blueprint: torso as a tapered capsule (hip narrower, chest deeper), neck capsule,
// round head with a snout ellipse, ears (capsule or polygon), two-part tail
// (capsules), four legs (capsules with paw ellipses). Far legs stand inside next to the
// near ones and lie behind the torso; the far ear is offset forward and lies behind
// the head (slight three-quarter view). All dimensions come from the genes via the
// proportions of the species, all placement factors (hip, head, neck, snout, eye, ears,
// legs, paws, reserves when fitting) from its shape factors (QuadrupedShape): dog,
// cat, rabbit and fox use the same code, just different numbers. Shape variants (ear,
// tail, eye shapes) are cases of the blueprint that each species can choose via its masks.
// The small anatomy variation (snout length, ear/tail tilt)
// draws its randomness from the derived seed SeedSalt::Anatomy, never from pattern or
// colour genes.
//
// Fitting: after building, the creature is centred horizontally; if it protrudes (with the
// reserves of the species for animation) beyond the limits, it is rebuilt with a smaller
// overall scale (proportions are kept).
// After that the legs stand on pixel edges (legs of equal width, exactly mirrorable).

#include "LUXEL/Anatomy.h"

#include "LUXEL/PetCanvas.h"
#include "LUXEL/Prng.h"
#include "LUXEL/Species.h"
#include "LUXEL/Stamps.h"

namespace luxel {

namespace {

constexpr fx kPx = kFxOne;

// v * percent / 100 (percent as a template argument: integer at compile time).
template <int Percent>
constexpr fx pc(fx v) {
    return fxScale(v, Percent * 256 / 100);
}

fx geneFx(const int16_t r[2], uint8_t g) {
    return fxLerp(r[0], r[1], g);
}

int boneIndex(QuadBone b) {
    return static_cast<int>(b);
}

class Builder {
public:
    explicit Builder(Anatomy& a) : a_(a) {}

    void bone(QuadBone b, QuadBone parent, fx x, fx y, int angle = 0) {
        const int parentIdx = (b == QuadBone::Root) ? -1 : boneIndex(parent);
        a_.skeleton.addBone(parentIdx, x, y, angle);
    }

    int add(PartId id, QuadBone bone, int attach, ShapeType shape, MaterialSlot m, PartGroup g, int layer, uint8_t flags) {
        if (a_.count >= kMaxParts) return -1;
        const int i = a_.count++;
        Part& p = a_.parts[i];
        p.id = id;
        p.bone = static_cast<uint8_t>(boneIndex(bone));
        p.attach = static_cast<int8_t>(attach);
        p.shape = shape;
        p.material = m;
        p.group = g;
        p.layer = static_cast<int8_t>(layer);
        p.flags = flags;
        p.aux = 0;
        for (int k = 0; k < 8; ++k) p.p[k] = 0;
        return i;
    }

    static int16_t q(fx v) { return static_cast<int16_t>(pvClamp<fx>(v, -32767, 32767)); }

    int ellipse(PartId id, QuadBone bone, int attach, MaterialSlot m, PartGroup g, int layer, uint8_t flags, fx cx, fx cy, fx rx, fx ry) {
        const int i = add(id, bone, attach, ShapeType::Ellipse, m, g, layer, flags);
        if (i < 0) return i;
        Part& p = a_.parts[i];
        p.p[0] = q(cx);
        p.p[1] = q(cy);
        p.p[2] = q(rx);
        p.p[3] = q(ry);
        return i;
    }

    int capsule(PartId id, QuadBone bone, int attach, MaterialSlot m, PartGroup g, int layer, uint8_t flags, fx x0, fx y0, fx x1, fx y1, fx r0,
                fx r1) {
        const int i = add(id, bone, attach, ShapeType::Capsule, m, g, layer, flags);
        if (i < 0) return i;
        Part& p = a_.parts[i];
        p.p[0] = q(x0);
        p.p[1] = q(y0);
        p.p[2] = q(x1);
        p.p[3] = q(y1);
        p.p[4] = q(r0);
        p.p[5] = q(r1);
        return i;
    }

    int polygon(PartId id, QuadBone bone, int attach, MaterialSlot m, PartGroup g, int layer, uint8_t flags, int n, const fx* xy) {
        const int i = add(id, bone, attach, ShapeType::Polygon, m, g, layer, flags);
        if (i < 0) return i;
        Part& p = a_.parts[i];
        p.aux = static_cast<uint8_t>(n);
        for (int k = 0; k < 2 * n && k < 8; ++k) p.p[k] = q(xy[k]);
        return i;
    }

    int stamp(PartId id, QuadBone bone, int attach, MaterialSlot m, PartGroup g, int layer, StampId s, fx x, fx y) {
        const int i = add(id, bone, attach, ShapeType::Stamp, m, g, layer, kPartNoShade);
        if (i < 0) return i;
        Part& p = a_.parts[i];
        p.aux = static_cast<uint8_t>(s);
        p.p[0] = q(x);
        p.p[1] = q(y);
        return i;
    }

private:
    Anatomy& a_;
};

// Builds the creature with overall scale scale256 (256 = 1.0) without fitting.
void buildQuadruped(const PetDNA& d, int scale256, Anatomy& a) {
    const SpeciesDef& sp = speciesDef(d.species);
    const QuadrupedProportions& qp = sp.quad;
    a.skeleton.clear();
    a.count = 0;
    a.scale256 = static_cast<int16_t>(scale256);

    // Own randomness of the anatomy; fixed draw order, independent of pattern/colour.
    Pcg32 rng(deriveSeed(d.seed, SeedSalt::Anatomy));
    const uint8_t snoutVar = static_cast<uint8_t>(rng.below(256));
    const int earTilt = rng.range(-3, 3);   // tenth-pixel steps of the ear tip
    const int tailBend = rng.range(-3, 3);  // tenth-pixel steps of the tail tip

    auto S = [scale256](fx v) { return fxScale(v, scale256); };

    const EarShape earShape = static_cast<uint8_t>(d.earShape) < static_cast<uint8_t>(EarShape::Count) ? d.earShape : EarShape::Floppy;
    const TailShape tailShape = static_cast<uint8_t>(d.tailShape) < static_cast<uint8_t>(TailShape::Count) ? d.tailShape : TailShape::Up;
    const SnoutShape snoutShape = static_cast<uint8_t>(d.snoutShape) < static_cast<uint8_t>(SnoutShape::Count) ? d.snoutShape : SnoutShape::Medium;
    const EyeShape eyeShape = static_cast<uint8_t>(d.eyeShape) < static_cast<uint8_t>(EyeShape::Count) ? d.eyeShape : EyeShape::Round;

    const QuadrupedShape& qs = qp.shape;
    auto F = [](fx v, int k256) { return fxScale(v, k256); };  // shape factor of the species

    const int round256 = fxLerp(qp.slimToRound[0], qp.slimToRound[1], d.bodyShape);
    const fx bodyRx = S(geneFx(qp.bodyRx, d.bodyLength));
    const fx bodyRy = S(fxScale(geneFx(qp.bodyRy, d.bodySize), round256));
    // Small animals (small bodySize) get a relatively larger head (smallHead).
    const fx headR = S(fxScale(geneFx(qp.headR, d.headSize), 256 + qp.smallHead * (255 - static_cast<int>(d.bodySize)) / 255));
    const fx legLen = S(fxScale(geneFx(qp.legLen, d.legLength), 256 + qp.smallLegs * (255 - static_cast<int>(d.bodySize)) / 255));
    const fx legR = S(geneFx(qp.legR, d.bodySize));
    const fx earLen = S(geneFx(qp.earLen[static_cast<int>(earShape)], d.earLength));
    const fx tailLen = S(geneFx(qp.tailLen, d.tailLength));
    const fx tailR0 = S(qp.tailR[0]);
    const fx tailR1 = S(qp.tailR[1]);
    const fx snoutRx = S(geneFx(qp.snoutRx[static_cast<int>(snoutShape)], snoutVar));
    const fx snoutRy = S(geneFx(qp.snoutRy, d.headSize));
    const fx px = S(kPx);  // one (scaled) pixel
    // Head posture from the personality: +-0.6 px (proud upwards, shy downwards).
    const fx headLift = S(static_cast<fx>((static_cast<int>(d.personality) - 128) * T(6) / 128));

    // ---- Torso dimensions -------------------------------------------------------------
    // Tapered capsule: hip at the back (narrower), chest at the front (full, somewhat deeper).
    // All placement factors come from the species (QuadrupedShape; dog: hip 84 %, chest
    // 12 % deeper, head 34 % chestR + 30 % headR forward and 80 % bodyRy + 62 % headR above the
    // chest, etc.).
    const fx hipR = F(bodyRy, qs.hipR);
    const fx chestR = bodyRy;
    const fx hipX = -bodyRx + hipR;
    const fx chestX = bodyRx - chestR;
    const fx chestDrop = F(bodyRy, qs.chestDrop);
    const fx headX = F(chestR, qs.headXChest) + F(headR, qs.headXHead);
    const fx headY = -(F(bodyRy, qs.headYBody) + F(headR, qs.headYHead)) - headLift;
    // World y of the torso axis (hip). If the hip is larger than the torso (rabbit), it raises
    // the torso so that legLen stays visible below the hip (dog: no surcharge).
    const fx bodyY = -(legLen + bodyRy + pvMax<fx>(0, hipR - bodyRy));

    // ---- Skeleton (parent-first, order = QuadBone) -------------------------------------
    Builder b(a);
    b.bone(QuadBone::Root, QuadBone::Root, 0, 0);
    b.bone(QuadBone::Body, QuadBone::Root, 0, bodyY);
    b.bone(QuadBone::Chest, QuadBone::Body, chestX, chestDrop);
    b.bone(QuadBone::Head, QuadBone::Chest, headX, headY);
    b.bone(QuadBone::Snout, QuadBone::Head, F(headR, qs.snoutX), F(headR, qs.snoutY));

    fx earX, earY, farDx;
    switch (earShape) {
        case EarShape::Long:
            // Spoon ear: high up on the back of the head, the ears stand close behind each other.
            earX = -pc<22>(headR);
            earY = -pc<74>(headR);
            farDx = pc<40>(headR);
            break;
        case EarShape::Erect:
            earX = -pc<34>(headR);
            earY = -pc<66>(headR);
            farDx = pc<52>(headR);
            break;
        case EarShape::Button:
            earX = -pc<26>(headR);
            earY = -pc<72>(headR);
            farDx = pc<48>(headR);
            break;
        case EarShape::Floppy:
        default:
            earX = -pc<30>(headR);
            earY = -pc<64>(headR);
            farDx = pc<46>(headR);
            break;
    }
    earX += F(headR, qs.earShiftX);
    earY += F(headR, qs.earShiftY);
    // Far ear: offset forward and slightly upward (three-quarter view).
    b.bone(QuadBone::EarFar, QuadBone::Head, earX + farDx, earY - pc<6>(headR));
    b.bone(QuadBone::EarNear, QuadBone::Head, earX, earY);

    // Tail: base at the back top of the torso, middle and tip per shape.
    fx midX, midY, tipX, tipY;
    switch (tailShape) {
        case TailShape::Curled:
            midX = -pc<26>(tailLen);
            midY = -pc<88>(tailLen);
            tipX = pc<30>(tailLen);
            tipY = -pc<104>(tailLen);
            break;
        case TailShape::Down:
            midX = -pc<44>(tailLen);
            midY = pc<24>(tailLen);
            tipX = -pc<60>(tailLen);
            tipY = pc<70>(tailLen);
            break;
        case TailShape::Stub:
            midX = -pc<34>(tailLen);
            midY = -pc<30>(tailLen);
            tipX = midX;
            tipY = midY;
            break;
        case TailShape::Sweep:
            // J shape: first backward and down, then up towards the tip.
            midX = -pc<52>(tailLen);
            midY = pc<20>(tailLen);
            tipX = -pc<78>(tailLen);
            tipY = -pc<36>(tailLen);
            break;
        case TailShape::Low:
            // Carried flat backward, sloping slightly downward.
            midX = -pc<50>(tailLen);
            midY = pc<14>(tailLen);
            tipX = -pc<96>(tailLen);
            tipY = pc<34>(tailLen);
            break;
        case TailShape::Up:
        default:
            midX = -pc<40>(tailLen);
            midY = -pc<46>(tailLen);
            tipX = -pc<50>(tailLen);
            tipY = -pc<96>(tailLen);
            break;
    }
    tipX += S(static_cast<fx>(tailBend * T(1)));
    {
        // Long, low-carried tails (brush) end at the ground at most: middle and
        // tip are raised if their lower edge would be below the allowed
        // limit (valid dogs never reach it; they stay unchanged).
        const fx baseY = bodyY - pc<50>(hipR);  // world y of the tail base
        const fx floorY = qs.tailFloor;         // dog: 1/8 px (the validation limit)
        const fx rMid = (tailShape == TailShape::Stub) ? tailR0 : (tailR0 + tailR1) / 2;
        if (baseY + midY + rMid > floorY) midY = floorY - rMid - baseY;
        if (baseY + tipY + tailR1 > floorY) tipY = floorY - tailR1 - baseY;
    }
    b.bone(QuadBone::TailBase, QuadBone::Body, hipX - pc<70>(hipR), -pc<50>(hipR));
    b.bone(QuadBone::TailMid, QuadBone::TailBase, midX, midY);

    // Legs: base in the torso, paw on the ground (creature system y = 0). Far legs stand
    // inside next to the near ones (distance limited so that short dogs do not stick together).
    const fx backX = hipX + pc<10>(hipR);
    const fx frontX = chestX + pc<8>(chestR);
    const fx backTop = pc<30>(hipR);
    const fx frontTop = chestDrop + pc<34>(chestR);
    const fx gap = frontX - backX;
    const fx farOff = pvMin<fx>(pc<160>(px), pc<24>(gap));
    b.bone(QuadBone::LegFarBack, QuadBone::Body, backX + farOff, backTop);
    b.bone(QuadBone::LegNearBack, QuadBone::Body, backX, backTop);
    b.bone(QuadBone::LegFarFront, QuadBone::Body, frontX - farOff, frontTop);
    b.bone(QuadBone::LegNearFront, QuadBone::Body, frontX, frontTop);

    // ---- Parts -------------------------------------------------------------------------
    // Ground shadow (behind everything, without outline), index 0.
    b.ellipse(PartId::GroundShadow, QuadBone::Root, -1, MaterialSlot::GroundShadow, PartGroup::Shadow, 0, kPartNoShade, 0, pc<90>(kPx), bodyRx + px,
              pc<110>(kPx));

    // Torso, index 1 (legs, neck and tail attach to it).
    const int body = b.capsule(PartId::Body, QuadBone::Body, -1, MaterialSlot::Fur, PartGroup::Body, 6, 0, hipX, 0, chestX, chestDrop, hipR, chestR);

    struct LegSpec {
        PartId leg;
        PartId paw;
        QuadBone bone;
        bool far;
        bool back;
    };
    const LegSpec legs[4] = {
        {PartId::LegFarBack, PartId::PawFarBack, QuadBone::LegFarBack, true, true},
        {PartId::LegFarFront, PartId::PawFarFront, QuadBone::LegFarFront, true, false},
        {PartId::LegNearBack, PartId::PawNearBack, QuadBone::LegNearBack, false, true},
        {PartId::LegNearFront, PartId::PawNearFront, QuadBone::LegNearFront, false, false},
    };
    for (const LegSpec& l : legs) {
        const fx top = l.back ? backTop : frontTop;
        const fx lr = l.back ? legR : F(legR, qs.legRFront);  // leg radius (paw)
        const fx footY = -lr - (bodyY + top);                 // local: paw centre relative to the base
        const fx rTop = F(lr, l.back ? qs.legTopBack : qs.legTopFront);
        const PartGroup g = l.far ? PartGroup::FarLegs : PartGroup::Body;
        uint8_t flags = l.far ? kPartFar : 0;
        if (!l.far && (qs.flags & kQuadDarkLegs)) flags = kPartDarker;
        const int layer = l.far ? 1 : 9;
        const int leg = b.capsule(l.leg, l.bone, body, MaterialSlot::Fur, g, layer, flags, 0, 0, 0, footY, rTop, lr);
        b.ellipse(l.paw, l.bone, leg, MaterialSlot::Fur, g, layer + 1, flags, F(lr, l.back ? qs.pawXBack : qs.pawXFront), footY + pc<20>(lr),
                  F(lr, l.back ? qs.pawRxBack : qs.pawRxFront), pc<80>(lr));
    }

    // Tail (behind the torso).
    const int tailA = b.capsule(PartId::TailBase, QuadBone::TailBase, body, MaterialSlot::Fur, PartGroup::Tail, 3, 0, 0, 0, midX, midY, tailR0,
                                (tailShape == TailShape::Stub) ? tailR0 : (tailR0 + tailR1) / 2);
    if (tailShape != TailShape::Stub) {
        b.capsule(PartId::TailTip, QuadBone::TailMid, tailA, MaterialSlot::Fur, PartGroup::Tail, 4, 0, 0, 0, tipX - midX, tipY - midY,
                  (tailR0 + tailR1) / 2, tailR1);
    }

    // Neck and head. The neck end lies in the head bone (0|0): when the head moves, the neck
    // stretches along (in the rest pose the same position as headX/headY in the chest system).
    const int neck = b.capsule(PartId::Neck, QuadBone::Chest, body, MaterialSlot::Fur, PartGroup::Body, 8, 0, 0, -F(chestR, qs.neckY), 0, 0,
                               F(headR, qs.neckR), F(headR, qs.neckR));
    if (neck >= 0) a.parts[neck].aux = static_cast<uint8_t>(boneIndex(QuadBone::Head) + 1);
    const int head =
        b.ellipse(PartId::Head, QuadBone::Head, neck, MaterialSlot::Fur, PartGroup::Head, 11, 0, 0, 0, F(headR, qs.headRx), F(headR, qs.headRy));
    const int snout =
        b.ellipse(PartId::Snout, QuadBone::Snout, head, MaterialSlot::Muzzle, PartGroup::Head, 12, 0, pc<55>(snoutRx), 0, snoutRx, snoutRy);

    // Face: nose at the top of the snout tip, eye in the head, tongue for a cheerful mood.
    const StampId noseStamp = (snoutShape == SnoutShape::Long) ? StampId::NoseWide : StampId::Nose;
    b.stamp(PartId::Nose, QuadBone::Snout, snout, MaterialSlot::Nose, PartGroup::Head, 13, noseStamp, pc<55>(snoutRx) + snoutRx - pc<45>(kPx),
            -pc<50>(snoutRy));
    StampId eyeStamp = StampId::EyeRound;
    switch (eyeShape) {
        case EyeShape::Dot:
            eyeStamp = StampId::EyeDot;
            break;
        case EyeShape::Tall:
            eyeStamp = StampId::EyeTall;
            break;
        case EyeShape::Happy:
            eyeStamp = StampId::EyeHappy;
            break;
        case EyeShape::Slit:
            eyeStamp = StampId::EyeSlit;
            break;
        case EyeShape::Round:
        default:
            eyeStamp = StampId::EyeRound;
            break;
    }
    b.stamp(PartId::Eye, QuadBone::Head, head, MaterialSlot::Eye, PartGroup::Head, 13, eyeStamp, F(headR, qs.eyeX), -F(headR, qs.eyeY));
    if (sp.tongueTemperament != 0 && d.temperament >= sp.tongueTemperament) {
        b.stamp(PartId::Tongue, QuadBone::Snout, snout, MaterialSlot::Tongue, PartGroup::Head, 13, StampId::Tongue, pc<55>(snoutRx) + pc<30>(snoutRx),
                pc<80>(snoutRy));
    }

    // Ears.
    const fx tilt = S(static_cast<fx>(earTilt * T(1)));
    int nearEar = -1;
    fx innerX = 0, innerY = 0;  // inner ear: point in the near ear (bone system)
    for (int side = 0; side < 2; ++side) {
        const bool far = (side == 0);
        const QuadBone ob = far ? QuadBone::EarFar : QuadBone::EarNear;
        const PartId id = far ? PartId::EarFar : PartId::EarNear;
        const PartGroup g = far ? PartGroup::EarFar : PartGroup::EarNear;
        const uint8_t flags = far ? kPartFar : ((qs.flags & kQuadPlainEars) ? 0 : kPartDarker);
        const int layer = far ? 5 : 14;
        // Width or thickness of the ears scales with the species shape factor earW.
        int ear = -1;
        switch (earShape) {
            case EarShape::Erect: {
                const fx w = F(pc<74>(headR), qs.earW);
                const fx base = pc<60>(kPx);
                const fx len = far ? pc<90>(earLen) : earLen;
                const fx xy[6] = {-pc<50>(w), base, pc<50>(w), base, -pc<18>(len) + tilt, -len};
                ear = b.polygon(id, ob, head, MaterialSlot::Fur, g, layer, flags, 3, xy);
                // Inner ear: one third from the base to the tip.
                innerX = (-pc<18>(len) + tilt) / 3;
                innerY = base + (-len - base) * 3 / 8;
                break;
            }
            case EarShape::Button: {
                // Folded ear: short flap that tips forward from the base.
                ear = b.capsule(id, ob, head, MaterialSlot::Fur, g, layer, flags, -pc<10>(headR), pc<20>(kPx), pc<50>(headR) + tilt, -pc<30>(earLen),
                                F(pc<30>(headR), qs.earW), F(pc<24>(headR), qs.earW));
                innerX = pc<20>(headR);
                innerY = -pc<10>(earLen);
                break;
            }
            case EarShape::Long: {
                // Spoon ear: upright capsule, slightly wider towards the round tip. The near ear
                // is tilted backward, the far (shorter) one stands steeper: the ears form
                // a V and do not merge into a single rod.
                const fx len = far ? pc<90>(earLen) : earLen;
                const fx lean = far ? -pc<4>(len) : -pc<32>(len);
                ear = b.capsule(id, ob, head, MaterialSlot::Fur, g, layer, flags, 0, pc<40>(kPx), lean + tilt, -len, F(pc<22>(headR), qs.earW),
                                F(pc<27>(headR), qs.earW));
                innerX = (lean + tilt) / 2;
                innerY = pc<40>(kPx) + (-len - pc<40>(kPx)) / 2;
                break;
            }
            case EarShape::Floppy:
            default:
                ear = b.capsule(id, ob, head, MaterialSlot::Fur, g, layer, flags, 0, 0, -pc<18>(headR) + tilt, earLen, F(pc<24>(headR), qs.earW),
                                F(pc<32>(headR), qs.earW));
                break;
        }
        if (!far) nearEar = ear;
    }
    // Inner ear (cat, rabbit): 1 px in the nose colour; Creature draws it only on pixels of the
    // near ear, so it never sits beside the ear. Hanging ears show their
    // outside (a pink pixel would read as a cheek there): no inner ear.
    if ((qs.flags & kQuadInnerEar) && nearEar >= 0 && earShape != EarShape::Floppy) {
        b.stamp(PartId::InnerEar, QuadBone::EarNear, nearEar, MaterialSlot::Nose, PartGroup::EarNear, 15, StampId::Nose, innerX, innerY);
    }
}

// Bird (owl): upright body, large round head with a light facial disc and
// two eyes (facing the viewer), beak, feather tufts, wings, short
// tail and two feet. The same 13 base bones as the quadruped (plus wings),
// so that animation and locomotion work unchanged: the rear and front
// legs coincide and move in the same phase.
void buildBird(const PetDNA& d, int scale256, Anatomy& a) {
    const SpeciesDef& sp = speciesDef(d.species);
    const QuadrupedProportions& qp = sp.quad;
    a.skeleton.clear();
    a.count = 0;
    a.scale256 = static_cast<int16_t>(scale256);

    Pcg32 rng(deriveSeed(d.seed, SeedSalt::Anatomy));
    const int tuftTilt = rng.range(-3, 3);
    const int tailBend = rng.range(-3, 3);

    auto S = [scale256](fx v) { return fxScale(v, scale256); };
    const int round256 = fxLerp(qp.slimToRound[0], qp.slimToRound[1], d.bodyShape);
    const fx ry = S(geneFx(qp.bodyRy, d.bodySize));
    const fx rx = pvMin<fx>(S(fxScale(geneFx(qp.bodyRx, d.bodyLength), round256)), ry);
    const fx headR = S(geneFx(qp.headR, d.headSize));
    const fx legLen = S(geneFx(qp.legLen, d.legLength));
    const fx legR = S(geneFx(qp.legR, d.bodySize));
    const fx earLen =
        S(geneFx(qp.earLen[static_cast<int>(d.earShape) < static_cast<int>(EarShape::Count) ? static_cast<int>(d.earShape) : 0], d.earLength));
    const fx tailLen = S(geneFx(qp.tailLen, d.tailLength));
    const fx tailR0 = S(qp.tailR[0]);
    const fx tailR1 = S(qp.tailR[1]);
    const fx px = S(kPx);
    const fx headLift = S(static_cast<fx>((static_cast<int>(d.personality) - 128) * T(3) / 128));
    const fx bodyY = -(legLen + ry);
    const fx chestY = -pc<60>(ry);

    Builder b(a);
    b.bone(QuadBone::Root, QuadBone::Root, 0, 0);
    b.bone(QuadBone::Body, QuadBone::Root, 0, bodyY);
    b.bone(QuadBone::Chest, QuadBone::Body, 0, chestY);
    b.bone(QuadBone::Head, QuadBone::Chest, pc<10>(headR), -pc<8>(ry) - headLift / 2);
    b.bone(QuadBone::Snout, QuadBone::Head, pc<18>(headR), pc<8>(headR));
    b.bone(QuadBone::EarFar, QuadBone::Head, pc<55>(headR), -pc<70>(headR));
    b.bone(QuadBone::EarNear, QuadBone::Head, -pc<55>(headR), -pc<70>(headR));

    const fx tailX = -pc<55>(rx), tailY = pc<45>(ry);
    fx midX = -pc<55>(tailLen), midY = pc<40>(tailLen);
    fx tipX = -pc<100>(tailLen), tipY = pc<72>(tailLen);
    if (d.tailShape == TailShape::Low) {
        midY = pc<16>(tailLen);
        tipY = pc<28>(tailLen);
    }
    tipX += S(static_cast<fx>(tailBend * T(1)));
    {
        const fx baseY = bodyY + tailY;
        const fx floorY = qp.shape.tailFloor;
        if (baseY + midY + tailR0 > floorY) midY = floorY - tailR0 - baseY;
        if (baseY + tipY + tailR1 > floorY) tipY = floorY - tailR1 - baseY;
    }
    b.bone(QuadBone::TailBase, QuadBone::Body, tailX, tailY);
    b.bone(QuadBone::TailMid, QuadBone::TailBase, midX, midY);

    const fx legTop = ry - pc<120>(px);
    const fx farX = pc<58>(rx);
    const fx nearX = -pc<42>(rx);
    b.bone(QuadBone::LegFarBack, QuadBone::Body, farX, legTop);
    b.bone(QuadBone::LegNearBack, QuadBone::Body, nearX, legTop);
    b.bone(QuadBone::LegFarFront, QuadBone::Body, farX, legTop);
    b.bone(QuadBone::LegNearFront, QuadBone::Body, nearX, legTop);

    a.skeleton.addBone(boneIndex(QuadBone::Body), pc<45>(rx), -pc<35>(ry), 0);   // kBoneWingFar
    a.skeleton.addBone(boneIndex(QuadBone::Body), -pc<40>(rx), -pc<35>(ry), 0);  // kBoneWingNear

    b.ellipse(PartId::GroundShadow, QuadBone::Root, -1, MaterialSlot::GroundShadow, PartGroup::Shadow, 0, kPartNoShade, 0, pc<90>(kPx), rx + px,
              pc<110>(kPx));
    const fx half = pvMax<fx>(0, ry - rx);
    const int body = b.capsule(PartId::Body, QuadBone::Body, -1, MaterialSlot::Fur, PartGroup::Body, 6, 0, 0, -half, 0, half, rx, rx);
    b.ellipse(PartId::Chest, QuadBone::Body, body, MaterialSlot::Secondary, PartGroup::Body, 7, 0, pc<30>(rx), pc<18>(ry), pc<62>(rx), pc<66>(ry));

    struct LegSpec {
        PartId leg;
        PartId paw;
        QuadBone bone;
        bool far;
    };
    const LegSpec legs[4] = {
        {PartId::LegFarBack, PartId::PawFarBack, QuadBone::LegFarBack, true},
        {PartId::LegFarFront, PartId::PawFarFront, QuadBone::LegFarFront, true},
        {PartId::LegNearBack, PartId::PawNearBack, QuadBone::LegNearBack, false},
        {PartId::LegNearFront, PartId::PawNearFront, QuadBone::LegNearFront, false},
    };
    for (const LegSpec& l : legs) {
        const fx footY = -legR - (bodyY + legTop);
        const int layer = l.far ? 1 : 3;
        const int leg = b.capsule(l.leg, l.bone, body, MaterialSlot::Fur, PartGroup::FarLegs, layer, kPartDarker, 0, 0, 0, footY, legR, legR);
        b.ellipse(l.paw, l.bone, leg, MaterialSlot::Nose, PartGroup::FarLegs, layer + 1, kPartNoShade, pc<50>(legR), footY + pc<20>(legR),
                  pc<125>(legR), pc<80>(legR));
    }

    const int tailA = b.capsule(PartId::TailBase, QuadBone::TailBase, body, MaterialSlot::Fur, PartGroup::Tail, 4, kPartDarker, 0, 0, midX, midY,
                                tailR0, (tailR0 + tailR1) / 2);
    b.capsule(PartId::TailTip, QuadBone::TailMid, tailA, MaterialSlot::Fur, PartGroup::Tail, 5, kPartDarker, 0, 0, tipX - midX, tipY - midY,
              (tailR0 + tailR1) / 2, tailR1);

    for (int side = 0; side < 2; ++side) {
        const bool far = (side == 0);
        const int i = b.capsule(PartId::Wing, QuadBone::Root, body, MaterialSlot::Fur, far ? PartGroup::FarLegs : PartGroup::Body, far ? 2 : 9,
                                far ? kPartFar : kPartDarker, 0, 0, -pc<20>(rx), pc<105>(ry), pc<48>(rx), pc<16>(rx));
        if (i >= 0) a.parts[i].bone = static_cast<uint8_t>(far ? kBoneWingFar : kBoneWingNear);
    }

    const int head = b.ellipse(PartId::Head, QuadBone::Head, body, MaterialSlot::Fur, PartGroup::Head, 11, 0, 0, 0, pc<112>(headR), headR);
    const int face = b.ellipse(PartId::Snout, QuadBone::Snout, head, MaterialSlot::Secondary, PartGroup::Head, 12, kPartNoShade, 0, 0, pc<82>(headR),
                               pc<68>(headR));

    StampId eyeStamp = StampId::EyeRound;
    switch (d.eyeShape) {
        case EyeShape::Dot:
            eyeStamp = StampId::EyeDot;
            break;
        case EyeShape::Tall:
            eyeStamp = StampId::EyeTall;
            break;
        case EyeShape::Happy:
            eyeStamp = StampId::EyeHappy;
            break;
        case EyeShape::Slit:
            eyeStamp = StampId::EyeSlit;
            break;
        default:
            break;
    }
    // Eyes at a whole-pixel distance: the beak remains between the 2 px wide stamps.
    const fx eyeY = -pc<18>(headR);
    b.stamp(PartId::Eye, QuadBone::Head, head, MaterialSlot::Eye, PartGroup::Head, 14, eyeStamp,
            pc<18>(headR) - pvMax<fx>(pc<50>(headR), pc<170>(kPx)), eyeY);
    b.stamp(PartId::Eye, QuadBone::Head, head, MaterialSlot::Eye, PartGroup::Head, 14, eyeStamp,
            pc<18>(headR) + pvMax<fx>(pc<26>(headR), pc<70>(kPx)), eyeY);
    const fx bw = pvMax<fx>(pc<18>(headR), pc<70>(kPx));
    const fx beak[6] = {-bw, -pc<10>(kPx), bw, -pc<10>(kPx), 0, pc<170>(kPx)};
    b.polygon(PartId::Nose, QuadBone::Snout, face, MaterialSlot::Nose, PartGroup::Head, 15, kPartNoShade, 3, beak);

    const fx tilt = S(static_cast<fx>(tuftTilt * T(1)));
    for (int side = 0; side < 2; ++side) {
        const bool far = (side == 0);
        const fx w = pc<52>(headR);
        const fx out = far ? pc<35>(earLen) : -pc<35>(earLen);
        const fx xy[6] = {-pc<50>(w), pc<60>(kPx), pc<50>(w), pc<60>(kPx), out + tilt, -earLen};
        b.polygon(far ? PartId::EarFar : PartId::EarNear, far ? QuadBone::EarFar : QuadBone::EarNear, head, MaterialSlot::Fur,
                  far ? PartGroup::EarFar : PartGroup::EarNear, far ? 5 : 13, far ? kPartFar : kPartDarker, 3, xy);
    }
}

void sortByLayer(Anatomy& a) {
    for (int i = 0; i < a.count; ++i) a.order[i] = static_cast<uint8_t>(i);
    for (int i = 1; i < a.count; ++i) {
        const uint8_t v = a.order[i];
        int j = i - 1;
        while (j >= 0 && a.parts[a.order[j]].layer > a.parts[v].layer) {
            a.order[j + 1] = a.order[j];
            --j;
        }
        a.order[j + 1] = v;
    }
}

// World point of a local point of a part.
void partPoint(const Part& p, const BoneWorld* w, fx lx, fx ly, fx& x, fx& y) {
    Skeleton::toWorld(w[p.bone], lx, ly, x, y);
}

// Anchor point of a part (check "attached to parent").
void anchorOf(const Part& p, const BoneWorld* w, fx& x, fx& y) {
    switch (p.shape) {
        case ShapeType::Polygon:
            // Middle of the first edge (base of the ears).
            partPoint(p, w, (p.p[0] + p.p[2]) / 2, (p.p[1] + p.p[3]) / 2, x, y);
            break;
        case ShapeType::Ellipse:
        case ShapeType::Capsule:
        case ShapeType::Stamp:
        default:
            partPoint(p, w, p.p[0], p.p[1], x, y);
            break;
    }
}

// Does (x, y) lie in the shape of the part, enlarged by inflate?
bool insidePart(const Part& p, const BoneWorld* w, fx x, fx y, fx inflate) {
    switch (p.shape) {
        case ShapeType::Ellipse: {
            fx cx, cy;
            partPoint(p, w, p.p[0], p.p[1], cx, cy);
            const int64_t grow = w[p.bone].grow;
            const int64_t rx = p.p[2] + grow + inflate;
            const int64_t ry = p.p[3] + grow + inflate;
            if (rx <= 0 || ry <= 0) return false;
            int64_t dx = x - cx;
            int64_t dy = y - cy;
            const int ang = w[p.bone].angle & 255;
            if (ang != 0) {
                // Rotate back into the ellipse system.
                const int64_t c = cosQ14(ang);
                const int64_t s = sinQ14(ang);
                const int64_t u = (dx * c + dy * s) >> 14;
                const int64_t v = (dy * c - dx * s) >> 14;
                dx = u;
                dy = v;
            }
            return dx * dx * ry * ry + dy * dy * rx * rx <= rx * rx * ry * ry;
        }
        case ShapeType::Capsule: {
            fx x0, y0, x1, y1;
            capsuleEnds(p, w, x0, y0, x1, y1);
            const int64_t dx = x1 - x0;
            const int64_t dy = y1 - y0;
            const int64_t len2 = dx * dx + dy * dy;
            int64_t t256 = 0;
            if (len2 > 0) {
                t256 = ((x - x0) * dx + (y - y0) * dy) * 256 / len2;
                t256 = pvClamp<int64_t>(t256, 0, 256);
            }
            const int64_t qx = x0 + dx * t256 / 256;
            const int64_t qy = y0 + dy * t256 / 256;
            const int64_t r = p.p[4] + (p.p[5] - p.p[4]) * t256 / 256 + w[p.bone].grow + inflate;
            const int64_t ex = x - qx;
            const int64_t ey = y - qy;
            return ex * ex + ey * ey <= r * r;
        }
        case ShapeType::Polygon:
        case ShapeType::Stamp:
        default: {
            const FxBox b = partBounds(p, w);
            return x >= b.x0 - inflate && x <= b.x1 + inflate && y >= b.y0 - inflate && y <= b.y1 + inflate;
        }
    }
}

bool isLegBone(int i) {
    return i == static_cast<int>(QuadBone::LegFarBack) || i == static_cast<int>(QuadBone::LegNearBack) ||
           i == static_cast<int>(QuadBone::LegFarFront) || i == static_cast<int>(QuadBone::LegNearFront);
}

}  // namespace

AnatomyLimits defaultAnatomyLimits() {
    // Anchor (12.5 | 18) in the 25x20 buffer; 1 px margin for the outline left, right, top.
    AnatomyLimits l;
    l.minX = -fxFromInt(PetCanvas::kLogicalWidth) / 2 + kFxOne;
    l.maxX = fxFromInt(PetCanvas::kLogicalWidth) / 2 - kFxOne;
    l.minY = -fxFromInt(PetCanvas::kLogicalHeight - 2) + kFxOne;
    l.maxY = kFxOne / 8;  // paws end on the ground (y = 0)
    return l;
}

FxBox partBounds(const Part& p, const BoneWorld* w) {
    FxBox b{0, 0, 0, 0};
    switch (p.shape) {
        case ShapeType::Ellipse: {
            fx cx, cy;
            partPoint(p, w, p.p[0], p.p[1], cx, cy);
            const fx grow = w[p.bone].grow;
            fx ex = p.p[2] + grow;
            fx ey = p.p[3] + grow;
            const int ang = w[p.bone].angle & 255;
            if (ang != 0) {
                // Semi-axes of the rotated ellipse: sqrt(rx^2 c^2 + ry^2 s^2) or swapped
                // (+1/256 against rounding down, so that the hull safely encloses).
                const int64_t c = cosQ14(ang);
                const int64_t s = sinQ14(ang);
                const int64_t rxc = ex * c, rys = ey * s, rxs = ex * s, ryc = ey * c;
                const fx nx = static_cast<fx>(isqrt64(static_cast<uint64_t>(rxc * rxc + rys * rys)) >> 14) + 1;
                const fx ny = static_cast<fx>(isqrt64(static_cast<uint64_t>(rxs * rxs + ryc * ryc)) >> 14) + 1;
                ex = nx;
                ey = ny;
            }
            b = {cx - ex, cy - ey, cx + ex, cy + ey};
            break;
        }
        case ShapeType::Capsule: {
            fx x0, y0, x1, y1;
            capsuleEnds(p, w, x0, y0, x1, y1);
            // Radius per end (the radius grows linearly, the hull of the end circles suffices).
            const fx r0 = p.p[4] + w[p.bone].grow, r1 = p.p[5] + w[p.bone].grow;
            b = {pvMin(x0 - r0, x1 - r1), pvMin(y0 - r0, y1 - r1), pvMax(x0 + r0, x1 + r1), pvMax(y0 + r0, y1 + r1)};
            break;
        }
        case ShapeType::Polygon: {
            const int n = pvClamp<int>(p.aux, 1, 4);
            for (int k = 0; k < n; ++k) {
                fx x, y;
                partPoint(p, w, p.p[2 * k], p.p[2 * k + 1], x, y);
                if (k == 0) {
                    b = {x, y, x, y};
                } else {
                    b.x0 = pvMin(b.x0, x);
                    b.y0 = pvMin(b.y0, y);
                    b.x1 = pvMax(b.x1, x);
                    b.y1 = pvMax(b.y1, y);
                }
            }
            break;
        }
        case ShapeType::Stamp: {
            fx x, y;
            partPoint(p, w, p.p[0], p.p[1], x, y);
            // Stamp pixels from floor(anchor) - o; horizontal for both viewing directions (mirrored,
            // the stamp lies on the other side of the anchor). The variant for dark fur
            // (eyes) is included.
            const StampDef& s = stampDef(static_cast<StampId>(p.aux));
            const StampDef& v = stampDef(s.dark);
            // The stamp is given in canvas pixels, the hull in logical pixels (rounded up).
            constexpr int kD = PetCanvas::kDetail;
            const int side = (pvMax<int>(pvMax<int>(s.ox, s.w - 1 - s.ox), pvMax<int>(v.ox, v.w - 1 - v.ox)) + kD - 1) / kD + 1;
            const int oy = (pvMax<int>(s.oy, v.oy) + kD - 1) / kD;
            const int bottom = (pvMax<int>(s.h - s.oy, v.h - v.oy) + kD - 1) / kD;
            const fx row = y & ~(kFxOne - 1);
            b = {x - fxFromInt(side), row - fxFromInt(oy), x + fxFromInt(side), row + fxFromInt(bottom)};
            break;
        }
    }
    return b;
}

void capsuleEnds(const Part& p, const BoneWorld* w, fx& x0, fx& y0, fx& x1, fx& y1) {
    partPoint(p, w, p.p[0], p.p[1], x0, y0);
    const int endBone = (p.aux > 0) ? p.aux - 1 : p.bone;
    Skeleton::toWorld(w[endBone], p.p[2], p.p[3], x1, y1);
}

// World hull of all parts except the ground shadow; stamps only with withStamps (not when
// fitting: they attach to their parent, see validateAnatomy, and their hull
// is computed for both viewing directions, i.e. wider than the image).
FxBox creatureBounds(const Anatomy& a, const BoneWorld* world, bool withStamps) {
    FxBox box{0, 0, 0, 0};
    bool first = true;
    for (int i = 0; i < a.count; ++i) {
        if (a.parts[i].id == PartId::GroundShadow) continue;
        if (!withStamps && a.parts[i].shape == ShapeType::Stamp) continue;
        const FxBox pb = partBounds(a.parts[i], world);
        if (first) {
            box = pb;
            first = false;
        } else {
            box = unionBox(box, pb);
        }
    }
    return box;
}

FxBox unionBox(const FxBox& a, const FxBox& b) {
    return FxBox{pvMin(a.x0, b.x0), pvMin(a.y0, b.y0), pvMax(a.x1, b.x1), pvMax(a.y1, b.y1)};
}

void buildAnatomy(const PetDNA& dna, Anatomy& out, int size256) {
    PetDNA d = dna;
    validateDNA(d);  // copy: the blueprint reads only valid values
    const AnatomyLimits lim = defaultAnatomyLimits();
    // 1 px reserve: aligning the legs to pixel edges shifts by up to 0.5 px.
    // Room remains at the top and sides for animation (ear twitch, raising the head, deep
    // breath, tail); the reserves come from the species (dog: 0.6 px at the top, 0 at the sides).
    const QuadrupedProportions& qp = speciesDef(d.species).quad;
    const QuadrupedShape& qs = qp.shape;
    const fx availW = lim.maxX - lim.minX - kFxOne - qs.fitMarginX;
    const fx availH = -lim.minY - qs.fitHeadroom;

    // Start scale from the body size (size spread of the species); large animals
    // are scaled down further by the fitting afterwards.
    int scale = fxLerp(qp.sizeScale[0], qp.sizeScale[1], d.bodySize);
    scale = scale * pvClamp<int>(size256, 128, 256) / 256;
    BoneWorld world[kMaxBones];
    for (int pass = 0; pass < 4; ++pass) {
        if (speciesDef(d.species).family == SkeletonFamily::Bird) {
            buildBird(d, scale, out);
        } else {
            buildQuadruped(d, scale, out);
        }
        out.skeleton.evaluate(world);
        FxBox box = creatureBounds(out, world, false);

        // Centre horizontally: move the torso (and thereby everything except root/shadow).
        const fx dx = -(box.x0 + box.x1) / 2;
        out.skeleton.moveRest(static_cast<int>(QuadBone::Body), dx, 0);
        out.parts[0].p[0] = static_cast<int16_t>(out.parts[0].p[0] + dx);  // ground shadow
        out.skeleton.evaluate(world);
        box = creatureBounds(out, world, false);

        const fx w = box.x1 - box.x0;
        const fx h = -box.y0;
        if (w <= availW && h <= availH) break;
        // New scale: matching the tighter axis, 2/256 reserve against rounding.
        const int64_t sw = static_cast<int64_t>(scale) * availW / pvMax<fx>(w, 1);
        const int64_t sh = static_cast<int64_t>(scale) * availH / pvMax<fx>(h, 1);
        scale = static_cast<int>(pvMin(sw, sh)) - 2;
        if (scale < 64) scale = 64;
    }

    // Legs on pixel edges: world x to n + 0.5 px (the anchor lies at 12.5 px).
    out.skeleton.evaluate(world);
    for (int i = 0; i < out.skeleton.count(); ++i) {
        if (!isLegBone(i)) continue;
        const fx wx = world[i].x;
        const fx target = (wx & ~(kFxOne - 1)) + kFxHalf;  // floor(wx) + 0.5 (also for negative values)
        out.skeleton.moveRest(i, target - wx, 0);
        out.skeleton.setAnchored(i);  // paws stay on the ground while animating
    }

    out.skeleton.evaluate(world);
    out.bounds = creatureBounds(out, world, true);
    sortByLayer(out);

    // Characteristic values for patterns (TailBase comes before TailTip: the tip overwrites).
    out.bodyCx = 0;
    out.bodyCy = 0;
    out.tailEndX = out.tailEndY = out.tailEndR = 0;
    for (int i = 0; i < out.count; ++i) {
        const Part& p = out.parts[i];
        fx x, y;
        if (p.id == PartId::Body) {
            fx x1, y1;
            partPoint(p, world, p.p[0], p.p[1], x, y);
            partPoint(p, world, p.p[2], p.p[3], x1, y1);
            out.bodyCx = (x + x1) / 2;
            out.bodyCy = y;
            out.bodyRx = (x1 - x) / 2 + (p.p[4] + p.p[5]) / 2;
            out.bodyRy = p.p[5];
            out.legTopY = y + p.p[4];
        } else if (p.id == PartId::Head) {
            partPoint(p, world, p.p[0], p.p[1], x, y);
            out.headCx = x;
            out.headCy = y;
            out.headR = p.p[3];
        } else if (p.id == PartId::TailTip || (p.id == PartId::TailBase && out.tailEndR == 0)) {
            // Tail end (tip; for the stub the end of the single piece).
            fx x0, y0;
            capsuleEnds(p, world, x0, y0, x, y);
            out.tailEndX = x;
            out.tailEndY = y;
            out.tailEndR = p.p[5];
        }
    }
}

uint16_t validateAnatomy(const Anatomy& a, const AnatomyLimits& lim, bool liftedPaws) {
    uint16_t issues = kIssueNone;
    if (a.count == 0 || a.count > kMaxParts || a.skeleton.count() == 0 || a.skeleton.count() > kMaxBones) {
        return kIssueCount;
    }
    if (!a.skeleton.isParentFirst()) issues |= kIssueSkeleton;
    for (int i = 0; i < a.count; ++i) {
        if (a.parts[i].bone >= a.skeleton.count()) return static_cast<uint16_t>(issues | kIssueSkeleton);
    }

    BoneWorld world[kMaxBones];
    a.skeleton.evaluate(world);

    int legs = 0;
    bool hasBody = false, hasHead = false, hasEye = false;
    for (int i = 0; i < a.count; ++i) {
        const Part& p = a.parts[i];
        switch (p.id) {
            case PartId::Body:
                hasBody = true;
                break;
            case PartId::Head:
                hasHead = true;
                break;
            case PartId::Eye:
                hasEye = true;
                break;
            case PartId::LegFarBack:
            case PartId::LegFarFront:
            case PartId::LegNearBack:
            case PartId::LegNearFront:
                ++legs;
                break;
            default:
                break;
        }

        // Degenerate shapes.
        if (p.shape == ShapeType::Ellipse && (p.p[2] <= 0 || p.p[3] <= 0)) issues |= kIssueDegenerate;
        if (p.shape == ShapeType::Capsule && (p.p[4] <= 0 || p.p[5] <= 0)) issues |= kIssueDegenerate;
        if (p.shape == ShapeType::Polygon && (p.aux < 3 || p.aux > 4)) issues |= kIssueDegenerate;

        // Attached to the parent?
        if (p.attach >= 0) {
            if (p.attach >= a.count) {
                issues |= kIssueDetached;
            } else {
                fx ax, ay;
                anchorOf(p, world, ax, ay);
                const Part& parent = a.parts[p.attach];
                const bool face = (p.id == PartId::Eye || p.id == PartId::Nose);
                // Face details must lie inside their part, limbs may attach up to 0.75 px
                // outside (their own shape then still reaches into the parent).
                const fx inflate = face ? 0 : (kFxOne * 3) / 4;
                if (!insidePart(parent, world, ax, ay, inflate)) {
                    issues |= face ? kIssueFloatingEye : kIssueDetached;
                }
            }
        }

        // Paws on the ground.
        if (p.id == PartId::PawFarBack || p.id == PartId::PawFarFront || p.id == PartId::PawNearBack || p.id == PartId::PawNearFront) {
            const FxBox pb = partBounds(p, world);
            if ((!liftedPaws && pb.y1 < -kFxOne / 3) || pb.y1 > kFxOne / 3) issues |= kIssueFloating;
        }

        // Limits (without ground shadow and stamps; stamps lie in their parent).
        if (p.id != PartId::GroundShadow && p.shape != ShapeType::Stamp) {
            const FxBox pb = partBounds(p, world);
            if (pb.x0 < lim.minX || pb.x1 > lim.maxX || pb.y0 < lim.minY || pb.y1 > lim.maxY) {
                issues |= kIssueBounds;
            }
        }
    }
    if (!hasBody || !hasHead || !hasEye || legs != 4) issues |= kIssueMissing;
    return issues;
}

}  // namespace luxel
