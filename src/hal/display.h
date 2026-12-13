// Display HAL: ST7789 (240x280 panel, used rotated as 280x240 landscape, APP_DISPLAY_ROTATION)
// on the VSPI bus through the ESP-IDF esp_lcd driver, with DMA.
//
// Display is the gfx::PixelSink of the firmware: the renderer asks for a buffer, fills it
// with one strip of byte-swapped RGB565 pixels, sets the window and pushes it. The pixels
// go to the panel as they are (no second byte swap). Two DMA buffers alternate, so the next
// strip can be rendered while the previous one is on the wire.
//
// Contract of the sink calls (see gfx/sink.h): every acquireBuffer() is followed by exactly
// one push() before the next acquireBuffer(); setWindow() comes between them. Everything is
// called from one task (the Arduino loop task); only the DMA-done callback runs in an ISR.
#pragma once

#include <cstddef>
#include <cstdint>

#include "src/gfx/sink.h"

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>

namespace display {

class Display final : public gfx::PixelSink {
public:
    // Brings up SPI bus, panel and DMA buffers, clears the screen to black and switches the
    // backlight on. Returns false (after logging the reason) if a step fails; the display
    // is then unusable and acquireBuffer() returns nullptr. Calling it again after success
    // does nothing.
    bool init();

    bool ready() const { return ready_; }

    // Backlight on/off (plain GPIO, no dimming yet).
    void setBacklight(bool on);

    // gfx::PixelSink
    void setWindow(int x, int y, int w, int h) override;
    uint16_t* acquireBuffer() override;
    void push(const uint16_t* buffer, size_t count) override;

private:
    static bool onColorTransDone(esp_lcd_panel_io_handle_t io, esp_lcd_panel_io_event_data_t* data,
                                 void* ctx);
    void release();                  // frees everything that init() created so far
    void giveBackLast();             // undo of acquireBuffer() when its push() fails

    bool ready_ = false;
    bool busInitialized_ = false;
    esp_lcd_panel_io_handle_t io_ = nullptr;
    esp_lcd_panel_handle_t panel_ = nullptr;
    SemaphoreHandle_t free_ = nullptr;  // counting: number of DMA buffers not in flight (0..2)
    uint16_t* buffers_[2] = {nullptr, nullptr};
    int next_ = 0;                      // index of the buffer the next acquireBuffer() returns
    int win_x_ = 0, win_y_ = 0, win_w_ = 0, win_h_ = 0;
};

// Test image for checking colors and offsets, sent strip by strip through the sink (no
// engine): see display.cpp for the exact layout. Returns false if the sink has no buffer.
bool drawTestPattern(gfx::PixelSink& sink);

}  // namespace display
