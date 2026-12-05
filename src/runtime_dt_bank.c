/* SPDX-License-Identifier: GPL-2.0-or-later */
/* GOW3_DT_BANK (card research/patches/ue4/dt-bank.md; src/dt_bank_hook.h: the site table, the stub, both steps): the
 * game's DeltaTime evened out. The wrapper runs UEngine::UpdateTimeAndHandleMaxTickRate unchanged (all its branches,
 * limiter, clamps), then replaces FApp::DeltaTime:
 * - 1, whole paced periods (fixed refresh): the pace from the GPU library (gow3gpu_paced_period_s: display lock's
 *   fitted frame period, the limiter's period, Reflex's interval);
 * - 2, the smoothed bank (VRR; research/docs/design-dt-bank-vrr.md): the frame time the game runs at, the remainder
 *   carried; the pace only seeds it.
 * Release and dev builds. Once a game frame: one atomic load, a few double operations; log lines only when the state
 * changes (first 20, then powers of two), and a summary at exit (runtime_dt_bank_report: the window-close path and
 * runtime_report; atexit does not run on the game's exit path). */
#include "runtime.h"
#include <stdio.h>
#include "dt_bank_hook.h"
#include "runtime_dt_bank.h"
#include "gpu/gow3gpu.h"

typedef ABI void (*UpdateTimeFn)(void *engine);
static UpdateTimeFn dt_original;
static double *dt_value;
static int dt_mode; /* 0 off, 1 whole periods, 2 smoothed */
static MedievilDtBank dt_bank;
static MedievilDtSmooth dt_smooth;
static int dt_last_why = -1;
static unsigned long long dt_frames, dt_held, dt_changes, dt_multi, dt_outliers, dt_relocks;
static int dt_reported;

static const char *const dt_why_names[] = {"held to the pace", "no fixed pace (uncapped / no limiter)",
                                           "a load / pause / hitch", "not holding the pace (more than 5 % off)"};
static const char *const dt_smooth_names[] = {"smoothed", "a load / pause / hitch (raw)",
                                              "re-locked to a new frame rate", "started"};

void runtime_dt_bank_report(void) {
    if (!dt_frames || dt_reported) return;
    dt_reported = 1;
    if (dt_mode == 2)
        printf("DeltaTime bank (smoothed): %llu frames, %llu smoothed (%.1f %%), %llu raw (load / pause / hitch), %llu "
               "re-locks to a new frame rate, %llu changes of state; last rate %.3f ms\n", dt_frames, dt_held,
               100.0 * (double)dt_held / (double)dt_frames, dt_outliers, dt_relocks, dt_changes, dt_smooth.rate * 1e3);
    else
        printf("DeltaTime bank: %llu frames, %llu held to the pace (%.1f %%), %llu of them given 2 or more periods, %llu "
               "changes of state\n", dt_frames, dt_held, 100.0 * (double)dt_held / (double)dt_frames, dt_multi,
               dt_changes);
    fflush(stdout);
}

static void dt_note_state(int why, const char *name, double pace, double measured, double out) {
    if (why == dt_last_why) return;
    dt_last_why = why;
    const unsigned long long k = ++dt_changes;
    if (k <= 20 || (k & (k - 1)) == 0) {
        printf("DeltaTime bank: %s (pace %.3f ms, this frame %.3f ms measured -> %.3f ms) [%llu changes]\n", name,
               pace * 1e3, measured * 1e3, out * 1e3, k);
        fflush(stdout);
    }
}

ABI void runtime_dt_bank_tick(void *engine) {
    dt_original(engine);
    const double measured = *dt_value;
    const double period = gow3gpu_paced_period_s();
    double out;
    ++dt_frames;
    if (dt_mode == 2) {
        int why = DT_SMOOTH_HELD;
        out = medievil_dt_smooth_step(&dt_smooth, measured, period, &why);
        if (why == DT_SMOOTH_OUTLIER) ++dt_outliers; else ++dt_held;
        if (why == DT_SMOOTH_RELOCK) ++dt_relocks;
        /* A re-lock or a start is one frame's event: logged, then the state goes back to smoothed. */
        dt_note_state(why, dt_smooth_names[why], period, measured, out);
    } else {
        int why = DT_BANK_NO_PACE;
        out = medievil_dt_bank_step(&dt_bank, measured, period, &why);
        if (why == DT_BANK_HELD) {
            ++dt_held;
            if (out > 1.5 * period) ++dt_multi;
        }
        dt_note_state(why, dt_why_names[why], period, measured, out);
    }
    *dt_value = out;
}

void runtime_dt_bank_start(unsigned char *image, const MedievilDtBankSites *s, int mode) {
    dt_original = (UpdateTimeFn)(void *)(image + s->function);
    dt_value = (double *)(void *)(image + s->delta_time);
    dt_mode = mode;
}
