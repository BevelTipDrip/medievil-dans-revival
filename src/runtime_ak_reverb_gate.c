/* SPDX-License-Identifier: GPL-2.0-or-later */
/* GOW3_AK_REVERB_GATE=2 (card research/patches/ue4/ak-reverb-gate.md, research/docs/study-wwise-per-frame.md R1b): the
 * Wwise late-reverb lookup of a ticking AkComponent at most once per 1/60 s (src/ak_reverb_hook.h: the stub, the
 * table). Release and dev builds (a game patch). With the dev build's GOW3_PHYSX_QUERY_STATS on, every call reaches
 * the helper and its outcome is counted per frame (lookups run / skipped by R1a / skipped by R1b).
 * Hot path (mode 2, no stats): the clock (QueryPerformanceCounter / CLOCK_MONOTONIC), one set of the table (two
 * relaxed 64-bit loads, at most one store). No lock, no allocation, no log line. */
#define _GNU_SOURCE
#include "runtime.h"
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#endif
#include "ak_reverb_hook.h"
#include "runtime_ak_reverb_gate.h"
#if GOW3_DEV_TOOLS
#include "runtime_physx_queries.h"
#endif

static int gate_mode;
#if GOW3_DEV_TOOLS
static int gate_counting;
#endif
static unsigned gate_shift;    /* clock ticks >> shift = the table's time unit (between 2^-17 and 2^-16 s) */
static uint32_t gate_interval; /* units: a lookup runs when at least this many passed (> 1/60 s, see start) */
static uint64_t gate_frequency;
static uint64_t gate_table[2 * MEDIEVIL_AK_GATE_SETS];

static inline uint64_t gate_clock(void) {
#ifdef _WIN32
    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    return (uint64_t)counter.QuadPart;
#else
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000u + (uint64_t)t.tv_nsec;
#endif
}

void runtime_ak_reverb_gate_start(int mode, int counting) {
#ifdef _WIN32
    LARGE_INTEGER frequency;
    QueryPerformanceFrequency(&frequency);
    gate_frequency = (uint64_t)frequency.QuadPart;
#else
    gate_frequency = 1000000000u;
#endif
    gate_shift = 0;
    while ((gate_frequency >> (gate_shift + 1)) >= 65536) ++gate_shift;
    /* Floored times differ by at most one unit from the true difference, so a difference of
     * ceil(1/60 s in units) + 1 is always more than 1/60 s. */
    const uint64_t unit = (uint64_t)1 << gate_shift;
    gate_interval = (uint32_t)((gate_frequency / 60 + unit - 1) / unit) + 1;
    gate_mode = mode;
#if GOW3_DEV_TOOLS
    gate_counting = counting;
#else
    (void)counting; /* the stats are a dev-build tool */
#endif
}

double runtime_ak_reverb_gate_interval_ms(void) {
    return gate_frequency ? (double)gate_interval * (double)((uint64_t)1 << gate_shift) * 1000.0 / (double)gate_frequency
                          : 0.0;
}

ABI uint32_t runtime_ak_reverb_gate(uintptr_t component, uint32_t tick_state) {
    uint32_t run = tick_state != 0;
    int kind_skip_time = 0;
    if (run && gate_mode >= 2) {
        run = (uint32_t)medievil_ak_gate_should_run(gate_table, component, (uint32_t)(gate_clock() >> gate_shift),
                                                    gate_interval);
        kind_skip_time = !run;
    }
#if GOW3_DEV_TOOLS
    if (gate_counting)
        runtime_physx_queries_count(run ? PQ_KIND_AK_LOOKUP : kind_skip_time ? PQ_KIND_AK_SKIP_TIME : PQ_KIND_AK_SKIP_TICK);
#else
    (void)kind_skip_time;
#endif
    return run;
}
