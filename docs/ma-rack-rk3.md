# RK3 — the modulation bus for rack parameters

2026-11-27. Plan and decisions: `docs/ma-rack-plan.md` (RKD13..RKD20 as
planned, RKD36..RKD45 taken while implementing). Committed on top of
`e14b477`. The functional gates pass on GCC, Clang and the sanitizer build,
and both engines stay inside the refactor gate of `bench_ma3_perf`.

## What landed

Core (`src/ma_modbus.c`, `src/ma_rack.c`, `src/ma_pool.c`, declarations in
`src/mamutanalog.h`, shared helpers in `src/ma_internal.h`):

- **Sources** (RKD14, RKD37). Two LFOs (sine, triangle, saw, square,
  sample-and-hold, smooth random; 0.01 to 40 Hz free, or one of 16 note
  values of the host tempo; a depth), an envelope follower on the rack's
  input (attack, release, gain), a note envelope (ADSR with the voice's
  envelope law, retrigger or legato), four knobs, the five macros as the
  voice hears them (wheel and pressure folded in by the voice's own
  function, `ma_macro_effective`), the raw mod wheel and channel pressure.
  The four sources with settings are units that are off (all zero) until
  switched on.
- **Routes** (RKD15, RKD38). Sixteen, each a source, a target and a depth in
  [−1, 1] of the target's range. A target is a block's continuous parameter
  or its mix, named by the block's id, or one of the units' settings RKD17
  opens: an LFO's rate and depth, the note envelope's attack, decay and
  release. Linear values move by depth × range, logarithmic ones by depth ×
  their range in octaves; routes into one target add, then the result is
  clamped to the range. The value moved is the ramped one (RKD16): the
  modulation comes after the 6 ms smoother.
- **One order, no cycle** (RKD17). Plain values and the follower first, then
  the note envelope, then the LFOs; an LFO cannot drive an LFO and the
  envelope cannot drive itself, so `ma_rack_spec_valid` refuses those.
- **Places** (RKD38). Each route in play holds one of sixteen places with
  its depth's 6 ms ramp: a route comes in from depth zero, a depth change
  ramps, a route that goes fades out before its place is freed, and one that
  finds no place free waits.
- **Mix routes** (RKD39). A block whose mix is routed keeps its history at a
  mix of zero and hands its input on untouched; a disabled block stays off.
- **Exact bypass** (RKD18, RKD40). No unit and no route, units without
  routes, and routes whose sources sit at zero all give RK2's bits: a sum of
  exactly 0 leaves the value alone. The LFOs run from the rack's start
  whether routed or not.
- **The bus is part of the rack** (RKD36): `ma_rack_spec.mod` and
  `ma_rack.mod`. `ma_rack_apply` takes blocks and routes in one call;
  `ma_rack_spec_prune_routes` removes the routes a removed block or band
  left behind. `ma_rack_spec_empty` is false while a unit is on or a route
  is set; `ma_rack_spec_modulated` says whether the bus is in use.
- **Inputs** (RKD43): `ma_rack_set_knob`, `ma_rack_set_performance`,
  `ma_rack_set_keys`, `ma_rack_transport_start` (synced LFOs start their
  cycle, RKD19), `ma_rack_set_seed`. The pool hands its rack the macros,
  wheel, pressure and held keys before every render, and its session seed
  when the rack is attached.
- **Block processing** (RKD40). `ma_rack_process` runs frame by frame while
  a route is at work or the bus is moving; otherwise the bus ticks ahead of
  the blocks and the EQ wavefront runs as in RK1b.
- Sizes: `ma_rack` 9,065,512 bytes (+7,392), of which the bus is 1,856;
  `ma_rack_spec` 1,728 bytes.

Hosted:

- `.mapatch` **version 10** and **`wbpatch=4`** (RKD42): `mod.<unit>.*` for
  each unit that is on, `mod.route.<n>.source/target/param/depth` after the
  blocks. A rack without the bus writes the version it wrote before. A
  version 9 file with a `mod.` key is refused, as are a route without its
  block, a target that is a switch or a count, and an LFO driving an LFO.
  The fullest valid rack (eight EQs of eight bands, every unit, sixteen
  routes) is 13,119 bytes of the 16,384-byte buffer.
- `ma_midi_map`: CC116..119 are the knobs. `render_midi --rack` plays a
  version 10 file; the file's tempo reaches the synced LFOs.
- `bench_ma3_perf`: `MA3_PERF_RACK=rk3idle` (the rk2 blocks, every unit on,
  no route) and `rk3` (the same with eight routes at work).
- Patchbench: `docs/patchbench-progress.md`, "RK3 modulation bus".

## Signatures

No pinned signature moved. The whole RK2 suite runs unchanged on this tree
(see "Suites"), and `test/ma_modbus.c` renders three factory patches through
a working five-kind chain with every unit on and a route at depth zero into
each block, on the vector engine, the scalar engine and frame by frame: the
bits of the chain without the bus in all nine cases. The perf bench's PCM
hashes agree too: `rk3idle` equals `rk2` on every case and engine
("Performance").

New values, compared against a referee rather than pinned: the modulated
chain renders `c61e07cee86fcb3b` (Tepih), `da157cd815f8857d` (Lead) and
`09cb85736b411c53` (Granica), the same on both engines and frame by frame.

## Gates

`test/ma_modbus.c` (`make check-rk3`), on this host (x86-64-v3; GCC 16.2.1
with LTO, Clang 22.1.8, `make sanitize`): 553 checks.

| Gate | Result |
|---|---|
| Exact bypass | Tepih, Lead, Granica; vector engine, scalar engine, frame by frame: units alone and a route between two sources on an empty chain equal no rack; the working chain with every unit on, and with eight routes at depth zero, equals the chain alone. A depth of zero keeps the bus out of the blocks. |
| Engines | With routes at work, two runs, the scalar engine and the per-frame render give the vector engine's bits. |
| LFO rate and phase | The sine against `sin()` over 10 s at 0.01, 1, 7.3 and 40 Hz and 44.1, 48, 96 and 192 kHz: worst error below 2e−4. |
| LFO shapes | Triangle ±1 with its slope as the largest step; saw and square reach ±1 and step by at most a full swing in 2 ms; hold takes 19 levels in 20 cycles with 2 ms steps; random stays in range with a smooth step. One seed gives one sequence, another seed another. |
| Sync and transport | A quarter note at 120 is 24,000 frames at 48 kHz, 1.5 Hz at 90. A transport start resets a synced LFO's phase and leaves a free one alone. An LFO's values do not depend on when its route came. |
| Follower | One frame late by construction; attack 10 ms reaches 63 % and release 100 ms falls to 37 % within 0.004 at all four rates; the larger channel's magnitude; back to exactly 0 in silence; +20 dB brings −26 dBFS to .5 and stops at 1; finite after a NaN and an infinity; a reset clears it. |
| Note envelope | Attack 10 ms, decay 100 ms, release 50 ms within 3 % of their frame counts; sustain exact; retrigger from the level it has; legato only after all keys are up. Through the pool: a note-on starts it, the sustain pedal holds the key, pedal up releases, a steal takes its key along, panic releases, a rack attached late learns the keys, a pool reset clears them. |
| Controls | An idle bus takes a knob at once; a bus in use ramps it over 288 frames at 48 kHz; out-of-range and NaN knobs are bounded. The effective macros equal the voice's (pressure into Gravitacija and Ruin, wheel into Bloom and Swarm, clamped at 1). |
| Mapping | 59 continuous targets (every kind and unit) against `pow`: worst relative error 2e−7; offset 0 is the value; clamped to the range. A 20 Hz sine at depth .25 on a utility's gain gives 10^(12 sin / 20) frame by frame, ±12 dB to 0.01 dB, worst error 3e−4 relative at all four rates: the smoother does not attenuate it. Two routes add (+6 and +12 dB give +18); a third clamps the sum at −24 dB; the authored value is untouched; a route follows its block through a reorder. |
| EQ route | A bell at 0 dB with a knob at 0 on its gain leaves every bit of 20,000 noise frames (−0 included); the knob at 1 gives +12.0 dB at the centre; a route into the frequency moves the bell away. |
| Mix route | A routed delay at mix 0 keeps its line (the echo is there when the knob opens it); an unrouted one keeps none; a route does not bring back a disabled block; the note envelope at negative depth ducks a utility to the dry signal and lets it back. |
| Sources into sources | A knob moves an LFO's rate (to within 1e−5 of 0.1 × 4000^.25 Hz) and depth; a knob moves the envelope's attack; the envelope closes an LFO; a synced LFO ignores routes into its rate. |
| Structure without clicks | A 220 Hz sine through a utility and an EQ; a route comes, changes depth, is replaced by two others, goes; the block goes with its route and comes back: the largest frame step stays within the step +12 dB gives the sine. Sixteen routes that wait for sixteen that leave are all in place 100 ms later. |
| Validation | 38 cases: units off with values, values out of range or not whole, routes to missing blocks, past the band count, into switches and counts, from units that are off, LFO into LFO, envelope into itself; an invalid spec is refused whole; pruning removes exactly the routes that lost their target. |
| Block against frame | `ma_rack_process` against `ma_rack_tick` on random chains with random buses, edits, knobs, keys, macros, tempo and transport starts between runs: 158,658 frames, 0 mismatches in the output, the sources, the LFO phase or the follower; 445 of 600 runs with a route at work; 23 wavefront runs where none was. |
| Sweeps | A random valid spec every 64 frames, knobs, keys and tempo moving, full-scale noise, 300,000 frames at 44.1 and 192 kHz: finite output, every source within ±1, 0 sanitizations. |

Hosted and desk tests: `test/hosted.c` writes and reads version 10 with
three units, five routes (a band's frequency, a reverb's mix, a saturator's
drive from a macro, an LFO's depth from a knob, the envelope's release from
the follower) and checks 24 malformed cases; a unit without a block; a route
without its block refused by the writer and dropped by pruning; the fullest
rack. `workbench/test/wb_test_w2w3.c` round-trips a `wbpatch=4` child and
refuses its keys under `wbpatch=3`. `test/ma3_midi.c` checks CC116..119 and
the effective macros on the map's rack. `workbench/pb/test/pb_rt_test.c`
sends a bus through the mailbox and knobs, wheel and pressure through the
event ring.

## Suites

On the final tree: `make all test` with GCC, `make test-clang` and
`make sanitize` exit 0 with 0 compiler warnings and no sanitizer report; the
three builds print the same check counts and the same hashes.
`check-core-symbols` (no `libm`, no allocation in the core, `ma_modbus.o`
included) and both audio-thread audits (Patchbench 23 references,
Workbench 9) pass.

| Suite | Checks, 0 failures |
|---|---:|
| Core (`build/test`) | 111,378 (unchanged) |
| Hosted | 215 (184 at RK2) |
| MIDI map | 22 |
| Architecture / character / stereo | 227 / 8,700 / 2,611 |
| Rack (`test/ma_rack.c`) | 545 (unchanged) |
| Modulation bus (`test/ma_modbus.c`) | 553 (new) |
| Circuit oscillator: analog / shape / couple | 68 / 68 / 31 |
| Pool parallel | 32 (16 cases × 4 executors) |
| Workbench desk / live | 411 (408) / 50 |
| Patchbench / RT | 879 / 88 (82) |
| CLI twins (`test/ma3_cli.py`, `test/ma3_perf_cli.py`) | 8 + 11 tests |

`test/ma3_midi.c` (its assertions grew by the knobs and the bus's macros),
`ma_glas`, the MA3-1 MIDI twins and the MA3-2 effects test pass.

`build/patchbench` and `build/workbench` were built from the final tree;
`make smoke-patchbench` and `make smoke-workbench` pass. The Patchbench
smoke runs with every unit on and five routes, draws the MOD editor in both
themes at 1920 and 2560 pixels, leaves `patches/mamutanalog/prizma.mapatch`
unchanged, and draws at most 48,368 vertices a frame before the RK2 pass
and 48,787 with seven blocks (gate 50,000; 48,421 and 48,791 at RK2). The
MOD editor was looked at in the smoke's screenshot only.

## Performance

Two runs of `run-ab.sh` (with `ab_table.py`, `ab-summary.md`,
`binary-sha256.txt`, `source-rev.txt`, `run.log` in each directory). A =
`bench_ma3_perf` from `e14b477`; B = this tree. Arms, all dry: no rack (0);
the rk2 rack, a saturator, a compressor and a delay at their initial
settings (R); B with `MA3_PERF_RACK=rk3idle`, the same blocks with every
source of the bus on and no route (I); B with `rk3`, the same with eight
routes at work (M). Tepih, Lead, Raster, Prizma and Granica with BCS off and
on, 8 slots, 128-frame blocks, scenario 3, 2048 measured blocks, user-space
PMU cycles, `taskset -c 2`, three epochs in rotating order, both engines:
360 runs a run. Each number is the median over the blocks of all three
epochs. VS Code and a browser were open during both runs and the load
average was 1.4 to 5.9; the operator accepted that noise as part of the
test.

**Run 1** (`build/rk3-perf-20261127-01/`) found a regression on the scalar
engine: B ran 6 % more cycles than A in every case, dry and with the rack,
with most spreads between epochs under 5 %; the vector engine was 2 %
faster. B's scalar blocks ran 12.5 % more instructions (7.56 M against
6.74 M on Tepih), the vector blocks 1.3 %. The cause was inlining, not new
work: no RK3 code runs in a dry block. Bisecting by reverting one file at a
time on a copy of the tree pointed to `ma_controls.c`, where the effective
macros moved into the shared `ma_macro_effective`. That changed GCC's
whole-program inlining budget, and the scalar build stopped inlining
`ml_source_substep` (eight calls a frame) and `ml_source_block` into the
voice's source block; out of line, the oscillator pair and its inputs go
through memory. A single LTO partition did not help (7.84 M). Marking
`ml_source_substep` always inline, and `ml_source_block` always inline at
width 1 (at width 8 GCC's own choice is the better one), brings the scalar
block to 6.58 M instructions, 2.3 % under A. The lanes stay at 1.3 % more
instructions with or without the marks and run fewer cycles than A. Every
pin is unchanged with the marks.

**Run 2** (`build/rk3-perf-20261127-02/`), the final tree:

| | auto (lanes): median / worst | scalar: median / worst |
|---|---|---|
| B dry (no rack) against A dry | 0.978× / 0.986× | 0.992× / 1.000× |
| B with the rk2 rack against A with it | 0.983× / 0.991× | 0.995× / 1.007× |
| Bus on, no route (I − R), M cycles a block | 0.010 / 0.017 | 0.012 / 0.025 |
| Eight routes at work (M − R), M cycles a block | 0.100 / 0.110 | 0.085 / 0.098 |

The PCM of A0 and B0 is identical in all 20 cases, and so is that of AR, BR
and BI (the bus with no route is RK2's rack bit for bit). Both comparisons
are inside the refactor gate (median ≤ +1 %, no case above +2 %); the
spreads between epochs are under 1 % in most cells and 3.6 % at most. Eight
routes cost about 0.1 M cycles a block, 6 to 7 % of an 8-slot lanes block
(1.3 to 1.7 M cycles) and about 2 % of a scalar one; recorded, not gated.
That includes running the rack frame by frame while a route is at work
(RKD40).

## Listening

`build/rk3-listen/` (inputs and their SHA256s in `inputs-sha256.txt`). All
files are `progression.mid` (four four-note chords, one every 2 s, 1.8 s
long) through `render_midi -I mamutanalog --voice-limit 32 -g 16 -t 4`.
Each modulated file has a partner that differs from it only by the bus.

| File | Rack | Partner | Peak | FNV-64 |
|---|---|---|---:|---|
| `rk3-tepih-dry.wav` | none | | 0.276 | `33ffd5cc75224d42` |
| `rk3-tepih-autopan.wav` | utility; LFO 1 sine .25 Hz, depth .4 into pan (±.8) | dry | 0.212 | `2d9b35bb138058b4` |
| `rk3-tepih-tremolo.wav` | utility at −6 dB; LFO 1 square synced to 1/8 at the file's 120, depth .125 into gain (±6 dB) | dry | 0.248 | `69c8d7bdf23488d0` |
| `rk3-tepih-duck.wav` | utility; note envelope 1 / 400 ms, sustain 0, depth −.25 into gain (−12 dB at each chord, back in about 300 ms) | dry | 0.276 | `5de2f733f9923a5f` |
| `rk3-tepih-delay-static.wav` | delay 350 ms, ping-pong, feedback .45, cuts 150 Hz and 4.5 kHz, mix .35 | | 0.210 | `c0e071890a053427` |
| `rk3-tepih-delay-wow.wav` | the same; LFO 1 sine .7 Hz, depth .004 into time (±4 %), LFO 2 random 3 Hz, depth .15 into the high cut | delay-static | 0.180 | `a898379fbac2f758` |
| `rk3-lead-sweep-static.wav` | EQ: one high cut at 800 Hz, Q 2 | | 0.309 | `ad5ff027b75d0274` |
| `rk3-lead-sweep.wav` | the same; LFO 1 triangle synced to 1/1, depth .2 into the frequency (±2.2 octaves) | sweep-static | 0.299 | `355e2e98590b3ddb` |
| `rk3-lead-follow-static.wav` | saturator, drive .2, triode | | 0.264 | `a4bd6411891cedf1` |
| `rk3-lead-follow.wav` | the same; follower 5 / 150 ms, +20 dB, depth .6 into drive | follow-static | 0.261 | `11b9df5bfca0795c` |

`render.sh` in that directory renders the set and writes `renders.txt`.
Every render reported "two runs identical". The dry file has the FNV of
RK2's `rk2-tepih-dry.wav`.

## Open

- A look at the MOD editor on a display.
- Every value marked [decision] in RKD37 and RKD41 is unjudged by ear: the
  2 ms edges, the follower's +20 dB and its times, the envelope's initial
  times.
- The Workbench desk and its live path pass the patch's bus on but have no
  knobs (CC116..119 reach only `ma_midi_map`, so `render_midi` and its twins).
- Bench snapshots still store the patch only (as in RK1 and RK2); knobs,
  wheel and pressure are not saved by design (RKD45).
- A scalar-path regression of this kind is invisible to the PCM pins: watch
  `nm build/bench_ma3_perf` for out-of-line `ml_source_*` and the scalar
  instructions a block after changes far from the voice.
- RK3b (the same bus into the voice's smoothed controls) is next.
