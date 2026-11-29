# tonewheel91 — Mamut Analog implementation backlog

Date: 2026-08-20. Status updated 2026-09-08: active; MA0, MA1, MA2-1
through MA2-7 and the ad hoc MA2-DIG and MA2-BCS slices are closed.
MA2-7 adds the scalable digital pool before MA3. Implementation, functional
checks, host measurements and listening renders are recorded in
`docs/ma2-7-pool.md`; operator listening verdict is accepted. Historical
five-card MA2 remains closed. Shared stereo/body evidence:
`docs/ma2-5-stereo-evidence.md`; character evidence:
`docs/ma2-4-character-evidence.md`.
The interstitial MA2-PERF slice closed on 2026-09-05 with a five-card cost
referee and PCM-preserving source optimizations; host evidence and remaining
target-budget limits are recorded in `docs/ma2-perf-evidence.md`.
This document is decision-complete for `MA0` and the first implementation
slice; task state and validation results live in `docs/ma-dev-journal.md`.

The organ and `ep73` lines are frozen (2026-11-28: the organ core is
unfrozen for performance-only work, `docs/organ-perf-plan.md` OPD1). This backlog replaces the former
plan to reproduce one five-voice synthesizer from 1978. The older machine
now supplies a physical vocabulary — two VCOs, voice cards, a driven
four-pole lowpass, RC envelopes, cross-modulation and unison — rather than
the product identity or an imitation target.

Working name: `mamutanalog`. C identifiers use the `ma_` prefix and the
top-level core type is `ma_synth`.

## Product thesis

`mamutanalog` carries its analog voice model into the MA2-7 digital pool
(64 reserved slots, default limit 32). The five-card bank is the historical
MA2 reference:

- the analog voice is the pitch and body spine;
- Mamut identity math turns a small number of musical gestures into
  coordinated changes across that spine;
- Mozaik is a third, structurally aperiodic source inside each voice;
- Raster is an explicitly digital wavetable source whose spectral motion
  complements, rather than imitates, the analog spine;
- BCS is a bounded nonlinear feedback coordinate inside cross-mod and the
  ladder, not another audible source;
- bounded card differences make the polyphony breathe before any effect;
- a later GFM field lets notes inject energy into one shared, hidden
  medium that perturbs slots within the active pool limit;
- chorus and reverb provide the first playable stereo finish, but neither
  is allowed to manufacture the source identity.

The success question is therefore not "does it clone the 1978 unit?" It
is "does an unmistakably analog instrument remain legible while
Mamut structure, identity and field behavior become part of how it plays?"

The old service documentation and chip data remain useful for reset slew,
control ranges, filter operating regions, envelope time constants and
voice-card tolerances. Reference recordings are listening context, not a
fidelity oracle. No manufacturer or model name enters source identifiers
or user-facing text.

## Donor truth: implemented, planned and speculative

`workspace/systems/mamut-sint-sw` is an executable donor and research
record, not a build or runtime dependency. The backlog uses the following
truth levels deliberately.

### Implemented in the donor

- Five public macros resolve through `Horizont`, `Pec` and `Baklja` into
  hidden `mass`, `strain`, `headroom`, `body_focus`,
  `rupture_threshold`, `rupture_response` and `spatial_dispersion` state;
  DSP primitives consume resolved parameters, never raw macros.
- The conventional VA path already demonstrates bandlimited mixed waves,
  shaped oscillator mechanisms, seeded phase, drift and jitter, FM/PM/AM,
  ring modulation, sync, source cross-mix, spectral and additive sources,
  driven filters, distributed saturation, chorus, reverb and output
  safety. This is a catalogue, not the feature list for this line.
- Mozaik v0.1/v0.2 is implemented as a Q32 cut-and-project word driving
  Hann tiles, with slope detents, contrast, tile-boundary phason changes,
  drift and per-voice pre-filter integration. Host-side controller bindings
  also exist; the separate audible touch-rig pairing remains open there.
- GFM note strikes, stereo probes and a read-only 16x16 inspection path are
  implemented. Its production engine currently renders an audible layer.
  This backlog reuses the field behavior but intentionally changes its
  insertion role.
- BCS Hopf/Duffing scenarios have reached a playable engine layer. Its
  real-rig listening verdict is still pending, so "implemented" does not
  mean accepted as part of this instrument.

### Planned in the donor, without implementation

- Orbita: per-voice partials that drift into, capture and escape from
  small-integer frequency relationships, with a later breakup regime.
- Kosava: one deterministic gust field plus per-voice vortex lock-in,
  including sequential chord ignition under a wind sweep.
- Deep per-note expression and UMP-first MIDI 2.0 transport: only the ADR
  and feasibility spike have landed; the engine voice-expression payload
  has not.
- Further GFM cost/rate work and explicit rupture/recovery performance
  gestures.

### Speculative only

- Lavina (governed avalanche criticality), Brazda (plastic learned
  topology) and Mraz (thermal phase transition and hysteresis) are concept
  notes. Nothing in them is scheduled or implemented.

This line transfers semantics, invariants and evidence methods. It does
not copy the donor's complete feature surface, patch schema, Rust runtime,
GUI, transport architecture, six-voice choice or parallel-layer layout.

## Frozen program decisions

These decisions are inputs to implementation, not milestone questions.

| ID | Decision |
| --- | --- |
| MAD1 | Five fixed voice cards; free-card search is round-robin and exhaustion steals the oldest assigned card. |
| MAD2 | Notes cover the full MIDI range 0..127 with no folding or out-of-compass rejection. |
| MAD3 | Both VCOs continuously mix saw, pulse, triangle and Mamut sine; Mozaik is a separate third/AUX source. |
| MAD4 | One nonlinear four-pole lowpass is the filter identity; no filter-model menu in MA0–MA5. This governs the voice filter; a bus filter block in the insert rack (`docs/ma-rack-plan.md`) is an effect, not a voice filter model (2026-11-11). |
| MAD5 | Direct analog controls and five public Mamut macros coexist. All five macros at zero are an exact direct-path bypass and are the init default. |
| MAD6 | GFM first lands as a hidden modulation field, not an audible parallel layer. Its post-MA4 factory amount is subtle and nonzero. |
| MAD7 | The first playable version is stereo and includes fixed card spread followed by Mamut-derived chorus and reverb. |
| MAD8 | The core exposes one concrete `ma_patch` value type and grouped C setters. Hosted tools own a strict versioned one-file-per-patch format; there is no generic registry, plug-in API or core I/O. Amended 2026-11-11 (RK0): the core also exposes one insert rack, a fixed 8-slot serial chain of blocks from a closed, compiled `enum` of kinds, described by a `ma_rack_spec` value and stored as optional `rack.<n>.*` keys in `.mapatch` v5 (`docs/ma-rack-plan.md`). Still no registry, plug-in API, dynamic loading or core I/O. |
| MAD9 | MIDI control is a generic, stable map owned by this repo; a PC4 or other controller maps to it externally. |
| MAD10 | Tepih is the compiled factory dark pad, Lead is the direct voice, and Dubina is the VCO2-sine-dominant low voice. |
| MAD11 | Mozaik and GFM are committed. BCS may enter only through its isolated feedback-only slice; Orbita and Kosava require later evidence and promotion decisions, and wild concepts stay research-only. |

There are no open product decisions before MA1. Numeric derivations still
have to be executed and recorded at MA0, but their algorithms, domains and
selection rules are fixed below.

## Repository cut

Same repo, sibling instrument family — not a fork and not a shared
instrument framework.

- New core translation units use `src/ma_*.c`; public declarations live in
  `src/mamutanalog.h`. That header may include `tonewheel.h` for the
  repository's sine, saturation, absolute-value, one-pole, SplitMix and
  FNV helpers. Neither the organ nor `ep73` includes `mamutanalog.h`.
- Three top-level instrument structs and three live binaries remain
  concrete. Do not add a vtable, generic instrument interface, callback
  graph, patch registry or generic patch framework.
- The organ and `ep73` translation units are not edited. Their existing
  pinned signatures remain in the same `make test` run; any movement is a
  defect.
- The core remains freestanding C23: no OS calls, I/O, allocation or
  `libm`; fixed caller-owned state; f32 render math; hostile input
  sanitization at setters; no `-ffast-math`; `-ffp-contract=off`.
- Hosted code owns ALSA, SMF, WAV, CLI parsing, evidence file output and
  any double-precision analysis. The core owns musical and realtime truth.
- Do not create a dependency on the Mamut Rust workspace. Directly reused
  algorithms receive a language-neutral contract and golden state traces;
  the C implementation then owns this instrument's behavior.

No root layout changes are involved, so `LAB_LAYOUT.md` does not change.
`README.md` and `docs/design.md` gain the third instrument only when MA1
lands code, following the existing repo convention.

## Signal and control architecture

```text
direct analog controls --------------------------+
                                                  |
five macros -> identity -> hidden state -> deltas +--> five voice cards
                                                  |
note/velocity/pressure -> performance state ------+
note strikes -> GFM field (MA4) -> card deltas ---+

per card:
  VCO1 + VCO2 + noise + Mozaik AUX
      -> normalized source mix / sync / cross-mod
      -> mixer pressure
      -> nonlinear four-pole lowpass
      -> VCA

five card outputs
  -> deterministic card pans
  -> shared mid/side body
  -> DC block and bounded safety
  -> chorus
  -> reverb
  -> stereo f32 frame
```

Since RK2 (2026-11-16) the end of the pool's chain is `body -> DC block ->
insert rack -> master -> safety`: chorus and reverb are two of the rack's
blocks (`docs/ma-rack-plan.md` RKD9, `docs/ma-rack-rk2.md`). The diagram
shows the MA3-2 order.

The direct layer constructs a sound. The identity layer is a performance
overlay. A raw macro never enters an oscillator, filter, VCA, effect or
field primitive. `ma_synth` resolves macros and performance inputs into
bounded direct deltas, smooths continuous destinations, and only then
renders the DSP.

All optional stages have an exact inert setting:

- `mozaik.mix = 0`
- `mixer_pressure = 0`
- all macros `= 0`
- `character = 0`
- `gfm.amount = 0`
- chorus disabled with mix `0`
- reverb disabled with mix `0`

Where a stage enters after an established path, its inert setting must
reproduce that pre-stage PCM bit for bit. MA1 stages use baselines captured
inside MA1; character uses the intermediate ideal-card MA2 baseline; GFM
uses the landed MA3 baseline. An off stage is not merely very quiet.

## Core public boundary

The public header exposes instrument-specific groups, not a generic patch
or cross-instrument parameter registry.

Required public shape notation (field bodies are omitted; this is not a
literal compilable header):

```c
typedef struct { float attack_ms, decay_ms, sustain, release_ms; } ma_adsr;
typedef struct { float left, right; } ma_frame;

typedef enum {
    MA_MACRO_GRAVITACIJA,
    MA_MACRO_BLOOM,
    MA_MACRO_HEAT,
    MA_MACRO_RUIN,
    MA_MACRO_SWARM,
    MA_MACRO_COUNT
} ma_macro_id;

typedef struct {
    /* Complete fixed state; fields are added by the owning MA milestone. */
} ma_synth;
```

`ma_synth` is a complete public struct, as the existing instrument types
are, not an opaque or heap-allocated handle. The empty body above is
notation only: the implementation fills it with the fixed state owned by
the current milestone. Its size and all effect buffers are compile-time
fixed.

The event boundary is pinned:

```c
void ma_synth_init(ma_synth *s, float sample_rate_hz);
ma_frame ma_synth_tick(ma_synth *s);
void ma_synth_note_on(ma_synth *s, uint8_t channel,
                      uint8_t note, uint8_t velocity);
void ma_synth_note_off(ma_synth *s, uint8_t channel,
                       uint8_t note, uint8_t release_velocity);
void ma_synth_set_sustain(ma_synth *s, bool down);
void ma_synth_set_pitch_bend(ma_synth *s, float semitones);
void ma_synth_set_channel_pressure(ma_synth *s, float pressure);
void ma_synth_set_poly_pressure(ma_synth *s, uint8_t channel,
                                uint8_t note, float pressure);
void ma_synth_set_mod_wheel(ma_synth *s, float amount);
void ma_synth_panic(ma_synth *s);
```

`ma_synth_note_off` accepts release velocity for forward compatibility but
v1 ignores and counts it. Poly pressure updates every live instance of the
matching channel/note pair. Panic clears sustain and held ownership, puts
all active envelopes into their ordinary release stage, and leaves effect
tails to decay; it does not hard-zero DSP state.

Required operation groups:

- lifecycle/render: `ma_synth_init`, `ma_synth_tick`, `ma_synth_panic`;
- performance: note on/off, sustain, pitch bend, channel pressure,
  per-note pressure and mod wheel;
- oscillator: per-VCO waveform levels, VCO2 level/interval/fine tune,
  pulse widths, sync, cross-mod and noise;
- voice: two ADSR setters, glide, LFO, unison and character;
- filter/body: cutoff, resonance, keytrack, envelope amount, filter drive,
  mixer pressure, master level and stereo width;
- Mozaik: mix, slope, contrast, phason and drift;
- identity: `ma_synth_set_macro(ma_synth *, ma_macro_id, float)`;
- effects: enable plus parameter setters for chorus and reverb;
- MA4: GFM amount and seed/session reset.

Grouped setters may take a small value struct where that makes an update
atomic, notably ADSR and effects. Do not expose one untyped
`set_parameter(id, value)` function. Setters sanitize non-finite and
out-of-domain input; render functions assume initialized, finite state.

## Direct parameter domains

- Waveform, source, sync, cross-mod, pressure, character, macro, width and
  wet values: `[0, 1]`.
- Pulse width: `[0.05, 0.95]`.
- VCO2 interval: integer semitones `[-24, 24]`; fine tune `[-50, 50]`
  cents. Pitch bend is a separate `[-2, 2]` semitone performance delta.
- Filter cutoff: `[20 Hz, min(20 kHz, 0.42 * sample_rate)]`.
- Resonance: `[0, 1]`, with the MA0 mapping pinning the onset of sustained
  self-oscillation below the top endpoint.
- Envelope stages: `[1 ms, 20 s]`; sustain `[0, 1]`.
- LFO: `[0.03, 20 Hz]`; glide: `[0, 10 s]`.
- Mozaik slope control: `[0, 1]` maps to sigma `[0.45, 0.75]` with the
  donor's five Q32 detents; contrast maps to `[1.0, 2.2]`; phason wraps;
  drift maps quadratically to at most `0.5` cycles/s.
- All continuous render destinations use a 6 ms linear smoother, clamped
  to 8..512 samples. Envelope stage changes apply at the next sample
  through their own coefficient state and do not restart a note.

## Fixed initialization patches

`ma_synth_init` selects the factory Tepih; `ma_synth_init_patch` accepts a
concrete `ma_patch` value. Tepih, Lead, Dubina, Raster, Prizma, Granica and
Kolo are compiled constants and have exact hosted mirrors in
`patches/mamutanalog/`. The core has no I/O, allocation or registry;
`driver/ma_patch_file.c` owns the strict text format (versions 1 to 8) and
atomic save. These values are public behavior and are not
retuned silently:

| Group | Default |
| --- | --- |
| VCO1 | saw `.70`, pulse `.25`, triangle `.15`, sine `.20`, pulse width `.50` |
| VCO2 | saw `.35`, pulse `.20`, triangle `.55`, sine `0`, level `.62`, interval `0`, fine `+7 cents`, pulse width `.50` |
| Oscillator modulation | sync `0`, sync softness `0`, cross-mod `0` |
| Noise | `.02` |
| Mozaik | seed `0x4D6F7A31`, mix `.20`, golden slope, contrast `tau`, phason `0`, drift `.05` |
| Mixer/filter/body | pressure `.15`, cutoff `900 Hz`, resonance `.18`, filter drive `.12`, envelope amount `.30`, keytrack `.45`, body drive `.10` |
| Amp ADSR | attack `600 ms`, decay `1600 ms`, sustain `.82`, release `3000 ms` |
| Filter ADSR | attack `350 ms`, decay `1800 ms`, sustain `.50`, release `2600 ms` |
| Voice | LFO off, glide off, unison off, character `.20` |
| Identity | all five macros `0` |
| Stereo/output | width `.70`, master `.18`, safety knee `.98`; body/crossfeed identity deltas zero |
| Chorus | enabled, mix `.14`, depth `.22`, rate `.18 Hz` |
| Reverb | enabled, mix `.10`, size `.40`, damping `.50` |
| GFM after MA4 | enabled, amount `.12`, seed `0x6A464D40` |

Lead uses VCO1 saw/pulse/triangle/sine `.75/.30/.05/.10`, VCO2
`.55/.25/.10` at level `.55`, moderate sync/cross-mod `.22/.12`, cutoff
`1900 Hz`, short amp/filter envelopes and nonzero Mamut identity. Its complete
literal state is pinned in `docs/ma1-6p-audition.md`.

Dubina uses a dominant VCO2 Mamut sine `.85` one octave below the played
note, with VCO2 level `.90`; its complete literal state and the patch-file /
Patchlab boundary are pinned in `docs/ma1-6r-patchlab.md`.

Kolo is the bank's patch for the circuit-derived oscillators
(`docs/ma-vco-plan.md` section 5d, which pins its complete literal state):
`vco.analog` `1` on a soft supply, both cores at unison a cent apart, no
Mamut identity. It is the only factory patch that needs file version 8.

MA3 contains one named listening ballot for small calibration of this
default. A changed value must be logged against the table, rendered in an
A/B pair and approved as a group; implementation convenience is not a
reason to drift it.

## Voice model

### Note and frequency spine

MA0 pins a 128-entry equal-tempered frequency table for MIDI 0..127. No
runtime transcendental is needed. The table is the pitch spine for both
VCOs and Mozaik; per-card character and performance pitch are bounded
multipliers around it.

A source never lies about pitch to remain numerically convenient:

- the analog oscillators accept any base note whose fundamental is below
  `0.45 * sample_rate`; a source at or above the guard smoothly reaches
  zero gain;
- interval, bend, cross-mod and drift are clamped before phase-step
  construction;
- Mozaik is active only where a full tile can respect its minimum length:
  `20 Hz <= f0 <= min(8000 Hz, sample_rate / 8)`. It fades over the same
  6 ms control window on either boundary instead of clamping or octave
  folding;
- the filter keytrack and envelopes continue normally when an individual
  source is guard-muted.

Thus the public instrument accepts all MIDI notes even though a particular
source can leave the mix at a numerical boundary.

### Analog oscillators

Each VCO owns a phase accumulator and bandlimited triangle state. Saw and
pulse use a second-order PolyBLEP at every discontinuity. Triangle
integrates the bandlimited 50% pulse and resets its integrator consistently
on hard sync. Waveform mixes are divided by `max(sum(levels), 1)` so adding
a waveform does not create an accidental gain multiplier.

VCO2 is the interval/fine-tune oscillator. The core routing fixed for v1:

- VCO1 reset hard-syncs VCO2. On the master wrap, VCO2 applies
  `phase *= 1 - effective_sync`; `effective_sync = sync_amount *
  clamp(1 - .75 * sync_softness, 0, 1)`. Its triangle integrator resets to
  the resulting phase. The discontinuity corrector receives the actual
  pre/post phase jump;
- VCO2 modulates VCO1 instantaneous frequency through the cross-mod amount;
- the filter envelope can additionally modulate VCO1 frequency and both
  pulse widths through fixed depths pinned at MA0;
- no independent PM, AM, ring-mod, spectral source, additive source or
  cross-mix mode enters MA0–MA5.

The discontinuity correction is evaluated with the effective, clamped
phase step. MA1 separately measures ordinary notes, hard sync and the
worst cross-mod script; success in the first case does not excuse aliasing
in the latter two.

### Mozaik AUX

Port the landed donor contract rather than redesigning it:

- Q32 Bresenham/cut-and-project word;
- slope clamp `0.45..0.75` and exact Q32 constants for `1/2`, `3/5`,
  golden, `5/8` and `2/3`;
- long/short tile duration ratio controlled by contrast;
- signed full-tile Hann pulse;
- pending absolute phason latched at a tile boundary;
- deterministic per-card phason obtained by folding the layer seed with
  the card ordinal;
- no RNG in the oscillator itself.

The integer tile-kind and phason traces must match the Rust donor exactly.
PCM is not required to be cross-language bit-identical because the C line
uses `tw_sin_turns`; its waveform invariants, pitch anchor and render
signature are pinned locally.

### Mixer pressure, filter and envelopes

Mixer pressure is a normalized pregain, bounded saturator and compensating
postgain. Zero branches directly to the normalized source sum and leaves
its state untouched. It is distinct from filter drive and the shared
output body.

The filter is a topology-preserving four-one-pole ladder with global
resonance feedback and `tw_sat` inside the loop. Its fixed numerical
contract is:

- cutoff prewarp from a bounded repository-local polynomial over
  `0..0.42 * sample_rate`, coefficients pinned and error-tabled at MA0;
- 2x internal oversampling around mixer-pressure plus ladder nonlinearity;
- two fixed implicit-solver iterations per oversampled substep;
- one fixed seven-tap linear-phase halfband used as a polyphase
  interpolator before the nonlinear section and as the matching decimator
  afterward; its coefficients, latency and passband/stopband error are
  pinned at MA0;
- finite-state sanitization and a deterministic reset to zero if a hostile
  setter or arithmetic fault ever produces non-finite state;
- resonance mapping leaves the physical bass loss uncompensated.

Both ADSRs use RC one-pole movement toward the stage target through
`tw_one_pole_coeff`, with stage completion thresholds and exact epsilon
snap. Note-on retriggers from the current level; it does not force a phase
or envelope reset. Note-off enters release from the current level.

### Output body and safety

After card panning, convert the stereo sum to mid/side. Shared body operates
on mid; side is gain-shaped by width, crossfeed and identity dispersion,
then recombined. This preserves one shared chassis while retaining card
position.

The output stage uses the `tw_drive` form at a new, MA0-pinned operating
point, followed by a DC blocker and a bounded soft safety knee. Samples
strictly below the knee are unchanged. Diagnostics count non-finite
sanitizations, safety hits, maximum reduction and tiny flushes. A safety
limiter is not evidence that an upstream stage is stable; the evidence
tables report both pre- and post-safety peaks.

## Identity and performance mapping

Use the donor's current `Horizont`, `Pec`, `Baklja` and derived-state
equations with all patch bias terms fixed to zero. Raw macros are clamped
and linear in v1; the donor's patch-selectable power/square-root response
curves do not enter a no-patch instrument.

At initialization, resolve a zero-macro identity frame. Every mapping into
the direct layer uses the delta from that frame. This is the mechanism,
not a test-only special case, that makes five zero macros reproduce the
direct path exactly.

Reuse the donor coefficients where the same destination exists:

- Bloom/Horizont air scale filter cutoff;
- Baklja edge plus Ruin increase resonance;
- Pec heat plus strain increase filter drive;
- Baklja sync bias and readiness increase sync and cross-mod;
- Horizont span and spatial dispersion widen the cards;
- mass reduces excessive resonance slightly and adds body;
- body focus narrows side/crossfeed; headroom controls shared-body load.

Normalize multiplicative formulas to unity at the zero frame. Clamp every
resolved destination back to its direct domain before smoothing.

Analog-specific Mozaik deltas are fixed:

- Bloom adds at most `.10` to Mozaik mix;
- Heat adds at most `.20` in normalized contrast-control space;
- Ruin adds at most `.15` turns to pending phason;
- Swarm adds at most `.35` to normalized drift.

Performance overlays happen before identity resolution:

- channel aftertouch adds up to `.45` Gravitacija and `.35` Ruin;
- mod wheel adds up to `.35` Bloom and `.50` Swarm;
- per-note pressure adds up to `.25` octave to that card's cutoff and
  `.10` to its VCA pressure, after smoothing;
- velocity uses MA0-pinned 128-entry approximations of the donor's
  `v^0.78` level and `v^1.08` filter curves. Default amplitude is
  `.25 + .75 * level_curve`; filter-envelope depth gains up to `.25 *
  filter_curve`.

Direct macro CCs set the stored base macro. Aftertouch and mod wheel are
temporary additions and cannot overwrite the base value.

## Five-card polyphony, character and stereo

This section preserves the closed MA2 bank contract. MA3 uses the MA2-7 pool
contract in `docs/ma2-7-pool.md`, including group stealing and explicit sleep.

### Allocator

The bank has five caller-owned cards and a round-robin cursor.

1. Starting at the cursor, assign the first idle card.
2. If no card is idle, steal the assigned card with the oldest monotonically
   increasing age; held, sustained and released phases participate in the
   same rule.
3. Advance the cursor to the slot after the chosen card.
4. A repeated NoteOn may occupy another card. NoteOff releases the oldest
   still-held instance of that channel/note pair.
5. Sustain changes a released held instance to sustained-release; pedal-up
   releases all such instances without reordering their ages.

Entering or leaving unison performs the instrument panic transition first.
In unison, every new NoteOn assigns all five cards to the newest note with
their individual character and pan; NoteOff releases all five. This avoids
undefined migration of already allocated voices.

### Card character

`character` scales fixed-seed, per-card deviations. The canonical draw seed
is `0x4D41434841523031` (`MACHAR01`). At `1.0` the maximum
domains are:

- VCO1 static tune: +/-6 cents;
- VCO2 additional static tune: +/-8 cents;
- slow bounded tuning walk: +/-3 cents, updated every 32 samples;
- filter cutoff bias: +/-0.12 octave;
- each envelope stage time: +/-8 percent;
- VCA trim: +/-3 percent.

Draws come from one canonical seed folded with the card ordinal and
parameter tag, so adding a later draw cannot perturb existing ones. The
slow walk is bounded, deterministic and has a fixed update budget.
`character=0` bypasses the deviation arithmetic and reproduces a fresh
pre-character render bit for bit. It does not rewind DSP history after a
previous nonzero render. The factory bank default is `.20`.

### Stereo

Card pan positions before the width control are:

```text
card 0   -0.750
card 1   -0.375
card 2    0.000
card 3   +0.375
card 4   +0.750
```

Equal-power coefficients are calculated only when width changes, using the
repository sine kernel. Width zero returns the identical mono sum to left
and right. Identity dispersion and MA4 field pan are bounded offsets around
these positions, never a replacement for them.

## Chorus and reverb

The first playable chain ports the behavior of the donor's
`SimpleChorus` and `SimpleReverb`, not its Rust allocation strategy.

- Chorus: stereo delay buffers up to 80 ms at the maximum sample rate,
  one sine LFO with the donor's three phase taps, interpolated reads,
  bounded feedback, controls `enabled/mix/depth/rate`.
- Reverb: stereo buffers up to 340 ms, two size-dependent tap offsets,
  cross-feedback, damped feedback and controls
  `enabled/mix/size/damping`.
- Buffers are fixed arrays inside caller-owned state. The live driver uses
  static storage; initialization clears them once.
- Disabled skips the stage and leaves its state untouched. The setter that
  changes disabled to enabled clears the stage outside the sample loop so
  stale tails cannot reappear. Mix zero while enabled may advance state but
  must return dry PCM bit-identically.
- No chorus/reverb macro routing in MA0–MA5. The effects remain direct
  controls so identity evaluation stays attributable to the voice.
  Amended 2026-11-11 (operator): from RK3 the effective macro values may
  drive rack blocks, chorus and reverb included, through explicit
  modulation routes only. No route exists by default, every route is
  visible in the Patchbench, and no route reproduces the unmodulated PCM
  bit for bit (`docs/ma-rack-plan.md` RKD14..RKD18).
- Amended 2026-11-16 (RK2): the two kernels are insert-rack blocks before
  master and safety, not a stage of the pool. Their lines are never
  cleared: a restart counts the frames written since and reads zero beyond
  that count. A block at mix zero runs no DSP and starts from an empty line
  when it comes back, so the "may advance state" clause above holds only
  for the standalone `ma_effects` pair. The bound on the lines is ±64
  before master (it was ±1 after the safety).

## Generic MIDI contract

MIDI is single-timbre. The selected-channel policy applies; Mamut ownership
belongs to pool groups, including repeated notes. Organ/EP boolean owner
bookkeeping is not used for the pool. The core receives normalized events.
All 128 notes are valid. NoteOn velocity zero is NoteOff for MIDI 1.0.

| Input | Assignment |
| --- | --- |
| Pitch bend | bipolar 14-bit, +/-2 semitones |
| Channel pressure | performance overlay to Gravitacija/Ruin |
| Poly key pressure | filter/VCA pressure for every live matching channel/note instance |
| CC1 | mod wheel overlay to Bloom/Swarm |
| CC5 | glide time |
| CC7 | master level |
| CC14 | VCO2 interval, quantized -24..+24 semitones |
| CC15 | noise level |
| CC17..20 | amp decay, amp sustain, filter sustain, filter release |
| CC64 | sustain pedal, value >=64 is down |
| CC65 | glide enable, value >=64 is on |
| CC71 | filter resonance |
| CC72 | amp release |
| CC73 | amp attack |
| CC74 | filter cutoff through the MA0 128-entry log table |
| CC75 | filter decay |
| CC76 | filter-envelope amount |
| CC77 / CC78 | LFO depth / rate |
| CC79 | filter attack |
| CC80..85 | VCO1 saw/pulse/triangle, then VCO2 saw/pulse/triangle |
| CC86 | VCO2 level |
| CC87 | VCO2 fine tune, -50..+50 cents with center 64 |
| CC88 / CC89 | VCO1 / VCO2 pulse width |
| CC90 / CC91 | sync / cross-mod amount |
| CC92 / CC93 | stereo width / card character |
| CC94 / CC95 | Mozaik mix / slope |
| CC102..104 | Mozaik contrast / phason / drift |
| CC105 / CC106 | mixer pressure / filter drive |
| CC107 / CC108 | chorus mix / reverb mix: the mix of the rack's chorus or reverb block, added at the old defaults when the chain has none (RK2) |
| CC109..113 | Gravitacija, Bloom, Heat, Ruin, Swarm |
| CC114 | historical bank unison; ignored/counted by the fixed-configuration pool; use session `--unison` |
| CC116..119 | knobs 1..4 of the insert rack's modulation bus (RK3) |
| CC115 | GFM amount after MA4; ignored and counted before MA4 |
| CC120 / CC123 | panic |

Unassigned CCs and unsupported messages are ignored and counted. The
complete-string/range validation rules of the existing hosted parsers
apply to any equivalent CLI control. No NRPN, MPE zone or UMP transport is
part of v1; the per-note core state is transport-agnostic so those can be
added later without redesigning a voice.

## Determinism, realtime and memory contract

- Same binary, sample rate, seed, initial controls and event stream produce
  bit-identical stereo PCM. Every evidence render runs twice and asserts
  FNV-64 equality.
- All iteration counts, buffers, card counts and field dimensions are
  fixed. Render paths perform no allocation, formatting, logging, I/O,
  blocking or hidden convergence loop.
- Unsupported/non-finite sample rates select 48 kHz; supported rates remain
  44.1..192 kHz.
- Tiny state snaps to exact zero before it can become denormal work.
- `sizeof(ma_synth)` must remain below 1 MiB at the 192 kHz-capable layout.
- Optimized core object inspection must show no unresolved OS, allocation
  or `libm` symbols. Any required freestanding memory primitive is handled
  under the existing repo contract.
- Default live target: 48 kHz, 128-frame periods, three-period ALSA buffer.
- Final reference-host gate: p99 rendering of a worst-case 128-frame period
  is recorded at the configured pool limit, with factory effects and GFM enabled; no xrun
  in a 30-minute soak. The x86-64 Linux host is the only supported target.

## Evidence protocol

Each milestone names its experiment boundary before implementation:

1. command;
2. pre-slice signature baseline;
3. input script or MIDI fixture and its checksum;
4. expected WAV, CSV/table and console-log artifacts;
5. executable assertions;
6. listening question that metrics do not answer;
7. remaining unknowns after the run.

Artifacts render under `build/` during development. The durable result is
the evidence Markdown plus the logged render entry in `docs/renders.md`;
large WAVs remain ignored unless the existing repo policy explicitly says
otherwise. A green unit test proves its named invariant, not musical
acceptance. Listening gates record the compared files and operator verdict.

Canonical targets introduced as their milestone lands:

```sh
make test
make exhibit-ma1
make exhibit-ma2
make exhibit-ma3
make exhibit-ma4
```

`make test` remains the one aggregate regression command and always runs
the pinned organ and EP suites. An exhibit target fails on broken numeric
or signature assertions; it does not silently emit an unjudged WAV and
claim success.

## MA milestones

### MA0 — hybrid contract and constants

Deliver `docs/ma-constants.md` before core code. It pins:

- the 128-entry note-frequency table and source guard policy;
- oscillator phase, PolyBLEP, triangle integration, sync reset and
  cross-mod depth laws;
- source normalization, mixer pressure and gain staging;
- Mozaik Q32 constants, detent snap, tile duration and pitch-anchor rules,
  copied from the landed donor contract with provenance;
- filter cutoff prewarp polynomial, seven-tap halfband coefficients,
  solver/oversampling budget, resonance map and saturation operating point;
- RC envelope coefficient/threshold rules and the factory timings;
- all direct control ranges, 128-entry MIDI log/curve tables and exact CC
  conversions;
- identity equations, zero-frame values, performance depths and direct
  delta clamps;
- card-character seeds, tag-stable draws, bounds and default;
- pan coefficients, body/output operating point, effect capacities and
  factory dark-pad table;
- GFM dimensions, rate and modulation bounds for MA4, clearly marked
  future even though pinned now.

Every constant is tagged `[DONOR]`, `[SOURCE]`, `[DERIVED]` or `[DECISION]`.
Hosted derivation programs may use double and `libm`; they print C-ready
tables and maximum error. Generated output is reviewed and then pasted as
pinned constants — code generation is not a build dependency.

Gate:

- register audit finds no unowned number used by MA1;
- polynomial/table errors are stated over their full domains;
- Mozaik integer golden vectors are captured from the donor at a named
  commit;
- current organ/EP `make test` baseline is recorded before MA1 changes.

### MA1 — complete one-voice hybrid

One L-size, offline vertical slice containing:

- VCO1/VCO2 mixed bandlimited oscillators, noise and hard sync;
- bounded VCO2-to-VCO1 cross-mod and filter-envelope oscillator routes;
- Mozaik as the third pre-filter source;
- normalized mixer and exact-bypass pressure;
- 2x nonlinear four-pole filter;
- filter and amp RC ADSRs plus VCA;
- five-macro identity resolver, performance overlays and 6 ms smoothers;
- centered dual-mono output, output body bypass, DC blocker, safety
  diagnostics and deterministic signatures.

No allocator, live MIDI, LFO/glide/unison, character, GFM, chorus or
reverb lands here. Do not reserve unused behavior merely to avoid future
header edits; this repo does not promise a stable pre-release struct ABI.

Experiment boundary: can one complete analog voice retain a coherent dark
pad while Mozaik and macro gestures enter inside the voice rather than as
post-effects?

`make exhibit-ma1` produces named renders/tables:

- naive vs PolyBLEP saw/pulse at MIDI 24, 60, 96, 120;
- free vs hard-sync and low/high cross-mod alias cases;
- analog-only, golden Mozaik, rational-detent and drifting-phason takes;
- low/mid/high cutoff sweeps, resonance-to-self-oscillation and driven
  filter A/B;
- each macro swept alone, all macros zero, and one combined gesture;
- pre/post-safety peak and limiter-hit table;
- per-frame host cost for each stage.

Acceptance:

- all state remains finite under full-domain hostile control sweeps;
- bandlimited ordinary, sync and cross-mod cases reduce in-band alias
  energy by at least 20 dB relative to their naive counterparts at the
  named high-note anchors, or the slice stops for an explicit algorithm
  revision;
- small-signal cutoff matches the MA0 double-precision reference within
  two percent across the pinned sweep;
- self-oscillation is bounded and monotonic with resonance, and stays
  within 30 cents of its MA0 tuning target from C2 through C7 at 48 kHz;
  other rates and notes are tabled rather than hidden;
- Mozaik tile/phason integer traces equal the donor vectors;
- `mozaik.mix=0`, zero pressure and zero macros each satisfy their exact
  bypass signatures;
- two fresh renders of every acceptance take are byte-identical;
- an operator listening note answers the experiment question before MA2.

Closure note, 2026-08-27: the operator accepted the registered 248-second
listening take and explicitly closed MA1 without further evidence writing or
measurement. The list above remains the original milestone contract rather
than an outstanding work queue.

### MA2 — five-card body

Add the fixed five-card bank, allocator, sustain, LFO, glide, unison,
character, deterministic pan positions and shared mid/side body. Still
offline; no ALSA binary or SMF instrument switch yet.

Experiment boundary: do five identifiable cards behave like one instrument
rather than five cloned software voices, and is stealing musically legible
without clicks or hidden state ambiguity?

`make exhibit-ma2` produces:

- a scripted sixth-note steal with slot/age/phase trace and WAV;
- repeated-note and sustain/steal traces;
- unison enter/play/leave sequence;
- one-, three- and five-card stereo renders with correlation/pan tables;
- `character=0`, factory `.20` and maximum character A/B;
- full MIDI 0..127 sweep reporting each active/muted source and guard
  transition;
- worst-case five-card cost with filter oversampling.

Acceptance:

- traces match the frozen allocator and unison rules exactly;
- no assignment, steal, pedal or mode transition produces a non-finite or
  discontinuity beyond the documented envelope/reset behavior;
- character zero matches an intermediate MA2 ideal-card baseline rendered
  and hardcoded before the deviation pass is added; it is not compared to
  MA1, whose one-voice topology is different;
- fixed seed and event stream repeat exactly;
- width zero is exact dual mono; card pan ordering is monotonic;
- source guard transitions are smoothed and no source emits a false folded
  or clamped pitch.

### MA2-DIG — Raster oscillator and spectral morph (ad hoc slice)

This operator-requested vertical slice deliberately leaves the analog
simulation vocabulary. It adds one fixed-state Raster oscillator to every
card before MA2-4 without changing the remaining MA2 task order:

- eight immutable 256-sample spectral families and seven harmonic mip levels;
- linear phase lookup and continuous adjacent-family morph;
- bounded digital phase warp;
- 6 ms smoothed mix, position and warp controls;
- an exact, state-neutral `mix=0` branch preserving the pre-slice PCM;
- pure Raster and hybrid Prizma compiled/file patches;
- Patchlab editing and a deterministic two-bank listening exhibit.

The core owns no generated-at-runtime table, heap, file I/O or variable-size
state. Patch files move to strict version 2 with 48 fields; the reader retains
strict version-1 compatibility by supplying the three Raster controls as zero.
MA2-DIG does not include generic wavetable import, table editing, user samples,
FM/PM, oscillator sync or a menu of interchangeable digital engines.

### MA2-BCS — nonlinear feedback coordinate (ad hoc slice)

This operator-requested vertical slice promotes only the donor BCS dynamics,
not its hosted scenario player or parallel audio layer:

- one fixed four-float Hopf/Duffing state per card and four RK4 substeps per
  public audio frame;
- one continuous `bcs.regime` coordinate whose four landmarks are stable,
  edge, subharmonic and recovery;
- one `bcs.amount` insertion depth into existing VCO2-to-VCO1 cross-mod and
  ladder feedback, with the previous ladder state weakly exciting Duffing;
- bounded readout, a state ceiling and deterministic reset to a pinned seed;
- an exact, state-preserving `amount=0` branch reproducing pre-slice PCM;
- the Granica compiled/file patch, Patchlab editing and a deterministic
  Granica-over-Prizma listening exhibit.

BCS is control-rate topology at audio cadence: its readout is never summed
into the source mixer. Patch files move to strict version 3 with 50 fields;
the reader retains strict v1/v2 compatibility by supplying omitted Raster or
BCS controls as zero. MA2-BCS does not add a regime enum, timeline, generic
modulation matrix, oscillator choice or allocator behavior. It leaves MA2-4
as the next regular task.

### MA2-7 — scalable digital voice pool

Implemented: 64 caller-owned slots, default limit 32, poly-unison 1/2/4/8,
whole-group release/sustain/held stealing, 5 ms replacement transition,
seeded slot character, exact-idle sleep and deterministic wake, per-channel
expression, pool-owned stereo controls and one shared body/DC/safety output.
Fixed gain is `1/sqrt(unison)` per slot and `1/8` before shared body.

`make prepare-ma2-7` builds functional tests and opt-in host tools. Contract,
verification, cost evidence and listening results are in
`docs/ma2-7-pool.md`. Operator listening accepted all four cases. The measured
64-slot worst case is not realtime on this host; record a concrete performance
task before MA3 live acceptance if that density is required. No automatic
quality reduction was applied. MA2-7 is closed.

### MA3 — first playable, stereo and effects

MA3-1 dry hosted MIDI integration is complete; implementation and verification
are in `docs/ma3-1-hosted.md`. MA3 remains open for effects and live integration.

Use `ma_voice_pool` as the instrument foundation. Effects, cost gates and future
GFM operate over its configured limit and awake/group ownership; none may assume
five cards. Preserve historical bank tests and Hurt/Chopin arrangements.

Land:

- the `mamutanalog` ALSA live binary using the existing one-loop shape and
  xrun/panic discipline;
- `render_midi -I mamutanalog`, leaving the current default and existing
  organ/EP options unchanged;
- the complete generic MIDI map and counters;
- fixed-buffer Mamut-derived chorus and reverb;
- the compiled dark-pad defaults and one controlled listening ballot.

Experiment boundary: does the same event stream produce the same playable
instrument live and offline, and do the effects finish rather than conceal
the hybrid voice?

`make exhibit-ma3` produces:

- direct-event and SMF-twin renders with identical PCM signatures;
- dry, chorus-only, reverb-only and factory wet A/B;
- effect disabled and mix-zero bypass/rejoin tests;
- velocity, modwheel, aftertouch, poly-pressure and macro-control scripts;
- panic, sustain, repeated-note and full-compass SMF cases;
- memory-size report and full-chain host cost;
- a dated dark-pad ballot whose only allowed outcome is retain the table or
  replace named values with recorded A/B evidence.

Gate: live play on the reference rig, twin signatures logged in
`docs/renders.md`, no xrun during the listening session, effects judged as
support rather than source identity, and all pre-existing test signatures
unchanged.

#### MA3 execution slices

The [2026-10-02 MA3-PERF plan](ma3-perf-plan.md) expands the remaining
performance work into P0–P6 with model/agent ownership and evidence gates.
Its readiness/headroom targets are proposed engineering criteria. The first
[P0–P2 evidence batch](ma3-perf-20261002.md) is complete; noisy host conditions
limit precision, and no live acceptance is claimed.

Latest MA3-PERF slice (2026-11-15): the circuit-derived oscillators' frame
in the lanes ([record](ma-vco-lanes-20261115.md)), bit-exact. Its matched
A/B makes 8-slot blocks 1.26x faster with `vco.analog` on and 1.08x with it
off; the worst 8-slot median is 1.712 M cycles (Prizma, BCS on), 1.923 M
with the law on, with no deadline miss in that run. Earlier slices are in the
MA3-PERF row below and in the journal.

| Slice | Status | Deliverable / gate |
| --- | --- | --- |
| MA3-1 | done | Pool-backed generic dry MIDI map and `render_midi -I mamutanalog`; direct/raw-parser/SMF PCM twins and legacy regression checks. |
| MA3-2 | done | Shared chorus/reverb, exact bypass/rejoin, MIDI/CLI controls and deterministic wet twins; operator accepted the level-matched listening set on 2026-09-08. |
| MA3-PERF | interim 8-slot target met (hosted) by bit-exact AVX2 vector lanes; 32 slots open | Operator decision 2026-11-06: an interim working target of **8 slots**, to stabilize first. The core default stays 32. The harness now records per-block hardware cycles and instructions. On OPT3, 8-slot medians are 4.39–7.00 M cycles per 128-frame block, reproducible to 0.55% and within the 80% target at the observed turbo clock. CPU p99 exceeds that target in 9 of 10 cases and the deadline in 4. The tail comes from the environment, not the workload (`docs/ma3-perf-20261106.md`). Vector lanes (`docs/ma3-vector-lanes-20261106.md`): eight voices per AVX2 vector, bit-identical to the scalar engine and 1.79–3.17x faster, with a worst case of 2.95 M cycles. There were no deadline misses in 122,880 measured blocks. Earlier, historical broad matrix retained. The GCC 16.2.1 baseline missed CPU and wall deadlines for all 10,240 full-32/wet/128-frame blocks (`docs/ma3-perf-20261002.md`). The later OPT4 A/B screen is mixed and does not support retaining the change yet (`docs/ma3-opt4-measure-20261003.md`). Matched Raster regression investigation remains pending. Explicit FMA (operator decision 2026-11-09, `docs/ma3-fma-20261109.md`): zero-tap FIRs plus fused kernels, scalar and lanes still bit-identical; 1.060x on the lanes and 1.105x on the scalar engine against tag `ma-pre-fma-20261109`, lane worst case 1.630 M cycles; PCM within −83 to −136 dB of the pre-FMA renders. Folded halfband FIRs (`docs/ma3-fir-fold-20261109.md`): A → K6 1.065x on the lanes and 1.118x on the scalar engine, lane worst case 1.618 M cycles. |
| MA3-OPT1 | implemented; operator listening pending | Prepare waveform/mixer divisors and VCO2 guard once per sample; prepare VCO1 pitch once when cross-mod is zero. Baseline PCM/state checks, compiler/sanitizer verification and before/after listening pairs: `docs/ma3-opt1.md`. OPT2 and FIR are separate decisions. |
| MA3-OPT2 | measurement complete; listening pending | Skip inactive waveform previews using smoothed controls while preserving oscillator state. GCC/Clang/sanitizer checks and matched hosted measurements pass with identical PCM hashes; full renders and operator listening remain. Evidence and caveats: `docs/ma3-opt2.md`. |
| MA3-OPT3 | measured; listening pending | Share the initial BLEP correction between saw/pulse previews, preserving state and arithmetic order. Aggregate hosted result is 2.12% lower CPU with a Raster regression; PCM twins match. Full renders and operator listening remain. Evidence: `docs/ma3-opt3.md`. |
| MA3-OPT4 | reverted 2026-11-06; candidate preserved in `bb0ec9a` | Split 31-tap FIR history traversal into two spans, preserving every tap and accumulation order. Exact-bit correctness evidence: [ma3-opt4.md](ma3-opt4.md). A/B screen: [ma3-opt4-measure-20261003.md](ma3-opt4-measure-20261003.md); mixed gains/regressions and variable host frequency prevent a general speedup claim. |
| MA3-LIVE | in progress: the Patchbench plays live with real-time priority, memory locking, CPU placement, an overload guard and voices on two cores (`docs/live-path-20261111.md`); the gate below is not recorded as met | ALSA driver using the shared MIDI map and pool; event/twin checks, explicit limit configuration and no-xrun listening gate on the reference rig. |

### MA4 — hidden GFM card field

Port the donor's bounded field substrate as an engine-owned control field:

- 16x16 toroidal lattice;
- K=7 topology: four local and three deterministic long links;
- fixed phase, velocity, detune, energy, strain, heat, coherence, fracture
  and health state per cell;
- deterministic pitch-class/octave note-strike placement. For note `n`,
  `x_base = (n % 12) * 16 / 12` and
  `y_base = (n / 12) * 16 / 11`; compute
  `folded = seed ^ (seed >> 27) ^
  (n * 0x9E3779B97F4A7C15)`, take
  `dx = ((folded >> 8) % 3) - 1` and
  `dy = ((folded >> 16) % 3) - 1`, then wrap both coordinates;
- weaker NoteOff release strike;
- channel pressure/identity posture excitation;
- fixed update every 32 audio samples. Initialize field coefficients from
  the effective control rate `sample_rate / 32` so seconds-based behavior
  survives the rate change, then use 6 ms interpolation into cards;
- no audio probe mixed into PCM and no GUI/INSPECT requirement.

Only automatic identity posture exists in v1; there is no public
`horizont/pec/baklja` program selector. Copy the donor's current automatic
posture score at the MA0-pinned donor commit. A sounding card reads the
cell at its note-strike coordinate through a fixed five-tap cross:
`.50 * center + .125 * (north + south + east + west)`. At
`gfm.amount=1`, the resulting normalized field readout can contribute:

- pitch bias up to +/-6 cents;
- filter cutoff up to +/-0.18 octave;
- positive filter-drive pressure up to `.12`;
- VCA pressure up to +/-`.04`;
- sync-softness offset up to +/-`.10`;
- pan offset up to +/-`.08`.

Health/fracture scales those modulation readings but never steals, mutes or
quarantines a voice. `amount=0` skips all application and reproduces MA3
PCM bit for bit. After acceptance the factory amount becomes `.12`.

Experiment boundary: can a silent shared field make the cards remember and
react to a played gesture without becoming a hidden random LFO or a sixth
sound source?

`make exhibit-ma4` produces:

- field-off baseline and factory-amount A/B;
- repeated note-strike coordinate/state traces;
- held chord with low/mid/high aftertouch;
- per-card pitch/cutoff/drive/VCA/pan modulation tables;
- health histogram, rupture/recovery counts and clamp counters;
- field-only CPU cost and complete-chain cost;
- two-run signatures for every scenario.

Acceptance:

- amount zero equals the recorded MA3 signatures;
- same seed/events/rate yield identical field and PCM traces;
- state and modulation remain inside every stated bound under a maximum
  strike/pressure stress script;
- GFM contributes no sample of direct audio and cannot alter gate/allocator
  state;
- low/mid/high gestures produce distinct card-control traces and audible
  PCM signatures;
- the operator can identify coherent gesture memory in the A/B without a
  level-only clue.

### MA5 — consolidation and promotion gate

No new synthesis concept lands. Consolidate:

- full-chain per-stage cost at factory and maximum controls;
- `sizeof(ma_synth)` and per-subsystem state inventory;
- 44.1, 48, 96 and 192 kHz safety/guard sweeps;
- full MIDI compass, dense configured-limit performance and pathological
  controller-rate stress;
- optimized core undefined-symbol audit;
- 30-minute reference-host live soak;
- docs/code/control/default truth audit;
- final factory render set and listening record.

The reference-host measurement closes the target budget for this product
scope. Raspberry Pi is no longer a target and is not part of the MA5 gate.

MA5 then records two independent promotion decisions. BCS has already landed
through the isolated MA2-BCS feedback slice; neither remaining candidate is
silently the next implementation task:

1. Orbita experiment: VCO2/AUX resonance capture, hysteretic escape and
   breakup, offline before engine integration.
2. Kosava experiment: one global gust CV plus per-card lock-in and chord
   ignition, offline before engine integration.

Each candidate needs its own backlog and v0.1 evidence. A candidate is kept
only if it is audibly distinct at matched peak, deterministic, bounded,
exactly bypassable, within an assigned cost budget and judged to deepen the
analog organism rather than sound appended. Orbita and Kosava are not both
scheduled in advance; the operator chooses after their offline evidence.

## Explicitly out of scope through MA5

Operator decision 2026-11-07: Glas (`ma-constants.md` §10C) is an exception
to the first and third items below. It adds one formant-grain source and a
formant bank after the ladder. Both are exactly bypassed at zero.

- a literal clone or revision selector for the 1978 instrument;
- patch schema, preset browser or persistence;
- additional Mamut spectral/additive sources beyond Raster, or a filter-model
  menu;
- PM, AM, ring modulation and generic source cross-mix modes;
- direct GFM audio, GFM program selector or INSPECT UI;
- Orbita or Kosava production integration;
- Lavina, Brazda or Mraz implementation;
- MIDI 2.0 UMP transport, MPE zones or sample-accurate hosted scheduling;
- a generic instrument framework or cross-repo runtime dependency (the
  closed insert rack of `docs/ma-rack-plan.md` is not one: it is Mamut-only
  and adds no plug-in surface);
- editing the organ or EP implementation to share speculative helpers.

Per-note state is reserved so future MIDI 2.0/MPE transport has a landing
zone; transport does not define the DSP model.

## Risks and fixed mitigations

- **MA1 breadth.** It is intentionally a complete one-voice proof rather
  than a source-only demo. Keep one public milestone/evidence document but
  execute source, filter and identity as named internal sub-gates; do not
  start the next sub-gate with a failing previous one.
- **Aliasing under sync/cross-mod.** Ordinary PolyBLEP success is
  insufficient. The MA1 hard-sync and cross-mod table is mandatory and has
  a 20 dB improvement floor against naive forms.
- **Filter CPU/stability.** Oversampling and solver counts are fixed before
  code. If the target budget fails, stop and record the measured failure;
  do not silently lower quality. A changed ratio/iteration count requires
  a new backlog decision and new A/B.
- **Full MIDI compass.** Sources mute at explicit numerical guards; they do
  not clamp to a wrong pitch. Every sample rate gets a boundary test.
- **FX state size.** Fixed maximum-rate buffers can dominate the struct.
  The <1 MiB assertion and static live allocation make this visible.
- **Feature soup.** Mozaik, Raster, BCS and GFM each own a narrow insertion
  contract. Other donor features remain named exclusions or gated experiments.
- **Fake analog.** Character is tag-seeded and bounded at physical sites;
  no generic random drift or one final warmth knob substitutes for the
  distributed model.
- **Evidence inflation.** Metrics, smoke success, real-target timing and
  listening verdicts are reported separately. None is renamed as another.

## Status register

| Item | Backlog status | Earliest action |
| --- | --- | --- |
| Analog/Mamut identity contract | committed | MA0 |
| Mozaik AUX | implemented and accepted in closed MA1 | MA1 |
| Five-card analog body | closed historical reference | MA2 |
| Scalable digital pool | closed; cost measured; listening accepted | MA3 |
| Stereo + Mamut FX | committed | MA3 |
| Hidden GFM field | committed; donor field implementation exists but insertion differs | MA4 |
| Per-note expression state | committed internal landing zone | MA3; no new transport |
| BCS | implemented feedback-only in MA2-BCS; operator listening pending | ad hoc slice before MA2-4 |
| Orbita | candidate; offline spike done 2026-11-07 (`docs/ma-orbita-spike-20261107.md`); hosted use in MA3 Hurt (`docs/ma3-hurt-orbita.md`) | v0.2 insertion choice |
| Glas (formant bank, Orbita formants, formant grains) | implemented in the core 2026-11-07 by operator decision, exact bypass (`ma-constants.md` §10C); on the vector lanes since 2026-11-08 (`docs/ma3-glas-lanes-20261108.md`) | patch-file v4 if it stays |
| Insert rack (EQ, utility; then chorus/reverb, delay, saturator, compressor) and modulation bus (rack targets RK3, global voice targets RK3b) | RK0 plan 2026-11-11; RK1 and RK1b (8-band EQ, editor, utility, `.mapatch` v5) committed `94cff34`; RK2 (chorus and reverb as blocks, delay, saturator, compressor, `.mapatch` v9) committed `e14b477`, listening open (`docs/ma-rack-rk2.md`); RK3 (modulation bus into rack parameters, `.mapatch` v10) committed 2026-11-27 (`docs/ma-rack-rk3.md`); RK3b (the bus into 41 voice controls, `.mapatch` v11) committed 2026-11-27 (`docs/ma-rack-rk3b.md`) | RK4 |
| Circuit-derived oscillators (VCO-2 pitch law, B1 shapes, triangle shapers, supply coupling) | V1..V4 in the core 2026-11-12..14 by operator decision, exact bypass at `vco.analog` 0, file versions 6 to 8 (`docs/ma-vco-plan.md`); on the vector lanes since 2026-11-15; factory patch Kolo. V5 (sync) studied in SPICE and declined for the core (`docs/ma-vco5-spice.md`) | none queued |
| Kosava | candidate; donor plan only | post-MA5 offline backlog if selected |
| Mraz | research priority among wild concepts | unscheduled |
| Lavina | research | unscheduled |
| Brazda | research; recall/persistence conflict unresolved | unscheduled |

## References

Local donor truth, read from the canonical sibling checkout when a slice
starts and pinned to its exact commit in that slice's evidence document:

- `mamut-sint-sw/docs/dsp/control-identity-math.md`
- `mamut-sint-sw/docs/dsp/masnoca.md`
- `mamut-sint-sw/docs/dsp/mozaik-v0.1-quasicrystal-osc-evidence.md`
- `mamut-sint-sw/docs/dsp/mozaik-v0.2-voice-source-evidence.md`
- `mamut-sint-sw/docs/dsp/gfm-performance-control-contract.md`
- `mamut-sint-sw/docs/dsp/gfm-v2.1-note-strike-excitation-evidence.md`
- `mamut-sint-sw/docs/dsp/gfm-v2.2-stereo-probe-evidence.md`
- `mamut-sint-sw/docs/dsp/gfm-v2.3-inspect-field-view-evidence.md`
- `mamut-sint-sw/docs/dsp/bcs-v1.2-playable-midi-layer-evidence.md`
- `mamut-sint-sw/docs/EPM1_BACKLOG_SET4_MIDI2_UMP_EXPRESSIVENESS.md`
- `mamut-sint-sw/docs/EPM1_BACKLOG_SET5_ORBITA_MOZAIK_KOSAVA.md`
- `mamut-sint-sw/docs/dsp/gfm-wild-concepts.md`
- `mamut-sint-sw/docs/dsp/implementation-language-strategy.md`

Filter and oscillator discretization references remain the standard
primary literature named by the former backlog: Stilson/Smith, Huovilainen,
Valimaki/Huovilainen, D'Angelo/Valimaki, Zavalishin, Brandt and the
antiderivative-antialiasing literature. MA0 records exact editions and
sections beside the constants they support. Circuit and service documents
support physical ranges; they do not reinstate clone fidelity as the goal.
