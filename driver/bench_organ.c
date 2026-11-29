/* ORG-PERF P0: hosted timing of the organ chain (docs/organ-perf-plan.md).
 * Event dispatch and hashing stay outside the measured block. Pin the
 * process externally (taskset); run several processes for best/median. */
#define _GNU_SOURCE
#include "../src/tonewheel.h"
#include <errno.h>
#include <inttypes.h>
#include <linux/perf_event.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

enum { RATE = 48000, FRAMES = 128, WARMUP = 64, CASES = 5, STAGES = 4 };

static const char *const case_name[CASES] = {
    "idle", "chord", "chord_c3", "full", "worst",
};
/* Each stage adds one part of the chain: generator alone, the organ tick
 * (contacts, scanner, swell), drive, rotary. Differences give the shares. */
static const char *const stage_name[STAGES] = {
    "gen", "organ", "mono", "stereo",
};
static const uint8_t chord[] = { 48, 52, 55, 59, 60, 64, 67, 71, 72, 76 };
enum { CHORD_N = sizeof chord };

static tw_instrument ins;
static int engine = TW_ENGINE_AUTO; /* ORG_PERF_ENGINE=auto|scalar */

static int pmu_fd = -1;

static int pmu_event(uint64_t config, int group) {
    struct perf_event_attr a = {
        .type = PERF_TYPE_HARDWARE, .size = sizeof a, .config = config,
        .disabled = group < 0, .exclude_kernel = 1, .exclude_hv = 1,
        .read_format = PERF_FORMAT_GROUP,
    };
    return (int)syscall(SYS_perf_event_open, &a, 0, -1, group, 0UL);
}

static const char *pmu_open(void) {
    int leader = pmu_event(PERF_COUNT_HW_CPU_CYCLES, -1);
    if (leader < 0) return strerror(errno);
    if (pmu_event(PERF_COUNT_HW_INSTRUCTIONS, leader) < 0
        || ioctl(leader, PERF_EVENT_IOC_ENABLE, PERF_IOC_FLAG_GROUP)) {
        close(leader);
        return strerror(errno);
    }
    pmu_fd = leader;
    return "cycles+instructions user";
}

typedef struct { uint64_t cycles, instructions; } pmu_sample;

static pmu_sample pmu_read(void) {
    uint64_t v[3] = { 0 }; /* nr, cycles, instructions */
    if (pmu_fd >= 0 && read(pmu_fd, v, sizeof v) != (ssize_t)sizeof v) {
        perror("pmu read");
        exit(1);
    }
    return (pmu_sample){ v[1], v[2] };
}

static uint64_t ns_now(void) {
    struct timespec t = { 0 };
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t);
    return (uint64_t)t.tv_sec * 1000000000u + (uint64_t)t.tv_nsec;
}

static int cmp_u64(const void *a, const void *b) {
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return (x > y) - (x < y);
}

static void setup(int c) {
    tw_instrument_init(&ins, RATE);
    tw_generator_set_engine(&ins.organ.gen, engine);
    if (c == 0) return;
    static const uint8_t full_reg[TW_DRAWBARS] = { 8, 8, 8, 8, 8, 8, 8, 8, 8 };
    tw_organ_set_registration(&ins.organ, full_reg);
    tw_organ_set_percussion(&ins.organ, true, true, false, true);
    if (c >= 2) tw_organ_set_vibrato(&ins.organ, TW_VIB_C3);
    if (c >= 3) {
        tw_instrument_set_drive(&ins, 0.5f);
        tw_rotary_set_mode(&ins.rotary, TW_ROT_TREMOLO);
    }
    if (c == 4) tw_organ_set_wear(&ins.organ, 1.0f);
    for (int k = 0; k < CHORD_N; k++) tw_organ_note(&ins.organ, chord[k], true, 100);
}

/* The worst case streams key depth on every held key, between blocks: a
 * triangle over the travel, 32 blocks a period, offset per key. */
static void control(int c, unsigned b) {
    if (c != 4) return;
    for (int k = 0; k < CHORD_N; k++) {
        unsigned t = (b + 3u * (unsigned)k) % 32u;
        int depth = (int)(t < 16 ? t : 32 - t) * 127 / 16;
        tw_organ_note_depth(&ins.organ, chord[k], depth);
    }
}

static void render(int stage, float out[2 * FRAMES]) {
    for (int i = 0; i < FRAMES; i++) {
        tw_stereo s = { 0 };
        switch (stage) {
        case 0: {
            tw_frame f = tw_generator_tick(&ins.organ.gen);
            s.l = f.keyed + f.percussion + f.leak;
            break;
        }
        case 1: s.l = tw_organ_tick(&ins.organ); break;
        case 2: s.l = tw_instrument_tick(&ins); break;
        default: s = tw_instrument_tick_stereo(&ins); break;
        }
        out[2 * i] = s.l;
        out[2 * i + 1] = s.r;
    }
}

int main(int argc, char **argv) {
    unsigned blocks = argc > 1 ? (unsigned)strtoul(argv[1], nullptr, 10) : 2048;
    if (blocks < 1 || blocks > 1u << 20) {
        fputs("usage: bench_organ [blocks]\n", stderr);
        return 2;
    }
    const char *e = getenv("ORG_PERF_ENGINE");
    if (e && strcmp(e, "auto") && strcmp(e, "scalar")) {
        fputs("ORG_PERF_ENGINE must be auto or scalar\n", stderr);
        return 2;
    }
    if (e && !strcmp(e, "scalar")) engine = TW_ENGINE_SCALAR;
    uint64_t *cyc = calloc(blocks, sizeof *cyc);
    uint64_t *ins_n = calloc(blocks, sizeof *ins_n);
    uint64_t *ns = calloc(blocks, sizeof *ns);
    if (!cyc || !ins_n || !ns) return 1;

    const char *pmu = pmu_open();
    printf("# bench_organ rate=%d frames=%d blocks=%u warmup=%d engine=%s pmu=%s cc=%s\n",
           RATE, FRAMES, blocks, WARMUP, engine == TW_ENGINE_SCALAR ? "scalar" : "auto",
           pmu, __VERSION__);
    puts("case,stage,cyc_med,cyc_p99,cyc_max,ins_med,us_med,us_p99,us_max,fnv");

    static float out[2 * FRAMES];
    for (int c = 0; c < CASES; c++)
        for (int st = 0; st < STAGES; st++) {
            setup(c);
            for (unsigned b = 0; b < WARMUP; b++) {
                control(c, b);
                render(STAGES - 1, out);
            }
            uint64_t h = 0;
            for (unsigned b = 0; b < blocks; b++) {
                control(c, WARMUP + b);
                uint64_t t0 = ns_now();
                pmu_sample p0 = pmu_read();
                render(st, out);
                pmu_sample p1 = pmu_read();
                uint64_t t1 = ns_now();
                cyc[b] = p1.cycles - p0.cycles;
                ins_n[b] = p1.instructions - p0.instructions;
                ns[b] = t1 - t0;
                h = tw_fnv1a64(out, sizeof out, h);
            }
            qsort(cyc, blocks, sizeof *cyc, cmp_u64);
            qsort(ins_n, blocks, sizeof *ins_n, cmp_u64);
            qsort(ns, blocks, sizeof *ns, cmp_u64);
            unsigned med = blocks / 2, p99 = (blocks * 99 + 99) / 100 - 1;
            printf("%s,%s,%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64
                   ",%.2f,%.2f,%.2f,%016" PRIx64 "\n",
                   case_name[c], stage_name[st], cyc[med], cyc[p99], cyc[blocks - 1],
                   ins_n[med], ns[med] * 1e-3, ns[p99] * 1e-3, ns[blocks - 1] * 1e-3, h);
        }
    free(cyc);
    free(ins_n);
    free(ns);
    return 0;
}
