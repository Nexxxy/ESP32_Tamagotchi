// Hallo-Welt fuer den PC-Compiler (MSYS2-GCC, Host-Toolchain @host_gcc).
// Prueft Compiler, Standardbibliothek und statisches Linken:
//   bz run //tools/sim:hello
// Laeuft auch ohne MSYS2 im PATH (statisch gelinkt).

#include <cstdio>
#include <numeric>
#include <string>
#include <vector>

int main() {
    std::vector<int> values(10);
    std::iota(values.begin(), values.end(), 1);
    const int sum = std::accumulate(values.begin(), values.end(), 0);

    const std::string compiler = "GCC " __VERSION__;
    std::printf("Hallo vom PC-Compiler: %s, C++ %ld\n", compiler.c_str(), static_cast<long>(__cplusplus));
    std::printf("Summe 1..10 per std::vector: %d\n", sum);
    return sum == 55 ? 0 : 1;
}
