// LUXEL - procedural locomotion (see LUXEL/Locomotion.h).

#include "LUXEL/Locomotion.h"

#include "LUXEL/Prng.h"

namespace luxel {

namespace {

constexpr int kLegBone0 = static_cast<int>(QuadBone::LegFarBack);
constexpr int32_t kEarAccelGain = 6;  // ear spring: impulse per Q8.8 px/step^2 of body acceleration
constexpr int kLegMaxAngle = 48;      // leg angle relative to the body (angle units)

int32_t mul256(int32_t v, int32_t k) {
    return static_cast<int32_t>((static_cast<int64_t>(v) * k) >> 8);
}
int32_t lerp256(int32_t a, int32_t b, int t) {
    return a + static_cast<int32_t>((static_cast<int64_t>(b - a) * t) >> 8);
}
int32_t absI(int32_t v) {
    return v < 0 ? -v : v;
}
// Phase Q16 (65536 = revolution) -> sin/cos Q14.
int32_t sin16(int32_t q) {
    return sinQ14Phase(static_cast<uint16_t>(q));
}
int32_t cos16(int32_t q) {
    return sinQ14Phase(static_cast<uint16_t>(q + 16384));
}

// Phase in the first quarter (0..16384) whose sine is <= s (s Q14, 0..16384).
int32_t asinPhase(int32_t s) {
    int32_t lo = 0, hi = 16384;
    while (lo < hi) {
        const int32_t mid = (lo + hi + 1) / 2;
        if (sinQ14Phase(static_cast<uint16_t>(mid)) <= s) {
            lo = mid;
        } else {
            hi = mid - 1;
        }
    }
    return lo;
}

// Half height of a rotated ellipse (like partBounds, bone without grow).
fx ellipseHalfHeight(fx rx, fx ry, int ang) {
    ang &= 255;
    if (ang == 0) return ry;
    const int64_t c = cosQ14(ang);
    const int64_t s = sinQ14(ang);
    const int64_t rxs = rx * s, ryc = ry * c;
    return static_cast<fx>(isqrt64(static_cast<uint64_t>(rxs * rxs + ryc * ryc)) >> 14) + 1;
}

// Length of the union of the stance arcs [off_i, off_i + duty_i) on the cycle (Q16), exact.
int32_t stanceUnion(const GaitParams& p) {
    int32_t a[kLegs], d[kLegs];
    for (int i = 0; i < kLegs; ++i) {
        a[i] = p.off[i] & 0xFFFF;
        d[i] = pvClamp<int32_t>(p.duty[i < 2 ? 0 : 1], 0, 65536);
        if (d[i] >= 65536) return 65536;
    }
    // Starting point of the unrolling: an arc end that no other arc covers.
    int32_t start = -1;
    for (int i = 0; i < kLegs && start < 0; ++i) {
        const int32_t e = (a[i] + d[i]) & 0xFFFF;
        bool covered = false;  // its own end does not lie in its own arc (half-open)
        for (int j = 0; j < kLegs; ++j) {
            const int32_t rel = (e - a[j]) & 0xFFFF;
            if (d[j] > 0 && rel < d[j]) covered = true;
        }
        if (!covered) start = e;
    }
    if (start < 0) return 65536;
    int32_t s[kLegs], len[kLegs];
    for (int i = 0; i < kLegs; ++i) {
        s[i] = (a[i] - start) & 0xFFFF;
        len[i] = d[i];
    }
    for (int i = 1; i < kLegs; ++i) {  // sort by start
        for (int j = i; j > 0 && s[j - 1] > s[j]; --j) {
            const int32_t ts = s[j], tl = len[j];
            s[j] = s[j - 1];
            len[j] = len[j - 1];
            s[j - 1] = ts;
            len[j - 1] = tl;
        }
    }
    int32_t total = 0, curS = s[0], curE = s[0] + len[0];
    for (int i = 1; i < kLegs; ++i) {
        if (s[i] <= curE) {
            curE = pvMax(curE, s[i] + len[i]);
        } else {
            total += curE - curS;
            curS = s[i];
            curE = s[i] + len[i];
        }
    }
    total += curE - curS;
    return pvMin<int32_t>(total, 65536);
}

}  // namespace

int32_t downAngle16(fx dx, fx dy) {
    const int64_t len = isqrt64(static_cast<uint64_t>(static_cast<int64_t>(dx) * dx + static_cast<int64_t>(dy) * dy));
    if (len == 0) return 0;
    int64_t s = -static_cast<int64_t>(dx) * 16384 / len;
    if (s > 16384) s = 16384;
    if (s < -16384) s = -16384;
    int32_t a = asinPhase(static_cast<int32_t>(s < 0 ? -s : s)) / 16;  // 1/16 angle unit
    if (dy < 0) a = 2048 - a;
    return s < 0 ? -a : a;
}

void buildLegRig(const Anatomy& a, LocoTuning& t) {
    BoneWorld w[kMaxBones];
    a.skeleton.evaluateRest(w);
    fx minReach = fxFromInt(1000);
    for (int i = 0; i < kLegs; ++i) {
        LegRig& r = t.leg[i];
        r = LegRig{};
        r.bone = static_cast<uint8_t>(kLegBone0 + i);
        for (int k = 0; k < a.count; ++k) {
            const Part& p = a.parts[k];
            if (p.bone == r.bone && p.shape == ShapeType::Ellipse && p.id >= PartId::PawFarBack && p.id <= PartId::PawNearFront) {
                r.pawCx = p.p[0];
                r.pawCy = p.p[1];
                r.pawRx = p.p[2];
                r.pawRy = p.p[3];
            }
        }
        fx cx, cy;
        Skeleton::toWorld(w[r.bone], r.pawCx, r.pawCy, cx, cy);
        r.restX = cx;
        r.restY = cy + ellipseHalfHeight(r.pawRx, r.pawRy, w[r.bone].angle);
        const fx vx = r.pawCx, vy = r.pawCy + r.pawRy;
        r.refAngle16 = downAngle16(vx, vy);
        r.reach = static_cast<fx>(isqrt64(static_cast<uint64_t>(static_cast<int64_t>(vx) * vx + static_cast<int64_t>(vy) * vy)));
        minReach = pvMin(minReach, r.reach);
    }
    t.legLen = pvMax<fx>(minReach, kFxOne);
}

void deriveGait(GaitParams& p) {
    p.gap = 65536 - stanceUnion(p);
    if (p.gap == 0 || p.gap >= 65536) {
        p.fFlight = 256;
        p.fGround = 256;
    } else {
        p.fFlight = pvClamp<int32_t>(p.flightSpeed * 4, 64, 1024);
        const int64_t num = static_cast<int64_t>(65536) * 256 - static_cast<int64_t>(p.fFlight) * p.gap;
        p.fGround = pvClamp<int32_t>(static_cast<int32_t>(num / (65536 - p.gap)), 40, 1024);
    }
    p.df = mul256(pvMax(p.duty[0], p.duty[1]), p.fGround);
}

void gaitParams(const LocomotionDef& def, const LocoTuning& t, int g, GaitParams& o) {
    const GaitDef& d = def.gait[g];
    const int m = t.motion[g];
    o.tMax = d.periodMs[0];
    o.tMin = d.periodMs[1] ? d.periodMs[1] : d.periodMs[0];
    if (o.tMax < 64) o.tMax = 64;
    if (o.tMin < 64) o.tMin = 64;
    o.duty[0] = d.duty[0] * 256;
    o.duty[1] = d.duty[1] * 256;
    for (int i = 0; i < kLegs; ++i) o.off[i] = d.phase[i] * 256;
    o.stride = t.stride[g];
    o.lift = t.lift[g];
    o.flight = t.flight[g];
    o.bob = mul256(d.bob, t.sink[g]);
    o.bobPhase = d.bobPhase * 256;
    o.pitch16 = mul256(d.pitch, m);
    o.pitchPhase = d.pitchPhase * 256;
    o.nod16 = mul256(d.nod, m);
    o.nodPhase = d.nodPhase * 256;
    o.headLevel = d.headLevel;
    o.tailLift16 = mul256(d.tailLift, m);
    o.tailSwing16 = mul256(d.tailSwing, m);
    o.tailPhase = d.tailPhase * 256;
    o.tailKeep = d.tailKeep;
    o.earBack16 = d.earBack;
    o.flightSpeed = d.flightSpeed;
    for (int k = 0; k < 2; ++k) {
        o.dipPhase[k] = d.dip[k].phase * 256;
        o.dipWidth[k] = d.dip[k].width * 256;
        o.dipDepth[k] = mul256(d.dip[k].depth, t.sink[g]);
    }
    deriveGait(o);
}

void blendGait(const GaitParams& a, const GaitParams& b, int t, GaitParams& o) {
    t = pvClamp(t, 0, 256);
    auto L = [t](int32_t x, int32_t y) { return lerp256(x, y, t); };
    // Phases along the shortest path across the cycle.
    auto C = [t](int32_t x, int32_t y) {
        const int32_t d = ((y - x + 32768) & 0xFFFF) - 32768;
        return (x + static_cast<int32_t>((static_cast<int64_t>(d) * t) >> 8)) & 0xFFFF;
    };
    o.tMin = L(a.tMin, b.tMin);
    o.tMax = L(a.tMax, b.tMax);
    for (int k = 0; k < 2; ++k) o.duty[k] = L(a.duty[k], b.duty[k]);
    for (int i = 0; i < kLegs; ++i) o.off[i] = C(a.off[i], b.off[i]);
    o.stride = L(a.stride, b.stride);
    o.lift = L(a.lift, b.lift);
    o.bob = L(a.bob, b.bob);
    o.flight = L(a.flight, b.flight);
    o.bobPhase = C(a.bobPhase, b.bobPhase);
    o.pitch16 = L(a.pitch16, b.pitch16);
    o.pitchPhase = C(a.pitchPhase, b.pitchPhase);
    o.nod16 = L(a.nod16, b.nod16);
    o.nodPhase = C(a.nodPhase, b.nodPhase);
    o.headLevel = L(a.headLevel, b.headLevel);
    o.tailLift16 = L(a.tailLift16, b.tailLift16);
    o.tailSwing16 = L(a.tailSwing16, b.tailSwing16);
    o.tailPhase = C(a.tailPhase, b.tailPhase);
    o.tailKeep = L(a.tailKeep, b.tailKeep);
    o.earBack16 = L(a.earBack16, b.earBack16);
    o.flightSpeed = L(a.flightSpeed, b.flightSpeed);
    for (int k = 0; k < 2; ++k) {
        o.dipPhase[k] = C(a.dipPhase[k], b.dipPhase[k]);
        o.dipWidth[k] = L(a.dipWidth[k], b.dipWidth[k]);
        o.dipDepth[k] = L(a.dipDepth[k], b.dipDepth[k]);
    }
    deriveGait(o);
}

void solveLegs(Skeleton& s, const LocoTuning& t, const fx* footX, const fx* footLift, int w) {
    // The legs hang on the body: root and body suffice (parent-first).
    BoneWorld wd[kMaxBones];
    int need = 0;
    for (int i = 0; i < kLegs; ++i) need = pvMax<int>(need, s.rest(t.leg[i].bone).parent + 1);
    s.evaluateFirst(wd, need);
    for (int i = 0; i < kLegs; ++i) {
        const LegRig& rig = t.leg[i];
        const Bone& r = s.rest(rig.bone);
        if (r.parent < 0) continue;
        const BoneWorld& par = wd[r.parent];
        // Target: contact point of the paw (center x, sole y) in the creature system.
        const fx tx = rig.restX + mul256(footX[i], w);
        const fx ty = rig.restY - mul256(footLift[i], w);
        fx hx, hy;
        Skeleton::toWorld(par, r.x, r.y, hx, hy);
        const int32_t th16 = downAngle16(tx - hx, ty - hy) - rig.refAngle16;
        const int pa = ((par.angle + 128) & 255) - 128;
        const int local = pvClamp<int>(((th16 + 8) >> 4) - pa, -kLegMaxAngle, kLegMaxAngle);
        const int aw = pa + local;
        // Attachment such that the rotated paw stands exactly on the target.
        fx cx, cy;
        rotateFx(rig.pawCx, rig.pawCy, aw, cx, cy);
        cy += ellipseHalfHeight(rig.pawRx, rig.pawRy, aw);
        fx lx, ly;
        rotateFx(tx - cx - par.x, ty - cy - par.y, -par.angle, lx, ly);
        fx dx = lx - r.x, dy = ly - r.y;
        // Decompose into compression along the leg axis and a small transverse remainder.
        fx ux, uy;
        rotateFx(0, kFxOne, local, ux, uy);
        fx along = static_cast<fx>((static_cast<int64_t>(dx) * ux + static_cast<int64_t>(dy) * uy) >> kFxShift);
        fx qx = dx - fxMul(along, ux), qy = dy - fxMul(along, uy);
        // Compress up to 55 % of the reach (into the body), stretch up to 20 % (at most 0.8 px:
        // the attachment sits deep enough in the body, the leg stays attached).
        along = pvClamp<fx>(along, -mul256(rig.reach, 140), pvMin<fx>(mul256(rig.reach, 51), T(8)));
        qx = pvClamp<fx>(qx, -T(2), T(2));
        qy = pvClamp<fx>(qy, -T(2), T(2));
        dx = fxMul(along, ux) + qx;
        dy = fxMul(along, uy) + qy;
        Bone& p = s.pose(rig.bone);
        p.x = static_cast<int16_t>(pvClamp<fx>(r.x + dx, -32767, 32767));
        p.y = static_cast<int16_t>(pvClamp<fx>(r.y + dy, -32767, 32767));
        p.angle = static_cast<int16_t>(r.angle + local);
    }
}

// ---- Locomotor ---------------------------------------------------------------------------

void Locomotor::reset() {
    weight_ = 0;
    on_ = false;
    gA_ = gB_ = 0;
    blend_ = 256;
    forced_ = -1;
    vTarget_ = v_ = vRem_ = 0;
    phase_ = 0;
    travel_ = 0;
    travelRem_ = 0;
    periodMs_ = 0;
    for (Leg& l : legs_) l = Leg{0, 0, 0, 0, 0, 0, 1};
    flight_ = false;
    dy1_ = dy2_ = 0;
    earKick_ = 0;
    accel_ = 0;
    pose_ = LocoPose{};
    pose_.tailKeep = 256;
}

void Locomotor::setTarget(int32_t speed, int gait) {
    vTarget_ = speed > 0 ? speed : 0;
    forced_ = static_cast<int8_t>(gait);
    if (vTarget_ == 0) return;
    if (!active()) {
        // Start from standing: paws on the rest position, phase from the beginning.
        phase_ = 0;
        v_ = 0;
        vRem_ = 0;
        const uint8_t g = static_cast<uint8_t>(gait >= 0 ? gait : static_cast<int>(GaitId::Walk));
        gA_ = gB_ = g;
        blend_ = 256;
        for (Leg& l : legs_) l = Leg{0, 0, 0, 0, travel_, 0, 2};
        dy1_ = dy2_ = 0;
    }
    on_ = true;
}

void Locomotor::stopNow() {
    const uint32_t tr = travel_, rem = travelRem_;
    reset();
    travel_ = tr;
    travelRem_ = rem;
}

void Locomotor::startAt(int g, int32_t v) {
    reset();
    on_ = true;
    weight_ = 256;
    gA_ = gB_ = static_cast<uint8_t>(g);
    blend_ = 256;
    forced_ = static_cast<int8_t>(g);
    v_ = vTarget_ = v;
    for (Leg& l : legs_) l = Leg{0, 0, 0, 0, 0, 0, 2};
}

void Locomotor::chooseGait(const LocoTuning& t) {
    const int walk = static_cast<int>(GaitId::Walk);
    int want;
    if (forced_ >= 0) {
        want = forced_;
    } else if (gB_ == walk && v_ >= t.fastUp) {
        want = t.fastGait;
    } else if (gB_ != walk && v_ <= t.fastDown) {
        want = walk;
    } else {
        want = gB_;
    }
    if (!(t.present & (1u << want))) want = t.fastGait;
    if (want == gB_) return;
    if (want == gA_ && blend_ < 256) {
        gA_ = gB_;
        gB_ = static_cast<uint8_t>(want);
        blend_ = 256 - blend_;
        return;
    }
    if (blend_ >= 128) gA_ = gB_;
    gB_ = static_cast<uint8_t>(want);
    blend_ = 0;
}

void Locomotor::step(const LocomotionDef& def, const LocoTuning& t) {
    if (!active()) {
        earKick_ = 0;
        accel_ = 0;
        pose_.weight = 0;
        return;
    }
    // Speed: target value limited to the capability of the gait, acceleration per step.
    const int cap = forced_ >= 0 ? forced_ : t.fastGait;
    const int32_t vt = pvMin<int32_t>(vTarget_, t.vMax[cap]);
    const int32_t acc = t.accel * static_cast<int32_t>(kLocoStepMs) + vRem_;
    const int32_t dv = acc / 1000;
    vRem_ = acc % 1000;
    if (v_ < vt) {
        v_ = pvMin(vt, v_ + dv);
    } else if (v_ > vt) {
        v_ = pvMax(vt, v_ - dv);
    }
    if (v_ == vt) vRem_ = 0;
    chooseGait(t);
    constexpr int32_t kW = static_cast<int32_t>(256 * kLocoStepMs / kLocoFadeMs);
    constexpr int32_t kB = static_cast<int32_t>(256 * kLocoStepMs / kGaitBlendMs);
    weight_ = on_ ? pvMin(256, weight_ + kW) : pvMax(0, weight_ - kW);
    blend_ = pvMin(256, blend_ + kB);

    GaitParams P;
    if (gA_ != gB_ && blend_ < 256) {
        GaitParams pa, pb;
        gaitParams(def, t, gA_, pa);
        gaitParams(def, t, gB_, pb);
        blendGait(pa, pb, smoothQ8(blend_), P);
    } else {
        gaitParams(def, t, gB_, P);
    }

    // Cadence: stride grows with speed up to A, above that the frequency.
    const fx A = P.stride;
    int32_t T = P.tMax;
    fx aEff = 0;
    if (v_ > 0 && A > 0 && P.df > 0) {
        const int64_t tn = static_cast<int64_t>(2) * A * 1000 * 65536 / (static_cast<int64_t>(v_) * P.df);
        T = static_cast<int32_t>(pvClamp<int64_t>(tn, P.tMin, P.tMax));
        aEff = static_cast<fx>(pvMin<int64_t>(A, static_cast<int64_t>(v_) * P.df * T / (2000LL * 65536)));
    } else if (vTarget_ == 0) {
        T = P.tMin;  // settling at standstill: short, quick steps onto the rest position
    }
    periodMs_ = T;
    const int32_t e = A > 0 ? pvClamp<int32_t>(aEff * 256 / A, 0, 256) : 0;
    // Flight and dips are at full size from half effort: a slow hop is shorter,
    // but not flatter.
    const int32_t eJump = pvMin<int32_t>(256, 2 * e);

    // Settling: target 0 and standstill -> first all paws stand on the rest position, then
    // the locomotion fades out.
    bool frozen = false;
    if (vTarget_ == 0 && v_ == 0) {
        bool settled = true;
        // 1/8 px: the last swing step lands just short of the rest position; the fade-out takes
        // the remainder (paw onto the rest position, invisible).
        for (const Leg& l : legs_) settled = settled && l.stance != 2 && absI(l.x) <= kFxOne / 8 && l.lift == 0;
        if (settled) on_ = false;
        frozen = !on_;
    }
    const uint32_t inc = static_cast<uint32_t>((static_cast<uint64_t>(1) << 32) * kLocoStepMs / static_cast<uint32_t>(T));
    if (!frozen) phase_ += inc;

    // Phase offset per leg: follows the target gait only in the swing phase, at most by
    // half the phase speed. This way the leg phase never runs backward, and a
    // stance phase is never lengthened by the gait change (the paw would otherwise stay
    // far behind).
    {
        GaitParams pt;
        if (gA_ != gB_ && blend_ < 256) gaitParams(def, t, gB_, pt);
        const GaitParams& target = (gA_ != gB_ && blend_ < 256) ? pt : P;
        const int32_t maxD = pvMax<int32_t>(1, static_cast<int32_t>(inc >> 17));
        for (int i = 0; i < kLegs; ++i) {
            Leg& l = legs_[i];
            if (l.stance == 2) {
                l.off = target.off[i];
            } else if (!l.stance) {
                const int32_t d = pvClamp<int32_t>(((target.off[i] - l.off + 32768) & 0xFFFF) - 32768, -maxD, maxD);
                l.off = (l.off + d) & 0xFFFF;
            }
            P.off[i] = l.off;
        }
        deriveGait(P);
    }

    // Ground distance (exact: remainder in 1/256000 px).
    const int32_t f = flight_ ? P.fFlight : P.fGround;
    const uint64_t tr = static_cast<uint64_t>(travelRem_) + static_cast<uint64_t>(v_) * kLocoStepMs * static_cast<uint32_t>(f);
    travel_ += static_cast<uint32_t>(tr / 256000u);
    travelRem_ = static_cast<uint32_t>(tr % 256000u);

    // Legs: stance holds the paw fixed on the ground, swing carries it forward.
    const int32_t ph16 = static_cast<int32_t>(phase_ >> 16);
    bool anyStance = false;
    int32_t since = 65536, remain = 65536;
    for (int i = 0; i < kLegs; ++i) {
        // Leg phase: 0 at touchdown; leg i touches down at gait phase off_i.
        const int32_t duty = P.duty[i < 2 ? 0 : 1];
        const int32_t psi = (ph16 - legs_[i].off) & 0xFFFF;
        const bool st = psi < duty;
        Leg& l = legs_[i];
        if (l.stance == 2) {
            l.x = l.xTD = l.xLO = 0;
            l.lift = 0;
            l.travelTD = travel_;
            l.stance = st ? 1 : 0;
        }
        if (st) {
            if (!l.stance) {
                l.xTD = l.x;
                l.travelTD = travel_;
            }
            l.x = l.xTD - static_cast<fx>(travel_ - l.travelTD);
            l.lift = 0;
            anyStance = true;
        } else {
            if (l.stance) l.xLO = l.xTD - static_cast<fx>(travel_ - l.travelTD);
            const int32_t s16 = duty < 65536 ? static_cast<int32_t>(static_cast<int64_t>(psi - duty) * 65536 / (65536 - duty)) : 0;
            l.x = l.xLO + mul256(aEff - l.xLO, smoothQ8(s16 >> 8));
            const int32_t span = absI(aEff - l.xLO);
            const int32_t k = A > 0 ? pvMin<int32_t>(256, static_cast<int32_t>(static_cast<int64_t>(span) * 256 / A)) : 0;
            l.lift = static_cast<fx>((static_cast<int64_t>(mul256(P.lift, k)) * sin16(s16 / 2)) >> 14);
            since = pvMin(since, psi - duty);
            remain = pvMin(remain, 65536 - psi);
        }
        l.stance = st ? 1 : 0;
    }
    flight_ = !anyStance;

    // Body: bobbing, dips, flight parabola; pitching, head, tail, ears.
    int32_t dy = mul256(P.bob, e) * (16384 - cos16(2 * (ph16 - P.bobPhase))) / 32768;
    for (int k = 0; k < 2; ++k) {
        const int32_t half = P.dipWidth[k] / 2;
        if (half <= 0) continue;
        const int32_t d = ((ph16 - P.dipPhase[k] + 32768) & 0xFFFF) - 32768;
        if (d <= -half || d >= half) continue;
        const int32_t bump = (16384 + cos16(static_cast<int32_t>(static_cast<int64_t>(d) * 32768 / half))) / 2;
        dy += static_cast<int32_t>((static_cast<int64_t>(mul256(P.dipDepth[k], eJump)) * bump) >> 14);
    }
    if (flight_ && since + remain > 0) {
        const int64_t s = static_cast<int64_t>(since) * 65536 / (since + remain);
        const int32_t arc = static_cast<int32_t>((s * (65536 - s)) >> 16);  // 4 s (1 - s), Q14
        dy -= static_cast<int32_t>((static_cast<int64_t>(mul256(P.flight, eJump)) * arc) >> 14);
    }
    // Wings: raise in the flight phase (sine arc) and flap twice.
    int32_t wing = 0;
    if (flight_ && since + remain > 0) {
        const int32_t s = static_cast<int32_t>(static_cast<int64_t>(since) * 65536 / (since + remain));
        const int32_t rise = sin16(s / 2);
        wing = static_cast<int32_t>((static_cast<int64_t>(rise) * (16 * (64 + ((22 * sin16(2 * s)) >> 14)))) >> 14);
        wing = mul256(wing, eJump);
    }
    const int32_t pitch = static_cast<int32_t>((static_cast<int64_t>(mul256(P.pitch16, e)) * sin16(ph16 - P.pitchPhase)) >> 14);
    const int32_t nod = static_cast<int32_t>((static_cast<int64_t>(mul256(P.nod16, e)) * sin16(2 * (ph16 - P.nodPhase))) >> 14);
    const int32_t sw = sin16(ph16 - P.tailPhase);
    const int32_t sw2 = sin16(ph16 - P.tailPhase - 6554);  // tip lags behind

    const int32_t w = smoothQ8(weight_);
    const int32_t accY = dy - 2 * dy1_ + dy2_;
    dy2_ = dy1_;
    dy1_ = dy;
    earKick_ = mul256(-accY * kEarAccelGain * t.earSign, w);
    accel_ = mul256(accY, w);

    pose_.weight = w;
    pose_.bodyDy = dy;
    pose_.bodyAngle16 = pitch;
    pose_.headAngle16 = nod - mul256(pitch, P.headLevel);
    pose_.tailBase16 = mul256(P.tailLift16 + static_cast<int32_t>((static_cast<int64_t>(P.tailSwing16) * sw) >> 14), e);
    pose_.tailMid16 = mul256(P.tailLift16 / 2 + static_cast<int32_t>((static_cast<int64_t>(P.tailSwing16 * 3 / 4) * sw2) >> 14), e);
    pose_.earTarget16 = mul256(P.earBack16, eJump) * t.earSign;  // laid back while jumping
    pose_.tailKeep = P.tailKeep;
    pose_.wing16 = wing;
    for (int i = 0; i < kLegs; ++i) {
        pose_.footX[i] = legs_[i].x;
        pose_.footLift[i] = legs_[i].lift;
    }
}

uint32_t Locomotor::stateHash() const {
    uint32_t h = 0x10C0u;
    auto add = [&h](uint32_t v) { h = hashCombine(h, v); };
    add(static_cast<uint32_t>(weight_));
    add((on_ ? 1u : 0u) | (flight_ ? 2u : 0u));
    add(gA_ | (gB_ << 8) | (static_cast<uint32_t>(static_cast<uint8_t>(forced_)) << 16));
    add(static_cast<uint32_t>(blend_));
    add(static_cast<uint32_t>(vTarget_));
    add(static_cast<uint32_t>(v_));
    add(static_cast<uint32_t>(vRem_));
    add(phase_);
    add(travel_);
    add(travelRem_);
    for (const Leg& l : legs_) {
        add(static_cast<uint32_t>(l.x));
        add(static_cast<uint32_t>(l.lift));
        add(static_cast<uint32_t>(l.xTD));
        add(static_cast<uint32_t>(l.xLO));
        add(l.travelTD);
        add(static_cast<uint32_t>(l.off));
        add(l.stance);
    }
    add(static_cast<uint32_t>(dy1_));
    add(static_cast<uint32_t>(dy2_));
    return h;
}

}  // namespace luxel
