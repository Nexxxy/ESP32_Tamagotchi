// Tests of the UI logic (src/core/ui): ring menu cursor and the PoC 4 screen machine (egg selection
// ring, room with the lamp on R, status view, action menu ring, result picture, display off and wake,
// reset with L+R only at the end of the pet, a life started from outside), checked against the state
// machine diagram tools/html-helper/poc4_state_machine.md: one
// hand-written expectation matrix over screen x event x pet situation, plus the details per screen,
// and the mapping of a refusal to its symbol (ui/refusal.h).

#include <cstring>
#include <string>
#include <vector>

#include "src/core/console/console.h"
#include "src/core/game/game.h"
#include "src/core/pet/pet.h"
#include "src/core/ui/machine.h"
#include "src/core/ui/refusal.h"
#include "src/core/ui/ring_menu.h"
#include "src/visu/symbol.h"
#include "src/visu/image_id.h"
#include "tools/fw/test_util.h"

namespace fwtest {

namespace {

using ui::Event;
using ui::Screen;

bool is(const char* a, const char* b) { return std::strcmp(a, b) == 0; }

// Pet and machine together (the pet must outlive the machine: declared first).
struct Rig {
    pet::Pet p;
    ui::Machine m{p};
};

// Picks an egg from the start state (the machine is on the egg selection): the pet starts, room.
void pickEgg(ui::Machine& m, pet::Species species) {
    while (m.selectedEgg() != species) m.handle(Event::R);
    m.handle(Event::M);
}

// A stage and state to set on the pet.
struct LookRow {
    pet::Stage stage;
    pet::State state;
};

// The pet situations of the matrix.
enum class Sit { None, Alive, Ended };

// Brings a fresh rig to the screen with the pet situation (the screens are reached the normal way).
void enter(Rig& r, Screen screen, Sit sit) {
    if (screen == Screen::EggSelect) return;  // only with Sit::None
    if (sit != Sit::None || screen != Screen::DisplayOff) pickEgg(r.m, pet::Species::Cat);
    if (screen == Screen::Status) r.m.handle(Event::L);
    if (screen == Screen::ActionMenu) r.m.handle(Event::M);
    if (screen == Screen::Result) r.m.handle(Event::ResultShown);
    if (screen == Screen::DisplayOff) r.m.handle(Event::IdleTimeout);
    if (sit == Sit::Ended) r.p.set(pet::Stage::Grand, pet::State::DeadGhost);  // the pet reaches its end while the screen stays
}

constexpr int kEvents = 9;  // L, M, R, HoldLR, IdleTimeout, Wake, LifeStarted, ResultShown, ResultDone
const char* const kScreenNames[] = {"EggSelect", "Room", "Status", "ActionMenu", "Result", "DisplayOff"};
const char* const kEventNames[] = {"L", "M", "R", "HoldLR", "IdleTimeout", "Wake", "LifeStarted", "ResultShown", "ResultDone"};
const char* const kSitNames[] = {"no pet", "pet alive", "pet ended"};

// Expectation matrix from the diagram: the target screen of (screen, event, situation) as an index
// into Screen, or -1 for "no effect". Written by hand, independent of the table in machine.cpp.
// Columns: L, M, R, HoldLR, IdleTimeout, Wake, LifeStarted, ResultShown, ResultDone.
constexpr int kNo = -1;
constexpr int kEgg = 0, kRoom = 1, kStatus = 2, kMenu = 3, kResult = 4, kOff = 5;
struct MatrixRow {
    Screen screen;
    Sit sit;
    int target[kEvents];
};
const MatrixRow kMatrix[] = {
    // ring L/R stays, M starts the pet; a life: room
    {Screen::EggSelect, Sit::None, {kEgg, kRoom, kEgg, kNo, kOff, kNo, kRoom, kNo, kNo}},
    // L status, M menu, R toggles the lamp (stays in the room); a life: pet anew; a result picture: Result
    {Screen::Room, Sit::Alive, {kStatus, kMenu, kRoom, kNo, kOff, kNo, kRoom, kResult, kNo}},
    // at the end only the reset (or a new life)
    {Screen::Room, Sit::Ended, {kNo, kNo, kNo, kEgg, kOff, kNo, kRoom, kResult, kNo}},
    {Screen::Status, Sit::Alive, {kRoom, kRoom, kRoom, kNo, kOff, kNo, kRoom, kNo, kNo}},      // every press goes back
    {Screen::Status, Sit::Ended, {kRoom, kRoom, kRoom, kNo, kOff, kNo, kRoom, kNo, kNo}},      // (the pet may have ended meanwhile)
    {Screen::ActionMenu, Sit::Alive, {kMenu, kRoom, kMenu, kNo, kOff, kNo, kRoom, kNo, kNo}},  // ring L/R stays, M leaves
    {Screen::ActionMenu, Sit::Ended, {kMenu, kRoom, kMenu, kNo, kOff, kNo, kRoom, kNo, kNo}},
    // the buttons and L+R do nothing; the end of the picture goes back; a life: room
    {Screen::Result, Sit::Alive, {kNo, kNo, kNo, kNo, kOff, kNo, kRoom, kNo, kRoom}},
    {Screen::Result, Sit::Ended, {kNo, kNo, kNo, kNo, kOff, kNo, kRoom, kNo, kRoom}},
    // a press or Wake: egg selection; a life: stays off
    {Screen::DisplayOff, Sit::None, {kEgg, kEgg, kEgg, kNo, kNo, kEgg, kOff, kNo, kNo}},
    {Screen::DisplayOff, Sit::Alive, {kRoom, kRoom, kRoom, kNo, kNo, kRoom, kOff, kNo, kNo}},  // a press or Wake: room
    {Screen::DisplayOff, Sit::Ended, {kRoom, kRoom, kRoom, kNo, kNo, kRoom, kOff, kNo, kNo}},
};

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

    runCase("ui matrix: every screen x event x pet situation of the diagram", [] {
        unsigned cells = 0;
        for (const MatrixRow& row : kMatrix) {
            for (int e = 0; e < kEvents; ++e) {
                Rig r;
                enter(r, row.screen, row.sit);
                const std::string where = std::string(kScreenNames[static_cast<int>(row.screen)]) + " / " + kSitNames[static_cast<int>(row.sit)] +
                                          " / " + kEventNames[e];
                check(r.m.screen() == row.screen, "setup reached " + where);
                check(r.p.hasPet() == (row.sit != Sit::None) && r.p.ended() == (row.sit == Sit::Ended), "setup pet situation of " + where);
                const bool hadPet = r.p.hasPet();
                const pet::State state = r.p.state();
                const ui::Result res = r.m.handle(static_cast<Event>(e));
                const int want = row.target[e];
                if (want == kNo) {
                    check(!res.any(), "no effect expected: " + where);
                    check(r.m.screen() == row.screen, "screen unchanged: " + where);
                    check(r.p.hasPet() == hadPet && r.p.state() == state, "pet unchanged: " + where);
                } else {
                    check(res.any(), "an effect expected: " + where);
                    check(static_cast<int>(r.m.screen()) == want, "target of " + where + ": got " + kScreenNames[static_cast<int>(r.m.screen())]);
                    check(res.screenChanged == (static_cast<int>(row.screen) != want), "screenChanged of " + where);
                }
                ++cells;
            }
        }
        check(cells == 108, "12 rows x 9 events");
    });

    runCase("ui: start is the egg selection on the cat, no pet", [] {
        pet::Pet p;
        p.start(pet::Species::Owl);  // must be removed by the machine
        ui::Machine m(p);
        check(m.screen() == Screen::EggSelect, "EggSelect");
        check(m.selectedEgg() == pet::Species::Cat, "cat selected");
        check(is(m.screenName(), "EGG_CAT"), "EGG_CAT");
        check(!p.hasPet(), "no pet");
    });

    runCase("ui: egg ring with R and L in both directions, with wrap", [] {
        pet::Pet p;
        ui::Machine m(p);
        ui::Result r = m.handle(Event::R);
        check(r.selectionChanged && !r.screenChanged && !r.petChanged && !r.woke && !r.menuItemChosen && r.any(), "R: only the selection changed");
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
        check(m.screen() == Screen::EggSelect && !p.hasPet(), "still the selection, no pet");
    });

    runCase("ui: M picks the cat, dog and owl egg and shows the room with the egg", [] {
        {
            pet::Pet p;
            ui::Machine m(p);
            const ui::Result r = m.handle(Event::M);
            check(r.screenChanged && r.petChanged && !r.selectionChanged && !r.woke, "M: screen and pet changed");
            check(m.screen() == Screen::Room && is(m.screenName(), "ROOM"), "ROOM");
            check(p.hasPet() && p.species() == pet::Species::Cat, "cat pet");
            check(p.stage() == pet::Stage::Egg && p.state() == pet::State::Egg, "as an egg");
            check(pet::imageId(p) == visu::ImageId::CAT_EGG, "CAT_EGG");
        }
        {
            pet::Pet p;
            ui::Machine m(p);
            m.handle(Event::R);
            m.handle(Event::M);
            check(m.screen() == Screen::Room, "dog: room");
            check(p.species() == pet::Species::Dog && pet::imageId(p) == visu::ImageId::DOG_EGG, "DOG_EGG");
        }
        {
            pet::Pet p;
            ui::Machine m(p);
            m.handle(Event::L);  // cat -> owl
            m.handle(Event::M);
            check(m.screen() == Screen::Room, "owl: room");
            check(p.species() == pet::Species::Owl && pet::imageId(p) == visu::ImageId::OWL_EGG, "OWL_EGG");
        }
    });

    runCase("ui: room, L and M work for every living picture state, R toggles the lamp, L+R does nothing", [] {
        // egg, hatching egg and every living stage x state
        std::vector<LookRow> looks = {{pet::Stage::Egg, pet::State::Egg}, {pet::Stage::Egg, pet::State::EggHatch}};
        for (pet::Stage stage : {pet::Stage::Baby, pet::Stage::Child, pet::Stage::Teen, pet::Stage::Adult, pet::Stage::Grand}) {
            for (pet::State state : {pet::State::Normal, pet::State::Hungry, pet::State::Tired, pet::State::Sick, pet::State::Bored,
                                     pet::State::Dirty, pet::State::Sleeping, pet::State::Evolution}) {
                looks.push_back({stage, state});
            }
        }
        for (uint32_t i = 0; i < looks.size(); ++i) {
            Rig r;
            pickEgg(r.m, pet::Species::Dog);
            r.p.set(looks[i].stage, looks[i].state);
            check(!r.p.ended(), "entry " + std::to_string(i) + " is alive");
            const pet::Stage stage = r.p.stage();
            const pet::State state = r.p.state();
            const ui::Result lamp = r.m.handle(Event::R);
            check(lamp.lightToggle && !lamp.screenChanged && !lamp.selectionChanged && !lamp.petChanged && !lamp.woke && !lamp.menuItemChosen &&
                      r.m.screen() == Screen::Room,
                  "R: only the lamp toggle at entry " + std::to_string(i));
            check(!r.m.handle(Event::HoldLR).any() && r.p.hasPet(), "L+R: nothing while alive at entry " + std::to_string(i));
            ui::Result res = r.m.handle(Event::L);
            check(res.screenChanged && r.m.screen() == Screen::Status && is(r.m.screenName(), "STATUS"), "L: status at entry " + std::to_string(i));
            r.m.handle(Event::R);  // back
            check(r.m.screen() == Screen::Room, "back in the room");
            res = r.m.handle(Event::M);
            check(res.screenChanged && r.m.screen() == Screen::ActionMenu && is(r.m.screenName(), "MENU_PLAY"),
                  "M: action menu on Play at entry " + std::to_string(i));
            r.m.handle(Event::M);  // leave
            check(r.p.stage() == stage && r.p.state() == state, "pet unchanged by the UI at entry " + std::to_string(i));
        }
    });

    runCase("ui: at the end of the pet L and M do nothing in the room, only L+R resets", [] {
        const pet::State ends[] = {pet::State::DeadGhost, pet::State::DeadAngel};
        for (pet::State end : ends) {
            Rig r;
            pickEgg(r.m, pet::Species::Owl);
            r.p.set(pet::Stage::Grand, end);
            check(!r.m.handle(Event::L).any(), "L: nothing at the end");
            check(!r.m.handle(Event::M).any(), "M: nothing at the end");
            check(!r.m.handle(Event::R).any(), "R: nothing at the end");
            check(r.m.screen() == Screen::Room && r.p.ended(), "still the room with the ending");
            const ui::Result res = r.m.handle(Event::HoldLR);
            check(res.screenChanged && res.petChanged && res.selectionChanged, "hold resets: everything changed");
            check(r.m.screen() == Screen::EggSelect && !r.p.hasPet(), "selection, no pet");
            check(r.m.selectedEgg() == pet::Species::Cat && is(r.m.screenName(), "EGG_CAT"), "cursor on the cat (not on the owl)");
        }
    });

    runCase("ui: reset is followed by a new run from the egg", [] {
        Rig r;
        pickEgg(r.m, pet::Species::Owl);
        r.p.set(pet::Stage::Grand, pet::State::DeadAngel);
        check(r.p.ended(), "angel at the end");
        r.m.handle(Event::HoldLR);
        check(!r.m.handle(Event::HoldLR).any(), "HoldLR in the selection: nothing");
        pickEgg(r.m, pet::Species::Dog);
        check(r.m.screen() == Screen::Room && pet::imageId(r.p) == visu::ImageId::DOG_EGG, "new run: DOG_EGG");
        check(r.p.stage() == pet::Stage::Egg && r.p.state() == pet::State::Egg && !r.p.ended(), "a fresh egg");
    });

    runCase("ui: status view: every press goes back to the room, nothing else changes", [] {
        const Event presses[] = {Event::L, Event::M, Event::R};
        for (Event press : presses) {
            Rig r;
            pickEgg(r.m, pet::Species::Cat);
            r.m.handle(Event::L);
            check(r.m.screen() == Screen::Status, "in the status view");
            const ui::Result res = r.m.handle(press);
            check(res.screenChanged && !res.selectionChanged && !res.petChanged && !res.woke && !res.menuItemChosen, "only the screen changed");
            check(r.m.screen() == Screen::Room && r.p.hasPet(), "back in the room, pet kept");
        }
    });

    runCase("ui: the pet runs on while the status view and the menu are open", [] {
        Rig r;
        pickEgg(r.m, pet::Species::Cat);
        r.m.handle(Event::L);  // status
        r.p.set(pet::Stage::Egg, pet::State::EggHatch);
        check(r.m.screen() == Screen::Status && r.p.state() == pet::State::EggHatch, "status stays open while the pet hatches");
        r.m.handle(Event::M);  // room
        r.m.handle(Event::M);  // menu
        r.p.set(pet::Stage::Grand, pet::State::DeadGhost);
        check(r.m.screen() == Screen::ActionMenu && r.p.ended(), "menu stays open while the pet reaches its end");
        r.m.handle(Event::M);  // leave via Play
        check(r.m.screen() == Screen::Room, "room");
        check(!r.m.handle(Event::L).any() && !r.m.handle(Event::M).any(), "ended now: L and M do nothing");
    });

    runCase("ui: action menu opens on Play and goes round in both directions", [] {
        Rig r;
        pickEgg(r.m, pet::Species::Cat);
        r.m.handle(Event::M);
        check(r.m.screen() == Screen::ActionMenu && r.m.menuItem() == ui::MenuItem::Play && is(r.m.screenName(), "MENU_PLAY"), "opens on Play");
        const char* const names[] = {"MENU_PLAY", "MENU_FEED", "MENU_CLEAN", "MENU_BATH", "MENU_MEDICINE", "MENU_BACK"};
        const ui::MenuItem items[] = {ui::MenuItem::Play,     ui::MenuItem::Feed,     ui::MenuItem::Clean,
                                      ui::MenuItem::Bath,     ui::MenuItem::Medicine, ui::MenuItem::Back};
        for (int i = 1; i <= 6; ++i) {  // R: through all six, the sixth step wraps to Play
            const ui::Result res = r.m.handle(Event::R);
            check(res.selectionChanged && !res.screenChanged && !res.petChanged && res.any(), "R: only the selection changed");
            check(is(r.m.screenName(), names[i % 6]) && r.m.menuItem() == items[i % 6],
                  std::string("R step ") + std::to_string(i) + ": " + names[i % 6]);
        }
        for (int i = 1; i <= 6; ++i) {  // L: backwards, the first step wraps from Play to Back
            r.m.handle(Event::L);
            const int idx = (6 - i) % 6;
            check(is(r.m.screenName(), names[idx]) && r.m.menuItem() == items[idx], std::string("L step ") + std::to_string(i) + ": " + names[idx]);
        }
        check(r.m.screen() == Screen::ActionMenu, "still in the menu");
    });

    runCase("ui: M on a menu entry reports it and returns to the room; Back reports nothing", [] {
        const ui::MenuItem items[] = {ui::MenuItem::Play, ui::MenuItem::Feed, ui::MenuItem::Clean, ui::MenuItem::Bath, ui::MenuItem::Medicine};
        for (int i = 0; i < 5; ++i) {
            Rig r;
            pickEgg(r.m, pet::Species::Cat);
            r.m.handle(Event::M);
            for (int k = 0; k < i; ++k) r.m.handle(Event::R);
            const ui::Result res = r.m.handle(Event::M);
            check(res.menuItemChosen && res.chosenItem == items[i], "entry " + std::to_string(i) + " reported");
            check(res.screenChanged && !res.selectionChanged && !res.petChanged && !res.woke, "only the screen and the choice");
            check(r.m.screen() == Screen::Room && is(r.m.screenName(), "ROOM"), "back in the room");
            check(r.p.hasPet() && r.p.state() == pet::State::Egg, "no effect on the pet");
        }
        Rig r;
        pickEgg(r.m, pet::Species::Cat);
        r.m.handle(Event::M);
        r.m.handle(Event::L);  // Play -> Back
        check(r.m.menuItem() == ui::MenuItem::Back, "cursor on Back");
        const ui::Result res = r.m.handle(Event::M);
        check(!res.menuItemChosen && res.screenChanged && r.m.screen() == Screen::Room, "Back: room, no entry reported");
        r.m.handle(Event::M);  // open again: cursor is back on Play
        check(r.m.menuItem() == ui::MenuItem::Play && is(r.m.screenName(), "MENU_PLAY"), "reopened on Play");
        r.m.handle(Event::R);
        r.m.handle(Event::R);
        r.m.handle(Event::M);  // leave via Clean
        r.m.handle(Event::M);
        check(r.m.menuItem() == ui::MenuItem::Play, "reopened on Play after leaving from Clean");
    });

    runCase("ui: menuImage maps the entries to MENU_* in order", [] {
        check(ui::menuImage(ui::MenuItem::Play) == visu::ImageId::MENU_PLAY, "Play");
        check(ui::menuImage(ui::MenuItem::Feed) == visu::ImageId::MENU_FEED, "Feed");
        check(ui::menuImage(ui::MenuItem::Clean) == visu::ImageId::MENU_CLEAN, "Clean");
        check(ui::menuImage(ui::MenuItem::Bath) == visu::ImageId::MENU_BATH, "Bath");
        check(ui::menuImage(ui::MenuItem::Medicine) == visu::ImageId::MENU_MEDICINE, "Medicine");
        check(ui::menuImage(ui::MenuItem::Back) == visu::ImageId::MENU_BACK, "Back");
        for (uint8_t i = 0; i < ui::kMenuItemCount; ++i) {
            const visu::ImageId id = ui::menuImage(static_cast<ui::MenuItem>(i));
            check(visu::imageKind(id) == visu::ImageKind::Menu, "kind Menu for entry " + std::to_string(i));
            check(static_cast<unsigned>(id) == static_cast<unsigned>(visu::ImageId::MENU_PLAY) + i, "contiguous for entry " + std::to_string(i));
        }
        check(ui::kMenuItemCount == visu::kMenuImageCount, "as many entries as menu pictures");
    });

    runCase("ui: IdleTimeout leads to DISPLAY_OFF from every screen and menu position", [] {
        for (int egg = 0; egg < 3; ++egg) {  // egg selection on every egg
            Rig r;
            for (int k = 0; k < egg; ++k) r.m.handle(Event::R);
            const ui::Result res = r.m.handle(Event::IdleTimeout);
            check(res.screenChanged && !res.woke && r.m.screen() == Screen::DisplayOff && is(r.m.screenName(), "DISPLAY_OFF"),
                  "egg selection " + std::to_string(egg));
        }
        {
            Rig r;
            pickEgg(r.m, pet::Species::Cat);
            check(r.m.handle(Event::IdleTimeout).screenChanged && is(r.m.screenName(), "DISPLAY_OFF"), "room");
        }
        {
            Rig r;
            pickEgg(r.m, pet::Species::Cat);
            r.p.set(pet::Stage::Grand, pet::State::DeadGhost);
            check(r.m.handle(Event::IdleTimeout).screenChanged && is(r.m.screenName(), "DISPLAY_OFF"), "room at the end");
        }
        {
            Rig r;
            pickEgg(r.m, pet::Species::Cat);
            r.m.handle(Event::L);
            check(r.m.handle(Event::IdleTimeout).screenChanged && is(r.m.screenName(), "DISPLAY_OFF"), "status");
        }
        for (int pos = 0; pos < 6; ++pos) {  // action menu on every entry
            Rig r;
            pickEgg(r.m, pet::Species::Cat);
            r.m.handle(Event::M);
            for (int k = 0; k < pos; ++k) r.m.handle(Event::R);
            const ui::Result res = r.m.handle(Event::IdleTimeout);
            check(res.screenChanged && !res.menuItemChosen && is(r.m.screenName(), "DISPLAY_OFF"), "menu position " + std::to_string(pos));
        }
        Rig r;
        r.m.handle(Event::IdleTimeout);
        check(!r.m.handle(Event::IdleTimeout).any(), "a second IdleTimeout in DISPLAY_OFF does nothing");
        check(!r.m.handle(Event::HoldLR).any(), "HoldLR in DISPLAY_OFF does nothing");
    });

    runCase("ui: wake with a pet shows the room; the press does nothing else; the old screen is forgotten", [] {
        const Event wakes[] = {Event::L, Event::M, Event::R, Event::Wake};
        const char* const wakeNames[] = {"L", "M", "R", "Wake"};
        for (int w = 0; w < 4; ++w) {
            for (int from = 0; from < 3; ++from) {  // from the room, the status view and the menu (on Medicine)
                Rig r;
                pickEgg(r.m, pet::Species::Dog);
                if (from == 1) r.m.handle(Event::L);
                if (from == 2) {
                    r.m.handle(Event::M);
                    for (int k = 0; k < 4; ++k) r.m.handle(Event::R);
                }
                r.m.handle(Event::IdleTimeout);
                r.p.set(pet::Stage::Egg, pet::State::EggHatch);  // the pet changes while the display is off
                const ui::Result res = r.m.handle(wakes[w]);
                const std::string where = std::string("wake with ") + wakeNames[w] + " from screen " + std::to_string(from);
                check(res.woke && res.screenChanged && !res.selectionChanged && !res.petChanged && !res.menuItemChosen,
                      where + ": woke and screen only");
                check(r.m.screen() == Screen::Room && is(r.m.screenName(), "ROOM"), where + ": room");
                check(r.p.hasPet() && r.p.state() == pet::State::EggHatch, where + ": pet kept as it was");
                // the next M opens the menu on Play (the press that woke did not open it, an open menu is closed)
                r.m.handle(Event::M);
                check(r.m.screen() == Screen::ActionMenu && r.m.menuItem() == ui::MenuItem::Play, where + ": next M opens the menu on Play");
            }
        }
    });

    runCase("ui: wake without a pet shows the egg selection with the egg cursor kept; no egg is picked", [] {
        const Event wakes[] = {Event::L, Event::M, Event::R, Event::Wake};
        for (int w = 0; w < 4; ++w) {
            for (int egg = 0; egg < 3; ++egg) {
                Rig r;
                for (int k = 0; k < egg; ++k) r.m.handle(Event::R);
                const pet::Species chosen = r.m.selectedEgg();
                r.m.handle(Event::IdleTimeout);
                check(r.m.selectedEgg() == chosen, "cursor kept while the display is off");
                const ui::Result res = r.m.handle(wakes[w]);
                const std::string where = std::string("wake ") + kEventNames[static_cast<int>(wakes[w])] + " egg " + std::to_string(egg);
                check(res.woke && res.screenChanged && !res.selectionChanged && !res.petChanged, where + ": woke and screen only");
                check(r.m.screen() == Screen::EggSelect, where + ": egg selection");
                check(r.m.selectedEgg() == chosen, where + ": cursor kept");
                check(!r.p.hasPet(), where + ": the press did not pick the egg");
            }
        }
        Rig r;
        r.m.handle(Event::R);  // dog
        r.m.handle(Event::IdleTimeout);
        r.m.handle(Event::Wake);
        r.m.handle(Event::M);
        check(r.m.screen() == Screen::Room && r.p.species() == pet::Species::Dog, "after the wake M picks the dog egg");
    });

    runCase("ui: wake at the end of the pet shows the room; reset still works", [] {
        Rig r;
        pickEgg(r.m, pet::Species::Cat);
        r.m.handle(Event::IdleTimeout);
        r.p.set(pet::Stage::Grand, pet::State::DeadGhost);
        check(r.m.handle(Event::M).woke && r.m.screen() == Screen::Room, "wake: room with the ghost");
        check(!r.m.handle(Event::L).any() && !r.m.handle(Event::M).any(), "L and M do nothing at the end");
        check(r.m.handle(Event::HoldLR).screenChanged && r.m.screen() == Screen::EggSelect, "reset works after the wake");
    });

    runCase("ui: Wake and HoldLR do nothing outside their screens", [] {
        const Screen screens[] = {Screen::EggSelect, Screen::Room, Screen::Status, Screen::ActionMenu};
        for (Screen screen : screens) {
            Rig r;
            enter(r, screen, screen == Screen::EggSelect ? Sit::None : Sit::Alive);
            check(!r.m.handle(Event::Wake).any(), std::string("Wake in ") + kScreenNames[static_cast<int>(screen)] + " does nothing");
            check(!r.m.handle(Event::HoldLR).any(), std::string("HoldLR in ") + kScreenNames[static_cast<int>(screen)] + " does nothing while alive");
            check(r.m.screen() == screen, "screen unchanged");
        }
    });

    runCase("ui: the screen is not touched by changes of the pet", [] {
        Rig r;
        pickEgg(r.m, pet::Species::Cat);
        const LookRow looks[] = {{pet::Stage::Egg, pet::State::EggHatch}, {pet::Stage::Baby, pet::State::Normal}, {pet::Stage::Adult, pet::State::Sick},
                                 {pet::Stage::Grand, pet::State::Sleeping}, {pet::Stage::Grand, pet::State::DeadGhost}};
        const char* const want[] = {"CAT_EGG_HATCH", "CAT_BABY_NORMAL", "CAT_ADULT_SICK", "CAT_GRAND_SLEEPING", "CAT_GHOST"};
        for (size_t i = 0; i < sizeof(want) / sizeof(want[0]); ++i) {
            r.p.set(looks[i].stage, looks[i].state);
            check(is(visu::imageName(pet::imageId(r.p)), want[i]), std::string("look ") + std::to_string(i) + ": want " + want[i] + ", got " +
                                                                        visu::imageName(pet::imageId(r.p)));
            check(r.m.screen() == Screen::Room, "the screen is not touched by the pet");
        }
        check(r.p.ended(), "ended");
    });

    runCase("ui: LifeStarted in the egg selection starts the selected egg and shows the room", [] {
        for (int egg = 0; egg < 3; ++egg) {
            Rig r;
            for (int k = 0; k < egg; ++k) r.m.handle(Event::R);
            const pet::Species chosen = r.m.selectedEgg();
            const ui::Result res = r.m.handle(Event::LifeStarted);
            check(res.screenChanged && res.petChanged && !res.selectionChanged && !res.woke && !res.menuItemChosen && res.any(),
                  "screen and pet changed, nothing else (egg " + std::to_string(egg) + ")");
            check(r.m.screen() == Screen::Room && is(r.m.screenName(), "ROOM"), "room");
            check(r.p.hasPet() && r.p.species() == chosen && r.p.stage() == pet::Stage::Egg && r.p.state() == pet::State::Egg, "the selected egg");
            check(r.m.selectedEgg() == chosen, "the cursor is kept");
        }
    });

    runCase("ui: LifeStarted on the room, status and menu starts the pet anew with its species and shows the room", [] {
        const Screen screens[] = {Screen::Room, Screen::Status, Screen::ActionMenu};
        for (Screen screen : screens) {
            for (int sit = 0; sit < 2; ++sit) {  // a living pet and one at its end
                Rig r;
                pickEgg(r.m, pet::Species::Owl);
                r.p.set(pet::Stage::Adult, pet::State::Hungry);
                if (screen == Screen::Status) r.m.handle(Event::L);
                if (screen == Screen::ActionMenu) {
                    r.m.handle(Event::M);
                    r.m.handle(Event::R);  // cursor on Feed
                }
                if (sit == 1) r.p.set(pet::Stage::Grand, pet::State::DeadGhost);
                const std::string where = std::string("from ") + kScreenNames[static_cast<int>(screen)] + (sit ? " (ended)" : " (alive)");
                const ui::Result res = r.m.handle(Event::LifeStarted);
                check(res.petChanged && !res.selectionChanged && !res.woke && !res.menuItemChosen, where + ": only the pet (and the screen) changed");
                check(res.screenChanged == (screen != Screen::Room), where + ": screenChanged only when the screen was not the room");
                check(r.m.screen() == Screen::Room, where + ": room");
                check(r.p.hasPet() && r.p.species() == pet::Species::Owl, where + ": the same species");
                check(r.p.stage() == pet::Stage::Egg && r.p.state() == pet::State::Egg && !r.p.ended(), where + ": a new egg");
                r.m.handle(Event::M);  // the menu opens on Play again
                check(r.m.screen() == Screen::ActionMenu && r.m.menuItem() == ui::MenuItem::Play, where + ": the menu works and opens on Play");
            }
        }
    });

    runCase("ui: R in the room reports the lamp toggle (alive only) and stays in the room", [] {
        Rig r;
        pickEgg(r.m, pet::Species::Cat);
        const ui::Result res = r.m.handle(Event::R);
        check(res.lightToggle && res.any() && !res.screenChanged && !res.menuItemChosen, "R: lamp toggle reported");
        check(r.m.screen() == Screen::Room && is(r.m.screenName(), "ROOM"), "still the room");
        check(r.m.handle(Event::R).lightToggle, "every R reports it again");
        r.p.set(pet::Stage::Grand, pet::State::DeadAngel);
        const ui::Result ended = r.m.handle(Event::R);
        check(!ended.any() && !ended.lightToggle, "at the end of the pet R does nothing");
        // no other event reports the lamp
        for (Event e : {Event::L, Event::M, Event::HoldLR, Event::IdleTimeout, Event::Wake, Event::LifeStarted, Event::ResultShown,
                        Event::ResultDone}) {
            Rig q;
            pickEgg(q.m, pet::Species::Cat);
            check(!q.m.handle(e).lightToggle, "only R reports the lamp");
        }
    });

    runCase("ui: result screen: ResultShown from the room, ResultDone back, the buttons and L+R do nothing, idle and life work", [] {
        Rig r;
        pickEgg(r.m, pet::Species::Dog);
        r.m.handle(Event::M);                 // menu
        r.m.handle(Event::R);                 // Feed
        const ui::Result chosen = r.m.handle(Event::M);
        check(chosen.menuItemChosen && chosen.chosenItem == ui::MenuItem::Feed && r.m.screen() == Screen::Room, "Feed chosen, room");
        const ui::Result shown = r.m.handle(Event::ResultShown);
        check(shown.screenChanged && !shown.selectionChanged && !shown.petChanged && !shown.woke && !shown.menuItemChosen && !shown.lightToggle,
              "ResultShown: only the screen changed");
        check(r.m.screen() == Screen::Result && is(r.m.screenName(), "RESULT"), "RESULT");
        const pet::State state = r.p.state();
        for (Event e : {Event::L, Event::M, Event::R, Event::HoldLR, Event::Wake, Event::ResultShown}) {
            check(!r.m.handle(e).any() && r.m.screen() == Screen::Result, "no effect in RESULT");
        }
        check(r.p.hasPet() && r.p.state() == state, "pet untouched");
        const ui::Result done = r.m.handle(Event::ResultDone);
        check(done.screenChanged && !done.menuItemChosen && !done.lightToggle && r.m.screen() == Screen::Room, "ResultDone: room");
        check(!r.m.handle(Event::ResultDone).any(), "ResultDone in the room does nothing");
        // the buttons count again in the room
        check(r.m.handle(Event::L).screenChanged && r.m.screen() == Screen::Status, "L in the room again: status");
        r.m.handle(Event::L);
        // idle in RESULT: display off; wake: room (the result screen is not remembered)
        r.m.handle(Event::ResultShown);
        check(r.m.handle(Event::IdleTimeout).screenChanged && r.m.screen() == Screen::DisplayOff, "idle: display off");
        check(r.m.handle(Event::M).woke && r.m.screen() == Screen::Room, "a press wakes to the room");
        // a life from outside: pet anew, room
        r.m.handle(Event::ResultShown);
        const ui::Result life = r.m.handle(Event::LifeStarted);
        check(life.petChanged && life.screenChanged && r.m.screen() == Screen::Room && r.p.stage() == pet::Stage::Egg, "LifeStarted: new egg, room");
    });

    runCase("ui: refusal view: the reason and the symbol of every refusal", [] {
        using tama::console::Refusal;
        using visu::Symbol;
        struct Row {
            Refusal reason;
            bool picture;
            Symbol symbol;
        };
        const Row rows[] = {
            {Refusal::Full, true, Symbol::Full},           {Refusal::PlayHp, true, Symbol::Weak},
            {Refusal::PlayFitness, true, Symbol::Tired},   {Refusal::PlayHungry, true, Symbol::Hunger},
            {Refusal::BathClean, true, Symbol::Clean},     {Refusal::NoPoop, true, Symbol::NoPoo},
            {Refusal::MedicineActive, true, Symbol::Clock}, {Refusal::MedicineNotSick, true, Symbol::None},
            {Refusal::Egg, true, Symbol::Cross},
            {Refusal::NoMinute, true, Symbol::Cross},
            // not reachable with the three buttons: no picture, no symbol
            {Refusal::None, false, Symbol::None},          {Refusal::NoLife, false, Symbol::None},
            {Refusal::Dead, false, Symbol::None},          {Refusal::CakeNotPossible, false, Symbol::None},
            {Refusal::PoopIndex, false, Symbol::None},     {Refusal::LightAlreadyOff, false, Symbol::None},
            {Refusal::LightAlreadyOn, false, Symbol::None}, {Refusal::AlreadyInDaycare, false, Symbol::None},
            {Refusal::NotInDaycare, false, Symbol::None},  {Refusal::DaycareTooShort, false, Symbol::None},
        };
        for (const Row& row : rows) {
            const ui::RefusalView v = ui::refusalView(row.reason, -1);
            check(v.picture == row.picture && v.symbol == row.symbol, "refusal " + std::to_string(static_cast<int>(row.reason)));
        }
        // a refusal that left the pet asleep (stillAsleep) shows nothing: no picture, no symbol; one that woke it (stillAsleep false) as usual
        for (const Row& row : rows) {
            const ui::RefusalView v = ui::refusalView(row.reason, tama::game::kCauseHunger, true);
            check(!v.picture && v.symbol == Symbol::None, "stillAsleep: nothing for refusal " + std::to_string(static_cast<int>(row.reason)));
        }
        check(ui::refusalView(Refusal::NoPoop, -1, true).picture == false && ui::refusalView(Refusal::NoPoop, -1, false).picture,
              "clean without a heap: asleep = nothing, awake = head shake with the symbol");
        check(ui::refusalView(Refusal::Full, -1, false).symbol == Symbol::Full && ui::refusalView(Refusal::Full, -1).picture,
              "feed refused and woke (stillAsleep false): head shake with the symbol");
        check(!ui::refusalView(Refusal::MedicineDeficit, tama::game::kCauseDirt, true).picture, "medicine deficit, still asleep: nothing");
        // medicine blocked by a strong deficit: the symbol follows the cause
        check(ui::refusalView(Refusal::MedicineDeficit, tama::game::kCauseHunger).symbol == Symbol::Hunger, "medicine / hunger");
        check(ui::refusalView(Refusal::MedicineDeficit, tama::game::kCauseBored).symbol == Symbol::Boredom, "medicine / boredom");
        check(ui::refusalView(Refusal::MedicineDeficit, tama::game::kCauseDirt).symbol == Symbol::Dirt, "medicine / dirt");
        check(ui::refusalView(Refusal::MedicineDeficit, tama::game::kCauseDirt).picture, "medicine deficit has a picture");
        check(ui::refusalView(Refusal::MedicineDeficit, -1).picture && ui::refusalView(Refusal::MedicineDeficit, -1).symbol == Symbol::None,
              "medicine deficit without a known cause: head shake only");
    });

    runCase("ui: LifeStarted with the display off starts the pet, the display stays off", [] {
        {  // without a pet: the selected egg
            Rig r;
            r.m.handle(Event::R);  // dog
            r.m.handle(Event::IdleTimeout);
            const ui::Result res = r.m.handle(Event::LifeStarted);
            check(res.petChanged && !res.screenChanged && !res.woke && res.any(), "no pet: only the pet changed");
            check(r.m.screen() == Screen::DisplayOff && is(r.m.screenName(), "DISPLAY_OFF"), "display off");
            check(r.p.hasPet() && r.p.species() == pet::Species::Dog && r.p.state() == pet::State::Egg, "the selected egg (dog)");
            check(r.m.handle(Event::M).woke && r.m.screen() == Screen::Room, "a press wakes to the room (a pet exists now)");
        }
        {  // with a pet: the pet is started anew, its species kept
            Rig r;
            pickEgg(r.m, pet::Species::Owl);
            r.p.set(pet::Stage::Teen, pet::State::Sick);
            r.m.handle(Event::IdleTimeout);
            const ui::Result res = r.m.handle(Event::LifeStarted);
            check(res.petChanged && !res.screenChanged && !res.woke, "with a pet: only the pet changed");
            check(r.m.screen() == Screen::DisplayOff, "display off");
            check(r.p.species() == pet::Species::Owl && r.p.stage() == pet::Stage::Egg && r.p.state() == pet::State::Egg, "owl, new egg");
        }
    });
}

}  // namespace fwtest
