// Screen state machine of the UI (namespace ui), PoC 5: egg selection, room, status view, action menu, food menu, day care
// question, day care scene (lock code), result picture and display off. Platform neutral (no Arduino/IDF, no heap, no
// exceptions); tested on the PC in //tools/fw:test.
//
// The app turns buttons and timers into Events and calls handle(); the machine changes the screen
// and the pet model (pet::Pet) and reports what changed, so the app logs and updates visu only
// then. The pet itself runs independently of the UI (the app sets its stage and state from the game
// core after every game minute, see pet/from_game.h); the machine only starts and resets it.
//
// The behaviour is a table (screen x event x condition -> action, target screen) in machine.cpp,
// written to be read against the state machine diagram tools/html-helper/poc5_state_machine.md.
// Summary:
//   EggSelect   ring of three eggs (cat, dog, owl); L previous, R next, M starts the pet -> Room.
//   Room        L -> Status and M -> ActionMenu (cursor on Play), both only while the pet lives (not
//               at its end); R (only while the pet lives) stays in Room and reports "toggle the lamp"
//               (Result::lightToggle); Hold L+R resets (no pet, EggSelect on the cat), only at the end
//               of the pet; ResultShown -> Result.
//   Status      L, M, R -> Room.
//   ActionMenu  ring of seven entries (Play, Feed, Clean, Bath, Medicine, Daycare, Back); L previous, R next;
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

enum class Screen : uint8_t { EggSelect, Room, Status, ActionMenu, FoodMenu, Confirm, Daycare, Result, DisplayOff };

// What the app feeds in: the three presses, the hold of L+R (5 s, from input::HoldDetector), the
// idle timeout (no press for the idle time), a wake without a press (serial input, wake timer), a life
// that was started from outside (console command start/reset; the app has seen it in Console::lifeCount()),
// the two ends of the result picture: ResultShown (an action started a result picture, Room -> Result)
// and ResultDone (the picture is over, Result -> Room), and the two changes of the day care mode seen in the game core
// (DaycareStarted: the pet was handed over; DaycareEnded: it is back, by pick-up or the maximum duration).
enum class Event : uint8_t { L, M, R, HoldLR, IdleTimeout, Wake, LifeStarted, ResultShown, ResultDone, DaycareStarted, DaycareEnded };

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

// The picture of a menu entry (MENU_PLAY .. MENU_BACK of visu/image_id.h). Daycare shows MENU_BACK until visu has a
// MENU_DAYCARE (ordered from the graphics developer).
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
    bool any() const {
        return screenChanged || selectionChanged || petChanged || woke || menuItemChosen || lightToggle || foodChosen || daycareChosen ||
               pickupRequested || codeWrong || codeChanged;
    }
};

class Machine {
public:
    static constexpr uint8_t kEggCount = 3;  // cat, dog, owl: the cursor index is the pet::Species value

    // Starts on EggSelect with the cursor on the cat; removes the pet (reset). The pet must outlive the machine.
    explicit Machine(pet::Pet& pet);

    Result handle(Event event);

    Screen screen() const { return screen_; }
    // The egg under the cursor (kept while the display is off).
    pet::Species selectedEgg() const { return static_cast<pet::Species>(eggs_.cursor()); }
    // The menu entry under the cursor (the cursor goes back to Play when the menu is opened from the room).
    MenuItem menuItem() const { return static_cast<MenuItem>(menu_.cursor()); }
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
    // "DAYCARE" or "DISPLAY_OFF".
    const char* screenName() const;

private:
    RingMenu& ring();  // the ring of the current screen (the menu ring for screens without a ring)

    pet::Pet& pet_;
    Screen screen_ = Screen::EggSelect;
    RingMenu eggs_{kEggCount};
    RingMenu menu_{kMenuItemCount};
    RingMenu food_{kFoodItemCount};
    RingMenu confirm_{kConfirmItemCount};
    bool daycare_ = false;  // the pet is in day care
    uint8_t code_ = 0;      // steps of the lock code entered
};

}  // namespace ui
