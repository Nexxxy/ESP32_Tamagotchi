#include "src/hal/display.h"

#include <cstring>

#include <driver/gpio.h>
#include <driver/spi_master.h>
#include <esp_attr.h>
#include <esp_err.h>
#include <esp_heap_caps.h>
#include <esp_lcd_panel_vendor.h>
#include <esp_timer.h>
#include <freertos/task.h>
#include <Log/Log.h>

#include "app_config.h"  // APP_DISPLAY_* (h/app_config.h)
#include "src/hal/panel.h"

static_assert(APP_DISPLAY_WIDTH == panel::kWidth, "display width differs from panel::kWidth");
static_assert(APP_DISPLAY_HEIGHT == panel::kHeight, "display height differs from panel::kHeight");
static_assert(panel::kHeight % luxel::kStripRows == 0, "screen height must be a multiple of the strip");
static_assert(luxel::kStripPixels == panel::kWidth * luxel::kStripRows, "a strip of the library must be full screen width");

namespace display {

namespace {

constexpr spi_host_device_t kSpiHost = SPI3_HOST;  // VSPI
constexpr size_t kStripBytes = static_cast<size_t>(luxel::kStripPixels) * sizeof(uint16_t);
constexpr TickType_t kAcquireTimeoutTicks = pdMS_TO_TICKS(200);  // a strip takes ~2 ms

// ST7789 sleep mode commands. The controller needs time: 5 ms after SLPIN before any command, 120 ms between
// SLPIN and the next SLPOUT, and 120 ms after SLPOUT before the next command (datasheet "Sleep In / Sleep Out").
constexpr int kCmdSleepIn = 0x10;
constexpr int kCmdSleepOut = 0x11;
constexpr uint32_t kAfterSleepInMs = 5;
constexpr int64_t kSleepInToOutMs = 120;
constexpr uint32_t kAfterSleepOutMs = 120;

// Rotation of the image on the panel: maps APP_DISPLAY_ROTATION (degrees counter-clockwise,
// relative to the native portrait orientation) to the esp_lcd calls, which set the MADCTL bits
// MV (swap_xy), MX (mirror_x) and MY (mirror_y) of the ST7789.
//
//   rotation | swap_xy | mirror_x | mirror_y | image top lies on the native ... edge
//   ---------+---------+----------+----------+--------------------------------------
//        0   |   no    |    no    |    no    | top
//       90   |   yes   |    no    |   yes    | left
//      180   |   no    |   yes    |   yes    | bottom
//      270   |   yes   |   yes    |    no    | right
//
// Reasoning: with MV the CASET address (image x) runs along the native vertical axis
// (GRAM rows) and RASET (image y) along the native horizontal axis. Without a mirror bit the
// image is just transposed (image top on the native left edge, image left on the native top
// edge). Turning it into a counter-clockwise rotation (image left must land on the native
// bottom edge) needs the native vertical axis flipped: that is MY. MX flips the native
// horizontal axis and gives the clockwise rotation (270 here). Same bit sets as the standard
// ST7789 rotations 3 (MY|MV) and 1 (MX|MV) of common display libraries.
struct RotationSetup {
    bool swapXy;
    bool mirrorX;
    bool mirrorY;
};

constexpr RotationSetup rotationSetup(int degrees) {
    return degrees == 90    ? RotationSetup{true, false, true}
           : degrees == 180 ? RotationSetup{false, true, true}
           : degrees == 270 ? RotationSetup{true, true, false}
                            : RotationSetup{false, false, false};
}

static_assert(APP_DISPLAY_ROTATION == 0 || APP_DISPLAY_ROTATION == 90 || APP_DISPLAY_ROTATION == 180 ||
                  APP_DISPLAY_ROTATION == 270,
              "APP_DISPLAY_ROTATION must be 0, 90, 180 or 270");

constexpr RotationSetup kRotation = rotationSetup(APP_DISPLAY_ROTATION);

// esp_lcd adds the gap to the window coordinates after the axes were swapped in MADCTL, so
// the gap is given in the address space of the controller: with swap_xy the CASET axis (x)
// runs along the 320 GRAM rows and carries the native row offset; without it RASET (y) does.
// The glass sits centered in the GRAM (20 + 280 + 20 = 320), so the offset is the same for all
// four mirror combinations.
constexpr int kGapX = kRotation.swapXy ? APP_DISPLAY_NATIVE_ROW_OFFSET : 0;
constexpr int kGapY = kRotation.swapXy ? 0 : APP_DISPLAY_NATIVE_ROW_OFFSET;
static_assert(APP_DISPLAY_NATIVE_ROW_OFFSET * 2 + 280 == 320, "the glass must be centered in the GRAM");
static_assert(((APP_DISPLAY_ROTATION % 180) == 0) == (APP_DISPLAY_WIDTH == 240) &&
                  ((APP_DISPLAY_ROTATION % 180) != 0) == (APP_DISPLAY_WIDTH == 280),
              "APP_DISPLAY_WIDTH/HEIGHT must match APP_DISPLAY_ROTATION (swapped for 90/270)");

const char* errName(esp_err_t err) { return esp_err_to_name(err); }

// Logs a failed IDF call; true if err is ESP_OK.
bool ok(esp_err_t err, const char* what) {
    if (err == ESP_OK) return true;
    Log::error << "display: " << what << " failed: " << errName(err) << Log::endd;
    return false;
}

}  // namespace

// Called by the SPI driver in interrupt context when a color transfer is finished (only
// color transfers, not the short command transfers). Gives one buffer token back.
bool IRAM_ATTR Display::onColorTransDone(esp_lcd_panel_io_handle_t, esp_lcd_panel_io_event_data_t*,
                                         void* ctx) {
    Display* self = static_cast<Display*>(ctx);
    BaseType_t woken = pdFALSE;
    xSemaphoreGiveFromISR(self->free_, &woken);
    return woken == pdTRUE;
}

bool Display::init() {
    if (ready_) return true;

    free_ = xSemaphoreCreateCounting(2, 2);
    if (free_ == nullptr) {
        Log::error << "display: semaphore creation failed" << Log::endd;
        return false;
    }
    for (uint16_t*& buf : buffers_) {
        buf = static_cast<uint16_t*>(heap_caps_malloc(kStripBytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL));
        if (buf == nullptr) {
            Log::error << "display: no DMA memory for the strip buffers (" << static_cast<unsigned long>(kStripBytes)
                       << " bytes each)" << Log::endd;
            release();
            return false;
        }
    }
    next_ = 0;

    // SPI bus: write only (no MISO), DMA channel chosen by the driver.
    spi_bus_config_t bus = {};
    bus.mosi_io_num = APP_DISPLAY_PIN_MOSI;
    bus.miso_io_num = -1;
    bus.sclk_io_num = APP_DISPLAY_PIN_SCK;
    bus.quadwp_io_num = -1;
    bus.quadhd_io_num = -1;
    bus.max_transfer_sz = static_cast<int>(kStripBytes);
    if (!ok(spi_bus_initialize(kSpiHost, &bus, SPI_DMA_CH_AUTO), "spi_bus_initialize")) {
        release();
        return false;
    }
    busInitialized_ = true;

    // Panel IO on the bus. In IDF 4.4 the bus handle is the SPI host number as a pointer.
    esp_lcd_panel_io_spi_config_t io_cfg = {};
    io_cfg.cs_gpio_num = APP_DISPLAY_PIN_CS;
    io_cfg.dc_gpio_num = APP_DISPLAY_PIN_DC;
    io_cfg.spi_mode = 0;
    io_cfg.pclk_hz = APP_DISPLAY_SPI_HZ;
    io_cfg.trans_queue_depth = 2;
    io_cfg.on_color_trans_done = &Display::onColorTransDone;
    io_cfg.user_ctx = this;
    io_cfg.lcd_cmd_bits = 8;
    io_cfg.lcd_param_bits = 8;
    if (!ok(esp_lcd_new_panel_io_spi(reinterpret_cast<esp_lcd_spi_bus_handle_t>(static_cast<intptr_t>(kSpiHost)), &io_cfg,
                                     &io_),
            "esp_lcd_new_panel_io_spi")) {
        release();
        return false;
    }

    // ST7789 panel: hardware reset on RST, 16 bit RGB565, color order from app_config.h.
    esp_lcd_panel_dev_config_t panel_cfg = {};
    panel_cfg.reset_gpio_num = APP_DISPLAY_PIN_RST;
    panel_cfg.color_space = APP_DISPLAY_BGR ? ESP_LCD_COLOR_SPACE_BGR : ESP_LCD_COLOR_SPACE_RGB;
    panel_cfg.bits_per_pixel = 16;
    if (!ok(esp_lcd_new_panel_st7789(io_, &panel_cfg, &panel_), "esp_lcd_new_panel_st7789") ||
        !ok(esp_lcd_panel_reset(panel_), "esp_lcd_panel_reset") ||
        !ok(esp_lcd_panel_init(panel_), "esp_lcd_panel_init") ||
        !ok(esp_lcd_panel_invert_color(panel_, APP_DISPLAY_INVERT != 0), "esp_lcd_panel_invert_color") ||
        !ok(esp_lcd_panel_swap_xy(panel_, kRotation.swapXy), "esp_lcd_panel_swap_xy") ||
        !ok(esp_lcd_panel_mirror(panel_, kRotation.mirrorX, kRotation.mirrorY), "esp_lcd_panel_mirror") ||
        !ok(esp_lcd_panel_set_gap(panel_, kGapX, kGapY), "esp_lcd_panel_set_gap") ||
        !ok(esp_lcd_panel_disp_on_off(panel_, true), "esp_lcd_panel_disp_on_off")) {
        release();
        return false;
    }

    // Backlight pin: output, off until the screen is cleared (no garbage from the panel RAM).
    gpio_reset_pin(static_cast<gpio_num_t>(APP_DISPLAY_PIN_BL));
    gpio_set_direction(static_cast<gpio_num_t>(APP_DISPLAY_PIN_BL), GPIO_MODE_OUTPUT);
    setBacklight(false);

    ready_ = true;
    clearScreen();
    setBacklight(true);
    return true;
}

// Black is 0x0000 in RGB565, byte order does not matter. Needs ready_ (acquire() checks it).
bool Display::clearScreen() {
    for (int y0 = 0; y0 < panel::kHeight; y0 += luxel::kStripRows) {
        uint16_t* buf = acquire();
        if (buf == nullptr) return false;
        std::memset(buf, 0, kStripBytes);
        window(0, y0, panel::kWidth, luxel::kStripRows);
        send(buf, luxel::kStripPixels);
    }
    return true;
}

void Display::release() {
    ready_ = false;
    if (panel_ != nullptr) {
        esp_lcd_panel_del(panel_);
        panel_ = nullptr;
    }
    if (io_ != nullptr) {
        esp_lcd_panel_io_del(io_);
        io_ = nullptr;
    }
    if (busInitialized_) {
        spi_bus_free(kSpiHost);
        busInitialized_ = false;
    }
    for (uint16_t*& buf : buffers_) {
        if (buf != nullptr) {
            heap_caps_free(buf);
            buf = nullptr;
        }
    }
    if (free_ != nullptr) {
        vSemaphoreDelete(free_);
        free_ = nullptr;
    }
}

void Display::setBacklight(bool on) {
    gpio_set_level(static_cast<gpio_num_t>(APP_DISPLAY_PIN_BL), on ? 1 : 0);
}

void Display::sleep() {
    if (!ready_ || asleep_) return;
    setBacklight(false);
    ok(esp_lcd_panel_disp_on_off(panel_, false), "esp_lcd_panel_disp_on_off(off)");
    // The command waits until the transfers still queued are done (esp_lcd drains its queue first).
    ok(esp_lcd_panel_io_tx_param(io_, kCmdSleepIn, nullptr, 0), "SLPIN");
    vTaskDelay(pdMS_TO_TICKS(kAfterSleepInMs));
    sleptAtUs_ = esp_timer_get_time();
    asleep_ = true;
    Log::info << "display: sleep" << Log::endd;
}

void Display::wake() {
    if (!ready_ || !asleep_) return;
    const int64_t sleptMs = (esp_timer_get_time() - sleptAtUs_) / 1000;
    if (sleptMs < kSleepInToOutMs) vTaskDelay(pdMS_TO_TICKS(static_cast<uint32_t>(kSleepInToOutMs - sleptMs)));
    ok(esp_lcd_panel_io_tx_param(io_, kCmdSleepOut, nullptr, 0), "SLPOUT");
    vTaskDelay(pdMS_TO_TICKS(kAfterSleepOutMs));
    ok(esp_lcd_panel_disp_on_off(panel_, true), "esp_lcd_panel_disp_on_off(on)");
    asleep_ = false;
    setBacklight(true);
    Log::info << "display: wake" << Log::endd;
}

void Display::window(int x, int y, int w, int h) {
    win_x_ = x;
    win_y_ = y;
    win_w_ = w;
    win_h_ = h;
}

uint16_t* Display::acquire() {
    if (!ready_ || asleep_) return nullptr;
    // A token means "one buffer is not in flight". The DMA transfers finish in the order they
    // were queued, so the free buffer is always the one that was queued earliest: alternate.
    if (xSemaphoreTake(free_, kAcquireTimeoutTicks) != pdTRUE) {
        // The done callback did not arrive (SPI stuck?). Continue with the next buffer
        // anyway: a torn strip is better than a crash in the renderer.
        Log::error << "display: timeout waiting for a free DMA buffer" << Log::endd;
    }
    uint16_t* buf = buffers_[next_];
    next_ ^= 1;
    return buf;
}

void Display::giveBackLast() {
    next_ ^= 1;
    xSemaphoreGive(free_);
}

void Display::send(uint16_t* buffer, int pixels) {
    if (!ready_) return;
    const int expected = win_w_ * win_h_;
    if (win_w_ <= 0 || win_h_ <= 0 || pixels != expected || pixels > luxel::kStripPixels ||
        buffer != buffers_[next_ ^ 1]) {
        Log::error << "display: send rejected (count=" << pixels
                   << " window=" << win_w_ << "x" << win_h_ << ")" << Log::endd;
        giveBackLast();
        return;
    }
    // draw_bitmap takes exclusive end coordinates. It first sends the address window as short
    // polling commands (waits until the previous color transfer is done), then queues the
    // pixels as a DMA transfer and returns; the callback releases the buffer later.
    const esp_err_t err = esp_lcd_panel_draw_bitmap(panel_, win_x_, win_y_, win_x_ + win_w_, win_y_ + win_h_, buffer);
    if (err != ESP_OK) {
        Log::error << "display: esp_lcd_panel_draw_bitmap failed: " << errName(err) << Log::endd;
        giveBackLast();
    }
}

}  // namespace display
