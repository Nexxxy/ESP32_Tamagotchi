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

namespace display {

// Diagnostics: writes the pin levels of the panel as "bl=1 rst=1 dc=0 cs=1" (backlight, reset, data/command, chip select; 0/1
// as read from the pads) into out (at most size bytes, always terminated). ESP32: gpio_get_level() after the input buffer of
// the pins was enabled (the level of an output pad is only readable then); the backlight pad also reports the level of its
// output register ("bl_out=1"). PC simulator: the state of the simulated backlight and fixed levels for the other pins.
void formatPins(char* out, size_t size);

// Diagnostics: the pad registers of the panel pins BL 15, SCK 18, MOSI 23, CS 5, DC 2, RST 4 (pin order of this list), written as
//   "15:mux=0x2b00 f=2 sel=0x100 oe=1 18:mux=0x1800 f=1 sel=0x100 oe=0 ... drift=18,23"
// mux = IO_MUX register of the pad (GPIO_PIN_MUX_REG), f = its function select (MCU_SEL: 2 = plain GPIO, 1 = the peripheral
// function of the pad), sel = GPIO.func_out_sel_cfg (GPIO matrix output signal, 0x100 = plain GPIO output / IO_MUX route), oe = GPIO.enable bit.
// drift = the pins whose three values differ from the snapshot that init() took after the bring-up ("-" if none, "?" without a snapshot).
// ESP32 only; the PC simulator writes "n/a". The buffer should hold about 260 bytes.
void formatRegs(char* out, size_t size);

// Diagnostics: state of the SPI3 (VSPI) peripheral as "spi3 clk_en=1 rst=0 clock=0x.. user=0x.. pin=0x.. cmd=0x.." (clock gate and reset bit
// in DPORT, then the raw registers SPI_CLOCK_REG, SPI_USER_REG, SPI_PIN_REG, SPI_CMD_REG). ESP32 only; the PC simulator writes "n/a".
void formatSpi(char* out, size_t size);

// Platform neutral interface: the ESP32 implementation (display.cpp) keeps the esp_lcd/FreeRTOS state in a private Impl, the PC
// simulator (src/hal/pc/display_pc.cpp) a frame buffer. Not copyable.
class Display final : public luxel::SceneOutput {
public:
    Display() = default;
    Display(const Display&) = delete;
    Display& operator=(const Display&) = delete;

    // Brings up SPI bus, panel and DMA buffers, clears the screen to black and switches the
    // backlight on. Returns false (after logging the reason) if a step fails; the display
    // is then unusable and acquire() returns nullptr. Calling it again after success
    // does nothing.
    bool init();

    bool ready() const { return ready_; }

    // Backlight on/off (plain GPIO, no dimming yet).
    void setBacklight(bool on);

    // Display off for the light sleep of the device: backlight off, display off (DISPOFF), the panel in its sleep
    // mode (SLPIN) and the chip select pin parked as a plain GPIO output at HIGH (the SPI peripheral would leave
    // it LOW in the light sleep, the panel would stay selected and take noise as commands). Wait for the last
    // picture to be sent first (the frame timer stopped). While asleep acquire() returns nullptr, so nothing is
    // sent. Does nothing if the display is not ready or already asleep.
    void sleep();

    // Back from sleep(): chip select back to the SPI peripheral, hardware reset and the full panel setup of
    // init() (not just SLPOUT: the controller may have been disturbed during a long sleep), screen cleared to
    // black. The backlight stays OFF (the reset cleared the panel RAM, the user would see the picture being built); the caller
    // redraws the whole screen (visu::invalidate()) and turns the backlight on after the first complete frame with
    // backlightOnWhenSent(). Takes about 150 ms. Does nothing if not asleep.
    void wake();

    // Waits until all queued color transfers are done (both DMA buffers free again, at most about 100 ms), then switches the
    // backlight on. For the first picture after wake(). Does nothing if not ready or asleep.
    void backlightOnWhenSent();

    bool asleep() const { return asleep_; }

    // ---- Diagnostics of the dark display (serial command "disp"); all need a display that is ready and awake, else false ----

    // Fills the whole screen with one color through the raw strip path (acquire/window/send, no LUXEL). word is the value of a pixel as
    // it goes to the panel, i.e. byte-swapped RGB565 (white 0xFFFF, black 0x0000, red 0x00F8, green 0xE007, blue 0x1F00).
    bool diagFill(uint16_t word);

    // Hardware reset and full panel setup like wake(), then black screen and backlight on (unlike wake()). The caller redraws the picture.
    bool diagReinit();

    // Backlight pad as a plainly driven output again (direction OUTPUT, routed to the GPIO output register, level HIGH).
    void diagBacklightDrive();

    // SCK and MOSI pads back to the register values they had after init() (IO_MUX function, GPIO matrix selection, output enable), i.e.
    // as the SPI driver set them up. Returns the number of the two pads that had changed meanwhile (0 = nothing was different).
    int diagRestoreSpiPads();

    // luxel::SceneOutput
    uint16_t* acquire() override;
    void window(int x, int y, int w, int h) override;
    void send(uint16_t* buffer, int pixels) override;

private:
    struct Impl;                     // platform state, defined in the platform's .cpp (allocated by init())
    void release();                  // frees everything that init() created so far
    void giveBackLast();             // undo of acquire() when its send() fails
    bool clearScreen();              // sends black strips over the whole panel

    bool ready_ = false;
    bool asleep_ = false;            // sleep() was called and wake() not yet
    Impl* impl_ = nullptr;
};

}  // namespace display
