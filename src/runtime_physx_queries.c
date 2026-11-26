/* SPDX-License-Identifier: GPL-2.0-or-later */
/* GOW3_PHYSX_QUERY_STATS=1 (dev build only; card research/patches/tooling/physx-queries.md): where the game thread's
 * and the process's CPU time goes, per game frame, per thread and per caller:
 * - scene queries: one per PhysX read lock taken (src/physx_query_hook.h), keyed by the return address plus the
 *   guest frame-pointer chain (GOW3_PHYSX_QUERY_DEPTH frames, default 10, 1-12), as eboot image offsets. Frames are
 *   read only inside the thread's own stack and kept only while the return address lies in the game image; a
 *   function without a frame pointer can make one frame skip or name a stale caller (research/tools/
 *   physx_queries.py checks each against the image: "follows a call"). Timed from the thread's outermost lockReader
 *   to its matching unlockReader (a depth counter per thread; nested read locks count as calls, not time).
 * - Blueprint natives (AI path queries, Wwise / UE sound posts, emitter and decal spawns): the calling Blueprint
 *   function (FFrame Node), its owner class and the class of the object running it (FFrame Object), as FNames
 *   read at the call (texts read at exit), the native, and the native's time.
 * - every thread's CPU time once a second (runtime_physx_queries_tick, from the window thread's event loop): guest
 *   threads under their guest names, host threads under their thread descriptions.
 * Hot path: thread-local tables (open addressing, no lock), counters bumped by their own thread only, rdtsc for
 * times (converted at exit against the monotonic clock); a frame change (the guest's flip submit,
 * runtime_physx_queries_flip) costs one row per thread. No log line while the game runs. At exit:
 * user/logs/physx-queries/physx-queries-<date-time>.csv and a summary in the run log. */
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
#include <tlhelp32.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif
#include "runtime_physx_queries.h"

const char *runtime_thread_current_name(void);
/* gpu/shim/gow3_levels.cpp: an FName's text from the game's name table (0 when unknown). */
int gow3_fname_text(uint64_t fname, char *out, size_t size);

enum {
    SLOTS = 8192, PROBES = 32, CHUNK_ROWS = 16384, TOUCH_MAX = 1024, CPU_MAX = 2048, NATIVE_KEY = 7,
    DETAIL_EVERY = 10, DETAIL_BLOCK = 2000, DETAIL_TOP_PERCENT = 3
};
static const char *const kind_names[PQ_KINDS] = {
    "scene_query", "FindPathToLocationSynchronously", "FindPathToActorSynchronously", "MoveToLocation", "MoveToActor",
    "sound_post", "particle_spawn", "decal_spawn", "ak_reverb_lookup", "ak_reverb_skip_tick", "ak_reverb_skip_time"
};

typedef struct {
    uint32_t key[PQ_MAX_DEPTH]; /* guest offsets (scene queries) or three FNames + the native index (natives) */
    uint8_t kind, depth, used, pad;
    uint32_t bucket;            /* the second bucket_calls / bucket_ticks belong to */
    uint32_t bucket_calls;
    uint32_t touch_frame;       /* frame + 1 that frame_calls / frame_ticks belong to (the game thread only) */
    uint64_t bucket_ticks;
    uint64_t total_calls, total_ticks;
    uint64_t frame_ticks;
    uint32_t frame_calls, pad2;
} Entry;
typedef struct Chunk {
    struct Chunk *next;
    uint32_t used; /* rows written; release store after the row */
    uint32_t pad;
    unsigned char rows[];
} Chunk;
typedef struct { Chunk *head, *tail; size_t row_size; } Log;
typedef struct { uint32_t second, entry, calls, pad; uint64_t ticks; } ChainRow;
typedef struct { uint32_t frame, calls[PQ_KINDS]; uint64_t query_ticks, native_ticks; } FrameRow;
typedef struct { uint32_t frame; uint16_t slot, calls; uint32_t ticks; } DetailRow;
typedef struct { uint32_t frame, pad; int64_t flip_arg; uint64_t ns; } FlipRow;
typedef struct Thread {
    struct Thread *next;
    unsigned index;
    unsigned long tid;
    char name[32];
    uintptr_t stack_lo, stack_hi; /* 0: unknown, no frame walk */
    uint32_t frame, second;
    uint32_t frame_calls[PQ_KINDS];
    uint64_t frame_query_ticks, frame_native_ticks;
    uint64_t lost, unmatched, detail_lost;
    uint64_t counted[PQ_KINDS]; /* runtime_physx_queries_count's events (kinds without a caller key) */
    /* The outermost read lock open on this thread: its caller's entry (NULL: table full) and its start. */
    unsigned lock_depth;
    Entry *open;
    uint64_t open_ticks;
    int detail; /* per-frame per-caller rows (the game thread) */
    unsigned touched_count;
    uint16_t touched[TOUCH_MAX];
    Log chains, frames, details;
    Entry entries[SLOTS];
} Thread;

static int active;       /* set once at start, before the game runs */
static int stopped;      /* the file is being written: hits return */
static uint32_t frame_now;
static uint64_t start_ns, start_wall, start_ticks;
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
static struct { PqExec original; const char *name; uint8_t kind; } natives[PQ_MAX_NATIVES];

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
/* The invariant TSC (every x86-64 CPU this port runs on); converted to ns at exit (tick_scale). */
static inline uint64_t ticks(void) { return __builtin_ia32_rdtsc(); }
static double tick_scale = 1.0; /* ns per tick, set by the exit write */
static uint64_t ticks_ns(uint64_t t) { return (uint64_t)((double)t * tick_scale + 0.5); }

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
#define LOG_EACH(log, type, r, body)                                                                         \
    for (Chunk *c_ = __atomic_load_n(&(log)->head, __ATOMIC_ACQUIRE); c_;                                    \
         c_ = __atomic_load_n(&c_->next, __ATOMIC_ACQUIRE)) {                                                \
        const uint32_t used_ = __atomic_load_n(&c_->used, __ATOMIC_ACQUIRE);                                 \
        for (uint32_t i_ = 0; i_ < used_; ++i_) {                                                            \
            const type *r = (const type *)c_->rows + i_;                                                     \
            body                                                                                             \
        }                                                                                                    \
    }

static void clean_name(char *name) {
    for (char *c = name; *c; ++c)
        if (*c == ',' || *c == '\n' || *c == '\r') *c = ' ';
}

static Thread *thread_create(void) {
    if (creating) return NULL;
    creating = 1;
    Thread *t = calloc(1, sizeof(Thread));
    creating = 0;
    if (!t) return NULL;
    t->chains.row_size = sizeof(ChainRow);
    t->frames.row_size = sizeof(FrameRow);
    t->details.row_size = sizeof(DetailRow);
    const char *name = runtime_thread_current_name();
    snprintf(t->name, sizeof(t->name), "%s", name && name[0] ? name : "host");
    clean_name(t->name);
    t->detail = !strcmp(t->name, "main");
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

/* A new frame on this thread: the last one's totals become a row (and, on the game thread, one row per caller),
 * the second is read again. */
static __attribute__((noinline)) void frame_turn(Thread *t, uint32_t frame) {
    int any = t->frame_query_ticks != 0 || t->frame_native_ticks != 0;
    for (unsigned k = 0; k < PQ_KINDS; ++k) any |= t->frame_calls[k] != 0;
    if (any) {
        FrameRow *row = log_slot(&t->frames);
        if (row) {
            row->frame = t->frame;
            memcpy(row->calls, t->frame_calls, sizeof(row->calls));
            row->query_ticks = t->frame_query_ticks;
            row->native_ticks = t->frame_native_ticks;
            log_commit(&t->frames);
        }
        memset(t->frame_calls, 0, sizeof(t->frame_calls));
        t->frame_query_ticks = t->frame_native_ticks = 0;
    }
    for (unsigned i = 0; i < t->touched_count; ++i) {
        const Entry *e = &t->entries[t->touched[i]];
        DetailRow *row = log_slot(&t->details);
        if (!row) { ++t->detail_lost; continue; }
        *row = (DetailRow){t->frame, t->touched[i], e->frame_calls > 0xffff ? 0xffff : (uint16_t)e->frame_calls,
                           e->frame_ticks > 0xffffffffu ? 0xffffffffu : (uint32_t)e->frame_ticks};
        log_commit(&t->details);
    }
    t->touched_count = 0;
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

/* A frame's own counters for entry e (the game thread). */
static inline void touch(Thread *t, Entry *e) {
    if (e->touch_frame == t->frame + 1) return;
    e->touch_frame = t->frame + 1;
    e->frame_calls = 0;
    e->frame_ticks = 0;
    if (t->touched_count < TOUCH_MAX) t->touched[t->touched_count++] = (uint16_t)(e - t->entries);
    else ++t->detail_lost;
}

/* One call of `kind` by `key` (ticks: its time, 0 when it comes later); the caller's entry or NULL (table full). */
static Entry *count(Thread *t, unsigned kind, const uint32_t *key, unsigned depth, uint64_t call_ticks) {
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
                    *row = (ChainRow){e->bucket, (uint32_t)(e - t->entries), e->bucket_calls, 0, e->bucket_ticks};
                    log_commit(&t->chains);
                }
            }
            e->bucket = t->second;
            __atomic_store_n(&e->bucket_calls, 0, __ATOMIC_RELAXED);
            __atomic_store_n(&e->bucket_ticks, 0, __ATOMIC_RELAXED);
        }
        __atomic_store_n(&e->bucket_calls, e->bucket_calls + 1, __ATOMIC_RELAXED);
        __atomic_store_n(&e->total_calls, e->total_calls + 1, __ATOMIC_RELAXED);
        if (call_ticks) {
            __atomic_store_n(&e->bucket_ticks, e->bucket_ticks + call_ticks, __ATOMIC_RELAXED);
            __atomic_store_n(&e->total_ticks, e->total_ticks + call_ticks, __ATOMIC_RELAXED);
        }
        if (t->detail) {
            touch(t, e);
            ++e->frame_calls;
            e->frame_ticks += call_ticks;
        }
        return e;
    }
    ++t->lost;
    return NULL;
}

ABI void runtime_physx_query_hit(uintptr_t return_address, uintptr_t rbp, uintptr_t caller_rsp, uint32_t kind) {
    Thread *t = thread_for_hit();
    if (!t || kind != 0) return;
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
    Entry *e = count(t, 0, key, depth, 0);
    if (t->lock_depth++ == 0) {
        t->open = e;
        t->open_ticks = ticks(); /* last: the walk above is not the query's time */
    }
}

/* unlockReader: the outermost one closes the query opened by the matching lockReader on this thread. */
ABI void runtime_physx_query_unlock(uintptr_t return_address, uintptr_t rbp, uintptr_t caller_rsp, uint32_t kind) {
    (void)return_address; (void)rbp; (void)caller_rsp; (void)kind;
    const uint64_t now = ticks();
    Thread *t = current;
    if (!t || __atomic_load_n(&stopped, __ATOMIC_RELAXED)) return;
    if (!t->lock_depth) { ++t->unmatched; return; } /* a reader lock taken before the thread's first count */
    if (--t->lock_depth) return;
    const uint64_t spent = now - t->open_ticks;
    t->frame_query_ticks += spent;
    Entry *e = t->open;
    if (!e) return;
    __atomic_store_n(&e->bucket_ticks, e->bucket_ticks + spent, __ATOMIC_RELAXED);
    __atomic_store_n(&e->total_ticks, e->total_ticks + spent, __ATOMIC_RELAXED);
    if (t->detail && e->touch_frame == t->frame + 1) e->frame_ticks += spent;
}

/* An event counted per frame only (the reverb gate's outcomes). */
void runtime_physx_queries_count(unsigned kind) {
    if (kind >= PQ_KINDS) return;
    Thread *t = thread_for_hit();
    if (!t) return;
    ++t->frame_calls[kind];
    ++t->counted[kind];
}
int runtime_physx_queries_active(void) { return __atomic_load_n(&active, __ATOMIC_ACQUIRE); }

/* FFrame: Node (the running script function) at +0x10, Object at +0x18. UObjectBase: ClassPrivate +0x10,
 * NamePrivate +0x18, OuterPrivate +0x20. */
static uint64_t object_name(const unsigned char *object) {
    uint64_t name = 0;
    if (object) memcpy(&name, object + 0x18, 8);
    return name;
}
static void native_call(unsigned index, void *context, void *stack, void *result) {
    const uint64_t t0 = ticks();
    natives[index].original(context, stack, result);
    const uint64_t spent = ticks() - t0;
    Thread *t = thread_for_hit();
    if (!t) return;
    const unsigned char *node = stack ? *(const unsigned char *const *)((const unsigned char *)stack + 0x10) : NULL;
    const unsigned char *object = stack ? *(const unsigned char *const *)((const unsigned char *)stack + 0x18) : NULL;
    const unsigned char *owner = node ? *(const unsigned char *const *)(node + 0x20) : NULL;
    const unsigned char *cls = object ? *(const unsigned char *const *)(object + 0x10) : NULL;
    const uint64_t names[3] = {object_name(node), object_name(owner), object_name(cls)};
    uint32_t key[NATIVE_KEY];
    memcpy(key, names, sizeof(names));
    key[6] = index;
    count(t, natives[index].kind, key, NATIVE_KEY, spent | 1);
    t->frame_native_ticks += spent;
}
#define PQ_WRAPPER(n, i) \
    static ABI void native_##n(void *context, void *stack, void *result) { native_call(i, context, stack, result); }
#define PQ_WRAPPER8(n) PQ_WRAPPER(n##0, (n - 1) * 8) PQ_WRAPPER(n##1, (n - 1) * 8 + 1) \
                       PQ_WRAPPER(n##2, (n - 1) * 8 + 2) PQ_WRAPPER(n##3, (n - 1) * 8 + 3) \
                       PQ_WRAPPER(n##4, (n - 1) * 8 + 4) PQ_WRAPPER(n##5, (n - 1) * 8 + 5) \
                       PQ_WRAPPER(n##6, (n - 1) * 8 + 6) PQ_WRAPPER(n##7, (n - 1) * 8 + 7)
PQ_WRAPPER8(1) PQ_WRAPPER8(2) PQ_WRAPPER8(3) PQ_WRAPPER8(4) PQ_WRAPPER8(5) PQ_WRAPPER8(6) PQ_WRAPPER8(7) PQ_WRAPPER8(8)
#define PQ_NAME8(n) native_##n##0, native_##n##1, native_##n##2, native_##n##3, \
                    native_##n##4, native_##n##5, native_##n##6, native_##n##7
static const PqExec wrappers[PQ_MAX_NATIVES] = {
    PQ_NAME8(1), PQ_NAME8(2), PQ_NAME8(3), PQ_NAME8(4), PQ_NAME8(5), PQ_NAME8(6), PQ_NAME8(7), PQ_NAME8(8)
};
/* wrappers[i] calls native_call(i) (native_10 .. native_17: indexes 0-7, ..., native_80 .. native_87: 56-63). */
PqExec runtime_physx_queries_wrap(unsigned index, unsigned kind, const char *name, PqExec original) {
    if (index >= PQ_MAX_NATIVES || kind == 0 || kind >= PQ_KINDS || !original) return NULL;
    natives[index].original = original;
    natives[index].name = name;
    natives[index].kind = (uint8_t)kind;
    return wrappers[index];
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

/* ---- CPU time per thread per second ----
 * Windows: every thread is registered as it starts (a TLS callback, DLL_THREAD_ATTACH, while the stats are on) or
 * from one Toolhelp list at start (the threads that already run), with a query handle; QueryThreadCycleTime counts
 * TSC ticks (converted like the query times). Linux: /proc/self/task at each sample, the thread CPU clocks (ns).
 * Guest threads report their names (runtime_physx_queries_thread_name); host threads keep their descriptions /
 * comm. One sampler at a time (the window thread). */
typedef struct {
    unsigned long tid;
    void *handle;   /* Windows: THREAD_QUERY_LIMITED_INFORMATION | SYNCHRONIZE */
    int ready, done, duplicate, checked;
    uint64_t last;  /* cycles (Windows) or ns (Linux) at the last sample */
    char host_name[48];
} CpuThread;
typedef struct { unsigned long tid; char name[32]; int ready; } GuestName;
typedef struct { uint32_t second, index; uint64_t value; } CpuRow; /* index UINT32_MAX: value = the interval in ns */
static int cpu_on;
static CpuThread cpu_threads[CPU_MAX];
static unsigned cpu_claimed, cpu_lost;
static GuestName guest_names[CPU_MAX];
static unsigned guest_claimed;
static Log cpu_rows = {NULL, NULL, sizeof(CpuRow)};
static pthread_mutex_t cpu_lock = PTHREAD_MUTEX_INITIALIZER;
static uint32_t cpu_second;
static uint64_t cpu_last_ns;
static unsigned cpu_samples;

static unsigned long current_tid(void) {
#ifdef _WIN32
    return GetCurrentThreadId();
#else
    return (unsigned long)syscall(SYS_gettid);
#endif
}
static CpuThread *cpu_register(unsigned long tid, void *handle, uint64_t baseline) {
    const unsigned i = __atomic_fetch_add(&cpu_claimed, 1, __ATOMIC_ACQ_REL);
    if (i >= CPU_MAX) {
        __atomic_fetch_add(&cpu_lost, 1, __ATOMIC_RELAXED);
        return NULL;
    }
    CpuThread *c = &cpu_threads[i];
    c->tid = tid;
    c->handle = handle;
    c->last = baseline;
    __atomic_store_n(&c->ready, 1, __ATOMIC_RELEASE);
    return c;
}
static unsigned cpu_count(void) {
    const unsigned n = __atomic_load_n(&cpu_claimed, __ATOMIC_ACQUIRE);
    return n < CPU_MAX ? n : CPU_MAX;
}
void runtime_physx_queries_thread_name(const char *name) {
    if (!__atomic_load_n(&cpu_on, __ATOMIC_ACQUIRE) || !name) return;
    const unsigned i = __atomic_fetch_add(&guest_claimed, 1, __ATOMIC_ACQ_REL);
    if (i >= CPU_MAX) return;
    guest_names[i].tid = current_tid();
    snprintf(guest_names[i].name, sizeof(guest_names[i].name), "%s", name);
    clean_name(guest_names[i].name);
    __atomic_store_n(&guest_names[i].ready, 1, __ATOMIC_RELEASE);
}
static const char *guest_name(unsigned long tid) {
    unsigned n = __atomic_load_n(&guest_claimed, __ATOMIC_ACQUIRE);
    if (n > CPU_MAX) n = CPU_MAX;
    for (unsigned i = n; i-- > 0;) /* the newest name of the thread (renames) */
        if (__atomic_load_n(&guest_names[i].ready, __ATOMIC_ACQUIRE) && guest_names[i].tid == tid)
            return guest_names[i].name;
    return NULL;
}

#ifdef _WIN32
static uint64_t cpu_read(CpuThread *c, int *gone) {
    ULONG64 cycles = 0;
    if (!c->handle || !QueryThreadCycleTime(c->handle, &cycles)) { *gone = 1; return c->last; }
    *gone = (cpu_samples & 7) == 0 && WaitForSingleObject(c->handle, 0) == WAIT_OBJECT_0;
    return cycles;
}
static void NTAPI cpu_thread_attach(PVOID module, DWORD reason, PVOID reserved) {
    (void)module; (void)reserved;
    if (reason != DLL_THREAD_ATTACH || !__atomic_load_n(&cpu_on, __ATOMIC_ACQUIRE)) return;
    HANDLE handle = NULL;
    if (DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &handle,
                        THREAD_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, 0))
        cpu_register(GetCurrentThreadId(), handle, 0);
}
/* The exe's TLS callbacks run between __xl_a (.CRT$XLA) and __xl_z (.CRT$XLZ), mingw-w64 tlssup. */
__attribute__((section(".CRT$XLP"), used)) static PIMAGE_TLS_CALLBACK physx_queries_tls_callback = cpu_thread_attach;
static void cpu_start(void) {
    __atomic_store_n(&cpu_on, 1, __ATOMIC_RELEASE);
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return;
    THREADENTRY32 entry = {.dwSize = sizeof(entry)};
    const DWORD pid = GetCurrentProcessId();
    for (BOOL more = Thread32First(snapshot, &entry); more; more = Thread32Next(snapshot, &entry)) {
        if (entry.th32OwnerProcessID != pid) continue;
        int known = 0;
        for (unsigned i = 0, n = cpu_count(); i < n && !known; ++i)
            known = __atomic_load_n(&cpu_threads[i].ready, __ATOMIC_ACQUIRE) && cpu_threads[i].tid == entry.th32ThreadID;
        if (known) continue;
        HANDLE handle = OpenThread(THREAD_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, entry.th32ThreadID);
        if (!handle) continue;
        ULONG64 cycles = 0;
        QueryThreadCycleTime(handle, &cycles);
        cpu_register(entry.th32ThreadID, handle, cycles);
    }
    CloseHandle(snapshot);
}
static void cpu_scan(void) {}
static void cpu_host_name(CpuThread *c, char *out, size_t size) {
    typedef HRESULT (WINAPI *GetDescription)(HANDLE, PWSTR *);
    static GetDescription get_description;
    static int looked;
    if (!looked) {
        get_description = (GetDescription)(void (*)(void))GetProcAddress(GetModuleHandleW(L"kernel32.dll"),
                                                                        "GetThreadDescription");
        looked = 1;
    }
    out[0] = 0;
    PWSTR wide = NULL;
    if (get_description && c->handle && SUCCEEDED(get_description(c->handle, &wide)) && wide) {
        WideCharToMultiByte(CP_UTF8, 0, wide, -1, out, (int)size, NULL, NULL);
        LocalFree(wide);
    }
}
#else
static uint64_t cpu_read(CpuThread *c, int *gone) {
    struct timespec ts;
    const clockid_t clock = (clockid_t)((~(unsigned)c->tid << 3) | 6); /* MAKE_THREAD_CPUCLOCK(tid, SCHED) */
    if (clock_gettime(clock, &ts)) { *gone = 1; return c->last; }
    *gone = 0;
    return (uint64_t)ts.tv_sec * 1000000000u + (uint64_t)ts.tv_nsec;
}
static void cpu_start(void) { __atomic_store_n(&cpu_on, 1, __ATOMIC_RELEASE); }
/* New threads since the last sample (the sampler only registers on Linux). */
static void cpu_scan(void) {
    DIR *dir = opendir("/proc/self/task");
    if (!dir) return;
    for (struct dirent *d; (d = readdir(dir));) {
        char *end;
        const unsigned long tid = strtoul(d->d_name, &end, 10);
        if (!tid || *end) continue;
        int known = 0;
        for (unsigned i = 0, n = cpu_count(); i < n && !known; ++i) known = cpu_threads[i].tid == tid && !cpu_threads[i].done;
        if (known) continue;
        CpuThread *c = cpu_register(tid, NULL, 0);
        if (!c) continue;
        char path[64];
        snprintf(path, sizeof(path), "/proc/self/task/%lu/comm", tid);
        FILE *f = fopen(path, "r");
        if (f) {
            if (fgets(c->host_name, sizeof(c->host_name), f)) c->host_name[strcspn(c->host_name, "\n")] = 0;
            fclose(f);
        }
        if (!cpu_samples) { /* the threads that ran before the stats started: from now on */
            int gone = 0;
            c->last = cpu_read(c, &gone);
        }
    }
    closedir(dir);
}
static void cpu_host_name(CpuThread *c, char *out, size_t size) { snprintf(out, size, "%s", c->host_name); }
#endif

/* Every thread's CPU since the last sample, as rows of the second the interval started in. */
static void cpu_sample(uint64_t now) {
    CpuRow *row = log_slot(&cpu_rows);
    if (row) {
        *row = (CpuRow){cpu_second, UINT32_MAX, now - cpu_last_ns};
        log_commit(&cpu_rows);
    }
    cpu_scan();
    for (unsigned i = 0, n = cpu_count(); i < n; ++i) {
        CpuThread *c = &cpu_threads[i];
        if (!__atomic_load_n(&c->ready, __ATOMIC_ACQUIRE) || c->done) continue;
        if (!c->checked) { /* a thread both in the start list and registered by its own start */
            for (unsigned j = 0; j < i && !c->duplicate; ++j) c->duplicate = cpu_threads[j].ready && cpu_threads[j].tid == c->tid;
            c->checked = 1;
        }
        if (c->duplicate) continue;
        int gone = 0;
        const uint64_t value = cpu_read(c, &gone);
        if (value > c->last) {
            row = log_slot(&cpu_rows);
            if (row) {
                *row = (CpuRow){cpu_second, i, value - c->last};
                log_commit(&cpu_rows);
            }
            c->last = value;
        }
        if (gone) c->done = 1;
    }
    ++cpu_samples;
}
void runtime_physx_queries_tick(void) {
    if (!__atomic_load_n(&active, __ATOMIC_ACQUIRE) || __atomic_load_n(&stopped, __ATOMIC_RELAXED)) return;
    const uint64_t now = now_ns();
    const uint32_t second = (uint32_t)((now - start_ns) / 1000000000u);
    if (second <= __atomic_load_n(&cpu_second, __ATOMIC_RELAXED) || pthread_mutex_trylock(&cpu_lock)) return;
    if (second > cpu_second && !__atomic_load_n(&stopped, __ATOMIC_ACQUIRE)) {
        cpu_sample(now);
        cpu_last_ns = now;
        __atomic_store_n(&cpu_second, second, __ATOMIC_RELAXED);
    }
    pthread_mutex_unlock(&cpu_lock);
}
unsigned runtime_physx_queries_cpu_threads(void) { return cpu_count(); }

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
    start_ticks = ticks();
    start_ns = now_ns();
    cpu_last_ns = start_ns;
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
    cpu_start();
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
        clean_name(text[i]);
    }
    const unsigned index = e->depth == NATIVE_KEY ? e->key[6] : PQ_MAX_NATIVES;
    if (e->kind >= PQ_FIRST_EVENT_KIND && index < PQ_MAX_NATIVES && natives[index].name)
        snprintf(out, size, "%s::%s self=%s via=%s", text[1], text[0], text[2], natives[index].name);
    else
        snprintf(out, size, "%s::%s self=%s", text[1], text[0], text[2]);
}

/* Merged per (kind, key) over threads for the summary. */
typedef struct { const Entry *e; uint64_t calls, ticks; unsigned threads; const Thread *top; uint64_t top_calls; } Merged;
static int merged_order(const void *a, const void *b) {
    const Merged *x = a, *y = b;
    return x->calls < y->calls ? 1 : x->calls > y->calls ? -1 : 0;
}
static int u64_order(const void *a, const void *b) {
    const uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return x < y ? -1 : x > y;
}
typedef struct { const char *name; unsigned long tid; double ms; } CpuTotal;
static int cpu_total_order(const void *a, const void *b) {
    const CpuTotal *x = a, *y = b;
    return x->ms < y->ms ? 1 : x->ms > y->ms ? -1 : 0;
}

/* Frames whose per-caller rows are written: every DETAIL_EVERY-th, and per DETAIL_BLOCK frames the slowest
 * DETAIL_TOP_PERCENT by flip interval plus the frame before each (the game thread runs one frame ahead of the
 * flip it feeds). Returns a byte per frame (NULL: none). */
static unsigned char *detail_frames(uint64_t frames, uint64_t *selected) {
    uint64_t *at = frames ? calloc(frames, sizeof(uint64_t)) : NULL;
    unsigned char *pick = frames ? calloc(frames + 1, 1) : NULL;
    uint64_t *block = calloc(DETAIL_BLOCK, sizeof(uint64_t));
    if (!at || !pick || !block) { free(at); free(pick); free(block); return NULL; }
    LOG_EACH(&flips, FlipRow, r, if (r->frame < frames) at[r->frame] = r->ns;)
    for (uint64_t lo = 1; lo < frames; lo += DETAIL_BLOCK) {
        const uint64_t hi = lo + DETAIL_BLOCK < frames ? lo + DETAIL_BLOCK : frames, n = hi - lo;
        for (uint64_t f = lo; f < hi; ++f) block[f - lo] = at[f] - at[f - 1];
        qsort(block, n, sizeof(uint64_t), u64_order);
        uint64_t top = n * DETAIL_TOP_PERCENT / 100;
        if (!top) top = 1;
        const uint64_t threshold = block[n - top];
        for (uint64_t f = lo; f < hi; ++f)
            if (at[f] - at[f - 1] >= threshold) pick[f] = pick[f - 1] = 1;
    }
    *selected = 0;
    for (uint64_t f = 0; f < frames; ++f) {
        pick[f] |= f % DETAIL_EVERY == 0;
        *selected += pick[f];
    }
    free(at);
    free(block);
    return pick;
}

void runtime_physx_queries_write(void) {
    if (!__atomic_load_n(&active, __ATOMIC_ACQUIRE) || __atomic_exchange_n(&stopped, 1, __ATOMIC_ACQ_REL)) return;
    /* A hit or a CPU sample in progress finishes within microseconds; counters read after this are final. */
#ifdef _WIN32
    Sleep(5);
#else
    usleep(5000);
#endif
    /* The sampler's lock, bounded: from the fault handler the faulting thread may be the sampler. */
    int cpu_locked = 0;
    for (int tries = 0; tries < 200 && !(cpu_locked = !pthread_mutex_trylock(&cpu_lock)); ++tries)
#ifdef _WIN32
        Sleep(1);
#else
        usleep(1000);
#endif
    const uint64_t end_ticks = ticks(), end_ns = now_ns();
    const uint64_t elapsed = end_ns - start_ns;
    if (end_ticks > start_ticks && elapsed) tick_scale = (double)elapsed / (double)(end_ticks - start_ticks);
    FILE *f = fopen(csv_path, "w");
    if (!f) {
        printf("PhysX query stats: cannot write %s (%s)\n", csv_path, strerror(errno));
        fflush(stdout);
        if (cpu_locked) pthread_mutex_unlock(&cpu_lock);
        return;
    }
    setvbuf(f, NULL, _IOFBF, 1 << 20);
    fprintf(f, "# MediEvil PhysX scene / Blueprint native query counts and times, CPU per thread "
               "(GOW3_PHYSX_QUERY_STATS; card tooling/physx-queries; research/tools/physx_queries.py)\n");
    fprintf(f, "# meta,<key>,<value> | thread,<index>,<tid>,<name>,<lost>,<unmatched unlocks>,<detail lost> | "
               "flip,<frame>,<ns>,<flip arg> | frame,<frame>,<thread>,<calls per kind...>,<query ns>,<native ns> | "
               "key,<id>,<thread>,<kind>,<calls>,<ns>,<caller> | count,<second>,<key id>,<calls>,<ns> | "
               "fkey,<frame>,<key id>,<calls>,<ns> | cpu,<second>,<tid>,<name>,<cpu ms>,<interval ms>\n");
    fprintf(f, "meta,version,2\nmeta,build,%s\nmeta,depth,%u\nmeta,start_unix,%" PRIu64 "\nmeta,elapsed_ns,%" PRIu64
               "\nmeta,frames,%" PRIu64 "\nmeta,tick_ns,%.9f\nmeta,kinds", build_name, depth_limit, start_wall, elapsed,
            flip_count, tick_scale);
    for (unsigned k = 0; k < PQ_KINDS; ++k) fprintf(f, ",%s", kind_names[k]);
    fputc('\n', f);
    uint64_t detail_count = 0;
    unsigned char *pick = detail_frames(flip_count, &detail_count);
    fprintf(f, "meta,detail,game thread per caller: every %dth frame and the slowest %d%% of each %d frames "
               "(and the frame before): %" PRIu64 " frames\n", DETAIL_EVERY, DETAIL_TOP_PERCENT, DETAIL_BLOCK,
            detail_count);
    Thread *list = __atomic_load_n(&threads, __ATOMIC_ACQUIRE);
    uint64_t rows = 0, lost = 0, unmatched = 0, totals[PQ_KINDS] = {0}, main_totals[PQ_KINDS] = {0};
    uint64_t main_query_ticks = 0, native_ticks[PQ_KINDS] = {0};
    size_t entries = 0;
    for (Thread *t = list; t; t = t->next) {
        fprintf(f, "thread,%u,%lu,%s,%" PRIu64 ",%" PRIu64 ",%" PRIu64 "\n", t->index, t->tid, t->name, t->lost,
                t->unmatched, t->detail_lost);
        lost += t->lost;
        unmatched += t->unmatched;
        for (unsigned k = 0; k < PQ_KINDS; ++k) {
            totals[k] += t->counted[k];
            if (!strcmp(t->name, "main")) main_totals[k] += t->counted[k];
        }
    }
    LOG_EACH(&flips, FlipRow, r, fprintf(f, "flip,%u,%" PRIu64 ",%" PRId64 "\n", r->frame, r->ns, r->flip_arg);)
    for (Thread *t = list; t; t = t->next) {
        const int is_main = !strcmp(t->name, "main");
        LOG_EACH(&t->frames, FrameRow, r, {
            fprintf(f, "frame,%u,%u", r->frame, t->index);
            for (unsigned k = 0; k < PQ_KINDS; ++k) fprintf(f, ",%u", r->calls[k]);
            fprintf(f, ",%" PRIu64 ",%" PRIu64 "\n", ticks_ns(r->query_ticks), ticks_ns(r->native_ticks));
            if (is_main) main_query_ticks += r->query_ticks;
        })
        int any = t->frame_query_ticks || t->frame_native_ticks;
        for (unsigned k = 0; k < PQ_KINDS; ++k) any |= t->frame_calls[k] != 0;
        if (any) {
            fprintf(f, "frame,%u,%u", t->frame, t->index);
            for (unsigned k = 0; k < PQ_KINDS; ++k) fprintf(f, ",%u", t->frame_calls[k]);
            fprintf(f, ",%" PRIu64 ",%" PRIu64 "\n", ticks_ns(t->frame_query_ticks), ticks_ns(t->frame_native_ticks));
            if (is_main) main_query_ticks += t->frame_query_ticks;
        }
    }
    /* Each caller once (key rows; id = thread index * SLOTS + slot), then its calls per second (count rows) and, on
     * the game thread, per chosen frame (fkey rows). */
    char key[1024];
    for (Thread *t = list; t; t = t->next)
        for (unsigned s = 0; s < SLOTS; ++s) {
            const Entry *e = &t->entries[s];
            if (!__atomic_load_n(&e->used, __ATOMIC_ACQUIRE)) continue;
            ++entries;
            totals[e->kind] += e->total_calls;
            native_ticks[e->kind] += e->total_ticks;
            if (!strcmp(t->name, "main")) main_totals[e->kind] += e->total_calls;
            key_text(e, key, sizeof(key));
            fprintf(f, "key,%" PRIu64 ",%u,%s,%" PRIu64 ",%" PRIu64 ",%s\n", (uint64_t)t->index * SLOTS + s, t->index,
                    kind_names[e->kind], e->total_calls, ticks_ns(e->total_ticks), key);
        }
    for (Thread *t = list; t; t = t->next) {
        LOG_EACH(&t->chains, ChainRow, r, {
            fprintf(f, "count,%u,%" PRIu64 ",%u,%" PRIu64 "\n", r->second, (uint64_t)t->index * SLOTS + r->entry,
                    r->calls, ticks_ns(r->ticks));
            ++rows;
        })
        for (unsigned s = 0; s < SLOTS; ++s) {
            const Entry *e = &t->entries[s];
            if (!__atomic_load_n(&e->used, __ATOMIC_ACQUIRE) || !e->bucket_calls) continue;
            fprintf(f, "count,%u,%" PRIu64 ",%u,%" PRIu64 "\n", e->bucket, (uint64_t)t->index * SLOTS + s,
                    e->bucket_calls, ticks_ns(e->bucket_ticks));
            ++rows;
        }
    }
    uint64_t detail_rows = 0;
    for (Thread *t = list; t; t = t->next)
        LOG_EACH(&t->details, DetailRow, r, {
            if (pick && r->frame < flip_count && pick[r->frame]) {
                fprintf(f, "fkey,%u,%" PRIu64 ",%u,%" PRIu64 "\n", r->frame, (uint64_t)t->index * SLOTS + r->slot,
                        r->calls, ticks_ns(r->ticks));
                ++detail_rows;
            }
        })
    free(pick);
    /* CPU rows: the sampler's intervals, then each thread's ms in them. */
    const unsigned cpu_n = cpu_count();
    uint32_t seconds = 0;
    LOG_EACH(&cpu_rows, CpuRow, r, if (r->second + 1 > seconds) seconds = r->second + 1;)
    uint64_t *interval = seconds ? calloc(seconds, sizeof(uint64_t)) : NULL;
    char (*cpu_names)[64] = cpu_n ? calloc(cpu_n, 64) : NULL;
    double *cpu_ms = cpu_n ? calloc(cpu_n, sizeof(double)) : NULL;
    uint64_t cpu_rows_written = 0;
    for (unsigned i = 0; cpu_names && i < cpu_n; ++i) {
        CpuThread *c = &cpu_threads[i];
        const char *guest = c->ready ? guest_name(c->tid) : NULL;
        if (guest) snprintf(cpu_names[i], 64, "%s", guest);
        else if (c->ready) cpu_host_name(c, cpu_names[i], 64);
        if (!cpu_names[i][0]) snprintf(cpu_names[i], 64, "tid %lu", c->tid);
        clean_name(cpu_names[i]);
    }
#ifdef _WIN32
    const double cpu_unit_ms = tick_scale / 1e6; /* QueryThreadCycleTime: TSC ticks */
#else
    const double cpu_unit_ms = 1e-6;
#endif
    if (interval && cpu_names && cpu_ms) {
        LOG_EACH(&cpu_rows, CpuRow, r, if (r->index == UINT32_MAX) interval[r->second] = r->value;)
        LOG_EACH(&cpu_rows, CpuRow, r, {
            if (r->index != UINT32_MAX && r->index < cpu_n) {
                const double ms = (double)r->value * cpu_unit_ms;
                fprintf(f, "cpu,%u,%lu,%s,%.3f,%.3f\n", r->second, cpu_threads[r->index].tid, cpu_names[r->index], ms,
                        (double)interval[r->second] / 1e6);
                cpu_ms[r->index] += ms;
                ++cpu_rows_written;
            }
        })
    }
    const int failed = ferror(f);
    fclose(f);
    if (cpu_locked) pthread_mutex_unlock(&cpu_lock);
    /* The run-log summary: totals per frame, query and native time, the busiest threads, the top 20 callers. */
    const double frames = flip_count ? (double)flip_count : 1.0;
    printf("PhysX query stats: %s%s (%.0f s, %" PRIu64 " frames, %u threads, %zu callers, %" PRIu64 " count rows, %" PRIu64
           " calls lost to full tables, %" PRIu64 " unmatched unlocks, %" PRIu64 " per-frame caller rows, %" PRIu64
           " CPU rows over %u threads)\n", failed ? "write FAILED: " : "", csv_path, (double)elapsed / 1e9,
           flip_count, thread_count, entries, rows, lost, unmatched, detail_rows, cpu_rows_written, cpu_n);
    printf("PhysX query stats: per frame:");
    for (unsigned k = 0; k < PQ_KINDS; ++k)
        printf(" %s %.2f (main %.2f)%s", kind_names[k], (double)totals[k] / frames, (double)main_totals[k] / frames,
               k + 1 < PQ_KINDS ? "," : "\n");
    printf("PhysX query stats: ms per frame: scene queries %.3f (main %.3f), sound posts %.3f, emitter spawns %.3f, "
           "decal spawns %.3f\n", (double)ticks_ns(native_ticks[0]) / 1e6 / frames,
           (double)ticks_ns(main_query_ticks) / 1e6 / frames, (double)ticks_ns(native_ticks[5]) / 1e6 / frames,
           (double)ticks_ns(native_ticks[6]) / 1e6 / frames, (double)ticks_ns(native_ticks[7]) / 1e6 / frames);
    const uint64_t gate_calls = totals[PQ_KIND_AK_LOOKUP] + totals[PQ_KIND_AK_SKIP_TICK] + totals[PQ_KIND_AK_SKIP_TIME];
    if (gate_calls)
        printf("PhysX query stats: Wwise reverb gate per frame: %.2f lookups run, %.2f skipped (tick off, R1a), %.2f "
               "skipped (< 1/60 s, R1b) of %.2f calls (%.1f%% skipped)\n", (double)totals[PQ_KIND_AK_LOOKUP] / frames,
               (double)totals[PQ_KIND_AK_SKIP_TICK] / frames, (double)totals[PQ_KIND_AK_SKIP_TIME] / frames,
               (double)gate_calls / frames, 100.0 * (double)(gate_calls - totals[PQ_KIND_AK_LOOKUP]) / (double)gate_calls);
    if (cpu_ms && cpu_names && cpu_n) {
        CpuTotal *order = calloc(cpu_n, sizeof(CpuTotal));
        if (order) {
            for (unsigned i = 0; i < cpu_n; ++i) order[i] = (CpuTotal){cpu_names[i], cpu_threads[i].tid, cpu_ms[i]};
            qsort(order, cpu_n, sizeof(CpuTotal), cpu_total_order);
            const double span = elapsed > 1000000000u ? (double)elapsed / 1e9 : 1.0;
            printf("PhysX query stats: CPU ms per second, busiest threads:");
            for (unsigned i = 0; i < cpu_n && i < 10 && order[i].ms > 0; ++i)
                printf("%s %s %.0f", i ? "," : "", order[i].name, order[i].ms / span);
            printf("\n");
            free(order);
        }
    }
    free(interval);
    free(cpu_names);
    free(cpu_ms);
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
            merged[j].ticks += e->total_ticks;
            merged[j].threads++;
            if (e->total_calls > merged[j].top_calls) { merged[j].top = t; merged[j].top_calls = e->total_calls; }
        }
    for (size_t j = 0; merged && j < cap; ++j)
        if (merged[j].e) merged[m++] = merged[j];
    if (merged) {
        qsort(merged, m, sizeof(Merged), merged_order);
        printf("PhysX query stats: top %zu callers (calls per frame, kind, busiest thread, time a call, chain: return "
               "address first, eboot image offsets):\n", m < 20 ? m : (size_t)20);
        for (size_t i = 0; i < m && i < 20; ++i) {
            key_text(merged[i].e, key, sizeof(key));
            printf("  %8.2f %s, %s%s", (double)merged[i].calls / frames, kind_names[merged[i].e->kind],
                   merged[i].top->name, merged[i].threads > 1 ? " +" : "");
            if (merged[i].ticks)
                printf(", %.2f us a call", (double)ticks_ns(merged[i].ticks) / (double)merged[i].calls / 1000.0);
            printf(": %s\n", key);
        }
        free(merged);
    }
    fflush(stdout);
}
#else
typedef int runtime_physx_queries_release_build; /* GOW3_PHYSX_QUERY_STATS is a dev-build tool */
#endif
