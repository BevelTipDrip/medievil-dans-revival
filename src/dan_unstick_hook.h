/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef MEDIEVIL_DAN_UNSTICK_HOOK_H
#define MEDIEVIL_DAN_UNSTICK_HOOK_H
#include <stdint.h>
#include <string.h>

/* MediEvil (CUSA11227) Dan unstick safety net, GOW3_DAN_UNSTICK=1 (fix D; card ue4/dan-unstick,
 * research/docs/study-dan-stuck-p19.md section 9). Data writes only: two slots of UOBCharacterMovementComponent's
 * vtable (0x4ec97e0 in both builds) point at host wrappers (src/runtime_dan_unstick.c):
 *   +0x320 TickComponent             (after Dan's tick: the stuck decision, src/dan_unstick_logic.h)
 *   +0x470 MoveUpdatedComponentImpl  (each of Dan's moves classified: free / blocked at t = 0 / start-penetrating)
 * and calls, from the game thread between Dan's ticks, the engine's own functions the game uses for the same jobs:
 *   UMovementComponent::OverlapTest (vtable +0x468), as ResolvePenetrationImpl's branch (i) calls it: the channel from
 *     UpdatedPrimitive vtable +0x4d0 (GetCollisionObjectType), the shape from +0x708 (GetCollisionShape(inflation)),
 *     IgnoreActor = UpdatedComponent +0xe0; the free-spot test.
 *   UPrimitiveComponent::MoveComponentImpl through Dan's UpdatedComponent's vtable (+0x470), no sweep,
 *     ETeleportType::TeleportPhysics: the move, as UOB's MoveUpdatedComponentImpl does when no custom collider is
 *     registered. (Not the CMC's MoveUpdatedComponent: the game's custom-collider version drops non-sweep moves; that is
 *     why ResolvePenetrationImpl's branch (i) never moves Dan.)
 *   UCharacterMovementComponent::SetMovementMode (vtable +0x588; (this, mode, custom mode)): MOVE_Falling for stage 2.
 * Checked per build: the four slots hold base + the named functions (slots +0x320 / +0x470 may already hold the dev
 * build's Dan trace wrappers: the caller passes them as accepted), each function's first bytes (identical in both
 * builds up to their first rip-relative operand), ResolvePenetrationImpl's branch (i) block that shows the OverlapTest
 * call and its arguments, and UOB MoveUpdatedComponentImpl's no-collider path that calls the component's +0x470.
 * At run time Dan's UpdatedComponent's vtable +0x470 must hold MoveComponentImpl and the shape must be a capsule.
 * Image offsets (base 0 = an unrelocated image file). */
typedef struct {
    const char *build;
    uint32_t vtable;
    uint32_t tick;            /* UOB TickComponent (+0x320) */
    uint32_t move;            /* UOB MoveUpdatedComponentImpl (+0x470) */
    uint32_t overlap_test;    /* UMovementComponent::OverlapTest (+0x468) */
    uint32_t set_mode;        /* UCharacterMovementComponent::SetMovementMode (+0x588) */
    uint32_t move_component;  /* UPrimitiveComponent::MoveComponentImpl (component vtables +0x470) */
    uint32_t resolve;         /* UMovementComponent::ResolvePenetrationImpl */
} MedievilDusSites;
static const MedievilDusSites medievil_dus_builds[] = {
    {"01.00", 0x4ec97e0, 0x651830, 0x6519d0, 0x1ed7800, 0x1e99320, 0x1edf380, 0x1ed8340},
    {"01.02", 0x4ec97e0, 0x653b10, 0x653cb0, 0x1eda480, 0x1e9bfa0, 0x1ee2000, 0x1edafc0},
};
enum {
    MEDIEVIL_DUS_BUILDS = sizeof(medievil_dus_builds) / sizeof(medievil_dus_builds[0]),
    MEDIEVIL_DUS_SLOT_TICK = 0x320, MEDIEVIL_DUS_SLOT_MOVE = 0x470, MEDIEVIL_DUS_SLOT_OVERLAP = 0x468,
    MEDIEVIL_DUS_SLOT_SET_MODE = 0x588, MEDIEVIL_DUS_COMPONENT_MOVE = 0x470,
    MEDIEVIL_DUS_PRIM_CHANNEL = 0x4d0, MEDIEVIL_DUS_PRIM_SHAPE = 0x708,
    /* ResolvePenetrationImpl + 0xa3: branch (i)'s set-up up to the cvar load, then (+0xb9) the rest up to the test */
    MEDIEVIL_DUS_RESOLVE_A = 0xa3, MEDIEVIL_DUS_RESOLVE_B = 0xb9,
    /* UOB MoveUpdatedComponentImpl + 0x490: the no-collider path (UpdatedComponent->MoveComponent, vtable +0x470) */
    MEDIEVIL_DUS_MOVE_FALLBACK = 0x490
};
static const unsigned char medievil_dus_head_tick[] = {
    0x55,0x48,0x89,0xe5,0x80,0xbf,0x50,0x07,0x00,0x00,0x00,0x0f,0x85,0xc0,0x00,0x00,0x00};
static const unsigned char medievil_dus_head_move[] = {
    0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x53,0x48,0x81,0xec,0xd8,0x02,0x00,0x00};
/* OverlapTest: push rbp .. push rbx; sub rsp, 0xb8; mov rax, [rip+...] (stack guard). */
static const unsigned char medievil_dus_head_overlap[] = {
    0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x53,0x48,0x81,0xec,0xb8,0x00,0x00,0x00,0x48,0x8b,0x05};
/* SetMovementMode: push rbp .. push rbx; push rax; mov ebx, esi; mov r14d, edx; mov r15, rdi; cmp ebx, 6 (MOVE_Custom). */
static const unsigned char medievil_dus_head_set_mode[] = {
    0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x53,0x50,0x89,0xf3,0x41,0x89,0xd6,0x49,0x89,0xff,
    0x83,0xfb,0x06};
/* MoveComponentImpl: push rbp .. push rbx; sub rsp, 0x298; mov r14, [rip+...]. */
static const unsigned char medievil_dus_head_move_component[] = {
    0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x53,0x48,0x81,0xec,0x98,0x02,0x00,0x00,0x4c,0x8b,0x35};
/* Branch (i): Location = Hit.TraceStart + Adjustment; r14 = this->vtable[+0x468] (OverlapTest); ... */
static const unsigned char medievil_dus_resolve_a[] = {
    0xc5,0xfb,0x10,0x5b,0x40,               /* vmovsd xmm3, [rbx+0x40]      Hit.TraceStart.xy */
    0xc5,0xf2,0x58,0x4b,0x48,               /* vaddss xmm1, xmm1, [rbx+0x48] */
    0x49,0x8b,0x45,0x00                     /* mov rax, [r13]               this->vtable */
};                                          /* (vmovss xmm2, [rip+...]: p.PenetrationOverlapCheckInflation) */
static const unsigned char medievil_dus_resolve_b[] = {
    0x48,0x89,0x5c,0x24,0x18, 0xc5,0xe0,0x58,0xc0,
    0x4c,0x8b,0xb0,0x68,0x04,0x00,0x00,     /* mov r14, [rax+0x468]         OverlapTest */
    0xc5,0xfa,0x11,0x54,0x24,0x10, 0xc5,0xf8,0x13,0x84,0x24,0xc0,0x00,0x00,0x00,
    0xc5,0xfa,0x11,0x8c,0x24,0xc8,0x00,0x00,0x00,
    0x48,0x8b,0x07, 0xff,0x90,0xd0,0x04,0x00,0x00, /* UpdatedPrimitive->GetCollisionObjectType() (+0x4d0) */
    0x49,0x8b,0xbd,0xf8,0x00,0x00,0x00, 0x89,0xc3, 0xc5,0xfa,0x10,0x44,0x24,0x10,
    0x48,0x8b,0x07, 0xff,0x90,0x08,0x07,0x00,0x00, /* UpdatedPrimitive->GetCollisionShape(inflation) (+0x708) */
    0x48,0x8d,0xb4,0x24,0xc0,0x00,0x00,0x00,       /* rsi = &Location */
    0x4c,0x8d,0x44,0x24,0x20, 0x4c,0x89,0xef, 0x4c,0x89,0xfa, 0x89,0xd9, 0x4d,0x89,0xe1, /* r8 = &shape, rdi = this,
                                                     rdx = rotation, ecx = channel, r9 = IgnoreActor (comp +0xe0) */
    0x48,0x89,0x44,0x24,0x20, 0xc5,0xf8,0x13,0x44,0x24,0x28, /* shape = rax (type, radius) : xmm0 (half-height, -) */
    0x41,0xff,0xd6, 0x84,0xc0                      /* call r14; test al, al */
};
/* UOB MoveUpdatedComponentImpl without custom colliders: UpdatedComponent->MoveComponentImpl(Delta, Rot, bSweep,
 * OutHit, MoveComponentFlags (+0x100), Teleport (stack)) through the component's vtable +0x470. */
static const unsigned char medievil_dus_move_fallback[] = {
    0x49,0x8b,0xbf,0xf0,0x00,0x00,0x00, 0x45,0x8b,0x8f,0x00,0x01,0x00,0x00, 0x4c,0x8b,0x17, 0x48,0x83,0xec,0x08,
    0x0f,0xb6,0x85,0x44,0xfd,0xff,0xff, 0x48,0x8b,0x95,0x30,0xfd,0xff,0xff, 0x4c,0x8b,0x85,0x38,0xfd,0xff,0xff,
    0x0f,0xb6,0x8d,0x48,0xfd,0xff,0xff, 0x48,0x8d,0xb5,0xe0,0xfe,0xff,0xff, 0x50,
    0x41,0xff,0x92,0x70,0x04,0x00,0x00,     /* call [r10+0x470] */
    0x48,0x83,0xc4,0x10
};
enum {
    MEDIEVIL_DUS_MATCH = 0, MEDIEVIL_DUS_OUTSIDE, MEDIEVIL_DUS_SLOT_DIFFERS, MEDIEVIL_DUS_FUNCTION_DIFFERS,
    MEDIEVIL_DUS_RESOLVE_DIFFERS, MEDIEVIL_DUS_FALLBACK_DIFFERS
};
static const char *const medievil_dus_reasons[] = {
    "matches", "image too small", "a movement vtable slot differs", "a called function's bytes differ",
    "ResolvePenetrationImpl's branch (i) differs", "MoveUpdatedComponentImpl's no-collider path differs"
};
static inline uint64_t medievil_dus_u64(const unsigned char *p) {
    uint64_t v;
    memcpy(&v, p, 8);
    return v;
}
/* base: the image's address (0 for a file). accept_tick / accept_move: another value slots +0x320 / +0x470 may hold
 * (the Dan trace's wrappers when it was installed first; 0: none). */
static inline int medievil_dus_check(const unsigned char *image, uint64_t size, uintptr_t base, const MedievilDusSites *s,
                                     uint64_t accept_tick, uint64_t accept_move) {
    const uint32_t functions[] = {s->tick, s->move, s->overlap_test, s->set_mode, s->move_component, s->resolve};
    for (unsigned i = 0; i < sizeof(functions) / sizeof(functions[0]); ++i)
        if (size < (uint64_t)functions[i] + 0x600) return MEDIEVIL_DUS_OUTSIDE;
    if (size < (uint64_t)s->vtable + MEDIEVIL_DUS_SLOT_SET_MODE + 8) return MEDIEVIL_DUS_OUTSIDE;
    const uint64_t tick = medievil_dus_u64(image + s->vtable + MEDIEVIL_DUS_SLOT_TICK);
    const uint64_t move = medievil_dus_u64(image + s->vtable + MEDIEVIL_DUS_SLOT_MOVE);
    if ((tick != (uint64_t)base + s->tick && (!accept_tick || tick != accept_tick)) ||
        (move != (uint64_t)base + s->move && (!accept_move || move != accept_move)) ||
        medievil_dus_u64(image + s->vtable + MEDIEVIL_DUS_SLOT_OVERLAP) != (uint64_t)base + s->overlap_test ||
        medievil_dus_u64(image + s->vtable + MEDIEVIL_DUS_SLOT_SET_MODE) != (uint64_t)base + s->set_mode)
        return MEDIEVIL_DUS_SLOT_DIFFERS;
    if (memcmp(image + s->tick, medievil_dus_head_tick, sizeof(medievil_dus_head_tick)) ||
        memcmp(image + s->move, medievil_dus_head_move, sizeof(medievil_dus_head_move)) ||
        memcmp(image + s->overlap_test, medievil_dus_head_overlap, sizeof(medievil_dus_head_overlap)) ||
        memcmp(image + s->set_mode, medievil_dus_head_set_mode, sizeof(medievil_dus_head_set_mode)) ||
        memcmp(image + s->move_component, medievil_dus_head_move_component, sizeof(medievil_dus_head_move_component)))
        return MEDIEVIL_DUS_FUNCTION_DIFFERS;
    if (memcmp(image + s->resolve + MEDIEVIL_DUS_RESOLVE_A, medievil_dus_resolve_a, sizeof(medievil_dus_resolve_a)) ||
        memcmp(image + s->resolve + MEDIEVIL_DUS_RESOLVE_B, medievil_dus_resolve_b, sizeof(medievil_dus_resolve_b)))
        return MEDIEVIL_DUS_RESOLVE_DIFFERS;
    if (memcmp(image + s->move + MEDIEVIL_DUS_MOVE_FALLBACK, medievil_dus_move_fallback, sizeof(medievil_dus_move_fallback)))
        return MEDIEVIL_DUS_FALLBACK_DIFFERS;
    return MEDIEVIL_DUS_MATCH;
}
static inline const MedievilDusSites *medievil_dus_find(const unsigned char *image, uint64_t size, uintptr_t base,
                                                        uint64_t accept_tick, uint64_t accept_move,
                                                        int reasons[MEDIEVIL_DUS_BUILDS]) {
    const MedievilDusSites *found = NULL;
    for (unsigned b = 0; b < MEDIEVIL_DUS_BUILDS; ++b) {
        const int r = medievil_dus_check(image, size, base, &medievil_dus_builds[b], accept_tick, accept_move);
        if (reasons) reasons[b] = r;
        if (r == MEDIEVIL_DUS_MATCH && !found) found = &medievil_dus_builds[b];
    }
    return found;
}
#endif
