/*
 * Link-Smoke fuer das SDK ohne Arduino-Core (//libs/pIO-IDF:sdk_smoke).
 * Liefert nur app_main (sonst vom Core, cores/esp32/main.cpp). Stubs sind nicht
 * noetig: Die --wrap-Ziele (__wrap_esp_log_write, __wrap_esp_log_writev,
 * __wrap_log_printf, __wrap_longjmp) stecken im SDK selbst (libesp_diagnostics.a,
 * libesp_rom.a); log_printfv aus dem Core braucht erst, wer log_printf aufruft.
 */
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

void app_main(void)
{
    printf("sdk_smoke\n");
    vTaskDelay(1);
}
