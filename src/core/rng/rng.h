// Zufallsgenerator, bitgleich zum JS-Simulator (tools/html-helper/pflege_sim.html, sim-core):
// mulberry32 und seedFor. Nur Ganzzahl-Arithmetik (uint32_t, Ueberlauf modulo 2^32 wie
// Math.imul bzw. ToInt32 im JS); einzige Gleitkomma-Operation ist die exakte Division
// durch 2^32 in next(). Plattformneutral (Firmware und PC), kein Heap.
#pragma once

#include <cstdint>

#include "src/core/rng/jsmath.h"

namespace tama {
namespace rng {

// mulberry32 (JS: mulberry32(a) -> function () {...}).
class Mulberry32 {
public:
    explicit Mulberry32(uint32_t seed = 0) : state_(seed) {}

    void seed(uint32_t s) { state_ = s; }
    uint32_t state() const { return state_; }

    // Naechste Zahl in [0, 1) wie der JS-Generator (Vielfache von 2^-32).
    double next() {
        state_ += 0x6D2B79F5u;
        uint32_t t = state_;
        t = (t ^ (t >> 15)) * (t | 1u);
        t ^= t + (t ^ (t >> 7)) * (t | 61u);
        return static_cast<double>(t ^ (t >> 14)) / 4294967296.0;
    }

    double operator()() { return next(); }

private:
    uint32_t state_;
};

// Seed eines Laufs (JS: seedFor(base, run)): gleich fuer alle Profile.
// base wie im JS mit ToUint32 (base >>> 0), run + 1 mit ToInt32.
inline uint32_t seedFor(double base, int32_t run) {
    uint32_t h = (js::toUint32(base) ^ 0x9E3779B9u) * 0x85EBCA6Bu;
    h ^= static_cast<uint32_t>(run + 1) * 0xC2B2AE35u;
    h ^= h >> 16;
    h *= 0x7FEB352Du;
    h ^= h >> 15;
    h *= 0x846CA68Bu;
    h ^= h >> 16;
    return h;
}

}  // namespace rng
}  // namespace tama
