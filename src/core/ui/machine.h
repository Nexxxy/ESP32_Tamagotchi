// Screen state machine of the UI (namespace ui), PoC 4: egg selection, room, status view, action
// menu, result picture and display off. Platform neutral (no Arduino/IDF, no heap, no exceptions); tested on the PC
// in //tools/fw:test.
//
// The app turns buttons and timers into Events and calls handle(); the machine changes the screen
// and the pet model (pet::Pet) and reports what changed, so the app logs and updates visu only
// then. The pet itself runs independently of the UI (the app sets its stage and state from the game
// core after every game minute, see pet/from_game.h); the machine only starts and resets it.
//
// The behaviour is a table (screen x event x condition -> action, target screen) in machine.cpp,
// written to be read against the state machine diagram tools/html-helper/poc4_state_machine.md.
// Summary:
//   EggSelect   ring of three eggs (cat, dog, owl); L previous, R next, M starts the pet -> Room.
//   Room        L -> Status and M -> ActionMenu (cursor on Play), both only while the pet lives (not
//               at its end); R (only while the pet lives) stays in Room and reports "toggle the lamp"
//               (Result::lightToggle); Hold L+R resets (no pet, EggSelect on the cat), only at the end
//               of the pet; ResultShown -> Result.
//   Status      L, M, R -> Room.
//   ActionMenu  ring of six entries (Play, Feed, Clean, Bath, Medicine, Back); L previous, R next;
//               M on an entry -> Room, the entry is reported (the app performs it); M on Back -> Room.
//   Result      the result picture of an action (eating, bath, medicine, refusal) is on; L, M, R and
//               Hold L+R do nothing; ResultDone (the app reports the end of the picture) -> Room.
//   DisplayOff  L, M, R and Wake -> Room (pet present) or EggSelect with the egg cursor kept (no
//               pet). The press does nothing else.
//   every screen except DisplayOff: IdleTimeout -> DisplayOff (the screen is not remembered).
//   LifeStarted a life was started from outside (console command start/reset): EggSelect -> pet starts as
//               the selected egg, Room; DisplayOff -> the pet starts (kept species, or the selected egg
//               without a pet), the screen stays DisplayOff; Room, Status, ActionMenu, Result -> the pet
//               starts anew with its species, Room.
// Everything not listed has no effect (Result::any() is false).
#pragma once

#include <cstdint>

#include "src/core/pet/pet.h"
#include "src/core/ui/ring_menu.h"
#include "src/visu/image_id.h"

namespace ui {

enum class Screen : uint8_t { EggSelect, Room, Status, ActionMenu, Result, DisplayOff };

// What the app feeds in: the three presses, the hold of L+R (5 s, from input::HoldDetector), the
// idle timeout (no press for the idle time), a wake without a press (serial input, wake timer), a life
// that was started from outside (console command start/reset; the app has seen it in Console::lifeCount()),
// and the two ends of the result picture: ResultShown (an action started a result picture, Room -> Result)
// and ResultDone (the picture is over, Result -> Room).
enum class Event : uint8_t { L, M, R, HoldLR, IdleTimeout, Wake, LifeStarted, ResultShown, ResultDone };

// The entries of the action menu, in ring order. The values are the cursor positions.
enum class MenuItem : uint8_t { Play, Feed, Clean, Bath, Medicine, Back };
constexpr uint8_t kMenuItemCount = 6;

// The picture of a menu entry (MENU_PLAY .. MENU_BACK of visu/image_id.h).
visu::ImageId menuImage(MenuItem item);

// What one handle() call changed.
struct Result {
    bool screenChanged = false;     // the screen is a different one
    bool selectionChanged = false;  // a ring cursor moved (egg selection or action menu)
    bool petChanged = false;        // the pet was started (anew) or removed
    bool woke = false;              // the display is on again (DisplayOff left)
    bool menuItemChosen = false;    // M on a menu entry other than Back (the app performs the action)
    MenuItem chosenItem = MenuItem::Play;  // the entry; valid only with menuItemChosen
    bool lightToggle = false;       // R in the room: the app toggles the lamp
    bool any() const { return screenChanged || selectionChanged || petChanged || woke || menuItemChosen || lightToggle; }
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
    // The menu entry under the cursor (the cursor goes back to Play when the menu is opened).
    MenuItem menuItem() const { return static_cast<MenuItem>(menu_.cursor()); }
    // Node name of the state machine diagram: "EGG_CAT", "EGG_DOG", "EGG_OWL" (EggSelect), "ROOM", "STATUS", "RESULT",
    // "MENU_PLAY", "MENU_FEED", "MENU_CLEAN", "MENU_BATH", "MENU_MEDICINE", "MENU_BACK" (ActionMenu) or "DISPLAY_OFF".
    const char* screenName() const;

private:
    pet::Pet& pet_;
    Screen screen_ = Screen::EggSelect;
    RingMenu eggs_{kEggCount};
    RingMenu menu_{kMenuItemCount};
};

}  // namespace ui
