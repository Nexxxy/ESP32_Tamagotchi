// Screen state machine of the UI (namespace ui), PoC 6: egg selection, difficulty ring, room, reset question, status view, action
// menu, food menu, day care question, day care scene (lock code), result picture and display off. Platform neutral (no Arduino/IDF,
// no heap, no exceptions); tested on the PC in //tools/fw:test.
//
// The app turns buttons and timers into Events and calls handle(); the machine changes the screen
// and the pet model (pet::Pet) and reports what changed, so the app logs and updates visu only
// then. The pet itself runs independently of the UI (the app sets its stage and state from the game
// core after every game minute, see pet/from_game.h); the machine only starts and resets it.
//
// The behaviour is a table (screen x event x condition -> action, target screen) in machine.cpp,
// written to be read against the state machine diagram tools/html-helper/poc6_state_machine.md.
// Summary:
//   EggSelect   ring of three eggs (cat, dog, owl); L previous, R next, M starts the pet -> Room. Hold L+R (5 s, Event::HoldLR) on the
//               owl egg -> DifficultyMenu (the hidden menu); on the other eggs it does nothing.
//   DifficultyMenu  ring of five entries (Easy, Normal, Hard, Ultra, Back), opens on the grade that is valid (difficulty()); L previous,
//               R next; M on a grade takes it over (Result::difficultyChosen, difficulty() is the new one) and M on Back leaves it as it is,
//               both -> EggSelect (the cursor stays on the owl egg). The grade holds for every egg chosen afterwards; the app writes it down.
//   Room        L -> Status and M -> ActionMenu (cursor on Play), both only while the pet lives (not
//               at its end); R (only while the pet lives) stays in Room and reports "toggle the lamp"
//               (Result::lightToggle); Hold L+R for 6 s (Event::HoldLRLong) with a pet (also at its end) -> ResetConfirm; ResultShown -> Result.
//   ResetConfirm  the reset question (the app shows the hold progress): Hold M for 6 s (Event::HoldM) resets (no pet, EggSelect on the cat,
//               the difficulty stays); L, M or R pressed (M released too early is a press of M too) or ResetTimeout (the app: 10 s without M held)
//               -> Room, nothing happens. IdleTimeout -> DisplayOff (the reset is given up, the wake leads to the room); a life started from
//               outside -> Room; the pet handed over from outside -> Daycare.
//   Status      L, M, R -> Room.
//   ActionMenu  ring of seven entries (Play, Feed, Clean, Bath, Medicine, Daycare, Back), of six without Daycare on the grade Easy
//               (setDaycareOffered(false)); L previous, R next;
//               M on Feed -> FoodMenu (cursor on Meal); M on Daycare -> Confirm (cursor on No); M on Back -> Room;
//               M on another entry -> Room, the entry is reported (the app performs it).
//   FoodMenu    ring of three entries (Meal, Cake, Back); M on Meal or Cake -> Room, the food is reported (the app
//               feeds); M on Back -> ActionMenu with the cursor on Feed.
//   Confirm     the question "hand over?", ring of two entries (No, Yes); M on No -> ActionMenu with the cursor on
//               Daycare; M on Yes -> Room, the choice is reported (the app hands the pet over).
//   Daycare     the scene while the pet is in day care: L, R, M only count for the lock code L, R, M. The complete code
//               reports "pick up" (the app decides), the first wrong press reports "wrong" at once; after both the code
//               is back at 0. The screen stays Daycare (the app shows a result picture through ResultShown).
//   Result      the result picture of an action (eating, bath, medicine, refusal, remaining day care time) is on; L, M, R
//               and Hold L+R do nothing; ResultDone (the app reports the end of the picture) -> Room, or -> Daycare while
//               the pet is in day care.
//   DisplayOff  L, M, R and Wake -> Room (pet present), Daycare (pet in day care) or EggSelect with the egg cursor kept
//               (no pet). The press does nothing else (it does not count for the lock code); the code is back at 0.
//   every screen except DisplayOff: IdleTimeout -> DisplayOff (the screen is not remembered).
//   LifeStarted a life was started from outside (console command start/reset): EggSelect -> pet starts as
//               the selected egg, Room; DisplayOff -> the pet starts (kept species, or the selected egg
//               without a pet), the screen stays DisplayOff; every other screen -> the pet starts anew with its
//               species, Room. A new life is never in day care.
//   DaycareStarted / DaycareEnded  the game core changed the day care mode (hand-over by the buttons or the console,
//               pick-up, maximum duration; reported by the app): the machine remembers "in day care" (only these two
//               events set and clear it, and a new life or a reset clears it). DaycareStarted: Room, Status, ActionMenu,
//               FoodMenu, Confirm, Result -> Daycare (code 0); DaycareEnded: Daycare, Result -> Room. With the display
//               off only the flag changes and the screen stays DisplayOff.
// Everything not listed has no effect (Result::any() is false); Hold L+R and ResultDone do nothing in Daycare.
#pragma once

#include <cstdint>

#include "src/core/pet/pet.h"
#include "src/core/ui/ring_menu.h"
#include "src/visu/image_id.h"

namespace ui {

enum class Screen : uint8_t { EggSelect, Room, Status, ActionMenu, FoodMenu, Confirm, Daycare, Result, DisplayOff, DifficultyMenu, ResetConfirm };

// What the app feeds in: the three presses, the hold of L+R (5 s, from input::HoldDetector: opens the difficulty ring), the
// idle timeout (no press for the idle time), a wake without a press (serial input, wake timer), a life
// that was started from outside (console command start/reset; the app has seen it in Console::lifeCount()),
// the two ends of the result picture: ResultShown (an action started a result picture, Room -> Result)
// and ResultDone (the picture is over, Result -> Room), and the two changes of the day care mode seen in the game core
// (DaycareStarted: the pet was handed over; DaycareEnded: it is back, by pick-up or the maximum duration); and the three events of
// the reset: HoldLRLong (L+R held for 6 s, the question), HoldM (M held for 6 s in the question: the reset) and ResetTimeout (the question
// has waited too long for M; the app decides, see app.cpp).
enum class Event : uint8_t {
    L, M, R, HoldLR, IdleTimeout, Wake, LifeStarted, ResultShown, ResultDone, DaycareStarted, DaycareEnded, HoldLRLong, HoldM, ResetTimeout
};

// The difficulty grades in ring order of the difficulty menu (the same order as visu::Difficulty). The game core knows them as levels
// (tama::game: 0 Normal, 1 Schwer, 2 Ultra, kLevelEasy = 4 Leicht).
enum class Difficulty : uint8_t { Easy, Normal, Hard, Ultra };
constexpr uint8_t kDifficultyCount = 4;
// Ring of the difficulty menu: the four grades and Back (cursor positions).
constexpr uint8_t kDifficultyRingCount = 5;
constexpr uint8_t kDifficultyBack = 4;

// The level of the game core of a grade, and the grade of a level (an unknown level counts as Normal).
int levelOf(Difficulty difficulty);
Difficulty difficultyOfLevel(int level);
// "easy", "normal", "hard", "ultra" (log lines).
const char* difficultyName(Difficulty difficulty);

// The entries of the action menu, in ring order. The values are the cursor positions.
enum class MenuItem : uint8_t { Play, Feed, Clean, Bath, Medicine, Daycare, Back };
constexpr uint8_t kMenuItemCount = 7;

// The entries of the food menu (the meal depends on the species, the ring is the same for all), in ring order.
enum class FoodItem : uint8_t { Meal, Cake, Back };
constexpr uint8_t kFoodItemCount = 3;

// The entries of the day care question, in ring order.
enum class ConfirmItem : uint8_t { No, Yes };
constexpr uint8_t kConfirmItemCount = 2;

// The length of the lock code (L, R, M).
constexpr uint8_t kCodeLength = 3;

// The picture of a menu entry (MENU_PLAY .. MENU_BACK of visu/image_id.h).
visu::ImageId menuImage(MenuItem item);

// What one handle() call changed.
struct Result {
    bool screenChanged = false;     // the screen is a different one
    bool selectionChanged = false;  // a ring cursor moved (egg selection, action menu, food menu, day care question)
    bool petChanged = false;        // the pet was started (anew) or removed
    bool woke = false;              // the display is on again (DisplayOff left)
    bool menuItemChosen = false;    // M on a menu entry that the app performs (not Feed, Daycare, Back: they open or close a view)
    MenuItem chosenItem = MenuItem::Play;  // the entry; valid only with menuItemChosen
    bool lightToggle = false;       // R in the room: the app toggles the lamp
    bool foodChosen = false;        // M on Meal or Cake in the food menu (the app feeds)
    FoodItem food = FoodItem::Meal;  // Meal or Cake; valid only with foodChosen
    bool daycareChosen = false;     // M on Yes in the day care question (the app hands the pet over)
    bool pickupRequested = false;   // the lock code was entered completely (the app decides whether the pet is picked up)
    bool codeWrong = false;         // the first wrong press of the lock code (the code is back at 0)
    bool codeChanged = false;       // every press of the lock code (right or wrong): counts as a change
    bool difficultyChosen = false;  // M on a grade of the difficulty ring: the app writes it down (Machine::difficulty() is the new grade)
    bool any() const {
        return screenChanged || selectionChanged || petChanged || woke || menuItemChosen || lightToggle || foodChosen || daycareChosen ||
               pickupRequested || codeWrong || codeChanged || difficultyChosen;
    }
};

class Machine {
public:
    static constexpr uint8_t kEggCount = 3;  // cat, dog, owl: the cursor index is the pet::Species value

    // Starts on EggSelect with the cursor on the cat; removes the pet (reset). The pet must outlive the machine.
    explicit Machine(pet::Pet& pet);

    Result handle(Event event);

    // The device starts with a life that was loaded from the save data (not an event: it replaces the start on the egg selection):
    // the pet exists as <species> (a fresh model, stage Egg and state Egg: the app sets the picture from the game core), the screen
    // is the room or, with inDaycare, the day care scene (code 0), the egg cursor stands on the species. A life at its end is shown in
    // the room as well (the app sets the ghost or the angel). Call it on a machine that has just been created.
    void restore(pet::Species species, bool inDaycare);

    // The grade that holds for the eggs chosen from now on (Normal at the start; the app sets the stored one at the boot). The difficulty
    // ring opens on it and M on a grade changes it; a reset does not.
    Difficulty difficulty() const { return difficulty_; }
    void setDifficulty(Difficulty difficulty) { difficulty_ = difficulty; }

    // The running life has a day care (false on the grade Easy): the action menu has all seven entries (true, the start value) or six, without
    // Daycare. Call it when a life starts or is loaded; the cursor of the menu goes back to Play.
    void setDaycareOffered(bool offered);
    bool daycareOffered() const { return daycareOffered_; }

    // The hold of L+R for 6 s would open the reset question now: the screen is the room and a pet exists. For the app, which shows the
    // progress of the hold before the machine gets the event.
    bool resetPossible() const { return screen_ == Screen::Room && pet_.hasPet(); }

    Screen screen() const { return screen_; }
    // The egg under the cursor (kept while the display is off).
    pet::Species selectedEgg() const { return static_cast<pet::Species>(eggs_.cursor()); }
    // The entry of the difficulty ring under the cursor: 0..3 the grades (Difficulty), kDifficultyBack (4) Back.
    uint8_t difficultyCursor() const { return difficultyRing_.cursor(); }
    // The menu entry under the cursor (the cursor goes back to Play when the menu is opened from the room). Without Daycare in the menu
    // the last entry is Back.
    MenuItem menuItem() const {
        const uint8_t cursor = menu_.cursor();
        return (!daycareOffered_ && cursor >= static_cast<uint8_t>(MenuItem::Daycare)) ? MenuItem::Back : static_cast<MenuItem>(cursor);
    }
    // The food menu entry under the cursor (Meal when the food menu is opened).
    FoodItem foodItem() const { return static_cast<FoodItem>(food_.cursor()); }
    // The day care question entry under the cursor (No when the question is opened).
    ConfirmItem confirmItem() const { return static_cast<ConfirmItem>(confirm_.cursor()); }
    // Steps of the lock code entered so far, 0..kCodeLength-1 (0 outside the day care scene).
    uint8_t codeProgress() const { return code_; }
    // The pet is in day care (set by DaycareStarted, cleared by DaycareEnded, a new life and a reset).
    bool inDaycare() const { return daycare_; }
    // Node name of the state machine diagram: "EGG_CAT", "EGG_DOG", "EGG_OWL" (EggSelect), "ROOM", "STATUS", "RESULT",
    // "MENU_PLAY", "MENU_FEED", "MENU_CLEAN", "MENU_BATH", "MENU_MEDICINE", "MENU_DAYCARE", "MENU_BACK" (ActionMenu),
    // "MENU_FOOD_MEAL", "MENU_FOOD_CAKE", "MENU_FOOD_BACK" (FoodMenu), "MENU_CONFIRM_NO", "MENU_CONFIRM_YES" (Confirm),
    // "DIFF_EASY", "DIFF_NORMAL", "DIFF_HARD", "DIFF_ULTRA", "DIFF_BACK" (DifficultyMenu), "RESET_CONFIRM", "DAYCARE" or "DISPLAY_OFF".
    const char* screenName() const;

private:
    RingMenu& ring();  // the ring of the current screen (the menu ring for screens without a ring)

    pet::Pet& pet_;
    Screen screen_ = Screen::EggSelect;
    RingMenu eggs_{kEggCount};
    RingMenu menu_{kMenuItemCount};
    RingMenu food_{kFoodItemCount};
    RingMenu confirm_{kConfirmItemCount};
    RingMenu difficultyRing_{kDifficultyRingCount};
    Difficulty difficulty_ = Difficulty::Normal;
    bool daycareOffered_ = true;  // the action menu has the entry Daycare
    bool daycare_ = false;  // the pet is in day care
    uint8_t code_ = 0;      // steps of the lock code entered
};

}  // namespace ui
