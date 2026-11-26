/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef GOW3_RUNTIME_PHYSX_QUERIES_H
#define GOW3_RUNTIME_PHYSX_QUERIES_H
/* GOW3_PHYSX_QUERY_STATS=1 (dev build only): src/runtime_physx_queries.c, card tooling/physx-queries. */
#include <stddef.h>
#include <stdint.h>
#ifndef ABI
#define ABI __attribute__((sysv_abi))
#endif
/* Query kinds: 0 a PhysX scene query (lockReader), 1-4 the Blueprint path natives, 5 a sound post (Wwise / UE sound
 * natives), 6 an emitter spawn, 7 a decal spawn (src/physx_query_hook.h medievil_physx_natives); 8-10 the Wwise
 * reverb gate's outcomes (GOW3_AK_REVERB_GATE, src/runtime_ak_reverb_gate.c): a reverb lookup run, skipped because
 * the component's tick is disabled (R1a), skipped because it ran one less than 1/60 s ago (R1b). Counted per frame
 * only (runtime_physx_queries_count: no caller key). */
enum {
    PQ_KINDS = 11, PQ_FIRST_EVENT_KIND = 5, PQ_KIND_AK_LOOKUP = 8, PQ_KIND_AK_SKIP_TICK = 9, PQ_KIND_AK_SKIP_TIME = 10,
    PQ_MAX_DEPTH = 12, PQ_MAX_NATIVES = 64
};
typedef ABI void (*PqExec)(void *context, void *stack, void *result);
/* Before the game runs: the image range frames are kept in, the CSV path (NULL: <user_dir>/logs/physx-queries/
 * physx-queries-<date-time>.csv). Registers the exit write with atexit and starts the per-thread CPU registry. */
int runtime_physx_queries_start(uintptr_t image, uint64_t size, const char *user_dir, const char *build,
                                const char *file);
/* The entry stubs' helpers (System V, from guest code): lockReader (a scene query starts) and unlockReader (the
 * outermost one ends: its time goes to the lock's caller). */
ABI void runtime_physx_query_hit(uintptr_t return_address, uintptr_t rbp, uintptr_t caller_rsp, uint32_t kind);
ABI void runtime_physx_query_unlock(uintptr_t return_address, uintptr_t rbp, uintptr_t caller_rsp, uint32_t kind);
/* The wrapper that counts and times native `index` (medievil_physx_natives order, counted as `kind`) and then
 * calls `original`. NULL for an index or kind out of range. */
PqExec runtime_physx_queries_wrap(unsigned index, unsigned kind, const char *name, PqExec original);
/* One event of `kind` (PQ_KIND_AK_*) on this thread, counted in its frame row and the run-log summary (from guest
 * threads; after the stats started). */
void runtime_physx_queries_count(unsigned kind);
/* 1 once runtime_physx_queries_start ran (the stats are on). */
int runtime_physx_queries_active(void);
/* The guest's flip submit: ends the current frame (sceVideoOutSubmitEopFlip). */
void runtime_physx_queries_flip(int64_t flip_arg);
/* From an existing host loop (the window thread's event loop, every ~2 ms): once a second, every thread's CPU
 * time since the last sample. Off: one load and branch. */
void runtime_physx_queries_tick(void);
/* A guest thread's name for the CPU rows (runtime_thread.c, on the thread itself, at start and rename). */
void runtime_physx_queries_thread_name(const char *name);
/* The CSV and the run-log summary, once (exit, window close, crash). Later hits are not counted. */
void runtime_physx_queries_write(void);
unsigned runtime_physx_queries_depth(void);
const char *runtime_physx_queries_path(void);
unsigned runtime_physx_queries_cpu_threads(void);
#endif
