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
 * - ReadWriteLock::unlockReader (`atomicDecrement(readerCounter)`: `mov rdi, [rdi]; add rdi, 8; jmp
 *   atomicDecrement`) the same way, replaying its first 7 bytes: the time from a thread's outermost lockReader to
 *   its matching unlockReader is the query's time (the scene mutex wait included).
 * - Blueprint natives wrapped through their FNameNativePtrPair slots (read when the classes register their natives,
 *   after this): the AI path natives UNavigationSystemV1::FindPathToLocationSynchronously / FindPathToActorSynchronously
 *   (both reach the A* impl, 01.02 0x2ca48c0), AAIController::MoveToLocation / MoveToActor (every caller of those
 *   impls is one of these thunks, static call graph, 01.02), and the event natives: Wwise posts (UAkComponent,
 *   UAkGameplayStatics, the game's *WithMotion library), UGameplayStatics sounds, emitter and decal spawns.
 * Image offsets per game build (01.00 mapped from 01.02 by a masked byte search, one match; the native slots by
 * their name strings); the build whose signatures all match is used. */
enum { MEDIEVIL_PHYSX_PATH_NATIVES = 4, MEDIEVIL_PHYSX_NATIVES = 34 };
typedef struct {
    const char *build;
    uint32_t lock_reader, lock_reader_atomic;        /* lockReader; its atomicIncrement (call at +0x1b) */
    uint32_t unlock_reader, unlock_reader_atomic;    /* unlockReader; its atomicDecrement (tail jump at +7) */
    uint32_t slot[MEDIEVIL_PHYSX_NATIVES];           /* exec pointer of each pair (the name pointer is at -8) */
    uint32_t exec[MEDIEVIL_PHYSX_NATIVES];
} MedievilPhysxQuerySites;
/* Native i: its name in the pair, the class it belongs to (for the CSV; the pairs of one class are one array) and
 * the query kind it counts as (runtime_physx_queries.h: 1-4 the path natives, 5 sound post, 6 emitter spawn,
 * 7 decal spawn). */
typedef struct { const char *name, *owner; uint8_t kind; } MedievilPhysxNative;
static const MedievilPhysxNative medievil_physx_natives[MEDIEVIL_PHYSX_NATIVES] = {
    {"FindPathToLocationSynchronously", "NavigationSystemV1", 1},
    {"FindPathToActorSynchronously", "NavigationSystemV1", 2},
    {"MoveToLocation", "AIController", 3},
    {"MoveToActor", "AIController", 4},
    {"PostAkEvent", "AkComponent", 5},
    {"PostAkEventAndWaitForEnd", "AkComponent", 5},
    {"PostAkEventByName", "AkComponent", 5},
    {"PostAssociatedAkEvent", "AkComponent", 5},
    {"PostAssociatedAkEventAndWaitForEnd", "AkComponent", 5},
    {"PostTrigger", "AkComponent", 5},
    {"PostAndWaitForEndOfEvent", "AkGameplayStatics", 5},
    {"PostEvent", "AkGameplayStatics", 5},
    {"PostEventAtLocation", "AkGameplayStatics", 5},
    {"PostEventAtLocationByName", "AkGameplayStatics", 5},
    {"PostEventAttached", "AkGameplayStatics", 5},
    {"PostEventByName", "AkGameplayStatics", 5},
    {"PostTrigger", "AkGameplayStatics", 5},
    /* The game's Wwise + force feedback library (natives next to AkLoadBankSync / ResolveForceFeedbackEffect). */
    {"PostAkEventAndWaitForEndWithMotion", "WithMotion", 5},
    {"PostAkEventWithMotion", "WithMotion", 5},
    {"PostAndWaitForEndOfEventWithMotion", "WithMotion", 5},
    {"PostAssociatedAkEventAndWaitForEndWithMotion", "WithMotion", 5},
    {"PostAssociatedAkEventWithMotion", "WithMotion", 5},
    {"PostEventAtLocationWithMotion", "WithMotion", 5},
    {"PostEventAttachedWithMotion", "WithMotion", 5},
    {"PostEventWithMotion", "WithMotion", 5},
    {"PlaySound2D", "GameplayStatics", 5},
    {"PlaySoundAtLocation", "GameplayStatics", 5},
    {"SpawnSound2D", "GameplayStatics", 5},
    {"SpawnSoundAtLocation", "GameplayStatics", 5},
    {"SpawnSoundAttached", "GameplayStatics", 5},
    {"SpawnEmitterAtLocation", "GameplayStatics", 6},
    {"SpawnEmitterAttached", "GameplayStatics", 6},
    {"SpawnDecalAtLocation", "GameplayStatics", 7},
    {"SpawnDecalAttached", "GameplayStatics", 7},
};
static const MedievilPhysxQuerySites medievil_physx_query_builds[] = {
    {"01.00", 0x3199c00, 0x3199920, 0x3199c70, 0x3199930,
     {0x5308528, 0x5308518, 0x5336ee8, 0x5336ed8,
      0x4eb6958, 0x4eb6968, 0x4eb6978, 0x4eb6988, 0x4eb6998, 0x4eb69a8,
      0x4eb80c8, 0x4eb80d8, 0x4eb80e8, 0x4eb80f8, 0x4eb8108, 0x4eb8118, 0x4eb8128,
      0x4ed3f38, 0x4ed3f48, 0x4ed3f58, 0x4ed3f68, 0x4ed3f78, 0x4ed3f88, 0x4ed3f98, 0x4ed3fa8,
      0x519f978, 0x519f988, 0x519fb68, 0x519fb78, 0x519fb88, 0x519fb18, 0x519fb28, 0x519fac8, 0x519fad8},
     {0x2d38720, 0x2d384d0, 0x2e43870, 0x2e43580,
      0x613c00, 0x613dc0, 0x613f20, 0x613fd0, 0x6140f0, 0x6141b0,
      0x615e00, 0x616040, 0x6162f0, 0x6164f0, 0x616680, 0x6168c0, 0x616a00,
      0x6674b0, 0x667660, 0x667870, 0x667ab0, 0x667bb0, 0x667d20, 0x667f20, 0x668160,
      0x290f5d0, 0x290f870, 0x2913440, 0x2913760, 0x2913b10, 0x2912580, 0x2912820, 0x29114d0, 0x2911710}},
    {"01.02", 0x319c9c0, 0x319c6e0, 0x319ca30, 0x319c6f0,
     {0x5308aa8, 0x5308a98, 0x5337468, 0x5337458,
      0x4eb6958, 0x4eb6968, 0x4eb6978, 0x4eb6988, 0x4eb6998, 0x4eb69a8,
      0x4eb80c8, 0x4eb80d8, 0x4eb80e8, 0x4eb80f8, 0x4eb8108, 0x4eb8118, 0x4eb8128,
      0x4ed44b8, 0x4ed44c8, 0x4ed44d8, 0x4ed44e8, 0x4ed44f8, 0x4ed4508, 0x4ed4518, 0x4ed4528,
      0x519fef8, 0x519ff08, 0x51a00e8, 0x51a00f8, 0x51a0108, 0x51a0098, 0x51a00a8, 0x51a0048, 0x51a0058},
     {0x2d3b4e0, 0x2d3b290, 0x2e46630, 0x2e46340,
      0x613a10, 0x613bd0, 0x613d30, 0x613de0, 0x613f00, 0x613fc0,
      0x615c10, 0x615e50, 0x616100, 0x616300, 0x616490, 0x6166d0, 0x616810,
      0x669e10, 0x669fc0, 0x66a1d0, 0x66a410, 0x66a510, 0x66a680, 0x66a880, 0x66aac0,
      0x2912390, 0x2912630, 0x2916200, 0x2916520, 0x29168d0, 0x2915340, 0x29155e0, 0x2914290, 0x29144d0}},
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
/* unlockReader, 12 bytes: mov rdi, [rdi]; add rdi, 8 (replayed by the stub); jmp atomicDecrement (rel32 at +8,
 * checked by target). */
static const unsigned char medievil_physx_unlock_reader_bytes[12] = {
    0x48,0x8b,0x3f,0x48,0x83,0xc7,0x08,0xe9,0,0,0,0
};
/* atomicDecrement: mov eax, -1; lock xadd [rdi], eax; dec eax; ret */
static const unsigned char medievil_physx_atomic_decrement_bytes[] = {
    0xb8,0xff,0xff,0xff,0xff,0xf0,0x0f,0xc1,0x07,0xff,0xc8,0xc3
};
enum { MEDIEVIL_PHYSX_LOCK_READER_PROLOGUE = 5, MEDIEVIL_PHYSX_UNLOCK_READER_PROLOGUE = 7 };
/* Exec thunk prologue: push rbp; mov rbp, rsp (every native here; most go on with push r15 / push r14). */
static const unsigned char medievil_physx_exec_head[] = {0x55,0x48,0x89,0xe5};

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
static inline int medievil_physx_unlock_reader_match(const unsigned char *image, uint64_t size,
                                                     const MedievilPhysxQuerySites *s) {
    const uint32_t at = s->unlock_reader;
    if (size < (uint64_t)at + sizeof(medievil_physx_unlock_reader_bytes) ||
        size < (uint64_t)s->unlock_reader_atomic + sizeof(medievil_physx_atomic_decrement_bytes))
        return 0;
    if (memcmp(image + at, medievil_physx_unlock_reader_bytes, 8)) return 0;
    int32_t rel;
    memcpy(&rel, image + at + 8, 4);
    return (int64_t)at + 12 + rel == (int64_t)s->unlock_reader_atomic &&
           !memcmp(image + s->unlock_reader_atomic, medievil_physx_atomic_decrement_bytes,
                   sizeof(medievil_physx_atomic_decrement_bytes));
}
/* Native i: its slot holds base + exec (relocated) or a pointer outside the image (a port wrapper installed
 * earlier: PostEventAtLocationWithMotion's, pc-settings-entry, src/pc_settings_hook.h; the stats then wrap that
 * wrapper), the name pointer before it base + the offset of its name, and the thunk starts with the prologue.
 * base: the image's address (0 for an unrelocated image file). */
static inline int medievil_physx_native_match(const unsigned char *image, uint64_t size, uintptr_t base,
                                              const MedievilPhysxQuerySites *s, unsigned i) {
    const char *name = medievil_physx_natives[i].name;
    const size_t length = strlen(name) + 1;
    uint64_t exec, text;
    if (size < (uint64_t)s->slot[i] + 8 || s->slot[i] < 8 ||
        size < (uint64_t)s->exec[i] + sizeof(medievil_physx_exec_head))
        return 0;
    memcpy(&exec, image + s->slot[i], 8);
    memcpy(&text, image + s->slot[i] - 8, 8);
    if ((exec != (uint64_t)base + s->exec[i] && exec - base < size) || text < (uint64_t)base ||
        text - base + length > size)
        return 0;
    return !memcmp(image + (text - base), name, length) &&
           !memcmp(image + s->exec[i], medievil_physx_exec_head, sizeof(medievil_physx_exec_head));
}
/* The build whose lockReader, unlockReader and native slots are all where its table says, or NULL. */
static inline const MedievilPhysxQuerySites *medievil_physx_query_find(const unsigned char *image, uint64_t size,
                                                                       uintptr_t base) {
    for (size_t b = 0; b < sizeof(medievil_physx_query_builds) / sizeof(medievil_physx_query_builds[0]); ++b) {
        const MedievilPhysxQuerySites *s = &medievil_physx_query_builds[b];
        int ok = medievil_physx_lock_reader_match(image, size, s) && medievil_physx_unlock_reader_match(image, size, s);
        for (unsigned i = 0; ok && i < MEDIEVIL_PHYSX_NATIVES; ++i) ok = medievil_physx_native_match(image, size, base, s, i);
        if (ok) return s;
    }
    return NULL;
}

/* The entry stub: saves the argument registers, calls helper(return address, caller's rbp, caller's rsp after the
 * return, kind) (System V), restores them, runs the `prologue_length` bytes the entry jump replaced (position
 * independent: push / mov / add only) and jumps back to entry + prologue_length. rsp is 16-byte aligned at the
 * helper call (8 at entry, 6 pushes, 8 more). Returns the stub's length (at most MEDIEVIL_PHYSX_STUB_MAX). */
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
