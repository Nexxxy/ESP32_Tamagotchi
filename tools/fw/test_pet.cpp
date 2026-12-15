// Tests of the picture ID (src/visu/image_id.h) and the pet model (src/core/pet): 189 IDs with
// unique names, composing and splitting are inverse, the PoC 1 script step by step with the
// picture names, end of the script, translator for all species and the angel ending.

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
                                   "SLEEPING", "EATING", "BATH", "MEDICINE", "REFUSE", "EVOLUTION"};

visu::ImageId idOf(unsigned n) { return static_cast<visu::ImageId>(n); }

// The PoC 1 script as picture names for a species prefix.
std::vector<std::string> scriptNames(const std::string& art) {
    std::vector<std::string> v;
    v.push_back(art + "_EGG");
    for (const char* stage : {"BABY", "CHILD", "TEEN"}) v.push_back(art + "_" + stage + "_NORMAL");
    for (const char* state : {"NORMAL", "TIRED", "HUNGRY", "SICK", "BORED", "DIRTY", "SLEEPING", "EATING", "BATH", "MEDICINE", "REFUSE", "EVOLUTION"})
        v.push_back(art + "_ADULT_" + state);
    v.push_back(art + "_GRAND_NORMAL");
    v.push_back(art + "_GHOST");
    return v;
}

}  // namespace

void petCases() {
    runCase("image id: 189 values, 63 per species", [] {
        check(visu::kImageCount == 189, "count is 189");
        check(static_cast<unsigned>(visu::ImageId::Count) == 189, "enum Count is 189");
        check(visu::kImagesPerSpecies == 63, "63 per species");
        check(visu::eggImage(visu::ImageSpecies::Cat) == visu::ImageId::CAT_EGG, "first is CAT_EGG");
        check(visu::angelImage(visu::ImageSpecies::Owl) == idOf(188), "last is OWL_ANGEL (188)");
        check(idOf(188) == visu::ImageId::OWL_ANGEL, "188 is OWL_ANGEL");
    });

    runCase("image id: names equal the enum names and are unique", [] {
        std::set<std::string> seen;
        unsigned mismatches = 0;
        for (unsigned n = 0; n < visu::kImageCount; ++n) {
            const char* name = visu::imageName(idOf(n));
            check(name != nullptr && name[0] != '\0', "name " + std::to_string(n) + " not empty");
            seen.insert(name);
            // expected name built independently from the axes
            const unsigned art = n / visu::kImagesPerSpecies;
            const unsigned off = n % visu::kImagesPerSpecies;
            std::string want = kSpeciesNames[art];
            if (off == 0) want += "_EGG";
            else if (off == 61) want += "_GHOST";
            else if (off == 62) want += "_ANGEL";
            else want += std::string("_") + kStageNames[(off - 1) / 12] + "_" + kStateNames[(off - 1) % 12];
            if (want != name) {
                ++mismatches;
                check(false, "name of " + std::to_string(n) + ": want " + want + ", got " + name);
            }
        }
        check(seen.size() == visu::kImageCount, "all 189 names unique");
        check(mismatches == 0, "all names follow <ART>_<STAGE>_<STATE>");
        check(std::strcmp(visu::imageName(visu::ImageId::CAT_EGG), "CAT_EGG") == 0, "CAT_EGG");
        check(std::strcmp(visu::imageName(visu::ImageId::CAT_BABY_NORMAL), "CAT_BABY_NORMAL") == 0, "CAT_BABY_NORMAL");
        check(std::strcmp(visu::imageName(visu::ImageId::DOG_ADULT_SICK), "DOG_ADULT_SICK") == 0, "DOG_ADULT_SICK");
        check(std::strcmp(visu::imageName(visu::ImageId::OWL_GHOST), "OWL_GHOST") == 0, "OWL_GHOST");
        check(std::strcmp(visu::imageName(visu::ImageId::OWL_ANGEL), "OWL_ANGEL") == 0, "OWL_ANGEL");
        check(std::strcmp(visu::imageName(visu::ImageId::Count), "?") == 0, "invalid ID: ?");
    });

    runCase("image id: composing and splitting are inverse for all IDs", [] {
        unsigned bad = 0;
        for (unsigned n = 0; n < visu::kImageCount; ++n) {
            const visu::ImageId id = idOf(n);
            const visu::ImageSpecies sp = visu::imageSpecies(id);
            visu::ImageId back;
            switch (visu::imageKind(id)) {
                case visu::ImageKind::Egg: back = visu::eggImage(sp); break;
                case visu::ImageKind::Ghost: back = visu::ghostImage(sp); break;
                case visu::ImageKind::Angel: back = visu::angelImage(sp); break;
                default: back = visu::livingImage(sp, visu::imageStage(id), visu::imageState(id)); break;
            }
            if (back != id) {
                ++bad;
                check(false, std::string("split/compose of ") + visu::imageName(id) + " gives " + visu::imageName(back));
            }
        }
        check(bad == 0, "ID -> axes -> ID is the identity");
    });

    runCase("image id: axes -> ID -> axes is the identity, kinds are counted right", [] {
        unsigned living = 0, eggs = 0, ghosts = 0, angels = 0;
        std::set<unsigned> ids;
        for (uint8_t sp = 0; sp < visu::kImageSpeciesCount; ++sp) {
            const auto species = static_cast<visu::ImageSpecies>(sp);
            check(visu::imageKind(visu::eggImage(species)) == visu::ImageKind::Egg, "egg kind");
            check(visu::imageKind(visu::ghostImage(species)) == visu::ImageKind::Ghost, "ghost kind");
            check(visu::imageKind(visu::angelImage(species)) == visu::ImageKind::Angel, "angel kind");
            check(visu::imageSpecies(visu::eggImage(species)) == species, "egg species");
            check(visu::imageSpecies(visu::ghostImage(species)) == species, "ghost species");
            check(visu::imageSpecies(visu::angelImage(species)) == species, "angel species");
            ids.insert(static_cast<unsigned>(visu::eggImage(species)));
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
        eggs = ghosts = angels = visu::kImageSpeciesCount;
        check(living == 180, "180 living pictures");
        check(living + eggs + ghosts + angels == visu::kImageCount, "kinds add up to 189");
        check(ids.size() == visu::kImageCount, "all composed IDs are different");
    });

    runCase("pet state names", [] {
        using pet::State;
        check(std::strcmp(pet::stateName(State::Egg), "PET_EGG") == 0, "PET_EGG");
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
    });

    runCase("pet: no pet at the start, step does nothing", [] {
        pet::Pet p;
        check(!p.hasPet(), "no pet");
        check(!p.ended(), "not ended");
        check(!p.step(), "step without a pet changes nothing");
        check(!p.hasPet(), "still no pet");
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
        p.reset();
        check(!p.hasPet(), "reset: no pet");
        check(!p.step(), "reset: step does nothing");
    });

    runCase("pet: PoC 1 script with picture names (cat), then nothing more", [] {
        pet::Pet p;
        p.start(pet::Species::Cat);
        const std::vector<std::string> want = scriptNames("CAT");
        check(want.size() == 18, "script has 18 entries");
        check(want.front() == "CAT_EGG" && want.back() == "CAT_GHOST", "script from egg to ghost");
        for (size_t i = 0; i < want.size(); ++i) {
            if (i > 0) check(p.step(), "step " + std::to_string(i) + " changes the pet");
            const std::string got = visu::imageName(pet::imageId(p));
            check(want[i] == got, "step " + std::to_string(i) + ": want " + want[i] + ", got " + got);
            check(p.ended() == (i + 1 == want.size()), "ended only at the last entry");
        }
        const pet::Stage stage = p.stage();
        check(p.state() == pet::State::DeadGhost, "ends as a ghost");
        for (int i = 0; i < 5; ++i) check(!p.step(), "no further step after the end");
        check(p.state() == pet::State::DeadGhost && p.stage() == stage, "state unchanged after the end");
        check(std::strcmp(visu::imageName(pet::imageId(p)), "CAT_GHOST") == 0, "still CAT_GHOST");
    });

    runCase("pet: script stages and states (model level)", [] {
        using pet::Stage;
        using pet::State;
        pet::Pet p;
        p.start(pet::Species::Cat);
        struct E {
            Stage stage;
            State state;
        };
        const E want[] = {{Stage::Egg, State::Egg},         {Stage::Baby, State::Normal},      {Stage::Child, State::Normal},
                          {Stage::Teen, State::Normal},     {Stage::Adult, State::Normal},     {Stage::Adult, State::Tired},
                          {Stage::Adult, State::Hungry},    {Stage::Adult, State::Sick},       {Stage::Adult, State::Bored},
                          {Stage::Adult, State::Dirty},     {Stage::Adult, State::Sleeping},   {Stage::Adult, State::Eating},
                          {Stage::Adult, State::Bath},      {Stage::Adult, State::Medicine},   {Stage::Adult, State::Refuse},
                          {Stage::Adult, State::Evolution}, {Stage::Grand, State::Normal},     {Stage::Grand, State::DeadGhost}};
        for (size_t i = 0; i < sizeof(want) / sizeof(want[0]); ++i) {
            if (i > 0) p.step();
            check(p.stage() == want[i].stage, "stage at step " + std::to_string(i));
            check(p.state() == want[i].state, std::string("state at step ") + std::to_string(i) + " (" + pet::stateName(p.state()) + ")");
        }
    });

    runCase("pet: script for dog and owl uses their picture names", [] {
        const pet::Species species[] = {pet::Species::Dog, pet::Species::Owl};
        const char* const art[] = {"DOG", "OWL"};
        for (int s = 0; s < 2; ++s) {
            pet::Pet p;
            p.start(species[s]);
            const std::vector<std::string> want = scriptNames(art[s]);
            for (size_t i = 0; i < want.size(); ++i) {
                if (i > 0) p.step();
                const std::string got = visu::imageName(pet::imageId(p));
                check(want[i] == got, std::string(art[s]) + " step " + std::to_string(i) + ": " + got);
            }
        }
    });

    runCase("pet: restart after reset starts the script from the beginning", [] {
        pet::Pet p;
        p.start(pet::Species::Owl);
        for (int i = 0; i < 6; ++i) p.step();
        check(p.state() == pet::State::Hungry, "mid script: hungry");
        p.reset();
        p.start(pet::Species::Cat);
        check(pet::imageId(p) == visu::ImageId::CAT_EGG, "new egg");
        check(p.step() && pet::imageId(p) == visu::ImageId::CAT_BABY_NORMAL, "first step: baby");
    });

    runCase("pet: translator for egg, endings and force (angel)", [] {
        pet::Pet none;
        check(pet::imageId(none) == visu::ImageId::CAT_EGG, "no pet: CAT_EGG");
        const pet::Species species[] = {pet::Species::Cat, pet::Species::Dog, pet::Species::Owl};
        for (int s = 0; s < 3; ++s) {
            pet::Pet p;
            p.start(species[s]);
            check(pet::imageId(p) == visu::eggImage(static_cast<visu::ImageSpecies>(s)), "egg");
            p.force(pet::Stage::Grand, pet::State::DeadAngel);
            check(pet::imageId(p) == visu::angelImage(static_cast<visu::ImageSpecies>(s)), "angel");
            check(p.ended(), "angel is an ending");
            check(!p.step(), "no step after force");
            p.force(pet::Stage::Teen, pet::State::DeadGhost);
            check(pet::imageId(p) == visu::ghostImage(static_cast<visu::ImageSpecies>(s)), "ghost without stage");
            p.force(pet::Stage::Child, pet::State::Hungry);
            const auto art = static_cast<visu::ImageSpecies>(s);
            check(pet::imageId(p) == visu::livingImage(art, visu::ImageStage::Child, visu::ImageState::Hungry), "child hungry");
            check(!p.ended(), "living is not ended");
        }
        pet::Pet q;
        q.force(pet::Stage::Adult, pet::State::Sick);
        check(!q.hasPet(), "force without a pet does nothing");
    });

    runCase("pet: every living state and stage translates to the matching name", [] {
        using pet::State;
        const State states[] = {State::Normal, State::Tired, State::Hungry, State::Sick, State::Bored, State::Dirty,
                                State::Sleeping, State::Eating, State::Bath, State::Medicine, State::Refuse, State::Evolution};
        const pet::Stage stages[] = {pet::Stage::Baby, pet::Stage::Child, pet::Stage::Teen, pet::Stage::Adult, pet::Stage::Grand};
        for (int sp = 0; sp < 3; ++sp) {
            pet::Pet p;
            p.start(static_cast<pet::Species>(sp));
            for (int st = 0; st < 5; ++st) {
                for (int se = 0; se < 12; ++se) {
                    p.force(stages[st], states[se]);
                    const std::string want = std::string(kSpeciesNames[sp]) + "_" + kStageNames[st] + "_" + kStateNames[se];
                    check(want == visu::imageName(pet::imageId(p)), "want " + want + ", got " + visu::imageName(pet::imageId(p)));
                }
            }
        }
    });
}

}  // namespace fwtest
