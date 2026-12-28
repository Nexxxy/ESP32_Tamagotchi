// PC preview: renders scenes through the same output interface as on the device into
// PPM image files (P6). Usage: preview_scene [output folder]
#include <stdint.h>
#include <stdio.h>

#include <LUXEL/Actors.h>
#include <LUXEL/Scene.h>

namespace {

// Collects the strips in a screen buffer.
class FileOutput final : public luxel::SceneOutput {
public:
    uint16_t* acquire() override { return strip_; }
    void window(int x, int y, int w, int h) override {
        x_ = x;
        y_ = y;
        w_ = w;
        h_ = h;
    }
    void send(uint16_t* buf, int) override {
        for (int j = 0; j < h_; ++j) {
            for (int i = 0; i < w_; ++i) screen_[(y_ + j) * 280 + x_ + i] = buf[j * w_ + i];
        }
    }

    bool save(const char* dir, const char* name) const {
        char path[512];
        snprintf(path, sizeof(path), "%s/%s.ppm", dir, name);
        FILE* f = fopen(path, "wb");
        if (f == nullptr) return false;
        fprintf(f, "P6\n280 240\n255\n");
        for (int i = 0; i < 280 * 240; ++i) {
            const uint16_t c = static_cast<uint16_t>((screen_[i] << 8) | (screen_[i] >> 8));
            const uint8_t rgb[3] = {static_cast<uint8_t>(((c >> 11) & 31) * 255 / 31), static_cast<uint8_t>(((c >> 5) & 63) * 255 / 63),
                                    static_cast<uint8_t>((c & 31) * 255 / 31)};
            fwrite(rgb, 1, 3, f);
        }
        return fclose(f) == 0;
    }

private:
    uint16_t strip_[luxel::kStripPixels];
    uint16_t screen_[280 * 240] = {};
    int x_ = 0, y_ = 0, w_ = 0, h_ = 0;
};

luxel::Scene gScene;
FileOutput gOut;
luxel::Creature gPet[6];
luxel::PetCanvas gCanvas[6];

void room() {
    using luxel::Color;
    using luxel::ImageId;
    gPet[0].generate(luxel::SpeciesId::Cat, 5);
    gPet[0].setState(luxel::PetState::Sleeping);
    gScene.begin(Color::Black, 0);
    gScene.image(ImageId::RoomBackground, 0, 0);
    gScene.image(ImageId::WindowMoon, 24, 72);
    gScene.image(ImageId::Star, 40, 84);
    gScene.image(ImageId::LampOn, 124, 0);
    gScene.petInBox(gPet[0], gCanvas[0], 150, 110, 112, 96);
    gScene.image(ImageId::Poop, 8, 192);
    gScene.image(ImageId::Poop, 56, 192);
}

void status() {
    using luxel::Color;
    gPet[0].generate(luxel::SpeciesId::Dog, 7);
    gPet[0].setState(luxel::PetState::Normal);  // the state is kept across generate()
    gScene.begin(Color::DarkBlue, 0);
    gScene.text(104, 14, "Status", 2, Color::White);
    gScene.petInBox(gPet[0], gCanvas[0], 24, 72, 96, 96);
    const char* names[5] = {"Hunger", "Durst", "Energie", "Laune", "Hygiene"};
    const Color colors[5] = {Color::Orange, Color::Blue, Color::Green, Color::Pink, Color::Purple};
    for (int i = 0; i < 5; ++i) {
        const int y = 44 + i * 36;
        gScene.text(160, y, names[i], 1, Color::White);
        gScene.bar(160, y + 10, 82, 20, 20 + i * 19, colors[i], Color::DarkGray, Color::LightGray, 25, -1, true);
    }
}

// The stage of the obstacle run; what the catalog does not have shows as a labelled box.
void obstacleRun() {
    static luxel::ActorSet actors;
    gScene.begin(luxel::Color::Black, 0);
    actors.begin("Meadow", 0, 192);
    actors.set(1, "Crate", "Idle", 0, 0, luxel::SceneRect{210, 164, 24, 28});
    actors.set(2, "Bird", "Fly", 0, 0, luxel::SceneRect{150, 126, 36, 24});
    actors.set(3, "Stone", "Fall", 102, 0, luxel::SceneRect{112, 80, 22, 22});
    actors.set(0, "Runner", "Run", 0, 0, luxel::SceneRect{56, 144, 28, 48});
    actors.update(0);
    actors.build(gScene);
    luxel::buildHud(gScene, 1, 2, 60);
}

// Six creatures in a 3 x 2 grid, each with a label.
void grid(luxel::Color bg, const char* const* labels) {
    gScene.begin(bg, 0);
    for (int i = 0; i < 6; ++i) {
        const int x = 4 + (i % 3) * 92, y = 8 + (i / 3) * 116;
        gScene.pet(gPet[i], gCanvas[i], x, y + 14, 3);
        gScene.text(x + 4, y, labels[i], 1, luxel::Color::Black);
    }
}

}  // namespace

int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : ".";
    bool ok = true;
    auto shot = [&](const char* name) {
        gScene.invalidate();
        gScene.draw(gOut);
        ok = gOut.save(dir, name) && ok;
    };
    luxel::buildTestScreen(gScene, 0);
    shot("test");
    for (int p = 0; p < luxel::galleryPageCount(); ++p) {
        char name[24];
        snprintf(name, sizeof(name), "gallery%d", p + 1);
        luxel::buildGallery(gScene, p, 0);
        shot(name);
    }
    room();
    shot("room");
    status();
    shot("status");
    obstacleRun();
    shot("actors_stage");
    gScene.begin(luxel::Color::Black, 0);
    luxel::buildSplash(gScene, "ObstacleRun");
    shot("actors_splash");
    for (int p = 0; p < luxel::actorGalleryPageCount(); ++p) {
        char name[24];
        snprintf(name, sizeof(name), "actors%d", p + 1);
        luxel::buildActorGallery(gScene, p, 500);
        shot(name);
    }
    gScene.begin(luxel::Color::Black, 0);
    luxel::buildResult(gScene, 2, 3000);
    shot("actors_result");

    // Life stages per species.
    static const char* const kStages[6] = {"Ei", "Baby", "Kind", "Teen", "Erwachsen", "Alt"};
    for (int s = 0; s < static_cast<int>(luxel::SpeciesId::Count); ++s) {
        for (int i = 0; i < 6; ++i) {
            gPet[i].generate(static_cast<luxel::SpeciesId>(s), 11);
            gPet[i].setState(luxel::PetState::Normal);
            gPet[i].setStage(static_cast<luxel::LifeStage>(i));
        }
        grid(luxel::Color::LightBlue, kStages);
        char name[24];
        snprintf(name, sizeof(name), "stages%d", s);
        shot(name);
    }

    // States, six per image, each in its second phase.
    static const char* const kStates[] = {"Normal", "Lying", "Sick", "Tired",   "Bored",    "Hungry",   "Sleeping", "Falling",   "Waking", "Eating",
                                          "Shake",  "Happy", "Pill", "Bathing", "Evolving", "Hatching", "Dead",     "Ascending", "Angel",
                                          "Dirty",  "Ghost"};
    static_assert(sizeof(kStates) / sizeof(kStates[0]) == static_cast<int>(luxel::PetState::Count), "a label per state");
    const int n = static_cast<int>(luxel::PetState::Count);
    for (int s = 0; s < static_cast<int>(luxel::SpeciesId::Count); ++s) {
        for (int base = 1; base < n; base += 6) {
            const char* labels[6];
            for (int i = 0; i < 6; ++i) {
                const int st = base + i < n ? base + i : 0;
                gPet[i] = luxel::Creature();
                gPet[i].generate(static_cast<luxel::SpeciesId>(s), 11);
                const luxel::PetState state = static_cast<luxel::PetState>(st);
                if (state == luxel::PetState::Hatching) gPet[i].setStage(luxel::LifeStage::Egg);
                gPet[i].setState(state);
                gPet[i].update(luxel::stateDef(state).phaseMs);
                labels[i] = kStates[st];
            }
            grid(luxel::Color::LightGray, labels);
            char name[24];
            snprintf(name, sizeof(name), "states%d_%d", s, base / 6);
            shot(name);
        }
    }
    return ok ? 0 : 1;
}
