# Keybed — physical key travel into Mamut Analog (KB0)

Date: 2026-11-28. Status: **KB0 done** (this document and
`docs/kb-constants.md`). KB1..KB5 not started.

Operator request: a software keyboard with a simulated physical world, where
the whole key travel stays playable after the first strike. Let the key back
to half travel, move it a little up and down there, and hear it. The
operator asked for two behaviours combined, both playing the Mamut Analog
voice:

- **contact behaviour**, after this repo's organ: contacts along the travel
  switch parts of the sound in, and a slow half press without a strike
  sounds at once;
- **damper behaviour**, after ep73: a key let partway up lowers a damper onto
  a tone that is still ringing and drains it continuously; pressing again
  lifts the damper off.

Scope: a new keybed core (`kb_` prefix) and Mamut Analog. The organ and ep73
are frozen. Nothing here touches their translation units, and their
signatures are part of every gate. The organ's `tw_organ_note_depth`
(`constants.md` §7.1, `depth-evidence.md`) is the precedent for contacts in
position, and its bounce constants are reused, not edited.

The prefix `KB` is unused elsewhere in the repo.

## 0. What the player gets

One physical key drives one Mamut Analog voice. The voice is made of
**layers**, and each layer is one Mamut source: VCO1, VCO2, noise, raster,
mozaik and Glas grains. A patch decides how each layer is fed:

- a **held** layer is fed while its contact is closed, as an organ bus is;
- a **struck** layer gets energy only from a strike, when the free hammer
  meets the string after let-off, and then
  rings and decays, as a tine does;
- a layer may be both.

The same key position drives a damper that drains every layer. The damper
lifts steeply over the top of the travel and is fully off at 30 %, so a half
press is a full-level organ registration. The swell, and the damping of a
ringing tone, live in the top fifth of the travel.

### 0.1 The keyboard

| Property | Value |
| --- | --- |
| Dimensions | Concert grand: key dip 10.16 mm (0.400"), octave 164.5 mm, white key 23.5 mm wide, black key 13.7 mm wide; playing length 145 mm white, 95 mm black |
| Profile | Square front, no overhanging lip, as on the organ keyboard |
| Action | Concert-grand hammer action with gravity return: 54 g down, 24 g up (balance 39 g, friction 15 g); strike ratio 5.6; the hammer flies free after let-off to a virtual string 46 mm above rest; double escapement |
| Feel | Smooth: no let-off button resistance, no damper bump, no pluck. The coupled key carries the hammer's inertia (0.354 kg at the finger point) and loses it only during the few milliseconds of hammer flight |
| Dead travel | 0–3 % |
| Contacts | Six, K1..K6 at 3 / 11.4 / 19.8 / 28.2 / 36.6 / 45 %, one per Mamut source; hysteresis band per patch (default 2 %) |
| Damper | Full at rest, steep lift, fully off at 30 %; held layers −3 dB at 15 %, within 1 dB from 19 % |
| Strike | Let-off at 78.2 %, derived from the hammer geometry; re-arm above 60 %; strength from the hammer's impact speed (no strike below a key speed of 0.062 m/s at let-off) |
| Pressure | Bottom felt from 90.2 %; 1.5–8 N maps to per-note pressure |

The numbers and their sources are in `kb-constants.md`.

| Gesture | What sounds |
| --- | --- |
| Slow press to the bottom | Held layers come in contact by contact, swelling over the top ~20 % of the travel; no strike, so struck layers stay silent |
| Fast press | The same registration, plus a hammer strike that excites the struck layers; how the finger accelerates the key counts, not only its average speed |
| Hold at half travel | Full-level registration of the contacts above that point |
| Small motion around one contact | That layer switches in and out. With a narrow hysteresis band the finger's own tremor and the contact bounce make it chatter; with a wide band it switches clean |
| Small motion in the top fifth | A ringing struck tone is damped and released continuously and darkens with the damper; held layers swell |
| Let up past re-arm, then down past let-off | A second strike into the same voice, without a new note-on and without resetting the oscillators |
| Lean into the bottom | Felt compression drives the existing per-note pressure path |

## 1. Decisions

| ID | Decision |
| --- | --- |
| KBD1 | **A layer is a Mamut source**: VCO1, VCO2, noise, raster, mozaik and Glas grains, six layers. BCS is a feedback coordinate, not an audible source (`ma-constants.md` §10B), and is not a layer. Contacts do not step parameters. Operator, 2026-11-28. |
| KBD2 | **Contacts sit just below the top of the travel** (3 % to 45 %), so a half press without a strike sounds like an organ registration. Operator, 2026-11-28. |
| KBD3 | **Chatter is a patch choice made through the hysteresis band**, not a fixed guard. The band is the distance between make and break. At zero, the finger's tremor and the contact bounce toggle the contact; a wide band switches clean. Operator, 2026-11-28. |
| KBD4 | **The damper drains held layers too (reach 1 is the default).** A closed held layer settles at a level set by the damper position, so depth gives both registration and a continuous swell. The patch parameter *reach* (0..1) scales the damper on held layers; 0 gives purely binary held layers. Operator, 2026-11-28 (the binary default was rejected). |
| KBD5 | **Steep damper curve, fully lifted at 30 % of the travel.** Damping is concentrated near the top: a held layer is at −3 dB at 15 % and within 0.5 dB from 21 % on (`kb-constants.md` §7). The curve shape is a patch parameter; the steep curve is the default. Operator, 2026-11-28 (lift point moved from 40 % to 30 % the same day). |
| KBD6 | **The keybed core does not know Mamut Analog.** It produces per-key, per-frame key state (position, contacts, strike, pressure). A sensor adapter can produce the same state from a real keyboard, so the voice side never learns whether the key was simulated. |
| KBD7 | **Deterministic and freestanding**, like every core: f32, no allocation, no `libm` (the core symbol audit applies), fixed-seed splitmix64 for tremor and bounce, advanced only by key events. Two runs of the same script are bit-identical. |
| KBD8 | **Physics at the audio rate**, one semi-implicit (symplectic) Euler step per frame per active key. Keys at rest without a finger sleep and cost nothing. |
| KBD9 | **Vertical motion only in KB1..KB5.** Finger slide along the key, rubbing and friction excitation belong to the later sensor-keyboard model and are out of scope here. |
| KBD10 | **Layer energy replaces the amp ADSR in keybed mode.** The voice VCA is the largest layer amplitude; the source mixer receives each layer's amplitude relative to that largest one, so the mix stays linear in the layer amplitudes while the ladder sees the authored input level (§2.6). Velocity gain is not used in this mode; the strike strength enters the struck layers instead. |
| KBD11 | **Normalization is frozen in keybed mode.** The mixer divides by the authored weights (`ma-constants.md` §5), not by the current layer amplitudes, so one layer fading does not turn the others up. This is the same reason the guard fades keep their weight. |
| KBD12 | **The layer coefficient is exact for any rate.** The held-layer rate exceeds the 0.25 domain of `tw_one_pole_coeff` at 44.1 and 48 kHz (`kb-constants.md` §7.4), so the per-frame coefficient is `1 − 2^(−rate·T/ln 2)` through `ma_exp2_approx`. |
| KBD13 | **Strike is the free hammer meeting the string.** The hammer leaves the key at let-off and flies under gravity; a strike fires when it reaches the virtual string, with a strength from its impact speed. It is caught on the repetition support afterwards. The key re-arms when it rises above the re-arm point (double escapement). A struck layer adds energy with a saturating rule, so a strike on a full tone adds little and a strike on a half-decayed tone adds proportionally. |
| KBD14 | **One voice per physical key, bound by key and not by note-on.** The voice lives while the key is engaged or any layer is above −80 dB. A re-strike reuses the slot and keeps oscillator phase. Stealing takes the quietest voice whose key is not engaged, otherwise the quietest voice. |
| KBD15 | **The keybed runs one pool run ahead.** The pool renders in runs of up to `MA_POOL_RUN` frames. The keybed fills that run's per-frame key state before the run is rendered, mirroring how the modulation bus steps ahead (`MA_MOD_AHEAD`). Live latency is bounded by the run length the driver asks for. |
| KBD16 | **Keybed mode is a pool mode.** In keybed mode, MIDI note events into the pool are ignored and counted until KB5 provides an adapter. Ordinary MIDI voices and keyed voices are never mixed in one pool. |
| KBD17 | **Keybed mode off is an exact bypass.** Every existing Mamut, organ and ep73 signature stays bit for bit. The perf gate is the operator's: median ≤ +1 %, no case above +2 % on `bench_ma3_perf`, both engines, mode off. |
| KBD18 | **Written once for both widths.** The layer update runs per voice in the front end (scalar, per frame, like the other control math), and the per-source gains reach the 8-wide kernel through lane fill, as `poly_pressure` does today. Moving the layer math into lanes is a later step, done only if `bench_ma3_perf` shows the need. |
| KBD19 | **Patch format.** `.mapatch` gains a keybed section in version 12. Version 11 files load unchanged with keybed mode off. |
| KBD20 | **Concert-grand key dimensions.** Key dip 10.16 mm, the factory value of a concert-grand maker, and the standard octave and key widths (`kb-constants.md` §1–2). Operator, 2026-11-28. |
| KBD21 | **Organ-style keys: square front and no step in the force.** No overhanging lip. No let-off button resistance, no damper bump, no pluck: the finger feels balance, friction, inertia and the felts. Operator, 2026-11-28. |
| KBD22 | **Hammer action with a free-flying hammer and gravity return**, at concert-grand touchweight (54 g down, 24 g up) and geometry (strike ratio 5.6, blow 46 mm, let-off 1.5 mm below the string). It replaces the spring-loaded action first chosen in KBD21. Operator, 2026-11-28. |

## 2. Model

All numbers, units and tags are in `docs/kb-constants.md`. This section
gives the structure.

### 2.1 Key and finger

The key is a lumped lever seen at the finger point: its own mass, a
constant balance load (gravity return), stick–slip friction, light viscous
pivot loss, a top-stop felt and a bottom felt. The hammer is coupled
through the strike ratio until let-off, so its inertia rides on the key;
after let-off it flies free to a virtual string, rebounds, and is caught on
the repetition support (`kb-constants.md` §2.1). Both felts are Hunt–Crossley contacts (`F = K δ^α (1 + μ δ̇)`,
never pulling). The travel coordinate `x` runs from 0 at the static rest
position to 1 at the nominal bottom, 10.16 mm down (KBD20). The bottom felt
begins 1 mm above that, at 0.902, and the key reaches 1.0 under 5 N.

The finger is a bone mass driven by a PD "muscle" towards a scripted target,
with a nonlinear fingertip pulp between bone and key (exponential stiffening,
as measured for fingertip pulp). The pulp only pushes. A small physiological
tremor is added to the target, so a finger parked at a contact is not
mathematically still.

The finger feels the bottom: driving the target past the key only raises the
muscle force, and the felt and pulp share it. Pressure is a force and not a
position.

### 2.2 Travel zones

```
x = 0      rest (top-stop felt, preload)
  0–0.03   dead travel: a resting finger closes nothing
  0.03–0.45  six contacts K1..K6, evenly spaced      (KBD2)
  0–0.30   damper lift; damping steep near the top   (KBD4, KBD5)
  0.60     re-arm
  0.782    let-off: the hammer leaves; strike at the string (KBD13)
  0.902–1  bottom felt: pressure
```

### 2.3 Contacts

Each contact makes at its position on the way down and breaks at position
minus the hysteresis band `h` on the way up. Every make and break carries the
organ's bounce: up to three extra toggles within 2 ms, drawn from the
deterministic generator (`constants.md` §7, M2 defaults). A patch assigns
each held layer to one contact. The default patch order is VCO1 on K1,
which is the first source that speaks.

### 2.4 Strike

A strike's strength is a saturating function of the hammer's impact speed
at the virtual string, with a dead zone. Below a key speed of about
0.03 m/s at let-off the hammer does not reach the string at all. A slow
press gives no strike, which keeps it organ-like (KBD2). The strength is also logged as a MIDI-equivalent velocity for
evidence and for the filter-envelope amount.

### 2.5 Layer energy and damper

Each layer has an amplitude `a`. With `c` the layer's contact (0/1), `r` the
reach, and `d(x)` the damper shape (1 at rest, 0 above the lift point):

```text
held:    da/dt = c·γa·(1 − a) − ((1 − c)·γr + r·κ·γa·d(x))·a
struck:  da/dt = −(γs + Ds·d(x))·a      and on a strike: e ← e + g·S·(1 − e)
```

A closed held layer settles at `1 / (1 + r·κ·d(x))`. The constant `κ` is
chosen so that the default steep shape puts it at −3 dB at half the lift
point, `x = 0.15`. A
struck layer's struck envelope `e` jumps on a strike, and `a` follows `e`
through a short attack, so a strike does not step the gain. Both updates
are one exact one-pole step per frame with piecewise-constant rates (KBD12).

### 2.6 Voice level, mixer and filter

With `A = max(a_i)`, the mixer receives `a_i / A` for each source on top of
its authored weight, the authored normalization stays frozen (KBD11), and
the VCA multiplies by `A`. Before the ladder's nonlinearity this equals one
VCA per layer (`A·(a_i/A) = a_i`), while the ladder keeps its authored input
level, so its drive character does not change with the damper. Applying the
amplitudes before the ladder instead is an open alternative, decided by ear
(§7).

The damper also darkens: the cutoff is multiplied by `2^(−k·d(x))`, with
`k = 1` octave by default. Bottom-felt force above a threshold feeds the
existing per-note pressure path (`ma-constants.md` §9). The filter envelope
gates on when the key engages (first contact or a strike), re-attacks on
each strike, and releases when the key disengages. This is a first choice,
open by ear.

### 2.7 Voice lifetime and binding

Covered by KBD14..KBD16. A voice leaves the pool when its key is disengaged
(no contact closed, no finger) and `A` is below −80 dB. Its level then
snaps to zero, as an ADSR release completes today (`ma-constants.md` §7).

## 3. Interfaces (sketch, fixed in KB1/KB3)

```c
/* src/keybed.h — no Mamut include */
enum { KB_KEYS = 128, KB_CONTACTS = 6 };

typedef struct {
    float x;           /* travel 0..1 (above 1 into the felt)            */
    float pressure;    /* 0..1 from bottom-felt force                    */
    float strike;      /* S on the frame the hammer meets the string     */
    uint8_t contacts;  /* bit i: Ki closed, bounce included              */
    bool engaged;      /* any contact closed or a finger on the key      */
} kb_key_frame;

typedef struct {       /* one pool run of key state                      */
    unsigned frames;
    uint8_t key[KB_KEYS];            /* keys with state in this run      */
    unsigned key_count;
    kb_key_frame row[/* frames */][/* key_count */];
} kb_run;              /* final layout fixed in KB3 */

void kb_keybed_init(kb_keybed *kb, float sample_rate_hz, const kb_config *cfg);
void kb_keybed_play(kb_keybed *kb, const kb_gesture *g);  /* schedule */
void kb_keybed_run(kb_keybed *kb, unsigned frames, kb_run *out);
```

The gesture library (KB1) schedules finger primitives per key: approach,
press to a travel at a speed, hold with an optional wiggle (amplitude, rate),
release to a travel, and lift. It turns a desired key travel into a muscle
target through the static model, so a script says "hold at 0.5" and not a
bone coordinate.

On the voice side (KB3): `ma_voice_pool_render_keyed(pool, frames, count,
const kb_run *run)`, with `count ≤ MA_POOL_RUN`, and the keybed patch
section in `ma_patch`.

## 4. Milestones

Each milestone ends with an evidence document (`docs/kbN-*.md`) recording
the commands, the run set and the numbers, and waits for the operator's go.

### KB1 — keybed core, physics only

`src/keybed.h`, `src/kb_physics.c`, `src/kb_gesture.c`, `test/test_kb.c`,
`driver/exhibit_keybed.c` (CSV traces of finger target, bone, key travel,
felt forces, contacts and strikes, for plotting in the evidence document).
Mamut Analog is not touched.

Gates:

1. Core symbol audit passes (no `libm`, no allocation) on gcc, clang and
   sanitize builds.
2. Determinism: two runs of every exhibit gesture are bit-identical; trace
   FNV-64 signatures pinned.
3. Statics: the key starts down at 54 g and returns at 24 g, within 0.5 g;
   a key held below the downweight does not creep; a held finger force `F`
   compresses the bottom felt by `(F/K)^(1/α)` within 1 %; the rest
   position under the balance load matches its closed form.
4. Passivity: a key released from `x = 0.5` without a finger never gains
   mechanical energy (kinetic + gravity + felt potential, hammer included)
   between frames beyond f32 tolerance.
5. Contacts: a slow press with zero tremor and bounce makes K1..K6 once each,
   in order. A wiggle smaller than `h` toggles nothing. At `h = 0` with
   tremor, toggles appear at the tremor rate; bounce counts stay within the
   organ's bound.
6. Hammer and strike: under a constant finger force the key reaches
   let-off at the time and speed of `kb-constants.md` §6 within 1 %; the
   hammer meets the string at `sqrt(ż² − 2·g·1.5 mm)`; below 0.031 m/s of
   key speed it falls back without a strike; one press gives exactly one
   strike, with no second strike from the rebound; re-strike works only
   after the key rises above 0.60, from the height the support holds.
7. Cost: nanoseconds per active key-frame are measured and recorded.

### KB2 — layer energy in the Mamut voice

The layer update in the front end, the per-source gains into the mixer, the
frozen normalization, the VCA and the damper darkening, for `ma_synth` and
the lanes. The voice is driven by a synthetic key-state stream in the tests,
so KB2 needs no pool change.

Gates:

1. Keybed mode off: `make test` passes on gcc, clang and sanitize with
   every pinned signature unchanged; the symbol audit passes.
2. Width 1 and width 8 are bit-identical in keybed mode.
3. Analytic levels: a closed held layer at −3.01 dB ± 0.05 at `x = 0.15`,
   −14.56 dB ± 0.05 at `x = 0.03`. A struck layer's T60 at rest and at
   `x = 0.15` match `kb-constants.md` §7.3 within 1 %.
4. The saturating strike rule and the attack follow their closed forms.
5. Frozen normalization: muting one layer leaves the others' output levels
   unchanged.
6. Perf, mode off: median ≤ +1 %, no case above +2 % (KBD17). Mode on:
   measured and recorded, not gated.

### KB3 — key-bound voices in the pool

`ma_voice_pool_render_keyed`, voice binding by key, re-strike into the same
slot, lifetime by energy, stealing, and the per-frame key state inside a run.

Gates: binding, re-strike (oscillator phase not reset), lifetime and stealing
tests; MIDI note events in keybed mode ignored and counted; mode-off
signatures unchanged; an 8-slot keyed bench with a dense gesture script
runs with zero deadline misses on a quiet host (the interim 8-slot target).

### KB4 — exhibits and listening

`.mapatch` version 12 (KBD19) and two factory keybed patches: one with held
layers only, one mixing struck and held layers. `driver/exhibit_keybed_ma`
renders:

| ID | Exhibit |
| --- | --- |
| E1 | Slow press to the bottom and hold: registration and swell, no strike |
| E2 | The same at three press speeds: strike strength and the registration it carries |
| E3 | Hold at half travel, small wiggle across one contact, at `h = 0` and at the default band |
| E4 | Struck tone, then a wiggle in the damper zone: continuous damping and darkening |
| E5 | Re-strikes from half travel into one ringing voice |
| E6 | A short phrase with chords and repeated notes, both patches |

Signatures are pinned. The gate is the operator's by-ear verdict on the
render list. Listening verdicts go to the internal renders document only.

### KB5 — live input

1. A sensor adapter that fills `kb_run` from a MIDI note plus per-note
   depth on poly key pressure. This is the organ's depth carrier
   (`constants.md` §7.1), so an existing depth source can play the keybed.
2. Finger physics driven by a live surface: the tablet control surface
   already speaks to the organ drivers.
3. Optionally, a converter from SMF notes to finger gestures (velocity to
   approach speed), so existing MIDI can be rendered through the keybed.

## 5. Prior art

| Mechanism | Where it exists |
| --- | --- |
| Pitch and intensity from key pressure after the strike | The clavichord's *Bebung*: the tangent stays on the string while the key is held |
| Re-strike from partial key return; damping by partial key release | The piano's double-escapement action and its damper, raised by the key |
| Contacts along the travel switching harmonics in a half press | The tonewheel organ's key contact stack; in this repo `constants.md` §7.1 |
| Continuous key-angle sensing mapped to sound, including partial presses, taps and key vibrato | McPherson and Kim (2010); McPherson (2013) |
| Continuous key sensing on the tonewheel organ, measured contact positions and bounce, and an emulator driven by continuous key position | G. Moro, PhD thesis, Queen Mary University of London (2020); Moro and McPherson, NIME 2020. Measurements are pinned in `kb-constants.md` [MORO20] |
| Continuous key depth after note-on in a commercial keyboard | An augmented keyboard on the market since 2019 whose keys report depth beyond the trigger point |
| Dynamic models of a piano action, including felt contacts | Hirschkorn, McPhee and Birkett (2006) |

What this line combines, and does not claim as new until the ledger is
extended: one per-key physical travel as the shared state of a layered
voice. The same travel gates held layers through contacts, drains struck
layers through a damper law, and adds energy to the same voice on a
re-strike, all driving a subtractive analog-model voice.

## 6. Risks

- **Front-end cost.** The front end is already the largest share of a vector
  block (`ma3-stages-20261106.md`). Six layer updates per voice per frame,
  each with one `ma_exp2_approx`, may need a lane version (KBD18).
- **Run-ahead latency** in live use equals the run length the driver renders
  (KBD15). At a 128-frame period that is 2.7 ms at 48 kHz.
- **Parameters are working values.** Key mass, hammer mass, felts and pulp are
  decisions until a real keyboard is measured (`kb-constants.md` §11).
  A key travel and force–displacement measurement is cheap and would
  replace the largest guesses.
- **Stiff contacts in f32.** The stiffest coupling at 10 N gives `ωT ≈ 0.06`
  at 44.1 kHz, well inside the integrator's stability; gate 4 of KB1 checks
  passivity directly.
- **Slot pressure.** Long struck tails with 8 slots force stealing in dense
  playing; KB3 records how often.
- **Chatter at `h = 0`** is broadband by nature. Whether it is musical is an
  operator verdict, and the band's lower bound may need raising.

## 7. Open by ear (KB4)

- Steep shape exponent and lift point; the darkening depth.
- Layer amplitudes after the ladder (default) or before it, where they also
  change the ladder's drive.
- The strike curve (dead zone, reference speed, saturation) and the
  saturating re-strike rule.
- The filter-envelope gating rule.
- Default contact order of the six sources, and the default band `h`.
- Tremor amplitude.

## References

- K. H. Hunt, F. R. E. Crossley, "Coefficient of restitution interpreted as
  damping in vibroimpact," *J. Applied Mechanics* 42 (1975).
- E. R. Serina, C. D. Mote, D. M. Rempel, "Force response of the fingertip
  pulp to repeated compression — effects of loading rate, loading angle and
  anthropometry," *J. Biomechanics* 30 (1997).
- M. Hirschkorn, J. McPhee, S. Birkett, "Dynamic modeling and experimental
  testing of a piano action mechanism," *J. Computational and Nonlinear
  Dynamics* 1 (2006).
- A. McPherson, Y. Kim, "Augmenting the acoustic piano with electromagnetic
  string actuation and continuous key position sensing," NIME 2010;
  extended in *J. New Music Research* 39(3) (2010).
- A. McPherson, "Portable measurement and mapping of continuous piano
  gesture," NIME 2013.
- R. J. Elble, W. C. Koller, *Tremor*, Johns Hopkins University Press (1990).
- D. Karnopp, "Computer simulation of stick-slip friction in mechanical
  dynamic systems," *J. Dynamic Systems, Measurement, and Control* 107
  (1985).
- US Patent 8,865,989, kinetic measurement of piano key mechanisms for
  inertial properties and keystroke characteristics (strike ratio 5.6 of a
  typical grand action).
- G. Moro, PhD thesis, Queen Mary University of London (2020); measurements
  in `kb-constants.md` [MORO20].
