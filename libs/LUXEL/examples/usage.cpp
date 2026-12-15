// Example without display dependency: uses the calls from API.md. The package script
// compiles this file with the ESP32 compiler as a check.
#include <LUXEL/Creature.h>
#include <LUXEL/Scene.h>
#include <LUXEL/Species.h>

#include "pet_blit.h"

namespace {

luxel::Creature gPet;  // allocate statically, not on the stack
luxel::PetCanvas gCanvas;
uint16_t gLine[luxel::PetCanvas::kWidth * luxel::kPetDefaultScale];

}  // namespace

void petSetup(uint32_t seed) {
    gPet.generate(luxel::SpeciesId::Owl, seed);
    gPet.setFacing(luxel::Facing::Left);
    gPet.setAnimation(luxel::AnimationId::Idle, 0);

    luxel::Outfit o;
    o.set(luxel::OutfitSlot::Top, static_cast<uint8_t>(luxel::TopItem::Sweater), luxel::ClothColor::Red, luxel::ClothColor::White,
          luxel::ClothPattern::Stripes);
    o.set(luxel::OutfitSlot::Head, static_cast<uint8_t>(luxel::HeadItem::Beanie), luxel::ClothColor::Blue);
    gPet.equip(o);
}

void petSave(uint8_t (&dna)[luxel::kDnaSerializedSize], uint8_t (&outfit)[luxel::kOutfitSerializedSize]) {
    luxel::serializeDNA(gPet.getDNA(), dna, sizeof(dna));
    luxel::serializeOutfit(gPet.outfit(), outfit, sizeof(outfit));
}

bool petLoad(const uint8_t (&dna)[luxel::kDnaSerializedSize], const uint8_t (&outfit)[luxel::kOutfitSerializedSize]) {
    luxel::PetDNA d{};
    luxel::Outfit o;
    if (!luxel::deserializeDNA(dna, sizeof(dna), d) || !luxel::deserializeOutfit(outfit, sizeof(outfit), o)) {
        return false;
    }
    gPet.setDNA(d);
    gPet.equip(o);
    return true;
}

void petFrame(uint32_t dtMs, void (*push)(uint16_t*, int)) {
    gPet.setMovementSpeed(gPet.animator().gaitCruise(luxel::AnimationId::Walk));
    gPet.update(dtMs);
    gPet.render(gCanvas);
    const luxel::PetRect full{0, 0, luxel::PetCanvas::kWidth, luxel::PetCanvas::kHeight};
    petblit::blit(gCanvas, full, luxel::kPetDefaultScale, gLine, [](int, int) -> uint16_t { return 0; }, push);
}

// Scene with its own output (DMA, double buffering etc. live in the output).
uint32_t sceneFrame(luxel::SceneOutput& out, uint32_t nowMs, uint32_t dtMs) {
    static luxel::Scene scene;
    gPet.update(dtMs);
    scene.begin(luxel::Color::DarkBlue, nowMs);
    scene.text(104, 14, "Status", 2, luxel::Color::White);
    scene.petInBox(gPet, gCanvas, 24, 72, 96, 96);
    scene.bar(160, 54, 82, 20, 60, luxel::Color::Orange, luxel::Color::DarkGray, luxel::Color::LightGray, 25, -1, true);
    scene.image(luxel::ImageId::Poop, 8, 192);
    scene.draw(out);
    return scene.nextChangeMs();
}

// Call every frame until the transformation is done.
void petGrowUp() {
    if (gPet.stage() == luxel::LifeStage::Teen) return;
    if (gPet.state() != luxel::PetState::Evolving) {
        gPet.setState(luxel::PetState::Evolving);
    } else if (gPet.stateFinished()) {
        gPet.setStage(luxel::LifeStage::Teen);
        gPet.setState(luxel::PetState::Normal);
    }
}

const char* petSpeciesName() {
    return luxel::speciesDef(gPet.getDNA().species).name;
}
