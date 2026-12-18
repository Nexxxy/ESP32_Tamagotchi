/*
 * LUXEL - procedural animation: animation clock, channels, pose mixer.
 *
 * No sprite sheet: an animation only changes the pose of the skeleton; the anatomy
 * (parts on bones) stays unchanged and is never rebuilt per frame.
 *
 * Clock: update(dtMs) collects time in an accumulator and computes in fixed steps
 * of kAnimStepMs (16 ms, 62.5 Hz), at most kAnimMaxSteps per call (256 ms; the
 * remainder is discarded, against the "spiral of death"). This makes the speed
 * independent of the render rate, and the same total time yields bit-identically the same
 * state regardless of how it is chunked (calls <= 256 ms). Phases are uint32_t
 * (Q32 of one revolution) and wrap around cleanly on overflow.
 *
 * Channels (individually weightable, each field of a bone has exactly one owner):
 *   Breath   Body: grow (torso swells), Chest: dy (neck and head rise, at the peak of
 *            deeper breaths by a whole pixel); frequency/depth from species +
 *            bodySize, scattered per breath, a deep breath now and then. Legs are anchored.
 *   Blink    no bone: eyelid position of the eyes (open/half/closed), intervals from the
 *            behaviour random source, occasionally double
 *   Tail     TailBase/TailMid: angle, sine with phase offset per segment (whip);
 *            wag moods (pause, calm, lively) according to temperament
 *   Ears     EarFar/EarNear: angle via a damped spring; twitch as an impulse,
 *            floppy ears trail head movements
 *   Head     Head: angle/dx/dy, gentle swaying + occasional raising/lowering/looking around
 *            (event weights from the species); Snout: dy, nose twitching in short
 *            sequences by a whole pixel (only species with a stroke, e.g. rabbit)
 *   Posture  Body: angle, rare posture changes
 *   Follow   secondary motion: damped springs that trail the primary motion. Tail (follows head turns,
 *            gait acceleration and now and then flicks), wings of birds (shoulders ruffle when the head turns,
 *            flutter now and then), torso squash and stretch (from the vertical acceleration of the gait: wider at the
 *            lowest point of a step or a landing, slimmer while it rises). Pose limits and damping scales still apply.
 * Channel frequencies are slightly incommensurate, intervals come from one PCG32 per
 * channel (seed from SeedSalt::Behavior; no global state).
 *
 * Mixer: pose = rest pose + sum(channel deviation * weight/256), then angle
 * limits per bone and pixel grid of the shifts (BoneLimit). The world placements
 * are computed fresh from the pose by Skeleton::evaluate every frame (no accumulated
 * errors); subpixel precision is kept until snapping. Weights blend smoothly with fadeMs
 * (setAnimation, setChannelWeight); blendPose mixes two poses.
 *
 * Envelope: setup() checks the extreme positions of all channels against the anatomy limits
 * and damps channel groups that are too large (tail, head, torso) for this creature, so that
 * animated poses stay valid (validateAnatomy) and never protrude from the buffer.
 * envelope() is the hull over all idle poses (for getBounds/dirty region).
 *
 * Locomotion (Locomotion.h, Walk/Run/Hop): a separate layer above the idle channels with
 * the weight w (0 = standing, legs anchored). Bone ownership: locomotion owns the
 * legs (angle and squash; the anchoring rests while w > 0), torso dy (bobbing,
 * lowering, flight) and torso nodding as well as head nodding; it gives the tail a swing
 * in time with the gait and the ears a target (distance travelled) and a kick from the torso
 * acceleration - the ears remain owned by the ear spring. Under locomotion, breathing,
 * blinking and ears keep running at full strength; posture blends out with 256 - w, head events with
 * 256 - 2w (priority: the gait's head nodding wins), the idle wag keeps the share
 * tailKeep of the gait. Envelope: setup() plays each gait of the species at top speed for one
 * cycle (with the extreme positions of breathing, ears and tail) and damps per
 * creature stride length, swing height, flight height or secondary motion until the pose
 * keeps within the anatomy limits; the flight height (hop) results from the free space above
 * the animal. locoEnvelope() is the hull over all locomotion poses.
 */
#ifndef LUXEL_ANIMATION_H
#define LUXEL_ANIMATION_H

#include <stdint.h>

#include "LUXEL/Anatomy.h"
#include "LUXEL/FixedMath.h"
#include "LUXEL/Locomotion.h"
#include "LUXEL/PetDNA.h"
#include "LUXEL/Prng.h"
#include "LUXEL/Skeleton.h"
#include "LUXEL/Species.h"
#include "LUXEL/Types.h"

namespace luxel {

// None: rest pose; Idle: standing (idle channels); Walk/Run/Hop: locomotion in this
// gait (if the species lacks it, it takes its fast gait: dog Hop -> Run, rabbit Run ->
// Hop).
enum class AnimationId : uint8_t { None = 0, Idle, Walk, Run, Hop, Count };
enum class AnimChannel : uint8_t { Breath = 0, Blink, Tail, Ears, Head, Posture, Follow, Count };
// Placeholder for later (part B: only slightly affects wagging and breathing).
enum class Emotion : uint8_t { Neutral = 0, Happy, Calm, Count };
enum class EyeLid : uint8_t { Open = 0, Half, Closed };

constexpr uint32_t kAnimStepMs = 16;
constexpr int kAnimMaxSteps = 16;
static_assert(kAnimStepMs == kLocoStepMs, "locomotion runs on the animation clock");
constexpr int kAnimChannels = static_cast<int>(AnimChannel::Count);

// Deviation of a bone from the rest pose (additive).
struct BoneDelta {
    int32_t dx, dy;   // Q8.8 in the parent system
    int32_t angle16;  // 1/16 angle unit (1/4096 revolution)
    int32_t grow;     // Q8.8
};

struct PoseDelta {
    BoneDelta bone[kMaxBones];
    void clear();
    // this += d * w256 / 256
    void addScaled(const PoseDelta& d, int w256);
};

// Limits per bone relative to the rest pose.
struct BoneLimit {
    int8_t minAngle;  // angle units
    int8_t maxAngle;
    int16_t maxShift;  // |dx|, |dy| at most (Q8.8)
    uint8_t snap;      // 1: round the shift to whole pixels (pattern moves pixel-exactly)
};

// Limits of the skeleton family (kMaxBones entries).
const BoneLimit* boneLimits(SkeletonFamily family);

// Rest pose + delta -> pose of the skeleton (limits, pixel grid). Anchored bones
// stay at their rest position anyway (Skeleton::evaluate).
void applyPose(Skeleton& s, const PoseDelta& delta, SkeletonFamily family);

// out = a + (b - a) * t256 / 256 (transitions between poses/states).
void blendPose(const PoseDelta& a, const PoseDelta& b, int t256, PoseDelta& out);

// Phase increment per step for a period (Q32 of one revolution).
uint32_t phaseIncrement(uint32_t periodMs);
// sin of the Q32 phase (Q1.14).
inline int32_t phaseSin(uint32_t phase) {
    return sinQ14Phase(static_cast<uint16_t>(phase >> 16));
}

// Smooth-in-time transition between two values (smoothstep), in steps.
struct Tween {
    int32_t from;
    int32_t to;
    uint32_t start;
    uint32_t dur;
    int32_t value(uint32_t now) const;
    void set(int32_t v);
    void retarget(int32_t target, uint32_t now, uint32_t durSteps);
};

// Parameters derived per creature (setup).
struct IdleTuning {
    uint32_t breathInc;
    int32_t breathGrow, breathLift;
    uint8_t breathJitter;
    uint32_t wagIncCalm, wagIncLively;
    int32_t wagAmpCalm16, wagAmpLively16, wagMax16;
    uint8_t wagLag;
    uint8_t liveliness;
    uint16_t wagBurst[2];
    uint16_t blink[2];
    uint8_t doubleBlink;
    uint16_t earTwitch[2];
    int32_t earTwitch16, earMax16;
    uint8_t earK, earC, earKick, earLag;
    int8_t earSign;
    uint16_t headEvent[2];
    uint8_t headWeights[4];
    int32_t headTurn16;
    uint32_t swayInc;
    int32_t swayAmp16;
    uint16_t noseTwitch[2];
    int16_t noseAmp;
    uint16_t posture[2];
    int32_t postureTilt16;
    // Damping per channel group (256 = full), from the envelope check.
    int16_t tailScale, headScale, earScale, bodyScale;
};

class Animator {
public:
    Animator();

    // Parameters from species + DNA, envelope check against the anatomy, clock to 0. The
    // chosen animation stays, its weights are set to the target immediately.
    void setup(const PetDNA& dna, const Anatomy& a);
    // Clock and channel state to 0 (same sequence as directly after setup).
    void reset();

    // Idle: all channels to 256, animal stops (settles); None: all to 0 (rest pose),
    // locomotion off immediately; Walk/Run/Hop: gait fixed, speed stays (otherwise cruising speed).
    // Transition of the idle channels fadeMs.
    void setAnimation(AnimationId id, uint32_t fadeMs = 300);
    // Current state: None, Idle (standing) or the predominant gait.
    AnimationId animation() const;
    // Most recently requested animation.
    AnimationId requestedAnimation() const { return anim_; }

    // Target speed (Q8.8 px/s of the native buffer, >= 0); the gait follows the speed with
    // hysteresis (0 = stop). Limited to the top speed of the species and creature.
    void setMovementSpeed(fx pxPerSec);
    fx movementSpeed() const { return loco_.speed(); }
    fx targetSpeed() const { return loco_.targetSpeed(); }
    // Speed characteristics of this creature (Q8.8 px/s): cruising and top speed of a gait,
    // thresholds Walk -> fast and back.
    fx gaitCruise(AnimationId gait) const;
    fx gaitMaxSpeed(AnimationId gait) const;
    // Ground distance travelled (Q8.8 px, monotonic, wraps around).
    uint32_t travel() const { return loco_.travel(); }
    const Locomotor& locomotor() const { return loco_; }
    const LocoTuning& locoTuning() const { return ltune_; }
    // Hull over all locomotion poses (creature system, with stamps).
    const FxBox& locoEnvelope() const { return locoEnvelope_; }
    // Positions the legs according to the torso pose (locomotion) or re-enables the anchoring
    // (standing). Call after applyPose.
    void applyLegs(Skeleton& s) const;
    void setChannelWeight(AnimChannel c, int w256, uint32_t fadeMs = 0);
    int channelWeight(AnimChannel c) const;

    void setEmotion(Emotion e) { emotion_ = e; }
    Emotion emotion() const { return emotion_; }
    void setEmotionIntensity(uint8_t v) { emotionIntensity_ = v; }
    uint8_t emotionIntensity() const { return emotionIntensity_; }

    // Lets the clock run; returns: steps executed.
    int update(uint32_t dtMs);

    // Mixed deviation of all channels (weighted).
    void mix(PoseDelta& out) const;
    // Unweighted deviation of one channel (diagnostics, tests).
    void channelDelta(AnimChannel c, PoseDelta& out) const;

    EyeLid eyeLid() const;

    uint32_t steps() const { return steps_; }
    uint32_t timeMs() const { return steps_ * kAnimStepMs; }
    uint32_t stateHash() const;
    const IdleTuning& tuning() const { return tune_; }
    // Hull over all idle poses incl. rest pose (creature system, with stamps).
    const FxBox& envelope() const { return envelope_; }

    // Phases (diagnostics/tests).
    uint32_t breathPhase() const { return breathPhase_; }
    uint32_t wagPhase() const { return wagPhase_; }

private:
    struct Ear {
        int32_t x;  // deflection, 1/256 angle unit
        int32_t v;  // velocity per step
    };

    void stepFollow(int32_t dHead16);
    void step();
    void planBlink();
    void planEarTwitch();
    void planHeadEvent();
    void planPosture();
    void planWagBurst();
    void planNoseTwitch();
    int32_t noseDy() const;
    int32_t headAngle16() const;
    int32_t earKick256() const;
    int32_t emotionTail256() const;
    void computeEnvelope(const Anatomy& a);
    void extremeDelta(int posture, int breath, int headIdx, int earIdx, int tailIdx, PoseDelta& out) const;
    void setupLoco(const SpeciesDef& sp, const Anatomy& a);
    void updateLocoSpeeds();
    int resolveGait(AnimationId id) const;
    void computeLocoEnvelope(const Anatomy& a);
    uint8_t simulateGait(int g, const Anatomy& a, Skeleton& s, const AnatomyLimits& lim, FxBox& env, fx& top) const;

    IdleTuning tune_;
    LocoTuning ltune_;
    const LocomotionDef* locoDef_;
    Locomotor loco_;
    FxBox locoEnvelope_;
    SkeletonFamily family_;
    uint32_t seed_;
    FxBox envelope_;

    AnimationId anim_;
    Emotion emotion_;
    uint8_t emotionIntensity_;
    Tween weight_[kAnimChannels];

    uint32_t acc_;
    uint32_t steps_;

    // Breath
    uint32_t breathPhase_;
    uint32_t breathIncNow_;
    int32_t breathDepth_;  // /256
    Pcg32 rngBreath_;

    // Tail
    uint32_t wagPhase_;
    Tween wagAmp16_;
    Tween wagInc_;  // increment >> 8 (fits in int32)
    uint32_t nextWagBurst_;
    Pcg32 rngTail_;

    // Blink
    uint32_t blinkStart_;  // step of the current blink
    uint32_t nextBlink_;
    bool blinking_;
    bool pendingDouble_;
    uint32_t blinkCount_;
    Pcg32 rngBlink_;

    // Ears
    Ear ear_[2];  // 0 = far, 1 = near
    uint32_t nextTwitch_;
    uint32_t secondTwitch_;  // 0 = none
    uint8_t secondTwitchMask_;
    int32_t lastHead16_;
    Pcg32 rngEar_;

    // Head
    uint32_t swayPhase_;
    uint32_t headStart_;
    uint16_t headIn_, headHold_, headOut_;
    int32_t headTurn16_, headDx_, headDy_;
    uint32_t nextHead_;
    Pcg32 rngHead_;

    // Posture
    Tween postureTilt16_;
    uint32_t nextPosture_;
    Pcg32 rngPosture_;

    // Follow-through springs (Follow channel): x = deflection, v = velocity per step.
    struct Spring {
        int32_t x;
        int32_t v;
    };
    Spring tailS_;     // tail angle, 1/256 angle unit
    Spring wingS_[2];  // wing far/near angle, 1/256 angle unit (birds)
    Spring squashS_;   // torso grow, Q8.8
    uint32_t nextFlutter_;
    Pcg32 rngFollow_;

    // Nose twitching (part of the head channel)
    uint32_t noseStart_;
    uint32_t nextNose_;
    uint8_t noseCount_;
    Pcg32 rngNose_;
};

}  // namespace luxel

#endif /* LUXEL_ANIMATION_H */
