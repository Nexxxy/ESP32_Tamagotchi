/* Smoke-Test der Xtensa-Toolchain (//tools/toolchain:smoke). */
#ifndef SMOKE_H
#define SMOKE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

uint32_t smoke_c_sum(const uint8_t *data, uint32_t len);
uint32_t smoke_cpp_scale(uint32_t value);

#ifdef __cplusplus
}
#endif

#endif /* SMOKE_H */
