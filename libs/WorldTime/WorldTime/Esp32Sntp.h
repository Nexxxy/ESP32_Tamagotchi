// ESP32 adapter: NtpSource over the SNTP client of the IDF (lwip, esp_sntp.h). The caller must hold a network connection
// when fetch() is called (also when it runs inside Clock::syncFromNtp()). Note: SNTP also sets the system time of the IDF.
//
// fetch() blocks the calling task until the answer arrives or the timeout is over (polls every 100 ms with
// vTaskDelay). The SNTP client is started for the query and stopped again afterwards.
#pragma once

#include <WorldTime/Sources.h>

namespace worldtime {

class Esp32Sntp final : public NtpSource {
public:
    // The server names are not copied: pass string literals (the IDF keeps the pointers). server1 may be null.
    explicit Esp32Sntp(const char* server0 = "pool.ntp.org", const char* server1 = "time.google.com") : server0_(server0), server1_(server1) {}

    NtpResult fetch(uint32_t timeoutMs, Seconds& utc) override;

private:
    const char* server0_;
    const char* server1_;
};

}  // namespace worldtime
