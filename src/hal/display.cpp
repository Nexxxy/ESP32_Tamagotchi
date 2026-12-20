#include "src/hal/display.h"

#include <cstdio>
#include <cstring>
#include <new>

#include <driver/gpio.h>
#include <hal/gpio_ll.h>
#include <soc/gpio_struct.h>
#include <driver/spi_master.h>
#include <esp_attr.h>
#include <esp_rom_gpio.h>
#include <esp_rom_sys.h>
#include <soc/gpio_sig_map.h>
#include <soc/io_mux_reg.h>
#include <soc/dport_access.h>
#include <soc/dport_reg.h>
#include <soc/spi_reg.h>
#include <esp_err.h>
#include <esp_heap_caps.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_vendor.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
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

// ST7789 sleep mode command: the controller needs 5 ms after SLPIN before any command (datasheet "Sleep In / Sleep Out"). The way
// out of the sleep is not SLPOUT but a hardware reset and the full panel setup (wake()), so the 120 ms rules between SLPIN and
// SLPOUT do not apply: the reset puts the controller into its defined state independent of what it saw on the lines meanwhile.
constexpr int kCmdSleepIn = 0x10;
constexpr uint32_t kAfterSleepInMs = 5;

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

// Switches on the input buffer of the panel pins, so that gpio_get_level() reports the level of the pad also while the pin is an
// output (diagnostics only). gpio_input_enable() of newer IDF versions is not public in IDF 4.4, the low level call does the same
// (sets only the input enable bit in the IO_MUX register; the direction, the output and the signal routing stay as they are,
// unlike gpio_set_direction(), which would connect the pin to the plain GPIO output). Cheap and idempotent, so it is repeated
// before every reading (the log then shows the level, not a lost input enable).
void enablePinReadback() {
    constexpr int kPins[] = {APP_DISPLAY_PIN_BL, APP_DISPLAY_PIN_RST, APP_DISPLAY_PIN_DC, APP_DISPLAY_PIN_CS};
    for (const int pin : kPins) gpio_ll_input_enable(&GPIO, static_cast<gpio_num_t>(pin));
}

// Chip select during the sleep. The SPI peripheral drives CS (hardware CS of the esp_lcd device; on the VSPI default pin GPIO5 the
// driver routes it through the IO_MUX function VSPICS0, FUNC_GPIO5_VSPICS0). Diagnostics showed that this pad reads LOW during and
// right after the light sleep (the peripheral is clock gated), so the panel stays selected and takes noise on SCK/MOSI as commands.
// parkCs() switches the pad to the plain GPIO function and drives it HIGH (panel deselected), restoreCs() gives it back to the
// peripheral. The digital GPIO output registers keep their value in the light sleep (DC, a plain GPIO, shows it), so no
// gpio_hold_en() is needed (a hold would also have to be released before the SPI driver may use the pad again).
// The pad state is saved and restored register-wise instead of re-doing the driver's setup (IO_MUX function or GPIO matrix, that
// depends on the pins of the bus), so the pad is exactly as the driver left it.
struct CsPad {
    bool parked = false;
    uint32_t muxReg = 0;     // IO_MUX register of the pad (function select, pulls, input enable)
    uint32_t outSel = 0;     // GPIO matrix output selection of the pad (GPIO.func_out_sel_cfg)
    bool outEnable = false;  // GPIO.enable bit of the pad
};

// IO_MUX register of a pad (plain pointer access: REG_READ/REG_WRITE of soc.h cannot take the run time table entry).
volatile uint32_t* padMux(int pin) { return reinterpret_cast<volatile uint32_t*>(GPIO_PIN_MUX_REG[pin]); }

// IO_MUX register of the CS pad.
volatile uint32_t* muxRegister() { return padMux(APP_DISPLAY_PIN_CS); }

// Register state of the pads of the panel (diagnostics, formatRegs()): IO_MUX register, GPIO matrix output selection, output enable.
struct PadRegs {
    uint32_t mux = 0;
    uint32_t sel = 0;
    bool oe = false;
    bool operator==(const PadRegs& o) const { return mux == o.mux && sel == o.sel && oe == o.oe; }
};

// Pins of the diagnostics, in the order of the output. The indices kPadSck and kPadMosi are used by diagRestoreSpiPads().
constexpr int kDiagPins[] = {APP_DISPLAY_PIN_BL, APP_DISPLAY_PIN_SCK, APP_DISPLAY_PIN_MOSI,
                             APP_DISPLAY_PIN_CS, APP_DISPLAY_PIN_DC,  APP_DISPLAY_PIN_RST};
constexpr size_t kDiagPinCount = sizeof(kDiagPins) / sizeof(kDiagPins[0]);
constexpr size_t kPadSck = 1;
constexpr size_t kPadMosi = 2;
static_assert(APP_DISPLAY_PIN_BL < 32 && APP_DISPLAY_PIN_SCK < 32 && APP_DISPLAY_PIN_MOSI < 32 && APP_DISPLAY_PIN_CS < 32 &&
                  APP_DISPLAY_PIN_DC < 32 && APP_DISPLAY_PIN_RST < 32,
              "the register diagnostics read GPIO.enable (pins below 32)");

PadRegs g_initPads[kDiagPinCount];  // snapshot of the pads after init() (what the SPI driver and the HAL set up)
bool g_initPadsValid = false;

PadRegs readPad(int pin) {
    PadRegs r;
    r.mux = *padMux(pin);
    r.sel = GPIO.func_out_sel_cfg[pin].val;
    r.oe = ((GPIO.enable >> pin) & 1) != 0;
    return r;
}

void snapshotPads() {
    for (size_t i = 0; i < kDiagPinCount; ++i) g_initPads[i] = readPad(kDiagPins[i]);
    g_initPadsValid = true;
}

// Writes a pad back to the saved registers: output enable and selection first, the IO_MUX register (function) last.
void writePad(int pin, const PadRegs& r) {
    if (r.oe) {
        gpio_ll_output_enable(&GPIO, static_cast<gpio_num_t>(pin));
    } else {
        gpio_ll_output_disable(&GPIO, static_cast<gpio_num_t>(pin));  // also resets the output selection ...
    }
    GPIO.func_out_sel_cfg[pin].val = r.sel;  // ... so the saved selection is written after it
    *padMux(pin) = r.mux;
}

void parkCs(CsPad& pad) {
    if (pad.parked) return;
    constexpr int kCs = APP_DISPLAY_PIN_CS;
    pad.muxReg = *muxRegister();
    pad.outSel = GPIO.func_out_sel_cfg[kCs].val;
    pad.outEnable = ((GPIO.enable >> kCs) & 1) != 0;
    gpio_ll_set_level(&GPIO, static_cast<gpio_num_t>(kCs), 1);  // the output register is HIGH before the pad is connected to it
    esp_rom_gpio_connect_out_signal(kCs, SIG_GPIO_OUT_IDX, false, false);
    gpio_ll_output_enable(&GPIO, static_cast<gpio_num_t>(kCs));
    esp_rom_gpio_pad_select_gpio(kCs);  // IO_MUX function GPIO: the pad now follows GPIO.out
    pad.parked = true;
}

void restoreCs(CsPad& pad) {
    if (!pad.parked) return;
    constexpr int kCs = APP_DISPLAY_PIN_CS;
    if (pad.outEnable) {
        gpio_ll_output_enable(&GPIO, static_cast<gpio_num_t>(kCs));
    } else {
        gpio_ll_output_disable(&GPIO, static_cast<gpio_num_t>(kCs));  // also resets the output selection ...
    }
    GPIO.func_out_sel_cfg[kCs].val = pad.outSel;                      // ... so the saved selection is written after it
    *muxRegister() = pad.muxReg;                                      // last: the pad goes back to the SPI peripheral
    pad.parked = false;
}

}  // namespace

void formatPins(char* out, size_t size) {
    enablePinReadback();
    const auto level = [](int pin) { return gpio_get_level(static_cast<gpio_num_t>(pin)); };
    const int blOut = (GPIO.out >> APP_DISPLAY_PIN_BL) & 1;  // pins < 32: output register bit of the backlight
    std::snprintf(out, size, "bl=%d rst=%d dc=%d cs=%d bl_out=%d", level(APP_DISPLAY_PIN_BL), level(APP_DISPLAY_PIN_RST),
                  level(APP_DISPLAY_PIN_DC), level(APP_DISPLAY_PIN_CS), blOut);
}

void formatRegs(char* out, size_t size) {
    if (size == 0) return;
    out[0] = '\0';
    size_t n = 0;
    char drift[32] = "";
    size_t driftLen = 0;
    for (size_t i = 0; i < kDiagPinCount; ++i) {
        const int pin = kDiagPins[i];
        const PadRegs r = readPad(pin);
        const int len = std::snprintf(out + n, size - n, "%s%d:mux=0x%04x f=%u sel=0x%x oe=%d", n > 0 ? " " : "", pin,
                                      static_cast<unsigned>(r.mux), static_cast<unsigned>((r.mux >> MCU_SEL_S) & MCU_SEL_V),
                                      static_cast<unsigned>(r.sel), r.oe ? 1 : 0);
        if (len > 0) n += (static_cast<size_t>(len) < size - n) ? static_cast<size_t>(len) : size - n - 1;
        if (g_initPadsValid && !(r == g_initPads[i]) && driftLen + 4 < sizeof(drift)) {
            driftLen += static_cast<size_t>(std::snprintf(drift + driftLen, sizeof(drift) - driftLen, "%s%d", driftLen > 0 ? "," : "", pin));
        }
    }
    if (n + 1 < size) std::snprintf(out + n, size - n, " drift=%s", !g_initPadsValid ? "?" : driftLen > 0 ? drift : "-");
}

void formatSpi(char* out, size_t size) {
    constexpr int kVspi = 3;  // register block index of SPI3 (VSPI) in soc/spi_reg.h
    const unsigned clkEn = DPORT_REG_GET_BIT(DPORT_PERIP_CLK_EN_REG, DPORT_SPI3_CLK_EN) != 0 ? 1 : 0;
    const unsigned rst = DPORT_REG_GET_BIT(DPORT_PERIP_RST_EN_REG, DPORT_SPI3_RST) != 0 ? 1 : 0;
    std::snprintf(out, size, "spi3 clk_en=%u rst=%u clock=0x%x user=0x%x pin=0x%x cmd=0x%x", clkEn, rst,
                  static_cast<unsigned>(REG_READ(SPI_CLOCK_REG(kVspi))), static_cast<unsigned>(REG_READ(SPI_USER_REG(kVspi))),
                  static_cast<unsigned>(REG_READ(SPI_PIN_REG(kVspi))), static_cast<unsigned>(REG_READ(SPI_CMD_REG(kVspi))));
}

namespace {

// Two log lines: the pad registers and the SPI3 state, "display: <tag> regs ..." and "display: <tag> spi ...".
void logDiag(const char* tag) {
    char regs[288];
    char spi[96];
    formatRegs(regs, sizeof(regs));
    formatSpi(spi, sizeof(spi));
    Log::info << "display: " << tag << " regs " << regs << Log::endd;
    Log::info << "display: " << tag << " " << spi << Log::endd;
}

}  // namespace

// ESP32 state of the display (esp_lcd, FreeRTOS), kept out of display.h so that the header is platform neutral.
struct Display::Impl {
    bool busInitialized = false;
    int64_t sleptAtUs = 0;             // esp_timer time of sleep()
    // Pad state of the chip select (GPIO APP_DISPLAY_PIN_CS) as the SPI driver set it up, saved while sleep() parks the pin as a
    // plain GPIO output at HIGH (see parkCs() / restoreCs()).
    CsPad cs;
    esp_lcd_panel_io_handle_t io = nullptr;
    esp_lcd_panel_handle_t panel = nullptr;
    SemaphoreHandle_t free = nullptr;  // counting: number of DMA buffers not in flight (0..2)
    uint16_t* buffers[2] = {nullptr, nullptr};
    int next = 0;                      // index of the buffer the next acquire() returns
    int winX = 0, winY = 0, winW = 0, winH = 0;
};

namespace {

// Called by the SPI driver in interrupt context when a color transfer is finished (only color transfers, not the short
// command transfers). Gives one buffer token back. ctx points to Impl::free.
bool IRAM_ATTR onColorTransDone(esp_lcd_panel_io_handle_t, esp_lcd_panel_io_event_data_t*, void* ctx) {
    SemaphoreHandle_t sem = *static_cast<SemaphoreHandle_t*>(ctx);
    BaseType_t woken = pdFALSE;
    xSemaphoreGiveFromISR(sem, &woken);
    return woken == pdTRUE;
}

// Releases the "CS keep active" bit of the SPI3 peripheral (SPI_PIN_REG bit 30, SPI_CS_KEEP_ACTIVE) and returns its previous value.
// esp_lcd of IDF 4.4 sends a command without parameters (here the last SLPIN of sleep()) with CS kept active and never releases it, so
// the peripheral holds CS LOW after such a command. When wake() hands the CS pad back to the peripheral (restoreCs()), CS would then
// go LOW at once and stay low through the hardware reset into the first init command (SLPOUT): that command is not framed by a clean
// CS falling edge, any glitch on SCK desyncs the bit counter of the panel and SLPOUT/DISPON get lost (black screen, backlight on).
// So the bit is cleared while CS is still parked HIGH (or, awake, right before a re-init), and the first command after a reset starts
// from an idle HIGH CS.
bool clearCsKeepActive() {
    constexpr int kVspi = 3;  // register block index of SPI3 (VSPI) in soc/spi_reg.h
    const bool wasActive = (REG_READ(SPI_PIN_REG(kVspi)) & SPI_CS_KEEP_ACTIVE) != 0;
    REG_CLR_BIT(SPI_PIN_REG(kVspi), SPI_CS_KEEP_ACTIVE);
    return wasActive;
}

// Hardware reset of the panel (RST pin, the driver waits for the controller itself).
bool resetPanel(esp_lcd_panel_handle_t panel) { return ok(esp_lcd_panel_reset(panel), "esp_lcd_panel_reset"); }

// Full setup of the panel after the reset: init sequence (SLPOUT with its delay, color format), color inversion, rotation (MADCTL),
// window offset and DISPON. CS must be idle HIGH when this starts (see clearCsKeepActive()). true if all steps worked (failures are
// logged).
bool setupPanel(esp_lcd_panel_handle_t panel) {
    return ok(esp_lcd_panel_init(panel), "esp_lcd_panel_init") &&
           ok(esp_lcd_panel_invert_color(panel, APP_DISPLAY_INVERT != 0), "esp_lcd_panel_invert_color") &&
           ok(esp_lcd_panel_swap_xy(panel, kRotation.swapXy), "esp_lcd_panel_swap_xy") &&
           ok(esp_lcd_panel_mirror(panel, kRotation.mirrorX, kRotation.mirrorY), "esp_lcd_panel_mirror") &&
           ok(esp_lcd_panel_set_gap(panel, kGapX, kGapY), "esp_lcd_panel_set_gap") &&
           ok(esp_lcd_panel_disp_on_off(panel, true), "esp_lcd_panel_disp_on_off");
}

// Reset and setup in one go, for init() (CS is idle HIGH at the boot already).
bool bringUpPanel(esp_lcd_panel_handle_t panel) { return resetPanel(panel) && setupPanel(panel); }

}  // namespace

bool Display::init() {
    if (ready_) return true;
    if (impl_ == nullptr) {
        impl_ = new (std::nothrow) Impl;
        if (impl_ == nullptr) {
            Log::error << "display: no memory for the display state" << Log::endd;
            return false;
        }
    }
    Impl& m = *impl_;

    m.free = xSemaphoreCreateCounting(2, 2);
    if (m.free == nullptr) {
        Log::error << "display: semaphore creation failed" << Log::endd;
        return false;
    }
    for (uint16_t*& buf : m.buffers) {
        buf = static_cast<uint16_t*>(heap_caps_malloc(kStripBytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL));
        if (buf == nullptr) {
            Log::error << "display: no DMA memory for the strip buffers (" << static_cast<unsigned long>(kStripBytes)
                       << " bytes each)" << Log::endd;
            release();
            return false;
        }
    }
    m.next = 0;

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
    m.busInitialized = true;

    // Panel IO on the bus. In IDF 4.4 the bus handle is the SPI host number as a pointer.
    esp_lcd_panel_io_spi_config_t io_cfg = {};
    io_cfg.cs_gpio_num = APP_DISPLAY_PIN_CS;
    io_cfg.dc_gpio_num = APP_DISPLAY_PIN_DC;
    io_cfg.spi_mode = 0;
    io_cfg.pclk_hz = APP_DISPLAY_SPI_HZ;
    io_cfg.trans_queue_depth = 2;
    io_cfg.on_color_trans_done = &onColorTransDone;
    io_cfg.user_ctx = &m.free;
    io_cfg.lcd_cmd_bits = 8;
    io_cfg.lcd_param_bits = 8;
    if (!ok(esp_lcd_new_panel_io_spi(reinterpret_cast<esp_lcd_spi_bus_handle_t>(static_cast<intptr_t>(kSpiHost)), &io_cfg,
                                     &m.io),
            "esp_lcd_new_panel_io_spi")) {
        release();
        return false;
    }

    // ST7789 panel: hardware reset on RST, 16 bit RGB565, color order from app_config.h.
    esp_lcd_panel_dev_config_t panel_cfg = {};
    panel_cfg.reset_gpio_num = APP_DISPLAY_PIN_RST;
    panel_cfg.color_space = APP_DISPLAY_BGR ? ESP_LCD_COLOR_SPACE_BGR : ESP_LCD_COLOR_SPACE_RGB;
    panel_cfg.bits_per_pixel = 16;
    if (!ok(esp_lcd_new_panel_st7789(m.io, &panel_cfg, &m.panel), "esp_lcd_new_panel_st7789") || !bringUpPanel(m.panel)) {
        release();
        return false;
    }

    // Backlight pin: output, off until the screen is cleared (no garbage from the panel RAM).
    gpio_reset_pin(static_cast<gpio_num_t>(APP_DISPLAY_PIN_BL));
    gpio_set_direction(static_cast<gpio_num_t>(APP_DISPLAY_PIN_BL), GPIO_MODE_OUTPUT);
    setBacklight(false);
    enablePinReadback();  // diagnostics: the pin levels of the panel can be read (formatPins())

    ready_ = true;
    clearScreen();
    setBacklight(true);
    snapshotPads();  // the reference of the register diagnostics ("drift"), taken in the healthy state
    logDiag("init");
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
    if (impl_ == nullptr) return;
    Impl& m = *impl_;
    if (m.panel != nullptr) {
        esp_lcd_panel_del(m.panel);
        m.panel = nullptr;
    }
    if (m.io != nullptr) {
        esp_lcd_panel_io_del(m.io);
        m.io = nullptr;
    }
    if (m.busInitialized) {
        spi_bus_free(kSpiHost);
        m.busInitialized = false;
    }
    for (uint16_t*& buf : m.buffers) {
        if (buf != nullptr) {
            heap_caps_free(buf);
            buf = nullptr;
        }
    }
    if (m.free != nullptr) {
        vSemaphoreDelete(m.free);
        m.free = nullptr;
    }
}

void Display::setBacklight(bool on) {
    gpio_set_level(static_cast<gpio_num_t>(APP_DISPLAY_PIN_BL), on ? 1 : 0);
}

void Display::backlightOnWhenSent() {
    if (!ready_ || asleep_) return;
    Impl& m = *impl_;
    // Both tokens free again = no color transfer in flight, the last strip has arrived at the panel. Take them and give them back.
    constexpr TickType_t kDrainTimeoutTicks = pdMS_TO_TICKS(50);
    int taken = 0;
    for (int i = 0; i < 2; ++i) {
        if (xSemaphoreTake(m.free, kDrainTimeoutTicks) == pdTRUE) ++taken;
    }
    for (int i = 0; i < taken; ++i) xSemaphoreGive(m.free);
    if (taken < 2) Log::warn << "display: backlight on, but the strips were not all sent yet (taken=" << taken << ")" << Log::endd;
    setBacklight(true);
}

void Display::sleep() {
    if (!ready_ || asleep_) return;
    char pins[64];
    formatPins(pins, sizeof(pins));
    Log::info << "display: sleep pins " << pins << Log::endd;  // the levels before the sleep sequence
    logDiag("sleep");                                          // the pad and SPI registers before the sleep sequence
    setBacklight(false);
    Impl& m = *impl_;
    ok(esp_lcd_panel_disp_on_off(m.panel, false), "esp_lcd_panel_disp_on_off(off)");
    // The command waits until the transfers still queued are done (esp_lcd drains its queue first).
    ok(esp_lcd_panel_io_tx_param(m.io, kCmdSleepIn, nullptr, 0), "SLPIN");
    vTaskDelay(pdMS_TO_TICKS(kAfterSleepInMs));
    m.sleptAtUs = esp_timer_get_time();
    clearCsKeepActive();  // the parameterless SLPIN left CS kept active (see clearCsKeepActive()); clean peripheral state while sleeping
    parkCs(m.cs);         // last: all transfers are done; the panel is deselected while the SPI peripheral sleeps
    asleep_ = true;
}

void Display::wake() {
    if (!ready_ || !asleep_) return;
    Impl& m = *impl_;
    const int64_t startUs = esp_timer_get_time();
    const int64_t sleptMs = (startUs - m.sleptAtUs) / 1000;
    // Not SLPOUT alone: after a long sleep the controller may have taken noise as commands, so it is reset and set up completely
    // (the picture is gone then; the screen is cleared black here and the caller draws the whole screen after the wake).
    // Order matters: hardware reset while CS is still parked HIGH, then release the peripheral's CS keep-active bit, only then give
    // the pad back to the peripheral (CS stays HIGH) and start the init sequence with a clean CS falling edge.
    bool okPanel = resetPanel(m.panel);
    const bool keepActive = clearCsKeepActive();
    restoreCs(m.cs);
    okPanel = okPanel && setupPanel(m.panel);
    asleep_ = false;  // acquire() works again
    clearScreen();    // black panel RAM; the backlight stays off, the caller turns it on after the first picture (backlightOnWhenSent())
    char pins[64];
    formatPins(pins, sizeof(pins));
    Log::info << "display: wake slept_ms=" << static_cast<long>(sleptMs) << " ka=" << (keepActive ? 1 : 0)
              << " panel=" << (okPanel ? "ok" : "failed") << " pins " << pins
              << " took_ms=" << static_cast<long>((esp_timer_get_time() - startUs) / 1000) << Log::endd;
    logDiag("wake");
}

bool Display::diagFill(uint16_t word) {
    if (!ready_ || asleep_) return false;
    for (int y0 = 0; y0 < panel::kHeight; y0 += luxel::kStripRows) {
        uint16_t* buf = acquire();
        if (buf == nullptr) return false;
        for (int i = 0; i < luxel::kStripPixels; ++i) buf[i] = word;
        window(0, y0, panel::kWidth, luxel::kStripRows);
        send(buf, luxel::kStripPixels);
    }
    return true;
}

bool Display::diagReinit() {
    if (!ready_ || asleep_) return false;
    Impl& m = *impl_;
    restoreCs(m.cs);  // no effect while the pad is not parked (the display is awake)
    clearCsKeepActive();      // CS goes idle HIGH first, so the reset and the first init command start from a clean CS edge
    esp_rom_delay_us(1000);
    const bool okPanel = bringUpPanel(m.panel);
    const bool okClear = clearScreen();
    setBacklight(true);
    return okPanel && okClear;
}

void Display::diagBacklightDrive() {
    const gpio_num_t bl = static_cast<gpio_num_t>(APP_DISPLAY_PIN_BL);
    gpio_set_direction(bl, GPIO_MODE_OUTPUT);  // output enable and the route of the pad to the GPIO output register
    gpio_set_level(bl, 1);
    enablePinReadback();                       // gpio_set_direction() switched the input buffer off
}

int Display::diagRestoreSpiPads() {
    if (!g_initPadsValid) return 0;
    int changed = 0;
    for (const size_t idx : {kPadSck, kPadMosi}) {
        const int pin = kDiagPins[idx];
        if (!(readPad(pin) == g_initPads[idx])) ++changed;
        writePad(pin, g_initPads[idx]);
    }
    return changed;
}

void Display::window(int x, int y, int w, int h) {
    if (impl_ == nullptr) return;
    impl_->winX = x;
    impl_->winY = y;
    impl_->winW = w;
    impl_->winH = h;
}

uint16_t* Display::acquire() {
    if (!ready_ || asleep_) return nullptr;
    Impl& m = *impl_;
    // A token means "one buffer is not in flight". The DMA transfers finish in the order they
    // were queued, so the free buffer is always the one that was queued earliest: alternate.
    if (xSemaphoreTake(m.free, kAcquireTimeoutTicks) != pdTRUE) {
        // The done callback did not arrive (SPI stuck?). Continue with the next buffer
        // anyway: a torn strip is better than a crash in the renderer.
        Log::error << "display: timeout waiting for a free DMA buffer" << Log::endd;
    }
    uint16_t* buf = m.buffers[m.next];
    m.next ^= 1;
    return buf;
}

void Display::giveBackLast() {
    impl_->next ^= 1;
    xSemaphoreGive(impl_->free);
}

void Display::send(uint16_t* buffer, int pixels) {
    if (!ready_) return;
    Impl& m = *impl_;
    const int expected = m.winW * m.winH;
    if (m.winW <= 0 || m.winH <= 0 || pixels != expected || pixels > luxel::kStripPixels ||
        buffer != m.buffers[m.next ^ 1]) {
        Log::error << "display: send rejected (count=" << pixels
                   << " window=" << m.winW << "x" << m.winH << ")" << Log::endd;
        giveBackLast();
        return;
    }
    // draw_bitmap takes exclusive end coordinates. It first sends the address window as short
    // polling commands (waits until the previous color transfer is done), then queues the
    // pixels as a DMA transfer and returns; the callback releases the buffer later.
    const esp_err_t err = esp_lcd_panel_draw_bitmap(m.panel, m.winX, m.winY, m.winX + m.winW, m.winY + m.winH, buffer);
    if (err != ESP_OK) {
        Log::error << "display: esp_lcd_panel_draw_bitmap failed: " << errName(err) << Log::endd;
        giveBackLast();
    }
}

}  // namespace display
