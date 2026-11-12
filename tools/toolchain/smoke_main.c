/* Link-Smoke-Test ohne SDK: eigener Einstiegspunkt, keine Startdateien/Bibliotheken. */
#include "tools/toolchain/smoke.h"

static const uint8_t smoke_data[4] = {1, 2, 3, 4};

uint32_t smoke_entry(void)
{
    return smoke_cpp_scale(smoke_c_sum(smoke_data, 4));
}
