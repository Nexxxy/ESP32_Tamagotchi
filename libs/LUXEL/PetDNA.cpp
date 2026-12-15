// LUXEL - PetDNA: generation, validation, mutation, serialization (see LUXEL/PetDNA.h).

#include "LUXEL/PetDNA.h"

#include "LUXEL/Prng.h"
#include "LUXEL/Species.h"

namespace luxel {

namespace {

uint8_t clampGene(uint8_t v, GeneRange r, int& repaired) {
    if (v < r.lo) {
        ++repaired;
        return r.lo;
    }
    if (v > r.hi) {
        ++repaired;
        return r.hi;
    }
    return v;
}

// Gene within the range, uniformly distributed.
uint8_t drawGene(Pcg32& rng, GeneRange r) {
    return static_cast<uint8_t>(rng.range(r.lo, r.hi));
}

// Force an enum value into the mask: next allowed value upwards (cyclic).
template <class E>
E clampEnum(E v, uint8_t mask, int& repaired) {
    const uint8_t count = static_cast<uint8_t>(E::Count);
    uint8_t raw = static_cast<uint8_t>(v);
    if (raw < count && (mask & (1u << raw))) return v;
    ++repaired;
    if (raw >= count) raw = 0;
    for (uint8_t i = 0; i < count; ++i) {
        const uint8_t c = static_cast<uint8_t>((raw + i) % count);
        if (mask & (1u << c)) return static_cast<E>(c);
    }
    return static_cast<E>(0);
}

template <class E>
E drawEnum(Pcg32& rng, const uint8_t* weights, uint8_t mask) {
    uint8_t w[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    const uint8_t count = static_cast<uint8_t>(E::Count);
    for (uint8_t i = 0; i < count && i < 8; ++i) {
        w[i] = (mask & (1u << i)) ? weights[i] : 0;
    }
    return static_cast<E>(rng.weighted(w, count));
}

int contrast(const SpeciesDef& sp, uint8_t a, uint8_t b) {
    const int d = luminance(sp.coat[a]) - luminance(sp.coat[b]);
    return d < 0 ? -d : d;
}

// Highest-contrast allowed secondary color for the primary color (smallest index on a
// tie; allowed = secondary weight > 0, for the dog all of them).
uint8_t mostContrasting(const SpeciesDef& sp, uint8_t primary) {
    uint8_t best = 0;
    int bestC = -1;
    for (uint8_t i = 0; i < sp.coatCount; ++i) {
        if (sp.secondaryWeight[i] == 0) continue;
        const int c = contrast(sp, primary, i);
        if (c > bestC) {
            bestC = c;
            best = i;
        }
    }
    return best;
}

// Random allowed enum value, uniformly distributed over the mask (mutation).
template <class E>
E randomAllowed(Pcg32& rng, uint8_t mask) {
    const uint8_t count = static_cast<uint8_t>(E::Count);
    uint32_t allowed = 0;
    for (uint8_t i = 0; i < count; ++i) allowed += (mask >> i) & 1u;
    uint32_t k = rng.below(allowed);
    for (uint8_t i = 0; i < count; ++i) {
        if (!((mask >> i) & 1u)) continue;
        if (k == 0) return static_cast<E>(i);
        --k;
    }
    return static_cast<E>(0);
}

}  // namespace

bool operator==(const PetDNA& a, const PetDNA& b) {
    return a.version == b.version && a.species == b.species && a.seed == b.seed && a.bodyShape == b.bodyShape && a.bodySize == b.bodySize &&
           a.bodyLength == b.bodyLength && a.headSize == b.headSize && a.earShape == b.earShape && a.earLength == b.earLength &&
           a.tailShape == b.tailShape && a.tailLength == b.tailLength && a.legLength == b.legLength && a.snoutShape == b.snoutShape &&
           a.eyeShape == b.eyeShape && a.primaryColor == b.primaryColor && a.secondaryColor == b.secondaryColor && a.eyeColor == b.eyeColor &&
           a.pattern == b.pattern && a.patternDensity == b.patternDensity && a.personality == b.personality && a.temperament == b.temperament;
}

PetDNA generateDNA(SpeciesId species, uint32_t seed) {
    if (!isValidSpecies(static_cast<uint8_t>(species))) species = SpeciesId::Dog;
    const SpeciesDef& sp = speciesDef(species);
    Pcg32 rng(deriveSeed(seed, SeedSalt::Dna));

    PetDNA d{};
    d.version = kDnaVersion;
    d.species = species;
    d.seed = seed;
    d.bodyShape = drawGene(rng, sp.bodyShape);
    d.bodySize = drawGene(rng, sp.bodySize);
    d.bodyLength = drawGene(rng, sp.bodyLength);
    d.headSize = drawGene(rng, sp.headSize);
    d.earShape = drawEnum<EarShape>(rng, sp.weights.ear, sp.earMask);
    d.earLength = drawGene(rng, sp.earLength);
    d.tailShape = drawEnum<TailShape>(rng, sp.weights.tail, sp.tailMask);
    d.tailLength = drawGene(rng, sp.tailLength);
    d.legLength = drawGene(rng, sp.legLength);
    d.snoutShape = drawEnum<SnoutShape>(rng, sp.weights.snout, sp.snoutMask);
    d.eyeShape = drawEnum<EyeShape>(rng, sp.weights.eye, sp.eyeMask);
    d.primaryColor = rng.weighted(sp.coatWeight, sp.coatCount);
    // Secondary color: a few attempts with enough contrast, otherwise the highest-contrast one.
    d.secondaryColor = 0xFF;
    for (int i = 0; i < 6; ++i) {
        const uint8_t c = rng.weighted(sp.secondaryWeight, sp.coatCount);
        if (c != d.primaryColor && contrast(sp, d.primaryColor, c) >= sp.minSecondaryContrast) {
            d.secondaryColor = c;
            break;
        }
    }
    if (d.secondaryColor == 0xFF) d.secondaryColor = mostContrasting(sp, d.primaryColor);
    d.eyeColor = rng.weighted(sp.eyeWeight, sp.eyeCount);
    d.pattern = drawEnum<FurPattern>(rng, sp.weights.pattern, sp.patternMask);
    d.patternDensity = drawGene(rng, sp.patternDensity);
    d.personality = drawGene(rng, sp.personality);
    d.temperament = drawGene(rng, sp.temperament);
    validateDNA(d);
    return d;
}

int validateDNA(PetDNA& d) {
    int repaired = 0;
    if (d.version != kDnaVersion) {
        d.version = kDnaVersion;
        ++repaired;
    }
    if (!isValidSpecies(static_cast<uint8_t>(d.species))) {
        d.species = SpeciesId::Dog;
        ++repaired;
    }
    const SpeciesDef& sp = speciesDef(d.species);
    d.bodyShape = clampGene(d.bodyShape, sp.bodyShape, repaired);
    d.bodySize = clampGene(d.bodySize, sp.bodySize, repaired);
    d.bodyLength = clampGene(d.bodyLength, sp.bodyLength, repaired);
    d.headSize = clampGene(d.headSize, sp.headSize, repaired);
    d.earLength = clampGene(d.earLength, sp.earLength, repaired);
    d.tailLength = clampGene(d.tailLength, sp.tailLength, repaired);
    d.legLength = clampGene(d.legLength, sp.legLength, repaired);
    d.patternDensity = clampGene(d.patternDensity, sp.patternDensity, repaired);
    d.personality = clampGene(d.personality, sp.personality, repaired);
    d.temperament = clampGene(d.temperament, sp.temperament, repaired);
    d.earShape = clampEnum(d.earShape, sp.earMask, repaired);
    d.tailShape = clampEnum(d.tailShape, sp.tailMask, repaired);
    d.snoutShape = clampEnum(d.snoutShape, sp.snoutMask, repaired);
    d.eyeShape = clampEnum(d.eyeShape, sp.eyeMask, repaired);
    d.pattern = clampEnum(d.pattern, sp.patternMask, repaired);
    if (d.primaryColor >= sp.coatCount) {
        d.primaryColor = static_cast<uint8_t>(d.primaryColor % sp.coatCount);
        ++repaired;
    }
    if (sp.coatWeight[d.primaryColor] == 0) {
        // Color not allowed in this role: next allowed one (cyclic).
        for (uint8_t i = 1; i < sp.coatCount; ++i) {
            const uint8_t c = static_cast<uint8_t>((d.primaryColor + i) % sp.coatCount);
            if (sp.coatWeight[c] != 0) {
                d.primaryColor = c;
                break;
            }
        }
        ++repaired;
    }
    if (d.secondaryColor >= sp.coatCount || d.secondaryColor == d.primaryColor || sp.secondaryWeight[d.secondaryColor] == 0 ||
        contrast(sp, d.primaryColor, d.secondaryColor) < sp.minSecondaryContrast) {
        d.secondaryColor = mostContrasting(sp, d.primaryColor);
        ++repaired;
    }
    if (d.eyeColor >= sp.eyeCount) {
        d.eyeColor = static_cast<uint8_t>(d.eyeColor % sp.eyeCount);
        ++repaired;
    }
    return repaired;
}

PetDNA mutateDNA(const PetDNA& src, uint32_t seed) {
    PetDNA d = src;
    validateDNA(d);
    const SpeciesDef& sp = speciesDef(d.species);
    Pcg32 rng(deriveSeed(seed ^ src.seed, SeedSalt::Mutation));
    const int changes = rng.range(1, 3);
    for (int i = 0; i < changes; ++i) {
        const int delta = rng.range(-40, 40);
        auto nudge = [delta](uint8_t v) {
            const int n = static_cast<int>(v) + delta;
            return static_cast<uint8_t>(n < 0 ? 0 : (n > 255 ? 255 : n));
        };
        switch (rng.below(14)) {
            case 0:
                d.bodyShape = nudge(d.bodyShape);
                break;
            case 1:
                d.bodySize = nudge(d.bodySize);
                break;
            case 2:
                d.bodyLength = nudge(d.bodyLength);
                break;
            case 3:
                d.headSize = nudge(d.headSize);
                break;
            case 4:
                d.earLength = nudge(d.earLength);
                break;
            case 5:
                d.tailLength = nudge(d.tailLength);
                break;
            case 6:
                d.legLength = nudge(d.legLength);
                break;
            case 7:
                d.patternDensity = nudge(d.patternDensity);
                break;
            case 8:
                d.personality = nudge(d.personality);
                break;
            case 9:
                d.temperament = nudge(d.temperament);
                break;
            // Shapes uniformly distributed over the species' allowed values (the dog allows
            // exactly the values from part A: same sequence as before).
            case 10:
                d.earShape = randomAllowed<EarShape>(rng, sp.earMask);
                break;
            case 11:
                d.tailShape = randomAllowed<TailShape>(rng, sp.tailMask);
                break;
            case 12:
                d.pattern = randomAllowed<FurPattern>(rng, sp.patternMask);
                break;
            default:
                d.secondaryColor = static_cast<uint8_t>(rng.below(32));
                break;
        }
    }
    validateDNA(d);
    return d;
}

uint8_t crc8(const uint8_t* data, size_t len) {
    uint8_t crc = 0;
    for (size_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (int b = 0; b < 8; ++b) {
            crc = static_cast<uint8_t>((crc & 0x80) ? ((crc << 1) ^ 0x07) : (crc << 1));
        }
    }
    return crc;
}

size_t serializeDNA(const PetDNA& d, uint8_t* out, size_t cap) {
    if (out == nullptr || cap < kDnaSerializedSize) return 0;
    size_t i = 0;
    out[i++] = kDnaMagic;
    out[i++] = d.version;
    out[i++] = static_cast<uint8_t>(d.species);
    out[i++] = static_cast<uint8_t>(d.seed & 0xFF);
    out[i++] = static_cast<uint8_t>((d.seed >> 8) & 0xFF);
    out[i++] = static_cast<uint8_t>((d.seed >> 16) & 0xFF);
    out[i++] = static_cast<uint8_t>((d.seed >> 24) & 0xFF);
    out[i++] = d.bodyShape;
    out[i++] = d.bodySize;
    out[i++] = d.bodyLength;
    out[i++] = d.headSize;
    out[i++] = static_cast<uint8_t>(d.earShape);
    out[i++] = d.earLength;
    out[i++] = static_cast<uint8_t>(d.tailShape);
    out[i++] = d.tailLength;
    out[i++] = d.legLength;
    out[i++] = static_cast<uint8_t>(d.snoutShape);
    out[i++] = static_cast<uint8_t>(d.eyeShape);
    out[i++] = d.primaryColor;
    out[i++] = d.secondaryColor;
    out[i++] = d.eyeColor;
    out[i++] = static_cast<uint8_t>(d.pattern);
    out[i++] = d.patternDensity;
    out[i++] = d.personality;
    out[i++] = d.temperament;
    out[i] = crc8(out, i);
    ++i;
    return i;
}

bool deserializeDNA(const uint8_t* in, size_t len, PetDNA& out) {
    if (in == nullptr || len != kDnaSerializedSize) return false;
    if (in[0] != kDnaMagic || in[1] != kDnaVersion) return false;
    if (crc8(in, kDnaSerializedSize - 1) != in[kDnaSerializedSize - 1]) return false;
    PetDNA d{};
    size_t i = 1;
    d.version = in[i++];
    d.species = static_cast<SpeciesId>(in[i++]);
    d.seed = static_cast<uint32_t>(in[i]) | (static_cast<uint32_t>(in[i + 1]) << 8) | (static_cast<uint32_t>(in[i + 2]) << 16) |
             (static_cast<uint32_t>(in[i + 3]) << 24);
    i += 4;
    d.bodyShape = in[i++];
    d.bodySize = in[i++];
    d.bodyLength = in[i++];
    d.headSize = in[i++];
    d.earShape = static_cast<EarShape>(in[i++]);
    d.earLength = in[i++];
    d.tailShape = static_cast<TailShape>(in[i++]);
    d.tailLength = in[i++];
    d.legLength = in[i++];
    d.snoutShape = static_cast<SnoutShape>(in[i++]);
    d.eyeShape = static_cast<EyeShape>(in[i++]);
    d.primaryColor = in[i++];
    d.secondaryColor = in[i++];
    d.eyeColor = in[i++];
    d.pattern = static_cast<FurPattern>(in[i++]);
    d.patternDensity = in[i++];
    d.personality = in[i++];
    d.temperament = in[i++];
    validateDNA(d);
    out = d;
    return true;
}

}  // namespace luxel
