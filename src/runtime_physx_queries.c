/* SPDX-License-Identifier: GPL-2.0-or-later */
/* GOW3_PHYSX_QUERY_STATS=1 (dev build only; card research/patches/tooling/physx-queries.md): the game's PhysX
 * scene queries (one per PhysX read lock taken, src/physx_query_hook.h) and its Blueprint AI path queries
 * (FindPathToLocation / ToActorSynchronously, MoveToLocation / ToActor), counted per game frame, per thread and
 * per caller:
 * - scene queries: the return address plus the guest frame-pointer chain (GOW3_PHYSX_QUERY_DEPTH frames, default
 *   10, 1-12), as eboot image offsets. Frames are read only inside the thread's own stack and kept only while the
 *   return address lies in the game image; a function without a frame pointer can make one frame skip or name a
 *   stale caller (research/tools/physx_queries.py checks each against the image: "follows a call").
 * - path queries: the calling Blueprint function (FFrame Node), its owner class and the class of the object
 *   running it (FFrame Object), as FNames read at the first call (texts read at exit), and the native's time.
 * Hot path: thread-local tables (open addressing, no lock), counters bumped by their own thread only; a frame
 * change (the guest's flip submit, runtime_physx_queries_flip) costs one clock read per thread. No log line while
 * the game runs. At exit: user/logs/physx-queries/physx-queries-<date-time>.csv and a summary in the run log. */
#define _GNU_SOURCE
#include "runtime.h"
#if GOW3_DEV_TOOLS
#include <errno.h>
#include <inttypes.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#else
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif
#include "runtime_physx_queries.h"

const char *runtime_thread_current_name(void);
/* gpu/shim/gow3_levels.cpp: an FName's text from the game's name table (0 when unknown). */
int gow3_fname_text(uint64_t fname, char *out, size_t size);

enum { SLOTS = 8192, PROBES = 32, CHUNK_ROWS = 16384 };
static const char *const kind_names[PQ_KINDS] = {
    "scene_query", "FindPathToLocationSynchronously", "FindPathToActorSynchronously", "MoveToLocation", "MoveToActor"
};

typedef struct {
    uint32_t key[PQ_MAX_DEPTH]; /* guest offsets (scene queries) or three FNames (path queries) */
    uint8_t kind, depth, used, pad;
    uint32_t bucket;            /* the second bucket_calls / bucket_ns belong to */
    uint32_t bucket_calls;
    uint64_t bucket_ns;
    uint64_t total_calls, total_ns;
} Entry;
typedef struct Chunk {
    struct Chunk *next;
    uint32_t used; /* rows written; release store after the row */
    uint32_t pad;
    unsigned char rows[];
} Chunk;
typedef struct { Chunk *head, *tail; size_t row_size; } Log;
typedef struct { uint32_t second, entry, calls, pad; uint64_t ns; } ChainRow;
typedef struct { uint32_t frame, calls[PQ_KINDS]; } FrameRow;
typedef struct { uint32_t frame, pad; int64_t flip_arg; uint64_t ns; } FlipRow;
typedef struct Thread {
    struct Thread *next;
    unsigned index;
    unsigned long tid;
    char name[32];
    uintptr_t stack_lo, stack_hi; /* 0: unknown, no frame walk */
    uint32_t frame, second;
    uint32_t frame_calls[PQ_KINDS];
    uint64_t lost;
    Log chains, frames;
    Entry entries[SLOTS];
} Thread;

static int active;       /* set once at start, before the game runs */
static int stopped;      /* the file is being written: hits return */
static uint32_t frame_now;
static uint64_t start_ns, start_wall;
static uintptr_t image_lo;
static uint64_t image_bytes;
static unsigned depth_limit = 10;
static const char *build_name = "?";
static char csv_path[4096];
static pthread_mutex_t threads_lock = PTHREAD_MUTEX_INITIALIZER;
static Thread *threads;
static unsigned thread_count;
static pthread_mutex_t flips_lock = PTHREAD_MUTEX_INITIALIZER;
static Log flips = {NULL, NULL, sizeof(FlipRow)};
static uint64_t flip_count;
static __thread Thread *current;
static __thread int creating; /* allocation of this thread's table in progress (a query inside malloc) */
static PqExec originals[PQ_KINDS];

static uint64_t now_ns(void) {
#ifdef _WIN32
    static LARGE_INTEGER frequency;
    LARGE_INTEGER counter;
    if (!frequency.QuadPart) QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&counter);
    return (uint64_t)((__int128)counter.QuadPart * 1000000000 / frequency.QuadPart);
#else
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000u + (uint64_t)t.tv_nsec;
#endif
}

/* The owner appends; the writer reads `used` with acquire. Chunks are never freed. */
static void *log_slot(Log *log) {
    if (!log->tail || log->tail->used == CHUNK_ROWS) {
        Chunk *c = calloc(1, sizeof(Chunk) + log->row_size * CHUNK_ROWS);
        if (!c) return NULL;
        if (log->tail) __atomic_store_n(&log->tail->next, c, __ATOMIC_RELEASE);
        else __atomic_store_n(&log->head, c, __ATOMIC_RELEASE);
        log->tail = c;
    }
    return log->tail->rows + log->row_size * log->tail->used;
}
static void log_commit(Log *log) { __atomic_store_n(&log->tail->used, log->tail->used + 1, __ATOMIC_RELEASE); }

static Thread *thread_create(void) {
    if (creating) return NULL;
    creating = 1;
    Thread *t = calloc(1, sizeof(Thread));
    creating = 0;
    if (!t) return NULL;
    t->chains.row_size = sizeof(ChainRow);
    t->frames.row_size = sizeof(FrameRow);
    const char *name = runtime_thread_current_name();
    snprintf(t->name, sizeof(t->name), "%s", name && name[0] ? name : "host");
    for (char *c = t->name; *c; ++c)
        if (*c == ',' || *c == '\n' || *c == '\r') *c = ' ';
#ifdef _WIN32
    t->tid = GetCurrentThreadId();
    ULONG_PTR lo = 0, hi = 0;
    GetCurrentThreadStackLimits(&lo, &hi);
    t->stack_lo = lo;
    t->stack_hi = hi;
#else
    t->tid = (unsigned long)syscall(SYS_gettid);
    pthread_attr_t attr;
    void *stack;
    size_t size;
    if (!pthread_getattr_np(pthread_self(), &attr)) {
        if (!pthread_attr_getstack(&attr, &stack, &size)) {
            t->stack_lo = (uintptr_t)stack;
            t->stack_hi = (uintptr_t)stack + size;
        }
        pthread_attr_destroy(&attr);
    }
#endif
    t->frame = __atomic_load_n(&frame_now, __ATOMIC_RELAXED);
    t->second = (uint32_t)((now_ns() - start_ns) / 1000000000u);
    pthread_mutex_lock(&threads_lock);
    t->index = thread_count++;
    t->next = threads;
    __atomic_store_n(&threads, t, __ATOMIC_RELEASE);
    pthread_mutex_unlock(&threads_lock);
    current = t;
    return t;
}

/* A new frame on this thread: the last one's totals become a row, the second is read again. */
static __attribute__((noinline)) void frame_turn(Thread *t, uint32_t frame) {
    int any = 0;
    for (unsigned k = 0; k < PQ_KINDS; ++k) any |= t->frame_calls[k] != 0;
    if (any) {
        FrameRow *row = log_slot(&t->frames);
        if (row) {
            row->frame = t->frame;
            memcpy(row->calls, t->frame_calls, sizeof(row->calls));
            log_commit(&t->frames);
        }
        memset(t->frame_calls, 0, sizeof(t->frame_calls));
    }
    t->frame = frame;
    t->second = (uint32_t)((now_ns() - start_ns) / 1000000000u);
}

static inline Thread *thread_for_hit(void) {
    if (__atomic_load_n(&stopped, __ATOMIC_RELAXED)) return NULL;
    Thread *t = current;
    if (__builtin_expect(!t, 0) && !(t = thread_create())) return NULL;
    const uint32_t frame = __atomic_load_n(&frame_now, __ATOMIC_RELAXED);
    if (__builtin_expect(frame != t->frame, 0)) frame_turn(t, frame);
    return t;
}

static inline uint32_t key_hash(unsigned kind, const uint32_t *key, unsigned depth) {
    uint32_t h = 0x811c9dc5u ^ kind;
    for (unsigned i = 0; i < depth; ++i) h = (h ^ key[i]) * 0x01000193u;
    return h ^ (h >> 15);
}

static void count(Thread *t, unsigned kind, const uint32_t *key, unsigned depth, uint64_t ns) {
    ++t->frame_calls[kind];
    const uint32_t h = key_hash(kind, key, depth);
    for (unsigned p = 0; p < PROBES; ++p) {
        Entry *e = &t->entries[(h + p) & (SLOTS - 1)];
        if (!e->used) {
            memcpy(e->key, key, depth * sizeof(uint32_t));
            e->kind = (uint8_t)kind;
            e->depth = (uint8_t)depth;
            e->bucket = t->second;
            __atomic_store_n(&e->used, 1, __ATOMIC_RELEASE);
        } else if (e->kind != kind || e->depth != depth || memcmp(e->key, key, depth * sizeof(uint32_t))) {
            continue;
        }
        if (e->bucket != t->second) {
            if (e->bucket_calls) {
                ChainRow *row = log_slot(&t->chains);
                if (row) {
                    *row = (ChainRow){e->bucket, (uint32_t)(e - t->entries), e->bucket_calls, 0, e->bucket_ns};
                    log_commit(&t->chains);
                }
            }
            e->bucket = t->second;
            __atomic_store_n(&e->bucket_calls, 0, __ATOMIC_RELAXED);
            __atomic_store_n(&e->bucket_ns, 0, __ATOMIC_RELAXED);
        }
        __atomic_store_n(&e->bucket_calls, e->bucket_calls + 1, __ATOMIC_RELAXED);
        __atomic_store_n(&e->total_calls, e->total_calls + 1, __ATOMIC_RELAXED);
        if (ns) {
            __atomic_store_n(&e->bucket_ns, e->bucket_ns + ns, __ATOMIC_RELAXED);
            __atomic_store_n(&e->total_ns, e->total_ns + ns, __ATOMIC_RELAXED);
        }
        return;
    }
    ++t->lost;
}

ABI void runtime_physx_query_hit(uintptr_t return_address, uintptr_t rbp, uintptr_t caller_rsp, uint32_t kind) {
    Thread *t = thread_for_hit();
    if (!t || kind >= PQ_KINDS) return;
    uint32_t key[PQ_MAX_DEPTH];
    unsigned depth = 1;
    key[0] = return_address - image_lo < image_bytes ? (uint32_t)(return_address - image_lo) : UINT32_MAX;
    /* [rbp] = the next frame, [rbp+8] = the return address into the caller's caller. */
    if (t->stack_hi && caller_rsp >= t->stack_lo && caller_rsp < t->stack_hi) {
        uintptr_t fp = rbp;
        while (depth < depth_limit && fp >= caller_rsp && fp <= t->stack_hi - 16 && !(fp & 7)) {
            const uintptr_t next = ((const uintptr_t *)fp)[0], ret = ((const uintptr_t *)fp)[1];
            if (ret - image_lo >= image_bytes) break;
            key[depth++] = (uint32_t)(ret - image_lo);
            if (next <= fp) break;
            fp = next;
        }
    }
    count(t, kind, key, depth, 0);
}

/* FFrame: Node (the running script function) at +0x10, Object at +0x18. UObjectBase: ClassPrivate +0x10,
 * NamePrivate +0x18, OuterPrivate +0x20. */
static uint64_t object_name(const unsigned char *object) {
    uint64_t name = 0;
    if (object) memcpy(&name, object + 0x18, 8);
    return name;
}
static void path_query(unsigned kind, void *context, void *stack, void *result) {
    const uint64_t t0 = now_ns();
    originals[kind](context, stack, result);
    const uint64_t ns = now_ns() - t0;
    Thread *t = thread_for_hit();
    if (!t) return;
    const unsigned char *node = stack ? *(const unsigned char *const *)((const unsigned char *)stack + 0x10) : NULL;
    const unsigned char *object = stack ? *(const unsigned char *const *)((const unsigned char *)stack + 0x18) : NULL;
    const unsigned char *owner = node ? *(const unsigned char *const *)(node + 0x20) : NULL;
    const unsigned char *cls = object ? *(const unsigned char *const *)(object + 0x10) : NULL;
    const uint64_t names[3] = {object_name(node), object_name(owner), object_name(cls)};
    uint32_t key[6];
    memcpy(key, names, sizeof(names));
    count(t, kind, key, 6, ns | 1);
}
#define PQ_WRAPPER(n) \
    static ABI void path_query_##n(void *context, void *stack, void *result) { path_query(n, context, stack, result); }
PQ_WRAPPER(1)
PQ_WRAPPER(2)
PQ_WRAPPER(3)
PQ_WRAPPER(4)
PqExec runtime_physx_queries_wrap(unsigned kind, PqExec original) {
    static const PqExec wrappers[PQ_KINDS] = {NULL, path_query_1, path_query_2, path_query_3, path_query_4};
    if (kind == 0 || kind >= PQ_KINDS) return NULL;
    originals[kind] = original;
    return wrappers[kind];
}

void runtime_physx_queries_flip(int64_t flip_arg) {
    if (!active || __atomic_load_n(&stopped, __ATOMIC_RELAXED)) return;
    pthread_mutex_lock(&flips_lock);
    FlipRow *row = log_slot(&flips);
    const uint32_t frame = __atomic_load_n(&frame_now, __ATOMIC_RELAXED);
    if (row) {
        *row = (FlipRow){frame, 0, flip_arg, now_ns() - start_ns};
        log_commit(&flips);
    }
    ++flip_count;
    __atomic_store_n(&frame_now, frame + 1, __ATOMIC_RELAXED);
    pthread_mutex_unlock(&flips_lock);
}

static void make_dirs(char *path) {
    for (char *c = path + 1; *c; ++c) {
        if (*c != '/' && *c != '\\') continue;
        const char saved = *c;
        *c = 0;
#ifdef _WIN32
        _mkdir(path);
#else
        mkdir(path, 0777);
#endif
        *c = saved;
    }
}

int runtime_physx_queries_start(uintptr_t image, uint64_t size, const char *user_dir, const char *build,
                                const char *file) {
    if (active) return 1;
    const char *depth = getenv("GOW3_PHYSX_QUERY_DEPTH");
    if (depth && depth[0]) {
        const long value = strtol(depth, NULL, 10);
        depth_limit = value < 1 ? 1 : value > PQ_MAX_DEPTH ? PQ_MAX_DEPTH : (unsigned)value;
    }
    image_lo = image;
    image_bytes = size;
    build_name = build ? build : "?";
    start_ns = now_ns();
    start_wall = (uint64_t)time(NULL);
    if (file) {
        snprintf(csv_path, sizeof(csv_path), "%s", file);
    } else {
        char stamp[32];
        const time_t now = time(NULL);
        struct tm local;
#ifdef _WIN32
        localtime_s(&local, &now);
#else
        localtime_r(&now, &local);
#endif
        strftime(stamp, sizeof(stamp), "%Y%m%d-%H%M%S", &local);
        for (int n = 1; n < 100; ++n) {
            if (n == 1)
                snprintf(csv_path, sizeof(csv_path), "%s/logs/physx-queries/physx-queries-%s.csv",
                         user_dir ? user_dir : "user", stamp);
            else
                snprintf(csv_path, sizeof(csv_path), "%s/logs/physx-queries/physx-queries-%s-%d.csv",
                         user_dir ? user_dir : "user", stamp, n);
            FILE *f = fopen(csv_path, "r");
            if (!f) break;
            fclose(f);
        }
    }
    make_dirs(csv_path);
    __atomic_store_n(&active, 1, __ATOMIC_RELEASE);
    atexit(runtime_physx_queries_write);
    return 1;
}
unsigned runtime_physx_queries_depth(void) { return depth_limit; }
const char *runtime_physx_queries_path(void) { return csv_path; }

static void key_text(const Entry *e, char *out, size_t size) {
    size_t n = 0;
    out[0] = 0;
    if (e->kind == 0) {
        for (unsigned i = 0; i < e->depth && n + 16 < size; ++i)
            n += (size_t)snprintf(out + n, size - n, i ? " 0x%x" : "0x%x", e->key[i]);
        return;
    }
    char text[3][256];
    for (unsigned i = 0; i < 3; ++i) {
        uint64_t name;
        memcpy(&name, e->key + 2 * i, 8);
        if (!name || !gow3_fname_text(name, text[i], sizeof(text[i])))
            snprintf(text[i], sizeof(text[i]), "fname:%" PRIu64, name);
        for (char *c = text[i]; *c; ++c)
            if (*c == ',' || *c == '\n' || *c == '\r') *c = ' ';
    }
    snprintf(out, size, "%s::%s self=%s", text[1], text[0], text[2]);
}

/* Merged per (kind, key) over threads for the summary. */
typedef struct { const Entry *e; uint64_t calls, ns; unsigned threads; const Thread *top; uint64_t top_calls; } Merged;
static int merged_order(const void *a, const void *b) {
    const Merged *x = a, *y = b;
    return x->calls < y->calls ? 1 : x->calls > y->calls ? -1 : 0;
}

void runtime_physx_queries_write(void) {
    if (!__atomic_load_n(&active, __ATOMIC_ACQUIRE) || __atomic_exchange_n(&stopped, 1, __ATOMIC_ACQ_REL)) return;
    /* A hit in progress finishes within microseconds; counters read after this are final. */
#ifdef _WIN32
    Sleep(5);
#else
    usleep(5000);
#endif
    FILE *f = fopen(csv_path, "w");
    if (!f) {
        printf("PhysX query stats: cannot write %s (%s)\n", csv_path, strerror(errno));
        fflush(stdout);
        return;
    }
    setvbuf(f, NULL, _IOFBF, 1 << 20);
    const uint64_t elapsed = now_ns() - start_ns;
    fprintf(f, "# MediEvil PhysX scene / AI path query counts (GOW3_PHYSX_QUERY_STATS; card tooling/physx-queries; "
               "research/tools/physx_queries.py)\n");
    fprintf(f, "# meta,<key>,<value> | thread,<index>,<tid>,<name>,<lost> | flip,<frame>,<ns>,<flip arg> | "
               "frame,<frame>,<thread>,<calls per kind...> | key,<id>,<thread>,<kind>,<calls>,<ns>,<caller> | "
               "count,<second>,<key id>,<calls>,<ns>\n");
    fprintf(f, "meta,version,1\nmeta,build,%s\nmeta,depth,%u\nmeta,start_unix,%" PRIu64 "\nmeta,elapsed_ns,%" PRIu64
               "\nmeta,frames,%" PRIu64 "\nmeta,kinds", build_name, depth_limit, start_wall, elapsed, flip_count);
    for (unsigned k = 0; k < PQ_KINDS; ++k) fprintf(f, ",%s", kind_names[k]);
    fputc('\n', f);
    Thread *list = __atomic_load_n(&threads, __ATOMIC_ACQUIRE);
    uint64_t rows = 0, lost = 0, totals[PQ_KINDS] = {0}, main_totals[PQ_KINDS] = {0};
    size_t entries = 0;
    for (Thread *t = list; t; t = t->next) {
        fprintf(f, "thread,%u,%lu,%s,%" PRIu64 "\n", t->index, t->tid, t->name, t->lost);
        lost += t->lost;
    }
    for (Chunk *c = __atomic_load_n(&flips.head, __ATOMIC_ACQUIRE); c; c = __atomic_load_n(&c->next, __ATOMIC_ACQUIRE)) {
        const uint32_t used = __atomic_load_n(&c->used, __ATOMIC_ACQUIRE);
        for (uint32_t i = 0; i < used; ++i) {
            const FlipRow *r = (const FlipRow *)c->rows + i;
            fprintf(f, "flip,%u,%" PRIu64 ",%" PRId64 "\n", r->frame, r->ns, r->flip_arg);
        }
    }
    for (Thread *t = list; t; t = t->next) {
        for (Chunk *c = __atomic_load_n(&t->frames.head, __ATOMIC_ACQUIRE); c;
             c = __atomic_load_n(&c->next, __ATOMIC_ACQUIRE)) {
            const uint32_t used = __atomic_load_n(&c->used, __ATOMIC_ACQUIRE);
            for (uint32_t i = 0; i < used; ++i) {
                const FrameRow *r = (const FrameRow *)c->rows + i;
                fprintf(f, "frame,%u,%u", r->frame, t->index);
                for (unsigned k = 0; k < PQ_KINDS; ++k) fprintf(f, ",%u", r->calls[k]);
                fputc('\n', f);
            }
        }
        int any = 0;
        for (unsigned k = 0; k < PQ_KINDS; ++k) any |= t->frame_calls[k] != 0;
        if (any) {
            fprintf(f, "frame,%u,%u", t->frame, t->index);
            for (unsigned k = 0; k < PQ_KINDS; ++k) fprintf(f, ",%u", t->frame_calls[k]);
            fputc('\n', f);
        }
    }
    /* Each caller once (key rows; id = thread index * SLOTS + slot), then its calls per second (count rows). */
    char key[1024];
    for (Thread *t = list; t; t = t->next)
        for (unsigned s = 0; s < SLOTS; ++s) {
            const Entry *e = &t->entries[s];
            if (!__atomic_load_n(&e->used, __ATOMIC_ACQUIRE)) continue;
            ++entries;
            totals[e->kind] += e->total_calls;
            if (!strcmp(t->name, "main")) main_totals[e->kind] += e->total_calls;
            key_text(e, key, sizeof(key));
            fprintf(f, "key,%" PRIu64 ",%u,%s,%" PRIu64 ",%" PRIu64 ",%s\n", (uint64_t)t->index * SLOTS + s, t->index,
                    kind_names[e->kind], e->total_calls, e->total_ns, key);
        }
    for (Thread *t = list; t; t = t->next) {
        for (Chunk *c = __atomic_load_n(&t->chains.head, __ATOMIC_ACQUIRE); c;
             c = __atomic_load_n(&c->next, __ATOMIC_ACQUIRE)) {
            const uint32_t used = __atomic_load_n(&c->used, __ATOMIC_ACQUIRE);
            for (uint32_t i = 0; i < used; ++i) {
                const ChainRow *r = (const ChainRow *)c->rows + i;
                fprintf(f, "count,%u,%" PRIu64 ",%u,%" PRIu64 "\n", r->second, (uint64_t)t->index * SLOTS + r->entry,
                        r->calls, r->ns);
                ++rows;
            }
        }
        for (unsigned s = 0; s < SLOTS; ++s) {
            const Entry *e = &t->entries[s];
            if (!__atomic_load_n(&e->used, __ATOMIC_ACQUIRE) || !e->bucket_calls) continue;
            fprintf(f, "count,%u,%" PRIu64 ",%u,%" PRIu64 "\n", e->bucket, (uint64_t)t->index * SLOTS + s,
                    e->bucket_calls, e->bucket_ns);
            ++rows;
        }
    }
    const int failed = ferror(f);
    fclose(f);
    /* The run-log summary: totals per frame, then the top 20 chains over all threads. */
    const double frames = flip_count ? (double)flip_count : 1.0;
    printf("PhysX query stats: %s%s (%.0f s, %" PRIu64 " frames, %u threads, %zu callers, %" PRIu64 " count rows, %" PRIu64
           " calls lost to full tables)\n", failed ? "write FAILED: " : "", csv_path, (double)elapsed / 1e9,
           flip_count, thread_count, entries, rows, lost);
    printf("PhysX query stats: per frame:");
    for (unsigned k = 0; k < PQ_KINDS; ++k)
        printf(" %s %.2f (main %.2f)%s", kind_names[k], (double)totals[k] / frames, (double)main_totals[k] / frames,
               k + 1 < PQ_KINDS ? "," : "\n");
    /* Open addressing over twice the entries (every key fits), then compacted for the sort. */
    size_t cap = 16;
    while (cap < 2 * entries) cap <<= 1;
    Merged *merged = entries ? calloc(cap, sizeof(Merged)) : NULL;
    size_t m = 0;
    for (Thread *t = list; merged && t; t = t->next)
        for (unsigned s = 0; s < SLOTS; ++s) {
            const Entry *e = &t->entries[s];
            if (!__atomic_load_n(&e->used, __ATOMIC_ACQUIRE) || !e->total_calls) continue;
            size_t j = key_hash(e->kind, e->key, e->depth) & (cap - 1);
            while (merged[j].e && !(merged[j].e->kind == e->kind && merged[j].e->depth == e->depth &&
                                    !memcmp(merged[j].e->key, e->key, e->depth * sizeof(uint32_t))))
                j = (j + 1) & (cap - 1);
            if (!merged[j].e) merged[j] = (Merged){e, 0, 0, 0, t, 0};
            merged[j].calls += e->total_calls;
            merged[j].ns += e->total_ns;
            merged[j].threads++;
            if (e->total_calls > merged[j].top_calls) { merged[j].top = t; merged[j].top_calls = e->total_calls; }
        }
    for (size_t j = 0; merged && j < cap; ++j)
        if (merged[j].e) merged[m++] = merged[j];
    if (merged) {
        qsort(merged, m, sizeof(Merged), merged_order);
        printf("PhysX query stats: top %zu caller chains (calls per frame, kind, busiest thread, chain: return "
               "address first, eboot image offsets):\n", m < 20 ? m : (size_t)20);
        for (size_t i = 0; i < m && i < 20; ++i) {
            key_text(merged[i].e, key, sizeof(key));
            printf("  %8.2f %s, %s%s", (double)merged[i].calls / frames, kind_names[merged[i].e->kind],
                   merged[i].top->name, merged[i].threads > 1 ? " +" : "");
            if (merged[i].ns) printf(", %.1f us a call", (double)merged[i].ns / (double)merged[i].calls / 1000.0);
            printf(": %s\n", key);
        }
        free(merged);
    }
    fflush(stdout);
}
#else
typedef int runtime_physx_queries_release_build; /* GOW3_PHYSX_QUERY_STATS is a dev-build tool */
#endif
