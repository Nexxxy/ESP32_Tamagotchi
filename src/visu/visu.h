// Visualization API of the game: everything visible on the screen, described in game terms.
//
// The game code only says WHAT is shown; the pet rendering library (libs/LUXEL, used only
// by visu.cpp) decides how it looks. No library type appears here. What the library cannot
// do yet is a stub that returns false and changes nothing.
// When the library gains a feature, only visu.cpp has to change.
//
// Use: init() once, set what is to be shown, then call tick() at a fixed rate. One screen,
// one global state, not thread-safe (call everything from the loop task). Platform neutral,
// no heap; the output goes into a luxel::SceneOutput (LUXEL/Scene.h, implemented by the display
// HAL), only forward declared here. The picture is composed by the library's scene (room,
// lamp, window, heaps, pet); it sends only what changed since the last tick().
#pragma once

#include <cstdint>

#include "src/core/minigame/stage.h"  // minigame::Stage, plain data
#include "src/visu/image_id.h"
#include "src/visu/symbol.h"  // enum class Symbol

namespace luxel {
class SceneOutput;
}

namespace visu {

enum class Species : uint8_t { Cat, Dog, Owl };
enum class Stage : uint8_t { Baby, Child, Teen, Adult, Senior };
enum class PetState : uint8_t {
    Idle,
    Walking,
    Lying,
    Sick,
    Tired,
    Bored,
    Hungry,
    Sleeping,
    FallingAsleep,
    WakingUp,
    Eating,
    HeadShake,
    Happy,
    TakingPill,
    Bathing,
    Evolving,
    Dead
};
enum class Facing : uint8_t { Right, Left };
enum class EggPhase : uint8_t { Select, Lying, Hatching };
enum class AngelPhase : uint8_t { Flying, Floating };
enum class Sky : uint8_t { Day, Night };  // what the window of the room shows
// The rooms of the home, in the order along which the pet walks (the same order as the action menu, with the home room between feeding and
// cleaning): Playroom (Play), Kitchen (Feed), Home (the living room), Utility (Clean), Bathroom (Bath), Sickroom (Medicine).
enum class Room : uint8_t { Playroom, Kitchen, Home, Utility, Bathroom, Sickroom };
enum class Menu : uint8_t { None, Food, Difficulty, Confirm, Lock };  // further menus (showMenu()); the action menu is showActionMenu()
enum class Screen : uint8_t { Room, ComingSoon, Reset };
// The difficulty of the game (the symbol of setDifficulty() and the ring of showMenu(Menu::Difficulty)); the order is the ring order.
enum class Difficulty : uint8_t { Easy, Normal, Hard, Ultra };
// The phases of the reset screen (setResetProgress()): L+R is held, the question waits for M, M is held.
enum class ResetPhase : uint8_t { HoldLR, WaitM, HoldM };

// One bar of the status view: the value in percent (0..100) and up to two marks at the zone limits
// (percent, -1 = none; the lower one first).
struct StatusBar {
    uint8_t percent;
    int8_t mark1;
    int8_t mark2;
};

// The status view: four bars (HP, satiety, fitness, fun; no hygiene bar, the dirt shows on the pet),
// the thermometer, which is shown only while the pet is sick, and left of it a green plus while the medicine works.
struct StatusView {
    StatusBar hp;
    StatusBar satiety;
    StatusBar fitness;
    StatusBar fun;
    bool sick;
    bool healing;
};

// What the pet eats (setFood). The meal depends on the species (cat: fish, dog: bone, owl: its own fish).
enum class Food : uint8_t { Meal, Cake };

constexpr uint8_t kMaxPoo = 3;

// ---- Frame ---------------------------------------------------------------------------------

// Binds the output (must outlive all later calls). The next tick() draws the whole screen.
void init(luxel::SceneOutput& output);

// Forces the next tick() to draw the whole screen again (something else wrote to the display).
void invalidate();

// Advances the animations by dtMs and sends what changed to the sink. Returns true if pixels
// were sent (false: nothing changed, not initialized, or the output had no buffer).
bool tick(uint32_t dtMs);

// Milliseconds until the next tick() is useful, valid right after tick(): 0 as soon as something was set or shown
// since the last tick() (and before the first one), otherwise the time to the next animation change of the picture,
// at most 250 ms (the pet animation needs steps below 256 ms). A caller that does not want a fixed rate arms its
// timer with this value and calls tick(elapsed time) when it fires; it must also tick right after any set*/show* call.
uint32_t nextTickMs();

// ---- Pet -----------------------------------------------------------------------------------
// All functions below return true if the request is shown, false if it is not supported yet.

// The pet: species and seed (the same seed gives the same individual with the same library
// version). Expensive when one of them changes, cheap otherwise.
bool setPet(Species species, uint32_t seed);
bool setStage(Stage stage);
bool setPetState(PetState state);
bool setFacing(Facing facing);

// The food in the bowl of the eating picture (and in the thought bubble of the hungry pet). Stays until it is changed; Meal at the start.
bool setFood(Food food);

// false while a one-time animation of the picture last shown with showPetImage() is still running (egg hatching, evolution, head shake,
// medicine) or has not started because the pet is still walking; true once it has run through, and for all looping pictures. Advances
// only with tick(). Without a pet or before the first showPetImage(): false.
bool petImageDone();

// Egg selection screen (the whole screen, not the room): the egg of the species in the middle,
// its name below ("Kätzchen-Ei", "Hunde-Ei", "Eulen-Ei"), "<" and ">" at the sides as a hint for
// the buttons L and R. Only EggPhase::Select is supported here (Lying and Hatching: false); the
// egg in the room is shown by showPetImage(<ART>_EGG), the hatching one (animation, once from the start
// whenever the picture changes to it) by showPetImage(<ART>_EGG_HATCH). The pet must have been set with setPet()
// for this species (the egg takes its spots from the seed), otherwise nothing changes and
// false is returned. showPetImage() leaves the screen again (back to the room).
bool showEgg(Species species, EggPhase phase);

// The room with the pet picture of the flat ID (image_id.h): stage, state, and the placeholders for
// what the library has no picture for (dirty, ghost). Switches to the room (background, lamp,
// window, heaps stay as set) and splits the ID into library stage and state. The species of the ID
// must be the one set with setPet() (the ID carries no seed): a different species is a programming
// error, nothing is drawn, false is returned. An unchanged stage or state is not restarted.
bool showPetImage(ImageId id);

bool showAngel(Species species, AngelPhase phase);

// ---- Room ----------------------------------------------------------------------------------

bool setSky(Sky sky, uint16_t stars);  // stars: one per angel, visible at night (the room shows at most 4)

// Sends the pet to a room, e.g. the kitchen for feeding and back home afterwards. The pet walks out of the room it is in at the edge of the screen
// that points to the new room (to the right for a room further on in the order of enum Room, else to the left), the picture changes to
// the new room, and the pet walks in from the other edge to its place. Until it has arrived it walks and nothing of the picture of the pet
// asked for with showPetImage() is shown; then it takes on that picture (so the call order of setRoom() and showPetImage() does not matter).
// A new setRoom() during a walk is taken up when the pet has arrived. The room changes at once (no walk) when there is no pet or the pet
// cannot walk (egg, hatching, evolution, angel, ghost). A walk takes a few seconds, see kRoomWalkMaxMs. Door, lamp, window, sunlight and stars
// are part of the home room and are not shown in the others; the heaps show in Home and in the sickroom (showsPoo()); the night dims every
// room, the home room and the sickroom more while the lamp is off. showEgg() and a new pet (setPet with another species or seed) bring the
// pet home at once. Returns true (the request is always shown).
bool setRoom(Room room);
// Whether the heaps (setPoo) lie visibly in that room: Home and the sickroom, where the pet rests.
bool showsPoo(Room room);
// The medicine works: green plus signs rise around the pet in whatever room it stands in (not while it walks, not while it is out of the
// door, not on the other screens). A few show at once, then one more now and then; when it ends or the pet walks off, those under way rise
// to their end, a change of the room removes them. Only a change marks the picture; while signs float nextTickMs() asks for the animation
// frames. Always true.
bool setHealing(bool on);
// The room that is drawn now (during a walk the room the pet leaves, or, after the change, the room it enters).
Room room();
// true while the pet walks between two rooms or through the door (setRoom() / setDoorNote() was called and the pet has not arrived yet).
bool inTransit();
// Every pending walk (rooms and door) is over at once: the pet is where it was sent. For a display that goes off and draws no frames.
void finishWalk();
// Upper bound of one walk (from room to room: leaving and entering together; or through the door) for a pet of any species and stage, in
// milliseconds of tick() time. A walk that would take longer is cut short: the pet is at its goal at once.
constexpr uint32_t kRoomWalkMaxMs = 4500;
// The lamp of the home room and of the sickroom, lit or not, by day and at night (see setRoom() for the dimming of the night).
bool setLamp(bool on);
// count: 0..kMaxPoo heaps; the room has space for 2: more shows 2 and returns false. harmful: how many of them lie long enough to harm,
// these are the first ones (limited to the shown heaps): animated stink clouds and flies above each of them.
bool setPoo(uint8_t count, uint8_t harmful);
// The pet is in day care (true) or back (false). The home room then has no pet, a note hangs on the door, heaps stay. The change is a walk
// through the door (inTransit()): out on true, in again on false. A pet in another room goes home first; a pet that comes back goes on to the
// room of setRoom() after it has come in. Without a pet that can walk (egg, ghost, ...) it changes at once.
bool setDoorNote(bool shown);

// ---- Overlays and screens ------------------------------------------------------------------

// Action menu (the whole screen, laid out like the egg selection): the icon of the entry big in the middle
// (with the selection brackets), its name below ("Spielen", "Füttern", "Sauber machen", "Baden", "Medizin",
// "Betreuung", "Zurück"), "<" and ">" at the sides. entry: MENU_PLAY .. MENU_BACK of image_id.h (any other ID: false, nothing
// changes). The room comes back with showPetImage() or showScreen(Screen::Room). At night the menu and status screens are darker.
bool showActionMenu(ImageId entry);

// Status view (the whole screen): per row the stat icon (ICON_STAT_*), a bar with up to two marks and the
// percent label; below, the thermometer (ICON_SICK) if view.sick and the green plus if view.healing. Call again whenever a value changes while
// the view is open. The pictures are the LUXEL icons StatHp, StatSatiety, StatFitness, StatFun and SymSick (assignment in visu.cpp).
bool showStatus(const StatusView& view);

// Symbol (32 x 32) in the top right corner of the pet box of the room (a refusal: the reason; a ghost: the cause of death, a bit higher);
// Symbol::None removes it. It belongs to the room: the other screens do not show it, and it stays until it is removed. Always shown (true).
bool showSymbol(Symbol symbol);
// The other menus; false (nothing changes) for a cursor out of range and for Menu::None.
//   Menu::Food     whole screen like the action menu, cursor 0 the meal of the pet's species, 1 cake, 2 back.
//   Menu::Difficulty  whole screen like the action menu: the big symbol of the grade (DIFF_EASY .. DIFF_ULTRA of image_id.h) in the middle,
//                  its name below ("Leicht", "Normal", "Schwer", "Ultra"), "<" and ">" at the sides; cursor 0 Easy, 1 Normal, 2 Hard, 3 Ultra,
//                  4 back (MENU_BACK, "Zurück"; order as Difficulty).
//   Menu::Confirm  whole screen with the question "Wirklich abgeben?", cursor 0 no, 1 yes.
//   Menu::Lock     three dots over the room, cursor = filled ones (0..3); hidden while the pet still walks out of the door. Call it after
//                  showPetImage(): every other show...() removes the dots.
bool showMenu(Menu menu, uint8_t cursor);
// Screen::Room: back to the room (like showPetImage()). Screen::Reset: the whole screen of the reset: the question "Reset?", the buttons L, M, R
// with the ones to hold lit, a hint line and a progress bar; what they show is set with setResetProgress() (before the first call: phase
// HoldLR, 0 %). Leaves the room like the other screens (back with showPetImage() or showScreen(Screen::Room)). Screen::ComingSoon: false,
// nothing changes.
bool showScreen(Screen screen);
// The progress of the reset (shown while Screen::Reset is on; may be called before): phase = what the player is doing (lit buttons and hint:
// L+R held, wait for M, M held), percent 0..100 = the bar (a larger value counts as 100; while waiting it has no percent label). Cheap, but every call marks the picture as changed:
// call it when the value changes noticeably, not on every tick.
bool setResetProgress(ResetPhase phase, uint8_t percent);

// The symbol of the difficulty grade (always shown, also for Normal): small (24 px) at the bottom right of the egg selection and the status
// view; the other screens do not show it. It stays until it is changed; Normal at the start. Always true.
bool setDifficulty(Difficulty difficulty);

// A box with a short text in the middle of the room (at most 22 characters, e.g. "Restzeit: 09:12"); nullptr or "" removes it. It stays
// until it is changed and is not shown on the other screens.
bool showInfoBox(const char* utf8);

// ---- Minigame screens ----------------------------------------------------------------------
// showStage(), showSplash() and showStars() take the whole 280 x 240 screen (no room, no debug text). Neither the pet nor its walks
// nor the effects of the room are advanced while one of them is shown. Back with showPetImage() or showScreen(Screen::Room) like from
// the other screens. All three always return true.

// The stage of a running minigame: backdrop, actors in drawing order, shots over them (small rectangles, own and enemy ones in
// different colours), energy bar over the boss (hidden with bossPercent < 0), hearts, stock of bombs (at most two, hidden with maxBombs 0)
// and time bar (hidden without hearts and time). The graphics catalog (luxel::ActorSet) gets the names of the stage; a name without a
// graphic shows as a box with the name. Without a backdrop (Backdrop::None) a plain sky and a plain ground from groundY on are drawn. The
// data is taken over at once (the stage need not live on) and drawn from the next tick() on. Call again for every change; every tick()
// advances the animations of the actors.
bool showStage(const minigame::Stage& stage);
// The title picture of a game; name is a static text (not copied).
bool showSplash(const char* name);
// The result of a round: 0..3 stars, popping in one after the other. The animation starts when the result is first shown; calling
// again with the same number does not restart it.
bool showStars(uint8_t stars);
// Draws the hit boxes of the actors over the stage (to check that pictures and boxes fit). Stays until it is changed; off at the start.
void setStageBoxes(bool on);

// Debug text: one small line (scale 1, white on black) at a fixed place at the bottom, right of
// the heaps and below the pet box, in the room and on the other screens. At most 24 characters
// are shown. nullptr or "" removes it. Stays until it is changed.
bool showText(const char* utf8);

}  // namespace visu
