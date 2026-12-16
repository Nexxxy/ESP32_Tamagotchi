// Tests of the picture ID (src/visu/image_id.h) and the pet model (src/core/pet): 203 IDs (192 pet
// pictures, 5 icons, 6 menu entries) with unique names, composing and splitting are inverse, the
// PoC 2 timeline (order and times of every change), advance() in one piece equals advance() in small
// pieces, end of the timeline, translator for all species and the angel ending.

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
                                   "SLEEPING", "EATING", "BATH", "MEDICINE", "REFUSE", "EVOLUTION"};
// The ID names after the three pet blocks, in enum order.
const char* const kOtherNames[] = {"ICON_STAT_HP", "ICON_STAT_SATIETY", "ICON_STAT_FITNESS", "ICON_STAT_FUN", "ICON_SICK",
                                   "MENU_PLAY",    "MENU_FEED",         "MENU_CLEAN",        "MENU_BATH",    "MENU_MEDICINE", "MENU_BACK"};

visu::ImageId idOf(unsigned n) { return static_cast<visu::ImageId>(n); }

// The PoC 2 timeline as picture names for a species prefix: egg, hatch, baby .. grand, ghost (19 entries).
std::vector<std::string> timelineNames(const std::string& art) {
    std::vector<std::string> v;
    v.push_back(art + "_EGG");
    v.push_back(art + "_EGG_HATCH");
    for (const char* stage : {"BABY", "CHILD", "TEEN"}) v.push_back(art + "_" + stage + "_NORMAL");
    for (const char* state : {"NORMAL", "TIRED", "HUNGRY", "SICK", "BORED", "DIRTY", "SLEEPING", "EATING", "BATH", "MEDICINE", "REFUSE", "EVOLUTION"})
        v.push_back(art + "_ADULT_" + state);
    v.push_back(art + "_GRAND_NORMAL");
    v.push_back(art + "_GHOST");
    return v;
}

// The time at which entry i of the timeline starts, derived from the constants of pet.h.
uint32_t entryStartMs(size_t i) {
    if (i == 0) return 0;
    if (i == 1) return pet::kEggMs;
    return pet::kEggMs + pet::kHatchMs + static_cast<uint32_t>(i - 2) * pet::kGrowMs;
}

constexpr size_t kTimelineEntries = 19;

// A pet advanced by total ms in pieces of chunk ms (the last piece is shorter); adds the changes to changes.
pet::Pet chunked(pet::Species species, uint32_t total, uint32_t chunk, unsigned& changes) {
    pet::Pet p;
    p.start(species);
    changes = 0;
    uint32_t left = total;
    while (left > 0) {
        const uint32_t step = left < chunk ? left : chunk;
        changes += p.advance(step);
        left -= step;
    }
    return p;
}

bool samePet(const pet::Pet& a, const pet::Pet& b) {
    return a.stage() == b.stage() && a.state() == b.state() && a.msToNextChange() == b.msToNextChange() && a.ended() == b.ended();
}

}  // namespace

void petCases() {
    runCase("image id: 203 values, 64 per species, 192 pet pictures", [] {
        check(visu::kImageCount == 203, "count is 203");
        check(static_cast<unsigned>(visu::ImageId::Count) == 203, "enum Count is 203");
        check(visu::kImagesPerSpecies == 64, "64 per species");
        check(visu::kPetImageCount == 192, "192 pet pictures");
        check(visu::kMenuImageCount == 6, "6 menu entries");
        check(visu::eggImage(visu::ImageSpecies::Cat) == visu::ImageId::CAT_EGG, "first is CAT_EGG");
        check(visu::eggHatchImage(visu::ImageSpecies::Cat) == idOf(1), "CAT_EGG_HATCH is 1");
        check(visu::eggHatchImage(visu::ImageSpecies::Dog) == visu::ImageId::DOG_EGG_HATCH, "DOG_EGG_HATCH");
        check(visu::angelImage(visu::ImageSpecies::Owl) == idOf(191), "last pet picture is OWL_ANGEL (191)");
        check(idOf(191) == visu::ImageId::OWL_ANGEL, "191 is OWL_ANGEL");
        check(idOf(192) == visu::ImageId::ICON_STAT_HP, "192 is ICON_STAT_HP");
        check(idOf(202) == visu::ImageId::MENU_BACK, "202 is MENU_BACK (last)");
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
                else if (off == 62) want += "_GHOST";
                else if (off == 63) want += "_ANGEL";
                else want += std::string("_") + kStageNames[(off - 2) / 12] + "_" + kStateNames[(off - 2) % 12];
            } else {
                want = kOtherNames[n - visu::kPetImageCount];
            }
            if (want != name) {
                ++mismatches;
                check(false, "name of " + std::to_string(n) + ": want " + want + ", got " + name);
            }
        }
        check(seen.size() == visu::kImageCount, "all 203 names unique");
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
        check(living == 180, "180 living pictures");
        check(living + eggs + hatches + ghosts + angels == visu::kPetImageCount, "kinds add up to 192 pet pictures");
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
                                 ImageId::MENU_BACK};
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
    });

    runCase("pet: durations of the timeline constants", [] {
        check(pet::kEggMs == 5000, "egg 5000 ms");
        check(pet::kHatchMs == 2100, "hatching 2100 ms (3 phases x 700 ms)");
        check(pet::kGrowMs == 10000, "grow 10000 ms");
        check(pet::kGrowEntries == 16, "16 grow entries");
        check(pet::kTimeToEndMs == 167100, "ghost after 5000 + 2100 + 16 * 10000 = 167100 ms");
        check(entryStartMs(kTimelineEntries - 1) == pet::kTimeToEndMs, "the ghost entry starts at the end time");
        check(entryStartMs(2) == 7100 && entryStartMs(3) == 17100, "baby at 7100, child at 17100");
    });

    runCase("pet: no pet at the start, advance does nothing", [] {
        pet::Pet p;
        check(!p.hasPet(), "no pet");
        check(!p.ended(), "not ended");
        check(p.advance(1000) == 0, "advance without a pet changes nothing");
        check(p.advance(0) == 0, "advance(0) without a pet");
        check(p.msToNextChange() == pet::Pet::kNever, "no next change without a pet");
        check(pet::Pet::kNever == UINT32_MAX, "kNever is UINT32_MAX");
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
        check(p.msToNextChange() == pet::kEggMs, "5000 ms to the hatching");
        check(pet::imageId(p) == visu::ImageId::DOG_EGG, "picture DOG_EGG");
        p.reset();
        check(!p.hasPet(), "reset: no pet");
        check(p.advance(100000) == 0, "reset: advance does nothing");
        check(p.msToNextChange() == pet::Pet::kNever, "reset: no next change");
    });

    runCase("pet: advance(0) changes nothing", [] {
        pet::Pet p;
        p.start(pet::Species::Cat);
        check(p.advance(0) == 0, "no change at the start");
        check(p.state() == pet::State::Egg && p.msToNextChange() == pet::kEggMs, "unchanged at the start");
        p.advance(1234);
        const uint32_t rest = p.msToNextChange();
        check(rest == pet::kEggMs - 1234, "rest of the egg time");
        check(p.advance(0) == 0 && p.msToNextChange() == rest, "advance(0) in the middle of an entry");
        p.advance(pet::kTimeToEndMs);
        check(p.advance(0) == 0 && p.state() == pet::State::DeadGhost, "advance(0) at the end");
    });

    runCase("pet: timeline order and times (cat): every change at its exact time", [] {
        const std::vector<std::string> want = timelineNames("CAT");
        check(want.size() == kTimelineEntries, "timeline has 19 entries");
        check(want[1] == "CAT_EGG_HATCH" && want.front() == "CAT_EGG" && want.back() == "CAT_GHOST", "from egg through hatch to ghost");
        for (size_t i = 0; i < want.size(); ++i) {
            const uint32_t t = entryStartMs(i);
            pet::Pet at;
            at.start(pet::Species::Cat);
            at.advance(t);
            const std::string got = visu::imageName(pet::imageId(at));
            check(want[i] == got, "at " + std::to_string(t) + " ms: want " + want[i] + ", got " + got);
            check(at.ended() == (i + 1 == want.size()), "ended only at the last entry");
            if (i > 0) {
                pet::Pet before;
                before.start(pet::Species::Cat);
                before.advance(t - 1);
                const std::string gotBefore = visu::imageName(pet::imageId(before));
                check(want[i - 1] == gotBefore, "at " + std::to_string(t - 1) + " ms: still " + want[i - 1] + ", got " + gotBefore);
                check(before.msToNextChange() == 1, "1 ms before the change");
            }
        }
    });

    runCase("pet: walking with msToNextChange visits all entries in order, one change each", [] {
        const std::vector<std::string> want = timelineNames("DOG");
        pet::Pet p;
        p.start(pet::Species::Dog);
        uint32_t time = 0;
        for (size_t i = 0; i < want.size(); ++i) {
            if (i > 0) {
                const uint32_t wait = p.msToNextChange();
                check(wait != pet::Pet::kNever && wait > 0, "a time to the next change at entry " + std::to_string(i - 1));
                check(p.advance(wait - 1) == 0, "just before: no change at entry " + std::to_string(i - 1));
                check(p.advance(1) == 1, "the last ms: exactly one change into entry " + std::to_string(i));
                time += wait;
            }
            check(time == entryStartMs(i), "entry " + std::to_string(i) + " starts at " + std::to_string(entryStartMs(i)));
            check(want[i] == visu::imageName(pet::imageId(p)), "entry " + std::to_string(i) + ": " + want[i]);
        }
        check(time == pet::kTimeToEndMs, "the walk took kTimeToEndMs");
        check(p.ended(), "ended at the last entry");
    });

    runCase("pet: model level stages and states of the timeline", [] {
        using pet::Stage;
        using pet::State;
        pet::Pet p;
        p.start(pet::Species::Cat);
        struct E {
            Stage stage;
            State state;
        };
        const E want[] = {{Stage::Egg, State::Egg},         {Stage::Egg, State::EggHatch},     {Stage::Baby, State::Normal},
                          {Stage::Child, State::Normal},    {Stage::Teen, State::Normal},      {Stage::Adult, State::Normal},
                          {Stage::Adult, State::Tired},     {Stage::Adult, State::Hungry},     {Stage::Adult, State::Sick},
                          {Stage::Adult, State::Bored},     {Stage::Adult, State::Dirty},      {Stage::Adult, State::Sleeping},
                          {Stage::Adult, State::Eating},    {Stage::Adult, State::Bath},       {Stage::Adult, State::Medicine},
                          {Stage::Adult, State::Refuse},    {Stage::Adult, State::Evolution},  {Stage::Grand, State::Normal},
                          {Stage::Grand, State::DeadGhost}};
        for (size_t i = 0; i < sizeof(want) / sizeof(want[0]); ++i) {
            if (i > 0) p.advance(p.msToNextChange());
            check(p.stage() == want[i].stage, "stage at entry " + std::to_string(i));
            check(p.state() == want[i].state, std::string("state at entry ") + std::to_string(i) + " (" + pet::stateName(p.state()) + ")");
        }
    });

    runCase("pet: timeline for dog and owl uses their picture names", [] {
        const pet::Species species[] = {pet::Species::Dog, pet::Species::Owl};
        const char* const art[] = {"DOG", "OWL"};
        for (int s = 0; s < 2; ++s) {
            const std::vector<std::string> want = timelineNames(art[s]);
            for (size_t i = 0; i < want.size(); ++i) {
                pet::Pet p;
                p.start(species[s]);
                p.advance(entryStartMs(i));
                const std::string got = visu::imageName(pet::imageId(p));
                check(want[i] == got, std::string(art[s]) + " entry " + std::to_string(i) + ": " + got);
            }
        }
    });

    runCase("pet: the end stays the end", [] {
        pet::Pet p;
        p.start(pet::Species::Cat);
        check(p.advance(pet::kTimeToEndMs) == kTimelineEntries - 1, "18 changes up to the ghost");
        check(p.ended() && p.state() == pet::State::DeadGhost, "ghost");
        check(p.msToNextChange() == pet::Pet::kNever, "no next change at the end");
        const pet::Stage stage = p.stage();
        for (uint32_t ms : {0u, 1u, 1000u, 10000u, 3600000u, UINT32_MAX}) {
            check(p.advance(ms) == 0, "no change after the end, advance " + std::to_string(ms));
            check(p.state() == pet::State::DeadGhost && p.stage() == stage, "state unchanged after the end");
            check(p.msToNextChange() == pet::Pet::kNever, "still no next change");
        }
        check(std::strcmp(visu::imageName(pet::imageId(p)), "CAT_GHOST") == 0, "still CAT_GHOST");
        pet::Pet q;
        q.start(pet::Species::Owl);
        check(q.advance(UINT32_MAX) == kTimelineEntries - 1, "a huge advance goes to the end at once");
        check(q.state() == pet::State::DeadGhost, "huge advance: ghost");
        pet::Pet r;
        r.start(pet::Species::Owl);
        r.advance(4000);
        check(r.advance(UINT32_MAX) == kTimelineEntries - 1, "elapsed + huge advance does not wrap around");
        check(r.state() == pet::State::DeadGhost, "elapsed + huge advance: ghost");
    });

    runCase("pet: one advance(T) equals the same time in pieces of 1, 7 and 1000 ms", [] {
        // times: every boundary +-1, every entry middle, and a deterministic spread over the whole run and a bit beyond
        std::vector<uint32_t> times;
        for (size_t i = 0; i < kTimelineEntries; ++i) {
            const uint32_t t = entryStartMs(i);
            if (t > 0) times.push_back(t - 1);
            times.push_back(t);
            times.push_back(t + 1);
            times.push_back(t + 4999);
        }
        uint32_t x = 12345;
        for (int i = 0; i < 120; ++i) {
            x = x * 1664525u + 1013904223u;  // LCG
            times.push_back((x >> 8) % (pet::kTimeToEndMs + 30000));
        }
        times.push_back(0);
        times.push_back(pet::kTimeToEndMs + 100000);
        unsigned compared = 0;
        for (uint32_t total : times) {
            unsigned oneChanges = 0;
            pet::Pet one = chunked(pet::Species::Dog, total, total == 0 ? 1 : total, oneChanges);  // in one piece
            for (uint32_t chunk : {1u, 7u, 1000u}) {
                if (chunk == 1 && total > 70000) continue;  // 1 ms pieces only for the first part (run time)
                unsigned changes = 0;
                const pet::Pet many = chunked(pet::Species::Dog, total, chunk, changes);
                const bool same = samePet(one, many) && changes == oneChanges;
                if (!same) check(false, "T=" + std::to_string(total) + " in pieces of " + std::to_string(chunk) + " ms differs");
                ++compared;
            }
        }
        check(compared > 400, "many comparisons were made: " + std::to_string(compared));
        // the total change count of one piece equals the number of entries passed
        pet::Pet p;
        p.start(pet::Species::Cat);
        check(p.advance(95000) == 10, "95 s: 10 changes (hatch at 5 s, baby at 7.1 s, then 8 more up to 87.1 s)");
        unsigned c = 0;
        pet::Pet q = chunked(pet::Species::Cat, 95000, 1000, c);
        check(c == 10 && samePet(p, q), "95 s in one piece equals 95 x 1 s");
    });

    runCase("pet: restart after reset starts the timeline from the beginning", [] {
        pet::Pet p;
        p.start(pet::Species::Owl);
        p.advance(entryStartMs(7) + 123);
        check(p.state() == pet::State::Hungry, "mid timeline: hungry");
        p.reset();
        p.start(pet::Species::Cat);
        check(pet::imageId(p) == visu::ImageId::CAT_EGG, "new egg");
        check(p.msToNextChange() == pet::kEggMs, "the full egg time again");
        check(p.advance(pet::kEggMs) == 1 && pet::imageId(p) == visu::ImageId::CAT_EGG_HATCH, "first change: hatching");
        check(p.advance(pet::kHatchMs) == 1 && pet::imageId(p) == visu::ImageId::CAT_BABY_NORMAL, "second change: baby");
    });

    runCase("pet: translator for egg, hatch, endings and force (angel)", [] {
        pet::Pet none;
        check(pet::imageId(none) == visu::ImageId::CAT_EGG, "no pet: CAT_EGG");
        const pet::Species species[] = {pet::Species::Cat, pet::Species::Dog, pet::Species::Owl};
        for (int s = 0; s < 3; ++s) {
            pet::Pet p;
            p.start(species[s]);
            check(pet::imageId(p) == visu::eggImage(static_cast<visu::ImageSpecies>(s)), "egg");
            p.advance(pet::kEggMs);
            check(p.state() == pet::State::EggHatch && p.stage() == pet::Stage::Egg, "hatching: state EggHatch, stage Egg");
            check(pet::imageId(p) == visu::eggHatchImage(static_cast<visu::ImageSpecies>(s)), "hatch");
            check(!p.ended(), "hatching is not an ending");
            p.force(pet::Stage::Grand, pet::State::DeadAngel);
            check(pet::imageId(p) == visu::angelImage(static_cast<visu::ImageSpecies>(s)), "angel");
            check(p.ended(), "angel is an ending");
            check(p.advance(100000) == 0, "no advance after force");
            check(p.msToNextChange() == pet::Pet::kNever, "no next change after force");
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
