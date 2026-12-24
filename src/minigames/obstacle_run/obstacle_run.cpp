#include "src/minigames/obstacle_run/obstacle_run.h"

#include "src/core/input/virtual_buttons.h"

namespace minigame {

using namespace obstacle;

namespace {

constexpr uint16_t stepsOf(uint32_t ms) { return static_cast<uint16_t>((ms + kStepMs - 1) / kStepMs); }

constexpr int32_t kStepsPerSecond = 1000 / kStepMs;
constexpr uint16_t kRunSteps = stepsOf(kRunMs);
constexpr uint8_t kPoseSteps = stepsOf(kPoseMs);
constexpr uint8_t kLandSteps = stepsOf(kLandMs);
constexpr uint8_t kMinActionSteps = stepsOf(kMinActionMs);
constexpr uint8_t kHitSteps = stepsOf(kHitMs);
constexpr uint8_t kInvulnerableSteps = stepsOf(kInvulnerableMs);
constexpr uint16_t kAnnounceSteps = stepsOf(kAnnounceMs);
constexpr uint16_t kFallSteps = stepsOf(kFallMs);
constexpr uint16_t kShatterSteps = stepsOf(kShatterMs);
constexpr uint16_t kStoneLeadSteps = kAnnounceSteps + kFallSteps;  // from the announcement to the impact
constexpr int32_t kDriftQ8 = kDriftSpeed * 256 / kStepsPerSecond;
constexpr int16_t kStoneRestY = kGroundY - kStoneSize;

// Ground speed at step n, px/s.
int32_t speedAt(uint16_t n) { return kStartSpeed + (kEndSpeed - kStartSpeed) * n / kRunSteps; }

// Way of the ground up to step n in 1/256 px (closed form, so no rounding adds up).
int32_t distQ8(uint16_t n) {
    const int64_t run = static_cast<int64_t>(2) * kStartSpeed * kRunSteps * n + static_cast<int64_t>(kEndSpeed - kStartSpeed) * n * (n - 1);
    return static_cast<int32_t>(run * 256 / (static_cast<int64_t>(2) * kRunSteps * kStepsPerSecond));
}

// value at the start of the run .. value at its end
uint32_t ramp(uint32_t from, uint32_t to, uint16_t step) {
    const uint16_t n = step < kRunSteps ? step : kRunSteps;
    return static_cast<uint32_t>(static_cast<int32_t>(from) + (static_cast<int32_t>(to) - static_cast<int32_t>(from)) * n / kRunSteps);
}

bool overlaps(const Box& a, const Box& b) {
    const int w = (a.x + a.w < b.x + b.w ? a.x + a.w : b.x + b.w) - (a.x > b.x ? a.x : b.x);
    const int h = (a.y + a.h < b.y + b.h ? a.y + a.h : b.y + b.h) - (a.y > b.y ? a.y : b.y);
    return w >= kHitGrace && h >= kHitGrace;
}

uint8_t fraction(uint32_t done, uint32_t of) { return done >= of ? 255 : static_cast<uint8_t>(done * 255 / of); }

}  // namespace

void ObstacleRun::start(const Setup& setup) {
    *this = ObstacleRun();
    rng_.seed(setup.seed);
    centerQ8_ = kMidX * 256;
    nextId_ = kRunnerId + 1;
    const uint32_t first = kFirstArrivalMs + random(kFirstArrivalSpreadMs + 1);
    next_ = Obstacle{static_cast<uint16_t>(first / kStepMs), takeId(), Kind::Crate, false};
}

uint32_t ObstacleRun::random(uint32_t n) { return static_cast<uint32_t>(rng_.next() * 4294967296.0) % n; }

uint8_t ObstacleRun::takeId() {
    const uint8_t id = nextId_++;
    if (nextId_ <= kRunnerId) nextId_ = kRunnerId + 1;
    return id;
}

ObstacleRun::Kind ObstacleRun::drawKind(uint16_t arrive) {
    // The stage depends on when the obstacle shows up, not on when it arrives.
    constexpr int32_t kBirdWayQ8 = (kScreenW - (kMidX - kBirdW / 2)) * 256;
    uint8_t stage = 1;
    if (arrive >= stepsOf(kStoneFromMs) + kStoneLeadSteps) {
        stage = 3;
    } else if (distQ8(arrive) - distQ8(stepsOf(kBirdFromMs)) >= kBirdWayQ8) {
        stage = 2;
    }
    // Draw without putting back, so every kind of a stage comes up soon (both stone places in every full round).
    constexpr uint8_t kStageKinds[] = {0x1, 0x3, 0xF};
    if (stage != bagStage_ || bag_ == 0) {
        bagStage_ = stage;
        bag_ = kStageKinds[stage - 1];
    }
    uint8_t left = 0;
    for (uint8_t bits = bag_; bits != 0; bits = static_cast<uint8_t>(bits >> 1)) left = static_cast<uint8_t>(left + (bits & 1));
    uint32_t skip = random(left);
    for (uint8_t k = 0; k < static_cast<uint8_t>(Kind::Count); ++k) {
        if ((bag_ & (1 << k)) == 0) continue;
        if (skip-- == 0) {
            bag_ = static_cast<uint8_t>(bag_ & ~(1 << k));
            return static_cast<Kind>(k);
        }
    }
    return Kind::Crate;
}

void ObstacleRun::plan(uint16_t previousArrive, Kind previousKind) {
    const uint32_t lo = ramp(kGapMinStartMs, kGapMinEndMs, previousArrive);
    const uint32_t hi = ramp(kGapMaxStartMs, kGapMaxEndMs, previousArrive);
    uint16_t gap = static_cast<uint16_t>((lo + random(hi - lo + 1)) / kStepMs);
    const Kind kind = drawKind(static_cast<uint16_t>(previousArrive + gap));
    // When a stone in the middle is announced, a crate, bird or stone on the left before it is over: braking at once is always safe.
    if (kind == Kind::StoneMid && previousKind != Kind::StoneMid && gap < stepsOf(kGapBeforeStoneMs)) gap = stepsOf(kGapBeforeStoneMs);
    if (!isStone(kind) && isStone(previousKind) && gap < stepsOf(kGapAfterStoneMs)) gap = stepsOf(kGapAfterStoneMs);
    next_ = Obstacle{static_cast<uint16_t>(previousArrive + gap), takeId(), kind, false};
}

int16_t ObstacleRun::horizontalX(const Obstacle& o) const {
    const int16_t w = o.kind == Kind::Bird ? kBirdW : kCrateW;
    return static_cast<int16_t>(((kMidX - w / 2) * 256 + distQ8(o.arrive) - distQ8(steps_)) >> 8);
}

void ObstacleRun::spawnDue() {
    if (count_ >= kSlots) return;
    const bool due = isStone(next_.kind) ? steps_ + kStoneLeadSteps >= next_.arrive : horizontalX(next_) <= kScreenW;
    if (!due) return;
    obstacles_[count_++] = next_;
    plan(next_.arrive, next_.kind);
}

bool ObstacleRun::obstacleActor(const Obstacle& o, Actor& actor) const {
    actor = Actor{o.id, Thing::Crate, Action::Idle, 0, 0, Box{0, 0, 0, 0}};
    if (o.kind == Kind::Crate) {
        actor.box = Box{horizontalX(o), kGroundY - kCrateH, kCrateW, kCrateH};
        return true;
    }
    if (o.kind == Kind::Bird) {
        actor.thing = Thing::Bird;
        actor.action = Action::Fly;
        actor.box = Box{horizontalX(o), kGroundY - kBirdLift - kBirdH, kBirdW, kBirdH};
        return true;
    }
    const int16_t spot = o.kind == Kind::StoneMid ? kMidX : kLeftX;
    actor.thing = Thing::Stone;
    actor.box = Box{static_cast<int16_t>(spot - kStoneSize / 2), kStoneRestY, kStoneSize, kStoneSize};
    const int32_t age = static_cast<int32_t>(steps_) + kStoneLeadSteps - o.arrive;  // 0 = announced now
    if (age < kAnnounceSteps) {
        actor.action = Action::Announce;
        actor.progress = fraction(age > 0 ? age : 0, kAnnounceSteps - 1);
        return false;
    }
    if (age <= kStoneLeadSteps) {
        const int32_t t = age - kAnnounceSteps;
        actor.action = Action::Fall;
        actor.progress = fraction(t, kFallSteps);
        actor.box.y = static_cast<int16_t>(kStoneStartY + (kStoneRestY - kStoneStartY) * t * t / (static_cast<int32_t>(kFallSteps) * kFallSteps));
        return true;
    }
    actor.action = Action::Shatter;
    actor.progress = fraction(age - kStoneLeadSteps - 1, kShatterSteps - 1);
    return false;
}

bool ObstacleRun::gone(const Obstacle& o) const {
    if (isStone(o.kind)) return steps_ > o.arrive + kShatterSteps;
    return horizontalX(o) + (o.kind == Kind::Bird ? kBirdW : kCrateW) <= 0;
}

int16_t ObstacleRun::jumpHeight() const {
    if (!airborne_) return 0;
    const int32_t t = jumpMs_, all = kJumpMs;
    return static_cast<int16_t>(4 * kJumpHeight * t * (all - t) / (all * all));
}

Box ObstacleRun::figureBox() const {
    if (ducking_) return Box{static_cast<int16_t>(figureX() - kDuckW / 2), kGroundY - kDuckH, kDuckW, kDuckH};
    return Box{static_cast<int16_t>(figureX() - kRunnerW / 2), static_cast<int16_t>(kGroundY - kRunnerH - jumpHeight()), kRunnerW, kRunnerH};
}

void ObstacleRun::moveFigure(const Input& input, bool& brakeStarted) {
    const uint8_t down = static_cast<uint8_t>(input.held | input.pressed);
    const auto startJump = [this]() {
        airborne_ = true;
        jumpBuffered_ = false;
        jumpMs_ = 0;
        ducking_ = false;
        duckSteps_ = 0;
        landSteps_ = 0;
    };

    // L: jump
    if ((input.pressed & input::kBtnL) != 0) {
        if (!airborne_) {
            startJump();
        } else if (kJumpMs - jumpMs_ <= kJumpBufferMs) {
            jumpBuffered_ = true;
        }
    }
    if (airborne_) {
        jumpMs_ = static_cast<uint16_t>(jumpMs_ + kStepMs);
        if (jumpMs_ >= kJumpMs) {
            if (jumpBuffered_) {
                startJump();
            } else {
                airborne_ = false;
                jumpMs_ = 0;
                landSteps_ = kLandSteps;
            }
        }
    }

    // R: duck, only on the ground
    if (!airborne_) {
        const bool key = (down & input::kBtnR) != 0;
        if (key && !ducking_) {
            duckSteps_ = kMinActionSteps;
            landSteps_ = 0;
        }
        ducking_ = key || duckSteps_ > 0;
    }

    // M: brake, on the ground and in the air
    const bool brakeKey = (down & input::kBtnM) != 0;
    brakeStarted = brakeKey && !braking_;
    if (brakeStarted) brakeSteps_ = kMinActionSteps;
    braking_ = brakeKey || brakeSteps_ > 0;

    const int32_t target = (braking_ ? kLeftX : kMidX) * 256;
    if (centerQ8_ > target) {
        centerQ8_ = centerQ8_ - target > kDriftQ8 ? centerQ8_ - kDriftQ8 : target;
    } else {
        centerQ8_ = target - centerQ8_ > kDriftQ8 ? centerQ8_ + kDriftQ8 : target;
    }
}

void ObstacleRun::checkHits() {
    const Box figure = figureBox();
    for (uint8_t i = 0; i < count_; ++i) {
        Obstacle& o = obstacles_[i];
        Actor actor;
        if (!obstacleActor(o, actor) || o.spent || !overlaps(figure, actor.box)) continue;
        o.spent = true;  // every obstacle hits once; touched while invulnerable it is used up too
        if (invulnerableSteps_ > 0) continue;
        if (++hits_ >= kHearts) {
            finish(End::Lost);
            return;
        }
        hitSteps_ = kHitSteps;
        invulnerableSteps_ = kInvulnerableSteps;
    }
}

void ObstacleRun::dropGone() {
    uint8_t kept = 0;
    for (uint8_t i = 0; i < count_; ++i) {
        if (!gone(obstacles_[i])) obstacles_[kept++] = obstacles_[i];
    }
    count_ = kept;
}

void ObstacleRun::finish(End end) {
    end_ = end;
    // The final pose: the figure stands on the ground.
    airborne_ = jumpBuffered_ = ducking_ = braking_ = false;
    jumpMs_ = 0;
    duckSteps_ = brakeSteps_ = landSteps_ = hitSteps_ = invulnerableSteps_ = 0;
}

bool ObstacleRun::step(const Input& input) {
    if (end_ != End::None) {
        if (poseSteps_ >= kPoseSteps) return false;
        ++poseSteps_;
        return poseSteps_ < kPoseSteps;
    }

    ++steps_;
    if (duckSteps_ > 0) --duckSteps_;
    if (brakeSteps_ > 0) --brakeSteps_;
    if (landSteps_ > 0) --landSteps_;
    if (hitSteps_ > 0) --hitSteps_;
    if (invulnerableSteps_ > 0) --invulnerableSteps_;

    bool brakeStarted = false;
    moveFigure(input, brakeStarted);
    spawnDue();
    checkHits();
    dropGone();
    if (end_ == End::None && steps_ >= kRunSteps) finish(End::Won);
    updateAction(brakeStarted);
    return true;
}

Action ObstacleRun::wantedAction() const {
    if (end_ != End::None) return end_ == End::Won ? Action::Win : Action::Lose;
    if (hitSteps_ > 0) return Action::Hit;
    if (airborne_) return Action::Jump;
    if (ducking_) return Action::Duck;
    if (landSteps_ > 0) return Action::Land;
    if (braking_) return Action::Brake;
    return centerQ8_ < kMidX * 256 ? Action::CatchUp : Action::Run;
}

void ObstacleRun::updateAction(bool brakeStarted) {
    const Action wanted = wantedAction();
    if (wanted != shown_) {
        // A new press, a hit and the end show at once; everything else waits until the old action was visible long enough.
        const bool atOnce = wanted == Action::Jump || wanted == Action::Duck || wanted == Action::Hit || wanted == Action::Win ||
                            wanted == Action::Lose || (wanted == Action::Brake && brakeStarted);
        if (atOnce || shownSteps_ >= kMinActionSteps) {
            shown_ = wanted;
            shownSteps_ = 0;
            // A duck that shows up late (after a hit) stays long enough to be seen, box and action together.
            if (wanted == Action::Duck && duckSteps_ < kMinActionSteps) duckSteps_ = kMinActionSteps;
        }
    }
    if (shownSteps_ < kMinActionSteps) ++shownSteps_;
}

uint8_t ObstacleRun::actionProgress() const {
    switch (shown_) {
        case Action::Jump: return airborne_ ? fraction(jumpMs_, kJumpMs) : 255;
        case Action::Land: return landSteps_ > 0 ? fraction(kLandSteps - landSteps_, kLandSteps - 1) : 255;
        case Action::Hit: return hitSteps_ > 0 ? fraction(kHitSteps - hitSteps_, kHitSteps - 1) : 255;
        case Action::Win:
        case Action::Lose: return fraction(poseSteps_, kPoseSteps);
        default: return 0;
    }
}

void ObstacleRun::describe(Stage& stage) const {
    stage.clear();
    stage.backdrop = Backdrop::Meadow;
    stage.scroll = static_cast<uint32_t>(distQ8(steps_) >> 8);
    stage.groundY = kGroundY;
    stage.hearts = static_cast<uint8_t>(kHearts - hits_);
    stage.maxHearts = kHearts;
    stage.timePercent = static_cast<int8_t>((static_cast<uint32_t>(kRunSteps - steps_) * 100 + kRunSteps - 1) / kRunSteps);
    for (uint8_t i = 0; i < count_; ++i) {
        Actor actor;
        obstacleActor(obstacles_[i], actor);
        stage.add(actor);
    }
    // the figure last: it is drawn on top
    const uint8_t flags = invulnerableSteps_ > 0 ? kInvulnerable : 0;
    stage.add(Actor{kRunnerId, Thing::Runner, shown_, actionProgress(), flags, figureBox()});
}

Outcome ObstacleRun::outcome() const {
    const uint32_t survived = static_cast<uint32_t>(steps_) * kStepMs;
    uint32_t score = survived * 100 / kRunMs;
    if (end_ != End::Won && score > 99) score = 99;  // 100 only for the whole run
    return Outcome{static_cast<uint8_t>(score), survived, hits_};
}

Input ObstacleRun::demoInput() const {
    Input in{0, 0};
    if (end_ != End::None) return in;
    // speed at which things come closer: the ground plus the own movement of the figure
    int32_t closing = speedAt(steps_);
    if (braking_ && centerQ8_ > kLeftX * 256) closing -= kDriftSpeed;
    if (!braking_ && centerQ8_ < kMidX * 256) closing += kDriftSpeed;
    // an obstacle overlaps the standing figure enough while it is between these two
    const int16_t front = static_cast<int16_t>(figureX() + kRunnerW / 2 - kHitGrace);
    const int16_t back = static_cast<int16_t>(figureX() - kRunnerW / 2 + kHitGrace);

    for (uint8_t i = 0; i < count_; ++i) {
        const Obstacle& o = obstacles_[i];
        if (isStone(o.kind)) {
            // a stone on the left needs nothing: the good player stays in the middle
            if (o.kind == Kind::StoneMid && steps_ < o.arrive && (o.arrive - steps_) * kStepMs <= kDemoBrakeLeadMs) {
                in.held = static_cast<uint8_t>(in.held | input::kBtnM);
                if (!braking_) in.pressed = static_cast<uint8_t>(in.pressed | input::kBtnM);
            }
            continue;
        }
        const bool bird = o.kind == Kind::Bird;
        const int16_t x = horizontalX(o);
        if (x + (bird ? kBirdW : kCrateW) < back) continue;  // passed
        const int32_t lead = closing * static_cast<int32_t>(bird ? kDemoDuckLeadMs : kDemoJumpLeadMs) / 1000;
        if (x - front > lead) continue;
        if (bird) {
            in.held = static_cast<uint8_t>(in.held | input::kBtnR);
            if (!ducking_) in.pressed = static_cast<uint8_t>(in.pressed | input::kBtnR);
        } else if (!airborne_) {
            in.pressed = static_cast<uint8_t>(in.pressed | input::kBtnL);
        }
    }
    in.held = static_cast<uint8_t>(in.held | in.pressed);
    return in;
}

}  // namespace minigame
