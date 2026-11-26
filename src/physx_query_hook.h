/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef MEDIEVIL_PHYSX_QUERY_HOOK_H
#define MEDIEVIL_PHYSX_QUERY_HOOK_H
#include <stdint.h>
#include <string.h>

/* MediEvil (CUSA11227) PhysX / AI query stats (dev build, GOW3_PHYSX_QUERY_STATS=1; card tooling/physx-queries,
 * research/docs/study-physics-ai-tick.md 1.1 and 2.2):
 * - PhysX shdfnd::ReadWriteLock::lockReader (`mutex.lock(); atomicIncrement(readerCounter); mutex.unlock()`):
 *   NpScene's read lock takes it once per outermost scene read, i.e. once per scene query (sweep, overlap,
 *   raycast). Its entry `push rbp; mov rbp, rsp; push rbx` (5 bytes) becomes a jump to an entry stub, which calls
 *   the counter with the return address and the caller's rbp, then replays those bytes and jumps back.
 * - The Blueprint natives that build AI paths, wrapped through their FNameNativePtrPair slots (read when the
 *   classes register their natives, after this): UNavigationSystemV1::FindPathToLocationSynchronously /
 *   FindPathToActorSynchronously (both reach the A* impl, 01.02 0x2ca48c0), AAIController::MoveToLocation /
 *   MoveToActor. Every caller of those impls is one of these thunks (static call graph, 01.02).
 * Image offsets per game build (01.00 mapped from 01.02 by a masked byte search, one match; the native slots by
 * their name strings); the build whose signatures all match is used. */
enum { MEDIEVIL_PHYSX_NATIVES = 4 };
typedef struct {
    const char *build;
    uint32_t lock_reader, lock_reader_atomic;        /* lockReader; its atomicIncrement (call at +0x1b) */
    uint32_t slot[MEDIEVIL_PHYSX_NATIVES];           /* exec pointer of each pair (the name pointer is at -8) */
    uint32_t exec[MEDIEVIL_PHYSX_NATIVES];
} MedievilPhysxQuerySites;
/* Native order: the query kinds 1-4 of runtime_physx_queries.c. */
static const char *const medievil_physx_native_names[MEDIEVIL_PHYSX_NATIVES] = {
    "FindPathToLocationSynchronously", "FindPathToActorSynchronously", "MoveToLocation", "MoveToActor"
};
static const MedievilPhysxQuerySites medievil_physx_query_builds[] = {
    {"01.00", 0x3199c00, 0x3199920, {0x5308528, 0x5308518, 0x5336ee8, 0x5336ed8},
     {0x2d38720, 0x2d384d0, 0x2e43870, 0x2e43580}},
    {"01.02", 0x319c9c0, 0x319c6e0, {0x5308aa8, 0x5308a98, 0x5337468, 0x5337458},
     {0x2d3b4e0, 0x2d3b290, 0x2e46630, 0x2e46340}},
};
/* lockReader, 0x31 bytes; rel32 at +0x10 (pthread_mutex_lock), +0x1c (atomicIncrement), +0x2d (tail jump to
 * pthread_mutex_unlock) skipped by the compare. */
static const unsigned char medievil_physx_lock_reader_bytes[0x31] = {
    0x55,0x48,0x89,0xe5,0x53,           /* push rbp; mov rbp, rsp; push rbx   (replayed by the stub) */
    0x50,0x48,0x89,0xfb,                /* push rax; mov rbx, rdi */
    0x48,0x8b,0x03,0x48,0x8b,0x38,      /* mov rax, [rbx]; mov rdi, [rax]     (the mutex) */
    0xe8,0,0,0,0,                       /* call pthread_mutex_lock */
    0x48,0x8b,0x3b,0x48,0x83,0xc7,0x08, /* mov rdi, [rbx]; add rdi, 8         (readerCounter) */
    0xe8,0,0,0,0,                       /* call atomicIncrement */
    0x48,0x8b,0x03,0x48,0x8b,0x38,0x48,0x83,0xc4,0x08,0x5b,0x5d,
    0xe9,0,0,0,0                        /* jmp pthread_mutex_unlock */
};
/* atomicIncrement: mov eax, 1; lock xadd [rdi], eax; inc eax; ret */
static const unsigned char medievil_physx_atomic_bytes[] = {
    0xb8,0x01,0x00,0x00,0x00,0xf0,0x0f,0xc1,0x07,0xff,0xc0,0xc3
};
enum { MEDIEVIL_PHYSX_LOCK_READER_PROLOGUE = 5 };
/* Exec thunk prologue shared by the four natives: push rbp; mov rbp, rsp; push r15; push r14. */
static const unsigned char medievil_physx_exec_head[] = {0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56};

static inline int medievil_physx_lock_reader_match(const unsigned char *image, uint64_t size,
                                                   const MedievilPhysxQuerySites *s) {
    const uint32_t at = s->lock_reader;
    if (size < (uint64_t)at + sizeof(medievil_physx_lock_reader_bytes) ||
        size < (uint64_t)s->lock_reader_atomic + sizeof(medievil_physx_atomic_bytes))
        return 0;
    for (size_t i = 0; i < sizeof(medievil_physx_lock_reader_bytes); ++i) {
        if (i == 0x10 || i == 0x1c || i == 0x2d) { i += 3; continue; }
        if (image[at + i] != medievil_physx_lock_reader_bytes[i]) return 0;
    }
    int32_t rel;
    memcpy(&rel, image + at + 0x1c, 4);
    return (int64_t)at + 0x20 + rel == (int64_t)s->lock_reader_atomic &&
           !memcmp(image + s->lock_reader_atomic, medievil_physx_atomic_bytes, sizeof(medievil_physx_atomic_bytes));
}
/* Native i: its slot holds base + exec (relocated), the name pointer before it base + the offset of its name, and
 * the thunk starts with the shared prologue. base: the image's address (0 for an unrelocated image file). */
static inline int medievil_physx_native_match(const unsigned char *image, uint64_t size, uintptr_t base,
                                              const MedievilPhysxQuerySites *s, unsigned i) {
    const char *name = medievil_physx_native_names[i];
    const size_t length = strlen(name) + 1;
    uint64_t exec, text;
    if (size < (uint64_t)s->slot[i] + 8 || s->slot[i] < 8 ||
        size < (uint64_t)s->exec[i] + sizeof(medievil_physx_exec_head))
        return 0;
    memcpy(&exec, image + s->slot[i], 8);
    memcpy(&text, image + s->slot[i] - 8, 8);
    if (exec != (uint64_t)base + s->exec[i] || text < (uint64_t)base || text - base + length > size) return 0;
    return !memcmp(image + (text - base), name, length) &&
           !memcmp(image + s->exec[i], medievil_physx_exec_head, sizeof(medievil_physx_exec_head));
}
/* The build whose lockReader and four native slots are all where its table says, or NULL. */
static inline const MedievilPhysxQuerySites *medievil_physx_query_find(const unsigned char *image, uint64_t size,
                                                                       uintptr_t base) {
    for (size_t b = 0; b < sizeof(medievil_physx_query_builds) / sizeof(medievil_physx_query_builds[0]); ++b) {
        const MedievilPhysxQuerySites *s = &medievil_physx_query_builds[b];
        int ok = medievil_physx_lock_reader_match(image, size, s);
        for (unsigned i = 0; ok && i < MEDIEVIL_PHYSX_NATIVES; ++i) ok = medievil_physx_native_match(image, size, base, s, i);
        if (ok) return s;
    }
    return NULL;
}

/* The entry stub: saves the argument registers, calls helper(return address, caller's rbp, caller's rsp after the
 * return, kind) (System V), restores them, runs the `prologue_length` bytes the entry jump replaced (position
 * independent: push / mov only) and jumps back to entry + prologue_length. rsp is 16-byte aligned at the helper
 * call (8 at entry, 6 pushes, 8 more). Returns the stub's length (at most MEDIEVIL_PHYSX_STUB_MAX). */
enum { MEDIEVIL_PHYSX_STUB_MAX = 96 };
static inline size_t medievil_physx_build_entry_stub(unsigned char *code, uintptr_t helper, uint32_t kind,
                                                     const unsigned char *prologue, size_t prologue_length,
                                                     uintptr_t resume) {
    static const unsigned char head[] = {
        0x57,0x56,0x52,0x51,                /* push rdi; push rsi; push rdx; push rcx */
        0x41,0x50,0x41,0x51,                /* push r8; push r9 */
        0x48,0x83,0xec,0x08,                /* sub rsp, 8 */
        0x48,0x8b,0x7c,0x24,0x38,           /* mov rdi, [rsp+0x38]   return address */
        0x48,0x89,0xee,                     /* mov rsi, rbp          the caller's frame */
        0x48,0x8d,0x54,0x24,0x40,           /* lea rdx, [rsp+0x40]   the caller's rsp after the return */
        0xb9,0,0,0,0,                       /* mov ecx, kind */
        0x48,0xb8,0,0,0,0,0,0,0,0,          /* movabs rax, helper */
        0xff,0xd0,                          /* call rax */
        0x48,0x83,0xc4,0x08,                /* add rsp, 8 */
        0x41,0x59,0x41,0x58,                /* pop r9; pop r8 */
        0x59,0x5a,0x5e,0x5f                 /* pop rcx; pop rdx; pop rsi; pop rdi */
    };
    static const unsigned char tail[] = {0xff,0x25,0,0,0,0}; /* jmp [rip+0]; the target follows */
    if (prologue_length > MEDIEVIL_PHYSX_STUB_MAX - sizeof(head) - sizeof(tail) - 8) return 0;
    size_t n = 0;
    memcpy(code, head, sizeof(head));
    memcpy(code + 26, &kind, 4);
    memcpy(code + 32, &helper, 8);
    n = sizeof(head);
    memcpy(code + n, prologue, prologue_length);
    n += prologue_length;
    memcpy(code + n, tail, sizeof(tail));
    n += sizeof(tail);
    memcpy(code + n, &resume, 8);
    return n + 8;
}
#endif
