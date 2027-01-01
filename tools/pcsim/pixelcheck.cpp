// Pixel check of the simulator: renders a state of the game directly through visu/LUXEL (the way src/app.cpp does it, without the
// platform and hardware layers) into a frame buffer and compares it with a screenshot (PPM, written by the simulator).
//
//   pixelcheck <screenshot.ppm> <egg|room> <frames> [<out.ppm>]
//
//   egg    the first screen after the start: egg selection, cat
//   room   after the button M on it: the room with the egg of the cat (screen ROOM)
//   frames number of 50 ms frame steps (visu::tick) after the state was set, as the timer "frame" of the application makes them
//          (the simulator does 20 of them in the first second after the boot)
//
// The state is set up like app.cpp does (gameStart/showState) for day time, no pet time advanced. Exit code 0 = identical, 1 = the pictures
// differ (the number of different pixels and the first one are printed), 2 = usage or file error.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include <LUXEL/Scene.h>

#include "src/core/pet/pet.h"
#include "src/core/ui/machine.h"
#include "src/hal/panel.h"
#include "src/visu/image_id.h"
#include "src/visu/visu.h"

namespace {

constexpr int W = panel::kWidth;
constexpr int H = panel::kHeight;

class FrameOutput final : public luxel::SceneOutput {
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
            for (int i = 0; i < w_; ++i) screen_[(y_ + j) * W + x_ + i] = buf[j * w_ + i];
        }
    }
    const uint16_t* screen() const { return screen_; }

private:
    uint16_t strip_[luxel::kStripPixels];
    uint16_t screen_[W * H] = {};
    int x_ = 0, y_ = 0, w_ = 0, h_ = 0;
};

// Same conversion as the simulator's screenshots (RGB565 with swapped bytes -> 8 bit per channel).
void toRgb(uint16_t swapped, uint8_t* rgb) {
    const uint16_t c = static_cast<uint16_t>((swapped << 8) | (swapped >> 8));
    rgb[0] = static_cast<uint8_t>(((c >> 11) & 31) * 255 / 31);
    rgb[1] = static_cast<uint8_t>(((c >> 5) & 63) * 255 / 63);
    rgb[2] = static_cast<uint8_t>((c & 31) * 255 / 31);
}

bool readPpm(const char* path, std::vector<uint8_t>& rgb) {
    FILE* f = std::fopen(path, "rb");
    if (f == nullptr) return false;
    int w = 0, h = 0, maxv = 0;
    const bool ok = std::fscanf(f, "P6 %d %d %d", &w, &h, &maxv) == 3 && w == W && h == H && maxv == 255 && std::fgetc(f) != EOF;
    if (ok) {
        rgb.resize(static_cast<size_t>(W) * H * 3);
        if (std::fread(rgb.data(), 1, rgb.size(), f) != rgb.size()) rgb.clear();
    }
    std::fclose(f);
    return ok && !rgb.empty();
}

visu::Species toVisu(pet::Species s) {
    switch (s) {
        case pet::Species::Cat: return visu::Species::Cat;
        case pet::Species::Dog: return visu::Species::Dog;
        case pet::Species::Owl: return visu::Species::Owl;
    }
    return visu::Species::Cat;
}

uint32_t seedOf(pet::Species s) {
    switch (s) {
        case pet::Species::Cat: return 1234;
        case pet::Species::Dog: return 4321;
        case pet::Species::Owl: return 2468;
    }
    return 1234;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: pixelcheck <screenshot.ppm> <egg|room> <frames> [<out.ppm>]\n");
        return 2;
    }
    const std::string state = argv[2];
    const int frames = std::atoi(argv[3]);
    if (state != "egg" && state != "room") {
        std::fprintf(stderr, "pixelcheck: state must be egg or room\n");
        return 2;
    }
    std::vector<uint8_t> shot;
    if (!readPpm(argv[1], shot)) {
        std::fprintf(stderr, "pixelcheck: cannot read %s as a 280x240 PPM (P6)\n", argv[1]);
        return 2;
    }

    static FrameOutput out;
    pet::Pet pet;
    ui::Machine machine(pet);
    if (state == "room") machine.handle(ui::Event::M);

    // gameStart() of src/app.cpp
    visu::init(out);
    visu::setLamp(true);
    visu::setPoo(0, 0);
    visu::setFacing(visu::Facing::Right);
    visu::setSky(visu::Sky::Day, 0);

    // showState() of src/app.cpp
    if (machine.screen() == ui::Screen::EggSelect) {
        const pet::Species egg = machine.selectedEgg();
        visu::setPet(toVisu(egg), seedOf(egg));
        visu::showEgg(toVisu(egg), visu::EggPhase::Select);
        visu::showText(machine.screenName());
    } else {
        const pet::Species species = pet.species();
        const visu::ImageId id = pet::imageId(pet);
        visu::setPet(toVisu(species), seedOf(species));
        visu::setFacing(visu::Facing::Right);
        visu::showPetImage(id);
        visu::showText(visu::imageName(id));
    }
    visu::tick(0);  // first drawing (the application's first frame step draws the whole screen)
    for (int i = 0; i < frames; ++i) visu::tick(50);

    // compare
    long diff = 0;
    int firstX = -1, firstY = -1;
    std::vector<uint8_t> mine(static_cast<size_t>(W) * H * 3);
    for (int i = 0; i < W * H; ++i) {
        toRgb(out.screen()[i], &mine[static_cast<size_t>(i) * 3]);
        if (std::memcmp(&mine[static_cast<size_t>(i) * 3], &shot[static_cast<size_t>(i) * 3], 3) != 0) {
            if (diff == 0) {
                firstX = i % W;
                firstY = i / W;
            }
            ++diff;
        }
    }
    if (argc > 4) {
        FILE* f = std::fopen(argv[4], "wb");
        if (f != nullptr) {
            std::fprintf(f, "P6\n%d %d\n255\n", W, H);
            std::fwrite(mine.data(), 1, mine.size(), f);
            std::fclose(f);
        }
    }
    if (diff == 0) {
        std::printf("pixelcheck: IDENTICAL (%s, %d frames, %d x %d pixels)\n", state.c_str(), frames, W, H);
        return 0;
    }
    std::printf("pixelcheck: DIFFERENT (%s, %d frames): %ld of %d pixels differ, first at (%d, %d)\n", state.c_str(), frames, diff, W * H, firstX,
                firstY);
    return 1;
}
