"""ORG-PERF: summarize bench_organ runs (best and median across processes).

usage: python3 test/organ_perf_summary.py RUN.csv... [--base BASE.csv...]

Each RUN.csv is one bench_organ process. For every case and stage it prints
the best and the median (across runs) of the per-run median cycles a block,
the median instructions, the worst us_p99, and whether every run produced
the same PCM signature. With --base, it adds the speedup of the run set over
the base set (median against median) and checks that the signatures agree.
"""
import csv
import statistics
import sys


def load(paths):
    rows = {}
    for path in paths:
        with open(path) as f:
            for r in csv.DictReader(line for line in f if not line.startswith('#')):
                rows.setdefault((r['case'], r['stage']), []).append(r)
    return rows


def summary(runs):
    cyc = [int(r['cyc_med']) for r in runs]
    return {
        'best': min(cyc),
        'median': statistics.median(cyc),
        'ins': statistics.median(int(r['ins_med']) for r in runs),
        'p99': max(float(r['us_p99']) for r in runs),
        'fnv': {r['fnv'] for r in runs},
    }


def main(argv):
    base_paths = []
    if '--base' in argv:
        i = argv.index('--base')
        argv, base_paths = argv[:i], argv[i + 1:]
    if not argv:
        sys.exit(__doc__)
    runs, base = load(argv), load(base_paths) if base_paths else {}
    print('case,stage,cyc_best,cyc_median,ins_median,us_p99_worst,fnv'
          + (',speedup,fnv_vs_base' if base else ''))
    ok = True
    for key, rs in runs.items():
        s = summary(rs)
        fnv = next(iter(s['fnv'])) if len(s['fnv']) == 1 else 'MIXED'
        ok &= fnv != 'MIXED'
        line = f"{key[0]},{key[1]},{s['best']},{s['median']:.0f},{s['ins']:.0f},{s['p99']:.2f},{fnv}"
        if base:
            b = summary(base[key])
            same = fnv != 'MIXED' and b['fnv'] == {fnv}
            ok &= same
            line += f",{b['median'] / s['median']:.3f},{'same' if same else 'DIFFERENT'}"
        print(line)
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
