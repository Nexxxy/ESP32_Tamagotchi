// Output interface of the renderer: receives finished RGB565 strips.
//
// The engine calls, per strip: acquireBuffer() (may block until a buffer is free), fills it,
// setWindow() and push(). Pixels are RGB565 already byte-swapped for SPI (the high byte is
// the first byte in memory, i.e. on a little-endian CPU the uint16_t holds the swapped
// value). The buffers belong to the sink: on the ESP they must be DMA-capable memory, a
// buffer is free again once the sink has sent it.
#pragma once

#include <cstddef>
#include <cstdint>

namespace gfx {

class PixelSink {
public:
    // Target window of the next push(): pixels follow row by row, w * h of them.
    virtual void setWindow(int x, int y, int w, int h) = 0;

    // A free output buffer with room for at least kStripPixels (screen.h) pixels.
    virtual uint16_t* acquireBuffer() = 0;

    // Send count pixels of a buffer from acquireBuffer() to the current window. The buffer
    // must not be touched by the engine afterwards.
    virtual void push(const uint16_t* buffer, size_t count) = 0;

protected:
    ~PixelSink() = default;  // not deleted through this interface
};

}  // namespace gfx
