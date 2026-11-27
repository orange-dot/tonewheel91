/* RK3 gates for the insert rack's modulation bus (docs/ma-rack-plan.md
 * RKD13..RKD20 and RKD36 on): a bus that is off, unrouted or routed at depth
 * zero changes no bit; the sources against their definitions (LFO rate,
 * shapes, edges, sync and transport, the follower's times and its one frame
 * of delay, the note envelope's stages through the pool's keys, the ramped
 * controls and the effective macros); a route's mapping in linear and
 * logarithmic ranges, after the smoother and frame by frame; sums, clamps,
 * routes into the mix and into the sources' own settings; routes that come,
 * go and move without a step; spec validation; block against frame; random
 * sweeps. Hosted test: libm only for the referees. */
#define _POSIX_C_SOURCE 200809L
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/ma_internal.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static unsigned checks, failures;
#define CHECK(cond, ...) do { checks++; if (!(cond)) { failures++; \
    printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static ma_rack rack, twin;

static uint64_t hash_frames(const ma_frame *f, size_t n, uint64_t h) {
    return tw_fnv1a64(f, n * sizeof *f, h);
}

static void route(ma_rack_spec *s, unsigned j, ma_mod_source source, uint32_t target, unsigned param, float depth) {
    s->mod.route[j] = (ma_mod_route){ target, (uint8_t)source, (uint8_t)param, depth };
}

static void unit(ma_rack_spec *s, ma_mod_unit u) { ma_mod_unit_init(&s->mod.unit[u], u); }

static void start(ma_rack *r, const ma_rack_spec *spec, float rate) {
    ma_rack_init(r, rate);
    CHECK(ma_rack_apply(r, spec), "the spec applies");
    ma_rack_settle(r);
}

static float tick0(ma_rack *r, ma_mod_source source) {
    (void)ma_rack_tick(r, (ma_frame){ 0, 0 });
    return r->mod.value[source];
}

/* --- exact bypass (RKD18) -------------------------------------------------- */

enum { POOL_FRAMES = 48000, BLOCK = 128 };
static ma_voice_pool pool;
static ma_frame frames[POOL_FRAMES];

/* Tepih-style chord through a pool with `spec` in its rack; mode 0 renders
 * blocks on the vector engine, 1 on the scalar engine, 2 frame by frame. */
static uint64_t render_pool(const ma_patch *patch, const ma_rack_spec *spec, int mode) {
    ma_voice_pool_config config = ma_voice_pool_default_config;
    config.limit = 8;
    config.engine = mode == 1 ? MA_POOL_ENGINE_SCALAR : MA_POOL_ENGINE_AUTO;
    if (!ma_voice_pool_init(&pool, 48000, &config, patch)) return 0;
    ma_rack_init(&rack, 48000);
    if (!ma_rack_apply(&rack, spec)) return 0;
    ma_rack_settle(&rack);
    ma_voice_pool_attach_rack(&pool, &rack);
    static const uint8_t chord[] = { 48, 55, 60, 64 };
    for (unsigned i = 0; i < sizeof chord; i++) (void)ma_voice_pool_note_on(&pool, 0, chord[i], 100);
    for (size_t at = 0; at < POOL_FRAMES; at += BLOCK) {
        if (at == POOL_FRAMES / 2)
            for (unsigned i = 0; i < sizeof chord; i++) (void)ma_voice_pool_note_off(&pool, 0, chord[i], 64);
        if (at == POOL_FRAMES / 4) ma_voice_pool_set_mod_wheel(&pool, 0, .8f);
        if (mode == 2)
            for (size_t i = 0; i < BLOCK; i++) frames[at + i] = ma_voice_pool_tick(&pool);
        else
            ma_voice_pool_render(&pool, frames + at, BLOCK);
    }
    return hash_frames(frames, POOL_FRAMES, 0);
}

/* A chain of five kinds, each doing audible work. */
static ma_rack_spec working_chain(void) {
    ma_rack_spec s = { 0 };
    ma_rack_slot_init(&s.slot[0], MA_RACK_EQ, 1);
    s.slot[0].param[MA_EQ_BAND_COUNT] = 2;
    s.slot[0].param[MA_EQ_BAND(0, MA_EQ_TYPE)] = MA_EQ_LOW_SHELF;
    s.slot[0].param[MA_EQ_BAND(0, MA_EQ_FREQ_HZ)] = 200;
    s.slot[0].param[MA_EQ_BAND(0, MA_EQ_GAIN_DB)] = 4;
    s.slot[0].param[MA_EQ_BAND(1, MA_EQ_FREQ_HZ)] = 2500;
    s.slot[0].param[MA_EQ_BAND(1, MA_EQ_GAIN_DB)] = -3;
    ma_rack_slot_init(&s.slot[1], MA_RACK_SATURATOR, 2);
    ma_rack_slot_init(&s.slot[2], MA_RACK_COMPRESSOR, 3);
    ma_rack_slot_init(&s.slot[3], MA_RACK_DELAY, 4);
    ma_rack_slot_init(&s.slot[4], MA_RACK_UTILITY, 5);
    s.slot[4].param[MA_UTILITY_GAIN_DB] = -2;
    ma_rack_slot_init(&s.slot[5], MA_RACK_REVERB, 6);
    return s;
}

/* Every unit on and a route at depth zero into each block. */
static ma_rack_spec idle_bus(const ma_rack_spec *chain) {
    ma_rack_spec s = *chain;
    for (unsigned u = 0; u < MA_MOD_UNIT_COUNT; u++) unit(&s, (ma_mod_unit)u);
    s.mod.unit[MA_MOD_UNIT_LFO2].param[MA_LFO_SHAPE] = MA_LFO_HOLD;
    route(&s, 0, MA_MOD_LFO1, 1, MA_EQ_BAND(0, MA_EQ_GAIN_DB), 0);
    route(&s, 1, MA_MOD_FOLLOW, 2, MA_SATURATOR_DRIVE, 0);
    route(&s, 2, MA_MOD_NOTEENV, 3, MA_COMPRESSOR_THRESHOLD_DB, 0);
    route(&s, 3, MA_MOD_KNOB1, 4, MA_DELAY_FEEDBACK, 0);
    route(&s, 4, MA_MOD_BLOOM, 5, MA_UTILITY_GAIN_DB, 0);
    route(&s, 5, MA_MOD_WHEEL, 6, MA_MOD_PARAM_MIX, 0);
    route(&s, 6, MA_MOD_LFO2, 1, MA_MOD_PARAM_MIX, 0);
    route(&s, 7, MA_MOD_KNOB2, MA_MOD_ID_LFO1, MA_LFO_RATE_HZ, 0);
    return s;
}

static void test_bypass(void) {
    static const ma_patch *const patches[] = { &ma_patch_tepih, &ma_patch_lead, &ma_patch_granica };
    static const char *const names[] = { "tepih", "lead", "granica" };
    ma_rack_spec chain = working_chain(), none = { 0 };
    for (unsigned p = 0; p < 3; p++) {
        for (int mode = 0; mode < 3; mode++) {
            /* No blocks: units on alone, and with a route into a unit. */
            ma_rack_spec units = none;
            for (unsigned u = 0; u < MA_MOD_UNIT_COUNT; u++) unit(&units, (ma_mod_unit)u);
            ma_rack_spec self = units;
            route(&self, 0, MA_MOD_FOLLOW, MA_MOD_ID_LFO1, MA_LFO_RATE_HZ, .5f);
            uint64_t dry = render_pool(patches[p], &none, mode);
            CHECK(dry && render_pool(patches[p], &units, mode) == dry, "%s mode %d: units alone", names[p], mode);
            CHECK(render_pool(patches[p], &self, mode) == dry, "%s mode %d: a route between sources", names[p], mode);
            /* The working chain: units on, then routes at depth zero. */
            ma_rack_spec on = chain, zero = idle_bus(&chain);
            for (unsigned u = 0; u < MA_MOD_UNIT_COUNT; u++) unit(&on, (ma_mod_unit)u);
            uint64_t wet = render_pool(patches[p], &chain, mode);
            CHECK(wet && wet != dry, "%s mode %d: the chain is audible", names[p], mode);
            CHECK(render_pool(patches[p], &on, mode) == wet, "%s mode %d: chain with units on", names[p], mode);
            CHECK(ma_rack_spec_valid(&zero), "the zero-depth spec is valid");
            CHECK(render_pool(patches[p], &zero, mode) == wet, "%s mode %d: chain with routes at depth 0",
                  names[p], mode);
            CHECK(!rack.mod.active && rack.mod.busy, "depth 0 keeps the bus out of the blocks");
        }
        /* The three ways to render agree with a route at work. */
        ma_rack_spec live = idle_bus(&chain);
        live.mod.route[0].depth = .25f;
        live.mod.route[1].depth = .5f;
        live.mod.route[2].depth = -.3f;
        live.mod.route[4].depth = .2f;
        live.mod.route[5].depth = .6f;
        live.mod.route[7].depth = .3f;
        CHECK(ma_rack_spec_valid(&live), "the live spec is valid");
        uint64_t lanes = render_pool(patches[p], &live, 0);
        uint64_t again = render_pool(patches[p], &live, 0);
        CHECK(lanes != render_pool(patches[p], &chain, 0), "%s: the routes are audible", names[p]);
        CHECK(lanes == again, "%s: two runs agree", names[p]);
        CHECK(lanes == render_pool(patches[p], &live, 1), "%s: vector and scalar engine agree", names[p]);
        CHECK(lanes == render_pool(patches[p], &live, 2), "%s: block and frame render agree", names[p]);
        printf("  modulated chain, %s: %016llx\n", names[p], (unsigned long long)lanes);
    }
}

/* --- LFOs -------------------------------------------------------------------- */

static ma_rack_spec lfo_spec(ma_lfo_shape shape, float rate, unsigned sync) {
    ma_rack_spec s = { 0 };
    unit(&s, MA_MOD_UNIT_LFO1);
    s.mod.unit[0].param[MA_LFO_SHAPE] = shape;
    s.mod.unit[0].param[MA_LFO_RATE_HZ] = rate;
    s.mod.unit[0].param[MA_LFO_SYNC] = (float)sync;
    return s;
}

static void test_lfo(void) {
    static const float rates[] = { 44100, 48000, 96000, 192000 };
    static const float hz[] = { .01f, 1, 7.3f, 40 };
    /* The sine against sin() over ten seconds: rate and phase. */
    for (unsigned r = 0; r < 4; r++)
        for (unsigned k = 0; k < 4; k++) {
            ma_rack_spec s = lfo_spec(MA_LFO_SINE, hz[k], 0);
            start(&rack, &s, rates[r]);
            double worst = 0;
            size_t n = (size_t)(10 * rates[r]);
            for (size_t i = 0; i < n; i++) {
                double want = sin(2 * M_PI * (double)hz[k] * (double)i / (double)rates[r]);
                double error = fabs(tick0(&rack, MA_MOD_LFO1) - want);
                if (error > worst) worst = error;
            }
            CHECK(worst < 2e-4, "sine %.2f Hz at %.0f: worst error %.2e over 10 s", (double)hz[k], (double)rates[r],
                  worst);
        }
    /* Shapes: range, and the largest step a frame. A square's and a hold's
     * step and a saw's return take 2 ms; the triangle has no step at all. */
    for (int shape = MA_LFO_TRIANGLE; shape < MA_LFO_SHAPE_COUNT; shape++) {
        const float fs = 48000, rate = 5;
        ma_rack_spec s = lfo_spec((ma_lfo_shape)shape, rate, 0);
        start(&rack, &s, fs);
        float low = 2, high = -2, step = 0, last = tick0(&rack, MA_MOD_LFO1);
        unsigned levels = 0;
        float held = last;
        for (size_t i = 1; i < 48000 * 4; i++) {
            float v = tick0(&rack, MA_MOD_LFO1);
            if (v < low) low = v;
            if (v > high) high = v;
            if (fabsf(v - last) > step) step = fabsf(v - last);
            if (shape == MA_LFO_HOLD && v == last && v != held) {
                held = v;                /* a new level, reached and held */
                levels++;
            }
            last = v;
        }
        float edge = 2 / (.002f * fs);   /* a full swing in 2 ms */
        if (shape == MA_LFO_TRIANGLE) {
            CHECK(fabsf(low + 1) < 1e-3f && fabsf(high - 1) < 1e-3f, "triangle range %.4f..%.4f", (double)low, (double)high);
            CHECK(step <= 4 * rate / fs * 1.001f, "triangle step %.6f", (double)step);
        } else if (shape == MA_LFO_SAW || shape == MA_LFO_SQUARE) {
            CHECK(fabsf(low + 1) < .03f && fabsf(high - 1) < .03f, "shape %d range %.4f..%.4f", shape, (double)low, (double)high);
            CHECK(step <= edge * 1.001f && step > edge * .9f, "shape %d edge step %.5f (2 ms: %.5f)", shape,
                  (double)step, (double)edge);
        } else if (shape == MA_LFO_HOLD) {
            CHECK(low >= -1 && high < 1 && high - low > .5f, "hold range %.4f..%.4f", (double)low, (double)high);
            CHECK(step <= edge * 1.001f, "hold edge step %.5f", (double)step);
            CHECK(levels >= 18 && levels <= 20, "hold: %u levels in 20 cycles", levels);
        } else {
            CHECK(low >= -1 && high < 1 && high - low > .5f, "random range %.4f..%.4f", (double)low, (double)high);
            CHECK(step <= 2 * 1.5f * rate / fs * 1.001f, "random step %.6f", (double)step);
        }
    }
    /* The random shapes follow the seed. */
    ma_rack_spec s = lfo_spec(MA_LFO_HOLD, 20, 0);
    float first[2][64];
    for (int run = 0; run < 3; run++) {
        start(&rack, &s, 48000);
        ma_rack_set_seed(&rack, run == 2 ? 99 : 7);
        bool same = true, differs = false;
        for (unsigned c = 0; c < 64; c++) {
            for (unsigned i = 0; i < 2399; i++) (void)tick0(&rack, MA_MOD_LFO1);
            float v = tick0(&rack, MA_MOD_LFO1);       /* the end of cycle c */
            if (run == 0) first[0][c] = v;
            same &= v == first[0][c];
            differs |= v != first[0][c];
        }
        if (run == 1) CHECK(same, "one seed, one sequence");
        if (run == 2) CHECK(differs, "another seed, another sequence");
    }
    /* Sync: a quarter note at 120 is 24000 frames at 48 kHz; at 90, 32000.
     * A whole note times eight at 120 is 16 s. */
    s = lfo_spec(MA_LFO_SAW, 1, MA_DELAY_SYNC_4);
    start(&rack, &s, 48000);
    unsigned wraps = 0;
    size_t last_wrap = 0, period = 0;
    float before = tick0(&rack, MA_MOD_LFO1);
    for (size_t i = 1; i < 48000 * 3; i++) {
        float v = tick0(&rack, MA_MOD_LFO1);
        if (before < 0 && v >= 0) {          /* the ramp's way up through zero, once a cycle */
            if (wraps) period = i - last_wrap;
            last_wrap = i;
            wraps++;
        }
        before = v;
    }
    CHECK(wraps == 6 && period == 24000, "1/4 at 120: %u cycles in 3 s, period %zu", wraps, period);
    ma_rack_set_tempo(&rack, 90);
    for (size_t i = 0; i < 64000; i++) (void)tick0(&rack, MA_MOD_LFO1);
    CHECK(fabsf(rack.mod.lfo[0].rate_hz - 1.5f) < 1e-6f, "1/4 at 90 is 1.5 Hz: %.6f", (double)rack.mod.lfo[0].rate_hz);
    CHECK(ma_lfo_sync_beats(MA_LFO_SYNC_8) == 32 && ma_lfo_sync_beats(MA_DELAY_SYNC_8D) == .75f
          && ma_lfo_sync_beats(MA_LFO_SYNC_COUNT) == 0, "sync beats");
    /* Transport start: the synced LFO starts its cycle, the free one runs on. */
    s = lfo_spec(MA_LFO_SINE, 1, MA_DELAY_SYNC_4);
    unit(&s, MA_MOD_UNIT_LFO2);
    start(&rack, &s, 48000);
    for (size_t i = 0; i < 5000; i++) (void)tick0(&rack, MA_MOD_LFO1);
    uint64_t free_phase = rack.mod.lfo[1].phase;
    ma_rack_transport_start(&rack);
    CHECK(rack.mod.lfo[0].phase == 0 && rack.mod.lfo[1].phase == free_phase, "transport start resets the synced phase only");
    CHECK(tick0(&rack, MA_MOD_LFO1) == 0, "the synced sine starts at zero");
    /* RKD18: the LFO has run from the start whenever its route came. */
    ma_rack_spec routed = lfo_spec(MA_LFO_RANDOM, 3, 0);
    ma_rack_slot_init(&routed.slot[0], MA_RACK_UTILITY, 1);
    ma_rack_spec unrouted = routed;
    route(&routed, 0, MA_MOD_LFO1, 1, MA_UTILITY_GAIN_DB, .5f);
    start(&rack, &routed, 48000);
    start(&twin, &unrouted, 48000);
    bool equal = true;
    for (size_t i = 0; i < 40000; i++) {
        if (i == 17000) CHECK(ma_rack_apply(&twin, &routed), "the route comes in mid-render");
        equal &= tick0(&rack, MA_MOD_LFO1) == tick0(&twin, MA_MOD_LFO1);
    }
    CHECK(equal, "an LFO's values do not depend on when its route came");
}

/* --- follower ---------------------------------------------------------------- */

static void test_follow(void) {
    static const float rates[] = { 44100, 48000, 96000, 192000 };
    for (unsigned r = 0; r < 4; r++) {
        float fs = rates[r];
        ma_rack_spec s = { 0 };
        unit(&s, MA_MOD_UNIT_FOLLOW);
        s.mod.unit[MA_MOD_UNIT_FOLLOW].param[MA_FOLLOW_ATTACK_MS] = 10;
        s.mod.unit[MA_MOD_UNIT_FOLLOW].param[MA_FOLLOW_RELEASE_MS] = 100;
        s.mod.unit[MA_MOD_UNIT_FOLLOW].param[MA_FOLLOW_GAIN_DB] = 0;
        start(&rack, &s, fs);
        /* One frame late: the frame that brings the input still reads 0. */
        (void)ma_rack_tick(&rack, (ma_frame){ .5f, -.25f });
        CHECK(rack.mod.value[MA_MOD_FOLLOW] == 0, "the follower is one frame late");
        (void)ma_rack_tick(&rack, (ma_frame){ .5f, -.25f });
        CHECK(rack.mod.value[MA_MOD_FOLLOW] > 0, "and hears it on the next");
        /* Attack: 63 % of .5 after 10 ms. Release: 37 % after 100 ms. */
        size_t attack = (size_t)(.010f * fs), release = (size_t)(.100f * fs);
        for (size_t i = 2; i <= attack; i++) (void)ma_rack_tick(&rack, (ma_frame){ .5f, -.25f });
        float up = rack.mod.value[MA_MOD_FOLLOW];
        CHECK(fabsf(up - .5f * (1 - expf(-1))) < .004f, "attack at %.0f: %.4f after 10 ms", (double)fs, (double)up);
        for (size_t i = 0; i < 20 * attack; i++) (void)ma_rack_tick(&rack, (ma_frame){ -.5f, .25f });
        float top = rack.mod.value[MA_MOD_FOLLOW];
        CHECK(fabsf(top - .5f) < 1e-4f, "the larger channel's magnitude: %.5f", (double)top);
        for (size_t i = 0; i <= release; i++) (void)ma_rack_tick(&rack, (ma_frame){ 0, 0 });
        float down = rack.mod.value[MA_MOD_FOLLOW];
        CHECK(fabsf(down - .5f * expf(-1)) < .004f, "release at %.0f: %.4f after 100 ms", (double)fs, (double)down);
        for (size_t i = 0; i < 60 * release; i++) (void)ma_rack_tick(&rack, (ma_frame){ 0, 0 });
        CHECK(rack.mod.value[MA_MOD_FOLLOW] == 0, "silence brings it back to exactly 0");
    }
    /* The gain: the rack's chord level of -20 dBFS reads 1 at +20 dB, and
     * anything above stays at 1. */
    ma_rack_spec s = { 0 };
    unit(&s, MA_MOD_UNIT_FOLLOW);
    start(&rack, &s, 48000);
    for (size_t i = 0; i < 48000; i++) (void)ma_rack_tick(&rack, (ma_frame){ .05f, .05f });
    CHECK(fabsf(rack.mod.value[MA_MOD_FOLLOW] - .5f) < 1e-3f, "-26 dBFS at +20 dB reads .5: %.4f",
          (double)rack.mod.value[MA_MOD_FOLLOW]);
    for (size_t i = 0; i < 48000; i++) (void)ma_rack_tick(&rack, (ma_frame){ .7f, .7f });
    CHECK(rack.mod.value[MA_MOD_FOLLOW] == 1, "the follower stops at 1");
    (void)ma_rack_tick(&rack, (ma_frame){ NAN, INFINITY });
    (void)ma_rack_tick(&rack, (ma_frame){ 0, 0 });
    CHECK(isfinite(rack.mod.follow) && rack.mod.value[MA_MOD_FOLLOW] <= 1, "hostile input leaves it finite");
    ma_rack_reset(&rack);
    CHECK(tick0(&rack, MA_MOD_FOLLOW) == 0, "a reset clears the follower");
}

/* --- note envelope ----------------------------------------------------------- */

static size_t frames_until(ma_envelope_stage stage, size_t limit) {
    size_t n = 0;
    while (n < limit && rack.mod.env.stage != stage) {
        (void)tick0(&rack, MA_MOD_NOTEENV);
        n++;
    }
    return n;
}

static void test_noteenv(void) {
    const float fs = 48000;
    ma_rack_spec s = { 0 };
    unit(&s, MA_MOD_UNIT_NOTEENV);
    float *p = s.mod.unit[MA_MOD_UNIT_NOTEENV].param;
    p[MA_NOTEENV_ATTACK_MS] = 10;
    p[MA_NOTEENV_DECAY_MS] = 100;
    p[MA_NOTEENV_SUSTAIN] = .4f;
    p[MA_NOTEENV_RELEASE_MS] = 50;
    start(&rack, &s, fs);
    CHECK(tick0(&rack, MA_MOD_NOTEENV) == 0 && rack.mod.env.stage == MA_ENVELOPE_IDLE, "idle before a note");
    ma_rack_set_keys(&rack, 1, true);
    /* The voice's law: a stage's time is the time to within a thousandth. */
    size_t a = frames_until(MA_ENVELOPE_DECAY, 100000);
    CHECK(fabs((double)a - 480) < 480 * .03, "attack 10 ms: %zu frames", a);
    size_t d = frames_until(MA_ENVELOPE_SUSTAIN, 100000);
    CHECK(fabs((double)d - 4800) < 4800 * .03, "decay 100 ms: %zu frames", d);
    CHECK(tick0(&rack, MA_MOD_NOTEENV) == .4f, "sustain is the setting exactly");
    /* Retrigger: a second note-on starts the attack again from the level. */
    ma_rack_set_keys(&rack, 2, true);
    CHECK(rack.mod.env.stage == MA_ENVELOPE_ATTACK, "retrigger: a second note starts the attack");
    float v = tick0(&rack, MA_MOD_NOTEENV);
    CHECK(v > .4f && v < .5f, "from the level it had: %.4f", (double)v);
    ma_rack_set_keys(&rack, 1, false);
    CHECK(rack.mod.env.stage == MA_ENVELOPE_ATTACK, "one key up of two changes nothing");
    (void)frames_until(MA_ENVELOPE_SUSTAIN, 100000);
    ma_rack_set_keys(&rack, 0, false);
    CHECK(rack.mod.env.stage == MA_ENVELOPE_RELEASE, "the last key up releases");
    size_t rel = frames_until(MA_ENVELOPE_IDLE, 100000);
    CHECK(fabs((double)rel - 2400) < 2400 * .03, "release 50 ms: %zu frames", rel);
    CHECK(tick0(&rack, MA_MOD_NOTEENV) == 0, "and ends at exactly 0");
    /* Legato: only the first note after all keys were up. */
    p[MA_NOTEENV_LEGATO] = 1;
    start(&rack, &s, fs);
    ma_rack_set_keys(&rack, 1, true);
    (void)frames_until(MA_ENVELOPE_SUSTAIN, 100000);
    ma_rack_set_keys(&rack, 2, true);
    CHECK(rack.mod.env.stage == MA_ENVELOPE_SUSTAIN, "legato: a second note does not start it");
    ma_rack_set_keys(&rack, 0, false);
    ma_rack_set_keys(&rack, 1, true);
    CHECK(rack.mod.env.stage == MA_ENVELOPE_ATTACK, "legato: the first note after silence does");

    /* Through the pool: notes, the sustain pedal, panic and a steal. */
    p[MA_NOTEENV_LEGATO] = 0;
    ma_voice_pool_config config = ma_voice_pool_default_config;
    config.limit = 2;
    CHECK(ma_voice_pool_init(&pool, fs, &config, &ma_patch_tepih), "pool");
    start(&rack, &s, fs);
    ma_voice_pool_attach_rack(&pool, &rack);
    (void)ma_voice_pool_note_on(&pool, 0, 60, 100);
    CHECK(rack.mod.keys == 1 && rack.mod.env.stage == MA_ENVELOPE_ATTACK, "a note-on starts the envelope");
    ma_voice_pool_render(&pool, frames, 8000);
    CHECK(rack.mod.env.stage == MA_ENVELOPE_SUSTAIN, "it reaches its sustain");
    ma_voice_pool_set_sustain(&pool, 0, true);
    (void)ma_voice_pool_note_off(&pool, 0, 60, 0);
    CHECK(rack.mod.keys == 1 && rack.mod.env.stage == MA_ENVELOPE_SUSTAIN, "the pedal holds the key for the bus");
    ma_voice_pool_set_sustain(&pool, 0, false);
    CHECK(rack.mod.keys == 0 && rack.mod.env.stage == MA_ENVELOPE_RELEASE, "pedal up releases");
    (void)ma_voice_pool_note_on(&pool, 0, 60, 100);
    (void)ma_voice_pool_note_on(&pool, 0, 64, 100);
    (void)ma_voice_pool_note_on(&pool, 0, 67, 100);     /* steals one of two */
    CHECK(rack.mod.keys == 2, "a steal takes its key with it: %u", rack.mod.keys);
    ma_voice_pool_panic(&pool);
    CHECK(rack.mod.keys == 0 && rack.mod.env.stage == MA_ENVELOPE_RELEASE, "panic releases");
    /* A rack attached after the notes hears the keys before the next render,
     * and its envelope waits for the next note-on. */
    (void)ma_voice_pool_note_on(&pool, 0, 60, 100);
    start(&twin, &s, fs);
    ma_voice_pool_attach_rack(&pool, &twin);
    ma_voice_pool_render(&pool, frames, 16);
    CHECK(twin.mod.keys == 1 && twin.mod.env.stage == MA_ENVELOPE_IDLE, "a late rack learns the keys");
    ma_voice_pool_reset(&pool);
    ma_voice_pool_render(&pool, frames, 16);
    CHECK(twin.mod.keys == 0, "a pool reset clears the keys");
}

/* --- controls ---------------------------------------------------------------- */

static void test_controls(void) {
    ma_rack_spec none = { 0 }, s = { 0 };
    /* An idle bus takes a control at once. */
    start(&rack, &none, 48000);
    ma_rack_set_knob(&rack, 2, .7f);
    CHECK(rack.mod.value[MA_MOD_KNOB3] == .7f && !rack.mod.moving, "an idle bus takes a knob at once");
    ma_rack_set_knob(&rack, 4, 1);
    ma_rack_set_knob(&rack, 0, NAN);
    ma_rack_set_knob(&rack, 1, 7);
    CHECK(rack.mod.value[MA_MOD_KNOB1] == 0 && rack.mod.value[MA_MOD_KNOB2] == 1, "knobs are bounded to 0..1");
    /* A bus in use ramps it over the 6 ms of every other control. */
    ma_rack_slot_init(&s.slot[0], MA_RACK_UTILITY, 1);
    route(&s, 0, MA_MOD_KNOB1, 1, MA_UTILITY_GAIN_DB, .25f);
    start(&rack, &s, 48000);
    ma_rack_set_knob(&rack, 0, 1);
    float last = 0, step = 0;
    unsigned n = 0;
    while (rack.mod.value[MA_MOD_KNOB1] != 1 && n < 10000) {
        float v = tick0(&rack, MA_MOD_KNOB1);
        if (v - last > step) step = v - last;
        last = v;
        n++;
    }
    CHECK(n == rack.smooth_frames && fabsf(step - 1.0f / (float)n) < 2e-5f, "a knob ramps over %u frames: %u, step %.6f",
          rack.smooth_frames, n, (double)step);
    /* The effective macros are the voice's: its identity resolves from the
     * same five values. */
    ma_voice_pool_config config = ma_voice_pool_default_config;
    config.limit = 1;
    CHECK(ma_voice_pool_init(&pool, 48000, &config, &ma_patch_tepih), "pool");
    start(&rack, &s, 48000);
    ma_voice_pool_attach_rack(&pool, &rack);
    static const float macro[MA_MACRO_COUNT] = { .3f, .5f, .6f, .8f, .7f };
    for (unsigned m = 0; m < MA_MACRO_COUNT; m++) ma_voice_pool_set_macro(&pool, (ma_macro_id)m, macro[m]);
    ma_voice_pool_set_mod_wheel(&pool, 3, .5f);
    ma_voice_pool_set_channel_pressure(&pool, 5, .25f);
    ma_voice_pool_render(&pool, frames, 1024);
    const float *v = rack.mod.value;
    CHECK(v[MA_MOD_GRAVITACIJA] == .3f + .45f * .25f && v[MA_MOD_BLOOM] == .5f + .35f * .5f && v[MA_MOD_HEAT] == .6f
          && v[MA_MOD_RUIN] == .8f + .35f * .25f && v[MA_MOD_SWARM] == .7f + .50f * .5f,
          "effective macros: %.4f %.4f %.4f %.4f %.4f", (double)v[MA_MOD_GRAVITACIJA], (double)v[MA_MOD_BLOOM],
          (double)v[MA_MOD_HEAT], (double)v[MA_MOD_RUIN], (double)v[MA_MOD_SWARM]);
    CHECK(v[MA_MOD_WHEEL] == .5f && v[MA_MOD_PRESSURE] == .25f, "the raw wheel and pressure");
    ma_voice_pool_set_mod_wheel(&pool, 0, 1);
    ma_voice_pool_render(&pool, frames, 1024);
    CHECK(v[MA_MOD_SWARM] == 1 && v[MA_MOD_BLOOM] == .5f + .35f, "a macro past 1 stops at 1");
    CHECK(!ma_mod_source_bipolar(MA_MOD_FOLLOW) && ma_mod_source_bipolar(MA_MOD_LFO2), "polarity");
}

/* --- routes ------------------------------------------------------------------ */

static void test_mapping(void) {
    /* ma_mod_apply against libm, for every continuous parameter of every
     * kind and unit: linear by the range, logarithmic by the ratio, clamped. */
    unsigned targets = 0;
    double worst = 0;
    for (int kind = MA_RACK_EQ; kind <= MA_RACK_KIND_COUNT + MA_MOD_UNIT_COUNT - 1; kind++) {
        bool is_unit = kind >= MA_RACK_KIND_COUNT;
        unsigned count = is_unit ? ma_mod_unit_param_count((ma_mod_unit)(kind - MA_RACK_KIND_COUNT))
                                 : ma_rack_param_count((ma_rack_kind)kind);
        for (unsigned i = 0; i < count; i++) {
            ma_rack_param_info info;
            bool ok = is_unit ? ma_mod_unit_param_info_at((ma_mod_unit)(kind - MA_RACK_KIND_COUNT), i, &info)
                              : ma_rack_param_info_at((ma_rack_kind)kind, i, &info);
            if (!ok || (info.curve != MA_RACK_LINEAR && info.curve != MA_RACK_LOG)) continue;
            targets++;
            for (int step = -8; step <= 8; step++) {
                double offset = step / 8.0, value = info.initial, want;
                if (info.curve == MA_RACK_LOG) want = value * pow((double)info.maximum / info.minimum, offset);
                else want = value + offset * ((double)info.maximum - info.minimum);
                want = fmin(fmax(want, info.minimum), info.maximum);
                double got = ma_mod_apply(&info, info.initial, (float)offset);
                double error = fabs(got - want) / fmax(fabs(want), 1e-3);
                if (error > worst) worst = error;
            }
            CHECK(ma_mod_apply(&info, info.initial, 0) == info.initial, "offset 0 is the value");
            CHECK(ma_mod_apply(&info, info.minimum, -4) == info.minimum
                  && ma_mod_apply(&info, info.maximum, 4) == info.maximum, "clamped to the range");
        }
    }
    CHECK(targets == 59 && worst < 2e-6, "%u targets against libm, worst relative error %.2e", targets, worst);

    /* In the chain: a 20 Hz LFO on a utility's gain, depth .25 of its 48 dB
     * range, on a constant input. The output follows 10^(12 sin / 20) frame
     * by frame: the modulation comes after the 6 ms smoother (RKD16), which
     * would have taken a third of a 20 Hz swing. */
    static const float rates[] = { 44100, 48000, 96000, 192000 };
    for (unsigned r = 0; r < 4; r++) {
        ma_rack_spec s = lfo_spec(MA_LFO_SINE, 20, 0);
        ma_rack_slot_init(&s.slot[0], MA_RACK_UTILITY, 9);
        route(&s, 0, MA_MOD_LFO1, 9, MA_UTILITY_GAIN_DB, .25f);
        start(&rack, &s, rates[r]);
        double error = 0;
        float low = 9, high = 0;
        for (size_t i = 0; i < (size_t)rates[r]; i++) {
            ma_frame y = ma_rack_tick(&rack, (ma_frame){ 1, 1 });
            double want = pow(10, 12 * sin(2 * M_PI * 20 * (double)i / (double)rates[r]) / 20);
            if (fabs(y.left - want) / want > error) error = fabs(y.left - want) / want;
            if (y.left < low) low = y.left;
            if (y.left > high) high = y.left;
        }
        CHECK(error < 3e-4, "LFO on a gain at %.0f: worst error %.2e", (double)rates[r], error);
        CHECK(fabs(20 * log10(high) - 12) < .01 && fabs(20 * log10(low) + 12) < .01, "the full +-12 dB: %.3f..%.3f dB",
              20 * log10(low), 20 * log10(high));
    }
    /* Two routes into one target add; the sum clamps at the range. */
    ma_rack_spec s = { 0 };
    ma_rack_slot_init(&s.slot[0], MA_RACK_UTILITY, 9);
    route(&s, 0, MA_MOD_KNOB1, 9, MA_UTILITY_GAIN_DB, .125f);
    route(&s, 1, MA_MOD_KNOB2, 9, MA_UTILITY_GAIN_DB, .25f);
    route(&s, 2, MA_MOD_KNOB3, 9, MA_UTILITY_GAIN_DB, -1);
    start(&rack, &s, 48000);
    ma_rack_set_knob(&rack, 0, 1);
    ma_rack_set_knob(&rack, 1, 1);
    for (unsigned i = 0; i < 1000; i++) (void)ma_rack_tick(&rack, (ma_frame){ 1, 1 });
    ma_frame y = ma_rack_tick(&rack, (ma_frame){ 1, 1 });
    CHECK(fabs(20 * log10(y.left) - 18) < 1e-3, "+6 and +12 dB add: %.4f dB", 20 * log10(y.left));
    ma_rack_set_knob(&rack, 2, 1);
    for (unsigned i = 0; i < 1000; i++) (void)ma_rack_tick(&rack, (ma_frame){ 1, 1 });
    y = ma_rack_tick(&rack, (ma_frame){ 1, 1 });
    CHECK(fabs(20 * log10(y.left) + 24) < 1e-3, "the sum clamps at -24 dB: %.4f dB", 20 * log10(y.left));
    CHECK(rack.block[0].param[MA_UTILITY_GAIN_DB].current == 0, "the authored value is untouched");
    /* A route follows its block through a reorder (RKD15). */
    ma_rack_spec two = { 0 };
    ma_rack_slot_init(&two.slot[0], MA_RACK_UTILITY, 9);
    ma_rack_slot_init(&two.slot[1], MA_RACK_SATURATOR, 3);
    two.slot[1].param[MA_SATURATOR_DRIVE] = 0;
    route(&two, 0, MA_MOD_KNOB1, 9, MA_UTILITY_GAIN_DB, .25f);
    start(&rack, &two, 48000);
    ma_rack_set_knob(&rack, 0, 1);
    ma_rack_spec moved = two;
    moved.slot[0] = two.slot[1];
    moved.slot[1] = two.slot[0];
    CHECK(ma_rack_apply(&rack, &moved), "reorder");
    for (unsigned i = 0; i < 4000; i++) y = ma_rack_tick(&rack, (ma_frame){ 1, 1 });
    CHECK(rack.block[1].id == 9 && fabs(20 * log10(y.left) - 12) < 1e-3, "the route moved with its block: %.4f dB",
          20 * log10(y.left));
}

/* An EQ bell at 0 dB with a knob on its gain: the knob at 0 leaves every
 * bit, the knob at 1 gives the routed gain at the bell's centre. */
static void test_eq_route(void) {
    const float fs = 48000;
    ma_rack_spec s = { 0 };
    ma_rack_slot_init(&s.slot[0], MA_RACK_EQ, 4);
    s.slot[0].param[MA_EQ_BAND_COUNT] = 1;
    s.slot[0].param[MA_EQ_BAND(0, MA_EQ_FREQ_HZ)] = 1000;
    s.slot[0].param[MA_EQ_BAND(0, MA_EQ_Q)] = 2;
    route(&s, 0, MA_MOD_KNOB1, 4, MA_EQ_BAND(0, MA_EQ_GAIN_DB), .25f);        /* 12 of 48 dB */
    route(&s, 1, MA_MOD_KNOB2, 4, MA_EQ_BAND(0, MA_EQ_FREQ_HZ), .5f);
    start(&rack, &s, fs);
    bool exact = true;
    uint64_t noise = 3;
    for (unsigned i = 0; i < 20000; i++) {
        ma_frame x = { (float)(tw_splitmix64(&noise) >> 40) / 8388608.0f - 1, i & 1 ? -0.0f : .25f };
        ma_frame y = ma_rack_tick(&rack, x);
        exact &= !memcmp(&x, &y, sizeof x);
    }
    CHECK(exact && rack.mod.active, "a routed bell at 0 dB with its knob at 0 leaves every bit");
    ma_rack_set_knob(&rack, 0, 1);
    double peak = 0;
    for (unsigned i = 0; i < 48000; i++) {
        ma_frame y = ma_rack_tick(&rack, (ma_frame){ (float)sin(2 * M_PI * 1000 * i / (double)fs), 0 });
        if (i > 24000 && fabs(y.left) > peak) peak = fabs(y.left);
    }
    CHECK(fabs(20 * log10(peak) - 12) < .1, "the knob at 1 gives +12 dB at the centre: %.3f dB", 20 * log10(peak));
    /* The frequency moves in octaves: half of the 11.1 octaves of the range
     * is past the top, so the bell sits at 22 kHz and 1 kHz is flat again. */
    ma_rack_set_knob(&rack, 1, 1);
    peak = 0;
    for (unsigned i = 0; i < 48000; i++) {
        ma_frame y = ma_rack_tick(&rack, (ma_frame){ (float)sin(2 * M_PI * 1000 * i / (double)fs), 0 });
        if (i > 24000 && fabs(y.left) > peak) peak = fabs(y.left);
    }
    CHECK(fabs(20 * log10(peak)) < .1, "the frequency route moves the bell away: %.3f dB at 1 kHz", 20 * log10(peak));
    CHECK(rack.sanitizations == 0, "no sanitization");
}

/* A route into the mix (RKD39): the block keeps running through a mix of
 * zero, so its line is there when the mix comes up; a block switched off
 * stays off. */
static void test_mix_route(void) {
    ma_rack_spec s = { 0 };
    ma_rack_slot_init(&s.slot[0], MA_RACK_DELAY, 2);
    s.slot[0].mix = 0;
    s.slot[0].param[MA_DELAY_TIME_S] = .1f;
    s.slot[0].param[MA_DELAY_FEEDBACK] = 0;
    ma_rack_spec plain = s;
    route(&s, 0, MA_MOD_KNOB1, 2, MA_MOD_PARAM_MIX, 1);
    for (int routed = 1; routed >= 0; routed--) {
        start(&rack, routed ? &s : &plain, 48000);
        bool exact = true;
        float echo = 0;
        for (unsigned i = 0; i < 6000; i++) {
            if (i == 2400) {
                if (routed) ma_rack_set_knob(&rack, 0, 1);
                else {
                    ma_rack_spec up = plain;
                    up.slot[0].mix = 1;
                    CHECK(ma_rack_apply(&rack, &up), "mix up");
                }
            }
            ma_frame x = { i == 0 ? 1.0f : 0.0f, 0 };
            ma_frame y = ma_rack_tick(&rack, x);
            if (i < 2400) exact &= !memcmp(&x, &y, sizeof x);
            if (i == 4800) echo = y.left;
        }
        CHECK(exact, "mix 0 hands the input on untouched (routed %d)", routed);
        if (routed) CHECK(fabsf(echo - 1) < 1e-6f, "a routed mix kept the line: the echo is there, %.6f", (double)echo);
        else CHECK(echo == 0, "an unrouted block at mix 0 kept none (RKD3): %.6f", (double)echo);
    }
    /* Disabled: the route does not bring the block back. */
    s.slot[0].enabled = false;
    start(&rack, &s, 48000);
    ma_rack_set_knob(&rack, 0, 1);
    bool exact = true;
    for (unsigned i = 0; i < 12000; i++) {
        ma_frame x = { i % 4800 == 0 ? 1.0f : 0.0f, .5f };
        ma_frame y = ma_rack_tick(&rack, x);
        exact &= !memcmp(&x, &y, sizeof x);
    }
    CHECK(exact, "a route into the mix of a disabled block does nothing");
    /* Ducking: the note envelope at negative depth takes a utility's mix
     * down on a note and lets it back. */
    ma_rack_spec duck = { 0 };
    ma_rack_slot_init(&duck.slot[0], MA_RACK_UTILITY, 2);
    duck.slot[0].param[MA_UTILITY_GAIN_DB] = 24;
    unit(&duck, MA_MOD_UNIT_NOTEENV);
    duck.mod.unit[MA_MOD_UNIT_NOTEENV].param[MA_NOTEENV_SUSTAIN] = 0;
    route(&duck, 0, MA_MOD_NOTEENV, 2, MA_MOD_PARAM_MIX, -1);
    start(&rack, &duck, 48000);
    ma_frame y = ma_rack_tick(&rack, (ma_frame){ .01f, .01f });
    CHECK(fabsf(y.left - .01f * 15.8489f) < 1e-5f, "before the note the block is at its mix");
    ma_rack_set_keys(&rack, 1, true);
    float low = 1;
    for (unsigned i = 0; i < 48000; i++) {
        y = ma_rack_tick(&rack, (ma_frame){ .01f, .01f });
        if (y.left < low) low = y.left;
    }
    CHECK(low == .01f && fabsf(y.left - .01f * 15.8489f) < 1e-5f, "the note ducks it to the dry signal and back: low %.5f, end %.5f",
          (double)low, (double)y.left);
}

/* RKD17: a control drives an LFO's rate and depth and the envelope's times. */
static void test_self_routes(void) {
    ma_rack_spec s = lfo_spec(MA_LFO_SINE, .1f, 0);
    route(&s, 0, MA_MOD_KNOB1, MA_MOD_ID_LFO1, MA_LFO_RATE_HZ, .25f);
    route(&s, 1, MA_MOD_KNOB2, MA_MOD_ID_LFO1, MA_LFO_DEPTH, -.5f);
    CHECK(ma_rack_spec_valid(&s), "routes into an LFO's settings are valid");
    start(&rack, &s, 48000);
    ma_rack_set_knob(&rack, 0, 1);
    ma_rack_set_knob(&rack, 1, 1);
    for (unsigned i = 0; i < 1000; i++) (void)tick0(&rack, MA_MOD_LFO1);
    /* A quarter of the range's 11.97 octaves above .1 Hz. */
    double want = .1 * pow(4000, .25);
    CHECK(fabs(rack.mod.lfo[0].rate_hz - want) / want < 1e-5, "the knob moves the rate to %.4f Hz: %.4f", want,
          (double)rack.mod.lfo[0].rate_hz);
    float high = 0;
    for (unsigned i = 0; i < 96000; i++) {
        float v = tick0(&rack, MA_MOD_LFO1);
        if (v > high) high = v;
    }
    CHECK(fabsf(high - .5f) < 1e-3f, "and the depth to .5: peak %.4f", (double)high);
    /* The envelope's attack, from a knob: 10 ms an octave-range up. */
    ma_rack_spec e = { 0 };
    unit(&e, MA_MOD_UNIT_NOTEENV);
    e.mod.unit[MA_MOD_UNIT_NOTEENV].param[MA_NOTEENV_ATTACK_MS] = 10;
    route(&e, 0, MA_MOD_KNOB1, MA_MOD_ID_NOTEENV, MA_NOTEENV_ATTACK_MS, .1f);
    route(&e, 1, MA_MOD_NOTEENV, MA_MOD_ID_LFO1, MA_LFO_DEPTH, -1);
    unit(&e, MA_MOD_UNIT_LFO1);
    CHECK(ma_rack_spec_valid(&e), "the envelope drives an LFO's depth");
    start(&rack, &e, 48000);
    ma_rack_set_knob(&rack, 0, 1);
    for (unsigned i = 0; i < 1000; i++) (void)tick0(&rack, MA_MOD_LFO1);
    ma_rack_set_keys(&rack, 1, true);
    size_t a = frames_until(MA_ENVELOPE_DECAY, 100000);
    double ms = 10 * pow(20000, .1);
    CHECK(fabs((double)a - ms * 48) < ms * 48 * .03, "attack %.2f ms: %zu frames", ms, a);
    (void)tick0(&rack, MA_MOD_LFO1);
    CHECK(fabsf(rack.mod.value[MA_MOD_LFO1]) < 2e-3f, "the envelope at 1 closes the LFO: %.5f",
          (double)rack.mod.value[MA_MOD_LFO1]);
    /* A synced LFO takes its rate from the tempo alone. */
    ma_rack_spec y = lfo_spec(MA_LFO_SINE, 1, MA_DELAY_SYNC_4);
    route(&y, 0, MA_MOD_KNOB1, MA_MOD_ID_LFO1, MA_LFO_RATE_HZ, 1);
    start(&rack, &y, 48000);
    ma_rack_set_knob(&rack, 0, 1);
    for (unsigned i = 0; i < 1000; i++) (void)tick0(&rack, MA_MOD_LFO1);
    CHECK(rack.mod.lfo[0].rate_hz == 2, "a synced LFO ignores routes into its rate");
}

/* --- routes that come, go and move ---------------------------------------------- */

static float sine_run(ma_rack *r, unsigned *phase, unsigned n, float *last) {
    float step = 0;
    for (unsigned i = 0; i < n; i++) {
        float x = .25f * (float)sin(2 * M_PI * 220 * (*phase)++ / 48000.0);
        ma_frame y = ma_rack_tick(r, (ma_frame){ x, x });
        if (fabsf(y.left - *last) > step) step = fabsf(y.left - *last);
        *last = y.left;
    }
    return step;
}

static void test_clicks(void) {
    /* A 220 Hz sine through a utility; a route to its gain comes in at full
     * knob, changes depth, is replaced by one from another source, and
     * leaves; then the block goes with its route and comes back (an undo).
     * No step beyond what the gain at its loudest gives the sine. */
    ma_rack_spec base = { 0 };
    ma_rack_slot_init(&base.slot[0], MA_RACK_UTILITY, 1);
    ma_rack_slot_init(&base.slot[1], MA_RACK_EQ, 2);
    base.slot[1].param[MA_EQ_BAND_COUNT] = 1;
    base.slot[1].param[MA_EQ_BAND(0, MA_EQ_GAIN_DB)] = 3;
    ma_rack_spec up = base, more = base, other = base, gone = { 0 };
    route(&up, 0, MA_MOD_KNOB1, 1, MA_UTILITY_GAIN_DB, .125f);
    route(&more, 0, MA_MOD_KNOB1, 1, MA_UTILITY_GAIN_DB, .25f);
    route(&other, 3, MA_MOD_KNOB2, 1, MA_UTILITY_GAIN_DB, .25f);
    route(&other, 5, MA_MOD_KNOB1, 2, MA_EQ_BAND(0, MA_EQ_Q), .2f);
    gone.slot[0] = base.slot[1];
    const ma_rack_spec *const steps[] = { &up, &more, &other, &base, &more, &gone, &more, &base };
    start(&rack, &base, 48000);
    ma_rack_set_knob(&rack, 0, 1);
    ma_rack_set_knob(&rack, 1, 1);
    unsigned phase = 0;
    float last = 0;
    (void)sine_run(&rack, &phase, 4800, &last);
    float steady = sine_run(&rack, &phase, 4800, &last), worst = 0;
    for (unsigned k = 0; k < sizeof steps / sizeof *steps; k++) {
        CHECK(ma_rack_spec_valid(steps[k]) && ma_rack_apply(&rack, steps[k]), "step %u applies", k);
        float step = sine_run(&rack, &phase, 4800, &last);
        if (step > worst) worst = step;
        CHECK(!ma_rack_moving(&rack), "step %u has settled", k);
    }
    /* +12 dB is the loudest the gain gets; the EQ's 3 dB bell is in both. */
    CHECK(worst < steady * 3.981f * 1.1f, "largest step %.5f against %.5f at +12 dB", (double)worst,
          (double)(steady * 3.981f));
    CHECK(rack.sanitizations == 0 && !rack.mod.busy, "the bus is idle again");
    /* A route waits when every place is taken by one that is still leaving. */
    ma_rack_spec full = base, next = base;
    for (unsigned j = 0; j < MA_MOD_ROUTES; j++) {
        route(&full, j, (ma_mod_source)(MA_MOD_KNOB1 + j % 4), 1, j < 8 ? MA_UTILITY_GAIN_DB : MA_UTILITY_WIDTH, .01f);
        route(&next, j, (ma_mod_source)(MA_MOD_KNOB1 + j % 4), 1, j < 8 ? MA_UTILITY_PAN : MA_MOD_PARAM_MIX, .01f);
    }
    start(&rack, &full, 48000);
    CHECK(ma_rack_apply(&rack, &next) && rack.mod.waiting, "sixteen new routes wait for the sixteen that leave");
    (void)sine_run(&rack, &phase, 4800, &last);
    unsigned placed = 0;
    for (unsigned k = 0; k < MA_MOD_ROUTES; k++)
        placed += rack.mod.place[k].route.source && rack.mod.place[k].depth.current == .01f
               && (rack.mod.place[k].route.param == MA_UTILITY_PAN || rack.mod.place[k].route.param == MA_MOD_PARAM_MIX);
    CHECK(placed == MA_MOD_ROUTES && !rack.mod.waiting && !ma_rack_moving(&rack), "all sixteen are in place: %u", placed);
}

/* --- validation ---------------------------------------------------------------- */

static void test_validation(void) {
    ma_rack_spec s = working_chain();
    CHECK(ma_rack_spec_valid(&s) && !ma_rack_spec_modulated(&s) && !ma_rack_spec_empty(&s), "the chain alone");
    ma_rack_spec none = { 0 };
    CHECK(ma_rack_spec_empty(&none), "all zero is empty");
    unit(&none, MA_MOD_UNIT_LFO2);
    CHECK(ma_rack_spec_valid(&none) && !ma_rack_spec_empty(&none) && ma_rack_spec_modulated(&none),
          "a unit alone is a valid spec that is not empty");

#define BAD(what, ...) do { ma_rack_spec t = s; __VA_ARGS__; CHECK(!ma_rack_spec_valid(&t), "refused: " what); } while (0)
#define GOOD(what, ...) do { ma_rack_spec t = s; __VA_ARGS__; CHECK(ma_rack_spec_valid(&t), "accepted: " what); } while (0)
    for (unsigned u = 0; u < MA_MOD_UNIT_COUNT; u++) unit(&s, (ma_mod_unit)u);
    GOOD("every unit on at its initial settings", (void)0);
    BAD("a unit that is off with a value", t.mod.unit[0].on = false);
    BAD("an LFO rate below its range", t.mod.unit[0].param[MA_LFO_RATE_HZ] = .001f);
    BAD("a shape that is not whole", t.mod.unit[1].param[MA_LFO_SHAPE] = 1.5f);
    BAD("a shape past the last", t.mod.unit[1].param[MA_LFO_SHAPE] = MA_LFO_SHAPE_COUNT);
    BAD("a sync past the last", t.mod.unit[1].param[MA_LFO_SYNC] = MA_LFO_SYNC_COUNT);
    BAD("a follower value past its count", t.mod.unit[MA_MOD_UNIT_FOLLOW].param[3] = 1);
    BAD("a non-finite time", t.mod.unit[MA_MOD_UNIT_NOTEENV].param[MA_NOTEENV_DECAY_MS] = NAN);
    BAD("a mode that is not 0 or 1", t.mod.unit[MA_MOD_UNIT_NOTEENV].param[MA_NOTEENV_LEGATO] = .5f);
    GOOD("a route into a block", route(&t, 0, MA_MOD_LFO1, 2, MA_SATURATOR_DRIVE, -1));
    GOOD("a route into a mix", route(&t, 15, MA_MOD_PRESSURE, 6, MA_MOD_PARAM_MIX, 1));
    GOOD("two routes alike", route(&t, 0, MA_MOD_LFO1, 2, MA_SATURATOR_DRIVE, .1f); t.mod.route[1] = t.mod.route[0]);
    BAD("an empty route with a depth", t.mod.route[3].depth = .5f);
    BAD("an empty route with a target", t.mod.route[3].target = 2);
    BAD("an unknown source", route(&t, 0, MA_MOD_SOURCE_COUNT, 2, MA_SATURATOR_DRIVE, .5f));
    BAD("a depth past 1", route(&t, 0, MA_MOD_LFO1, 2, MA_SATURATOR_DRIVE, 1.5f));
    BAD("a depth that is not a number", route(&t, 0, MA_MOD_LFO1, 2, MA_SATURATOR_DRIVE, NAN));
    BAD("a block that is not there", route(&t, 0, MA_MOD_LFO1, 77, MA_SATURATOR_DRIVE, .5f));
    BAD("a target of zero", route(&t, 0, MA_MOD_LFO1, 0, 0, .5f));
    BAD("a parameter past the kind's", route(&t, 0, MA_MOD_LFO1, 2, MA_SATURATOR_PARAM_COUNT, .5f));
    BAD("a stepped parameter", route(&t, 0, MA_MOD_LFO1, 4, MA_DELAY_SYNC, .5f));
    BAD("a toggle", route(&t, 0, MA_MOD_LFO1, 4, MA_DELAY_PINGPONG, .5f));
    BAD("an EQ's band count", route(&t, 0, MA_MOD_LFO1, 1, MA_EQ_BAND_COUNT, .5f));
    BAD("an EQ band's type", route(&t, 0, MA_MOD_LFO1, 1, MA_EQ_BAND(0, MA_EQ_TYPE), .5f));
    BAD("an EQ band past the count", route(&t, 0, MA_MOD_LFO1, 1, MA_EQ_BAND(2, MA_EQ_FREQ_HZ), .5f));
    GOOD("an EQ band within the count", route(&t, 0, MA_MOD_LFO1, 1, MA_EQ_BAND(1, MA_EQ_FREQ_HZ), .5f));
    BAD("a source whose unit is off", t.mod.unit[0] = (ma_mod_unit_spec){ 0 }; route(&t, 0, MA_MOD_LFO1, 2, MA_SATURATOR_DRIVE, .5f));
    GOOD("a knob into an LFO's rate", route(&t, 0, MA_MOD_KNOB4, MA_MOD_ID_LFO2, MA_LFO_RATE_HZ, .5f));
    GOOD("the follower into an LFO's depth", route(&t, 0, MA_MOD_FOLLOW, MA_MOD_ID_LFO1, MA_LFO_DEPTH, .5f));
    GOOD("a macro into the envelope's release", route(&t, 0, MA_MOD_RUIN, MA_MOD_ID_NOTEENV, MA_NOTEENV_RELEASE_MS, .5f));
    BAD("an LFO into an LFO (RKD17)", route(&t, 0, MA_MOD_LFO1, MA_MOD_ID_LFO2, MA_LFO_RATE_HZ, .5f));
    BAD("an LFO into itself", route(&t, 0, MA_MOD_LFO2, MA_MOD_ID_LFO2, MA_LFO_DEPTH, .5f));
    BAD("an LFO into the envelope", route(&t, 0, MA_MOD_LFO1, MA_MOD_ID_NOTEENV, MA_NOTEENV_ATTACK_MS, .5f));
    BAD("the envelope into itself", route(&t, 0, MA_MOD_NOTEENV, MA_MOD_ID_NOTEENV, MA_NOTEENV_DECAY_MS, .5f));
    BAD("an LFO's shape", route(&t, 0, MA_MOD_KNOB1, MA_MOD_ID_LFO1, MA_LFO_SHAPE, .5f));
    BAD("the envelope's sustain", route(&t, 0, MA_MOD_KNOB1, MA_MOD_ID_NOTEENV, MA_NOTEENV_SUSTAIN, .5f));
    BAD("the follower's settings", route(&t, 0, MA_MOD_KNOB1, MA_MOD_ID_FOLLOW, MA_FOLLOW_GAIN_DB, .5f));
    BAD("a unit target that is off", t.mod.unit[1] = (ma_mod_unit_spec){ 0 }; route(&t, 0, MA_MOD_KNOB1, MA_MOD_ID_LFO2, MA_LFO_DEPTH, .5f));
#undef BAD
#undef GOOD
    /* An invalid spec changes nothing in the rack. */
    ma_rack_spec good = s, bad = s;
    route(&good, 0, MA_MOD_LFO1, 2, MA_SATURATOR_DRIVE, .5f);
    route(&bad, 0, MA_MOD_LFO1, 77, MA_SATURATOR_DRIVE, .5f);
    start(&rack, &good, 48000);
    uint64_t applies = rack.applies;
    CHECK(!ma_rack_apply(&rack, &bad) && rack.applies == applies && rack.mod.place[0].route.target == 2,
          "an invalid spec is refused whole");
    /* Removing a block: its routes go with one call, the others stay. */
    ma_rack_spec p = s;
    route(&p, 0, MA_MOD_LFO1, 2, MA_SATURATOR_DRIVE, .5f);
    route(&p, 1, MA_MOD_KNOB1, 2, MA_MOD_PARAM_MIX, .5f);
    route(&p, 2, MA_MOD_KNOB1, 5, MA_UTILITY_PAN, .5f);
    route(&p, 3, MA_MOD_LFO2, 1, MA_EQ_BAND(1, MA_EQ_Q), .5f);
    p.slot[1] = (ma_rack_slot_spec){ 0 };
    p.slot[0].param[MA_EQ_BAND_COUNT] = 1;
    for (unsigned f = 0; f < MA_EQ_BAND_FIELDS; f++) {
        ma_rack_param_info info;
        (void)ma_rack_param_info_at(MA_RACK_EQ, MA_EQ_BAND(1, f), &info);
        p.slot[0].param[MA_EQ_BAND(1, f)] = info.initial;
    }
    CHECK(!ma_rack_spec_valid(&p), "a spec whose routes lost their block is invalid");
    CHECK(ma_rack_spec_prune_routes(&p) == 3 && ma_rack_spec_valid(&p) && p.mod.route[2].target == 5,
          "pruning drops the three that lost their target and keeps the other");
    ma_rack_param_info info;
    CHECK(ma_mod_target_info(&s, &(ma_mod_route){ 6, MA_MOD_KNOB1, MA_MOD_PARAM_MIX, 0 }, &info) && info.maximum == 1
          && info.initial == .25f, "a reverb's mix as a target");
}

/* --- block against frame, and random sweeps -------------------------------------- */

static float uniform(uint64_t *s) { return (float)(tw_splitmix64(s) >> 40) / 16777216.0f; }

static void random_slot(ma_rack_slot_spec *slot, uint64_t *s, uint32_t id, unsigned held[MA_RACK_KIND_COUNT]) {
    static const unsigned cap[MA_RACK_KIND_COUNT] = { [MA_RACK_CHORUS] = MA_RACK_CHORUSES,
        [MA_RACK_REVERB] = MA_RACK_REVERBS, [MA_RACK_DELAY] = MA_RACK_DELAYS };
    ma_rack_kind kind;
    do kind = (ma_rack_kind)(1 + tw_splitmix64(s) % (MA_RACK_KIND_COUNT - 1));
    while (cap[kind] && held[kind] >= cap[kind]);
    held[kind]++;
    ma_rack_slot_init(slot, kind, id);
    slot->enabled = tw_splitmix64(s) % 8 != 0;
    slot->mix = tw_splitmix64(s) % 4 ? uniform(s) : 1;
    unsigned bands = kind == MA_RACK_EQ ? (unsigned)(tw_splitmix64(s) % (MA_EQ_BANDS + 1)) : 0;
    for (unsigned i = 0; i < ma_rack_param_count(kind); i++) {
        ma_rack_param_info info;
        (void)ma_rack_param_info_at(kind, i, &info);
        if (kind == MA_RACK_EQ && i == MA_EQ_BAND_COUNT) { slot->param[i] = (float)bands; continue; }
        if (kind == MA_RACK_EQ && i >= MA_EQ_FIRST_BAND && (i - MA_EQ_FIRST_BAND) / MA_EQ_BAND_FIELDS >= bands) continue;
        float u = uniform(s);
        if (info.curve == MA_RACK_TOGGLE) slot->param[i] = u < .5f ? 0 : 1;
        else if (info.curve == MA_RACK_STEPPED)
            slot->param[i] = info.minimum + (float)(unsigned)(u * (info.maximum - info.minimum + .999f));
        else if (info.curve == MA_RACK_LOG) slot->param[i] = info.minimum * powf(info.maximum / info.minimum, u);
        else slot->param[i] = info.minimum + u * (info.maximum - info.minimum);
        if (slot->param[i] > info.maximum) slot->param[i] = info.maximum;
    }
}

/* A valid spec of random blocks, units and routes; `fill` in 0..1 is how
 * much of the chain and of the routes is used. */
static ma_rack_spec random_spec(uint64_t *s, float fill) {
    ma_rack_spec spec = { 0 };
    unsigned held[MA_RACK_KIND_COUNT] = { 0 };
    uint32_t ids[MA_RACK_SLOTS], n = 0;
    for (unsigned i = 0; i < MA_RACK_SLOTS; i++)
        if (uniform(s) < fill) {
            random_slot(&spec.slot[i], s, 1 + (uint32_t)(tw_splitmix64(s) % 12) * 16 + i, held);
            ids[n++] = spec.slot[i].id;
        }
    for (unsigned u = 0; u < MA_MOD_UNIT_COUNT; u++) {
        if (uniform(s) > .8f) continue;
        unit(&spec, (ma_mod_unit)u);
        for (unsigned i = 0; i < ma_mod_unit_param_count((ma_mod_unit)u); i++) {
            ma_rack_param_info info = { 0 };
            (void)ma_mod_unit_param_info_at((ma_mod_unit)u, i, &info);
            float v = uniform(s);
            if (info.curve == MA_RACK_TOGGLE) spec.mod.unit[u].param[i] = v < .5f ? 0 : 1;
            else if (info.curve == MA_RACK_STEPPED)
                spec.mod.unit[u].param[i] = info.minimum + (float)(unsigned)(v * (info.maximum - info.minimum + .999f));
            else if (info.curve == MA_RACK_LOG) spec.mod.unit[u].param[i] = info.minimum * powf(info.maximum / info.minimum, v);
            else spec.mod.unit[u].param[i] = info.minimum + v * (info.maximum - info.minimum);
            if (spec.mod.unit[u].param[i] > info.maximum) spec.mod.unit[u].param[i] = info.maximum;
        }
    }
    for (unsigned j = 0; j < MA_MOD_ROUTES; j++) {
        if (uniform(s) > fill) continue;
        for (int attempt = 0; attempt < 24; attempt++) {
            ma_mod_route r = { 0 };
            r.source = (uint8_t)(1 + tw_splitmix64(s) % (MA_MOD_SOURCE_COUNT - 1));
            unsigned pick = (unsigned)(tw_splitmix64(s) % (n + 2));
            r.target = pick < n ? ids[pick] : MA_MOD_ID_LFO1 + (uint32_t)(tw_splitmix64(s) % MA_MOD_UNIT_COUNT);
            r.param = tw_splitmix64(s) % 6 ? (uint8_t)(tw_splitmix64(s) % MA_RACK_PARAMS) : MA_MOD_PARAM_MIX;
            r.depth = tw_splitmix64(s) % 8 ? 2 * uniform(s) - 1 : 0;
            if (!ma_mod_route_fits(&spec, &r)) continue;
            spec.mod.route[j] = r;
            break;
        }
    }
    return spec;
}

static void test_parity(void) {
    /* ma_rack_process (blocks, the EQ's AVX2 wavefront where it may) against
     * ma_rack_tick, on random chains with random buses, with edits, knobs,
     * keys and tempo between runs. */
    enum { RUNS = 600 };
    static ma_frame in[512], a[512], b[512];
    uint64_t s = 20261117, noise = 5;
    unsigned mismatches = 0, routed_runs = 0;
    size_t total = 0;
    ma_rack_init(&rack, 48000);
    ma_rack_init(&twin, 48000);
    for (unsigned run = 0; run < RUNS; run++) {
        if (run % 6 == 0) {
            ma_rack_spec spec = random_spec(&s, .2f + .6f * uniform(&s));
            /* Every third chain has its units and no route, so the bus
             * ticks ahead of blocks that run block by block. */
            if (run % 18 == 6)
                for (unsigned j = 0; j < MA_MOD_ROUTES; j++) spec.mod.route[j] = (ma_mod_route){ 0 };
            bool ok = ma_rack_spec_valid(&spec);
            if (!ok) CHECK(ok, "random spec %u is valid", run);
            CHECK(ma_rack_apply(&rack, &spec) == ok && ma_rack_apply(&twin, &spec) == ok, "apply %u", run);
            if (run % 24 == 0) {
                ma_rack_settle(&rack);
                ma_rack_settle(&twin);
            }
        }
        if (run % 5 == 0) {
            unsigned knob = (unsigned)(tw_splitmix64(&s) % MA_MOD_KNOBS);
            float v = uniform(&s);
            ma_rack_set_knob(&rack, knob, v);
            ma_rack_set_knob(&twin, knob, v);
        }
        if (run % 7 == 0) {
            unsigned keys = (unsigned)(tw_splitmix64(&s) % 3);
            bool struck = keys && tw_splitmix64(&s) % 2;
            ma_rack_set_keys(&rack, keys, struck);
            ma_rack_set_keys(&twin, keys, struck);
        }
        if (run % 11 == 0) {
            float macro[MA_MACRO_COUNT], tempo = 60 + 120 * uniform(&s);
            for (unsigned m = 0; m < MA_MACRO_COUNT; m++) macro[m] = uniform(&s);
            float wheel = uniform(&s), pressure = uniform(&s);
            ma_rack_set_performance(&rack, macro, wheel, pressure);
            ma_rack_set_performance(&twin, macro, wheel, pressure);
            ma_rack_set_tempo(&rack, tempo);
            ma_rack_set_tempo(&twin, tempo);
            if (run % 22 == 0) {
                ma_rack_transport_start(&rack);
                ma_rack_transport_start(&twin);
            }
        }
        size_t n = 1 + tw_splitmix64(&s) % 512;
        for (size_t i = 0; i < n; i++)
            in[i] = (ma_frame){ .1f * ((float)(tw_splitmix64(&noise) >> 40) / 8388608.0f - 1),
                                .1f * ((float)(tw_splitmix64(&noise) >> 40) / 8388608.0f - 1) };
        memcpy(a, in, n * sizeof *in);
        memcpy(b, in, n * sizeof *in);
        routed_runs += rack.mod.active;
        for (size_t i = 0; i < n; i++) a[i] = ma_rack_tick(&rack, a[i]);
        ma_rack_process(&twin, b, nullptr, n, true);
        mismatches += memcmp(a, b, n * sizeof *a) != 0;
        mismatches += memcmp(rack.mod.value, twin.mod.value, sizeof rack.mod.value) != 0;
        mismatches += rack.mod.lfo[0].phase != twin.mod.lfo[0].phase || rack.mod.follow != twin.mod.follow;
        total += n;
    }
    CHECK(mismatches == 0, "block against frame: %u mismatches in %zu frames", mismatches, total);
    CHECK(routed_runs > RUNS / 4 && routed_runs < RUNS, "%u of %u runs had a route at work", routed_runs, (unsigned)RUNS);
    CHECK(twin.lane_runs > 0, "the wavefront still ran where no route was at work: %llu runs",
          (unsigned long long)twin.lane_runs);
    printf("  block against frame: %zu frames, %u runs with a route at work, %llu wavefront runs\n", total, routed_runs,
           (unsigned long long)twin.lane_runs);
}

static void test_sweeps(void) {
    /* A random valid spec every 64 frames, the bus's inputs moving, on
     * full-scale noise: finite, bounded sources, no sanitization. */
    static const float rates[] = { 44100, 192000 };
    for (unsigned r = 0; r < 2; r++) {
        uint64_t s = 7 + r, noise = 11;
        ma_rack_init(&rack, rates[r]);
        bool finite_out = true, bounded = true;
        unsigned applied = 0;
        for (size_t i = 0; i < 300000; i++) {
            if (i % 64 == 0) {
                ma_rack_spec spec = random_spec(&s, uniform(&s));
                applied += ma_rack_apply(&rack, &spec);
                ma_rack_set_knob(&rack, (unsigned)(i / 64 % MA_MOD_KNOBS), uniform(&s));
                ma_rack_set_keys(&rack, (unsigned)(tw_splitmix64(&s) % 3), tw_splitmix64(&s) % 2);
                ma_rack_set_tempo(&rack, 20 + 380 * uniform(&s));
            }
            ma_frame x = { (float)(tw_splitmix64(&noise) >> 40) / 8388608.0f - 1,
                           (float)(tw_splitmix64(&noise) >> 40) / 8388608.0f - 1 };
            ma_frame y = ma_rack_tick(&rack, x);
            finite_out &= isfinite(y.left) && isfinite(y.right);
            for (unsigned k = 0; k < MA_MOD_SOURCE_COUNT; k++)
                bounded &= rack.mod.value[k] >= -1 && rack.mod.value[k] <= 1;
        }
        CHECK(applied == 300000 / 64 + 1, "every random spec applied at %.0f: %u", (double)rates[r], applied);
        CHECK(finite_out && bounded, "sweep at %.0f: finite output, sources within +-1", (double)rates[r]);
        CHECK(rack.sanitizations == 0 && rack.fx.sanitizations == 0, "sweep at %.0f: %llu sanitizations", (double)rates[r],
              (unsigned long long)(rack.sanitizations + rack.fx.sanitizations));
    }
}


/* --- RK3b: routes into the voice -------------------------------------------- */

/* A patch with every stage at work, so that every voice target has
 * something to move. */
static ma_patch busy_patch(void) {
    ma_patch p = ma_patch_tepih;
    p.vco1.tri_sine_level = .2f;
    p.vco2.tri_saw_level = .2f;
    p.vco1.sine_level = .1f;
    p.vco2.pulse_level = .2f;
    p.sync_amount = .3f;
    p.sync_softness = .4f;
    p.crossmod_amount = .1f;
    p.noise_level = .05f;
    p.raster_mix = .3f;
    p.raster_position = .4f;
    p.raster_warp = .3f;
    p.bcs_amount = .2f;
    p.bcs_regime = .4f;
    p.mozaik_mix = .3f;
    p.mixer_pressure = .3f;
    p.formant_mix = .3f;
    p.formant_vowel = .4f;
    p.grain_mix = .2f;
    p.body_drive = .3f;
    p.width = .5f;
    return p;
}

/* The patch field a target is, for the referee (or nullptr: the cutoff,
 * which moves in octaves). */
static float *field(ma_patch *p, ma_voice_target t) {
    ma_vco_controls *v = t <= MA_VT_VCO1_TRI_SAW ? &p->vco1 : &p->vco2;
    switch (t) {
    case MA_VT_VCO1_SAW: case MA_VT_VCO2_SAW: return &v->saw_level;
    case MA_VT_VCO1_PULSE: case MA_VT_VCO2_PULSE: return &v->pulse_level;
    case MA_VT_VCO1_TRIANGLE: case MA_VT_VCO2_TRIANGLE: return &v->triangle_level;
    case MA_VT_VCO1_SINE: case MA_VT_VCO2_SINE: return &v->sine_level;
    case MA_VT_VCO1_PULSE_WIDTH: case MA_VT_VCO2_PULSE_WIDTH: return &v->pulse_width;
    case MA_VT_VCO1_TRI_SINE: case MA_VT_VCO2_TRI_SINE: return &v->tri_sine_level;
    case MA_VT_VCO1_TRI_SAW: case MA_VT_VCO2_TRI_SAW: return &v->tri_saw_level;
    case MA_VT_VCO2_LEVEL: return &p->vco2_level;
    case MA_VT_VCO2_FINE_CENTS: return &p->vco2_fine_cents;
    case MA_VT_SYNC: return &p->sync_amount;
    case MA_VT_SYNC_SOFTNESS: return &p->sync_softness;
    case MA_VT_CROSSMOD: return &p->crossmod_amount;
    case MA_VT_NOISE: return &p->noise_level;
    case MA_VT_RASTER_MIX: return &p->raster_mix;
    case MA_VT_RASTER_POSITION: return &p->raster_position;
    case MA_VT_RASTER_WARP: return &p->raster_warp;
    case MA_VT_BCS_AMOUNT: return &p->bcs_amount;
    case MA_VT_BCS_REGIME: return &p->bcs_regime;
    case MA_VT_MOZAIK_MIX: return &p->mozaik_mix;
    case MA_VT_MOZAIK_SLOPE: return &p->mozaik_slope;
    case MA_VT_MOZAIK_CONTRAST: return &p->mozaik_contrast;
    case MA_VT_MOZAIK_DRIFT: return &p->mozaik_drift;
    case MA_VT_MIXER_PRESSURE: return &p->mixer_pressure;
    case MA_VT_RESONANCE: return &p->filter_resonance;
    case MA_VT_FILTER_DRIVE: return &p->filter_drive;
    case MA_VT_ENV_AMOUNT: return &p->filter_env_amount;
    case MA_VT_KEYTRACK: return &p->filter_keytrack;
    case MA_VT_FORMANT_MIX: return &p->formant_mix;
    case MA_VT_FORMANT_VOWEL: return &p->formant_vowel;
    case MA_VT_FORMANT_SHIFT: return &p->formant_shift;
    case MA_VT_GRAIN_MIX: return &p->grain_mix;
    case MA_VT_BODY_DRIVE: return &p->body_drive;
    case MA_VT_WIDTH: return &p->width;
    default: return nullptr;
    }
}

/* The targets whose smoother target is the patch field itself (no identity
 * delta and no other law between them): for these a route from a knob at 1
 * is the same as moving the field by the route's share, bit for bit. */
static bool plain(ma_voice_target t) {
    switch (t) {
    case MA_VT_SYNC: case MA_VT_CROSSMOD: case MA_VT_MOZAIK_MIX: case MA_VT_MOZAIK_CONTRAST:
    case MA_VT_MOZAIK_DRIFT: case MA_VT_CUTOFF_HZ: case MA_VT_RESONANCE: case MA_VT_FILTER_DRIVE:
    case MA_VT_ENV_AMOUNT: case MA_VT_KEYTRACK: case MA_VT_BODY_DRIVE: case MA_VT_WIDTH:
    case MA_VT_MOZAIK_SLOPE:       /* snapped to detents after the offset */
        return false;
    default:
        return true;
    }
}

/* The chord through a pool whose rack holds `spec`, with knob 1 at `knob`
 * from the start; block size `block`, mode as render_pool. */
static uint64_t render_voice(const ma_patch *patch, const ma_rack_spec *spec, float knob, int mode, size_t block,
                             unsigned frames_n) {
    ma_voice_pool_config config = ma_voice_pool_default_config;
    config.limit = 8;
    config.engine = mode == 1 ? MA_POOL_ENGINE_SCALAR : MA_POOL_ENGINE_AUTO;
    if (!ma_voice_pool_init(&pool, 48000, &config, patch)) return 0;
    ma_rack_init(&rack, 48000);
    ma_rack_set_knob(&rack, 0, knob);
    if (!ma_rack_apply(&rack, spec)) return 0;
    ma_rack_settle(&rack);
    ma_voice_pool_attach_rack(&pool, &rack);
    static const uint8_t chord[] = { 48, 55, 60, 64 };
    for (unsigned i = 0; i < sizeof chord; i++) (void)ma_voice_pool_note_on(&pool, 0, chord[i], 100);
    for (size_t at = 0; at < frames_n;) {
        size_t n = frames_n - at < block ? frames_n - at : block;
        if (at < frames_n / 2 && at + n > frames_n / 2) n = frames_n / 2 - at;   /* split at the release */
        if (at == frames_n / 2)
            for (unsigned i = 0; i < sizeof chord; i++) (void)ma_voice_pool_note_off(&pool, 0, chord[i], 64);
        if (mode == 2)
            for (size_t i = 0; i < n; i++) frames[at + i] = ma_voice_pool_tick(&pool);
        else
            ma_voice_pool_render(&pool, frames + at, n);
        at += n;
    }
    return hash_frames(frames, frames_n, 0);
}

static ma_rack_spec voice_route(ma_mod_source source, ma_voice_target target, float depth) {
    ma_rack_spec s = { 0 };
    route(&s, 0, source, MA_MOD_ID_VOICE, target, depth);
    return s;
}

static void test_voice_bypass(void) {
    static const ma_patch *const patches[] = { &ma_patch_tepih, &ma_patch_lead, &ma_patch_granica };
    ma_patch busy = busy_patch();
    ma_rack_spec chain = working_chain(), none = { 0 };
    for (unsigned p = 0; p < 4; p++) {
        const ma_patch *patch = p < 3 ? patches[p] : &busy;
        for (int mode = 0; mode < 3; mode++) {
            uint64_t dry = render_voice(patch, &none, 0, mode, BLOCK, POOL_FRAMES);
            uint64_t wet = render_voice(patch, &chain, 0, mode, BLOCK, POOL_FRAMES);
            /* Every voice target routed at depth 0, and from a knob at 0. */
            ma_rack_spec zero = none, rest = chain;
            unit(&zero, MA_MOD_UNIT_LFO1);
            unit(&rest, MA_MOD_UNIT_LFO1);
            for (unsigned j = 0; j < MA_MOD_ROUTES; j++) {
                route(&zero, j, j & 1 ? MA_MOD_KNOB1 : MA_MOD_LFO1, MA_MOD_ID_VOICE, (j * 5) % MA_VOICE_TARGET_COUNT,
                      j & 1 ? .5f : 0);
                route(&rest, j, j & 1 ? MA_MOD_KNOB1 : MA_MOD_LFO1, MA_MOD_ID_VOICE, (j * 7) % MA_VOICE_TARGET_COUNT,
                      j & 1 ? -.5f : 0);
            }
            CHECK(ma_rack_spec_valid(&zero) && ma_rack_spec_valid(&rest), "the zero specs are valid");
            CHECK(dry && render_voice(patch, &zero, 0, mode, BLOCK, POOL_FRAMES) == dry,
                  "patch %u mode %d: voice routes at depth 0 or from a knob at 0 change nothing", p, mode);
            CHECK(render_voice(patch, &rest, 0, mode, BLOCK, POOL_FRAMES) == wet,
                  "patch %u mode %d: the same beside a working chain", p, mode);
        }
    }
}

static void test_voice_engines(void) {
    /* Vector, scalar and per-frame render, and block sizes 1, 17, 128 and
     * 1000, agree with routes into the voice at work: from an LFO and the
     * note envelope (the bus runs ahead) and from the follower (one frame
     * at a time). */
    ma_patch busy = busy_patch();
    for (int follow = 0; follow < 2; follow++) {
        ma_rack_spec s = working_chain();
        unit(&s, MA_MOD_UNIT_LFO1);
        unit(&s, MA_MOD_UNIT_NOTEENV);
        unit(&s, MA_MOD_UNIT_FOLLOW);
        s.mod.unit[MA_MOD_UNIT_LFO1].param[MA_LFO_RATE_HZ] = 3;
        route(&s, 0, MA_MOD_LFO1, MA_MOD_ID_VOICE, MA_VT_CUTOFF_HZ, .15f);
        route(&s, 1, MA_MOD_NOTEENV, MA_MOD_ID_VOICE, MA_VT_RASTER_POSITION, .4f);
        route(&s, 2, MA_MOD_LFO1, MA_MOD_ID_VOICE, MA_VT_FORMANT_VOWEL, .3f);
        route(&s, 3, MA_MOD_KNOB1, MA_MOD_ID_VOICE, MA_VT_WIDTH, -.3f);
        route(&s, 4, MA_MOD_LFO1, 2, MA_SATURATOR_DRIVE, .3f);          /* and one into the rack */
        if (follow) route(&s, 5, MA_MOD_FOLLOW, MA_MOD_ID_VOICE, MA_VT_VCO1_PULSE_WIDTH, .5f);
        CHECK(ma_rack_spec_valid(&s), "the engine spec is valid");
        uint64_t want = render_voice(&busy, &s, .5f, 0, BLOCK, POOL_FRAMES);
        CHECK(render_voice(&busy, &s, .5f, 1, BLOCK, POOL_FRAMES) == want, "follow %d: scalar engine", follow);
        CHECK(render_voice(&busy, &s, .5f, 2, BLOCK, POOL_FRAMES) == want, "follow %d: per-frame tick", follow);
        static const size_t BLOCKS[] = { 1, 17, 1000 };
        for (unsigned k = 0; k < 3; k++)
            CHECK(render_voice(&busy, &s, .5f, 0, BLOCKS[k], 12000) == render_voice(&busy, &s, .5f, 1, 128, 12000),
                  "follow %d: block size %zu", follow, BLOCKS[k]);
        printf("  voice routes%s: %016llx\n", follow ? " with the follower" : "", (unsigned long long)want);
    }
}

static void test_voice_targets(void) {
    /* Every target: a knob at 1 through a route of depth d (d of its range)
     * moves the sound; where the target's smoother target is the patch field
     * itself, it equals the patch with the field moved by d of its range,
     * bit for bit, on both engines. */
    ma_patch busy = busy_patch();
    uint64_t base = render_voice(&busy, &(ma_rack_spec){ 0 }, 1, 0, BLOCK, 24000);
    unsigned moved = 0, exact = 0, plain_count = 0;
    for (unsigned t = 0; t < MA_VOICE_TARGET_COUNT; t++) {
        ma_rack_param_info info;
        CHECK(ma_voice_target_info((ma_voice_target)t, &info), "target %u has a range", t);
        float *f = field(&busy, (ma_voice_target)t);
        float now = f ? *f : busy.filter_cutoff_hz;
        float d = info.curve == MA_RACK_LOG ? -.1f : now + .2f * (info.maximum - info.minimum) <= info.maximum ? .2f : -.2f;
        ma_rack_spec s = voice_route(MA_MOD_KNOB1, (ma_voice_target)t, d);
        uint64_t routed = render_voice(&busy, &s, 1, 0, BLOCK, 24000);
        CHECK(routed && routed != base, "target %u moves the sound", t);
        CHECK(render_voice(&busy, &s, 1, 1, BLOCK, 24000) == routed, "target %u: both engines agree", t);
        moved += routed != base;
        if (!f || !plain((ma_voice_target)t)) continue;
        plain_count++;
        ma_patch edited = busy;
        *field(&edited, (ma_voice_target)t) = now + d * (info.maximum - info.minimum);
        uint64_t authored = render_voice(&edited, &(ma_rack_spec){ 0 }, 1, 0, BLOCK, 24000);
        CHECK(authored == routed, "target %u: a route equals the field moved by its share", t);
        exact += authored == routed;
    }
    CHECK(moved == MA_VOICE_TARGET_COUNT, "%u of %d targets move the sound", moved, MA_VOICE_TARGET_COUNT);
    printf("  voice targets: %u move the sound, %u of %u plain ones equal the edited patch\n", moved, exact,
           plain_count);
    /* A route brings Glas in from a patch without it, as the patch with the
     * mix would; and the cutoff moves the voice's effective cutoff by the
     * route's octaves. */
    ma_patch dry = ma_patch_tepih, sung = ma_patch_tepih;
    sung.formant_mix = .25f;
    ma_rack_spec glas = voice_route(MA_MOD_KNOB1, MA_VT_FORMANT_MIX, .25f);
    CHECK(render_voice(&dry, &glas, 1, 0, BLOCK, 24000) == render_voice(&sung, &(ma_rack_spec){ 0 }, 1, 0, BLOCK, 24000),
          "a route into the formant mix brings Glas in as the patch does");
    CHECK(render_voice(&dry, &glas, 1, 1, BLOCK, 24000) == render_voice(&sung, &(ma_rack_spec){ 0 }, 1, 1, BLOCK, 24000),
          "the same on the scalar engine");
    ma_rack_spec down = voice_route(MA_MOD_KNOB1, MA_VT_CUTOFF_HZ, -.1f);
    (void)render_voice(&dry, &(ma_rack_spec){ 0 }, 1, 2, BLOCK, 4800);
    float open = pool.slot[0].voice.filter_cutoff_effective_hz;
    (void)render_voice(&dry, &down, 1, 2, BLOCK, 4800);
    float closed = pool.slot[0].voice.filter_cutoff_effective_hz;
    double octaves = log2((double)open / closed);
    CHECK(fabs(octaves - .996578) < .02, "the cutoff moves by a tenth of its 9.97 octaves: %.4f", octaves);
    /* The validity rules: any source, any target, a param past the targets
     * refused, and the file names (ma_patch_file.c) round-trip in hosted.c. */
    ma_rack_spec lfo = voice_route(MA_MOD_LFO1, MA_VT_NOISE, .5f), past = voice_route(MA_MOD_KNOB1, MA_VOICE_TARGET_COUNT, .5f);
    CHECK(!ma_rack_spec_valid(&lfo), "an LFO that is off cannot drive the voice");
    unit(&lfo, MA_MOD_UNIT_LFO1);
    CHECK(ma_rack_spec_valid(&lfo) && !ma_rack_spec_valid(&past), "an LFO drives the voice; a target past the list is refused");
}

int main(void) {
    test_bypass();
    test_lfo();
    test_follow();
    test_noteenv();
    test_controls();
    test_mapping();
    test_eq_route();
    test_mix_route();
    test_self_routes();
    test_clicks();
    test_validation();
    test_parity();
    test_sweeps();
    test_voice_bypass();
    test_voice_engines();
    test_voice_targets();
    printf("  sizes: rack %zu, bus %zu, spec %zu bytes\n", sizeof(ma_rack), sizeof(ma_modbus), sizeof(ma_rack_spec));
    printf("ma modbus: %u checks, %u failures\n", checks, failures);
    return failures != 0;
}
