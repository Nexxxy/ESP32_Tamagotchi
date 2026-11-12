// Smoke-Test fuer den Arduino-Core als Abhaengigkeit (//libs/arduino_esp32:core_smoke, T6).
// Kompiliert wie eigener Code (src/...), der den Core einbindet, und prueft dabei:
//  - die 16 Board-Defines kommen an, ARDUINO_CORE_BUILD nicht (gilt nur fuer den Core);
//  - die String-Defines tragen ihre Anfuehrungszeichen (Vergleich als String-Literal);
//  - mbedtls nimmt die IDF-Konfiguration: MBEDTLS_CONFIG_FILE = "mbedtls/esp_config.h";
//    ohne das Define griffe mbedtls/config.h (Upstream-Standard), dort fehlen
//    MBEDTLS_ENTROPY_HARDWARE_ALT und MBEDTLS_PLATFORM_MEMORY;
//  - __FILE__ (Strings im Objekt, mit strings pruefen): diese Datei bleibt relativ
//    ("tools/idf/arduino_core_smoke.cpp", passt auf keinen -fmacro-prefix-map-Praefix),
//    der SDK-Header hal/gpio_ll.h erscheint mit PlatformIO-Pfad
//    ("/<Framework>/tools/sdk/esp32/include/hal/esp32/include/hal/gpio_ll.h", der
//    fuehrende "/" stammt aus __FILENAME__ in newlib/platform_include/assert.h).
#include <Arduino.h>
#include <assert.h>

#include "hal/gpio_ll.h"
#include "mbedtls/ssl.h"

#ifdef ARDUINO_CORE_BUILD
#error "ARDUINO_CORE_BUILD darf nur fuer den Core gelten, nicht fuer Abhaengige"
#endif

#if !defined(ARDUINO_NodeMCU_32S) || !defined(HAVE_CONFIG_H) || !defined(UNITY_INCLUDE_CONFIG_H) || \
    !defined(WITH_POSIX) || !defined(_GNU_SOURCE) || !defined(ESP_PLATFORM) ||                     \
    !defined(_POSIX_READER_WRITER_LOCKS) || !defined(ARDUINO_ARCH_ESP32) || !defined(ESP32) ||     \
    !defined(ARDUINO_PARTITION_default)
#error "Board-Defines fehlen"
#endif

#if (ARDUINO != 10812) || (F_CPU != 240000000L)
#error "ARDUINO oder F_CPU falsch"
#endif

#if !defined(MBEDTLS_ENTROPY_HARDWARE_ALT) || !defined(MBEDTLS_PLATFORM_MEMORY)
#error "mbedtls: IDF-Konfiguration (mbedtls/esp_config.h) greift nicht"
#endif

constexpr bool t6_streq(const char *a, const char *b) {
    return (*a == *b) && ((*a == '\0') || t6_streq(a + 1, b + 1));
}

static_assert(t6_streq(MBEDTLS_CONFIG_FILE, "mbedtls/esp_config.h"), "MBEDTLS_CONFIG_FILE");
static_assert(t6_streq(IDF_VER, "v4.4.7-dirty"), "IDF_VER");
static_assert(t6_streq(ARDUINO_VARIANT, "nodemcu-32s"), "ARDUINO_VARIANT");
static_assert(t6_streq(ARDUINO_BOARD, "NodeMCU-32S"), "ARDUINO_BOARD");

extern "C" const char *t6_smoke_file(void) {
    return __FILE__;
}

extern "C" void t6_smoke_assert(int x) {
    assert(x > 0);
}

// Registeradresse zur Laufzeit: die assert()-Pruefung in REG_WRITE bleibt im Objekt.
extern "C" void t6_smoke_gpio(uint32_t mux_reg) {
    gpio_ll_iomux_func_sel(mux_reg, 2);
}
