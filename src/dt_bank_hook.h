/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef MEDIEVIL_DT_BANK_HOOK_H
#define MEDIEVIL_DT_BANK_HOOK_H
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* MediEvil (CUSA11227) DeltaTime bank, GOW3_DT_BANK (card ue4/dt-bank; research/docs/study-delta-time-alternation.md,
 * study-camera-dt-path.md). FEngineLoop::Tick calls UEngine::UpdateTimeAndHandleMaxTickRate directly (devirtualized:
 * `mov rdi, [GEngine]; call rel32`); that function sets FApp::DeltaTime (its normal, fixed-step and benchmark branches;
 * the normal store `vmovsd [r12], xmm1` at fn + 0x56d, r12 = FApp::DeltaTime). The call's rel32 is redirected to a
 * stub (movabs rax, wrapper; jmp rax) whose host wrapper (System V) runs the game's function unchanged and then
 * rewrites FApp::DeltaTime through the bank; FApp::CurrentTime is left alone (as Epic's DeltaTimeSmoother plugin does).
 * Image offsets (base 0 = an unrelocated image file); 01.02 only so far (01.00 not analysed). */
typedef struct {
    const char *build;
    uint32_t call;        /* FEngineLoop::Tick's call to UpdateTimeAndHandleMaxTickRate (e8 rel32) */
    uint32_t function;    /* UEngine::UpdateTimeAndHandleMaxTickRate */
    uint32_t delta_time;  /* FApp::DeltaTime (double) */
    uint32_t store_lea;   /* `lea r12, [rip + FApp::DeltaTime]` before the normal branch's store */
    uint32_t store;       /* `vmovsd [r12], xmm1`: the normal branch's DeltaTime store */
} MedievilDtBankSites;
static const MedievilDtBankSites medievil_dt_bank_builds[] = {
    {"01.02", 0xd8b4, 0x27525a0, 0x5601640, 0x2752ae3, 0x2752b0d},
};
enum { MEDIEVIL_DT_BANK_BUILDS = sizeof(medievil_dt_bank_builds) / sizeof(medievil_dt_bank_builds[0]) };
/* The call site: mov rdi, [r12] (r12 = &GEngine, loaded just before); call rel32. */
static const unsigned char medievil_dt_bank_call_bytes[] = {0x49,0x8b,0x3c,0x24, 0xe8};
enum { MEDIEVIL_DT_BANK_CALL_BEFORE = 4 };
/* UpdateTimeAndHandleMaxTickRate's prologue: push rbp .. push rbx; sub rsp, 0x58. */
static const unsigned char medievil_dt_bank_function_head[] = {
    0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x53,0x48,0x83,0xec,0x58};
static const unsigned char medievil_dt_bank_lea_r12[] = {0x4c,0x8d,0x25};          /* lea r12, [rip + rel32] */
static const unsigned char medievil_dt_bank_store_bytes[] = {0xc4,0xc1,0x7b,0x11,0x0c,0x24}; /* vmovsd [r12], xmm1 */

enum {
    MEDIEVIL_DT_BANK_MATCH = 0, MEDIEVIL_DT_BANK_OUTSIDE, MEDIEVIL_DT_BANK_CALL_DIFFERS, MEDIEVIL_DT_BANK_TARGET_DIFFERS,
    MEDIEVIL_DT_BANK_FUNCTION_DIFFERS, MEDIEVIL_DT_BANK_STORE_DIFFERS
};
static const char *const medievil_dt_bank_reasons[] = {
    "matches", "image too small", "call site bytes differ", "call target differs",
    "UpdateTimeAndHandleMaxTickRate prologue differs", "FApp::DeltaTime store differs"
};
static inline int medievil_dt_bank_check(const unsigned char *image, uint64_t size, const MedievilDtBankSites *s) {
    if (size < (uint64_t)s->call + 5 || s->call < MEDIEVIL_DT_BANK_CALL_BEFORE ||
        size < (uint64_t)s->function + sizeof(medievil_dt_bank_function_head) ||
        size < (uint64_t)s->store + sizeof(medievil_dt_bank_store_bytes) || size < (uint64_t)s->store_lea + 7 ||
        size < (uint64_t)s->delta_time + 8)
        return MEDIEVIL_DT_BANK_OUTSIDE;
    if (memcmp(image + s->call - MEDIEVIL_DT_BANK_CALL_BEFORE, medievil_dt_bank_call_bytes,
               sizeof(medievil_dt_bank_call_bytes)))
        return MEDIEVIL_DT_BANK_CALL_DIFFERS;
    int32_t rel;
    memcpy(&rel, image + s->call + 1, 4);
    if ((int64_t)s->call + 5 + rel != (int64_t)s->function) return MEDIEVIL_DT_BANK_TARGET_DIFFERS;
    if (memcmp(image + s->function, medievil_dt_bank_function_head, sizeof(medievil_dt_bank_function_head)))
        return MEDIEVIL_DT_BANK_FUNCTION_DIFFERS;
    if (memcmp(image + s->store_lea, medievil_dt_bank_lea_r12, sizeof(medievil_dt_bank_lea_r12)) ||
        memcmp(image + s->store, medievil_dt_bank_store_bytes, sizeof(medievil_dt_bank_store_bytes)))
        return MEDIEVIL_DT_BANK_STORE_DIFFERS;
    memcpy(&rel, image + s->store_lea + 3, 4);
    if ((int64_t)s->store_lea + 7 + rel != (int64_t)s->delta_time) return MEDIEVIL_DT_BANK_STORE_DIFFERS;
    return MEDIEVIL_DT_BANK_MATCH;
}
static inline const MedievilDtBankSites *medievil_dt_bank_find(const unsigned char *image, uint64_t size,
                                                               int reasons[MEDIEVIL_DT_BANK_BUILDS]) {
    const MedievilDtBankSites *found = NULL;
    for (unsigned b = 0; b < MEDIEVIL_DT_BANK_BUILDS; ++b) {
        const int r = medievil_dt_bank_check(image, size, &medievil_dt_bank_builds[b]);
        if (reasons) reasons[b] = r;
        if (r == MEDIEVIL_DT_BANK_MATCH && !found) found = &medievil_dt_bank_builds[b];
    }
    return found;
}
/* The stub the call goes to: movabs rax, wrapper; jmp rax (the wrapper returns to the game's caller). */
enum { MEDIEVIL_DT_BANK_STUB_LENGTH = 12 };
static inline size_t medievil_dt_bank_build_stub(unsigned char *code, uintptr_t wrapper) {
    code[0] = 0x48; code[1] = 0xb8;
    memcpy(code + 2, &wrapper, 8);
    code[10] = 0xff; code[11] = 0xe0;
    return MEDIEVIL_DT_BANK_STUB_LENGTH;
}

/* The bank (Godot's DeltaSmoother scheme with the port's known pace): each frame's measured DeltaTime goes into the
 * bank and the frame gets round(bank / P) whole paced periods (at least one); the remainder stays. Frames on their
 * pace get exactly P; a late frame gets the whole periods it spanned; game time keeps up with real time (no slow
 * motion, no latency). Raw DeltaTime passes (and the bank is emptied) when nothing paces (P = 0), around a load / pause
 * / hitch (dt outside P/4 .. 4P), and while the game is not holding the pace (its recent average more than 5 % off P:
 * GPU-bound below a cap). */
enum { DT_BANK_HELD = 0, DT_BANK_NO_PACE, DT_BANK_OUTLIER, DT_BANK_OFF_PACE };
typedef struct {
    double bank;   /* seconds of measured time not yet handed out (|bank| < P/2 while held) */
    double avg;    /* recent measured DeltaTime (exponential, ~20 frames) */
    double period; /* the pace the bank last used */
} MedievilDtBank;
static inline double medievil_dt_bank_step(MedievilDtBank *b, double dt, double period, int *why) {
    if (!(period > 0) || !(dt >= 0)) {
        b->bank = 0; b->avg = 0; b->period = 0;
        if (why) *why = DT_BANK_NO_PACE;
        return dt;
    }
    if (b->period != period && (b->period <= 0 || fabs(b->period - period) > 0.01 * period)) {
        b->bank = 0; b->avg = 0; /* a new pace: start again */
    }
    b->period = period;
    if (dt < 0.25 * period || dt > 4.0 * period) {
        b->bank = 0; b->avg = 0;
        if (why) *why = DT_BANK_OUTLIER;
        return dt;
    }
    /* The average starts at the pace (after a new pace or a hitch the bank holds at once; a game that really is off
     * the pace moves the average past 5 % within ~8 frames at 52 FPS under a 60 cap). */
    b->avg = (b->avg > 0 ? b->avg : period) + (dt - (b->avg > 0 ? b->avg : period)) * 0.05;
    if (fabs(b->avg - period) > 0.05 * period) {
        b->bank = 0;
        if (why) *why = DT_BANK_OFF_PACE;
        return dt;
    }
    b->bank += dt;
    double units = floor(b->bank / period + 0.5);
    if (units < 1) units = 1;
    const double out = units * period;
    b->bank -= out;
    if (b->bank > period || b->bank < -period) b->bank = 0; /* safety: never carry more than one period */
    if (why) *why = DT_BANK_HELD;
    return out;
}

/* GOW3_DT_BANK=2, the smoothed bank (research/docs/design-dt-bank-vrr.md): for VRR, where a frame is shown when it is
 * presented and the time between images is not a whole number of periods. A second-order loop on the bank: `rate` is
 * the frame time the game is running at, `fast` an 8-frame average of DeltaTime, `bank` the measured time not yet
 * given. Each frame: x = bank + dt - rate, out = rate + x / 16 (within rate / 2 .. 2 rate), bank += dt - out,
 * rate += x / 128; when the fast
 * average moves more than 10 % from the rate (a real change of frame rate), the rate jumps to it. Game time stays
 * within about a frame of real time; a game running a fraction under its cap gets that exact rate (no doubled steps).
 * Raw DeltaTime passes (and the bank is emptied) around a load / pause / hitch (dt outside rate / 4 .. 4 rate); four
 * such frames in a row restart the loop at the new frame time (a frame rate that fell or rose more than 4x). The rate
 * starts at the paced period when there is one, else at the first DeltaTime. Model:
 * research/tools/models/dt_bank_vrr_sim.py (+-0.5 ms frame-start jitter at 237: change frame to frame 44 % -> 1.3 %). */
enum { DT_SMOOTH_HELD = 0, DT_SMOOTH_OUTLIER, DT_SMOOTH_RELOCK, DT_SMOOTH_RESTART };
typedef struct {
    double rate;       /* seconds a frame (0: not started) */
    double fast;       /* 8-frame exponential average of DeltaTime */
    double bank;       /* measured minus given (seconds) */
    int outliers;      /* outliers in a row */
} MedievilDtSmooth;
static inline double medievil_dt_smooth_step(MedievilDtSmooth *s, double dt, double pace, int *why) {
    if (!(dt >= 0)) {
        if (why) *why = DT_SMOOTH_OUTLIER;
        return dt;
    }
    int restarted = 0;
    if (!(s->rate > 0)) {
        s->rate = pace > 0 ? pace : dt;
        s->fast = s->rate;
        s->bank = 0;
        s->outliers = 0;
        restarted = 1;
    }
    if (dt < 0.25 * s->rate || dt > 4.0 * s->rate) {
        s->bank = 0;
        if (++s->outliers >= 4 && dt > 0) { /* the frame rate itself changed by more than 4x: follow it */
            s->rate = s->fast = dt;
            s->outliers = 0;
        }
        if (why) *why = DT_SMOOTH_OUTLIER;
        return dt;
    }
    s->outliers = 0;
    s->fast += (dt - s->fast) * 0.125;
    int relocked = 0;
    if (s->fast > 1.1 * s->rate || s->fast < 0.9 * s->rate) {
        s->rate = s->fast;
        relocked = 1;
    }
    /* x: the time owed beyond one frame at the current rate. Correcting on x (not on the bank with this frame's dt in
     * it) lets `rate` settle on the true frame time: with the bank alone it settled 1/16 low, 6 % from the re-lock's
     * 10 % threshold (found by the unit test, 2026-12-05). */
    const double x = s->bank + dt - s->rate;
    double out = s->rate + x * (1.0 / 16.0);
    if (out < 0.5 * s->rate) out = 0.5 * s->rate;
    if (out > 2.0 * s->rate) out = 2.0 * s->rate;
    s->bank += dt - out;
    s->rate += x * (1.0 / 128.0);
    if (why) *why = restarted ? DT_SMOOTH_RESTART : relocked ? DT_SMOOTH_RELOCK : DT_SMOOTH_HELD;
    return out;
}
#endif
