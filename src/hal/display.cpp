#include "src/hal/display.h"

#include <driver/gpio.h>
#include <driver/spi_master.h>
#include <esp_attr.h>
#include <esp_err.h>
#include <esp_heap_caps.h>
#include <esp_lcd_panel_vendor.h>
#include <Log/Log.h>

#include "app_config.h"  // APP_DISPLAY_* (h/app_config.h)
#include "src/gfx/palette.h"
#include "src/gfx/screen.h"
#include "src/gfx/types.h"

static_assert(APP_DISPLAY_WIDTH == gfx::kScreenW, "display width differs from gfx::kScreenW");
static_assert(APP_DISPLAY_HEIGHT == gfx::kScreenH, "display height differs from gfx::kScreenH");
static_assert(gfx::kScreenH % gfx::kStripRows == 0, "screen height must be a multiple of the strip");

namespace display {

namespace {

constexpr spi_host_device_t kSpiHost = SPI3_HOST;  // VSPI
constexpr size_t kStripBytes = gfx::kStripPixels * sizeof(uint16_t);
constexpr TickType_t kAcquireTimeoutTicks = pdMS_TO_TICKS(200);  // a strip takes ~2 ms

// One pixel of a full-screen image: color (already byte-swapped RGB565) at x, y.
using PixelFn = uint16_t (*)(int x, int y);

// Sends a whole screen, strip by strip, through the sink. Returns false if the sink gave no
// buffer (display not initialized).
bool drawStrips(gfx::PixelSink& sink, PixelFn pixel) {
    for (int y0 = 0; y0 < gfx::kScreenH; y0 += gfx::kStripRows) {
        uint16_t* buf = sink.acquireBuffer();
        if (buf == nullptr) return false;
        uint16_t* out = buf;
        for (int row = 0; row < gfx::kStripRows; ++row) {
            for (int x = 0; x < gfx::kScreenW; ++x) *out++ = pixel(x, y0 + row);
        }
        sink.setWindow(0, y0, gfx::kScreenW, gfx::kStripRows);
        sink.push(buf, gfx::kStripPixels);
    }
    return true;
}

uint16_t pal(gfx::Color c) { return gfx::paletteSwapped(c); }

uint16_t blackPixel(int, int) { return pal(gfx::Color::Black); }

// Test pattern layout (280 x 240 landscape, origin top left of the rotated image):
//   - 1 px white frame on the outermost pixel rows/columns (all four edges must be visible
//     on the panel; an offset error cuts off or doubles a line);
//   - yellow quarter circles of radius gfx::kCornerRadius in the four corners (the rounded
//     corner of the housing: the safe area ends there);
//   - white block 30 x 10 at x 30..59, y 8..17 (top left, marks the orientation: it must
//     appear at the top left when the image is read upright);
//   - 16 vertical bars of 17 px (x = 4 + 17 * i ... 4 + 17 * i + 16, i.e. x 4..275) in the
//     rows 40..199, color i of the base palette (gfx::Color 0..15): 0 black, 1 white,
//     2 dark gray, 3 light gray, 4 red (x 72..88), 5 dark red, 6 orange, 7 yellow, 8 green,
//     9 dark green, 10 blue (x 174..190), 11 dark blue, 12 light blue, 13 purple, 14 brown,
//     15 pink;
//   - everything else black.
constexpr int kBarW = 17;
constexpr int kBarLeft = 4;
constexpr int kBarTop = 40;
constexpr int kBarBottom = 200;  // exclusive
static_assert(kBarLeft * 2 + 16 * kBarW == gfx::kScreenW, "bars must be centered in the width");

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

bool onCornerArc(int x, int y) {
    constexpr int r = gfx::kCornerRadius;
    // Mirror the pixel into the top left corner square; -1 = not in a corner square.
    const int mx = x < r ? x : (x >= gfx::kScreenW - r ? gfx::kScreenW - 1 - x : -1);
    const int my = y < r ? y : (y >= gfx::kScreenH - r ? gfx::kScreenH - 1 - y : -1);
    if (mx < 0 || my < 0) return false;
    // Distance of the pixel center to the circle center (r, r), all doubled to stay integer.
    const int dx = 2 * (r - mx) - 1;
    const int dy = 2 * (r - my) - 1;
    const int d2 = dx * dx + dy * dy;
    return d2 >= (2 * r - 1) * (2 * r - 1) && d2 < (2 * r + 1) * (2 * r + 1);
}

uint16_t testPixel(int x, int y) {
    using gfx::Color;
    if (x == 0 || y == 0 || x == gfx::kScreenW - 1 || y == gfx::kScreenH - 1) {
        return pal(Color::White);
    }
    if (onCornerArc(x, y)) return pal(Color::Yellow);
    if (x >= 30 && x < 60 && y >= 8 && y < 18) return pal(Color::White);
    if (y >= kBarTop && y < kBarBottom && x >= kBarLeft && x < kBarLeft + 16 * kBarW) {
        return pal(static_cast<Color>((x - kBarLeft) / kBarW));
    }
    return pal(Color::Black);
}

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
    drawStrips(*this, &blackPixel);
    setBacklight(true);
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

void Display::setWindow(int x, int y, int w, int h) {
    win_x_ = x;
    win_y_ = y;
    win_w_ = w;
    win_h_ = h;
}

uint16_t* Display::acquireBuffer() {
    if (!ready_) return nullptr;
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

void Display::push(const uint16_t* buffer, size_t count) {
    if (!ready_) return;
    const size_t expected = static_cast<size_t>(win_w_) * static_cast<size_t>(win_h_);
    if (win_w_ <= 0 || win_h_ <= 0 || count != expected || count > gfx::kStripPixels ||
        buffer != buffers_[next_ ^ 1]) {
        Log::error << "display: push rejected (count=" << static_cast<unsigned long>(count)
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

bool drawTestPattern(gfx::PixelSink& sink) { return drawStrips(sink, &testPixel); }

}  // namespace display
