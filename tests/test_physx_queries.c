/* SPDX-License-Identifier: GPL-2.0-or-later */
/* GOW3_PHYSX_QUERY_STATS (card tooling/physx-queries): the site tables, the lock / unlock stubs on hand-made guest
 * code with frame pointers, the query time from the outermost lock to its unlock (nesting), the frame walk's bounds,
 * the native wrappers' FName key and time (path and event natives), per-frame / per-thread / per-caller-per-frame
 * rows, the CPU rows (a thread started after the stats, named like a guest thread), the CSV v2; the cost of one
 * counted lock + unlock pair. ninja -C out/gpu physx-queries-test;
 * physx-queries-test [--images <dir with image_0100.bin and image_0102.bin>] (checks the real eboot images)
 * [--keep] (leaves the CSV in %TEMP%: research/tools/physx_queries.py reads it). */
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
    int32_t rel = (int32_t)((int64_t)s->lock_reader_atomic - ((int64_t)s->lock_reader + 0x20));
    memcpy(image + s->lock_reader + 0x1c, &rel, 4);
    memcpy(image + s->lock_reader_atomic, medievil_physx_atomic_bytes, sizeof(medievil_physx_atomic_bytes));
    memcpy(image + s->unlock_reader, medievil_physx_unlock_reader_bytes, sizeof(medievil_physx_unlock_reader_bytes));
    rel = (int32_t)((int64_t)s->unlock_reader_atomic - ((int64_t)s->unlock_reader + 12));
    memcpy(image + s->unlock_reader + 8, &rel, 4);
    memcpy(image + s->unlock_reader_atomic, medievil_physx_atomic_decrement_bytes,
           sizeof(medievil_physx_atomic_decrement_bytes));
    uint64_t text = 0x3ee0000;
    for (unsigned i = 0; i < MEDIEVIL_PHYSX_NATIVES; ++i) {
        const uint64_t exec = s->exec[i];
        strcpy((char *)image + text, medievil_physx_natives[i].name);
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
    image[s->unlock_reader + 4] ^= 1;                                /* add rdi, 8 changed */
    CHECK(medievil_physx_query_find(image, size, 0) == NULL);
    image[s->unlock_reader + 4] ^= 1;
    image[s->unlock_reader_atomic + 10] ^= 1;                        /* dec eax changed */
    CHECK(medievil_physx_query_find(image, size, 0) == NULL);
    image[s->unlock_reader_atomic + 10] ^= 1;
    CHECK(medievil_physx_query_find(image, size, 0) == s);
    /* PostEventAtLocationWithMotion already wrapped by the port (pc-settings-entry): a pointer outside the image
     * is accepted (the stats wrap that wrapper); another in-image value is not. */
    CHECK(!strcmp(medievil_physx_natives[22].name, "PostEventAtLocationWithMotion"));
    const uint64_t saved = s->exec[22], host = size + 0x123456, other = s->exec[22] + 16;
    memcpy(image + s->slot[22], &host, 8);
    CHECK(medievil_physx_query_find(image, size, 0) == s);
    memcpy(image + s->slot[22], &other, 8);
    CHECK(medievil_physx_query_find(image, size, 0) == NULL);
    memcpy(image + s->slot[22], &saved, 8);
    CHECK(medievil_physx_query_find(image, size, 0) == s);
    memcpy(image + s->slot[30] - 8, &(uint64_t){text}, 8);          /* SpawnEmitterAtLocation's name elsewhere */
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
        printf("image_%s.bin: %s (lockReader, unlockReader and %d native slots)\n", tags[b], s ? s->build : "no match",
               MEDIEVIL_PHYSX_NATIVES);
        free(image);
    }
}

/* Guest-like code (System V, frame pointers): outer -> mid -> lock (returns rdi + 1); unlock = PhysX's unlockReader
 * (`mov rdi, [rdi]; add rdi, 8; jmp decrement`). Unhooked copies of both for the cost comparison. */
typedef __attribute__((sysv_abi)) uint64_t (*GuestFn)(uint64_t);
typedef __attribute__((sysv_abi)) int (*UnlockFn)(void *);
enum {
    OUTER = 0x000, MID = 0x040, LOCK = 0x080, UNLOCK = 0x0c0, DECREMENT = 0x100, OTHER = 0x140,
    PLAIN_OUTER = 0x180, PLAIN_MID = 0x1c0, PLAIN_LOCK = 0x200, PLAIN_UNLOCK = 0x240,
    STUB = 0x400, UNLOCK_STUB = 0x480, CODE_SIZE = 0x1000
};
static unsigned char *code;
static void emit_caller(unsigned at, unsigned callee) {
    static const unsigned char head[] = {0x55, 0x48, 0x89, 0xe5, 0xe8}; /* push rbp; mov rbp, rsp; call */
    memcpy(code + at, head, sizeof(head));
    const int32_t rel = (int32_t)callee - (int32_t)(at + 9);
    memcpy(code + at + 5, &rel, 4);
    code[at + 9] = 0x5d; /* pop rbp */
    code[at + 10] = 0xc3;
}
static void emit_lock(unsigned at) {
    static const unsigned char lock[] = {
        0x55, 0x48, 0x89, 0xe5, 0x53, /* push rbp; mov rbp, rsp; push rbx */
        0x48, 0x8d, 0x47, 0x01,       /* lea rax, [rdi+1] */
        0x5b, 0x5d, 0xc3              /* pop rbx; pop rbp; ret */
    };
    memcpy(code + at, lock, sizeof(lock));
}
static void emit_unlock(unsigned at) {
    memcpy(code + at, medievil_physx_unlock_reader_bytes, sizeof(medievil_physx_unlock_reader_bytes));
    const int32_t rel = (int32_t)DECREMENT - (int32_t)(at + 12);
    memcpy(code + at + 8, &rel, 4);
}
static int hook(unsigned at, unsigned stub, uintptr_t helper, size_t prologue) {
    const size_t n = medievil_physx_build_entry_stub(code + stub, helper, 0, code + at, prologue,
                                                     (uintptr_t)(code + at + prologue));
    if (!n || n > MEDIEVIL_PHYSX_STUB_MAX) return 0;
    const int32_t rel = (int32_t)(stub - (at + 5));
    code[at] = 0xe9;
    memcpy(code + at + 1, &rel, 4);
    memset(code + at + 5, 0x90, prologue - 5);
    return 1;
}
static int build_code(void) {
    code = VirtualAlloc(NULL, CODE_SIZE, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!code) return 0;
    emit_caller(OUTER, MID);
    emit_caller(MID, LOCK);
    emit_caller(OTHER, LOCK); /* a second chain (nested lock) */
    emit_lock(LOCK);
    emit_unlock(UNLOCK);
    memcpy(code + DECREMENT, medievil_physx_atomic_decrement_bytes, sizeof(medievil_physx_atomic_decrement_bytes));
    emit_caller(PLAIN_OUTER, PLAIN_MID);
    emit_caller(PLAIN_MID, PLAIN_LOCK);
    emit_lock(PLAIN_LOCK);
    emit_unlock(PLAIN_UNLOCK);
    if (!hook(LOCK, STUB, (uintptr_t)runtime_physx_query_hit, MEDIEVIL_PHYSX_LOCK_READER_PROLOGUE) ||
        !hook(UNLOCK, UNLOCK_STUB, (uintptr_t)runtime_physx_query_unlock, MEDIEVIL_PHYSX_UNLOCK_READER_PROLOGUE))
        return 0;
    FlushInstructionCache(GetCurrentProcess(), code, CODE_SIZE);
    return 1;
}
static uint64_t call_outer(uint64_t value) { return ((GuestFn)(uintptr_t)(code + OUTER))(value); }
static uint64_t call_other(uint64_t value) { return ((GuestFn)(uintptr_t)(code + OTHER))(value); }
/* The reader counter as PhysX holds it: the lock object points at {mutex, counter}. */
static struct { void *mutex; int32_t counter; } rw = {NULL, 1000};
static void *rw_lock = &rw;
static int call_unlock(void) { return ((UnlockFn)(uintptr_t)(code + UNLOCK))(&rw_lock); }
static void query(uint64_t value) {
    CHECK(call_outer(value) == value + 1);
    call_unlock();
}

static void spin_ms(double ms) {
    LARGE_INTEGER f, t0, t;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t0);
    do QueryPerformanceCounter(&t);
    while ((double)(t.QuadPart - t0.QuadPart) * 1000.0 / (double)f.QuadPart < ms);
}

static void *other_thread(void *argument) {
    (void)argument;
    test_thread_name = "TaskGraphThreadNP 0";
    for (int i = 0; i < 2; ++i) query(10);
    return NULL;
}
/* A thread started after the stats: registered by the TLS callback, named like a guest thread, ~400 ms of CPU. */
static void *busy_thread(void *argument) {
    (void)argument;
    runtime_physx_queries_thread_name("BusyGuest worker");
    spin_ms(400);
    return NULL;
}

/* Native originals: each marks that it ran (index), the event one takes ~0.5 ms. */
static int original_ran[2];
static __attribute__((sysv_abi)) void path_original(void *context, void *stack, void *result) {
    (void)context; (void)stack;
    original_ran[0]++;
    *(int *)result = 7;
}
static __attribute__((sysv_abi)) void event_original(void *context, void *stack, void *result) {
    (void)context; (void)stack;
    original_ran[1]++;
    spin_ms(0.5);
    *(int *)result = 9;
}

/* Sum of the field after `field` commas on rows starting with `prefix`; the row count. */
static int sum_rows(const char *csv, const char *prefix, int field, double *sum) {
    FILE *f = fopen(csv, "r");
    if (!f) return -1;
    char line[2048];
    int n = 0;
    *sum = 0;
    while (fgets(line, sizeof(line), f)) {
        if (strncmp(line, prefix, strlen(prefix))) continue;
        ++n;
        const char *p = line;
        for (int c = 0; c < field && p; ++c) p = strchr(p + 1, ',');
        if (p) *sum += strtod(p + 1, NULL);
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
/* The ns field (6th) of the key row that ends with `tail`. */
static double key_ns(const char *csv, const char *tail) {
    FILE *f = fopen(csv, "r");
    if (!f) return -1;
    char line[2048];
    double ns = -1;
    while (fgets(line, sizeof(line), f)) {
        if (strncmp(line, "key,", 4) || !strstr(line, tail)) continue;
        const char *p = line;
        for (int c = 0; c < 5 && p; ++c) p = strchr(p + 1, ',');
        if (p) ns = strtod(p + 1, NULL);
    }
    fclose(f);
    return ns;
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
    CHECK(runtime_physx_queries_cpu_threads() >= 1); /* this thread, from the start list */
    runtime_physx_queries_thread_name("main");
    pthread_t busy;
    pthread_create(&busy, NULL, busy_thread, NULL);

    /* Frame 0: 3 queries; frame 1: 5 queries, then 2 on another thread. The unlock replays its bytes. */
    for (int i = 0; i < 3; ++i) query(41);
    CHECK(rw.counter == 1000 - 3);
    runtime_physx_queries_flip(100);
    for (int i = 0; i < 5; ++i) query(1);
    pthread_t thread;
    pthread_create(&thread, NULL, other_thread, NULL);
    pthread_join(thread, NULL);
    runtime_physx_queries_flip(101);

    /* Frame 2: the query time. Outer chain (outer -> mid -> lock) held ~3 ms with a nested lock from `other` inside:
     * the outermost pair gets the whole time, the nested lock a call and no time. Then one unlock too many. */
    CHECK(call_outer(1) == 2);
    spin_ms(1);
    CHECK(call_other(1) == 2);
    spin_ms(1);
    call_unlock();
    spin_ms(1);
    call_unlock();
    call_unlock(); /* unmatched */

    /* The frame walk stays inside the stack and the image (each hit closed by an unlock). */
    runtime_physx_query_hit(0x12345, 0x1234, (uintptr_t)&thread, 0);                 /* outside: key 0xffffffff */
    runtime_physx_query_unlock(0, 0, 0, 0);
    uintptr_t frames[6];
    frames[0] = (uintptr_t)&frames[2]; frames[1] = (uintptr_t)code + 0x111;           /* -> frame 2 */
    frames[2] = (uintptr_t)&frames[4]; frames[3] = (uintptr_t)code + 0x222;
    frames[4] = (uintptr_t)&frames[0]; frames[5] = (uintptr_t)code + 0x333;           /* loops back: stop */
    runtime_physx_query_hit((uintptr_t)code + 0x10, (uintptr_t)&frames[0], (uintptr_t)&frames[0], 0);
    runtime_physx_query_unlock(0, 0, 0, 0);
    runtime_physx_query_hit((uintptr_t)code + 0x10, (uintptr_t)&frames[0], (uintptr_t)&frames[1], 0); /* below rsp */
    runtime_physx_query_unlock(0, 0, 0, 0);

    /* Natives: FFrame Node +0x10, Object +0x18; names at +0x18, outer +0x20, class +0x10. Index 2 = MoveToLocation
     * (kind 3), index 12 = PostEventAtLocation (kind 5, sound post). */
    unsigned char function[0x40] = {0}, owner[0x40] = {0}, object[0x40] = {0}, cls[0x40] = {0}, frame[0x40] = {0};
    const uint64_t fn_name = 11, owner_name = 22, cls_name = 33;
    memcpy(function + 0x18, &fn_name, 8);
    *(void **)(function + 0x20) = owner;
    memcpy(owner + 0x18, &owner_name, 8);
    *(void **)(object + 0x10) = cls;
    memcpy(cls + 0x18, &cls_name, 8);
    *(void **)(frame + 0x10) = function;
    *(void **)(frame + 0x18) = object;
    CHECK(!strcmp(medievil_physx_natives[2].name, "MoveToLocation") && medievil_physx_natives[2].kind == 3);
    CHECK(!strcmp(medievil_physx_natives[12].name, "PostEventAtLocation") && medievil_physx_natives[12].kind == 5);
    const PqExec path = runtime_physx_queries_wrap(2, 3, "MoveToLocation", path_original);
    const PqExec event = runtime_physx_queries_wrap(12, 5, "PostEventAtLocation", event_original);
    CHECK(path != NULL && event != NULL && path != event);
    CHECK(runtime_physx_queries_wrap(0, 0, "x", path_original) == NULL && runtime_physx_queries_wrap(64, 5, "x", path_original) == NULL);
    int result = 0;
    for (int i = 0; i < 4; ++i) path(NULL, frame, &result);
    CHECK(original_ran[0] == 4 && original_ran[1] == 0 && result == 7);
    for (int i = 0; i < 3; ++i) event(NULL, frame, &result);
    CHECK(original_ran[0] == 4 && original_ran[1] == 3 && result == 9);
    /* The Wwise reverb gate's outcomes (GOW3_AK_REVERB_GATE): per-frame counts, no caller key. */
    CHECK(runtime_physx_queries_active());
    for (int i = 0; i < 2; ++i) runtime_physx_queries_count(PQ_KIND_AK_LOOKUP);
    runtime_physx_queries_count(PQ_KIND_AK_SKIP_TICK);
    for (int i = 0; i < 3; ++i) runtime_physx_queries_count(PQ_KIND_AK_SKIP_TIME);
    runtime_physx_queries_count(PQ_KINDS); /* out of range: ignored */
    runtime_physx_queries_flip(102);

    /* Cost of one counted lock + unlock pair through the stubs (the test's own call chain: depth 2) vs the same code
     * unhooked. */
    enum { BENCH = 2000000 };
    LARGE_INTEGER f0, t0, t1;
    QueryPerformanceFrequency(&f0);
    for (int i = 0; i < 100000; ++i) query((uint64_t)i);
    QueryPerformanceCounter(&t0);
    uint64_t sum = 0;
    for (int i = 0; i < BENCH; ++i) { sum += call_outer((uint64_t)i); call_unlock(); }
    QueryPerformanceCounter(&t1);
    const double hooked_ns = (double)(t1.QuadPart - t0.QuadPart) * 1e9 / (double)f0.QuadPart / BENCH;
    QueryPerformanceCounter(&t0);
    for (int i = 0; i < BENCH; ++i) {
        sum += ((GuestFn)(uintptr_t)(code + PLAIN_OUTER))((uint64_t)i);
        ((UnlockFn)(uintptr_t)(code + PLAIN_UNLOCK))(&rw_lock);
    }
    QueryPerformanceCounter(&t1);
    const double plain_ns = (double)(t1.QuadPart - t0.QuadPart) * 1e9 / (double)f0.QuadPart / BENCH;
    printf("counted lock + unlock pair through the stubs: %.1f ns (unhooked: %.1f ns; outer -> mid -> lock, sum %" PRIu64
           ")\n", hooked_ns, plain_ns, sum);

    /* The CPU sample: once the first second has passed (the busy thread's 400 ms are in second 0). */
    pthread_join(busy, NULL);
    Sleep(1100);
    runtime_physx_queries_tick();
    CHECK(runtime_physx_queries_cpu_threads() >= 2);

    runtime_physx_queries_write();
    runtime_physx_queries_write(); /* once */
    query(5);                      /* after the write: runs, not counted */
    double calls = 0;
    CHECK(sum_rows(csv, "count,", 3, &calls) >= 6);
    CHECK(calls == 3 + 5 + 2 + 2 + 3 + 4 + 3 + 100000 + BENCH);
    CHECK(has_line(csv, "meta,version,2\n"));
    CHECK(has_line(csv, "meta,frames,3\n"));
    CHECK(has_line(csv, "meta,build,test\n"));
    CHECK(has_line(csv, "meta,kinds,scene_query,FindPathToLocationSynchronously,FindPathToActorSynchronously,"
                        "MoveToLocation,MoveToActor,sound_post,particle_spawn,decal_spawn,ak_reverb_lookup,"
                        "ak_reverb_skip_tick,ak_reverb_skip_time\n"));
    CHECK(has_line(csv, ",main,0,1,0\n"));                 /* thread row: lost 0, one unmatched unlock */
    CHECK(has_line(csv, ",TaskGraphThreadNP 0,0,0,0\n"));
    CHECK(has_line(csv, "flip,0,") && has_line(csv, "flip,1,") && has_line(csv, "flip,2,"));
    CHECK(has_line(csv, ",100\n") && has_line(csv, ",101\n") && has_line(csv, ",102\n"));
    /* Frame rows: thread 0 is main (first), thread 1 the task thread; 8 kinds, then query ns, native ns. */
    CHECK(has_line(csv, "frame,0,0,3,0,0,0,0,0,0,0,"));
    CHECK(has_line(csv, "frame,1,0,5,0,0,0,0,0,0,0,"));
    CHECK(has_line(csv, "frame,1,1,2,0,0,0,0,0,0,0,"));
    CHECK(has_line(csv, "frame,2,0,5,0,0,4,0,3,0,0,2,1,3,")); /* 2 + 3 scene queries, 4 MoveToLocation, 3 posts,
                                                                 * reverb gate: 2 run, 1 tick off, 3 < 1/60 s */
    CHECK(has_line(csv, "frame,0,0,3,0,0,0,0,0,0,0,0,0,0,")); /* 11 kinds */
    char row[160];
    snprintf(row, sizeof(row), ",0,scene_query,%d,", 3 + 5 + 1 + 100000 + BENCH); /* key row, main */
    CHECK(has_line(csv, row));
    snprintf(row, sizeof(row), ",0x%x 0x%x\n", MID + 9, OUTER + 9); /* the chain: return into mid, into outer */
    CHECK(has_line(csv, row));
    CHECK(has_line(csv, ",1,scene_query,2,")); /* key row, thread 1 */
    CHECK(has_line(csv, ",0x10 0x111 0x222 0x333\n"));
    CHECK(has_line(csv, ",0xffffffff\n"));
    CHECK(has_line(csv, ",MoveToLocation,4,"));
    CHECK(has_line(csv, ",N22::N11 self=N33\n"));
    CHECK(has_line(csv, ",sound_post,3,"));
    CHECK(has_line(csv, ",N22::N11 self=N33 via=PostEventAtLocation\n"));
    /* Query time: the outermost pair held ~3 ms (outer chain: frames 0-2 and the bench calls share its key, so >= 3
     * ms); the nested lock's chain (other -> lock) has a call and no time. Event time: 3 x 0.5 ms. */
    snprintf(row, sizeof(row), ",0x%x 0x%x\n", MID + 9, OUTER + 9);
    const double outer_ns = key_ns(csv, row);
    snprintf(row, sizeof(row), ",scene_query,1,0,0x%x\n", OTHER + 9);
    CHECK(has_line(csv, row));
    const double event_ns = key_ns(csv, "via=PostEventAtLocation\n");
    printf("query time, outer chain: %.2f ms; event native: %.2f ms (3 calls)\n", outer_ns / 1e6, event_ns / 1e6);
    CHECK(outer_ns >= 2.9e6);
    CHECK(event_ns >= 1.45e6 && event_ns < 20e6);
    /* Per-frame per-caller rows (game thread): frame 0 is always written. */
    double fcalls = 0;
    CHECK(sum_rows(csv, "fkey,0,", 3, &fcalls) == 1 && fcalls == 3);
    CHECK(sum_rows(csv, "fkey,2,", 3, &fcalls) >= 4);
    /* CPU rows: the busy thread under its guest name, ~400 ms of CPU in second 0 (QueryThreadCycleTime in TSC
     * ticks, converted like the query times), the interval ~1 s. */
    double cpu_ms = 0;
    CHECK(sum_rows(csv, "cpu,0,", 4, &cpu_ms) >= 2); /* this thread and the busy one at least */
    FILE *fcsv = fopen(csv, "r");
    char line[2048];
    double guest_ms = -1, interval_ms = -1;
    int main_named = 0;
    while (fcsv && fgets(line, sizeof(line), fcsv)) {
        main_named |= !strncmp(line, "cpu,0,", 6) && strstr(line, ",main,") != NULL;
        if (strncmp(line, "cpu,0,", 6) || !strstr(line, ",BusyGuest worker,")) continue;
        const char *p = strstr(line, ",BusyGuest worker,") + strlen(",BusyGuest worker,");
        guest_ms = strtod(p, NULL);
        p = strchr(p, ',');
        if (p) interval_ms = strtod(p + 1, NULL);
    }
    if (fcsv) fclose(fcsv);
    printf("CPU row: BusyGuest worker %.1f ms in an interval of %.1f ms (expected ~400)\n", guest_ms, interval_ms);
    CHECK(guest_ms > 300 && guest_ms < 520);
    CHECK(interval_ms > 990 && interval_ms < 2000);
    CHECK(main_named); /* a thread from the start list, named after the start (runtime_thread_attach_main) */
    if (failures) {
        printf("physx-queries-test: %d FAILED (csv %s)\n", failures, csv);
        return 1;
    }
    int keep = 0;
    for (int i = 1; i < argc; ++i) keep |= !strcmp(argv[i], "--keep");
    if (!keep) DeleteFileA(csv);
    else printf("csv kept: %s\n", csv);
    printf("physx-queries-test: all passed\n");
    return 0;
}
