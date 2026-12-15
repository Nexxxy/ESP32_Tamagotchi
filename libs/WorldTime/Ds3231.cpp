#include <WorldTime/Ds3231.h>

#include <driver/i2c.h>
#include <freertos/FreeRTOS.h>

namespace worldtime {

namespace {

constexpr uint8_t kRegTime = 0x00;     // seconds, minutes, hours, weekday, date, month/century, year
constexpr uint8_t kRegControl = 0x0E;  // bit 7 EOSC (oscillator off on battery)
constexpr uint8_t kRegStatus = 0x0F;   // bit 7 OSF (oscillator stopped)
constexpr uint8_t kOsf = 0x80;
constexpr uint8_t kEosc = 0x80;

uint8_t fromBcd(uint8_t v) { return static_cast<uint8_t>((v >> 4) * 10 + (v & 0x0F)); }

uint8_t toBcd(unsigned v) { return static_cast<uint8_t>(((v / 10) << 4) | (v % 10)); }

bool bcdOk(uint8_t v) { return (v >> 4) <= 9 && (v & 0x0F) <= 9; }

TickType_t ticks(uint32_t ms) {
    TickType_t t = ms / portTICK_PERIOD_MS;
    return t == 0 ? 1 : t;
}

}  // namespace

bool Ds3231::begin() {
    if (begun_) return true;
    if (failed_) return false;
    i2c_config_t conf = {};
    conf.mode = I2C_MODE_MASTER;
    conf.sda_io_num = cfg_.sdaPin;
    conf.scl_io_num = cfg_.sclPin;
    conf.sda_pullup_en = cfg_.internalPullups ? GPIO_PULLUP_ENABLE : GPIO_PULLUP_DISABLE;
    conf.scl_pullup_en = cfg_.internalPullups ? GPIO_PULLUP_ENABLE : GPIO_PULLUP_DISABLE;
    conf.master.clk_speed = cfg_.speedHz;
    const i2c_port_t port = static_cast<i2c_port_t>(cfg_.port);
    if (i2c_param_config(port, &conf) != ESP_OK || i2c_driver_install(port, I2C_MODE_MASTER, 0, 0, 0) != ESP_OK) {
        failed_ = true;
        return false;
    }
    begun_ = true;
    return true;
}

bool Ds3231::readRegs(uint8_t reg, uint8_t* buf, size_t len) {
    if (!begin()) return false;
    return i2c_master_write_read_device(static_cast<i2c_port_t>(cfg_.port), cfg_.address, &reg, 1, buf, len, ticks(cfg_.timeoutMs)) == ESP_OK;
}

bool Ds3231::writeRegs(uint8_t reg, const uint8_t* buf, size_t len) {
    if (!begin() || len > 16) return false;
    uint8_t frame[17];
    frame[0] = reg;
    for (size_t i = 0; i < len; ++i) frame[1 + i] = buf[i];
    return i2c_master_write_to_device(static_cast<i2c_port_t>(cfg_.port), cfg_.address, frame, len + 1, ticks(cfg_.timeoutMs)) == ESP_OK;
}

bool Ds3231::probe() {
    uint8_t status = 0;
    return readRegs(kRegStatus, &status, 1);
}

RtcState Ds3231::read(Seconds& utc) {
    uint8_t r[16];
    if (!readRegs(kRegTime, r, sizeof(r))) return RtcState::Absent;

    const bool osf = (r[kRegStatus] & kOsf) != 0;
    if (!bcdOk(r[0]) || !bcdOk(r[1]) || !bcdOk(r[2] & 0x3F) || !bcdOk(r[4]) || !bcdOk(r[5] & 0x1F) || !bcdOk(r[6])) return RtcState::Invalid;

    DateTime dt;
    dt.second = fromBcd(r[0] & 0x7F);
    dt.minute = fromBcd(r[1] & 0x7F);
    if (r[2] & 0x40) {  // 12 hour mode: bit 5 = PM
        dt.hour = static_cast<uint8_t>(fromBcd(r[2] & 0x1F) % 12 + ((r[2] & 0x20) ? 12 : 0));
    } else {
        dt.hour = fromBcd(r[2] & 0x3F);
    }
    dt.day = fromBcd(r[4] & 0x3F);
    dt.month = fromBcd(r[5] & 0x1F);
    dt.year = 2000 + fromBcd(r[6]) + ((r[5] & 0x80) ? 100 : 0);  // bit 7 of the month register = century
    if (!isValid(dt)) return RtcState::Invalid;

    utc = toSeconds(dt);
    return osf ? RtcState::Invalid : RtcState::Valid;
}

bool Ds3231::write(Seconds utc) {
    const DateTime dt = fromSeconds(utc);
    if (dt.year < 2000 || dt.year > 2099) return false;

    // Make sure the oscillator runs on battery (EOSC = 0), keep the other control bits.
    uint8_t control = 0;
    if (!readRegs(kRegControl, &control, 1)) return false;
    if (control & kEosc) {
        control = static_cast<uint8_t>(control & ~kEosc);
        if (!writeRegs(kRegControl, &control, 1)) return false;
    }

    uint8_t t[7];
    t[0] = toBcd(dt.second);
    t[1] = toBcd(dt.minute);
    t[2] = toBcd(dt.hour);  // bit 6 = 0: 24 hour mode
    t[3] = static_cast<uint8_t>(dt.weekday + 1);  // 1..7
    t[4] = toBcd(dt.day);
    t[5] = toBcd(dt.month);  // century bit 0: 2000..2099
    t[6] = toBcd(static_cast<unsigned>(dt.year - 2000));
    if (!writeRegs(kRegTime, t, sizeof(t))) return false;

    // Clear OSF, then check it by reading back.
    uint8_t status = 0;
    if (!readRegs(kRegStatus, &status, 1)) return false;
    status = static_cast<uint8_t>(status & ~kOsf);
    if (!writeRegs(kRegStatus, &status, 1)) return false;
    if (!readRegs(kRegStatus, &status, 1)) return false;
    return (status & kOsf) == 0;
}

}  // namespace worldtime
