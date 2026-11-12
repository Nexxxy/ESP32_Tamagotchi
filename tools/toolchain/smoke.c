/* Smoke-Test der Xtensa-Toolchain: C-Quelle (System-Header + eigener Header). */
#include <string.h>

#include "tools/toolchain/smoke.h"

uint32_t smoke_c_sum(const uint8_t *data, uint32_t len)
{
    uint32_t sum = 0;
    uint32_t i;
    for (i = 0; i < len; i++) {
        sum += data[i];
    }
    return sum + (uint32_t)strlen("xtensa");
}
