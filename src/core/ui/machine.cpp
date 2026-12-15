// Screen state machine of the UI (see machine.h).
#include "src/core/ui/machine.h"

namespace ui {

Machine::Machine(pet::Pet& pet) : pet_(pet) { pet_.reset(); }

Result Machine::handle(Event event) {
    Result result;
    switch (screen_) {
        case Screen::EggSelect:
            switch (event) {
                case Event::L:
                    eggs_.prev();
                    result.selectionChanged = true;
                    break;
                case Event::R:
                    eggs_.next();
                    result.selectionChanged = true;
                    break;
                case Event::M:
                    pet_.start(selectedEgg());
                    screen_ = Screen::Room;
                    result.screenChanged = true;
                    result.petChanged = true;
                    break;
                case Event::HoldLR:
                case Event::Tick: break;  // nothing in the egg selection
            }
            break;
        case Screen::Room:
            switch (event) {
                case Event::Tick: result.petChanged = pet_.step(); break;
                case Event::HoldLR:
                    if (pet_.ended()) {  // PoC reset: only at the end of the pet
                        pet_.reset();
                        eggs_.setCursor(0);
                        screen_ = Screen::EggSelect;
                        result.screenChanged = true;
                        result.selectionChanged = true;
                        result.petChanged = true;
                    }
                    break;
                case Event::L:
                case Event::M:
                case Event::R: break;  // no action menu in PoC 1
            }
            break;
    }
    return result;
}

const char* Machine::screenName() const {
    if (screen_ == Screen::Room) return "ROOM";
    switch (selectedEgg()) {
        case pet::Species::Cat: return "EGG_CAT";
        case pet::Species::Dog: return "EGG_DOG";
        case pet::Species::Owl: return "EGG_OWL";
    }
    return "?";
}

}  // namespace ui
