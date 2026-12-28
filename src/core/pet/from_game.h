// Mapping of the game core to the picture state of the pet (namespace pet): which stage and state the
// screen shows for the current state of the core (tama::game::Pet). A pure function without a state,
// platform neutral (no Arduino/IDF, no heap, no exceptions); tested on the PC in //tools/fw:test.
//
// It lives in its own library so that //src/core/pet (the model and the translator) does not depend on
// the game core.
#pragma once

#include "src/core/game/game.h"
#include "src/core/pet/pet.h"

namespace pet {

// One-shot pictures that the app plays in REAL time: after a stage change it keeps the overlay until visu has shown the picture
// through (the core has already moved on to the next stage then; src/gameplay: imageDone()), after an action of the
// player the result for kResultMs (a refusal: kRefuseMs); the mapping only applies what it is given.
enum class Overlay : uint8_t {
    None,
    Hatching,   // the egg has just hatched (the core is in stage 1 already): picture EggHatch
    Evolution,  // the pet has just grown into its current stage: state Evolution
    Eating,     // result of Feed: state Eating
    Bath,       // result of Bath: state Bath
    Medicine,   // result of Medicine: state Medicine
    Play,       // result of Play: state Happy (the pet plays in the Playroom)
    Clean,      // result of CleanAll: no picture of its own, the normal priority applies (the pet is in the Utility room)
    Refuse,     // an action was refused: state Refuse (head shake)
    DaycareInfo, // the remaining day care time box (wrong code, code too early): no picture of its own, the normal priority applies (Home)
    PlayWalk    // "play" chosen: the way to the Playroom and the round of the minigame there; no picture of its own, the normal priority applies
};

// The rooms of the home (the same names and the same order as visu::Room, without depending on visu). The room the pet is in is
// current_room; it lives in Home and rests in the sickroom while the medicine works (restsInSickroom()).
enum class Room : uint8_t { Playroom, Kitchen, Home, Utility, Bathroom, Sickroom };

// current_room for the overlay: Eating -> Kitchen, Bath -> Bathroom, Medicine -> Sickroom, Play and PlayWalk -> Playroom, Clean -> Utility; every
// other overlay (none, hatching, evolution, day care info) -> resting, the room the pet rests in (Home or Sickroom). A refusal (Refuse) takes
// place in the room of the refused action: refused is the overlay that action would have had (Eating, Bath, ...), None (an action without a
// room) -> resting. refused is ignored for every other overlay.
Room roomOf(Overlay overlay, Overlay refused = Overlay::None, Room resting = Room::Home);

// Whether the pet rests in the sickroom between the results: while the medicine works (Pet::medicineActive()), and after that for as long as
// it goes on sleeping there (it does not walk in its sleep). before: the answer of the minute step before; the caller keeps it. False without a
// game minute, after the end, in the egg and in day care.
bool restsInSickroom(const tama::game::Pet& core, bool before);

// Stage and state of the picture.
struct Look {
    Stage stage = Stage::Egg;
    State state = State::Egg;
};

// The picture state for the core state, by priority (highest first):
//   1. the core has not started (no game minute yet)          -> Egg / Egg
//   2. dead                                                  -> DeadGhost; life over (angel) -> DeadAngel (stage: the last one)
//   3. overlay Hatching                                      -> Egg / EggHatch
//   4. core stage 0 (egg)                                    -> Egg / Egg
//   5. overlay Evolution                                     -> current stage / Evolution
//   5b. overlay Eating, Bath, Medicine, Play or Refuse (result of an action; the egg shows the egg, see 4) -> current stage / Eating,
//      Bath, Medicine, Happy, Refuse (above sleeping, sick and the deficits; a hatching or an evolution has priority: it replaces the
//      result picture). The overlay Clean has no picture of its own: it only changes the room (roomOf()), the picture follows the normal
//      priority below (6 to 9); the overlay DaycareInfo has none either (the pet is in day care, shown like an awake pet, room Home),
//      nor has PlayWalk (the pet walks to the Playroom as it is; it has been woken before)
//   6. sleeping (night sleep or nap)                         -> Sleeping
//   7. sick                                                  -> Sick
//   8. deficit hunger, tired, dirt, bored (in this order; the core's deficitNow() rates the CURRENT values, so
//      an action between two game minutes shows at once; it covers the medium and the strong zone of satiety,
//      fun and hygiene)                                       -> Hungry, Tired, Dirty, Bored
//   9. otherwise                                             -> Normal
// Core stage 1..5 is Baby, Child, Teen, Adult, Grand. The poop deficit is not mapped (the heaps are
// visible in the room). The mode daycare (hand-over by the buttons or the console command "act abgabe") has no
// picture of its own: it is mapped like an awake pet (assumption), so a sick or neglected pet in daycare
// still shows its sickness or deficit.
//
// shownStage: the stage (core numbering 0..5) the picture shows when it is not the core's: a stage change that is kept until the player
// looks (src/gameplay.h, "Evolution pending") leaves the picture on the old stage, 0 = still the egg. -1 (default) = the core's stage.
// The endings always show the core's stage.
Look lookOf(const tama::game::Pet& core, Overlay overlay, int shownStage = -1);

}  // namespace pet
