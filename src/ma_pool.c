/* MA2-7 bounded digital voice pool; only awake slots run voice DSP. */
#include "ma_internal.h"

const ma_voice_pool_config ma_voice_pool_default_config = {
    .limit = 32, .unison_count = 1, .detune_cents = 7,
    .session_seed = MA_POOL_DEFAULT_SEED,
};

static uint64_t slot_seed(const ma_voice_pool *p, unsigned slot) {
    return p->config.session_seed
        ^ ((uint64_t)(slot + 1) * UINT64_C(0x9e3779b97f4a7c15));
}
static float draw(uint64_t *state) {
    return (float)(tw_splitmix64(state) >> 40) / 8388608.0f - 1.0f;
}
static ma_character character(const ma_voice_pool *p, unsigned slot) {
    uint64_t state = slot_seed(p, slot);
    ma_character c = { .assigned = true, .amount = .2f,
        .smoother = { .current = .2f, .target = .2f } };
    c.vco1_cents = 6 * draw(&state);
    c.vco2_cents = 8 * draw(&state);
    c.cutoff_octaves = .12f * draw(&state);
    c.amp_time_bias.attack = .08f * draw(&state);
    c.amp_time_bias.decay = .08f * draw(&state);
    c.amp_time_bias.release = .08f * draw(&state);
    c.filter_time_bias.attack = .08f * draw(&state);
    c.filter_time_bias.decay = .08f * draw(&state);
    c.filter_time_bias.release = .08f * draw(&state);
    c.vca_bias = .03f * draw(&state);
    c.walk_state = tw_splitmix64(&state);
    /* The card's VCO-2 cores (docs/ma-vco-plan.md), drawn after everything
     * above so the older values keep their bits. The spreads of the extra
     * current and the dead time are the two boards of the SPICE study; the
     * temperatures are an assumption. */
    c.temp_k = 2.0f * draw(&state);
    c.vco2_temp_k = .5f * draw(&state);
    for (int k = 0; k < 2; k++) {
        c.vco_extra_hz[k] = .244f + .036f * draw(&state);
        c.vco_dead_us[k] = 6.546f + .057f * draw(&state);
    }
    return c;
}

/* Volatile byte reads prevent compiler-generated hosted memcpy calls. This
 * bounded copy runs only at init/reset/wake, never in the sample loop. */
static void copy_voice(ma_synth *to, const ma_synth *from) {
    unsigned char *dst = (unsigned char *)to;
    const volatile unsigned char *src = (const volatile unsigned char *)from;
    for (size_t i = 0; i < sizeof *to; i++) dst[i] = src[i];
}

static void initialize_slots(ma_voice_pool *p) {
    p->next_allocation = 1;
    p->transition_frames = (uint32_t)(p->control.sample_rate_hz * .005f + .5f);
    p->group_gain = p->config.unison_count == 1 ? 1.0f
        : p->config.unison_count == 2 ? .7071067811865475f
        : p->config.unison_count == 4 ? .5f : .3535533905932738f;
    p->pan_width = -1;
    p->output = p->control.output;
    for (unsigned i = 0; i < MA_POOL_CAPACITY; i++) {
        copy_voice(&p->slot[i].voice, &p->control);
        p->slot[i].voice.character = character(p, i);
    }
}

bool ma_voice_pool_init(ma_voice_pool *p, float rate,
    const ma_voice_pool_config *config, const ma_patch *patch) {
    if (!p) return false;
    ma_voice_pool_config c = config ? *config : ma_voice_pool_default_config;
    if (c.limit < 1 || c.limit > MA_POOL_CAPACITY
        || (c.unison_count != 1 && c.unison_count != 2
            && c.unison_count != 4 && c.unison_count != 8)
        || c.limit % c.unison_count
        || !(c.detune_cents >= 0 && c.detune_cents <= 100)
        || (c.engine != MA_POOL_ENGINE_AUTO
            && c.engine != MA_POOL_ENGINE_SCALAR)) return false;
    *p = (ma_voice_pool){ .config = c };
    p->lanes_enabled = c.engine == MA_POOL_ENGINE_AUTO && ma_lanes_supported();
    ma_synth_init_patch(&p->control, rate, patch ? patch : &ma_patch_tepih);
    initialize_slots(p);
    return true;
}

void ma_voice_pool_reset(ma_voice_pool *p) {
    ma_synth control;
    copy_voice(&control, &p->control);
    ma_voice_snap_controls(&control);
    float amount = p->slot[0].voice.character.amount;
    ma_voice_pool_config config = p->config;
    bool lanes_enabled = p->lanes_enabled;
    ma_rack *rack = p->rack;
    *p = (ma_voice_pool){ 0 };
    p->config = config;
    p->lanes_enabled = lanes_enabled;
    p->rack = rack;
    copy_voice(&p->control, &control);
    initialize_slots(p);
    ma_voice_pool_set_character(p, amount);
}

/* The notes held or sustained, for the rack's modulation bus (RK3): its
 * note envelope starts on a note-on and releases when none is left. */
static void count_keys(ma_voice_pool *p, bool struck) {
    unsigned keys = 0;
    for (unsigned g = 0; g < p->config.limit; g++)
        keys += p->group[g].phase == MA_CARD_HELD || p->group[g].phase == MA_CARD_SUSTAINED;
    p->keys = keys;
    if (p->rack) ma_rack_set_keys(p->rack, keys, struck);
}

/* What the bus reads from the pool, before a render: the macros as set, the
 * mod wheel and channel pressure, and the keys (again, for a rack attached
 * since the last note). */
static void feed_rack(ma_voice_pool *p) {
    if (!p->rack) return;
    ma_rack_set_performance(p->rack, p->control.macro, p->bus_wheel, p->bus_pressure);
    ma_rack_set_keys(p->rack, p->keys, false);
}

static void release_group(ma_voice_pool *p, unsigned g, uint8_t velocity) {
    ma_pool_group *group = &p->group[g];
    group->phase = MA_CARD_RELEASED;
    for (unsigned i = 0; i < p->config.limit; i++)
        if (p->slot[i].awake && p->slot[i].group == g)
            ma_synth_note_off(&p->slot[i].voice, group->channel, group->note, velocity);
}

uint64_t ma_voice_pool_note_off(ma_voice_pool *p, uint8_t channel,
    uint8_t note, uint8_t velocity) {
    if (channel >= 16 || note >= 128) return 0;
    unsigned chosen = MA_POOL_CAPACITY;
    for (unsigned g = 0; g < p->config.limit; g++) {
        const ma_pool_group *group = &p->group[g];
        if (group->phase == MA_CARD_HELD && group->channel == channel
            && group->note == note && (chosen == MA_POOL_CAPACITY
            || group->allocation_id < p->group[chosen].allocation_id)) chosen = g;
    }
    if (chosen == MA_POOL_CAPACITY) return 0;
    if (p->sustain[channel]) p->group[chosen].phase = MA_CARD_SUSTAINED;
    else release_group(p, chosen, velocity);
    count_keys(p, false);
    return p->group[chosen].allocation_id;
}

static unsigned priority(ma_card_phase phase) {
    return phase == MA_CARD_RELEASED ? 0 : phase == MA_CARD_SUSTAINED ? 1 : 2;
}
static unsigned victim(const ma_voice_pool *p) {
    unsigned chosen = MA_POOL_CAPACITY;
    float levels[MA_POOL_CAPACITY] = { 0 };
    for (unsigned i = 0; i < p->config.limit; i++) {
        const ma_pool_slot *s = &p->slot[i];
        if (s->awake && s->voice.amp_envelope.level > levels[s->group])
            levels[s->group] = s->voice.amp_envelope.level;
    }
    for (unsigned g = 0; g < p->config.limit; g++) {
        const ma_pool_group *a = &p->group[g];
        if (a->phase == MA_CARD_IDLE) continue;
        if (chosen == MA_POOL_CAPACITY) { chosen = g; continue; }
        const ma_pool_group *b = &p->group[chosen];
        unsigned ap = priority(a->phase), bp = priority(b->phase);
        bool older = a->allocation_id < b->allocation_id;
        if (ap < bp || (ap == bp && (ap == 2 ? older
            : levels[g] < levels[chosen]
                || (levels[g] == levels[chosen] && older)))) chosen = g;
    }
    return chosen;
}

static void steal(ma_voice_pool *p, unsigned g) {
    ma_card_phase phase = p->group[g].phase;
    if (phase == MA_CARD_RELEASED) p->diagnostics.steals_released++;
    else if (phase == MA_CARD_SUSTAINED) p->diagnostics.steals_sustained++;
    else p->diagnostics.steals_held++;
    for (unsigned i = 0; i < p->config.limit; i++) {
        ma_pool_slot *s = &p->slot[i];
        if (!s->awake || s->group != g) continue;
        s->transition_from = s->last_contribution;
        s->transition_remaining = p->transition_frames;
        s->awake = false;
        p->diagnostics.active_slots--;
    }
    p->group[g] = (ma_pool_group){ 0 };
}

uint64_t ma_voice_pool_note_on(ma_voice_pool *p, uint8_t channel,
    uint8_t note, uint8_t velocity) {
    if (channel >= 16 || note >= 128) return 0;
    if (!velocity) { (void)ma_voice_pool_note_off(p, channel, note, 0); return 0; }
    if (!p->next_allocation) return 0;
    unsigned count = p->config.unison_count;
    while (p->config.limit - p->diagnostics.active_slots < count)
        steal(p, victim(p));
    unsigned g = 0;
    while (p->group[g].phase != MA_CARD_IDLE) g++;
    uint64_t id = p->next_allocation++;
    p->group[g] = (ma_pool_group){ .allocation_id = id,
        .channel = channel, .note = note, .phase = MA_CARD_HELD };
    for (unsigned member = 0; member < count; member++) {
        unsigned i = p->cursor;
        while (p->slot[i].awake) i = (i + 1) % p->config.limit;
        p->cursor = (uint8_t)((i + 1) % p->config.limit);
        ma_pool_slot *s = &p->slot[i];
        ma_character c = s->voice.character;
        ma_glide glide = s->voice.glide;
        copy_voice(&s->voice, &p->control);
        s->voice.character = c;
        if (p->control.glide.enabled && glide.initialized) {
            s->voice.glide.current_note = glide.current_note;
            s->voice.glide.initialized = true;
        }
        ma_synth_set_pitch_bend(&s->voice, p->bend[channel]);
        ma_synth_set_channel_pressure(&s->voice, p->pressure[channel]);
        ma_synth_set_mod_wheel(&s->voice, p->mod_wheel[channel]);
        ma_synth_note_on(&s->voice, channel, note, velocity);
        ma_voice_snap_controls(&s->voice);
        uint64_t seed = slot_seed(p, i) ^ (id * UINT64_C(0xd1b54a32d192ed03));
        s->voice.oscillator1.phase_q48 = tw_splitmix64(&seed) >> 16;
        s->voice.oscillator2.phase_q48 = tw_splitmix64(&seed) >> 16;
        s->voice.oscillator1.triangle_initialized = false;
        s->voice.oscillator2.triangle_initialized = false;
        s->voice.raster.phase_q48 = tw_splitmix64(&seed) >> 16;
        s->voice.noise_state = tw_splitmix64(&seed);
        s->detune_cents = count == 1 ? 0 : p->config.detune_cents
            * (float)(2 * (int)member - (int)count + 1) / (float)(count - 1);
        s->allocation_id = id;
        s->group = (uint8_t)g;
        s->awake = true;
        p->diagnostics.active_slots++;
        p->diagnostics.wakes++;
    }
    if (p->diagnostics.active_slots > p->diagnostics.peak_slots)
        p->diagnostics.peak_slots = p->diagnostics.active_slots;
    count_keys(p, true);
    return id;
}

void ma_voice_pool_set_sustain(ma_voice_pool *p, uint8_t channel, bool down) {
    if (channel >= 16) return;
    p->sustain[channel] = down;
    if (!down)
        for (unsigned g = 0; g < p->config.limit; g++)
            if (p->group[g].phase == MA_CARD_SUSTAINED
                && p->group[g].channel == channel) release_group(p, g, 0);
    count_keys(p, false);
}
void ma_voice_pool_panic(ma_voice_pool *p) {
    for (unsigned ch = 0; ch < 16; ch++) p->sustain[ch] = false;
    for (unsigned g = 0; g < p->config.limit; g++)
        if (p->group[g].phase == MA_CARD_HELD || p->group[g].phase == MA_CARD_SUSTAINED)
            release_group(p, g, 0);
    count_keys(p, false);
}

static float bounded(float x, float lo, float hi) {
    if (!(x >= -FLT_MAX && x <= FLT_MAX)) return 0;
    return x < lo ? lo : x > hi ? hi : x;
}
void ma_voice_pool_set_pitch_bend(ma_voice_pool *p, uint8_t ch, float x) {
    if (ch >= 16) return;
    p->bend[ch] = bounded(x, -2, 2);
    for (unsigned i = 0; i < p->config.limit; i++)
        if (p->slot[i].awake && p->slot[i].voice.channel == ch)
            ma_synth_set_pitch_bend(&p->slot[i].voice, p->bend[ch]);
}
void ma_voice_pool_set_channel_pressure(ma_voice_pool *p, uint8_t ch, float x) {
    if (ch >= 16) return;
    p->pressure[ch] = p->bus_pressure = bounded(x, 0, 1);
    for (unsigned i = 0; i < p->config.limit; i++)
        if (p->slot[i].awake && p->slot[i].voice.channel == ch)
            ma_synth_set_channel_pressure(&p->slot[i].voice, p->pressure[ch]);
}
void ma_voice_pool_set_mod_wheel(ma_voice_pool *p, uint8_t ch, float x) {
    if (ch >= 16) return;
    p->mod_wheel[ch] = p->bus_wheel = bounded(x, 0, 1);
    for (unsigned i = 0; i < p->config.limit; i++)
        if (p->slot[i].awake && p->slot[i].voice.channel == ch)
            ma_synth_set_mod_wheel(&p->slot[i].voice, p->mod_wheel[ch]);
}
void ma_voice_pool_set_poly_pressure(ma_voice_pool *p, uint8_t ch,
    uint8_t note, float x) {
    for (unsigned i = 0; i < p->config.limit; i++)
        if (p->slot[i].awake)
            ma_synth_set_poly_pressure(&p->slot[i].voice, ch, note, x);
}
void ma_voice_pool_set_macro(ma_voice_pool *p, ma_macro_id macro, float x) {
    ma_synth_set_macro(&p->control, macro, x);
    for (unsigned i = 0; i < p->config.limit; i++)
        if (p->slot[i].awake) ma_synth_set_macro(&p->slot[i].voice, macro, x);
}
void ma_voice_pool_set_character(ma_voice_pool *p, float x) {
    for (unsigned i = 0; i < MA_POOL_CAPACITY; i++)
        p->slot[i].voice.character.amount = bounded(x, 0, 1);
}
void ma_voice_pool_set_glide(ma_voice_pool *p, bool enabled, float seconds) {
    ma_synth_set_glide(&p->control, enabled, seconds);
    for (unsigned i = 0; i < p->config.limit; i++)
        ma_synth_set_glide(&p->slot[i].voice, enabled, seconds);
}
void ma_voice_pool_attach_rack(ma_voice_pool *p, ma_rack *rack) {
    p->rack = rack;
    if (rack) ma_rack_set_seed(rack, p->config.session_seed);
}

void ma_voice_pool_set_lfo(ma_voice_pool *p, float depth, float rate_hz) {
    ma_synth_set_lfo(&p->control, depth, rate_hz);
    for (unsigned i = 0; i < p->config.limit; i++)
        if (p->slot[i].awake)
            ma_synth_set_lfo(&p->slot[i].voice, depth, rate_hz);
}
void ma_voice_pool_set_output(ma_voice_pool *p, float drive, float width,
    float crossfeed, float master) {
    ma_synth_set_output(&p->control, drive, width, crossfeed, master);
    if (p->control.width == 0) p->control.smoothers.width = (ma_smoother){ 0 };
}
void ma_voice_pool_set_patch(ma_voice_pool *p, const ma_patch *patch) {
    ma_voice_patch_controls(&p->control, patch);
    if (p->control.width == 0) p->control.smoothers.width = (ma_smoother){ 0 };
    for (unsigned i = 0; i < p->config.limit; i++)
        if (p->slot[i].awake) ma_voice_patch_controls(&p->slot[i].voice, patch);
}

static void update_pan(ma_voice_pool *p, float width, float dispersion) {
    if (p->pan_width == width && p->pan_dispersion == dispersion) return;
    p->pan_width = width;
    p->pan_dispersion = dispersion;
    for (unsigned i = 0; i < p->config.limit; i++) {
        float base = p->config.limit == 1 ? 0
            : .75f * (float)(2 * (int)i - (int)p->config.limit + 1)
                / (float)(p->config.limit - 1);
        float position = width == 0 ? 0 : base * width + base * .10f * dispersion * width;
        position = bounded(position, -1, 1);
        ma_card_pan pan = { .position = position, .left = 1, .right = 1 };
        if (position != 0) {
            float turns = (position + 1) * .125f;
            pan.left = 1.41421356237f * tw_sin_turns(.25f - turns);
            pan.right = 1.41421356237f * tw_sin_turns(turns);
        }
        p->pan[i] = pan;
    }
}

/* One output frame's mix: transition, pan, sum, sleep and groups in slot
 * order, then the output front. `run` < 0 is the scalar engine, where each
 * awake voice ticks here. `run` >= 0 is a frame of a computed run
 * (run_banks below): the voice outputs and the frame at which a slot falls
 * asleep were found ahead, bank by bank, and the lane was scattered there.
 * Both give the bits of computing every voice inside this loop. Voices share
 * no state, and what decides a sleep (the group's released phase, the
 * voice's own envelope) changes only at events or in that voice. */
/* RK3b: the pool's own controls under the rack bus's routes. */
[[gnu::noinline]] static void pool_mod(const ma_voice_mod *m, float *width, float *drive) {
    if (m->mask >> MA_VT_WIDTH & 1u) *width = bounded(*width + m->sum[MA_VT_WIDTH], 0, 1);
    if (m->mask >> MA_VT_BODY_DRIVE & 1u) *drive = bounded(*drive + m->sum[MA_VT_BODY_DRIVE], 0, 1);
}

[[gnu::always_inline]] static inline ma_frame pool_front(ma_voice_pool *p, int run, bool *finite) {
    ma_voice_tick_controls(&p->control);
    ma_synth *control = &p->control;
    float width = control->width == 0 ? 0 : control->smoothers.width.current;
    float drive = control->smoothers.body_drive.current;
    const ma_voice_mod *mod = p->mod_frames ? &p->mod_run[run < 0 ? 0 : run] : nullptr;
    if (mod && mod->mask) pool_mod(mod, &width, &drive);
    update_pan(p, width, control->smoothers.spatial_dispersion.current);
    float left = 0, right = 0;
    bool live_group[MA_POOL_CAPACITY] = { false };
    for (unsigned i = 0; i < p->config.limit; i++) {
        ma_pool_slot *s = &p->slot[i];
        if (run < 0 && s->awake) s->voice.mod = mod;
        float raw = s->awake
            ? (run >= 0 ? p->run_out[i / MA_LANES][run][i % MA_LANES]
                        : ma_voice_tick_detuned(&s->voice, s->detune_cents))
                * p->group_gain
            : 0;
        if (s->transition_remaining) {
            float old = (float)s->transition_remaining / (float)p->transition_frames;
            raw = s->transition_from * old + raw * (1 - old);
            s->transition_remaining--;
        }
        s->last_contribution = raw;
        left += raw * p->pan[i].left;
        right += raw * p->pan[i].right;
        bool sleeps = run >= 0
            ? s->awake && p->run_sleep[i] == run
            : s->awake && p->group[s->group].phase == MA_CARD_RELEASED
                && s->voice.amp_envelope.stage == MA_ENVELOPE_IDLE;
        if (sleeps) {
            s->awake = false;
            p->diagnostics.active_slots--;
            p->diagnostics.sleeps++;
        }
        if (s->awake) live_group[s->group] = true;
    }
    for (unsigned g = 0; g < p->config.limit; g++)
        if (!live_group[g]) p->group[g] = (ma_pool_group){ 0 };
    float mid = (.5f * left + .5f * right) * .125f;
    float side = (.5f * left - .5f * right) * .125f
        * (1 - control->smoothers.crossfeed.current);
    if (width == 0 || control->smoothers.crossfeed.current == 1) {
        float dc = .5f * p->output.dc_lp_left + .5f * p->output.dc_lp_right;
        p->output.dc_lp_left = dc;
        p->output.dc_lp_right = dc;
    }
    return ma_output_front(&p->output, mid, side, drive,
        control->smoothers.body_load_ratio.current, finite);
}

/* The voice banks of one part over the run: eight voices per vector, then,
 * lane by lane in slot order, the sleep test the mix applies per frame. A
 * lane that falls asleep is scattered at once, its state frozen, exactly as
 * the per-frame path does. Banks of different parts touch disjoint slots and
 * lanes; the groups are only read. */
static void run_banks(void *arg, unsigned part) {
    ma_voice_pool *p = arg;
    unsigned n = p->run_frames;
    for (unsigned b = 0; b * MA_LANES < p->config.limit; b++) {
        if (p->run_part[b] != part) continue;
        ma_voice_lanes *bank = &p->lanes[b];
        ma_synth *voice[MA_LANES];
        float detune[MA_LANES];
        for (unsigned l = 0; l < MA_LANES; l++) {
            unsigned i = b * MA_LANES + l;
            bool here = i < p->config.limit;
            voice[l] = &p->slot[here ? i : 0].voice;   /* a lane past the limit is never active */
            detune[l] = here ? p->slot[i].detune_cents : 0.0f;
        }
        /* RK3b: the bus's offsets, the same for every voice. Without a
         * route into the voices the pointer is cleared once a run, not
         * stored into eight slots every frame. */
        if (!p->mod_frames)
            for (unsigned l = 0; l < MA_LANES; l++)
                if (bank->active >> l & 1u) voice[l]->mod = nullptr;
        for (unsigned f = 0; f < n && bank->active; f++) {
            if (p->mod_frames)
                for (unsigned l = 0; l < MA_LANES; l++)
                    if (bank->active >> l & 1u) voice[l]->mod = &p->mod_run[f];
            ma_lanes_tick(bank, voice, detune, p->run_out[b][f]);
            for (unsigned l = 0; l < MA_LANES; l++) {
                if (!(bank->active >> l & 1u)) continue;
                ma_pool_slot *s = &p->slot[b * MA_LANES + l];
                if (p->group[s->group].phase == MA_CARD_RELEASED
                    && s->voice.amp_envelope.stage == MA_ENVELOPE_IDLE) {
                    p->run_sleep[b * MA_LANES + l] = (int16_t)f;
                    ma_lanes_scatter(bank, l, &s->voice);
                    bank->active &= (uint8_t)~(1u << l);
                }
            }
        }
    }
}

/* Spread the active banks over at most `parts` parts, each bank to the
 * least loaded part so far (by active voices). Returns the parts in use. */
static unsigned plan_parts(ma_voice_pool *p, unsigned parts) {
    if (parts > MA_POOL_BANKS) parts = MA_POOL_BANKS;
    unsigned load[MA_POOL_BANKS] = { 0 }, used = 0;
    for (unsigned b = 0; b * MA_LANES < p->config.limit; b++) {
        unsigned best = 0;
        for (unsigned k = 1; k < parts; k++)
            if (load[k] < load[best]) best = k;
        unsigned voices = (unsigned)__builtin_popcount(p->lanes[b].active);
        p->run_part[b] = (uint8_t)(voices ? best : 0);
        load[p->run_part[b]] += voices;
    }
    for (unsigned k = 0; k < parts; k++) used += load[k] != 0;
    return used;
}

/* Master and safety after the rack (RKD9; chorus and reverb are rack
 * blocks since RK2). */
[[gnu::always_inline]] static inline ma_frame pool_back(ma_voice_pool *p, ma_frame x, bool finite) {
    return ma_output_back(&p->output, x, p->control.master_level, finite);
}

static ma_frame pool_tick(ma_voice_pool *p) {
    bool finite;
    /* RK3b: the bus steps this frame before the voices read it. */
    p->mod_frames = p->rack ? ma_rack_voice_ahead(p->rack, 1, p->mod_run) : 0;
    ma_frame x = pool_front(p, -1, &finite);
    if (finite && p->rack) x = ma_rack_tick(p->rack, x);
    else if (p->rack) ma_rack_skip(p->rack);
    return pool_back(p, x, finite);
}

ma_frame ma_voice_pool_tick(ma_voice_pool *p) {
    feed_rack(p);
    return pool_tick(p);
}

void ma_voice_pool_render(ma_voice_pool *p, ma_frame *frames, size_t count) {
    ma_voice_pool_render_parallel(p, frames, count, nullptr);
}

void ma_voice_pool_render_parallel(ma_voice_pool *p, ma_frame *frames, size_t count,
                                   const ma_pool_executor *executor) {
    feed_rack(p);
    if (!p->lanes_enabled || !count) {
        for (size_t i = 0; i < count; i++) frames[i] = pool_tick(p);
        return;
    }
    unsigned banks = (p->config.limit + MA_LANES - 1u) / MA_LANES;
    for (unsigned b = 0; b < banks; b++) {
        ma_lanes_begin(&p->lanes[b]);
        for (unsigned l = 0; l < MA_LANES; l++) {
            unsigned i = b * MA_LANES + l;
            if (i < p->config.limit && p->slot[i].awake)
                ma_lanes_gather(&p->lanes[b], l, &p->slot[i].voice);
        }
    }
    /* Run by run: the voice banks for the run (on the executor's parts when
     * there is one), then the per-frame mix and output front, the rack over
     * the run (its AVX2 wavefront where an EQ is settled), then master
     * and safety. Rack and output share no state with the
     * voices, so this is the per-frame result bit for bit (test/ma_rack.c,
     * test/ma_pool_parallel.c). */
    bool skip[MA_POOL_RUN];
    for (size_t at = 0; at < count;) {
        size_t n = count - at < MA_POOL_RUN ? count - at : MA_POOL_RUN;
        /* RK3b: the bus steps the run ahead for the voices, or one frame
         * when a route into them hears the follower. */
        unsigned ahead = p->rack ? ma_rack_voice_ahead(p->rack, (unsigned)n, p->mod_run) : 0;
        if (ahead) n = ahead;
        p->mod_frames = ahead;
        p->run_frames = (uint16_t)n;
        for (unsigned i = 0; i < p->config.limit; i++) p->run_sleep[i] = -1;
        /* A run of one frame stays on this thread: waking the others would
         * cost more than it saves. */
        unsigned want = executor && executor->run && executor->parts > 1 && n > 1 ? executor->parts : 1;
        unsigned parts = plan_parts(p, want);
        if (parts > 1) executor->run(executor->context, run_banks, p, parts);
        else run_banks(p, 0);
        for (size_t i = 0; i < n; i++) {
            bool finite;
            frames[at + i] = pool_front(p, (int)i, &finite);
            skip[i] = !finite;
        }
        if (p->rack) ma_rack_process(p->rack, frames + at, skip, n, true);
        for (size_t i = 0; i < n; i++) frames[at + i] = pool_back(p, frames[at + i], !skip[i]);
        at += n;
    }
    for (unsigned b = 0; b < banks; b++)
        for (unsigned l = 0; l < MA_LANES; l++)
            if (p->lanes[b].active >> l & 1u)
                ma_lanes_scatter(&p->lanes[b], l, &p->slot[b * MA_LANES + l].voice);
}
