/* SPDX-License-Identifier: GPL-2.0-or-later */
/* GOW3_DT_BANK=1 (card research/patches/ue4/dt-bank.md; src/dt_bank_hook.h: the site table, the stub, the bank): the
 * game's DeltaTime in whole paced periods. The wrapper runs UEngine::UpdateTimeAndHandleMaxTickRate unchanged (all its
 * branches, limiter, clamps), then replaces FApp::DeltaTime with the bank's value; the pace comes from the GPU library
 * (gow3gpu_paced_period_s: display lock's fitted frame period, the limiter's period under VRR, Reflex's interval).
 * Release and dev builds. Once a game frame: one atomic load, a few double operations; log lines only when the bank
 * engages or steps aside (first 20, then powers of two), and a summary at exit. */
#include "runtime.h"
#include <stdio.h>
#include <stdlib.h>
#include "dt_bank_hook.h"
#include "gpu/gow3gpu.h"

typedef ABI void (*UpdateTimeFn)(void *engine);
static UpdateTimeFn dt_original;
static double *dt_value;
static MedievilDtBank dt_bank;
static int dt_last_why = -1;
static unsigned long long dt_frames, dt_held, dt_changes, dt_multi;

static const char *const dt_why_names[] = {"held to the pace", "no fixed pace (uncapped / no limiter)",
                                           "a load / pause / hitch", "not holding the pace (more than 5 % off)"};

static void dt_bank_report(void) {
    if (!dt_frames) return;
    printf("DeltaTime bank: %llu frames, %llu held to the pace (%.1f %%), %llu of them given 2 or more periods, %llu "
           "changes of state\n", dt_frames, dt_held, 100.0 * (double)dt_held / (double)dt_frames, dt_multi, dt_changes);
    fflush(stdout);
}

ABI void runtime_dt_bank_tick(void *engine) {
    dt_original(engine);
    const double measured = *dt_value;
    const double period = gow3gpu_paced_period_s();
    int why = DT_BANK_NO_PACE;
    const double out = medievil_dt_bank_step(&dt_bank, measured, period, &why);
    *dt_value = out;
    ++dt_frames;
    if (why == DT_BANK_HELD) {
        ++dt_held;
        if (out > 1.5 * period) ++dt_multi;
    }
    if (why != dt_last_why) {
        const unsigned long long k = ++dt_changes;
        if (k <= 20 || (k & (k - 1)) == 0) {
            printf("DeltaTime bank: %s (pace %.3f ms, this frame %.3f ms measured -> %.3f ms) [%llu changes]\n",
                   dt_why_names[why], period * 1e3, measured * 1e3, out * 1e3, k);
            fflush(stdout);
        }
        dt_last_why = why;
    }
}

void runtime_dt_bank_start(unsigned char *image, const MedievilDtBankSites *s) {
    dt_original = (UpdateTimeFn)(void *)(image + s->function);
    dt_value = (double *)(void *)(image + s->delta_time);
    atexit(dt_bank_report);
}
