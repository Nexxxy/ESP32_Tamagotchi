#include <WorldTime/Esp32Sntp.h>

#include <sys/time.h>

#include <esp_sntp.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

namespace worldtime {

NtpResult Esp32Sntp::fetch(uint32_t timeoutMs, Seconds& utc) {
    if (esp_sntp_enabled()) esp_sntp_stop();
    esp_sntp_setoperatingmode(ESP_SNTP_OPMODE_POLL);
    esp_sntp_setservername(0, server0_);
    if (server1_ != nullptr) esp_sntp_setservername(1, server1_);
    sntp_set_sync_mode(SNTP_SYNC_MODE_IMMED);
    sntp_set_sync_status(SNTP_SYNC_STATUS_RESET);
    esp_sntp_init();

    const int64_t deadlineUs = esp_timer_get_time() + static_cast<int64_t>(timeoutMs) * 1000;
    bool done = false;
    while (esp_timer_get_time() < deadlineUs) {
        if (sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED) {
            done = true;
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    esp_sntp_stop();
    if (!done) return NtpResult::Timeout;

    struct timeval tv = {};
    if (gettimeofday(&tv, nullptr) != 0) return NtpResult::Error;
    utc = static_cast<Seconds>(tv.tv_sec);
    return NtpResult::Ok;
}

}  // namespace worldtime
