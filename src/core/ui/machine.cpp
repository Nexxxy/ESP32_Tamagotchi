// Screen state machine of the UI (see machine.h).
#include "src/core/ui/machine.h"

#include "src/core/game/game.h"

namespace ui {

namespace {

// Condition of a table row, checked against the pet, the cursors and the day care flag at the time of the event.
enum class Cond : uint8_t {
    Always,      // no condition
    Alive,       // a pet exists and is not at its end (ghost, angel)
    Ended,       // a pet exists and is at its end
    HasPet,      // a pet exists (alive or ended)
    NoPet,       // no pet
    OnFeed,      // action menu: the cursor is on Feed
    OnDaycare,   // action menu: the cursor is on Daycare
    OnBack,      // action menu or food menu: the cursor is on Back
    OnNo,        // day care question: the cursor is on No
    InDaycare,   // the pet is in day care
    OnOwl,       // egg selection: the cursor is on the owl egg (the hidden difficulty menu)
    OnDiffBack   // difficulty ring: the cursor is on Back
};

// What a row does besides changing the screen.
enum class Action : uint8_t {
    None,
    CursorPrev,       // L in a ring: previous entry (egg selection, action menu, food menu, day care question)
    CursorNext,       // R in a ring: next entry
    StartPet,         // start the pet as the selected egg
    RestartPet,       // start the pet anew with its species (the selected egg if there is no pet); a new life is not in day care
    OpenMenu,         // action menu opens with the cursor on Play
    SelectMenuItem,   // M in the action menu: report the entry
    OpenFood,         // food menu opens with the cursor on Meal
    OpenConfirm,      // day care question opens with the cursor on No
    MenuOnFeed,       // back to the action menu with the cursor on Feed (from the food menu)
    MenuOnDaycare,    // back to the action menu with the cursor on Daycare (from the day care question)
    SelectFood,       // M in the food menu: report Meal or Cake
    SelectConfirm,    // M on Yes in the day care question: report the hand-over
    ToggleLight,      // R in the room: report that the lamp is to be toggled
    ResetPet,         // remove the pet, egg selection on the cat; clears day care (the difficulty stays)
    WakeUp,           // the display is on again
    DaycareOn,        // the pet is in day care, lock code at 0
    DaycareOff,       // the pet is out of day care
    CodeStep,         // L, R or M in the day care scene: one step of the lock code
    OpenDifficulty,   // difficulty ring opens with the cursor on the valid grade
    SelectDifficulty  // M on a grade: take it over and report it
};

struct Row {
    Screen from;
    Event event;
    Cond cond;
    Action action;
    Screen to;
};

// THE TABLE. Read it against the diagram tools/html-helper/poc6_state_machine.md (transitions by
// screen, ring entries EGG_CAT/DOG/OWL, MENU_PLAY..MENU_BACK, MENU_FOOD_*, MENU_CONFIRM_* and DIFF_* are one row each here because
// the cursor is the position in the ring). The first row that matches screen, event and condition wins, so the
// special rows (cursor, InDaycare) stand before the general ones; an event without a matching row does nothing.
constexpr Row kRows[] = {
    // from              event                    condition        action                   to
    // egg selection (diagram: EGG_CAT, EGG_DOG, EGG_OWL); Hold L+R on the owl egg opens the hidden difficulty ring
    {Screen::EggSelect,  Event::L,                Cond::Always,    Action::CursorPrev,      Screen::EggSelect},
    {Screen::EggSelect,  Event::R,                Cond::Always,    Action::CursorNext,      Screen::EggSelect},
    {Screen::EggSelect,  Event::M,                Cond::Always,    Action::StartPet,        Screen::Room},
    {Screen::EggSelect,  Event::HoldLR,           Cond::OnOwl,     Action::OpenDifficulty,  Screen::DifficultyMenu},
    {Screen::EggSelect,  Event::IdleTimeout,      Cond::Always,    Action::None,            Screen::DisplayOff},
    {Screen::EggSelect,  Event::LifeStarted,      Cond::Always,    Action::StartPet,        Screen::Room},
    // difficulty ring (diagram: DIFF_EASY .. DIFF_ULTRA, DIFF_BACK): a grade is taken over, Back leaves it; both lead to the owl egg
    {Screen::DifficultyMenu, Event::L,            Cond::Always,    Action::CursorPrev,      Screen::DifficultyMenu},
    {Screen::DifficultyMenu, Event::R,            Cond::Always,    Action::CursorNext,      Screen::DifficultyMenu},
    {Screen::DifficultyMenu, Event::M,            Cond::OnDiffBack, Action::None,           Screen::EggSelect},
    {Screen::DifficultyMenu, Event::M,            Cond::Always,    Action::SelectDifficulty, Screen::EggSelect},
    {Screen::DifficultyMenu, Event::IdleTimeout,  Cond::Always,    Action::None,            Screen::DisplayOff},
    {Screen::DifficultyMenu, Event::LifeStarted,  Cond::Always,    Action::StartPet,        Screen::Room},
    // room (diagram: ROOM); Hold L+R for 6 s asks the reset question, with a pet (also at its end)
    {Screen::Room,       Event::L,                Cond::Alive,     Action::None,            Screen::Status},
    {Screen::Room,       Event::M,                Cond::Alive,     Action::OpenMenu,        Screen::ActionMenu},
    {Screen::Room,       Event::R,                Cond::Alive,     Action::ToggleLight,     Screen::Room},
    {Screen::Room,       Event::HoldLRLong,       Cond::HasPet,    Action::None,            Screen::ResetConfirm},
    {Screen::Room,       Event::ResultShown,      Cond::Always,    Action::None,            Screen::Result},
    {Screen::Room,       Event::DaycareStarted,   Cond::Always,    Action::DaycareOn,       Screen::Daycare},
    {Screen::Room,       Event::IdleTimeout,      Cond::Always,    Action::None,            Screen::DisplayOff},
    {Screen::Room,       Event::LifeStarted,      Cond::Always,    Action::RestartPet,      Screen::Room},
    // reset question (diagram: RESET_CONFIRM): M held for 6 s resets; any press (also M released too early), the timeout and a life
    // started from outside lead back to the room; Hold L+R and the rest of the events do nothing
    {Screen::ResetConfirm, Event::HoldM,          Cond::Always,    Action::ResetPet,        Screen::EggSelect},
    {Screen::ResetConfirm, Event::L,              Cond::Always,    Action::None,            Screen::Room},
    {Screen::ResetConfirm, Event::M,              Cond::Always,    Action::None,            Screen::Room},
    {Screen::ResetConfirm, Event::R,              Cond::Always,    Action::None,            Screen::Room},
    {Screen::ResetConfirm, Event::ResetTimeout,   Cond::Always,    Action::None,            Screen::Room},
    {Screen::ResetConfirm, Event::DaycareStarted, Cond::Always,    Action::DaycareOn,       Screen::Daycare},
    {Screen::ResetConfirm, Event::IdleTimeout,    Cond::Always,    Action::None,            Screen::DisplayOff},
    {Screen::ResetConfirm, Event::LifeStarted,    Cond::Always,    Action::RestartPet,      Screen::Room},
    // result picture (diagram: RESULT): L, M, R and Hold L+R have no row, so they do nothing; the app reports the end
    // (in day care the end goes back to the scene, before the general row)
    {Screen::Result,     Event::ResultDone,       Cond::InDaycare, Action::None,            Screen::Daycare},
    {Screen::Result,     Event::ResultDone,       Cond::Always,    Action::None,            Screen::Room},
    {Screen::Result,     Event::DaycareStarted,   Cond::Always,    Action::DaycareOn,       Screen::Daycare},
    {Screen::Result,     Event::DaycareEnded,     Cond::Always,    Action::DaycareOff,      Screen::Room},
    {Screen::Result,     Event::IdleTimeout,      Cond::Always,    Action::None,            Screen::DisplayOff},
    {Screen::Result,     Event::LifeStarted,      Cond::Always,    Action::RestartPet,      Screen::Room},
    // status view (diagram: STATUS): every press goes back
    {Screen::Status,     Event::L,                Cond::Always,    Action::None,            Screen::Room},
    {Screen::Status,     Event::M,                Cond::Always,    Action::None,            Screen::Room},
    {Screen::Status,     Event::R,                Cond::Always,    Action::None,            Screen::Room},
    {Screen::Status,     Event::DaycareStarted,   Cond::Always,    Action::DaycareOn,       Screen::Daycare},
    {Screen::Status,     Event::IdleTimeout,      Cond::Always,    Action::None,            Screen::DisplayOff},
    {Screen::Status,     Event::LifeStarted,      Cond::Always,    Action::RestartPet,      Screen::Room},
    // action menu (diagram: MENU_PLAY .. MENU_BACK): Feed and Daycare open a view, Back closes the menu, the rest is reported
    {Screen::ActionMenu, Event::L,                Cond::Always,    Action::CursorPrev,      Screen::ActionMenu},
    {Screen::ActionMenu, Event::R,                Cond::Always,    Action::CursorNext,      Screen::ActionMenu},
    {Screen::ActionMenu, Event::M,                Cond::OnFeed,    Action::OpenFood,        Screen::FoodMenu},
    {Screen::ActionMenu, Event::M,                Cond::OnDaycare, Action::OpenConfirm,     Screen::Confirm},
    {Screen::ActionMenu, Event::M,                Cond::OnBack,    Action::None,            Screen::Room},
    {Screen::ActionMenu, Event::M,                Cond::Always,    Action::SelectMenuItem,  Screen::Room},
    {Screen::ActionMenu, Event::DaycareStarted,   Cond::Always,    Action::DaycareOn,       Screen::Daycare},
    {Screen::ActionMenu, Event::IdleTimeout,      Cond::Always,    Action::None,            Screen::DisplayOff},
    {Screen::ActionMenu, Event::LifeStarted,      Cond::Always,    Action::RestartPet,      Screen::Room},
    // food menu (diagram: MENU_FOOD_MEAL, MENU_FOOD_CAKE, MENU_FOOD_BACK)
    {Screen::FoodMenu,   Event::L,                Cond::Always,    Action::CursorPrev,      Screen::FoodMenu},
    {Screen::FoodMenu,   Event::R,                Cond::Always,    Action::CursorNext,      Screen::FoodMenu},
    {Screen::FoodMenu,   Event::M,                Cond::OnBack,    Action::MenuOnFeed,      Screen::ActionMenu},
    {Screen::FoodMenu,   Event::M,                Cond::Always,    Action::SelectFood,      Screen::Room},
    {Screen::FoodMenu,   Event::DaycareStarted,   Cond::Always,    Action::DaycareOn,       Screen::Daycare},
    {Screen::FoodMenu,   Event::IdleTimeout,      Cond::Always,    Action::None,            Screen::DisplayOff},
    {Screen::FoodMenu,   Event::LifeStarted,      Cond::Always,    Action::RestartPet,      Screen::Room},
    // day care question (diagram: MENU_CONFIRM_NO, MENU_CONFIRM_YES)
    {Screen::Confirm,    Event::L,                Cond::Always,    Action::CursorPrev,      Screen::Confirm},
    {Screen::Confirm,    Event::R,                Cond::Always,    Action::CursorNext,      Screen::Confirm},
    {Screen::Confirm,    Event::M,                Cond::OnNo,      Action::MenuOnDaycare,   Screen::ActionMenu},
    {Screen::Confirm,    Event::M,                Cond::Always,    Action::SelectConfirm,   Screen::Room},
    {Screen::Confirm,    Event::DaycareStarted,   Cond::Always,    Action::DaycareOn,       Screen::Daycare},
    {Screen::Confirm,    Event::IdleTimeout,      Cond::Always,    Action::None,            Screen::DisplayOff},
    {Screen::Confirm,    Event::LifeStarted,      Cond::Always,    Action::RestartPet,      Screen::Room},
    // day care scene (diagram: DAYCARE): the three buttons only count for the lock code; Hold L+R and ResultDone have no row
    {Screen::Daycare,    Event::L,                Cond::Always,    Action::CodeStep,        Screen::Daycare},
    {Screen::Daycare,    Event::M,                Cond::Always,    Action::CodeStep,        Screen::Daycare},
    {Screen::Daycare,    Event::R,                Cond::Always,    Action::CodeStep,        Screen::Daycare},
    {Screen::Daycare,    Event::ResultShown,      Cond::Always,    Action::None,            Screen::Result},
    {Screen::Daycare,    Event::DaycareEnded,     Cond::Always,    Action::DaycareOff,      Screen::Room},
    {Screen::Daycare,    Event::IdleTimeout,      Cond::Always,    Action::None,            Screen::DisplayOff},
    {Screen::Daycare,    Event::LifeStarted,      Cond::Always,    Action::RestartPet,      Screen::Room},
    // display off (diagram: DISPLAY_OFF): a press only wakes (in day care to the scene); Wake is the wake without a press; a
    // life started from outside starts the pet but the display stays off; a change of the day care mode only sets the flag
    {Screen::DisplayOff, Event::DaycareStarted,   Cond::Always,    Action::DaycareOn,       Screen::DisplayOff},
    {Screen::DisplayOff, Event::DaycareEnded,     Cond::Always,    Action::DaycareOff,      Screen::DisplayOff},
    {Screen::DisplayOff, Event::LifeStarted,      Cond::Always,    Action::RestartPet,      Screen::DisplayOff},
    {Screen::DisplayOff, Event::L,                Cond::InDaycare, Action::WakeUp,          Screen::Daycare},
    {Screen::DisplayOff, Event::M,                Cond::InDaycare, Action::WakeUp,          Screen::Daycare},
    {Screen::DisplayOff, Event::R,                Cond::InDaycare, Action::WakeUp,          Screen::Daycare},
    {Screen::DisplayOff, Event::Wake,             Cond::InDaycare, Action::WakeUp,          Screen::Daycare},
    {Screen::DisplayOff, Event::L,                Cond::HasPet,    Action::WakeUp,          Screen::Room},
    {Screen::DisplayOff, Event::L,                Cond::NoPet,     Action::WakeUp,          Screen::EggSelect},
    {Screen::DisplayOff, Event::M,                Cond::HasPet,    Action::WakeUp,          Screen::Room},
    {Screen::DisplayOff, Event::M,                Cond::NoPet,     Action::WakeUp,          Screen::EggSelect},
    {Screen::DisplayOff, Event::R,                Cond::HasPet,    Action::WakeUp,          Screen::Room},
    {Screen::DisplayOff, Event::R,                Cond::NoPet,     Action::WakeUp,          Screen::EggSelect},
    {Screen::DisplayOff, Event::Wake,             Cond::HasPet,    Action::WakeUp,          Screen::Room},
    {Screen::DisplayOff, Event::Wake,             Cond::NoPet,     Action::WakeUp,          Screen::EggSelect},
};

// What a condition is checked against.
struct Context {
    const pet::Pet& pet;
    Screen screen;
    MenuItem menuItem;
    FoodItem foodItem;
    ConfirmItem confirmItem;
    bool daycare;
    bool owlSelected;
    bool diffBack;
};

bool holds(Cond cond, const Context& ctx) {
    switch (cond) {
        case Cond::Always: return true;
        case Cond::Alive: return ctx.pet.hasPet() && !ctx.pet.ended();
        case Cond::Ended: return ctx.pet.ended();
        case Cond::HasPet: return ctx.pet.hasPet();
        case Cond::NoPet: return !ctx.pet.hasPet();
        case Cond::OnFeed: return ctx.menuItem == MenuItem::Feed;
        case Cond::OnDaycare: return ctx.menuItem == MenuItem::Daycare;
        case Cond::OnBack: return ctx.screen == Screen::FoodMenu ? ctx.foodItem == FoodItem::Back : ctx.menuItem == MenuItem::Back;
        case Cond::OnNo: return ctx.confirmItem == ConfirmItem::No;
        case Cond::InDaycare: return ctx.daycare;
        case Cond::OnOwl: return ctx.owlSelected;
        case Cond::OnDiffBack: return ctx.diffBack;
    }
    return false;
}

// The lock code: the three buttons in this order.
constexpr Event kCode[kCodeLength] = {Event::L, Event::R, Event::M};

}  // namespace

visu::ImageId menuImage(MenuItem item) {
    switch (item) {
        case MenuItem::Play: return visu::ImageId::MENU_PLAY;
        case MenuItem::Feed: return visu::ImageId::MENU_FEED;
        case MenuItem::Clean: return visu::ImageId::MENU_CLEAN;
        case MenuItem::Bath: return visu::ImageId::MENU_BATH;
        case MenuItem::Medicine: return visu::ImageId::MENU_MEDICINE;
        case MenuItem::Daycare: return visu::ImageId::MENU_DAYCARE;
        case MenuItem::Back: return visu::ImageId::MENU_BACK;
    }
    return visu::ImageId::MENU_BACK;
}

int levelOf(Difficulty difficulty) {
    switch (difficulty) {
        case Difficulty::Easy: return tama::game::kLevelEasy;
        case Difficulty::Normal: return 0;
        case Difficulty::Hard: return 1;
        case Difficulty::Ultra: return 2;
    }
    return 0;
}

Difficulty difficultyOfLevel(int level) {
    if (level == tama::game::kLevelEasy) return Difficulty::Easy;
    if (level == 1) return Difficulty::Hard;
    if (level == 2) return Difficulty::Ultra;
    return Difficulty::Normal;
}

const char* difficultyName(Difficulty difficulty) {
    switch (difficulty) {
        case Difficulty::Easy: return "easy";
        case Difficulty::Normal: return "normal";
        case Difficulty::Hard: return "hard";
        case Difficulty::Ultra: return "ultra";
    }
    return "?";
}

Machine::Machine(pet::Pet& pet) : pet_(pet) { pet_.reset(); }

void Machine::setDaycareOffered(bool offered) {
    daycareOffered_ = offered;
    menu_ = RingMenu(offered ? kMenuItemCount : kMenuItemCount - 1);
}

RingMenu& Machine::ring() {
    switch (screen_) {
        case Screen::EggSelect: return eggs_;
        case Screen::FoodMenu: return food_;
        case Screen::Confirm: return confirm_;
        case Screen::DifficultyMenu: return difficultyRing_;
        default: return menu_;
    }
}

Result Machine::handle(Event event) {
    Result result;
    const Context ctx{pet_, screen_, menuItem(), foodItem(), confirmItem(), daycare_, selectedEgg() == pet::Species::Owl,
                      difficultyRing_.cursor() == kDifficultyBack};
    for (const Row& row : kRows) {
        if (row.from != screen_ || row.event != event || !holds(row.cond, ctx)) continue;
        switch (row.action) {
            case Action::None: break;
            case Action::CursorPrev:
                ring().prev();
                result.selectionChanged = true;
                break;
            case Action::CursorNext:
                ring().next();
                result.selectionChanged = true;
                break;
            case Action::StartPet:
                pet_.start(selectedEgg());
                result.petChanged = true;
                break;
            case Action::RestartPet:
                pet_.start(pet_.hasPet() ? pet_.species() : selectedEgg());
                daycare_ = false;
                result.petChanged = true;
                break;
            case Action::OpenMenu: menu_.setCursor(static_cast<uint8_t>(MenuItem::Play)); break;
            case Action::SelectMenuItem:
                result.menuItemChosen = true;
                result.chosenItem = menuItem();
                break;
            case Action::OpenFood: food_.setCursor(static_cast<uint8_t>(FoodItem::Meal)); break;
            case Action::OpenConfirm: confirm_.setCursor(static_cast<uint8_t>(ConfirmItem::No)); break;
            case Action::MenuOnFeed: menu_.setCursor(static_cast<uint8_t>(MenuItem::Feed)); break;
            case Action::MenuOnDaycare: menu_.setCursor(static_cast<uint8_t>(MenuItem::Daycare)); break;
            case Action::SelectFood:
                result.foodChosen = true;
                result.food = foodItem();
                break;
            case Action::SelectConfirm: result.daycareChosen = true; break;
            case Action::ToggleLight: result.lightToggle = true; break;
            case Action::ResetPet:
                pet_.reset();
                eggs_.setCursor(0);  // back on the cat
                daycare_ = false;
                result.petChanged = true;
                result.selectionChanged = true;
                break;
            case Action::OpenDifficulty: difficultyRing_.setCursor(static_cast<uint8_t>(difficulty_)); break;
            case Action::SelectDifficulty:
                difficulty_ = static_cast<Difficulty>(difficultyRing_.cursor());  // 0..3 (Back has its own row)
                result.difficultyChosen = true;
                break;
            case Action::WakeUp: result.woke = true; break;
            case Action::DaycareOn: daycare_ = true; break;
            case Action::DaycareOff: daycare_ = false; break;
            case Action::CodeStep:
                result.codeChanged = true;
                if (event == kCode[code_]) {
                    if (++code_ == kCodeLength) {  // the complete code
                        result.pickupRequested = true;
                        code_ = 0;
                    }
                } else {  // the first wrong press: back to the start (a wrong L is no first step either)
                    result.codeWrong = true;
                    code_ = 0;
                }
                break;
        }
        result.screenChanged = row.to != screen_;
        screen_ = row.to;
        if (screen_ != Screen::Daycare) code_ = 0;  // the code only lives in the scene (display off, a result picture, a new life reset it)
        break;
    }
    return result;
}

void Machine::restore(pet::Species species, bool inDaycare) {
    pet_.start(species);
    eggs_.setCursor(static_cast<uint8_t>(species));
    daycare_ = inDaycare;
    code_ = 0;
    screen_ = inDaycare ? Screen::Daycare : Screen::Room;
}

const char* Machine::screenName() const {
    switch (screen_) {
        case Screen::Room: return "ROOM";
        case Screen::Status: return "STATUS";
        case Screen::Result: return "RESULT";
        case Screen::Daycare: return "DAYCARE";
        case Screen::DisplayOff: return "DISPLAY_OFF";
        case Screen::ResetConfirm: return "RESET_CONFIRM";
        case Screen::DifficultyMenu:
            switch (difficultyRing_.cursor()) {
                case 0: return "DIFF_EASY";
                case 1: return "DIFF_NORMAL";
                case 2: return "DIFF_HARD";
                case 3: return "DIFF_ULTRA";
                default: return "DIFF_BACK";
            }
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
                case MenuItem::Daycare: return "MENU_DAYCARE";
                case MenuItem::Back: return "MENU_BACK";
            }
            return "?";
        case Screen::FoodMenu:
            switch (foodItem()) {
                case FoodItem::Meal: return "MENU_FOOD_MEAL";
                case FoodItem::Cake: return "MENU_FOOD_CAKE";
                case FoodItem::Back: return "MENU_FOOD_BACK";
            }
            return "?";
        case Screen::Confirm:
            switch (confirmItem()) {
                case ConfirmItem::No: return "MENU_CONFIRM_NO";
                case ConfirmItem::Yes: return "MENU_CONFIRM_YES";
            }
            return "?";
    }
    return "?";
}

}  // namespace ui
