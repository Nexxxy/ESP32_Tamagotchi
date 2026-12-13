// PC-side PixelSink: collects pushed strips into a full-screen image in memory (shared by
// the tests and the preview).
#pragma once

#include <cstdint>
#include <vector>

#include "src/gfx/gfx.h"

namespace fw {

// Marker for a pixel whose value is not one of the 16 base colors (or was never written).
constexpr gfx::Color kUnknownColor = static_cast<gfx::Color>(0xFE);

class MemorySink : public gfx::PixelSink {
public:
    MemorySink()
        : frame_(static_cast<size_t>(gfx::kScreenW) * gfx::kScreenH, 0),
          writes_(frame_.size(), 0) {}

    // Forget all pixels and statistics (before a new render).
    void reset() {
        frame_.assign(frame_.size(), 0);
        writes_.assign(writes_.size(), 0);
        windows_.clear();
        pushes_ = 0;
        errors_ = 0;
    }

    // Forget the push log (windows, push count, errors) but keep the image and the write
    // counts: to look at what a later partial redraw sends.
    void clearLog() {
        windows_.clear();
        pushes_ = 0;
        errors_ = 0;
    }

    // PixelSink
    void setWindow(int x, int y, int w, int h) override {
        wx_ = x;
        wy_ = y;
        ww_ = w;
        wh_ = h;
    }

    uint16_t* acquireBuffer() override {
        cur_ ^= 1;
        return buf_[cur_];
    }

    void push(const uint16_t* buffer, size_t count) override {
        ++pushes_;
        windows_.push_back({wx_, wy_, ww_, wh_});
        if (count != static_cast<size_t>(ww_) * wh_ || wx_ < 0 || wy_ < 0 ||
            wx_ + ww_ > gfx::kScreenW || wy_ + wh_ > gfx::kScreenH) {
            ++errors_;
            return;
        }
        for (int r = 0; r < wh_; ++r)
            for (int c = 0; c < ww_; ++c) {
                const size_t dst = static_cast<size_t>(wy_ + r) * gfx::kScreenW + wx_ + c;
                frame_[dst] = buffer[static_cast<size_t>(r) * ww_ + c];
                if (writes_[dst] < 255) ++writes_[dst];
            }
    }

    // Raw (byte-swapped) RGB565 value as pushed.
    uint16_t raw(int x, int y) const { return frame_[idx(x, y)]; }

    // Base color at a pixel, or kUnknownColor.
    gfx::Color colorAt(int x, int y) const {
        const uint16_t v = raw(x, y);
        for (int i = 0; i < 16; ++i)
            if (gfx::paletteSwapped(static_cast<uint8_t>(i)) == v) return static_cast<gfx::Color>(i);
        return kUnknownColor;
    }

    // RGB888 of a pixel (undoes the byte swap, expands 5/6/5 bits), for image files.
    void rgb(int x, int y, uint8_t& r, uint8_t& g, uint8_t& b) const {
        const uint16_t v = raw(x, y);
        const uint16_t p = static_cast<uint16_t>((v >> 8) | (v << 8));
        const int r5 = (p >> 11) & 31, g6 = (p >> 5) & 63, b5 = p & 31;
        r = static_cast<uint8_t>((r5 << 3) | (r5 >> 2));
        g = static_cast<uint8_t>((g6 << 2) | (g6 >> 4));
        b = static_cast<uint8_t>((b5 << 3) | (b5 >> 2));
    }

    // How often a pixel was written (a full render writes each pixel exactly once).
    int writes(int x, int y) const { return writes_[idx(x, y)]; }
    bool coveredExactlyOnce() const {
        for (uint8_t w : writes_)
            if (w != 1) return false;
        return true;
    }

    struct Window {
        int x, y, w, h;
    };
    const std::vector<Window>& windows() const { return windows_; }
    int pushes() const { return pushes_; }
    int errors() const { return errors_; }  // pushes with a wrong count or window

private:
    static size_t idx(int x, int y) {
        return static_cast<size_t>(y) * gfx::kScreenW + static_cast<size_t>(x);
    }

    std::vector<uint16_t> frame_;
    std::vector<uint8_t> writes_;
    std::vector<Window> windows_;
    uint16_t buf_[2][gfx::kStripPixels];
    int cur_ = 0;
    int wx_ = 0, wy_ = 0, ww_ = 0, wh_ = 0;
    int pushes_ = 0;
    int errors_ = 0;
};

}  // namespace fw
