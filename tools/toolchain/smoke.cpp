// Smoke-Test der Xtensa-Toolchain: C++-Quelle (libstdc++-Header + eigener Header).
#include <cstdint>
#include <type_traits>

#include "tools/toolchain/smoke.h"

namespace {

class Scaler {
public:
    explicit Scaler(uint32_t factor) : factor_(factor) {}
    uint32_t apply(uint32_t value) const { return value * factor_; }

private:
    uint32_t factor_;
};

static_assert(std::is_same<uint32_t, std::uint32_t>::value, "uint32_t");

}  // namespace

extern "C" uint32_t smoke_cpp_scale(uint32_t value)
{
    const Scaler scaler(3);
    return scaler.apply(value);
}
