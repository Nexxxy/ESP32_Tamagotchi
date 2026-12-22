#include "src/visu/minigame_view.h"

#include <LUXEL/Scene.h>

#include "src/hal/panel.h"

// Scene::draw() compares each frame with the last one and sends only the rectangles of the changed elements; touching ones are
// merged, more than Scene::kMaxDirty of them mean the whole screen. Therefore:
//   - everything that stands still (sky, ground, hearts) is built identically every frame,
//   - the ground marks are one text element, so they cost one band instead of one rectangle per mark,
//   - the ground marks lie low enough not to touch the figure or the obstacles,
//   - the parts of the figure touch each other and merge into one or two rectangles.
// Drawing order: background (detail 2), ground, marks, shadows, obstacles, runner, hearts and time bar.

namespace visu {

namespace {

using luxel::Color;
using luxel::Scene;

constexpr int kGroundY = kMinigameGroundY;
constexpr int kMarkY = 208;  // ground marks, scale 1: a band of only 8 px is sent when they move
constexpr int kMarkPeriod = 8 * 6;  // "==      " per period: two double dashes
constexpr int kMarkPeriods = 7;     // 336 px: the screen plus one period
constexpr const char* kMarks = "==      ==      ==      ==      ==      ==      ==      ";

constexpr int kHeartX = 32;
constexpr int kHeartY = 10;
constexpr int kHeartW = 14;
constexpr int kHeartH = 12;
constexpr int kHeartPitch = 20;
constexpr int kBarX = 150;
constexpr int kBarY = 11;
constexpr int kBarW = 100;
constexpr int kBarH = 10;

static_assert(panel::isVisible(kHeartX, kHeartY) && panel::isVisible(kHeartX + (kMaxMinigameHearts - 1) * kHeartPitch + kHeartW - 1, kHeartY),
              "hearts in a display corner");
static_assert(panel::isVisible(kBarX, kBarY) && panel::isVisible(kBarX + kBarW - 1, kBarY), "time bar in a display corner");
static_assert(kMarkPeriods * kMarkPeriod >= panel::kWidth + kMarkPeriod, "ground marks must cover the screen at every offset");

// Background of detail 2: soft hills and clouds drifting slowly to the left.
void buildBackground(Scene& scene, const MinigameView& v) {
    constexpr int kHillPeriod = 440;
    constexpr int kHillR = 90;
    const int hill = static_cast<int>(v.groundScroll / 6);
    for (int i = 0; i < 2; ++i) {
        const int cx = panel::kWidth + kHillR - (hill + 130 + i * kHillPeriod / 2) % kHillPeriod;
        scene.glow(cx, kGroundY, kHillR, 62, Color::DarkGreen, 255);
    }
    constexpr int kCloudPeriod = 380;
    const int cloud = static_cast<int>(v.groundScroll / 10);
    constexpr int kCloudY[3] = {48, 76, 40};
    for (int i = 0; i < 3; ++i) {
        const int cx = panel::kWidth + 40 - (cloud + 60 + i * kCloudPeriod / 3) % kCloudPeriod;
        scene.glow(cx, kCloudY[i], 36, 13, Color::White, 255);
    }
}

void buildGround(Scene& scene, const MinigameView& v) {
    scene.rect(0, kGroundY, panel::kWidth, panel::kHeight - kGroundY, Color::None, Color::Brown);
    if (v.detail >= 1) scene.text(-static_cast<int>(v.groundScroll % kMarkPeriod), kMarkY, kMarks, 1, Color::Orange);
}

// The shadow of a falling thing (flat in detail 0) and of the runner (detail 1 and up only).
void buildShadows(Scene& scene, const MinigameView& v) {
    for (int i = 0; i < v.objectCount; ++i) {
        const MinigameObject& o = v.objects[i];
        if (o.kind != MinigameObjectKind::Shadow) continue;
        if (v.detail >= 1) {
            scene.glow(o.x + o.w / 2, o.y + o.h / 2, o.w / 2 + 3, o.h / 2 + 2, Color::Black, 200);
        } else {
            scene.rect(o.x, o.y, o.w, o.h, Color::None, Color::Black);
        }
    }
    if (v.detail >= 1 && v.runnerVisible) {
        int lift = kGroundY - v.runnerFootY;
        lift = lift < 0 ? 0 : (lift > 64 ? 64 : lift);
        scene.glow(v.runnerX, kGroundY + 3, 20 - lift / 8, 5, Color::Black, 130);
    }
}

void buildObstacles(Scene& scene, const MinigameView& v) {
    for (int i = 0; i < v.objectCount; ++i) {
        const MinigameObject& o = v.objects[i];
        switch (o.kind) {
            case MinigameObjectKind::Low:  // a crate: red with a light lid
                scene.rect(o.x, o.y, o.w, o.h, Color::Black, Color::Red);
                scene.rect(o.x + 2, o.y + 2, o.w - 4, 5, Color::None, Color::Orange);
                break;
            case MinigameObjectKind::High:  // a flying beast: purple with a yellow eye, looking at the runner
                scene.rect(o.x, o.y, o.w, o.h, Color::Black, Color::Purple);
                scene.rect(o.x + 5, o.y + 6, 7, 7, Color::Black, Color::Yellow);
                break;
            case MinigameObjectKind::Falling:  // a rock
                scene.rect(o.x, o.y, o.w, o.h, Color::Black, Color::DarkGray);
                scene.rect(o.x + 3, o.y + 3, o.w / 2 - 2, o.h / 3, Color::None, Color::LightGray);
                break;
            case MinigameObjectKind::Shadow: break;  // buildShadows()
        }
    }
}

// The placeholder figure, facing right; feet at (runnerX, runnerFootY). Run 28 x 48, Duck 40 x 24.
void buildRunner(Scene& scene, const MinigameView& v) {
    if (!v.runnerVisible) return;
    const int x = v.runnerX;
    const int y = v.runnerFootY;
    const Color skin = Color::Pink;
    const Color shirt = Color::Blue;
    const Color trousers = Color::DarkBlue;
    if (v.pose == RunnerPose::Duck) {
        scene.rect(x - 16, y - 7, 10, 7, Color::None, trousers);
        scene.rect(x - 2, y - 7, 10, 7, Color::None, trousers);
        scene.rect(x - 18, y - 19, 28, 13, Color::Black, shirt);
        scene.rect(x + 6, y - 24, 16, 15, Color::Black, skin);
        scene.rect(x + 16, y - 20, 4, 4, Color::None, Color::Black);
        return;
    }
    if (v.pose == RunnerPose::Jump) {  // legs drawn up, knees forward
        scene.rect(x - 9, y - 16, 10, 16, Color::None, trousers);
        scene.rect(x - 1, y - 16, 14, 8, Color::None, trousers);
    } else {
        const bool apart = (v.groundScroll / 20) % 2 == 0;
        scene.rect(apart ? x - 9 : x - 6, y - 15, 6, 15, Color::None, trousers);
        scene.rect(apart ? x + 3 : x, y - 15, 6, 15, Color::None, trousers);
    }
    scene.rect(x - 9, y - 31, 18, 17, Color::Black, shirt);
    scene.rect(x - 7, y - 48, 18, 18, Color::Black, skin);
    scene.rect(x + 4, y - 43, 4, 4, Color::None, Color::Black);
}

void buildHeart(Scene& scene, int x, Color color) {
    scene.rect(x + 1, kHeartY, 5, 3, Color::None, color);
    scene.rect(x + 8, kHeartY, 5, 3, Color::None, color);
    scene.rect(x, kHeartY + 2, kHeartW, 5, Color::None, color);
    scene.rect(x + 2, kHeartY + 7, kHeartW - 4, 2, Color::None, color);
    scene.rect(x + 5, kHeartY + 9, kHeartW - 10, kHeartH - 9, Color::None, color);
}

void buildHud(Scene& scene, const MinigameView& v) {
    const int hearts = v.maxHearts < kMaxMinigameHearts ? v.maxHearts : kMaxMinigameHearts;
    for (int i = 0; i < hearts; ++i) buildHeart(scene, kHeartX + i * kHeartPitch, i < v.hearts ? Color::Red : Color::DarkGray);
    scene.bar(kBarX, kBarY, kBarW, kBarH, v.timeLeftPercent, Color::Yellow, Color::DarkGray, Color::Black);
}

}  // namespace

void buildMinigame(Scene& scene, const MinigameView& view, uint32_t nowMs) {
    scene.begin(Color::LightBlue, nowMs);
    if (view.detail >= 2) buildBackground(scene, view);
    buildGround(scene, view);
    buildShadows(scene, view);
    buildObstacles(scene, view);
    buildRunner(scene, view);
    buildHud(scene, view);
}

}  // namespace visu
