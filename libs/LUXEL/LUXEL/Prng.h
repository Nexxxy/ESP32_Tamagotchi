/*
 * LUXEL - randomness without global state: PCG32 as the generator, integer hashes for
 * derived seeds and position-fixed patterns.
 *
 * Each consumer gets its own seed, derived from the DNA seed and a
 * salt (deriveSeed). This way e.g. the anatomy stays the same when only coat-pattern
 * parameters change, and future randomness needs (behavior, environment) do not shift
 * any existing number sequences.
 */
#ifndef LUXEL_PRNG_H
#define LUXEL_PRNG_H

#include <stdint.h>

namespace luxel {

// Salts for derived seeds; never change the values (otherwise all creatures change).
enum class SeedSalt : uint32_t {
    Dna = 0x444E4131u,          // genome generation (generateDNA)
    Anatomy = 0x414E4154u,      // small variations of the anatomy
    Material = 0x4D41544Cu,     // position of spots/patches
    Behavior = 0x42484156u,     // part B: behavior
    Environment = 0x454E5652u,  // part B: environment
    Mutation = 0x4D555441u,     // mutateDNA
};

// 32-bit hash with good mixing (lowbias32).
uint32_t hash32(uint32_t x);

// Combines two values into one hash.
uint32_t hashCombine(uint32_t a, uint32_t b);

// Position-fixed hash of a raster point (patterns, noise).
uint32_t hash2d(int32_t x, int32_t y, uint32_t seed);

// Derived seed for a consumer.
uint32_t deriveSeed(uint32_t seed, SeedSalt salt);

// PCG32 (O'Neill, XSH-RR); 16 bytes of state, no heap, no global state.
class Pcg32 {
public:
    explicit Pcg32(uint32_t seed, uint32_t stream = 0x5EEDu);

    uint32_t next();

    // Uniformly distributed in 0..n-1 (n > 0; n = 0 returns 0).
    uint32_t below(uint32_t n);

    // Uniformly distributed in lo..hi (inclusive; lo <= hi).
    int32_t range(int32_t lo, int32_t hi);

    // true with probability p256/256.
    bool chance(uint32_t p256);

    // Index by weights (count entries, sum > 0; otherwise 0).
    uint8_t weighted(const uint8_t* weights, uint8_t count);

private:
    uint64_t state_;
    uint64_t inc_;
};

}  // namespace luxel

#endif /* LUXEL_PRNG_H */
