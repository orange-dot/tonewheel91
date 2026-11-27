/* Mamut Analog core — freestanding C23, fixed caller-owned state.
 * Constants and numeric contracts: docs/ma-constants.md. */
#ifndef MAMUTANALOG_H
#define MAMUTANALOG_H

#include "tonewheel.h"

typedef struct {
    float attack_ms;
    float decay_ms;
    float sustain;
    float release_ms;
} ma_adsr;

typedef enum {
    MA_ENVELOPE_IDLE,
    MA_ENVELOPE_ATTACK,
    MA_ENVELOPE_DECAY,
    MA_ENVELOPE_SUSTAIN,
    MA_ENVELOPE_RELEASE,
} ma_envelope_stage;

typedef struct {
    float level;
    float completion_error;
    ma_envelope_stage stage;
} ma_envelope;

typedef struct {
    float left;
    float right;
} ma_frame;

typedef enum {
    MA_MACRO_GRAVITACIJA,
    MA_MACRO_BLOOM,
    MA_MACRO_HEAT,
    MA_MACRO_RUIN,
    MA_MACRO_SWARM,
    MA_MACRO_COUNT,
} ma_macro_id;

typedef struct {
    float saw_level;
    float pulse_level;
    float triangle_level;
    float sine_level;
    float pulse_width;
    /* The triangle core's shapers (docs/ma-vco-plan.md, V3): the sine of a
     * long-tailed pair and the saw of a switched pair, both on the
     * triangle. Zero levels are an exact bypass. */
    float tri_sine_level;
    float tri_saw_level;
} ma_vco_controls;

typedef struct {
    ma_vco_controls vco1;
    ma_vco_controls vco2;
    float vco2_level;
    int vco2_interval;
    float vco2_fine_cents;
    float sync_amount;
    float sync_softness;
    float crossmod_amount;
    float noise_level;
    float raster_mix;
    float raster_position;
    float raster_warp;
    float bcs_amount;
    float bcs_regime;
    float mozaik_mix;
    float mozaik_slope;
    float mozaik_contrast;
    float mozaik_phason;
    float mozaik_drift;
    float mixer_pressure;
    float filter_cutoff_hz;
    float filter_resonance;
    float filter_drive;
    float filter_env_amount;
    float filter_keytrack;
    ma_adsr amp_adsr;
    ma_adsr filter_adsr;
    float macro[MA_MACRO_COUNT];
    float body_drive;
    float width;
    float crossfeed;
    float master_level;
    /* Glas (ma-constants.md 10C). Zero mixes are an exact bypass. */
    float formant_mix;
    float formant_vowel;
    float formant_shift;
    float formant_orbita;
    float grain_mix;
    /* Circuit-derived oscillator pitch (docs/ma-vco-plan.md). vco_analog is
     * how much of the VCO-2 pitch law applies; zero is an exact bypass.
     * vco_dead_time is the share of the saw core's reset dead time left
     * untrimmed: zero is a board with its high-frequency trim set, one a
     * board without that trim (flat at the top). */
    float vco_analog;
    float vco_dead_time;
    /* How soft the two cores' shared supply is (V4): 0 a well-decoupled
     * board, 1 a 10 ohm / 100 nF rail; the cores pull each other near
     * unison, the octave and the fifth. Scales with vco_analog. */
    float vco_supply;
} ma_patch;

/* Compiled factory bank; hosted mirrors are not core dependencies. */
extern const ma_patch ma_patch_tepih;
extern const ma_patch ma_patch_lead;
extern const ma_patch ma_patch_dubina;
extern const ma_patch ma_patch_raster;
extern const ma_patch ma_patch_prizma;
extern const ma_patch ma_patch_granica;
extern const ma_patch ma_patch_kolo;

typedef struct {
    float current;
    float target;
    float step;
    uint16_t remaining;
} ma_smoother;

typedef struct {
    float attack;
    float decay;
    float release;
} ma_envelope_time_bias;

/* Bank-owned physical-card calibration. Time and VCA biases are fractional
 * full-character values; sustain has no stage time and is not varied. */
typedef struct {
    float amount;
    ma_smoother smoother;
    float vco1_cents;
    float vco2_cents;
    float cutoff_octaves;
    ma_envelope_time_bias amp_time_bias;
    ma_envelope_time_bias filter_time_bias;
    float vca_bias;
    uint64_t walk_state;
    float walk_target;
    float walk_cents;
    float walk_step;
    uint8_t walk_phase;
    bool assigned;
    /* The card's two VCO-2 cores (docs/ma-vco-plan.md): its temperature away
     * from the trim temperature, VCO2's own offset from it, and per core the
     * extra capacitor current (as a frequency) and the reset dead time. */
    float temp_k;
    float vco2_temp_k;
    float vco_extra_hz[2];
    float vco_dead_us[2];
} ma_character;

typedef struct {
    float current_note;
    float target_note;
    float step;
    float seconds;
    uint32_t remaining;
    bool enabled;
    bool initialized;
} ma_glide;

typedef struct {
    float phase;
    float depth;
    float rate_hz;
} ma_lfo;

typedef struct {
    ma_smoother saw_level;
    ma_smoother pulse_level;
    ma_smoother triangle_level;
    ma_smoother sine_level;
    ma_smoother pulse_width;
    ma_smoother tri_sine_level;
    ma_smoother tri_saw_level;
} ma_vco_smoothers;

typedef struct {
    ma_vco_smoothers vco1;
    ma_vco_smoothers vco2;
    ma_smoother vco2_level;
    ma_smoother vco2_fine_cents;
    ma_smoother sync_amount;
    ma_smoother sync_softness;
    ma_smoother crossmod_amount;
    ma_smoother noise_level;
    ma_smoother raster_mix;
    ma_smoother raster_position;
    ma_smoother raster_warp;
    ma_smoother bcs_amount;
    ma_smoother bcs_regime;
    ma_smoother mozaik_mix;
    ma_smoother mozaik_slope;
    ma_smoother mozaik_contrast;
    ma_smoother mozaik_drift;
    ma_smoother mixer_pressure;
    ma_smoother filter_cutoff_hz;
    ma_smoother filter_resonance;
    ma_smoother filter_drive;
    ma_smoother filter_env_amount;
    ma_smoother filter_keytrack;
    ma_smoother pitch_bend_semitones;
    ma_smoother poly_pressure;
    ma_smoother lfo_depth;
    ma_smoother lfo_rate_hz;
    ma_smoother body_drive;
    ma_smoother body_load_ratio;
    ma_smoother width;
    ma_smoother crossfeed;
    ma_smoother spatial_dispersion;
} ma_control_smoothers;

typedef struct {
    float gravitacija;
    float bloom;
    float heat;
    float ruin;
    float swarm;
    float horizont_open;
    float horizont_air;
    float horizont_span;
    float pec_mass;
    float pec_heat;
    float pec_pressure;
    float baklja_ready;
    float baklja_edge;
    float baklja_sync_bias;
    float grav_pull;
    float mass;
    float strain;
    float headroom;
    float body_focus;
    float rupture_threshold;
    float rupture_response;
    float spatial_dispersion;
} ma_identity;

typedef struct {
    uint64_t phase_q48;
    /* One plus the phase run since a sync reset that touched an edge zone,
     * or 0: no such reset, or the run has passed the zone. While it is
     * nonzero, sync_carry holds how far behind the reset the wrap, the pulse
     * edge and the half-turn edge were last crossed (ma-constants.md 3.2). */
    uint64_t sync_run_q48;
    float sync_carry[3];
    float triangle;
    float sync_residual;
    float guard_gain;
    float guard_target;
    float guard_step;
    uint16_t guard_frames;
    bool triangle_initialized;
    float rise;             /* the triangle's last rise (V2); 0: none yet */
    float shaper_dc;        /* the sine shaper's coupling capacitor (V3b) */
} ma_oscillator;

typedef struct {
    uint32_t frac_q32;
    uint32_t applied_phason_q32;
    uint32_t pending_phason_q32;
    uint32_t tiles_emitted;
    float tile_pos;
    float tile_len;
    float tile_sign;
    float guard_gain;
    float guard_target;
    float guard_step;
    uint16_t guard_frames;
    bool has_pending_phason;
} ma_mozaik;

typedef struct {
    uint64_t phase_q48;
    uint8_t mip;
} ma_raster;

typedef struct {
    float hopf_re;
    float hopf_im;
    float duffing_x;
    float duffing_v;
    float output;
    float maximum_state;
    uint64_t reset_count;
} ma_bcs;

/* Glas: four formant centres shared by a formant bank after the ladder and
 * a pitch-synchronous formant-grain source; Orbita moons can capture the
 * centres on the voice's harmonics. ma-constants.md 10C. */
enum { MA_FORMANTS = 4, MA_GRAINS_PER_FORMANT = 4 };

typedef struct {
    float s1;
    float s2;
} ma_formant_svf;

typedef struct {
    float ratio;
    int16_t captured;   /* harmonic number, or -1 */
    int16_t candidate;
    uint8_t hold;
} ma_formant_moon;

typedef struct {
    float phase;
    float step;
    float envelope;
    float decay;
    float attack_pos;
    float attack_step;
    float gain;
    bool active;
} ma_grain;

typedef struct {
    float formant_mix;
    float formant_vowel;
    float formant_shift;
    float formant_orbita;
    float grain_mix;
    ma_smoother mix_smoother;
    ma_smoother vowel_smoother;
    ma_smoother shift_smoother;
    ma_smoother grain_smoother;
    ma_formant_svf svf[MA_FORMANTS];
    ma_formant_moon moon[MA_FORMANTS];
    float centre_hz[MA_FORMANTS];
    float g[MA_FORMANTS];
    float k[MA_FORMANTS];
    ma_grain grain[MA_FORMANTS][MA_GRAINS_PER_FORMANT];
    float pulse_phase;
    float grain_out[2];
    float frame_grain_mix;  /* this frame's grain mix; 0 when Glas is idle */
    float frame_mix;        /* this frame's formant mix, the rack bus's routes included (RK3b) */
    uint8_t grain_cursor[MA_FORMANTS];
    uint8_t tick_pos;
    bool retrigger;
    bool coefficients_ready;
    uint64_t captures;
    uint64_t releases;
    uint64_t resets;
    uint64_t grains_launched;
    uint64_t grains_stolen;
    uint32_t coefficient_epoch;  /* bumped by every Orbita tick */
} ma_glas;

typedef struct {
    float state[4];
    float y4_guess;
    float output_history[7];
    float pressure_input;
    float pressure_output;
    uint32_t reset_count;
    uint8_t output_pos;
} ma_ladder;

typedef struct {
    uint64_t sanitization_count;
    uint64_t knee_hit_count;
    uint64_t tiny_flush_count;
    float pre_peak;
    float post_peak;
    float maximum_reduction;
} ma_output_diagnostics;

typedef struct {
    tw_drive body;
    float dc_lp_left;
    float dc_lp_right;
    float dc_coefficient;
    float pre_body;
    float post_body;
    ma_output_diagnostics diagnostics;
} ma_output_state;

typedef struct {
    float sample_rate_hz;
    ma_vco_controls vco1;
    ma_vco_controls vco2;
    float vco2_level;
    int vco2_interval;
    float vco2_fine_cents;
    float vco_analog;
    float vco_dead_time;
    float vco_supply;
    /* The circuit's frame, from here to vco_couple_jump: written every frame
     * and read by the one-voice tick. The pool's vector lanes work from
     * their lane inputs and leave the same values here. */
    float vco2_bend;        /* this frame: VCO2's law over VCO1's, minus one */
    /* this frame's circuit shapes (V2): each triangle's rise less 0.5, the
     * swing its shapers see less 1, and the saw's bow; all 0 without the law */
    float vco_skew[2];
    float vco_swell[2];
    float vco_bow;
    float vco_ramp_bow[2][2];   /* each triangle's rise and fall bow (V2c), 0 = straight */
    float vco_buffer;           /* B1's buffer bend (V2d): the amount, 0 = none */
    /* this frame's coupling of the two cores (V4): lock range in Hz (0 =
     * none), VCO2 over VCO1 near p:q, and the phase it locks at */
    float vco_couple_hz, vco_couple_p, vco_couple_q, vco_couple_jump;
    float sync_amount;
    float sync_softness;
    float crossmod_amount;
    float noise_level;
    float raster_mix;
    float raster_position;
    float raster_warp;
    float bcs_amount;
    float bcs_regime;
    float mozaik_mix;
    float mozaik_slope;
    float mozaik_contrast_control;
    float mozaik_contrast;
    uint32_t mozaik_slope_q32;
    uint32_t mozaik_phason_q32;
    float mozaik_drift;
    float mixer_pressure;
    float filter_cutoff_hz;
    float filter_g;
    float filter_cutoff_effective_hz;
    float filter_resonance;
    float filter_drive;
    float filter_env_amount;
    float filter_keytrack;
    ma_adsr amp_adsr;
    ma_adsr filter_adsr;
    ma_envelope amp_envelope;
    ma_envelope filter_envelope;
    float macro[MA_MACRO_COUNT];
    float pitch_bend_semitones;
    ma_glide glide;
    ma_lfo lfo;
    uint32_t ignored_release_velocities;   /* fills the hole after lfo */
    ma_character character;
    float channel_pressure;
    float poly_pressure;
    float mod_wheel;
    ma_identity identity_zero;
    ma_identity identity;
    ma_control_smoothers smoothers;
    float body_drive;
    float body_load_ratio;
    float master_level;
    /* This frame's offsets from the rack's modulation bus (RK3b), set by the
     * pool for its voices; nullptr (or an empty mask) leaves every control
     * as the smoothers have it. Read every frame, so it shares a cache line
     * with the last smoothers and the noise state, which the front path
     * touches anyway. width and crossfeed (read only when targets are
     * computed) moved to the end and the counter into a hole, so every
     * other field keeps its pre-RK3b offset and ma_synth its size: a pool
     * slot stays 45 cache lines (docs/ma-rack-rk3b.md, Performance). */
    const struct ma_voice_mod *mod;
    uint64_t noise_state;
    ma_oscillator oscillator1;
    ma_oscillator oscillator2;
    ma_raster raster;
    ma_bcs bcs;
    ma_mozaik mozaik;
    ma_ladder ladder;
    ma_output_state output;
    ma_glas glas;
#if defined(MA_SOURCE_EVIDENCE)
    float oversample_history[3][31];
    uint8_t oversample_history_pos[3];
#else
    float oversample_history[2][31];
    uint8_t oversample_history_pos[2];
#endif
    uint8_t note;
    uint8_t velocity;
    uint8_t channel;
    bool note_active;
    float width;
    float crossfeed;
} ma_synth;

static_assert(sizeof(ma_synth) < 1024u * 1024u);


enum {
    MA_CARD_COUNT = 5,
    MA_CARD_NONE = UINT8_MAX,
};

typedef enum {
    MA_CARD_IDLE,
    MA_CARD_HELD,
    MA_CARD_SUSTAINED,
    MA_CARD_RELEASED,
} ma_card_phase;

typedef struct {
    uint64_t age;
    uint8_t channel;
    uint8_t note;
    ma_card_phase phase;
} ma_card_owner;

typedef struct {
    float position;
    float left;
    float right;
} ma_card_pan;

typedef struct {
    ma_output_state output;
    ma_card_pan pan[MA_CARD_COUNT];
    float width;
    float dispersion;
    float pre_side;
    float post_side;
} ma_stereo_state;

typedef struct {
    ma_synth card[MA_CARD_COUNT];
    ma_card_owner owner[MA_CARD_COUNT];
    ma_stereo_state stereo;
    uint64_t next_age;
    uint64_t ignored_release_velocities;
    uint8_t cursor;
    bool sustain;
    bool unison;
} ma_card_bank;

static_assert(sizeof(ma_card_bank) < 1024u * 1024u);

/* MIDI-domain table lookups. Values 128..255 are hostile input and return
 * zero instead of indexing outside the pinned tables. */
[[nodiscard]] float ma_note_frequency_hz(uint8_t note);
[[nodiscard]] float ma_velocity_level(uint8_t velocity);
[[nodiscard]] float ma_velocity_filter(uint8_t velocity);
/* Pure MA1 safety transfer, exposed for boundary and evidence referees. */
[[nodiscard]] float ma_safety_curve(float sample);

void ma_synth_init(ma_synth *s, float sample_rate_hz);
void ma_synth_init_patch(ma_synth *s, float sample_rate_hz,
                         const ma_patch *patch);
/* Retains sample rate and physical-card character (including its clock),
 * and resets the remaining voice/DSP. */
void ma_synth_apply_patch(ma_synth *s, const ma_patch *patch);
void ma_synth_note_on(ma_synth *s, uint8_t channel, uint8_t note,
                      uint8_t velocity);
void ma_synth_note_off(ma_synth *s, uint8_t channel, uint8_t note,
                       uint8_t release_velocity);
[[nodiscard]] ma_frame ma_synth_tick(ma_synth *s);

void ma_synth_set_pitch_bend(ma_synth *s, float semitones);
void ma_synth_set_channel_pressure(ma_synth *s, float pressure);
void ma_synth_set_poly_pressure(ma_synth *s, uint8_t channel, uint8_t note,
                                float pressure);
void ma_synth_set_mod_wheel(ma_synth *s, float amount);

void ma_synth_set_vco1(ma_synth *s, ma_vco_controls controls);
void ma_synth_set_vco2(ma_synth *s, ma_vco_controls controls, float level,
                       int interval, float fine_cents);
/* The VCO-2 pitch law: amount [0,1] (zero is an exact bypass) and the share
 * of the reset dead time left untrimmed [0,1]. Not smoothed: an edit moves
 * the pitch by cents, without a phase step. */
void ma_synth_set_vco_analog(ma_synth *s, float amount, float dead_time);
/* How soft the two cores' shared supply is [0,1] (V4): their coupling near
 * unison, the octave and the fifth, scaled by the analog amount. */
void ma_synth_set_vco_supply(ma_synth *s, float supply);
void ma_synth_set_oscillator_modulation(ma_synth *s, float sync_amount,
                                        float sync_softness,
                                        float crossmod_amount,
                                        float noise_level);
void ma_synth_set_raster(ma_synth *s, float mix, float position, float warp);
/* Glas formant bank and Orbita formants (ma-constants.md 10C). Mix zero is
 * an exact, state-preserving bypass when grain mix is zero too. */
void ma_synth_set_formant(ma_synth *s, float mix, float vowel, float shift,
                          float orbita);
/* Glas formant grains: crossfade into the source at mix [0,1]. */
void ma_synth_set_grain(ma_synth *s, float mix);
/* BCS is a feedback coordinate, not an audible parallel source. Amount zero
 * is an exact state-preserving bypass; regime traverses stable, edge,
 * subharmonic and recovery landmarks over the unit interval. */
void ma_synth_set_bcs(ma_synth *s, float amount, float regime);
void ma_synth_set_mozaik(ma_synth *s, float mix, float slope,
                         float contrast, float phason, float drift);
void ma_synth_set_filter(ma_synth *s, float cutoff_hz, float resonance,
                         float drive, float mixer_pressure);
void ma_synth_set_filter_modulation(ma_synth *s, float envelope_amount,
                                    float keytrack);
void ma_synth_set_amp_adsr(ma_synth *s, ma_adsr adsr);
void ma_synth_set_filter_adsr(ma_synth *s, ma_adsr adsr);
void ma_synth_set_glide(ma_synth *s, bool enabled, float seconds);
void ma_synth_set_lfo(ma_synth *s, float depth, float rate_hz);
void ma_synth_set_macro(ma_synth *s, ma_macro_id macro, float value);
void ma_synth_set_output(ma_synth *s, float body_drive, float width,
                         float crossfeed, float master_level);

void ma_card_bank_init(ma_card_bank *bank, float sample_rate_hz);
void ma_card_bank_init_patch(ma_card_bank *bank, float sample_rate_hz,
                             const ma_patch *patch);
/* Event calls return the affected slot, or MA_CARD_NONE. */
[[nodiscard]] uint8_t ma_card_bank_note_on(ma_card_bank *bank,
                                           uint8_t channel, uint8_t note,
                                           uint8_t velocity);
[[nodiscard]] uint8_t ma_card_bank_note_off(ma_card_bank *bank,
                                            uint8_t channel, uint8_t note,
                                            uint8_t release_velocity);
void ma_card_bank_set_sustain(ma_card_bank *bank, bool down);
void ma_card_bank_panic(ma_card_bank *bank);
/* Mode changes panic first; unison NoteOn owns all five cards. */
void ma_card_bank_set_unison(ma_card_bank *bank, bool enabled);
/* Session control, default .20; finite values clamp to [0,1], others to 0.
 * Zero bypasses immediately; positive edits use the ordinary 6 ms ramp.
 * Call on the render thread, as with other bank controls. */
void ma_card_bank_set_character(ma_card_bank *bank, float amount);
/* Legacy per-card MA1 outputs in fixed slot order. Choose this or the stereo
 * entry point for a bank's lifetime; do not tick both for the same sample. */
void ma_card_bank_tick(ma_card_bank *bank,
                       ma_frame frames[static MA_CARD_COUNT]);
/* Sum raw cards through pan, shared mid body, DC block and safety. Card 0
 * owns shared output/identity controls; the bank remains single-timbre. */
[[nodiscard]] ma_frame ma_card_bank_tick_stereo(ma_card_bank *bank);
/* Common output controls on all cards; same ranges/fallbacks as MA1.
 * Direct width zero forces exact dual mono, including after stereo history. */
void ma_card_bank_set_output(ma_card_bank *bank, float body_drive,
                              float width, float crossfeed, float master_level);

/* MA2-7 digital pool. Initialize/reset only while stopped; all subsequent
 * calls belong to the render thread. No allocation or internal synchronization.
 * Configuration is session state, never part of ma_patch. IDs start at one;
 * zero means failure (including velocity-zero NoteOn, which performs NoteOff).
 * Exhausted uint64_t IDs fail without changing ownership until reset. */
enum { MA_POOL_CAPACITY = 64 };
#define MA_POOL_DEFAULT_SEED UINT64_C(0x4d41504f4f4c3031)
/* Render engine. AUTO renders eight voices per AVX2 vector when the CPU and
 * OS support AVX2 on x86-64, else one voice at a time; SCALAR always renders
 * one voice at a time. Both run the same DSP kernels and produce identical
 * bits. */
typedef enum : uint8_t { MA_POOL_ENGINE_AUTO = 0, MA_POOL_ENGINE_SCALAR = 1 } ma_pool_engine;
typedef struct {
    uint8_t limit;                 /* 1..64, divisible by unison_count */
    uint8_t unison_count;          /* 1, 2, 4, 8 */
    float detune_cents;            /* finite 0..100, symmetric +/- range */
    uint64_t session_seed;
    ma_pool_engine engine;         /* zero (AUTO) when left unset */
} ma_voice_pool_config;
extern const ma_voice_pool_config ma_voice_pool_default_config;

/* Chorus and reverb kernels (MA3-2, ma-constants.md section 13). Since RK2
 * the pool carries neither: both are insert-rack blocks (below). ma_effects
 * is the same pair as a standalone value for a hosted layer that is not a
 * pool. Disabled freezes state; false->true restarts that stage in the
 * setter. Enabled mix zero advances history and returns incoming bits
 * exactly. Call setters on the render thread between frames. */
enum { MA_CHORUS_CAPACITY = 15360, MA_REVERB_CAPACITY = 65280 };
typedef struct { bool enabled; float mix, depth, rate_hz; } ma_chorus_controls;
typedef struct { bool enabled; float mix, size, damping; } ma_reverb_controls;
/* Internal writes and wet outputs: non-finite values replaced, values past
 * the ceiling clipped, and the peaks before and after. The ceiling is 1 for
 * ma_effects (after the safety) and MA_RACK_FX_CEILING for the rack's
 * blocks, which sit before master. */
typedef struct { uint64_t sanitizations, clips; float pre_peak, post_peak, ceiling; } ma_fx_meter;
/* The lines are never cleared (RKD7): `written` counts the frames written
 * since the last restart, and anything older reads as zero. */
typedef struct {
    float left[MA_CHORUS_CAPACITY], right[MA_CHORUS_CAPACITY];
    unsigned length, write_index, written;
    float phase;
    ma_chorus_controls controls;
} ma_chorus;
typedef struct {
    float left[MA_REVERB_CAPACITY], right[MA_REVERB_CAPACITY];
    unsigned length, write_index, written;
    float damped_left, damped_right;
    ma_reverb_controls controls;
} ma_reverb;
typedef struct {
    ma_chorus chorus;
    ma_reverb reverb;
    float sample_rate_hz;
    ma_fx_meter meter;
} ma_effects;
void ma_effects_init(ma_effects *fx, float sample_rate_hz);
/* Restarts histories/diagnostics while retaining controls and sample rate. */
void ma_effects_reset(ma_effects *fx);
void ma_effects_set_chorus(ma_effects *fx, ma_chorus_controls controls);
void ma_effects_set_reverb(ma_effects *fx, ma_reverb_controls controls);
[[nodiscard]] ma_frame ma_effects_tick(ma_effects *fx, ma_frame input);

/* Insert rack (docs/ma-rack-plan.md): one fixed serial chain of blocks from
 * a closed set of kinds, between the output DC block and the master fader.
 * ma_rack_spec is the small value a host publishes; ma_rack is the
 * caller-owned DSP state. An empty rack, a disabled block, a block at mix
 * zero and a block at neutral settings all return their input bits. */
/* EQ (RK1b): up to MA_EQ_BANDS parametric bands in series, then an output
 * gain. The first param[MA_EQ_BAND_COUNT] bands are in use; band b's fields
 * sit at param[MA_EQ_BAND(b, field)], and bands past the count hold their
 * initial values. Utility: gain dB, mid/side width (1 = unchanged), balance.
 * RK2 kinds:
 * - chorus (depth, rate) and reverb (size, damping): the MA3-2 kernels; the
 *   slot's mix is the kernel's own mix law, not a crossfade.
 * - delay: time in seconds, or a beat division of the host tempo when sync
 *   is above zero (MA_DELAY_SYNC_* below); feedback through a low cut and a
 *   high cut; ping-pong. The wet signal is the echoes alone.
 * - saturator: tilt, input gain, the tw_drive stage (shape 0 = its triode
 *   curve, 1 = its odd kernel with the harder bound and more third harmonic,
 *   between = a blend of the two), the input gain taken back out, tilt, output gain. A tilt of t dB lowers the far lows by t/2, raises
 *   the far highs by t/2 and leaves the pivot's level alone; the opposite
 *   tilt after the stage undoes it exactly. Drive zero with flat tilts and
 *   0 dB out is neutral.
 * - compressor: peak or RMS detector on both channels, threshold, ratio,
 *   soft knee, attack, release, makeup. Ratio 1 with 0 dB makeup is neutral.
 * One enum, so the counts compare without enum-type warnings. */
enum {
    MA_EQ_BANDS = 8, MA_EQ_BAND_FIELDS = 5,
    MA_EQ_BAND_COUNT = 0, MA_EQ_OUTPUT_DB = 1, MA_EQ_FIRST_BAND = 2,
    MA_EQ_PARAM_COUNT = MA_EQ_FIRST_BAND + MA_EQ_BANDS * MA_EQ_BAND_FIELDS,
    MA_UTILITY_GAIN_DB = 0, MA_UTILITY_WIDTH = 1, MA_UTILITY_PAN = 2, MA_UTILITY_PARAM_COUNT = 3,
    MA_CHORUS_DEPTH = 0, MA_CHORUS_RATE_HZ = 1, MA_CHORUS_PARAM_COUNT = 2,
    MA_REVERB_SIZE = 0, MA_REVERB_DAMPING = 1, MA_REVERB_PARAM_COUNT = 2,
    MA_DELAY_TIME_S = 0, MA_DELAY_SYNC = 1, MA_DELAY_FEEDBACK = 2, MA_DELAY_PINGPONG = 3,
    MA_DELAY_LOWCUT_HZ = 4, MA_DELAY_HIGHCUT_HZ = 5, MA_DELAY_PARAM_COUNT = 6,
    MA_SATURATOR_DRIVE = 0, MA_SATURATOR_SHAPE = 1, MA_SATURATOR_INPUT_DB = 2,
    MA_SATURATOR_TILT_PRE_DB = 3, MA_SATURATOR_TILT_POST_DB = 4, MA_SATURATOR_OUTPUT_DB = 5,
    MA_SATURATOR_PARAM_COUNT = 6,
    MA_COMPRESSOR_DETECTOR = 0, MA_COMPRESSOR_THRESHOLD_DB = 1, MA_COMPRESSOR_RATIO = 2,
    MA_COMPRESSOR_KNEE_DB = 3, MA_COMPRESSOR_ATTACK_MS = 4, MA_COMPRESSOR_RELEASE_MS = 5,
    MA_COMPRESSOR_MAKEUP_DB = 6, MA_COMPRESSOR_PARAM_COUNT = 7,
    MA_RACK_SLOTS = 8, MA_RACK_PARAMS = MA_EQ_PARAM_COUNT,
    /* The rack's chorus and reverb bound their lines at this level: a guard
     * against runaway, far above any level the pool hands the rack. */
    MA_RACK_FX_CEILING = 64,
    /* RKD8: the kinds with large buffers have instance caps. */
    MA_RACK_CHORUSES = 1, MA_RACK_REVERBS = 1, MA_RACK_DELAYS = 2,
    MA_DELAY_CAPACITY = 1 << 19,   /* frames per channel: 2.7 s at 192 kHz */
};
enum { MA_EQ_TYPE, MA_EQ_FREQ_HZ, MA_EQ_GAIN_DB, MA_EQ_Q, MA_EQ_ON };
#define MA_EQ_BAND(b, field) (MA_EQ_FIRST_BAND + (b) * MA_EQ_BAND_FIELDS + (field))
/* Band shapes (TPT state-variable forms). Gain applies to the bell and the
 * shelves; Q is the width of the bell and notch, the slope of the shelves
 * and the resonance of the cuts (.7071 is Butterworth, 12 dB/oct). */
typedef enum : uint8_t {
    MA_EQ_BELL, MA_EQ_LOW_SHELF, MA_EQ_HIGH_SHELF, MA_EQ_LOW_CUT, MA_EQ_HIGH_CUT, MA_EQ_NOTCH,
    MA_EQ_TYPE_COUNT,
} ma_eq_type;
/* Delay sync: 0 is free time in seconds; the others are note values of the
 * host tempo (T = triplet, D = dotted). */
typedef enum : uint8_t {
    MA_DELAY_SYNC_FREE, MA_DELAY_SYNC_32, MA_DELAY_SYNC_16T, MA_DELAY_SYNC_16, MA_DELAY_SYNC_8T,
    MA_DELAY_SYNC_16D, MA_DELAY_SYNC_8, MA_DELAY_SYNC_4T, MA_DELAY_SYNC_8D, MA_DELAY_SYNC_4,
    MA_DELAY_SYNC_2T, MA_DELAY_SYNC_4D, MA_DELAY_SYNC_2, MA_DELAY_SYNC_1,
    MA_DELAY_SYNC_COUNT,
} ma_delay_sync;
/* Quarter notes in a sync value; 0 for free or out of range. */
[[nodiscard]] float ma_delay_sync_beats(unsigned sync);
typedef enum : uint8_t { MA_COMPRESSOR_PEAK, MA_COMPRESSOR_RMS, MA_COMPRESSOR_DETECTOR_COUNT } ma_compressor_detector;
typedef enum : uint8_t {
    MA_RACK_EMPTY = 0,
    MA_RACK_EQ = 1,
    MA_RACK_UTILITY = 2,
    MA_RACK_CHORUS = 3,
    MA_RACK_REVERB = 4,
    MA_RACK_DELAY = 5,
    MA_RACK_SATURATOR = 6,
    MA_RACK_COMPRESSOR = 7,
    MA_RACK_KIND_COUNT,
} ma_rack_kind;
/* STEPPED: integer values (the band count, a band's type); no ramp. */
typedef enum : uint8_t { MA_RACK_LINEAR, MA_RACK_LOG, MA_RACK_TOGGLE, MA_RACK_STEPPED } ma_rack_curve;
typedef struct {
    float minimum, maximum, initial;
    ma_rack_curve curve;
} ma_rack_param_info;

/* RK3b: the voice's continuous controls a route of the rack's modulation bus
 * may move (docs/ma-rack-plan.md, "RK3b"). Every awake voice takes the same
 * offset each frame, after the smoother and the identity deltas, and the
 * value is clamped to the control's domain. Integer controls are not
 * targets. */
typedef enum : uint8_t {
    MA_VT_VCO1_SAW, MA_VT_VCO1_PULSE, MA_VT_VCO1_TRIANGLE, MA_VT_VCO1_SINE, MA_VT_VCO1_PULSE_WIDTH,
    MA_VT_VCO1_TRI_SINE, MA_VT_VCO1_TRI_SAW,
    MA_VT_VCO2_SAW, MA_VT_VCO2_PULSE, MA_VT_VCO2_TRIANGLE, MA_VT_VCO2_SINE, MA_VT_VCO2_PULSE_WIDTH,
    MA_VT_VCO2_TRI_SINE, MA_VT_VCO2_TRI_SAW,
    MA_VT_VCO2_LEVEL, MA_VT_VCO2_FINE_CENTS,
    MA_VT_SYNC, MA_VT_SYNC_SOFTNESS, MA_VT_CROSSMOD, MA_VT_NOISE,
    MA_VT_RASTER_MIX, MA_VT_RASTER_POSITION, MA_VT_RASTER_WARP,
    MA_VT_BCS_AMOUNT, MA_VT_BCS_REGIME,
    MA_VT_MOZAIK_MIX, MA_VT_MOZAIK_SLOPE, MA_VT_MOZAIK_CONTRAST, MA_VT_MOZAIK_DRIFT,
    MA_VT_MIXER_PRESSURE,
    MA_VT_CUTOFF_HZ, MA_VT_RESONANCE, MA_VT_FILTER_DRIVE, MA_VT_ENV_AMOUNT, MA_VT_KEYTRACK,
    MA_VT_FORMANT_MIX, MA_VT_FORMANT_VOWEL, MA_VT_FORMANT_SHIFT, MA_VT_GRAIN_MIX,
    MA_VT_BODY_DRIVE, MA_VT_WIDTH,
    MA_VOICE_TARGET_COUNT,
} ma_voice_target;
static_assert(MA_VOICE_TARGET_COUNT <= 64, "a frame's targets are a uint64_t mask");
/* A target's range in the control's own units, the one a route's depth is a
 * fraction of: linear, or logarithmic for the cutoff. The mozaik contrast is
 * its 0..1 control. False out of range. */
[[nodiscard]] bool ma_voice_target_info(ma_voice_target target, ma_rack_param_info *info);
/* One frame of offsets: `mask` has a bit for each target whose routes sum to
 * something other than zero this frame; `sum` holds that sum, in the
 * target's normalized range. */
typedef struct ma_voice_mod {
    uint64_t mask;
    float sum[MA_VOICE_TARGET_COUNT];
} ma_voice_mod;
[[nodiscard]] unsigned ma_rack_param_count(ma_rack_kind kind);
[[nodiscard]] bool ma_rack_param_info_at(ma_rack_kind kind, unsigned index,
                                         ma_rack_param_info *info);
/* The mix a new block of `kind` starts with: 1, except chorus .30, reverb
 * .25 and delay .30. */
[[nodiscard]] float ma_rack_mix_initial(ma_rack_kind kind);

/* Modulation bus (RK3, docs/ma-rack-plan.md RKD13..RKD20 and RKD36 on): a
 * fixed set of sources, evaluated once per frame at frame start, and up to
 * MA_MOD_ROUTES routes from a source to a rack parameter. Its description
 * is part of ma_rack_spec and its state part of ma_rack, so blocks and
 * routes are applied in the same frame and travel as one value.
 *
 * Sources. lfo1, lfo2: six shapes, a rate in Hz or a note value of the host
 * tempo, in [-depth, depth]. follow: an envelope follower on the rack's
 * input, one frame late, in [0, 1]. noteenv: an ADSR on the bus, started by
 * every note-on or, in legato mode, by the first one after all keys were
 * up, in [0, 1]. knob1..4: host controls (CC116..119). The five macros: the
 * effective values, with the mod wheel and channel pressure folded in as
 * the voice folds them. wheel, pressure: the raw values. The last eleven
 * follow their targets through the 6 ms ramp.
 *
 * The four sources with settings are units. A unit that is not `on` is all
 * zero, reads as 0 and cannot be routed, so an all-zero ma_mod_spec is the
 * bus that does nothing. */
typedef enum : uint8_t {
    MA_MOD_NONE = 0,
    MA_MOD_LFO1, MA_MOD_LFO2, MA_MOD_FOLLOW, MA_MOD_NOTEENV,
    MA_MOD_KNOB1, MA_MOD_KNOB2, MA_MOD_KNOB3, MA_MOD_KNOB4,
    MA_MOD_GRAVITACIJA, MA_MOD_BLOOM, MA_MOD_HEAT, MA_MOD_RUIN, MA_MOD_SWARM,
    MA_MOD_WHEEL, MA_MOD_PRESSURE,
    MA_MOD_SOURCE_COUNT,
} ma_mod_source;
/* Unit u is source u + 1. */
typedef enum : uint8_t {
    MA_MOD_UNIT_LFO1, MA_MOD_UNIT_LFO2, MA_MOD_UNIT_FOLLOW, MA_MOD_UNIT_NOTEENV, MA_MOD_UNIT_COUNT,
} ma_mod_unit;
enum {
    MA_LFO_SHAPE = 0, MA_LFO_SYNC = 1, MA_LFO_RATE_HZ = 2, MA_LFO_DEPTH = 3, MA_LFO_PARAM_COUNT = 4,
    MA_FOLLOW_ATTACK_MS = 0, MA_FOLLOW_RELEASE_MS = 1, MA_FOLLOW_GAIN_DB = 2, MA_FOLLOW_PARAM_COUNT = 3,
    MA_NOTEENV_ATTACK_MS = 0, MA_NOTEENV_DECAY_MS = 1, MA_NOTEENV_SUSTAIN = 2, MA_NOTEENV_RELEASE_MS = 3,
    MA_NOTEENV_LEGATO = 4, MA_NOTEENV_PARAM_COUNT = 5,
    MA_MOD_UNIT_PARAMS = 5, MA_MOD_ROUTES = 16, MA_MOD_KNOBS = 4,
    MA_MOD_AHEAD = 256,            /* frames the bus steps ahead for a pool: MA_POOL_RUN */
    MA_MOD_CONTROLS = MA_MOD_SOURCE_COUNT - MA_MOD_KNOB1,   /* knobs, macros, wheel, pressure */
    MA_MOD_PARAM_MIX = 255,        /* a route's param: the block's mix */
};
/* HOLD is sample-and-hold: one random value a cycle. RANDOM glides from one
 * random value to the next. The square's and the hold's steps and the saw's
 * return take 2 ms (RKD16), as part of the waveform. */
typedef enum : uint8_t {
    MA_LFO_SINE, MA_LFO_TRIANGLE, MA_LFO_SAW, MA_LFO_SQUARE, MA_LFO_HOLD, MA_LFO_RANDOM, MA_LFO_SHAPE_COUNT,
} ma_lfo_shape;
/* An LFO's sync: 0 is free, 1..13 are the delay's note values (one cycle
 * per note value), then two, four and eight whole notes. */
enum {
    MA_LFO_SYNC_FREE = 0, MA_LFO_SYNC_2 = MA_DELAY_SYNC_COUNT, MA_LFO_SYNC_4, MA_LFO_SYNC_8, MA_LFO_SYNC_COUNT,
};
/* Quarter notes in one cycle; 0 for free or out of range. */
[[nodiscard]] float ma_lfo_sync_beats(unsigned sync);
/* A route's target is a rack slot's id (so it survives a reorder), or one
 * of these for a source's own setting (RKD17): an LFO's rate and depth, the
 * noteenv's attack, decay and release. An LFO cannot drive either LFO, and
 * the noteenv cannot drive itself, so the sources have one order. */
enum : uint32_t {
    MA_MOD_ID_LFO1 = 0xffffffe1u, MA_MOD_ID_LFO2 = 0xffffffe2u,
    MA_MOD_ID_FOLLOW = 0xffffffe3u, MA_MOD_ID_NOTEENV = 0xffffffe4u,
    /* RK3b: the pool's voices; the route's param is an ma_voice_target. */
    MA_MOD_ID_VOICE = 0xffffffe0u,
};
typedef struct {
    uint32_t target;               /* a slot's id or MA_MOD_ID_* */
    uint8_t source;                /* ma_mod_source; MA_MOD_NONE: empty, all zero */
    uint8_t param;                 /* the target's parameter, or MA_MOD_PARAM_MIX */
    float depth;                   /* [-1, 1] of the target's range (RKD15) */
} ma_mod_route;
typedef struct { bool on; float param[MA_MOD_UNIT_PARAMS]; } ma_mod_unit_spec;
typedef struct {
    ma_mod_unit_spec unit[MA_MOD_UNIT_COUNT];
    ma_mod_route route[MA_MOD_ROUTES];
} ma_mod_spec;
[[nodiscard]] unsigned ma_mod_unit_param_count(ma_mod_unit unit);
[[nodiscard]] bool ma_mod_unit_param_info_at(ma_mod_unit unit, unsigned index, ma_rack_param_info *info);
/* The unit switched on at its initial settings. */
void ma_mod_unit_init(ma_mod_unit_spec *spec, ma_mod_unit unit);
/* False for the sources in [0, 1], true for the LFOs. */
[[nodiscard]] bool ma_mod_source_bipolar(ma_mod_source source);
/* A target's value under modulation (RKD15): `offset` is the sum of its
 * routes' depth times source, in the target's normalized range. Linear
 * values move by offset times the range, logarithmic ones by that many
 * times the range in octaves; the result is clamped to the range. */
[[nodiscard]] float ma_mod_apply(const ma_rack_param_info *info, float value, float offset);
/* One LFO shape at phase t in [0, 1) of cycle `cycle`. `edge` is the part
 * of a cycle that 2 ms take at the LFO's rate; `seed` and `lfo` (0 or 1)
 * select the random sequence. In [-1, 1]. The bus runs this. */
[[nodiscard]] float ma_lfo_wave(ma_lfo_shape shape, float t, float edge, uint64_t seed, unsigned lfo,
                                uint32_t cycle);

typedef struct {
    uint32_t id;                   /* nonzero and unique while occupied */
    ma_rack_kind kind;             /* MA_RACK_EMPTY: the slot is skipped */
    bool enabled;
    float mix;                     /* [0,1]; 1 is the block's full effect */
    float param[MA_RACK_PARAMS];   /* per-kind layout above; rest unused, 0 */
} ma_rack_slot_spec;
typedef struct {
    ma_rack_slot_spec slot[MA_RACK_SLOTS];
    ma_mod_spec mod;               /* all zero: no modulation (RK2's rack) */
} ma_rack_spec;
/* An occupied, enabled slot of `kind` at its initial parameters and mix. */
void ma_rack_slot_init(ma_rack_slot_spec *slot, ma_rack_kind kind, uint32_t id);
/* Ids unique and nonzero, kinds known and within their instance caps, every
 * value finite and in range, stepped and toggle values whole, unused
 * parameters zero, EQ bands past the count at their initial values. Empty
 * slots must be all zero. The bus: a unit that is off and a route that is
 * empty are all zero, a unit's values are in range, and every route fits
 * (ma_mod_route_fits). */
[[nodiscard]] bool ma_rack_spec_valid(const ma_rack_spec *spec);
/* No block, no unit and no route. */
[[nodiscard]] bool ma_rack_spec_empty(const ma_rack_spec *spec);
/* True when the bus is in use: a unit is on or a route is set. */
[[nodiscard]] bool ma_rack_spec_modulated(const ma_rack_spec *spec);
/* A route fits its spec when its source is known and, for a unit, on; its
 * depth is finite in [-1, 1]; and its target is a continuous parameter
 * (linear or logarithmic, for an EQ within the band count) or the mix of a
 * block in the spec, or a setting RKD17 opens on a unit that is on. */
[[nodiscard]] bool ma_mod_route_fits(const ma_rack_spec *spec, const ma_mod_route *route);
/* The range of a route's target in `spec`: a block's parameter or mix, or a
 * unit's setting. False when the route does not fit. */
[[nodiscard]] bool ma_mod_target_info(const ma_rack_spec *spec, const ma_mod_route *route,
                                      ma_rack_param_info *info);
/* Empty the routes that do not fit any more (their block was removed, an EQ
 * lost the band). Returns how many. A host calls it after it removes a
 * block or a band, so the spec stays valid (RKD15). */
unsigned ma_rack_spec_prune_routes(ma_rack_spec *spec);
/* A session's chorus or reverb as a rack block (RK2: CC107/108, the hosts'
 * chorus and reverb switches). If the spec has a block of that kind, it is
 * enabled and takes the values. If it has none and mix is above zero, one is
 * added after the last block, the chorus before a reverb added this way,
 * under the reserved id below. Values clamp to the parameter ranges. False,
 * and nothing changed, when all eight slots are taken. */
enum : uint32_t { MA_RACK_ID_CHORUS = 0xfffffff1u, MA_RACK_ID_REVERB = 0xfffffff2u };
bool ma_rack_spec_set_chorus(ma_rack_spec *spec, float mix, float depth, float rate_hz);
bool ma_rack_spec_set_reverb(ma_rack_spec *spec, float mix, float size, float damping);
/* Both from control values; a stage that is not enabled is left alone. */
bool ma_rack_spec_set_effects(ma_rack_spec *spec, ma_chorus_controls chorus, ma_reverb_controls reverb);

/* A live route as its target reads it: the source, the place that holds
 * its depth, and the target's range (`span` is max - min, or log2(max / min)
 * when `log`). */
typedef struct {
    uint8_t source, param, place;
    uint8_t unit;                  /* for a route into a unit's own setting */
    bool log;
    float span, minimum, maximum;
} ma_rack_mod;
typedef struct {
    float s1[2], s2[2];            /* TPT integrator states, L/R */
    float a1, a2, a3, m0, m1, m2;
    float weight;                  /* 0..1 crossfade: on/off and type change */
    uint8_t type;                  /* the shape the coefficients hold */
    bool active;
} ma_rack_svf;
/* The small state of the RK2 kinds lives in the block; `primed` is false
 * until the block's first tick after a bypass or a restart, which sets the
 * coefficients and starts from silence. A value beside a coefficient is the
 * setting that coefficient was computed for. */
typedef struct {
    uint32_t write_index, written; /* RKD7: frames written since the restart */
    float target, lag;             /* the time asked for in frames; what is still to go */
    float frames;                  /* the read distance: target + lag */
    float low[2], high[2];         /* feedback low-cut and high-cut states */
    float low_hz, low_g, high_hz, high_g, slew;
    uint8_t unit;                  /* which of the rack's lines */
    bool primed;
} ma_rack_delay;
typedef struct { float db, low, high, g; } ma_rack_tilt;   /* gains below and above, pole gain */
typedef struct {
    tw_drive triode[2], odd[2];
    float pre[2], post[2];         /* tilt pole states */
    float pivot;                   /* tan(pi pivot / fs) */
    float drive, input_db, input_gain, input_inverse;
    ma_rack_tilt tilt_pre, tilt_post;
    float output_db, output_gain;
    bool primed;
} ma_rack_saturator;
typedef struct {
    float mean_square, reduction_db;
    float attack_ms, attack_c, release_ms, release_c, rms_c;
    bool primed;
} ma_rack_compressor;
typedef struct {
    uint32_t id;
    ma_rack_kind kind;
    bool live;
    bool moving;                   /* some parameter ramp may still run */
    uint8_t span;                  /* EQ bands to visit: in use or fading */
    float fade, fade_target;       /* structural crossfade, RKD6 */
    float gate;                    /* buffered kinds: input into the line, 0..1 after a bypass */
    ma_smoother mix;               /* target is mix, or 0 while disabled */
    /* The live routes into this block, sorted by parameter (RK3). `held` is
     * the slot's enabled as 0..1, ramped: it scales a route into the mix. */
    uint8_t mod_count;
    bool enabled, mix_routed;
    float held;
    ma_rack_mod mod[MA_MOD_ROUTES];
    ma_smoother param[MA_RACK_PARAMS];
    ma_rack_svf svf[MA_EQ_BANDS];
    ma_rack_delay delay;
    ma_rack_saturator saturator;
    ma_rack_compressor compressor;
} ma_rack_block;
typedef struct { float left[MA_DELAY_CAPACITY], right[MA_DELAY_CAPACITY]; } ma_rack_delay_line;
/* The bus's state. A route in play keeps one of the MA_MOD_ROUTES places
 * with its depth's ramp; a route that leaves fades to zero first, and one
 * that comes in starts from zero, so neither steps its target. */
typedef struct { uint64_t phase; uint32_t cycle; float rate_hz; uint64_t step; float edge; } ma_mod_lfo;
/* One frame of the bus as the rack's blocks read it, kept while the bus runs
 * ahead for a pool (RK3b): the sources, each place's depth, whether a route
 * into the rack is at work, and the follower's settings of that frame. */
typedef struct {
    float value[MA_MOD_SOURCE_COUNT];
    float depth[MA_MOD_ROUTES];
    float follow_gain_db, follow_attack_ms, follow_release_ms;
    bool active;
} ma_mod_frame;
typedef struct {
    ma_mod_route route;            /* source MA_MOD_NONE: the place is free */
    ma_smoother depth;
    bool leaving;
} ma_mod_place;
typedef struct {
    ma_mod_spec spec;              /* as applied: what the places move towards */
    ma_mod_place place[MA_MOD_ROUTES];
    ma_smoother unit[MA_MOD_UNIT_COUNT][MA_MOD_UNIT_PARAMS];
    ma_smoother control[MA_MOD_CONTROLS];   /* knobs, effective macros, wheel, pressure */
    float macro[MA_MACRO_COUNT], wheel, pressure;   /* as last handed in */
    ma_mod_lfo lfo[2];
    float follow, follow_attack_ms, follow_attack_c, follow_release_ms, follow_release_c;
    float follow_gain_db, follow_gain;
    ma_envelope env;
    float env_time_ms, env_c;      /* the coefficient and the time it was computed for */
    unsigned keys;                 /* held or sustained, as the pool reports */
    float value[MA_MOD_SOURCE_COUNT];   /* this frame's sources; [MA_MOD_NONE] is 0 */
    float depth[MA_MOD_ROUTES];         /* this frame's depth of each place */
    /* Routes into the units' own settings, noteenv's before the LFOs'. */
    ma_rack_mod self[MA_MOD_ROUTES];
    uint8_t self_count;
    /* Routes into the pool's voices (RK3b), sorted by target. A pool asks
     * for their offsets a run ahead (ma_rack_voice_ahead); the frames the
     * bus stepped for it wait here for the rack's ticks, with the follower's
     * settings of each frame. */
    ma_rack_mod voice[MA_MOD_ROUTES];
    uint8_t voice_count;
    bool voice_follow;             /* a voice route hears the follower: runs of one frame */
    uint16_t ahead_count, ahead_at;
    ma_mod_frame ahead[MA_MOD_AHEAD];
    uint64_t seed;                 /* the pool's session seed, for the random shapes */
    uint32_t used;                 /* bit per source some place reads */
    bool busy;                     /* a unit is on or a place is taken: the bus ticks */
    bool active;                   /* a place into the rack has a depth: blocks read the bus */
    bool voice_active;             /* a place into the voices has a depth (RK3b) */
    bool moving;                   /* a ramp of the bus is running */
    bool waiting;                  /* a route waits for a free place */
    bool stale;                    /* the places changed: resolve before the next frame */
} ma_modbus;
typedef struct {
    ma_rack_block block[MA_RACK_SLOTS];  /* chain order; live ones first */
    ma_rack_block staging[MA_RACK_SLOTS]; /* adoption scratch (one rack per thread) */
    ma_rack_spec pending;          /* adopted once fade-outs reach zero */
    bool has_pending;
    float sample_rate_hz;
    float fade_step;
    float tempo_bpm;               /* for synced delays; ma_rack_set_tempo */
    uint16_t smooth_frames;
    uint64_t applies, structural_changes, adoptions, sanitizations;
    uint64_t lane_runs;            /* EQ runs taken by the AVX2 wavefront */
    ma_fx_meter fx;                /* the chorus and reverb kernels' meter */
    ma_modbus mod;                 /* the modulation bus (RK3) */
    /* RKD8: the large lines, one set per rack whatever the chain holds.
     * ma_rack_init does not touch them (RKD7), so memory a chain never uses
     * is never written. Everything above this line is the small state. */
    ma_chorus chorus;
    ma_reverb reverb;
    ma_rack_delay_line delay[MA_RACK_DELAYS];
} ma_rack;
void ma_rack_init(ma_rack *rack, float sample_rate_hz);
/* Clears every block's history; keeps the chain and its targets. */
void ma_rack_reset(ma_rack *rack);
/* Between frames on the render thread. An invalid spec changes nothing and
 * returns false. Same id and kind keep their state (RKD6). */
bool ma_rack_apply(ma_rack *rack, const ma_rack_spec *spec);
/* The host's tempo in quarter notes per minute, for synced delays and
 * LFOs: clamped to [20, 400], 120 after init and for a non-finite value.
 * Between frames. */
void ma_rack_set_tempo(ma_rack *rack, float bpm);
/* The bus's inputs (RK3), between frames. A pool hands its own to the rack
 * attached to it (macros, wheel, pressure, keys, seed); a host sets the
 * knobs and tells the transport's start.
 * - knob 0..3 in [0, 1] (CC116..119).
 * - performance: the five macros as set, the mod wheel and the channel
 *   pressure in [0, 1]; the bus folds wheel and pressure into the macros as
 *   the voice does.
 * - keys: how many notes are held or sustained now, and whether a note-on
 *   just came. The noteenv starts on a note-on (legato: only when no key
 *   was down before) and releases when the count reaches zero.
 * - transport start: the synced LFOs start their cycle (RKD19).
 * - seed: the random shapes' sequence; MA_POOL_DEFAULT_SEED after init. */
void ma_rack_set_knob(ma_rack *rack, unsigned knob, float value);
void ma_rack_set_performance(ma_rack *rack, const float macro[MA_MACRO_COUNT], float wheel, float pressure);
void ma_rack_set_keys(ma_rack *rack, unsigned keys, bool struck);
void ma_rack_transport_start(ma_rack *rack);
void ma_rack_set_seed(ma_rack *rack, uint64_t seed);
/* RK3b, for the pool the rack is attached to: step the bus up to `want`
 * frames (at most MA_MOD_AHEAD) ahead of the rack's ticks and write each
 * frame's voice offsets to rows[]. Returns how many frames it stepped: 0
 * when no route into the voices is in play (nothing changes), 1 when one
 * of them hears the follower, which follows the rack's input frame by
 * frame. The rack's next ticks use those frames; a frame the pool does not
 * pass through the rack is given back with ma_rack_skip. */
[[nodiscard]] unsigned ma_rack_voice_ahead(ma_rack *rack, unsigned want, ma_voice_mod *rows);
void ma_rack_skip(ma_rack *rack);
[[nodiscard]] ma_frame ma_rack_tick(ma_rack *rack, ma_frame input);
/* True while a fade, a parameter ramp or a route's depth is still moving. */
[[nodiscard]] bool ma_rack_moving(const ma_rack *rack);
/* Finish every fade, ramp and pending adoption at once: for a host that
 * starts rendering, not for edits while sound is playing. */
void ma_rack_settle(ma_rack *rack);
/* n frames in place, the same bits as n calls of ma_rack_tick. Frames with
 * skip[i] set (skip may be null) pass untouched and do not tick the rack.
 * With `lanes` (the caller checked AVX2 at run time, as the pool does), a
 * settled EQ block runs as an AVX2 wavefront: lane k is band k on sample
 * t - k. */
void ma_rack_process(ma_rack *rack, ma_frame *frames, const bool *skip, size_t n, bool lanes);

typedef struct {
    ma_synth voice;
    uint64_t allocation_id;
    float detune_cents;
    float last_contribution;
    float transition_from;
    uint32_t transition_remaining;
    uint8_t group;
    bool awake;
} ma_pool_slot;

typedef struct {
    uint64_t allocation_id;
    uint8_t channel;
    uint8_t note;
    ma_card_phase phase;
} ma_pool_group;

typedef struct {
    uint64_t steals_released, steals_sustained, steals_held;
    uint64_t sleeps, wakes;
    unsigned active_slots, peak_slots;
} ma_pool_diagnostics;

/* Lane-major oscillator, decimator and ladder state of eight pool slots for
 * the vector render path. ma_voice_pool_render gathers awake slots here and
 * scatters them back, in the scalar representation, when it returns or when
 * a slot falls asleep; outside a render call the slots' ma_synth state is
 * authoritative. Ring index j holds the slot's ring entry (own position + j);
 * the shared positions restart at zero on every gather. No over-alignment:
 * pools may come from malloc, so the vector path uses unaligned loads. */
enum { MA_LANES = 8 };
typedef struct {
    uint64_t phase_q48[2][MA_LANES];
    uint64_t sync_run_q48[MA_LANES];             /* VCO2 only */
    float sync_carry[3][MA_LANES];
    float triangle[2][MA_LANES];
    float sync_residual[2][MA_LANES];
    float guard_gain[2][MA_LANES];
    float guard_target[2][MA_LANES];
    float guard_step[2][MA_LANES];
    int32_t guard_frames[2][MA_LANES];
    int32_t triangle_initialized[2][MA_LANES];   /* 0 or -1 */
    float rise[2][MA_LANES];
    float shaper_dc[2][MA_LANES];
    float history[2][31][MA_LANES];
    float output_history[7][MA_LANES];
    float ladder_state[4][MA_LANES];
    float y4_guess[MA_LANES];
    float pressure_input[MA_LANES];
    float pressure_output[MA_LANES];
    uint32_t reset_count[MA_LANES];
    uint8_t history_pos[2], output_pos;          /* shared by all lanes */
    uint8_t own_history_pos[2][MA_LANES], own_output_pos[MA_LANES];
    /* Glas (ma-constants.md 10C): formant SVF state and coefficients, and
     * the formant grains, lane-major. Grain index = formant * 4 + slot. */
    float glas_s1[MA_FORMANTS][MA_LANES], glas_s2[MA_FORMANTS][MA_LANES];
    float glas_g[MA_FORMANTS][MA_LANES], glas_k[MA_FORMANTS][MA_LANES];
    float grain_phase[MA_FORMANTS * MA_GRAINS_PER_FORMANT][MA_LANES];
    float grain_step[MA_FORMANTS * MA_GRAINS_PER_FORMANT][MA_LANES];
    float grain_envelope[MA_FORMANTS * MA_GRAINS_PER_FORMANT][MA_LANES];
    float grain_decay[MA_FORMANTS * MA_GRAINS_PER_FORMANT][MA_LANES];
    float grain_attack_pos[MA_FORMANTS * MA_GRAINS_PER_FORMANT][MA_LANES];
    float grain_attack_step[MA_FORMANTS * MA_GRAINS_PER_FORMANT][MA_LANES];
    float grain_gain[MA_FORMANTS * MA_GRAINS_PER_FORMANT][MA_LANES];
    int32_t grain_active[MA_FORMANTS * MA_GRAINS_PER_FORMANT][MA_LANES];   /* 0 or -1 */
    uint32_t glas_epoch[MA_LANES];
    uint8_t active;                              /* gathered, still awake */
} ma_voice_lanes;

/* One run of the vector render (live-path step 7): the voice banks compute
 * up to MA_POOL_RUN frames ahead of the per-frame mix, bank by bank, so the
 * banks can run on several threads. */
enum { MA_POOL_RUN = 256, MA_POOL_BANKS = MA_POOL_CAPACITY / MA_LANES };
static_assert((int)MA_POOL_RUN == (int)MA_MOD_AHEAD, "the bus steps one run ahead");

typedef struct {
    ma_pool_slot slot[MA_POOL_CAPACITY];
    ma_pool_group group[MA_POOL_CAPACITY];
    ma_card_pan pan[MA_POOL_CAPACITY];
    /* Control template only: never runs oscillator/filter DSP. */
    ma_synth control;
    ma_output_state output;
    ma_voice_pool_config config;
    ma_pool_diagnostics diagnostics;
    ma_rack *rack;                 /* caller-owned, attached after init; NULL = none */
    /* For the rack's modulation bus: the mod wheel and channel pressure as
     * last set on any channel, and the notes held or sustained. */
    float bus_wheel, bus_pressure;
    unsigned keys;
    float bend[16], pressure[16], mod_wheel[16];
    bool sustain[16];
    uint64_t next_allocation;
    uint32_t transition_frames;
    float group_gain, pan_width, pan_dispersion;
    uint8_t cursor;
    bool lanes_enabled;            /* resolved from config.engine at init */
    ma_voice_lanes lanes[MA_POOL_CAPACITY / MA_LANES];
    /* Run state: each bank's voice outputs for the run (bank-major, so two
     * threads never share a cache line), the run frame at which a slot falls
     * asleep (-1 none), and which part computes each bank. */
    float run_out[MA_POOL_BANKS][MA_POOL_RUN][MA_LANES];
    int16_t run_sleep[MA_POOL_CAPACITY];
    uint8_t run_part[MA_POOL_BANKS];
    uint16_t run_frames;
    /* RK3b: the voice offsets of the run under render, one row a frame.
     * Kept last, so its 45 KB leave every field above at its pre-RK3b
     * offset. */
    unsigned mod_frames;           /* rows in use; 0 = no route into the voices */
    ma_voice_mod mod_run[MA_POOL_RUN];
} ma_voice_pool;
static_assert(sizeof(ma_voice_pool) < 1024u * 1024u);

/* NULL config/patch selects defaults. Invalid config leaves *pool untouched. */
[[nodiscard]] bool ma_voice_pool_init(ma_voice_pool *pool, float sample_rate_hz,
    const ma_voice_pool_config *config, const ma_patch *patch);
/* Retains current controls/configuration; clears notes, expression, tails,
 * counters and restarts deterministic session character/phase sequencing. */
void ma_voice_pool_reset(ma_voice_pool *pool);
[[nodiscard]] uint64_t ma_voice_pool_note_on(ma_voice_pool *pool,
    uint8_t channel, uint8_t note, uint8_t velocity);
[[nodiscard]] uint64_t ma_voice_pool_note_off(ma_voice_pool *pool,
    uint8_t channel, uint8_t note, uint8_t release_velocity);
void ma_voice_pool_set_sustain(ma_voice_pool *pool, uint8_t channel, bool down);
void ma_voice_pool_panic(ma_voice_pool *pool);
void ma_voice_pool_set_pitch_bend(ma_voice_pool *pool, uint8_t channel, float value);
void ma_voice_pool_set_channel_pressure(ma_voice_pool *pool, uint8_t channel, float value);
void ma_voice_pool_set_mod_wheel(ma_voice_pool *pool, uint8_t channel, float value);
void ma_voice_pool_set_poly_pressure(ma_voice_pool *pool, uint8_t channel,
    uint8_t note, float value);
/* Patch edits preserve ownership, envelopes, character and output histories. */
void ma_voice_pool_set_patch(ma_voice_pool *pool, const ma_patch *patch);
void ma_voice_pool_set_macro(ma_voice_pool *pool, ma_macro_id macro, float value);
void ma_voice_pool_set_character(ma_voice_pool *pool, float amount);
/* Glide follows each physical slot's last pitch; pitch freezes during sleep.
 * First allocation starts at its target. Reset forgets pitch history. */
void ma_voice_pool_set_glide(ma_voice_pool *pool, bool enabled, float seconds);
void ma_voice_pool_set_lfo(ma_voice_pool *pool, float depth, float rate_hz);
void ma_voice_pool_set_output(ma_voice_pool *pool, float drive, float width,
    float crossfeed, float master);
/* Insert the rack between the output DC block and the master fader. Init
 * detaches it; reset keeps it. NULL detaches. The pool never touches the
 * rack's blocks; it hands the rack's modulation bus its seed here, and its
 * macros, mod wheel, channel pressure and held keys before each render
 * (RK3). Since RK2 the output chain is body, DC block, rack, master,
 * safety: chorus and reverb are rack blocks. */
void ma_voice_pool_attach_rack(ma_voice_pool *pool, ma_rack *rack);
[[nodiscard]] ma_frame ma_voice_pool_tick(ma_voice_pool *pool);
/* Events are dispatched by the caller at block boundaries. */
void ma_voice_pool_render(ma_voice_pool *pool, ma_frame *frames, size_t count);

/* A host's way to run parts of a render on its own threads. run must call
 * job(arg, k) once for every k in [0, parts), on any thread and in any order,
 * and return when all have finished. The core starts no thread itself. */
typedef struct {
    void (*run)(void *context, void (*job)(void *arg, unsigned part), void *arg, unsigned parts);
    void *context;
    unsigned parts;                /* how many parts the host can run at once, >= 1 */
} ma_pool_executor;
/* ma_voice_pool_render with the vector engine's voice banks spread over the
 * executor's parts (live-path step 7); the same bits as ma_voice_pool_render
 * for any executor, or none. The scalar engine ignores the executor. */
void ma_voice_pool_render_parallel(ma_voice_pool *pool, ma_frame *frames, size_t count,
                                   const ma_pool_executor *executor);

#endif
