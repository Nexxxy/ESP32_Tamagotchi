// LUXEL - procedural animation (see LUXEL/Animation.h).

#include "LUXEL/Animation.h"

#include "LUXEL/Species.h"

namespace luxel {

namespace {

constexpr int B(QuadBone b) {
    return static_cast<int>(b);
}

// Limits of the quadrupeds relative to the rest pose. Torso and head only shift by
// whole pixels (snap): silhouette and fur pattern then move together, nothing
// "swims". Rotated parts (head, ears, tail) keep subpixel precision via the angle.
constexpr BoneLimit kQuadLimits[kMaxBones] = {
    {0, 0, 0, 0},         // Root
    {-10, 10, T(50), 1},  // Body (idle: +-1 angle; locomotion: nodding, bobbing, flight)
    {-4, 4, T(10), 1},    // Chest
    {-12, 12, T(12), 1},  // Head
    {0, 0, T(10), 1},     // Snout (nose twitch: whole pixel)
    {-30, 30, 0, 0},      // EarFar
    {-30, 30, 0, 0},      // EarNear
    {-36, 36, 0, 0},      // TailBase
    {-40, 40, 0, 0},      // TailMid
    {0, 0, 0, 0},         // LegFarBack (anchored; locomotion: solveLegs, not the mixer)
    {0, 0, 0, 0},         // LegNearBack
    {0, 0, 0, 0},         // LegFarFront
    {0, 0, 0, 0},         // LegNearFront
    {0, 0, 0, 0},        {0, 0, 0, 0}, {0, 0, 0, 0},
};

// Birds: like the quadrupeds, plus the wings (+ = backward and up, flight).
constexpr BoneLimit kBirdLimits[kMaxBones] = {
    kQuadLimits[0],  kQuadLimits[1], kQuadLimits[2], kQuadLimits[3],  kQuadLimits[4],  kQuadLimits[5],  kQuadLimits[6],
    kQuadLimits[7],  kQuadLimits[8], kQuadLimits[9], kQuadLimits[10], kQuadLimits[11], kQuadLimits[12], {-8, 110, 0, 0},  // WingFar
    {-8, 110, 0, 0},                                                                                                      // WingNear
    {0, 0, 0, 0},
};

// Ear spring per ear shape: stiffness k, damping c (/256 per step), kick (/256 of the
// target amplitude as velocity), trailing of head rotation (/256), twitch direction
// (+ = clockwise: hanging ear swings backward; erect ear tips backward
// with -).
struct EarSpring {
    uint8_t k, c, kick, lag;
    int8_t sign;
};
constexpr EarSpring kEarSprings[static_cast<int>(EarShape::Count)] = {
    {16, 40, 92, 210, 1},    // Floppy: soft, pronounced trailing
    {44, 86, 120, 50, -1},   // Erect: stiff, short twitch
    {28, 60, 100, 130, -1},  // Button
    {22, 52, 110, 150, -1},  // Long: long and soft, tips backward, trails
};

// Nose twitching: per twitch kNoseUp steps up, kNoseDown down (together 128 ms, visible at
// 15 FPS), 2..4 twitches per sequence.
constexpr uint32_t kNoseUp = 4;
constexpr uint32_t kNoseDown = 4;

constexpr uint32_t kBlinkHalf1 = 3;   // steps half closed (48 ms)
constexpr uint32_t kBlinkClosed = 6;  // closed (96 ms, longer than a 15 FPS frame)
constexpr uint32_t kBlinkHalf2 = 3;
constexpr uint32_t kBlinkSteps = kBlinkHalf1 + kBlinkClosed + kBlinkHalf2;

constexpr int32_t kBreathDepthMax = 384;  // deep breath (sigh), /256

// Own PCG streams per channel (order of draws independent per channel).
enum Stream : uint32_t {
    kStreamTune = 0x7E11u,
    kStreamBreath = 0xB4EAu,
    kStreamTail = 0x7A11u,
    kStreamBlink = 0xB11Cu,
    kStreamEar = 0xEA25u,
    kStreamHead = 0x4EADu,
    kStreamPosture = 0x9057u,
    kStreamNose = 0x405Eu,
    kStreamFollow = 0xF011u,
};

// Follow-through springs (stiffness K and damping C per step in /256, kicks in 1/256 units, maximum deflection).
// Tail: trails the head turns and the torso acceleration of the gait; wings (birds): ruffle with the head and flutter; squash: torso grow.
constexpr int32_t kTailK = 12, kTailC = 30, kTailMax = 6 * 256;
constexpr int32_t kTailHeadKick = 40;  // per 1/16 angle unit of head rotation per step
constexpr int32_t kTailAccelKick = 3;  // per Q8.8 px/step^2 of torso acceleration
constexpr int32_t kWingK = 20, kWingC = 44, kWingMax = 4 * 256;
constexpr int32_t kWingHeadKick = 56;
constexpr int32_t kWingAccelKick = 2;
constexpr int32_t kSquashK = 40, kSquashC = 72;
constexpr int32_t kSquashMax = 7 * kFxOne / 10;  // 0.7 px of torso radius
constexpr int32_t kSquashDiv = 2;                // torso acceleration / this = velocity kick


uint32_t msSteps(uint32_t ms) {
    return (ms + kAnimStepMs / 2) / kAnimStepMs;
}

int32_t lerpI(int32_t a, int32_t b, int t255) {
    return fxLerp(a, b, t255);
}

int32_t scale256(int32_t v, int s) {
    return static_cast<int32_t>((static_cast<int64_t>(v) * s) >> 8);
}

int32_t clampI(int32_t v, int32_t lo, int32_t hi) {
    return pvClamp<int32_t>(v, lo, hi);
}

// Breath curve 0..16384: inhaling faster (40 % of the period) than exhaling.
int32_t breathShape(uint32_t phase) {
    const int32_t p = static_cast<int32_t>(phase >> 16);  // 0..65535
    constexpr int32_t kIn = 26214;                        // 0.4
    int32_t q;
    if (p < kIn) {
        q = p * 32768 / kIn;
    } else {
        q = 32768 + (p - kIn) * 32768 / (65536 - kIn);
    }
    const int32_t c = sinQ14Phase(static_cast<uint16_t>(q + 16384));  // cos
    return (16384 - c) / 2;
}

bool isTailBone(int b) {
    return b == B(QuadBone::TailBase) || b == B(QuadBone::TailMid);
}
bool isHeadChainBone(int b) {
    return b == B(QuadBone::Chest) || b == B(QuadBone::Head) || b == B(QuadBone::Snout) || b == B(QuadBone::EarFar) || b == B(QuadBone::EarNear);
}

}  // namespace

// ---- PoseDelta, limits, mixer helpers --------------------------------------------------

void PoseDelta::clear() {
    for (int i = 0; i < kMaxBones; ++i) bone[i] = BoneDelta{0, 0, 0, 0};
}

void PoseDelta::addScaled(const PoseDelta& d, int w) {
    for (int i = 0; i < kMaxBones; ++i) {
        bone[i].dx += scale256(d.bone[i].dx, w);
        bone[i].dy += scale256(d.bone[i].dy, w);
        bone[i].angle16 += scale256(d.bone[i].angle16, w);
        bone[i].grow += scale256(d.bone[i].grow, w);
    }
}

const BoneLimit* boneLimits(SkeletonFamily f) {
    return f == SkeletonFamily::Bird ? kBirdLimits : kQuadLimits;
}

void applyPose(Skeleton& s, const PoseDelta& d, SkeletonFamily family) {
    const BoneLimit* lim = boneLimits(family);
    for (int i = 0; i < s.count(); ++i) {
        const Bone& r = s.rest(i);
        Bone& p = s.pose(i);
        const BoneDelta& b = d.bone[i];
        const BoneLimit& l = lim[i];
        const int32_t ang = clampI((b.angle16 + 8) >> 4, l.minAngle, l.maxAngle);
        int32_t dx = clampI(b.dx, -l.maxShift, l.maxShift);
        int32_t dy = clampI(b.dy, -l.maxShift, l.maxShift);
        if (l.snap) {
            dx = ((dx + kFxHalf) >> kFxShift) << kFxShift;  // round to whole pixels
            dy = ((dy + kFxHalf) >> kFxShift) << kFxShift;
        }
        p.parent = r.parent;
        p.angle = static_cast<int16_t>(r.angle + ang);
        p.x = static_cast<int16_t>(clampI(r.x + dx, -32767, 32767));
        p.y = static_cast<int16_t>(clampI(r.y + dy, -32767, 32767));
        p.grow = static_cast<int16_t>(clampI(r.grow + b.grow, -T(5), T(12)));
    }
}

void blendPose(const PoseDelta& a, const PoseDelta& b, int t, PoseDelta& out) {
    t = pvClamp(t, 0, 256);
    for (int i = 0; i < kMaxBones; ++i) {
        const BoneDelta& x = a.bone[i];
        const BoneDelta& y = b.bone[i];
        out.bone[i].dx = x.dx + scale256(y.dx - x.dx, t);
        out.bone[i].dy = x.dy + scale256(y.dy - x.dy, t);
        out.bone[i].angle16 = x.angle16 + scale256(y.angle16 - x.angle16, t);
        out.bone[i].grow = x.grow + scale256(y.grow - x.grow, t);
    }
}

uint32_t phaseIncrement(uint32_t periodMs) {
    if (periodMs < kAnimStepMs) periodMs = kAnimStepMs;
    return static_cast<uint32_t>((static_cast<uint64_t>(1) << 32) * kAnimStepMs / periodMs);
}

int32_t Tween::value(uint32_t now) const {
    const uint32_t t = now - start;
    if (t >= dur) return to;
    const int32_t t256 = static_cast<int32_t>((static_cast<uint64_t>(t) * 256) / dur);
    return from + static_cast<int32_t>((static_cast<int64_t>(to - from) * smoothQ8(t256)) >> 8);
}

void Tween::set(int32_t v) {
    from = to = v;
    start = 0;
    dur = 1;
}

void Tween::retarget(int32_t target, uint32_t now, uint32_t durSteps) {
    from = value(now);
    to = target;
    start = now;
    dur = durSteps ? durSteps : 1;
}

// ---- Animator ---------------------------------------------------------------------------

Animator::Animator()
    : family_(SkeletonFamily::Quadruped),
      seed_(0),
      envelope_{0, 0, 0, 0},
      anim_(AnimationId::Idle),
      emotion_(Emotion::Neutral),
      emotionIntensity_(0),
      acc_(0),
      steps_(0),
      rngBreath_(0, kStreamBreath),
      rngTail_(0, kStreamTail),
      rngBlink_(0, kStreamBlink),
      rngEar_(0, kStreamEar),
      rngHead_(0, kStreamHead),
      rngPosture_(0, kStreamPosture),
      rngFollow_(0, kStreamFollow),
      rngNose_(0, kStreamNose) {
    for (Tween& w : weight_) w.set(256);
    tune_ = IdleTuning{};
    tune_.tailScale = tune_.headScale = tune_.earScale = tune_.bodyScale = 256;
    ltune_ = LocoTuning{};
    locoDef_ = &speciesDef(SpeciesId::Dog).loco;
    locoEnvelope_ = FxBox{0, 0, 0, 0};
    reset();
}

void Animator::setup(const PetDNA& dna, const Anatomy& a) {
    const SpeciesDef& sp = speciesDef(dna.species);
    const IdleAnimDef& d = sp.idle;
    family_ = sp.family;
    seed_ = deriveSeed(dna.seed, SeedSalt::Behavior);
    Pcg32 rng(seed_, kStreamTune);
    const int sc = a.scale256;
    IdleTuning t{};

    // Breathing: sturdy dogs breathe more slowly; personal spread +-5 %.
    const int32_t breathMs = lerpI(d.breathPeriodMs[0], d.breathPeriodMs[1], dna.bodySize);
    t.breathInc = phaseIncrement(static_cast<uint32_t>(breathMs * (256 + rng.range(-12, 12)) / 256));
    t.breathGrow = fxScale(d.breathGrow, sc);
    t.breathLift = fxScale(d.breathLift, sc);
    t.breathJitter = d.breathJitter;

    // Tail: liveliness from temperament (+- personal spread).
    const int L = pvClamp<int>(dna.temperament + rng.range(-24, 24), 0, 255);
    t.liveliness = static_cast<uint8_t>(L);
    const uint8_t ts = static_cast<uint8_t>(dna.tailShape) < static_cast<uint8_t>(TailShape::Count) ? static_cast<uint8_t>(dna.tailShape) : 0;
    const int shapeAmp = d.tailShapeAmp[ts];
    t.wagIncCalm = phaseIncrement(static_cast<uint32_t>(lerpI(d.wagPeriodMs[0], d.wagPeriodMs[1], L / 3)));
    t.wagIncLively = phaseIncrement(static_cast<uint32_t>(lerpI(d.wagPeriodMs[0], d.wagPeriodMs[1], 128 + L / 2)));
    t.wagAmpCalm16 = scale256(lerpI(d.wagAmp[0], d.wagAmp[1], L / 3) * 16, shapeAmp);
    t.wagAmpLively16 = scale256(lerpI(d.wagAmp[0], d.wagAmp[1], 128 + L / 2) * 16, shapeAmp);
    t.wagMax16 = t.wagAmpLively16 * 5 / 4;
    t.wagLag = d.wagLag;
    t.wagBurst[0] = d.wagBurstMs[0];
    t.wagBurst[1] = d.wagBurstMs[1];

    // Blinking, ears.
    t.blink[0] = d.blinkMs[0];
    t.blink[1] = d.blinkMs[1];
    t.doubleBlink = d.doubleBlink;
    t.earTwitch[0] = d.earTwitchMs[0];
    t.earTwitch[1] = d.earTwitchMs[1];
    t.earTwitch16 = d.earTwitchAmp * 16;
    t.earMax16 = t.earTwitch16 * 3 / 2;
    const uint8_t es = static_cast<uint8_t>(dna.earShape) < static_cast<uint8_t>(EarShape::Count) ? static_cast<uint8_t>(dna.earShape) : 0;
    const EarSpring& spring = kEarSprings[es];
    t.earK = spring.k;
    t.earC = spring.c;
    t.earKick = spring.kick;
    t.earLag = spring.lag;
    t.earSign = spring.sign;

    // Head: curious dogs (high personality) look around more often.
    t.headEvent[0] = d.headEventMs[0];
    t.headEvent[1] = static_cast<uint16_t>(d.headEventMs[1] - (d.headEventMs[1] - d.headEventMs[0]) * dna.personality / 512);
    t.headTurn16 = d.headTurnAmp * 16;
    t.swayInc = phaseIncrement(static_cast<uint32_t>(d.headSwayMs * (256 + rng.range(-20, 20)) / 256));
    t.swayAmp16 = d.headSwayAmp16;
    for (int i = 0; i < 4; ++i) t.headWeights[i] = d.headEventWeights[i];
    t.noseTwitch[0] = d.noseTwitchMs[0];
    t.noseTwitch[1] = d.noseTwitchMs[1];
    t.noseAmp = d.noseTwitchAmp;

    t.posture[0] = d.postureMs[0];
    t.posture[1] = d.postureMs[1];
    t.postureTilt16 = d.postureTilt * 16;

    t.tailScale = t.headScale = t.earScale = t.bodyScale = 256;
    tune_ = t;

    computeEnvelope(a);
    setupLoco(sp, a);
    reset();
    for (Tween& w : weight_) w.set(w.to);
}

void Animator::reset() {
    acc_ = 0;
    steps_ = 0;
    rngBreath_ = Pcg32(seed_, kStreamBreath);
    rngTail_ = Pcg32(seed_, kStreamTail);
    rngBlink_ = Pcg32(seed_, kStreamBlink);
    rngEar_ = Pcg32(seed_, kStreamEar);
    rngHead_ = Pcg32(seed_, kStreamHead);
    rngPosture_ = Pcg32(seed_, kStreamPosture);
    rngNose_ = Pcg32(seed_, kStreamNose);

    breathPhase_ = 0;
    breathIncNow_ = tune_.breathInc;
    breathDepth_ = 256;

    wagPhase_ = 0;
    wagAmp16_.set(0);
    wagInc_.set(static_cast<int32_t>(tune_.wagIncCalm >> 8));
    nextWagBurst_ = 0;

    // The first events come early (within ~3 s): a freshly shown creature
    // looks alive immediately; afterwards the intervals of the species apply.
    blinking_ = false;
    pendingDouble_ = false;
    blinkStart_ = 0;
    blinkCount_ = 0;
    nextBlink_ = msSteps(static_cast<uint32_t>(rngBlink_.range(600, 3000)));

    ear_[0] = Ear{0, 0};
    ear_[1] = Ear{0, 0};
    secondTwitch_ = 0;
    secondTwitchMask_ = 0;
    lastHead16_ = 0;
    nextTwitch_ = msSteps(static_cast<uint32_t>(rngEar_.range(800, 3500)));

    swayPhase_ = 0;
    headStart_ = 0;
    headIn_ = headHold_ = headOut_ = 0;
    headTurn16_ = headDx_ = headDy_ = 0;
    nextHead_ = msSteps(static_cast<uint32_t>(rngHead_.range(1000, 3500)));

    postureTilt16_.set(0);
    nextPosture_ = msSteps(static_cast<uint32_t>(rngPosture_.range(3000, pvMax<int>(tune_.posture[1], 3001))));

    tailS_ = Spring{0, 0};
    wingS_[0] = wingS_[1] = Spring{0, 0};
    squashS_ = Spring{0, 0};
    rngFollow_ = Pcg32(seed_, kStreamFollow);
    nextFlutter_ = msSteps(static_cast<uint32_t>(rngFollow_.range(2500, 7000)));

    // Nose twitching only for species with a stroke (own stream: the other channels stay the same).
    noseStart_ = 0;
    noseCount_ = 0;
    nextNose_ = (tune_.noseAmp != 0) ? msSteps(static_cast<uint32_t>(rngNose_.range(400, 2400))) : 0xFFFFFFFFu;

    loco_.reset();
}

int Animator::resolveGait(AnimationId id) const {
    int g = static_cast<int>(GaitId::Walk);
    if (id == AnimationId::Run) g = static_cast<int>(GaitId::Run);
    if (id == AnimationId::Hop) g = static_cast<int>(GaitId::Hop);
    if (!(ltune_.present & (1u << g))) g = ltune_.fastGait;
    return g;
}

void Animator::setAnimation(AnimationId id, uint32_t fadeMs) {
    anim_ = id;
    const int target = (id == AnimationId::None) ? 0 : 256;
    for (int c = 0; c < kAnimChannels; ++c) setChannelWeight(static_cast<AnimChannel>(c), target, fadeMs);
    switch (id) {
        case AnimationId::None:
            loco_.stopNow();
            break;
        case AnimationId::Walk:
        case AnimationId::Run:
        case AnimationId::Hop: {
            const int g = resolveGait(id);
            int32_t v = loco_.targetSpeed();
            if (v <= 0 || v > ltune_.vMax[g]) v = ltune_.cruise[g];
            loco_.setTarget(v, g);
            break;
        }
        case AnimationId::Idle:
        default:
            loco_.setTarget(0, -1);
            break;
    }
}

AnimationId Animator::animation() const {
    if (anim_ == AnimationId::None) return AnimationId::None;
    if (!loco_.active()) return AnimationId::Idle;
    switch (static_cast<GaitId>(loco_.dominantGait())) {
        case GaitId::Run:
            return AnimationId::Run;
        case GaitId::Hop:
            return AnimationId::Hop;
        case GaitId::Walk:
        default:
            return AnimationId::Walk;
    }
}

void Animator::setMovementSpeed(fx v) {
    if (anim_ == AnimationId::None) setAnimation(AnimationId::Idle);
    anim_ = AnimationId::Idle;  // the gait follows the speed
    loco_.setTarget(pvClamp<int32_t>(v, 0, ltune_.vMax[ltune_.fastGait]), -1);
}

fx Animator::gaitCruise(AnimationId id) const {
    return ltune_.cruise[resolveGait(id)];
}
fx Animator::gaitMaxSpeed(AnimationId id) const {
    return ltune_.vMax[resolveGait(id)];
}

void Animator::applyLegs(Skeleton& s) const {
    const LocoPose& p = loco_.pose();
    if (!loco_.active() || p.weight <= 0) {
        s.setAnchorsActive(true);
        return;
    }
    s.setAnchorsActive(false);
    solveLegs(s, ltune_, p.footX, p.footLift, p.weight);
}

void Animator::setChannelWeight(AnimChannel c, int w256, uint32_t fadeMs) {
    const int i = static_cast<int>(c);
    if (i < 0 || i >= kAnimChannels) return;
    w256 = pvClamp(w256, 0, 256);
    if (fadeMs == 0) {
        weight_[i].set(w256);
    } else {
        weight_[i].retarget(w256, steps_, msSteps(fadeMs));
    }
}

int Animator::channelWeight(AnimChannel c) const {
    const int i = static_cast<int>(c);
    if (i < 0 || i >= kAnimChannels) return 0;
    return weight_[i].value(steps_);
}

int Animator::update(uint32_t dtMs) {
    if (dtMs > 60000u) dtMs = 60000u;  // against overflow of the accumulator
    acc_ += dtMs;
    uint32_t n = acc_ / kAnimStepMs;
    if (n > static_cast<uint32_t>(kAnimMaxSteps)) {
        n = kAnimMaxSteps;
        acc_ %= kAnimStepMs;  // backlog is discarded (no catching up)
    } else {
        acc_ -= n * kAnimStepMs;
    }
    for (uint32_t i = 0; i < n; ++i) step();
    return static_cast<int>(n);
}

int32_t Animator::emotionTail256() const {
    switch (emotion_) {
        case Emotion::Happy:
            return 256 + emotionIntensity_ / 2;
        case Emotion::Calm:
            return 256 - emotionIntensity_ / 2;
        case Emotion::Neutral:
        default:
            return 256;
    }
}

int32_t Animator::earKick256() const {
    return tune_.earSign * scale256(tune_.earTwitch16 * 16, tune_.earKick);
}

int32_t Animator::headAngle16() const {
    int32_t a = scale256(tune_.swayAmp16, phaseSin(swayPhase_) >> 6);  // sin Q14 -> /256
    const uint32_t t = steps_ - headStart_;
    const uint32_t total = static_cast<uint32_t>(headIn_) + headHold_ + headOut_;
    if (total > 0 && t < total) {
        int32_t env;
        if (t < headIn_) {
            env = smoothQ8(static_cast<int32_t>(t * 256 / headIn_));
        } else if (t < static_cast<uint32_t>(headIn_) + headHold_) {
            env = 256;
        } else {
            env = 256 - smoothQ8(static_cast<int32_t>((t - headIn_ - headHold_) * 256 / headOut_));
        }
        a += scale256(headTurn16_, env);
    }
    return scale256(a, tune_.headScale);
}

void Animator::step() {
    ++steps_;
    const uint32_t now = steps_;

    // Breath: new duration and depth for each completed breath, a sigh now and then.
    {
        const uint32_t old = breathPhase_;
        uint64_t inc = breathIncNow_;
        if (emotion_ == Emotion::Happy) inc = inc * (256u + emotionIntensity_ / 4) / 256u;
        if (emotion_ == Emotion::Calm) inc = inc * (256u - emotionIntensity_ / 4) / 256u;
        breathPhase_ = old + static_cast<uint32_t>(inc);
        if (breathPhase_ < old) {
            const int j = tune_.breathJitter;
            breathIncNow_ =
                static_cast<uint32_t>(static_cast<uint64_t>(tune_.breathInc) * static_cast<uint32_t>(256 + rngBreath_.range(-j / 2, j / 2)) / 256u);
            breathDepth_ = 256 + rngBreath_.range(-j, j);
            if (rngBreath_.chance(20)) breathDepth_ = kBreathDepthMax;  // ~8 %: deep breath
        }
    }

    // Tail.
    if (now >= nextWagBurst_) planWagBurst();
    wagPhase_ += static_cast<uint32_t>(wagInc_.value(now)) << 8;

    // Blink.
    if (blinking_) {
        if (now - blinkStart_ >= kBlinkSteps) {
            blinking_ = false;
            planBlink();
        }
    } else if (now >= nextBlink_) {
        blinking_ = true;
        blinkStart_ = now;
        ++blinkCount_;
    }

    // Head (before the ears: floppy ears trail the head rotation), nose twitching.
    swayPhase_ += tune_.swayInc;
    if (now >= nextHead_) planHeadEvent();
    if (now >= nextNose_) planNoseTwitch();

    // Locomotion (before the ears: target and kick of the ear spring).
    loco_.step(*locoDef_, ltune_);

    // Ears.
    {
        // Under locomotion the spring swings around the gait's target (ears back) and
        // receives kicks from the torso acceleration (landing, take-off). If the animal stands,
        // both are 0 and the spring computes as before.
        const bool moving = loco_.active();
        const int32_t tgtX = moving ? scale256(loco_.pose().earTarget16 * 16, loco_.pose().weight) : 0;
        const int32_t kick = moving ? loco_.earKick() : 0;
        const int32_t h = headAngle16();
        const int32_t dHead = h - lastHead16_;
        lastHead16_ = h;
        if (now >= nextTwitch_) planEarTwitch();
        if (secondTwitch_ != 0 && now >= secondTwitch_) {
            for (int e = 0; e < 2; ++e) {
                if (secondTwitchMask_ & (1u << e)) ear_[e].v += earKick256() * 3 / 4;
            }
            secondTwitch_ = 0;
        }
        // Damped spring in 1/256 angle unit (fine enough: no dead zone from rounding).
        // In motion the ears only swing in half the window around the target (laid back).
        const int32_t maxX = moving ? tune_.earMax16 * 16 * (512 - loco_.pose().weight) / 512 : tune_.earMax16 * 16;
        for (Ear& e : ear_) {
            e.x -= scale256(dHead * 16, tune_.earLag);
            const int32_t acc = -((tune_.earK * (e.x - tgtX) + tune_.earC * e.v + 128) >> 8);
            e.v += acc + kick;
            e.x += e.v;
            if (e.x > tgtX + maxX) {
                e.x = tgtX + maxX;
                if (e.v > 0) e.v = 0;
            } else if (e.x < tgtX - maxX) {
                e.x = tgtX - maxX;
                if (e.v < 0) e.v = 0;
            }
        }
        stepFollow(dHead);
    }

    // Posture.
    if (now >= nextPosture_) planPosture();
}

// Secondary motion: damped springs that trail the primary motion. All integer, runs on the animation clock.
void Animator::stepFollow(int32_t dHead16) {
    const bool moving = loco_.active();
    const int32_t accel = moving ? loco_.bodyAccel() : 0;  // Q8.8 px/step^2 of the torso height
    const bool bird = family_ == SkeletonFamily::Bird;

    // Occasional flick of the tail and a flutter of the wings (own random stream).
    if (steps_ >= nextFlutter_) {
        const int32_t sign = rngFollow_.chance(128) ? 1 : -1;
        tailS_.v += sign * rngFollow_.range(110, 260);
        if (bird) {
            wingS_[0].v += rngFollow_.range(220, 420);
            wingS_[1].v += rngFollow_.range(220, 420);
        }
        nextFlutter_ = steps_ + msSteps(static_cast<uint32_t>(rngFollow_.range(3000, 9000)));
    }

    auto spring = [](Spring& sp, int32_t k, int32_t c, int32_t maxX) {
        const int32_t acc = -((k * sp.x + c * sp.v + 128) >> 8);
        sp.v += acc;
        sp.x += sp.v;
        if (sp.x > maxX) {
            sp.x = maxX;
            if (sp.v > 0) sp.v = 0;
        } else if (sp.x < -maxX) {
            sp.x = -maxX;
            if (sp.v < 0) sp.v = 0;
        }
    };

    // Tail: lags behind head turns and the vertical bounce of the gait.
    tailS_.v -= (dHead16 * 16 * kTailHeadKick) >> 8;
    tailS_.v += accel * kTailAccelKick;
    spring(tailS_, kTailK, kTailC, kTailMax);

    // Wings (birds): the shoulders move with the head and the bounce, and flutter now and then.
    if (bird) {
        for (int i = 0; i < 2; ++i) {
            wingS_[i].v += ((dHead16 < 0 ? -dHead16 : dHead16) * 16 * kWingHeadKick) >> 8;  // any turn lifts them a little
            wingS_[i].v += (accel < 0 ? -accel : accel) * kWingAccelKick;
            spring(wingS_[i], kWingK, kWingC, kWingMax);
        }
    }

    // Squash and stretch of the torso: wider at the lowest point of a step or a landing, slimmer while rising.
    squashS_.v -= accel / kSquashDiv;
    spring(squashS_, kSquashK, kSquashC, kSquashMax);
}

void Animator::planWagBurst() {
    const uint32_t now = steps_;
    const int L = tune_.liveliness;
    const int r = static_cast<int>(rngTail_.below(256));
    const int restP = 80 - L / 5;
    const int livelyP = 40 + L / 2;
    int32_t amp;
    uint32_t inc;
    if (r < restP) {
        // Pause: the tail only swings gently.
        amp = tune_.wagAmpCalm16 / 4;
        inc = tune_.wagIncCalm - tune_.wagIncCalm / 4;
    } else if (r < restP + livelyP) {
        amp = tune_.wagAmpLively16 * (224 + static_cast<int>(rngTail_.below(33))) / 256;
        inc = tune_.wagIncLively;
    } else {
        amp = tune_.wagAmpCalm16 * (224 + static_cast<int>(rngTail_.below(33))) / 256;
        inc = tune_.wagIncCalm;
    }
    wagAmp16_.retarget(amp, now, msSteps(700));
    wagInc_.retarget(static_cast<int32_t>(inc >> 8), now, msSteps(900));
    // First mood short: a freshly shown creature does not stay motionless for seconds.
    const bool first = (nextWagBurst_ == 0);
    const int32_t lo = first ? 800 : tune_.wagBurst[0];
    const int32_t hi = first ? 2000 : tune_.wagBurst[1];
    nextWagBurst_ = now + msSteps(static_cast<uint32_t>(rngTail_.range(lo, hi)));
}

void Animator::planBlink() {
    if (pendingDouble_) {
        pendingDouble_ = false;
        nextBlink_ = blinkStart_ + kBlinkSteps + msSteps(static_cast<uint32_t>(rngBlink_.range(110, 260)));
        return;
    }
    nextBlink_ = blinkStart_ + msSteps(static_cast<uint32_t>(rngBlink_.range(tune_.blink[0], tune_.blink[1])));
    pendingDouble_ = rngBlink_.chance(tune_.doubleBlink);
}

void Animator::planEarTwitch() {
    static const uint8_t kMaskWeights[3] = {30, 45, 25};  // far, near, both
    const uint8_t m = rngEar_.weighted(kMaskWeights, 3);
    const uint8_t mask = (m == 0) ? 1u : (m == 1 ? 2u : 3u);
    const int32_t kick = earKick256();
    for (int e = 0; e < 2; ++e) {
        if (!(mask & (1u << e))) continue;
        const int32_t var = 220 + static_cast<int32_t>(rngEar_.below(73));  // 86..114 %
        const int32_t side = (e == 0) ? 200 : 256;                          // far ear smaller
        ear_[e].v += scale256(scale256(kick, var), side);
    }
    if (rngEar_.chance(70)) {  // ~27 %: double twitch
        secondTwitch_ = steps_ + msSteps(static_cast<uint32_t>(rngEar_.range(150, 260)));
        secondTwitchMask_ = mask;
    }
    nextTwitch_ = steps_ + msSteps(static_cast<uint32_t>(rngEar_.range(tune_.earTwitch[0], tune_.earTwitch[1])));
}

void Animator::planNoseTwitch() {
    noseStart_ = steps_;
    noseCount_ = static_cast<uint8_t>(rngNose_.range(2, 4));
    nextNose_ =
        steps_ + noseCount_ * (kNoseUp + kNoseDown) + msSteps(static_cast<uint32_t>(rngNose_.range(tune_.noseTwitch[0], tune_.noseTwitch[1])));
}

int32_t Animator::noseDy() const {
    const uint32_t t = steps_ - noseStart_;
    if (noseCount_ == 0 || t >= noseCount_ * (kNoseUp + kNoseDown)) return 0;
    return (t % (kNoseUp + kNoseDown)) < kNoseUp ? -tune_.noseAmp : 0;
}

void Animator::planHeadEvent() {
    // Type of movement by the species weights: raise, sniff, look around, prick up.
    const uint8_t type = rngHead_.weighted(tune_.headWeights, 4);
    const int32_t turn = tune_.headTurn16;
    switch (type) {
        case 0:  // raise head
            headTurn16_ = -turn;
            headDx_ = 0;
            headDy_ = -T(6);
            break;
        case 1:  // lower head, sniff
            headTurn16_ = turn * 5 / 4;
            headDx_ = T(3);
            headDy_ = T(7);
            break;
        case 2:  // look around (back and slightly up)
            headTurn16_ = -turn / 2;
            headDx_ = -T(6);
            headDy_ = -T(2);
            break;
        default:  // prick up (forward), ears twitch along
            headTurn16_ = -turn / 3;
            headDx_ = T(5);
            headDy_ = 0;
            ear_[0].v += earKick256() / 2;
            ear_[1].v += earKick256() / 2;
            break;
    }
    headIn_ = static_cast<uint16_t>(msSteps(static_cast<uint32_t>(rngHead_.range(260, 460))));
    headHold_ = static_cast<uint16_t>(msSteps(static_cast<uint32_t>(rngHead_.range(500, 2200))));
    headOut_ = static_cast<uint16_t>(msSteps(static_cast<uint32_t>(rngHead_.range(360, 700))));
    headStart_ = steps_;
    nextHead_ = steps_ + headIn_ + headHold_ + headOut_ + msSteps(static_cast<uint32_t>(rngHead_.range(tune_.headEvent[0], tune_.headEvent[1])));
}

void Animator::planPosture() {
    const int32_t cur = postureTilt16_.to;
    int32_t target;
    if (cur != 0 && rngPosture_.chance(150)) {
        target = 0;
    } else {
        target = rngPosture_.chance(128) ? tune_.postureTilt16 : -tune_.postureTilt16;
    }
    postureTilt16_.retarget(target, steps_, msSteps(static_cast<uint32_t>(rngPosture_.range(700, 1300))));
    nextPosture_ = steps_ + msSteps(static_cast<uint32_t>(rngPosture_.range(tune_.posture[0], tune_.posture[1])));
}

EyeLid Animator::eyeLid() const {
    if (!blinking_ || channelWeight(AnimChannel::Blink) < 128) return EyeLid::Open;
    const uint32_t t = steps_ - blinkStart_;
    if (t < kBlinkHalf1) return EyeLid::Half;
    if (t < kBlinkHalf1 + kBlinkClosed) return EyeLid::Closed;
    if (t < kBlinkSteps) return EyeLid::Half;
    return EyeLid::Open;
}

void Animator::channelDelta(AnimChannel c, PoseDelta& out) const {
    out.clear();
    const uint32_t now = steps_;
    switch (c) {
        case AnimChannel::Breath: {
            const int64_t v = breathShape(breathPhase_);  // 0..16384
            const int64_t k = v * breathDepth_;           // Q14 * /256
            // Torso swells (radius), neck and head rise with the rib cage (chest bone;
            // a whole pixel only at the peak of deeper breaths). Legs remain untouched.
            out.bone[B(QuadBone::Body)].grow = scale256(static_cast<int32_t>((tune_.breathGrow * k) >> 22), tune_.bodyScale);
            out.bone[B(QuadBone::Chest)].dy = -scale256(static_cast<int32_t>((tune_.breathLift * k) >> 22), tune_.bodyScale);
            break;
        }
        case AnimChannel::Tail: {
            int32_t amp = scale256(wagAmp16_.value(now), emotionTail256());
            amp = pvMin(amp, tune_.wagMax16);
            amp = scale256(amp, tune_.tailScale);
            const uint32_t lag = static_cast<uint32_t>(tune_.wagLag) << 24;
            out.bone[B(QuadBone::TailBase)].angle16 = static_cast<int32_t>((static_cast<int64_t>(amp) * phaseSin(wagPhase_)) >> 14);
            out.bone[B(QuadBone::TailMid)].angle16 = static_cast<int32_t>((static_cast<int64_t>(amp * 3 / 4) * phaseSin(wagPhase_ - lag)) >> 14);
            break;
        }
        case AnimChannel::Ears: {
            out.bone[B(QuadBone::EarFar)].angle16 = scale256((ear_[0].x + 8) >> 4, tune_.earScale);
            out.bone[B(QuadBone::EarNear)].angle16 = scale256((ear_[1].x + 8) >> 4, tune_.earScale);
            break;
        }
        case AnimChannel::Head: {
            BoneDelta& h = out.bone[B(QuadBone::Head)];
            h.angle16 = headAngle16();
            const uint32_t t = now - headStart_;
            const uint32_t total = static_cast<uint32_t>(headIn_) + headHold_ + headOut_;
            if (total > 0 && t < total) {
                int32_t env;
                if (t < headIn_) {
                    env = smoothQ8(static_cast<int32_t>(t * 256 / headIn_));
                } else if (t < static_cast<uint32_t>(headIn_) + headHold_) {
                    env = 256;
                } else {
                    env = 256 - smoothQ8(static_cast<int32_t>((t - headIn_ - headHold_) * 256 / headOut_));
                }
                h.dx = scale256(scale256(headDx_, env), tune_.headScale);
                h.dy = scale256(scale256(headDy_, env), tune_.headScale);
            }
            // Nose twitching (snout belongs to the head channel; stroke 0 = none).
            out.bone[B(QuadBone::Snout)].dy = scale256(noseDy(), tune_.headScale);
            break;
        }
        case AnimChannel::Posture:
            out.bone[B(QuadBone::Body)].angle16 = scale256(postureTilt16_.value(now), tune_.bodyScale);
            if (family_ == SkeletonFamily::Bird) {  // ruffle the plumage: wings on posture change
                const int32_t t = postureTilt16_.value(now);
                out.bone[kBoneWingNear].angle16 = (t < 0 ? -t : t) * 10;
            }
            break;
        case AnimChannel::Follow: {
            out.bone[B(QuadBone::TailMid)].angle16 = scale256(tailS_.x >> 4, tune_.tailScale);
            out.bone[B(QuadBone::TailBase)].angle16 = scale256(tailS_.x >> 5, tune_.tailScale);
            if (family_ == SkeletonFamily::Bird) {
                out.bone[kBoneWingFar].angle16 = wingS_[0].x >> 4;
                out.bone[kBoneWingNear].angle16 = wingS_[1].x >> 4;
            }
            out.bone[B(QuadBone::Body)].grow = scale256(squashS_.x, tune_.bodyScale);
            break;
        }
        case AnimChannel::Blink:
        default:
            break;
    }
}

void Animator::mix(PoseDelta& out) const {
    out.clear();
    PoseDelta tmp;
    const LocoPose& lp = loco_.pose();
    const int lw = loco_.active() ? lp.weight : 0;
    for (int c = 0; c < kAnimChannels; ++c) {
        int w = channelWeight(static_cast<AnimChannel>(c));
        if (lw > 0) {
            // Locomotion has priority (see file header): head events and posture give way,
            // the wagging keeps the share tailKeep.
            if (c == static_cast<int>(AnimChannel::Head)) w = w * pvMax(0, 256 - 2 * lw) / 256;
            if (c == static_cast<int>(AnimChannel::Posture)) w = w * (256 - lw) / 256;
            if (c == static_cast<int>(AnimChannel::Tail)) w = w * (256 - lw * (256 - lp.tailKeep) / 256) / 256;
        }
        if (w <= 0 || c == static_cast<int>(AnimChannel::Blink)) continue;
        channelDelta(static_cast<AnimChannel>(c), tmp);
        out.addScaled(tmp, w);
    }
    if (lw > 0) {
        // Height (bobbing, lowering, flight) blended in quadratically: while head events are still
        // fading out, the torso stays down (no double stroke).
        out.bone[B(QuadBone::Body)].dy += scale256(lp.bodyDy, lw * lw / 256);
        out.bone[B(QuadBone::Body)].angle16 += scale256(lp.bodyAngle16, lw);
        out.bone[B(QuadBone::Head)].angle16 += scale256(lp.headAngle16, lw);
        out.bone[B(QuadBone::TailBase)].angle16 += scale256(lp.tailBase16, lw);
        out.bone[B(QuadBone::TailMid)].angle16 += scale256(lp.tailMid16, lw);
        if (family_ == SkeletonFamily::Bird) {
            out.bone[kBoneWingFar].angle16 += scale256(lp.wing16, lw);
            out.bone[kBoneWingNear].angle16 += scale256(lp.wing16, lw);
        }
    }
}

uint32_t Animator::stateHash() const {
    uint32_t h = 0x9E3779B9u;
    auto add = [&h](uint32_t v) { h = hashCombine(h, v); };
    add(acc_);
    add(steps_);
    add(breathPhase_);
    add(breathIncNow_);
    add(static_cast<uint32_t>(breathDepth_));
    add(wagPhase_);
    add(static_cast<uint32_t>(wagAmp16_.value(steps_)));
    add(static_cast<uint32_t>(wagInc_.value(steps_)));
    add(nextWagBurst_);
    add(blinkStart_);
    add(nextBlink_);
    add((blinking_ ? 1u : 0u) | (pendingDouble_ ? 2u : 0u));
    add(blinkCount_);
    for (const Ear& e : ear_) {
        add(static_cast<uint32_t>(e.x));
        add(static_cast<uint32_t>(e.v));
    }
    add(nextTwitch_);
    add(secondTwitch_);
    add(swayPhase_);
    add(headStart_);
    add(nextHead_);
    add(static_cast<uint32_t>(headTurn16_));
    add(static_cast<uint32_t>(postureTilt16_.value(steps_)));
    add(nextPosture_);
    add(static_cast<uint32_t>(tailS_.x));
    add(static_cast<uint32_t>(tailS_.v));
    for (const Spring& w : wingS_) {
        add(static_cast<uint32_t>(w.x));
        add(static_cast<uint32_t>(w.v));
    }
    add(static_cast<uint32_t>(squashS_.x));
    add(static_cast<uint32_t>(squashS_.v));
    add(nextFlutter_);
    add(noseStart_);
    add(nextNose_);
    add(noseCount_);
    // PCG states are encapsulated; their effect lies in the planned times above,
    // a trial draw from copies additionally checks them.
    Pcg32 b = rngBlink_, e = rngEar_, hd = rngHead_, t = rngTail_, br = rngBreath_, p = rngPosture_;
    add(b.next() ^ e.next() ^ hd.next());
    add(t.next() ^ br.next() ^ p.next());
    add(loco_.stateHash());
    return h;
}

// ---- Envelope ---------------------------------------------------------------------------

// Sample points of the envelope check: head 3 angles x 2 dx x 2 dy (index 0..11), ears
// 9 angles (0..8, 4 = rest), tail 9 x 9 angles (0..80). The ears/tail rotate
// in steps of ~1/8 of their range: the error of unsampled intermediate angles
// stays below the reserve (kEnvelopeMargin).
constexpr int kHeadSamples = 12;
constexpr int kEarSamples = 9;
constexpr int kTailSamples = 81;
constexpr fx kEnvelopeMargin = kFxOne / 16;

void Animator::extremeDelta(int posture, int breath, int headIdx, int earIdx, int tailIdx, PoseDelta& out) const {
    out.clear();
    BoneDelta& body = out.bone[B(QuadBone::Body)];
    if (breath) {
        body.grow = scale256(scale256(tune_.breathGrow, kBreathDepthMax), tune_.bodyScale);
        out.bone[B(QuadBone::Chest)].dy = -scale256(scale256(tune_.breathLift, kBreathDepthMax), tune_.bodyScale);
    }
    body.angle16 = scale256(posture * tune_.postureTilt16, tune_.bodyScale);

    // -256..256 in 9 steps.
    auto s9 = [](int i) { return (i - 4) * 64; };
    const int32_t tb = scale256(tune_.wagMax16, tune_.tailScale);
    out.bone[B(QuadBone::TailBase)].angle16 = scale256(tb, s9(tailIdx % 9));
    out.bone[B(QuadBone::TailMid)].angle16 = scale256(tb * 3 / 4, s9((tailIdx / 9) % 9));

    const int hs = tune_.headScale;
    const int32_t aMin = -(tune_.headTurn16 + tune_.swayAmp16);
    const int32_t aMax = tune_.headTurn16 * 5 / 4 + tune_.swayAmp16;
    static const int kA[3] = {0, 128, 256};
    BoneDelta& head = out.bone[B(QuadBone::Head)];
    head.angle16 = scale256(aMin + scale256(aMax - aMin, kA[headIdx % 3]), hs);
    head.dx = scale256(((headIdx / 3) % 2) ? T(5) : -T(6), hs);
    head.dy = scale256(((headIdx / 6) % 2) ? T(7) : -T(6), hs);
    // Nose twitching: up in every second group of twelve sample points (phase 1 counts
    // tailIdx = k: every head position occurs with both positions of the snout).
    if ((tailIdx / kHeadSamples) % 2) out.bone[B(QuadBone::Snout)].dy = -scale256(tune_.noseAmp, hs);
    const int32_t ear = scale256(scale256(tune_.earMax16, s9(earIdx % 9)), tune_.earScale);
    out.bone[B(QuadBone::EarFar)].angle16 = ear;
    out.bone[B(QuadBone::EarNear)].angle16 = ear;
}

void Animator::computeEnvelope(const Anatomy& a) {
    AnatomyLimits lim = defaultAnatomyLimits();
    lim.minX += kEnvelopeMargin;
    lim.maxX -= kEnvelopeMargin;
    lim.minY += kEnvelopeMargin;
    Skeleton s = a.skeleton;
    BoneWorld w[kMaxBones];
    PoseDelta d;
    auto outside = [&lim](const FxBox& b) { return b.x0 < lim.minX || b.x1 > lim.maxX || b.y0 < lim.minY || b.y1 > lim.maxY; };
    auto isEar = [](int bone) { return bone == B(QuadBone::EarFar) || bone == B(QuadBone::EarNear); };
    constexpr int kRounds = 8;
    for (int round = 0; round < kRounds; ++round) {
        bool tailBad = false, headBad = false, bodyBad = false, earBad = false;
        FxBox env = a.bounds;
        for (int posture = -1; posture <= 1; posture += 2) {
            for (int breath = 0; breath < 2; ++breath) {
                // Phase 1: ears at rest; head, tail, torso extremes. If an ear protrudes
                // in the process, the head is to blame (the ears sit on it).
                for (int k = 0; k < kTailSamples; ++k) {
                    extremeDelta(posture, breath, k % kHeadSamples, 4, k, d);
                    applyPose(s, d, family_);
                    s.evaluate(w);
                    for (int i = 0; i < a.count; ++i) {
                        const Part& p = a.parts[i];
                        if (p.id == PartId::GroundShadow) continue;
                        const FxBox pb = partBounds(p, w);
                        env = unionBox(env, pb);
                        if (p.shape == ShapeType::Stamp || s.isAnchored(p.bone) || !outside(pb)) continue;
                        if (isTailBone(p.bone)) {
                            tailBad = true;
                        } else if (isHeadChainBone(p.bone)) {
                            headBad = true;
                        } else {
                            bodyBad = true;
                        }
                    }
                }
                // Phase 2: ear extremes for every head position (ear parts only).
                for (int k = 0; k < kHeadSamples * kEarSamples; ++k) {
                    extremeDelta(posture, breath, k % kHeadSamples, k / kHeadSamples, 40, d);
                    applyPose(s, d, family_);
                    s.evaluate(w);
                    for (int i = 0; i < a.count; ++i) {
                        const Part& p = a.parts[i];
                        if (!isEar(p.bone)) continue;
                        const FxBox pb = partBounds(p, w);
                        env = unionBox(env, pb);
                        if (outside(pb)) earBad = true;
                    }
                }
            }
        }
        if (!tailBad && !headBad && !bodyBad && !earBad) {
            envelope_ = env;
            return;
        }
        // Damp groups that are too large; switch them off entirely in the second-to-last round. First
        // the whole pixels of stroke are dropped (raising the head, deep breath: even 3/4 stays below the
        // rounding threshold), because they shift head, ears and tail the furthest; only
        // afterwards are rotations (ear twitch, head tilt, wagging) damped.
        auto damp = [](int16_t& v) { v = static_cast<int16_t>(v * 3 / 4); };
        const bool last = (round >= kRounds - 2);
        if (last) {
            if (earBad) tune_.earScale = 0;
            if (tailBad) tune_.tailScale = 0;
            if (headBad || earBad) tune_.headScale = 0;
            tune_.bodyScale = 0;
            continue;
        }
        if (headBad || earBad) {
            if (tune_.headScale >= 192) {
                damp(tune_.headScale);
            } else if (tune_.bodyScale >= 192) {
                damp(tune_.bodyScale);
            } else if (headBad) {
                damp(tune_.headScale);
            } else {
                damp(tune_.earScale);
            }
        }
        if (tailBad) {
            if (tune_.tailScale < 144 && tune_.bodyScale >= 192) {
                damp(tune_.bodyScale);
            } else {
                damp(tune_.tailScale);
            }
        }
        if (bodyBad) damp(tune_.bodyScale);
    }
    // Emergency (should not occur): without movement the rest pose is valid.
    tune_.tailScale = tune_.headScale = tune_.earScale = tune_.bodyScale = 0;
    envelope_ = a.bounds;
}

// ---- Locomotion: creature parameters and envelope -----------------------------------------

namespace {
constexpr fx kLocoMargin = kFxOne / 8;  // reserve against unsampled intermediate positions
constexpr int G(GaitId g) {
    return static_cast<int>(g);
}
bool isLegBone(int b) {
    return b >= B(QuadBone::LegFarBack) && b <= B(QuadBone::LegNearFront);
}
}  // namespace

void Animator::setupLoco(const SpeciesDef& sp, const Anatomy& a) {
    locoDef_ = &sp.loco;
    const LocomotionDef& d = sp.loco;
    LocoTuning t{};
    buildLegRig(a, t);
    const fx L = t.legLen;
    t.fastGait = d.fastGait < kGaitCount ? d.fastGait : static_cast<uint8_t>(G(GaitId::Run));
    for (int g = 0; g < kGaitCount; ++g) {
        const GaitDef& gd = d.gait[g];
        if (gd.periodMs[0] == 0) continue;
        t.present = static_cast<uint8_t>(t.present | (1u << g));
        t.stride[g] = fxScale(L, gd.stride);
        t.lift[g] = fxScale(L, gd.lift);
        t.flight[g] = gd.flight & ~(kFxOne - 1);  // whole pixels: the torso snaps to pixels
        t.motion[g] = 256;
        t.sink[g] = 256;
    }
    if (!(t.present & (1u << t.fastGait))) t.fastGait = static_cast<uint8_t>(G(GaitId::Walk));
    // Birds (young or short-legged owls): bobbing and dips move the torso by one whole pixel. Without
    // that room below the deepest breath the gait check would only remove them again after some
    // simulation rounds, which are expensive on the device; so they are switched off from the start.
    if (family_ == SkeletonFamily::Bird) {
        BoneWorld w[kMaxBones];
        a.skeleton.evaluate(w);
        const fx grow = scale256(scale256(tune_.breathGrow, kBreathDepthMax), tune_.bodyScale);
        for (int i = 0; i < a.count; ++i) {
            if (a.parts[i].id != PartId::Body || partBounds(a.parts[i], w).y1 + kFxOne + grow <= 0) continue;
            for (int g = 0; g < kGaitCount; ++g) t.sink[g] = 0;
        }
    }
    t.earSign = tune_.earSign;
    t.accel = fxMul(L, d.accel);
    ltune_ = t;
    updateLocoSpeeds();
    computeLocoEnvelope(a);
}

void Animator::updateLocoSpeeds() {
    LocoTuning& t = ltune_;
    const LocomotionDef& d = *locoDef_;
    const fx L = t.legLen;
    for (int g = 0; g < kGaitCount; ++g) {
        t.vMax[g] = t.cruise[g] = 0;
        if (!(t.present & (1u << g))) continue;
        GaitParams p;
        gaitParams(d, t, g, p);
        // Fastest step: full stride at the shortest cycle duration.
        if (p.df > 0) {
            t.vMax[g] = static_cast<int32_t>(static_cast<int64_t>(2) * p.stride * 1000 * 65536 / (static_cast<int64_t>(p.df) * p.tMin));
        }
        t.cruise[g] = pvMin<int32_t>(fxMul(L, d.gait[g].cruise), t.vMax[g]);
    }
    const int walk = G(GaitId::Walk);
    if (t.fastGait == walk) {
        t.fastUp = 0x7FFFFFFF;
        t.fastDown = 0x7FFFFFFF;
    } else {
        // Switch at the latest shortly before the top speed of the walk.
        t.fastUp = pvMin<int32_t>(fxMul(L, d.fastUp), t.vMax[walk] * 15 / 16);
        t.fastDown = pvMin<int32_t>(fxMul(L, d.fastDown), t.fastUp * 7 / 8);
    }
}

// Findings of the gait simulation.
enum : uint8_t { kLocoLegBad = 1, kLocoTopBad = 2, kLocoOtherBad = 4, kLocoBottomBad = 8 };

uint8_t Animator::simulateGait(int g, const Anatomy& a, Skeleton& s, const AnatomyLimits& lim, FxBox& env, fx& top) const {
    // One cycle of the gait at top speed (after one settling cycle), four combinations
    // of the extreme positions of ears and tail per step at the deepest breath.
    uint8_t bad = 0;
    top = fxFromInt(1000);
    Locomotor sim;
    sim.startAt(g, ltune_.vMax[g]);
    GaitParams p;
    gaitParams(*locoDef_, ltune_, g, p);
    const int cycle = static_cast<int>(p.tMin / static_cast<int32_t>(kAnimStepMs)) + 2;
    const int32_t tb = scale256(scale256(tune_.wagMax16, tune_.tailScale), p.tailKeep);
    BoneWorld w[kMaxBones];
    PoseDelta d;
    for (int k = 0; k < 2 * cycle; ++k) {
        sim.step(*locoDef_, ltune_);
        if (k < cycle) continue;
        const LocoPose& lp = sim.pose();
        const BoneLimit* bl = boneLimits(family_);
        for (int combo = 0; combo < 4; ++combo) {
            const int sb = (combo & 1) ? 1 : -1;
            const int sm = (combo & 2) ? 1 : -1;
            const int32_t ear = scale256(lp.earTarget16 + sb * (tune_.earMax16 / 2 + 1), tune_.earScale);
            if (combo > 0) {
                // Further combinations only change ears and tail: torso and legs are already set.
                auto setAngle = [&](QuadBone b, int32_t a16) {
                    const int i = B(b);
                    s.pose(i).angle = static_cast<int16_t>(s.rest(i).angle + clampI((a16 + 8) >> 4, bl[i].minAngle, bl[i].maxAngle));
                };
                setAngle(QuadBone::TailBase, lp.tailBase16 + sb * tb);
                setAngle(QuadBone::TailMid, lp.tailMid16 + sm * tb * 3 / 4);
                setAngle(QuadBone::EarFar, ear);
                setAngle(QuadBone::EarNear, ear);
                s.evaluate(w);
                for (int i = 0; i < a.count; ++i) {
                    const Part& pt = a.parts[i];
                    const bool earPart = pt.bone == B(QuadBone::EarFar) || pt.bone == B(QuadBone::EarNear);
                    if (!earPart && !isTailBone(pt.bone)) continue;
                    const FxBox pb = partBounds(pt, w);
                    env = unionBox(env, pb);
                    if (pt.shape == ShapeType::Stamp) continue;
                    top = pvMin(top, pb.y0);
                    if (pb.x0 >= lim.minX && pb.x1 <= lim.maxX && pb.y0 >= lim.minY && pb.y1 <= lim.maxY - kLocoMargin) continue;
                    bad |= (pb.y0 < lim.minY) ? kLocoTopBad : kLocoOtherBad;
                }
                continue;
            }
            d.clear();
            BoneDelta& body = d.bone[B(QuadBone::Body)];
            body.grow = scale256(scale256(tune_.breathGrow, kBreathDepthMax), tune_.bodyScale);
            d.bone[B(QuadBone::Chest)].dy = -scale256(scale256(tune_.breathLift, kBreathDepthMax), tune_.bodyScale);
            // The torso snaps to whole pixels: a 1/16 px surcharge covers intermediate positions between the
            // sampling steps near the rounding threshold (sampling error at the apex of a dip
            // or of the flight < 1/20 px).
            body.dy = lp.bodyDy + (lp.bodyDy > 0 ? kFxOne / 16 : (lp.bodyDy < 0 ? -kFxOne / 16 : 0));
            body.angle16 = lp.bodyAngle16;
            d.bone[B(QuadBone::Head)].angle16 = lp.headAngle16;
            d.bone[B(QuadBone::TailBase)].angle16 = lp.tailBase16 + sb * tb;
            d.bone[B(QuadBone::TailMid)].angle16 = lp.tailMid16 + sm * tb * 3 / 4;
            d.bone[B(QuadBone::EarFar)].angle16 = ear;
            d.bone[B(QuadBone::EarNear)].angle16 = ear;
            if (family_ == SkeletonFamily::Bird) {
                d.bone[kBoneWingFar].angle16 = d.bone[kBoneWingNear].angle16 = lp.wing16;
            }
            applyPose(s, d, family_);
            solveLegs(s, ltune_, lp.footX, lp.footLift, 256);
            s.evaluate(w);
            for (int i = 0; i < a.count; ++i) {
                const Part& pt = a.parts[i];
                if (pt.id == PartId::GroundShadow) continue;
                const FxBox pb = partBounds(pt, w);
                env = unionBox(env, pb);
                if (pt.shape == ShapeType::Stamp) continue;
                const bool leg = isLegBone(pt.bone);
                if (!leg) top = pvMin(top, pb.y0);
                // A standing paw must reach the ground (otherwise the leg is too short: step too long).
                if (pt.id >= PartId::PawFarBack && pt.id <= PartId::PawNearFront && sim.legInStance(pt.bone - B(QuadBone::LegFarBack)) &&
                    pb.y1 < -kFxOne / 8) {
                    bad |= kLocoLegBad;
                }
                // Paws stand exactly on the ground; everything else keeps the reserve at the bottom too.
                const fx maxY = leg ? lim.maxY : lim.maxY - kLocoMargin;
                if (pb.x0 >= lim.minX && pb.x1 <= lim.maxX && pb.y0 >= lim.minY && pb.y1 <= maxY) continue;
                if (leg) {
                    bad |= kLocoLegBad;
                } else if (pb.y0 < lim.minY) {
                    bad |= kLocoTopBad;
                } else if (pb.y1 > maxY && pt.id == PartId::Body) {
                    bad |= kLocoBottomBad;  // torso sinks into the ground (bobbing, ducking, landing)
                } else {
                    bad |= kLocoOtherBad;
                }
            }
        }
    }
    return bad;
}

void Animator::computeLocoEnvelope(const Anatomy& a) {
    AnatomyLimits lim = defaultAnatomyLimits();
    lim.minX += kLocoMargin;
    lim.maxX -= kLocoMargin;
    lim.minY += kLocoMargin;
    Skeleton s = a.skeleton;
    s.setAnchorsActive(false);
    FxBox all = a.bounds;
    for (int g = 0; g < kGaitCount; ++g) {
        if (!(ltune_.present & (1u << g))) continue;
        fx top;
        // Flight height from the free space above the animal (whole pixels, at most the value of the species).
        if (ltune_.flight[g] > 0) {
            const fx want = ltune_.flight[g];
            ltune_.flight[g] = 0;
            FxBox e0 = a.bounds;
            simulateGait(g, a, s, lim, e0, top);
            const fx room = top - lim.minY;
            ltune_.flight[g] = pvMin<fx>(want, room > 0 ? (room & ~(kFxOne - 1)) : 0);
        }
        FxBox env = a.bounds;
        constexpr int kRounds = 8;
        for (int round = 0; round < kRounds; ++round) {
            env = a.bounds;
            const uint8_t bad = simulateGait(g, a, s, lim, env, top);
            if (!bad) break;
            if (round >= kRounds - 2) {
                // Emergency brake: small steps, no secondary motion, no flight.
                ltune_.stride[g] /= 2;
                ltune_.lift[g] /= 2;
                ltune_.motion[g] = 0;
                ltune_.sink[g] = 0;
                ltune_.flight[g] = 0;
            } else {
                if (bad & kLocoBottomBad) {
                    if (ltune_.sink[g] > 0) {
                        ltune_.sink[g] = static_cast<int16_t>(ltune_.sink[g] * 5 / 8);
                    } else {
                        ltune_.motion[g] = static_cast<int16_t>(ltune_.motion[g] * 3 / 4);
                    }
                }
                if (bad & kLocoLegBad) {
                    ltune_.stride[g] = ltune_.stride[g] * 3 / 4;
                    ltune_.lift[g] = ltune_.lift[g] * 3 / 4;
                }
                if (bad & kLocoTopBad) {
                    if (ltune_.flight[g] > 0) {
                        ltune_.flight[g] -= kFxOne;
                    } else {
                        ltune_.motion[g] = static_cast<int16_t>(ltune_.motion[g] * 3 / 4);
                    }
                }
                if (bad & kLocoOtherBad) ltune_.motion[g] = static_cast<int16_t>(ltune_.motion[g] * 3 / 4);
            }
            updateLocoSpeeds();
        }
        all = unionBox(all, env);
    }
    locoEnvelope_ = all;
}

}  // namespace luxel
