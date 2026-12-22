// Flat picture ID (see image_id.h): name table, composing and splitting.
#include "src/visu/image_id.h"

namespace visu {

namespace {

// Layout inside one species block (the order the X-macro list generates):
//   0 egg, 1 hatch, 2 .. 66 living (stage * 13 + state), 67 ghost, 68 angel.
constexpr uint8_t kEggOffset = 0;
constexpr uint8_t kEggHatchOffset = 1;
constexpr uint8_t kLivingOffset = 2;
constexpr uint8_t kGhostOffset = kLivingOffset + kImageStageCount * kImageStateCount;
constexpr uint8_t kAngelOffset = kGhostOffset + 1;

constexpr uint8_t raw(ImageId id) { return static_cast<uint8_t>(id); }

// Spot checks that the generated enum matches the layout above.
static_assert(kImageCount < 255, "ImageId is a uint8_t: Count must stay below 255 (else widen the type)");
static_assert(kPetImageCount == 207, "3 species x 69 pictures");
static_assert(kImageCount == kPetImageCount + 5 + kMenuImageCount + kSubMenuImageCount + kDiffImageCount,
              "5 icons, the menu pictures and the difficulty symbols after the pet pictures");
static_assert(raw(ImageId::CAT_EGG) == kEggOffset, "egg first");
static_assert(raw(ImageId::CAT_EGG_HATCH) == kEggHatchOffset, "hatch right after the egg");
static_assert(raw(ImageId::CAT_BABY_NORMAL) == kLivingOffset, "living starts after the hatch");
static_assert(raw(ImageId::CAT_BABY_HAPPY) == kLivingOffset + kImageStateCount - 1, "13 states per stage");
static_assert(raw(ImageId::CAT_CHILD_NORMAL) == kLivingOffset + kImageStateCount, "stage-major order");
static_assert(raw(ImageId::CAT_ADULT_SICK) == kLivingOffset + 3 * kImageStateCount + static_cast<uint8_t>(ImageState::Sick), "state order");
static_assert(raw(ImageId::CAT_GRAND_HAPPY) == kGhostOffset - 1, "living ends before the ghost");
static_assert(raw(ImageId::CAT_GHOST) == kGhostOffset, "ghost");
static_assert(raw(ImageId::CAT_ANGEL) == kAngelOffset, "angel last in the block");
static_assert(raw(ImageId::DOG_EGG) == kImagesPerSpecies, "second species block");
static_assert(raw(ImageId::DOG_EGG_HATCH) == kImagesPerSpecies + kEggHatchOffset, "dog hatch");
static_assert(raw(ImageId::DOG_ADULT_SICK) == kImagesPerSpecies + kLivingOffset + 3 * kImageStateCount + 3, "dog");
static_assert(raw(ImageId::OWL_EGG) == 2 * kImagesPerSpecies, "third species block");
static_assert(raw(ImageId::OWL_ANGEL) == kPetImageCount - 1, "last pet picture");
static_assert(kAngelOffset == kImagesPerSpecies - 1, "block size");
static_assert(raw(ImageId::ICON_STAT_HP) == kPetImageCount, "the other pictures follow the pet pictures");
static_assert(raw(ImageId::ICON_STAT_SATIETY) == kPetImageCount + 1 && raw(ImageId::ICON_STAT_FITNESS) == kPetImageCount + 2 &&
                  raw(ImageId::ICON_STAT_FUN) == kPetImageCount + 3 && raw(ImageId::ICON_SICK) == kPetImageCount + 4,
              "icon order");
static_assert(raw(ImageId::MENU_PLAY) == kPetImageCount + 5, "menu entries after the icons");
static_assert(raw(ImageId::MENU_BACK) == raw(ImageId::MENU_PLAY) + kMenuImageCount - 1, "7 menu entries");
static_assert(raw(ImageId::MENU_FOOD_FISH) == raw(ImageId::MENU_BACK) + 1, "the other menu pictures follow the action menu");
static_assert(raw(ImageId::MENU_LOCK_DOT) == raw(ImageId::MENU_BACK) + kSubMenuImageCount, "the lock dot ends the pictures of the other menus");
static_assert(raw(ImageId::DIFF_EASY) == raw(ImageId::MENU_LOCK_DOT) + 1 && raw(ImageId::DIFF_ULTRA) == kImageCount - 1,
              "the four difficulty symbols are the last pictures");

#define VISU_IMAGE_NAME(name) #name,
const char* const kNames[kImageCount] = {VISU_IMAGE_LIST(VISU_IMAGE_NAME)};
#undef VISU_IMAGE_NAME

// Offset inside the species block of a pet picture (anything else counts as the first one).
uint8_t offsetOf(ImageId id) { return isPetImage(id) ? static_cast<uint8_t>(raw(id) % kImagesPerSpecies) : 0; }

ImageId at(ImageSpecies species, uint8_t offset) {
    return static_cast<ImageId>(static_cast<uint8_t>(species) * kImagesPerSpecies + offset);
}

}  // namespace

ImageId eggImage(ImageSpecies species) { return at(species, kEggOffset); }

ImageId eggHatchImage(ImageSpecies species) { return at(species, kEggHatchOffset); }

ImageId livingImage(ImageSpecies species, ImageStage stage, ImageState state) {
    return at(species, static_cast<uint8_t>(kLivingOffset + static_cast<uint8_t>(stage) * kImageStateCount + static_cast<uint8_t>(state)));
}

ImageId ghostImage(ImageSpecies species) { return at(species, kGhostOffset); }

ImageId angelImage(ImageSpecies species) { return at(species, kAngelOffset); }

bool isPetImage(ImageId id) { return static_cast<uint16_t>(id) < kPetImageCount; }

ImageKind imageKind(ImageId id) {
    if (id >= ImageId::Count) return ImageKind::Egg;  // invalid: like the first ID
    if (!isPetImage(id)) return id >= ImageId::MENU_PLAY ? ImageKind::Menu : ImageKind::Icon;
    const uint8_t offset = offsetOf(id);
    if (offset == kEggOffset) return ImageKind::Egg;
    if (offset == kEggHatchOffset) return ImageKind::EggHatch;
    if (offset == kGhostOffset) return ImageKind::Ghost;
    if (offset == kAngelOffset) return ImageKind::Angel;
    return ImageKind::Living;
}

ImageSpecies imageSpecies(ImageId id) { return isPetImage(id) ? static_cast<ImageSpecies>(raw(id) / kImagesPerSpecies) : ImageSpecies::Cat; }

ImageStage imageStage(ImageId id) {
    if (imageKind(id) != ImageKind::Living) return ImageStage::Baby;
    return static_cast<ImageStage>((offsetOf(id) - kLivingOffset) / kImageStateCount);
}

ImageState imageState(ImageId id) {
    if (imageKind(id) != ImageKind::Living) return ImageState::Normal;
    return static_cast<ImageState>((offsetOf(id) - kLivingOffset) % kImageStateCount);
}

const char* imageName(ImageId id) { return id < ImageId::Count ? kNames[raw(id)] : "?"; }

}  // namespace visu
