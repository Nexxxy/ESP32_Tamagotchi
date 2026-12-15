// Tests of the UI logic (src/core/ui): ring menu cursor and the PoC 1 screen machine (egg
// selection ring, room, game tick, reset with L+R only at the end of the pet).

#include <cstring>
#include <string>

#include "src/core/pet/pet.h"
#include "src/core/ui/machine.h"
#include "src/core/ui/ring_menu.h"
#include "src/visu/image_id.h"
#include "tools/fw/test_util.h"

namespace fwtest {

namespace {

using ui::Event;

bool is(const char* a, const char* b) { return std::strcmp(a, b) == 0; }

// Starts a machine at the room with the given egg selected (from the start state).
void pickEgg(ui::Machine& m, pet::Species species) {
    while (m.selectedEgg() != species) m.handle(Event::R);
    m.handle(Event::M);
}

}  // namespace

void uiCases() {
    runCase("ring menu: next and prev wrap around", [] {
        ui::RingMenu r(3);
        check(r.count() == 3, "3 entries");
        check(r.cursor() == 0, "starts at 0");
        r.next();
        check(r.cursor() == 1, "next -> 1");
        r.next();
        check(r.cursor() == 2, "next -> 2");
        r.next();
        check(r.cursor() == 0, "next after the last -> 0");
        r.prev();
        check(r.cursor() == 2, "prev before the first -> 2");
        r.prev();
        check(r.cursor() == 1, "prev -> 1");
    });

    runCase("ring menu: setCursor, single entry, empty count", [] {
        ui::RingMenu r(4);
        r.setCursor(3);
        check(r.cursor() == 3, "setCursor 3");
        r.setCursor(4);
        check(r.cursor() == 3, "out of range ignored");
        r.setCursor(0);
        check(r.cursor() == 0, "setCursor 0");
        ui::RingMenu one(1);
        one.next();
        check(one.cursor() == 0, "one entry: next stays");
        one.prev();
        check(one.cursor() == 0, "one entry: prev stays");
        ui::RingMenu zero(0);
        check(zero.count() == 1, "count 0 counts as 1");
        zero.next();
        check(zero.cursor() == 0, "cursor stays in range");
        ui::RingMenu defaulted;
        check(defaulted.count() == 1, "default has one entry");
    });

    runCase("ui: start is the egg selection on the cat, no pet", [] {
        pet::Pet p;
        p.start(pet::Species::Owl);  // must be removed by the machine
        ui::Machine m(p);
        check(m.screen() == ui::Screen::EggSelect, "EggSelect");
        check(m.selectedEgg() == pet::Species::Cat, "cat selected");
        check(is(m.screenName(), "EGG_CAT"), "EGG_CAT");
        check(!p.hasPet(), "no pet");
    });

    runCase("ui: egg ring with R and L in both directions, with wrap", [] {
        pet::Pet p;
        ui::Machine m(p);
        ui::Result r = m.handle(Event::R);
        check(r.selectionChanged && !r.screenChanged && !r.petChanged && r.any(), "R: only the selection changed");
        check(m.selectedEgg() == pet::Species::Dog && is(m.screenName(), "EGG_DOG"), "R: cat -> dog");
        m.handle(Event::R);
        check(m.selectedEgg() == pet::Species::Owl && is(m.screenName(), "EGG_OWL"), "R: dog -> owl");
        m.handle(Event::R);
        check(m.selectedEgg() == pet::Species::Cat && is(m.screenName(), "EGG_CAT"), "R: owl -> cat (wrap)");
        m.handle(Event::L);
        check(m.selectedEgg() == pet::Species::Owl && is(m.screenName(), "EGG_OWL"), "L: cat -> owl (wrap)");
        m.handle(Event::L);
        check(m.selectedEgg() == pet::Species::Dog && is(m.screenName(), "EGG_DOG"), "L: owl -> dog");
        m.handle(Event::L);
        check(m.selectedEgg() == pet::Species::Cat && is(m.screenName(), "EGG_CAT"), "L: dog -> cat");
        check(m.screen() == ui::Screen::EggSelect && !p.hasPet(), "still the selection, no pet");
    });

    runCase("ui: M picks the cat egg and shows the room with the egg", [] {
        pet::Pet p;
        ui::Machine m(p);
        const ui::Result r = m.handle(Event::M);
        check(r.screenChanged && r.petChanged && !r.selectionChanged, "M: screen and pet changed");
        check(m.screen() == ui::Screen::Room && is(m.screenName(), "ROOM"), "ROOM");
        check(p.hasPet() && p.species() == pet::Species::Cat, "cat pet");
        check(p.stage() == pet::Stage::Egg && p.state() == pet::State::Egg, "as an egg");
        check(pet::imageId(p) == visu::ImageId::CAT_EGG, "CAT_EGG");
    });

    runCase("ui: M picks the dog and the owl egg", [] {
        {
            pet::Pet p;
            ui::Machine m(p);
            m.handle(Event::R);
            m.handle(Event::M);
            check(m.screen() == ui::Screen::Room, "dog: room");
            check(p.species() == pet::Species::Dog && pet::imageId(p) == visu::ImageId::DOG_EGG, "DOG_EGG");
        }
        {
            pet::Pet p;
            ui::Machine m(p);
            m.handle(Event::L);  // cat -> owl
            m.handle(Event::M);
            check(m.screen() == ui::Screen::Room, "owl: room");
            check(p.species() == pet::Species::Owl && pet::imageId(p) == visu::ImageId::OWL_EGG, "OWL_EGG");
        }
    });

    runCase("ui: tick and L+R hold do nothing in the egg selection", [] {
        pet::Pet p;
        ui::Machine m(p);
        m.handle(Event::R);
        for (int i = 0; i < 10; ++i) {
            check(!m.handle(Event::Tick).any(), "Tick: no change");
        }
        check(!m.handle(Event::HoldLR).any(), "HoldLR: no change");
        check(m.screen() == ui::Screen::EggSelect, "still the selection");
        check(m.selectedEgg() == pet::Species::Dog, "cursor unchanged");
        check(!p.hasPet(), "no pet");
    });

    runCase("ui: L, M and R do nothing in the room", [] {
        pet::Pet p;
        ui::Machine m(p);
        pickEgg(m, pet::Species::Cat);
        for (int step = 0; step < 17; ++step) {  // whole script, every state
            const pet::Stage stage = p.stage();
            const pet::State state = p.state();
            check(!m.handle(Event::L).any(), "L: no change");
            check(!m.handle(Event::M).any(), "M: no change");
            check(!m.handle(Event::R).any(), "R: no change");
            check(m.screen() == ui::Screen::Room, "still the room");
            check(p.stage() == stage && p.state() == state, "pet unchanged");
            m.handle(Event::Tick);
        }
    });

    runCase("ui: full PoC 1 run with ticks, picture names at every step", [] {
        pet::Pet p;
        ui::Machine m(p);
        pickEgg(m, pet::Species::Cat);
        const char* const want[] = {"CAT_EGG",         "CAT_BABY_NORMAL",    "CAT_CHILD_NORMAL",   "CAT_TEEN_NORMAL",   "CAT_ADULT_NORMAL",
                                    "CAT_ADULT_TIRED", "CAT_ADULT_HUNGRY",   "CAT_ADULT_SICK",     "CAT_ADULT_BORED",   "CAT_ADULT_DIRTY",
                                    "CAT_ADULT_SLEEPING", "CAT_ADULT_EATING", "CAT_ADULT_BATH",    "CAT_ADULT_MEDICINE", "CAT_ADULT_REFUSE",
                                    "CAT_ADULT_EVOLUTION", "CAT_GRAND_NORMAL", "CAT_GHOST"};
        const size_t n = sizeof(want) / sizeof(want[0]);
        for (size_t i = 0; i < n; ++i) {
            if (i > 0) {
                const ui::Result r = m.handle(Event::Tick);
                check(r.petChanged && !r.screenChanged && !r.selectionChanged, "tick " + std::to_string(i) + ": only the pet changed");
            }
            check(is(visu::imageName(pet::imageId(p)), want[i]), std::string("step ") + std::to_string(i) + ": want " + want[i] + ", got " +
                                                                      visu::imageName(pet::imageId(p)));
            check(m.screen() == ui::Screen::Room, "stays in the room");
        }
        check(p.ended(), "ended");
        for (int i = 0; i < 5; ++i) {
            check(!m.handle(Event::Tick).any(), "no change after the end");
        }
        check(is(visu::imageName(pet::imageId(p)), "CAT_GHOST"), "still CAT_GHOST");
    });

    runCase("ui: L+R hold in the room is ignored while the pet is alive", [] {
        pet::Pet p;
        ui::Machine m(p);
        pickEgg(m, pet::Species::Dog);
        for (int i = 0; i < 17; ++i) {  // every position of the script before the end
            check(!m.handle(Event::HoldLR).any(), "HoldLR: no change at step " + std::to_string(i));
            check(m.screen() == ui::Screen::Room && p.hasPet(), "room, pet kept");
            m.handle(Event::Tick);
        }
        check(p.ended(), "now at the end");
    });

    runCase("ui: L+R hold at the end resets to the egg selection on the cat", [] {
        pet::Pet p;
        ui::Machine m(p);
        pickEgg(m, pet::Species::Owl);
        while (!p.ended()) m.handle(Event::Tick);
        const ui::Result r = m.handle(Event::HoldLR);
        check(r.screenChanged && r.petChanged && r.selectionChanged, "everything changed");
        check(m.screen() == ui::Screen::EggSelect, "EggSelect");
        check(m.selectedEgg() == pet::Species::Cat && is(m.screenName(), "EGG_CAT"), "cursor on the cat (not on the owl)");
        check(!p.hasPet(), "no pet");
        check(!m.handle(Event::HoldLR).any(), "HoldLR in the selection: nothing");
        check(!m.handle(Event::Tick).any(), "Tick in the selection: nothing");
        // and a new run is possible
        pickEgg(m, pet::Species::Dog);
        check(m.screen() == ui::Screen::Room && pet::imageId(p) == visu::ImageId::DOG_EGG, "new run: DOG_EGG");
        check(m.handle(Event::Tick).petChanged && pet::imageId(p) == visu::ImageId::DOG_BABY_NORMAL, "new run steps from the start");
    });

    runCase("ui: reset also works at the angel ending", [] {
        pet::Pet p;
        ui::Machine m(p);
        pickEgg(m, pet::Species::Cat);
        p.force(pet::Stage::Grand, pet::State::DeadAngel);
        check(!m.handle(Event::Tick).any(), "no tick effect at the angel");
        check(m.handle(Event::HoldLR).screenChanged, "hold resets");
        check(m.screen() == ui::Screen::EggSelect && !p.hasPet(), "selection, no pet");
    });
}

}  // namespace fwtest
