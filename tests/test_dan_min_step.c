/* SPDX-License-Identifier: GPL-2.0-or-later */
/* GOW3_DAN_MIN_STEP (fix (b); card ue4/dan-min-step): the site table on a synthetic image (each check fails on a
 * one-byte change) and the real 01.00 / 01.02 images (--images <dir>); the rules' numbers at 237 / 60 / 30 FPS;
 * the game's pull-back math replicated bit for bit (an asm copy of the block's instructions); with --images, the
 * game's own pull-back block and loops run from a copy of each image, unpatched and patched (the stub, the helper,
 * al kept), on hit arrays of 3 and 11 hits; the wrappers on a simulated Dan (b3 from rest; b1's retry: a stair the
 * stock step-up takes left untouched, a lip it rejects taken at the shortest retry, all retries rejected = the stock
 * result, no repayment afterwards; b2's context: sideways sweeps only, not in a resolve, not at 30 FPS, not an NPC).
 * ninja -C out/gpu dan-min-step-test (and out/gpu-release); dan-min-step-test [--images <dir>]. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "dan_min_step_hook.h"
#include "runtime_dan_min_step.h"

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); ++failures; } } while (0)
#define CLOSE(a, b, e) (fabsf((float)(a) - (float)(b)) <= (float)(e))
#define TABI __attribute__((sysv_abi))

enum { N_DAN_CLASS = 2001, N_NPC_CLASS };
int gow3_fname_equals(uint64_t fname, const char *text) {
    static const char *const texts[] = {"BP_df_character_C", "BP_Zombie_C"};
    return fname >= 2001 && fname <= 2002 && !strcmp(texts[fname - 2001], text);
}
#if GOW3_DEV_TOOLS
static unsigned trace_rows[16];
void runtime_dan_trace_min_step(unsigned kind, float before, float after, float target, float extra) {
    (void)before; (void)after; (void)target; (void)extra;
    if (kind < 16) ++trace_rows[kind];
}
#endif

/* ---- the site table ---- */
static void put_sites(unsigned char *image, const MedievilDmsSites *s) {
    for (unsigned i = 0; i < 6; ++i) {
        const uint64_t v = medievil_dms_function(s, i);
        memcpy(image + s->vtable + medievil_dms_slots[i], &v, 8);
    }
    memcpy(image + s->tick, medievil_dms_head_tick, sizeof(medievil_dms_head_tick));
    memcpy(image + s->move, medievil_dms_head_move, sizeof(medievil_dms_head_move));
    memcpy(image + s->resolve, medievil_dms_head_resolve, sizeof(medievil_dms_head_resolve));
    memcpy(image + s->stepup, medievil_dms_head_stepup, sizeof(medievil_dms_head_stepup));
    memcpy(image + s->walk, medievil_dms_head_walk, sizeof(medievil_dms_head_walk));
    memcpy(image + s->along, medievil_dms_head_along, sizeof(medievil_dms_head_along));
    memcpy(image + s->sweep, medievil_dms_head_sweep, sizeof(medievil_dms_head_sweep));
    memcpy(image + s->walk + MEDIEVIL_DMS_WALK_CALL, medievil_dms_walk_call, sizeof(medievil_dms_walk_call));
    memcpy(image + s->walk + MEDIEVIL_DMS_WALK_TELEPORTED, medievil_dms_walk_teleported, sizeof(medievil_dms_walk_teleported));
    memcpy(image + s->along + MEDIEVIL_DMS_ALONG_LOAD, medievil_dms_along_load, sizeof(medievil_dms_along_load));
    memcpy(image + s->along + MEDIEVIL_DMS_ALONG_CALL, medievil_dms_along_call, sizeof(medievil_dms_along_call));
    memcpy(image + s->along + MEDIEVIL_DMS_ALONG_AFTER, medievil_dms_along_after, sizeof(medievil_dms_along_after));
    unsigned char *pull = image + s->sweep + MEDIEVIL_DMS_PULL;
    memcpy(pull - MEDIEVIL_DMS_PULL_BEFORE, medievil_dms_pull_before, sizeof(medievil_dms_pull_before));
    memcpy(pull, medievil_dms_pull_block, sizeof(medievil_dms_pull_block));
    /* the constants 0x100 bytes after the block's end, one after another */
    for (unsigned r = 0; r < 5; ++r) {
        const uint32_t at = s->sweep + MEDIEVIL_DMS_PULL + 0x100 + 4 * r;
        const int32_t disp = (int32_t)(at - (s->sweep + MEDIEVIL_DMS_PULL + medievil_dms_pull_rip[r].end));
        memcpy(pull + medievil_dms_pull_rip[r].disp, &disp, 4);
        memcpy(image + at, &medievil_dms_pull_rip[r].value, 4);
    }
    memcpy(image + s->sweep + MEDIEVIL_DMS_PULL_VECTOR, medievil_dms_pull_vector, sizeof(medievil_dms_pull_vector));
    memcpy(image + s->sweep + MEDIEVIL_DMS_PULL_SCALAR, medievil_dms_pull_scalar, sizeof(medievil_dms_pull_scalar));
    memcpy(image + s->sweep + MEDIEVIL_DMS_PULL_AFTER, medievil_dms_pull_after, sizeof(medievil_dms_pull_after));
}
static void synthetic_sites(void) {
    const uint64_t size = 0x5000000;
    unsigned char *image = calloc(1, size);
    CHECK(image != NULL);
    if (!image) return;
    int reasons[MEDIEVIL_DMS_BUILDS];
    CHECK(medievil_dms_find(image, size, 0, NULL, reasons) == NULL && reasons[1] == MEDIEVIL_DMS_SLOT_DIFFERS);
    const MedievilDmsSites *s = &medievil_dms_builds[1];
    put_sites(image, s);
    CHECK(medievil_dms_find(image, size, 0, NULL, reasons) == s && reasons[0] != MEDIEVIL_DMS_MATCH);
    CHECK(medievil_dms_find(image, size, 0x400000, NULL, reasons) == NULL);
    CHECK(medievil_dms_find(image, 0x1000000, 0, NULL, reasons) == NULL && reasons[1] == MEDIEVIL_DMS_OUTSIDE);
    /* Wrappers in the slots: checked against the copy of the vtable as shipped. */
    unsigned char shipped[MEDIEVIL_DMS_VTABLE_BYTES];
    memcpy(shipped, image + s->vtable, sizeof(shipped));
    const uint64_t wrapper = 0x7ff612340000ull;
    memcpy(image + s->vtable + MEDIEVIL_DMS_SLOT_STEPUP, &wrapper, 8);
    CHECK(medievil_dms_find(image, size, 0, NULL, reasons) == NULL && reasons[1] == MEDIEVIL_DMS_SLOT_DIFFERS);
    CHECK(medievil_dms_find(image, size, 0, shipped, reasons) == s);
    put_sites(image, s);
    const uint32_t pull = s->sweep + MEDIEVIL_DMS_PULL;
    const uint32_t bytes[] = {s->vtable + MEDIEVIL_DMS_SLOT_ALONG, s->tick + 4, s->move + 12, s->resolve + 8,
                              s->stepup + 20, s->walk + 16, s->along + 21, s->sweep + 22,
                              s->walk + MEDIEVIL_DMS_WALK_CALL + 2, s->walk + MEDIEVIL_DMS_WALK_TELEPORTED + 6,
                              s->along + MEDIEVIL_DMS_ALONG_LOAD + 3, s->along + MEDIEVIL_DMS_ALONG_CALL + 1,
                              s->along + MEDIEVIL_DMS_ALONG_AFTER + 20, pull - 3, pull + 0x19, pull + 0x45,
                              pull + 0x7b, pull + 0x100 + 4, s->sweep + MEDIEVIL_DMS_PULL_VECTOR + 9,
                              s->sweep + MEDIEVIL_DMS_PULL_SCALAR + 33, s->sweep + MEDIEVIL_DMS_PULL_AFTER + 1};
    const int expect[] = {MEDIEVIL_DMS_SLOT_DIFFERS, MEDIEVIL_DMS_FUNCTION_DIFFERS, MEDIEVIL_DMS_FUNCTION_DIFFERS,
                          MEDIEVIL_DMS_FUNCTION_DIFFERS, MEDIEVIL_DMS_FUNCTION_DIFFERS, MEDIEVIL_DMS_FUNCTION_DIFFERS,
                          MEDIEVIL_DMS_FUNCTION_DIFFERS, MEDIEVIL_DMS_FUNCTION_DIFFERS, MEDIEVIL_DMS_CALLS_DIFFER,
                          MEDIEVIL_DMS_CALLS_DIFFER, MEDIEVIL_DMS_CALLS_DIFFER, MEDIEVIL_DMS_CALLS_DIFFER,
                          MEDIEVIL_DMS_CALLS_DIFFER, MEDIEVIL_DMS_PULL_DIFFERS, MEDIEVIL_DMS_PULL_DIFFERS,
                          MEDIEVIL_DMS_PULL_DIFFERS, MEDIEVIL_DMS_PULL_DIFFERS, MEDIEVIL_DMS_PULL_DIFFERS,
                          MEDIEVIL_DMS_PULL_DIFFERS, MEDIEVIL_DMS_PULL_DIFFERS, MEDIEVIL_DMS_PULL_DIFFERS};
    for (unsigned i = 0; i < sizeof(bytes) / sizeof(bytes[0]); ++i) {
        image[bytes[i]] ^= 0x10;
        const MedievilDmsSites *got = medievil_dms_find(image, size, 0, NULL, reasons);
        CHECK(got == NULL && reasons[1] == expect[i]);
        if (got || reasons[1] != expect[i]) printf("  one-byte change %u at 0x%x: reason %d\n", i, bytes[i], reasons[1]);
        image[bytes[i]] ^= 0x10;
    }
    CHECK(medievil_dms_find(image, size, 0, NULL, NULL) == s);
    /* The new block: the stub call, the reload, the jumps into the loops; the rest int3. */
    unsigned char block[MEDIEVIL_DMS_PULL_LENGTH];
    medievil_dms_block_bytes(block, 0x1234);
    int32_t v, j;
    memcpy(&v, block + 0x0a, 4);
    memcpy(&j, block + 0x1b, 4);
    CHECK(block[9] == 0xe8 && v == 0x1234 && block[0x19] == 0x0f && block[0x1a] == 0x83 &&
          MEDIEVIL_DMS_PULL + 0x1f + j == MEDIEVIL_DMS_PULL_VECTOR);
    memcpy(&j, block + 0x22, 4);
    CHECK(block[0x21] == 0xe9 && MEDIEVIL_DMS_PULL + 0x26 + j == MEDIEVIL_DMS_PULL_SCALAR && block[0x26] == 0xcc &&
          block[MEDIEVIL_DMS_PULL_LENGTH - 1] == 0xcc);
    free(image);
}
static unsigned char *read_file(const char *path, uint64_t *size) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    _fseeki64(f, 0, SEEK_END);
    *size = (uint64_t)_ftelli64(f);
    _fseeki64(f, 0, SEEK_SET);
    unsigned char *data = malloc(*size);
    if (data && fread(data, 1, *size, f) != *size) { free(data); data = NULL; }
    fclose(f);
    return data;
}

/* ---- the game's pull-back math, the block's instructions in asm ---- */
static const float c_tenth = 0.1f, c_m3 = -3.0f, c_mhalf = -0.5f, c_m0001 = -0.001f, c_m0101 = -0.101f;
static float asm_game_pullback(float x) {
    float out;
    __asm__ volatile(
        "vmovss %1, %%xmm1\n\t"
        "vmovss %2, %%xmm2\n\t"
        "vrsqrtss %%xmm1, %%xmm1, %%xmm0\n\t"
        "vmulss %%xmm0, %%xmm1, %%xmm1\n\t"
        "vmulss %%xmm0, %%xmm1, %%xmm1\n\t"
        "vaddss %3, %%xmm1, %%xmm1\n\t"
        "vmulss %4, %%xmm0, %%xmm0\n\t"
        "vmulss %%xmm1, %%xmm0, %%xmm1\n\t"
        "vucomiss %%xmm2, %%xmm1\n\t"
        "vmulss %%xmm2, %%xmm1, %%xmm0\n\t"
        "jbe 1f\n\t"
        "vmovss %5, %%xmm1\n\t"
        "vsubss %%xmm0, %%xmm1, %%xmm1\n\t"
        "vcmpltss %%xmm0, %%xmm2, %%xmm0\n\t"
        "vmovss %6, %%xmm2\n\t"
        "vandps %%xmm1, %%xmm0, %%xmm1\n\t"
        "vandnps %%xmm2, %%xmm0, %%xmm0\n\t"
        "vorps %%xmm1, %%xmm0, %%xmm0\n\t"
        "jmp 3f\n"
        "1:\n\t"
        "vucomiss %2, %%xmm0\n\t"
        "jbe 2f\n\t"
        "vmovss %5, %%xmm1\n\t"
        "vsubss %%xmm0, %%xmm1, %%xmm0\n\t"
        "jmp 3f\n"
        "2:\n\t"
        "vmovss %5, %%xmm0\n\t"
        "vsubss %%xmm1, %%xmm0, %%xmm0\n"
        "3:\n\t"
        "vmovss %%xmm0, %0\n\t"
        : "=m"(out)
        : "m"(x), "m"(c_tenth), "m"(c_m3), "m"(c_mhalf), "m"(c_m0001), "m"(c_m0101)
        : "xmm0", "xmm1", "xmm2", "cc");
    return out;
}
static int same_bits(float a, float b) { return !memcmp(&a, &b, 4); }
static void rule_tests(void) {
    /* The game's math, bit for bit, over moves of 0.001 cm to 10 m and the edges. */
    unsigned n = 0, same = 0;
    for (float d = 0.001f; d < 1000.0f; d *= 1.013f, ++n) same += same_bits(asm_game_pullback(d * d),
                                                                           runtime_dan_min_step_game_pullback(d * d));
    const float edges[] = {0.0f, 1e-30f, 1.0f, 100.0f, 99.999f, 100.001f, 1e12f};
    for (unsigned i = 0; i < sizeof(edges) / sizeof(edges[0]); ++i, ++n)
        same += same_bits(asm_game_pullback(edges[i]), runtime_dan_min_step_game_pullback(edges[i]));
    CHECK(same == n);
    printf("rules: the game's pull-back reproduced bit for bit for %u of %u lengths\n", same, n);
    /* Stand-offs (cm) = -back * Dist. 237 FPS: k = 7.9. */
    const float k237 = (1.0f / 30) / (1.0f / 237), k60 = 2.0f;
    const float walk237 = 812.0f / 237, walk60 = 812.0f / 60, rest237 = 5120.0f / (237.0f * 237.0f),
                rest60 = 5120.0f / 3600.0f;
#define STANDOFF(d, k) (-runtime_dan_min_step_pullback_rule((d) * (d), (k)) * (d))
    CHECK(CLOSE(STANDOFF(walk237, 1.0f), 0.1f * walk237 + 0.001f * walk237, 1e-3f));   /* stock: 0.34 */
    CHECK(CLOSE(STANDOFF(walk237, k237), 1.0f + 0.001f * walk237, 2e-3f));             /* as at 30 FPS: 1.0 */
    CHECK(CLOSE(STANDOFF(walk60, k60), STANDOFF(walk60, 1.0f), 1e-4f));                /* 13.5 cm: 1 cm already */
    CHECK(CLOSE(STANDOFF(rest237, k237), STANDOFF(rest237, 1.0f), 1e-4f));             /* 0.72 at 30: 0.1 already */
    CHECK(CLOSE(STANDOFF(rest60, k60), 0.1f * rest60 * 2 + 0.001f * rest60, 2e-3f));   /* 0.14 -> 0.28 */
    CHECK(CLOSE(STANDOFF(0.5f, k237), 0.395f + 0.0005f, 2e-3f));                      /* shorter than the stand-off */
    CHECK(runtime_dan_min_step_pullback_rule(walk237 * walk237, 0.9f) ==
          runtime_dan_min_step_game_pullback(walk237 * walk237));
    for (float d = 0.01f; d < 500.0f; d *= 1.1f)
        CHECK(runtime_dan_min_step_pullback_rule(d * d, k237) <= runtime_dan_min_step_game_pullback(d * d));
    printf("rules: stand-off of a blocked walking move 3.43 cm at 237 FPS %.3f -> %.3f cm; from rest at 60 FPS "
           "%.3f -> %.3f; a 0.5 cm move %.3f -> %.3f\n", (double)STANDOFF(walk237, 1.0f), (double)STANDOFF(walk237, k237),
           (double)STANDOFF(rest60, 1.0f), (double)STANDOFF(rest60, k60), (double)STANDOFF(0.5f, 1.0f),
           (double)STANDOFF(0.5f, k237));
    /* The gate: above ~31 FPS only. */
    CHECK(runtime_dan_min_step_gate(1.0f / 237) && runtime_dan_min_step_gate(1.0f / 60) &&
          runtime_dan_min_step_gate(1.0f / 31.5f) && !runtime_dan_min_step_gate(1.0f / 30) &&
          !runtime_dan_min_step_gate(1.0f / 30.5f) && !runtime_dan_min_step_gate(1.0f / 20) &&
          !runtime_dan_min_step_gate(0.0f));
    /* From rest: a (1/30)^2. */
    CHECK(CLOSE(runtime_dan_min_step_rest_move(5120.0f), 5.689f, 1e-3f) &&
          CLOSE(runtime_dan_min_step_rest_move(10000.0f), 11.111f, 1e-3f) &&
          runtime_dan_min_step_rest_move(20000.0f) == DMS_CAP_CM);
    /* b1's retry probes: 2, 4, 8, 15 cm, increasing, the cap last. */
    CHECK(DMS_RETRIES == 4 && runtime_dan_min_step_retries[0] == 2.0f && runtime_dan_min_step_retries[1] == 4.0f &&
          runtime_dan_min_step_retries[2] == 8.0f && runtime_dan_min_step_retries[3] == DMS_CAP_CM);
    (void)rest237;
}

/* ---- the game's own block and loops, from a copy of each image ---- */
typedef TABI uint32_t (*RunFn)(void *hits, uint32_t count, uint32_t flag, float dist_sq);
typedef struct { unsigned char *base; uint64_t origin; RunFn run; } Copy;
/* A copy of [sweep - 0x1000, sweep + 0xe00) and the constants near the block's at the same distance, so every
 * rip-relative operand on the paths run here is valid; a harness at the copy's start sets the frame the block reads
 * ([rsp + 0xa0] DistSq, [rsp + 0x100] the hits, ebx the count, al the flag) and the loops' end returns al. */
static int make_copy(Copy *c, const unsigned char *image, uint64_t size, const MedievilDmsSites *s, int patched) {
    const uint32_t pull = s->sweep + MEDIEVIL_DMS_PULL;
    int32_t disp;
    memcpy(&disp, image + pull + medievil_dms_pull_rip[0].disp, 4);
    const uint64_t constants = (uint64_t)((int64_t)pull + medievil_dms_pull_rip[0].end + disp);
    c->origin = (s->sweep - 0x1000) & ~(uint64_t)0xfff; /* page-aligned: the constants keep their alignment */
    const uint64_t length = constants + 0x1000 - c->origin;
    if (constants + 0x1000 > size || constants < s->sweep) return 0;
    c->base = VirtualAlloc(NULL, length, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!c->base) return 0;
    memcpy(c->base + (s->sweep - 0x1000 - c->origin), image + s->sweep - 0x1000, 0x1e00);
    memcpy(c->base + (constants - 0x1000 - c->origin), image + constants - 0x1000, 0x2000);
    unsigned char *h = c->base;
    static const unsigned char head[] = {
        0x53, 0x55, 0x41,0x54, 0x41,0x55, 0x41,0x56, 0x41,0x57,       /* push rbx, rbp, r12-r15 */
        0x48,0x81,0xec,0x68,0x02,0x00,0x00,                           /* sub rsp, 0x268 */
        0x48,0x89,0xbc,0x24,0x00,0x01,0x00,0x00,                      /* mov [rsp+0x100], rdi */
        0xc5,0xfa,0x11,0x84,0x24,0xa0,0x00,0x00,0x00,                 /* vmovss [rsp+0xa0], xmm0 */
        0x89,0xf3, 0x89,0xd0,                                         /* mov ebx, esi; mov eax, edx */
        0x49,0xbc,0x11,0x11,0x11,0x11,0x11,0x11,0x11,0x11,            /* mov r12, 0x1111111111111111 */
        0xe9};                                                         /* jmp block */
    memcpy(h, head, sizeof(head));
    const int32_t to_block = (int32_t)((pull - c->origin) - (sizeof(head) + 4));
    memcpy(h + sizeof(head), &to_block, 4);
    static const unsigned char tail[] = {
        0x49,0xb9,0x11,0x11,0x11,0x11,0x11,0x11,0x11,0x11,            /* mov r9, 0x1111111111111111 */
        0x4d,0x39,0xcc, 0x74,0x02, 0x31,0xc0,                         /* cmp r12, r9; je +2; xor eax, eax (r12 lost) */
        0x0f,0xb6,0xc0,                                               /* movzx eax, al */
        0x48,0x81,0xc4,0x68,0x02,0x00,0x00,                           /* add rsp, 0x268 */
        0x41,0x5f, 0x41,0x5e, 0x41,0x5d, 0x41,0x5c, 0x5d, 0x5b, 0xc3};
    memcpy(c->base + (s->sweep + MEDIEVIL_DMS_PULL_AFTER - c->origin), tail, sizeof(tail));
    if (patched) {
        unsigned char *stub = c->base + 0x800;
        medievil_dms_build_stub(stub, (uintptr_t)runtime_dan_min_step_pullback);
        const int32_t rel = (int32_t)(0x800 - ((pull - c->origin) + 0x0e));
        unsigned char block[MEDIEVIL_DMS_PULL_LENGTH];
        medievil_dms_block_bytes(block, rel);
        memcpy(c->base + (pull - c->origin), block, sizeof(block));
    }
    c->run = (RunFn)(void *)c->base;
    return 1;
}
enum { HIT = 0x88 };
static void set_times(unsigned char *hits, unsigned n, float first) {
    memset(hits, 0x5a, n * HIT);
    for (unsigned i = 0; i < n; ++i) {
        const float t = first + 0.083f * (float)i;
        memcpy(hits + i * HIT + 8, &t, 4);
    }
}
static float time_of(const unsigned char *hits, unsigned i) {
    float t;
    memcpy(&t, hits + i * HIT + 8, 4);
    return t;
}
static void game_code_tests(const char *dir) {
    const char *tags[2] = {"0100", "0102"};
    for (unsigned b = 0; b < 2; ++b) {
        char path[1024];
        snprintf(path, sizeof(path), "%s/image_%s.bin", dir, tags[b]);
        uint64_t size = 0;
        unsigned char *image = read_file(path, &size);
        CHECK(image != NULL);
        if (!image) continue;
        int reasons[MEDIEVIL_DMS_BUILDS];
        const MedievilDmsSites *s = medievil_dms_find(image, size, 0, NULL, reasons);
        CHECK(s == &medievil_dms_builds[b] && reasons[1 - b] != MEDIEVIL_DMS_MATCH);
        if (!s) {
            printf("image_%s.bin: no match (%s / %s)\n", tags[b], medievil_dms_reasons[reasons[0]],
                   medievil_dms_reasons[reasons[1]]);
            free(image);
            continue;
        }
        Copy stock, ours;
        const int made = make_copy(&stock, image, size, s, 0) && make_copy(&ours, image, size, s, 1);
        CHECK(made);
        if (!made) {
            free(image);
            continue;
        }
        unsigned char a[11 * HIT], c[11 * HIT];
        unsigned cases = 0, equal = 0, al_kept = 0;
        const float lengths[] = {0.05f, 0.09f, 0.5f, 0.99f, 1.0f, 1.42f, 3.43f, 5.69f, 9.99f, 10.0f, 13.5f, 27.1f, 104.8f};
        const unsigned counts[] = {1, 3, 8, 11};
        runtime_dan_min_step_test_k(0.0f);
        for (unsigned li = 0; li < sizeof(lengths) / sizeof(lengths[0]); ++li)
            for (unsigned ci = 0; ci < 4; ++ci)
                for (unsigned flag = 0; flag < 2; ++flag) {
                    const float dsq = lengths[li] * lengths[li];
                    set_times(a, counts[ci], 0.05f);
                    set_times(c, counts[ci], 0.05f);
                    const uint32_t ra = stock.run(a, counts[ci], flag, dsq), rc = ours.run(c, counts[ci], flag, dsq);
                    ++cases;
                    equal += !memcmp(a, c, counts[ci] * HIT);
                    al_kept += ra == flag && rc == flag;
                }
        CHECK(equal == cases && al_kept == cases);
        /* Dan's sideways sweep at 237 FPS (k 7.9): every hit pulled back by the 30 FPS stand-off, clamped at 0. */
        const float k = (1.0f / 30) / (1.0f / 237);
        runtime_dan_min_step_test_k(k);
        unsigned checked = 0, right = 0;
        for (unsigned li = 0; li < sizeof(lengths) / sizeof(lengths[0]); ++li)
            for (unsigned ci = 0; ci < 4; ++ci) {
                const float dsq = lengths[li] * lengths[li];
                const float back = runtime_dan_min_step_pullback_rule(dsq, k);
                set_times(c, counts[ci], 0.05f);
                ours.run(c, counts[ci], 1, dsq);
                for (unsigned i = 0; i < counts[ci]; ++i) {
                    float want = 0.05f + 0.083f * (float)i + back;
                    want = want > 1.0f ? 1.0f : want < 0.0f ? 0.0f : want;
                    ++checked;
                    right += CLOSE(time_of(c, i), want, 1e-6f);
                }
            }
        runtime_dan_min_step_test_k(0.0f);
        CHECK(right == checked);
        /* The 3.43 cm move hitting a wall 0.5 cm ahead (Time 0.146): stock stops 0.34 cm off it, ours 1.0 (Time 0:
         * the move is shorter than the stand-off, Dan stays at the start). */
        const float d = 812.0f / 237, hit_t = 0.5f / d;
        memcpy(a + 8, &hit_t, 4);
        memcpy(c + 8, &hit_t, 4);
        stock.run(a, 1, 1, d * d);
        runtime_dan_min_step_test_k(k);
        ours.run(c, 1, 1, d * d);
        runtime_dan_min_step_test_k(0.0f);
        CHECK(time_of(a, 0) > 0.0f && time_of(c, 0) == 0.0f);
        printf("image_%s.bin: %s; the game's own pull-back block and loops, unpatched vs patched: %u of %u cases "
               "bit-identical, al kept in %u; Dan's 237 FPS sweeps: %u of %u hit times as the rule; a hit 0.5 cm "
               "ahead of a 3.43 cm move: Time %.3f -> %.3f\n", tags[b], s->build, equal, cases, al_kept, right, checked,
               (double)time_of(a, 0), (double)time_of(c, 0));
        free(image);
    }
}

/* ---- the wrappers on a simulated Dan ---- */
typedef struct { _Alignas(16) unsigned char b[0x1000]; } Obj;
static Obj dan, npc, dan_owner, npc_owner, dan_class, npc_class, capsule, npc_capsule;
static void put64(Obj *o, unsigned at, uint64_t v) { memcpy(o->b + at, &v, 8); }
static void putv(Obj *o, unsigned at, float x, float y, float z) {
    const float v[3] = {x, y, z};
    memcpy(o->b + at, v, sizeof(v));
}
static float getf(const Obj *o, unsigned at) {
    float v;
    memcpy(&v, o->b + at, 4);
    return v;
}
typedef TABI void (*TickFn)(uintptr_t, float, uint64_t, uint64_t);
typedef TABI uint32_t (*MoveFn)(uintptr_t, const float *, const void *, uint32_t, unsigned char *, uint32_t);
typedef TABI uint32_t (*ResolveFn)(uintptr_t, const float *, const unsigned char *, const void *);
typedef TABI uint32_t (*StepUpFn)(uintptr_t, const float *, const float *, const unsigned char *, void *);
typedef TABI void (*WalkFn)(uintptr_t, float, uint32_t);
typedef TABI void (*AlongFn)(uintptr_t, const float *, float, void *);
static uintptr_t W[DMS_WRAPS];
/* The world: a raised slab whose face is at x = slab_x (0: none); a step-up succeeds with a probe of need cm. */
static float slab_x, need = 5.0f;
static int resolve_in_along;
/* What the stand-ins saw. */
static float seen_delta, seen_probe, seen_pull, seen_game, seen_pull_vertical, seen_pull_resolve;
static const float *game_velocity_ptr;
static int seen_game_ptr; /* MoveAlongFloor got the game's own MoveVelocity (nothing changed) */
static unsigned stepups, stepups_ok;
static Obj *cap_of(uintptr_t self) { return (Obj *)(uintptr_t)*(uint64_t *)((unsigned char *)self + 0xf0); }
static float loc_x(uintptr_t self) { return getf(cap_of(self), 0x190); }
static void add_loc(uintptr_t self, float dx, float dz) {
    Obj *c = cap_of(self);
    putv(c, 0x190, getf(c, 0x190) + dx, getf(c, 0x194), getf(c, 0x198) + dz);
}
/* MoveUpdatedComponentImpl: the sweep asks the helper for its pull-back (as the patched sweep copy would). */
static TABI uint32_t o_move(uintptr_t self, const float *delta, const void *rot, uint32_t sweep, unsigned char *hit,
                            uint32_t teleport) {
    (void)rot; (void)teleport; (void)hit;
    const float dsq = delta[0] * delta[0] + delta[1] * delta[1] + delta[2] * delta[2];
    const float back = runtime_dan_min_step_pullback(dsq);
    if (fabsf(delta[2]) > fabsf(delta[0])) seen_pull_vertical = back;
    else {
        seen_pull = back;
        seen_game = runtime_dan_min_step_game_pullback(dsq);
    }
    (void)sweep;
    float dx = delta[0];
    if (slab_x != 0.0f && loc_x(self) + dx > slab_x) dx = slab_x - loc_x(self);
    add_loc(self, dx > 0 ? dx : 0.0f, delta[2]);
    return 1;
}
static TABI uint32_t o_resolve(uintptr_t self, const float *adj, const unsigned char *hit, const void *rot) {
    (void)adj; (void)hit;
    const float d[3] = {0.3f, 0, 0};
    unsigned char h[0x88];
    const float pull = seen_pull, game = seen_game;
    ((MoveFn)W[DMS_WRAP_MOVE])(self, d, rot, 1, h, 0);
    seen_pull_resolve = seen_pull;
    seen_pull = pull;
    seen_game = game;
    return 1;
}
static TABI uint32_t o_stepup(uintptr_t self, const float *grav, const float *delta, const unsigned char *hit, void *out) {
    (void)grav; (void)hit; (void)out;
    ++stepups;
    seen_probe = hypotf(delta[0], delta[1]);
    if (seen_probe < need) return 0;
    ++stepups_ok;
    slab_x = 0.0f; /* on top of the slab: free again */
    add_loc(self, delta[0], 10.0f);
    return 1;
}
static TABI void o_along(uintptr_t self, const float *v, float dt, void *out) {
    seen_game_ptr = v == game_velocity_ptr;
    const float delta[3] = {v[0] * dt, v[1] * dt, 0};
    seen_delta = hypotf(delta[0], delta[1]);
    unsigned char hit[0x88];
    const float rot[4] = {0, 0, 0, 1};
    const float before = loc_x(self);
    ((MoveFn)W[DMS_WRAP_MOVE])(self, delta, rot, 1, hit, 0);
    if (resolve_in_along) ((ResolveFn)W[DMS_WRAP_RESOLVE])(self, delta, hit, rot);
    const float up[3] = {0, 0, 98.0f};
    ((MoveFn)W[DMS_WRAP_MOVE])(self, up, rot, 1, hit, 0);
    add_loc(self, 0, -98.0f);
    const float moved = loc_x(self) - before;
    if (moved < delta[0] - 1e-4f) { /* blocked: the rest of the move is the probe */
        const float rest[3] = {delta[0] - moved, delta[1], 0}, grav[3] = {0, 0, -1};
        ((StepUpFn)W[DMS_WRAP_STEPUP])(self, grav, rest, hit, out);
    }
}
/* PhysWalking: CalcVelocity (accelerate along the stick to 812), MoveVelocity, MoveAlongFloor, then "Velocity =
 * displacement / dt" unless bJustTeleported. */
static TABI void o_walk(uintptr_t self, float dt, uint32_t it) {
    (void)it;
    Obj *o = (Obj *)self;
    float v = getf(o, 0x104);
    const float a = getf(o, 0x264);
    v += a * dt;
    if (v > 812.0f) v = 812.0f;
    putv(o, 0x104, v, 0, 0);
    o->b[0x3b3] &= (unsigned char)~0x20;
    const float before = loc_x(self);
    const float move_velocity[3] = {v, 0, 0};
    game_velocity_ptr = move_velocity;
    ((AlongFn)W[DMS_WRAP_ALONG])(self, move_velocity, dt, NULL);
    if (!(o->b[0x3b3] & 0x20)) putv(o, 0x104, (loc_x(self) - before) / dt, 0, 0);
}
static TABI void o_tick(uintptr_t self, float dt, uint64_t a, uint64_t b) {
    (void)a; (void)b;
    ((WalkFn)W[DMS_WRAP_WALK])(self, dt, 0);
}
static void setup(void) {
    put64(&dan, 0xf0, (uintptr_t)&capsule);
    put64(&dan, 0x188, (uintptr_t)&dan_owner);
    put64(&dan_owner, 0x10, (uintptr_t)&dan_class);
    put64(&dan_class, 0x18, N_DAN_CLASS);
    dan.b[0x1a8] = 1; /* MOVE_Walking */
    put64(&npc, 0xf0, (uintptr_t)&npc_capsule);
    put64(&npc, 0x188, (uintptr_t)&npc_owner);
    put64(&npc_owner, 0x10, (uintptr_t)&npc_class);
    put64(&npc_class, 0x18, N_NPC_CLASS);
    const uintptr_t originals[DMS_WRAPS] = {(uintptr_t)o_tick, (uintptr_t)o_move, (uintptr_t)o_resolve,
                                            (uintptr_t)o_stepup, (uintptr_t)o_walk, (uintptr_t)o_along};
    for (unsigned i = 0; i < DMS_WRAPS; ++i) W[i] = runtime_dan_min_step_wrap(i, originals[i]);
}
static void dan_at(float x, float v, float a) {
    putv(&capsule, 0x190, x, 0, 100);
    putv(&dan, 0x104, v, 0, 0);
    putv(&dan, 0x264, a, 0, 0);
    putv(&dan, 0x780, 0, 0, 0);
}
static void tick(Obj *o, float fps) { ((TickFn)W[DMS_WRAP_TICK])((uintptr_t)o, 1.0f / fps, 0, 0); }
static void wrapper_tests(void) {
    setup();
    CHECK(runtime_dan_min_step_wrap(DMS_WRAPS, 1) == 0 && W[0] && W[5] && W[0] != (uintptr_t)o_tick);
    CHECK(!runtime_dan_min_step_start(0) && runtime_dan_min_step_start(DMS_ALL) && runtime_dan_min_step_mask() == DMS_ALL);
    const float rest = runtime_dan_min_step_rest_move(5120.0f);
    /* b3: from rest with the stick held, free ground. */
    const float fps_list[3] = {237, 60, 30};
    float first[3], vel[3];
    for (unsigned i = 0; i < 3; ++i) {
        slab_x = 0;
        dan_at(0, 0, 5120.0f);
        tick(&dan, fps_list[i]);
        first[i] = seen_delta;
        vel[i] = getf(&dan, 0x104);
        CHECK(seen_game_ptr == (i == 2)); /* 30 FPS: the game's MoveVelocity handed through */
    }
    CHECK(CLOSE(first[0], rest, 1e-3f) && CLOSE(vel[0], 5120.0f / 237, 0.01f)); /* 0.09 -> 5.69, velocity kept */
    CHECK(CLOSE(first[1], rest, 1e-3f) && CLOSE(vel[1], 5120.0f / 60, 0.01f));  /* 1.42 -> 5.69 */
    CHECK(CLOSE(first[2], rest, 1e-3f) && CLOSE(vel[2], 5120.0f / 30, 0.01f));  /* 30 FPS: the stock move */
    /* The second tick is not from rest: the stock move (2 a dt^2). */
    dan_at(0, 0, 5120.0f);
    tick(&dan, 237);
    tick(&dan, 237);
    CHECK(CLOSE(seen_delta, 2 * 5120.0f / (237.0f * 237.0f), 1e-3f));
    /* Stick released or moving: unchanged. */
    dan_at(0, 300, 0);
    tick(&dan, 237);
    CHECK(CLOSE(seen_delta, 300.0f / 237, 1e-4f));
    printf("wrappers: b3 first move from rest 237 FPS %.3f cm (stock %.3f), 60 FPS %.3f (stock %.3f), 30 FPS %.3f "
           "(stock); velocity after it %.1f / %.1f / %.1f cm/s (CalcVelocity's)\n", (double)first[0],
           (double)(5120.0f / (237.0f * 237.0f)), (double)first[1], (double)(5120.0f / 3600), (double)first[2],
           (double)vel[0], (double)vel[1], (double)vel[2]);
    /* b1, a retry only. 237 FPS full speed, Dan touching the step's face (blocked at t = 0): probe 3.43 cm. */
    runtime_dan_min_step_start(DMS_PROBE);
    const float walk = 812.0f / 237;
    const uint64_t retries0 = runtime_dan_min_step_count(DMS_ROW_PROBE);
    /* A stair the stock step-up takes (needs 2 cm): untouched, one call, the stock probe, the stock velocity. */
    need = 2.0f;
    slab_x = 100.0f;
    stepups = stepups_ok = 0;
    dan_at(100.0f, 812.0f, 5120.0f);
    tick(&dan, 237);
    CHECK(stepups == 1 && stepups_ok == 1 && CLOSE(seen_probe, walk, 1e-4f));
    CHECK(CLOSE(loc_x((uintptr_t)&dan), 100.0f + walk, 1e-3f) && CLOSE(getf(&dan, 0x104), walk * 237, 0.01f));
    CHECK(!(dan.b[0x3b3] & 0x20) && runtime_dan_min_step_count(DMS_ROW_PROBE) == retries0);
    /* A lip the stock step-up rejects (needs 3.5 cm): retried at 4 cm (the shortest longer one), taken; the velocity
     * the tick had (812), not 4 cm / dt; the next tick moves the stock 3.43 cm (no repayment). */
    need = 3.5f;
    slab_x = 100.0f;
    stepups = stepups_ok = 0;
    dan_at(100.0f, 812.0f, 5120.0f);
    tick(&dan, 237);
    CHECK(stepups == 2 && stepups_ok == 1 && CLOSE(seen_probe, 4.0f, 1e-4f));
    CHECK(CLOSE(loc_x((uintptr_t)&dan), 104.0f, 1e-3f) && CLOSE(getf(&dan, 0x104), 812.0f, 0.01f));
    CHECK(!(dan.b[0x3b3] & 0x20));
    const float x1 = loc_x((uintptr_t)&dan);
    tick(&dan, 237);
    CHECK(CLOSE(seen_delta, walk, 1e-4f) && CLOSE(loc_x((uintptr_t)&dan) - x1, walk, 1e-3f) &&
          CLOSE(getf(&dan, 0x104), 812.0f, 0.01f));
    /* Needs 6 cm: 4 rejected, 8 taken. */
    need = 6.0f;
    slab_x = 100.0f;
    stepups = stepups_ok = 0;
    dan_at(100.0f, 812.0f, 5120.0f);
    tick(&dan, 237);
    CHECK(stepups == 3 && stepups_ok == 1 && CLOSE(seen_probe, 8.0f, 1e-4f) && CLOSE(loc_x((uintptr_t)&dan), 108.0f, 1e-3f));
    /* Needs 20 cm: 4, 8, 15 rejected; the stock result (not moved, velocity from the blocked move: 0). */
    need = 20.0f;
    slab_x = 100.0f;
    stepups = stepups_ok = 0;
    dan_at(100.0f, 812.0f, 5120.0f);
    tick(&dan, 237);
    CHECK(stepups == 4 && stepups_ok == 0 && CLOSE(seen_probe, 15.0f, 1e-4f) && loc_x((uintptr_t)&dan) == 100.0f &&
          getf(&dan, 0x104) == 0.0f);
    printf("wrappers: b1 at 237 FPS full speed (probe %.2f): a stair the stock step-up takes: 1 call, untouched; a "
           "3.5 cm lip: retried at 4 cm, taken, velocity 812 kept; a 6 cm lip: 8 cm; a 20 cm one: 4 calls, the stock "
           "result\n", (double)walk);
    /* 60 FPS: probe 13.53, lip 14 cm: retried at 15. 30 FPS: no retry. */
    need = 14.0f;
    slab_x = 100.0f;
    stepups = 0;
    dan_at(100.0f, 812.0f, 5120.0f);
    tick(&dan, 60);
    CHECK(stepups == 2 && CLOSE(seen_probe, 15.0f, 1e-4f));
    need = 30.0f;
    slab_x = 100.0f;
    stepups = 0;
    dan_at(100.0f, 812.0f, 5120.0f);
    tick(&dan, 30);
    CHECK(stepups == 1 && CLOSE(seen_probe, 812.0f / 30, 1e-3f));
    /* From rest (b1 alone), a 5 cm lip: 0.09 rejected, 2 and 4 rejected, 8 taken; velocity the tick's 21.6. */
    need = 5.0f;
    slab_x = 100.0f;
    stepups = 0;
    dan_at(100.0f, 0, 5120.0f);
    tick(&dan, 237);
    CHECK(stepups == 4 && CLOSE(seen_probe, 8.0f, 1e-4f) && CLOSE(getf(&dan, 0x104), 5120.0f / 237, 0.01f));
    /* b1 + b3 from rest: the 5.69 cm move's rest is the stock probe; the step-up takes it: no retry. */
    runtime_dan_min_step_start(DMS_PROBE | DMS_FROM_REST);
    slab_x = 100.0f;
    stepups = 0;
    dan_at(100.0f, 0, 5120.0f);
    tick(&dan, 237);
    CHECK(CLOSE(seen_delta, rest, 1e-3f) && CLOSE(seen_probe, rest, 1e-3f) && stepups == 1);
    /* b2: a sideways sweep of Dan's at 237 gets the 30 FPS stand-off; the step-up's vertical sweep, a sweep inside a
     * resolve, a 30 FPS tick and an NPC keep the game's. */
    runtime_dan_min_step_start(DMS_PULLBACK);
    slab_x = 0;
    resolve_in_along = 1;
    dan_at(0, 812.0f, 5120.0f);
    tick(&dan, 237);
    const float dsq = walk * walk;
    CHECK(CLOSE(seen_pull, runtime_dan_min_step_pullback_rule(dsq, (1.0f / 30) * 237), 1e-7f) && seen_pull < seen_game);
    CHECK(seen_pull_vertical == runtime_dan_min_step_game_pullback(98.0f * 98.0f));
    CHECK(seen_pull_resolve == runtime_dan_min_step_game_pullback(0.09f));
    dan_at(0, 812.0f, 5120.0f);
    tick(&dan, 30);
    CHECK(seen_pull == seen_game);
    putv(&npc_capsule, 0x190, 0, 0, 0);
    putv(&npc, 0x104, 812.0f, 0, 0);
    tick(&npc, 237);
    CHECK(seen_pull == seen_game);
    resolve_in_along = 0;
    /* b3 alone at a slab from rest: the move 5.69 into the slab (blocked), the probe not lengthened by b1. */
    runtime_dan_min_step_start(DMS_FROM_REST);
    need = 20.0f;
    slab_x = 100.0f;
    dan_at(100.0f, 0, 5120.0f);
    tick(&dan, 237);
    CHECK(CLOSE(seen_delta, rest, 1e-3f) && CLOSE(seen_probe, rest, 1e-3f) && getf(&dan, 0x104) == 0.0f);
    need = 5.0f;
    /* An NPC is never changed (from rest, stick held). */
    runtime_dan_min_step_start(DMS_ALL);
    slab_x = 0;
    putv(&npc, 0x104, 0, 0, 0);
    putv(&npc, 0x264, 5120.0f, 0, 0);
    tick(&npc, 237);
    CHECK(CLOSE(seen_delta, 5120.0f / (237.0f * 237.0f), 1e-4f));
#if GOW3_DEV_TOOLS
    CHECK(trace_rows[DMS_ROW_PROBE] == 5 && trace_rows[DMS_ROW_FROM_REST] >= 3 && trace_rows[DMS_ROW_PULLBACK] >= 1 &&
          trace_rows[8] == 0);
#endif
    printf("wrappers: counts: %llu b1 retries (%llu stepped up), %llu stand-offs raised, %llu moves from rest\n",
           (unsigned long long)runtime_dan_min_step_count(DMS_ROW_PROBE),
           (unsigned long long)runtime_dan_min_step_probe_taken(),
           (unsigned long long)runtime_dan_min_step_count(DMS_ROW_PULLBACK),
           (unsigned long long)runtime_dan_min_step_count(DMS_ROW_FROM_REST));
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    const char *images = NULL;
    for (int i = 1; i < argc; ++i)
        if (!strcmp(argv[i], "--images") && i + 1 < argc) images = argv[++i];
    synthetic_sites();
    rule_tests();
    if (images) game_code_tests(images);
    wrapper_tests();
    if (failures) {
        printf("dan-min-step-test: %d FAILED\n", failures);
        return 1;
    }
    printf("dan-min-step-test: all passed\n");
    return 0;
}
