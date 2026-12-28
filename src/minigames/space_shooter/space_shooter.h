// Minigame "space shooter": the ship flies to the right and shoots on its own, L moves it up, R down (both: it stays). Enemies burst when
// shot or rammed, rocks cannot be destroyed, gunners shoot back; two hearts; surviving 60 s gives 99 % (100 % is kept for a final boss
// that does not exist yet). M has no effect yet (the super bomb follows).
//
// Integer only (ship in 1/256 px, everything else that moves in 1/64 px), randomness only from the seed: the same seed and inputs give
// the same round.
//
// From 40 s on there is a PROVISIONAL phase (namespace shooter::load) in place of the boss: double shot and a rain of enemy shots, to
// measure the frame rate with an almost full shot list. Remove it together with the boss task: that namespace, loadActive(), rain() and
// the second shot in fire().
#pragma once

#include <cstdint>

#include "src/core/minigame/minigame.h"
#include "src/core/rng/rng.h"

namespace minigame {

// ---- tuning: all values are meant to be adjusted by feel ----
namespace shooter {

// picture
constexpr int16_t kScreenW = 280;
constexpr int16_t kScreenH = 240;
constexpr int16_t kScrollPxPerStep = 1;  // the stars drift by

// round
constexpr uint32_t kRunMs = 60000;
constexpr uint32_t kPoseMs = 1200;  // win / lose pose after the run

// ship
constexpr int16_t kShipX = 24;  // left edge of the box, fixed
constexpr int16_t kShipW = 32, kShipH = 20;
constexpr int16_t kShipMinY = 28;   // upper edge of the box at the top of its range (below the HUD)
constexpr int16_t kShipMaxY = 232;  // lower edge of the box at the bottom of its range
constexpr int32_t kShipSpeed = 170;  // px/s

// shots
constexpr uint32_t kFireMs = 220;
constexpr int32_t kOwnShotSpeed = 320;  // px/s
constexpr int16_t kOwnShotW = 10, kOwnShotH = 5;
constexpr int32_t kEnemyShotSpeed = 100;  // px/s, clearly slower than the own ones
constexpr int16_t kEnemyShotSize = 7;
constexpr uint8_t kMaxEnemyShots = 14;  // of the Stage::kMaxShots places; the rest stays for the own ones

// hits
constexpr uint8_t kHearts = 2;
constexpr int16_t kHitGrace = 4;   // an enemy or a rock: the boxes have to overlap this much in both directions
constexpr int16_t kShotGrace = 2;  // an enemy shot
constexpr uint32_t kHitMs = 300;
constexpr uint32_t kInvulnerableMs = 1500;
constexpr uint32_t kBurstMs = 300;

// enemies: box and speed (px/s)
constexpr int16_t kFlyerW = 26, kFlyerH = 20;
constexpr int32_t kFlyerSpeed = 90;
constexpr int16_t kWobblerW = 28, kWobblerH = 22;
constexpr int32_t kWobblerSpeed = 80;
constexpr int16_t kWobbleAmplitude = 30;
constexpr uint32_t kWobblePeriodMs = 1600;
constexpr int16_t kGunnerW = 32, kGunnerH = 24;
constexpr int32_t kGunnerSpeed = 45;
constexpr uint32_t kGunnerFirstShotMs = 700;
constexpr uint32_t kGunnerFireMs = 1400;
constexpr uint32_t kGunnerShootPoseMs = 200;
constexpr int16_t kGunnerMinFireX = 130;  // closer to the ship it holds its fire: a shot from there could not be dodged
constexpr uint8_t kMaxGunners = 3;
constexpr int16_t kRockSize = 28;
constexpr int32_t kRockSpeed = 100;

// schedule
constexpr uint32_t kFirstSpawnMs = 1000;
constexpr uint32_t kWobblerFromMs = 10000;
constexpr uint32_t kGunnerFromMs = 20000;
constexpr uint32_t kGapMin1Ms = 1500, kGapMax1Ms = 2000;  // between two enemies, flyers only
constexpr uint32_t kGapMin2Ms = 1200, kGapMax2Ms = 1700;  // with wobblers
constexpr uint32_t kGapMin3Ms = 900, kGapMax3Ms = 1400;   // with gunners
constexpr uint32_t kFirstRockMs = 10500, kFirstRockSpreadMs = 500;
constexpr uint32_t kRockGapMin2Ms = 3200, kRockGapMax2Ms = 3800;
constexpr uint32_t kRockGapMin3Ms = 2800, kRockGapMax3Ms = 3600;

// automatic player
constexpr uint8_t kDemoHorizonSteps = 75;  // how far it looks ahead
constexpr uint8_t kDemoReactionSteps = 5;  // 100 ms: how late its presses take effect, if they do (fairness rule)
constexpr uint8_t kDemoStartCells = 2;     // close enough to the target (cells of one step of the ship, about 3.4 px)
constexpr uint8_t kDemoStopCells = 4;      // ... and how early a moving ship is stopped
constexpr uint8_t kDemoLeadSteps = 6;      // there has to be a way even if it starts this much later
constexpr int16_t kDemoWideMargin = 9;     // distance it likes to keep to everything, px
constexpr int16_t kDemoNarrowMargin = 1;   // ... and what it accepts if that is not possible
constexpr uint8_t kDemoInvulnerableSlack = 6;  // it starts dodging this many steps before the protection ends

// PROVISIONAL load phase (see above), to be replaced by the boss
namespace load {
constexpr uint32_t kFromMs = 40000;
constexpr int16_t kDoubleOffset = 6;  // the two own shots, above and below the middle of the ship
constexpr uint32_t kRainMs = 480;     // a column of enemy shots this often ...
constexpr uint8_t kRainShots = 2;     // ... of this many shots ...
constexpr int16_t kLaneHalf = 34;     // ... never in a lane of this half height ...
constexpr int16_t kLaneSwing = 55;    // ... whose middle swings this far around the middle of the range ...
constexpr uint32_t kLanePeriodMs = 8000;  // ... in this time
}  // namespace load

}  // namespace shooter

class SpaceShooter final : public Minigame {
public:
    void start(const Setup& setup) override;
    bool step(const Input& input) override;
    void describe(Stage& stage) const override;
    Outcome outcome() const override;
    Input demoInput() const override;

private:
    enum class Kind : uint8_t { Flyer, Wobbler, Gunner, Rock };
    enum class End : uint8_t { None, Won, Lost };

    struct Enemy {
        int16_t x;      // left edge, 1/64 px
        int16_t y;      // upper edge in px; a wobbler swings around it
        uint16_t born;  // step of the run
        uint8_t id;
        Kind kind;
        uint8_t burst;  // steps left of bursting, 0: whole
        uint8_t fire;   // gunner: steps to its next shot
        uint8_t shoot;  // gunner: steps left of the shooting pose
        bool spent;     // rock: has touched the ship, cannot hit any more
    };

    struct Bullet {
        int16_t x;  // left edge, 1/64 px
        int16_t y;  // upper edge, px
        ShotKind kind;
    };

    static constexpr uint8_t kMaxEnemies = Stage::kMaxActors - 1;  // one actor is the ship
    static constexpr uint8_t kShipId = 1;
    static constexpr uint8_t kDemoLookSteps = shooter::kDemoHorizonSteps + shooter::kDemoReactionSteps;

    uint32_t random(uint32_t n);
    uint8_t takeId();
    bool loadActive() const;  // PROVISIONAL load phase
    int16_t shipY() const { return static_cast<int16_t>(shipQ8_ >> 8); }
    Box shipBox() const;
    Box bulletBox(const Bullet& b) const;
    int16_t enemyY(const Enemy& e, uint16_t atStep) const;
    Box enemyBox(const Enemy& e) const;
    void moveShip(const Input& input);
    void moveShots();
    void moveEnemies();
    void fire();
    bool addBullet(int16_t x, int16_t y, ShotKind kind);
    void spawn();
    bool addEnemy(Kind kind, int16_t y);
    Kind drawKind();
    void rain();  // PROVISIONAL load phase
    void hitEnemies();
    void hitShip();
    void damage();
    void finish(End end);
    // Demo player: which ship positions are blocked in each of the next kDemoLookSteps steps.
    void blockedCells(uint64_t* blocked, int16_t margin) const;
    int aimCell() const;
    static bool pathFree(const uint64_t* blocked, int cell, int target, int delay);

    tama::rng::Mulberry32 rng_;
    int32_t shipQ8_ = 0;  // upper edge of the ship
    uint16_t steps_ = 0;  // steps of the run
    uint16_t nextSpawn_ = 0, nextRock_ = 0;
    uint8_t fireSteps_ = 0, hitSteps_ = 0, invulnerableSteps_ = 0, poseSteps_ = 0;
    uint8_t hits_ = 0;
    uint8_t nextId_ = 0;
    uint8_t bag_ = 0;       // enemy kinds still to draw, one bit each
    uint8_t bagStage_ = 0;  // stage the bag was filled for
    uint8_t enemyCount_ = 0;
    uint8_t bulletCount_ = 0;
    uint8_t lastHeld_ = 0;
    End end_ = End::None;
    // Memory of the demo player, the game itself never reads it: its last presses (newest first), and whether they arrive late.
    mutable uint8_t demoSent_[shooter::kDemoReactionSteps] = {};
    mutable bool demoLate_ = false;
    Enemy enemies_[kMaxEnemies] = {};
    Bullet bullets_[Stage::kMaxShots] = {};
};

// The rest of the arena is for the boss, the bomb and the extras to come.
static_assert(sizeof(SpaceShooter) <= 320, "SpaceShooter grew: check the memory budget");

}  // namespace minigame
