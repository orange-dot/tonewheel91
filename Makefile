CC     ?= gcc
FUZZ_CC ?= clang
BUILD  ?= build
WARN   := -Wall -Wextra -Wpedantic
CFLAGS := -std=c23 -O2 $(WARN) -ffp-contract=off
TEST_EXTRA ?= check-core-symbols

# x86-64 requires AVX2 (x86-64-v3: AVX2, FMA, BMI; Haswell 2013 and later),
# operator decision 2026-11-08: SIMD is first class. -ffp-contract=off still
# forbids implicit FMA: Mamut Analog fuses only where its source calls
# ma_fmadd (2026-11-09), so scalar and lane PCM stay bit-identical. Mamut
# Analog needs hardware FMA, so ARCH_CFLAGS= no longer builds it. Applied
# with override so the sanitize and analyze CFLAGS overrides keep it.
ARCH_CFLAGS ?= $(if $(findstring x86_64,$(shell $(CC) -dumpmachine)),-march=x86-64-v3)
override CFLAGS += $(ARCH_CFLAGS)

# Link-time optimization (default since 2026-11-09): every object is LTO IR
# and each program is optimized across modules at link time. -ffp-contract=off
# and the exact FP semantics hold across the link, so PCM does not change.
# LTO=0 builds without it. Evidence: docs/refactor-20261109.md.
LTO ?= 1
LTO_CFLAGS := $(if $(filter 1,$(LTO)),-flto=auto)
override CFLAGS += $(LTO_CFLAGS)
# The core-symbol audit must link LTO objects through the LTO plugin: a plain
# `cc -r` over slim LTO objects resolves nothing and the audit passes vacuously.
AUDIT_LDFLAGS := $(if $(LTO_CFLAGS),$(CFLAGS) $(if $(findstring clang,$(shell $(CC) --version)),,-flinker-output=nolto-rel))

# Header dependencies are generated: every compile writes <output>.d.
override CPPFLAGS += -MMD -MP

# $(BUILD)/.flags records the toolchain and flags. Its timestamp moves only
# when they change, and every target depends on it, so a changed CC, LTO or
# CFLAGS, or a build directory from before the generated dependencies,
# rebuilds everything once instead of mixing stale objects.
BUILD_FLAGS := $(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) $(LDLIBS)
$(shell mkdir -p $(BUILD) && printf '%s\n' '$(BUILD_FLAGS)' | cmp -s - $(BUILD)/.flags || printf '%s\n' '$(BUILD_FLAGS)' > $(BUILD)/.flags)
.EXTRA_PREREQS := $(BUILD)/.flags

# The core stays freestanding-clean; drivers and tests are hosted.
CORE_CFLAGS := $(CFLAGS) -ffreestanding

CORE_OBJS := $(BUILD)/generator.o $(BUILD)/generator_lanes.o $(BUILD)/midi.o $(BUILD)/organ.o $(BUILD)/scanner.o $(BUILD)/drive.o $(BUILD)/rotary.o

# The electric-piano line (docs/piano-backlog.md part 1). Sibling core, not
# a fork: ep_voice.c includes epiano.h, which includes tonewheel.h for the
# shared kernels. No organ object depends on it.
EP_OBJS := $(BUILD)/ep_voice.o $(BUILD)/ep_piano.o

# The Mamut Analog line is a sibling core. Keep it out of the organ and EP
# products; the aggregate core test and symbol audit are its first hosts.
MA_OBJS := $(BUILD)/ma_voice.o $(BUILD)/ma_osc.o $(BUILD)/ma_sources.o $(BUILD)/ma_filter.o $(BUILD)/ma_controls.o $(BUILD)/ma_patches.o $(BUILD)/ma_lanes.o $(BUILD)/ma_raster_table.o $(BUILD)/ma_glas.o $(BUILD)/ma_bank.o $(BUILD)/ma_output.o $(BUILD)/ma_pool.o $(BUILD)/ma_effects.o $(BUILD)/ma_rack.o $(BUILD)/ma_rack_lanes.o $(BUILD)/ma_modbus.o
MA_RUNTIME_OBJS := $(MA_OBJS) $(BUILD)/drive.o
# The voice modules share ma_voice_impl.h; MA_EVIDENCE_OBJS is the same set
# built with -DMA_SOURCE_EVIDENCE (see the evidence rule below).
MA_VOICE_MODULES := ma_voice ma_osc ma_sources ma_filter ma_controls ma_patches ma_lanes ma_raster_table ma_glas
MA_VOICE_OBJS := $(MA_VOICE_MODULES:%=$(BUILD)/%.o)
MA_EVIDENCE_OBJS := $(MA_VOICE_MODULES:%=$(BUILD)/evidence/%.o)
MA_HOST_OBJS := $(BUILD)/ma_midi_map.o $(BUILD)/ma_midi_render.o
MA1_LONG_LISTENING_SOURCE := driver/exhibit_ma_blues.c
MA1_LONG_LISTENING_WAV := $(BUILD)/ma_blade_runner_blues_expanded.wav

all: $(BUILD)/test $(BUILD)/test_hosted $(BUILD)/test_midi_map $(BUILD)/test_ma_architecture $(BUILD)/exhibit_phase $(BUILD)/exhibit_contacts $(BUILD)/exhibit_taper $(BUILD)/exhibit_percussion $(BUILD)/exhibit_scanner $(BUILD)/exhibit_drive $(BUILD)/exhibit_rotary $(BUILD)/exhibit_wear $(BUILD)/exhibit_depth $(BUILD)/exhibit_warmth $(BUILD)/exhibit_viz $(BUILD)/exhibit_ep_voice $(BUILD)/render_midi $(BUILD)/render_ma_architecture $(BUILD)/tw91 $(BUILD)/ep73 $(BUILD)/patchlab $(BUILD)/exhibit_ma_blues $(BUILD)/exhibit_ma_blues_panic $(BUILD)/exhibit_ma_blade_runner_main_titles $(BUILD)/exhibit_ma_eno_ascent_noir $(BUILD)/exhibit_ma_nin_hurt_noir $(BUILD)/exhibit_ma_blues_ma2_full $(BUILD)/exhibit_ma_blade_runner_main_titles_ma2_full $(BUILD)/exhibit_ma_nin_hurt_noir_ma2_full $(BUILD)/exhibit_ma_raster $(BUILD)/exhibit_ma_bcs

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/%.o: src/%.c | $(BUILD)
	$(CC) $(CPPFLAGS) $(CORE_CFLAGS) -c $< -o $@

$(BUILD)/ep_voice.o $(BUILD)/ep_piano.o: $(BUILD)/%.o: src/%.c | $(BUILD)
	$(CC) $(CPPFLAGS) $(CORE_CFLAGS) -c $< -o $@

$(MA_VOICE_OBJS): $(BUILD)/%.o: src/%.c | $(BUILD)
	$(CC) $(CPPFLAGS) $(CORE_CFLAGS) -c $< -o $@

$(BUILD)/ma_bank.o $(BUILD)/ma_output.o $(BUILD)/ma_pool.o $(BUILD)/ma_effects.o $(BUILD)/ma_rack.o $(BUILD)/ma_rack_lanes.o $(BUILD)/ma_modbus.o: $(BUILD)/%.o: src/%.c | $(BUILD)

# MA_SOURCE_EVIDENCE changes the ma_synth layout, so every voice module is
# rebuilt with it into its own object set. Never mix the two sets.
$(BUILD)/evidence:
	mkdir -p $@

$(MA_EVIDENCE_OBJS): $(BUILD)/evidence/%.o: src/%.c | $(BUILD)/evidence
	$(CC) $(CPPFLAGS) $(CORE_CFLAGS) -DMA_SOURCE_EVIDENCE -c $< -o $@

$(BUILD)/wav.o: driver/wav.c | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD)/ma_dark_lead.o: driver/ma_dark_lead.c | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD)/ma_architecture_score.o: driver/ma_architecture_score.c | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD)/ma_architecture_render.o: driver/ma_architecture_render.c | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD)/ma_architecture_cli.o: driver/ma_architecture_cli.c | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD)/host_parse.o: driver/host_parse.c | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD)/ma_patch_file.o: driver/ma_patch_file.c | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD)/smf.o: driver/smf.c | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD)/smf_schedule.o: driver/smf_schedule.c | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD)/ma_midi_map.o: driver/ma_midi_map.c | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD)/ma_midi_render.o: driver/ma_midi_render.c | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD)/live_io.o: driver/live_io.c | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD)/midi_map.o: driver/midi_map.c | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD)/ep_midi_map.o: driver/ep_midi_map.c | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD)/viz.o: driver/viz.c | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

# The core suite is four translation units, compiled one by one so that each
# writes its own dependency file.
CORE_TEST_OBJS := $(patsubst %,$(BUILD)/test-obj/%.o,test test_organ test_ep test_ma)
$(BUILD)/test-obj:
	mkdir -p $@

$(CORE_TEST_OBJS): $(BUILD)/test-obj/%.o: test/%.c | $(BUILD)/test-obj
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD)/test: $(CORE_TEST_OBJS) $(CORE_OBJS) $(EP_OBJS) $(MA_OBJS) | $(BUILD)
	$(CC) $(CFLAGS) $(CORE_TEST_OBJS) $(CORE_OBJS) $(EP_OBJS) $(MA_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

$(BUILD)/test_hosted: test/hosted.c $(BUILD)/wav.o $(BUILD)/smf.o $(BUILD)/host_parse.o $(BUILD)/ma_patch_file.o $(BUILD)/live_io.o $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) test/hosted.c $(BUILD)/wav.o $(BUILD)/smf.o $(BUILD)/host_parse.o $(BUILD)/ma_patch_file.o $(BUILD)/live_io.o $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lasound $(LDLIBS)

$(BUILD)/test_midi_map: test/midi_map.c $(BUILD)/midi_map.o $(BUILD)/ep_midi_map.o $(CORE_OBJS) $(EP_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) test/midi_map.c $(BUILD)/midi_map.o $(BUILD)/ep_midi_map.o $(CORE_OBJS) $(EP_OBJS) $(LDFLAGS) -o $@ $(LDLIBS)

$(BUILD)/test_ma_architecture: test/ma_architecture.c $(BUILD)/ma_architecture_score.o $(BUILD)/ma_architecture_render.o $(BUILD)/ma_architecture_cli.o $(BUILD)/ma_dark_lead.o $(BUILD)/wav.o $(BUILD)/host_parse.o $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) test/ma_architecture.c $(BUILD)/ma_architecture_score.o $(BUILD)/ma_architecture_render.o $(BUILD)/ma_architecture_cli.o $(BUILD)/ma_dark_lead.o $(BUILD)/wav.o $(BUILD)/host_parse.o $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

$(BUILD)/exhibit_phase: driver/exhibit_phase.c $(BUILD)/wav.o $(CORE_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) driver/exhibit_phase.c $(BUILD)/wav.o $(CORE_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

$(BUILD)/exhibit_contacts: driver/exhibit_contacts.c $(BUILD)/wav.o $(CORE_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) driver/exhibit_contacts.c $(BUILD)/wav.o $(CORE_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

$(BUILD)/exhibit_taper: driver/exhibit_taper.c $(BUILD)/wav.o $(CORE_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) driver/exhibit_taper.c $(BUILD)/wav.o $(CORE_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

$(BUILD)/exhibit_percussion: driver/exhibit_percussion.c $(BUILD)/wav.o $(CORE_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) driver/exhibit_percussion.c $(BUILD)/wav.o $(CORE_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

$(BUILD)/exhibit_scanner: driver/exhibit_scanner.c $(BUILD)/wav.o $(CORE_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) driver/exhibit_scanner.c $(BUILD)/wav.o $(CORE_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

$(BUILD)/exhibit_drive: driver/exhibit_drive.c $(BUILD)/wav.o $(CORE_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) driver/exhibit_drive.c $(BUILD)/wav.o $(CORE_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

$(BUILD)/exhibit_rotary: driver/exhibit_rotary.c $(BUILD)/wav.o $(CORE_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) driver/exhibit_rotary.c $(BUILD)/wav.o $(CORE_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

$(BUILD)/exhibit_wear: driver/exhibit_wear.c $(BUILD)/wav.o $(CORE_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) driver/exhibit_wear.c $(BUILD)/wav.o $(CORE_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

$(BUILD)/exhibit_depth: driver/exhibit_depth.c $(BUILD)/wav.o $(CORE_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) driver/exhibit_depth.c $(BUILD)/wav.o $(CORE_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

$(BUILD)/exhibit_warmth: driver/exhibit_warmth.c $(BUILD)/wav.o $(CORE_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) driver/exhibit_warmth.c $(BUILD)/wav.o $(CORE_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

$(BUILD)/exhibit_viz: driver/exhibit_viz.c $(BUILD)/viz.o $(CORE_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) driver/exhibit_viz.c $(BUILD)/viz.o $(CORE_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

$(BUILD)/exhibit_ep_voice: driver/exhibit_ep_voice.c $(BUILD)/wav.o $(EP_OBJS) $(CORE_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) driver/exhibit_ep_voice.c $(BUILD)/wav.o $(EP_OBJS) $(CORE_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

$(BUILD)/render_midi: driver/render_midi.c $(BUILD)/wav.o $(BUILD)/smf.o $(BUILD)/smf_schedule.o $(BUILD)/host_parse.o $(BUILD)/midi_map.o $(BUILD)/ep_midi_map.o $(BUILD)/ma_patch_file.o $(EP_OBJS) $(CORE_OBJS) $(MA_OBJS) $(MA_HOST_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/wav.o $(BUILD)/smf.o $(BUILD)/smf_schedule.o $(BUILD)/host_parse.o $(BUILD)/midi_map.o $(BUILD)/ep_midi_map.o $(BUILD)/ma_patch_file.o $(EP_OBJS) $(CORE_OBJS) $(MA_OBJS) $(MA_HOST_OBJS) $(LDFLAGS) -o $@ $(LDLIBS)

$(BUILD)/render_ma_architecture: driver/render_ma_architecture.c $(BUILD)/ma_architecture_score.o $(BUILD)/ma_architecture_render.o $(BUILD)/ma_architecture_cli.o $(BUILD)/ma_dark_lead.o $(BUILD)/wav.o $(BUILD)/host_parse.o $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) driver/render_ma_architecture.c $(BUILD)/ma_architecture_score.o $(BUILD)/ma_architecture_render.o $(BUILD)/ma_architecture_cli.o $(BUILD)/ma_dark_lead.o $(BUILD)/wav.o $(BUILD)/host_parse.o $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

$(BUILD)/tw91: driver/main.c $(BUILD)/live_io.o $(BUILD)/host_parse.o $(BUILD)/midi_map.o $(CORE_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) driver/main.c $(BUILD)/live_io.o $(BUILD)/host_parse.o $(BUILD)/midi_map.o $(CORE_OBJS) $(LDFLAGS) -o $@ -lasound $(LDLIBS)

$(BUILD)/ep73: driver/ep73.c $(BUILD)/live_io.o $(BUILD)/host_parse.o $(BUILD)/ep_midi_map.o $(EP_OBJS) $(CORE_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) driver/ep73.c $(BUILD)/live_io.o $(BUILD)/host_parse.o $(BUILD)/ep_midi_map.o $(EP_OBJS) $(CORE_OBJS) $(LDFLAGS) -o $@ -lasound $(LDLIBS)

$(BUILD)/patchlab: driver/ma_patchlab.c $(BUILD)/ma_patch_file.o $(BUILD)/live_io.o $(BUILD)/host_parse.o $(BUILD)/wav.o $(BUILD)/midi.o $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) driver/ma_patchlab.c $(BUILD)/ma_patch_file.o $(BUILD)/live_io.o $(BUILD)/host_parse.o $(BUILD)/wav.o $(BUILD)/midi.o $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lasound -lm $(LDLIBS)

$(BUILD)/fuzz_smf: test/fuzz_smf.c driver/smf.c | $(BUILD)
	$(FUZZ_CC) -std=c23 -O1 -g -fsanitize=fuzzer,address,undefined test/fuzz_smf.c driver/smf.c -o $@

$(BUILD)/derive_ma_constants: driver/derive_ma_constants.c | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) driver/derive_ma_constants.c $(LDFLAGS) -o $@ -lm $(LDLIBS)

$(BUILD)/exhibit_ma_osc: driver/exhibit_ma_osc.c $(MA_EVIDENCE_OBJS) $(BUILD)/drive.o | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -DMA_SOURCE_EVIDENCE driver/exhibit_ma_osc.c $(MA_EVIDENCE_OBJS) $(BUILD)/drive.o $(LDFLAGS) -o $@ -lm $(LDLIBS)

# The MA oscillator alone, for the SPICE oscillator study (driver/spice/vco/README.md).
# By hand, like the other SPICE references; never a build dependency.
$(BUILD)/vco_ma_ref: driver/spice/vco/ma_ref.c $(MA_EVIDENCE_OBJS) $(BUILD)/drive.o | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -DMA_SOURCE_EVIDENCE driver/spice/vco/ma_ref.c $(MA_EVIDENCE_OBJS) $(BUILD)/drive.o $(LDFLAGS) -o $@ -lm $(LDLIBS)

$(BUILD)/exhibit_ma_voice: driver/exhibit_ma_voice.c $(BUILD)/wav.o $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) driver/exhibit_ma_voice.c $(BUILD)/wav.o $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

$(BUILD)/exhibit_ma_identity: driver/exhibit_ma_identity.c $(BUILD)/wav.o $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) driver/exhibit_ma_identity.c $(BUILD)/wav.o $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

$(BUILD)/exhibit_ma_patches: driver/exhibit_ma_patches.c $(BUILD)/wav.o $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) driver/exhibit_ma_patches.c $(BUILD)/wav.o $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

$(BUILD)/exhibit_ma_blues: driver/exhibit_ma_blues.c $(BUILD)/ma_dark_lead.o $(BUILD)/wav.o $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) driver/exhibit_ma_blues.c $(BUILD)/ma_dark_lead.o $(BUILD)/wav.o $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

$(BUILD)/exhibit_ma_blues_panic: driver/exhibit_ma_blues_panic.c $(BUILD)/ma_dark_lead.o $(BUILD)/wav.o $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) driver/exhibit_ma_blues_panic.c $(BUILD)/ma_dark_lead.o $(BUILD)/wav.o $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

$(BUILD)/exhibit_ma_blade_runner_main_titles: driver/exhibit_ma_blade_runner_main_titles.c $(BUILD)/wav.o $(BUILD)/smf.o $(BUILD)/host_parse.o $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) driver/exhibit_ma_blade_runner_main_titles.c $(BUILD)/wav.o $(BUILD)/smf.o $(BUILD)/host_parse.o $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

$(BUILD)/exhibit_ma_eno_ascent_noir: driver/exhibit_ma_eno_ascent_noir.c $(BUILD)/ma_dark_lead.o $(BUILD)/wav.o $(BUILD)/smf.o $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) driver/exhibit_ma_eno_ascent_noir.c $(BUILD)/ma_dark_lead.o $(BUILD)/wav.o $(BUILD)/smf.o $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

$(BUILD)/exhibit_ma_nin_hurt_noir: driver/exhibit_ma_nin_hurt_noir.c $(BUILD)/wav.o $(BUILD)/smf.o $(BUILD)/host_parse.o $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) driver/exhibit_ma_nin_hurt_noir.c $(BUILD)/wav.o $(BUILD)/smf.o $(BUILD)/host_parse.o $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

$(BUILD)/exhibit_ma_blues_ma2_full: driver/exhibit_ma_blues_ma2_full.c $(BUILD)/ma_dark_lead.o $(BUILD)/wav.o $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) driver/exhibit_ma_blues_ma2_full.c $(BUILD)/ma_dark_lead.o $(BUILD)/wav.o $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

$(BUILD)/exhibit_ma_blade_runner_main_titles_ma2_full: driver/exhibit_ma_blade_runner_main_titles_ma2_full.c $(BUILD)/wav.o $(BUILD)/smf.o $(BUILD)/host_parse.o $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) driver/exhibit_ma_blade_runner_main_titles_ma2_full.c $(BUILD)/wav.o $(BUILD)/smf.o $(BUILD)/host_parse.o $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

$(BUILD)/exhibit_ma_nin_hurt_noir_ma2_full: driver/exhibit_ma_nin_hurt_noir_ma2_full.c $(BUILD)/wav.o $(BUILD)/smf.o $(BUILD)/host_parse.o $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) driver/exhibit_ma_nin_hurt_noir_ma2_full.c $(BUILD)/wav.o $(BUILD)/smf.o $(BUILD)/host_parse.o $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

$(BUILD)/exhibit_ma_hurt_organ: driver/exhibit_ma_hurt_organ.c $(BUILD)/wav.o $(BUILD)/smf.o $(BUILD)/host_parse.o $(MA_OBJS) $(CORE_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/wav.o $(BUILD)/smf.o $(BUILD)/host_parse.o $(MA_OBJS) $(CORE_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

.PHONY: audition-ma-hurt-organ
all: $(BUILD)/exhibit_ma_hurt_organ
audition-ma-hurt-organ: $(BUILD)/exhibit_ma_hurt_organ
	./$(BUILD)/exhibit_ma_hurt_organ

$(BUILD)/exhibit_organ_hurt: driver/exhibit_organ_hurt.c $(BUILD)/wav.o $(BUILD)/smf.o $(BUILD)/host_parse.o $(CORE_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/wav.o $(BUILD)/smf.o $(BUILD)/host_parse.o $(CORE_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

.PHONY: audition-organ-hurt
all: $(BUILD)/exhibit_organ_hurt
audition-organ-hurt: $(BUILD)/exhibit_organ_hurt
	./$(BUILD)/exhibit_organ_hurt

$(BUILD)/exhibit_ma_chopin: driver/exhibit_ma_chopin.c $(BUILD)/wav.o $(BUILD)/smf.o $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/wav.o $(BUILD)/smf.o $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

all: $(BUILD)/exhibit_ma_chopin
.PHONY: check-ma-chopin audition-ma-chopin
check-ma-chopin: $(BUILD)/exhibit_ma_chopin
	./$(BUILD)/exhibit_ma_chopin --check
audition-ma-chopin: $(BUILD)/exhibit_ma_chopin
	./$(BUILD)/exhibit_ma_chopin --render -o $(BUILD)/ma_chopin_op28_4

$(BUILD)/exhibit_ma_raster: driver/exhibit_ma_raster.c $(BUILD)/wav.o $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) driver/exhibit_ma_raster.c $(BUILD)/wav.o $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

$(BUILD)/exhibit_ma_bcs: driver/exhibit_ma_bcs.c $(BUILD)/wav.o $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) driver/exhibit_ma_bcs.c $(BUILD)/wav.o $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

$(BUILD)/exhibit_ma_output: driver/exhibit_ma_output.c $(BUILD)/wav.o $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) driver/exhibit_ma_output.c $(BUILD)/wav.o $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

$(BUILD)/bench_ma: driver/bench_ma.c $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) driver/bench_ma.c $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ $(LDLIBS)

.PHONY: bench-ma
bench-ma: $(BUILD)/bench_ma
	$(BUILD)/bench_ma

# ORG-PERF (docs/organ-perf-plan.md): organ chain cost per 128-frame block.
$(BUILD)/bench_organ: driver/bench_organ.c $(CORE_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) driver/bench_organ.c $(CORE_OBJS) $(LDFLAGS) -o $@ $(LDLIBS)

.PHONY: bench-organ
all: $(BUILD)/bench_organ
bench-organ: $(BUILD)/bench_organ
	$(BUILD)/bench_organ

$(BUILD)/exhibit_ma_character: driver/exhibit_ma_character.c $(BUILD)/wav.o $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) driver/exhibit_ma_character.c $(BUILD)/wav.o $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

.PHONY: audition-ma2-4
audition-ma2-4: $(BUILD)/exhibit_ma_character
	$(BUILD)/exhibit_ma_character

$(BUILD)/exhibit_ma_stereo: driver/exhibit_ma_stereo.c $(BUILD)/wav.o $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) driver/exhibit_ma_stereo.c $(BUILD)/wav.o $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

.PHONY: audition-ma2-5
audition-ma2-5: $(BUILD)/exhibit_ma_stereo
	$(BUILD)/exhibit_ma_stereo

check-core-symbols: $(CORE_OBJS) $(EP_OBJS) $(MA_OBJS)
	sh test/check_core_symbols.sh "$(CC) $(AUDIT_LDFLAGS)" "$(BUILD)/core-combined.o" $(CORE_OBJS) $(EP_OBJS) $(MA_OBJS)

$(BUILD)/test_ma_character: test/ma_character.c $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) test/ma_character.c $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

$(BUILD)/test_ma_stereo: test/ma_stereo.c $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) test/ma_stereo.c $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

test: $(BUILD)/test $(BUILD)/test_hosted $(BUILD)/test_midi_map $(BUILD)/test_ma_architecture $(BUILD)/test_ma_character $(BUILD)/test_ma_stereo $(BUILD)/test_ma_pool $(TEST_EXTRA)
	$(BUILD)/test
	$(BUILD)/test_hosted
	$(BUILD)/test_midi_map
	$(BUILD)/test_ma_architecture
	$(BUILD)/test_ma_character
	$(BUILD)/test_ma_stereo
	$(BUILD)/test_ma_pool
	$(BUILD)/test_ma3_midi
	$(BUILD)/test_ma_effects
	$(BUILD)/test_ma_rack
	$(BUILD)/test_ma_modbus
	$(BUILD)/test_ma_pool_parallel
	python3 test/ma3_cli.py $(BUILD)/render_midi $(BUILD)/test_ma3_midi

test-clang:
	$(MAKE) BUILD=build/clang CC=clang test

sanitize:
	ASAN_OPTIONS=detect_leaks=0 $(MAKE) BUILD=build/sanitize CC=clang LTO=0 TEST_EXTRA= CFLAGS='-std=c23 -O1 -g -Wall -Wextra -Wpedantic -ffp-contract=off -fsanitize=address,undefined,float-cast-overflow -fno-omit-frame-pointer' LDFLAGS='-fsanitize=address,undefined,float-cast-overflow' test

analyze:
	$(MAKE) BUILD=build/analyze CC=gcc LTO=0 CFLAGS='-std=c23 -O1 -g -Wall -Wextra -Wpedantic -ffp-contract=off -fanalyzer' all

fuzz-smf: $(BUILD)/fuzz_smf renders/ep73-d5.mid
	ASAN_OPTIONS=detect_leaks=0 $(BUILD)/fuzz_smf \
		-seed_inputs=renders/ep73-d5.mid -runs=1000

# MA0 development tool. Its reviewed output is pasted into the constants
# contract; neither the core build nor make test generates source code.
derive-ma-constants: $(BUILD)/derive_ma_constants
	./$(BUILD)/derive_ma_constants

exhibit-ma1-osc: $(BUILD)/exhibit_ma_osc
	./$(BUILD)/exhibit_ma_osc

# The MA1 listening arm deliberately reuses the longer Blues study.  It does
# not render implicitly: audition-ma-blues is the explicit regeneration step.
exhibit-ma1: $(BUILD)/exhibit_ma_blues $(MA1_LONG_LISTENING_SOURCE)
	test -f $(MA1_LONG_LISTENING_WAV)
	sha256sum $(MA1_LONG_LISTENING_SOURCE) $(MA1_LONG_LISTENING_WAV)

audition-ma1-5: $(BUILD)/exhibit_ma_voice
	./$(BUILD)/exhibit_ma_voice

audition-ma1-6: $(BUILD)/exhibit_ma_identity
	./$(BUILD)/exhibit_ma_identity

audition-ma1-6p: $(BUILD)/exhibit_ma_patches
	./$(BUILD)/exhibit_ma_patches

audition-ma1-6r: $(BUILD)/patchlab $(BUILD)/exhibit_ma_patches
	./$(BUILD)/exhibit_ma_patches
	./$(BUILD)/patchlab --render Tepih $(BUILD)/ma1-6r_patchlab_tepih.wav
	./$(BUILD)/patchlab --render Lead $(BUILD)/ma1-6r_patchlab_lead.wav
	./$(BUILD)/patchlab --render Dubina $(BUILD)/ma1-6r_patchlab_dubina.wav

audition-ma-blues: $(BUILD)/exhibit_ma_blues
	./$(BUILD)/exhibit_ma_blues

audition-ma-blues-panic: $(BUILD)/exhibit_ma_blues_panic
	./$(BUILD)/exhibit_ma_blues_panic

exhibit-ma-blade-runner-main-titles: $(BUILD)/exhibit_ma_blade_runner_main_titles
	./$(BUILD)/exhibit_ma_blade_runner_main_titles

audition-ma-eno-ascent-noir: $(BUILD)/exhibit_ma_eno_ascent_noir
	./$(BUILD)/exhibit_ma_eno_ascent_noir

audition-ma-nin-hurt-noir: $(BUILD)/exhibit_ma_nin_hurt_noir
	./$(BUILD)/exhibit_ma_nin_hurt_noir -d 180 -o $(BUILD)/ma_nin_hurt_noir_180s.wav

audition-ma-blues-ma2-full: $(BUILD)/exhibit_ma_blues_ma2_full
	./$(BUILD)/exhibit_ma_blues_ma2_full

audition-ma-blade-runner-main-titles-ma2-full: $(BUILD)/exhibit_ma_blade_runner_main_titles_ma2_full
	./$(BUILD)/exhibit_ma_blade_runner_main_titles_ma2_full

audition-ma-nin-hurt-noir-ma2-full: $(BUILD)/exhibit_ma_nin_hurt_noir_ma2_full
	./$(BUILD)/exhibit_ma_nin_hurt_noir_ma2_full -d 253 -o $(BUILD)/ma_nin_hurt_noir_ma2_full.wav

audition-ma2-dig: $(BUILD)/exhibit_ma_raster
	./$(BUILD)/exhibit_ma_raster

audition-ma2-bcs: $(BUILD)/exhibit_ma_bcs
	./$(BUILD)/exhibit_ma_bcs

audition-ma-architecture-preview: $(BUILD)/render_ma_architecture
	./$(BUILD)/render_ma_architecture -d 180 -o $(BUILD)/mamut_architecture_180s.wav

audition-ma-architecture: $(BUILD)/render_ma_architecture
	./$(BUILD)/render_ma_architecture -o $(BUILD)/mamut_architecture_v1.wav

audition-ma1-7: $(BUILD)/exhibit_ma_output
	./$(BUILD)/exhibit_ma_output

exhibit: $(BUILD)/exhibit_phase $(BUILD)/exhibit_contacts $(BUILD)/exhibit_taper $(BUILD)/exhibit_percussion $(BUILD)/exhibit_scanner $(BUILD)/exhibit_drive $(BUILD)/exhibit_rotary $(BUILD)/exhibit_wear $(BUILD)/exhibit_depth $(BUILD)/exhibit_ep_voice
	./$(BUILD)/exhibit_phase
	./$(BUILD)/exhibit_contacts
	./$(BUILD)/exhibit_taper
	./$(BUILD)/exhibit_percussion
	./$(BUILD)/exhibit_scanner
	./$(BUILD)/exhibit_drive
	./$(BUILD)/exhibit_rotary
	./$(BUILD)/exhibit_wear
	./$(BUILD)/exhibit_depth
	./$(BUILD)/exhibit_ep_voice

# Dev-side warmth referee (docs/warmth-evidence.md). ngspice is never a
# build dependency: warmth-ref is run by hand when recalibrating, and
# warmth only reads whatever sweep files a prior warmth-ref left behind.
warmth-ref:
	@command -v ngspice >/dev/null || { echo "ngspice not installed; the reference sweep is optional dev tooling"; exit 1; }
	mkdir -p $(BUILD)/spice
	ngspice -b driver/spice/stage1.cir -o $(BUILD)/spice/run.log
	ngspice -b driver/spice/curve.cir -o $(BUILD)/spice/curve.log

# Circuit-true full AO-28 preamplifier sweep (docs/ao28-netlist.md). Reads
# the real schematic values; heavier and slower than stage1. Same optional,
# by-hand posture -- never a build dependency.
ao28-ref:
	@command -v ngspice >/dev/null || { echo "ngspice not installed; the AO-28 sweep is optional dev tooling"; exit 1; }
	mkdir -p $(BUILD)/spice
	ngspice -b driver/spice/ao28.cir -o $(BUILD)/spice/ao28.log

warmth: $(BUILD)/exhibit_warmth
	./$(BUILD)/exhibit_warmth
	@echo
	./$(BUILD)/exhibit_warmth onset-c 0.5
	@echo
	@echo "  spice reference sweep (stage1.cir; source amplitude in volts):"
	@echo "       f0   amp      gain   h2/h1    h3/h1    h4/h1    h5/h1     thd%   vk_mean   vg_mean"
	@for a in 0.02 0.05 0.1 0.15 0.2 0.3 0.5 0.7 1.0 1.5 2.0 3.0; do ./$(BUILD)/exhibit_warmth spice $(BUILD)/spice/lvl_240_$$a.txt 240 $$a; done
	./$(BUILD)/exhibit_warmth spice $(BUILD)/spice/freq_120.txt 120 0.3
	./$(BUILD)/exhibit_warmth spice $(BUILD)/spice/freq_480.txt 480 0.3
	@echo
	./$(BUILD)/exhibit_warmth spice-onset $(BUILD)/spice/onset_240_0.5.txt 240 0.5

# Engine state as pictures (docs/viz-evidence.md). The PNGs are checked-in
# evidence, so they land in docs/viz/, not build/.
viz: $(BUILD)/exhibit_viz
	mkdir -p docs/viz
	./$(BUILD)/exhibit_viz

clean:
	rm -rf $(BUILD)

.PHONY: all test test-clang sanitize analyze fuzz-smf derive-ma-constants exhibit-ma1 exhibit-ma1-osc audition-ma1-5 audition-ma1-6 audition-ma1-6p audition-ma1-6r audition-ma1-7 audition-ma-blues audition-ma-blues-panic exhibit-ma-blade-runner-main-titles audition-ma-eno-ascent-noir audition-ma-nin-hurt-noir audition-ma-blues-ma2-full audition-ma-blade-runner-main-titles-ma2-full audition-ma-nin-hurt-noir-ma2-full audition-ma2-dig audition-ma2-bcs audition-ma-architecture-preview audition-ma-architecture check-core-symbols exhibit warmth warmth-ref ao28-ref viz clean

$(BUILD)/test_ma_pool: test/ma_pool.c $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)


$(BUILD)/bench_ma_pool: driver/bench_ma_pool.c $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

$(BUILD)/bench_ma3_perf: driver/bench_ma3_perf.c $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)
.PHONY: bench-ma3-perf check-ma3-perf
$(BUILD)/dump_ma_pcm: driver/dump_ma_pcm.c $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)
.PHONY: dump-ma-pcm
# Raw float PCM matrix for arithmetic A/B work; compare with driver/pcm_diff.py.
dump-ma-pcm: $(BUILD)/dump_ma_pcm
	mkdir -p $(BUILD)/ma-pcm
	$(BUILD)/dump_ma_pcm $(BUILD)/ma-pcm
bench-ma3-perf: $(BUILD)/bench_ma3_perf
	$(BUILD)/bench_ma3_perf --run

check-ma3-perf: $(BUILD)/bench_ma3_perf
	python3 test/ma3_perf_cli.py $(BUILD)/bench_ma3_perf
test: check-ma3-perf

$(BUILD)/test_ma_source_frame: test/ma_source_frame.c $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)
.PHONY: check-ma3-opt1
check-ma3-opt1: $(BUILD)/test_ma_source_frame
	$(BUILD)/test_ma_source_frame
test: check-ma3-opt1

$(BUILD)/test_ma_waveforms: test/ma_waveforms.c $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)
.PHONY: check-ma3-opt2
check-ma3-opt2: $(BUILD)/test_ma_waveforms
	$(BUILD)/test_ma_waveforms
test: check-ma3-opt2

$(BUILD)/test_ma_fir: test/ma_fir.c $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)
.PHONY: check-ma3-opt4
check-ma3-opt4: $(BUILD)/test_ma_fir
	$(BUILD)/test_ma_fir
test: check-ma3-opt4

# Hard-sync step and triangle integrator (docs/ma-source-fix-20261110.md).
$(BUILD)/test_ma_sync: test/ma_sync.c $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)
.PHONY: check-ma-sync
check-ma-sync: $(BUILD)/test_ma_sync
	$(BUILD)/test_ma_sync
test: check-ma-sync

$(BUILD)/test_ma_bcs_lanes: test/ma_bcs_lanes.c $(filter-out $(BUILD)/ma_lanes.o,$(MA_RUNTIME_OBJS)) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(filter-out $(BUILD)/ma_lanes.o,$(MA_RUNTIME_OBJS)) $(LDFLAGS) -o $@ -lm $(LDLIBS)
.PHONY: check-ma-bcs-lanes
check-ma-bcs-lanes: $(BUILD)/test_ma_bcs_lanes
	$(BUILD)/test_ma_bcs_lanes
test: check-ma-bcs-lanes

$(BUILD)/test_ma_front_lanes: test/ma_front_lanes.c $(filter-out $(BUILD)/ma_lanes.o,$(MA_RUNTIME_OBJS)) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(filter-out $(BUILD)/ma_lanes.o,$(MA_RUNTIME_OBJS)) $(LDFLAGS) -o $@ -lm $(LDLIBS)
.PHONY: check-ma-front-lanes
check-ma-front-lanes: $(BUILD)/test_ma_front_lanes
	$(BUILD)/test_ma_front_lanes
test: check-ma-front-lanes

$(BUILD)/test_ma_raster_lanes: test/ma_raster_lanes.c $(filter-out $(BUILD)/ma_lanes.o,$(MA_RUNTIME_OBJS)) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(filter-out $(BUILD)/ma_lanes.o,$(MA_RUNTIME_OBJS)) $(LDFLAGS) -o $@ -lm $(LDLIBS)
.PHONY: check-ma-raster-lanes
check-ma-raster-lanes: $(BUILD)/test_ma_raster_lanes
	$(BUILD)/test_ma_raster_lanes
test: check-ma-raster-lanes

# Glas gate: formant bank, Orbita formants, formant grains (ma-constants 10C).
$(BUILD)/test_ma_glas: test/ma_glas.c $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)
.PHONY: check-ma-glas
check-ma-glas: $(BUILD)/test_ma_glas
	$(BUILD)/test_ma_glas
test: check-ma-glas

# MA3-PERF PMU probe: cache, branch and FP-assist counts per render block.
$(BUILD)/probe_ma3_pmu: driver/probe_ma3_pmu.c $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)
# MA3-PERF stage probe: TSC per vector-render stage (white-box ma_voice/ma_lanes/ma_pool).
$(BUILD)/probe_ma3_stages: driver/probe_ma3_stages.c src/ma_voice.c src/ma_lanes.c src/ma_pool.c $(filter-out $(BUILD)/ma_voice.o $(BUILD)/ma_lanes.o $(BUILD)/ma_pool.o,$(MA_RUNTIME_OBJS)) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(filter-out $(BUILD)/ma_voice.o $(BUILD)/ma_lanes.o $(BUILD)/ma_pool.o,$(MA_RUNTIME_OBJS)) $(LDFLAGS) -o $@ -lm $(LDLIBS)

# Orbita offline spike (post-MA5 candidate, docs/ma-orbita-spike-20261107.md).
# Hosted only, not part of `test`; the core is linked through its public API.
$(BUILD)/ma_orbita.o: driver/ma_orbita.c | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
$(BUILD)/spike_ma_orbita: driver/spike_ma_orbita.c $(BUILD)/ma_orbita.o $(BUILD)/wav.o $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/ma_orbita.o $(BUILD)/wav.o $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)
.PHONY: spike-ma-orbita audition-ma-orbita
spike-ma-orbita: $(BUILD)/spike_ma_orbita
	$(BUILD)/spike_ma_orbita --check
audition-ma-orbita: $(BUILD)/spike_ma_orbita
	$(BUILD)/spike_ma_orbita --render -o $(BUILD)/ma-orbita-spike-20261107

$(BUILD)/exhibit_ma_pool: driver/exhibit_ma_pool.c $(BUILD)/wav.o $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/wav.o $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

.PHONY: prepare-ma2-7 bench-ma-pool audition-ma2-7
prepare-ma2-7: $(BUILD)/bench_ma_pool $(BUILD)/exhibit_ma_pool $(BUILD)/test_ma_pool
bench-ma-pool: $(BUILD)/bench_ma_pool
	$(BUILD)/bench_ma_pool --run
audition-ma2-7: $(BUILD)/exhibit_ma_pool
	$(BUILD)/exhibit_ma_pool --render $(BUILD)/ma2-7

$(BUILD)/test_ma3_midi: test/ma3_midi.c $(MA_HOST_OBJS) $(MA_RUNTIME_OBJS) $(BUILD)/midi.o $(BUILD)/smf.o $(BUILD)/smf_schedule.o $(BUILD)/host_parse.o | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(MA_HOST_OBJS) $(MA_RUNTIME_OBJS) $(BUILD)/midi.o $(BUILD)/smf.o $(BUILD)/smf_schedule.o $(BUILD)/host_parse.o $(LDFLAGS) -o $@ -lm $(LDLIBS)

test: $(BUILD)/test_ma3_midi $(BUILD)/render_midi
test: $(BUILD)/test_ma_effects
$(BUILD)/test_ma_effects: test/ma_effects.c $(MA_HOST_OBJS) $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(MA_HOST_OBJS) $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)

.PHONY: check-ma3-2
check-ma3-2: $(BUILD)/test_ma_effects $(BUILD)/render_midi $(BUILD)/test_ma3_midi
	$(BUILD)/test_ma_effects
	python3 test/ma3_cli.py $(BUILD)/render_midi $(BUILD)/test_ma3_midi

$(BUILD)/exhibit_ma_effects: driver/exhibit_ma_effects.c $(MA_RUNTIME_OBJS) $(BUILD)/wav.o | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(MA_RUNTIME_OBJS) $(BUILD)/wav.o $(LDFLAGS) -o $@ -lm $(LDLIBS)
.PHONY: audition-ma3-2
audition-ma3-2: $(BUILD)/exhibit_ma_effects
	$(BUILD)/exhibit_ma_effects --render $(BUILD)/ma3-2

$(BUILD)/ma3_show.o: driver/ma3_show.c | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
$(BUILD)/exhibit_ma3_blues: driver/exhibit_ma3_blues.c $(BUILD)/ma3_show.o $(BUILD)/ma_dark_lead.o $(BUILD)/host_parse.o $(BUILD)/wav.o $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/ma3_show.o $(BUILD)/ma_dark_lead.o $(BUILD)/host_parse.o $(BUILD)/wav.o $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)
$(BUILD)/exhibit_ma3_hurt: driver/exhibit_ma3_hurt.c $(BUILD)/ma3_show.o $(BUILD)/ma_dark_lead.o $(BUILD)/host_parse.o $(BUILD)/smf.o $(BUILD)/wav.o $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/ma3_show.o $(BUILD)/ma_dark_lead.o $(BUILD)/host_parse.o $(BUILD)/smf.o $(BUILD)/wav.o $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)
$(BUILD)/exhibit_ma3_hurt_orbita: driver/exhibit_ma3_hurt_orbita.c $(BUILD)/ma_orbita.o $(BUILD)/ma3_show.o $(BUILD)/ma_dark_lead.o $(BUILD)/host_parse.o $(BUILD)/smf.o $(BUILD)/wav.o $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/ma_orbita.o $(BUILD)/ma3_show.o $(BUILD)/ma_dark_lead.o $(BUILD)/host_parse.o $(BUILD)/smf.o $(BUILD)/wav.o $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)
.PHONY: check-ma3-hurt-orbita audition-ma3-hurt-orbita
check-ma3-hurt-orbita: $(BUILD)/exhibit_ma3_hurt_orbita
	$(BUILD)/exhibit_ma3_hurt_orbita --check
audition-ma3-hurt-orbita: $(BUILD)/exhibit_ma3_hurt_orbita
	mkdir -p $(BUILD)/ma3-hurt-orbita
	$(BUILD)/exhibit_ma3_hurt_orbita --render $(BUILD)/ma3-hurt-orbita/hurt_orbita
$(BUILD)/exhibit_ma3_hurt_industrial: driver/exhibit_ma3_hurt_industrial.c $(BUILD)/ma_orbita.o $(BUILD)/ma3_show.o $(BUILD)/ma_dark_lead.o $(BUILD)/host_parse.o $(BUILD)/smf.o $(BUILD)/wav.o $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/ma_orbita.o $(BUILD)/ma3_show.o $(BUILD)/ma_dark_lead.o $(BUILD)/host_parse.o $(BUILD)/smf.o $(BUILD)/wav.o $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)
.PHONY: check-ma3-hurt-industrial audition-ma3-hurt-industrial
check-ma3-hurt-industrial: $(BUILD)/exhibit_ma3_hurt_industrial
	$(BUILD)/exhibit_ma3_hurt_industrial --check
audition-ma3-hurt-industrial: $(BUILD)/exhibit_ma3_hurt_industrial
	mkdir -p $(BUILD)/ma3-hurt-industrial
	$(BUILD)/exhibit_ma3_hurt_industrial --render $(BUILD)/ma3-hurt-industrial/hurt_industrial
$(BUILD)/exhibit_ma3_mourning_palace: driver/exhibit_ma3_mourning_palace.c $(BUILD)/ma3_show.o $(BUILD)/ma_dark_lead.o $(BUILD)/host_parse.o $(BUILD)/smf.o $(BUILD)/wav.o $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/ma3_show.o $(BUILD)/ma_dark_lead.o $(BUILD)/host_parse.o $(BUILD)/smf.o $(BUILD)/wav.o $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)
.PHONY: check-ma3-mourning-palace audition-ma3-mourning-palace
check-ma3-mourning-palace: $(BUILD)/exhibit_ma3_mourning_palace
	$(BUILD)/exhibit_ma3_mourning_palace --check
audition-ma3-mourning-palace: $(BUILD)/exhibit_ma3_mourning_palace
	mkdir -p $(BUILD)/ma3-mourning-palace
	$(BUILD)/exhibit_ma3_mourning_palace --render $(BUILD)/ma3-mourning-palace/mourning_palace
$(BUILD)/exhibit_ma3_progenies: driver/exhibit_ma3_progenies.c $(BUILD)/ma3_show.o $(BUILD)/ma_dark_lead.o $(BUILD)/host_parse.o $(BUILD)/smf.o $(BUILD)/wav.o $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/ma3_show.o $(BUILD)/ma_dark_lead.o $(BUILD)/host_parse.o $(BUILD)/smf.o $(BUILD)/wav.o $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)
.PHONY: check-ma3-progenies audition-ma3-progenies
check-ma3-progenies: $(BUILD)/exhibit_ma3_progenies
	$(BUILD)/exhibit_ma3_progenies --check
audition-ma3-progenies: $(BUILD)/exhibit_ma3_progenies
	mkdir -p $(BUILD)/ma3-progenies
	$(BUILD)/exhibit_ma3_progenies --render $(BUILD)/ma3-progenies/progenies
$(BUILD)/exhibit_ma3_spellbound: driver/exhibit_ma3_spellbound.c $(BUILD)/ma3_show.o $(BUILD)/ma_dark_lead.o $(BUILD)/host_parse.o $(BUILD)/smf.o $(BUILD)/wav.o $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/ma3_show.o $(BUILD)/ma_dark_lead.o $(BUILD)/host_parse.o $(BUILD)/smf.o $(BUILD)/wav.o $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)
.PHONY: check-ma3-spellbound audition-ma3-spellbound
check-ma3-spellbound: $(BUILD)/exhibit_ma3_spellbound
	$(BUILD)/exhibit_ma3_spellbound --check
audition-ma3-spellbound: $(BUILD)/exhibit_ma3_spellbound
	mkdir -p $(BUILD)/ma3-spellbound
	$(BUILD)/exhibit_ma3_spellbound --render $(BUILD)/ma3-spellbound/spellbound
$(BUILD)/exhibit_ma3_masses: driver/exhibit_ma3_masses.c $(BUILD)/ma3_show.o $(BUILD)/ma_dark_lead.o $(BUILD)/host_parse.o $(BUILD)/smf.o $(BUILD)/wav.o $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/ma3_show.o $(BUILD)/ma_dark_lead.o $(BUILD)/host_parse.o $(BUILD)/smf.o $(BUILD)/wav.o $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)
.PHONY: check-ma3-masses audition-ma3-masses
check-ma3-masses: $(BUILD)/exhibit_ma3_masses
	$(BUILD)/exhibit_ma3_masses --check
audition-ma3-masses: $(BUILD)/exhibit_ma3_masses
	mkdir -p $(BUILD)/ma3-masses
	$(BUILD)/exhibit_ma3_masses --render $(BUILD)/ma3-masses/masses
$(BUILD)/exhibit_ma3_cry_of_mankind: driver/exhibit_ma3_cry_of_mankind.c $(BUILD)/ma3_show.o $(BUILD)/ma_dark_lead.o $(BUILD)/host_parse.o $(BUILD)/smf.o $(BUILD)/wav.o $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/ma3_show.o $(BUILD)/ma_dark_lead.o $(BUILD)/host_parse.o $(BUILD)/smf.o $(BUILD)/wav.o $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)
.PHONY: check-ma3-cry-of-mankind audition-ma3-cry-of-mankind
check-ma3-cry-of-mankind: $(BUILD)/exhibit_ma3_cry_of_mankind
	$(BUILD)/exhibit_ma3_cry_of_mankind --check
audition-ma3-cry-of-mankind: $(BUILD)/exhibit_ma3_cry_of_mankind
	mkdir -p $(BUILD)/ma3-cry-of-mankind
	$(BUILD)/exhibit_ma3_cry_of_mankind --render $(BUILD)/ma3-cry-of-mankind/cry_of_mankind
$(BUILD)/exhibit_ma3_orion: driver/exhibit_ma3_orion.c $(BUILD)/ma3_show.o $(BUILD)/ma_dark_lead.o $(BUILD)/host_parse.o $(BUILD)/smf.o $(BUILD)/wav.o $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/ma3_show.o $(BUILD)/ma_dark_lead.o $(BUILD)/host_parse.o $(BUILD)/smf.o $(BUILD)/wav.o $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)
.PHONY: check-ma3-orion audition-ma3-orion
check-ma3-orion: $(BUILD)/exhibit_ma3_orion
	$(BUILD)/exhibit_ma3_orion --check
audition-ma3-orion: $(BUILD)/exhibit_ma3_orion
	mkdir -p $(BUILD)/ma3-orion
	$(BUILD)/exhibit_ma3_orion --render $(BUILD)/ma3-orion/orion
.PHONY: check-ma3-shows audition-ma3-blues audition-ma3-hurt
check-ma3-shows: $(BUILD)/exhibit_ma3_blues $(BUILD)/exhibit_ma3_hurt
	$(BUILD)/exhibit_ma3_blues --check
	$(BUILD)/exhibit_ma3_hurt --check
audition-ma3-blues: $(BUILD)/exhibit_ma3_blues
	$(BUILD)/exhibit_ma3_blues --render $(BUILD)/ma3_blade_runner_blues
audition-ma3-hurt: $(BUILD)/exhibit_ma3_hurt
	$(BUILD)/exhibit_ma3_hurt --render $(BUILD)/ma3_hurt
.PHONY: check-ma3-1
check-ma3-1: $(BUILD)/test_ma3_midi $(BUILD)/render_midi
	$(BUILD)/test_ma3_midi
	python3 test/ma3_cli.py $(BUILD)/render_midi $(BUILD)/test_ma3_midi

# The Workbench desk, CLI and (from W0) UI. See docs/workbench-plan.md.
include workbench/workbench.mk
# Patchbench, the sound-design desk over Mamut Analog. See docs/patchbench-plan.md.
include workbench/pb/patchbench.mk

-include $(shell find $(BUILD) -name '*.d' 2>/dev/null)

# RK1 insert rack gates (docs/ma-rack-plan.md section 4).
test: $(BUILD)/test_ma_rack
$(BUILD)/test_ma_rack: test/ma_rack.c $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)
.PHONY: check-rk1
check-rk1: $(BUILD)/test_ma_rack
	$(BUILD)/test_ma_rack

# RK2 (docs/ma-rack-rk2.md): the same referee carries the RK2 kinds; the
# effects test holds the kernel pins and the MIDI/direct wet twin.
.PHONY: check-rk2
check-rk2: $(BUILD)/test_ma_rack $(BUILD)/test_ma_effects
	$(BUILD)/test_ma_rack
	$(BUILD)/test_ma_effects

# RK3 (docs/ma-rack-rk3.md): the modulation bus's referee.
test: $(BUILD)/test_ma_modbus
$(BUILD)/test_ma_modbus: test/ma_modbus.c $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)
.PHONY: check-rk3
check-rk3: $(BUILD)/test_ma_modbus $(BUILD)/test_ma_rack
	$(BUILD)/test_ma_modbus
	$(BUILD)/test_ma_rack

# Live-path step 7: the voice banks over an executor's parts give the serial
# render's bits (real threads and a reversed order).
test: $(BUILD)/test_ma_pool_parallel
$(BUILD)/test_ma_pool_parallel: test/ma_pool_parallel.c $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lpthread -lm $(LDLIBS)
.PHONY: check-ma-pool-parallel
check-ma-pool-parallel: $(BUILD)/test_ma_pool_parallel
	$(BUILD)/test_ma_pool_parallel

# Circuit-derived oscillator pitch (docs/ma-vco-plan.md): the law against the
# SPICE study's tables, exact bypass, the pitch a voice plays, both render paths.
test: check-ma-vco
$(BUILD)/test_ma_vco_analog: test/ma_vco_analog.c $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)
.PHONY: check-ma-vco
check-ma-vco: $(BUILD)/test_ma_vco_analog
	$(BUILD)/test_ma_vco_analog

# Circuit-derived oscillator shape (docs/ma-vco-plan.md, V2 and V3): B1's
# rise, the skewed triangle and its centring, the saw's bow, the two triangle
# shapers against the SPICE study, exact zero, both render paths.
test: check-ma-vco-shape
$(BUILD)/test_ma_vco_shape: test/ma_vco_shape.c $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)
.PHONY: check-ma-vco-shape
check-ma-vco-shape: $(BUILD)/test_ma_vco_shape
	$(BUILD)/test_ma_vco_shape

# Two cores on one supply (docs/ma-vco-plan.md, V4): the coupling against
# the SPICE pair, locking, the front end's lock range, both render paths.
test: check-ma-vco-couple
$(BUILD)/test_ma_vco_couple: test/ma_vco_couple.c $(MA_RUNTIME_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(MA_RUNTIME_OBJS) $(LDFLAGS) -o $@ -lm $(LDLIBS)
.PHONY: check-ma-vco-couple
check-ma-vco-couple: $(BUILD)/test_ma_vco_couple
	$(BUILD)/test_ma_vco_couple
