// Tests of the minigame session (src/core/minigame) with a test game: phases and times, fixed step and catching up, presses,
// limits, stars, and the list of the games.

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "src/core/input/virtual_buttons.h"
#include "src/core/minigame/registry.h"
#include "src/core/minigame/session.h"
#include "tools/fw/test_util.h"

namespace fwtest {

namespace {

using input::kBtnL;
using input::kBtnM;
using input::kBtnR;
using minigame::Entry;
using minigame::Input;
using minigame::Outcome;
using minigame::Phase;
using minigame::Session;
using minigame::Setup;
using minigame::Stage;

// What the test game saw, and how it shall behave.
struct Record {
    std::vector<Input> inputs;
    uint32_t seed = 0;
    size_t length = 1000000;  // steps until the game is over
    Outcome outcome{50, 1000, 1};
};
Record g_rec;

class FakeGame final : public minigame::Minigame {
public:
    void start(const Setup& setup) override { g_rec.seed = setup.seed; }
    bool step(const Input& in) override {
        g_rec.inputs.push_back(in);
        return g_rec.inputs.size() < g_rec.length;
    }
    void describe(Stage& stage) const override {
        stage.clear();
        stage.scroll = static_cast<uint32_t>(g_rec.inputs.size());
    }
    Outcome outcome() const override { return g_rec.outcome; }
    Input demoInput() const override { return Input{kBtnR, kBtnL}; }
};

const Entry kFake{"fake", "Fake", &minigame::create<FakeGame>};

// A session with its own clock.
struct Rig {
    Session session;
    uint64_t us = 1000000;

    explicit Rig(bool demo = false) {
        g_rec = Record();
        session.start(kFake, 7, demo, us);
    }
    bool after(uint32_t ms, uint8_t held = 0, uint8_t pressed = 0) {
        us += static_cast<uint64_t>(ms) * 1000;
        return session.advance(us, held, pressed);
    }
    // ms in calls of one step each
    void run(uint32_t ms, uint8_t held = 0) {
        for (uint32_t t = 0; t < ms; t += 20) after(20, held);
    }
    size_t steps() const { return g_rec.inputs.size(); }
};

std::string str(uint64_t v) { return std::to_string(v); }

void expectEq(uint64_t got, uint64_t want, const std::string& what) { check(got == want, what + ": got " + str(got) + ", expected " + str(want)); }

void expectPhase(const Session& s, Phase want, const std::string& what) {
    expectEq(static_cast<uint64_t>(s.phase()), static_cast<uint64_t>(want), what + " (phase)");
}

void testPhases() {
    Rig r;
    expectPhase(r.session, Phase::Splash, "after start");
    check(r.session.active() && r.session.entry() == &kFake, "active with its entry");
    expectEq(g_rec.seed, 7, "seed handed to the game");
    r.run(2980);
    expectPhase(r.session, Phase::Splash, "2980 ms");
    check(r.after(20), "the change to Play asks for a frame");
    expectPhase(r.session, Phase::Play, "3000 ms");
    expectEq(r.steps(), 0, "no game step during the splash");
    expectEq(r.session.stars(), 0, "no stars while playing");
    g_rec.length = 3;
    check(r.after(20), "a step asks for a frame");
    expectEq(r.steps(), 1, "one step");
    r.after(40);
    expectPhase(r.session, Phase::Stars, "game over");
    expectEq(r.session.stars(), 2, "stars for 50 %");
    expectEq(r.session.outcome().scorePercent, 50, "outcome");
    r.run(2980);
    expectPhase(r.session, Phase::Stars, "stars for 2980 ms");
    check(r.after(20), "the change to Done asks for a frame");
    expectPhase(r.session, Phase::Done, "stars over");
    check(!r.session.active(), "not active when done");
    check(!r.after(100), "nothing happens when done");
    expectEq(r.steps(), 3, "no further steps");
    Stage stage;
    r.session.describe(stage);
    expectEq(stage.scroll, 3, "the last picture stays available");
    expectEq(r.session.stars(), 2, "stars stay");
}

void testCatchUp() {
    Rig r;
    r.run(3000);
    check(!r.after(5), "5 ms: nothing moved");
    r.after(15);
    expectEq(r.steps(), 1, "20 ms together");
    r.after(200);
    expectEq(r.steps(), 11, "200 ms are caught up");
    r.after(30);
    expectEq(r.steps(), 12, "30 ms: one step");
    r.after(10);
    expectEq(r.steps(), 13, "the rest of 10 ms is kept");
    r.after(5000);
    expectEq(r.steps(), 63, "a gap over 1 s counts as 1 s");
    check(!r.session.advance(r.us - 1000000, 0, 0), "time going back does nothing");
    expectEq(r.steps(), 63, "no step for time going back");
}

void testPresses() {
    Rig r;
    r.run(3000);
    r.after(5, 0, kBtnL);
    r.after(5, 0, kBtnR);
    expectEq(r.steps(), 0, "no step due yet");
    r.after(10);
    expectEq(r.steps(), 1, "step due");
    expectEq(g_rec.inputs[0].pressed, kBtnL | kBtnR, "presses are kept for the next step");
    r.after(100, kBtnM, kBtnR);
    expectEq(r.steps(), 6, "five steps caught up");
    expectEq(g_rec.inputs[1].pressed, kBtnR, "a press goes into the first of them");
    for (size_t i = 2; i < 6; ++i) expectEq(g_rec.inputs[i].pressed, 0, "not into the others, step " + str(i));
    for (size_t i = 1; i < 6; ++i) expectEq(g_rec.inputs[i].held, kBtnM, "held goes into all, step " + str(i));
}

void testSplashPresses() {
    Rig r;
    r.after(1000, kBtnL, kBtnL);
    r.after(1000, kBtnL, kBtnM);
    r.after(990, kBtnL, kBtnR);
    // ends the splash and already runs two steps
    r.after(50, kBtnL, kBtnM);
    expectPhase(r.session, Phase::Play, "run started");
    expectEq(r.steps(), 2, "steps in the call that ends the splash");
    for (const Input& in : g_rec.inputs) {
        expectEq(in.pressed, 0, "a press from the splash does not count");
        expectEq(in.held, kBtnL, "a button held at the start is only held");
    }
    r.after(20, kBtnL);
    expectEq(g_rec.inputs.back().pressed, 0, "still no press");
}

void testPlayLimit() {
    Rig r;
    r.run(3000);
    r.run(Session::kMaxPlayMs - 20);
    expectPhase(r.session, Phase::Play, "just below the limit");
    r.after(20);
    expectPhase(r.session, Phase::Stars, "the run ends after 65 s at the latest");
    expectEq(r.steps(), Session::kMaxPlayMs / 20, "steps of the run");
}

void testStop() {
    Rig r;
    r.run(3100);
    r.session.stop();
    expectPhase(r.session, Phase::Idle, "stopped");
    check(!r.session.active() && r.session.entry() == nullptr, "nothing left");
    expectEq(r.session.outcome().scorePercent, 0, "no result");
    expectEq(r.session.outcome().survivedMs, 0, "no time");
    expectEq(r.session.stars(), 0, "no stars");
    Stage stage;
    stage.scroll = 99;
    r.session.describe(stage);
    expectEq(stage.scroll, 0, "empty stage");
    check(!r.after(100), "nothing happens after stop");

    Session broken;
    const Entry none{"none", "None", [](void*, size_t) -> minigame::Minigame* { return nullptr; }};
    check(!broken.start(none, 1, false, 0), "a game that cannot be created does not start");
    expectPhase(broken, Phase::Idle, "not started");
}

void testDemo() {
    Rig r(true);
    r.run(3000);
    r.after(60, kBtnM, kBtnM);
    expectEq(r.steps(), 3, "steps");
    for (const Input& in : g_rec.inputs) {
        expectEq(in.held, kBtnR, "the demo input is used (held)");
        expectEq(in.pressed, kBtnL, "the demo input is used (pressed)");
    }
}

void testStars() {
    expectEq(minigame::starsFor(0), 1, "0 %");
    expectEq(minigame::starsFor(39), 1, "39 %");
    expectEq(minigame::starsFor(40), 2, "40 %");
    expectEq(minigame::starsFor(99), 2, "99 %");
    expectEq(minigame::starsFor(100), 3, "100 %");
}

void testRegistry() {
    expectEq(minigame::count(), 2, "number of games");
    const Entry* run = minigame::find("obstacle_run");
    check(run != nullptr && run == minigame::at(0), "found by id");
    check(run != nullptr && std::string(run->splash) == "ObstacleRun", "splash name");
    const Entry* shooter = minigame::find("space_shooter");
    check(shooter != nullptr && shooter == minigame::at(1), "second game found by id");
    check(shooter != nullptr && std::string(shooter->splash) == "SpaceShooter", "splash name of the second game");
    check(minigame::find("nothing") == nullptr && minigame::find(nullptr) == nullptr, "unknown id");
    check(minigame::at(minigame::count()) == nullptr, "no game beyond the end");
    check(&minigame::pick(0) == run && &minigame::pick(1) == shooter, "the number picks the game");
    check(&minigame::pick(0xFFFFFFFFu) == shooter && &minigame::pick(0xFFFFFFFEu) == run, "any number picks a game");
}

// The list of shots and the stock of bombs of a stage.
void testStageShots() {
    Stage stage;
    expectEq(stage.shotCount, 0, "empty at first");
    check(stage.bombs == 0 && stage.maxBombs == 0, "no bombs at first");
    for (int i = 0; i < Stage::kMaxShots; ++i) {
        const bool added = stage.addShot(minigame::Shot{minigame::ShotKind::Enemy, minigame::Box{static_cast<int16_t>(i), 1, 2, 3}});
        check(added, "shot " + str(i) + " fits");
    }
    check(!stage.addShot(minigame::Shot{minigame::ShotKind::Own, minigame::Box{0, 0, 1, 1}}), "the list is full");
    expectEq(stage.shotCount, Stage::kMaxShots, "full");
    expectEq(stage.shots[Stage::kMaxShots - 1].box.x, Stage::kMaxShots - 1, "the last one is kept");
    expectEq(stage.count, 0, "shots do not take the places of actors");
    stage.bombs = 1;
    stage.maxBombs = 2;
    stage.clear();
    expectEq(stage.shotCount, 0, "cleared");
    check(stage.bombs == 0 && stage.maxBombs == 0, "bombs cleared");
}

// The real game through the session: the automatic player gets three stars.
void testRealRound() {
    Session s;
    uint64_t us = 0;
    const Entry* run = minigame::find("obstacle_run");
    check(run != nullptr && s.start(*run, 123, true, us), "starts");
    uint32_t ms = 0;
    while (s.active() && ms < 120000) {
        us += 33000;  // about 30 frames a second
        ms += 33;
        s.advance(us, 0, 0);
    }
    expectPhase(s, Phase::Done, "round done");
    expectEq(s.stars(), 3, "three stars");
    expectEq(s.outcome().scorePercent, 100, "full score");
    check(ms >= 47000 && ms <= 47500, "splash 3 s, run 40 s, pose 1.2 s, stars 3 s: took " + str(ms) + " ms");
}

}  // namespace

void minigameCases() {
    runCase("minigame: phases splash, play, stars, done", testPhases);
    runCase("minigame: fixed step, catching up, gap limit", testCatchUp);
    runCase("minigame: presses are kept and used once", testPresses);
    runCase("minigame: presses during the splash do not count", testSplashPresses);
    runCase("minigame: the run ends after 65 s at the latest", testPlayLimit);
    runCase("minigame: stop and a game that does not start", testStop);
    runCase("minigame: demo mode uses the game's input", testDemo);
    runCase("minigame: stars", testStars);
    runCase("minigame: list of games", testRegistry);
    runCase("minigame: shots and bombs of a stage", testStageShots);
    runCase("minigame: a whole demo round of the obstacle run", testRealRound);
}

}  // namespace fwtest
