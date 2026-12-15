/*
 * LUXEL - clothing and accessories as a compact recipe (no sprite sheets).
 *
 *   luxel::Outfit o;
 *   o.set(luxel::OutfitSlot::Top, static_cast<uint8_t>(luxel::TopItem::Sweater),
 *         luxel::ClothColor::Red, luxel::ClothColor::White, luxel::ClothPattern::Stripes);
 *   creature.equip(o);          // animation keeps running, anatomy stays
 *   creature.equip(luxel::Outfit{});   // take everything off
 *
 * One item per slot. Two kinds:
 *   - Fabric on the body (Top): recolors existing areas; the pattern lies in the
 *     bone's rest coordinates, so it moves with the motion.
 *   - Accessories (Neck, Head, Face, Back): additional geometry on a bone
 *     (OutfitParts), sorted in between the anatomy by layer when drawing.
 * Colors live in the palette entries 16..31 (per slot: A, A shadow, B).
 * Memory: fixed, no heap. Serialized kOutfitSerializedSize bytes (with CRC-8),
 * separate from the DNA.
 */
#ifndef LUXEL_OUTFIT_H
#define LUXEL_OUTFIT_H

#include <stddef.h>
#include <stdint.h>

#include "LUXEL/Anatomy.h"
#include "LUXEL/Types.h"

namespace luxel {

enum class OutfitSlot : uint8_t { Top = 0, Neck, Head, Face, Back, Count };
constexpr int kOutfitSlots = static_cast<int>(OutfitSlot::Count);

// Items per slot; 0 = nothing.
enum class TopItem : uint8_t { None = 0, Shirt, Sweater, Count };
enum class NeckItem : uint8_t { None = 0, Collar, Scarf, Bow, Count };
enum class HeadItem : uint8_t { None = 0, Cap, Beanie, PartyHat, Count };
enum class FaceItem : uint8_t { None = 0, Glasses, Count };
enum class BackItem : uint8_t { None = 0, Backpack, Count };

enum class ClothColor : uint8_t { Red = 0, Blue, Green, Yellow, Purple, Pink, Black, White, Count };
enum class ClothPattern : uint8_t { Solid = 0, Stripes, Checker, Dots, Count };

// Number of valid types of a slot (including None).
uint8_t outfitTypeCount(OutfitSlot slot);
Rgb clothRgb(ClothColor c);

struct OutfitItem {
    uint8_t type;       // TopItem, NeckItem, ... per slot
    ClothColor colorA;  // base color
    ClothColor colorB;  // pattern, hem, brim
    ClothPattern pattern;
    uint8_t size;  // size of the accessory or length of the top; 128 = normal
};

struct Outfit {
    OutfitItem item[kOutfitSlots] = {};

    const OutfitItem& at(OutfitSlot s) const { return item[static_cast<int>(s)]; }
    void set(OutfitSlot s, uint8_t type, ClothColor a, ClothColor b = ClothColor::White, ClothPattern p = ClothPattern::Solid, uint8_t size = 128) {
        item[static_cast<int>(s)] = OutfitItem{type, a, b, p, size};
    }
    void clear(OutfitSlot s) { item[static_cast<int>(s)] = OutfitItem{}; }
    bool empty() const {
        for (int i = 0; i < kOutfitSlots; ++i) {
            if (item[i].type != 0) return false;
        }
        return true;
    }
};

// Resets invalid fields (unknown type -> nothing).
void validateOutfit(Outfit& o);
// Random, valid outfit (deterministic from seed).
Outfit generateOutfit(uint32_t seed);

constexpr size_t kOutfitSerializedSize = 1 + 3 * kOutfitSlots + 1;
// Returns: bytes written, 0 if the buffer is too small.
size_t serializeOutfit(const Outfit& o, uint8_t* out, size_t cap);
bool deserializeOutfit(const uint8_t* in, size_t len, Outfit& o);

// --- Internal (Creature) ----------------------------------------------------------

constexpr int kPalCloth = 16;     // first clothing entry, 3 per slot
constexpr int kPalClothTag = 31;  // tag on the collar

constexpr int kMaxOutfitParts = 10;

struct OutfitParts {
    Part parts[kMaxOutfitParts];
    uint8_t paint[kMaxOutfitParts];  // palette index: base color (A or B) of the part
    uint8_t count = 0;               // sorted by layer
};

// Accessory geometry matching the anatomy (rest pose). Glasses is a part without a shape
// (ShapeType::Stamp): Creature draws the frame around the eyes.
void buildOutfitParts(const Outfit& o, const Anatomy& a, OutfitParts& out);
// Fills the entries 16..31 (unused = 0).
void applyOutfitPalette(const Outfit& o, uint16_t* palette);
// Palette index of a fabric pixel (ix, iy: whole pixels in the pattern coordinate system).
uint8_t clothIndex(OutfitSlot slot, ClothPattern pattern, int ix, int iy, bool shadow);

}  // namespace luxel

#endif /* LUXEL_OUTFIT_H */
