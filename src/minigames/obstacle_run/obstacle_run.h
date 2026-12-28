// Minigame "obstacle run" (PoC 7): the figure runs to the right, the ground moves to the left. L jumps, R ducks, M brakes (the figure
// falls back to the left while held). Crates, birds and falling stones come in three stages; two hearts; surviving 40 s is 100 %.
//
// Integer only (positions in 1/256 px), randomness only from the seed: the same seed and inputs give the same round. Obstacles are
// planned by the step at which they arrive at the figure (horizontal ones: their middle reaches the middle column; stones: they
// hit the ground), so the spacing that makes a round feasible is set directly.
#pragma once

#include <cstdint>

#include "src/core/minigame/minigame.h"
#include "src/core/rng/rng.h"

namespace minigame {

// ---- tuning: all values are meant to be adjusted by feel ----
namespace obstacle {

// picture
constexpr int16_t kScreenW = 280;
constexpr int16_t kGroundY = 192;

// round
constexpr uint32_t kRunMs = 40000;
constexpr uint32_t kPoseMs = 1200;    // win / lose pose after the run
constexpr int32_t kStartSpeed = 130;  // ground speed at the start, px/s
constexpr int32_t kEndSpeed = 200;    // ground speed at the end, px/s (linear in between)

// figure
constexpr int16_t kRunnerW = 28, kRunnerH = 48;  // standing and jumping
constexpr int16_t kDuckW = 40, kDuckH = 24;
constexpr int16_t kMidX = 140;       // its middle when running
constexpr int16_t kLeftX = 60;       // furthest left when braking
constexpr int32_t kDriftSpeed = 100;  // falling back and catching up, px/s
constexpr uint32_t kJumpMs = 750;
constexpr int32_t kJumpHeight = 74;
constexpr uint32_t kJumpBufferMs = 120;  // a press this long before landing jumps again on landing
constexpr uint32_t kLandMs = 120;
constexpr uint32_t kMinActionMs = 100;  // shortest duck, brake and shown action

// hits
constexpr uint8_t kHearts = 2;
constexpr int16_t kHitGrace = 4;  // boxes have to overlap this much in both directions
constexpr uint32_t kHitMs = 300;
constexpr uint32_t kInvulnerableMs = 1500;

// obstacles
constexpr int16_t kCrateW = 24, kCrateH = 28;
constexpr int16_t kBirdW = 36, kBirdH = 24;
constexpr int16_t kBirdLift = 30;  // lower edge of the bird above the ground
constexpr int16_t kStoneSize = 22;
constexpr int16_t kStoneStartY = -22;  // falls from just above the picture
constexpr uint32_t kAnnounceMs = 900;
constexpr uint32_t kFallMs = 1200;  // accelerated
constexpr uint32_t kShatterMs = 360;

// schedule: times at which obstacles arrive at the figure
constexpr uint32_t kFirstArrivalMs = 3000, kFirstArrivalSpreadMs = 600;
constexpr uint32_t kGapMinStartMs = 1800, kGapMaxStartMs = 2800;  // between two arrivals, at the start
constexpr uint32_t kGapMinEndMs = 1400, kGapMaxEndMs = 2200;      // at the end of the run
constexpr uint32_t kGapBeforeStoneMs = 2300;                      // before a stone in the middle (unless one came before): at least this
constexpr uint32_t kGapAfterStoneMs = 1800;                       // stone, then crate or bird: time to come back to the middle
constexpr uint32_t kBirdFromMs = 10000;                           // not on the picture before
constexpr uint32_t kStoneFromMs = 20000;                          // not announced before

// automatic player: how early it presses
constexpr uint32_t kDemoJumpLeadMs = 260;   // before the crate touches
constexpr uint32_t kDemoDuckLeadMs = 400;   // before the bird touches
constexpr uint32_t kDemoBrakeLeadMs = 800;  // before a stone in the middle lands

}  // namespace obstacle

class ObstacleRun final : public Minigame {
public:
    void start(const Setup& setup) override;
    bool step(const Input& input) override;
    void describe(Stage& stage) const override;
    Outcome outcome() const override;
    Input demoInput() const override;

private:
    enum class Kind : uint8_t { Crate, Bird, StoneMid, StoneLeft, Count };
    enum class End : uint8_t { None, Won, Lost };

    struct Obstacle {
        uint16_t arrive;  // step of the run at which it arrives at the figure
        uint8_t id;
        Kind kind;
        bool spent;  // has touched the figure, cannot hit any more
    };

    static constexpr uint8_t kSlots = 6;  // at most this many on the stage at once
    static constexpr uint8_t kRunnerId = 1;

    static bool isStone(Kind kind) { return kind == Kind::StoneMid || kind == Kind::StoneLeft; }

    uint32_t random(uint32_t n);
    uint8_t takeId();
    void plan(uint16_t previousArrive, Kind previousKind);
    Kind drawKind(uint16_t arrive);
    void spawnDue();
    void moveFigure(const Input& input, bool& brakeStarted);
    void checkHits();
    void dropGone();
    void finish(End end);
    void updateAction(bool brakeStarted);
    Action wantedAction() const;
    uint8_t actionProgress() const;

    int16_t figureX() const { return static_cast<int16_t>(centerQ8_ >> 8); }
    int16_t jumpHeight() const;
    Box figureBox() const;
    int16_t horizontalX(const Obstacle& o) const;
    // Fills what obstacle o is right now; true if it can hit.
    bool obstacleActor(const Obstacle& o, Actor& actor) const;
    bool gone(const Obstacle& o) const;

    tama::rng::Mulberry32 rng_;
    int32_t centerQ8_ = 0;
    uint16_t steps_ = 0;  // steps of the run
    uint16_t jumpMs_ = 0;
    uint8_t duckSteps_ = 0, brakeSteps_ = 0, landSteps_ = 0, hitSteps_ = 0, invulnerableSteps_ = 0, poseSteps_ = 0, shownSteps_ = 0;
    uint8_t hits_ = 0;
    uint8_t nextId_ = 0;
    uint8_t bag_ = 0;       // kinds still to draw, one bit each
    uint8_t bagStage_ = 0;  // stage the bag was filled for
    uint8_t count_ = 0;     // used entries of obstacles_
    bool airborne_ = false, jumpBuffered_ = false, ducking_ = false, braking_ = false;
    End end_ = End::None;
    Action shown_ = Action::Run;
    Obstacle next_ = {};  // planned, not yet on the stage
    Obstacle obstacles_[kSlots] = {};
};

static_assert(sizeof(ObstacleRun) <= 128, "ObstacleRun grew: check the memory budget");

}  // namespace minigame
