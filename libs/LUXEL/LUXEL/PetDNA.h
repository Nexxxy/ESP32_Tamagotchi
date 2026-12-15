/*
 * LUXEL - genome of a creature (PetDNA) and its serialization.
 *
 * The DNA is small and complete: anatomy, colors and patterns arise from it alone
 * (deterministically). Continuous genes are 0..255 and are mapped by the species
 * onto its proportions; shapes are enumerations, colors are indices into the
 * species' color tables.
 *
 * Serialized (serializeDNA) in a fixed byte order, independent of the struct layout,
 * kDnaSerializedSize = 26 bytes:
 *   [0] 'P' (0x50)  [1] version  [2] species  [3..6] seed (little endian)
 *   [7] bodyShape [8] bodySize [9] bodyLength [10] headSize [11] earShape [12] earLength
 *   [13] tailShape [14] tailLength [15] legLength [16] snoutShape [17] eyeShape
 *   [18] primaryColor [19] secondaryColor [20] eyeColor [21] pattern [22] patternDensity
 *   [23] personality [24] temperament  [25] CRC-8 (polynomial 0x07) over [0..24]
 */
#ifndef LUXEL_PETDNA_H
#define LUXEL_PETDNA_H

#include <stddef.h>
#include <stdint.h>

#include "LUXEL/Types.h"

namespace luxel {

// Generator/format version of the DNA. Increase it when the same genes should yield a
// different animal or when the format changes. Version 2: new look (size variation
// of the dog, eye contrast, calmer dark coat, inner ear, fox with dark legs);
// the byte layout is unchanged, deserializeDNA does not read version 1 data.
constexpr uint8_t kDnaVersion = 2;
constexpr uint8_t kDnaMagic = 0x50;  // 'P'
constexpr size_t kDnaSerializedSize = 26;

struct PetDNA {
    uint8_t version;
    SpeciesId species;
    uint32_t seed;  // original seed; source of the derived seeds (Prng.h)

    uint8_t bodyShape;   // slim (0) .. plump (255)
    uint8_t bodySize;    // small .. sturdy
    uint8_t bodyLength;  // short .. long
    uint8_t headSize;
    EarShape earShape;
    uint8_t earLength;
    TailShape tailShape;
    uint8_t tailLength;
    uint8_t legLength;
    SnoutShape snoutShape;
    EyeShape eyeShape;
    uint8_t primaryColor;    // Index in SpeciesDef::coat
    uint8_t secondaryColor;  // Index in SpeciesDef::coat
    uint8_t eyeColor;        // Index in SpeciesDef::eye
    FurPattern pattern;
    uint8_t patternDensity;
    uint8_t personality;  // part A: head posture; part B: behavior
    uint8_t temperament;  // part A: tongue visible from 176; part B: behavior
};

bool operator==(const PetDNA& a, const PetDNA& b);
inline bool operator!=(const PetDNA& a, const PetDNA& b) {
    return !(a == b);
}

// New, valid genome of the species from a seed (deterministic).
PetDNA generateDNA(SpeciesId species, uint32_t seed);

// Clamps/repairs all fields to valid values of the species (unknown species ->
// dog, version -> kDnaVersion, genes into their ranges, shapes into the masks, color indices
// into the tables and onto colors allowed in their role (weight > 0), too little
// primary/secondary contrast -> highest-contrast allowed color).
// Returns: number of repaired fields (0 = was valid).
int validateDNA(PetDNA& dna);

// Modified copy: 1..3 genes slightly changed (shapes only within the species' masks),
// then validated. Seed and species stay.
PetDNA mutateDNA(const PetDNA& dna, uint32_t seed);

// Writes the DNA (kDnaSerializedSize bytes); returns the bytes written, 0 if cap
// is too small.
size_t serializeDNA(const PetDNA& dna, uint8_t* out, size_t cap);

// Reads a serialized DNA. false on wrong length, magic, version or CRC;
// otherwise the result is validated (validateDNA) and true is returned.
bool deserializeDNA(const uint8_t* in, size_t len, PetDNA& out);

// CRC-8 (polynomial 0x07, start 0) - public for tests and tools.
uint8_t crc8(const uint8_t* data, size_t len);

}  // namespace luxel

#endif /* LUXEL_PETDNA_H */
