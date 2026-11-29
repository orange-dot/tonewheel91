# ORG-PERF P0 — organ baseline and stage attribution, 2026-11-29

**Result.** The organ chain costs **1.35 M cycles per 128-frame block** in
the worst case (GCC, median of five processes), about 454 µs of the 2.667 ms
deadline (17 % of one core at the turbo clock). The **generator is 90 % of
it**, constant across all five cases, as its doctrine says. Everything after
the generator, scanner and rotary included, is under 11 %.

The hot wheel function is scalar, out of line and branchy: about 14 branch
mispredictions per sample per wheel bank.

GCC and Clang produce bit-identical PCM in every case and stage. Denormal
assists are zero. No core code changed for this measurement.

## Setup

- **Code.** Commit `b94bd9e` plus the new hosted `driver/bench_organ.c`,
  `make bench-organ` and `test/organ_perf_summary.py`.
- **Artifacts.** `build/organ-perf-20261129-01/`: five CSVs per compiler,
  summaries, the commit and the tree status.
- **Host.** i7-4600U, turbo on. Pinned to CPU 2 (`taskset -c 2`); its SMT
  sibling CPU 3 was not isolated. Background load average was 0.7.
- **Toolchains.** GCC 16.2.1 and Clang 22.1.8, both with
  `-O2 -march=x86-64-v3 -flto=auto -ffp-contract=off`.
- **Runs.** Five processes per compiler, each 2048 measured blocks after 64
  warm-up blocks, inside `systemd-inhibit --what=sleep:idle`:

  ```sh
  taskset -c 2 build/bench_organ 2048 > $D/gcc-runN.csv
  python3 test/organ_perf_summary.py $D/gcc-run*.csv
  ```

- **Counters.** User-space cycles and instructions are read around each
  block; event dispatch and hashing stay outside the measured block.

## Cases and stages

| Case | Configuration |
|---|---|
| `idle` | Power-on defaults (wear 0.2, 888000000), no keys. |
| `chord` | Ten keys, all drawbars at 8, percussion on (3rd, fast, normal). |
| `chord_c3` | `chord` + vibrato C3. |
| `full` | `chord_c3` + drive 0.5 + rotary tremolo. |
| `worst` | `full` + wear 1 + a key-depth stream on all ten keys (a triangle over the travel between blocks). |

Each stage runs a separate instrument, warmed up identically on the full
stereo chain, and then times one level of the chain:

| Stage | What it times |
|---|---|
| `gen` | `tw_generator_tick` only. |
| `organ` | `tw_organ_tick`: event scan, contacts, generator, scanner, swell. |
| `mono` | `organ` + drive. |
| `stereo` | `mono` + rotary: the complete chain. |

## Results (GCC; median of five per-run medians, cycles per block)

| Case | gen | organ | mono | stereo | Instructions (stereo) |
|---|---:|---:|---:|---:|---:|
| idle | 1 215 636 | 1 229 997 | 1 230 405 | 1 228 668 | 1 902 568 |
| chord | 1 208 600 | 1 235 173 | 1 230 521 | 1 230 358 | 1 902 568 |
| chord_c3 | 1 212 113 | 1 293 688 | 1 295 148 | 1 293 883 | 1 986 408 |
| full | 1 212 056 | 1 293 134 | 1 309 219 | 1 336 006 | 2 033 079 |
| worst | 1 210 630 | 1 307 134 | 1 320 741 | **1 347 904** | 2 044 750 |

- **Spread.** Best-to-median spread is under 1 % in every row. Worst per-run
  `us_p99` is 650–980 µs: preemption by background load, not DSP variance.
- **Clang.** 2.7–3.2 % more cycles in every row, with 2–6 % fewer
  instructions. Full table: `clang-summary.csv`.
- **Signatures.** Identical between compilers and across all ten runs.
  Example: `worst,stereo` is `c5a73d4209cc416d`. These are the reference
  signatures for every later class-A step.
- **Time.** Median CPU time per block for `worst,stereo` is 453.6 µs with GCC
  and 463.8 µs with Clang.

### Stage shares, worst case (GCC)

| Part | Cycles a block | Share | Derived as |
|---|---:|---:|---|
| Generator | 1 210 630 | 89.8 % | `gen` |
| Scanner (C3) | ≈ 58 500 | 4.3 % | `chord_c3,organ` − `chord,organ` |
| Event scan, contacts, swell | ≈ 14 000–27 000 | 1–2 % | `organ` − `gen` in `idle` and `chord` (noise about ±5 k) |
| Depth stream | ≈ 14 000 | 1.0 % | `worst,organ` − `full,organ` |
| Rotary | 27 163 | 2.0 % | `worst`: `stereo` − `mono` |
| Drive | 13 607 | 1.0 % | `worst`: `mono` − `organ` |

### Generator profile

- **Cost per wheel.** About 9 460 cycles and 14 300 instructions a sample,
  so 104 cycles and 157 instructions per wheel per sample (IPC about 1.5).
- **No inlining or vectorization.** With GCC, `wheel_tick` stays an
  out-of-line function called 91 times a sample, and it is entirely scalar:
  no `ymm` register in `wheel_tick` or `tw_generator_tick`.
- **Branches.** `wheel_tick` has 17 conditional branches. Most of them are
  the quadrant folds of the four `tw_sin_turns` evaluations and the phase
  wraps. Only 2 of the selects became `vblendvps`.
- **Branch misses.** `perf stat` over a 256-block run of all cases and stages:

  | | Branches | Misses | Miss rate |
  |---|---:|---:|---:|
  | GCC | 1.17 G | 88.1 M | 7.5 % |
  | Clang | 0.65 G | 50.1 M | 7.7 % |

  At a typical 15–20-cycle penalty, GCC's misses are on the order of 15 % of
  all cycles.
- **Denormals.** `FP_ASSIST.ANY` (`r1eca`) is 0 for both builds. FTZ/DAZ
  would add nothing.

## Reading

- **Amdahl.** The generator bounds what any optimization can reach. Making
  everything except the generator free would save at most 10 %, and making
  only the generator 4× faster brings the chain to about 0.44 M cycles
  (3.1×).
- **P1 items, in light of this.**
  - The event gate is worth at most about 1–2 %.
  - The block entry point is about call overhead.
  - Branch-free `tw_sin_turns` is now justified by measurement: the
    disassembly shows the folds compile to branches, and the miss rate is
    material. It also applies to EP and Mamut, under the shared-kernel gate.
- **P2 is where the gain is.** Eight wheels a vector removes both the
  per-wheel call and the branches (selects), and the arithmetic then runs
  eight wide.
- **The sequential reduction left in P2** is about 3 × 91 dependent adds a
  sample, roughly 270–360 cycles of latency, against a generator that is
  9 460 cycles now. It becomes visible only once the lanes have cut the rest
  by several times. P2's measurement decides OPD3.

## Open for the operator

**OPD4: the target.** Proposal: the worst-case chain at or below **0.45 M
cycles a block** (3× faster; about 6 % of the deadline at 2.4 GHz). That
needs a generator at or below about 0.31 M, a 3.9× gain on the generator. If
P2 lands well short of that, the honest outcome is to record it and decide on
P3/P4 from the numbers, not to chase the target.
