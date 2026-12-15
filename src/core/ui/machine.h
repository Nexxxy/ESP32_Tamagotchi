// Screen state machine of the UI (namespace ui), PoC 1: two screens, egg selection and room.
// Platform neutral (no Arduino/IDF, no heap, no exceptions); tested on the PC in //tools/fw:test.
//
// The app turns buttons and timers into Events and calls handle(); the machine changes the
// screen and the pet model (pet::Pet) and reports what changed, so the app logs and updates visu
// only then. Behaviour (state machine tools/html-helper/poc1_state_machine.md):
//   EggSelect  ring of three eggs (cat, dog, owl), start on the cat; R next, L previous, M picks
//              the egg: the pet starts as an egg and the screen changes to Room.
//              Hold L+R and Tick do nothing here.
//   Room       Tick: one step of the pet; L, M, R do nothing; Hold L+R resets, but only when the
//              pet is at its end (ghost or angel): no pet, back to EggSelect with the cat.
//
// This is a plain switch on purpose: with two screens a table would be more code than logic. It
// becomes table driven (screen x event) in PoC 2, when the action menu and more screens come.
#pragma once

#include <cstdint>

#include "src/core/pet/pet.h"
#include "src/core/ui/ring_menu.h"

namespace ui {

enum class Screen : uint8_t { EggSelect, Room };

// What the app feeds in: the three presses, the hold of L+R (5 s, from input::HoldDetector) and
// the game tick (PoC 1: every 5 s).
enum class Event : uint8_t { L, M, R, HoldLR, Tick };

// What one handle() call changed.
struct Result {
    bool screenChanged = false;     // the screen is a different one
    bool selectionChanged = false;  // the egg cursor moved (EggSelect)
    bool petChanged = false;        // the pet was started, stepped or removed
    bool any() const { return screenChanged || selectionChanged || petChanged; }
};

class Machine {
public:
    static constexpr uint8_t kEggCount = 3;  // cat, dog, owl: the cursor index is the pet::Species value

    // Starts on EggSelect with the cursor on the cat; removes the pet (reset). The pet must outlive the machine.
    explicit Machine(pet::Pet& pet);

    Result handle(Event event);

    Screen screen() const { return screen_; }
    // The egg under the cursor.
    pet::Species selectedEgg() const { return static_cast<pet::Species>(eggs_.cursor()); }
    // Node name of the state machine diagram: "EGG_CAT", "EGG_DOG", "EGG_OWL" (EggSelect) or "ROOM".
    const char* screenName() const;

private:
    pet::Pet& pet_;
    Screen screen_ = Screen::EggSelect;
    RingMenu eggs_{kEggCount};
};

}  // namespace ui
