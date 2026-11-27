/* Shared implementation boundary for the one-card and five-card outputs. */
#ifndef MA_INTERNAL_H
#define MA_INTERNAL_H

#include "mamutanalog.h"

[[nodiscard]] float ma_voice_tick_raw(ma_synth *s);
[[nodiscard]] ma_frame ma_output_render(ma_output_state *output, ma_rack *rack,
    float mid, float side, float drive, float load, float master);
/* ma_output_render in two halves around the rack, for a block-wise host:
 * front = body and DC block, back = master and safety. */
[[nodiscard]] ma_frame ma_output_front(ma_output_state *output, float mid, float side,
    float drive, float load, bool *finite);
[[nodiscard]] ma_frame ma_output_back(ma_output_state *output, ma_frame x, float master,
    bool finite);
/* AVX2 wavefront of a settled EQ block (ma_rack_lanes.c): the active bands
 * of `b` over n frames, in to out, the same float operations per band and
 * sample as the scalar tick. False when the CPU or build has no AVX2. */
[[nodiscard]] bool ma_rack_eq_wavefront(ma_rack_block *b, uint8_t active, const ma_frame *in,
    ma_frame *out, size_t n);

/* The chorus and reverb kernels (ma_effects.c), shared by ma_effects and the
 * rack's blocks. A restart is O(1): nothing is cleared (RKD7). The caller
 * passes values already in range. `gate` scales the input written into the
 * line (not the dry path): 1 is the kernel as it always was, and a block
 * that starts from an empty line ramps it from 0, so its first delayed copy
 * does not begin with a step. */
void ma_chorus_restart(ma_chorus *c);
void ma_reverb_restart(ma_reverb *r);
[[nodiscard]] unsigned ma_chorus_length(float sample_rate_hz);
[[nodiscard]] unsigned ma_reverb_length(float sample_rate_hz);
[[nodiscard]] ma_frame ma_chorus_tick(ma_chorus *c, float mix, float depth, float rate_hz,
    float sample_rate_hz, float gate, ma_fx_meter *meter, ma_frame in);
[[nodiscard]] ma_frame ma_reverb_tick(ma_reverb *r, float mix, float size, float damping,
    float gate, ma_fx_meter *meter, ma_frame in);

/* The 6 ms linear ramp of the rack and its bus (the voice's smoother
 * convention), and the freestanding 2^x and log2 x they share. */
static inline void ma_ramp_snap(ma_smoother *s, float v) {
    *s = (ma_smoother){ .current = v, .target = v };
}
static inline bool ma_ramp_to(ma_smoother *s, float target, uint16_t frames) {
    if (target == s->target) return false;
    s->target = target;
    s->remaining = frames;
    s->step = (target - s->current) / (float)frames;
    return true;
}
static inline float ma_ramp_next(ma_smoother *s) {
    if (s->remaining == 0) return s->current;
    s->current += s->step;
    if (--s->remaining == 0) s->current = s->target;
    return s->current;
}
static inline void ma_ramp_finish(ma_smoother *s) {
    s->current = s->target;
    s->remaining = 0;
}

/* 2^x for |x| < 126: integer part into the exponent, 2^(f - .5) by its
 * degree-7 Taylor series in (f - .5) ln 2, error below 1e-8 relative. */
static inline float ma_exp2_approx(float x) {
    if (!(x > -126.0f)) x = -126.0f;
    if (x > 126.0f) x = 126.0f;
    int32_t i = (int32_t)x;
    if ((float)i > x) i--;
    float t = (x - (float)i - .5f) * .693147181f;
    float p = 1 + t * (1 + t * (.5f + t * (1.0f / 6 + t * (1.0f / 24
            + t * (1.0f / 120 + t * (1.0f / 720 + t * (1.0f / 5040)))))));
    union { uint32_t u; float f; } scale = { .u = (uint32_t)(i + 127) << 23 };
    return p * 1.41421356f * scale.f;
}

/* log2(x) for a positive normal x: the exponent, plus 2 atanh(z) / ln 2 with
 * z = (m - 1) / (m + 1) for the mantissa m in [sqrt(1/2), sqrt 2), by its
 * odd series to z^9; error below 3e-7. */
static inline float ma_log2_approx(float x) {
    union { float f; uint32_t u; } v = { .f = x };
    int32_t e = (int32_t)(v.u >> 23 & 255u) - 127;
    v.u = (v.u & UINT32_C(0x007fffff)) | UINT32_C(0x3f800000);
    float m = v.f;
    if (m > 1.41421356f) {
        m *= .5f;
        e++;
    }
    float z = (m - 1) / (m + 1), z2 = z * z;
    float p = z * (1 + z2 * (1.0f / 3 + z2 * (1.0f / 5 + z2 * (1.0f / 7 + z2 * (1.0f / 9)))));
    return (float)e + p * 2.88539008f;
}

/* A route bound to its target's range, and the target's value under the
 * sum of its routes (RKD15): linear values move by sum times the range,
 * logarithmic ones by that many times the range in octaves, and the result
 * is clamped to the range. */
static inline ma_rack_mod ma_mod_bind(const ma_rack_param_info *info, unsigned source, unsigned param,
                                      unsigned place, unsigned unit) {
    bool log = info->curve == MA_RACK_LOG;
    return (ma_rack_mod){
        .source = (uint8_t)source, .param = (uint8_t)param, .place = (uint8_t)place, .unit = (uint8_t)unit,
        .log = log, .span = log ? ma_log2_approx(info->maximum / info->minimum) : info->maximum - info->minimum,
        .minimum = info->minimum, .maximum = info->maximum,
    };
}
static inline float ma_mod_value(const ma_rack_mod *m, float value, float sum) {
    if (sum == 0.0f) return value;               /* a source at rest moves nothing, bit for bit */
    float v = m->log ? value * ma_exp2_approx(sum * m->span) : value + sum * m->span;
    return v < m->minimum ? m->minimum : v > m->maximum ? m->maximum : v;
}

/* The modulation bus (ma_modbus.c), driven by its rack (RK3).
 * - valid: the units alone; the routes are checked against the rack's spec.
 * - apply: between frames; false when nothing in play changed.
 * - tick: one frame. The sources are evaluated from the state the last
 *   frame left (so `follow` is one frame late), then the follower hears
 *   `input`, this frame's rack input.
 * - settle: every ramp finished, the routes in the spec's order. */
[[nodiscard]] bool ma_mod_units_valid(const ma_mod_spec *spec);
void ma_modbus_init(ma_modbus *bus);
void ma_modbus_apply(ma_modbus *bus, const ma_mod_spec *spec, uint16_t smooth_frames);
void ma_modbus_settle(ma_modbus *bus);
void ma_modbus_reset(ma_modbus *bus);
void ma_modbus_tick(ma_modbus *bus, float sample_rate_hz, float tempo_bpm, uint16_t smooth_frames,
                    ma_frame input);
/* The tick in two halves (RK3b): step evaluates this frame's sources from
 * the state the last frame left; hear lets the follower take this frame's
 * input with the follower's settings of the frame it was stepped in.
 * frame_of records what the rack's blocks read; use replays it. */
void ma_modbus_step(ma_modbus *bus, float sample_rate_hz, float tempo_bpm, uint16_t smooth_frames);
void ma_modbus_hear(ma_modbus *bus, float sample_rate_hz, const ma_mod_frame *frame, ma_frame input);
void ma_modbus_frame_of(const ma_modbus *bus, ma_mod_frame *frame);
void ma_modbus_use(ma_modbus *bus, const ma_mod_frame *frame);
/* The macros as the voice hears them: with the mod wheel and the channel
 * pressure folded in (ma_controls.c). */
void ma_macro_effective(const float macro[MA_MACRO_COUNT], float pressure, float wheel,
                        float effective[MA_MACRO_COUNT]);

void ma_voice_tick_controls(ma_synth *s);
void ma_voice_snap_controls(ma_synth *s);
void ma_voice_patch_controls(ma_synth *s, const ma_patch *patch);
[[nodiscard]] float ma_voice_tick_detuned(ma_synth *s, float cents);
/* The VCO-2 pitch law alone (docs/ma-vco-plan.md), for its referee: the
 * frequency one trimmed core gives for an ideal frequency `hz`, `octaves`
 * from A4. */
[[nodiscard]] float ma_voice_vco_law_hz(float hz, float octaves, float extra_hz,
                                        float dead_s, float temp_k);

/* Vector lanes (ma_lanes.c): eight pool voices per AVX2 vector. Gather the
 * awake slots after begin, tick once per frame, scatter before the slots'
 * ma_synth state is read again. Lanes without a gathered voice output 0. */
[[nodiscard]] bool ma_lanes_supported(void);
void ma_lanes_begin(ma_voice_lanes *b);
void ma_lanes_gather(ma_voice_lanes *b, unsigned lane, const ma_synth *s);
void ma_lanes_scatter(const ma_voice_lanes *b, unsigned lane, ma_synth *s);
void ma_lanes_tick(ma_voice_lanes *b, ma_synth *const voice[MA_LANES],
                   const float detune_cents[MA_LANES], float out[MA_LANES]);
#endif
