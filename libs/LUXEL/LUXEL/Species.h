/*
 * LUXEL - data-driven species definitions (constexpr tables in flash).
 *
 * A species is only data: allowed gene ranges, weights for generation, color tables,
 * proportions and shape factors of its skeleton family, and the parameters of the idle
 * animation. The blueprint (bones, parts) belongs to the family (Quadruped, Anatomy.cpp)
 * and is shared by all quadrupeds; dog, cat, rabbit and fox are each one table entry in
 * Species.cpp. The ranges and masks enforce recognizability: a rabbit always has long ears
 * and a stub tail, a dog stays a dog, no matter which genes lie within the allowed range.
 *
 * Lengths in Q8.8 pixels of the native buffer (T(45) = 4.5 px), genes 0..255.
 */
#ifndef LUXEL_SPECIES_H
#define LUXEL_SPECIES_H

#include <stdint.h>

#include "LUXEL/FixedMath.h"
#include "LUXEL/Types.h"

namespace luxel {

// Allowed range of a continuous gene (inclusive).
struct GeneRange {
    uint8_t lo;
    uint8_t hi;
};

// Percent -> factor /256, integer as in the blueprint (P(84) = 215). For readable tables.
constexpr int16_t P(int percent) {
    return static_cast<int16_t>(percent * 256 / 100);
}

// Bit flags of the quadruped shape (QuadrupedShape::flags).
enum QuadShapeFlag : uint8_t {
    // Dark lower legs ("socks", fox): the lower two thirds of all legs in the accent color
    // kPalAccent (dark tone of the base color, Materials.h), the near-side legs above that
    // one tone darker. A species with this flag shows no tongue (tongueTemperament 0):
    // tongue and lower legs share the slot.
    kQuadDarkLegs = 1u << 0,
    kQuadPlainEars = 1u << 1,  // near ear lit normally instead of one tone darker
    kQuadInnerEar = 1u << 2,   // 1 px inner ear in the nose color on the near ear (cat, rabbit)
};

// Shape factors of the quadruped blueprint relative to the base dimensions (1/256, 256 = 100 %).
// They determine how the parts sit relative to each other; the dog's values yield exactly the
// blueprint from part A. A species thus changes posture and build without its own render code
// (rabbit: hip larger and higher than the chest, long hind paws).
struct QuadrupedShape {
    int16_t hipR;        // hip radius / bodyRy
    int16_t chestDrop;   // chest lower than the hip / bodyRy (large: hindquarters higher)
    int16_t headXChest;  // head in front of the chest: fraction of chestR ...
    int16_t headXHead;   // ... plus fraction of headR
    int16_t headYBody;   // head above the chest: fraction of bodyRy ...
    int16_t headYHead;   // ... plus fraction of headR
    int16_t headRx;      // head ellipse / headR
    int16_t headRy;
    int16_t neckR;   // neck radius / headR
    int16_t neckY;   // neck attachment above the chest / chestR
    int16_t snoutX;  // snout attachment in the head / headR
    int16_t snoutY;
    int16_t eyeX;  // eye in front of / above the head center / headR
    int16_t eyeY;
    int16_t earShiftX;   // ear attachment in addition to the ear shape's position / headR (+ = forward)
    int16_t earShiftY;   // (+ = lower)
    int16_t earW;        // width/thickness of the ears relative to the ear shape
    int16_t legTopBack;  // leg radius at the attachment / leg radius (hind leg: thigh)
    int16_t legTopFront;
    int16_t legRFront;  // radius of the front legs / legR
    int16_t pawXBack;   // paw center in front of the leg axis / leg radius
    int16_t pawXFront;
    int16_t pawRxBack;  // half paw length / leg radius (rabbit: long hind paw)
    int16_t pawRxFront;
    // Reserves when fitting (Q8.8 pixels) for the idle animation: top (raising the head,
    // long ears), sideways (long tail, long snout), lower edge of a low-carried tail
    // (y, + = below the ground). Larger reserves make the animal somewhat smaller, but spare
    // damping its movement.
    int16_t fitHeadroom;
    int16_t fitMarginX;
    int16_t tailFloor;
    uint8_t flags;  // QuadShapeFlag
};

// Proportions of the quadruped family; [0] at gene 0, [1] at gene 255.
struct QuadrupedProportions {
    int16_t bodyRx[2];                                        // half body length (bodyLength)
    int16_t bodyRy[2];                                        // half body height (bodySize)
    int16_t headR[2];                                         // head radius (headSize)
    int16_t legLen[2];                                        // visible leg length (legLength)
    int16_t legR[2];                                          // leg radius (bodySize)
    int16_t earLen[static_cast<int>(EarShape::Count)][2];     // per ear shape (earLength)
    int16_t tailLen[2];                                       // (tailLength)
    int16_t tailR[2];                                         // tail thickness base/tip
    int16_t snoutRx[static_cast<int>(SnoutShape::Count)][2];  // per snout shape (spread)
    int16_t snoutRy[2];                                       // (headSize)
    uint8_t slimToRound[2];                                   // factor/256 on bodyRy: slim (gene 0) .. round (gene 255)
    // Overall scale /256 over bodySize (small .. sturdy): starting value of the fitting, which
    // shrinks large animals further. 256/256 = no size spread.
    int16_t sizeScale[2];
    // Surcharges /256 at bodySize 0 (falling linearly to 0 at 255): small animals have a
    // relatively larger head and relatively longer legs (dwarf-dog proportion; this keeps
    // even a small dog long-legged enough not to look like a crouching rabbit).
    int16_t smallHead;
    int16_t smallLegs;
    QuadrupedShape shape;
};

// Weights of the generation (generateDNA) per enumeration value; 0 = never generated.
struct SpeciesWeights {
    uint8_t ear[static_cast<int>(EarShape::Count)];
    uint8_t tail[static_cast<int>(TailShape::Count)];
    uint8_t snout[static_cast<int>(SnoutShape::Count)];
    uint8_t eye[static_cast<int>(EyeShape::Count)];
    uint8_t pattern[static_cast<int>(FurPattern::Count)];
};

// Parameters of the procedural idle animation (Animation.h) per species. Times in ms,
// angles in 1/256 revolution, lengths Q8.8. Ranges [0]..[1] are spread over a gene or
// the behavior randomness (comment per field). Each species moves differently solely through
// this record (cat: slow tail swinging, rabbit: fast breathing and nose twitching).
struct IdleAnimDef {
    uint16_t breathPeriodMs[2];                                 // breath: small (bodySize 0) .. sturdy animal (255)
    int16_t breathGrow;                                         // body radius growth when inhaling (Q8.8)
    int16_t breathLift;                                         // raising of neck/head when inhaling (Q8.8, rounded to pixels)
    uint8_t breathJitter;                                       // spread per breath (/256, period and depth)
    uint16_t wagPeriodMs[2];                                    // wag period: calm .. excited (temperament)
    uint8_t wagAmp[2];                                          // wag amplitude calm .. excited (angle)
    uint8_t wagLag;                                             // phase offset per tail segment (1/256 period)
    uint16_t tailShapeAmp[static_cast<int>(TailShape::Count)];  // factor/256 per shape
    uint16_t wagBurstMs[2];                                     // duration of a wag mood (alternates between pause .. wagging)
    uint16_t blinkMs[2];                                        // interval between two blinks
    uint8_t doubleBlink;                                        // chance of a double blink (/256)
    uint16_t earTwitchMs[2];                                    // interval between two ear twitches
    uint8_t earTwitchAmp;                                       // deflection of a twitch (angle)
    uint16_t headEventMs[2];                                    // interval of head movements (curiosity: personality)
    uint8_t headTurnAmp;                                        // head tilt/raise (angle)
    uint16_t headSwayMs;                                        // period of the gentle head swaying
    uint8_t headSwayAmp16;                                      // amplitude of the head swaying (1/16 angle)
    uint16_t postureMs[2];                                      // interval of posture changes
    uint8_t postureTilt;                                        // body tilt on posture change (angle)
    uint8_t headEventWeights[4];                                // head event: raise, sniff, look around, prick up
    uint16_t noseTwitchMs[2];                                   // interval between two nose-twitch sequences
    int16_t noseTwitchAmp;                                      // stroke of the snout when twitching (Q8.8, 0 = no twitching)
};

// Locomotion (Locomotion.h): procedural gaits without stored frames. All lengths relative
// to the creature's leg length L (reference: hip to paw sole, shorter leg pair), speeds in
// leg lengths per second (Q8.8), angles in 1/16 angle unit, phases in 1/256 cycle. Leg order
// like the bones: far hind, near hind, far fore, near fore.
struct GaitDip {
    uint8_t phase;  // center of the dip in the cycle (/256)
    uint8_t width;  // width (/256, 0 = none)
    int16_t depth;  // body lower (Q8.8 px): crouch before take-off, compression after landing
};

struct GaitDef {
    uint16_t periodMs[2];  // cycle duration slowest .. fastest step; [0] = 0: gait missing
    uint8_t duty[2];       // stance fraction (/256) of the hind and of the fore legs
    uint8_t phase[4];      // phase offset per leg (/256): far hind, near hind, far fore, near fore
    uint8_t stride;        // half stride length A / L (/256): how far the paw lands ahead of/behind the rest position
    uint8_t lift;          // step height / L (/256)
    int16_t cruise;        // cruise speed for setAnimation without speed (L/s, Q8.8)
    int16_t bob;           // body bobbing (Q8.8 px, downward), twice per cycle
    uint8_t bobPhase;      // /256
    int16_t pitch;         // body pitching (1/16 angle, + = nose lower), once per cycle
    uint8_t pitchPhase;    // /256
    int16_t nod;           // head nodding (1/16 angle), twice per cycle
    uint8_t nodPhase;      // /256
    uint8_t headLevel;     // fraction of the body pitching that the head compensates (/256)
    int16_t tailLift;      // tail raised (-) or lowered (+) when running (1/16 angle)
    int16_t tailSwing;     // tail swinging in rhythm (1/16 angle), once per cycle
    uint8_t tailPhase;     // /256
    uint8_t tailKeep;      // fraction of the idle wagging that continues under the gait (/256)
    int16_t earBack;       // ears laid back (1/16 angle, direction per ear shape)
    int16_t flight;        // highest flight height in phases without ground contact (Q8.8 px; the
                           // envelope check limits it to whole pixels per creature)
    uint8_t flightSpeed;   // ground speed in flight relative to the mean (/64, 64 = uniform)
    GaitDip dip[2];        // dips of the body (hopping: crouch, landing)
};

enum class GaitId : uint8_t { Walk = 0, Run, Hop, Count };
constexpr int kGaitCount = static_cast<int>(GaitId::Count);

struct LocomotionDef {
    GaitDef gait[kGaitCount];  // Walk, Run, Hop (missing gait: periodMs[0] = 0)
    uint8_t fastGait;          // GaitId for fast movement (Run; rabbit: Hop)
    int16_t fastUp;            // switch Walk -> fast gait from ... (L/s, Q8.8)
    int16_t fastDown;          // ... back to Walk below (hysteresis)
    int16_t accel;             // acceleration and deceleration (L/s^2, Q8.8)
};

constexpr int kMaxCoatColors = 12;
constexpr int kMaxEyeColors = 6;

struct SpeciesDef {
    SpeciesId id;
    const char* name;
    SkeletonFamily family;

    // Continuous genes (validateDNA clamps into these ranges).
    GeneRange bodyShape;
    GeneRange bodySize;
    GeneRange bodyLength;
    GeneRange headSize;
    GeneRange earLength;
    GeneRange tailLength;
    GeneRange legLength;
    GeneRange patternDensity;
    GeneRange personality;
    GeneRange temperament;

    // Allowed enumeration values (bitmasks, bitOf()).
    uint8_t earMask;
    uint8_t tailMask;
    uint8_t snoutMask;
    uint8_t eyeMask;
    uint8_t patternMask;

    SpeciesWeights weights;

    // Coat colors (primary and secondary from the same table, each with its own weights;
    // weight 0 = not allowed in this role) and eye colors.
    uint8_t coatCount;
    Rgb coat[kMaxCoatColors];
    uint8_t coatWeight[kMaxCoatColors];
    uint8_t secondaryWeight[kMaxCoatColors];
    uint8_t eyeCount;
    Rgb eye[kMaxEyeColors];
    uint8_t eyeWeight[kMaxEyeColors];

    // Minimum brightness difference (0..255) between primary and secondary color.
    uint8_t minSecondaryContrast;

    // Nose color for a light or dark base coat (brightness < kDarkCoatLum, Materials.h);
    // also the color of the inner ear (kQuadInnerEar).
    Rgb nose[2];
    // Tongue visible from this temperament on (0 = never).
    uint8_t tongueTemperament;

    QuadrupedProportions quad;

    IdleAnimDef idle;

    LocomotionDef loco;
};

// Definition of a species; unknown ids yield the dog (callers check beforehand with
// isValidSpecies, validateDNA repairs an unknown species to the dog).
const SpeciesDef& speciesDef(SpeciesId id);

// true if id is a defined species.
bool isValidSpecies(uint8_t id);

// Brightness 0..255 (weighted sum, integer).
int luminance(Rgb c);

}  // namespace luxel

#endif /* LUXEL_SPECIES_H */
