#include "src/hal/power.h"

#include <Arduino.h>
#include <driver/gpio.h>
#include <driver/uart.h>
#include <esp_sleep.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <Log/Log.h>

#include "src/hal/buttons.h"

namespace power {

namespace {

constexpr uart_port_t kWakeUart = UART_NUM_0;  // the serial port of the console (Serial)
constexpr int kUartWakeEdges = 3;              // RX edges that wake the chip (IDF minimum is 3)

WakeCause causeOf(esp_sleep_wakeup_cause_t cause) {
    switch (cause) {
        case ESP_SLEEP_WAKEUP_GPIO: return WakeCause::Button;
        case ESP_SLEEP_WAKEUP_UART: return WakeCause::Uart;
        case ESP_SLEEP_WAKEUP_TIMER: return WakeCause::Timer;
        default: return WakeCause::Other;
    }
}

void logIfFailed(esp_err_t err, const char* what) {
    if (err != ESP_OK) Log::warn << "power: " << what << " failed: " << esp_err_to_name(err) << Log::endd;
}

}  // namespace

void idle(uint32_t ms) {
    if (ms > kMaxIdleMs) ms = kMaxIdleMs;
    const TickType_t ticks = pdMS_TO_TICKS(ms);
    if (ticks == 0) {
        taskYIELD();
    } else {
        vTaskDelay(ticks);
    }
}

const char* wakeCauseName(WakeCause cause) {
    switch (cause) {
        case WakeCause::Button: return "button";
        case WakeCause::Uart: return "uart";
        case WakeCause::Timer: return "timer";
        case WakeCause::Other: return "other";
    }
    return "other";
}

WakeCause lightSleep(uint32_t maxMs) {
    if (maxMs == 0) return WakeCause::Timer;  // a waking timer is due already
    Serial.flush();                           // the sleep must not cut the last log line

    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
    if (maxMs != kNoTimer) logIfFailed(esp_sleep_enable_timer_wakeup(static_cast<uint64_t>(maxMs) * 1000ULL), "timer wakeup");
    for (int i = 0; i < buttons::kCount; ++i) {
        logIfFailed(gpio_wakeup_enable(static_cast<gpio_num_t>(buttons::pin(static_cast<buttons::Button>(i))), GPIO_INTR_LOW_LEVEL), "gpio wakeup");
    }
    logIfFailed(esp_sleep_enable_gpio_wakeup(), "enable gpio wakeup");
    logIfFailed(uart_set_wakeup_threshold(kWakeUart, kUartWakeEdges), "uart wakeup threshold");
    logIfFailed(esp_sleep_enable_uart_wakeup(kWakeUart), "enable uart wakeup");

    const esp_err_t err = esp_light_sleep_start();  // returns after the wake
    const esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();

    for (int i = 0; i < buttons::kCount; ++i) {
        gpio_wakeup_disable(static_cast<gpio_num_t>(buttons::pin(static_cast<buttons::Button>(i))));
    }
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);

    if (err != ESP_OK) {  // e.g. a wake source was already active: the sleep did not start
        Log::warn << "power: light sleep did not start: " << esp_err_to_name(err) << Log::endd;
        return WakeCause::Other;  // the cause of an earlier sleep may still be stored: do not trust it
    }
    return causeOf(cause);
}

}  // namespace power
