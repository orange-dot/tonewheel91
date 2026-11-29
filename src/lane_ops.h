/* Lane width shared by the organ and Mamut Analog lane code. Code written
 * against this header runs one element (ML_W 1: float, bool) or eight per
 * AVX2 vector (ML_W 8) and performs the same float operations either way,
 * so the two widths give the same bits for each element.
 *
 * Arithmetic is ordinary C: + - * / work on ml_f at both widths, and a float
 * operand is broadcast at width 8. Comparisons give an ml_m mask (bool, or
 * all-ones/zero int32 lanes); masks combine with & and |. What C cannot spell
 * the same way at both widths is named here:
 *
 *   ml_if(m, a, b)    m ? a : b, lane by lane
 *   ml_keep(m, a)     m ? a : +0
 *   ml_any, ml_all    whether some or every lane of a mask is set
 *   ml_fmadd          a b + c, fused (only where the scalar contract fuses)
 *   ml_load, ml_store one row of ML_W floats
 *   ml_trunc, ml_int_to_f, ML_INT, ml_ifi   int32 lanes
 *
 * ma_lane_ops.h adds the Mamut-only operations. Include once per
 * translation unit, after defining ML_W. */
#ifndef LANE_OPS_H
#define LANE_OPS_H

#include "tonewheel.h"

#if !defined(ML_W)
#error "define ML_W (1 or 8) before including lane_ops.h"
#endif

#if ML_W == 1

typedef float ml_f;
typedef bool ml_m;
typedef int32_t ml_int;

#define ML(x) (x)
#define ML_TRUE true
#define ML_FALSE false

static inline ml_f ml_if(ml_m m, ml_f a, ml_f b) { return m ? a : b; }
static inline ml_f ml_keep(ml_m m, ml_f a) { return m ? a : 0.0f; }
static inline ml_int ml_ifi(ml_m m, ml_int a, ml_int b) { return m ? a : b; }
static inline ml_m ml_not(ml_m m) { return !m; }
static inline bool ml_any(ml_m m) { return m; }
static inline bool ml_all(ml_m m) { return m; }
static inline ml_f ml_fmadd(ml_f a, ml_f b, ml_f c) { return __builtin_fmaf(a, b, c); }
static inline ml_f ml_fnmadd(ml_f a, ml_f b, ml_f c) { return __builtin_fmaf(-a, b, c); }
static inline ml_f ml_abs(ml_f x) { return tw_fabsf(x); }
static inline ml_f ml_load(const float *row) { return *row; }
static inline void ml_store(float *row, ml_f x) { *row = x; }
#define ML_INT(x) ((int32_t)(x))
static inline ml_int ml_trunc(ml_f x) { return (int32_t)x; }
static inline ml_f ml_int_to_f(ml_int i) { return (float)i; }

#elif ML_W == 8

#if !defined(__AVX2__) || !defined(__FMA__)
#error "the vector lanes need AVX2 and FMA (x86-64: -march=x86-64-v3)"
#endif
#include <immintrin.h>

typedef __m256 ml_f;
typedef __m256i ml_i;                            /* raw 256-bit integer */
typedef int32_t ml_v8i __attribute__((vector_size(32)));
typedef ml_v8i ml_m;                             /* 0 or -1 per lane */
typedef ml_v8i ml_int;

static inline ml_f ml_splat(float x) { return _mm256_set1_ps(x); }
static inline ml_f ml_same(ml_f x) { return x; }
/* A float or an ml_f, as an ml_f. */
#define ML(x) _Generic((x), float: ml_splat, default: ml_same)(x)
#define ML_TRUE ((ml_m){} == 0)
#define ML_FALSE ((ml_m){})

static inline ml_f ml_if_(ml_m m, ml_f a, ml_f b) {
    return _mm256_blendv_ps(b, a, _mm256_castsi256_ps((ml_i)m));
}
#define ml_if(m, a, b) ml_if_((m), ML(a), ML(b))
static inline ml_f ml_keep(ml_m m, ml_f a) {
    return _mm256_and_ps(_mm256_castsi256_ps((ml_i)m), a);
}
static inline ml_int ml_ifi(ml_m m, ml_int a, ml_int b) {
    return (ml_int)_mm256_blendv_epi8((ml_i)b, (ml_i)a, (ml_i)m);
}
static inline ml_m ml_not(ml_m m) { return ~m; }
static inline bool ml_any_m(ml_m m) { return !_mm256_testz_si256((ml_i)m, (ml_i)m); }
static inline bool ml_any_ps(ml_f m) { return !_mm256_testz_ps(m, m); }
/* Masks from the older lane code are __m256; both kinds are accepted. */
#define ml_any(m) _Generic((m), ml_m: ml_any_m, default: ml_any_ps)(m)
static inline bool ml_all(ml_m m) { return _mm256_testc_si256((ml_i)m, (ml_i)ML_TRUE); }
#define ml_fmadd(a, b, c) _mm256_fmadd_ps(ML(a), ML(b), ML(c))     /* ma_fmadd */
#define ml_fnmadd(a, b, c) _mm256_fnmadd_ps(ML(a), ML(b), ML(c))   /* ma_fnmadd */
static inline ml_f ml_abs(ml_f x) {
    return _mm256_and_ps(x, _mm256_castsi256_ps(_mm256_set1_epi32(0x7fffffff)));
}
static inline ml_f ml_load(const float *row) { return _mm256_loadu_ps(row); }
static inline void ml_store(float *row, ml_f x) { _mm256_storeu_ps(row, x); }
#define ML_INT(x) ((ml_int){} + (x))
static inline ml_int ml_trunc(ml_f x) { return (ml_int)_mm256_cvttps_epi32(x); }
static inline ml_f ml_int_to_f(ml_int i) { return _mm256_cvtepi32_ps((ml_i)i); }

#else
#error "ML_W must be 1 or 8"
#endif

#endif
