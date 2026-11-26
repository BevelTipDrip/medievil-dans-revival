/* SPDX-License-Identifier: GPL-2.0-or-later */
/* GOW3_AK_REVERB_GATE (card ue4/ak-reverb-gate): the site table on a synthetic image (each check), the real 01.00 and
 * 01.02 images (--images <dir with image_0100.bin and image_0102.bin>), the stub on hand-written guest code shaped
 * like UpdateGameObjectPosition's call site (tick on / off, the 1/60 s gate with the real clock, the FVector in
 * xmm0 / xmm1 and rdi kept across the helper, the counting mode), the R1b table (reuse, many components, evictions,
 * clock wrap) and the cost per call. ninja -C out/gpu ak-reverb-gate-test; ak-reverb-gate-test [--images <dir>]. */
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "ak_reverb_hook.h"
#include "runtime_ak_reverb_gate.h"
#ifndef GOW3_DEV_TOOLS
#define GOW3_DEV_TOOLS 1
#endif
#if GOW3_DEV_TOOLS
#include "runtime_physx_queries.h"
#endif

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); ++failures; } } while (0)

/* The dev build's helper counts through the PhysX query stats: recorded here. */
static unsigned counted[16];
void runtime_physx_queries_count(unsigned kind) { if (kind < 16) ++counted[kind]; }

/* ---- the site table ---- */
static void put_site(unsigned char *image, const MedievilAkReverbSites *s) {
    memcpy(image + s->call - MEDIEVIL_AK_REVERB_CALL_BEFORE, medievil_ak_reverb_call_bytes,
           sizeof(medievil_ak_reverb_call_bytes));
    const int32_t rel = (int32_t)((int64_t)s->lookup - ((int64_t)s->call + 5));
    memcpy(image + s->call + 1, &rel, 4);
    memcpy(image + s->update_position, medievil_ak_update_position_head, sizeof(medievil_ak_update_position_head));
    memcpy(image + s->lookup, medievil_ak_lookup_head, sizeof(medievil_ak_lookup_head));
    memcpy(image + s->tick_enabled, medievil_ak_tick_enabled_bytes, sizeof(medievil_ak_tick_enabled_bytes));
}
static void synthetic_sites(void) {
    const uint64_t size = 0x2000000;
    unsigned char *image = calloc(1, size);
    CHECK(image != NULL);
    if (!image) return;
    int reasons[MEDIEVIL_AK_REVERB_BUILDS];
    CHECK(medievil_ak_reverb_find(image, size, reasons) == NULL);
    CHECK(reasons[0] == MEDIEVIL_AK_REVERB_CALL_DIFFERS && reasons[1] == MEDIEVIL_AK_REVERB_CALL_DIFFERS);
    const MedievilAkReverbSites *s = &medievil_ak_reverb_builds[1];
    CHECK(!strcmp(s->build, "01.02"));
    put_site(image, s);
    CHECK(medievil_ak_reverb_find(image, size, reasons) == s && reasons[1] == MEDIEVIL_AK_REVERB_MATCH);
    CHECK(medievil_ak_reverb_find(image, s->call + 4, reasons) == NULL && reasons[1] == MEDIEVIL_AK_REVERB_OUTSIDE);
    image[s->call - 0x1d] ^= 1;                                   /* the device's MaxAuxBus offset */
    CHECK(medievil_ak_reverb_find(image, size, reasons) == NULL && reasons[1] == MEDIEVIL_AK_REVERB_CALL_DIFFERS);
    image[s->call - 0x1d] ^= 1;
    image[s->call] = 0xe9;                                        /* a jump, not a call */
    CHECK(medievil_ak_reverb_find(image, size, NULL) == NULL);
    image[s->call] = 0xe8;
    image[s->call + 1] ^= 0x10;                                   /* another target */
    CHECK(medievil_ak_reverb_find(image, size, reasons) == NULL && reasons[1] == MEDIEVIL_AK_REVERB_TARGET_DIFFERS);
    image[s->call + 1] ^= 0x10;
    image[s->lookup + 16] ^= 1;                                   /* sub rsp, 0x48 changed */
    CHECK(medievil_ak_reverb_find(image, size, reasons) == NULL && reasons[1] == MEDIEVIL_AK_REVERB_FUNCTION_DIFFERS);
    image[s->lookup + 16] ^= 1;
    image[s->update_position + 12] ^= 1;                          /* sub rsp, 0x68 changed */
    CHECK(medievil_ak_reverb_find(image, size, NULL) == NULL);
    image[s->update_position + 12] ^= 1;
    image[s->tick_enabled + 6] = 0x3d;                            /* [rdi+0x3d]: another field */
    CHECK(medievil_ak_reverb_find(image, size, reasons) == NULL && reasons[1] == MEDIEVIL_AK_REVERB_TICK_DIFFERS);
    image[s->tick_enabled + 6] = 0x3f;
    CHECK(medievil_ak_reverb_find(image, size, NULL) == s);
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
        int reasons[MEDIEVIL_AK_REVERB_BUILDS];
        const MedievilAkReverbSites *s = medievil_ak_reverb_find(image, size, reasons);
        CHECK(s == &medievil_ak_reverb_builds[b]);
        CHECK(reasons[1 - b] != MEDIEVIL_AK_REVERB_MATCH); /* the other build's offsets do not match this image */
        /* The 0x25 bytes occur once in the image: no other site looks like this one. */
        unsigned hits = 0;
        for (uint64_t i = 0; i + sizeof(medievil_ak_reverb_call_bytes) <= size; ++i)
            if (image[i] == 0x80 && !memcmp(image + i, medievil_ak_reverb_call_bytes, sizeof(medievil_ak_reverb_call_bytes)))
                ++hits;
        CHECK(hits == 1);
        printf("image_%s.bin: %s (call 0x%x -> 0x%x, IsComponentTickEnabled 0x%x; other build: %s; pattern %u hit)\n",
               tags[b], s ? s->build : "no match", s ? s->call : 0, s ? s->lookup : 0, s ? s->tick_enabled : 0,
               medievil_ak_reverb_reasons[reasons[1 - b]], hits);
        free(image);
    }
}

/* ---- the stub on guest-like code ----
 * SITE(component): push rbp; mov rbp, rsp; push rbx; sub rsp, 8; mov rbx, rdi; then the game's last three
 * instructions before the call (vmovupd xmm0, [rbx+0x190]; mov rdi, rbx; vpermilpd xmm1, xmm0, 1); call LOOKUP
 * (patched to the stub); add rsp, 8; pop rbx; pop rbp; ret. LOOKUP: jmp [rip] to the host's recorder. */
typedef struct { float x, y, z; } Vec3;
typedef __attribute__((sysv_abi)) void (*SiteFn)(void *component);
enum { SITE = 0x000, LOOKUP = 0x080, STUB = 0x100, CODE_SIZE = 0x1000 };
static unsigned char *code;
static struct { unsigned calls; const void *component; Vec3 at; } seen;
static __attribute__((sysv_abi)) void lookup_recorder(void *component, Vec3 at) {
    ++seen.calls;
    seen.component = component;
    seen.at = at;
}
static unsigned site_call; /* offset of the e8 in SITE */
static void build_code(void) {
    code = VirtualAlloc(NULL, CODE_SIZE, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    CHECK(code != NULL);
    static const unsigned char head[] = {0x55, 0x48,0x89,0xe5, 0x53, 0x48,0x83,0xec,0x08, 0x48,0x89,0xfb};
    static const unsigned char tail[] = {0x48,0x83,0xc4,0x08, 0x5b, 0x5d, 0xc3};
    unsigned n = SITE;
    memcpy(code + n, head, sizeof(head));
    n += sizeof(head);
    /* vmovupd xmm0, [rbx+0x190]; mov rdi, rbx; vpermilpd xmm1, xmm0, 1; e8 */
    memcpy(code + n, medievil_ak_reverb_call_bytes + 0x13, sizeof(medievil_ak_reverb_call_bytes) - 0x13);
    n += sizeof(medievil_ak_reverb_call_bytes) - 0x13;
    site_call = n - 1;
    const int32_t rel = (int32_t)LOOKUP - (int32_t)(site_call + 5);
    memcpy(code + n, &rel, 4);
    n += 4;
    memcpy(code + n, tail, sizeof(tail));
    static const unsigned char jump[] = {0xff,0x25,0,0,0,0};
    memcpy(code + LOOKUP, jump, sizeof(jump));
    const uintptr_t recorder = (uintptr_t)lookup_recorder;
    memcpy(code + LOOKUP + 6, &recorder, 8);
}
/* The stub at STUB and the site's call pointed at it (helper 0: tick test only). */
static void install(uintptr_t helper, int tick_first) {
    const size_t n = medievil_ak_reverb_build_stub(code + STUB, helper, tick_first, (uintptr_t)(code + LOOKUP));
    CHECK(n > 0 && n <= MEDIEVIL_AK_REVERB_STUB_MAX);
    const int32_t rel = (int32_t)STUB - (int32_t)(site_call + 5);
    memcpy(code + site_call + 1, &rel, 4);
    FlushInstructionCache(GetCurrentProcess(), code, CODE_SIZE);
}
static void uninstall(void) {
    const int32_t rel = (int32_t)LOOKUP - (int32_t)(site_call + 5);
    memcpy(code + site_call + 1, &rel, 4);
    FlushInstructionCache(GetCurrentProcess(), code, CODE_SIZE);
}
/* A component as the stub sees it: TickState at +0x3f, ComponentToWorld.Translation at +0x190. */
typedef struct { _Alignas(16) unsigned char bytes[0x400]; } Component;
static Component components[8];
static void component_init(Component *c, unsigned char tick, float x) {
    memset(c, 0, sizeof(*c));
    c->bytes[MEDIEVIL_AK_TICK_STATE] = tick;
    const float translation[4] = {x, x + 1.5f, x - 2.25f, 1.0f};
    memcpy(c->bytes + 0x190, translation, sizeof(translation));
}
/* Runs SITE; 1 if the lookup ran (with this component and its translation). */
static int run_site(Component *c) {
    const unsigned before = seen.calls;
    ((SiteFn)(uintptr_t)(code + SITE))(c);
    if (seen.calls == before) return 0;
    float t[3];
    memcpy(t, c->bytes + 0x190, sizeof(t));
    CHECK(seen.component == c);
    CHECK(seen.at.x == t[0] && seen.at.y == t[1] && seen.at.z == t[2]);
    return 1;
}
static void spin_ms(double ms) {
    LARGE_INTEGER f, t0, t;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t0);
    do QueryPerformanceCounter(&t);
    while ((double)(t.QuadPart - t0.QuadPart) * 1000.0 / (double)f.QuadPart < ms);
}

static void stub_tests(void) {
    build_code();
    if (!code) return;
    component_init(&components[0], 1, 10.0f);  /* tick enabled */
    component_init(&components[1], 0, 20.0f);  /* tick disabled */
    component_init(&components[2], 2, 30.0f);  /* tick cooling down (an interval): enabled */
    /* Unpatched: every call reaches the lookup. */
    CHECK(run_site(&components[0]) && run_site(&components[1]) && run_site(&components[2]));
    /* R1a, no helper (mode 1 without the stats). */
    install(0, 1);
    CHECK(run_site(&components[0]) && run_site(&components[0]));
    CHECK(!run_site(&components[1]));
    CHECK(run_site(&components[2]));
    /* R1a + R1b (mode 2): tick off skipped by the stub, tick on at most once per interval (real clock). */
    runtime_ak_reverb_gate_start(2, 0);
    const double interval = runtime_ak_reverb_gate_interval_ms();
    CHECK(interval > 1000.0 / 60 && interval < 1000.0 / 60 + 0.1);
    install((uintptr_t)runtime_ak_reverb_gate, 1);
    CHECK(!run_site(&components[1]));
    CHECK(run_site(&components[0]));
    CHECK(!run_site(&components[0]));             /* again at once: gated */
    CHECK(run_site(&components[2]));              /* another component: its own entry */
    spin_ms(8);
    CHECK(!run_site(&components[0]));             /* 8 ms later: still gated */
    spin_ms(9.5);
    CHECK(run_site(&components[0]));              /* > 1/60 s after the first: runs */
    CHECK(!run_site(&components[0]));
    /* Tick switched off: skipped; on again within the interval: still gated by its last lookup. */
    components[0].bytes[MEDIEVIL_AK_TICK_STATE] = 0;
    CHECK(!run_site(&components[0]));
    components[0].bytes[MEDIEVIL_AK_TICK_STATE] = 1;
    spin_ms(17.5);
    CHECK(run_site(&components[0]));
    /* Over many frames at ~4 ms (237 FPS): ~1 lookup per 1/60 s, never two closer than the interval. */
    LARGE_INTEGER f, t, last = {0};
    QueryPerformanceFrequency(&f);
    unsigned ran = 0, frames = 0;
    double closest = 1e9;
    spin_ms(17.5);
    for (frames = 0; frames < 60; ++frames) {
        if (run_site(&components[0])) {
            QueryPerformanceCounter(&t);
            if (ran) {
                const double ms = (double)(t.QuadPart - last.QuadPart) * 1000.0 / (double)f.QuadPart;
                if (ms < closest) closest = ms;
            }
            last = t;
            ++ran;
        }
        spin_ms(4.2);
    }
    printf("R1b at a 4.2 ms frame: %u lookups in %u frames (closest %.2f ms apart; interval %.3f ms)\n", ran, frames,
           closest, interval);
    CHECK(ran >= 10 && ran <= 16);
    CHECK(closest >= 1000.0 / 60);
#if GOW3_DEV_TOOLS
    /* The counting mode (dev build, PhysX query stats on): the helper sees every call and counts its outcome. */
    memset(counted, 0, sizeof(counted));
    runtime_ak_reverb_gate_start(1, 1);
    install((uintptr_t)runtime_ak_reverb_gate, 0);
    CHECK(!run_site(&components[1]));
    CHECK(run_site(&components[0]) && run_site(&components[0]));
    CHECK(counted[PQ_KIND_AK_SKIP_TICK] == 1 && counted[PQ_KIND_AK_LOOKUP] == 2 && counted[PQ_KIND_AK_SKIP_TIME] == 0);
    memset(counted, 0, sizeof(counted));
    runtime_ak_reverb_gate_start(2, 1);
    component_init(&components[4], 1, 40.0f);
    CHECK(run_site(&components[4]));
    CHECK(!run_site(&components[4]));
    CHECK(!run_site(&components[1]));
    CHECK(counted[PQ_KIND_AK_LOOKUP] == 1 && counted[PQ_KIND_AK_SKIP_TIME] == 1 && counted[PQ_KIND_AK_SKIP_TICK] == 1);
#endif

    /* Cost per call: the unpatched site against each stub (hot caches; the lookup is the recorder). */
    enum { BENCH = 2000000 };
    struct { const char *name; uintptr_t helper; int tick_first, mode; Component *c; } cases[] = {
        {"unpatched, lookup runs", 0, -1, 0, &components[0]},
        {"R1a stub, tick off (skip)", 0, 1, 1, &components[1]},
        {"R1a stub, tick on (lookup runs)", 0, 1, 1, &components[0]},
        {"R1b stub, tick off (skip in the stub)", 1, 1, 2, &components[1]},
        {"R1b stub, tick on, gated (helper skips)", 1, 1, 2, &components[0]},
    };
    for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        if (cases[i].tick_first < 0) uninstall();
        else {
            if (cases[i].mode) runtime_ak_reverb_gate_start(cases[i].mode, 0);
            install(cases[i].helper ? (uintptr_t)runtime_ak_reverb_gate : 0, cases[i].tick_first);
        }
        run_site(cases[i].c);
        LARGE_INTEGER t0, t1;
        QueryPerformanceCounter(&t0);
        for (int k = 0; k < BENCH; ++k) ((SiteFn)(uintptr_t)(code + SITE))(cases[i].c);
        QueryPerformanceCounter(&t1);
        printf("  %-42s %6.2f ns a call\n", cases[i].name,
               (double)(t1.QuadPart - t0.QuadPart) * 1e9 / (double)f.QuadPart / BENCH);
    }
    uninstall();
}

/* ---- the R1b table (fake clock) ---- */
static uint64_t table[2 * MEDIEVIL_AK_GATE_SETS];
static void table_tests(void) {
    const uint32_t interval = 1304;
    const uintptr_t base = (uintptr_t)0x1c0000000ull; /* guest-heap-like addresses (above 4 GiB) */
    /* One component: runs, gated until the interval passed. */
    CHECK(medievil_ak_gate_should_run(table, base, 1000, interval));
    CHECK(!medievil_ak_gate_should_run(table, base, 1000, interval));
    CHECK(!medievil_ak_gate_should_run(table, base, 1000 + interval - 1, interval));
    CHECK(medievil_ak_gate_should_run(table, base, 1000 + interval, interval));
    /* Destroyed and its address reused: the new component's first update within the interval is skipped (its
     * BeginPlay ran its own lookup), the next one after the interval runs. */
    CHECK(!medievil_ak_gate_should_run(table, base, 1000 + interval + 5, interval));
    CHECK(medievil_ak_gate_should_run(table, base, 1000 + 2 * interval, interval));
    /* Never gated: pointers below 64 KiB (tag 0) and above 2^48. */
    CHECK(medievil_ak_gate_should_run(table, 0x8000, 5, interval) && medievil_ak_gate_should_run(table, 0x8000, 5, interval));
    CHECK(medievil_ak_gate_should_run(table, (uintptr_t)1 << 48, 5, interval) &&
          medievil_ak_gate_should_run(table, (uintptr_t)1 << 48, 5, interval));
    /* Clock wrap: a lookup just before 2^32 gates just after it. */
    CHECK(medievil_ak_gate_should_run(table, base + 0x400, 0xffffff00u, interval));
    CHECK(!medievil_ak_gate_should_run(table, base + 0x400, 0x100, interval));
    CHECK(medievil_ak_gate_should_run(table, base + 0x400, (uint32_t)(0xffffff00u + interval), interval));
    /* Neighbours share no entry: two components 16 bytes apart and two whose pointers differ only above bit 16. */
    memset(table, 0, sizeof(table));
    CHECK(medievil_ak_gate_should_run(table, base, 50, interval));
    CHECK(medievil_ak_gate_should_run(table, base + 16, 50, interval));
    CHECK(medievil_ak_gate_should_run(table, base + 0x10000, 50, interval));
    CHECK(medievil_ak_gate_should_run(table, base + ((uintptr_t)1 << 40), 50, interval));
    CHECK(!medievil_ak_gate_should_run(table, base, 51, interval) && !medievil_ak_gate_should_run(table, base + 16, 51, interval));
    /* Many components (UObject-like spacing, 0x3a0 bytes): every frame (~3 units apart here: 237 FPS in 12.8 us
     * units would be ~330, scaled down) each one updates once. Shadow check: a skip only ever happens for a
     * component that ran less than the interval ago; with up to a few thousand components almost all are gated. */
    const unsigned counts[] = {100, 1000, 4000, 20000};
    for (unsigned c = 0; c < sizeof(counts) / sizeof(counts[0]); ++c) {
        const unsigned n = counts[c];
        memset(table, 0, sizeof(table));
        uint32_t *last = calloc(n, sizeof(uint32_t));
        unsigned char *ever = calloc(n, 1);
        if (!last || !ever) { free(last); free(ever); CHECK(0); return; }
        uint64_t runs = 0, skips = 0, wrong = 0, late = 0;
        const uint32_t frame = 330;
        uint32_t now = 7;
        for (unsigned f = 0; f < 40; ++f, now += frame) {
            for (unsigned i = 0; i < n; ++i) {
                const uintptr_t p = base + (uintptr_t)i * 0x3a0;
                if (medievil_ak_gate_should_run(table, p, now, interval)) {
                    ++runs;
                    last[i] = now;
                    ever[i] = 1;
                } else {
                    ++skips;
                    if (!ever[i] || now - last[i] >= interval) ++wrong; /* skipped without a recent lookup */
                }
                if (ever[i] && now - last[i] > interval + frame) ++late;
            }
        }
        const double skipped = 100.0 * (double)skips / (double)(runs + skips);
        printf("table, %5u components x 40 frames (frame = interval / %.1f): %.1f%% skipped, %" PRIu64
               " wrong skips, %" PRIu64 " late\n", n, (double)interval / frame, skipped, wrong, late);
        CHECK(wrong == 0 && late == 0);
        if (n <= 1000) CHECK(skipped > 70.0);  /* ideal: 1 - 1/ceil(interval / frame) = 75% */
        free(last);
        free(ever);
    }
}

int main(int argc, char **argv) {
    synthetic_sites();
    for (int i = 1; i + 1 < argc; ++i)
        if (!strcmp(argv[i], "--images")) real_images(argv[i + 1]);
    table_tests();
    stub_tests();
    if (failures) {
        printf("ak-reverb-gate-test: %d FAILED\n", failures);
        return 1;
    }
    printf("ak-reverb-gate-test: all passed\n");
    return 0;
}
