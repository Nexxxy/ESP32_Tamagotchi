#include "tools/pcsim/window.h"

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "src/hal/panel.h"
#include "src/hal/pc/display_pc.h"
#include "src/platform/pchost.h"
#include "tools/pcsim/shot.h"

namespace pcsim {

namespace {

constexpr uint32_t kOutsideColor = 0x00202020;  // outside the rounded corners
constexpr uint32_t kStepMs = 50;                // one step of the single-step key = one frame step of the game

HWND g_hwnd = nullptr;
WindowOptions g_opt;
std::vector<uint32_t> g_image;  // scaled picture, 0x00RRGGBB, top-down
BITMAPINFO g_bmi;
int g_w = 0, g_h = 0;
bool g_dirty = true;
uint32_t g_paintedSends = 0xFFFFFFFFu;
bool g_paintedAsleep = false;
bool g_paintedBacklight = true;
bool g_paintedPaused = false;
int g_shotNumber = 0;

uint32_t dim(uint32_t rgb) {
    const uint32_t r = ((rgb >> 16) & 255) / 8, g = ((rgb >> 8) & 255) / 8, b = (rgb & 255) / 8;  // about 12 percent
    return (r << 16) | (g << 8) | b;
}

// Builds the scaled picture from the simulated display.
void compose() {
    const display::pc::State& st = display::pc::state();
    const bool off = st.asleep || !st.backlight;
    const int s = g_opt.scale;
    for (int y = 0; y < panel::kHeight; ++y) {
        uint32_t* row = &g_image[static_cast<size_t>(y) * s * g_w];
        for (int x = 0; x < panel::kWidth; ++x) {
            uint32_t c = panel::isVisible(x, y) ? display::pc::rgb888(st.pixels[y * panel::kWidth + x]) : kOutsideColor;
            if (off && panel::isVisible(x, y)) c = dim(c);
            for (int i = 0; i < s; ++i) row[x * s + i] = c;
        }
        for (int j = 1; j < s; ++j) std::memcpy(row + static_cast<size_t>(j) * g_w, row, static_cast<size_t>(g_w) * sizeof(uint32_t));
    }
    g_dirty = false;
}

void blit(HDC dc) {
    if (g_dirty) compose();
    StretchDIBits(dc, 0, 0, g_w, g_h, 0, 0, g_w, g_h, g_image.data(), &g_bmi, DIB_RGB_COLORS, SRCCOPY);
}

void updateTitle() {
    char title[160];
    std::snprintf(title, sizeof(title), "ESP32 Tamagotchi simulator - speed x%g%s - L/M/R = Left/Down/Right or A/S/D, P pause, F12 shot",
                  pchost::speed(), pchost::paused() ? " - PAUSED" : "");
    SetWindowTextA(g_hwnd, title);
}

int buttonOfKey(WPARAM vk) {
    switch (vk) {
        case VK_LEFT:
        case 'A': return 0;
        case VK_DOWN:
        case 'S': return 1;
        case VK_RIGHT:
        case 'D': return 2;
    }
    return -1;
}

void releaseAllKeys() {
    for (int i = 0; i < 3; ++i) pchost::setKey(i, false);
}

LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN: {
            const int b = buttonOfKey(wp);
            if (b >= 0) {
                pchost::setKey(b, true);  // auto repeat only repeats the "down": harmless
                return 0;
            }
            if ((lp & (1 << 30)) != 0) break;  // auto repeat of the other keys does nothing
            if (wp == 'P') {
                pchost::setPaused(!pchost::paused());
                updateTitle();
                return 0;
            }
            if (wp == VK_OEM_PERIOD) {
                if (pchost::paused()) pchost::stepMs(kStepMs);
                return 0;
            }
            if (wp == VK_F12) {
                char name[64];
                std::snprintf(name, sizeof(name), "shot_%03d.bmp", ++g_shotNumber);
                const std::string path = g_opt.shotDir + "/" + name;
                if (saveScreenshot(path)) std::fprintf(stderr, "tamasim: screenshot %s\n", path.c_str());
                return 0;
            }
            break;
        }
        case WM_KEYUP:
        case WM_SYSKEYUP: {
            const int b = buttonOfKey(wp);
            if (b >= 0) {
                pchost::setKey(b, false);
                return 0;
            }
            break;
        }
        case WM_KILLFOCUS: releaseAllKeys(); return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(hwnd, &ps);
            blit(dc);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_ERASEBKGND: return 1;
        case WM_CLOSE:
        case WM_DESTROY:
            std::fflush(stdout);
            std::exit(0);
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

// The pump of the application: waits at most realMs for a window message or a console line, handles all messages, redraws if the
// simulated display changed.
void pump(uint32_t realMs) {
    HANDLE console = static_cast<HANDLE>(pchost::consoleEvent());
    MsgWaitForMultipleObjects(1, &console, FALSE, realMs, QS_ALLINPUT);
    MSG m;
    while (PeekMessageA(&m, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&m);
        DispatchMessageA(&m);
    }
    const display::pc::State& st = display::pc::state();
    if (st.sends != g_paintedSends || st.asleep != g_paintedAsleep || st.backlight != g_paintedBacklight) {
        g_paintedSends = st.sends;
        g_paintedAsleep = st.asleep;
        g_paintedBacklight = st.backlight;
        g_dirty = true;
        HDC dc = GetDC(g_hwnd);
        blit(dc);
        ReleaseDC(g_hwnd, dc);
    }
    if (pchost::paused() != g_paintedPaused) {
        g_paintedPaused = pchost::paused();
        updateTitle();
    }
}

}  // namespace

bool openWindow(const WindowOptions& options) {
    g_opt = options;
    if (g_opt.scale < 1) g_opt.scale = 1;
    if (g_opt.scale > 8) g_opt.scale = 8;
    g_w = panel::kWidth * g_opt.scale;
    g_h = panel::kHeight * g_opt.scale;
    g_image.assign(static_cast<size_t>(g_w) * g_h, kOutsideColor);
    std::memset(&g_bmi, 0, sizeof(g_bmi));
    g_bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    g_bmi.bmiHeader.biWidth = g_w;
    g_bmi.bmiHeader.biHeight = -g_h;  // top-down
    g_bmi.bmiHeader.biPlanes = 1;
    g_bmi.bmiHeader.biBitCount = 32;
    g_bmi.bmiHeader.biCompression = BI_RGB;

    WNDCLASSA wc = {};
    wc.lpfnWndProc = &wndProc;
    wc.hInstance = GetModuleHandleA(nullptr);
    wc.hCursor = LoadCursorA(nullptr, IDC_ARROW);
    wc.lpszClassName = "TamaSimWindow";
    if (RegisterClassA(&wc) == 0) {
        std::fprintf(stderr, "tamasim: RegisterClass failed (%lu)\n", static_cast<unsigned long>(GetLastError()));
        return false;
    }
    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT r = {0, 0, g_w, g_h};
    AdjustWindowRect(&r, style, FALSE);
    g_hwnd = CreateWindowExA(0, wc.lpszClassName, "ESP32 Tamagotchi simulator", style | WS_VISIBLE, CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left,
                             r.bottom - r.top, nullptr, nullptr, wc.hInstance, nullptr);
    if (g_hwnd == nullptr) {
        std::fprintf(stderr, "tamasim: CreateWindow failed (%lu)\n", static_cast<unsigned long>(GetLastError()));
        return false;
    }
    updateTitle();
    pchost::setPump(&pump);
    return true;
}

}  // namespace pcsim
