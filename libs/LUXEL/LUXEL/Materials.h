/*
 * LUXEL - materials: per-creature palette and coat patterns.
 *
 * The palette is small and has a fixed layout (PaletteIndex, exactly 16 entries): three
 * tones per coat color (shadow/base/light), plus outline, inner lines, eyes, nose,
 * accent (tongue or dark legs), ground shadow. The tones are derived from the
 * base color of the species table (shadow cooler and darker, light warmer and
 * lighter); the outline is a very dark tone of the primary color (not pure black).
 *
 * Dark coats (base tone does not reach the brightness kDarkCoatLum) are toned more calmly:
 * subtle light, markings of a light secondary color flat (no light, soft shadow)
 * and with the dark inner line of the primary color. Eyes on a dark ground get a
 * strongly lightened iris (buildPalette with darkEyes) and the stamp variants for dark
 * coats (Stamps.h); the pupil stays dark.
 *
 * Patterns are evaluated in body-local coordinates (creature system, rest position of the
 * bone) via integer hashes: they depend only on the pattern genes and the
 * material seed, not on facing or position, and move with the bone during an
 * animation.
 */
#ifndef LUXEL_MATERIALS_H
#define LUXEL_MATERIALS_H

#include <stdint.h>

#include "LUXEL/Anatomy.h"
#include "LUXEL/FixedMath.h"
#include "LUXEL/PetCanvas.h"
#include "LUXEL/PetDNA.h"

namespace luxel {

// Palette layout (16 entries, RGB565):
//   0 transparent            1 outer outline (very dark tone of the primary color)
//   2..4 primary shadow/base/light   5..7 secondary shadow/base/light
//   8 pupil/eye line         9 iris        10 glint
//   11 nose and inner ear (the species' nose color by coat brightness)
//   12 accent: tongue (dog) or dark legs (species with kQuadDarkLegs; dark tone of the
//      primary color). Never both at once (species data, host test).
//   13 ground shadow         14/15 inner line primary/secondary
enum PaletteIndex : uint8_t {
    kPalTransparent = 0,
    kPalOutline = 1,
    kPalPrimaryShadow = 2,
    kPalPrimaryBase = 3,
    kPalPrimaryLight = 4,
    kPalSecondaryShadow = 5,
    kPalSecondaryBase = 6,
    kPalSecondaryLight = 7,
    kPalEyeDark = 8,
    kPalEyeIris = 9,
    kPalEyeGlint = 10,
    kPalNose = 11,
    kPalAccent = 12,
    kPalGroundShadow = 13,
    kPalInnerLinePrimary = 14,
    kPalInnerLineSecondary = 15,
    kPalCount = 16,
    kPalFx = 32,  // from here on extras of the states and egg (States.cpp)
    kPalOutlineSecondary = 43,  // outline next to the secondary coat (Creature::lightingPass); after the effect colours of States.cpp
};
static_assert(kPalCount <= PetCanvas::kPaletteSize, "palette has at most 16 entries");

// A coat counts as dark if the brightness of its base tone is below this value (0..255).
constexpr int kDarkCoatLum = 72;

enum class Tone : uint8_t { Shadow = 0, Base = 1, Light = 2 };

// Coat color by pattern: primary, secondary color, or accent (dark legs).
enum class Coat : uint8_t { Primary = 0, Secondary = 1, Accent = 2 };

// Default color of the ground shadow (RGB565 palette entry kPalGroundShadow). The
// display adapter may adapt the entry to its ground after render().
constexpr Rgb kDefaultGroundShadow = {58, 82, 52};

// Fills canvas.palette from the DNA (entry 0 = 0). darkEyes: eyes lie on a dark
// ground (Creature measures this per DNA), the iris is lightened strongly.
void buildPalette(const PetDNA& dna, uint16_t* palette, bool darkEyes = false);  // palette: kPalCount entries

// Brightness 0..255 of an RGB565 value (like luminance()).
int luminance565(uint16_t c);

// Index of a coat tone (the accent has only one tone).
inline uint8_t coatIndex(Coat c, Tone t) {
    if (c == Coat::Accent) return kPalAccent;
    return static_cast<uint8_t>((c == Coat::Primary ? kPalPrimaryShadow : kPalSecondaryShadow) + static_cast<uint8_t>(t));
}

// Parameters for pattern evaluation (once per DNA/anatomy).
struct PatternContext {
    FurPattern pattern;
    uint8_t density;
    bool darkLegs;  // QuadShapeFlag kQuadDarkLegs of the species
    uint32_t seed;  // deriveSeed(dna.seed, SeedSalt::Material)
    fx bodyCx, bodyCy, bodyRx, bodyRy;
    fx headCx, headCy, headR;
    fx legTopY;
    fx tailEndX, tailEndY, tailEndR;  // tail tip (countershading)
};

PatternContext makePatternContext(const PetDNA& dna, const Anatomy& a);

// Coat color at a point (creature system, Q8.8) for a part.
Coat furCoat(const PatternContext& ctx, PartId part, fx lx, fx ly);

// Color of the muzzle (muzzle slot): depending on the pattern set off lighter or like the coat.
Coat muzzleCoat(const PatternContext& ctx);

}  // namespace luxel

#endif /* LUXEL_MATERIALS_H */
