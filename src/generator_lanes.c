/* tonewheel91 generator, eight wheels per AVX2 vector (docs/organ-perf-plan.md
 * P2). Same bits per wheel as the one-wheel engine in generator.c.
 * Freestanding: the CPU check uses cpuid and xgetbv inline, no symbols. */
#define ML_W 8
#include "tw_wheel_kernel.h"

#include <cpuid.h>

bool tw_generator_lanes_supported(void) {
    unsigned a = 0, b = 0, c = 0, d = 0;
    if (!__get_cpuid(1, &a, &b, &c, &d)) return false;
    if (!(c & bit_OSXSAVE) || !(c & bit_AVX) || !(c & bit_FMA)) return false;
    unsigned xcr0 = 0, xcr0_high = 0;
    __asm__ volatile("xgetbv" : "=a"(xcr0), "=d"(xcr0_high) : "c"(0));
    (void)xcr0_high;
    if ((xcr0 & 6u) != 6u) return false; /* OS saves XMM and YMM */
    if (!__get_cpuid_count(7, 0, &a, &b, &c, &d)) return false;
    return (b & bit_AVX2) != 0;
}

void tw_generator_lanes_step(tw_generator *g, float c, float tk[TW_WHEEL_LANES],
                             float tp[TW_WHEEL_LANES], float tl[TW_WHEEL_LANES]) {
    for (int i = 0; i < TW_WHEEL_LANES; i += ML_W) {
        tw_wheel_terms t = tw_wheel_step(g, i, c);
        ml_store(&tk[i], t.keyed);
        ml_store(&tp[i], t.perc);
        ml_store(&tl[i], t.leak);
    }
}
