#include <WorldTime/Esp32SystemTime.h>

#include <sys/time.h>

#include <esp_system.h>

namespace worldtime {

bool Esp32SystemTime::get(Seconds& utc) {
    if (esp_reset_reason() == ESP_RST_POWERON) return false;
    struct timeval tv = {};
    if (gettimeofday(&tv, nullptr) != 0) return false;
    utc = static_cast<Seconds>(tv.tv_sec);
    return true;
}

void Esp32SystemTime::set(Seconds utc) {
    struct timeval tv = {};
    tv.tv_sec = static_cast<time_t>(utc);
    tv.tv_usec = 0;
    settimeofday(&tv, nullptr);
}

}  // namespace worldtime
