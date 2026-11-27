# RK3b — the modulation bus into the voice

2026-11-27. Plan and decisions: `docs/ma-rack-plan.md` (RKD46..RKD50).
Built on top of `aa5eaca` (RK3). The functional gates pass on GCC, Clang
and the sanitizer build. The scalar engine is inside the refactor gate of
`bench_ma3_perf`. The vector engine is about 1.3 % over A at the median, an
LTO partitioning effect that a control run isolates; the operator accepted
that deviation on 2026-11-27 ("Performance").

## What landed

Core (`src/ma_voice.c`, `src/ma_glas.c`, `src/ma_lanes.c`, `src/ma_pool.c`,
`src/ma_rack.c`, `src/ma_modbus.c`, declarations in `src/mamutanalog.h`):

- **Targets** (RKD47). `MA_MOD_ID_VOICE` names the voice as a route's
  block. The param is one of 41 `ma_voice_target`s:
  - each VCO's five waveform levels, pulse width and two shaper levels;
  - VCO 2 level and fine tune;
  - sync, sync softness, cross-mod and noise;
  - Raster mix, position and warp;
  - BCS amount and regime;
  - Mozaik mix, slope, contrast and drift;
  - mixer pressure;
  - the filter's cutoff, resonance, drive, envelope amount and key tracking;
  - the formant mix, vowel and shift, and the grain mix;
  - body drive and width.

  `ma_voice_target_info` gives each target's range, which is its patch
  field's.
- **Where the offset lands** (RKD46). Every voice holds a pointer to this
  frame's offsets (`ma_synth.mod`, a mask and 41 sums). `fill_render_controls`,
  the per-voice front that both engines share, moves the routed controls
  after the smoothers and clamps them to their domain:
  - linear values move by sum × range;
  - the cutoff moves by sum × 9.97 octaves and stays under .42 of the sample
    rate;
  - the Mozaik slope snaps to its detents after the offset.

  The Glas controls move in `ma_glas_prepare_controls`, and a route into a
  Glas mix brings Glas in as the patch value would. The pool's body drive
  and width move in its output front. An empty mask costs one test, and a
  sum of exactly 0 leaves the value alone.
- **One run ahead** (RKD48). The pool renders its voices up to 256 frames
  ahead of the mix, so it first asks the rack for the run's offsets
  (`ma_rack_voice_ahead`). The rack steps the bus over those frames and keeps
  one snapshot per frame (`ma_mod_frame`: sources, depths, follower
  settings, rack activity); its own ticks then replay the snapshots frame by
  frame. The run is one frame long in two cases:
  - a route into the voice, or a source such a route steps, hears the
    follower;
  - a route is leaving or waiting for a place.

  A one-frame run stays on the audio thread. A frame the pool does not pass
  through the rack (not finite) is handed back unheard (`ma_rack_skip`).
- **Layout.** `ma_synth` keeps its size (2,848 bytes) and every field keeps
  its RK3 offset except two cold ones: the pointer takes the line of the
  last smoothers and the noise state, `width` and `crossfeed` move to the
  end, and the release counter fills a padding hole. A pool slot stays 45
  cache lines. `ma_voice_pool` grows by the run's offsets
  (`mod_run`, 45,056 bytes) at its end, so nothing above them moves:
  364,136 bytes. `ma_rack` grows by the 256 snapshots, to 9,102,768 bytes
  (+37,256), of which the bus is 39,112.

Hosted:

- `.mapatch` **version 11** and **`wbpatch=5`** (RKD49):
  `mod.route.<n>.target=voice`, with the patch field's key as the param
  (`param=filter.cutoff_hz`). A rack without a route into the voice writes
  the version it wrote before. Version 10 refuses `target=voice`.
- `bench_ma3_perf`: `MA3_PERF_RACK=rk3b` (the rk2 blocks plus eight routes
  at work into the voice) and `rk3bf` (the same, one of them from the
  follower, so the voices run one frame at a time).
- Patchbench (RKD50): every module control is a target. A routed control
  shows the band its routes can move it over and, with audio on, its live
  value. With a source armed, a click on any module control makes the
  route. The MOD editor lists the voice targets as "voice: Module label".
  The probe voice does not run the bus, so the module pictures show the
  authored sound.

## Signatures

No pinned signature moved. The RK3 suite runs unchanged on this tree. The
listening set's dry files have the FNV of RK3's renders of the same patch,
and the perf bench's dry and rk2 PCM is the same for A and B in all 20 cases
("Performance").

## Gates

`test/ma_modbus.c` (`make check-rk3`, which now covers RK3b): 758 checks
(553 at RK3).

| Gate | Result |
|---|---|
| Exact bypass | Tepih, Lead, Granica and a patch with every module on; vector engine, scalar engine, frame by frame: sixteen routes into voice targets at depth 0, or from a knob at 0, give the bits of no rack, and the same beside a working chain gives the chain's bits. |
| Engines | A spec with routes into the voice and the rack: the scalar engine and the per-frame tick give the vector engine's bits; block sizes 1, 17 and 1000 give the bits of 128. Both with and without a route from the follower (one-frame runs). |
| Every target | Each of the 41 targets has a range, moves the sound, and gives the same bits on both engines. For the 28 targets that are a plain patch field, a route from a knob gives the bits of the patch with that field moved by the route's share. |
| Glas | A route into the formant mix of a patch without Glas equals the patch with that mix, on both engines. |
| Cutoff | A knob at depth .1 moves the cutoff by a tenth of its 9.97 octaves (to .02). |
| Validation | An LFO that is off cannot drive the voice; a target past the list is refused. |

Hosted and desk tests:
- `test/hosted.c` writes and reads version 11 (an LFO into the cutoff, a
  macro into the vowel), keeps version 10 for a bus without a voice route,
  refuses a voice route under a version 10 header and three params that
  are not voice targets, and checks that each of the 41 targets is a patch
  field with that field's range.
- `workbench/test/wb_test_w2w3.c` round-trips a `wbpatch=5` child.
- `workbench/pb/test/pb_rt_test.c` sends a voice route through the mailbox
  and back.

## Suites

On the final tree: `make all test` with GCC, `make test-clang` and
`make sanitize` exit 0 with 0 compiler warnings and no sanitizer report; the
Clang and sanitizer builds print the same check counts as GCC.
`check-core-symbols` (no `libm`, no allocation in the core) and both
audio-thread audits (Patchbench 23 references, Workbench 9) pass.

| Suite | Checks, 0 failures |
|---|---:|
| Core (`build/test`) | 111,378 (unchanged) |
| Hosted | 261 (215 at RK3) |
| MIDI map | 22 |
| Architecture / character / stereo | 227 / 8,700 / 2,611 |
| Rack (`test/ma_rack.c`) | 545 (unchanged) |
| Modulation bus (`test/ma_modbus.c`) | 758 (553) |
| Circuit oscillator: analog / shape / couple | 68 / 68 / 31 |
| Pool parallel | 32 (16 cases × 4 executors) |
| Workbench desk / live | 414 (411) / 50 |
| Patchbench / RT | 879 / 92 (88) |
| CLI twins (`test/ma3_cli.py`, `test/ma3_perf_cli.py`) | 8 + 11 tests |

`build/patchbench` and `build/workbench` were built from the final tree;
`make smoke-patchbench` and `make smoke-workbench` pass. The Patchbench
smoke adds two routes into the voice, leaves
`patches/mamutanalog/prizma.mapatch` unchanged, and draws at most 48,376
vertices a frame before the RK2 pass and 48,795 with seven blocks (gate
50,000; 48,368 and 48,787 at RK3).

## Performance

Three runs, each a directory under `build/` with its scripts, tables,
`binary-sha256.txt` and `source-rev.txt`. A = `bench_ma3_perf` from
`aa5eaca`. The arms of `run-ab.sh`, all dry:
- 0: no rack;
- R: the rk2 rack (a saturator, a compressor and a delay at their initial
  settings);
- V: B with `rk3b` (the rk2 blocks and eight routes at work into the
  voice);
- F: B with `rk3bf` (the same, one route from the follower, so the voices
  run one frame at a time).

Tepih, Lead, Raster, Prizma and Granica with BCS off and on, 8 slots,
128-frame blocks, scenario 3, 2048 measured blocks, user-space PMU cycles,
`taskset -c 2`, three epochs in rotating order. Each number is the median
over the blocks of all three epochs. VS Code and a browser were open; the
operator accepted that noise as part of the test (RK3).

**Run 01** (`build/rk3b-perf-20261127-01/`, the first RK3b tree, both
engines). The scalar engine is inside the gate: 1.003× of A dry. The vector
engine is not: 1.022× dry (worst 1.027×) and 1.016× with the rack, in every
case, with spreads between epochs of 0.2 to 2 % in most cells. B's dry
vector blocks ran 0.14 % *fewer* instructions than A's; no RK3b code runs in
a dry block beyond a null test per voice. The search, on copies of the tree
with `perf stat`:

- **Layout.** In that tree `ma_synth` had grown by the pointer (a pool slot
  went from 2,880 to 2,888 bytes and lost its alignment to cache lines), and
  `mod_run` sat in the middle of the pool, so 45 KB of fields moved. Both
  are fixed in the final tree: `ma_synth` keeps every RK3 offset and
  `mod_run` comes last ("What landed"). `run_banks` no longer stores a null
  pointer into eight slots every frame. Together these brought the dry
  vector delta from about 2.2 % to about 1.3 %.
- **Code generation.** The rest follows the link, not the code. Reverting
  `src/ma_voice.c` alone (V5: no `apply_voice_mod`) gives A's cycles. The
  other function bodies of that file are unchanged, yet `ma_lanes_tick`,
  whose source is the same in A and B, comes out 720 bytes larger with a
  stack frame of 0x4440 bytes instead of 0x3d60, and 75 more aligned vector
  moves (spills). Its inlining report into `ma_lanes_tick` is identical,
  `-fno-ipa-ra` changes neither frame, and the change follows GCC's LTO
  partitioning: with `-flto-partition=one` or `1to1`, A and B both get a
  frame of 0x4700 and the same cycles. Making `apply_voice_mod` cold, always
  inline, called on a local copy, or called from `ma_lanes_tick` after
  `ma_voice_front_a_pitch` does not restore 0x3d60.

**Run 02** (`build/rk3b-perf-20261127-02/`, `table.py`, `summary.md`): a
control on the vector engine, dry. A and B as the Makefile links them, and
the same objects linked with `-flto-partition=one` (A1, B1):

| Dry, engine auto | median | worst | best |
|---|---:|---:|---:|
| B against A (default link) | 1.0135× | 1.0173× | 1.0070× |
| B1 against A1 (one partition) | 1.0047× | 1.0150× | 0.9998× |
| A1 against A | 1.0168× | 1.0286× | 1.0136× |

With the partitioning held fixed, B is inside the gate. A's default link is
about 1.7 % faster than its own single-partition link: run 01's baseline
had a favourable `ma_lanes_tick`, and RK3b's added code moved the partition
boundaries away from it.

**Run 03** (`build/rk3b-perf-20261127-03/`, the final tree, both engines,
360 runs):

| | auto (lanes): median / worst | scalar: median / worst |
|---|---|---|
| B dry (no rack) against A dry | 1.0138× / 1.0265× | 1.0027× / 1.0041× |
| B with the rk2 rack against A with it | 1.0114× / 1.0230× | 1.0033× / 1.0045× |
| Eight voice routes (V − R), M cycles a block | 0.201 / 0.211 | 0.217 / 0.233 |
| The same, one from the follower (F − R) | 0.291 / 0.296 | 0.214 / 0.240 |

The PCM of A0 and B0 is identical in all 20 cases, and so is that of AR and
BR. The spreads between epochs are under 2.5 % in every cell. The scalar
engine is inside the refactor gate (median ≤ +1 %, no case above +2 %). The
vector engine is outside it by 0.1 to 0.4 % at the median and 0.3 to 0.7 %
in the worst case. Run 02 puts that on the link's partitioning rather than
on RK3b's work; the operator accepted the deviation on 2026-11-27.

Eight routes into the voice cost about 0.2 M cycles a block: 12 to 16 % of
an 8-slot lanes block (1.3 to 1.7 M cycles) and 4 to 6 % of a scalar one.
Recorded, not gated. With a route from the follower, the lanes run one
frame at a time and the voice banks lose their run, about 0.29 M cycles; the
scalar engine runs frame by frame anyway and pays nothing more.

## Listening

`build/rk3b-listen/` (inputs and their SHA256s in `inputs-sha256.txt`).
Every file is `progression.mid` (four four-note chords, one every 2 s, 1.8 s
long) through `render_midi -I mamutanalog --voice-limit 32 -g 16 -t 4`. The
rack holds no block, so each file differs from its patch's dry file only by
routes into the voice.

| File | Routes | Peak | FNV-64 |
|---|---|---:|---|
| `rk3b-tepih-dry.wav` | none | 0.276 | `33ffd5cc75224d42` |
| `rk3b-tepih-pwm.wav` | LFO 1 sine .3 Hz into VCO 1 pulse width (depth .3) and pulse level (.25) | 0.287 | `95d997070c8a7f3a` |
| `rk3b-tepih-swell.wav` | note envelope 300 / 1000 ms, sustain .3, release 600 ms, into the cutoff (depth .15, about 1.5 octaves) | 0.275 | `9af97816cb43919c` |
| `rk3b-tepih-voice-glas.wav` | note envelope 150 / 800 ms, sustain .4, into the formant mix (.35); LFO 1 sine .5 Hz into the vowel (.3) | 0.255 | `f88b2055514ee46f` |
| `rk3b-tepih-width-lfo.wav` | LFO 1 sine .4 Hz into the width (.4) | 0.292 | `90ed42e17aefc237` |
| `rk3b-lead-dry.wav` | none | 0.260 | `9f07a115f3f89a20` |
| `rk3b-lead-cutoff-lfo.wav` | LFO 1 triangle synced to 1/2 into the cutoff (depth −.12, about 1.2 octaves) | 0.260 | `962cc6897e057ff2` |
| `rk3b-lead-follow-drive.wav` | follower 5 / 150 ms, +20 dB, into the filter drive (.5) | 0.320 | `034bd7ac6d16d0fd` |

`render.sh` in that directory renders the set and writes `renders.txt`.
Every render reported "two runs identical". Both dry files have the FNV of
the same render on `aa5eaca`.

## Open

- The vector engine's dry delta against `aa5eaca` (1.014× median, 1.027×
  worst in run 03) was accepted, not fixed. The next perf A/B compares
  against this tree, so it starts from the 0x4440 frame. Changing the
  Makefile's partitioning would slow A and B alike (A1 against A).
- A dry-path regression of this kind is invisible to the PCM pins and to
  instruction counts. Watch the stack frame of `ma_lanes_tick`
  (`objdump -d build/bench_ma3_perf`, 0x3d60 at RK3, 0x4440 here) after
  changes anywhere in the voice's translation units.
- The Workbench desk passes the patch's voice routes on but has no knobs,
  as at RK3.
- RK4 (one per-voice insert slot) is next.
