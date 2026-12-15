// Flat picture ID: what the pet picture shows, as one enum value (namespace visu). Part of the
// interface between the game core (src/core/pet translates the pet model into an ID) and visu
// (visu.cpp splits the ID into LUXEL calls). No LUXEL dependency, platform neutral, no heap.
//
// Per species (cat, dog, owl) there are 63 pictures, 189 in total:
//   <ART>_EGG                       the egg (no stage)
//   <ART>_<STAGE>_<STATE>           5 stages x 12 living states = 60
//   <ART>_GHOST, <ART>_ANGEL        the two endings (no stage)
// Examples: CAT_EGG, CAT_BABY_NORMAL, DOG_ADULT_SICK, OWL_GHOST.
//
// The enum and the name table are generated from one X-macro list (VISU_IMAGE_LIST), so the
// IDs, their names and the composition below cannot drift apart. The order inside one species
// is fixed (egg, stage-major then state-minor, ghost, angel); image_id.cpp checks it with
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
    X(ART##_EGG)                                                                                                           \
    VISU_IMAGE_LIVING(X, ART, BABY) VISU_IMAGE_LIVING(X, ART, CHILD) VISU_IMAGE_LIVING(X, ART, TEEN)                       \
    VISU_IMAGE_LIVING(X, ART, ADULT) VISU_IMAGE_LIVING(X, ART, GRAND)                                                      \
    X(ART##_GHOST) X(ART##_ANGEL)

#define VISU_IMAGE_LIST(X) VISU_IMAGE_SPECIES(X, CAT) VISU_IMAGE_SPECIES(X, DOG) VISU_IMAGE_SPECIES(X, OWL)

#define VISU_IMAGE_ENUMERATOR(name) name,
enum class ImageId : uint8_t { VISU_IMAGE_LIST(VISU_IMAGE_ENUMERATOR) Count };
#undef VISU_IMAGE_ENUMERATOR

// ---- Axes -----------------------------------------------------------------------------------

enum class ImageSpecies : uint8_t { Cat, Dog, Owl };
enum class ImageStage : uint8_t { Baby, Child, Teen, Adult, Grand };
// The living states, in picture order.
enum class ImageState : uint8_t { Normal, Tired, Hungry, Sick, Bored, Dirty, Sleeping, Eating, Bath, Medicine, Refuse, Evolution };
// What kind of picture an ID is.
enum class ImageKind : uint8_t { Egg, Living, Ghost, Angel };

constexpr uint8_t kImageSpeciesCount = 3;
constexpr uint8_t kImageStageCount = 5;
constexpr uint8_t kImageStateCount = 12;
constexpr uint8_t kImagesPerSpecies = 1 + kImageStageCount * kImageStateCount + 2;  // 63
constexpr uint16_t kImageCount = static_cast<uint16_t>(ImageId::Count);             // 189

// ---- Composing ------------------------------------------------------------------------------

ImageId eggImage(ImageSpecies species);
ImageId livingImage(ImageSpecies species, ImageStage stage, ImageState state);
ImageId ghostImage(ImageSpecies species);
ImageId angelImage(ImageSpecies species);

// ---- Splitting ------------------------------------------------------------------------------
// All of them expect a valid ID (below Count); anything else is treated like the first ID.
// imageStage() and imageState() are meaningful only for ImageKind::Living (egg and endings
// return Baby and Normal).

ImageKind imageKind(ImageId id);
ImageSpecies imageSpecies(ImageId id);
ImageStage imageStage(ImageId id);
ImageState imageState(ImageId id);

// Name exactly as in the enum ("CAT_BABY_NORMAL"), for log and debug text. Stored in flash.
// "?" for an invalid ID.
const char* imageName(ImageId id);

}  // namespace visu
