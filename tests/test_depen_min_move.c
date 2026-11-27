/* SPDX-License-Identifier: GPL-2.0-or-later */
/* GOW3_DEPEN_MIN_MOVE (fix B, card ue4/depen-min-move): the site table on a synthetic image (each check), the real
 * 01.00 and 01.02 images (--images <dir with image_0100.bin and image_0102.bin>), the rule's numbers, and the stub
 * on guest-like code: the game's own fallback (iv) block (0x2a bytes) with its call patched, inside a function that
 * sets rbx / r13 / r14 / r15, rbp, two stack slots the game reads after the call, and reads the result from
 * xmm0 / xmm1; the vtable's ConstrainDirectionToPlane is the game's own 0x51 bytes. Cases: a tiny move at 237 FPS,
 * a 30 FPS move unchanged, a zero move with velocity, the 50 cm cap, the plane constraint, observe-only mode.
 * ninja -C out/gpu depen-min-move-test (and out/gpu-release); depen-min-move-test [--images <dir>]. */
#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "depen_min_move_hook.h"
#include "runtime_depen_min_move.h"

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); ++failures; } } while (0)

#if GOW3_DEV_TOOLS
/* The dev build's helper reports to the Dan trace: recorded here. */
static int trace_on;
static unsigned trace_calls, trace_flags, trace_adjust;
static float trace_out[3], trace_constrained[3];
int runtime_dan_trace_active(void) { return trace_on; }
void runtime_dan_trace_fallback(uintptr_t component, const float raw[3], const float constrained[3],
                                const float out[3], float speed, float minimum, unsigned flags, int adjust) {
    (void)component; (void)raw; (void)speed; (void)minimum;
    ++trace_calls;
    trace_flags = flags;
    trace_adjust = (unsigned)adjust;
    memcpy(trace_out, out, sizeof(trace_out));
    memcpy(trace_constrained, constrained, sizeof(trace_constrained));
}
#endif

/* ---- the site table ---- */
static void put_site(unsigned char *image, const MedievilDmmSites *s) {
    memcpy(image + s->call - MEDIEVIL_DMM_BEFORE, medievil_dmm_block, sizeof(medievil_dmm_block));
    memcpy(image + s->call + MEDIEVIL_DMM_CALL_LENGTH, medievil_dmm_after, sizeof(medievil_dmm_after));
    memcpy(image + s->resolve, medievil_dmm_resolve_head, sizeof(medievil_dmm_resolve_head));
    memcpy(image + s->cmc_resolve, medievil_dmm_cmc_resolve_head, sizeof(medievil_dmm_cmc_resolve_head));
    const int32_t rel = (int32_t)((int64_t)s->resolve - ((int64_t)s->cmc_resolve + 14));
    memcpy(image + s->cmc_resolve + 10, &rel, 4);
    memcpy(image + s->constrain, medievil_dmm_constrain_bytes, sizeof(medievil_dmm_constrain_bytes));
    const uint64_t resolve = s->cmc_resolve, constrain = s->constrain;
    memcpy(image + s->vtable + MEDIEVIL_DMM_SLOT_RESOLVE, &resolve, 8);
    memcpy(image + s->vtable + MEDIEVIL_DMM_SLOT_CONSTRAIN, &constrain, 8);
}
static void synthetic_sites(void) {
    const uint64_t size = 0x5000000;
    unsigned char *image = calloc(1, size);
    CHECK(image != NULL);
    if (!image) return;
    int reasons[MEDIEVIL_DMM_BUILDS];
    CHECK(medievil_dmm_find(image, size, 0, reasons) == NULL);
    CHECK(reasons[0] == MEDIEVIL_DMM_BLOCK_DIFFERS && reasons[1] == MEDIEVIL_DMM_BLOCK_DIFFERS);
    const MedievilDmmSites *s = &medievil_dmm_builds[1];
    CHECK(!strcmp(s->build, "01.02"));
    put_site(image, s);
    CHECK(medievil_dmm_find(image, size, 0, reasons) == s && reasons[1] == MEDIEVIL_DMM_MATCH);
    CHECK(medievil_dmm_find(image, s->call + 4, 0, reasons) == NULL && reasons[1] == MEDIEVIL_DMM_OUTSIDE);
    CHECK(medievil_dmm_find(image, size, 0x400000, reasons) == NULL && reasons[1] == MEDIEVIL_DMM_VTABLE_DIFFERS);
    image[s->call + 2] ^= 1;                                      /* call [rax+0x4d9] */
    CHECK(medievil_dmm_find(image, size, 0, reasons) == NULL && reasons[1] == MEDIEVIL_DMM_BLOCK_DIFFERS);
    image[s->call + 2] ^= 1;
    image[s->call - 0x20] ^= 1;                                   /* mov rcx, [rsp+0x19] */
    CHECK(medievil_dmm_find(image, size, 0, NULL) == NULL);
    image[s->call - 0x20] ^= 1;
    image[s->call + 6 + 9] ^= 1;                                  /* the zero test's jne target */
    CHECK(medievil_dmm_find(image, size, 0, reasons) == NULL && reasons[1] == MEDIEVIL_DMM_BLOCK_DIFFERS);
    image[s->call + 6 + 9] ^= 1;
    image[s->resolve + 20] ^= 1;                                  /* sub rsp, 0x101 */
    CHECK(medievil_dmm_find(image, size, 0, reasons) == NULL && reasons[1] == MEDIEVIL_DMM_FUNCTION_DIFFERS);
    image[s->resolve + 20] ^= 1;
    image[s->cmc_resolve + 10] ^= 1;                              /* Super is another function */
    CHECK(medievil_dmm_find(image, size, 0, reasons) == NULL && reasons[1] == MEDIEVIL_DMM_CMC_DIFFERS);
    image[s->cmc_resolve + 10] ^= 1;
    image[s->vtable + MEDIEVIL_DMM_SLOT_CONSTRAIN] ^= 0x10;       /* the slot points elsewhere */
    CHECK(medievil_dmm_find(image, size, 0, reasons) == NULL && reasons[1] == MEDIEVIL_DMM_VTABLE_DIFFERS);
    image[s->vtable + MEDIEVIL_DMM_SLOT_CONSTRAIN] ^= 0x10;
    image[s->constrain + 10] = 0x20;                              /* another flag bit */
    CHECK(medievil_dmm_find(image, size, 0, reasons) == NULL && reasons[1] == MEDIEVIL_DMM_CONSTRAIN_DIFFERS);
    image[s->constrain + 10] = 0x10;
    CHECK(medievil_dmm_find(image, size, 0, NULL) == s);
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
static void real_images(const char *dir) {
    const char *tags[2] = {"0100", "0102"};
    for (unsigned b = 0; b < 2; ++b) {
        char path[1024];
        snprintf(path, sizeof(path), "%s/image_%s.bin", dir, tags[b]);
        uint64_t size = 0;
        unsigned char *image = read_file(path, &size);
        CHECK(image != NULL);
        if (!image) continue;
        int reasons[MEDIEVIL_DMM_BUILDS];
        const MedievilDmmSites *s = medievil_dmm_find(image, size, 0, reasons);
        CHECK(s == &medievil_dmm_builds[b]);
        CHECK(reasons[1 - b] != MEDIEVIL_DMM_MATCH);
        unsigned hits = 0, constrain_hits = 0;
        for (uint64_t i = 0; i + sizeof(medievil_dmm_block) <= size; ++i) {
            if (image[i] == 0x48 && !memcmp(image + i, medievil_dmm_block, sizeof(medievil_dmm_block))) ++hits;
            if (image[i] == 0x55 && i + sizeof(medievil_dmm_constrain_bytes) <= size &&
                !memcmp(image + i, medievil_dmm_constrain_bytes, sizeof(medievil_dmm_constrain_bytes)))
                ++constrain_hits;
        }
        CHECK(hits == 1);
        printf("image_%s.bin: %s (ResolvePenetrationImpl 0x%x, (iv) call 0x%x, character override 0x%x, "
               "ConstrainDirectionToPlane 0x%x; other build: %s; block %u hit, ConstrainDirectionToPlane bytes %u "
               "hits)\n", tags[b], s ? s->build : "no match", s ? s->resolve : 0, s ? s->call : 0,
               s ? s->cmc_resolve : 0, s ? s->constrain : 0, medievil_dmm_reasons[reasons[1 - b]], hits, constrain_hits);
        free(image);
    }
}

/* ---- the rule ---- */
static int close_to(float a, float b, float eps) { return fabsf(a - b) <= eps; }
static void rule_tests(void) {
    unsigned flags;
    const DmmVec v812 = {812.0f, 0, 0};
    /* 237 FPS: 812 / 237 = 3.43 cm -> one 30 FPS frame, 27.07 cm, same direction. */
    DmmVec d = runtime_depen_min_move_rule((DmmVec){812.0f / 237.0f, 0, 0}, v812, &flags);
    CHECK(flags == DMM_ADJUSTED && close_to(d.x, 812.0f / 30.0f, 1e-3f) && d.y == 0 && d.z == 0);
    /* 30 FPS: unchanged (equal, and longer). */
    d = runtime_depen_min_move_rule((DmmVec){812.0f / 30.0f, 0, 0}, v812, &flags);
    CHECK(close_to(d.x, 812.0f / 30.0f, 1e-4f) && d.y == 0 && d.z == 0);
    d = runtime_depen_min_move_rule((DmmVec){30.0f, 2.0f, 0}, v812, &flags);
    CHECK(flags == 0 && d.x == 30.0f && d.y == 2.0f && d.z == 0);
    /* Direction kept (the move's, not the velocity's). */
    d = runtime_depen_min_move_rule((DmmVec){0.5f, 1.0f, 0}, v812, &flags);
    CHECK(flags == DMM_ADJUSTED && close_to(d.x, 812.0f / 30.0f / sqrtf(5.0f), 1e-3f) &&
          close_to(d.y, 2.0f * 812.0f / 30.0f / sqrtf(5.0f), 1e-3f) && d.z == 0);
    /* Zero / near-zero move with velocity: the velocity's direction. */
    d = runtime_depen_min_move_rule((DmmVec){0, 0, 0}, (DmmVec){0, 600.0f, 0}, &flags);
    CHECK(flags == (DMM_ADJUSTED | DMM_VELOCITY_DIRECTION) && d.x == 0 && close_to(d.y, 20.0f, 1e-4f) && d.z == 0);
    d = runtime_depen_min_move_rule((DmmVec){0.01f, 0, 0}, (DmmVec){0, -300.0f, 0}, &flags);
    CHECK(flags == (DMM_ADJUSTED | DMM_VELOCITY_DIRECTION) && d.x == 0 && close_to(d.y, -10.0f, 1e-4f));
    /* The cap: 3000 cm/s would be 100 cm a frame. */
    d = runtime_depen_min_move_rule((DmmVec){1.0f, 0, 0}, (DmmVec){3000.0f, 0, 0}, &flags);
    CHECK(flags == DMM_ADJUSTED && close_to(d.x, 50.0f, 1e-4f));
    d = runtime_depen_min_move_rule((DmmVec){0, 0, 0}, (DmmVec){0, 0, -5000.0f}, &flags);
    CHECK(flags && close_to(d.z, -50.0f, 1e-4f));
    /* No velocity, NaN: unchanged (stock). */
    d = runtime_depen_min_move_rule((DmmVec){0.2f, 0, 0}, (DmmVec){0, 0, 0}, &flags);
    CHECK(flags == 0 && d.x == 0.2f);
    d = runtime_depen_min_move_rule((DmmVec){0, 0, 0}, (DmmVec){0, 0, 0}, &flags);
    CHECK(flags == 0 && d.x == 0 && d.y == 0 && d.z == 0);
    d = runtime_depen_min_move_rule((DmmVec){0.2f, 0, 0}, (DmmVec){NAN, 0, 0}, &flags);
    CHECK(flags == 0 && d.x == 0.2f);
    /* A slow velocity below the move: never shorter. */
    d = runtime_depen_min_move_rule((DmmVec){0.04f, 0, 0}, (DmmVec){0.3f, 0, 0}, &flags);
    CHECK(flags == 0 && d.x == 0.04f);
}

/* ---- the stub on guest-like code ----
 * CODE: prefix (sets r13 = component, [rsp+0x18] = hit, r12 = out, sentinels in rbx / r14 / r15 and in the stack
 * slots [rsp+0x10] / [rsp+0xd0], records rsp / rbp), the game's 0x2a-byte block, suffix (writes xmm0.xy, xmm1.x,
 * the registers and the slots to out, restores). CONSTRAIN: the game's ConstrainDirectionToPlane. STUB: fix B's. */
static const unsigned char harness_prefix[] = {
    0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x53,0x48,0x83,0xe4,0xe0,0x48,0x81,0xec,
    0x00,0x01,0x00,0x00,0x49,0x89,0xfd,0x48,0x89,0x74,0x24,0x18,0x49,0x89,0xd4,0x48,0xbb,0x44,0x44,0x33,
    0x33,0x22,0x22,0x11,0x11,0x49,0xbe,0x88,0x88,0x77,0x77,0x66,0x66,0x55,0x55,0x49,0xbf,0xcc,0xcc,0xbb,
    0xbb,0xaa,0xaa,0x99,0x99,0x48,0xb8,0xef,0xcd,0xab,0x89,0x67,0x45,0x23,0x01,0x48,0x89,0x84,0x24,0xd0,
    0x00,0x00,0x00,0x48,0x89,0x44,0x24,0x10,0x49,0x89,0x64,0x24,0x40,0x49,0x89,0x6c,0x24,0x58,
};
static const unsigned char harness_suffix[] = {
    0xc4,0xc1,0x78,0x13,0x04,0x24,0xc4,0xc1,0x7a,0x11,0x4c,0x24,0x08,0x49,0x89,0x5c,0x24,0x10,0x4d,0x89,
    0x6c,0x24,0x18,0x4d,0x89,0x74,0x24,0x20,0x4d,0x89,0x7c,0x24,0x28,0x48,0x8b,0x84,0x24,0xd0,0x00,0x00,
    0x00,0x49,0x89,0x44,0x24,0x30,0x48,0x8b,0x44,0x24,0x10,0x49,0x89,0x44,0x24,0x38,0x49,0x89,0x64,0x24,
    0x48,0x49,0x89,0x6c,0x24,0x50,0x48,0x8d,0x65,0xd8,0x5b,0x41,0x5c,0x41,0x5d,0x41,0x5e,0x41,0x5f,0x5d,
    0xc3,
};
typedef struct {
    float x, y, z, pad;
    uint64_t rbx, r13, r14, r15, slot_d0, slot_10, rsp_before, rsp_after, rbp_after, rbp_before;
} HarnessOut;
typedef __attribute__((sysv_abi)) void (*HarnessFn)(void *component, void *hit, HarnessOut *out);
enum { CODE = 0x000, CONSTRAIN = 0x200, STUB = 0x300, CODE_SIZE = 0x1000 };
static unsigned char *code;
static unsigned site; /* offset of the call in CODE */
static uintptr_t vtable[0x500 / 8 + 1];
typedef struct { _Alignas(16) unsigned char bytes[0x200]; } Component;
static Component component;
static unsigned char hit[0x88];

static void build_code(void) {
    code = VirtualAlloc(NULL, CODE_SIZE, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    CHECK(code != NULL);
    if (!code) return;
    unsigned n = CODE;
    memcpy(code + n, harness_prefix, sizeof(harness_prefix));
    n += sizeof(harness_prefix);
    memcpy(code + n, medievil_dmm_block, sizeof(medievil_dmm_block));
    n += sizeof(medievil_dmm_block);
    site = n - MEDIEVIL_DMM_CALL_LENGTH;
    memcpy(code + n, harness_suffix, sizeof(harness_suffix));
    memcpy(code + CONSTRAIN, medievil_dmm_constrain_bytes, sizeof(medievil_dmm_constrain_bytes));
    vtable[MEDIEVIL_DMM_SLOT_CONSTRAIN / 8] = (uintptr_t)(code + CONSTRAIN);
    const uintptr_t vt = (uintptr_t)vtable;
    memcpy(component.bytes, &vt, 8);
}
static void install(void) {
    medievil_dmm_build_stub(code + STUB, (uintptr_t)runtime_depen_min_move);
    unsigned char bytes[MEDIEVIL_DMM_CALL_LENGTH];
    medievil_dmm_site_bytes(bytes, (int32_t)STUB - (int32_t)(site + 5));
    memcpy(code + site, bytes, sizeof(bytes));
    FlushInstructionCache(GetCurrentProcess(), code, CODE_SIZE);
}
static void uninstall(void) {
    memcpy(code + site, medievil_dmm_block + MEDIEVIL_DMM_BEFORE, MEDIEVIL_DMM_CALL_LENGTH);
    FlushInstructionCache(GetCurrentProcess(), code, CODE_SIZE);
}
/* The component's velocity and plane constraint; the hit's TraceStart / TraceEnd (a world location far from 0,
 * as in the levels). */
static void setup(DmmVec velocity, DmmVec move, int plane) {
    memcpy(component.bytes + MEDIEVIL_DMM_VELOCITY, &velocity, sizeof(velocity));
    component.bytes[0x128] = plane ? 0x10 : 0;
    const float normal[3] = {0, 0, 1};
    memcpy(component.bytes + 0x110, normal, sizeof(normal));
    const float start[3] = {53481.0f, 9539.0f, 47.0f};
    const float end[3] = {start[0] + move.x, start[1] + move.y, start[2] + move.z};
    memcpy(hit + 0x40, start, sizeof(start));
    memcpy(hit + 0x4c, end, sizeof(end));
}
static HarnessOut run(void) {
    HarnessOut out;
    memset(&out, 0, sizeof(out));
    ((HarnessFn)(uintptr_t)(code + CODE))(&component, hit, &out);
    CHECK(out.rbx == 0x1111222233334444ull && out.r14 == 0x5555666677778888ull && out.r15 == 0x9999aaaabbbbccccull);
    CHECK(out.r13 == (uint64_t)(uintptr_t)&component);
    CHECK(out.slot_d0 == 0x0123456789abcdefull && out.slot_10 == 0x0123456789abcdefull);
    CHECK(out.rsp_before == out.rsp_after && out.rbp_before == out.rbp_after);
    return out;
}
/* The move the hit gives (TraceEnd - TraceStart in float, as the game computes it). */
static DmmVec hit_move(void) {
    float s[3], e[3];
    memcpy(s, hit + 0x40, sizeof(s));
    memcpy(e, hit + 0x4c, sizeof(e));
    return (DmmVec){e[0] - s[0], e[1] - s[1], e[2] - s[2]};
}
static void stub_tests(void) {
    build_code();
    if (!code) return;
    const DmmVec v812 = {812.0f, 0, 0};
    /* Unpatched: the game's call, the move as the hit gives it. */
    setup(v812, (DmmVec){3.4f, 0, 0}, 0);
    HarnessOut o = run();
    DmmVec m = hit_move();
    CHECK(o.x == m.x && o.y == m.y && o.z == m.z);
    printf("unpatched (iv) move: %.4f %.4f %.4f (float resolution at x = 53481: %.4f)\n", (double)o.x, (double)o.y,
           (double)o.z, (double)(nextafterf(53481.0f, 1e9f) - 53481.0f));
    /* Observe only (the Dan trace's mode with fix B off): bit for bit the same. */
    runtime_depen_min_move_start(0);
    install();
    const HarnessOut observed = run();
    CHECK(observed.x == o.x && observed.y == o.y && observed.z == o.z);
    /* Fix B on. Case 1: a tiny move at 237 FPS. */
    runtime_depen_min_move_start(1);
    const uint64_t adjusted0 = runtime_depen_min_move_adjusted();
    setup(v812, (DmmVec){812.0f / 237.0f, 0, 0}, 0);
    o = run();
    printf("237 FPS move %.4f -> %.4f %.4f %.4f cm (one 30 FPS frame: %.4f)\n", (double)hit_move().x, (double)o.x,
           (double)o.y, (double)o.z, 812.0 / 30.0);
    CHECK(close_to(o.x, 812.0f / 30.0f, 1e-3f) && o.y == 0 && o.z == 0);
    CHECK(runtime_depen_min_move_adjusted() == adjusted0 + 1);
    /* Case 2: a 30 FPS move: unchanged (within the world coordinates' float step, 0.0039 cm here: the hit's
     * TraceEnd - TraceStart can come out a step under Velocity / 30). */
    setup(v812, (DmmVec){812.0f / 30.0f, 0, 0}, 0);
    m = hit_move();
    o = run();
    CHECK(close_to(o.x, m.x, 4e-3f) && o.y == m.y && o.z == m.z);
    setup(v812, (DmmVec){40.0f, -3.0f, 0}, 0);
    m = hit_move();
    o = run();
    CHECK(o.x == m.x && o.y == m.y && o.z == m.z);
    /* Case 3: zero move with velocity: the velocity's direction, one 30 FPS frame. */
    setup((DmmVec){0, 600.0f, 0}, (DmmVec){0, 0, 0}, 0);
    o = run();
    CHECK(o.x == 0 && close_to(o.y, 20.0f, 1e-4f) && o.z == 0);
    /* Zero move, no velocity: zero (the game then skips (iv), as stock). */
    setup((DmmVec){0, 0, 0}, (DmmVec){0, 0, 0}, 0);
    o = run();
    CHECK(o.x == 0 && o.y == 0 && o.z == 0);
    /* Case 4: the 50 cm cap. */
    setup((DmmVec){0, 3000.0f, 0}, (DmmVec){0, 2.0f, 0}, 0);
    o = run();
    CHECK(o.x == 0 && close_to(o.y, 50.0f, 1e-3f) && o.z == 0);
    /* Diagonal move keeps its direction. */
    setup(v812, (DmmVec){2.0f, 2.0f, 0}, 0);
    o = run();
    CHECK(close_to(o.x, 812.0f / 30.0f / sqrtf(2.0f), 2e-3f) && close_to(o.y, o.x, 1e-3f) && o.z == 0);
    /* The plane constraint (bConstrainToPlane, normal z): the game's function removes z first, then the rule. */
    setup(v812, (DmmVec){3.0f, 0, 1.0f}, 1);
    o = run();
    CHECK(close_to(o.x, 812.0f / 30.0f, 1e-3f) && o.y == 0 && fabsf(o.z) < 1e-4f);
    /* A velocity pointing out of the plane, zero move: constrained after the scaling. */
    setup((DmmVec){300.0f, 0, 400.0f}, (DmmVec){0, 0, 0}, 1);
    o = run();
    CHECK(close_to(o.x, 10.0f, 1e-3f) && fabsf(o.z) < 1e-4f); /* |v| / 30 = 16.67 along (0.6, 0, 0.8), z removed */
#if GOW3_DEV_TOOLS
    /* The dev build reports each call to the Dan trace while it is on. */
    trace_on = 1;
    const unsigned calls0 = trace_calls;
    setup(v812, (DmmVec){812.0f / 237.0f, 0, 0}, 0);
    o = run();
    CHECK(trace_calls == calls0 + 1 && trace_flags == DMM_ADJUSTED && trace_adjust == 1);
    CHECK(trace_out[0] == o.x && close_to(trace_constrained[0], 812.0f / 237.0f, 2e-3f));
    runtime_depen_min_move_start(0);
    run();
    CHECK(trace_calls == calls0 + 2 && trace_flags == 0 && trace_adjust == 0);
    trace_on = 0;
#endif
    /* Cost per call (hot caches): the game's call against the stub + helper. */
    enum { BENCH = 2000000 };
    LARGE_INTEGER f, t0, t1;
    QueryPerformanceFrequency(&f);
    setup(v812, (DmmVec){812.0f / 237.0f, 0, 0}, 0);
    const char *names[3] = {"unpatched (the game's call)", "stub, observe only", "stub, fix B lengthens"};
    for (unsigned c = 0; c < 3; ++c) {
        if (c == 0) uninstall();
        else {
            runtime_depen_min_move_start(c == 2);
            install();
        }
        HarnessOut out;
        QueryPerformanceCounter(&t0);
        for (int k = 0; k < BENCH; ++k) ((HarnessFn)(uintptr_t)(code + CODE))(&component, hit, &out);
        QueryPerformanceCounter(&t1);
        printf("  %-30s %6.2f ns a call\n", names[c], (double)(t1.QuadPart - t0.QuadPart) * 1e9 / (double)f.QuadPart / BENCH);
    }
    uninstall();
}

int main(int argc, char **argv) {
    synthetic_sites();
    for (int i = 1; i + 1 < argc; ++i)
        if (!strcmp(argv[i], "--images")) real_images(argv[i + 1]);
    rule_tests();
    stub_tests();
    if (failures) {
        printf("depen-min-move-test: %d FAILED\n", failures);
        return 1;
    }
    printf("depen-min-move-test: all passed\n");
    return 0;
}
