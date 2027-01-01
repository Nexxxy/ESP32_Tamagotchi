// Tests of the UI logic (src/core/ui): ring menu cursor and the screen machine (egg selection
// ring, hidden difficulty ring on the owl egg, room with the lamp on R, status view, action menu ring (six entries on Easy), food menu,
// day care question, day care scene with the lock code, result picture, display off and wake, the reset (L+R 6 s, then M 6 s), a life
// started from outside, the day care mode reported from outside), checked against the state machine diagram
// tools/html-helper/poc6_state_machine.md: one hand-written expectation matrix over screen x event x pet situation,
// plus the details per screen, and the mappings of a refusal (ui/refusal.h) and of a cause of death (ui/death_symbol.h) to their symbols.

#include <cstring>
#include <string>
#include <vector>

#include "src/core/console/console.h"
#include "src/core/game/game.h"
#include "src/core/pet/pet.h"
#include "src/core/ui/death_symbol.h"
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

// The pet situations of the matrix. Care: a living pet that is in day care (the machine has seen DaycareStarted).
enum class Sit { None, Alive, Ended, Care };

// Presses the action menu from the room down to the entry and M on it: opens the food menu (Feed) or the question (Daycare).
void openFromMenu(ui::Machine& m, ui::MenuItem item) {
    m.handle(Event::M);  // room -> action menu on Play
    while (m.menuItem() != item) m.handle(Event::R);
    m.handle(Event::M);
}

// A fresh rig with a cat that has been handed over: the day care scene.
void toDaycare(Rig& r) {
    pickEgg(r.m, pet::Species::Cat);
    r.m.handle(Event::DaycareStarted);
}

// The lock code of the scene.
const Event kLockCode[] = {Event::L, Event::R, Event::M};

// Brings a fresh rig to the screen with the pet situation (the screens are reached the normal way).
void enter(Rig& r, Screen screen, Sit sit) {
    if (screen == Screen::EggSelect) return;  // only with Sit::None
    if (sit != Sit::None || screen != Screen::DisplayOff) pickEgg(r.m, pet::Species::Cat);
    if (sit == Sit::Care || screen == Screen::Daycare) r.m.handle(Event::DaycareStarted);  // -> Daycare
    if (screen == Screen::Status) r.m.handle(Event::L);
    if (screen == Screen::ActionMenu) r.m.handle(Event::M);
    if (screen == Screen::FoodMenu) openFromMenu(r.m, ui::MenuItem::Feed);
    if (screen == Screen::Confirm) openFromMenu(r.m, ui::MenuItem::Daycare);
    if (screen == Screen::Result) r.m.handle(Event::ResultShown);
    if (screen == Screen::DisplayOff) r.m.handle(Event::IdleTimeout);
    if (screen == Screen::ResetConfirm) r.m.handle(Event::HoldLRLong);
    if (sit == Sit::Ended) r.p.set(pet::Stage::Grand, pet::State::DeadGhost);  // the pet reaches its end while the screen stays
}

constexpr int kEvents = 14;  // L, M, R, HoldLR, IdleTimeout, Wake, LifeStarted, ResultShown, ResultDone, DaycareStarted, DaycareEnded, HoldLRLong, HoldM, ResetTimeout
const char* const kScreenNames[] = {"EggSelect", "Room",   "Status",     "ActionMenu",     "FoodMenu",     "Confirm",
                                    "Daycare",   "Result", "DisplayOff", "DifficultyMenu", "ResetConfirm"};
const char* const kEventNames[] = {"L",           "M",           "R",          "HoldLR",         "IdleTimeout",   "Wake",       "LifeStarted",
                                   "ResultShown", "ResultDone", "DaycareStarted", "DaycareEnded", "HoldLRLong", "HoldM", "ResetTimeout"};
const char* const kSitNames[] = {"no pet", "pet alive", "pet ended", "pet in day care"};

// The reset: L+R for 6 s asks the question, M for 6 s resets (the app turns the holds into these two events).
void reset(Rig& r) {
    r.m.handle(Event::HoldLRLong);
    r.m.handle(Event::HoldM);
}

// Expectation matrix from the diagram: the target screen of (screen, event, situation) as an index
// into Screen, or -1 for "no effect". Written by hand, independent of the table in machine.cpp.
// Columns: L, M, R, HoldLR, IdleTimeout, Wake, LifeStarted, ResultShown, ResultDone, DaycareStarted, DaycareEnded, HoldLRLong, HoldM,
// ResetTimeout. The egg selection of the matrix is on the cat (the hold L+R opens the difficulty ring on the owl egg only, see its own case).
constexpr int kNo = -1;
constexpr int kEgg = 0, kRoom = 1, kStatus = 2, kMenu = 3, kFood = 4, kConfirm = 5, kCare = 6, kResult = 7, kOff = 8, kDiff = 9, kAsk = 10;
struct MatrixRow {
    Screen screen;
    Sit sit;
    int target[kEvents];
};
const MatrixRow kMatrix[] = {
    // ring L/R stays, M starts the pet; a life: room
    {Screen::EggSelect, Sit::None, {kEgg, kRoom, kEgg, kNo, kOff, kNo, kRoom, kNo, kNo, kNo, kNo, kNo, kNo, kNo}},
    // L status, M menu, R toggles the lamp (stays in the room); a life: pet anew; a result picture: Result; the pet goes into day care;
    // L+R for 6 s asks the reset question
    {Screen::Room, Sit::Alive, {kStatus, kMenu, kRoom, kNo, kOff, kNo, kRoom, kResult, kNo, kCare, kNo, kAsk, kNo, kNo}},
    // at the end the same question (the only way out besides a new life)
    {Screen::Room, Sit::Ended, {kNo, kNo, kNo, kNo, kOff, kNo, kRoom, kResult, kNo, kCare, kNo, kAsk, kNo, kNo}},
    {Screen::Status, Sit::Alive, {kRoom, kRoom, kRoom, kNo, kOff, kNo, kRoom, kNo, kNo, kCare, kNo, kNo, kNo, kNo}},      // every press goes back
    {Screen::Status, Sit::Ended, {kRoom, kRoom, kRoom, kNo, kOff, kNo, kRoom, kNo, kNo, kCare, kNo, kNo, kNo, kNo}},      // (the pet may have ended meanwhile)
    {Screen::ActionMenu, Sit::Alive, {kMenu, kRoom, kMenu, kNo, kOff, kNo, kRoom, kNo, kNo, kCare, kNo, kNo, kNo, kNo}},  // ring L/R stays, M (Play) leaves
    {Screen::ActionMenu, Sit::Ended, {kMenu, kRoom, kMenu, kNo, kOff, kNo, kRoom, kNo, kNo, kCare, kNo, kNo, kNo, kNo}},
    // food menu on Meal: ring L/R stays, M (Meal) feeds and leaves
    {Screen::FoodMenu, Sit::Alive, {kFood, kRoom, kFood, kNo, kOff, kNo, kRoom, kNo, kNo, kCare, kNo, kNo, kNo, kNo}},
    {Screen::FoodMenu, Sit::Ended, {kFood, kRoom, kFood, kNo, kOff, kNo, kRoom, kNo, kNo, kCare, kNo, kNo, kNo, kNo}},
    // day care question on No: ring L/R stays, M (No) goes back to the action menu
    {Screen::Confirm, Sit::Alive, {kConfirm, kMenu, kConfirm, kNo, kOff, kNo, kRoom, kNo, kNo, kCare, kNo, kNo, kNo, kNo}},
    {Screen::Confirm, Sit::Ended, {kConfirm, kMenu, kConfirm, kNo, kOff, kNo, kRoom, kNo, kNo, kCare, kNo, kNo, kNo, kNo}},
    // the buttons and L+R do nothing; the end of the picture goes back; a life: room; the day care mode switches
    {Screen::Result, Sit::Alive, {kNo, kNo, kNo, kNo, kOff, kNo, kRoom, kNo, kRoom, kCare, kRoom, kNo, kNo, kNo}},
    {Screen::Result, Sit::Ended, {kNo, kNo, kNo, kNo, kOff, kNo, kRoom, kNo, kRoom, kCare, kRoom, kNo, kNo, kNo}},
    // a press or Wake: egg selection; a life: stays off; the day care mode only sets the flag
    {Screen::DisplayOff, Sit::None, {kEgg, kEgg, kEgg, kNo, kNo, kEgg, kOff, kNo, kNo, kNo, kNo, kNo, kNo, kNo}},
    {Screen::DisplayOff, Sit::Alive, {kRoom, kRoom, kRoom, kNo, kNo, kRoom, kOff, kNo, kNo, kNo, kNo, kNo, kNo, kNo}},  // a press or Wake: room
    {Screen::DisplayOff, Sit::Ended, {kRoom, kRoom, kRoom, kNo, kNo, kRoom, kOff, kNo, kNo, kNo, kNo, kNo, kNo, kNo}},
    // in day care: the buttons count for the code (the scene stays), no reset, no ResultDone; the mode ends: room
    {Screen::Daycare, Sit::Care, {kCare, kCare, kCare, kNo, kOff, kNo, kRoom, kResult, kNo, kNo, kRoom, kNo, kNo, kNo}},
    // the buttons and L+R do nothing; the end of the picture goes back to the scene; the mode ends: room
    {Screen::Result, Sit::Care, {kNo, kNo, kNo, kNo, kOff, kNo, kRoom, kNo, kCare, kCare, kRoom, kNo, kNo, kNo}},
    // a press or Wake shows the scene; a life: stays off (not in day care any more)
    {Screen::DisplayOff, Sit::Care, {kCare, kCare, kCare, kNo, kNo, kCare, kOff, kNo, kNo, kNo, kNo, kNo, kNo, kNo}},
    // the reset question: every press, the timeout and a life lead back to the room; M held resets (egg selection); idle: display off;
    // the pet handed over from outside: the scene
    {Screen::ResetConfirm, Sit::Alive, {kRoom, kRoom, kRoom, kNo, kOff, kNo, kRoom, kNo, kNo, kCare, kNo, kNo, kEgg, kRoom}},
    {Screen::ResetConfirm, Sit::Ended, {kRoom, kRoom, kRoom, kNo, kOff, kNo, kRoom, kNo, kNo, kCare, kNo, kNo, kEgg, kRoom}},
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
        check(cells == 21 * 14, "21 rows x 14 events");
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

    runCase("ui: at the end of the pet L and M do nothing in the room, only the reset question works", [] {
        const pet::State ends[] = {pet::State::DeadGhost, pet::State::DeadAngel};
        for (pet::State end : ends) {
            Rig r;
            pickEgg(r.m, pet::Species::Owl);
            r.p.set(pet::Stage::Grand, end);
            check(!r.m.handle(Event::L).any(), "L: nothing at the end");
            check(!r.m.handle(Event::M).any(), "M: nothing at the end");
            check(!r.m.handle(Event::R).any(), "R: nothing at the end");
            check(!r.m.handle(Event::HoldLR).any(), "L+R 5 s: nothing in the room (no reset any more)");
            check(r.m.screen() == Screen::Room && r.p.ended(), "still the room with the ending");
            const ui::Result ask = r.m.handle(Event::HoldLRLong);
            check(ask.screenChanged && !ask.petChanged && r.m.screen() == Screen::ResetConfirm && r.p.ended(), "L+R 6 s: the question, pet kept");
            const ui::Result res = r.m.handle(Event::HoldM);
            check(res.screenChanged && res.petChanged && res.selectionChanged, "M held: everything changed");
            check(r.m.screen() == Screen::EggSelect && !r.p.hasPet(), "selection, no pet");
            check(r.m.selectedEgg() == pet::Species::Cat && is(r.m.screenName(), "EGG_CAT"), "cursor on the cat (not on the owl)");
        }
    });

    runCase("ui: reset is followed by a new run from the egg", [] {
        Rig r;
        pickEgg(r.m, pet::Species::Owl);
        r.p.set(pet::Stage::Grand, pet::State::DeadAngel);
        check(r.p.ended(), "angel at the end");
        reset(r);
        check(!r.m.handle(Event::HoldLR).any(), "HoldLR on the cat egg: nothing");
        check(!r.m.handle(Event::HoldM).any() && !r.m.handle(Event::HoldLRLong).any(), "the reset events do nothing in the selection");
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
        const char* const names[] = {"MENU_PLAY", "MENU_FEED", "MENU_CLEAN", "MENU_BATH", "MENU_MEDICINE", "MENU_DAYCARE", "MENU_BACK"};
        const ui::MenuItem items[] = {ui::MenuItem::Play,     ui::MenuItem::Feed,    ui::MenuItem::Clean, ui::MenuItem::Bath,
                                      ui::MenuItem::Medicine, ui::MenuItem::Daycare, ui::MenuItem::Back};
        check(ui::kMenuItemCount == 7, "seven entries");
        for (int i = 1; i <= 7; ++i) {  // R: through all seven, the seventh step wraps to Play
            const ui::Result res = r.m.handle(Event::R);
            check(res.selectionChanged && !res.screenChanged && !res.petChanged && res.any(), "R: only the selection changed");
            check(is(r.m.screenName(), names[i % 7]) && r.m.menuItem() == items[i % 7],
                  std::string("R step ") + std::to_string(i) + ": " + names[i % 7]);
        }
        for (int i = 1; i <= 7; ++i) {  // L: backwards, the first step wraps from Play to Back
            r.m.handle(Event::L);
            const int idx = (7 - i) % 7;
            check(is(r.m.screenName(), names[idx]) && r.m.menuItem() == items[idx], std::string("L step ") + std::to_string(i) + ": " + names[idx]);
        }
        check(r.m.screen() == Screen::ActionMenu, "still in the menu");
    });

    runCase("ui: M on a menu entry reports it and returns to the room; Feed, Daycare and Back report nothing", [] {
        // Feed opens the food menu and Daycare the question (own tests below), Back closes the menu
        const ui::MenuItem items[] = {ui::MenuItem::Play, ui::MenuItem::Clean, ui::MenuItem::Bath, ui::MenuItem::Medicine};
        const int positions[] = {0, 2, 3, 4};
        for (int i = 0; i < 4; ++i) {
            Rig r;
            pickEgg(r.m, pet::Species::Cat);
            r.m.handle(Event::M);
            for (int k = 0; k < positions[i]; ++k) r.m.handle(Event::R);
            const ui::Result res = r.m.handle(Event::M);
            check(res.menuItemChosen && res.chosenItem == items[i], "entry " + std::to_string(i) + " reported");
            check(res.screenChanged && !res.selectionChanged && !res.petChanged && !res.woke && !res.foodChosen && !res.daycareChosen,
                  "only the screen and the choice");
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
        check(ui::menuImage(ui::MenuItem::Daycare) == visu::ImageId::MENU_DAYCARE, "Daycare");
        for (uint8_t i = 0; i < ui::kMenuItemCount; ++i) {
            const visu::ImageId id = ui::menuImage(static_cast<ui::MenuItem>(i));
            check(visu::imageKind(id) == visu::ImageKind::Menu, "kind Menu for entry " + std::to_string(i));
            if (static_cast<ui::MenuItem>(i) == ui::MenuItem::Daycare || static_cast<ui::MenuItem>(i) == ui::MenuItem::Back) continue;
            check(static_cast<unsigned>(id) == static_cast<unsigned>(visu::ImageId::MENU_PLAY) + i, "contiguous for entry " + std::to_string(i));
        }
        check(ui::kMenuItemCount == visu::kMenuImageCount, "one menu picture per entry");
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
        for (int pos = 0; pos < 7; ++pos) {  // action menu on every entry
            Rig r;
            pickEgg(r.m, pet::Species::Cat);
            r.m.handle(Event::M);
            for (int k = 0; k < pos; ++k) r.m.handle(Event::R);
            const ui::Result res = r.m.handle(Event::IdleTimeout);
            check(res.screenChanged && !res.menuItemChosen && is(r.m.screenName(), "DISPLAY_OFF"), "menu position " + std::to_string(pos));
        }
        for (int pos = 0; pos < 3; ++pos) {  // food menu on every entry
            Rig r;
            pickEgg(r.m, pet::Species::Cat);
            openFromMenu(r.m, ui::MenuItem::Feed);
            for (int k = 0; k < pos; ++k) r.m.handle(Event::R);
            const ui::Result res = r.m.handle(Event::IdleTimeout);
            check(res.screenChanged && !res.foodChosen && is(r.m.screenName(), "DISPLAY_OFF"), "food menu position " + std::to_string(pos));
        }
        for (int pos = 0; pos < 2; ++pos) {  // day care question on both entries
            Rig r;
            pickEgg(r.m, pet::Species::Cat);
            openFromMenu(r.m, ui::MenuItem::Daycare);
            for (int k = 0; k < pos; ++k) r.m.handle(Event::R);
            const ui::Result res = r.m.handle(Event::IdleTimeout);
            check(res.screenChanged && !res.daycareChosen && is(r.m.screenName(), "DISPLAY_OFF"), "question position " + std::to_string(pos));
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
        reset(r);
        check(r.m.screen() == Screen::EggSelect && !r.p.hasPet(), "reset works after the wake");
    });

    runCase("ui: Wake and HoldLR do nothing outside their screens", [] {
        const Screen screens[] = {Screen::EggSelect, Screen::Room, Screen::Status, Screen::ActionMenu, Screen::FoodMenu, Screen::Confirm};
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
                        Event::ResultDone, Event::DaycareStarted, Event::DaycareEnded}) {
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
        r.m.handle(Event::R);                 // Clean
        const ui::Result chosen = r.m.handle(Event::M);
        check(chosen.menuItemChosen && chosen.chosenItem == ui::MenuItem::Clean && r.m.screen() == Screen::Room, "Clean chosen, room");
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
            {Refusal::Full, true, Symbol::Full},           {Refusal::CakeWeak, true, Symbol::Weak},
            {Refusal::PlayHp, true, Symbol::Weak},
            {Refusal::PlayFitness, true, Symbol::Tired},   {Refusal::PlayHungry, true, Symbol::Hunger},
            {Refusal::BathClean, true, Symbol::Clean},     {Refusal::NoPoop, true, Symbol::NoPoo},
            {Refusal::MedicineActive, true, Symbol::Clock}, {Refusal::MedicineNotSick, true, Symbol::None},
            {Refusal::Egg, true, Symbol::Cross},
            {Refusal::NoMinute, true, Symbol::Cross},
            // not reachable with the three buttons: no picture, no symbol
            {Refusal::None, false, Symbol::None},          {Refusal::NoLife, false, Symbol::None},
            {Refusal::Dead, false, Symbol::None},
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

    runCase("ui: the symbol beside the ghost follows the cause of the death", [] {
        using visu::Symbol;
        check(ui::deathSymbol(tama::game::kCauseHunger) == Symbol::Hunger, "death / hunger");
        check(ui::deathSymbol(tama::game::kCauseTired) == Symbol::Tired, "death / tired");
        check(ui::deathSymbol(tama::game::kCauseBored) == Symbol::Boredom, "death / bored");
        check(ui::deathSymbol(tama::game::kCausePoop) == Symbol::Dirt, "death / poop");
        check(ui::deathSymbol(tama::game::kCauseDirt) == Symbol::Dirt, "death / dirt");
        check(ui::deathSymbol(tama::game::kCauseNone) == Symbol::Disease, "death / no cause (illness)");
        check(ui::deathSymbol(tama::game::kCauseCount) == Symbol::Disease, "death / unknown cause");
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

    runCase("ui: Feed opens the food menu on Meal; the ring goes round; Back returns to the menu on Feed", [] {
        Rig r;
        pickEgg(r.m, pet::Species::Dog);
        r.m.handle(Event::M);
        r.m.handle(Event::R);  // Feed
        const ui::Result open = r.m.handle(Event::M);
        check(open.screenChanged && !open.menuItemChosen && !open.foodChosen && !open.selectionChanged && open.any(), "Feed: only opens the view");
        check(r.m.screen() == Screen::FoodMenu && r.m.foodItem() == ui::FoodItem::Meal && is(r.m.screenName(), "MENU_FOOD_MEAL"), "on Meal");
        const char* const names[] = {"MENU_FOOD_MEAL", "MENU_FOOD_CAKE", "MENU_FOOD_BACK"};
        const ui::FoodItem items[] = {ui::FoodItem::Meal, ui::FoodItem::Cake, ui::FoodItem::Back};
        for (int i = 1; i <= 3; ++i) {  // R through the three, the third step wraps to Meal
            const ui::Result res = r.m.handle(Event::R);
            check(res.selectionChanged && !res.screenChanged && !res.foodChosen && res.any(), "R: only the selection changed");
            check(is(r.m.screenName(), names[i % 3]) && r.m.foodItem() == items[i % 3], std::string("R step ") + std::to_string(i));
        }
        for (int i = 1; i <= 3; ++i) {  // L backwards, the first step wraps from Meal to Back
            r.m.handle(Event::L);
            const int idx = (3 - i) % 3;
            check(is(r.m.screenName(), names[idx]) && r.m.foodItem() == items[idx], std::string("L step ") + std::to_string(i));
        }
        r.m.handle(Event::L);  // Meal -> Back
        r.m.handle(Event::L);  // Back -> Cake
        r.m.handle(Event::R);  // Back
        check(r.m.foodItem() == ui::FoodItem::Back, "cursor on Back");
        const ui::Result back = r.m.handle(Event::M);
        check(back.screenChanged && !back.foodChosen && !back.menuItemChosen && !back.daycareChosen, "Back: only the screen");
        check(r.m.screen() == Screen::ActionMenu && r.m.menuItem() == ui::MenuItem::Feed && is(r.m.screenName(), "MENU_FEED"),
              "action menu on Feed");
        r.m.handle(Event::M);
        check(r.m.screen() == Screen::FoodMenu && r.m.foodItem() == ui::FoodItem::Meal, "opened again: on Meal");
    });

    runCase("ui: M on Meal and on Cake reports the food and returns to the room", [] {
        const ui::FoodItem foods[] = {ui::FoodItem::Meal, ui::FoodItem::Cake};
        for (int i = 0; i < 2; ++i) {
            Rig r;
            pickEgg(r.m, pet::Species::Cat);
            openFromMenu(r.m, ui::MenuItem::Feed);
            for (int k = 0; k < i; ++k) r.m.handle(Event::R);
            const std::string where = i == 0 ? "Meal" : "Cake";
            const ui::Result res = r.m.handle(Event::M);
            check(res.foodChosen && res.food == foods[i] && res.screenChanged && res.any(), where + ": reported");
            check(!res.menuItemChosen && !res.daycareChosen && !res.selectionChanged && !res.petChanged && !res.woke, where + ": nothing else");
            check(r.m.screen() == Screen::Room && is(r.m.screenName(), "ROOM") && !r.m.inDaycare(), where + ": room");
            check(r.p.hasPet() && r.p.state() == pet::State::Egg, where + ": no effect on the pet");
            openFromMenu(r.m, ui::MenuItem::Feed);
            check(r.m.foodItem() == ui::FoodItem::Meal, where + ": the food menu opens on Meal again");
        }
    });

    runCase("ui: Daycare opens the question on No; No returns to the menu on Daycare, Yes reports the hand-over", [] {
        Rig r;
        pickEgg(r.m, pet::Species::Owl);
        r.m.handle(Event::M);
        r.m.handle(Event::L);  // Back
        r.m.handle(Event::L);  // Daycare
        check(r.m.menuItem() == ui::MenuItem::Daycare && is(r.m.screenName(), "MENU_DAYCARE"), "cursor on Daycare");
        const ui::Result open = r.m.handle(Event::M);
        check(open.screenChanged && !open.menuItemChosen && !open.daycareChosen && open.any(), "Daycare: only opens the question");
        check(r.m.screen() == Screen::Confirm && r.m.confirmItem() == ui::ConfirmItem::No && is(r.m.screenName(), "MENU_CONFIRM_NO"), "on No");
        check(r.m.handle(Event::R).selectionChanged && r.m.confirmItem() == ui::ConfirmItem::Yes && is(r.m.screenName(), "MENU_CONFIRM_YES"), "R: Yes");
        check(r.m.handle(Event::R).selectionChanged && is(r.m.screenName(), "MENU_CONFIRM_NO"), "R: wraps to No");
        check(r.m.handle(Event::L).selectionChanged && is(r.m.screenName(), "MENU_CONFIRM_YES"), "L: wraps to Yes");
        r.m.handle(Event::L);  // No
        const ui::Result no = r.m.handle(Event::M);
        check(no.screenChanged && !no.daycareChosen && !no.menuItemChosen, "No: only the screen");
        check(r.m.screen() == Screen::ActionMenu && r.m.menuItem() == ui::MenuItem::Daycare, "action menu on Daycare");
        check(!r.m.inDaycare(), "not in day care");
        r.m.handle(Event::M);
        check(r.m.confirmItem() == ui::ConfirmItem::No, "opened again: on No");
        r.m.handle(Event::R);  // Yes
        const ui::Result yes = r.m.handle(Event::M);
        check(yes.daycareChosen && yes.screenChanged && yes.any() && !yes.menuItemChosen && !yes.foodChosen, "Yes: the hand-over is reported");
        check(r.m.screen() == Screen::Room && !r.m.inDaycare(), "room; the machine waits for DaycareStarted");
        openFromMenu(r.m, ui::MenuItem::Daycare);
        check(r.m.confirmItem() == ui::ConfirmItem::No, "after Yes the question opens on No again");
    });

    runCase("ui: day care scene: the right code L, R, M reports the pick-up and starts again at 0", [] {
        Rig r;
        toDaycare(r);
        check(r.m.screen() == Screen::Daycare && is(r.m.screenName(), "DAYCARE") && r.m.inDaycare() && r.m.codeProgress() == 0, "scene, code 0");
        for (int round = 0; round < 2; ++round) {  // a second round proves the restart at 0
            for (uint8_t i = 0; i < 3; ++i) {
                const ui::Result res = r.m.handle(kLockCode[i]);
                check(res.codeChanged && res.any() && !res.codeWrong && !res.screenChanged && !res.selectionChanged && !res.menuItemChosen &&
                          !res.woke,
                      "step " + std::to_string(i + 1) + ": a code change only");
                check(res.pickupRequested == (i == 2), "pick-up only with the third step");
                check(r.m.codeProgress() == (i == 2 ? 0 : i + 1), "progress " + std::to_string(i + 1));
                check(r.m.screen() == Screen::Daycare && is(r.m.screenName(), "DAYCARE"), "the scene stays");
            }
        }
        check(r.m.inDaycare(), "the machine stays in day care until DaycareEnded");
    });

    runCase("ui: day care scene: the first wrong press reports codeWrong at once and sets the code to 0, at every position", [] {
        const Event presses[] = {Event::L, Event::M, Event::R};
        for (uint8_t prefix = 0; prefix < 3; ++prefix) {
            for (Event wrong : presses) {
                if (wrong == kLockCode[prefix]) continue;
                Rig r;
                toDaycare(r);
                for (uint8_t i = 0; i < prefix; ++i) r.m.handle(kLockCode[i]);
                check(r.m.codeProgress() == prefix, "prefix entered");
                const ui::Result res = r.m.handle(wrong);
                const std::string where = "after " + std::to_string(prefix) + " right steps, wrong press " + std::to_string(static_cast<int>(wrong));
                check(res.codeWrong && res.codeChanged && res.any() && !res.pickupRequested && !res.screenChanged, where + ": wrong at once");
                check(r.m.codeProgress() == 0 && r.m.screen() == Screen::Daycare, where + ": code 0, the scene stays");
                // a wrong L does not count as a new first step: the code is at 0, not at 1 (R then is wrong again)
                if (wrong == Event::L) check(r.m.handle(Event::R).codeWrong, where + ": a wrong L is no first step");
                // the full code works from 0 afterwards
                Rig q;
                toDaycare(q);
                for (uint8_t i = 0; i < prefix; ++i) q.m.handle(kLockCode[i]);
                q.m.handle(wrong);
                bool picked = false;
                for (uint8_t i = 0; i < 3; ++i) picked = q.m.handle(kLockCode[i]).pickupRequested;
                check(picked, where + ": the code works again");
            }
        }
        // a few longer wrong sequences
        struct Sequence {
            Event presses[4];
            int wrongs;       // how many presses are reported wrong
            bool pickup;      // whether the complete code comes out
        };
        const Sequence sequences[] = {
            {{Event::L, Event::L, Event::R, Event::M}, 3, false},  // wrong at the 2nd press, then R and M are wrong again (code at 0)
            {{Event::L, Event::R, Event::L, Event::R}, 2, false},  // wrong L at the 3rd step, then R is wrong again
            {{Event::M, Event::L, Event::R, Event::M}, 1, true},   // wrong M at once, then L, R, M is the full code
        };
        for (const Sequence& s : sequences) {
            Rig r;
            toDaycare(r);
            int wrongs = 0;
            bool picked = false;
            for (const Event press : s.presses) {
                const ui::Result res = r.m.handle(press);
                if (res.codeWrong) ++wrongs;
                if (res.pickupRequested) picked = true;
            }
            check(wrongs == s.wrongs && picked == s.pickup, "longer sequence: " + std::to_string(wrongs) + " wrong, pick-up " + std::to_string(picked));
        }
    });

    runCase("ui: day care scene: display off resets the code, the waking press does not count, Wake works too", [] {
        const Event wakes[] = {Event::L, Event::R, Event::M, Event::Wake};
        for (Event wake : wakes) {
            Rig r;
            toDaycare(r);
            r.m.handle(Event::L);
            r.m.handle(Event::R);
            check(r.m.codeProgress() == 2, "two steps in");
            const ui::Result off = r.m.handle(Event::IdleTimeout);
            check(off.screenChanged && !off.woke && r.m.screen() == Screen::DisplayOff && r.m.codeProgress() == 0, "display off: code 0");
            check(r.m.inDaycare(), "still in day care");
            const ui::Result on = r.m.handle(wake);
            check(on.woke && on.screenChanged && !on.codeChanged && !on.codeWrong && !on.pickupRequested && on.any(), "the wake only wakes");
            check(r.m.screen() == Screen::Daycare && is(r.m.screenName(), "DAYCARE") && r.m.codeProgress() == 0, "the scene, code 0");
            check(r.p.hasPet(), "pet kept");
            // the waking press is not step 1: M would be wrong at step 1, L is right at step 1
            bool picked = false;
            for (uint8_t i = 0; i < 3; ++i) picked = r.m.handle(kLockCode[i]).pickupRequested;
            check(picked, "the full code is needed after the wake");
        }
    });

    runCase("ui: DaycareStarted from every screen but the egg selection and the display off shows the scene", [] {
        const Screen screens[] = {Screen::Room, Screen::Status, Screen::ActionMenu, Screen::FoodMenu, Screen::Confirm, Screen::Result};
        for (Screen screen : screens) {
            Rig r;
            enter(r, screen, Sit::Alive);
            const std::string where = std::string("from ") + kScreenNames[static_cast<int>(screen)];
            check(!r.m.inDaycare(), where + ": not in day care before");
            const ui::Result res = r.m.handle(Event::DaycareStarted);
            check(res.screenChanged && res.any() && !res.petChanged && !res.menuItemChosen && !res.codeChanged && !res.woke, where + ": the screen changed");
            check(r.m.screen() == Screen::Daycare && is(r.m.screenName(), "DAYCARE") && r.m.inDaycare() && r.m.codeProgress() == 0,
                  where + ": scene, in day care, code 0");
            check(r.p.hasPet() && !r.p.ended(), where + ": pet untouched");
        }
        {  // the egg selection has no pet: nothing
            Rig r;
            check(!r.m.handle(Event::DaycareStarted).any() && r.m.screen() == Screen::EggSelect && !r.m.inDaycare(), "egg selection: ignored");
        }
        {  // display off: only the flag, the screen stays; a press shows the scene
            Rig r;
            pickEgg(r.m, pet::Species::Dog);
            r.m.handle(Event::IdleTimeout);
            check(!r.m.handle(Event::DaycareStarted).any(), "display off: no change reported");
            check(r.m.screen() == Screen::DisplayOff && r.m.inDaycare(), "display off stays, in day care");
            check(r.m.handle(Event::M).woke && r.m.screen() == Screen::Daycare && r.m.codeProgress() == 0, "a press wakes to the scene");
        }
        {  // in the scene: nothing more
            Rig r;
            toDaycare(r);
            r.m.handle(Event::L);
            check(!r.m.handle(Event::DaycareStarted).any() && r.m.codeProgress() == 1, "scene: DaycareStarted does nothing");
        }
    });

    runCase("ui: DaycareEnded leaves the scene and a result picture for the room; display off keeps the display off", [] {
        {
            Rig r;
            toDaycare(r);
            r.m.handle(Event::L);
            const ui::Result res = r.m.handle(Event::DaycareEnded);
            check(res.screenChanged && res.any() && !res.woke && !res.petChanged, "scene: only the screen changed");
            check(r.m.screen() == Screen::Room && !r.m.inDaycare() && r.m.codeProgress() == 0, "room, not in day care, code 0");
            check(r.m.handle(Event::L).screenChanged && r.m.screen() == Screen::Status, "the buttons work again");
        }
        {  // during a result picture of the scene
            Rig r;
            toDaycare(r);
            check(r.m.handle(Event::ResultShown).screenChanged && r.m.screen() == Screen::Result && is(r.m.screenName(), "RESULT"), "result");
            check(r.m.handle(Event::DaycareEnded).screenChanged && r.m.screen() == Screen::Room && !r.m.inDaycare(), "result: room");
            check(!r.m.handle(Event::ResultDone).any(), "the end of the picture later does nothing");
        }
        {  // with the display off: the flag goes, the display stays off, the next press shows the room
            Rig r;
            toDaycare(r);
            r.m.handle(Event::IdleTimeout);
            check(!r.m.handle(Event::DaycareEnded).any() && r.m.screen() == Screen::DisplayOff && !r.m.inDaycare(), "display off stays");
            check(r.m.handle(Event::M).woke && r.m.screen() == Screen::Room, "a press wakes to the room");
        }
        {  // not in day care: nothing
            Rig r;
            pickEgg(r.m, pet::Species::Cat);
            check(!r.m.handle(Event::DaycareEnded).any() && r.m.screen() == Screen::Room, "room: ignored");
        }
    });

    runCase("ui: a result picture in the day care scene goes back to the scene; its buttons do nothing", [] {
        Rig r;
        toDaycare(r);
        r.m.handle(Event::L);
        const ui::Result shown = r.m.handle(Event::ResultShown);
        check(shown.screenChanged && r.m.screen() == Screen::Result && r.m.inDaycare() && r.m.codeProgress() == 0, "result; the code is gone");
        for (Event e : {Event::L, Event::M, Event::R, Event::HoldLR, Event::Wake, Event::ResultShown}) {
            check(!r.m.handle(e).any() && r.m.screen() == Screen::Result, "no effect in RESULT");
        }
        const ui::Result done = r.m.handle(Event::ResultDone);
        check(done.screenChanged && r.m.screen() == Screen::Daycare && is(r.m.screenName(), "DAYCARE") && r.m.inDaycare(), "ResultDone: back to the scene");
        check(!r.m.handle(Event::ResultDone).any(), "ResultDone in the scene does nothing");
        check(r.m.handle(Event::L).codeChanged && r.m.codeProgress() == 1, "the code counts again");
        // display off during the picture: a press shows the scene
        r.m.handle(Event::ResultShown);
        check(r.m.handle(Event::IdleTimeout).screenChanged && r.m.screen() == Screen::DisplayOff, "idle: display off");
        check(r.m.handle(Event::R).woke && r.m.screen() == Screen::Daycare, "a press wakes to the scene");
    });

    runCase("ui: LifeStarted clears day care in every screen and shows the room (display off: stays off)", [] {
        const Screen screens[] = {Screen::Daycare, Screen::Result, Screen::DisplayOff};
        for (Screen screen : screens) {
            Rig r;
            enter(r, screen, Sit::Care);
            check(r.m.inDaycare(), std::string("setup: in day care in ") + kScreenNames[static_cast<int>(screen)]);
            const ui::Result res = r.m.handle(Event::LifeStarted);
            const std::string where = std::string("from ") + kScreenNames[static_cast<int>(screen)];
            check(res.petChanged && res.any(), where + ": the pet starts anew");
            check(!r.m.inDaycare() && r.m.codeProgress() == 0, where + ": not in day care, code 0");
            check(r.p.hasPet() && r.p.stage() == pet::Stage::Egg && r.p.state() == pet::State::Egg, where + ": a new egg");
            if (screen == Screen::DisplayOff) {
                check(r.m.screen() == Screen::DisplayOff && !res.screenChanged, where + ": display off stays");
                check(r.m.handle(Event::M).woke && r.m.screen() == Screen::Room, where + ": a press wakes to the room, not the scene");
            } else {
                check(r.m.screen() == Screen::Room && res.screenChanged, where + ": room");
                check(r.m.handle(Event::L).screenChanged && r.m.screen() == Screen::Status, where + ": the room works");
            }
        }
        for (Screen screen : {Screen::FoodMenu, Screen::Confirm}) {  // the two views of the menu: room, pet anew
            Rig r;
            enter(r, screen, Sit::Alive);
            const ui::Result res = r.m.handle(Event::LifeStarted);
            check(res.petChanged && res.screenChanged && r.m.screen() == Screen::Room && !r.m.inDaycare(),
                  std::string("room from ") + kScreenNames[static_cast<int>(screen)]);
        }
    });

    runCase("ui: Hold L+R in the day care scene does nothing (no reset), also at the end of the pet", [] {
        Rig r;
        toDaycare(r);
        r.m.handle(Event::L);
        check(!r.m.handle(Event::HoldLR).any(), "HoldLR: nothing");
        check(r.m.screen() == Screen::Daycare && r.p.hasPet() && r.m.inDaycare() && r.m.codeProgress() == 1, "scene, pet, code kept");
        r.p.set(pet::Stage::Grand, pet::State::DeadAngel);  // the pet reaches its end (the app lets the end wait in day care, but the machine must not reset)
        check(!r.m.handle(Event::HoldLR).any() && r.m.screen() == Screen::Daycare && r.p.hasPet(), "HoldLR at the end: still nothing");
    });

    runCase("ui: restore puts the machine on a loaded life (room or day care scene), the egg cursor on its species", [] {
        Rig r;
        r.m.restore(pet::Species::Owl, false);
        check(r.p.hasPet() && r.p.species() == pet::Species::Owl, "the pet exists as an owl");
        check(r.m.screen() == Screen::Room && !r.m.inDaycare() && r.m.codeProgress() == 0, "the room, not in day care");
        check(r.m.selectedEgg() == pet::Species::Owl, "egg cursor on the owl");
        check(r.m.handle(Event::M).any() && r.m.screen() == Screen::ActionMenu, "the room works: M opens the menu");

        Rig d;
        d.m.restore(pet::Species::Dog, true);
        check(d.p.hasPet() && d.p.species() == pet::Species::Dog, "the pet exists as a dog");
        check(d.m.screen() == Screen::Daycare && d.m.inDaycare() && d.m.codeProgress() == 0, "the day care scene");
        check(d.m.handle(Event::L).codeChanged && d.m.codeProgress() == 1, "the lock code counts");
        check(d.m.handle(Event::DaycareEnded).screenChanged && d.m.screen() == Screen::Room && !d.m.inDaycare(), "the pick-up leads to the room");

        // a life at its end: the room, and the hold of L+R resets it like in a life that ran from the start
        Rig e;
        e.m.restore(pet::Species::Cat, false);
        e.p.set(pet::Stage::Grand, pet::State::DeadAngel);
        check(e.m.screen() == Screen::Room, "the room at the end of the life");
        reset(e);
        check(e.m.screen() == Screen::EggSelect && !e.p.hasPet(), "the reset works");
        // display off and wake: back to the room (the pet exists)
        Rig w;
        w.m.restore(pet::Species::Cat, false);
        w.m.handle(Event::IdleTimeout);
        check(w.m.screen() == Screen::DisplayOff, "display off");
        check(w.m.handle(Event::Wake).woke && w.m.screen() == Screen::Room, "wake: the room");
    });

    runCase("ui: the day care flag is only set by DaycareStarted and cleared by DaycareEnded, a new life or a reset", [] {
        Rig r;
        pickEgg(r.m, pet::Species::Cat);
        // the hand-over chosen in the question does not set the flag, only the event from outside does
        openFromMenu(r.m, ui::MenuItem::Daycare);
        r.m.handle(Event::R);
        check(r.m.handle(Event::M).daycareChosen && !r.m.inDaycare(), "Yes: flag not set by the choice");
        check(r.m.handle(Event::DaycareStarted).screenChanged && r.m.inDaycare(), "set by DaycareStarted");
        check(r.m.handle(Event::DaycareEnded).screenChanged && !r.m.inDaycare(), "cleared by DaycareEnded");
        // reset after the end of the pet: the egg selection is not in day care
        r.p.set(pet::Stage::Grand, pet::State::DeadGhost);
        reset(r);
        check(r.m.screen() == Screen::EggSelect && !r.m.inDaycare(), "reset: egg selection, no day care");
        // the egg selection ignores DaycareStarted: a new life starts outside of day care
        r.m.handle(Event::DaycareStarted);
        pickEgg(r.m, pet::Species::Dog);
        check(r.m.screen() == Screen::Room && !r.m.inDaycare(), "a new life is not in day care");
    });

    // ---- difficulty ring ----

    runCase("ui: difficulty ring opens only from the owl egg with Hold L+R, on the valid grade", [] {
        for (int egg = 0; egg < 3; ++egg) {
            Rig r;
            for (int k = 0; k < egg; ++k) r.m.handle(Event::R);
            const ui::Result res = r.m.handle(Event::HoldLR);
            if (r.m.selectedEgg() == pet::Species::Owl) {
                check(res.screenChanged && r.m.screen() == Screen::DifficultyMenu && !res.petChanged && !res.difficultyChosen, "owl: the ring opens");
                check(is(r.m.screenName(), "DIFF_NORMAL") && r.m.difficultyCursor() == 1, "on Normal (the start grade)");
            } else {
                check(!res.any() && r.m.screen() == Screen::EggSelect, "cat and dog: nothing");
            }
        }
        for (ui::Difficulty d : {ui::Difficulty::Easy, ui::Difficulty::Normal, ui::Difficulty::Hard, ui::Difficulty::Ultra}) {
            Rig r;
            r.m.setDifficulty(d);
            r.m.handle(Event::L);  // owl
            r.m.handle(Event::HoldLR);
            check(r.m.difficultyCursor() == static_cast<uint8_t>(d), std::string("opens on the grade ") + ui::difficultyName(d));
        }
        // not from the other screens
        for (Screen screen : {Screen::Room, Screen::Status, Screen::ActionMenu, Screen::DisplayOff}) {
            Rig r;
            enter(r, screen, Sit::Alive);
            r.m.handle(Event::HoldLR);
            check(r.m.screen() == screen, std::string("no ring from ") + kScreenNames[static_cast<int>(screen)]);
        }
    });

    runCase("ui: difficulty ring goes round the five entries; M on a grade takes it over, M on Back does not; both lead to the owl egg", [] {
        const char* const names[] = {"DIFF_EASY", "DIFF_NORMAL", "DIFF_HARD", "DIFF_ULTRA", "DIFF_BACK"};
        const ui::Difficulty grades[] = {ui::Difficulty::Easy, ui::Difficulty::Normal, ui::Difficulty::Hard, ui::Difficulty::Ultra};
        for (int target = 0; target < 5; ++target) {
            Rig r;
            r.m.handle(Event::L);  // owl
            r.m.handle(Event::HoldLR);
            check(ui::kDifficultyRingCount == 5 && ui::kDifficultyBack == 4, "five entries, Back last");
            while (r.m.difficultyCursor() != target) {
                const ui::Result step = r.m.handle(Event::R);
                check(step.selectionChanged && !step.screenChanged && r.m.screen() == Screen::DifficultyMenu, "R moves the ring");
            }
            check(is(r.m.screenName(), names[target]), std::string("name of entry ") + std::to_string(target));
            const ui::Result res = r.m.handle(Event::M);
            check(res.screenChanged && r.m.screen() == Screen::EggSelect && r.m.selectedEgg() == pet::Species::Owl && !r.p.hasPet() && !res.petChanged,
                  "M: back to the owl egg, no pet");
            if (target < 4) {
                check(res.difficultyChosen && r.m.difficulty() == grades[target], std::string("grade taken over: ") + names[target]);
            } else {
                check(!res.difficultyChosen && r.m.difficulty() == ui::Difficulty::Normal, "Back: the grade stays Normal");
            }
        }
        Rig r;  // L goes round the other way, from Easy to Back
        r.m.handle(Event::L);
        r.m.handle(Event::HoldLR);
        r.m.handle(Event::L);
        check(r.m.difficultyCursor() == 0, "L: Normal -> Easy");
        r.m.handle(Event::L);
        check(r.m.difficultyCursor() == 4 && is(r.m.screenName(), "DIFF_BACK"), "L: Easy -> Back (wrap)");
        r.m.handle(Event::R);
        check(r.m.difficultyCursor() == 0, "R: Back -> Easy (wrap)");
    });

    runCase("ui: difficulty ring: idle leads to display off and the wake to the egg selection; a taken grade holds for every egg and the reset", [] {
        Rig r;
        r.m.handle(Event::L);  // owl
        r.m.handle(Event::HoldLR);
        check(r.m.handle(Event::IdleTimeout).screenChanged && r.m.screen() == Screen::DisplayOff, "idle: display off");
        check(r.m.handle(Event::Wake).woke && r.m.screen() == Screen::EggSelect && r.m.selectedEgg() == pet::Species::Owl, "wake: the owl egg");
        check(r.m.difficulty() == ui::Difficulty::Normal, "nothing taken over");
        for (Event e : {Event::HoldLR, Event::R, Event::M}) {  // owl -> ring, Normal -> Hard, take it
            r.m.handle(e);
        }
        check(r.m.difficulty() == ui::Difficulty::Hard && r.m.screen() == Screen::EggSelect, "Hard taken over");
        pickEgg(r.m, pet::Species::Dog);
        check(r.m.difficulty() == ui::Difficulty::Hard, "the grade holds for another egg (the dog)");
        reset(r);
        check(r.m.screen() == Screen::EggSelect && r.m.difficulty() == ui::Difficulty::Hard, "the reset leaves the grade");
        // buttons L/R/M of the ring are no presses of the egg selection; LifeStarted from outside starts the selected egg
        Rig s;
        s.m.handle(Event::L);
        s.m.handle(Event::HoldLR);
        const ui::Result life = s.m.handle(Event::LifeStarted);
        check(life.petChanged && s.m.screen() == Screen::Room && s.p.hasPet() && s.p.species() == pet::Species::Owl, "a life from outside: the owl, room");
    });

    runCase("ui: levels and names of the grades", [] {
        check(ui::levelOf(ui::Difficulty::Normal) == 0 && ui::levelOf(ui::Difficulty::Hard) == 1 && ui::levelOf(ui::Difficulty::Ultra) == 2 &&
                  ui::levelOf(ui::Difficulty::Easy) == tama::game::kLevelEasy,
              "levels");
        for (ui::Difficulty d : {ui::Difficulty::Easy, ui::Difficulty::Normal, ui::Difficulty::Hard, ui::Difficulty::Ultra}) {
            check(ui::difficultyOfLevel(ui::levelOf(d)) == d, std::string("level round trip ") + ui::difficultyName(d));
        }
        check(ui::difficultyOfLevel(3) == ui::Difficulty::Normal && ui::difficultyOfLevel(-1) == ui::Difficulty::Normal, "an unknown level is Normal");
        check(is(ui::difficultyName(ui::Difficulty::Easy), "easy") && is(ui::difficultyName(ui::Difficulty::Ultra), "ultra"), "names");
    });

    runCase("ui: action menu on the grade Easy has six entries, the last one is Back; day care is gone", [] {
        Rig r;
        pickEgg(r.m, pet::Species::Cat);
        r.m.setDaycareOffered(false);
        check(!r.m.daycareOffered(), "no day care offered");
        r.m.handle(Event::M);
        const ui::MenuItem order[] = {ui::MenuItem::Play, ui::MenuItem::Feed, ui::MenuItem::Clean, ui::MenuItem::Bath, ui::MenuItem::Medicine,
                                      ui::MenuItem::Back};
        const char* const names[] = {"MENU_PLAY", "MENU_FEED", "MENU_CLEAN", "MENU_BATH", "MENU_MEDICINE", "MENU_BACK"};
        for (int i = 0; i < 12; ++i) {  // twice round
            check(r.m.menuItem() == order[i % 6] && is(r.m.screenName(), names[i % 6]), std::string("R step ") + std::to_string(i));
            r.m.handle(Event::R);
        }
        r.m.handle(Event::L);
        check(r.m.menuItem() == ui::MenuItem::Back, "L from Play: Back (no Daycare in between)");
        const ui::Result res = r.m.handle(Event::M);
        check(res.screenChanged && !res.menuItemChosen && r.m.screen() == Screen::Room, "M on Back leaves the menu");
        // an entry is still reported
        r.m.handle(Event::M);
        r.m.handle(Event::R);
        r.m.handle(Event::R);
        check(r.m.handle(Event::M).menuItemChosen, "M on Clean reports it");
        // with day care again: seven entries, the cursor back on Play
        r.m.setDaycareOffered(true);
        r.m.handle(Event::M);
        check(r.m.menuItem() == ui::MenuItem::Play, "opens on Play");
        for (int i = 0; i < 5; ++i) r.m.handle(Event::R);
        check(r.m.menuItem() == ui::MenuItem::Daycare, "the sixth entry is Daycare again");
        r.m.handle(Event::R);
        check(r.m.menuItem() == ui::MenuItem::Back, "the seventh is Back");
    });

    // ---- reset ----

    runCase("ui: reset question: only in the room with a pet; other screens ignore the hold", [] {
        {
            Rig r;
            check(!r.m.resetPossible(), "no: egg selection");
        }
        for (Screen screen : {Screen::Status, Screen::ActionMenu, Screen::FoodMenu, Screen::Confirm, Screen::Result, Screen::Daycare, Screen::DisplayOff,
                              Screen::EggSelect}) {
            Rig r;
            enter(r, screen, screen == Screen::EggSelect ? Sit::None : Sit::Alive);
            check(!r.m.resetPossible(), std::string("not possible in ") + kScreenNames[static_cast<int>(screen)]);
            check(!r.m.handle(Event::HoldLRLong).any() && r.m.screen() == screen, std::string("ignored in ") + kScreenNames[static_cast<int>(screen)]);
        }
        Rig r;
        pickEgg(r.m, pet::Species::Cat);
        check(r.m.resetPossible(), "possible in the room with a pet");
        check(r.m.handle(Event::HoldLRLong).screenChanged && r.m.screen() == Screen::ResetConfirm && is(r.m.screenName(), "RESET_CONFIRM"), "the question");
        check(r.p.hasPet() && !r.m.resetPossible(), "the pet is still there, not possible again while asked");
    });

    runCase("ui: reset: M held resets, the question is given up by every press, the timeout and a life; the pet stays then", [] {
        // the reset itself
        {
            Rig r;
            pickEgg(r.m, pet::Species::Dog);
            r.m.setDifficulty(ui::Difficulty::Ultra);
            r.m.handle(Event::HoldLRLong);
            const ui::Result res = r.m.handle(Event::HoldM);
            check(res.petChanged && res.screenChanged && res.selectionChanged && !res.difficultyChosen, "reset: pet gone, selection");
            check(r.m.screen() == Screen::EggSelect && !r.p.hasPet() && r.m.selectedEgg() == pet::Species::Cat, "egg selection on the cat");
            check(r.m.difficulty() == ui::Difficulty::Ultra, "the grade stays");
            check(!r.m.inDaycare(), "no day care");
        }
        // given up: nothing happens
        const Event giveUps[] = {Event::L, Event::M, Event::R, Event::ResetTimeout};
        const char* const giveUpNames[] = {"L", "M (released too early)", "R", "timeout"};
        for (int i = 0; i < 4; ++i) {
            Rig r;
            pickEgg(r.m, pet::Species::Cat);
            r.p.set(pet::Stage::Adult, pet::State::Sick);
            r.m.handle(Event::HoldLRLong);
            const ui::Result res = r.m.handle(giveUps[i]);
            check(res.screenChanged && !res.petChanged && !res.menuItemChosen && !res.lightToggle && r.m.screen() == Screen::Room,
                  std::string("back in the room by ") + giveUpNames[i]);
            check(r.p.hasPet() && r.p.stage() == pet::Stage::Adult && r.p.state() == pet::State::Sick, std::string("pet untouched after ") + giveUpNames[i]);
            // the question can be asked again
            check(r.m.handle(Event::HoldLRLong).screenChanged && r.m.screen() == Screen::ResetConfirm, std::string("asked again after ") + giveUpNames[i]);
        }
        // idle: display off, the wake leads to the room (the pet exists), not to the question
        {
            Rig r;
            pickEgg(r.m, pet::Species::Cat);
            r.m.handle(Event::HoldLRLong);
            check(r.m.handle(Event::IdleTimeout).screenChanged && r.m.screen() == Screen::DisplayOff, "idle: display off");
            check(r.m.handle(Event::Wake).woke && r.m.screen() == Screen::Room && r.p.hasPet(), "wake: the room, pet kept");
        }
        // a life from outside restarts the pet and leaves the question; the pet handed over goes to the scene
        {
            Rig r;
            pickEgg(r.m, pet::Species::Owl);
            r.m.handle(Event::HoldLRLong);
            check(r.m.handle(Event::LifeStarted).petChanged && r.m.screen() == Screen::Room && r.p.hasPet(), "life started: room, pet anew");
            r.m.handle(Event::HoldLRLong);
            check(r.m.handle(Event::DaycareStarted).screenChanged && r.m.screen() == Screen::Daycare && r.m.inDaycare(), "handed over: the scene");
        }
        // the other holds and events do nothing in the question
        {
            Rig r;
            pickEgg(r.m, pet::Species::Cat);
            r.m.handle(Event::HoldLRLong);
            for (Event e : {Event::HoldLR, Event::HoldLRLong, Event::Wake, Event::ResultShown, Event::ResultDone, Event::DaycareEnded}) {
                check(!r.m.handle(e).any() && r.m.screen() == Screen::ResetConfirm, std::string("ignored in the question: ") + kEventNames[static_cast<int>(e)]);
            }
        }
    });

    runCase("ui: reset after a loaded life and in the day care scene", [] {
        Rig r;
        r.m.restore(pet::Species::Dog, true);
        check(!r.m.handle(Event::HoldLRLong).any() && r.m.screen() == Screen::Daycare, "no question in the day care scene");
        r.m.handle(Event::DaycareEnded);
        check(r.m.handle(Event::HoldLRLong).screenChanged && r.m.screen() == Screen::ResetConfirm, "after the pick-up the question works");
        reset(r);
        check(!r.p.hasPet() && r.m.screen() == Screen::EggSelect, "reset");
    });
}

}  // namespace fwtest
