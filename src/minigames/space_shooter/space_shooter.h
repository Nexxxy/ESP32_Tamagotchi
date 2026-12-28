// Minigame "space shooter": the ship flies to the right and shoots on its own, L moves it up, R down (both: it stays), M sets off a super
// bomb. Enemies burst when shot or rammed, rocks cannot be destroyed by shots, gunners shoot back; two hearts. Extras fly in at fixed
// times (double shot, one more bomb, a heart if one is missing) and are collected by touching them. From 40 s on the boss flies up and
// down at the right edge and fires fans of shots with a gap; its energy is shown over it. Beating it ends the round with 100 %, surviving
// the 60 s gives 99 % (the boss flies away).
//
// Integer only (ship in 1/256 px, everything else that moves in 1/64 px), randomness only from the seed: the same seed and inputs give
// the same round.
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
constexpr int16_t kDoubleOffset = 6;     // double shot: above and below the middle of the ship
constexpr uint8_t kOwnShotPlaces = 8;    // places of the list the enemies never take, so the double shot always fits
constexpr int32_t kEnemyShotSpeed = 100;  // px/s, clearly slower than the own ones
constexpr int16_t kEnemyShotSize = 7;
constexpr uint8_t kMaxEnemyShots = 14;  // of the Stage::kMaxShots places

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
constexpr uint32_t kSpawnEndMs = 37000;  // from here on no new enemies and rocks: the boss is about to come
constexpr uint32_t kGapMin1Ms = 1500, kGapMax1Ms = 2000;  // between two enemies, flyers only
constexpr uint32_t kGapMin2Ms = 1200, kGapMax2Ms = 1700;  // with wobblers
constexpr uint32_t kGapMin3Ms = 900, kGapMax3Ms = 1400;   // with gunners
constexpr uint32_t kFirstRockMs = 10500, kFirstRockSpreadMs = 500;
constexpr uint32_t kRockGapMin2Ms = 3200, kRockGapMax2Ms = 3800;
constexpr uint32_t kRockGapMin3Ms = 2800, kRockGapMax3Ms = 3600;

// extras: they fly from the right to the left at a random height
constexpr uint32_t kExtraShotMs = 10000;
constexpr uint32_t kExtraBombMs = 20000;
constexpr uint32_t kExtraHeartMs = 37000;  // only if a heart is missing then
constexpr int32_t kExtraSpeed = 85;        // px/s
constexpr int16_t kExtraSize = 24;

// super bomb: a narrow wave from the ship to the right edge
constexpr uint8_t kStartBombs = 1;
constexpr uint8_t kMaxBombs = 2;
constexpr uint32_t kBlastMs = 400;
constexpr int16_t kBlastW = 16;

// boss
constexpr uint32_t kBossMs = 40000;
constexpr uint32_t kBossEnterMs = 1500;
constexpr int16_t kBossW = 64, kBossH = 56;
constexpr int16_t kBossX = 208;       // left edge once it has arrived
constexpr int16_t kBossBarRoom = 8;   // room over its range for the energy bar
constexpr uint32_t kBossPeriodMs = 5500;  // once up and down
constexpr uint8_t kBossEnergy = 54;       // one own shot takes 1
constexpr uint8_t kBombDamage = kBossEnergy / 3;
constexpr uint32_t kBossHitMs = 300;      // hit by the bomb
constexpr int32_t kBossLeaveSpeed = 100;  // px/s, when the time is up

// salvos of the boss: a fan with a gap
constexpr uint32_t kSalvoFirstMs = 500;  // from its arrival (or the end of a bomb hit) to the announcement
constexpr uint32_t kAnnounceMs = 500;
constexpr uint32_t kSalvoShootMs = 300;
constexpr uint32_t kSalvoMinMs = 2200, kSalvoMaxMs = 2500;  // from one salvo to the next
constexpr int16_t kSalvoGap = 64;      // free height between the two shots around the gap, at the ship
constexpr int16_t kSalvoSpacing = 21;  // from shot to shot outside the gap: the ship does not fit in between
constexpr int16_t kSalvoSlack = 2;     // towards the edges of the range the fan goes this much further than needed
constexpr int16_t kFanEndX = 80;       // the fan spreads until here, from then on the shots fly straight
constexpr uint8_t kMaxSalvoShots = 10;

// automatic player
constexpr uint8_t kDemoHorizonSteps = 75;  // how far it looks ahead
constexpr uint8_t kDemoReactionSteps = 5;  // 100 ms: how late its presses take effect, if they do (fairness rule)
constexpr uint8_t kDemoStartCells = 2;     // close enough to the target (cells of one step of the ship, about 3.4 px)
constexpr uint8_t kDemoStopCells = 4;      // ... and how early a moving ship is stopped
constexpr uint8_t kDemoLeadSteps = 6;      // there has to be a way even if it starts this much later
constexpr int16_t kDemoWideMargin = 9;     // distance it likes to keep to everything, px
constexpr int16_t kDemoNarrowMargin = 1;   // ... and what it accepts if that is not possible
constexpr uint8_t kDemoInvulnerableSlack = 6;  // it starts dodging this many steps before the protection ends
constexpr int16_t kDemoFetchX = 170;           // an extra left of this is worth going for
constexpr uint8_t kDemoTrackSteps = 25;        // while following the boss: so long the way there has to be free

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
    enum class Extra : uint8_t { None, Shot, Bomb, Heart };
    enum class End : uint8_t { None, Beaten, Escaped, Lost };  // Beaten: the boss is; Escaped: the time is up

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
        int16_t y;  // upper edge, 1/64 px
        int8_t vy;  // down, 1/32 px per step (the fan of a salvo while it spreads)
        ShotKind kind;
    };

    // Every actor of the stage has its place: the ship, the wave, one extra, the boss and the enemies.
    static constexpr uint8_t kMaxEnemies = 8;
    static_assert(kMaxEnemies + 4 <= Stage::kMaxActors, "an actor could get lost");
    static_assert(shooter::kMaxSalvoShots <= shooter::kMaxEnemyShots && shooter::kMaxSalvoShots <= Stage::kMaxShots - shooter::kOwnShotPlaces,
                  "a salvo must fit into the list");
    static constexpr uint8_t kShipId = 1;
    static constexpr uint8_t kBossId = 2;
    static constexpr uint8_t kDemoLookSteps = shooter::kDemoHorizonSteps + shooter::kDemoReactionSteps;

    uint32_t random(uint32_t n);
    uint8_t takeId();
    int16_t shipY() const { return static_cast<int16_t>(shipQ8_ >> 8); }
    Box shipBox() const;
    static Box bulletBox(const Bullet& b);
    static void advance(Bullet& b);
    int16_t enemyY(const Enemy& e, uint16_t atStep) const;
    Box enemyBox(const Enemy& e) const;
    Box extraBox() const;
    Box blastBox() const;
    int16_t blastFront() const;
    bool bossThere() const;
    bool bossArrived() const;
    bool bossVulnerable() const;
    Box bossBox(uint16_t atStep) const;
    // The shots of the salvo with the gap chosen last, as they are fired in step atStep; returns how many.
    uint8_t buildSalvo(Bullet* out, uint16_t atStep) const;
    uint8_t enemyShots() const;
    void moveShip(const Input& input);
    void moveShots();
    void moveEnemies();
    void moveExtra();
    void moveBoss();
    void fireSalvo();
    void fire();
    bool addBullet(int16_t x, int16_t y, ShotKind kind);
    void spawn();
    void spawnExtra(Extra extra);
    bool addEnemy(Kind kind, int16_t y);
    Kind drawKind();
    void bomb(const Input& input);
    void sweep();
    static void burst(Enemy& e);
    void hitBoss(uint8_t damage);
    void hitEnemies();
    void collectExtra();
    void hitShip();
    void damage();
    void finish(End end);
    // Demo player: which ship positions are blocked in each of the next kDemoLookSteps steps.
    void blockedCells(uint64_t* blocked, int16_t margin) const;
    bool extraNear() const;
    int aimCell() const;
    static bool pathFree(const uint64_t* blocked, int cell, int target, int delay);
    static bool wayVia(const uint64_t* blocked, int cell, int target, int until);

    tama::rng::Mulberry32 rng_;
    int32_t shipQ8_ = 0;  // upper edge of the ship
    uint16_t steps_ = 0;  // steps of the run
    uint16_t nextSpawn_ = 0, nextRock_ = 0;
    uint8_t fireSteps_ = 0, hitSteps_ = 0, invulnerableSteps_ = 0, poseSteps_ = 0;
    uint8_t hearts_ = 0;
    uint8_t hits_ = 0;
    uint8_t nextId_ = 0;
    uint8_t bag_ = 0;       // enemy kinds still to draw, one bit each
    uint8_t bagStage_ = 0;  // stage the bag was filled for
    uint8_t enemyCount_ = 0;
    uint8_t bulletCount_ = 0;
    uint8_t lastHeld_ = 0;  // L and R of the last step
    bool doubleShot_ = false;
    End end_ = End::None;
    // the extra in flight, at most one
    Extra extra_ = Extra::None;
    uint8_t extraId_ = 0;
    uint8_t extraY_ = 0;  // upper edge, px
    int16_t extraX_ = 0;  // left edge, 1/64 px
    // super bomb
    uint8_t bombs_ = 0;
    uint8_t blast_ = 0;  // step of the wave in flight (1 ..), 0: none
    uint8_t blastId_ = 0;
    bool blastStruck_ = false;  // the wave has hit the boss
    // boss
    uint8_t bossEnergy_ = 0;
    uint8_t bossHit_ = 0, bossShoot_ = 0, announce_ = 0;  // steps left of these poses
    uint8_t salvo_ = 0;                                   // steps to the next announcement
    uint8_t gapY_ = 0;                                    // middle of the gap of the salvo announced or fired last
    // Memory of the demo player, the game itself never reads it: its last presses (newest first), whether they arrive late, and from
    // which step on it may set off the next bomb.
    mutable uint8_t demoSent_[shooter::kDemoReactionSteps] = {};
    mutable bool demoLate_ = false;
    mutable uint16_t demoBombFrom_ = 0;
    Enemy enemies_[kMaxEnemies] = {};
    Bullet bullets_[Stage::kMaxShots] = {};
};

static_assert(sizeof(SpaceShooter) <= 320, "SpaceShooter grew: check the memory budget");

}  // namespace minigame
