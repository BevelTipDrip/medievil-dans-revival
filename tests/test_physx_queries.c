/* SPDX-License-Identifier: GPL-2.0-or-later */
/* GOW3_PHYSX_QUERY_STATS (card tooling/physx-queries): the site tables, the entry stub on hand-made guest code with
 * frame pointers, the frame walk's bounds, the path-native wrapper's FName key, per-frame / per-thread rows and the
 * CSV; the cost of one counted call through the stub. ninja -C out/gpu physx-queries-test;
 * physx-queries-test [--images <dir with image_0100.bin and image_0102.bin>] (checks the real eboot images)
 * [--keep] (leaves the CSV in %TEMP%). */
#include <inttypes.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "physx_query_hook.h"
#include "runtime_physx_queries.h"

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); ++failures; } } while (0)

/* The runtime's: thread names, FName texts. */
static __thread const char *test_thread_name = "main";
const char *runtime_thread_current_name(void) { return test_thread_name; }
int gow3_fname_text(uint64_t fname, char *out, size_t size) {
    snprintf(out, size, "N%u", (unsigned)fname);
    return 1;
}

/* An image with the 01.02 sites (base 0: offsets stored as they are in an unrelocated image file). */
static void synthetic_sites(void) {
    const MedievilPhysxQuerySites *s = &medievil_physx_query_builds[1];
    const uint64_t size = 0x5400000;
    unsigned char *image = calloc(1, size);
    CHECK(image != NULL);
    if (!image) return;
    memcpy(image + s->lock_reader, medievil_physx_lock_reader_bytes, sizeof(medievil_physx_lock_reader_bytes));
    const int32_t rel = (int32_t)((int64_t)s->lock_reader_atomic - ((int64_t)s->lock_reader + 0x20));
    memcpy(image + s->lock_reader + 0x1c, &rel, 4);
    memcpy(image + s->lock_reader_atomic, medievil_physx_atomic_bytes, sizeof(medievil_physx_atomic_bytes));
    uint64_t text = 0x3ee0000;
    for (unsigned i = 0; i < MEDIEVIL_PHYSX_NATIVES; ++i) {
        const uint64_t exec = s->exec[i];
        strcpy((char *)image + text, medievil_physx_native_names[i]);
        memcpy(image + s->slot[i] - 8, &text, 8);
        memcpy(image + s->slot[i], &exec, 8);
        memcpy(image + exec, medievil_physx_exec_head, sizeof(medievil_physx_exec_head));
        text += 64;
    }
    CHECK(medievil_physx_query_find(image, size, 0) == s);
    CHECK(medievil_physx_query_find(image, size, 0x1000) == NULL); /* slots not relocated to that base */
    image[s->lock_reader + 0x2a] ^= 1;                               /* add rsp, 8 changed */
    CHECK(medievil_physx_query_find(image, size, 0) == NULL);
    image[s->lock_reader + 0x2a] ^= 1;
    memcpy(image + s->slot[3] - 8 + 0, &(uint64_t){text}, 8);      /* MoveToActor's name pointer elsewhere */
    CHECK(medievil_physx_query_find(image, size, 0) == NULL);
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
        const MedievilPhysxQuerySites *s = medievil_physx_query_find(image, size, 0);
        CHECK(s == &medievil_physx_query_builds[b]);
        printf("image_%s.bin: %s\n", tags[b], s ? s->build : "no match");
        free(image);
    }
}

/* Guest-like code (System V, frame pointers): outer -> mid -> target; target returns rdi + 1. */
typedef __attribute__((sysv_abi)) uint64_t (*GuestFn)(uint64_t);
enum { OUTER = 0x000, MID = 0x040, TARGET = 0x080, STUB = 0x200, CODE_SIZE = 0x1000 };
static unsigned char *code;
static void emit_caller(unsigned at, unsigned callee) {
    static const unsigned char head[] = {0x55, 0x48, 0x89, 0xe5, 0xe8}; /* push rbp; mov rbp, rsp; call */
    memcpy(code + at, head, sizeof(head));
    const int32_t rel = (int32_t)callee - (int32_t)(at + 9);
    memcpy(code + at + 5, &rel, 4);
    code[at + 9] = 0x5d; /* pop rbp */
    code[at + 10] = 0xc3;
}
static int build_code(void) {
    code = VirtualAlloc(NULL, CODE_SIZE, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!code) return 0;
    emit_caller(OUTER, MID);
    emit_caller(MID, TARGET);
    static const unsigned char target[] = {
        0x55, 0x48, 0x89, 0xe5, 0x53, /* push rbp; mov rbp, rsp; push rbx */
        0x48, 0x8d, 0x47, 0x01,       /* lea rax, [rdi+1] */
        0x5b, 0x5d, 0xc3              /* pop rbx; pop rbp; ret */
    };
    memcpy(code + TARGET, target, sizeof(target));
    const size_t n = medievil_physx_build_entry_stub(code + STUB, (uintptr_t)runtime_physx_query_hit, 0,
                                                     code + TARGET, 5, (uintptr_t)(code + TARGET + 5));
    if (!n || n > MEDIEVIL_PHYSX_STUB_MAX) return 0;
    const int32_t rel = (int32_t)(STUB - (TARGET + 5));
    code[TARGET] = 0xe9;
    memcpy(code + TARGET + 1, &rel, 4);
    FlushInstructionCache(GetCurrentProcess(), code, CODE_SIZE);
    return 1;
}
static uint64_t call_outer(uint64_t value) { return ((GuestFn)(uintptr_t)(code + OUTER))(value); }

static void *other_thread(void *argument) {
    (void)argument;
    test_thread_name = "TaskGraphThreadNP 0";
    for (int i = 0; i < 2; ++i) CHECK(call_outer(10) == 11);
    return NULL;
}

/* A path native's original: marks that it ran. */
static int original_ran;
static __attribute__((sysv_abi)) void original_native(void *context, void *stack, void *result) {
    (void)context; (void)stack;
    original_ran++;
    *(int *)result = 7;
}

static int count_rows(const char *csv, const char *prefix, uint64_t *calls_sum) {
    FILE *f = fopen(csv, "r");
    if (!f) return -1;
    char line[2048];
    int n = 0;
    *calls_sum = 0;
    while (fgets(line, sizeof(line), f)) {
        if (strncmp(line, prefix, strlen(prefix))) continue;
        ++n;
        /* count,<second>,<key id>,<calls>,<ns> */
        const char *p = line;
        for (int c = 0; c < 3 && p; ++c) p = strchr(p + 1, ',');
        if (p) *calls_sum += strtoull(p + 1, NULL, 10);
    }
    fclose(f);
    return n;
}
static int has_line(const char *csv, const char *text) {
    FILE *f = fopen(csv, "r");
    if (!f) return 0;
    char line[2048];
    int found = 0;
    while (!found && fgets(line, sizeof(line), f)) found = strstr(line, text) != NULL;
    fclose(f);
    return found;
}

int main(int argc, char **argv) {
    synthetic_sites();
    for (int i = 1; i + 1 < argc; ++i)
        if (!strcmp(argv[i], "--images")) real_images(argv[i + 1]);
    if (!build_code()) { printf("FAIL: guest code\n"); return 1; }
    char csv[MAX_PATH];
    GetTempPathA(sizeof(csv), csv);
    strcat(csv, "physx-queries-test.csv");
    CHECK(runtime_physx_queries_start((uintptr_t)code, CODE_SIZE, NULL, "test", csv));

    /* Frame 0: 3 calls; frame 1: 5 calls; then 2 on another thread. */
    for (int i = 0; i < 3; ++i) CHECK(call_outer(41) == 42);
    runtime_physx_queries_flip(100);
    for (int i = 0; i < 5; ++i) CHECK(call_outer(1) == 2);
    pthread_t thread;
    pthread_create(&thread, NULL, other_thread, NULL);
    pthread_join(thread, NULL);
    runtime_physx_queries_flip(101);

    /* The frame walk stays inside the stack and the image. */
    runtime_physx_query_hit(0x12345, 0x1234, (uintptr_t)&thread, 0);                 /* outside: key 0xffffffff */
    uintptr_t frames[6];
    frames[0] = (uintptr_t)&frames[2]; frames[1] = (uintptr_t)code + 0x111;           /* -> frame 2 */
    frames[2] = (uintptr_t)&frames[4]; frames[3] = (uintptr_t)code + 0x222;
    frames[4] = (uintptr_t)&frames[0]; frames[5] = (uintptr_t)code + 0x333;           /* loops back: stop */
    runtime_physx_query_hit((uintptr_t)code + 0x10, (uintptr_t)&frames[0], (uintptr_t)&frames[0], 0);
    runtime_physx_query_hit((uintptr_t)code + 0x10, (uintptr_t)&frames[0], (uintptr_t)&frames[1], 0); /* below rsp */

    /* A path native: FFrame Node +0x10, Object +0x18; names at +0x18, outer +0x20, class +0x10. */
    unsigned char function[0x40] = {0}, owner[0x40] = {0}, object[0x40] = {0}, cls[0x40] = {0}, frame[0x40] = {0};
    const uint64_t fn_name = 11, owner_name = 22, cls_name = 33;
    memcpy(function + 0x18, &fn_name, 8);
    *(void **)(function + 0x20) = owner;
    memcpy(owner + 0x18, &owner_name, 8);
    *(void **)(object + 0x10) = cls;
    memcpy(cls + 0x18, &cls_name, 8);
    *(void **)(frame + 0x10) = function;
    *(void **)(frame + 0x18) = object;
    const PqExec wrapper = runtime_physx_queries_wrap(3, original_native);
    CHECK(wrapper != NULL && runtime_physx_queries_wrap(0, original_native) == NULL);
    int result = 0;
    for (int i = 0; i < 4; ++i) wrapper(NULL, frame, &result);
    CHECK(original_ran == 4 && result == 7);

    /* Cost of one counted call through the stub (the test's own call chain: depth 2). */
    enum { BENCH = 2000000 };
    LARGE_INTEGER f0, t0, t1;
    QueryPerformanceFrequency(&f0);
    for (int i = 0; i < 100000; ++i) call_outer(i);
    QueryPerformanceCounter(&t0);
    uint64_t sum = 0;
    for (int i = 0; i < BENCH; ++i) sum += call_outer(i);
    QueryPerformanceCounter(&t1);
    const double hooked_ns = (double)(t1.QuadPart - t0.QuadPart) * 1e9 / (double)f0.QuadPart / BENCH;
    printf("counted call through the stub: %.1f ns (outer -> mid -> target, sum %" PRIu64 ")\n", hooked_ns, sum);

    runtime_physx_queries_write();
    runtime_physx_queries_write(); /* once */
    CHECK(call_outer(5) == 6);     /* after the write: runs, not counted */
    uint64_t calls = 0;
    CHECK(count_rows(csv, "count,", &calls) >= 6);
    CHECK(calls == 3 + 5 + 2 + 3 + 4 + 100000 + BENCH);
    CHECK(has_line(csv, "meta,frames,2\n"));
    CHECK(has_line(csv, "meta,build,test\n"));
    CHECK(has_line(csv, ",main,0\n"));
    CHECK(has_line(csv, ",TaskGraphThreadNP 0,0\n"));
    CHECK(has_line(csv, "flip,0,"));
    CHECK(has_line(csv, "flip,1,"));
    CHECK(has_line(csv, ",100\n") && has_line(csv, ",101\n"));
    /* Frame rows: thread 0 is main (first), thread 1 the task thread. */
    CHECK(has_line(csv, "frame,0,0,3,0,0,0,0\n"));
    CHECK(has_line(csv, "frame,1,0,5,0,0,0,0\n"));
    CHECK(has_line(csv, "frame,1,1,2,0,0,0,0\n"));
    char row[128];
    snprintf(row, sizeof(row), ",0,0x%x 0x%x\n", MID + 9, OUTER + 9); /* the chain: return into mid, into outer */
    CHECK(has_line(csv, row));
    snprintf(row, sizeof(row), ",1,scene_query,2,0,0x%x 0x%x\n", MID + 9, OUTER + 9); /* key row, thread 1 */
    CHECK(has_line(csv, row));
    CHECK(has_line(csv, ",scene_query,1,0,0xffffffff\n"));
    CHECK(has_line(csv, ",scene_query,1,0,0x10 0x111 0x222 0x333\n"));
    CHECK(has_line(csv, ",scene_query,1,0,0x10\n"));
    CHECK(has_line(csv, ",MoveToLocation,4,"));
    CHECK(has_line(csv, ",N22::N11 self=N33\n"));
    if (failures) {
        printf("physx-queries-test: %d FAILED (csv %s)\n", failures, csv);
        return 1;
    }
    int keep = 0;
    for (int i = 1; i < argc; ++i) keep |= !strcmp(argv[i], "--keep");
    if (!keep) DeleteFileA(csv);
    printf("physx-queries-test: all passed\n");
    return 0;
}
