// Flat picture ID: the leading list of all picture code names of the game, as one enum value
// (namespace visu). Part of the interface between the game core (src/core/pet translates the pet
// model into an ID, src/core/ui names the menu pictures) and visu (visu.cpp splits the ID into LUXEL
// calls). No LUXEL dependency, platform neutral, no heap.
//
// Pet pictures: per species (cat, dog, owl) there are 64 pictures, 192 in total:
//   <ART>_EGG                       the egg (no stage)
//   <ART>_EGG_HATCH                 the egg hatching (animation; no stage)
//   <ART>_<STAGE>_<STATE>           5 stages x 12 living states = 60
//   <ART>_GHOST, <ART>_ANGEL        the two endings (no stage)
// Examples: CAT_EGG, CAT_EGG_HATCH, CAT_BABY_NORMAL, DOG_ADULT_SICK, OWL_GHOST.
//
// Other pictures (after the three species blocks; not tied to a species): the stat icons of the
// status view (ICON_STAT_*), the sick symbol (ICON_SICK) and the entries of the action menu
// (MENU_*). They have the kinds Icon and Menu; isPetImage() tells them from the pet pictures.
//
// The enum and the name table are generated from one X-macro list (VISU_IMAGE_LIST), so the
// IDs, their names and the composition below cannot drift apart. The order inside one species
// is fixed (egg, hatch, stage-major then state-minor, ghost, angel); image_id.cpp checks it with
// static_asserts. The axes below are named Image* so they do not collide with visu::Species,
// visu::Stage and visu::PetState of visu.h.
#pragma once

#include <cstdint>

namespace visu {

// ---- X-macro list ---------------------------------------------------------------------------
// X(name) is called once per picture, in enum order. The living states in their order:
#define VISU_IMAGE_LIVING(X, ART, STAGE)                                                                                   \
    X(ART##_##STAGE##_NORMAL) X(ART##_##STAGE##_TIRED) X(ART##_##STAGE##_HUNGRY) X(ART##_##STAGE##_SICK)                    \
    X(ART##_##STAGE##_BORED) X(ART##_##STAGE##_DIRTY) X(ART##_##STAGE##_SLEEPING) X(ART##_##STAGE##_EATING)                 \
    X(ART##_##STAGE##_BATH) X(ART##_##STAGE##_MEDICINE) X(ART##_##STAGE##_REFUSE) X(ART##_##STAGE##_EVOLUTION)

#define VISU_IMAGE_SPECIES(X, ART)                                                                                         \
    X(ART##_EGG) X(ART##_EGG_HATCH)                                                                                        \
    VISU_IMAGE_LIVING(X, ART, BABY) VISU_IMAGE_LIVING(X, ART, CHILD) VISU_IMAGE_LIVING(X, ART, TEEN)                       \
    VISU_IMAGE_LIVING(X, ART, ADULT) VISU_IMAGE_LIVING(X, ART, GRAND)                                                      \
    X(ART##_GHOST) X(ART##_ANGEL)

// The pictures that are no pet pictures: icons first, then the menu entries (in menu order).
#define VISU_IMAGE_OTHER(X)                                                                                                \
    X(ICON_STAT_HP) X(ICON_STAT_SATIETY) X(ICON_STAT_FITNESS) X(ICON_STAT_FUN) X(ICON_SICK)                                \
    X(MENU_PLAY) X(MENU_FEED) X(MENU_CLEAN) X(MENU_BATH) X(MENU_MEDICINE) X(MENU_BACK)

#define VISU_IMAGE_LIST(X) VISU_IMAGE_SPECIES(X, CAT) VISU_IMAGE_SPECIES(X, DOG) VISU_IMAGE_SPECIES(X, OWL) VISU_IMAGE_OTHER(X)

#define VISU_IMAGE_ENUMERATOR(name) name,
enum class ImageId : uint8_t { VISU_IMAGE_LIST(VISU_IMAGE_ENUMERATOR) Count };
#undef VISU_IMAGE_ENUMERATOR

// ---- Axes -----------------------------------------------------------------------------------

enum class ImageSpecies : uint8_t { Cat, Dog, Owl };
enum class ImageStage : uint8_t { Baby, Child, Teen, Adult, Grand };
// The living states, in picture order.
enum class ImageState : uint8_t { Normal, Tired, Hungry, Sick, Bored, Dirty, Sleeping, Eating, Bath, Medicine, Refuse, Evolution };
// What kind of picture an ID is. Egg .. Angel are pet pictures, Icon and Menu are not.
enum class ImageKind : uint8_t { Egg, EggHatch, Living, Ghost, Angel, Icon, Menu };

constexpr uint8_t kImageSpeciesCount = 3;
constexpr uint8_t kImageStageCount = 5;
constexpr uint8_t kImageStateCount = 12;
constexpr uint8_t kImagesPerSpecies = 2 + kImageStageCount * kImageStateCount + 2;  // 64
constexpr uint16_t kPetImageCount = kImageSpeciesCount * kImagesPerSpecies;         // 192: the pet pictures come first
constexpr uint16_t kImageCount = static_cast<uint16_t>(ImageId::Count);             // all pictures, pet and others
constexpr uint8_t kMenuImageCount = 6;                                              // MENU_PLAY .. MENU_BACK

// ---- Composing ------------------------------------------------------------------------------

ImageId eggImage(ImageSpecies species);
ImageId eggHatchImage(ImageSpecies species);
ImageId livingImage(ImageSpecies species, ImageStage stage, ImageState state);
ImageId ghostImage(ImageSpecies species);
ImageId angelImage(ImageSpecies species);

// ---- Splitting ------------------------------------------------------------------------------
// The ID is a pet picture (ImageKind Egg .. Angel) and not an icon or a menu entry. False for an
// invalid ID (Count or above).
bool isPetImage(ImageId id);

// All of them expect a valid ID (below Count); anything else is treated like the first ID.
// imageSpecies() is meaningful only for pet pictures (isPetImage); icons and menu entries return Cat.
// imageStage() and imageState() are meaningful only for ImageKind::Living (egg, hatch, endings,
// icons and menu entries return Baby and Normal).

ImageKind imageKind(ImageId id);
ImageSpecies imageSpecies(ImageId id);
ImageStage imageStage(ImageId id);
ImageState imageState(ImageId id);

// Name exactly as in the enum ("CAT_BABY_NORMAL", "MENU_PLAY"), for log and debug text. Stored in
// flash. "?" for an invalid ID.
const char* imageName(ImageId id);

}  // namespace visu
