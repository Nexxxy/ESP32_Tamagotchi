/*
 * LUXEL - small particle effects on top of the scene: sparkles, hearts, soap bubbles, dust motes, snow,
 * rain. A fixed pool of 32 particles, integer motion, a PCG32 of its own: the same calls and the same
 * time steps give the same picture on ESP32 and PC. No heap.
 *
 *   static luxel::ParticleSystem fx;
 *   fx.burst(luxel::ParticleKind::Heart, 140, 120, 4);            // one-shot
 *   fx.emit(luxel::ParticleKind::Dust, 24, 70, 120, 90, 3);       // continuous: 3 per second in the rectangle
 *   fx.emitSlow(luxel::ParticleKind::Plus, 100, 60, 160, 110, 1500);  // second emitter beside it: one every 1.5 s
 *   fx.update(dtMs);                                              // once per frame
 *   scene.particles(fx);                                          // while building the scene (after what they cover)
 *
 * The scene draws the particles as small alpha-blended sprites; it wakes up (nextChangeMs) while any
 * particle is alive and redraws only the rectangle around them.
 */
#ifndef LUXEL_PARTICLES_H
#define LUXEL_PARTICLES_H

#include <stdint.h>

#include "LUXEL/Prng.h"
#include "LUXEL/Types.h"

namespace luxel {

enum class ParticleKind : uint8_t {
    Sparkle = 0,  // twinkling star, stays where it is
    Heart,        // rises and sways
    Bubble,       // soap bubble, rises slowly and sways
    Dust,         // faint mote, drifts slowly
    Snow,         // falls slowly and sways
    Rain,         // short streak, falls fast
    Plus,         // green plus with a dark rim (healing), rises slowly
    Count
};

struct Particle {
    int16_t x, y;    // position in 1/16 pixel (of the screen)
    int16_t vx, vy;  // speed in 1/16 pixel per second
    int16_t age;     // ms since the start; negative: waits (staggered bursts)
    uint16_t life;   // ms
    ParticleKind kind;
    uint8_t variant;  // size or tint variant
};

// A pixel picture: 'w' = colour A, 'x' = colour B, 'h' = colour B at about 40 %, '.' = nothing.
struct ParticleSprite {
    uint8_t w, h;
    const char* const* rows;
};

// What the scene needs to draw one particle.
struct ParticleDraw {
    int16_t x, y;  // top left corner on the screen
    const ParticleSprite* sprite;
    uint8_t alpha;  // 0..255
    Rgb a, b;
};

class ParticleSystem {
public:
    static constexpr int kMax = 32;
    static constexpr int kSlowReserve = 6;  // places kept free for emitSlow() while it runs

    explicit ParticleSystem(uint32_t seed = 0x9A71CE5u) : rng_(seed) {}

    // Removes every particle and stops the emitter.
    void clear();

    // One-shot: count particles of this kind around (x, y) (screen pixels), the last ones are dropped when the pool is full.
    void burst(ParticleKind kind, int x, int y, int count);

    // Continuous emitter: perSecond particles per second of this kind in the rectangle (0 stops it). One emitter of this sort.
    void emit(ParticleKind kind, int x, int y, int w, int h, int perSecond);
    // A second continuous emitter that runs beside emit(), for rare particles: one every everyMs (0 stops it), the first one at
    // once. Calling it again while it runs only changes kind, rectangle and interval.
    void emitSlow(ParticleKind kind, int x, int y, int w, int h, int everyMs);
    bool emitting() const { return perSecond_ > 0 || slowMs_ > 0; }
    ParticleKind emitterKind() const { return emitKind_; }

    // Advances the particles by dtMs (at most 250 ms per call).
    void update(uint32_t dtMs);

    // Alive particles (including those still waiting).
    int count() const { return count_; }
    // The visible particles, as the scene draws them; false: the particle is waiting or out of the screen.
    bool describe(int index, ParticleDraw& out) const;

    // Pixel rectangle around all visible particles; w = 0: none visible.
    void bounds(int& x, int& y, int& w, int& h) const;
    // Hash over everything that is visible (kind, picture, position, alpha): changes when the picture changes.
    uint32_t hash() const;

private:
    void spawn(ParticleKind kind, int x, int y, int w, int h, int delayMs, bool edge);

    Particle p_[kMax];
    int count_ = 0;
    Pcg32 rng_;
    ParticleKind emitKind_ = ParticleKind::Dust;
    int16_t ex_ = 0, ey_ = 0, ew_ = 0, eh_ = 0;
    int perSecond_ = 0;
    uint32_t emitAcc_ = 0;  // particles * 1000
    ParticleKind slowKind_ = ParticleKind::Plus;
    int16_t sx_ = 0, sy_ = 0, sw_ = 0, sh_ = 0;
    uint16_t slowMs_ = 0;   // interval of the second emitter, 0: off
    uint16_t slowAcc_ = 0;  // ms since its last particle
};

}  // namespace luxel

#endif /* LUXEL_PARTICLES_H */
