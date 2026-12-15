// LUXEL - clothing and accessories (see LUXEL/Outfit.h).

#include "LUXEL/Outfit.h"

#include "LUXEL/PetCanvas.h"
#include "LUXEL/PetDNA.h"
#include "LUXEL/Prng.h"
#include "LUXEL/Stamps.h"

namespace luxel {

static_assert(kPalCloth + 3 * kOutfitSlots <= kPalClothTag && kPalClothTag < PetCanvas::kPaletteSize, "palette too small for the clothing");

namespace {

constexpr uint8_t kOutfitVersion = 1;
constexpr fx kPx = kFxOne;

constexpr fx pct(int p, fx v) {
    return static_cast<fx>(static_cast<int64_t>(v) * p / 100);
}

constexpr Rgb kCloth[static_cast<int>(ClothColor::Count)] = {
    {214, 62, 62}, {62, 112, 210}, {66, 160, 90}, {240, 196, 56}, {140, 92, 196}, {236, 128, 176}, {52, 48, 64}, {236, 236, 240},
};

Rgb darker(Rgb c) {
    return Rgb{static_cast<uint8_t>(c.r * 170 / 256), static_cast<uint8_t>(c.g * 160 / 256), static_cast<uint8_t>(c.b * 182 / 256)};
}

int headPartIndex(const Anatomy& a) {
    for (int i = 0; i < a.count; ++i) {
        if (a.parts[i].id == PartId::Head) return i;
    }
    return -1;
}

int bodyPartIndex(const Anatomy& a) {
    for (int i = 0; i < a.count; ++i) {
        if (a.parts[i].id == PartId::Body) return i;
    }
    return -1;
}

// Builds parts in the creature's rest coordinates; stored local to the bone.
class PartsBuilder {
public:
    PartsBuilder(const Anatomy& a, OutfitParts& out) : out_(out) { a.skeleton.evaluateRest(rest_); }

    void anchor(uint8_t bone, PartGroup group, int layer) {
        bone_ = bone;
        group_ = group;
        layer_ = static_cast<int8_t>(layer);
    }

    const BoneWorld& bone() const { return rest_[bone_]; }

    void ellipse(uint8_t paint, fx cx, fx cy, fx rx, fx ry) {
        Part p = make(ShapeType::Ellipse);
        point(p, 0, cx, cy);
        p.p[2] = clamp16(rx);
        p.p[3] = clamp16(ry);
        add(p, paint);
    }

    void capsule(uint8_t paint, fx x0, fx y0, fx x1, fx y1, fx r0, fx r1) {
        Part p = make(ShapeType::Capsule);
        point(p, 0, x0, y0);
        point(p, 2, x1, y1);
        p.p[4] = clamp16(r0);
        p.p[5] = clamp16(r1);
        add(p, paint);
    }

    void triangle(uint8_t paint, fx x0, fx y0, fx x1, fx y1, fx x2, fx y2) {
        Part p = make(ShapeType::Polygon);
        p.aux = 3;
        point(p, 0, x0, y0);
        point(p, 2, x1, y1);
        point(p, 4, x2, y2);
        add(p, paint);
    }

    // A single pixel.
    void dot(uint8_t paint, fx x, fx y) {
        Part p = make(ShapeType::Stamp);
        p.id = PartId::Nose;
        p.aux = static_cast<uint8_t>(StampId::Nose);
        point(p, 0, x, y);
        add(p, paint);
    }

    // Glasses frame: PartId::Eye as identifier.
    void glasses(uint8_t paint) {
        Part p = make(ShapeType::Stamp);
        p.id = PartId::Eye;
        add(p, paint);
    }

private:
    static int16_t clamp16(fx v) { return static_cast<int16_t>(pvClamp<fx>(v, -32000, 32000)); }

    Part make(ShapeType shape) const {
        Part p{};
        p.id = PartId::Count;
        p.bone = bone_;
        p.attach = -1;
        p.shape = shape;
        p.material = MaterialSlot::ClothA;
        p.group = group_;
        p.layer = layer_;
        return p;
    }

    void point(Part& p, int i, fx x, fx y) const {
        p.p[i] = clamp16(x - rest_[bone_].x);
        p.p[i + 1] = clamp16(y - rest_[bone_].y);
    }

    // Insert sorted by layer (stable).
    void add(const Part& p, uint8_t paint) {
        if (out_.count >= kMaxOutfitParts) return;
        int i = out_.count++;
        while (i > 0 && out_.parts[i - 1].layer > p.layer) {
            out_.parts[i] = out_.parts[i - 1];
            out_.paint[i] = out_.paint[i - 1];
            --i;
        }
        out_.parts[i] = p;
        out_.paint[i] = paint;
    }

    OutfitParts& out_;
    BoneWorld rest_[kMaxBones];
    uint8_t bone_ = 0;
    PartGroup group_ = PartGroup::Head;
    int8_t layer_ = 0;
};

uint8_t paintA(OutfitSlot s) {
    return static_cast<uint8_t>(kPalCloth + 3 * static_cast<int>(s));
}
uint8_t paintB(OutfitSlot s) {
    return static_cast<uint8_t>(paintA(s) + 2);
}

// 128 -> 1.0; 0 -> 0.75; 255 -> 1.25.
fx sized(fx v, uint8_t size) {
    return static_cast<fx>(static_cast<int64_t>(v) * (192 + size / 2) / 256);
}

}  // namespace

uint8_t outfitTypeCount(OutfitSlot slot) {
    switch (slot) {
        case OutfitSlot::Top:
            return static_cast<uint8_t>(TopItem::Count);
        case OutfitSlot::Neck:
            return static_cast<uint8_t>(NeckItem::Count);
        case OutfitSlot::Head:
            return static_cast<uint8_t>(HeadItem::Count);
        case OutfitSlot::Face:
            return static_cast<uint8_t>(FaceItem::Count);
        case OutfitSlot::Back:
            return static_cast<uint8_t>(BackItem::Count);
        default:
            return 1;
    }
}

Rgb clothRgb(ClothColor c) {
    const int i = static_cast<int>(c);
    return kCloth[i < static_cast<int>(ClothColor::Count) ? i : 0];
}

void validateOutfit(Outfit& o) {
    for (int s = 0; s < kOutfitSlots; ++s) {
        OutfitItem& it = o.item[s];
        if (it.type >= outfitTypeCount(static_cast<OutfitSlot>(s))) it.type = 0;
        if (it.type == 0) {
            it = OutfitItem{};
            continue;
        }
        if (it.colorA >= ClothColor::Count) it.colorA = ClothColor::Red;
        if (it.colorB >= ClothColor::Count) it.colorB = ClothColor::White;
        if (it.pattern >= ClothPattern::Count) it.pattern = ClothPattern::Solid;
    }
}

Outfit generateOutfit(uint32_t seed) {
    Pcg32 rng(seed ^ 0x0C10F17u);
    Outfit o;
    const int colors = static_cast<int>(ClothColor::Count);
    for (int s = 0; s < kOutfitSlots; ++s) {
        const OutfitSlot slot = static_cast<OutfitSlot>(s);
        // Always draw all values: one slot does not shift the sequence of the others.
        const bool used = rng.range(0, 99) < 45;
        const int type = rng.range(1, outfitTypeCount(slot) - 1);
        const int a = rng.range(0, colors - 1);
        const int b = (a + rng.range(1, colors - 1)) % colors;
        const int pattern = rng.range(0, static_cast<int>(ClothPattern::Count) - 1);
        const int size = rng.range(96, 160);
        if (used) {
            o.set(slot, static_cast<uint8_t>(type), static_cast<ClothColor>(a), static_cast<ClothColor>(b), static_cast<ClothPattern>(pattern),
                  static_cast<uint8_t>(size));
        }
    }
    return o;
}

size_t serializeOutfit(const Outfit& o, uint8_t* out, size_t cap) {
    if (out == nullptr || cap < kOutfitSerializedSize) return 0;
    Outfit v = o;
    validateOutfit(v);
    size_t n = 0;
    out[n++] = kOutfitVersion;
    for (const OutfitItem& it : v.item) {
        out[n++] = static_cast<uint8_t>(it.type | (static_cast<uint8_t>(it.pattern) << 4));
        out[n++] = static_cast<uint8_t>((static_cast<uint8_t>(it.colorA) << 4) | static_cast<uint8_t>(it.colorB));
        out[n++] = it.size;
    }
    out[n] = crc8(out, n);
    return n + 1;
}

bool deserializeOutfit(const uint8_t* in, size_t len, Outfit& o) {
    if (in == nullptr || len < kOutfitSerializedSize || in[0] != kOutfitVersion) return false;
    if (crc8(in, kOutfitSerializedSize - 1) != in[kOutfitSerializedSize - 1]) return false;
    size_t n = 1;
    for (OutfitItem& it : o.item) {
        it.type = in[n] & 15;
        it.pattern = static_cast<ClothPattern>(in[n] >> 4);
        ++n;
        it.colorA = static_cast<ClothColor>(in[n] >> 4);
        it.colorB = static_cast<ClothColor>(in[n] & 15);
        ++n;
        it.size = in[n++];
    }
    validateOutfit(o);
    return true;
}

void applyOutfitPalette(const Outfit& o, uint16_t* palette) {
    for (int i = kPalCloth; i < PetCanvas::kPaletteSize; ++i) palette[i] = 0;
    for (int s = 0; s < kOutfitSlots; ++s) {
        const OutfitItem& it = o.item[s];
        if (it.type == 0) continue;
        const int base = kPalCloth + 3 * s;
        palette[base] = toRgb565(clothRgb(it.colorA));
        palette[base + 1] = toRgb565(darker(clothRgb(it.colorA)));
        palette[base + 2] = toRgb565(clothRgb(it.colorB));
    }
    if (o.at(OutfitSlot::Neck).type == static_cast<uint8_t>(NeckItem::Collar)) {
        palette[kPalClothTag] = toRgb565(Rgb{255, 214, 70});
    }
}

uint8_t clothIndex(OutfitSlot slot, ClothPattern pattern, int ix, int iy, bool shadow) {
    const int x = ix + 96, y = iy + 96;  // positive for the remainder
    bool b = false;
    switch (pattern) {
        case ClothPattern::Stripes:
            b = (y % 3) == 0;
            break;
        case ClothPattern::Checker:
            b = (((x >> 1) + (y >> 1)) & 1) != 0;
            break;
        case ClothPattern::Dots:
            b = (x % 3) == 0 && (y % 3) == 0;
            break;
        default:
            break;
    }
    return static_cast<uint8_t>(b ? paintB(slot) : paintA(slot) + (shadow ? 1 : 0));
}

void buildOutfitParts(const Outfit& o, const Anatomy& a, OutfitParts& out) {
    out.count = 0;
    const int head = headPartIndex(a);
    const int body = bodyPartIndex(a);
    if (head < 0 || body < 0 || o.empty()) return;
    const Part& hp = a.parts[head];
    const Part& bp = a.parts[body];
    PartsBuilder b(a, out);

    const fx cx = a.headCx, cy = a.headCy;
    const fx hx = hp.p[2], hy = hp.p[3];  // radii of the head

    // Neck: collar, scarf, bow (below the head, on the head bone).
    const OutfitItem& neck = o.at(OutfitSlot::Neck);
    b.anchor(hp.bone, PartGroup::Head, hp.layer + 1);
    const fx ny = cy + pct(88, hy);
    switch (static_cast<NeckItem>(neck.type)) {
        case NeckItem::Collar:
            b.capsule(paintA(OutfitSlot::Neck), cx - pct(62, hx), cy + pct(68, hy), cx + pct(30, hx), ny, pct(55, kPx), pct(55, kPx));
            b.dot(kPalClothTag, cx + pct(5, hx), ny + pct(65, kPx));
            break;
        case NeckItem::Scarf: {
            const fx r = sized(pct(75, kPx), neck.size);
            b.capsule(paintA(OutfitSlot::Neck), cx - pct(65, hx), cy + pct(68, hy), cx + pct(40, hx), ny, r, r);
            const fx len = sized(pct(230, kPx), neck.size);
            b.capsule(paintA(OutfitSlot::Neck), cx - pct(35, hx), ny, cx - pct(55, hx), ny + len, pct(60, kPx), pct(60, kPx));
            b.dot(paintB(OutfitSlot::Neck), cx - pct(55, hx), ny + len);
            break;
        }
        case NeckItem::Bow: {
            const fx w = sized(pct(190, kPx), neck.size), h = sized(pct(110, kPx), neck.size);
            const fx bx = cx + pct(10, hx), by = ny + pct(25, kPx);
            b.triangle(paintA(OutfitSlot::Neck), bx, by, bx - w, by - h, bx - w, by + h);
            b.triangle(paintA(OutfitSlot::Neck), bx, by, bx + w, by - h, bx + w, by + h);
            b.dot(paintB(OutfitSlot::Neck), bx, by);
            break;
        }
        default:
            break;
    }

    // Headwear.
    const OutfitItem& hat = o.at(OutfitSlot::Head);
    b.anchor(hp.bone, PartGroup::EarNear, 20);
    const uint8_t ha = paintA(OutfitSlot::Head), hb = paintB(OutfitSlot::Head);
    switch (static_cast<HeadItem>(hat.type)) {
        case HeadItem::Cap:
            b.ellipse(ha, cx, cy - pct(78, hy), sized(pct(74, hx), hat.size), sized(pct(40, hy), hat.size));
            b.capsule(hb, cx + pct(20, hx), cy - pct(64, hy), cx + sized(pct(135, hx), hat.size), cy - pct(58, hy), pct(52, kPx), pct(48, kPx));
            break;
        case HeadItem::Beanie: {
            b.ellipse(ha, cx, cy - pct(80, hy), sized(pct(78, hx), hat.size), sized(pct(46, hy), hat.size));
            b.capsule(hb, cx - pct(72, hx), cy - pct(58, hy), cx + pct(72, hx), cy - pct(58, hy), pct(52, kPx), pct(52, kPx));
            const fx top = cy - pct(80, hy) - sized(pct(46, hy), hat.size);
            b.ellipse(hb, cx, pvMax<fx>(top, -16 * kPx), pct(80, kPx), pct(80, kPx));
            break;
        }
        case HeadItem::PartyHat: {
            const fx baseY = cy - pct(74, hy);
            // The tip stays within the buffer (anchor at y = 18 px, 1 px reserve for the outline).
            const fx tipY = pvMax<fx>(baseY - sized(hy, hat.size), -17 * kPx);
            const fx mid = cx - pct(5, hx);
            b.triangle(ha, mid - sized(pct(48, hx), hat.size), baseY, mid + sized(pct(48, hx), hat.size), baseY, mid, tipY);
            b.dot(hb, mid, tipY);
            break;
        }
        default:
            break;
    }

    if (o.at(OutfitSlot::Face).type == static_cast<uint8_t>(FaceItem::Glasses)) {
        b.anchor(hp.bone, PartGroup::EarNear, 19);
        b.glasses(paintA(OutfitSlot::Face));
    }

    // Backpack on the torso, rear top (birds: on the back, above the wing).
    const OutfitItem& back = o.at(OutfitSlot::Back);
    if (back.type == static_cast<uint8_t>(BackItem::Backpack)) {
        const bool bird = a.skeleton.count() > kBoneWingNear;
        const fx brx = a.bodyRx, bry = a.bodyRy;
        const fx px = bird ? a.bodyCx - pct(88, brx) : a.bodyCx - pct(38, brx);
        const fx py = bird ? a.bodyCy - pct(5, bry) : a.bodyCy - pct(90, bry);
        const fx rx = sized(pvMax<fx>(pct(bird ? 52 : 40, brx), pct(150, kPx)), back.size);
        const fx ry = sized(pvMax<fx>(pct(bird ? 48 : 58, bry), pct(150, kPx)), back.size);
        b.anchor(bp.bone, PartGroup::Head, bird ? 10 : bp.layer + 1);
        b.ellipse(paintA(OutfitSlot::Back), px, py, rx, ry);
        b.capsule(paintB(OutfitSlot::Back), px - pct(60, rx), py - pct(15, ry), px + pct(60, rx), py - pct(15, ry), pct(45, kPx), pct(45, kPx));
        b.capsule(paintA(OutfitSlot::Back), px + pct(60, rx), py - pct(50, ry), a.bodyCx + pct(5, brx), a.bodyCy + pct(30, bry), pct(45, kPx),
                  pct(45, kPx));
    }
}

}  // namespace luxel
