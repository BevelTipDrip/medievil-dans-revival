/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef GOW3_RUNTIME_PHYSX_QUERIES_H
#define GOW3_RUNTIME_PHYSX_QUERIES_H
/* GOW3_PHYSX_QUERY_STATS=1 (dev build only): src/runtime_physx_queries.c, card tooling/physx-queries. */
#include <stddef.h>
#include <stdint.h>
#ifndef ABI
#define ABI __attribute__((sysv_abi))
#endif
/* Query kinds: 0 a PhysX scene query (lockReader), 1-4 the Blueprint path natives in src/physx_query_hook.h order. */
enum { PQ_KINDS = 5, PQ_MAX_DEPTH = 12 };
typedef ABI void (*PqExec)(void *context, void *stack, void *result);
/* Before the game runs: the image range frames are kept in, the CSV path (NULL: <user_dir>/logs/physx-queries/
 * physx-queries-<date-time>.csv). Registers the exit write with atexit. */
int runtime_physx_queries_start(uintptr_t image, uint64_t size, const char *user_dir, const char *build,
                                const char *file);
/* The entry stub's helper (System V, from guest code). */
ABI void runtime_physx_query_hit(uintptr_t return_address, uintptr_t rbp, uintptr_t caller_rsp, uint32_t kind);
/* The wrapper that counts and times native `kind` (1-4) and then calls `original`. */
PqExec runtime_physx_queries_wrap(unsigned kind, PqExec original);
/* The guest's flip submit: ends the current frame (sceVideoOutSubmitEopFlip). */
void runtime_physx_queries_flip(int64_t flip_arg);
/* The CSV and the run-log summary, once (exit, window close, crash). Later hits are not counted. */
void runtime_physx_queries_write(void);
unsigned runtime_physx_queries_depth(void);
const char *runtime_physx_queries_path(void);
#endif
