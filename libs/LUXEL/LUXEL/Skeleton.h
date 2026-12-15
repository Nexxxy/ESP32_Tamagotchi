/*
 * LUXEL - skeleton: bones with parent index, local position and angle.
 *
 * Bones are in parent-first order (parent index < own index, root -1) so that
 * evaluate() computes the world transforms in a single pass. The rest pose
 * is fixed (rest); the current pose (pose) is rewritten by the pose mixer (Animation.h) every
 * frame as rest pose + channel deviations; resetPose() restores the rest pose.
 * evaluate() always computes completely from the pose (no accumulated errors).
 *
 * Anchored bones (setAnchored, legs of the quadrupeds) keep their world position of the
 * rest pose no matter how the parents move: paws stay planted on the ground
 * while torso and head breathe or shift.
 *
 * grow (Q8.8) enlarges the radii of the ellipses/capsules on this bone (breathing
 * of the torso); it is not inherited by children.
 *
 * Creature coordinates (Q8.8): x points forward (towards the head), y down, origin
 * on the ground below the creature. Mirroring (facing left) happens only during
 * rasterization (Creature), not in the skeleton: world transforms are always "to the right".
 */
#ifndef LUXEL_SKELETON_H
#define LUXEL_SKELETON_H

#include <stdint.h>

#include "LUXEL/FixedMath.h"

namespace luxel {

constexpr int kMaxBones = 16;

// Extra bones of the bird family (after the QuadBone bones; parent: Body). The birds
// use the same 13 base bones: Snout = facial disc, ears = feather tufts, the
// four legs coincide in pairs (two visible legs).
constexpr int kBoneWingFar = 13;
constexpr int kBoneWingNear = 14;

// Named bones of the quadruped family (index = order, parent-first).
enum class QuadBone : uint8_t {
    Root = 0,  // ground below the torso
    Body,      // torso center
    Chest,     // chest (front of the torso)
    Head,      // head center
    Snout,     // snout base
    EarFar,    // ear base, far side
    EarNear,   // ear base, near side
    TailBase,  // tail base
    TailMid,   // tail middle
    LegFarBack,
    LegNearBack,
    LegFarFront,
    LegNearFront,
    Count
};

struct Bone {
    int8_t parent;  // -1 = root
    int16_t x;      // position relative to the parent bone (Q8.8, in the parent system)
    int16_t y;
    int16_t angle;  // rotation relative to the parent (1/256 of a turn)
    int16_t grow;   // radius growth of the parts on this bone (Q8.8, rest pose 0)
};

struct BoneWorld {
    fx x;  // position in the creature system (Q8.8)
    fx y;
    int16_t angle;  // accumulated angle
    int16_t grow;   // radius growth (not inherited)
};

class Skeleton {
public:
    void clear();

    // Appends a bone; parent must already exist (parent-first). Returns the
    // index or -1 (full or invalid parent).
    int addBone(int parent, fx x, fx y, int angle = 0);

    uint8_t count() const { return count_; }
    const Bone& rest(int i) const { return rest_[i]; }
    Bone& pose(int i) { return pose_[i]; }
    const Bone& pose(int i) const { return pose_[i]; }

    // Moves the rest position of a bone (and the pose with it).
    void moveRest(int i, fx dx, fx dy);

    void resetPose();

    // Bone i keeps its world position of the rest pose (see above).
    void setAnchored(int i, bool on = true);
    bool isAnchored(int i) const { return (anchorMask_ >> i) & 1u; }
    // Anchoring is active (default) or suspended: locomotion (Locomotion.h) sets the legs
    // itself and switches anchoring off while it is faded in; in idle it applies again.
    void setAnchorsActive(bool on) { anchorsActive_ = on; }
    bool anchorsActive() const { return anchorsActive_; }

    // true if every parent index is smaller than the bone's own index.
    bool isParentFirst() const;

    // World transforms of the current pose (out: count() entries).
    void evaluate(BoneWorld* out) const;
    // Only the first n bones (parent-first: sufficient for the parents of their children), without
    // anchoring (locomotion).
    void evaluateFirst(BoneWorld* out, int n) const;

    // World transforms of the rest pose.
    void evaluateRest(BoneWorld* out) const;

    // Point (lx, ly) in a bone's system -> creature system.
    static void toWorld(const BoneWorld& b, fx lx, fx ly, fx& wx, fx& wy);

private:
    Bone rest_[kMaxBones];
    Bone pose_[kMaxBones];
    uint16_t anchorMask_ = 0;
    uint8_t count_ = 0;
    bool anchorsActive_ = true;
};

}  // namespace luxel

#endif /* LUXEL_SKELETON_H */
