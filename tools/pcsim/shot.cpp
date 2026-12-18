#include "tools/pcsim/shot.h"

#include <cstdint>
#include <cstdio>
#include <vector>

#include "src/hal/pc/display_pc.h"
#include "src/platform/pchost.h"

namespace pcsim {

namespace {

bool endsWithNoCase(const std::string& s, const char* suffix) {
    const std::string suf(suffix);
    if (s.size() < suf.size()) return false;
    for (size_t i = 0; i < suf.size(); ++i) {
        char a = s[s.size() - suf.size() + i];
        char b = suf[i];
        if (a >= 'A' && a <= 'Z') a = static_cast<char>(a - 'A' + 'a');
        if (a != b) return false;
    }
    return true;
}

void put32(std::vector<uint8_t>& v, uint32_t x) {
    for (int i = 0; i < 4; ++i) v.push_back(static_cast<uint8_t>(x >> (8 * i)));
}

}  // namespace

bool saveScreenshot(const std::string& path) {
    const display::pc::State& st = display::pc::state();
    constexpr int W = display::pc::kWidth;
    constexpr int H = display::pc::kHeight;
    std::vector<uint8_t> out;
    if (endsWithNoCase(path, ".bmp")) {
        const uint32_t rowBytes = (W * 3 + 3) & ~3u;
        const uint32_t dataBytes = rowBytes * H;
        out.reserve(54 + dataBytes);
        out.push_back('B');
        out.push_back('M');
        put32(out, 54 + dataBytes);
        put32(out, 0);
        put32(out, 54);
        put32(out, 40);
        put32(out, W);
        put32(out, H);  // positive: rows bottom-up
        out.push_back(1);
        out.push_back(0);
        out.push_back(24);
        out.push_back(0);
        put32(out, 0);
        put32(out, dataBytes);
        put32(out, 2835);
        put32(out, 2835);
        put32(out, 0);
        put32(out, 0);
        for (int y = H - 1; y >= 0; --y) {
            uint32_t written = 0;
            for (int x = 0; x < W; ++x) {
                const uint32_t rgb = display::pc::rgb888(st.pixels[y * W + x]);
                out.push_back(static_cast<uint8_t>(rgb));
                out.push_back(static_cast<uint8_t>(rgb >> 8));
                out.push_back(static_cast<uint8_t>(rgb >> 16));
                written += 3;
            }
            for (; written < rowBytes; ++written) out.push_back(0);
        }
    } else {
        const char head[] = "P6\n280 240\n255\n";
        out.assign(head, head + sizeof(head) - 1);
        for (int i = 0; i < W * H; ++i) {
            const uint32_t rgb = display::pc::rgb888(st.pixels[i]);
            out.push_back(static_cast<uint8_t>(rgb >> 16));
            out.push_back(static_cast<uint8_t>(rgb >> 8));
            out.push_back(static_cast<uint8_t>(rgb));
        }
    }

    const size_t cut = path.find_last_of("/\\");
    if (cut != std::string::npos && cut > 0) pchost::makeDirs(path.substr(0, cut));
    FILE* f = std::fopen(path.c_str(), "wb");
    if (f == nullptr) {
        std::fprintf(stderr, "tamasim: cannot write %s\n", path.c_str());
        return false;
    }
    const bool ok = std::fwrite(out.data(), 1, out.size(), f) == out.size();
    return std::fclose(f) == 0 && ok;
}

}  // namespace pcsim
