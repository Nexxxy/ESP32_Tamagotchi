// PC simulator: Serial, millis() and esp_reset_reason() for the logger (see Arduino.h).
#include <Arduino.h>
#include <esp_system.h>

#include <string>

#include "src/platform/pchost.h"

namespace {

std::string g_line;        // the log line being written (without color codes and line end)
bool g_inEscape = false;   // inside a color code "\033[...m"

void put(char c) {
    if (g_inEscape) {
        if (c == 'm') g_inEscape = false;
        if (pchost::colorOutput()) std::fputc(c, stdout);
        return;
    }
    if (c == '\033') {
        g_inEscape = true;
        if (pchost::colorOutput()) std::fputc(c, stdout);
        return;
    }
    std::fputc(c, stdout);
    if (c == '\r') return;
    if (c == '\n') {
        std::fflush(stdout);
        pchost::deliverLine(g_line.c_str());
        g_line.clear();
        return;
    }
    g_line.push_back(c);
}

}  // namespace

unsigned long millis() { return static_cast<uint32_t>(pchost::nowUs() / 1000); }

HardwareSerial Serial;

void HardwareSerial::begin(unsigned long) {}

size_t HardwareSerial::print(const char* text) {
    if (text == nullptr) return 0;
    size_t n = 0;
    for (; text[n] != '\0'; ++n) put(text[n]);
    return n;
}

size_t HardwareSerial::print(char c) {
    put(c);
    return 1;
}

size_t HardwareSerial::println(const char* text) {
    const size_t n = print(text);
    put('\r');
    put('\n');
    return n + 2;
}

void HardwareSerial::flush() { std::fflush(stdout); }

int HardwareSerial::available() { return pchost::consoleAvailable(); }

int HardwareSerial::read() { return pchost::consoleRead(); }

esp_reset_reason_t esp_reset_reason() { return static_cast<esp_reset_reason_t>(pchost::resetReason()); }
