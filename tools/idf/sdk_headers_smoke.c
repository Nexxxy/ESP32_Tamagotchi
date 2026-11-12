/*
 * Header-Smoke fuer das SDK (//libs/pIO-IDF:sdk_headers_smoke).
 * Bindet typische IDF-/FreeRTOS-Header ein, nur mit den -I-Pfaden des SDK und den
 * Compile-Flags der Toolchain (keine -D aus dem SDK-Paket).
 */
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_wifi.h"
#include "lwip/sockets.h"
#include "mbedtls/ssl.h"

int sdk_headers_smoke(void)
{
    return (int)sizeof(TaskHandle_t) + (int)GPIO_NUM_2 + (int)sizeof(wifi_config_t) +
           (int)sizeof(struct sockaddr_in) + (int)sizeof(mbedtls_ssl_context) + (int)ESP_LOG_INFO;
}
