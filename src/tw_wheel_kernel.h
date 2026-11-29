/* The tonewheel step, written once for one wheel (ML_W 1, generator.c) and
 * for eight (ML_W 8, generator_lanes.c). Both widths perform the float
 * operations of the pre-lane wheel_tick in the same order, unfused, so each
 * wheel gets the same bits from either engine (docs/organ-perf-plan.md P2).
 * Include once per translation unit, after defining ML_W. */
#ifndef TW_WHEEL_KERNEL_H
#define TW_WHEEL_KERNEL_H

#include "tonewheel.h"

/* The vector engine (generator_lanes.c). tw_generator_lanes_step advances
 * every wheel lane of g and writes each wheel's keyed, percussion and leak
 * product to tk, tp and tl; the caller sums them in wheel order. */
bool tw_generator_lanes_supported(void);
void tw_generator_lanes_step(tw_generator *g, float c, float tk[TW_WHEEL_LANES],
                             float tp[TW_WHEEL_LANES], float tl[TW_WHEEL_LANES]);

#include "lane_ops.h"

/* tw_sin_turns, lane by lane: the same fold and the same unfused Horner
 * steps (Mamut's ml_sin_turns fuses, so it is not this function). */
static inline ml_f tw_ml_sin_turns(ml_f p) {
    ml_f t = ml_if(p < 0.25f, p, ml_if(p < 0.75f, 0.5f - p, p - 1.0f));
    ml_f s = t * t;
    return t * (6.28318531f + s * (-41.3417022f + s * (81.6052493f
             + s * (-76.7058597f + s * 42.0586939f))));
}

static inline ml_f tw_ml_wrap(ml_f p) {
    return p - ml_if(p >= 1.0f, 1.0f, 0.0f);
}

typedef struct {
    ml_f keyed, perc, leak;
} tw_wheel_terms;

/* Wheels i .. i + ML_W - 1, one sample. Constants and model:
 * docs/constants.md sections 7, 8 and 11-13. */
[[gnu::always_inline]] static inline tw_wheel_terms
tw_wheel_step(tw_generator *g, int i, float c) {
    ml_f p = tw_ml_wrap(ml_load(&g->phase[i]) + ml_load(&g->step[i]));
    ml_store(&g->phase[i], p);
    ml_f raw = tw_ml_sin_turns(p);

    /* tooth profile: exact 2nd and 3rd harmonics of the wheel's phase */
    ml_f p2 = tw_ml_wrap(p + p);
    ml_f p3 = tw_ml_wrap(p2 + p);
    ml_f emf = raw + ml_load(&g->t2[i]) * tw_ml_sin_turns(p2)
             + ml_load(&g->t3[i]) * tw_ml_sin_turns(p3);

    /* motion AM at the wheel's own rotation rate */
    ml_f rp = tw_ml_wrap(ml_load(&g->rev_phase[i]) + ml_load(&g->rev_step[i]));
    ml_store(&g->rev_phase[i], rp);
    emf = emf * (1.0f + ml_load(&g->am_g[i]) * tw_ml_sin_turns(rp));

    /* pickup nonlinearity, static term removed at the source */
    ml_f e2 = emf * emf;
    emf = emf - g->pk2 * (e2 - 0.5f) + g->pk3 * e2 * emf;

    ml_f w = emf * ml_load(&g->level[i]);

    /* contact gain chase: the click; snaps keep decays out of denormals */
    ml_f kt = ml_load(&g->keyed_target[i]);
    ml_f kg0 = ml_load(&g->keyed_gain[i]);
    ml_f kg = kg0 + c * (kt - kg0);
    kg = ml_if(ml_abs(kg - kt) < 1e-9f, kt, kg);
    ml_store(&g->keyed_gain[i], kg);

    /* percussion: perc_target decays on its own pole, perc_gain chases it */
    ml_f pt0 = ml_load(&g->perc_target[i]);
    ml_f pt = pt0 - g->perc_smooth * pt0;
    pt = ml_if(ml_abs(pt) < 1e-9f, 0.0f, pt);
    ml_store(&g->perc_target[i], pt);
    ml_f pg0 = ml_load(&g->perc_gain[i]);
    ml_f pg = pg0 + c * (pt - pg0);
    pg = ml_if(ml_abs(pg - pt) < 1e-9f, pt, pg);
    ml_store(&g->perc_gain[i], pg);

    return (tw_wheel_terms){ w * kg, w * pg, w * ml_load(&g->leak_gain[i]) };
}

#endif
