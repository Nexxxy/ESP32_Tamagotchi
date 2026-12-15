// ESP32 adapter: RtcSource for the DS3231 (I2C, address 0x68) over the I2C driver of the IDF (driver/i2c.h, master
// mode). The pins, port, address and speed come from the user; the driver is installed on first use (or by begin()).
// Times are UTC (the chip just counts; years 2000..2099). Bus errors never crash or hang: every transfer has a short
// timeout and reports Absent / false.
//
// Do not use the same I2C port with the Arduino Wire library at the same time.
#pragma once

#include <cstddef>
#include <cstdint>

#include <WorldTime/Sources.h>

namespace worldtime {

class Ds3231 final : public RtcSource {
public:
    struct Config {
        int port = 0;               // I2C port number (I2C_NUM_0 = 0, I2C_NUM_1 = 1)
        int sdaPin = 21;
        int sclPin = 22;
        uint8_t address = 0x68;
        uint32_t speedHz = 100000;  // bus clock
        uint32_t timeoutMs = 30;    // limit of one bus transfer
        bool internalPullups = true;  // enable the weak internal pull-ups (the module has its own, 4.7 kOhm)
    };

    explicit Ds3231(const Config& config) : cfg_(config) {}

    // Installs the I2C driver (idempotent). False if the driver could not be set up (then every call reports Absent).
    bool begin();
    // True if the chip answers.
    bool probe();

    // Reads the time (burst read of registers 0x00..0x0F). Invalid if the oscillator-stop flag is set or the registers
    // hold no valid date; Absent if the chip does not answer.
    RtcState read(Seconds& utc) override;
    // Writes the time (24 h mode) and clears the oscillator-stop flag; verifies the flag by reading it back. False for
    // years outside 2000..2099 and on any bus error.
    bool write(Seconds utc) override;

private:
    bool readRegs(uint8_t reg, uint8_t* buf, size_t len);
    bool writeRegs(uint8_t reg, const uint8_t* buf, size_t len);

    Config cfg_;
    bool begun_ = false;
    bool failed_ = false;   // driver installation failed; do not retry
};

}  // namespace worldtime
