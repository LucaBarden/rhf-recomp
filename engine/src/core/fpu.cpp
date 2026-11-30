#include "wp/cpu.h"

namespace wp {

#if defined(__x86_64__) || defined(__i386__)

bool g_hardware_fma = __builtin_cpu_supports("fma");

__attribute__((target("fma"))) double hardware_fma(double a, double b, double c) {
    return __builtin_fma(a, b, c);
}

#else

// Every ARMv8 (AArch64) core has fused multiply-add, so __builtin_fma is a single fmadd instruction there.
bool g_hardware_fma = true;

double hardware_fma(double a, double b, double c) {
    return __builtin_fma(a, b, c);
}

#endif

}
