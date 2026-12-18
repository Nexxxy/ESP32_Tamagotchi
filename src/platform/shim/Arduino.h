// Minimal stand-in for the Arduino core on the PC (simulator only): just what the logger NexLogMonitor (libs/NexLogMonitor, compiled
// unchanged for the PC with __ESP32__) needs: String, millis() and Serial. Serial writes to stdout (the log lines of the simulator)
// and reads from the console queue of src/platform/pchost.h. Not for the firmware: the real Arduino.h comes from the vendored core.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

unsigned long millis();

class String {
public:
    String() = default;
    String(const char* s) : s_(s != nullptr ? s : "") {}
    String(int v) : s_(std::to_string(v)) {}
    String(unsigned int v) : s_(std::to_string(v)) {}
    String(long v) : s_(std::to_string(v)) {}
    String(unsigned long v) : s_(std::to_string(v)) {}
    String(long long v) : s_(std::to_string(v)) {}
    String(unsigned long long v) : s_(std::to_string(v)) {}
    String(float v) : s_(fmt(v)) {}
    String(double v) : s_(fmt(v)) {}

    String& operator=(const char* s) {
        s_ = s != nullptr ? s : "";
        return *this;
    }
    bool concat(const char* s) {
        s_ += s != nullptr ? s : "";
        return true;
    }
    bool concat(int v) {
        s_ += std::to_string(v);
        return true;
    }
    const char* c_str() const { return s_.c_str(); }

private:
    static std::string fmt(double v) {
        char buf[48];
        std::snprintf(buf, sizeof(buf), "%.2f", v);  // like the Arduino String: two decimals
        return buf;
    }
    std::string s_;
};

class HardwareSerial {
public:
    void begin(unsigned long baud);
    size_t print(const char* text);
    size_t print(char c);
    size_t println(const char* text = "");
    void flush();
    int available();
    int read();
};

extern HardwareSerial Serial;
