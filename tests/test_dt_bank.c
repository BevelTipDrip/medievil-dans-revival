/* SPDX-License-Identifier: GPL-2.0-or-later */
/* GOW3_DT_BANK (card ue4/dt-bank; src/dt_bank_hook.h): the bank step (on-pace jitter -> exactly one period, a missed
 * frame -> whole periods, the long-run total equal to the measured time, loads / pauses / off-pace / no pace passed
 * through, a new pace starting again), the stub bytes, and the site table on the real 01.02 eboot when given
 * (--eboot out/eboot.elf). ninja -C out/gpu dt-bank-test; dt-bank-test [--eboot <eboot.elf>]. */
#undef NDEBUG
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "dt_bank_hook.h"

static int close_to(double a, double b) { return fabs(a - b) < 1e-12; }

static void test_bank(void) {
    const double P = 1.0 / 59.9985;
    MedievilDtBank b = {0};
    int why = -1;
    /* No pace: raw, state emptied. */
    assert(close_to(medievil_dt_bank_step(&b, 0.0171, 0.0, &why), 0.0171) && why == DT_BANK_NO_PACE);
    /* On pace: frame starts on the grid (vblank / limiter slot) +-1 ms (worst measured 15.8-17.8 ms intervals): every
     * frame exactly one period; the measured total and the handed-out total differ by less than one period. (The
     * jitter is on the start time, so the intervals' errors cancel; independent errors per interval would wander like
     * a random walk, which a paced frame start does not.) */
    srand(7);
    double measured = 0, given = 0, last = 0;
    for (int i = 1; i <= 6000; ++i) {
        const double start = i * P + ((double)rand() / RAND_MAX - 0.5) * 0.002;
        const double dt = start - last;
        last = start;
        const double out = medievil_dt_bank_step(&b, dt, P, &why);
        measured += dt;
        given += out;
        assert(why == DT_BANK_HELD && close_to(out, P));
    }
    assert(fabs(measured - given) < P);
    /* The fitted period 0.01 % short of the real one: one frame in ~5,000 gets two periods (the time owed), no other
     * change; the total still matches. */
    {
        MedievilDtBank c = {0};
        double m = 0, g = 0;
        int doubles = 0;
        for (int i = 0; i < 20000; ++i) {
            const double o = medievil_dt_bank_step(&c, P * 1.0001, P, &why);
            m += P * 1.0001;
            g += o;
            assert(why == DT_BANK_HELD);
            if (o > 1.5 * P) ++doubles;
            else assert(close_to(o, P));
        }
        assert(doubles == 2 && fabs(m - g) < P); /* 20,000 x 0.01 % = 2 periods owed */
    }
    /* A missed frame (shown two refreshes): two periods at once, then one again; no time lost. */
    const double before = measured - given;
    double out = medievil_dt_bank_step(&b, 2 * P + 0.0003, P, &why);
    assert(why == DT_BANK_HELD && close_to(out, 2 * P));
    out = medievil_dt_bank_step(&b, P - 0.0002, P, &why);
    assert(why == DT_BANK_HELD && close_to(out, P));
    assert(fabs((before + 2 * P + 0.0003 + P - 0.0002) - (2 * P + P) - b.bank) < 1e-9);
    /* A load / pause (0.5 s) and a tiny step pass through raw and empty the bank. */
    out = medievil_dt_bank_step(&b, 0.5, P, &why);
    assert(why == DT_BANK_OUTLIER && close_to(out, 0.5) && b.bank == 0);
    out = medievil_dt_bank_step(&b, 0.001, P, &why);
    assert(why == DT_BANK_OUTLIER && close_to(out, 0.001));
    /* Not holding the pace (GPU-bound at 52 FPS under a 60 cap): raw once the average has moved off. */
    for (int i = 0; i < 100; ++i) out = medievil_dt_bank_step(&b, 1.0 / 52, P, &why);
    assert(why == DT_BANK_OFF_PACE && close_to(out, 1.0 / 52));
    /* Back on pace: held again after the average returns. */
    for (int i = 0; i < 200; ++i) out = medievil_dt_bank_step(&b, P, P, &why);
    assert(why == DT_BANK_HELD && close_to(out, P));
    /* A new pace (237 FPS cap under VRR): starts again and holds it. */
    const double Q = 1.0 / 237;
    for (int i = 0; i < 50; ++i) out = medievil_dt_bank_step(&b, Q + (i % 2 ? 0.0003 : -0.0003), Q, &why);
    assert(why == DT_BANK_HELD && close_to(out, Q));
    printf("bank: ok\n");
}

/* GOW3_DT_BANK=2 (design-dt-bank-vrr.md; numbers as research/tools/models/dt_bank_vrr_sim.py): frame starts +-0.5 ms
 * around a 237 cap. */
static double jitter(void) { return ((double)rand() / RAND_MAX - 0.5) * 0.001; }
static void test_smooth(void) {
    const double P = 1.0 / 237;
    int why = -1;
    /* On the cap: the step changes < 2 % frame to frame (raw ~44 % p99), game time within 1 ms of real time. */
    {
        MedievilDtSmooth s = {0};
        srand(11);
        double last = 0, real = 0, game = 0, prev = 0, worst = 0, lag = 0;
        for (int i = 1; i <= 6000; ++i) {
            const double start = i * P + jitter(), dt = start - last;
            last = start;
            const double out = medievil_dt_smooth_step(&s, dt, P, &why);
            real += dt; game += out;
            if (i == 1) assert(why == DT_SMOOTH_RESTART);
            if (i > 200) {
                assert(why == DT_SMOOTH_HELD);
                if (fabs(out - prev) / out > worst) worst = fabs(out - prev) / out;
                if (fabs(real - game) > lag) lag = fabs(real - game);
            }
            prev = out;
        }
        assert(worst < 0.02 && lag < 0.001);
    }
    /* 0.3 % under the cap (VRR, the whole-period bank's doubled steps): no doubled step, the rate found. */
    {
        MedievilDtSmooth s = {0};
        srand(12);
        double last = 0, maxout = 0;
        int relocks = 0;
        for (int i = 1; i <= 6000; ++i) {
            const double start = i * P * 1.003 + jitter(), dt = start - last;
            last = start;
            const double out = medievil_dt_smooth_step(&s, dt, P, &why);
            if (why == DT_SMOOTH_RELOCK) ++relocks;
            if (i > 200 && out > maxout) maxout = out;
        }
        /* The rate settles on the true frame time (an earlier form settled 1/16 low: false re-locks). */
        assert(relocks == 0 && maxout < 1.05 * P * 1.003 && fabs(s.rate - P * 1.003) < 0.01 * P);
    }
    /* 237 -> 180 FPS at once (a heavy view): re-locks; game time at most ~6 ms behind (model), back within 1 ms by
     * 100 frames. */
    {
        MedievilDtSmooth s = {0};
        srand(13);
        double t = 0, last = 0, real = 0, game = 0, lag = 0, lag_late = 0;
        int relocks = 0;
        for (int i = 1; i <= 4000; ++i) {
            t += i <= 2000 ? P : 1.0 / 180;
            const double start = t + jitter(), dt = start - last;
            last = start;
            const double out = medievil_dt_smooth_step(&s, dt, P, &why);
            real += dt; game += out;
            if (why == DT_SMOOTH_RELOCK) ++relocks;
            if (i > 2000 && fabs(real - game) > lag) lag = fabs(real - game);
            if (i > 2100 && fabs(real - game) > lag_late) lag_late = fabs(real - game);
        }
        assert(relocks >= 1 && lag < 0.008 && lag_late < 0.001 && fabs(s.rate - 1.0 / 180) < 0.02 / 180);
    }
    /* A hitch (+20 ms) passes raw and empties the bank; the rate is kept. */
    {
        MedievilDtSmooth s = {0};
        for (int i = 0; i < 300; ++i) medievil_dt_smooth_step(&s, P, P, &why);
        double out = medievil_dt_smooth_step(&s, P + 0.020, P, &why);
        assert(why == DT_SMOOTH_OUTLIER && close_to(out, P + 0.020) && s.bank == 0 && fabs(s.rate - P) < 1e-9);
        out = medievil_dt_smooth_step(&s, P, P, &why);
        assert(why == DT_SMOOTH_HELD && fabs(out - P) < 1e-9);
    }
    /* The frame rate falls more than 4x (237 -> 30): four raw frames, then the loop restarts at the new rate. */
    {
        MedievilDtSmooth s = {0};
        for (int i = 0; i < 300; ++i) medievil_dt_smooth_step(&s, P, P, &why);
        for (int i = 0; i < 4; ++i) {
            medievil_dt_smooth_step(&s, 1.0 / 30, P, &why);
            assert(why == DT_SMOOTH_OUTLIER);
        }
        const double out = medievil_dt_smooth_step(&s, 1.0 / 30, P, &why);
        assert(why == DT_SMOOTH_HELD && fabs(out - 1.0 / 30) < 1e-9);
    }
    /* No pace (uncapped): starts at the first DeltaTime. */
    {
        MedievilDtSmooth s = {0};
        const double out = medievil_dt_smooth_step(&s, 0.003, 0.0, &why);
        assert(why == DT_SMOOTH_RESTART && close_to(out, 0.003) && close_to(s.rate, 0.003));
    }
    printf("smoothed: ok\n");
}

static void test_stub(void) {
    unsigned char code[16] = {0};
    const uintptr_t target = (uintptr_t)0x123456789abcdef0ull;
    assert(medievil_dt_bank_build_stub(code, target) == MEDIEVIL_DT_BANK_STUB_LENGTH);
    uintptr_t got;
    memcpy(&got, code + 2, 8);
    assert(code[0] == 0x48 && code[1] == 0xb8 && got == target && code[10] == 0xff && code[11] == 0xe0);
    printf("stub: ok\n");
}

/* The 01.02 eboot's loadable segments laid out at their vaddr (image offsets), as probe.c maps them. */
static int loadable(uint32_t type) { return type == 1 /* PT_LOAD */ || type == 0x61000010 /* PT_SCE_RELRO */; }
static unsigned char *load_image(const char *path, uint64_t *size) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    unsigned char *elf = malloc((size_t)n);
    if (fread(elf, 1, (size_t)n, f) != (size_t)n) { fclose(f); free(elf); return NULL; }
    fclose(f);
    uint64_t phoff; uint16_t es, count;
    memcpy(&phoff, elf + 0x20, 8); memcpy(&es, elf + 0x36, 2); memcpy(&count, elf + 0x38, 2);
    uint64_t end = 0;
    for (unsigned i = 0; i < count; ++i) {
        uint32_t type; uint64_t va, filesz;
        memcpy(&type, elf + phoff + i * es, 4); memcpy(&va, elf + phoff + i * es + 16, 8);
        memcpy(&filesz, elf + phoff + i * es + 32, 8);
        if (loadable(type) && va + filesz > end) end = va + filesz;
    }
    unsigned char *image = calloc(1, (size_t)end);
    for (unsigned i = 0; i < count; ++i) {
        uint32_t type; uint64_t off, va, filesz;
        memcpy(&type, elf + phoff + i * es, 4); memcpy(&off, elf + phoff + i * es + 8, 8);
        memcpy(&va, elf + phoff + i * es + 16, 8); memcpy(&filesz, elf + phoff + i * es + 32, 8);
        if (loadable(type) && filesz) memcpy(image + va, elf + off, (size_t)filesz);
    }
    free(elf);
    *size = end;
    return image;
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    test_bank();
    test_smooth();
    test_stub();
    unsigned char fake[16] = {0};
    int reasons[MEDIEVIL_DT_BANK_BUILDS];
    assert(!medievil_dt_bank_find(fake, sizeof(fake), reasons) && reasons[0] == MEDIEVIL_DT_BANK_OUTSIDE);
    if (argc > 2 && !strcmp(argv[1], "--eboot")) {
        uint64_t size = 0;
        unsigned char *image = load_image(argv[2], &size);
        assert(image);
        const MedievilDtBankSites *s = medievil_dt_bank_find(image, size, reasons);
        printf("eboot %s: %s\n", argv[2], s ? s->build : medievil_dt_bank_reasons[reasons[0]]);
        assert(s && !strcmp(s->build, "01.02"));
        free(image);
    }
    printf("PASS: DeltaTime bank\n");
    return 0;
}
