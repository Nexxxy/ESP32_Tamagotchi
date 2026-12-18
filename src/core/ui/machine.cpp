// Screen state machine of the UI (see machine.h).
#include "src/core/ui/machine.h"

namespace ui {

namespace {

// Condition of a table row, checked against the pet at the time of the event.
enum class Cond : uint8_t {
    Always,   // no condition
    Alive,    // a pet exists and is not at its end (ghost, angel)
    Ended,    // a pet exists and is at its end
    HasPet,   // a pet exists (alive or ended)
    NoPet     // no pet
};

// What a row does besides changing the screen.
enum class Action : uint8_t {
    None,
    CursorPrev,      // L in a ring: previous entry (EggSelect: egg, ActionMenu: menu entry)
    CursorNext,      // R in a ring: next entry
    StartPet,        // start the pet as the selected egg
    RestartPet,      // start the pet anew with its species (the selected egg if there is no pet)
    OpenMenu,       // action menu opens with the cursor on Play
    SelectMenuItem,  // M in the action menu: report the entry (nothing for Back)
    ToggleLight,     // R in the room: report that the lamp is to be toggled
    ResetPet,        // remove the pet, egg selection on the cat
    WakeUp           // the display is on again
};

struct Row {
    Screen from;
    Event event;
    Cond cond;
    Action action;
    Screen to;
};

// THE TABLE. Read it against the diagram tools/html-helper/poc4_state_machine.md (transitions by
// screen, ring entries EGG_CAT/DOG/OWL and MENU_PLAY..MENU_BACK are one row each here because the
// cursor is the position in the ring). The first row that matches screen, event and condition wins;
// an event without a matching row does nothing.
constexpr Row kRows[] = {
    // from              event               condition     action                   to
    // egg selection (diagram: EGG_CAT, EGG_DOG, EGG_OWL)
    {Screen::EggSelect,  Event::L,           Cond::Always, Action::CursorPrev,      Screen::EggSelect},
    {Screen::EggSelect,  Event::R,           Cond::Always, Action::CursorNext,      Screen::EggSelect},
    {Screen::EggSelect,  Event::M,           Cond::Always, Action::StartPet,        Screen::Room},
    {Screen::EggSelect,  Event::IdleTimeout, Cond::Always, Action::None,            Screen::DisplayOff},
    {Screen::EggSelect,  Event::LifeStarted, Cond::Always, Action::StartPet,        Screen::Room},
    // room (diagram: ROOM)
    {Screen::Room,       Event::L,           Cond::Alive,  Action::None,            Screen::Status},
    {Screen::Room,       Event::M,           Cond::Alive,  Action::OpenMenu,        Screen::ActionMenu},
    {Screen::Room,       Event::R,           Cond::Alive,  Action::ToggleLight,     Screen::Room},
    {Screen::Room,       Event::HoldLR,      Cond::Ended,  Action::ResetPet,        Screen::EggSelect},
    {Screen::Room,       Event::ResultShown, Cond::Always, Action::None,            Screen::Result},
    {Screen::Room,       Event::IdleTimeout, Cond::Always, Action::None,            Screen::DisplayOff},
    {Screen::Room,       Event::LifeStarted, Cond::Always, Action::RestartPet,      Screen::Room},
    // result picture (diagram: RESULT): L, M, R and Hold L+R have no row, so they do nothing; the app reports the end
    {Screen::Result,     Event::ResultDone,  Cond::Always, Action::None,            Screen::Room},
    {Screen::Result,     Event::IdleTimeout, Cond::Always, Action::None,            Screen::DisplayOff},
    {Screen::Result,     Event::LifeStarted, Cond::Always, Action::RestartPet,      Screen::Room},
    // status view (diagram: STATUS): every press goes back
    {Screen::Status,     Event::L,           Cond::Always, Action::None,            Screen::Room},
    {Screen::Status,     Event::M,           Cond::Always, Action::None,            Screen::Room},
    {Screen::Status,     Event::R,           Cond::Always, Action::None,            Screen::Room},
    {Screen::Status,     Event::IdleTimeout, Cond::Always, Action::None,            Screen::DisplayOff},
    {Screen::Status,     Event::LifeStarted, Cond::Always, Action::RestartPet,      Screen::Room},
    // action menu (diagram: MENU_PLAY .. MENU_BACK)
    {Screen::ActionMenu, Event::L,           Cond::Always, Action::CursorPrev,      Screen::ActionMenu},
    {Screen::ActionMenu, Event::R,           Cond::Always, Action::CursorNext,      Screen::ActionMenu},
    {Screen::ActionMenu, Event::M,           Cond::Always, Action::SelectMenuItem,  Screen::Room},
    {Screen::ActionMenu, Event::IdleTimeout, Cond::Always, Action::None,            Screen::DisplayOff},
    {Screen::ActionMenu, Event::LifeStarted, Cond::Always, Action::RestartPet,      Screen::Room},
    // display off (diagram: DISPLAY_OFF): a press only wakes; Wake is the wake without a press; a life started
    // from outside starts the pet but the display stays off
    {Screen::DisplayOff, Event::LifeStarted, Cond::Always, Action::RestartPet,      Screen::DisplayOff},
    {Screen::DisplayOff, Event::L,           Cond::HasPet, Action::WakeUp,          Screen::Room},
    {Screen::DisplayOff, Event::L,           Cond::NoPet,  Action::WakeUp,          Screen::EggSelect},
    {Screen::DisplayOff, Event::M,           Cond::HasPet, Action::WakeUp,          Screen::Room},
    {Screen::DisplayOff, Event::M,           Cond::NoPet,  Action::WakeUp,          Screen::EggSelect},
    {Screen::DisplayOff, Event::R,           Cond::HasPet, Action::WakeUp,          Screen::Room},
    {Screen::DisplayOff, Event::R,           Cond::NoPet,  Action::WakeUp,          Screen::EggSelect},
    {Screen::DisplayOff, Event::Wake,        Cond::HasPet, Action::WakeUp,          Screen::Room},
    {Screen::DisplayOff, Event::Wake,        Cond::NoPet,  Action::WakeUp,          Screen::EggSelect},
};

bool holds(Cond cond, const pet::Pet& pet) {
    switch (cond) {
        case Cond::Always: return true;
        case Cond::Alive: return pet.hasPet() && !pet.ended();
        case Cond::Ended: return pet.ended();
        case Cond::HasPet: return pet.hasPet();
        case Cond::NoPet: return !pet.hasPet();
    }
    return false;
}

}  // namespace

visu::ImageId menuImage(MenuItem item) {
    switch (item) {
        case MenuItem::Play: return visu::ImageId::MENU_PLAY;
        case MenuItem::Feed: return visu::ImageId::MENU_FEED;
        case MenuItem::Clean: return visu::ImageId::MENU_CLEAN;
        case MenuItem::Bath: return visu::ImageId::MENU_BATH;
        case MenuItem::Medicine: return visu::ImageId::MENU_MEDICINE;
        case MenuItem::Back: return visu::ImageId::MENU_BACK;
    }
    return visu::ImageId::MENU_BACK;
}

Machine::Machine(pet::Pet& pet) : pet_(pet) { pet_.reset(); }

Result Machine::handle(Event event) {
    Result result;
    for (const Row& row : kRows) {
        if (row.from != screen_ || row.event != event || !holds(row.cond, pet_)) continue;
        RingMenu& ring = screen_ == Screen::EggSelect ? eggs_ : menu_;  // the ring of the screen the row is in
        switch (row.action) {
            case Action::None: break;
            case Action::CursorPrev:
                ring.prev();
                result.selectionChanged = true;
                break;
            case Action::CursorNext:
                ring.next();
                result.selectionChanged = true;
                break;
            case Action::StartPet:
                pet_.start(selectedEgg());
                result.petChanged = true;
                break;
            case Action::RestartPet:
                pet_.start(pet_.hasPet() ? pet_.species() : selectedEgg());
                result.petChanged = true;
                break;
            case Action::OpenMenu: menu_.setCursor(static_cast<uint8_t>(MenuItem::Play)); break;
            case Action::SelectMenuItem:
                if (menuItem() != MenuItem::Back) {
                    result.menuItemChosen = true;
                    result.chosenItem = menuItem();
                }
                break;
            case Action::ToggleLight: result.lightToggle = true; break;
            case Action::ResetPet:
                pet_.reset();
                eggs_.setCursor(0);  // back on the cat
                result.petChanged = true;
                result.selectionChanged = true;
                break;
            case Action::WakeUp: result.woke = true; break;
        }
        result.screenChanged = row.to != screen_;
        screen_ = row.to;
        break;
    }
    return result;
}

const char* Machine::screenName() const {
    switch (screen_) {
        case Screen::Room: return "ROOM";
        case Screen::Status: return "STATUS";
        case Screen::Result: return "RESULT";
        case Screen::DisplayOff: return "DISPLAY_OFF";
        case Screen::EggSelect:
            switch (selectedEgg()) {
                case pet::Species::Cat: return "EGG_CAT";
                case pet::Species::Dog: return "EGG_DOG";
                case pet::Species::Owl: return "EGG_OWL";
            }
            return "?";
        case Screen::ActionMenu:
            switch (menuItem()) {
                case MenuItem::Play: return "MENU_PLAY";
                case MenuItem::Feed: return "MENU_FEED";
                case MenuItem::Clean: return "MENU_CLEAN";
                case MenuItem::Bath: return "MENU_BATH";
                case MenuItem::Medicine: return "MENU_MEDICINE";
                case MenuItem::Back: return "MENU_BACK";
            }
            return "?";
    }
    return "?";
}

}  // namespace ui
