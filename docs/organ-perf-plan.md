# ORG-PERF — organ core optimization plan

Date: 2026-11-28. Status: **closed 2026-11-29.** P0
([baseline](organ-perf-20261129.md)), P1, P2.0 and P2
([evidence](organ-perf-p2-20261129.md)) landed, all bit-exact. The
worst-case chain fell from 1.348 M to 0.312 M cycles per block (GCC, 4.32×;
Clang 4.62×), against the OPD4 target of ≤ 0.45 M. P3 was measured at about
5 % and skipped (OPD3); P4 was not needed. Starting commit: `b94bd9e`.
Owner: the tonewheel91 project.

The organ has never been optimized. Mamut Analog went through MA3-PERF
(`docs/ma3-perf-plan.md`, `docs/ma3-vector-lanes-20261106.md`). This plan
applies the same contract to the organ core: a scalar reference and a vector
engine that produce the same bits, FMA only where the source asks for it, and
error-bounded changes only with a separate decision.

## Precondition: unfreeze

`docs/analog-backlog.md` says "The organ and `ep73` lines are frozen", and
MA3-PERF repeats it. **OPD1 (2026-11-28): the organ core is unfrozen for
ORG-PERF, performance only.** No model, constant, control or API semantics
change. `ep73` stays frozen.

## Objective and boundaries

Lower the cost of the complete organ chain (`tw_instrument_tick_stereo`:
generator → contacts → scanner → swell → drive → rotary) without changing its
sound. Reasons:

- headroom for two manuals and pedals on one shared generator, a later
  feature that this work makes affordable;
- coexistence with the Mamut pool in combined renders and rigs;
- margin on the 15 W measurement host, which drops to 2.2–2.5 GHz under
  sustained AVX2 load.

The numeric target is set after P0 (OPD4), from measured stage shares. Not
before.

Kept unchanged: 91 always-running wheels; constant cost regardless of keys
(behavior is gain-gated, never branch-gated); sample-accurate contact events;
freestanding C23 core (no libm, no allocation, `memset` the only unresolved
symbol); `-ffp-contract=off`; no `-ffast-math`; fixed-seed determinism.

ORG-PERF can end with **"not worth it"** if P0 shows that the organ is
already cheap enough. That is a valid result.

## Shared kernels that must not move

`tonewheel.h` is included by the EP and Mamut cores:

- `ep73` uses `tw_sin_turns`, `tw_one_pole_coeff`, `tw_splitmix64` and
  `tw_drive_*`;
- Mamut runs `tw_drive` (`drive.c` is in `MA_RUNTIME_OBJS`).

Hot users outside the organ: `tw_sin_turns` runs per partial in
`ep_voice.c` and per voice in the Mamut Hann window (`ma_voice_impl.h`).
`tw_drive` runs once per output in Mamut (output body, rack saturator), not
per voice.

Rule for the shared kernels (the inline helpers in `tonewheel.h` and
`drive.c`):

- **Class A changes only.** Same bits by construction; they may speed up all
  three lines at once. The gate:
  - every EP and MA pin is unchanged;
  - a matched EP and Mamut perf A/B;
  - an out-of-line symbol and stack-frame comparison (the RK3/RK3b LTO
    gotchas).
- **The `tw_drive` struct layout is not changed.** It is embedded in Mamut
  structs, and shifted offsets have moved Mamut perf before.
- **New behavior only as an opt-in API.** Its default is bit-identical, and a
  line adopts it by its own decision.
- **Every EP and MA pin must stay unchanged through every phase**, the
  ORG-PERF re-pin step included.

The organ's lane versions of the helpers live in organ code and must give the
same bits per lane as the shared scalar helpers. Organ declarations in
`tonewheel.h` (`tw_frame`, the generator and instrument API) are organ code,
not shared kernels.

Other callers of `tw_generator_tick` (`exhibit_phase`, `exhibit_wear`,
`exhibit_organ_hurt`'s pedal division, `test_organ`) keep the call and its
`tw_frame` semantics.

## Contract

Three classes of change. Every step declares its class up front.

| Class | Meaning | Pins |
|---|---|---|
| **A: bit-exact** | Same float operations in the same order. | All organ pins unchanged. |
| **B: lane-ordered reference** | The summation order changes once, by decision. The scalar reference (`W 1`) adopts the lane order, and the vector engine (`W 8`) gives the same bits. | One deliberate organ re-pin (OPD3), recorded old → new with a measured difference. |
| **C: error-bounded** | Different arithmetic (identities, decimated updates). | Each item needs its own decision and its own re-pin, with a bound against the class-B reference: residual below −120 dB at full organ, plus the metric checks. |

FMA: none. The organ source has no fused operation.

## Where the cost probably is (estimates, to be replaced by P0)

These are **estimates from reading the code, not measurements**:

- **Generator: the dominant term.** Per wheel and sample: four polynomial
  sines (fundamental, 2nd and 3rd tooth partials, shaft-rotation AM), the
  pickup cubic, two one-pole gain chases with snap compares, and three
  accumulations. Times 91, that is several thousand scalar float operations
  a sample.
  - Phases and banks are already structure-of-arrays.
  - The per-wheel math vectorizes bit-exactly: the fold in `tw_sin_turns` and
    the wraps are selects.
  - The three sequential sums across wheels are what blocks
    auto-vectorization (no reassociation without fast-math).
- **Event scan.** `tw_organ_tick` walks 61 keys a sample even when nothing
  is pending.
- **Scanner.** An 18-section tridiagonal solve: about 150 serially dependent
  operations a sample. It runs only in V/C modes and cannot be vectorized
  across sections.
- **Drive, rotary, swell: small.** Drive is shared with Mamut and stays
  untouched.

Not available to this model: setBfree's active-oscillator list. At the
shipped `wear` 0.2, leakage and hum make every wheel audible on an idle organ,
and the constant-cost doctrine forbids skipping wheels.

## Phases

### P0 — baseline and attribution (no core change)

- `driver/bench_organ.c` and `make bench-organ`: a hosted benchmark that
  renders 128-frame blocks of the full chain and reports cycles,
  instructions and wall time per block.
- Cases:
  - idle organ, wear 0.2;
  - ten-key chord, all drawbars, percussion, V/C off;
  - the same with C3;
  - the same plus drive 0.5 and rotary tremolo;
  - worst case: wear 1, C3, drive, rotary tremolo, a depth stream on held
    keys.
- Stage attribution: time generator only, then add the event scan, then the
  scanner, then drive, then rotary, in separate runs.
- `objdump` of `tw_generator_tick`: confirm what GCC does today (vectorized
  or not; inlined or not).
- Confirm denormal assists are zero for the organ with the existing PMU probe
  method (`docs/ma3-pmu-20261106.md`). This is a check, not an FTZ proposal.
- Run discipline:
  - `systemd-inhibit` around the runs;
  - one physical core, idle SMT sibling;
  - best and median of at least five runs;
  - GCC and Clang.
- Artifacts in `build/organ-perf-<date>-01/`; evidence in
  `docs/organ-perf-<date>.md`.
- **Exit:** stage shares and OPD4 (target, or "not worth it").

### P1 — scalar cleanups (class A)

- **Event gate.** Keep `next_due`, the earliest pending frame across keys. The
  per-key loop runs only when `now >= next_due` and then walks the same keys
  in the same order, so the application order is unchanged.
- **Block entry.**
  `tw_instrument_render_stereo(ins, l, r, n)` is exactly n calls of
  `tw_instrument_tick_stereo`. The live driver and `render_midi` move to it,
  and the per-sample entry points stay.
- **Hoisting.** Move per-sample loads of constants out of the hot loop where
  the compiler does not.
- **Branch-free `tw_sin_turns`**, only if P0's disassembly shows the
  quadrant fold compiles to branches. Write it as a select form with the same
  operations: a shared-kernel class-A change, under the shared-kernel gate
  above.
- **Header split (optional).** Move the shared helpers and `tw_drive` into
  `src/tw_kernels.h`; `tonewheel.h` includes it, and EP and Mamut include
  only it. A pure move, under the shared-kernel gate.
- **Gate.** Every organ, EP and MA pin is unchanged, and so is the symbol
  audit. Check for out-of-line symbols that should be inlined (`nm`
  before/after; see the LTO note under Risks).

### P2 — generator in lanes, sequential reduction (class A)

- **P2.0: shared lane header (OPD2), its own commit, before any organ lane
  code.**
  - Move the width-generic part of `src/ma_lane_ops.h` into a neutral
    `src/lane_ops.h`: the `ml_f`/`ml_m`/`ml_int` types, `ML()`, `ml_if`/
    `ml_keep`/`ml_ifi`/`ml_not`/`ml_any`/`ml_all`, `ml_abs`, `ml_load`/
    `ml_store`, `ml_trunc`, `ml_int_to_f` and `ml_fmadd`.
  - `ma_lane_ops.h` includes it and keeps the Mamut-specific operations: the
    48-bit phase `ml_u64_*`, `ml_exp2_int`, `ml_pick4`, `ml_i16_pair` and
    `ml_tally`.
  - The `ml_`/`ML_W` names stay, so no Mamut source line changes beyond the
    include.
  - `lane_ops.h` depends only on the shared kernels (`tw_fabsf`), never on an
    `ma_` header, so the organ still does not depend on Mamut.
  - The organ generator defines `ML_W` and uses no FMA (`ml_fmadd` is never
    called in organ code).
  - Gate:
    - every MA, EP and organ pin unchanged;
    - a matched Mamut perf A/B against `b94bd9e` (scalar and lanes engines,
      cycles and instructions per block);
    - out-of-line `ml_*` symbols in `build/bench_ma3_perf` compared before and
      after;
    - the `ma_lanes_tick` stack frame compared with `objdump` (the RK3/RK3b
      gotchas).
- **Kernel.** 91 wheels pad to 96 (12 vectors). The kernel computes phase,
  tooth partials, AM, pickup, level and both gain chases for eight wheels at
  once, and writes the three per-wheel terms (`w·kg`, `w·pg`, `w·leak`) to
  small arrays.
- **Reduction.** A scalar loop then sums them **in the existing wheel order**,
  capturing `keyed_low` after wheel 16. Same products, same addition order,
  same bits.
- **Padding.** Padding lanes have zero step and zero gains. Their terms are
  never summed and their state is never read.
- **Dispatch (OPD6).** Runtime CPUID/XGETBV detection, done the way
  `ma_lanes.c` does it: no external symbols, so the core stays freestanding.
  A scalar engine is always built. `TW_ENGINE_AUTO` is the default and
  `TW_ENGINE_SCALAR` is forced for tests.
- **Engine twin test** (`test/organ_lanes.c`, `make check-org-perf`). Random
  scripts with notes, depth, panic, all drawbar changes, every percussion
  tablet, every V/C mode, and wear 0, 0.2 and 1. After every block it
  compares the output frames **and the whole `tw_generator` state** of the
  scalar and AUTO engines bit-for-bit. Plant two deliberate faults (a lane off
  by one, a missed snap) and show the test catches them.
- **Gate.** Every existing organ pin is unchanged. This is the strongest proof
  that the lane math equals `tw_sin_turns` and the scalar chain.
- **Expected limit.** After P2 the three serial 91-add chains are probably a
  large share of what is left. P0 and P2 measurements decide whether P3 is
  worth its re-pin.

### P3 — lane-ordered reduction (class B, the one re-pin)

- **New reference order.** Each vector accumulates per-lane partial sums over
  its wheels, then a fixed pairwise tree reduces them.
- **Split sums.** `keyed_low` is the tree of vectors 0–1 (wheels 1–16, exactly
  two vectors), and `keyed_high` is the tree of the rest.
- **`tw_frame` change** (decided in P3, internal to the organ):
  - it carries `keyed_low` and `keyed_high`;
  - `keyed = keyed_low + keyed_high`;
  - the scanner path takes `keyed_high` directly instead of
    `keyed - keyed_low`, which removes one subtraction and its rounding;
  - external `tw_generator_tick` callers keep `.keyed`.
- **Scalar engine.** The `TW_W 1` path performs the same tree, so both engines
  stay bit-equal and the twin test stays the referee.
- **Re-pin (OPD3).** All organ FNV pins and recorded organ exhibit and render
  hashes move once. The evidence records:
  - old → new for each pin;
  - max abs and max relative sample difference against the P2 output;
  - residual level in dB. It should be summation-order rounding, near the
    float epsilon of the signal.

  No listening gate is proposed for a rounding-order change. The operator can
  ask for one.
- **Retiring the historical anchors.** The `PRE_M7_*` pins cannot survive a
  summation change. They are replaced by:
  - **structural assertions** of the property they guarded: at wear 0, every
    deviation bank is exactly its identity (`level` 1, `t2`/`t3`/`am_g`/
    `pk2`/`pk3`/`leak_gain`/`hum_gain` exactly 0), and `frame.leak` is
    exactly +0;
  - **one current pin set**, re-pinned deliberately with a note.

  The exact-bypass properties stay as tests: drive 0, rotary BYPASS,
  vibrato OFF.
- **Gate.** Engine twin; every EP and MA pin unchanged; GCC and Clang; LTO 0
  and 1; sanitizers; symbol audit; matched perf A/B against P2.

### P4 — error-bounded candidates (class C, optional, one decision each)

Only if P0, P2 and P3 measurements show these terms still matter. Each item
is a separate operator decision (OPD5.x):

- **Tooth partials by identity.** `sin 2x = 2 s c` and `sin 3x = s (3 − 4s²)`
  from one sine/cosine pair instead of two extra polynomial sines.
- **Decimated motion-AM.** The shaft-rotation rate is f/teeth, at most about
  20 Hz, so the AM factor can update every k samples with linear
  interpolation.
- **Scanner solve.** Only if its share is large. The serial Thomas solve
  cannot be vectorized, so this would mean a different factorization.

Each item is bounded against the P3 reference (below −120 dB at full organ),
passes the existing metric tests (taper, depth, scanner depth band, rotary
FM), and gets its own re-pin.

### P5 — close-out

- Evidence doc with the final A/B against P0.
- Contract note in `design.md` § Determinism:
  - the scalar reference follows lane order;
  - the engines are bit-equal;
  - historical anchors are replaced by structural assertions.
- README status line.
- The `analog-backlog.md` freeze note updated to match OPD1.

## Gates for every phase

1. Every EP and MA pin is unchanged. Organ pins are unchanged, except in P3
   and P4 items with a recorded decision.
2. `make test` passes with GCC and Clang, with `LTO=0` and `LTO=1`, and in the
   sanitizer build.
3. The core-symbol audit passes (`memset` only).
4. From P2 on: engine twin, scalar against AUTO, frames and whole state, after
   every block.
5. Perf A/B against the previous step:
   - same harness, best and median of at least five runs, cycles and
     instructions per block;
   - out-of-line symbol list and hot-function stack frames compared to the
     previous build.

## Operator decisions

| ID | Decision | Status |
|---|---|---|
| OPD1 | Unfreeze the organ core for performance-only work. | **Decided 2026-11-28: organ only, perf only;** `ep73` stays frozen. |
| OPD2 | Lane header organ-local, or shared with Mamut. | **Decided 2026-11-28: shared** (`src/lane_ops.h`, P2.0, under the Mamut perf and layout gate). The planner had recommended organ-local; the operator chose no duplication. |
| OPD3 | Accept one organ re-pin for lane-ordered summation (P3). | **Decided 2026-11-29 after P2: skip P3.** The measured gain was 1.056× on the chain; every pin and the `PRE_M7_*` anchors stay. |
| OPD4 | Numeric target, or "not worth it". | **Decided 2026-11-29 after P0 (`docs/organ-perf-20261129.md`): worst-case chain ≤ 0.45 M cycles per 128-frame block** (from 1.35 M). If P2 falls short, record it and decide P3/P4 from the numbers. |
| OPD5.x | Each class-C candidate. | Not opened: the target is met by class-A work. The next term is the scanner (22 % of the chain after P2). |
| OPD6 | Runtime dispatch with a permanent scalar engine. | **Decided 2026-11-28: runtime CPUID/XGETBV with a permanent scalar engine;** AUTO by default, SCALAR forced for tests. |
| OPD7 | Oversampled drive as an opt-in `tw_drive` kernel (default off, bit-identical), adopted per line. | **Decided 2026-11-28: a separate sound track after ORG-PERF.** Aliasing is measured first at high drive. The organ adopts the kernel by its own decision, with its own re-pin and listening; EP stays frozen. |

## Out of scope

- Active-oscillator lists or skipping wheels: incompatible with the always-on
  leak and hum model and with the constant-cost doctrine.
- FTZ/DAZ: denormals are handled by snaps; P0 only re-confirms zero assists.
- `-ffast-math`, FMA, threading.
- Block-quantized events: contacts stay sample-accurate.
- Any model, constant, control-law or API-semantics change.
- Two manuals and pedals on one generator: a separate feature that this plan
  only makes cheaper.

## Risks

- **LTO inlining and partition luck.** Unrelated edits have moved GCC's
  inline budget and stack-frame layout in this repo before (RK3, RK3b).
  Compare out-of-line symbols and hot-function frames after every step, and
  measure scalar instructions per block, not only time.
- **Host noise.** The host runs a 15 W turbo clock, with background load up
  to about 25 % of one CPU. Use a fixed core, an idle sibling, at least five
  runs, and best and median.
- **Padding-lane hygiene.** NaN or garbage in padding lanes must never reach
  a sum or the state. The twin test compares whole state, padding excluded by
  construction.
- **Interface leakage.** The P3 `tw_frame` change must not alter what external
  `tw_generator_tick` callers read from `.keyed`.
