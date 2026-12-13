#include "src/hal/power.h"

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

namespace power {

void idle(uint32_t ms) {
    if (ms > kMaxIdleMs) ms = kMaxIdleMs;
    const TickType_t ticks = pdMS_TO_TICKS(ms);
    if (ticks == 0) {
        taskYIELD();
    } else {
        vTaskDelay(ticks);
    }
}

}  // namespace power
