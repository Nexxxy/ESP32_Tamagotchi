#include "src/minigames/space_shooter/space_shooter.h"

#include "src/core/input/virtual_buttons.h"

namespace minigame {

using namespace shooter;

namespace {

constexpr uint16_t stepsOf(uint32_t ms) { return static_cast<uint16_t>((ms + kStepMs - 1) / kStepMs); }

constexpr int32_t kStepsPerSecond = 1000 / kStepMs;
constexpr uint16_t kRunSteps = stepsOf(kRunMs);
constexpr uint8_t kPoseSteps = stepsOf(kPoseMs);
constexpr uint8_t kFireSteps = stepsOf(kFireMs);
constexpr uint8_t kHitSteps = stepsOf(kHitMs);
constexpr uint8_t kInvulnerableSteps = stepsOf(kInvulnerableMs);
constexpr uint8_t kBurstSteps = stepsOf(kBurstMs);
constexpr uint8_t kGunnerFirstShotSteps = stepsOf(kGunnerFirstShotMs);
constexpr uint8_t kGunnerFireSteps = stepsOf(kGunnerFireMs);
constexpr uint8_t kShootSteps = stepsOf(kGunnerShootPoseMs);
constexpr uint16_t kWobbleSteps = stepsOf(kWobblePeriodMs);
constexpr uint16_t kRainSteps = stepsOf(load::kRainMs);
constexpr uint16_t kLaneSteps = stepsOf(load::kLanePeriodMs);
constexpr int32_t kShipStepQ8 = kShipSpeed * 256 / kStepsPerSecond;
constexpr int32_t kShipTopQ8 = kShipMinY * 256;
constexpr int32_t kShipBottomQ8 = (kShipMaxY - kShipH) * 256;

// Ways per step in 1/64 px.
constexpr int16_t perStepQ6(int32_t pxPerSecond) { return static_cast<int16_t>(pxPerSecond * 64 / kStepsPerSecond); }
constexpr int16_t kOwnShotQ6 = perStepQ6(kOwnShotSpeed);
constexpr int16_t kEnemyShotQ6 = perStepQ6(kEnemyShotSpeed);

// Demo player: the ship positions as cells of one step of the ship, so they fit into one word (bit i = cell i).
constexpr int kCells = (kShipBottomQ8 - kShipTopQ8) / kShipStepQ8 + 1;
static_assert(kCells <= 63, "the demo player keeps the cells in a 64 bit word");
constexpr uint64_t kAllCells = (uint64_t{1} << kCells) - 1;

uint8_t fraction(uint32_t done, uint32_t of) { return done >= of ? 255 : static_cast<uint8_t>(done * 255 / of); }

// A smooth wave of the given period: 0 .. amplitude .. 0 .. -amplitude .. 0 (two parabolas).
int32_t wave(uint32_t t, uint32_t period, int32_t amplitude) {
    const int32_t half = static_cast<int32_t>(period / 2);
    int32_t u = static_cast<int32_t>(t % period);
    const bool back = u >= half;
    if (back) u -= half;
    const int32_t v = 4 * amplitude * u * (half - u) / (half * half);
    return back ? -v : v;
}

bool overlaps(const Box& a, const Box& b, int grace) {
    const int w = (a.x + a.w < b.x + b.w ? a.x + a.w : b.x + b.w) - (a.x > b.x ? a.x : b.x);
    const int h = (a.y + a.h < b.y + b.h ? a.y + a.h : b.y + b.h) - (a.y > b.y ? a.y : b.y);
    return w >= grace && h >= grace;
}

int16_t clampTo(int32_t v, int32_t lo, int32_t hi) { return static_cast<int16_t>(v < lo ? lo : (v > hi ? hi : v)); }

}  // namespace

void SpaceShooter::start(const Setup& setup) {
    *this = SpaceShooter();
    rng_.seed(setup.seed);
    shipQ8_ = (kShipTopQ8 + kShipBottomQ8) / 2;
    nextId_ = kShipId + 1;
    nextSpawn_ = stepsOf(kFirstSpawnMs);
    nextRock_ = static_cast<uint16_t>((kFirstRockMs + random(kFirstRockSpreadMs + 1)) / kStepMs);
}

uint32_t SpaceShooter::random(uint32_t n) { return static_cast<uint32_t>(rng_.next() * 4294967296.0) % n; }

uint8_t SpaceShooter::takeId() {
    const uint8_t id = nextId_++;
    if (nextId_ <= kShipId) nextId_ = kShipId + 1;
    return id;
}

bool SpaceShooter::loadActive() const { return steps_ >= stepsOf(load::kFromMs); }

Box SpaceShooter::shipBox() const { return Box{kShipX, shipY(), kShipW, kShipH}; }

Box SpaceShooter::bulletBox(const Bullet& b) const {
    const int16_t x = static_cast<int16_t>(b.x >> 6);
    if (b.kind == ShotKind::Own) return Box{x, b.y, kOwnShotW, kOwnShotH};
    return Box{x, b.y, kEnemyShotSize, kEnemyShotSize};
}

int16_t SpaceShooter::enemyY(const Enemy& e, uint16_t atStep) const {
    if (e.kind != Kind::Wobbler) return e.y;
    return static_cast<int16_t>(e.y + wave(static_cast<uint32_t>(atStep - e.born), kWobbleSteps, kWobbleAmplitude));
}

Box SpaceShooter::enemyBox(const Enemy& e) const {
    const int16_t x = static_cast<int16_t>(e.x >> 6);
    const int16_t y = enemyY(e, steps_);
    switch (e.kind) {
        case Kind::Flyer: return Box{x, y, kFlyerW, kFlyerH};
        case Kind::Wobbler: return Box{x, y, kWobblerW, kWobblerH};
        case Kind::Gunner: return Box{x, y, kGunnerW, kGunnerH};
        case Kind::Rock: break;
    }
    return Box{x, y, kRockSize, kRockSize};
}

void SpaceShooter::moveShip(const Input& input) {
    const uint8_t down = static_cast<uint8_t>(input.held | input.pressed);
    const bool up = (down & input::kBtnL) != 0, dn = (down & input::kBtnR) != 0;
    if (up != dn) shipQ8_ += up ? -kShipStepQ8 : kShipStepQ8;
    if (shipQ8_ < kShipTopQ8) shipQ8_ = kShipTopQ8;
    if (shipQ8_ > kShipBottomQ8) shipQ8_ = kShipBottomQ8;
    lastHeld_ = down;
}

void SpaceShooter::moveShots() {
    uint8_t kept = 0;
    for (uint8_t i = 0; i < bulletCount_; ++i) {
        Bullet b = bullets_[i];
        if (b.kind == ShotKind::Own) {
            b.x = static_cast<int16_t>(b.x + kOwnShotQ6);
            if ((b.x >> 6) >= kScreenW) continue;
        } else {
            b.x = static_cast<int16_t>(b.x - kEnemyShotQ6);
            if ((b.x >> 6) + kEnemyShotSize <= 0) continue;
        }
        bullets_[kept++] = b;
    }
    bulletCount_ = kept;
}

bool SpaceShooter::addBullet(int16_t x, int16_t y, ShotKind kind) {
    if (bulletCount_ >= Stage::kMaxShots) return false;
    if (kind == ShotKind::Enemy) {
        uint8_t enemy = 0;
        for (uint8_t i = 0; i < bulletCount_; ++i) enemy = static_cast<uint8_t>(enemy + (bullets_[i].kind == ShotKind::Enemy ? 1 : 0));
        if (enemy >= kMaxEnemyShots) return false;
    }
    bullets_[bulletCount_++] = Bullet{static_cast<int16_t>(x * 64), y, kind};
    return true;
}

void SpaceShooter::moveEnemies() {
    uint8_t kept = 0;
    for (uint8_t i = 0; i < enemyCount_; ++i) {
        Enemy e = enemies_[i];
        if (e.burst > 0) {
            if (--e.burst == 0) continue;  // gone
            enemies_[kept++] = e;          // a burst stays where it happened
            continue;
        }
        switch (e.kind) {
            case Kind::Flyer: e.x = static_cast<int16_t>(e.x - perStepQ6(kFlyerSpeed)); break;
            case Kind::Wobbler: e.x = static_cast<int16_t>(e.x - perStepQ6(kWobblerSpeed)); break;
            case Kind::Gunner: e.x = static_cast<int16_t>(e.x - perStepQ6(kGunnerSpeed)); break;
            case Kind::Rock: e.x = static_cast<int16_t>(e.x - perStepQ6(kRockSpeed)); break;
        }
        const Box box = enemyBox(e);
        if (box.x + box.w <= 0) continue;
        if (e.kind == Kind::Gunner) {
            if (e.shoot > 0) --e.shoot;
            if (e.fire > 0 && --e.fire == 0) {
                e.fire = kGunnerFireSteps;
                // only when fully on the picture and not too close
                const int16_t x = static_cast<int16_t>(box.x - kEnemyShotSize);
                const int16_t y = static_cast<int16_t>(box.y + (box.h - kEnemyShotSize) / 2);
                if (box.x >= kGunnerMinFireX && box.x + box.w <= kScreenW && addBullet(x, y, ShotKind::Enemy)) e.shoot = kShootSteps;
            }
        }
        enemies_[kept++] = e;
    }
    enemyCount_ = kept;
}

void SpaceShooter::fire() {
    if (fireSteps_ > 0) --fireSteps_;
    if (fireSteps_ > 0) return;
    fireSteps_ = kFireSteps;
    const int16_t front = kShipX + kShipW;
    const int16_t middle = static_cast<int16_t>(shipY() + (kShipH - kOwnShotH) / 2);
    if (loadActive()) {  // PROVISIONAL load phase: double shot
        addBullet(front, static_cast<int16_t>(middle - load::kDoubleOffset), ShotKind::Own);
        addBullet(front, static_cast<int16_t>(middle + load::kDoubleOffset), ShotKind::Own);
        return;
    }
    addBullet(front, middle, ShotKind::Own);
}

bool SpaceShooter::addEnemy(Kind kind, int16_t y) {
    if (enemyCount_ >= kMaxEnemies) return false;
    Enemy e{};
    e.x = kScreenW * 64;
    e.y = y;
    e.born = steps_;
    e.id = takeId();
    e.kind = kind;
    e.fire = kind == Kind::Gunner ? kGunnerFirstShotSteps : 0;
    enemies_[enemyCount_++] = e;
    return true;
}

SpaceShooter::Kind SpaceShooter::drawKind() {
    const uint8_t stage = steps_ >= stepsOf(kGunnerFromMs) ? 3 : (steps_ >= stepsOf(kWobblerFromMs) ? 2 : 1);
    // Draw without putting back, so every kind of a stage comes up soon.
    constexpr uint8_t kStageKinds[] = {0x1, 0x3, 0x7};
    if (stage != bagStage_ || bag_ == 0) {
        bagStage_ = stage;
        bag_ = kStageKinds[stage - 1];
    }
    uint8_t left = 0;
    for (uint8_t bits = bag_; bits != 0; bits = static_cast<uint8_t>(bits >> 1)) left = static_cast<uint8_t>(left + (bits & 1));
    uint32_t skip = random(left);
    for (uint8_t k = 0; k < static_cast<uint8_t>(Kind::Rock); ++k) {
        if ((bag_ & (1 << k)) == 0) continue;
        if (skip-- == 0) {
            bag_ = static_cast<uint8_t>(bag_ & ~(1 << k));
            return static_cast<Kind>(k);
        }
    }
    return Kind::Flyer;
}

void SpaceShooter::spawn() {
    if (steps_ >= nextSpawn_) {
        Kind kind = drawKind();
        if (kind == Kind::Gunner) {
            uint8_t gunners = 0;
            for (uint8_t i = 0; i < enemyCount_; ++i) gunners = static_cast<uint8_t>(gunners + (enemies_[i].kind == Kind::Gunner ? 1 : 0));
            if (gunners >= kMaxGunners) kind = Kind::Flyer;
        }
        const int16_t h = kind == Kind::Flyer ? kFlyerH : (kind == Kind::Wobbler ? kWobblerH : kGunnerH);
        const int16_t swing = kind == Kind::Wobbler ? kWobbleAmplitude : 0;
        const int16_t lo = static_cast<int16_t>(kShipMinY + swing);
        const int16_t hi = static_cast<int16_t>(kShipMaxY - h - swing);
        addEnemy(kind, static_cast<int16_t>(lo + static_cast<int16_t>(random(static_cast<uint32_t>(hi - lo + 1)))));

        uint32_t min = kGapMin1Ms, max = kGapMax1Ms;
        if (steps_ >= stepsOf(kGunnerFromMs)) {
            min = kGapMin3Ms;
            max = kGapMax3Ms;
        } else if (steps_ >= stepsOf(kWobblerFromMs)) {
            min = kGapMin2Ms;
            max = kGapMax2Ms;
        }
        nextSpawn_ = static_cast<uint16_t>(steps_ + (min + random(max - min + 1)) / kStepMs);
    }
    if (steps_ >= nextRock_) {
        // A rock aims at the height the ship flies at now.
        addEnemy(Kind::Rock, clampTo(shipY() + (kShipH - kRockSize) / 2, kShipMinY, kShipMaxY - kRockSize));
        const bool late = steps_ >= stepsOf(kGunnerFromMs);
        const uint32_t min = late ? kRockGapMin3Ms : kRockGapMin2Ms, max = late ? kRockGapMax3Ms : kRockGapMax2Ms;
        nextRock_ = static_cast<uint16_t>(steps_ + (min + random(max - min + 1)) / kStepMs);
    }
}

// PROVISIONAL load phase: a column of enemy shots from the right edge. A lane that swings slowly stays free, so there is always a way.
void SpaceShooter::rain() {
    if (!loadActive() || steps_ % kRainSteps != 0) return;
    const int32_t lane = (kShipMinY + kShipMaxY) / 2 + wave(steps_, kLaneSteps, load::kLaneSwing);
    // shot tops above the lane: [top, top + above), below it: [under, under + below)
    const int32_t above = lane - load::kLaneHalf - kEnemyShotSize - kShipMinY;
    const int32_t under = lane + load::kLaneHalf;
    const int32_t below = kShipMaxY - kEnemyShotSize - under;
    const int32_t free = (above > 0 ? above : 0) + (below > 0 ? below : 0);
    if (free <= 0) return;
    for (uint8_t i = 0; i < load::kRainShots; ++i) {
        int32_t r = static_cast<int32_t>(random(static_cast<uint32_t>(free)));
        const int32_t y = r < above ? kShipMinY + r : under + (r - (above > 0 ? above : 0));
        addBullet(kScreenW, static_cast<int16_t>(y), ShotKind::Enemy);
    }
}

// Own shots against enemies: one shot destroys one enemy; a rock swallows the shot and stays.
void SpaceShooter::hitEnemies() {
    uint8_t kept = 0;
    for (uint8_t i = 0; i < bulletCount_; ++i) {
        const Bullet b = bullets_[i];
        bool used = false;
        if (b.kind == ShotKind::Own) {
            const Box shot = bulletBox(b);
            for (uint8_t k = 0; k < enemyCount_ && !used; ++k) {
                Enemy& e = enemies_[k];
                if (e.burst > 0 || !overlaps(shot, enemyBox(e), 1)) continue;
                used = true;
                if (e.kind != Kind::Rock) {
                    e.burst = kBurstSteps;
                    e.shoot = 0;
                }
            }
        }
        if (!used) bullets_[kept++] = b;
    }
    bulletCount_ = kept;
}

void SpaceShooter::damage() {
    if (invulnerableSteps_ > 0 || end_ != End::None) return;
    if (++hits_ >= kHearts) {
        finish(End::Lost);
        return;
    }
    hitSteps_ = kHitSteps;
    invulnerableSteps_ = kInvulnerableSteps;
}

// Rammed enemies burst, a rock that was touched is used up, a shot that hits is gone; protected or not.
void SpaceShooter::hitShip() {
    const Box ship = shipBox();
    for (uint8_t k = 0; k < enemyCount_ && end_ == End::None; ++k) {
        Enemy& e = enemies_[k];
        if (e.burst > 0 || e.spent || !overlaps(ship, enemyBox(e), kHitGrace)) continue;
        if (e.kind == Kind::Rock) {
            e.spent = true;
        } else {
            e.burst = kBurstSteps;
            e.shoot = 0;
        }
        damage();
    }
    for (uint8_t i = 0; i < bulletCount_ && end_ == End::None;) {
        if (bullets_[i].kind != ShotKind::Enemy || !overlaps(ship, bulletBox(bullets_[i]), kShotGrace)) {
            ++i;
            continue;
        }
        for (uint8_t k = i; k + 1 < bulletCount_; ++k) bullets_[k] = bullets_[k + 1];
        --bulletCount_;
        damage();
    }
}

void SpaceShooter::finish(End end) {
    end_ = end;
    hitSteps_ = invulnerableSteps_ = 0;
    bulletCount_ = 0;  // a calm final pose
}

bool SpaceShooter::step(const Input& input) {
    if (end_ != End::None) {
        if (poseSteps_ >= kPoseSteps) return false;
        ++poseSteps_;
        // the world stands still, only what is bursting goes on
        uint8_t kept = 0;
        for (uint8_t i = 0; i < enemyCount_; ++i) {
            Enemy e = enemies_[i];
            if (e.burst > 0 && --e.burst == 0) continue;
            enemies_[kept++] = e;
        }
        enemyCount_ = kept;
        return poseSteps_ < kPoseSteps;
    }

    ++steps_;
    if (hitSteps_ > 0) --hitSteps_;
    if (invulnerableSteps_ > 0) --invulnerableSteps_;

    moveShip(input);
    moveShots();
    moveEnemies();
    fire();
    spawn();
    rain();
    hitEnemies();
    hitShip();
    if (end_ == End::None && steps_ >= kRunSteps) finish(End::Won);
    return true;
}

void SpaceShooter::describe(Stage& stage) const {
    stage.clear();
    stage.backdrop = Backdrop::Space;
    stage.scroll = static_cast<uint32_t>(steps_) * kScrollPxPerStep;
    stage.groundY = kScreenH;  // no ground
    stage.hearts = static_cast<uint8_t>(kHearts - hits_);
    stage.maxHearts = kHearts;
    stage.timePercent = static_cast<int8_t>((static_cast<uint32_t>(kRunSteps - steps_) * 100 + kRunSteps - 1) / kRunSteps);
    for (uint8_t i = 0; i < enemyCount_; ++i) {
        const Enemy& e = enemies_[i];
        constexpr Thing kThings[] = {Thing::Flyer, Thing::Wobbler, Thing::Gunner, Thing::Rock};
        Actor actor{e.id, kThings[static_cast<uint8_t>(e.kind)], Action::Fly, 0, 0, enemyBox(e)};
        if (e.burst > 0) {
            actor.action = Action::Burst;
            actor.progress = fraction(kBurstSteps - e.burst, kBurstSteps - 1);
        } else if (e.shoot > 0) {
            actor.action = Action::Shoot;
            actor.progress = fraction(kShootSteps - e.shoot, kShootSteps - 1);
        }
        stage.add(actor);
    }
    // the ship last: it is drawn on top
    Actor ship{kShipId, Thing::Ship, Action::Fly, 0, static_cast<uint8_t>(invulnerableSteps_ > 0 ? kInvulnerable : 0), shipBox()};
    if (end_ != End::None) {
        ship.action = end_ == End::Won ? Action::Win : Action::Lose;
        ship.progress = fraction(poseSteps_, kPoseSteps);
    } else if (hitSteps_ > 0) {
        ship.action = Action::Hit;
        ship.progress = fraction(kHitSteps - hitSteps_, kHitSteps - 1);
    }
    stage.add(ship);
    for (uint8_t i = 0; i < bulletCount_; ++i) stage.addShot(Shot{bullets_[i].kind, bulletBox(bullets_[i])});
}

Outcome SpaceShooter::outcome() const {
    const uint32_t survived = static_cast<uint32_t>(steps_) * kStepMs;
    uint32_t score = survived * 100 / kRunMs;
    if (score > 99) score = 99;  // 100 is for the boss to come
    return Outcome{static_cast<uint8_t>(score), survived, hits_};
}

// ---- Automatic player ----------------------------------------------------------------------------------------------------------------
// It looks kDemoHorizonSteps ahead: for every step it marks the ship positions (cells) in which something would hit, then works backwards
// which positions still have a way through. The next step goes towards a safe place in line with the next enemy, but only where a way
// through exists.
//
// Reaction time: if what the game has received is not what the player pressed last, its presses arrive late (by the 100 ms of the fairness
// rule). From then on it plans from the place and time at which its next press will take effect. Played directly (demo mode on the
// device), this never happens.

void SpaceShooter::blockedCells(uint64_t* blocked, int16_t margin) const {
    for (int k = 0; k < kDemoLookSteps; ++k) blocked[k] = 0;
    const int protectedSteps = invulnerableSteps_ > kDemoInvulnerableSlack ? invulnerableSteps_ - kDemoInvulnerableSlack : 0;

    // Marks for step k (1 .. horizon) the cells in which the ship touches this box.
    const auto block = [&](int k, int x, int y, int w, int h, int grace) {
        if (k <= protectedSteps) return;
        if (x > kShipX + kShipW - grace + margin || x + w < kShipX + grace - margin) return;
        const int32_t lo = (y + grace - kShipH - margin) * 256 - kShipTopQ8;
        const int32_t hi = (y + h - grace + margin) * 256 - kShipTopQ8;
        if (hi < 0) return;
        int first = lo <= 0 ? 0 : static_cast<int>((lo + kShipStepQ8 - 1) / kShipStepQ8);
        int last = static_cast<int>(hi / kShipStepQ8);
        if (last >= kCells) last = kCells - 1;
        if (first > last) return;
        blocked[k - 1] |= ((uint64_t{2} << last) - 1) & ~((uint64_t{1} << first) - 1);
    };
    const auto blockShot = [&](int from, int32_t xQ6, int y) {
        for (int k = from; k <= kDemoLookSteps; ++k) {
            const int x = static_cast<int>((xQ6 - kEnemyShotQ6 * (k - from)) >> 6);
            block(k, x, y, kEnemyShotSize, kEnemyShotSize, kShotGrace);
        }
    };

    for (uint8_t i = 0; i < enemyCount_; ++i) {
        const Enemy& e = enemies_[i];
        if (e.burst > 0 || e.spent) continue;
        const Box now = enemyBox(e);
        const int16_t speed = perStepQ6(e.kind == Kind::Flyer     ? kFlyerSpeed
                                        : e.kind == Kind::Wobbler ? kWobblerSpeed
                                        : e.kind == Kind::Gunner  ? kGunnerSpeed
                                                                  : kRockSpeed);
        for (int k = 1; k <= kDemoLookSteps; ++k) {
            const int x = (e.x - speed * k) >> 6;
            block(k, x, enemyY(e, static_cast<uint16_t>(steps_ + k)), now.w, now.h, kHitGrace);
        }
        // the shots a gunner is about to fire
        if (e.kind != Kind::Gunner) continue;
        for (int k = e.fire; k > 0 && k < kDemoLookSteps; k += kGunnerFireSteps) {
            const int x = (e.x - speed * k) >> 6;
            if (x >= kGunnerMinFireX && x + kGunnerW <= kScreenW) blockShot(k, (x - kEnemyShotSize) * 64, e.y + (kGunnerH - kEnemyShotSize) / 2);
        }
    }
    for (uint8_t i = 0; i < bulletCount_; ++i) {
        const Bullet& b = bullets_[i];
        if (b.kind == ShotKind::Enemy) blockShot(1, b.x - kEnemyShotQ6, b.y);
    }
}

// The cell from which the own shots meet the nearest enemy that can be destroyed; the middle of the range without one.
int SpaceShooter::aimCell() const {
    const Enemy* nearest = nullptr;
    for (uint8_t i = 0; i < enemyCount_; ++i) {
        const Enemy& e = enemies_[i];
        if (e.burst > 0 || e.kind == Kind::Rock || (e.x >> 6) < kShipX + kShipW) continue;
        if (nearest == nullptr || e.x < nearest->x) nearest = &e;
    }
    if (nearest == nullptr) return kCells / 2;
    const Box box = enemyBox(*nearest);
    const int wayQ6 = nearest->x - (kShipX + kShipW) * 64;
    const uint16_t meet = static_cast<uint16_t>(steps_ + wayQ6 / (kOwnShotQ6 + perStepQ6(kWobblerSpeed)));
    const int32_t topQ8 = (enemyY(*nearest, meet) + (box.h - kShipH) / 2) * 256 - kShipTopQ8;
    const int cell = static_cast<int>((topQ8 + kShipStepQ8 / 2) / kShipStepQ8);
    return cell < 0 ? 0 : (cell >= kCells ? kCells - 1 : cell);
}

// Whether the way from cell to target is free in every step, when the ship starts after delay steps and stays at the target.
bool SpaceShooter::pathFree(const uint64_t* blocked, int cell, int target, int delay) {
    int at = cell;
    for (int k = 0; k < kDemoHorizonSteps; ++k) {
        if (k >= delay && at != target) at += target > at ? 1 : -1;
        if ((blocked[k] >> at) & 1) return false;
    }
    return true;
}

Input SpaceShooter::demoInput() const {
    if (end_ != End::None) return Input{0, 0};
    const auto directionOf = [](uint8_t held) { return (held & input::kBtnL) != 0 ? -1 : ((held & input::kBtnR) != 0 ? 1 : 0); };

    // Where the ship will be when the next press takes effect.
    if (lastHeld_ != demoSent_[0]) demoLate_ = true;
    const int lag = demoLate_ ? kDemoReactionSteps : 0;
    int32_t topQ8 = shipQ8_;
    for (int i = lag - 1; i >= 0; --i) {
        topQ8 += directionOf(demoSent_[i]) * kShipStepQ8;
        topQ8 = topQ8 < kShipTopQ8 ? kShipTopQ8 : (topQ8 > kShipBottomQ8 ? kShipBottomQ8 : topQ8);
    }
    const uint8_t before = demoLate_ ? demoSent_[0] : lastHeld_;  // what is held when the next press takes effect
    const int cell = static_cast<int>((topQ8 - kShipTopQ8 + kShipStepQ8 / 2) / kShipStepQ8);
    const int aim = aimCell();

    const auto press = [this, before](int direction) {
        const uint8_t held = direction < 0 ? input::kBtnL : (direction > 0 ? input::kBtnR : 0);
        for (int i = kDemoReactionSteps - 1; i > 0; --i) demoSent_[i] = demoSent_[i - 1];
        demoSent_[0] = held;
        return Input{held, static_cast<uint8_t>(held & ~before)};
    };

    uint64_t look[kDemoLookSteps];
    uint64_t* const blocked = look + lag;  // from the moment the next press takes effect

    // Where to go: a cell that stays free with a free way to it, close to the aim and not far from here. It stops somewhere around
    // the target (dead zone), so at best all of that is free; if there is no such cell, it gets less picky.
    struct Pass {
        int16_t margin;
        uint8_t spare;  // free cells wanted around the target
    };
    constexpr Pass kPasses[] = {{kDemoWideMargin, kDemoStopCells}, {kDemoNarrowMargin, kDemoStartCells}, {kDemoNarrowMargin, 0}};
    for (const Pass& pass : kPasses) {
        blockedCells(look, pass.margin);
        uint64_t stay = 0;  // cells in which the ship cannot simply stay
        for (int k = 0; k < kDemoHorizonSteps; ++k) stay |= blocked[k];
        uint64_t around = stay;
        for (int d = 1; d <= pass.spare; ++d) around |= (stay << d) | (stay >> d);
        int target = -1, best = 0x7FFFFFFF;
        for (int t = 0; t < kCells; ++t) {
            if ((around >> t) & 1) continue;
            const int cost = 2 * (t > aim ? t - aim : aim - t) + (t > cell ? t - cell : cell - t);
            if (cost >= best || !pathFree(blocked, cell, t, 0) || !pathFree(blocked, cell, t, kDemoLeadSteps)) continue;
            best = cost;
            target = t;
        }
        if (target < 0) continue;
        // A moving ship is stopped early, a standing one only starts for a real distance.
        const int off = target - cell;
        int dead = off * directionOf(before) > 0 ? kDemoStopCells : kDemoStartCells;
        if (((stay >> cell) & 1) != 0) dead = 0;
        return press(off > dead ? 1 : (off < -dead ? -1 : 0));
    }

    // No such cell: any way through, worked out backwards from the end of the horizon.
    uint64_t way = ~blocked[kDemoHorizonSteps - 1] & kAllCells;
    for (int k = kDemoHorizonSteps - 2; k >= 0; --k) way = ~blocked[k] & (way | (way << 1) | (way >> 1)) & kAllCells;
    const int towards = aim > cell ? 1 : (aim < cell ? -1 : 0);
    const int choices[] = {0, towards, 1, -1};
    for (const int d : choices) {
        const int next = cell + d < 0 ? 0 : (cell + d >= kCells ? kCells - 1 : cell + d);
        if ((way >> next) & 1) return press(d);
    }
    return press(towards);
}

}  // namespace minigame
