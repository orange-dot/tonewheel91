#define _POSIX_C_SOURCE 200809L
#include "ma_patch_file.h"

#include <errno.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "host_parse.h"

typedef enum { FIELD_FLOAT, FIELD_INT } field_kind;

typedef struct {
    const char *key;
    size_t offset;
    field_kind kind;
    double low;
    double high;
    double fine_step;
    double coarse_step;
} patch_field;

#define F(key, member, low, high, fine, coarse) \
    { key, offsetof(ma_patch, member), FIELD_FLOAT, low, high, fine, coarse }
#define I(key, member, low, high, fine, coarse) \
    { key, offsetof(ma_patch, member), FIELD_INT, low, high, fine, coarse }

static const patch_field FIELDS[] = {
    F("vco1.saw", vco1.saw_level, 0, 1, .01, .10),
    F("vco1.pulse", vco1.pulse_level, 0, 1, .01, .10),
    F("vco1.triangle", vco1.triangle_level, 0, 1, .01, .10),
    F("vco1.sine", vco1.sine_level, 0, 1, .01, .10),
    F("vco1.pulse_width", vco1.pulse_width, .05, .95, .01, .10),
    F("vco2.saw", vco2.saw_level, 0, 1, .01, .10),
    F("vco2.pulse", vco2.pulse_level, 0, 1, .01, .10),
    F("vco2.triangle", vco2.triangle_level, 0, 1, .01, .10),
    F("vco2.sine", vco2.sine_level, 0, 1, .01, .10),
    F("vco2.pulse_width", vco2.pulse_width, .05, .95, .01, .10),
    F("vco2.level", vco2_level, 0, 1, .01, .10),
    I("vco2.interval", vco2_interval, -24, 24, 1, 12),
    F("vco2.fine_cents", vco2_fine_cents, -50, 50, 1, 5),
    F("source.sync", sync_amount, 0, 1, .01, .10),
    F("source.sync_softness", sync_softness, 0, 1, .01, .10),
    F("source.crossmod", crossmod_amount, 0, 1, .01, .10),
    F("source.noise", noise_level, 0, 1, .01, .10),
    F("raster.mix", raster_mix, 0, 1, .01, .10),
    F("raster.position", raster_position, 0, 1, .01, .10),
    F("raster.warp", raster_warp, 0, 1, .01, .10),
    F("bcs.amount", bcs_amount, 0, 1, .01, .10),
    F("bcs.regime", bcs_regime, 0, 1, .01, .10),
    F("mozaik.mix", mozaik_mix, 0, 1, .01, .10),
    F("mozaik.slope", mozaik_slope, 0, 1, .01, .10),
    F("mozaik.contrast", mozaik_contrast, 0, 1, .01, .10),
    F("mozaik.phason", mozaik_phason, 0, 1, .01, .10),
    F("mozaik.drift", mozaik_drift, 0, 1, .01, .10),
    F("filter.mixer_pressure", mixer_pressure, 0, 1, .01, .10),
    F("filter.cutoff_hz", filter_cutoff_hz, 20, 20000, 10, 100),
    F("filter.resonance", filter_resonance, 0, 1, .01, .10),
    F("filter.drive", filter_drive, 0, 1, .01, .10),
    F("filter.env_amount", filter_env_amount, 0, 1, .01, .10),
    F("filter.keytrack", filter_keytrack, 0, 1, .01, .10),
    F("amp.attack_ms", amp_adsr.attack_ms, 1, 20000, 10, 100),
    F("amp.decay_ms", amp_adsr.decay_ms, 1, 20000, 10, 100),
    F("amp.sustain", amp_adsr.sustain, 0, 1, .01, .10),
    F("amp.release_ms", amp_adsr.release_ms, 1, 20000, 10, 100),
    F("filter_env.attack_ms", filter_adsr.attack_ms, 1, 20000, 10, 100),
    F("filter_env.decay_ms", filter_adsr.decay_ms, 1, 20000, 10, 100),
    F("filter_env.sustain", filter_adsr.sustain, 0, 1, .01, .10),
    F("filter_env.release_ms", filter_adsr.release_ms, 1, 20000, 10, 100),
    F("macro.gravitacija", macro[MA_MACRO_GRAVITACIJA], 0, 1, .01, .10),
    F("macro.bloom", macro[MA_MACRO_BLOOM], 0, 1, .01, .10),
    F("macro.heat", macro[MA_MACRO_HEAT], 0, 1, .01, .10),
    F("macro.ruin", macro[MA_MACRO_RUIN], 0, 1, .01, .10),
    F("macro.swarm", macro[MA_MACRO_SWARM], 0, 1, .01, .10),
    F("output.body_drive", body_drive, 0, 1, .01, .10),
    F("output.width", width, 0, 1, .01, .10),
    F("output.crossfeed", crossfeed, 0, 1, .01, .10),
    F("output.master", master_level, 0, 1, .01, .10),
    /* Version 4: Glas, appended so earlier indices do not move. */
    F("glas.formant_mix", formant_mix, 0, 1, .01, .10),
    F("glas.formant_vowel", formant_vowel, 0, 1, .01, .10),
    F("glas.formant_shift", formant_shift, -1, 1, .01, .10),
    F("glas.formant_orbita", formant_orbita, 0, 1, .01, .10),
    F("glas.grain_mix", grain_mix, 0, 1, .01, .10),
    F("vco.analog", vco_analog, 0, 1, .01, .10),
    F("vco.dead_time", vco_dead_time, 0, 1, .01, .10),
    /* Version 7: the triangle core's shapers (docs/ma-vco-plan.md, V3). */
    F("vco1.tri_sine", vco1.tri_sine_level, 0, 1, .01, .10),
    F("vco1.tri_saw", vco1.tri_saw_level, 0, 1, .01, .10),
    F("vco2.tri_sine", vco2.tri_sine_level, 0, 1, .01, .10),
    F("vco2.tri_saw", vco2.tri_saw_level, 0, 1, .01, .10),
    /* Version 8: the two cores' shared supply (docs/ma-vco-plan.md, V4). */
    F("vco.supply", vco_supply, 0, 1, .01, .10),
};

static_assert(sizeof FIELDS / sizeof *FIELDS < 64,
              "patch required-field mask must fit uint64_t");
static constexpr unsigned RASTER_FIRST_FIELD = 17;
static constexpr unsigned RASTER_FIELD_COUNT = 3;
static constexpr unsigned BCS_FIRST_FIELD = 20;
static constexpr unsigned BCS_FIELD_COUNT = 2;
static constexpr unsigned GLAS_FIRST_FIELD = 50;
static constexpr unsigned GLAS_FIELD_COUNT = 5;
/* Version 6: the circuit-derived oscillator pitch (docs/ma-vco-plan.md). */
static constexpr unsigned VCO_FIRST_FIELD = 55;
static constexpr unsigned VCO_FIELD_COUNT = 2;
static_assert(GLAS_FIRST_FIELD + GLAS_FIELD_COUNT == VCO_FIRST_FIELD,
              "the oscillator-pitch block follows the Glas block");
static constexpr unsigned SHAPER_FIRST_FIELD = 57;
static constexpr unsigned SHAPER_FIELD_COUNT = 4;
static_assert(VCO_FIRST_FIELD + VCO_FIELD_COUNT == SHAPER_FIRST_FIELD,
              "the shaper block follows the oscillator-pitch block");
static constexpr unsigned SUPPLY_FIELD = 61;
static_assert(SHAPER_FIRST_FIELD + SHAPER_FIELD_COUNT == SUPPLY_FIELD,
              "the supply follows the shaper block");
static_assert(SUPPLY_FIELD + 1 == sizeof FIELDS / sizeof *FIELDS, "the supply closes the catalog");

#undef F
#undef I

static void set_error(ma_patch_error *error, unsigned line,
                      const char *message) {
    if (!error) return;
    error->line = line;
    snprintf(error->message, sizeof error->message, "%s", message);
}

static bool valid_name(const char *name) {
    size_t length = name ? strnlen(name, MA_PATCH_NAME_MAX + 1) : 0;
    if (!length || length > MA_PATCH_NAME_MAX) return false;
    for (size_t i = 0; i < length; i++) {
        unsigned char c = (unsigned char)name[i];
        if (c < 0x20 || c > 0x7e || c == '=') return false;
    }
    return true;
}

/* --- version 5: rack.<n>.* ------------------------------------------- */

static const char *const RACK_KIND_NAMES[MA_RACK_KIND_COUNT] = {
    [MA_RACK_EMPTY] = "empty", [MA_RACK_EQ] = "eq", [MA_RACK_UTILITY] = "utility",
    [MA_RACK_CHORUS] = "chorus", [MA_RACK_REVERB] = "reverb", [MA_RACK_DELAY] = "delay",
    [MA_RACK_SATURATOR] = "saturator", [MA_RACK_COMPRESSOR] = "compressor",
};
static const char *const EQ_TYPE_NAMES[MA_EQ_TYPE_COUNT] = {
    [MA_EQ_BELL] = "bell", [MA_EQ_LOW_SHELF] = "low_shelf", [MA_EQ_HIGH_SHELF] = "high_shelf",
    [MA_EQ_LOW_CUT] = "low_cut", [MA_EQ_HIGH_CUT] = "high_cut", [MA_EQ_NOTCH] = "notch",
};
static const char *const EQ_FIELD_NAMES[MA_EQ_BAND_FIELDS] = {
    [MA_EQ_TYPE] = "type", [MA_EQ_FREQ_HZ] = "freq_hz", [MA_EQ_GAIN_DB] = "gain_db",
    [MA_EQ_Q] = "q", [MA_EQ_ON] = "on",
};
static const char *const UTILITY_PARAM_NAMES[MA_UTILITY_PARAM_COUNT] = {
    [MA_UTILITY_GAIN_DB] = "gain_db", [MA_UTILITY_WIDTH] = "width", [MA_UTILITY_PAN] = "pan",
};
static const char *const CHORUS_PARAM_NAMES[MA_CHORUS_PARAM_COUNT] = {
    [MA_CHORUS_DEPTH] = "depth", [MA_CHORUS_RATE_HZ] = "rate_hz",
};
static const char *const REVERB_PARAM_NAMES[MA_REVERB_PARAM_COUNT] = {
    [MA_REVERB_SIZE] = "size", [MA_REVERB_DAMPING] = "damping",
};
static const char *const DELAY_PARAM_NAMES[MA_DELAY_PARAM_COUNT] = {
    [MA_DELAY_TIME_S] = "time_s", [MA_DELAY_SYNC] = "sync", [MA_DELAY_FEEDBACK] = "feedback",
    [MA_DELAY_PINGPONG] = "pingpong", [MA_DELAY_LOWCUT_HZ] = "lowcut_hz", [MA_DELAY_HIGHCUT_HZ] = "highcut_hz",
};
static const char *const SATURATOR_PARAM_NAMES[MA_SATURATOR_PARAM_COUNT] = {
    [MA_SATURATOR_DRIVE] = "drive", [MA_SATURATOR_SHAPE] = "shape", [MA_SATURATOR_INPUT_DB] = "input_db",
    [MA_SATURATOR_TILT_PRE_DB] = "tilt_pre_db", [MA_SATURATOR_TILT_POST_DB] = "tilt_post_db",
    [MA_SATURATOR_OUTPUT_DB] = "output_db",
};
static const char *const COMPRESSOR_PARAM_NAMES[MA_COMPRESSOR_PARAM_COUNT] = {
    [MA_COMPRESSOR_DETECTOR] = "detector", [MA_COMPRESSOR_THRESHOLD_DB] = "threshold_db",
    [MA_COMPRESSOR_RATIO] = "ratio", [MA_COMPRESSOR_KNEE_DB] = "knee_db",
    [MA_COMPRESSOR_ATTACK_MS] = "attack_ms", [MA_COMPRESSOR_RELEASE_MS] = "release_ms",
    [MA_COMPRESSOR_MAKEUP_DB] = "makeup_db",
};
static const char *const DELAY_SYNC_NAMES[MA_DELAY_SYNC_COUNT] = {
    [MA_DELAY_SYNC_FREE] = "free", [MA_DELAY_SYNC_32] = "1/32", [MA_DELAY_SYNC_16T] = "1/16t",
    [MA_DELAY_SYNC_16] = "1/16", [MA_DELAY_SYNC_8T] = "1/8t", [MA_DELAY_SYNC_16D] = "1/16d",
    [MA_DELAY_SYNC_8] = "1/8", [MA_DELAY_SYNC_4T] = "1/4t", [MA_DELAY_SYNC_8D] = "1/8d",
    [MA_DELAY_SYNC_4] = "1/4", [MA_DELAY_SYNC_2T] = "1/2t", [MA_DELAY_SYNC_4D] = "1/4d",
    [MA_DELAY_SYNC_2] = "1/2", [MA_DELAY_SYNC_1] = "1/1",
};
static const char *const DETECTOR_NAMES[MA_COMPRESSOR_DETECTOR_COUNT] = {
    [MA_COMPRESSOR_PEAK] = "peak", [MA_COMPRESSOR_RMS] = "rms",
};
static const char *const *const PARAM_NAMES[MA_RACK_KIND_COUNT] = {
    [MA_RACK_UTILITY] = UTILITY_PARAM_NAMES, [MA_RACK_CHORUS] = CHORUS_PARAM_NAMES,
    [MA_RACK_REVERB] = REVERB_PARAM_NAMES, [MA_RACK_DELAY] = DELAY_PARAM_NAMES,
    [MA_RACK_SATURATOR] = SATURATOR_PARAM_NAMES, [MA_RACK_COMPRESSOR] = COMPRESSOR_PARAM_NAMES,
};
/* The modulation bus (version 10, RKD20). */
static const char *const MOD_SOURCE_NAMES[MA_MOD_SOURCE_COUNT] = {
    [MA_MOD_NONE] = "none", [MA_MOD_LFO1] = "lfo1", [MA_MOD_LFO2] = "lfo2", [MA_MOD_FOLLOW] = "follow",
    [MA_MOD_NOTEENV] = "noteenv", [MA_MOD_KNOB1] = "knob1", [MA_MOD_KNOB2] = "knob2", [MA_MOD_KNOB3] = "knob3",
    [MA_MOD_KNOB4] = "knob4", [MA_MOD_GRAVITACIJA] = "gravitacija", [MA_MOD_BLOOM] = "bloom",
    [MA_MOD_HEAT] = "heat", [MA_MOD_RUIN] = "ruin", [MA_MOD_SWARM] = "swarm", [MA_MOD_WHEEL] = "wheel",
    [MA_MOD_PRESSURE] = "pressure",
};
static const char *const LFO_PARAM_NAMES[MA_LFO_PARAM_COUNT] = {
    [MA_LFO_SHAPE] = "shape", [MA_LFO_SYNC] = "sync", [MA_LFO_RATE_HZ] = "rate_hz", [MA_LFO_DEPTH] = "depth",
};
static const char *const FOLLOW_PARAM_NAMES[MA_FOLLOW_PARAM_COUNT] = {
    [MA_FOLLOW_ATTACK_MS] = "attack_ms", [MA_FOLLOW_RELEASE_MS] = "release_ms", [MA_FOLLOW_GAIN_DB] = "gain_db",
};
static const char *const NOTEENV_PARAM_NAMES[MA_NOTEENV_PARAM_COUNT] = {
    [MA_NOTEENV_ATTACK_MS] = "attack_ms", [MA_NOTEENV_DECAY_MS] = "decay_ms", [MA_NOTEENV_SUSTAIN] = "sustain",
    [MA_NOTEENV_RELEASE_MS] = "release_ms", [MA_NOTEENV_LEGATO] = "mode",
};
static const char *const *const UNIT_PARAM_NAMES[MA_MOD_UNIT_COUNT] = {
    [MA_MOD_UNIT_LFO1] = LFO_PARAM_NAMES, [MA_MOD_UNIT_LFO2] = LFO_PARAM_NAMES,
    [MA_MOD_UNIT_FOLLOW] = FOLLOW_PARAM_NAMES, [MA_MOD_UNIT_NOTEENV] = NOTEENV_PARAM_NAMES,
};
static const char *const LFO_SHAPE_NAMES[MA_LFO_SHAPE_COUNT] = {
    [MA_LFO_SINE] = "sine", [MA_LFO_TRIANGLE] = "triangle", [MA_LFO_SAW] = "saw", [MA_LFO_SQUARE] = "square",
    [MA_LFO_HOLD] = "hold", [MA_LFO_RANDOM] = "random",
};
/* The delay's note values, then two, four and eight whole notes. */
static const char *const LFO_SYNC_NAMES[MA_LFO_SYNC_COUNT] = {
    [MA_DELAY_SYNC_FREE] = "free", [MA_DELAY_SYNC_32] = "1/32", [MA_DELAY_SYNC_16T] = "1/16t",
    [MA_DELAY_SYNC_16] = "1/16", [MA_DELAY_SYNC_8T] = "1/8t", [MA_DELAY_SYNC_16D] = "1/16d",
    [MA_DELAY_SYNC_8] = "1/8", [MA_DELAY_SYNC_4T] = "1/4t", [MA_DELAY_SYNC_8D] = "1/8d",
    [MA_DELAY_SYNC_4] = "1/4", [MA_DELAY_SYNC_2T] = "1/2t", [MA_DELAY_SYNC_4D] = "1/4d",
    [MA_DELAY_SYNC_2] = "1/2", [MA_DELAY_SYNC_1] = "1/1", [MA_LFO_SYNC_2] = "2/1", [MA_LFO_SYNC_4] = "4/1",
    [MA_LFO_SYNC_8] = "8/1",
};
static const char *const NOTEENV_MODE_NAMES[2] = { "retrigger", "legato" };
/* RK3b: a voice target is named by its patch field (version 11). */
static const char *const VOICE_TARGET_KEYS[MA_VOICE_TARGET_COUNT] = {
    [MA_VT_VCO1_SAW] = "vco1.saw", [MA_VT_VCO1_PULSE] = "vco1.pulse", [MA_VT_VCO1_TRIANGLE] = "vco1.triangle",
    [MA_VT_VCO1_SINE] = "vco1.sine", [MA_VT_VCO1_PULSE_WIDTH] = "vco1.pulse_width",
    [MA_VT_VCO1_TRI_SINE] = "vco1.tri_sine", [MA_VT_VCO1_TRI_SAW] = "vco1.tri_saw",
    [MA_VT_VCO2_SAW] = "vco2.saw", [MA_VT_VCO2_PULSE] = "vco2.pulse", [MA_VT_VCO2_TRIANGLE] = "vco2.triangle",
    [MA_VT_VCO2_SINE] = "vco2.sine", [MA_VT_VCO2_PULSE_WIDTH] = "vco2.pulse_width",
    [MA_VT_VCO2_TRI_SINE] = "vco2.tri_sine", [MA_VT_VCO2_TRI_SAW] = "vco2.tri_saw",
    [MA_VT_VCO2_LEVEL] = "vco2.level", [MA_VT_VCO2_FINE_CENTS] = "vco2.fine_cents",
    [MA_VT_SYNC] = "source.sync", [MA_VT_SYNC_SOFTNESS] = "source.sync_softness",
    [MA_VT_CROSSMOD] = "source.crossmod", [MA_VT_NOISE] = "source.noise",
    [MA_VT_RASTER_MIX] = "raster.mix", [MA_VT_RASTER_POSITION] = "raster.position", [MA_VT_RASTER_WARP] = "raster.warp",
    [MA_VT_BCS_AMOUNT] = "bcs.amount", [MA_VT_BCS_REGIME] = "bcs.regime",
    [MA_VT_MOZAIK_MIX] = "mozaik.mix", [MA_VT_MOZAIK_SLOPE] = "mozaik.slope",
    [MA_VT_MOZAIK_CONTRAST] = "mozaik.contrast", [MA_VT_MOZAIK_DRIFT] = "mozaik.drift",
    [MA_VT_MIXER_PRESSURE] = "filter.mixer_pressure", [MA_VT_CUTOFF_HZ] = "filter.cutoff_hz",
    [MA_VT_RESONANCE] = "filter.resonance", [MA_VT_FILTER_DRIVE] = "filter.drive",
    [MA_VT_ENV_AMOUNT] = "filter.env_amount", [MA_VT_KEYTRACK] = "filter.keytrack",
    [MA_VT_FORMANT_MIX] = "glas.formant_mix", [MA_VT_FORMANT_VOWEL] = "glas.formant_vowel",
    [MA_VT_FORMANT_SHIFT] = "glas.formant_shift", [MA_VT_GRAIN_MIX] = "glas.grain_mix",
    [MA_VT_BODY_DRIVE] = "output.body_drive", [MA_VT_WIDTH] = "output.width",
};

const char *ma_voice_target_key(ma_voice_target target) {
    return target < MA_VOICE_TARGET_COUNT ? VOICE_TARGET_KEYS[target] : nullptr;
}

int ma_voice_target_by_key(const char *key) {
    for (unsigned t = 0; key && t < MA_VOICE_TARGET_COUNT; t++)
        if (!strcmp(key, VOICE_TARGET_KEYS[t])) return (int)t;
    return -1;
}

bool ma_rack_spec_voiced(const ma_rack_spec *rack) {
    for (unsigned j = 0; rack && j < MA_MOD_ROUTES; j++)
        if (rack->mod.route[j].source != MA_MOD_NONE && rack->mod.route[j].target == MA_MOD_ID_VOICE) return true;
    return false;
}
/* "band.<b>.<field>", b 1-based, built once. */
static_assert(MA_RACK_PARAMS <= 64, "the reader marks keys in a uint64_t");
static char eq_names[MA_EQ_BANDS * MA_EQ_BAND_FIELDS][24];

const char *ma_rack_kind_name(ma_rack_kind kind) {
    return kind < MA_RACK_KIND_COUNT ? RACK_KIND_NAMES[kind] : nullptr;
}

const char *ma_eq_type_name(ma_eq_type type) {
    return type < MA_EQ_TYPE_COUNT ? EQ_TYPE_NAMES[type] : nullptr;
}

const char *ma_rack_param_name(ma_rack_kind kind, unsigned index) {
    if (kind >= MA_RACK_KIND_COUNT || index >= ma_rack_param_count(kind)) return nullptr;
    if (kind != MA_RACK_EQ) return PARAM_NAMES[kind][index];
    if (index == MA_EQ_BAND_COUNT) return "bands";
    if (index == MA_EQ_OUTPUT_DB) return "output_db";
    unsigned at = index - MA_EQ_FIRST_BAND;
    if (!eq_names[at][0])
        snprintf(eq_names[at], sizeof eq_names[at], "band.%u.%s", at / MA_EQ_BAND_FIELDS + 1,
                 EQ_FIELD_NAMES[at % MA_EQ_BAND_FIELDS]);
    return eq_names[at];
}

const char *const *ma_rack_param_words(ma_rack_kind kind, unsigned index, unsigned *count) {
    unsigned n = 0;
    const char *const *words = nullptr;
    if (kind == MA_RACK_EQ && index >= MA_EQ_FIRST_BAND && index < MA_EQ_PARAM_COUNT
        && (index - MA_EQ_FIRST_BAND) % MA_EQ_BAND_FIELDS == MA_EQ_TYPE) {
        words = EQ_TYPE_NAMES;
        n = MA_EQ_TYPE_COUNT;
    } else if (kind == MA_RACK_DELAY && index == MA_DELAY_SYNC) {
        words = DELAY_SYNC_NAMES;
        n = MA_DELAY_SYNC_COUNT;
    } else if (kind == MA_RACK_COMPRESSOR && index == MA_COMPRESSOR_DETECTOR) {
        words = DETECTOR_NAMES;
        n = MA_COMPRESSOR_DETECTOR_COUNT;
    }
    if (count) *count = n;
    return words;
}

bool ma_rack_spec_basic(const ma_rack_spec *rack) {
    for (unsigned i = 0; rack && i < MA_RACK_SLOTS; i++)
        if (rack->slot[i].kind > MA_RACK_UTILITY) return false;
    return !ma_rack_spec_modulated(rack);
}

const char *ma_mod_source_name(ma_mod_source source) {
    return source < MA_MOD_SOURCE_COUNT ? MOD_SOURCE_NAMES[source] : nullptr;
}

const char *ma_mod_unit_name(ma_mod_unit unit) {
    return unit < MA_MOD_UNIT_COUNT ? MOD_SOURCE_NAMES[unit + 1] : nullptr;
}

const char *ma_mod_unit_param_name(ma_mod_unit unit, unsigned index) {
    return index < ma_mod_unit_param_count(unit) ? UNIT_PARAM_NAMES[unit][index] : nullptr;
}

const char *const *ma_mod_unit_param_words(ma_mod_unit unit, unsigned index, unsigned *count) {
    unsigned n = 0;
    const char *const *words = nullptr;
    if (unit <= MA_MOD_UNIT_LFO2 && index == MA_LFO_SHAPE) {
        words = LFO_SHAPE_NAMES;
        n = MA_LFO_SHAPE_COUNT;
    } else if (unit <= MA_MOD_UNIT_LFO2 && index == MA_LFO_SYNC) {
        words = LFO_SYNC_NAMES;
        n = MA_LFO_SYNC_COUNT;
    } else if (unit == MA_MOD_UNIT_NOTEENV && index == MA_NOTEENV_LEGATO) {
        words = NOTEENV_MODE_NAMES;
        n = 2;
    }
    if (count) *count = n;
    return words;
}

static const ma_rack_slot_spec *slot_of(const ma_rack_spec *rack, uint32_t id) {
    for (unsigned i = 0; i < MA_RACK_SLOTS; i++)
        if (rack->slot[i].kind != MA_RACK_EMPTY && rack->slot[i].id == id) return &rack->slot[i];
    return nullptr;
}

static bool unit_id(uint32_t target) { return target >= MA_MOD_ID_LFO1 && target <= MA_MOD_ID_NOTEENV; }

bool ma_mod_route_names(const ma_rack_spec *rack, const ma_mod_route *route, char *target, size_t target_size,
                        char *param, size_t param_size) {
    ma_rack_param_info info;
    if (!ma_mod_target_info(rack, route, &info)) return false;
    const char *name;
    int k;
    if (route->target == MA_MOD_ID_VOICE) {
        k = snprintf(target, target_size, "voice");
        name = ma_voice_target_key((ma_voice_target)route->param);
    } else if (unit_id(route->target)) {
        ma_mod_unit unit = (ma_mod_unit)(route->target - MA_MOD_ID_LFO1);
        k = snprintf(target, target_size, "%s", ma_mod_unit_name(unit));
        name = ma_mod_unit_param_name(unit, route->param);
    } else {
        k = snprintf(target, target_size, "%u", (unsigned)route->target);
        name = route->param == MA_MOD_PARAM_MIX ? "mix"
             : ma_rack_param_name(slot_of(rack, route->target)->kind, route->param);
    }
    if (k < 0 || (size_t)k >= target_size || !name) return false;
    k = snprintf(param, param_size, "%s", name);
    return k >= 0 && (size_t)k < param_size;
}

static bool is_band(ma_rack_kind kind, unsigned index) {
    return kind == MA_RACK_EQ && index >= MA_EQ_FIRST_BAND;
}
static unsigned band_of(unsigned index) { return (index - MA_EQ_FIRST_BAND) / MA_EQ_BAND_FIELDS; }

/* One rack.<n>.<key>=value line. The kind must come first in its slot, so
 * the parameter names it owns are known; it also puts every parameter at
 * its initial value, which is what an EQ band past the count holds. */
/* One mod.<unit>.<setting>=value line. A unit's first key switches it on at
 * its initial settings; every setting is then required once. */
static bool read_unit_key(ma_rack_spec *rack, ma_rack_reader *reader, unsigned unit, const char *field,
                          const char *text, const char **why) {
    ma_mod_unit_spec *u = &rack->mod.unit[unit];
    unsigned count = ma_mod_unit_param_count((ma_mod_unit)unit);
    for (unsigned i = 0; i < count; i++) {
        if (strcmp(field, UNIT_PARAM_NAMES[unit][i])) continue;
        if (reader->unit[unit].params >> i & 1u) { *why = "duplicate modulation key"; return false; }
        if (!reader->unit[unit].params) ma_mod_unit_init(u, (ma_mod_unit)unit);
        ma_rack_param_info info = { 0 };
        (void)ma_mod_unit_param_info_at((ma_mod_unit)unit, i, &info);
        double value = 0;
        unsigned word_count = 0;
        const char *const *words = ma_mod_unit_param_words((ma_mod_unit)unit, i, &word_count);
        if (words) {
            unsigned t = 0;
            while (t < word_count && strcmp(text, words[t])) t++;
            if (t == word_count) { *why = "unknown modulation value name"; return false; }
            value = t;
        } else if (!host_parse_double(text, info.minimum, info.maximum, &value)) {
            *why = "modulation value outside its domain";
            return false;
        }
        u->param[i] = (float)value;
        reader->unit[unit].params |= (uint8_t)(1u << i);
        return true;
    }
    *why = "unknown modulation key";
    return false;
}

/* One mod.route.<n>.<field>=value line. */
static bool read_route_key(ma_rack_spec *rack, ma_rack_reader *reader, const char *p, const char *text,
                           const char **why) {
    char *end = nullptr;
    unsigned long n = strtoul(p, &end, 10);
    if (end == p || *end != '.' || p[0] == '0' || n < 1 || n > MA_MOD_ROUTES) {
        *why = "modulation route must be 1..16";
        return false;
    }
    const char *field = end + 1;
    ma_mod_route *route = &rack->mod.route[n - 1];
    typeof(reader->route[0]) *seen = &reader->route[n - 1];
    if (!strcmp(field, "source")) {
        if (seen->source) { *why = "duplicate modulation key"; return false; }
        for (unsigned k = MA_MOD_LFO1; k < MA_MOD_SOURCE_COUNT; k++)
            if (!strcmp(text, MOD_SOURCE_NAMES[k])) {
                route->source = (uint8_t)k;
                seen->source = true;
                return true;
            }
        *why = "unknown modulation source";
        return false;
    }
    if (!strcmp(field, "target")) {
        if (seen->target) { *why = "duplicate modulation key"; return false; }
        for (unsigned u = 0; u < MA_MOD_UNIT_COUNT; u++)
            if (!strcmp(text, MOD_SOURCE_NAMES[u + 1])) {
                route->target = MA_MOD_ID_LFO1 + u;
                seen->target = true;
                return true;
            }
        if (!strcmp(text, "voice")) {
            if (reader->unvoiced) {
                *why = "routes into the voice require patch version 11 (wbpatch=5)";
                return false;
            }
            route->target = MA_MOD_ID_VOICE;
            seen->target = true;
            return true;
        }
        double id = 0;
        if (!host_parse_double(text, 1, 4294967295.0, &id) || id != (double)(uint32_t)id
            || !slot_of(rack, (uint32_t)id)) {
            *why = "a route's target is a unit or the id of a rack block above it";
            return false;
        }
        route->target = (uint32_t)id;
        seen->target = true;
        return true;
    }
    if (!strcmp(field, "param")) {
        if (seen->param) { *why = "duplicate modulation key"; return false; }
        if (!seen->target) { *why = "a route's target must come before its param"; return false; }
        if (route->target == MA_MOD_ID_VOICE) {
            int t = ma_voice_target_by_key(text);
            if (t >= 0) {
                route->param = (uint8_t)t;
                seen->param = true;
                return true;
            }
        } else if (unit_id(route->target)) {
            unsigned unit = route->target - MA_MOD_ID_LFO1;
            for (unsigned i = 0; i < ma_mod_unit_param_count((ma_mod_unit)unit); i++)
                if (!strcmp(text, UNIT_PARAM_NAMES[unit][i])) {
                    route->param = (uint8_t)i;
                    seen->param = true;
                    return true;
                }
        } else if (!strcmp(text, "mix")) {
            route->param = MA_MOD_PARAM_MIX;
            seen->param = true;
            return true;
        } else {
            ma_rack_kind kind = slot_of(rack, route->target)->kind;
            for (unsigned i = 0; i < ma_rack_param_count(kind); i++)
                if (!strcmp(text, ma_rack_param_name(kind, i))) {
                    route->param = (uint8_t)i;
                    seen->param = true;
                    return true;
                }
        }
        *why = "unknown parameter of the route's target";
        return false;
    }
    if (!strcmp(field, "depth")) {
        double depth = 0;
        if (seen->depth) { *why = "duplicate modulation key"; return false; }
        if (!host_parse_double(text, -1, 1, &depth)) { *why = "route depth outside -1..1"; return false; }
        route->depth = (float)depth;
        seen->depth = true;
        return true;
    }
    *why = "unknown modulation key";
    return false;
}

static bool read_mod_key(ma_rack_spec *rack, ma_rack_reader *reader, const char *key, const char *text,
                         const char **why) {
    if (reader->unmodulated) {
        *why = "modulation keys require patch version 10 (wbpatch=4)";
        return false;
    }
    const char *p = key + 4;
    if (!strncmp(p, "route.", 6)) return read_route_key(rack, reader, p + 6, text, why);
    for (unsigned u = 0; u < MA_MOD_UNIT_COUNT; u++) {
        size_t length = strlen(MOD_SOURCE_NAMES[u + 1]);
        if (!strncmp(p, MOD_SOURCE_NAMES[u + 1], length) && p[length] == '.')
            return read_unit_key(rack, reader, u, p + length + 1, text, why);
    }
    *why = "unknown modulation key";
    return false;
}

bool ma_rack_read_key(ma_rack_spec *rack, ma_rack_reader *reader,
                      const char *key, const char *text, const char **why) {
    if (!strncmp(key, "mod.", 4)) return read_mod_key(rack, reader, key, text, why);
    if (strncmp(key, "rack.", 5)) { *why = "not a rack key"; return false; }
    const char *p = key + 5;
    if (*p < '1' || *p > '8' || p[1] != '.') { *why = "rack slot must be 1..8"; return false; }
    unsigned n = (unsigned)(*p - '1');
    const char *field = p + 2;
    ma_rack_slot_spec *slot = &rack->slot[n];
    typeof(reader->slot[0]) *s = &reader->slot[n];
    if (!strcmp(field, "kind")) {
        if (s->kind) { *why = "duplicate rack key"; return false; }
        for (unsigned k = MA_RACK_EQ; k < MA_RACK_KIND_COUNT; k++)
            if (!strcmp(text, RACK_KIND_NAMES[k])) {
                if (reader->basic_only && k > MA_RACK_UTILITY) {
                    *why = "this rack kind requires patch version 9 (wbpatch=3)";
                    return false;
                }
                ma_rack_slot_init(slot, (ma_rack_kind)k, 1);   /* initial values */
                slot->id = 0;
                slot->enabled = false;
                slot->mix = 0;
                s->kind = true;
                return true;
            }
        *why = "unknown rack kind";
        return false;
    }
    if (!s->kind) { *why = "rack kind must come first in its slot"; return false; }
    double value = 0;
    if (!strcmp(field, "id")) {
        if (s->id) { *why = "duplicate rack key"; return false; }
        if (!host_parse_double(text, 1, 4294967295.0, &value) || value != (double)(uint32_t)value) {
            *why = "rack id must be an integer 1..4294967295";
            return false;
        }
        slot->id = (uint32_t)value;
        s->id = true;
        return true;
    }
    if (!strcmp(field, "enabled")) {
        if (s->enabled) { *why = "duplicate rack key"; return false; }
        if (strcmp(text, "0") && strcmp(text, "1")) { *why = "rack enabled must be 0 or 1"; return false; }
        slot->enabled = text[0] == '1';
        s->enabled = true;
        return true;
    }
    if (!strcmp(field, "mix")) {
        if (s->mix) { *why = "duplicate rack key"; return false; }
        if (!host_parse_double(text, 0, 1, &value)) { *why = "rack mix outside 0..1"; return false; }
        slot->mix = (float)value;
        s->mix = true;
        return true;
    }
    unsigned count = ma_rack_param_count(slot->kind);
    for (unsigned i = 0; i < count; i++) {
        if (strcmp(field, ma_rack_param_name(slot->kind, i))) continue;
        if (s->params >> i & 1u) { *why = "duplicate rack key"; return false; }
        ma_rack_param_info info = { 0 };
        (void)ma_rack_param_info_at(slot->kind, i, &info);
        unsigned word_count = 0;
        const char *const *words = ma_rack_param_words(slot->kind, i, &word_count);
        if (words) {
            unsigned t = 0;
            while (t < word_count && strcmp(text, words[t])) t++;
            if (t == word_count) {
                *why = slot->kind == MA_RACK_EQ ? "unknown EQ band type" : "unknown rack value name";
                return false;
            }
            value = t;
        } else if (!host_parse_double(text, info.minimum, info.maximum, &value)) {
            *why = "rack value outside its domain";
            return false;
        }
        if (info.curve == MA_RACK_TOGGLE && value != 0 && value != 1) {
            *why = "rack toggle must be 0 or 1";
            return false;
        }
        if (info.curve == MA_RACK_STEPPED && value != (double)(int)value) {
            *why = "rack value must be whole";
            return false;
        }
        slot->param[i] = (float)value;
        s->params |= UINT64_C(1) << i;
        return true;
    }
    *why = "unknown rack key";
    return false;
}

/* Every key of an occupied slot once; for an EQ, the five keys of each band
 * below the count and none of a band past it. */
bool ma_rack_read_finish(const ma_rack_spec *rack, const ma_rack_reader *reader, const char **why) {
    for (unsigned n = 0; n < MA_RACK_SLOTS; n++) {
        const typeof(reader->slot[0]) *s = &reader->slot[n];
        if (!s->kind) continue;
        const ma_rack_slot_spec *slot = &rack->slot[n];
        unsigned count = ma_rack_param_count(slot->kind);
        unsigned bands = slot->kind == MA_RACK_EQ ? (unsigned)slot->param[MA_EQ_BAND_COUNT] : 0;
        uint64_t want = 0;
        for (unsigned i = 0; i < count; i++)
            if (!is_band(slot->kind, i) || band_of(i) < bands) want |= UINT64_C(1) << i;
        if (s->params & ~want) {
            *why = "EQ band past the band count";
            return false;
        }
        if (!s->id || !s->enabled || !s->mix || s->params != want) {
            *why = "rack slot is missing required keys";
            return false;
        }
    }
    for (unsigned u = 0; u < MA_MOD_UNIT_COUNT; u++) {
        unsigned count = ma_mod_unit_param_count((ma_mod_unit)u);
        if (reader->unit[u].params && reader->unit[u].params != (1u << count) - 1) {
            *why = "modulation unit is missing required keys";
            return false;
        }
    }
    for (unsigned j = 0; j < MA_MOD_ROUTES; j++) {
        const typeof(reader->route[0]) *seen = &reader->route[j];
        if (!seen->source && !seen->target && !seen->param && !seen->depth) continue;
        if (!seen->source || !seen->target || !seen->param || !seen->depth) {
            *why = "modulation route is missing required keys";
            return false;
        }
        if (!ma_mod_route_fits(rack, &rack->mod.route[j])) {
            *why = "modulation route does not fit: its source's unit must have keys, its target must be a "
                   "continuous value, and an LFO cannot drive an LFO";
            return false;
        }
    }
    if (!ma_rack_spec_valid(rack)) {
        *why = "rack ids must be unique, with at most one chorus, one reverb and two delays";
        return false;
    }
    return true;
}

[[gnu::format(printf, 4, 5)]]
static bool emit(char *out, size_t size, size_t *used, const char *format, ...) {
    va_list args;
    va_start(args, format);
    int k = vsnprintf(out + *used, size - *used, format, args);
    va_end(args);
    if (k < 0 || (size_t)k >= size - *used) return false;
    *used += (size_t)k;
    return true;
}

int ma_rack_format(const ma_rack_spec *rack, char *out, size_t size) {
    if (!rack || !out || !size || !ma_rack_spec_valid(rack)) return -1;
    size_t used = 0;
    out[0] = 0;
    for (unsigned n = 0; n < MA_RACK_SLOTS; n++) {
        const ma_rack_slot_spec *slot = &rack->slot[n];
        if (slot->kind == MA_RACK_EMPTY) continue;
        if (!emit(out, size, &used, "rack.%u.kind=%s\nrack.%u.id=%u\nrack.%u.enabled=%d\nrack.%u.mix=%.9g\n",
                  n + 1, RACK_KIND_NAMES[slot->kind], n + 1, (unsigned)slot->id,
                  n + 1, slot->enabled ? 1 : 0, n + 1, (double)slot->mix))
            return -1;
        unsigned bands = slot->kind == MA_RACK_EQ ? (unsigned)slot->param[MA_EQ_BAND_COUNT] : 0;
        for (unsigned i = 0; i < ma_rack_param_count(slot->kind); i++) {
            if (is_band(slot->kind, i) && band_of(i) >= bands) break;
            const char *name = ma_rack_param_name(slot->kind, i);
            const char *const *words = ma_rack_param_words(slot->kind, i, nullptr);
            bool ok = words ? emit(out, size, &used, "rack.%u.%s=%s\n", n + 1, name,
                                   words[(unsigned)slot->param[i]])
                            : emit(out, size, &used, "rack.%u.%s=%.9g\n", n + 1, name, (double)slot->param[i]);
            if (!ok) return -1;
        }
    }
    for (unsigned u = 0; u < MA_MOD_UNIT_COUNT; u++) {
        const ma_mod_unit_spec *unit = &rack->mod.unit[u];
        if (!unit->on) continue;
        for (unsigned i = 0; i < ma_mod_unit_param_count((ma_mod_unit)u); i++) {
            const char *const *words = ma_mod_unit_param_words((ma_mod_unit)u, i, nullptr);
            bool ok = words ? emit(out, size, &used, "mod.%s.%s=%s\n", MOD_SOURCE_NAMES[u + 1],
                                   UNIT_PARAM_NAMES[u][i], words[(unsigned)unit->param[i]])
                            : emit(out, size, &used, "mod.%s.%s=%.9g\n", MOD_SOURCE_NAMES[u + 1],
                                   UNIT_PARAM_NAMES[u][i], (double)unit->param[i]);
            if (!ok) return -1;
        }
    }
    for (unsigned j = 0; j < MA_MOD_ROUTES; j++) {
        const ma_mod_route *route = &rack->mod.route[j];
        if (route->source == MA_MOD_NONE) continue;
        char target[16], param[32];
        if (!ma_mod_route_names(rack, route, target, sizeof target, param, sizeof param)
            || !emit(out, size, &used, "mod.route.%u.source=%s\nmod.route.%u.target=%s\nmod.route.%u.param=%s\n"
                     "mod.route.%u.depth=%.9g\n", j + 1, MOD_SOURCE_NAMES[route->source], j + 1, target, j + 1,
                     param, j + 1, (double)route->depth))
            return -1;
    }
    return (int)used;
}

static int field_index(const char *key) {
    for (size_t i = 0; i < sizeof FIELDS / sizeof *FIELDS; i++)
        if (!strcmp(key, FIELDS[i].key)) return (int)i;
    return -1;
}

static bool assign_field(ma_patch *patch, const patch_field *field,
                         const char *text) {
    unsigned char *destination = (unsigned char *)patch + field->offset;
    double value = 0.0;
    if (!host_parse_double(text, field->low, field->high, &value))
        return false;
    if (field->kind == FIELD_INT) {
        int integer = (int)value;
        if ((double)integer != value) return false;
        memcpy(destination, &integer, sizeof integer);
    } else {
        float real = (float)value;
        memcpy(destination, &real, sizeof real);
    }
    return true;
}

size_t ma_patch_field_count(void) {
    return sizeof FIELDS / sizeof *FIELDS;
}

bool ma_patch_field_info_at(size_t index, ma_patch_field_info *info) {
    if (index >= ma_patch_field_count() || !info) return false;
    const patch_field *field = &FIELDS[index];
    *info = (ma_patch_field_info){
        .name = field->key,
        .minimum = field->low,
        .maximum = field->high,
        .fine_step = field->fine_step,
        .coarse_step = field->coarse_step,
        .integer = field->kind == FIELD_INT,
    };
    return true;
}

bool ma_patch_field_get(const ma_patch *patch, size_t index, double *value) {
    if (!patch || index >= ma_patch_field_count() || !value) return false;
    const patch_field *field = &FIELDS[index];
    const unsigned char *source = (const unsigned char *)patch + field->offset;
    if (field->kind == FIELD_INT) {
        int integer = 0;
        memcpy(&integer, source, sizeof integer);
        *value = integer;
    } else {
        float real = 0.0f;
        memcpy(&real, source, sizeof real);
        *value = real;
    }
    return true;
}

bool ma_patch_field_set(ma_patch *patch, size_t index, double value) {
    if (!patch || index >= ma_patch_field_count()) return false;
    const patch_field *field = &FIELDS[index];
    if (!(value >= field->low && value <= field->high)) return false;
    unsigned char *destination = (unsigned char *)patch + field->offset;
    if (field->kind == FIELD_INT) {
        int integer = (int)value;
        if ((double)integer != value) return false;
        memcpy(destination, &integer, sizeof integer);
    } else {
        float real = (float)value;
        memcpy(destination, &real, sizeof real);
    }
    return true;
}

bool ma_patch_read(FILE *file, ma_patch_document *document,
                   ma_patch_error *error) {
    if (!file || !document) {
        set_error(error, 0, "null patch input");
        return false;
    }
    *document = (ma_patch_document){ 0 };
    if (error) *error = (ma_patch_error){ 0 };
    uint64_t seen = 0;
    ma_rack_reader rack = { 0 };
    bool header = false, name = false;
    unsigned version = 0;
    char line[256];
    unsigned line_number = 0;
    while (fgets(line, sizeof line, file)) {
        line_number++;
        size_t length = strlen(line);
        if (length && line[length - 1] == '\n') line[--length] = 0;
        else if (!feof(file)) {
            set_error(error, line_number, "line exceeds 255 bytes");
            return false;
        }
        if (length && line[length - 1] == '\r') line[--length] = 0;
        if (!length || line[0] == '#') continue;
        char *separator = strchr(line, '=');
        if (!separator || separator == line || !separator[1]) {
            set_error(error, line_number, "expected key=value");
            return false;
        }
        *separator++ = 0;
        if (!strcmp(line, "mamutanalog_patch")) {
            static const char *const VERSIONS[] = { "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11" };
            version = 0;
            for (unsigned k = 0; !header && k < sizeof VERSIONS / sizeof *VERSIONS; k++)
                if (!strcmp(separator, VERSIONS[k])) version = k + 1;
            if (!version) {
                set_error(error, line_number, "invalid or duplicate version");
                return false;
            }
            rack.basic_only = version < 9;
            rack.unmodulated = version < 10;
            rack.unvoiced = version < 11;
            header = true;
            continue;
        }
        if (!strcmp(line, "name")) {
            if (name || !valid_name(separator)) {
                set_error(error, line_number, "invalid or duplicate name");
                return false;
            }
            snprintf(document->name, sizeof document->name, "%s", separator);
            name = true;
            continue;
        }
        if (!strncmp(line, "rack.", 5) || !strncmp(line, "mod.", 4)) {
            const char *why = nullptr;
            if (version < 5) {
                set_error(error, line_number, "rack keys require patch version 5");
                return false;
            }
            if (!ma_rack_read_key(&document->rack, &rack, line, separator, &why)) {
                set_error(error, line_number, why);
                return false;
            }
            continue;
        }
        int index = field_index(line);
        if (index < 0) {
            set_error(error, line_number, "unknown patch key");
            return false;
        }
        uint64_t bit = UINT64_C(1) << index;
        if (seen & bit) {
            set_error(error, line_number, "duplicate patch key");
            return false;
        }
        if (!assign_field(&document->value, &FIELDS[index], separator)) {
            set_error(error, line_number, "patch value outside its domain");
            return false;
        }
        seen |= bit;
    }
    if (ferror(file)) {
        set_error(error, line_number, "patch read failed");
        return false;
    }
    uint64_t required = (UINT64_C(1) << (sizeof FIELDS / sizeof *FIELDS)) - 1;
    uint64_t raster_fields = ((UINT64_C(1) << RASTER_FIELD_COUNT) - 1)
                           << RASTER_FIRST_FIELD;
    uint64_t bcs_fields = ((UINT64_C(1) << BCS_FIELD_COUNT) - 1)
                        << BCS_FIRST_FIELD;
    uint64_t glas_fields = ((UINT64_C(1) << GLAS_FIELD_COUNT) - 1)
                         << GLAS_FIRST_FIELD;
    uint64_t vco_fields = version < 6
                        ? ((UINT64_C(1) << VCO_FIELD_COUNT) - 1) << VCO_FIRST_FIELD : 0;
    if (seen & vco_fields) {
        set_error(error, line_number, "oscillator pitch fields require patch version 6");
        return false;
    }
    required &= ~vco_fields;
    uint64_t shaper_fields = version < 7
                           ? ((UINT64_C(1) << SHAPER_FIELD_COUNT) - 1) << SHAPER_FIRST_FIELD : 0;
    if (seen & shaper_fields) {
        set_error(error, line_number, "triangle shaper fields require patch version 7");
        return false;
    }
    required &= ~shaper_fields;
    uint64_t supply_field = version < 8 ? UINT64_C(1) << SUPPLY_FIELD : 0;
    if (seen & supply_field) {
        set_error(error, line_number, "the supply field requires patch version 8");
        return false;
    }
    required &= ~supply_field;
    /* Earlier versions predate a block: its fields are refused and the
     * block stays at the reader's zero, the bypass the compiled bank uses. */
    uint64_t newer = version == 1 ? raster_fields | bcs_fields | glas_fields
                   : version == 2 ? bcs_fields | glas_fields
                   : version == 3 ? glas_fields : 0;
    if (seen & newer) {
        set_error(error, line_number,
                  version == 3 ? "Glas fields require patch version 4"
                  : version == 2 ? "BCS and Glas fields require newer patch versions"
                  : "Raster, BCS and Glas fields require newer patch versions");
        return false;
    }
    required &= ~newer;
    if (!header || !name || seen != required) {
        set_error(error, line_number, "patch is missing required fields");
        return false;
    }
    const char *why = nullptr;
    if (!ma_rack_read_finish(&document->rack, &rack, &why)) {
        set_error(error, line_number, why);
        return false;
    }
    return true;
}

bool ma_patch_write(FILE *file, const ma_patch_document *document) {
    if (!file || !document || !valid_name(document->name)) return false;
    for (size_t i = 0; i < ma_patch_field_count(); i++) {
        double value = 0.0;
        if (!ma_patch_field_get(&document->value, i, &value)
            || !(value >= FIELDS[i].low && value <= FIELDS[i].high))
            return false;
        if (FIELDS[i].kind == FIELD_INT && value != (int)value) return false;
    }
    if (!ma_rack_spec_valid(&document->rack)) return false;
    /* An empty rack keeps writing version 4, byte for byte as before; so
     * does a patch without the oscillator pitch law (version 4 or 5), and
     * one without the triangle shapers (version 6 or below). */
    bool racked = !ma_rack_spec_empty(&document->rack);
    const ma_patch *v = &document->value;
    bool shaped = v->vco1.tri_sine_level != 0.0f || v->vco1.tri_saw_level != 0.0f
               || v->vco2.tri_sine_level != 0.0f || v->vco2.tri_saw_level != 0.0f;
    bool supplied = v->vco_supply != 0.0f;
    shaped = shaped || supplied;
    bool analog = shaped || v->vco_analog != 0.0f || v->vco_dead_time != 0.0f;
    /* A rack with an RK2 kind is version 9, one whose modulation bus is in
     * use version 10; both carry every field. */
    bool wide = !ma_rack_spec_basic(&document->rack);
    int version = ma_rack_spec_voiced(&document->rack) ? 11 : ma_rack_spec_modulated(&document->rack) ? 10
                : wide ? 9 : supplied ? 8 : shaped ? 7
                : analog ? 6 : racked ? 5 : 4;
    size_t count = wide || supplied ? sizeof FIELDS / sizeof *FIELDS
                 : shaped ? SUPPLY_FIELD : analog ? SHAPER_FIRST_FIELD : VCO_FIRST_FIELD;
    if (fprintf(file, "mamutanalog_patch=%d\nname=%s\n", version, document->name) < 0)
        return false;
    for (size_t i = 0; i < count; i++) {
        const unsigned char *source = (const unsigned char *)&document->value
                                    + FIELDS[i].offset;
        int result;
        if (FIELDS[i].kind == FIELD_INT) {
            int value = 0;
            memcpy(&value, source, sizeof value);
            result = fprintf(file, "%s=%d\n", FIELDS[i].key, value);
        } else {
            float value = 0.0f;
            memcpy(&value, source, sizeof value);
            result = fprintf(file, "%s=%.9g\n", FIELDS[i].key,
                             (double)value);
        }
        if (result < 0) return false;
    }
    if (racked) {
        char text[MA_RACK_TEXT_MAX];
        if (ma_rack_format(&document->rack, text, sizeof text) < 0 || fputs(text, file) < 0)
            return false;
    }
    return !ferror(file);
}

bool ma_patch_load(const char *path, ma_patch_document *document,
                   ma_patch_error *error) {
    if (!path) {
        set_error(error, 0, "null patch path");
        return false;
    }
    FILE *file = fopen(path, "rb");
    if (!file) {
        set_error(error, 0, "cannot open patch");
        return false;
    }
    bool result = ma_patch_read(file, document, error);
    if (fclose(file) && result) {
        set_error(error, 0, "cannot close patch");
        result = false;
    }
    return result;
}

bool ma_patch_save(const char *path, const ma_patch_document *document,
                   ma_patch_error *error) {
    if (!path || !document) {
        set_error(error, 0, "null patch output");
        return false;
    }
    char temporary[4096];
    int length = snprintf(temporary, sizeof temporary, "%s.tmp.XXXXXX", path);
    if (length < 0 || (size_t)length >= sizeof temporary) {
        set_error(error, 0, "patch path is too long");
        return false;
    }
    int descriptor = mkstemp(temporary);
    if (descriptor < 0) {
        set_error(error, 0, "cannot create temporary patch");
        return false;
    }
    FILE *file = fdopen(descriptor, "wb");
    if (!file) {
        int saved_errno = errno;
        close(descriptor);
        remove(temporary);
        errno = saved_errno;
        set_error(error, 0, "cannot open temporary patch stream");
        return false;
    }
    bool result = ma_patch_write(file, document)
               && fflush(file) == 0 && fsync(fileno(file)) == 0;
    if (fclose(file)) result = false;
    if (result && rename(temporary, path) == 0) return true;
    int saved_errno = errno;
    remove(temporary);
    errno = saved_errno;
    set_error(error, 0, "cannot commit patch file");
    return false;
}
