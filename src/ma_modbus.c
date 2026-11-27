/* The insert rack's modulation bus (RK3): two LFOs, an envelope follower on
 * the rack's input, a note-triggered ADSR, four knobs, the effective macros,
 * the mod wheel and channel pressure, and the routes that carry them to rack
 * parameters. Freestanding C23: no OS, no libm, no allocation. Plan and
 * decisions: docs/ma-rack-plan.md (RKD13..RKD20, RKD36 on). */
#include <stddef.h>

#include "ma_internal.h"

static constexpr float EDGE_SECONDS = .002f;     /* RKD16 [decision] */
static constexpr float LN1000 = 6.90775528f;     /* the voice's envelope law */
static constexpr float LOG2_10 = 3.32192809f;
static constexpr float TWO_64 = 18446744073709551616.0f;

/* --- the units' settings ---------------------------------------------------- */

static const ma_rack_param_info LFO_INFO[MA_LFO_PARAM_COUNT] = {
    [MA_LFO_SHAPE]   = { 0, MA_LFO_SHAPE_COUNT - 1, MA_LFO_SINE, MA_RACK_STEPPED },
    [MA_LFO_SYNC]    = { 0, MA_LFO_SYNC_COUNT - 1, MA_LFO_SYNC_FREE, MA_RACK_STEPPED },
    [MA_LFO_RATE_HZ] = { .01f, 40, 1, MA_RACK_LOG },
    [MA_LFO_DEPTH]   = { 0, 1, 1, MA_RACK_LINEAR },
};
/* The gain's initial value brings the rack's measured chord peaks (about
 * -20 dBFS, docs/ma-rack-rk1.md) to 1 [decision]. */
static const ma_rack_param_info FOLLOW_INFO[MA_FOLLOW_PARAM_COUNT] = {
    [MA_FOLLOW_ATTACK_MS]  = { .1f, 200, 5, MA_RACK_LOG },
    [MA_FOLLOW_RELEASE_MS] = { 5, 2000, 150, MA_RACK_LOG },
    [MA_FOLLOW_GAIN_DB]    = { 0, 48, 20, MA_RACK_LINEAR },
};
static const ma_rack_param_info NOTEENV_INFO[MA_NOTEENV_PARAM_COUNT] = {
    [MA_NOTEENV_ATTACK_MS]  = { 1, 20000, 5, MA_RACK_LOG },
    [MA_NOTEENV_DECAY_MS]   = { 1, 20000, 300, MA_RACK_LOG },
    [MA_NOTEENV_SUSTAIN]    = { 0, 1, .5f, MA_RACK_LINEAR },
    [MA_NOTEENV_RELEASE_MS] = { 1, 20000, 300, MA_RACK_LOG },
    [MA_NOTEENV_LEGATO]     = { 0, 1, 0, MA_RACK_TOGGLE },
};
static const struct { const ma_rack_param_info *info; unsigned count; } UNIT[MA_MOD_UNIT_COUNT] = {
    [MA_MOD_UNIT_LFO1]    = { LFO_INFO, MA_LFO_PARAM_COUNT },
    [MA_MOD_UNIT_LFO2]    = { LFO_INFO, MA_LFO_PARAM_COUNT },
    [MA_MOD_UNIT_FOLLOW]  = { FOLLOW_INFO, MA_FOLLOW_PARAM_COUNT },
    [MA_MOD_UNIT_NOTEENV] = { NOTEENV_INFO, MA_NOTEENV_PARAM_COUNT },
};

/* RK3b: the voice's targets, in the controls' own units (the ranges of the
 * patch file's fields; the mozaik contrast is its 0..1 control). */
#define LIN(lo, hi) { lo, hi, 0, MA_RACK_LINEAR }
static const ma_rack_param_info VOICE_INFO[MA_VOICE_TARGET_COUNT] = {
    [MA_VT_VCO1_SAW] = LIN(0, 1), [MA_VT_VCO1_PULSE] = LIN(0, 1), [MA_VT_VCO1_TRIANGLE] = LIN(0, 1),
    [MA_VT_VCO1_SINE] = LIN(0, 1), [MA_VT_VCO1_PULSE_WIDTH] = LIN(.05f, .95f),
    [MA_VT_VCO1_TRI_SINE] = LIN(0, 1), [MA_VT_VCO1_TRI_SAW] = LIN(0, 1),
    [MA_VT_VCO2_SAW] = LIN(0, 1), [MA_VT_VCO2_PULSE] = LIN(0, 1), [MA_VT_VCO2_TRIANGLE] = LIN(0, 1),
    [MA_VT_VCO2_SINE] = LIN(0, 1), [MA_VT_VCO2_PULSE_WIDTH] = LIN(.05f, .95f),
    [MA_VT_VCO2_TRI_SINE] = LIN(0, 1), [MA_VT_VCO2_TRI_SAW] = LIN(0, 1),
    [MA_VT_VCO2_LEVEL] = LIN(0, 1), [MA_VT_VCO2_FINE_CENTS] = LIN(-50, 50),
    [MA_VT_SYNC] = LIN(0, 1), [MA_VT_SYNC_SOFTNESS] = LIN(0, 1), [MA_VT_CROSSMOD] = LIN(0, 1),
    [MA_VT_NOISE] = LIN(0, 1),
    [MA_VT_RASTER_MIX] = LIN(0, 1), [MA_VT_RASTER_POSITION] = LIN(0, 1), [MA_VT_RASTER_WARP] = LIN(0, 1),
    [MA_VT_BCS_AMOUNT] = LIN(0, 1), [MA_VT_BCS_REGIME] = LIN(0, 1),
    [MA_VT_MOZAIK_MIX] = LIN(0, 1), [MA_VT_MOZAIK_SLOPE] = LIN(0, 1), [MA_VT_MOZAIK_CONTRAST] = LIN(0, 1),
    [MA_VT_MOZAIK_DRIFT] = LIN(0, 1),
    [MA_VT_MIXER_PRESSURE] = LIN(0, 1),
    [MA_VT_CUTOFF_HZ] = { 20, 20000, 0, MA_RACK_LOG },
    [MA_VT_RESONANCE] = LIN(0, 1), [MA_VT_FILTER_DRIVE] = LIN(0, 1), [MA_VT_ENV_AMOUNT] = LIN(0, 1),
    [MA_VT_KEYTRACK] = LIN(0, 1),
    [MA_VT_FORMANT_MIX] = LIN(0, 1), [MA_VT_FORMANT_VOWEL] = LIN(0, 1), [MA_VT_FORMANT_SHIFT] = LIN(-1, 1),
    [MA_VT_GRAIN_MIX] = LIN(0, 1),
    [MA_VT_BODY_DRIVE] = LIN(0, 1), [MA_VT_WIDTH] = LIN(0, 1),
};
#undef LIN

bool ma_voice_target_info(ma_voice_target target, ma_rack_param_info *info) {
    if (!info || target >= MA_VOICE_TARGET_COUNT) return false;
    *info = VOICE_INFO[target];
    return true;
}

unsigned ma_mod_unit_param_count(ma_mod_unit unit) {
    return unit < MA_MOD_UNIT_COUNT ? UNIT[unit].count : 0;
}

bool ma_mod_unit_param_info_at(ma_mod_unit unit, unsigned index, ma_rack_param_info *info) {
    if (!info || unit >= MA_MOD_UNIT_COUNT || index >= UNIT[unit].count) return false;
    *info = UNIT[unit].info[index];
    return true;
}

void ma_mod_unit_init(ma_mod_unit_spec *spec, ma_mod_unit unit) {
    if (!spec) return;
    *spec = (ma_mod_unit_spec){ 0 };
    if (unit >= MA_MOD_UNIT_COUNT) return;
    spec->on = true;
    for (unsigned i = 0; i < UNIT[unit].count; i++) spec->param[i] = UNIT[unit].info[i].initial;
}

bool ma_mod_source_bipolar(ma_mod_source source) {
    return source == MA_MOD_LFO1 || source == MA_MOD_LFO2;
}

float ma_lfo_sync_beats(unsigned sync) {
    if (sync < MA_DELAY_SYNC_COUNT) return ma_delay_sync_beats(sync);
    return sync == MA_LFO_SYNC_2 ? 8.0f : sync == MA_LFO_SYNC_4 ? 16.0f : sync == MA_LFO_SYNC_8 ? 32.0f : 0.0f;
}

float ma_mod_apply(const ma_rack_param_info *info, float value, float offset) {
    if (!info) return value;
    ma_rack_mod bound = ma_mod_bind(info, 0, 0, 0, 0);
    return ma_mod_value(&bound, value, offset);
}

static bool finite(float x) { return x >= -FLT_MAX && x <= FLT_MAX; }

bool ma_mod_units_valid(const ma_mod_spec *spec) {
    if (!spec) return false;
    for (unsigned u = 0; u < MA_MOD_UNIT_COUNT; u++) {
        const ma_mod_unit_spec *s = &spec->unit[u];
        for (unsigned i = 0; i < MA_MOD_UNIT_PARAMS; i++) {
            float v = s->param[i];
            if (!s->on || i >= UNIT[u].count) {
                if (v != 0) return false;
                continue;
            }
            const ma_rack_param_info *info = &UNIT[u].info[i];
            if (!finite(v) || v < info->minimum || v > info->maximum) return false;
            if (info->curve == MA_RACK_TOGGLE && v != 0 && v != 1) return false;
            if (info->curve == MA_RACK_STEPPED && v != (float)(int)v) return false;
        }
    }
    return true;
}

/* --- routes against a spec ---------------------------------------------------- */

static bool unit_target(uint32_t target) { return target >= MA_MOD_ID_LFO1 && target <= MA_MOD_ID_NOTEENV; }

bool ma_mod_target_info(const ma_rack_spec *spec, const ma_mod_route *route, ma_rack_param_info *info) {
    if (!spec || !route || !info || !route->target) return false;
    if (route->target == MA_MOD_ID_VOICE) return ma_voice_target_info((ma_voice_target)route->param, info);
    if (unit_target(route->target)) {
        unsigned u = route->target - MA_MOD_ID_LFO1;
        if (!spec->mod.unit[u].on) return false;
        /* RKD17: an LFO's rate and depth, the noteenv's three times. */
        bool open = u <= MA_MOD_UNIT_LFO2 ? route->param == MA_LFO_RATE_HZ || route->param == MA_LFO_DEPTH
                  : u == MA_MOD_UNIT_NOTEENV && (route->param == MA_NOTEENV_ATTACK_MS
                        || route->param == MA_NOTEENV_DECAY_MS || route->param == MA_NOTEENV_RELEASE_MS);
        return open && ma_mod_unit_param_info_at((ma_mod_unit)u, route->param, info);
    }
    for (unsigned i = 0; i < MA_RACK_SLOTS; i++) {
        const ma_rack_slot_spec *s = &spec->slot[i];
        if (s->kind == MA_RACK_EMPTY || s->id != route->target) continue;
        if (route->param == MA_MOD_PARAM_MIX) {
            *info = (ma_rack_param_info){ 0, 1, ma_rack_mix_initial(s->kind), MA_RACK_LINEAR };
            return true;
        }
        if (!ma_rack_param_info_at(s->kind, route->param, info)) return false;
        if (info->curve != MA_RACK_LINEAR && info->curve != MA_RACK_LOG) return false;
        if (s->kind == MA_RACK_EQ && route->param >= MA_EQ_FIRST_BAND
            && (float)((route->param - MA_EQ_FIRST_BAND) / MA_EQ_BAND_FIELDS) >= s->param[MA_EQ_BAND_COUNT])
            return false;
        return true;
    }
    return false;
}

bool ma_mod_route_fits(const ma_rack_spec *spec, const ma_mod_route *route) {
    if (!spec || !route || route->source == MA_MOD_NONE || route->source >= MA_MOD_SOURCE_COUNT) return false;
    if (!finite(route->depth) || route->depth < -1 || route->depth > 1) return false;
    if (route->source <= MA_MOD_NOTEENV && !spec->mod.unit[route->source - 1].on) return false;
    ma_rack_param_info info;
    if (!ma_mod_target_info(spec, route, &info)) return false;
    /* One order of evaluation: the plain values and the follower, then the
     * noteenv, then the LFOs. */
    bool from_lfo = route->source == MA_MOD_LFO1 || route->source == MA_MOD_LFO2;
    if (route->target == MA_MOD_ID_LFO1 || route->target == MA_MOD_ID_LFO2) return !from_lfo;
    if (route->target == MA_MOD_ID_NOTEENV) return !from_lfo && route->source != MA_MOD_NOTEENV;
    return true;
}

unsigned ma_rack_spec_prune_routes(ma_rack_spec *spec) {
    unsigned dropped = 0;
    for (unsigned j = 0; spec && j < MA_MOD_ROUTES; j++) {
        ma_mod_route *route = &spec->mod.route[j];
        if (route->source == MA_MOD_NONE || ma_mod_route_fits(spec, route)) continue;
        *route = (ma_mod_route){ 0 };
        dropped++;
    }
    return dropped;
}

bool ma_rack_spec_modulated(const ma_rack_spec *spec) {
    if (!spec) return false;
    for (unsigned u = 0; u < MA_MOD_UNIT_COUNT; u++)
        if (spec->mod.unit[u].on) return true;
    for (unsigned j = 0; j < MA_MOD_ROUTES; j++)
        if (spec->mod.route[j].source != MA_MOD_NONE) return true;
    return false;
}

/* --- LFO shapes ------------------------------------------------------------------ */

/* Cycle `cycle` of LFO `lfo` draws one value in [-1, 1): a function of the
 * seed and the cycle's number alone, so the random shapes need no state. */
static float draw(uint64_t seed, unsigned lfo, uint32_t cycle) {
    uint64_t state = seed ^ ((((uint64_t)lfo + 1) << 32 | cycle) * UINT64_C(0xd1b54a32d192ed03));
    return (float)(tw_splitmix64(&state) >> 40) / 8388608.0f - 1.0f;
}

float ma_lfo_wave(ma_lfo_shape shape, float t, float edge, uint64_t seed, unsigned lfo, uint32_t cycle) {
    if (!(edge > 1e-6f)) edge = 1e-6f;
    if (edge > .5f) edge = .5f;
    switch (shape) {
    case MA_LFO_SINE: return tw_sin_turns(t);
    case MA_LFO_TRIANGLE: return t < .25f ? 4 * t : t < .75f ? 2 - 4 * t : 4 * t - 4;
    case MA_LFO_SAW: {
        float rise = 1 - edge;
        return t < rise ? 2 * t / rise - 1 : 1 - 2 * (t - rise) / edge;
    }
    case MA_LFO_SQUARE:
        return t < edge ? 2 * t / edge - 1 : t < .5f ? 1.0f : t < .5f + edge ? 1 - 2 * (t - .5f) / edge : -1.0f;
    case MA_LFO_HOLD: {
        float now = draw(seed, lfo, cycle);
        if (t >= edge) return now;
        float before = draw(seed, lfo, cycle - 1);
        return before + (now - before) * (t / edge);
    }
    default: {
        float from = draw(seed, lfo, cycle), to = draw(seed, lfo, cycle + 1);
        return from + (to - from) * t * t * (3 - 2 * t);
    }
    }
}

/* --- state ------------------------------------------------------------------------ */

static float snap(float v) { return tw_fabsf(v) < 1e-20f ? 0.0f : v; }

static float bound01(float x) { return !finite(x) || x < 0 ? 0.0f : x > 1 ? 1.0f : x; }

static bool same_route(const ma_mod_route *a, const ma_mod_route *b) {
    return a->source == b->source && a->target == b->target && a->param == b->param;
}

/* busy: the bus has something to tick. active: some place's depth is, or is
 * about to be, other than zero, so a block must read the bus this frame. */
static void flags(ma_modbus *bus) {
    bool busy = bus->waiting, active = false, voice = false;
    for (unsigned u = 0; u < MA_MOD_UNIT_COUNT; u++) busy |= bus->spec.unit[u].on;
    for (unsigned k = 0; k < MA_MOD_ROUTES; k++) {
        const ma_mod_place *p = &bus->place[k];
        bus->depth[k] = p->depth.current;
        if (p->route.source == MA_MOD_NONE) continue;
        busy = true;
        bool live = p->depth.current != 0 || p->depth.target != 0;
        if (p->route.target == MA_MOD_ID_VOICE) voice |= live;
        else active |= live;
    }
    bus->busy = busy;
    bus->active = active;
    bus->voice_active = voice;
}

void ma_modbus_init(ma_modbus *bus) {
    *bus = (ma_modbus){ .seed = MA_POOL_DEFAULT_SEED };
}

static void env_stage(ma_envelope *e, ma_envelope_stage stage, float target) {
    float error = .001f * tw_fabsf(target - e->level);
    e->completion_error = error > 1e-9f ? error : 1e-9f;
    e->stage = stage;
}

static void unit_start(ma_modbus *bus, unsigned u) {
    if (u <= MA_MOD_UNIT_LFO2) bus->lfo[u] = (ma_mod_lfo){ 0 };
    else if (u == MA_MOD_UNIT_FOLLOW) {
        bus->follow = 0;
        bus->follow_attack_ms = bus->follow_release_ms = 0;   /* no setting is 0: computed on the first frame */
        bus->follow_gain_db = -1;
    } else {
        bus->env = (ma_envelope){ 0 };
        bus->env_time_ms = 0;
    }
    bus->value[u + 1] = 0;
}

/* Every route of the spec to a place: the one that already plays it (a
 * leaving one comes back), else a free one, where its depth starts from
 * zero. With `fresh` (a new spec), the places no route claims start to
 * leave. A route that finds no free place waits for one. */
static void seat(ma_modbus *bus, uint16_t smooth_frames, bool fresh) {
    bool claimed[MA_MOD_ROUTES] = { false };
    bool waiting = false;
    for (unsigned j = 0; j < MA_MOD_ROUTES; j++) {
        const ma_mod_route *route = &bus->spec.route[j];
        if (route->source == MA_MOD_NONE) continue;
        unsigned k = 0;
        while (k < MA_MOD_ROUTES && (claimed[k] || !same_route(&bus->place[k].route, route))) k++;
        if (k == MA_MOD_ROUTES) {
            for (k = 0; k < MA_MOD_ROUTES && bus->place[k].route.source != MA_MOD_NONE; k++) {}
            if (k == MA_MOD_ROUTES) {
                waiting = true;
                continue;
            }
            bus->place[k] = (ma_mod_place){ .route = { route->target, route->source, route->param, 0 } };
            bus->stale = true;
        }
        claimed[k] = true;
        bus->place[k].leaving = false;
        if (ma_ramp_to(&bus->place[k].depth, route->depth, smooth_frames)) bus->moving = true;
    }
    for (unsigned k = 0; fresh && k < MA_MOD_ROUTES; k++) {
        ma_mod_place *p = &bus->place[k];
        if (claimed[k] || p->route.source == MA_MOD_NONE) continue;
        if (p->depth.current == 0 && !p->depth.remaining) {
            *p = (ma_mod_place){ 0 };
            bus->stale = true;
            continue;
        }
        p->leaving = true;
        if (ma_ramp_to(&p->depth, 0, smooth_frames)) bus->moving = true;
    }
    bus->waiting = waiting;
}

void ma_modbus_apply(ma_modbus *bus, const ma_mod_spec *spec, uint16_t smooth_frames) {
    for (unsigned u = 0; u < MA_MOD_UNIT_COUNT; u++) {
        const ma_mod_unit_spec *next = &spec->unit[u];
        bool was = bus->spec.unit[u].on;
        bus->spec.unit[u] = *next;
        if (!next->on) {
            bus->value[u + 1] = 0;
            continue;
        }
        for (unsigned i = 0; i < UNIT[u].count; i++) {
            ma_rack_curve curve = UNIT[u].info[i].curve;
            if (!was || curve == MA_RACK_STEPPED || curve == MA_RACK_TOGGLE) {
                if (!was || bus->unit[u][i].target != next->param[i]) ma_ramp_snap(&bus->unit[u][i], next->param[i]);
            } else if (ma_ramp_to(&bus->unit[u][i], next->param[i], smooth_frames)) {
                bus->moving = true;
            }
        }
        if (!was) unit_start(bus, u);
    }
    for (unsigned j = 0; j < MA_MOD_ROUTES; j++) bus->spec.route[j] = spec->route[j];
    seat(bus, smooth_frames, true);
    flags(bus);
}

void ma_modbus_settle(ma_modbus *bus) {
    for (unsigned i = 0; i < MA_MOD_CONTROLS; i++) {
        ma_ramp_finish(&bus->control[i]);
        bus->value[MA_MOD_KNOB1 + i] = bus->control[i].current;
    }
    for (unsigned u = 0; u < MA_MOD_UNIT_COUNT; u++)
        for (unsigned i = 0; i < MA_MOD_UNIT_PARAMS; i++) ma_ramp_finish(&bus->unit[u][i]);
    /* The places in the spec's order, so a settled bus sums a target's
     * routes in one order whatever edits led here. */
    unsigned n = 0;
    for (unsigned k = 0; k < MA_MOD_ROUTES; k++) bus->place[k] = (ma_mod_place){ 0 };
    for (unsigned j = 0; j < MA_MOD_ROUTES; j++) {
        const ma_mod_route *route = &bus->spec.route[j];
        if (route->source == MA_MOD_NONE) continue;
        bus->place[n].route = (ma_mod_route){ route->target, route->source, route->param, 0 };
        ma_ramp_snap(&bus->place[n].depth, route->depth);
        n++;
    }
    bus->moving = bus->waiting = false;
    bus->stale = true;
    flags(bus);
}

void ma_modbus_reset(ma_modbus *bus) {
    bus->ahead_count = bus->ahead_at = 0;
    bus->follow = 0;
    bus->env = (ma_envelope){ 0 };
    bus->value[MA_MOD_FOLLOW] = bus->value[MA_MOD_NOTEENV] = 0;
}

/* --- inputs ------------------------------------------------------------------------ */

/* A control follows its target through the ramp while the bus is in use;
 * an idle bus takes the value at once, so it is in place when a route
 * comes. */
static void control_to(ma_rack *r, unsigned i, float target) {
    ma_modbus *bus = &r->mod;
    target = bound01(target);
    if (!bus->busy) {
        ma_ramp_snap(&bus->control[i], target);
        bus->value[MA_MOD_KNOB1 + i] = target;
    } else if (ma_ramp_to(&bus->control[i], target, r->smooth_frames)) {
        bus->moving = true;
    }
}

void ma_rack_set_knob(ma_rack *r, unsigned knob, float value) {
    if (r && knob < MA_MOD_KNOBS) control_to(r, knob, value);
}

void ma_rack_set_performance(ma_rack *r, const float macro[MA_MACRO_COUNT], float wheel, float pressure) {
    if (!r || !macro) return;
    ma_modbus *bus = &r->mod;
    bool changed = wheel != bus->wheel || pressure != bus->pressure;
    for (unsigned i = 0; i < MA_MACRO_COUNT; i++) changed |= macro[i] != bus->macro[i];
    if (!changed) return;
    float effective[MA_MACRO_COUNT];
    for (unsigned i = 0; i < MA_MACRO_COUNT; i++) bus->macro[i] = macro[i];
    bus->wheel = wheel;
    bus->pressure = pressure;
    ma_macro_effective(macro, bound01(pressure), bound01(wheel), effective);
    for (unsigned i = 0; i < MA_MACRO_COUNT; i++) control_to(r, MA_MOD_GRAVITACIJA - MA_MOD_KNOB1 + i, effective[i]);
    control_to(r, MA_MOD_WHEEL - MA_MOD_KNOB1, wheel);
    control_to(r, MA_MOD_PRESSURE - MA_MOD_KNOB1, pressure);
}

void ma_rack_set_keys(ma_rack *r, unsigned keys, bool struck) {
    if (!r) return;
    ma_modbus *bus = &r->mod;
    unsigned before = bus->keys;
    bus->keys = keys;
    if (!bus->spec.unit[MA_MOD_UNIT_NOTEENV].on) return;
    bool legato = bus->unit[MA_MOD_UNIT_NOTEENV][MA_NOTEENV_LEGATO].current != 0;
    if (struck && keys && (!legato || !before)) env_stage(&bus->env, MA_ENVELOPE_ATTACK, 1);
    else if (!keys && before && bus->env.stage != MA_ENVELOPE_IDLE) env_stage(&bus->env, MA_ENVELOPE_RELEASE, 0);
}

void ma_rack_transport_start(ma_rack *r) {
    if (!r) return;
    for (unsigned k = 0; k < 2; k++)
        if (r->mod.spec.unit[k].on && r->mod.unit[k][MA_LFO_SYNC].current != 0)
            r->mod.lfo[k].phase = r->mod.lfo[k].cycle = 0;
}

void ma_rack_set_seed(ma_rack *r, uint64_t seed) {
    if (r) r->mod.seed = seed;
}

/* --- one frame ----------------------------------------------------------------------- */

/* The ramps of the bus: the controls, the units' settings and the places'
 * depths. A place that has left is freed, and a waiting route takes it. */
[[gnu::noinline]] static void advance(ma_modbus *bus, uint16_t smooth_frames) {
    bool moving = false, freed = false;
    for (unsigned i = 0; i < MA_MOD_CONTROLS; i++) {
        if (!bus->control[i].remaining) continue;
        bus->value[MA_MOD_KNOB1 + i] = ma_ramp_next(&bus->control[i]);
        moving |= bus->control[i].remaining != 0;
    }
    for (unsigned u = 0; u < MA_MOD_UNIT_COUNT; u++)
        for (unsigned i = 0; i < UNIT[u].count; i++) {
            if (!bus->unit[u][i].remaining) continue;
            (void)ma_ramp_next(&bus->unit[u][i]);
            moving |= bus->unit[u][i].remaining != 0;
        }
    for (unsigned k = 0; k < MA_MOD_ROUTES; k++) {
        ma_mod_place *p = &bus->place[k];
        if (p->route.source == MA_MOD_NONE) continue;
        if (p->depth.remaining) {
            (void)ma_ramp_next(&p->depth);
            moving |= p->depth.remaining != 0;
        }
        if (p->leaving && !p->depth.remaining) {
            *p = (ma_mod_place){ 0 };
            bus->stale = freed = true;
        }
    }
    bus->moving = moving;
    if (bus->waiting && freed) seat(bus, smooth_frames, false);
    flags(bus);
}

/* Unit u's setting i this frame: its ramped value, moved by the routes into
 * it (RKD17). Their sources were evaluated earlier in the frame. */
static float setting(const ma_modbus *bus, unsigned u, unsigned i) {
    float value = bus->unit[u][i].current;
    const ma_rack_mod *bound = nullptr;
    float sum = 0;
    for (unsigned n = 0; n < bus->self_count; n++) {
        const ma_rack_mod *m = &bus->self[n];
        float depth = bus->place[m->place].depth.current;
        if (m->unit != u || m->param != i || depth == 0) continue;
        sum += depth * bus->value[m->source];
        bound = m;
    }
    return bound ? ma_mod_value(bound, value, sum) : value;
}

/* The voice's envelope law (ma_voice_impl.h): each stage approaches its
 * target by a one-pole whose time is the stage's setting, and ends within
 * a thousandth of the distance it started with. */
static float env_tick(ma_modbus *bus, float fs) {
    ma_envelope *e = &bus->env;
    float sustain = bus->unit[MA_MOD_UNIT_NOTEENV][MA_NOTEENV_SUSTAIN].current, target = 0, time_ms;
    switch (e->stage) {
    case MA_ENVELOPE_IDLE:
        e->level = 0;
        return 0;
    case MA_ENVELOPE_ATTACK:
        target = 1;
        time_ms = setting(bus, MA_MOD_UNIT_NOTEENV, MA_NOTEENV_ATTACK_MS);
        break;
    case MA_ENVELOPE_DECAY:
        target = sustain;
        time_ms = setting(bus, MA_MOD_UNIT_NOTEENV, MA_NOTEENV_DECAY_MS);
        break;
    case MA_ENVELOPE_SUSTAIN:
        e->level = sustain;
        return sustain;
    default:
        time_ms = setting(bus, MA_MOD_UNIT_NOTEENV, MA_NOTEENV_RELEASE_MS);
        break;
    }
    if (time_ms != bus->env_time_ms) {
        bus->env_time_ms = time_ms;
        bus->env_c = tw_one_pole_coeff(LN1000 / (.001f * time_ms * fs));
    }
    e->level += bus->env_c * (target - e->level);
    if (tw_fabsf(target - e->level) > e->completion_error) return e->level;
    e->level = target;
    if (e->stage == MA_ENVELOPE_ATTACK) env_stage(e, MA_ENVELOPE_DECAY, sustain);
    else {
        e->completion_error = 0;
        e->stage = e->stage == MA_ENVELOPE_DECAY ? MA_ENVELOPE_SUSTAIN : MA_ENVELOPE_IDLE;
    }
    return e->level;
}

/* The follower's value this frame, from what it heard up to the last one. */
static void follow_level(ma_modbus *bus, float gain_db) {
    if (gain_db != bus->follow_gain_db) {
        bus->follow_gain_db = gain_db;
        bus->follow_gain = ma_exp2_approx(gain_db * (LOG2_10 / 20));
    }
    float level = bus->follow * bus->follow_gain;
    bus->value[MA_MOD_FOLLOW] = level > 1 ? 1.0f : level;
}

void ma_modbus_step(ma_modbus *bus, float fs, float tempo_bpm, uint16_t smooth_frames) {
    if (bus->moving || bus->waiting) advance(bus, smooth_frames);
    float *value = bus->value;
    if (bus->spec.unit[MA_MOD_UNIT_FOLLOW].on)
        follow_level(bus, bus->unit[MA_MOD_UNIT_FOLLOW][MA_FOLLOW_GAIN_DB].current);

    if (bus->spec.unit[MA_MOD_UNIT_NOTEENV].on) value[MA_MOD_NOTEENV] = env_tick(bus, fs);

    for (unsigned k = 0; k < 2; k++) {
        if (!bus->spec.unit[k].on) continue;
        ma_mod_lfo *l = &bus->lfo[k];
        const ma_smoother *p = bus->unit[k];
        unsigned sync = (unsigned)p[MA_LFO_SYNC].current;
        /* A synced LFO takes its rate from the tempo; routes into the rate
         * move a free one. */
        float rate = sync ? tempo_bpm / (60.0f * ma_lfo_sync_beats(sync)) : setting(bus, k, MA_LFO_RATE_HZ);
        if (rate != l->rate_hz) {
            l->rate_hz = rate;
            l->step = (uint64_t)(rate / fs * TWO_64);
            l->edge = EDGE_SECONDS * rate;
        }
        float t = (float)(l->phase >> 40) * (1.0f / 16777216.0f);
        value[MA_MOD_LFO1 + k] = setting(bus, k, MA_LFO_DEPTH)
            * ma_lfo_wave((ma_lfo_shape)p[MA_LFO_SHAPE].current, t, l->edge, bus->seed, k, l->cycle);
        uint64_t next = l->phase + l->step;
        if (next < l->phase) l->cycle++;
        l->phase = next;
    }
}

void ma_modbus_frame_of(const ma_modbus *bus, ma_mod_frame *f) {
    for (unsigned k = 0; k < MA_MOD_SOURCE_COUNT; k++) f->value[k] = bus->value[k];
    for (unsigned k = 0; k < MA_MOD_ROUTES; k++) f->depth[k] = bus->depth[k];
    const ma_smoother *p = bus->unit[MA_MOD_UNIT_FOLLOW];
    f->follow_gain_db = p[MA_FOLLOW_GAIN_DB].current;
    f->follow_attack_ms = p[MA_FOLLOW_ATTACK_MS].current;
    f->follow_release_ms = p[MA_FOLLOW_RELEASE_MS].current;
    f->active = bus->active;
}

/* A frame stepped ahead, as the rack's blocks read it. The follower's value
 * is found again from what it has heard since (RK3b runs ahead only while
 * no other source depends on it). */
void ma_modbus_use(ma_modbus *bus, const ma_mod_frame *f) {
    for (unsigned k = 0; k < MA_MOD_SOURCE_COUNT; k++) bus->value[k] = f->value[k];
    for (unsigned k = 0; k < MA_MOD_ROUTES; k++) bus->depth[k] = f->depth[k];
    bus->active = f->active;
    if (bus->spec.unit[MA_MOD_UNIT_FOLLOW].on) follow_level(bus, f->follow_gain_db);
}

void ma_modbus_hear(ma_modbus *bus, float fs, const ma_mod_frame *f, ma_frame input) {
    if (!bus->spec.unit[MA_MOD_UNIT_FOLLOW].on) return;
    const ma_smoother *p = bus->unit[MA_MOD_UNIT_FOLLOW];
    float attack = f ? f->follow_attack_ms : p[MA_FOLLOW_ATTACK_MS].current;
    float release = f ? f->follow_release_ms : p[MA_FOLLOW_RELEASE_MS].current;
    if (attack != bus->follow_attack_ms) {
        bus->follow_attack_ms = attack;
        bus->follow_attack_c = tw_one_pole_coeff(1000.0f / (attack * fs));
    }
    if (release != bus->follow_release_ms) {
        bus->follow_release_ms = release;
        bus->follow_release_c = tw_one_pole_coeff(1000.0f / (release * fs));
    }
    float left = tw_fabsf(input.left), right = tw_fabsf(input.right);
    float peak = left > right ? left : right;
    if (!(peak < 1e30f)) peak = 0;               /* not a level */
    float c = peak > bus->follow ? bus->follow_attack_c : bus->follow_release_c;
    bus->follow = snap(bus->follow + c * (peak - bus->follow));
}

void ma_modbus_tick(ma_modbus *bus, float fs, float tempo_bpm, uint16_t smooth_frames, ma_frame input) {
    ma_modbus_step(bus, fs, tempo_bpm, smooth_frames);
    ma_modbus_hear(bus, fs, nullptr, input);
}
