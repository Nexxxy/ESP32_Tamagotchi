#include "src/core/minigame/stage.h"

namespace minigame {

const char* nameOf(Thing thing) {
    switch (thing) {
        case Thing::Runner: return "Runner";
        case Thing::Crate: return "Crate";
        case Thing::Bird: return "Bird";
        case Thing::Stone: return "Stone";
        case Thing::Ship: return "Ship";
        case Thing::Flyer: return "Flyer";
        case Thing::Wobbler: return "Wobbler";
        case Thing::Gunner: return "Gunner";
        case Thing::Rock: return "Rock";
        case Thing::ExtraShot: return "ExtraShot";
        case Thing::ExtraBomb: return "ExtraBomb";
        case Thing::ExtraHeart: return "ExtraHeart";
        case Thing::Boss: return "Boss";
        case Thing::Blast: return "Blast";
        case Thing::Count: break;
    }
    return nullptr;
}

const char* nameOf(Action action) {
    switch (action) {
        case Action::Run: return "Run";
        case Action::Jump: return "Jump";
        case Action::Land: return "Land";
        case Action::Duck: return "Duck";
        case Action::Brake: return "Brake";
        case Action::CatchUp: return "CatchUp";
        case Action::Hit: return "Hit";
        case Action::Win: return "Win";
        case Action::Lose: return "Lose";
        case Action::Idle: return "Idle";
        case Action::Fly: return "Fly";
        case Action::Announce: return "Announce";
        case Action::Fall: return "Fall";
        case Action::Shatter: return "Shatter";
        case Action::Burst: return "Burst";
        case Action::Shoot: return "Shoot";
        case Action::Count: break;
    }
    return nullptr;
}

const char* nameOf(Backdrop backdrop) {
    switch (backdrop) {
        case Backdrop::Meadow: return "Meadow";
        case Backdrop::Space: return "Space";
        case Backdrop::None:
        case Backdrop::Count: break;
    }
    return nullptr;
}

void Stage::clear() { *this = Stage(); }

bool Stage::add(const Actor& actor) {
    if (count >= kMaxActors) return false;
    actors[count++] = actor;
    return true;
}

bool Stage::addShot(const Shot& shot) {
    if (shotCount >= kMaxShots) return false;
    shots[shotCount++] = shot;
    return true;
}

}  // namespace minigame
