/*
 * LUXEL - anatomy: parts (geometry primitives) attached to skeleton bones.
 *
 * Each part is attached to a bone and has its shape in that bone's local system; the
 * world placement only results from the evaluated skeleton (rest pose or animated pose:
 * bones rotate/move, the anatomy stays). The anatomy is only rebuilt when the DNA
 * changes (buildAnatomy).
 *
 * Shapes (parameters p[] in Q8.8, local to the bone):
 *   Ellipse  p0,p1 centre, p2,p3 radii (rotate with the bone: rotated ellipse)
 *   Capsule  p0,p1 start, p2,p3 end, p4 start radius, p5 end radius; aux > 0: the end
 *            lies in the system of bone aux-1 (neck: the end follows the head)
 *   Polygon  aux corners (3..4), p0..p7 corner x/y
 *   Stamp    p0,p1 anchor point, aux stamp id (small indexed bitmaps, Materials.h)
 * Radii of ellipse/capsule grow by BoneWorld::grow of their bone (breathing).
 *
 * Groups determine outlines: if a pixel borders a group lying further in front, it
 * gets an inner outline (Creature.cpp). Parts of the same group merge.
 */
#ifndef LUXEL_ANATOMY_H
#define LUXEL_ANATOMY_H

#include <stdint.h>

#include "LUXEL/FixedMath.h"
#include "LUXEL/PetDNA.h"
#include "LUXEL/Skeleton.h"

namespace luxel {

constexpr int kMaxParts = 28;

enum class ShapeType : uint8_t { Ellipse = 0, Capsule, Polygon, Stamp };

// What a part represents (for patterns, validation, tools).
enum class PartId : uint8_t {
    GroundShadow = 0,
    Body,
    Chest,
    Neck,
    Head,
    Snout,
    Nose,
    Eye,
    Tongue,
    EarFar,
    EarNear,
    TailBase,
    TailTip,
    LegFarBack,
    LegFarFront,
    LegNearBack,
    LegNearFront,
    PawFarBack,
    PawFarFront,
    PawNearBack,
    PawNearFront,
    InnerEar,  // 1-px stamp on the near ear (drawn only on pixels of the ear)
    Wing,      // wing (birds)
    Count
};

// Material slot of a part; Fur follows the fur pattern (primary or secondary).
enum class MaterialSlot : uint8_t { Fur = 0, Secondary, Muzzle, Eye, Nose, Tongue, GroundShadow, ClothA, ClothB };

// Outline groups, order = depth (back -> front).
enum class PartGroup : uint8_t { Shadow = 0, FarLegs, Tail, EarFar, Body, Head, EarNear, Count };

// Part flags.
enum PartFlag : uint8_t {
    kPartFar = 1u << 0,      // far side: always shadow tone
    kPartDarker = 1u << 1,   // one tone darker than the lighting gives (ears)
    kPartNoShade = 1u << 2,  // base tone only (small details)
};

struct Part {
    PartId id;
    uint8_t bone;   // index in the skeleton
    int8_t attach;  // part it must be attached to (validation), -1 = none
    ShapeType shape;
    MaterialSlot material;
    PartGroup group;
    int8_t layer;   // draw order (small = first)
    uint8_t flags;  // PartFlag
    uint8_t aux;    // polygon: corner count, stamp: id
    int16_t p[8];   // shape parameters (Q8.8, local)
};

// Axis-aligned rectangle in Q8.8.
struct FxBox {
    fx x0, y0, x1, y1;
};

struct Anatomy {
    Skeleton skeleton;
    Part parts[kMaxParts];
    uint8_t count = 0;
    uint8_t order[kMaxParts];  // part indices sorted by layer (stable)
    int16_t scale256 = 256;    // overall scale after fitting (256 = 1.0)
    FxBox bounds{0, 0, 0, 0};  // hull in rest pose (creature system, with stamps, without outline
                               // and ground shadow)

    // Characteristic values for patterns (creature system, rest pose).
    fx bodyCx = 0, bodyCy = 0, bodyRx = 0, bodyRy = 0;
    fx headCx = 0, headCy = 0, headR = 0;
    fx legTopY = 0;
    fx tailEndX = 0, tailEndY = 0, tailEndR = 0;  // tail end and radius there
};

// Allowed range of the creature system relative to the anchor point (Q8.8): the creature must
// fit into the native buffer with a 1 px outline when the anchor is at the default position
// (Creature::kDefaultAnchorX/Y).
struct AnatomyLimits {
    fx minX, maxX, minY, maxY;
};
AnatomyLimits defaultAnatomyLimits();

// Builds skeleton and parts from the DNA (deterministic, fits the creature into the limits).
// The DNA is not modified beforehand; buildAnatomy reads invalid fields the way validateDNA
// would repair them (the caller should validate).
void buildAnatomy(const PetDNA& dna, Anatomy& out, int size256 = 256);

// Validation findings (bit mask).
enum AnatomyIssue : uint16_t {
    kIssueNone = 0,
    kIssueCount = 1u << 0,        // part or bone count beyond capacity
    kIssueSkeleton = 1u << 1,     // not parent-first or invalid bone index
    kIssueDetached = 1u << 2,     // part does not touch its attach part
    kIssueFloatingEye = 1u << 3,  // eye/nose not inside the head or on the snout
    kIssueBounds = 1u << 4,       // outside the limits
    kIssueFloating = 1u << 5,     // paw not on the ground
    kIssueDegenerate = 1u << 6,   // radius <= 0 or too few polygon corners
    kIssueMissing = 1u << 7,      // mandatory part missing (body, head, eye, 4 legs)
};

// liftedPaws: locomotion - paws may hover above the ground (swing, flight) but must not
// sink below it (kIssueFloating then means "below the ground").
uint16_t validateAnatomy(const Anatomy& a, const AnatomyLimits& limits, bool liftedPaws = false);

// Hull of a part in the creature system for given world transforms.
FxBox partBounds(const Part& part, const BoneWorld* world);

// End points of a capsule in the creature system (respects the end bone aux-1).
void capsuleEnds(const Part& part, const BoneWorld* world, fx& x0, fx& y0, fx& x1, fx& y1);

// Hull of all parts except the ground shadow; stamps only with withStamps.
FxBox creatureBounds(const Anatomy& a, const BoneWorld* world, bool withStamps);

// Union of two hulls.
FxBox unionBox(const FxBox& a, const FxBox& b);

}  // namespace luxel

#endif /* LUXEL_ANATOMY_H */
