// LUXEL - palette and coat patterns (see LUXEL/Materials.h).

#include "LUXEL/Materials.h"

#include "LUXEL/Prng.h"
#include "LUXEL/Species.h"

namespace luxel {

namespace {

uint8_t clamp8(int v) {
    return static_cast<uint8_t>(v < 0 ? 0 : (v > 255 ? 255 : v));
}

// Per channel c * m/256 + a.
Rgb mulAdd(Rgb c, int mr, int mg, int mb, int ar, int ag, int ab) {
    return {clamp8(c.r * mr / 256 + ar), clamp8(c.g * mg / 256 + ag), clamp8(c.b * mb / 256 + ab)};
}

// Lighten towards white, per-channel fraction /256 (warmer: red stronger than blue).
Rgb lighten(Rgb c, int kr, int kg, int kb) {
    return {clamp8(c.r + (255 - c.r) * kr / 256), clamp8(c.g + (255 - c.g) * kg / 256), clamp8(c.b + (255 - c.b) * kb / 256)};
}

Rgb shadowOf(Rgb c) {
    return mulAdd(c, 176, 164, 182, 4, 2, 14);
}
// Dark coat gets its own subtle light: strong enough that the shape reads
// (and a closed lid on it), but without bright spots in the coat.
Rgb lightOf(Rgb c) {
    return luminance(c) < 80 ? mulAdd(c, 320, 314, 308, 14, 13, 13) : lighten(c, 92, 78, 44);
}
Rgb outlineOf(Rgb c) {
    return mulAdd(c, 66, 58, 74, 14, 10, 24);
}
Rgb innerLineOf(Rgb c) {
    return mulAdd(c, 142, 130, 152, 6, 4, 16);
}
// Accent "dark legs": nearly black, slightly warm tone of the base color, somewhat lighter than
// the outer outline (otherwise legs and outline merge).
Rgb accentOf(Rgb c) {
    return mulAdd(c, 60, 62, 70, 30, 24, 24);
}
// Soft shadow for flat markings on a dark coat (halfway between base and shadow).
Rgb softShadowOf(Rgb c) {
    const Rgb s = shadowOf(c);
    return {static_cast<uint8_t>((c.r + s.r) / 2), static_cast<uint8_t>((c.g + s.g) / 2), static_cast<uint8_t>((c.b + s.b) / 2)};
}

// floor(a / b) for b > 0.
int32_t floorDiv(int32_t a, int32_t b) {
    int32_t q = a / b;
    if ((a % b != 0) && (a < 0)) --q;
    return q;
}

// Spots: one point per cell (with some probability), checks the 3x3 neighborhood.
bool inSpot(const PatternContext& c, fx lx, fx ly) {
    const fx cell = fxLerp(9 * kFxOne / 2, 3 * kFxOne, c.density);
    const int32_t cx = floorDiv(lx, cell);
    const int32_t cy = floorDiv(ly, cell);
    for (int j = -1; j <= 1; ++j) {
        for (int i = -1; i <= 1; ++i) {
            const uint32_t h = hash2d(cx + i, cy + j, c.seed);
            if ((h & 255u) >= 176u) continue;  // ~69 % of the cells have a spot
            const fx ox = (cx + i) * cell + fxScale(cell, 51 + static_cast<int>((h >> 8) & 127u));
            const fx oy = (cy + j) * cell + fxScale(cell, 51 + static_cast<int>((h >> 16) & 127u));
            const fx r = fxScale(cell, 72 + static_cast<int>((h >> 24) & 31u));
            const int64_t dx = lx - ox;
            const int64_t dy = ly - oy;
            if (dx * dx + dy * dy <= static_cast<int64_t>(r) * r) return true;
        }
    }
    return false;
}

// Patches: value noise (bilinear) on a 5 px grid, threshold from the density.
bool inPatch(const PatternContext& c, fx lx, fx ly) {
    const fx cell = 5 * kFxOne;
    const int32_t gx = floorDiv(lx, cell);
    const int32_t gy = floorDiv(ly, cell);
    const int32_t fxr = (lx - gx * cell) * 256 / cell;  // 0..255
    const int32_t fyr = (ly - gy * cell) * 256 / cell;
    const int32_t v00 = hash2d(gx, gy, c.seed) & 255u;
    const int32_t v10 = hash2d(gx + 1, gy, c.seed) & 255u;
    const int32_t v01 = hash2d(gx, gy + 1, c.seed) & 255u;
    const int32_t v11 = hash2d(gx + 1, gy + 1, c.seed) & 255u;
    const int32_t top = v00 + (v10 - v00) * fxr / 256;
    const int32_t bot = v01 + (v11 - v01) * fxr / 256;
    const int32_t v = top + (bot - top) * fyr / 256;
    const int32_t threshold = 168 - c.density * 64 / 255;  // denser = more area
    return v > threshold;
}

bool isLeg(PartId p) {
    switch (p) {
        case PartId::LegFarBack:
        case PartId::LegFarFront:
        case PartId::LegNearBack:
        case PartId::LegNearFront:
        case PartId::PawFarBack:
        case PartId::PawFarFront:
        case PartId::PawNearBack:
        case PartId::PawNearFront:
            return true;
        default:
            return false;
    }
}

bool isTorso(PartId p) {
    return p == PartId::Body || p == PartId::Chest || p == PartId::Neck;
}

// Stripes: does u (Q8.8) lie in the dark part of a band of period `period` (fraction
// duty/256)? The hash per row/column (key) shifts the bands slightly (irregular).
bool inBand(int32_t u, fx period, int duty, uint32_t key, uint32_t seed) {
    const int32_t wobble = static_cast<int32_t>(hash32(key ^ seed) & 95u) - 48;  // +-0.19 px
    int32_t m = (u + wobble) % period;
    if (m < 0) m += period;
    return m < fxScale(period, duty);
}

// Tabby: dark cross stripes over back and flank (belly stays free), rings on
// tail and legs, forehead stripe on the top of the head; ears solid.
Coat stripesCoat(const PatternContext& c, PartId part, fx lx, fx ly) {
    const fx period = fxLerp(3 * kFxOne + kFxHalf, 2 * kFxOne + kFxHalf / 2, c.density);
    if (isTorso(part)) {
        if (ly > c.bodyCy + fxScale(c.bodyRy, 120)) return Coat::Primary;
        return inBand(lx + ly / 3, period, 100, static_cast<uint32_t>(ly >> 8), c.seed) ? Coat::Secondary : Coat::Primary;
    }
    if (part == PartId::Wing) {
        return inBand(ly, period - kFxHalf, 100, 11u, c.seed) ? Coat::Secondary : Coat::Primary;
    }
    if (part == PartId::TailBase || part == PartId::TailTip) {
        return inBand(lx - ly, period - kFxHalf, 110, 7u, c.seed) ? Coat::Secondary : Coat::Primary;
    }
    if (isLeg(part)) {
        if (ly > -kFxOne) return Coat::Primary;  // paws light
        return inBand(-ly, period - kFxHalf, 100, static_cast<uint32_t>(lx >> 8), c.seed) ? Coat::Secondary : Coat::Primary;
    }
    if (part == PartId::Head && ly < c.headCy - fxScale(c.headR, 40)) {
        return inBand(lx, 2 * kFxOne, 128, 3u, c.seed) ? Coat::Secondary : Coat::Primary;
    }
    return Coat::Primary;
}

// Countershading: light belly, chest and throat, cheeks and lower jaw, tail tip
// (for a stub tail the whole tuft). Back, legs, ears and top of the head stay in the
// base coat.
Coat countershadeCoat(const PatternContext& c, PartId part, fx lx, fx ly) {
    if (part == PartId::Body) {
        // The boundary rises from the back (below the torso: no white in front of the hind legs) towards
        // the front (at the chest up to about the torso axis, higher with density). The light belly
        // thus fades out into chest and throat instead of running as a horizontal belt across the
        // torso.
        const fx front = c.bodyCx + c.bodyRx;
        const int32_t span = pvMax<fx>(2 * c.bodyRx, kFxOne);
        const int32_t t = pvClamp<int32_t>(static_cast<int32_t>(static_cast<int64_t>(front - lx) * 256 / span), 0, 256);
        const int k0 = 40 - c.density * 70 / 255;  // front: fraction of bodyRy below the axis
        const int k1 = 620;                        // from a bit past the torso center, below the torso
        if (ly > c.bodyCy + fxScale(c.bodyRy, k0 + (k1 - k0) * t / 256)) return Coat::Secondary;
        return Coat::Primary;
    }
    if (part == PartId::Neck || part == PartId::Chest) {
        return ly > c.headCy + fxScale(c.headR, 80) ? Coat::Secondary : Coat::Primary;
    }
    if (part == PartId::Head) {
        return (ly > c.headCy + fxScale(c.headR, 20) && lx > c.headCx - fxScale(c.headR, 90)) ? Coat::Secondary : Coat::Primary;
    }
    if (part == PartId::TailBase || part == PartId::TailTip) {
        const int64_t dx = lx - c.tailEndX;
        const int64_t dy = ly - c.tailEndY;
        const int64_t r = c.tailEndR + kFxOne;
        return (dx * dx + dy * dy <= r * r) ? Coat::Secondary : Coat::Primary;
    }
    return Coat::Primary;
}

}  // namespace

int luminance565(uint16_t v) {
    const Rgb c{static_cast<uint8_t>(((v >> 11) & 31) * 255 / 31), static_cast<uint8_t>(((v >> 5) & 63) * 255 / 63),
                static_cast<uint8_t>((v & 31) * 255 / 31)};
    return luminance(c);
}

void buildPalette(const PetDNA& dna, uint16_t* palette, bool darkEyes) {
    const SpeciesDef& sp = speciesDef(dna.species);
    Rgb pri = sp.coat[dna.primaryColor < sp.coatCount ? dna.primaryColor : 0];
    Rgb sec = sp.coat[dna.secondaryColor < sp.coatCount ? dna.secondaryColor : 0];
    // Color roles per pattern: markings (bicolor) are lighter than the base coat, saddle and
    // spots darker. If the DNA order does not fit, the roles swap (gold with a
    // black bib becomes a black dog with golden markings).
    // Countershading is lighter (like markings), tabby stripes darker (like spots).
    const bool secLighter = luminance(sec) > luminance(pri);
    const bool lighterRole = dna.pattern == FurPattern::Bicolor || dna.pattern == FurPattern::Countershade;
    const bool darkerRole = dna.pattern == FurPattern::Saddle || dna.pattern == FurPattern::Spots || dna.pattern == FurPattern::Stripes;
    const bool swap = sp.family != SkeletonFamily::Bird && ((lighterRole && !secLighter) || (darkerRole && secLighter));
    if (swap) {
        const Rgb t = pri;
        pri = sec;
        sec = t;
    }
    Rgb iris = sp.eye[dna.eyeColor < sp.eyeCount ? dna.eyeColor : 0];
    // On a dark ground (measured in Creature) the iris is lightened strongly so that it stands
    // out from the coat; the pupil always stays dark (slit pupil, gaze).
    if (darkEyes) iris = lighten(iris, 168, 156, 140);
    const Rgb eyeDark = {24, 18, 22};

    // Dark base coat with a light secondary color: markings flat (no light, soft
    // shadow) and with the dark inner line of the primary color; otherwise they break up in the
    // dark coat into many light single pixels.
    const bool darkPri = luminance(pri) < kDarkCoatLum;
    const bool flatSec = darkPri && luminance(sec) >= kDarkCoatLum;

    uint16_t* p = palette;
    p[kPalTransparent] = 0;
    p[kPalOutline] = toRgb565(outlineOf(pri));
    p[kPalPrimaryShadow] = toRgb565(shadowOf(pri));
    p[kPalPrimaryBase] = toRgb565(pri);
    p[kPalPrimaryLight] = toRgb565(lightOf(pri));
    // Soft shadow also for countershading: the light belly usually lies in the
    // shadow band of the underside and should stay light there, not look gray-purple.
    const bool softSec = flatSec || dna.pattern == FurPattern::Countershade || sp.family == SkeletonFamily::Bird;
    p[kPalSecondaryShadow] = toRgb565(softSec ? softShadowOf(sec) : shadowOf(sec));
    p[kPalSecondaryBase] = toRgb565(sec);
    p[kPalSecondaryLight] = toRgb565(flatSec ? sec : lightOf(sec));
    p[kPalEyeDark] = toRgb565(eyeDark);
    p[kPalEyeIris] = toRgb565(iris);
    p[kPalEyeGlint] = toRgb565(Rgb{255, 255, 250});
    p[kPalNose] = toRgb565(darkPri ? sp.nose[1] : sp.nose[0]);
    // Accent: dark legs of the species or the tongue (never both at once).
    p[kPalAccent] = toRgb565((sp.quad.shape.flags & kQuadDarkLegs) ? accentOf(pri) : Rgb{234, 106, 126});
    p[kPalGroundShadow] = toRgb565(kDefaultGroundShadow);
    p[kPalInnerLinePrimary] = toRgb565(innerLineOf(pri));
    // Countershading: the throat meets the head with the inner line of the base coat (a
    // jaw line); the purple line of the light coat looked like a collar there.
    p[kPalInnerLineSecondary] = toRgb565(innerLineOf(softSec ? pri : sec));
    // Entries from kPalCount on belong to the clothing and the effects (set by Creature).
}

PatternContext makePatternContext(const PetDNA& dna, const Anatomy& a) {
    PatternContext c;
    c.pattern = dna.pattern;
    c.density = dna.patternDensity;
    c.darkLegs = (speciesDef(dna.species).quad.shape.flags & kQuadDarkLegs) != 0;
    c.seed = deriveSeed(dna.seed, SeedSalt::Material);
    c.bodyCx = a.bodyCx;
    c.bodyCy = a.bodyCy;
    c.bodyRx = a.bodyRx;
    c.bodyRy = a.bodyRy;
    c.headCx = a.headCx;
    c.headCy = a.headCy;
    c.headR = a.headR;
    c.legTopY = a.legTopY;
    c.tailEndX = a.tailEndX;
    c.tailEndY = a.tailEndY;
    c.tailEndR = a.tailEndR;
    return c;
}

Coat muzzleCoat(const PatternContext& c) {
    switch (c.pattern) {
        case FurPattern::Bicolor:
        case FurPattern::Saddle:
        case FurPattern::Countershade:
            return Coat::Secondary;
        case FurPattern::Patches:
            return (c.density & 1u) ? Coat::Secondary : Coat::Primary;
        case FurPattern::Solid:
        case FurPattern::Spots:
        default:
            return Coat::Primary;
    }
}

Coat furCoat(const PatternContext& c, PartId part, fx lx, fx ly) {
    // Dark legs ("stockings") lie over every pattern: the lower two thirds of the
    // legs down to the paw (height relative to the lower edge of the hip).
    if (c.darkLegs && isLeg(part) && ly > fxScale(c.legTopY, 170)) return Coat::Accent;
    switch (c.pattern) {
        case FurPattern::Spots:
            return inSpot(c, lx, ly) ? Coat::Secondary : Coat::Primary;

        case FurPattern::Patches:
            return inPatch(c, lx, ly) ? Coat::Secondary : Coat::Primary;

        case FurPattern::Saddle: {
            // Dark saddle over back and tail, dark ears; height from the density.
            if (part == PartId::EarFar || part == PartId::EarNear) return Coat::Secondary;
            if (part == PartId::TailBase || part == PartId::TailTip) return Coat::Secondary;
            if (isTorso(part)) {
                const fx line = c.bodyCy - fxScale(c.bodyRy, 20 + c.density * 90 / 255) + static_cast<fx>((hash2d(lx >> 8, 0, c.seed) & 63u) - 32);
                if (ly < line && lx < c.bodyCx + fxScale(c.bodyRx, 170)) return Coat::Secondary;
            }
            if (part == PartId::Head && c.density > 150 && ly < c.headCy - fxScale(c.headR, 110)) {
                return Coat::Secondary;
            }
            return Coat::Primary;
        }

        case FurPattern::Bicolor: {
            // Markings: bib, belly line, socks, optionally tail tip.
            if (part == PartId::Body && lx > c.bodyCx + fxScale(c.bodyRx, 120) && ly > c.bodyCy - fxScale(c.bodyRy, 40)) {
                return Coat::Secondary;
            }
            if (part == PartId::Neck && ly > c.headCy + fxScale(c.headR, 100)) return Coat::Secondary;
            // Belly line only at the front (joins the bib) and only from medium density.
            if (part == PartId::Body && c.density > 110 && lx > c.bodyCx - fxScale(c.bodyRx, 40) &&
                ly > c.bodyCy + fxScale(c.bodyRy, 200 - c.density * 60 / 255)) {
                return Coat::Secondary;
            }
            if (isLeg(part)) {
                // Sock height: lower third up to two thirds of the leg.
                const fx sock = fxScale(c.legTopY, 150 - c.density * 80 / 255);
                if (ly > sock) return Coat::Secondary;
            }
            if (part == PartId::TailTip && c.density > 96) return Coat::Secondary;
            return Coat::Primary;
        }

        case FurPattern::Stripes:
            return stripesCoat(c, part, lx, ly);

        case FurPattern::Countershade:
            return countershadeCoat(c, part, lx, ly);

        case FurPattern::Solid:
        default:
            return Coat::Primary;
    }
}

}  // namespace luxel
