// Tests of the picture ID (src/visu/image_id.h) and the pet model (src/core/pet): 230 IDs (207 pet
// pictures, 5 icons, 14 menu pictures, 4 difficulty symbols) with unique names, composing and splitting are inverse, the pet
// model (start, reset, set, ended) and the translator for all species, stages and states.

#include <cstdint>
#include <cstring>
#include <set>
#include <string>
#include <vector>

#include "src/core/pet/pet.h"
#include "src/visu/image_id.h"
#include "tools/fw/test_util.h"

namespace fwtest {

namespace {

const char* const kSpeciesNames[] = {"CAT", "DOG", "OWL"};
const char* const kStageNames[] = {"BABY", "CHILD", "TEEN", "ADULT", "GRAND"};
const char* const kStateNames[] = {"NORMAL", "TIRED", "HUNGRY", "SICK", "BORED", "DIRTY",
                                   "SLEEPING", "EATING", "BATH", "MEDICINE", "REFUSE", "EVOLUTION", "HAPPY"};
// The ID names after the three pet blocks, in enum order.
const char* const kOtherNames[] = {"ICON_STAT_HP", "ICON_STAT_SATIETY", "ICON_STAT_FITNESS", "ICON_STAT_FUN", "ICON_SICK",
                                   "MENU_PLAY",    "MENU_FEED",         "MENU_CLEAN",        "MENU_BATH",    "MENU_MEDICINE", "MENU_DAYCARE",
                                   "MENU_BACK",    "MENU_FOOD_FISH",    "MENU_FOOD_FISH_OWL", "MENU_FOOD_BONE", "MENU_FOOD_CAKE",
                                   "MENU_CONFIRM_NO", "MENU_CONFIRM_YES", "MENU_LOCK_DOT", "DIFF_EASY", "DIFF_NORMAL", "DIFF_HARD", "DIFF_ULTRA"};

visu::ImageId idOf(unsigned n) { return static_cast<visu::ImageId>(n); }

}  // namespace

void petCases() {
    runCase("image id: 230 values, 69 per species, 207 pet pictures", [] {
        check(visu::kImageCount == 230, "count is 230");
        check(static_cast<unsigned>(visu::ImageId::Count) == 230, "enum Count is 230");
        check(visu::kImagesPerSpecies == 69, "69 per species");
        check(visu::kPetImageCount == 207, "207 pet pictures");
        check(visu::kMenuImageCount == 7, "7 menu entries");
        check(visu::kSubMenuImageCount == 7, "7 pictures of the other menus");
        check(visu::kDiffImageCount == 4, "4 difficulty symbols");
        check(visu::eggImage(visu::ImageSpecies::Cat) == visu::ImageId::CAT_EGG, "first is CAT_EGG");
        check(visu::eggHatchImage(visu::ImageSpecies::Cat) == idOf(1), "CAT_EGG_HATCH is 1");
        check(visu::eggHatchImage(visu::ImageSpecies::Dog) == visu::ImageId::DOG_EGG_HATCH, "DOG_EGG_HATCH");
        check(visu::angelImage(visu::ImageSpecies::Owl) == idOf(206), "last pet picture is OWL_ANGEL (206)");
        check(idOf(206) == visu::ImageId::OWL_ANGEL, "206 is OWL_ANGEL");
        check(idOf(207) == visu::ImageId::ICON_STAT_HP, "207 is ICON_STAT_HP");
        check(idOf(218) == visu::ImageId::MENU_BACK, "218 is MENU_BACK");
        check(idOf(225) == visu::ImageId::MENU_LOCK_DOT, "225 is MENU_LOCK_DOT");
        check(idOf(226) == visu::ImageId::DIFF_EASY && idOf(229) == visu::ImageId::DIFF_ULTRA, "226 .. 229 are DIFF_EASY .. DIFF_ULTRA (last)");
        check(sizeof(visu::ImageId) == 1, "the ID is a uint8_t");
    });

    runCase("image id: names equal the enum names and are unique", [] {
        std::set<std::string> seen;
        unsigned mismatches = 0;
        for (unsigned n = 0; n < visu::kImageCount; ++n) {
            const char* name = visu::imageName(idOf(n));
            check(name != nullptr && name[0] != '\0', "name " + std::to_string(n) + " not empty");
            seen.insert(name);
            // expected name built independently from the axes
            std::string want;
            if (n < visu::kPetImageCount) {
                const unsigned art = n / visu::kImagesPerSpecies;
                const unsigned off = n % visu::kImagesPerSpecies;
                want = kSpeciesNames[art];
                if (off == 0) want += "_EGG";
                else if (off == 1) want += "_EGG_HATCH";
                else if (off == 67) want += "_GHOST";
                else if (off == 68) want += "_ANGEL";
                else want += std::string("_") + kStageNames[(off - 2) / 13] + "_" + kStateNames[(off - 2) % 13];
            } else {
                want = kOtherNames[n - visu::kPetImageCount];
            }
            if (want != name) {
                ++mismatches;
                check(false, "name of " + std::to_string(n) + ": want " + want + ", got " + name);
            }
        }
        check(seen.size() == visu::kImageCount, "all 230 names unique");
        check(mismatches == 0, "all names follow <ART>_<STAGE>_<STATE> or the other list");
        check(std::strcmp(visu::imageName(visu::ImageId::CAT_EGG), "CAT_EGG") == 0, "CAT_EGG");
        check(std::strcmp(visu::imageName(visu::ImageId::CAT_EGG_HATCH), "CAT_EGG_HATCH") == 0, "CAT_EGG_HATCH");
        check(std::strcmp(visu::imageName(visu::ImageId::CAT_BABY_NORMAL), "CAT_BABY_NORMAL") == 0, "CAT_BABY_NORMAL");
        check(std::strcmp(visu::imageName(visu::ImageId::DOG_ADULT_SICK), "DOG_ADULT_SICK") == 0, "DOG_ADULT_SICK");
        check(std::strcmp(visu::imageName(visu::ImageId::OWL_GHOST), "OWL_GHOST") == 0, "OWL_GHOST");
        check(std::strcmp(visu::imageName(visu::ImageId::OWL_ANGEL), "OWL_ANGEL") == 0, "OWL_ANGEL");
        check(std::strcmp(visu::imageName(visu::ImageId::ICON_SICK), "ICON_SICK") == 0, "ICON_SICK");
        check(std::strcmp(visu::imageName(visu::ImageId::MENU_MEDICINE), "MENU_MEDICINE") == 0, "MENU_MEDICINE");
        check(std::strcmp(visu::imageName(visu::ImageId::Count), "?") == 0, "invalid ID: ?");
    });

    runCase("image id: composing and splitting are inverse for all pet IDs", [] {
        unsigned bad = 0;
        for (unsigned n = 0; n < visu::kPetImageCount; ++n) {
            const visu::ImageId id = idOf(n);
            check(visu::isPetImage(id), "pet image " + std::to_string(n));
            const visu::ImageSpecies sp = visu::imageSpecies(id);
            visu::ImageId back;
            switch (visu::imageKind(id)) {
                case visu::ImageKind::Egg: back = visu::eggImage(sp); break;
                case visu::ImageKind::EggHatch: back = visu::eggHatchImage(sp); break;
                case visu::ImageKind::Ghost: back = visu::ghostImage(sp); break;
                case visu::ImageKind::Angel: back = visu::angelImage(sp); break;
                case visu::ImageKind::Living: back = visu::livingImage(sp, visu::imageStage(id), visu::imageState(id)); break;
                default: back = visu::ImageId::Count; break;  // icon or menu: not a pet picture
            }
            if (back != id) {
                ++bad;
                check(false, std::string("split/compose of ") + visu::imageName(id) + " gives " + visu::imageName(back));
            }
        }
        check(bad == 0, "ID -> axes -> ID is the identity");
    });

    runCase("image id: axes -> ID -> axes is the identity, kinds are counted right", [] {
        unsigned living = 0, eggs = 0, hatches = 0, ghosts = 0, angels = 0;
        std::set<unsigned> ids;
        for (uint8_t sp = 0; sp < visu::kImageSpeciesCount; ++sp) {
            const auto species = static_cast<visu::ImageSpecies>(sp);
            check(visu::imageKind(visu::eggImage(species)) == visu::ImageKind::Egg, "egg kind");
            check(visu::imageKind(visu::eggHatchImage(species)) == visu::ImageKind::EggHatch, "hatch kind");
            check(visu::imageKind(visu::ghostImage(species)) == visu::ImageKind::Ghost, "ghost kind");
            check(visu::imageKind(visu::angelImage(species)) == visu::ImageKind::Angel, "angel kind");
            check(visu::imageSpecies(visu::eggImage(species)) == species, "egg species");
            check(visu::imageSpecies(visu::eggHatchImage(species)) == species, "hatch species");
            check(visu::imageSpecies(visu::ghostImage(species)) == species, "ghost species");
            check(visu::imageSpecies(visu::angelImage(species)) == species, "angel species");
            ids.insert(static_cast<unsigned>(visu::eggImage(species)));
            ids.insert(static_cast<unsigned>(visu::eggHatchImage(species)));
            ids.insert(static_cast<unsigned>(visu::ghostImage(species)));
            ids.insert(static_cast<unsigned>(visu::angelImage(species)));
            for (uint8_t st = 0; st < visu::kImageStageCount; ++st) {
                for (uint8_t se = 0; se < visu::kImageStateCount; ++se) {
                    const auto stage = static_cast<visu::ImageStage>(st);
                    const auto state = static_cast<visu::ImageState>(se);
                    const visu::ImageId id = visu::livingImage(species, stage, state);
                    ids.insert(static_cast<unsigned>(id));
                    check(visu::imageKind(id) == visu::ImageKind::Living, "living kind");
                    check(visu::imageSpecies(id) == species, "living species");
                    check(visu::imageStage(id) == stage, "living stage");
                    check(visu::imageState(id) == state, "living state");
                    ++living;
                }
            }
        }
        eggs = hatches = ghosts = angels = visu::kImageSpeciesCount;
        check(living == 195, "195 living pictures");
        check(living + eggs + hatches + ghosts + angels == visu::kPetImageCount, "kinds add up to 207 pet pictures");
        check(ids.size() == visu::kPetImageCount, "all composed IDs are different");
        // egg, hatch and the endings have no stage or state
        check(visu::imageStage(visu::ImageId::CAT_EGG_HATCH) == visu::ImageStage::Baby, "hatch: stage Baby (meaningless)");
        check(visu::imageState(visu::ImageId::CAT_EGG_HATCH) == visu::ImageState::Normal, "hatch: state Normal (meaningless)");
    });

    runCase("image id: icons and menu entries are no pet pictures", [] {
        using visu::ImageId;
        using visu::ImageKind;
        const ImageId icons[] = {ImageId::ICON_STAT_HP, ImageId::ICON_STAT_SATIETY, ImageId::ICON_STAT_FITNESS, ImageId::ICON_STAT_FUN,
                                 ImageId::ICON_SICK};
        const ImageId menus[] = {ImageId::MENU_PLAY, ImageId::MENU_FEED, ImageId::MENU_CLEAN, ImageId::MENU_BATH, ImageId::MENU_MEDICINE,
                                 ImageId::MENU_DAYCARE, ImageId::MENU_BACK, ImageId::MENU_FOOD_FISH, ImageId::MENU_FOOD_FISH_OWL, ImageId::MENU_FOOD_BONE,
                                 ImageId::MENU_FOOD_CAKE, ImageId::MENU_CONFIRM_NO, ImageId::MENU_CONFIRM_YES, ImageId::MENU_LOCK_DOT,
                                 ImageId::DIFF_EASY, ImageId::DIFF_NORMAL, ImageId::DIFF_HARD, ImageId::DIFF_ULTRA};
        for (ImageId id : icons) {
            check(!visu::isPetImage(id), std::string(visu::imageName(id)) + " is no pet picture");
            check(visu::imageKind(id) == ImageKind::Icon, std::string(visu::imageName(id)) + " has the kind Icon");
        }
        for (ImageId id : menus) {
            check(!visu::isPetImage(id), std::string(visu::imageName(id)) + " is no pet picture");
            check(visu::imageKind(id) == ImageKind::Menu, std::string(visu::imageName(id)) + " has the kind Menu");
        }
        check(visu::isPetImage(ImageId::CAT_EGG) && visu::isPetImage(ImageId::OWL_ANGEL), "first and last pet picture");
        check(!visu::isPetImage(ImageId::Count), "invalid ID is no pet picture");
        const unsigned menuSpan = static_cast<unsigned>(ImageId::MENU_BACK) - static_cast<unsigned>(ImageId::MENU_PLAY) + 1;
        check(menuSpan == visu::kMenuImageCount, "menu entries are contiguous");
    });

    runCase("pet state names", [] {
        using pet::State;
        check(std::strcmp(pet::stateName(State::Egg), "PET_EGG") == 0, "PET_EGG");
        check(std::strcmp(pet::stateName(State::EggHatch), "PET_EGG_HATCH") == 0, "PET_EGG_HATCH");
        check(std::strcmp(pet::stateName(State::Normal), "PET_NORMAL") == 0, "PET_NORMAL");
        check(std::strcmp(pet::stateName(State::Sick), "PET_SICK") == 0, "PET_SICK");
        check(std::strcmp(pet::stateName(State::Bored), "PET_BORED") == 0, "PET_BORED");
        check(std::strcmp(pet::stateName(State::Dirty), "PET_DIRTY") == 0, "PET_DIRTY");
        check(std::strcmp(pet::stateName(State::Sleeping), "PET_SLEEPING") == 0, "PET_SLEEPING");
        check(std::strcmp(pet::stateName(State::Eating), "PET_EATING") == 0, "PET_EATING");
        check(std::strcmp(pet::stateName(State::Bath), "PET_BATH") == 0, "PET_BATH");
        check(std::strcmp(pet::stateName(State::Medicine), "PET_MEDICINE") == 0, "PET_MEDICINE");
        check(std::strcmp(pet::stateName(State::Evolution), "PET_EVOLUTION") == 0, "PET_EVOLUTION");
        check(std::strcmp(pet::stateName(State::DeadGhost), "PET_DEAD_GHOST") == 0, "PET_DEAD_GHOST");
        check(std::strcmp(pet::stateName(State::DeadAngel), "PET_DEAD_ANGEL") == 0, "PET_DEAD_ANGEL");
        check(std::strcmp(pet::stateName(State::Hungry), "PET_HUNGRY") == 0, "PET_HUNGRY");
        check(std::strcmp(pet::stateName(State::Tired), "PET_TIRED") == 0, "PET_TIRED");
        check(std::strcmp(pet::stateName(State::Refuse), "PET_REFUSE") == 0, "PET_REFUSE");
        check(std::strcmp(pet::stateName(State::Happy), "PET_HAPPY") == 0, "PET_HAPPY");
    });

    runCase("pet: the lengths of the results (hatching and evolution have none: visu says when the picture is done)", [] {
        check(pet::kResultMs == 5000, "result 5000 ms");
        check(pet::kRefuseMs == 2000, "refusal 2000 ms");
    });

    runCase("pet: no pet at the start; set does nothing without a pet", [] {
        pet::Pet p;
        check(!p.hasPet(), "no pet");
        check(!p.ended(), "not ended");
        check(p.stage() == pet::Stage::Egg && p.state() == pet::State::Egg, "egg values");
        p.set(pet::Stage::Adult, pet::State::Sick);
        check(!p.hasPet(), "set without a pet creates no pet");
        check(p.stage() == pet::Stage::Egg && p.state() == pet::State::Egg, "set without a pet changes nothing");
        check(pet::imageId(p) == visu::ImageId::CAT_EGG, "no pet: CAT_EGG");
    });

    runCase("pet: start gives an egg; reset removes the pet", [] {
        pet::Pet p;
        p.start(pet::Species::Dog);
        check(p.hasPet(), "has a pet");
        check(p.species() == pet::Species::Dog, "species Dog");
        check(p.stage() == pet::Stage::Egg, "stage Egg");
        check(p.state() == pet::State::Egg, "state Egg");
        check(!p.ended(), "not ended");
        check(pet::imageId(p) == visu::ImageId::DOG_EGG, "picture DOG_EGG");
        p.set(pet::Stage::Teen, pet::State::Hungry);
        p.start(pet::Species::Owl);
        check(p.species() == pet::Species::Owl && p.stage() == pet::Stage::Egg && p.state() == pet::State::Egg, "start again: a new egg");
        p.reset();
        check(!p.hasPet(), "reset: no pet");
        check(p.species() == pet::Species::Cat && p.stage() == pet::Stage::Egg && p.state() == pet::State::Egg, "reset: initial values");
    });

    runCase("pet: set changes stage and state, ended() follows the endings", [] {
        pet::Pet p;
        p.start(pet::Species::Cat);
        p.set(pet::Stage::Adult, pet::State::Tired);
        check(p.stage() == pet::Stage::Adult && p.state() == pet::State::Tired, "adult, tired");
        check(!p.ended(), "living is not ended");
        p.set(pet::Stage::Grand, pet::State::DeadGhost);
        check(p.ended(), "ghost is an ending");
        p.set(pet::Stage::Grand, pet::State::DeadAngel);
        check(p.ended(), "angel is an ending");
        p.set(pet::Stage::Egg, pet::State::EggHatch);
        check(!p.ended(), "hatching is not an ending");
        check(p.species() == pet::Species::Cat, "set keeps the species");
    });

    runCase("pet: translator for egg, hatch and the endings", [] {
        const pet::Species species[] = {pet::Species::Cat, pet::Species::Dog, pet::Species::Owl};
        for (int s = 0; s < 3; ++s) {
            const auto art = static_cast<visu::ImageSpecies>(s);
            pet::Pet p;
            p.start(species[s]);
            check(pet::imageId(p) == visu::eggImage(art), "egg");
            p.set(pet::Stage::Egg, pet::State::EggHatch);
            check(pet::imageId(p) == visu::eggHatchImage(art), "hatch");
            p.set(pet::Stage::Grand, pet::State::DeadAngel);
            check(pet::imageId(p) == visu::angelImage(art), "angel");
            p.set(pet::Stage::Teen, pet::State::DeadGhost);
            check(pet::imageId(p) == visu::ghostImage(art), "ghost without stage");
            p.set(pet::Stage::Child, pet::State::Hungry);
            check(pet::imageId(p) == visu::livingImage(art, visu::ImageStage::Child, visu::ImageState::Hungry), "child hungry");
            p.set(pet::Stage::Baby, pet::State::Egg);
            check(pet::imageId(p) == visu::eggImage(art), "state Egg shows the egg whatever the stage");
        }
    });

    runCase("pet: every living state and stage translates to the matching name", [] {
        using pet::State;
        const State states[] = {State::Normal, State::Tired, State::Hungry, State::Sick, State::Bored, State::Dirty,
                                State::Sleeping, State::Eating, State::Bath, State::Medicine, State::Refuse, State::Evolution,
                                State::Happy};
        const pet::Stage stages[] = {pet::Stage::Baby, pet::Stage::Child, pet::Stage::Teen, pet::Stage::Adult, pet::Stage::Grand};
        for (int sp = 0; sp < 3; ++sp) {
            pet::Pet p;
            p.start(static_cast<pet::Species>(sp));
            for (int st = 0; st < 5; ++st) {
                for (int se = 0; se < 13; ++se) {
                    p.set(stages[st], states[se]);
                    const std::string want = std::string(kSpeciesNames[sp]) + "_" + kStageNames[st] + "_" + kStateNames[se];
                    check(want == visu::imageName(pet::imageId(p)), "want " + want + ", got " + visu::imageName(pet::imageId(p)));
                }
            }
        }
    });
}

}  // namespace fwtest
