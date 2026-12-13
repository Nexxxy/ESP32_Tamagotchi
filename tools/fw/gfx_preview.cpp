// PC preview of the graphics engine: renders a demo scene (src/ui/demo) through a memory
// sink into an image file. Standard library only (BMP 24 bit, PNG uncompressed).
//
//   bz run //tools/fw:gfx_preview '--' <scene> <out.(bmp|png)> [--time <ms>] [--step <n>] [--scale <n>] [--corners] [--no-mask]
//
//   <scene>      name of a demo scene (an unknown name lists the available ones, exit 2)
//   <out>        output file; the extension (.bmp or .png) selects the format. A relative path
//                is resolved against BUILD_WORKING_DIRECTORY (set by "bazel run").
//   --time <ms>  moment shown, in milliseconds after the scene start (animation phases)
//   --step <n>   demo step of the scene (status values, gallery page), default 0
//   --scale <n>  integer pixel enlargement (default 1)
//   --corners    overlay the rounded display corners (radius 26 px) as a thin magenta line
//   --no-mask    do not hide the pixels outside the rounded corners. By default they are drawn in
//                dark gray (0x202020, the bezel) because the device does not show them
//                (gfx::isVisible).
//
// Exit codes: 0 ok, 1 output file error, 2 usage error or unknown scene.

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "src/gfx/gfx.h"
#include "src/ui/demo.h"
#include "tools/fw/mem_sink.h"

namespace {

uint64_t zeroClock() { return 0; }

// Gray level of the pixels outside the rounded display corners (not visible on the device).
// Very dark gray rather than black, so the corner shape stays visible on black backgrounds.
constexpr uint8_t kBezel = 0x20;

void usage(FILE* out) {
    std::fprintf(out,
                 "usage: gfx_preview <scene> <out.bmp|out.png> [--time <ms>] [--step <n>] [--scale <n>] [--corners] [--no-mask]\n"
                 "  <scene>      demo scene name (list printed for an unknown name)\n"
                 "  <out>        image file; extension .bmp (24 bit) or .png (uncompressed)\n"
                 "               relative paths resolve against BUILD_WORKING_DIRECTORY\n"
                 "  --time <ms>  moment shown after the scene start (animation phase), default 0\n"
                 "  --step <n>   demo step of the scene (status values, gallery page), default 0\n"
                 "  --scale <n>  enlarge every pixel n times (1..16), default 1\n"
                 "  --corners    overlay the rounded display corners (radius %d px) as a magenta line\n"
                 "  --no-mask    do not hide the pixels outside the rounded corners (by default they\n"
                 "               are drawn in the bezel color 0x%02X%02X%02X, as on the real panel)\n"
                 "scenes:",
                 gfx::kCornerRadius, kBezel, kBezel, kBezel);
    for (size_t i = 0; i < ui::sceneCount(); ++i) std::fprintf(out, " %s", ui::sceneName(i));
    std::fprintf(out, "\n");
}

struct Image {
    int w = 0, h = 0;
    std::vector<uint8_t> rgb;  // w * h * 3, top row first
    void set(int x, int y, uint8_t r, uint8_t g, uint8_t b) {
        uint8_t* p = &rgb[(static_cast<size_t>(y) * w + x) * 3];
        p[0] = r;
        p[1] = g;
        p[2] = b;
    }
};

// Corner marks on the (already scaled) image: pixels within half an output pixel of the
// circle of radius kCornerRadius around the corner arc centers.
void drawCorners(Image& img, int scale) {
    const double R = gfx::kCornerRadius;
    const double W = gfx::kScreenW, H = gfx::kScreenH;
    const double tol = 0.5 / scale;
    for (int oy = 0; oy < img.h; ++oy)
        for (int ox = 0; ox < img.w; ++ox) {
            const double sx = (ox + 0.5) / scale, sy = (oy + 0.5) / scale;
            const bool left = sx < R, right = sx > W - R, top = sy < R, bottom = sy > H - R;
            if (!((left || right) && (top || bottom))) continue;
            const double cx = left ? R : W - R, cy = top ? R : H - R;
            const double d = std::sqrt((sx - cx) * (sx - cx) + (sy - cy) * (sy - cy));
            if (std::fabs(d - R) <= tol) img.set(ox, oy, 255, 0, 255);
        }
}

void put32le(std::string& s, uint32_t v) {
    for (int i = 0; i < 4; ++i) s.push_back(static_cast<char>((v >> (8 * i)) & 0xFF));
}
void put16le(std::string& s, uint16_t v) {
    s.push_back(static_cast<char>(v & 0xFF));
    s.push_back(static_cast<char>(v >> 8));
}
void put32be(std::string& s, uint32_t v) {
    for (int i = 3; i >= 0; --i) s.push_back(static_cast<char>((v >> (8 * i)) & 0xFF));
}

std::string encodeBmp(const Image& img) {
    const uint32_t rowBytes = (static_cast<uint32_t>(img.w) * 3 + 3) & ~3u;
    const uint32_t dataSize = rowBytes * img.h;
    std::string s;
    s += "BM";
    put32le(s, 14 + 40 + dataSize);
    put32le(s, 0);
    put32le(s, 14 + 40);
    put32le(s, 40);                       // BITMAPINFOHEADER
    put32le(s, static_cast<uint32_t>(img.w));
    put32le(s, static_cast<uint32_t>(img.h));  // positive: bottom-up rows
    put16le(s, 1);
    put16le(s, 24);
    put32le(s, 0);                        // BI_RGB
    put32le(s, dataSize);
    put32le(s, 2835);                     // 72 dpi
    put32le(s, 2835);
    put32le(s, 0);
    put32le(s, 0);
    for (int y = img.h - 1; y >= 0; --y) {
        for (int x = 0; x < img.w; ++x) {
            const uint8_t* p = &img.rgb[(static_cast<size_t>(y) * img.w + x) * 3];
            s.push_back(static_cast<char>(p[2]));  // BGR
            s.push_back(static_cast<char>(p[1]));
            s.push_back(static_cast<char>(p[0]));
        }
        for (uint32_t pad = img.w * 3; pad < rowBytes; ++pad) s.push_back(0);
    }
    return s;
}

uint32_t crc32(const uint8_t* data, size_t n, uint32_t crc = 0) {
    static uint32_t table[256];
    static bool init = false;
    if (!init) {
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            table[i] = c;
        }
        init = true;
    }
    crc = ~crc;
    for (size_t i = 0; i < n; ++i) crc = table[(crc ^ data[i]) & 0xFF] ^ (crc >> 8);
    return ~crc;
}

uint32_t adler32(const std::string& data) {
    uint32_t a = 1, b = 0;
    for (unsigned char c : data) {
        a = (a + c) % 65521;
        b = (b + a) % 65521;
    }
    return (b << 16) | a;
}

void pngChunk(std::string& out, const char* type, const std::string& data) {
    put32be(out, static_cast<uint32_t>(data.size()));
    std::string body(type, 4);
    body += data;
    out += body;
    put32be(out, crc32(reinterpret_cast<const uint8_t*>(body.data()), body.size()));
}

// PNG, 8 bit RGB, no filtering, zlib stream of stored (uncompressed) deflate blocks.
std::string encodePng(const Image& img) {
    std::string raw;  // filter byte 0 + RGB per scanline
    raw.reserve(static_cast<size_t>(img.h) * (img.w * 3 + 1));
    for (int y = 0; y < img.h; ++y) {
        raw.push_back(0);
        raw.append(reinterpret_cast<const char*>(&img.rgb[static_cast<size_t>(y) * img.w * 3]),
                   static_cast<size_t>(img.w) * 3);
    }
    std::string z;
    z.push_back(0x78);  // zlib header: deflate, 32 KB window, no preset dictionary
    z.push_back(0x01);  // (0x7801 is a multiple of 31)
    size_t pos = 0;
    do {
        const size_t n = std::min<size_t>(65535, raw.size() - pos);
        const bool last = pos + n >= raw.size();
        z.push_back(last ? 1 : 0);  // BFINAL, BTYPE = 00 (stored)
        put16le(z, static_cast<uint16_t>(n));
        put16le(z, static_cast<uint16_t>(~n));
        z.append(raw, pos, n);
        pos += n;
    } while (pos < raw.size());
    put32be(z, adler32(raw));

    std::string out("\x89PNG\r\n\x1a\n", 8);
    std::string ihdr;
    put32be(ihdr, static_cast<uint32_t>(img.w));
    put32be(ihdr, static_cast<uint32_t>(img.h));
    ihdr.push_back(8);  // bit depth
    ihdr.push_back(2);  // color type: RGB
    ihdr.push_back(0);  // compression
    ihdr.push_back(0);  // filter
    ihdr.push_back(0);  // interlace
    pngChunk(out, "IHDR", ihdr);
    pngChunk(out, "IDAT", z);
    pngChunk(out, "IEND", "");
    return out;
}

bool isAbsolute(const std::string& p) {
    return !p.empty() && (p[0] == '/' || p[0] == '\\' || (p.size() > 1 && p[1] == ':'));
}

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

bool endsWith(const std::string& s, const char* suffix) {
    const size_t n = std::strlen(suffix);
    return s.size() >= n && s.compare(s.size() - n, n, suffix) == 0;
}

}  // namespace

int main(int argc, char** argv) {
    std::string scene, out;
    long timeMs = 0;
    uint32_t step = 0;
    int scale = 1;
    bool corners = false;
    bool mask = true;
    int positional = 0;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--help" || a == "-h") {
            usage(stdout);
            return 0;
        } else if (a == "--corners") {
            corners = true;
        } else if (a == "--no-mask") {
            mask = false;
        } else if ((a == "--time" || a == "--scale" || a == "--step") && i + 1 < argc) {
            char* end = nullptr;
            const long v = std::strtol(argv[++i], &end, 10);
            if (!end || *end != '\0' || v < 0) {
                std::fprintf(stderr, "gfx_preview: bad value for %s\n", a.c_str());
                return 2;
            }
            if (a == "--time") timeMs = v;
            else if (a == "--step") step = static_cast<uint32_t>(v);
            else scale = static_cast<int>(v);
        } else if (!a.empty() && a[0] == '-') {
            std::fprintf(stderr, "gfx_preview: unknown option %s\n", a.c_str());
            usage(stderr);
            return 2;
        } else if (positional == 0) {
            scene = a;
            ++positional;
        } else if (positional == 1) {
            out = a;
            ++positional;
        } else {
            usage(stderr);
            return 2;
        }
    }
    if (positional < 2 || scale < 1 || scale > 16) {
        usage(stderr);
        return 2;
    }
    const std::string ext = lower(out);
    const bool png = endsWith(ext, ".png");
    if (!png && !endsWith(ext, ".bmp")) {
        std::fprintf(stderr, "gfx_preview: output file must end in .bmp or .png\n");
        return 2;
    }

    static fw::MemorySink sink;
    static gfx::Engine engine(sink, &zeroClock);
    if (!ui::buildScene(scene.c_str(), engine, step)) {
        std::fprintf(stderr, "gfx_preview: unknown scene '%s'. Available scenes:\n", scene.c_str());
        for (size_t i = 0; i < ui::sceneCount(); ++i) std::fprintf(stderr, "  %s\n", ui::sceneName(i));
        return 2;
    }
    sink.reset();
    engine.renderFull(static_cast<uint64_t>(timeMs) * 1000u);
    if (!sink.coveredExactlyOnce() || sink.errors() != 0) {
        std::fprintf(stderr, "gfx_preview: internal error: incomplete render\n");
        return 1;
    }

    Image img;
    img.w = gfx::kScreenW * scale;
    img.h = gfx::kScreenH * scale;
    img.rgb.resize(static_cast<size_t>(img.w) * img.h * 3);
    for (int y = 0; y < gfx::kScreenH; ++y)
        for (int x = 0; x < gfx::kScreenW; ++x) {
            uint8_t r, g, b;
            sink.rgb(x, y, r, g, b);
            if (mask && !gfx::isVisible(x, y)) r = g = b = kBezel;
            for (int dy = 0; dy < scale; ++dy)
                for (int dx = 0; dx < scale; ++dx) img.set(x * scale + dx, y * scale + dy, r, g, b);
        }
    if (corners) drawCorners(img, scale);

    std::string path = out;
    if (!isAbsolute(path)) {
        const char* base = std::getenv("BUILD_WORKING_DIRECTORY");
        if (base && *base) path = std::string(base) + "/" + path;
    }
    const std::string bytes = png ? encodePng(img) : encodeBmp(img);
    std::ofstream f(path, std::ios::binary);
    if (!f || !f.write(bytes.data(), static_cast<std::streamsize>(bytes.size()))) {
        std::fprintf(stderr, "gfx_preview: cannot write %s\n", path.c_str());
        return 1;
    }
    f.close();
    std::printf("wrote %s (%dx%d, scene %s, step=%lu, t=%ld ms)\n", path.c_str(), img.w, img.h,
                scene.c_str(), static_cast<unsigned long>(step), timeMs);
    return 0;
}
