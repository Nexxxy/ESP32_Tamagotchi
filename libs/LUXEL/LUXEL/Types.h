/*
 * LUXEL - shared, strongly typed enumerations of the engine.
 *
 * The values of the gene enumerations appear as they are in the serialized DNA: never change
 * order and numbers, only append at the end (and increase the DNA version when the
 * meaning of existing values changes).
 */
#ifndef LUXEL_TYPES_H
#define LUXEL_TYPES_H

#include <stdint.h>

namespace luxel {

enum class SpeciesId : uint8_t { Dog = 0, Cat, Rabbit, Fox, Owl, Count };

// Skeleton family: determines the bones and the anatomy blueprint (dog, cat, rabbit and fox
// are quadrupeds, the owl is a bird).
enum class SkeletonFamily : uint8_t { Quadruped = 0, Bird, Count };

// Shapes are variants of the family's blueprint, not species: which ones a species
// may produce is determined by the mask and weights of its SpeciesDef.
//   Long    long, upright spoon ear (capsule)
//   Sweep   long tail, set low, curving upwards towards the tip (J shape)
//   Low     tail carried flat to the back, sloping slightly (brush)
//   Slit    eye with iris and vertical pupil
//   Stripes      darker stripes (tabby) on torso, head, legs and tail
//   Countershade light belly, throat, cheeks, snout and tail tip
enum class EarShape : uint8_t { Floppy = 0, Erect, Button, Long, Count };
enum class TailShape : uint8_t { Up = 0, Curled, Down, Stub, Sweep, Low, Count };
enum class SnoutShape : uint8_t { Short = 0, Medium, Long, Count };
enum class EyeShape : uint8_t { Round = 0, Dot, Tall, Happy, Slit, Count };
enum class FurPattern : uint8_t { Solid = 0, Bicolor, Spots, Patches, Saddle, Stripes, Countershade, Count };

enum class Facing : uint8_t { Right = 0, Left };

// Color 8:8:8 (tables in flash, ramps are computed from them).
struct Rgb {
    uint8_t r;
    uint8_t g;
    uint8_t b;
};

constexpr uint16_t toRgb565(Rgb c) {
    return static_cast<uint16_t>(((c.r & 0xF8) << 8) | ((c.g & 0xFC) << 3) | (c.b >> 3));
}

// Bit mask for the allowed enumeration values of a species.
template <class E>
constexpr uint8_t bitOf(E e) {
    return static_cast<uint8_t>(1u << static_cast<uint8_t>(e));
}

}  // namespace luxel

#endif /* LUXEL_TYPES_H */
