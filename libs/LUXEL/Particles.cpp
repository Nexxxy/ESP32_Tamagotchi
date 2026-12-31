// LUXEL - particle effects (see LUXEL/Particles.h).

#include "LUXEL/Particles.h"

#include <stddef.h>

#include "LUXEL/FixedMath.h"

namespace luxel {

namespace {

// ---- Sprites ------------------------------------------------------------------------------------------

const char* const kSparkle0[] = {"x"};
const char* const kSparkle1[] = {".x.", "xwx", ".x."};
const char* const kSparkle2[] = {"..h..", "..x..", "hxwxh", "..x..", "..h.."};
const char* const kHeartS[] = {"wx.xx", "xxxxx", ".xxx.", "..x.."};
const char* const kHeartL[] = {".xx.xx.", "xwxxxxx", "xxxxxxx", ".xxxxx.", "..xxx..", "...x..."};
const char* const kBubbleS[] = {".xxx.", "xwhhx", "xhhhx", "xhhhx", ".xxx."};
const char* const kBubbleL[] = {"..xxx..", ".xwhhx.", "xwhhhhx", "xhhhhhx", "xhhhhhx", ".xhhhx.", "..xxx.."};
const char* const kDustS[] = {"x"};
const char* const kDustL[] = {"xh"};
const char* const kSnowS[] = {"xx", "xx"};
const char* const kSnowL[] = {".x.", "xwx", ".x."};
const char* const kRain[] = {"h", "x", "x", "h"};
const char* const kPlusS[] = {
    "....wwwwwwww....",
    "....wwwwwwww....",
    "....wwxxxxww....",
    "....wwxxxxww....",
    "wwwwwwxxxxwwwwww",
    "wwwwwwxxxxwwwwww",
    "wwxxxxxxxxxxxxww",
    "wwxxxxxxxxxxxxww",
    "wwxxxxxxxxxxxxww",
    "wwxxxxxxxxxxxxww",
    "wwwwwwxxxxwwwwww",
    "wwwwwwxxxxwwwwww",
    "....wwxxxxww....",
    "....wwxxxxww....",
    "....wwwwwwww....",
    "....wwwwwwww...."};
const char* const kPlusL[] = {
    ".....wwwwwwwww.....",
    ".....wwwwwwwww.....",
    ".....wwxxxxxww.....",
    ".....wwxxxxxww.....",
    ".....wwxxxxxww.....",
    "wwwwwwwxxxxxwwwwwww",
    "wwwwwwwxxxxxwwwwwww",
    "wwxxxxxxxxxxxxxxxww",
    "wwxxxxxxxxxxxxxxxww",
    "wwxxxxxxxxxxxxxxxww",
    "wwxxxxxxxxxxxxxxxww",
    "wwxxxxxxxxxxxxxxxww",
    "wwwwwwwxxxxxwwwwwww",
    "wwwwwwwxxxxxwwwwwww",
    ".....wwxxxxxww.....",
    ".....wwxxxxxww.....",
    ".....wwxxxxxww.....",
    ".....wwwwwwwww.....",
    ".....wwwwwwwww....."};

template <size_t N>
constexpr ParticleSprite spriteOf(const char* const (&rows)[N]) {
    return ParticleSprite{static_cast<uint8_t>(__builtin_strlen(rows[0])), static_cast<uint8_t>(N), rows};
}

const ParticleSprite kSprSparkle0 = spriteOf(kSparkle0);
const ParticleSprite kSprSparkle1 = spriteOf(kSparkle1);
const ParticleSprite kSprSparkle2 = spriteOf(kSparkle2);
const ParticleSprite kSprHeartS = spriteOf(kHeartS);
const ParticleSprite kSprHeartL = spriteOf(kHeartL);
const ParticleSprite kSprBubbleS = spriteOf(kBubbleS);
const ParticleSprite kSprBubbleL = spriteOf(kBubbleL);
const ParticleSprite kSprDustS = spriteOf(kDustS);
const ParticleSprite kSprDustL = spriteOf(kDustL);
const ParticleSprite kSprSnowS = spriteOf(kSnowS);
const ParticleSprite kSprSnowL = spriteOf(kSnowL);
const ParticleSprite kSprRain = spriteOf(kRain);
const ParticleSprite kSprPlusS = spriteOf(kPlusS);
const ParticleSprite kSprPlusL = spriteOf(kPlusL);

struct KindInfo {
    Rgb a, b;
    uint8_t maxAlpha;
    uint8_t swayPx;      // sway amplitude in pixels (0: none)
    uint16_t swayMs;     // sway period
    uint16_t fadeOutMs;  // fading out at the end of the life
};

constexpr KindInfo kInfo[static_cast<int>(ParticleKind::Count)] = {
    {{255, 255, 255}, {255, 214, 80}, 255, 0, 0, 220},    // Sparkle
    {{255, 214, 226}, {232, 56, 78}, 235, 3, 1100, 420},  // Heart
    {{255, 255, 255}, {176, 224, 255}, 235, 2, 1700, 420},  // Bubble
    {{255, 248, 220}, {255, 244, 200}, 120, 0, 0, 900},    // Dust
    {{255, 255, 255}, {226, 238, 255}, 235, 2, 2000, 300},  // Snow
    {{200, 226, 255}, {150, 196, 255}, 170, 0, 0, 0},      // Rain
    {{8, 72, 28}, {64, 214, 80}, 255, 2, 2400, 600},       // Plus: rim, fill
};

constexpr int kSecond = 1000;
constexpr int kQ = 16;  // 1/16 pixel

int sway(const Particle& p, const KindInfo& k) {
    if (k.swayPx == 0) return 0;
    // sin of the age, phase offset by the start position so that particles of one burst do not move in lockstep.
    const uint32_t phase = (static_cast<uint32_t>(p.age < 0 ? 0 : p.age) * 65536u / k.swayMs + static_cast<uint32_t>(p.x) * 37u) & 0xFFFFu;
    return static_cast<int>(sinQ14Phase(static_cast<uint16_t>(phase)) * k.swayPx * kQ >> 14);
}

const ParticleSprite* spriteFor(const Particle& p) {
    switch (p.kind) {
        case ParticleKind::Sparkle: {
            const int f = p.life == 0 ? 0 : p.age * 100 / p.life;
            if (f < 20 || f >= 85) return &kSprSparkle0;
            if (f < 45 || f >= 70) return &kSprSparkle1;
            return &kSprSparkle2;
        }
        case ParticleKind::Heart: return p.variant ? &kSprHeartL : &kSprHeartS;
        case ParticleKind::Bubble: return p.variant ? &kSprBubbleL : &kSprBubbleS;
        case ParticleKind::Dust: return p.variant ? &kSprDustL : &kSprDustS;
        case ParticleKind::Snow: return p.variant ? &kSprSnowL : &kSprSnowS;
        case ParticleKind::Plus: return p.variant ? &kSprPlusL : &kSprPlusS;
        case ParticleKind::Rain:
        case ParticleKind::Count: break;
    }
    return &kSprRain;
}

uint32_t fnv(uint32_t h, uint32_t v) {
    for (int i = 0; i < 4; ++i) {
        h ^= (v >> (8 * i)) & 0xFF;
        h *= 16777619u;
    }
    return h;
}

}  // namespace

void ParticleSystem::clear() {
    count_ = 0;
    perSecond_ = 0;
    emitAcc_ = 0;
    slowMs_ = 0;
}

void ParticleSystem::spawn(ParticleKind kind, int x, int y, int w, int h, int delayMs, bool edge) {
    if (count_ >= kMax) return;
    if (slowMs_ > 0 && kind != slowKind_) {  // the others leave room for the second emitter, or a bath would starve it
        int others = 0;
        for (int i = 0; i < count_; ++i) others += p_[i].kind != slowKind_;
        if (others >= kMax - kSlowReserve) return;
    }
    Particle& p = p_[count_++];
    const int rx = w > 0 ? static_cast<int>(rng_.below(static_cast<uint32_t>(w))) : 0;
    const int ry = h > 0 ? static_cast<int>(rng_.below(static_cast<uint32_t>(h))) : 0;
    p.kind = kind;
    p.variant = static_cast<uint8_t>(rng_.below(2));
    p.age = static_cast<int16_t>(-delayMs);
    p.vx = 0;
    p.vy = 0;
    int px = x + rx, py = y + ry;  // pixels
    int life = 800;
    switch (kind) {
        case ParticleKind::Sparkle:
            life = static_cast<int>(rng_.range(520, 900));
            p.vx = static_cast<int16_t>(rng_.range(-6, 6));
            p.vy = static_cast<int16_t>(rng_.range(-8, 2));
            break;
        case ParticleKind::Heart:
        case ParticleKind::Bubble: {
            const int speed = kind == ParticleKind::Heart ? static_cast<int>(rng_.range(22, 32)) : static_cast<int>(rng_.range(10, 18));
            p.vy = static_cast<int16_t>(-speed * kQ);
            p.vx = static_cast<int16_t>(rng_.range(-4, 4));
            if (edge) py = y + h;  // from the lower edge up to the upper one
            life = edge ? (h * kSecond / speed) : (kind == ParticleKind::Heart ? static_cast<int>(rng_.range(1200, 1700))
                                                                                : static_cast<int>(rng_.range(2000, 3200)));
            break;
        }
        case ParticleKind::Plus: {
            const int speed = static_cast<int>(rng_.range(13, 16));
            p.vy = static_cast<int16_t>(-speed * kQ);
            if (edge) py = y + h;
            life = edge ? (h * kSecond / speed) : 4000;
            break;
        }
        case ParticleKind::Dust:
            life = static_cast<int>(rng_.range(4000, 8000));
            p.vx = static_cast<int16_t>(rng_.range(-3 * kQ, 3 * kQ) / 2);
            p.vy = static_cast<int16_t>(rng_.range(-3 * kQ, kQ) / 2);
            break;
        case ParticleKind::Snow:
        case ParticleKind::Rain: {
            const int speed = kind == ParticleKind::Snow ? static_cast<int>(rng_.range(14, 24)) : static_cast<int>(rng_.range(180, 240));
            p.vy = static_cast<int16_t>(speed * kQ);
            if (kind == ParticleKind::Rain) p.vx = static_cast<int16_t>(rng_.range(0, 2 * kQ));
            if (edge) py = y;  // from the upper edge to the lower one
            life = edge ? (h * kSecond / speed) : 1200;
            break;
        }
        case ParticleKind::Count: break;
    }
    if (life < 80) life = 80;
    p.life = static_cast<uint16_t>(life > 30000 ? 30000 : life);
    p.x = static_cast<int16_t>(px * kQ);
    p.y = static_cast<int16_t>(py * kQ);
}

void ParticleSystem::burst(ParticleKind kind, int x, int y, int count) {
    int w = 24, h = 24;
    switch (kind) {
        case ParticleKind::Sparkle: w = 36; h = 28; break;
        case ParticleKind::Heart: w = 28; h = 6; break;
        case ParticleKind::Bubble: w = 40; h = 10; break;
        default: break;
    }
    for (int i = 0; i < count && count_ < kMax; ++i) {
        // Spread the start: sparkles twinkle in turn, hearts and bubbles rise one after the other.
        const int delay = kind == ParticleKind::Sparkle ? static_cast<int>(rng_.below(420)) : i * 170;
        spawn(kind, x - w / 2, y - h / 2, w, h, delay, false);
    }
}

void ParticleSystem::emit(ParticleKind kind, int x, int y, int w, int h, int perSecond) {
    emitKind_ = kind;
    ex_ = static_cast<int16_t>(x);
    ey_ = static_cast<int16_t>(y);
    ew_ = static_cast<int16_t>(w);
    eh_ = static_cast<int16_t>(h);
    perSecond_ = perSecond < 0 ? 0 : perSecond;
    if (perSecond_ == 0) emitAcc_ = 0;
}

void ParticleSystem::emitSlow(ParticleKind kind, int x, int y, int w, int h, int everyMs) {
    if (everyMs <= 0) {
        slowMs_ = 0;
        return;
    }
    const bool start = slowMs_ == 0;
    slowKind_ = kind;
    sx_ = static_cast<int16_t>(x);
    sy_ = static_cast<int16_t>(y);
    sw_ = static_cast<int16_t>(w);
    sh_ = static_cast<int16_t>(h);
    slowMs_ = static_cast<uint16_t>(everyMs > 60000 ? 60000 : everyMs);
    if (start) slowAcc_ = slowMs_;
}

void ParticleSystem::update(uint32_t dtMs) {
    if (dtMs > 250) dtMs = 250;
    const int dt = static_cast<int>(dtMs);
    // Move and age; the dead ones are replaced by the last one.
    for (int i = 0; i < count_;) {
        Particle& p = p_[i];
        p.age = static_cast<int16_t>(p.age + dt);
        if (p.age >= static_cast<int>(p.life)) {
            p = p_[--count_];
            continue;
        }
        if (p.age > 0) {
            // Only the part of the step after the start counts (age was negative before).
            const int moved = p.age < dt ? p.age : dt;
            p.x = static_cast<int16_t>(p.x + p.vx * moved / kSecond);
            p.y = static_cast<int16_t>(p.y + p.vy * moved / kSecond);
        }
        ++i;
    }
    if (perSecond_ > 0) {
        emitAcc_ += static_cast<uint32_t>(perSecond_) * dtMs;
        while (emitAcc_ >= kSecond) {
            emitAcc_ -= kSecond;
            spawn(emitKind_, ex_, ey_, ew_, eh_, 0, true);
        }
    }
    if (slowMs_ > 0) {
        uint32_t acc = slowAcc_ + dtMs;
        if (acc >= slowMs_) {
            acc = acc >= 2u * slowMs_ ? 0 : acc - slowMs_;
            spawn(slowKind_, sx_, sy_, sw_, sh_, 0, true);
        }
        slowAcc_ = static_cast<uint16_t>(acc);
    }
}

bool ParticleSystem::describe(int index, ParticleDraw& out) const {
    if (index < 0 || index >= count_) return false;
    const Particle& p = p_[index];
    if (p.age < 0) return false;
    const KindInfo& k = kInfo[static_cast<int>(p.kind)];
    const ParticleSprite* spr = spriteFor(p);
    out.sprite = spr;
    out.x = static_cast<int16_t>((p.x + sway(p, k)) / kQ - spr->w / 2);
    out.y = static_cast<int16_t>(p.y / kQ - spr->h / 2);
    // Envelope: fades in during the first 140 ms, fades out during the last fadeOutMs.
    int env = 255;
    if (p.age < 140) env = p.age * 255 / 140;
    if (k.fadeOutMs > 0) {
        const int left = static_cast<int>(p.life) - p.age;
        if (left < k.fadeOutMs) env = env < left * 255 / k.fadeOutMs ? env : left * 255 / k.fadeOutMs;
    }
    const int a = env * k.maxAlpha / 255;
    if (a <= 0) return false;
    out.alpha = static_cast<uint8_t>(a);
    out.a = k.a;
    out.b = k.b;
    return true;
}

void ParticleSystem::bounds(int& x, int& y, int& w, int& h) const {
    int x0 = 32000, y0 = 32000, x1 = -32000, y1 = -32000;
    ParticleDraw d;
    for (int i = 0; i < count_; ++i) {
        if (!describe(i, d)) continue;
        if (d.x < x0) x0 = d.x;
        if (d.y < y0) y0 = d.y;
        if (d.x + d.sprite->w > x1) x1 = d.x + d.sprite->w;
        if (d.y + d.sprite->h > y1) y1 = d.y + d.sprite->h;
    }
    if (x1 <= x0) {
        x = y = w = h = 0;
        return;
    }
    x = x0;
    y = y0;
    w = x1 - x0;
    h = y1 - y0;
}

uint32_t ParticleSystem::hash() const {
    uint32_t h = 2166136261u;
    ParticleDraw d;
    for (int i = 0; i < count_; ++i) {
        if (!describe(i, d)) continue;
        h = fnv(h, static_cast<uint16_t>(d.x) | (static_cast<uint32_t>(static_cast<uint16_t>(d.y)) << 16));
        h = fnv(h, static_cast<uint32_t>(d.alpha) | (static_cast<uint32_t>(d.sprite->w) << 8) | (static_cast<uint32_t>(d.sprite->h) << 16) |
                       (static_cast<uint32_t>(static_cast<uint8_t>(d.a.r ^ d.b.g)) << 24));
        h = fnv(h, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(d.sprite)));
    }
    return h;
}

}  // namespace luxel
