// Display HAL: ST7789 (240x280 panel, used rotated as 280x240 landscape, APP_DISPLAY_ROTATION)
// on the VSPI bus through the ESP-IDF esp_lcd driver, with DMA.
//
// Display is the luxel::SceneOutput of the firmware: the renderer asks for a buffer, fills it
// with one strip of byte-swapped RGB565 pixels, sets the window and sends it. The pixels
// go to the panel as they are (no second byte swap). Two DMA buffers alternate, so the next
// strip can be rendered while the previous one is on the wire.
//
// Contract of the output calls (see LUXEL/Scene.h): every acquire() is followed by exactly
// one send() before the next acquire(); window() comes between them. Everything is
// called from one task (the Arduino loop task); only the DMA-done callback runs in an ISR.
#pragma once

#include <cstddef>
#include <cstdint>

#include <LUXEL/Scene.h>

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>

namespace display {

class Display final : public luxel::SceneOutput {
public:
    // Brings up SPI bus, panel and DMA buffers, clears the screen to black and switches the
    // backlight on. Returns false (after logging the reason) if a step fails; the display
    // is then unusable and acquire() returns nullptr. Calling it again after success
    // does nothing.
    bool init();

    bool ready() const { return ready_; }

    // Backlight on/off (plain GPIO, no dimming yet).
    void setBacklight(bool on);

    // Display off for the light sleep of the device: backlight off, display off (DISPOFF) and the panel in its
    // sleep mode (SLPIN); the panel RAM keeps the picture. Wait for the last picture to be sent first (the
    // frame timer stopped). While asleep acquire() returns nullptr, so nothing is sent (the renderer then
    // draws the whole screen at the next draw). Does nothing if the display is not ready or already asleep.
    void sleep();

    // Back from sleep(): leaves the sleep mode (SLPOUT, with the waiting time the controller needs: 120 ms
    // after SLPIN and 120 ms before the next command), display on, backlight on. The caller redraws the
    // whole screen (visu::invalidate()). Does nothing if not asleep.
    void wake();

    bool asleep() const { return asleep_; }

    // luxel::SceneOutput
    uint16_t* acquire() override;
    void window(int x, int y, int w, int h) override;
    void send(uint16_t* buffer, int pixels) override;

private:
    static bool onColorTransDone(esp_lcd_panel_io_handle_t io, esp_lcd_panel_io_event_data_t* data,
                                 void* ctx);
    void release();                  // frees everything that init() created so far
    void giveBackLast();             // undo of acquire() when its send() fails
    bool clearScreen();              // sends black strips over the whole panel

    bool ready_ = false;
    bool busInitialized_ = false;
    bool asleep_ = false;               // sleep() was called and wake() not yet
    int64_t sleptAtUs_ = 0;             // esp_timer time of sleep()
    esp_lcd_panel_io_handle_t io_ = nullptr;
    esp_lcd_panel_handle_t panel_ = nullptr;
    SemaphoreHandle_t free_ = nullptr;  // counting: number of DMA buffers not in flight (0..2)
    uint16_t* buffers_[2] = {nullptr, nullptr};
    int next_ = 0;                      // index of the buffer the next acquire() returns
    int win_x_ = 0, win_y_ = 0, win_w_ = 0, win_h_ = 0;
};

}  // namespace display
