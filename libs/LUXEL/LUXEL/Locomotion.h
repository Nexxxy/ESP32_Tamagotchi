/*
 * LUXEL - procedural locomotion of quadrupeds (walking, running, hopping) without
 * stored frames.
 *
 * Gait model: A gait phase (Q32 of a cycle) runs at the cadence; each leg has a phase
 * offset and a stance fraction (duty, per leg pair). In the stance phase the paw stands
 * fixed on the ground: its position in the creature system is the touchdown point minus the
 * ground distance covered since then (travel), so it does not slip, no matter how speed,
 * cadence or gait change. In the swing phase the paw lifts off (sine arc) and swings
 * smoothly to the next touchdown point A ahead of the rest position. Cadence and stride
 * follow the speed: stride A grows up to the anatomical limit (stride x leg length L), above
 * that the frequency rises, with the cycle duration between the limits of the gait. Phases
 * without a stance leg are flight phases: there the body follows a parabola (flight), and
 * the ground distance can pass faster (flightSpeed) - this is how the rabbit's hop
 * (crouch, stretch, flight, landing on the front legs, compression) arises purely from its
 * gait data.
 *
 * Treadmill: The animal stays in place in the buffer; travel() is the distance covered (Q8.8
 * px, monotonic), with which the caller scrolls the ground (Creature::groundOffset).
 *
 * Gait selection: target speed (px/s, Q8.8) with acceleration; automatically Walk below, the
 * fast gait (Run, rabbit: Hop) above the species' thresholds (hysteresis). Gait changes
 * blend the parameters over kGaitBlendMs; each leg keeps its own phase offset and adjusts
 * it only in the swing phase (at most half the phase speed, shortest path), so that no
 * stance phase gets longer. The weight of locomotion against idle blends over kLocoFadeMs.
 * When the animal stops, it puts its paws onto the rest position in quick steps (settling,
 * 1/8 px), then it fades out and the anchoring of the legs takes over again.
 *
 * Foot placement (solveLegs): per leg an angle around the hip plus compression along the
 * leg axis, so that paw center and paw sole lie exactly on the target (the residual error of
 * the angle resolution is compensated by a subpixel offset of the leg attachment). Not
 * two-bone IK: for legs 2 to 6 px long a rigid capsule is enough, which rotates and slides
 * into the body; if a leg does not reach the target (flight), it hangs stretched.
 *
 * All integer, fixed 16 ms step (Animator), no heap.
 */
#ifndef LUXEL_LOCOMOTION_H
#define LUXEL_LOCOMOTION_H

#include <stdint.h>

#include "LUXEL/Anatomy.h"
#include "LUXEL/FixedMath.h"
#include "LUXEL/Skeleton.h"
#include "LUXEL/Species.h"

namespace luxel {

constexpr int kLegs = 4;                // order of the bones: far hind, near hind, far fore, near fore
constexpr uint32_t kLocoFadeMs = 240;   // idle <-> locomotion
constexpr uint32_t kGaitBlendMs = 400;  // gait A -> B
constexpr uint32_t kLocoStepMs = 16;    // = kAnimStepMs (Animation.h checks this)

// One leg of the creature (from the anatomy, per DNA).
struct LegRig {
    uint8_t bone;
    int16_t pawCx, pawCy, pawRx, pawRy;  // paw ellipse in the bone system
    fx restX, restY;                     // contact point (paw center, sole) in rest pose (creature system)
    int32_t refAngle16;                  // direction attachment -> contact point (local, 1/16 angle)
    fx reach;                            // distance attachment -> contact point
};

// Per-creature derived gait parameters (Animator::setup, envelope check).
struct LocoTuning {
    fx legLen;                   // reference leg length L (shortest leg)
    uint8_t present;             // bitmask of available gaits
    uint8_t fastGait;            // GaitId of the fast gait
    fx stride[kGaitCount];       // half stride length A (after damping)
    fx lift[kGaitCount];         // step height
    fx flight[kGaitCount];       // flight height (whole pixels)
    int16_t motion[kGaitCount];  // damping of nodding and tail (/256)
    int16_t sink[kGaitCount];    // damping of bobbing and sinking (/256; keeps the body out of the ground)
    int32_t vMax[kGaitCount];    // highest speed of the gait (Q8.8 px/s)
    int32_t cruise[kGaitCount];  // cruise speed (Q8.8 px/s)
    int32_t fastUp, fastDown;    // thresholds (Q8.8 px/s)
    int32_t accel;               // Q8.8 px/s^2
    int8_t earSign;              // direction "ear back" of the ear shape
    LegRig leg[kLegs];
};

// Blended parameters of the current gait (phases Q16: 65536 = one cycle).
struct GaitParams {
    int32_t tMin, tMax;  // ms
    int32_t duty[2];     // Q16, hind/fore legs
    int32_t off[kLegs];  // Q16
    fx stride, lift, bob, flight;
    int32_t bobPhase, pitch16, pitchPhase, nod16, nodPhase, headLevel;
    int32_t tailLift16, tailSwing16, tailPhase, tailKeep, earBack16;
    int32_t flightSpeed;  // /64
    int32_t dipPhase[2], dipWidth[2];
    fx dipDepth[2];
    // Derived: fraction without a stance leg (Q16), ground speed in flight and on the ground (/256),
    // fraction of the cycle distance covered by the longest-standing leg (Q16).
    int32_t gap, fFlight, fGround, df;
};

// Result of a step (unweighted; the mixer weights it with weight).
struct LocoPose {
    int32_t weight;  // 0..256 (smoothed)
    int32_t bodyDy;  // Q8.8 (+ = lower)
    int32_t bodyAngle16, headAngle16, tailBase16, tailMid16, earTarget16;
    int32_t tailKeep;  // /256
    int32_t wing16;    // wing (birds): raised and flapping in flight
    fx footX[kLegs];   // paw relative to the rest position (creature system, + = forward)
    fx footLift[kLegs];
};

// Direction of a vector relative to "straight down" (1/16 angle unit; vector
// (0, +y) = 0, backward (-x) positive, like Skeleton angles, clockwise).
int32_t downAngle16(fx dx, fx dy);

// Legs of the creature from the anatomy (paws, rest positions, L).
void buildLegRig(const Anatomy& a, LocoTuning& t);

// Parameters of gait g for this creature (without blending).
void gaitParams(const LocomotionDef& def, const LocoTuning& t, int g, GaitParams& out);
// Blend a -> b (t256 0..256) including derived values.
void blendGait(const GaitParams& a, const GaitParams& b, int t256, GaitParams& out);
void deriveGait(GaitParams& p);

// Sets the leg poses (angle + compression) so that the paws stand at rest position + offset
// (offset times w256/256). The body must already be in its pose.
void solveLegs(Skeleton& s, const LocoTuning& t, const fx* footX, const fx* footLift, int w256);

class Locomotor {
public:
    Locomotor() { reset(); }
    void reset();

    // Target speed (Q8.8 px/s, >= 0) and gait (-1 = automatic by speed).
    void setTarget(int32_t speed, int gait);
    // Stand immediately (no settling), weight 0.
    void stopNow();
    // Sandbox of the envelope check: gait g fully faded in, speed v.
    void startAt(int g, int32_t v);

    void step(const LocomotionDef& def, const LocoTuning& t);

    const LocoPose& pose() const { return pose_; }
    bool active() const { return weight_ > 0 || on_; }
    int32_t weight() const { return pose_.weight; }
    int32_t speed() const { return v_; }
    int32_t targetSpeed() const { return vTarget_; }
    uint32_t travel() const { return travel_; }
    uint32_t phase() const { return phase_; }
    int dominantGait() const { return blend_ >= 128 ? gB_ : gA_; }
    int forcedGait() const { return forced_; }
    bool legInStance(int i) const { return legs_[i].stance != 0; }
    bool inFlight() const { return flight_; }
    int32_t periodMs() const { return periodMs_; }
    int32_t earKick() const { return earKick_; }
    // Vertical acceleration of the torso (Q8.8 px per step^2, weighted): drives the secondary motion (squash, tail, wings).
    int32_t bodyAccel() const { return accel_; }
    uint32_t stateHash() const;

private:
    struct Leg {
        fx x, lift, xTD, xLO;
        uint32_t travelTD;
        int32_t off;     // own phase offset (Q16): follows the gait only in the swing phase
        uint8_t stance;  // 0 swing, 1 stance, 2 new (start)
    };
    void chooseGait(const LocoTuning& t);

    int32_t weight_;  // 0..256 linear (pose_.weight smoothed)
    bool on_;
    uint8_t gA_, gB_;
    int32_t blend_;  // 0..256 linear
    int8_t forced_;
    int32_t vTarget_, v_, vRem_;
    uint32_t phase_;
    uint32_t travel_, travelRem_;
    int32_t periodMs_;
    Leg legs_[kLegs];
    bool flight_;
    int32_t dy1_, dy2_;
    int32_t earKick_;
    int32_t accel_;
    LocoPose pose_;
};

}  // namespace luxel

#endif /* LUXEL_LOCOMOTION_H */
