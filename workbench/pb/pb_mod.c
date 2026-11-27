/* The modulation bus of the insert rack (RK3, docs/ma-rack-plan.md
 * RKD13..RKD20, docs/ma-rack-rk3.md).  The editor takes the place of the
 * module rows, as the EQ editor does: the four sources with settings (two
 * LFOs, the follower, the note envelope), the performance values the host
 * sends (four knobs, the mod wheel, the channel pressure), the live value of
 * every source, and the sixteen routes.  The LFO pictures come from the
 * core's own wave function (ma_lfo_wave); the follower and the envelope are
 * drawn from the audio thread's meters.  A route is made by arming a source
 * and clicking a rack value, or with "+ route".  Every edit is one undo step
 * of the patch and its rack. */
#include "pb_app.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../../driver/ma_patch_file.h"

enum { ID_MOD = 4000, ID_UNIT = 4100, ID_KNOB = 4200, ID_DEPTH = 4300 };

static const char *const SOURCE_LABEL[MA_MOD_SOURCE_COUNT] = {
    [MA_MOD_NONE] = "none", [MA_MOD_LFO1] = "LFO 1", [MA_MOD_LFO2] = "LFO 2", [MA_MOD_FOLLOW] = "follower",
    [MA_MOD_NOTEENV] = "note env", [MA_MOD_KNOB1] = "knob 1", [MA_MOD_KNOB2] = "knob 2", [MA_MOD_KNOB3] = "knob 3",
    [MA_MOD_KNOB4] = "knob 4", [MA_MOD_GRAVITACIJA] = "Gravitacija", [MA_MOD_BLOOM] = "Bloom",
    [MA_MOD_HEAT] = "Heat", [MA_MOD_RUIN] = "Ruin", [MA_MOD_SWARM] = "Swarm", [MA_MOD_WHEEL] = "wheel",
    [MA_MOD_PRESSURE] = "pressure",
};
static const char *const UNIT_LABEL[MA_MOD_UNIT_COUNT] = { "LFO 1", "LFO 2", "Follower", "Note envelope" };

/* ---- what a route moves ------------------------------------------------------------ */

static const ma_rack_slot_spec *slot_of(const ma_rack_spec *r, uint32_t id) {
    for (unsigned i = 0; i < MA_RACK_SLOTS; i++)
        if (r->slot[i].kind != MA_RACK_EMPTY && r->slot[i].id == id) return &r->slot[i];
    return nullptr;
}

static bool unit_target(uint32_t target) { return target >= MA_MOD_ID_LFO1 && target <= MA_MOD_ID_NOTEENV; }

/* "3 Delay feedback", "LFO 1 rate": a route's target as the editor says it. */
static void target_text(const ma_rack_spec *r, uint32_t target, unsigned param, char *text, size_t size) {
    char label[32] = "?";
    const char *unit = "";
    if (target == MA_MOD_ID_VOICE) {
        /* RK3b: "voice: Filter cutoff", from the Patchbench's field table. */
        const pb_field *f = pb_field_find(ma_voice_target_key((ma_voice_target)param));
        if (f) snprintf(text, size, "voice: %s %s", pb_module_name(f->module), f->label);
        else snprintf(text, size, "voice: %s", ma_voice_target_key((ma_voice_target)param));
        return;
    }
    if (unit_target(target)) {
        const char *name = ma_mod_unit_param_name((ma_mod_unit)(target - MA_MOD_ID_LFO1), param);
        snprintf(label, sizeof label, "%s", name ? name : "?");
        char *suffix = strrchr(label, '_');      /* "rate_hz" is "rate", "attack_ms" "attack" */
        if (suffix) *suffix = 0;
        snprintf(text, size, "%s %s", UNIT_LABEL[target - MA_MOD_ID_LFO1], label);
        return;
    }
    const ma_rack_slot_spec *s = slot_of(r, target);
    if (!s) {
        snprintf(text, size, "(gone)");
        return;
    }
    if (param == MA_MOD_PARAM_MIX) snprintf(label, sizeof label, "mix");
    else pb_rack_param_label(s->kind, param, label, sizeof label, &unit);
    snprintf(text, size, "%u %s %s", (unsigned)(s - r->slot) + 1, pb_rack_kind_label(s->kind), label);
}

/* The range a source sweeps: the LFOs both ways, the others from 0 up. */
static void source_range(uint8_t source, float *lo, float *hi) {
    *lo = ma_mod_source_bipolar((ma_mod_source)source) ? -1.0f : 0.0f;
    *hi = 1;
}

pb_marks pb_mod_marks(const pb_app *a, uint32_t target, unsigned param, const ma_rack_param_info *info, double value) {
    pb_marks m = { .parent = NAN, .b = NAN, .effective = NAN, .mod_lo = NAN, .mod_hi = NAN };
    const ma_rack_spec *r = &a->rack[a->current];
    float lo = 0, hi = 0, live = 0;
    bool any = false;
    for (unsigned j = 0; j < MA_MOD_ROUTES; j++) {
        const ma_mod_route *route = &r->mod.route[j];
        if (route->source == MA_MOD_NONE || route->target != target || route->param != param) continue;
        float s0, s1;
        source_range(route->source, &s0, &s1);
        float a0 = route->depth * s0, a1 = route->depth * s1;
        lo += a0 < a1 ? a0 : a1;
        hi += a0 < a1 ? a1 : a0;
        live += route->depth * a->meters.mod_value[route->source];
        any = true;
    }
    if (!any) return m;
    m.mod_lo = ma_mod_apply(info, (float)value, lo);
    m.mod_hi = ma_mod_apply(info, (float)value, hi);
    /* The meters describe the desk's channel (pb_engine_focus). */
    if (a->audio_on && a->meters.mod_active) m.effective = ma_mod_apply(info, (float)value, live);
    return m;
}

/* A route of `source` into the target fits the authored rack? */
static bool fits(const ma_rack_spec *r, uint8_t source, uint32_t target, unsigned param) {
    ma_mod_route route = { target, source, (uint8_t)param, .25f };
    return ma_mod_route_fits(r, &route);
}

bool pb_mod_assign(pb_app *a, struct nk_context *ctx, uint32_t target, unsigned param, const char *what) {
    if (a->mod_arm == MA_MOD_NONE) return false;
    struct nk_rect bounds = nk_widget_bounds(ctx);
    if (!nk_input_is_mouse_click_in_rect(&ctx->input, NK_BUTTON_LEFT, bounds)) return false;
    ma_rack_spec *r = pb_authored_rack(a);
    uint8_t source = a->mod_arm;
    a->mod_arm = MA_MOD_NONE;
    for (unsigned j = 0; j < MA_MOD_ROUTES; j++) {
        const ma_mod_route *route = &r->mod.route[j];
        if (route->source == source && route->target == target && route->param == param) {
            a->mod_route = (int)j;
            a->mod_open = true;
            pb_say(a, false, "%s already drives %s: route %u selected", SOURCE_LABEL[source], what, j + 1);
            return true;
        }
    }
    if (!fits(r, source, target, param)) {
        pb_say(a, true, "%s cannot drive %s (an LFO cannot drive an LFO, and a switch or a count takes no route)",
               SOURCE_LABEL[source], what);
        return true;
    }
    unsigned j = 0;
    while (j < MA_MOD_ROUTES && r->mod.route[j].source != MA_MOD_NONE) j++;
    if (j == MA_MOD_ROUTES) {
        pb_say(a, true, "all %d routes are in use", MA_MOD_ROUTES);
        return true;
    }
    pb_begin_edit(a, "mod route");
    r->mod.route[j] = (ma_mod_route){ target, source, (uint8_t)param, .25f };
    a->mod_route = (int)j;
    pb_edited(a);
    pb_say(a, false, "route %u: %s drives %s at depth .25 (set it in MOD)", j + 1, SOURCE_LABEL[source], what);
    return true;
}

void pb_mod_sample(pb_app *a) {
    if (!a->audio_on) return;
    unsigned at = a->mod_trace_at++ % 256;
    a->mod_trace[0][at] = a->meters.mod_value[MA_MOD_FOLLOW];
    a->mod_trace[1][at] = a->meters.mod_value[MA_MOD_NOTEENV];
}

/* ---- sources -------------------------------------------------------------------------- */

static void arm_button(pb_app *a, struct nk_context *ctx, ma_mod_source source, bool usable) {
    const wb_theme *t = pb_theme(a);
    char text[40];
    snprintf(text, sizeof text, "%s %+.2f", SOURCE_LABEL[source], (double)a->meters.mod_value[source]);
    if (!usable) {
        nk_label_colored(ctx, text, NK_TEXT_LEFT, t->dim);
        return;
    }
    bool armed = a->mod_arm == source;
    if (nk_select_label(ctx, text, NK_TEXT_LEFT, armed) != armed) {
        a->mod_arm = armed ? MA_MOD_NONE : (uint8_t)source;
        if (!armed) pb_say(a, false, "%s armed: click a rack value to route it there (click again to disarm)",
                           SOURCE_LABEL[source]);
    }
}

/* One setting of a unit: a list for a value written as a word, a toggle for
 * the envelope's mode, a bar otherwise. Routes into it are marked. */
static void unit_setting(pb_app *a, struct nk_context *ctx, ma_mod_unit u, unsigned i) {
    ma_mod_unit_spec *spec = &pb_authored_rack(a)->mod.unit[u];
    pb_param_scale ps = { .unit = "" };
    (void)ma_mod_unit_param_info_at(u, i, &ps.info);
    char label[32];
    const char *name = ma_mod_unit_param_name(u, i);
    snprintf(label, sizeof label, "%s", name ? name : "?");
    size_t length = strlen(label);
    static const struct { const char *suffix, *unit; } UNITS[] = { { "_hz", "Hz" }, { "_db", "dB" }, { "_ms", "ms" } };
    for (unsigned k = 0; k < 3; k++) {
        size_t n = strlen(UNITS[k].suffix);
        if (length > n && !strcmp(label + length - n, UNITS[k].suffix)) {
            label[length - n] = 0;
            ps.unit = UNITS[k].unit;
        }
    }
    unsigned word_count = 0;
    const char *const *words = ma_mod_unit_param_words(u, i, &word_count);
    if (words) {
        int now = (int)spec->param[i];
        nk_layout_row_begin(ctx, NK_DYNAMIC, 18, 2);
        nk_layout_row_push(ctx, .35f);
        nk_label_colored(ctx, label, NK_TEXT_LEFT, pb_theme(a)->dim);
        nk_layout_row_push(ctx, .65f);
        int pick = nk_combo(ctx, (const char **)words, (int)word_count, now, 18, nk_vec2(140, 260));
        nk_layout_row_end(ctx);
        if (pick != now) {
            pb_begin_edit(a, "mod source");
            spec->param[i] = (float)pick;
            pb_edited(a);
        }
        return;
    }
    nk_layout_row_dynamic(ctx, 18, 1);
    uint32_t target = MA_MOD_ID_LFO1 + u;
    double value = spec->param[i];
    pb_scale_fn fn = pb_param_scale_fn(&ps);
    pb_marks m = pb_mod_marks(a, target, i, &ps.info, value);
    bool assigned = pb_mod_assign(a, ctx, target, i, label);
    if (pb_bar(&a->ui, ctx, ID_UNIT + (int)(u * 8 + i), PB_MOD_COUNT, label, &value, &fn, &m) && !assigned
        && a->mod_arm == MA_MOD_NONE) {
        if (a->ui.begin) {
            pb_begin_edit(a, "mod source");
            a->ui.begin = false;
        }
        value = value < ps.info.minimum ? ps.info.minimum : value > ps.info.maximum ? ps.info.maximum : value;
        spec->param[i] = (float)value;
        pb_edited(a);
    }
}

/* Two cycles of an LFO from the core's own wave, at its depth; a synced one
 * at the bench tempo. */
static void lfo_picture(pb_app *a, struct nk_context *ctx, struct nk_rect r, ma_mod_unit u) {
    const ma_mod_unit_spec *spec = &pb_authored_rack(a)->mod.unit[u];
    const wb_theme *t = pb_theme(a);
    struct nk_command_buffer *out = nk_window_get_canvas(ctx);
    pb_frame(out, r, t);
    nk_stroke_line(out, r.x, r.y + r.h / 2, r.x + r.w, r.y + r.h / 2, 1, t->line);
    if (!spec->on) return;
    unsigned sync = (unsigned)spec->param[MA_LFO_SYNC];
    float tempo = (float)a->bench.channel[0].pattern.bpm * .01f;
    float rate = sync ? tempo / (60.0f * ma_lfo_sync_beats(sync)) : spec->param[MA_LFO_RATE_HZ];
    float y[256];
    unsigned n = (unsigned)(r.w / 3);
    if (n > 256) n = 256;
    if (n < 8) n = 8;
    for (unsigned i = 0; i < n; i++) {
        float x = 2.0f * (float)i / (float)(n - 1);
        uint32_t cycle = x >= 1 ? 1 : 0;
        float phase = x - (float)cycle;
        if (phase >= 1) phase = .999999f;
        y[i] = spec->param[MA_LFO_DEPTH]
             * ma_lfo_wave((ma_lfo_shape)spec->param[MA_LFO_SHAPE], phase, .002f * rate,
                           a->bench.channel[a->bench.selected].voice.seed, u, cycle);
    }
    pb_trace(out, r, y, n, -1.1f, 1.1f, t->live, 1);
    char text[48];
    if (sync) snprintf(text, sizeof text, "%.3g Hz at %.0f BPM", (double)rate, (double)tempo);
    else snprintf(text, sizeof text, "%.3g Hz", (double)rate);
    pb_text(ctx, nk_rect(r.x + 4, r.y + 1, r.w - 8, 14), text, t->dim);
}

/* The follower's or the envelope's recent values from the audio meters. */
static void trace_picture(pb_app *a, struct nk_context *ctx, struct nk_rect r, unsigned which) {
    const wb_theme *t = pb_theme(a);
    struct nk_command_buffer *out = nk_window_get_canvas(ctx);
    pb_frame(out, r, t);
    if (!pb_authored_rack(a)->mod.unit[which ? MA_MOD_UNIT_NOTEENV : MA_MOD_UNIT_FOLLOW].on) return;
    if (!a->audio_on) {
        pb_text(ctx, nk_rect(r.x + 4, r.y + 1, r.w - 8, 14), "needs audio on", t->dim);
        return;
    }
    float y[256];
    for (unsigned i = 0; i < 256; i++) y[i] = a->mod_trace[which][(a->mod_trace_at + i) % 256];
    pb_trace(out, r, y, 256, -.05f, 1.05f, t->live, 1);
}

static void draw_unit(pb_app *a, struct nk_context *ctx, ma_mod_unit u) {
    const wb_theme *t = pb_theme(a);
    ma_rack_spec *rack = pb_authored_rack(a);
    ma_mod_unit_spec *spec = &rack->mod.unit[u];
    nk_layout_row_begin(ctx, NK_DYNAMIC, 20, 2);
    nk_layout_row_push(ctx, .6f);
    nk_label_colored(ctx, UNIT_LABEL[u], NK_TEXT_LEFT, spec->on ? t->text : t->dim);
    nk_layout_row_push(ctx, .4f);
    bool on = spec->on;
    if (pb_toggle(ctx, t, "on", &on)) {
        pb_begin_edit(a, on ? "mod source on" : "mod source off");
        if (on) ma_mod_unit_init(spec, u);
        else *spec = (ma_mod_unit_spec){ 0 };
        if (!on) pb_rack_prune(a);    /* its routes, and those into it, go with it */
        pb_edited(a);
    }
    nk_layout_row_end(ctx);
    nk_layout_row_dynamic(ctx, 44, 1);
    struct nk_rect r;
    if (nk_widget(&r, ctx)) {
        if (u <= MA_MOD_UNIT_LFO2) lfo_picture(a, ctx, r, u);
        else trace_picture(a, ctx, r, u == MA_MOD_UNIT_NOTEENV);
    }
    if (!spec->on) return;
    for (unsigned i = 0; i < ma_mod_unit_param_count(u); i++) {
        if (u <= MA_MOD_UNIT_LFO2 && i == MA_LFO_RATE_HZ && spec->param[MA_LFO_SYNC] != 0) continue;
        unit_setting(a, ctx, u, i);
    }
    nk_layout_row_dynamic(ctx, 18, 1);
    arm_button(a, ctx, (ma_mod_source)(MA_MOD_LFO1 + u), true);
}

/* The performance values: knobs to the rack's bus, wheel and pressure to
 * the channel's pool (which hands them on), as a controller would. */
static void performance_bar(pb_app *a, struct nk_context *ctx, int id, const char *label, float *value,
                            pb_event_kind kind, unsigned knob) {
    pb_param_scale ps = { .info = { 0, 1, 0, MA_RACK_LINEAR }, .unit = "" };
    pb_scale_fn fn = pb_param_scale_fn(&ps);
    pb_marks m = { .parent = NAN, .b = NAN, .effective = NAN, .mod_lo = NAN, .mod_hi = NAN };
    double v = *value;
    if (pb_bar(&a->ui, ctx, id, PB_MOD_COUNT, label, &v, &fn, &m)) {
        a->ui.begin = false;                 /* a performance value, not an edit */
        *value = (float)(v < 0 ? 0 : v > 1 ? 1 : v);
        if (a->engine)
            pb_engine_send(a->engine, (pb_event){ .kind = kind, .note = (uint8_t)knob, .channel = a->bench.selected,
                                                  .value = *value });
    }
}

static void draw_controls(pb_app *a, struct nk_context *ctx) {
    const wb_theme *t = pb_theme(a);
    unsigned c = a->bench.selected;
    nk_layout_row_dynamic(ctx, 20, 1);
    nk_label_colored(ctx, "Performance (sent, not saved)", NK_TEXT_LEFT, t->text);
    nk_layout_row_dynamic(ctx, 18, 1);
    for (unsigned k = 0; k < MA_MOD_KNOBS; k++) {
        char label[24];
        snprintf(label, sizeof label, "knob %u (CC%u)", k + 1, 116 + k);
        performance_bar(a, ctx, ID_KNOB + (int)k, label, &a->mod_knob[c][k], PB_EV_KNOB, k);
    }
    performance_bar(a, ctx, ID_KNOB + 4, "mod wheel", &a->mod_wheel[c], PB_EV_WHEEL, 0);
    performance_bar(a, ctx, ID_KNOB + 5, "pressure", &a->mod_pressure[c], PB_EV_PRESSURE, 0);
    nk_layout_row_dynamic(ctx, 8, 1);
    nk_spacing(ctx, 1);
    nk_layout_row_dynamic(ctx, 18, 1);
    nk_label_colored(ctx, a->audio_on ? "Sources (click one to arm it)" : "Sources (live values need audio)",
                     NK_TEXT_LEFT, t->text);
    nk_layout_row_dynamic(ctx, 16, 2);
    for (int s = MA_MOD_KNOB1; s < MA_MOD_SOURCE_COUNT; s++) arm_button(a, ctx, (ma_mod_source)s, true);
}

/* ---- routes ------------------------------------------------------------------------------ */

/* The targets a route of `source` may take: every block's continuous values
 * and mix, and the units' settings RKD17 opens. */
enum { TARGETS_MAX = MA_RACK_SLOTS * (MA_RACK_PARAMS + 1) + 16 + MA_VOICE_TARGET_COUNT };
typedef struct {
    unsigned count;
    uint32_t target[TARGETS_MAX];
    uint8_t param[TARGETS_MAX];
    char text[TARGETS_MAX][48];
    const char *label[TARGETS_MAX];
} target_list;

static void list_targets(const ma_rack_spec *r, uint8_t source, target_list *l) {
    l->count = 0;
    for (unsigned i = 0; i < MA_RACK_SLOTS; i++) {
        const ma_rack_slot_spec *s = &r->slot[i];
        if (s->kind == MA_RACK_EMPTY) continue;
        for (unsigned p = 0; p <= ma_rack_param_count(s->kind); p++) {
            unsigned param = p == 0 ? MA_MOD_PARAM_MIX : p - 1;
            if (!fits(r, source, s->id, param)) continue;
            l->target[l->count] = s->id;
            l->param[l->count] = (uint8_t)param;
            target_text(r, s->id, param, l->text[l->count], sizeof l->text[0]);
            l->count++;
        }
    }
    for (unsigned u = 0; u < MA_MOD_UNIT_COUNT; u++)
        for (unsigned p = 0; p < ma_mod_unit_param_count((ma_mod_unit)u); p++) {
            if (!fits(r, source, MA_MOD_ID_LFO1 + u, p)) continue;
            l->target[l->count] = MA_MOD_ID_LFO1 + u;
            l->param[l->count] = (uint8_t)p;
            target_text(r, MA_MOD_ID_LFO1 + u, p, l->text[l->count], sizeof l->text[0]);
            l->count++;
        }
    /* RK3b: the voice's controls, after the rack's. */
    for (unsigned t = 0; t < MA_VOICE_TARGET_COUNT; t++) {
        if (!fits(r, source, MA_MOD_ID_VOICE, t)) continue;
        l->target[l->count] = MA_MOD_ID_VOICE;
        l->param[l->count] = (uint8_t)t;
        target_text(r, MA_MOD_ID_VOICE, t, l->text[l->count], sizeof l->text[0]);
        l->count++;
    }
    for (unsigned k = 0; k < l->count; k++) l->label[k] = l->text[k];
}

static void draw_route(pb_app *a, struct nk_context *ctx, unsigned j) {
    const wb_theme *t = pb_theme(a);
    ma_rack_spec *r = pb_authored_rack(a);
    ma_mod_route *route = &r->mod.route[j];
    nk_layout_row_begin(ctx, NK_DYNAMIC, 18, 5);
    nk_layout_row_push(ctx, .06f);
    char number[8];
    snprintf(number, sizeof number, "%u", j + 1);
    if (nk_select_label(ctx, number, NK_TEXT_LEFT, a->mod_route == (int)j)) a->mod_route = (int)j;
    /* Source: only those that can still drive the target. */
    nk_layout_row_push(ctx, .22f);
    const char *sources[MA_MOD_SOURCE_COUNT];
    uint8_t ids[MA_MOD_SOURCE_COUNT];
    int count = 0, now = 0;
    for (uint8_t s = MA_MOD_LFO1; s < MA_MOD_SOURCE_COUNT; s++)
        if (s == route->source || fits(r, s, route->target, route->param)) {
            if (s == route->source) now = count;
            ids[count] = s;
            sources[count++] = SOURCE_LABEL[s];
        }
    int pick = nk_combo(ctx, sources, count, now, 18, nk_vec2(150, 300));
    if (pick != now) {
        pb_begin_edit(a, "mod route source");
        route->source = ids[pick];
        pb_edited(a);
    }
    /* Target: every value this source may drive. */
    nk_layout_row_push(ctx, .38f);
    static target_list l;
    list_targets(r, route->source, &l);
    int at = -1;
    for (unsigned k = 0; k < l.count; k++)
        if (l.target[k] == route->target && l.param[k] == route->param) at = (int)k;
    if (at < 0 || !l.count) nk_label_colored(ctx, "(no target)", NK_TEXT_LEFT, t->stale);
    else {
        int to = nk_combo(ctx, l.label, (int)l.count, at, 18, nk_vec2(260, 360));
        if (to != at) {
            pb_begin_edit(a, "mod route target");
            route->target = l.target[to];
            route->param = l.param[to];
            pb_edited(a);
        }
    }
    nk_layout_row_push(ctx, .28f);
    pb_param_scale ps = { .info = { -1, 1, 0, MA_RACK_LINEAR }, .unit = "" };
    pb_scale_fn fn = pb_param_scale_fn(&ps);
    pb_marks m = { .parent = NAN, .b = NAN, .effective = NAN, .mod_lo = NAN, .mod_hi = NAN };
    double depth = route->depth;
    if (pb_bar(&a->ui, ctx, ID_DEPTH + (int)j, PB_MOD_COUNT, "depth", &depth, &fn, &m)) {
        if (a->ui.begin) {
            pb_begin_edit(a, "mod route depth");
            a->ui.begin = false;
        }
        route->depth = (float)(depth < -1 ? -1 : depth > 1 ? 1 : depth);
        pb_edited(a);
    }
    nk_layout_row_push(ctx, .06f);
    if (nk_button_label(ctx, "x")) {
        pb_begin_edit(a, "mod route remove");
        *route = (ma_mod_route){ 0 };
        if (a->mod_route == (int)j) a->mod_route = -1;
        pb_edited(a);
    }
    nk_layout_row_end(ctx);
}

/* "+ route": the armed source, else the first unit that is on, else knob 1,
 * into the first value it fits. */
static void add_route(pb_app *a) {
    ma_rack_spec *r = pb_authored_rack(a);
    unsigned j = 0;
    while (j < MA_MOD_ROUTES && r->mod.route[j].source != MA_MOD_NONE) j++;
    if (j == MA_MOD_ROUTES) {
        pb_say(a, true, "all %d routes are in use", MA_MOD_ROUTES);
        return;
    }
    uint8_t source = a->mod_arm;
    for (unsigned u = 0; source == MA_MOD_NONE && u < MA_MOD_UNIT_COUNT; u++)
        if (r->mod.unit[u].on) source = (uint8_t)(MA_MOD_LFO1 + u);
    if (source == MA_MOD_NONE) source = MA_MOD_KNOB1;
    static target_list l;
    list_targets(r, source, &l);
    if (!l.count) {
        pb_say(a, true, "%s has nothing to drive: insert a block into the rack, or switch a source on",
               SOURCE_LABEL[source]);
        return;
    }
    pb_begin_edit(a, "mod route");
    r->mod.route[j] = (ma_mod_route){ l.target[0], source, l.param[0], .25f };
    a->mod_route = (int)j;
    a->mod_arm = MA_MOD_NONE;
    pb_edited(a);
}

void pb_draw_mod(pb_app *a, struct nk_context *ctx, struct nk_rect r) {
    const wb_theme *t = pb_theme(a);
    nk_window_set_bounds(ctx, "MOD", r);
    if (!nk_begin(ctx, "MOD", r, NK_WINDOW_BORDER | NK_WINDOW_NO_SCROLLBAR)) {
        nk_end(ctx);
        return;
    }
    const ma_rack_spec *spec = pb_authored_rack(a);
    unsigned used = 0;
    for (unsigned j = 0; j < MA_MOD_ROUTES; j++) used += spec->mod.route[j].source != MA_MOD_NONE;
    nk_layout_row_begin(ctx, NK_STATIC, 20, 4);
    nk_layout_row_push(ctx, 420);
    nk_label_colored(ctx, "Modulation bus: sources, performance values and routes into the rack", NK_TEXT_LEFT, t->text);
    nk_layout_row_push(ctx, 110);
    char text[48];
    snprintf(text, sizeof text, "%u / %d routes", used, MA_MOD_ROUTES);
    nk_label_colored(ctx, text, NK_TEXT_LEFT, t->dim);
    nk_layout_row_push(ctx, 90);
    if (nk_button_label(ctx, "+ route")) add_route(a);
    nk_layout_row_push(ctx, 110);
    if (nk_button_label(ctx, "close (Esc)")) a->mod_open = false;
    nk_layout_row_end(ctx);

    float body = r.h - 40;
    nk_layout_row_begin(ctx, NK_DYNAMIC, body, 6);
    for (unsigned u = 0; u < MA_MOD_UNIT_COUNT; u++) {
        nk_layout_row_push(ctx, .13f);
        char title[16];
        snprintf(title, sizeof title, "mod unit %u", u);
        if (nk_group_begin(ctx, title, NK_WINDOW_BORDER | NK_WINDOW_NO_SCROLLBAR)) {
            draw_unit(a, ctx, (ma_mod_unit)u);
            nk_group_end(ctx);
        }
    }
    nk_layout_row_push(ctx, .17f);
    if (nk_group_begin(ctx, "mod controls", NK_WINDOW_BORDER | NK_WINDOW_NO_SCROLLBAR)) {
        draw_controls(a, ctx);
        nk_group_end(ctx);
    }
    nk_layout_row_push(ctx, .31f);
    if (nk_group_begin(ctx, "mod routes", NK_WINDOW_BORDER)) {
        for (unsigned j = 0; j < MA_MOD_ROUTES; j++)
            if (spec->mod.route[j].source != MA_MOD_NONE) draw_route(a, ctx, j);
        nk_layout_row_dynamic(ctx, 6, 1);
        nk_spacing(ctx, 1);
        nk_layout_row_dynamic(ctx, 14, 1);
        nk_label_colored(ctx, "Arm a source, then click a value: a block's bars or", NK_TEXT_LEFT, t->dim);
        nk_label_colored(ctx, "mix, an LFO's rate, or a module's control (the voice).", NK_TEXT_LEFT, t->dim);
        nk_label_colored(ctx, "A routed bar shows its range as a band underneath", NK_TEXT_LEFT, t->dim);
        nk_label_colored(ctx, "and, with audio on, its live value as a marker.", NK_TEXT_LEFT, t->dim);
        nk_group_end(ctx);
    }
    nk_layout_row_end(ctx);
    nk_end(ctx);
}
