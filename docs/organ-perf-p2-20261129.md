# ORG-PERF P1, P2.0 and P2 — scalar cleanups, shared lane header, generator in lanes, 2026-11-29

**Result.** The organ chain now costs **0.312 M cycles per 128-frame block**
in the worst case with GCC (P0: 1.348 M, **4.32× faster**) and 0.298 M with
Clang (P0: 1.376 M, 4.62×). That is about 107 µs, or 4 % of the 2.667 ms
deadline.

- The generator alone went from 1.21 M to 0.192 M (6.3×).
- **Every PCM signature of the bench is the one P0 recorded**, in every case
  and stage, for both compilers and both engines.
- **No organ, EP or MA pin moved.**
- The OPD4 target (≤ 0.45 M) is met without the P3 re-pin.

Every step was class A in the plan's sense: bit-exact.

## What changed

**P1** (`src/generator.c`, `src/organ.c`, `src/tonewheel.h`):

- **Event gate.** `tw_organ.next_due` holds the earliest frame with a
  pending contact event. `schedule_key` lowers it, `panic` resets it, and
  `tw_organ_tick` walks the 61 keys only on a frame where an event is due.
  The keys are walked in the same order, and the scan recomputes
  `next_due`.
- **Inlining.** `wheel_tick` was forced inline; GCC had kept it as an
  out-of-line call, 91 times a sample. It was superseded in P2 by the kernel.
- **Rejected: a branch-free `tw_sin_turns` through bit masks.** The bits were
  identical and the branches disappeared, but the generator ran **23 %
  slower**: 1.83 M → 2.72 M instructions a block from the moves between
  integer and float registers. It was reverted, and `wheel_tick`'s
  disassembly was confirmed identical to P0's. The shared kernel is
  unchanged. P0's estimate that branch misses cost about 15 % of cycles did
  not hold as a reason for a scalar fix; the lanes answer the branches with
  vector blends.

**P2.0** (`src/lane_ops.h`, `src/ma_lane_ops.h`), per OPD2:

- The width-generic lane operations moved into the shared `lane_ops.h`; see
  the plan for the list.
- `ma_lane_ops.h` includes it and keeps the Mamut-only operations. Names are
  unchanged, and no Mamut source line changed beyond the include.
- **Mamut's `bench_ma3_perf` `.text` is byte-identical** to the pre-split
  build with GCC and with Clang (disassembly compared without addresses). A
  perf A/B is unnecessary for identical instructions.
- One finding for later readers: Mamut's `ml_sin_turns` fuses its Horner
  steps, so it is not the organ's sine. The organ has its own unfused
  `tw_ml_sin_turns`.

**P2** (`src/tw_wheel_kernel.h`, `src/generator_lanes.c`, `src/generator.c`,
`src/tonewheel.h`):

- **The kernel.** `tw_wheel_step` is the wheel model written once for
  `ML_W 1` and `ML_W 8`, with the float operations of the old `wheel_tick`
  in the same order and unfused. It returns each wheel's keyed, percussion
  and leak products.
- **The vector engine.** `generator_lanes.c` (`ML_W 8`) runs it over 12
  vectors and stores the products. `generator.c` sums them **in wheel
  order**, capturing `keyed_low` after wheel 16, so the totals are the same
  additions in the same order as before. The scalar engine (`ML_W 1`) calls
  the same kernel one wheel at a time and sums directly.
- **Padding.** The per-wheel banks are padded to `TW_WHEEL_LANES` = 96.
  Lanes 91–95 hold zero step, gains, level and depths, stay exactly zero,
  and are never summed.
- **Engine selection** (OPD6). `tw_generator_set_engine(g, TW_ENGINE_AUTO |
  TW_ENGINE_SCALAR)`; init selects AUTO.
  - AUTO uses the lanes when CPUID/XGETBV report AVX, FMA, AVX2 and OS YMM
    state. The check is inline `cpuid`/`xgetbv`, with no symbols.
  - `bool lanes` is the generator's last member. Every member before it is a
    float, so the two engines' states compare by `memcmp`.
- **Bench.** `ORG_PERF_ENGINE=auto|scalar` in `driver/bench_organ.c`.

## Gates

| Gate | Result |
|---|---|
| `make test`, GCC, LTO=1 | exit 0; core suite 111 382 checks, 0 failures |
| `make test`, GCC, LTO=0 (`build/lto0`) | exit 0 |
| `make test`, Clang (`build/clang`) | exit 0 |
| `make sanitize` (ASan, UBSan, float-cast-overflow; Clang, LTO=0) | exit 0 |
| `make check-core-symbols`, GCC and Clang | exit 0; `memset` the only unresolved symbol |
| Organ, EP and MA pins | unchanged (the suites above) |
| Bench PCM signatures vs P0 | identical in all 20 case × stage cells, both compilers, both engines |
| Mamut `bench_ma3_perf` `.text` after P1, P2.0 and P2 | byte-identical to `b94bd9e`, GCC and Clang |

The P1 tree had its own GCC LTO=1, LTO=0 and Clang runs, all exit 0 (logs in
`build/organ-perf-p1-20261129/`). Sanitizers first ran at the P2 gate, which
covers the P1 code too.

**Engine twin** (`test_engine_twin` in `test/test_organ.c`):

- **Script.** Two instruments, AUTO and SCALAR, follow one random script
  over 800 blocks of 128 frames, with more than 1000 events: notes with
  velocity, releases, key depth, drawbars, all four percussion tablets, every
  vibrato mode, wear 0, 0.2 and 1, swell, drive, rotary mode, and panic.
- **Comparison.** After every block it compares the stereo frames and the
  whole generator state bit for bit.
- **Planted faults.** Two faults in the vector path alone were each caught,
  then reverted (the sources compared identical afterwards):
  - the last vector skipped: several existing pins fail, and so does the
    twin;
  - the lanes not storing the shaft-rotation phase: the twin reports 99 948
    of 102 400 frames different, and the wear tests fail.

## Measurements

- **Runs.** `build/organ-perf-p2-20261129/`: five processes each for GCC and
  Clang, with AUTO and SCALAR engines, 2048 blocks each, `taskset -c 2`,
  under `systemd-inhibit`. Binaries and SHA-256 are in the same directory.
- **Summaries.** `test/organ_perf_summary.py <runs> --base <P0 runs>`.

Worst case, complete chain (`worst,stereo`), median cycles per block:

| | P0 | P1 | P2 | P2 vs P0 |
|---|---:|---:|---:|---:|
| GCC, AUTO | 1 347 904 | 1 270 387 | **312 339** | **4.32×** |
| Clang, AUTO | 1 375 897 | 1 346 274 | **297 569** | **4.62×** |
| GCC, SCALAR | — | — | 1 229 589 | 1.10× |
| Clang, SCALAR | — | — | 1 039 832 | 1.32× |

- **Time.** Median CPU time for `worst,stereo` is 106.8 µs with GCC and
  101.9 µs with Clang (P0: 453.6 / 463.8 µs).
- **Generator alone.** 0.192 M cycles a block with GCC and 0.193 M with
  Clang, in every case (constant cost holds), 6.3–6.5× faster.

Stage shares now, worst case (GCC):

| Part | Cycles a block | Share |
|---|---:|---:|
| Generator | 192 254 | 62 % |
| Scanner (C3) | ≈ 69 800 | 22 % |
| Rotary | 26 053 | 8 % |
| Drive | 12 594 | 4 % |
| Event scan, contacts, depth stream | ≈ 11 000 | 4 % |

The scanner, untouched, is now the second term: the serial 18-section
tridiagonal solve, about 545 cycles a sample.

## P3 probe (OPD3), not landed

The cost of the in-order reduction was measured on a scratch copy of the
tree; its bits differ by construction.

- **Naive.** Summing the stored products in lane order in scalar C loops was
  0.85×, *slower*.
- **In registers.** Accumulating the four partial sums (keyed low, keyed
  high, percussion, leak) as vectors inside the lane step, followed by a
  fixed 8 → 1 tree, was **1.10× on the generator and 1.056× on the worst
  chain** (0.312 M → 0.296 M; three runs, GCC). Every organ signature changes.

That is the whole value P3 can add: about 5 % of the chain, against a
deliberate re-pin of every organ signature and the retirement of the
`PRE_M7_*` anchors. The target is already met with 30 % margin.
**Decided (OPD3, 2026-11-29): P3 is skipped.** ORG-PERF closes on class-A
work alone.
