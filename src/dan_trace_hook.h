/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef MEDIEVIL_DAN_TRACE_HOOK_H
#define MEDIEVIL_DAN_TRACE_HOOK_H
#include <stdint.h>
#include <string.h>
#include "runtime_dan_trace.h"

/* MediEvil (CUSA11227) Dan state trace S1 (dev build, GOW3_DAN_TRACE=1; card tooling/dan-trace,
 * research/docs/study-dan-stuck-p19.md section 6). Data writes only:
 * - ten slots of UOBCharacterMovementComponent's vtable (0x4ec97e0 in both builds; the game's character movement
 *   component: Dan's and the NPCs') point at host wrappers (src/runtime_dan_trace.c) that call the original from the
 *   saved slot value and record only for Dan's component;
 * - the SetInvoluntaryMove native's FNameNativePtrPair exec pointer (0x4ece9d8 in both builds; name pointer at -8).
 * Fallback (iv) of ResolvePenetrationImpl is observed through fix B's site (src/depen_min_move_hook.h, adjust off
 * unless GOW3_DEPEN_MIN_MOVE=1). FWeakObjectPtr::Get (the call GetPenetrationAdjustment makes at +0x5f) resolves hit
 * actors. Each slot must hold base + the function the table names, whose first bytes (the same in both builds) match.
 * Image offsets (base 0 = an unrelocated image file). */
static const uint16_t medievil_dan_slot_offsets[DAN_SLOTS] = {
    0x320, 0x470, 0x478, 0x480, 0x490, 0x6c8, 0x838, 0x7f8, 0x708, 0x808
};
static const char *const medievil_dan_slot_names[DAN_SLOTS] = {
    "TickComponent", "MoveUpdatedComponentImpl", "GetPenetrationAdjustment", "ResolvePenetrationImpl",
    "SlideAlongSurface", "StepUp", "OnCharacterStuckInGeometry", "PhysWalking", "PhysFalling", "PhysFlying"
};
typedef struct {
    const char *build;
    uint32_t vtable;
    uint32_t function[DAN_SLOTS];
    uint32_t super_resolve;   /* UMovementComponent::ResolvePenetrationImpl (the character override calls it at +9) */
    uint32_t native_slot;     /* SetInvoluntaryMove's pair: the exec pointer */
    uint32_t native_exec;
    uint32_t weak_get;        /* FWeakObjectPtr::Get */
} MedievilDanTraceSites;
static const MedievilDanTraceSites medievil_dan_trace_builds[] = {
    {"01.00", 0x4ec97e0,
     {0x651830, 0x6519d0, 0x1e9f180, 0x1e9f300, 0x1e9f340, 0x1eac2a0, 0x1ea5480, 0x64f1f0, 0x6500a0, 0x651340},
     0x1ed8340, 0x4ece9d8, 0x65ebc0, 0xb255e0},
    {"01.02", 0x4ec97e0,
     {0x653b10, 0x653cb0, 0x1ea1e00, 0x1ea1f80, 0x1ea1fc0, 0x1eaef20, 0x1ea8100, 0x6514d0, 0x652380, 0x653620},
     0x1edafc0, 0x4ece9d8, 0x660ea0, 0xb28260},
};
enum { MEDIEVIL_DAN_TRACE_BUILDS = sizeof(medievil_dan_trace_builds) / sizeof(medievil_dan_trace_builds[0]) };
/* Each function's first bytes, identical in both builds (up to the first rip-relative displacement). */
static const unsigned char medievil_dan_head_tick[] = {
    0x55,0x48,0x89,0xe5,0x80,0xbf,0x50,0x07,0x00,0x00,0x00,0x0f,0x85,0xc0,0x00,0x00,0x00}; /* cmp byte [rdi+0x750] */
static const unsigned char medievil_dan_head_move[] = {
    0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x53,0x48,0x81,0xec,0xd8,0x02,0x00,0x00};
static const unsigned char medievil_dan_head_penadj[] = {
    0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56,0x53,0x48,0x83,0xec,0x18,0x48,0x89,0xf3,0x49,0x89,0xfe};
static const unsigned char medievil_dan_head_resolve[] = {
    0x55,0x48,0x89,0xe5,0x53,0x50,0x48,0x89,0xfb,0xe8};                   /* + rel32 to super_resolve */
static const unsigned char medievil_dan_head_slide[] = {
    0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x53,0x48,0x83,0xec,0x28};
static const unsigned char medievil_dan_head_stepup[] = {
    0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x53,0x48,0x83,0xe4,0xe0,0x48,0x81,0xec,0x20,0x04,
    0x00,0x00};
static const unsigned char medievil_dan_head_stuck[] = {
    0x55,0x48,0x89,0xe5,0x41,0x56,0x53,0xc5,0xf8,0x57,0xc0,0xc5,0xf8,0x2e,0x05};
static const unsigned char medievil_dan_head_walk[] = {
    0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x53,0x48,0x81,0xec,0xd8,0x02,0x00,0x00};
static const unsigned char medievil_dan_head_fall[] = {
    0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x53,0x48,0x83,0xe4,0xe0,0x48,0x81,0xec,0xc0,0x02,
    0x00,0x00};
static const unsigned char medievil_dan_head_fly[] = {
    0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56,0x41,0x54,0x53,0x48,0x83,0xe4,0xe0,0x48,0x81,0xec,0x40,0x01,0x00,0x00};
static const struct { const unsigned char *bytes; uint8_t length; } medievil_dan_heads[DAN_SLOTS] = {
    {medievil_dan_head_tick, sizeof(medievil_dan_head_tick)},
    {medievil_dan_head_move, sizeof(medievil_dan_head_move)},
    {medievil_dan_head_penadj, sizeof(medievil_dan_head_penadj)},
    {medievil_dan_head_resolve, sizeof(medievil_dan_head_resolve)},
    {medievil_dan_head_slide, sizeof(medievil_dan_head_slide)},
    {medievil_dan_head_stepup, sizeof(medievil_dan_head_stepup)},
    {medievil_dan_head_stuck, sizeof(medievil_dan_head_stuck)},
    {medievil_dan_head_walk, sizeof(medievil_dan_head_walk)},
    {medievil_dan_head_fall, sizeof(medievil_dan_head_fall)},
    {medievil_dan_head_fly, sizeof(medievil_dan_head_fly)},
};
/* SetInvoluntaryMove's exec thunk: push rbp .. push rbx; sub rsp, 0x28; mov rax, [rip+...]. */
static const unsigned char medievil_dan_exec_head[] = {
    0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x53,0x48,0x83,0xec,0x28,0x48,0x8b,0x05};
/* FWeakObjectPtr::Get: push rbp; mov rbp, rsp; mov ecx, [rdi+4] (serial); test; je; mov edx, [rdi] (index) ... */
static const unsigned char medievil_dan_weak_head[] = {
    0x55,0x48,0x89,0xe5,0x8b,0x4f,0x04,0x85,0xc9,0x74,0x46,0x8b,0x17,0x31,0xc0,0x85,0xd2,0x78,0x4d};
enum { MEDIEVIL_DAN_WEAK_CALL = 0x5f }; /* GetPenetrationAdjustment + 0x5f: call FWeakObjectPtr::Get (Hit.Actor) */
static const char medievil_dan_native_name[] = "SetInvoluntaryMove";

enum {
    MEDIEVIL_DAN_MATCH = 0, MEDIEVIL_DAN_OUTSIDE, MEDIEVIL_DAN_SLOT_DIFFERS, MEDIEVIL_DAN_FUNCTION_DIFFERS,
    MEDIEVIL_DAN_NATIVE_DIFFERS, MEDIEVIL_DAN_WEAK_DIFFERS
};
static const char *const medievil_dan_reasons[] = {
    "matches", "image too small", "a movement vtable slot differs", "a wrapped function's bytes differ",
    "the SetInvoluntaryMove native slot differs", "FWeakObjectPtr::Get differs"
};
static inline uint64_t medievil_dan_u64(const unsigned char *p) {
    uint64_t v;
    memcpy(&v, p, 8);
    return v;
}
/* *slot (may be NULL) gets the first slot that differs (DAN_SLOTS: none). base: the image's address (0 for a file). */
static inline int medievil_dan_trace_check(const unsigned char *image, uint64_t size, uintptr_t base,
                                           const MedievilDanTraceSites *s, unsigned *slot) {
    if (slot) *slot = DAN_SLOTS;
    if (size < (uint64_t)s->vtable + 0x840 || size < (uint64_t)s->native_slot + 8 || s->native_slot < 8 ||
        size < (uint64_t)s->native_exec + sizeof(medievil_dan_exec_head) ||
        size < (uint64_t)s->weak_get + sizeof(medievil_dan_weak_head) ||
        size < (uint64_t)s->function[DAN_SLOT_PENADJ] + MEDIEVIL_DAN_WEAK_CALL + 5)
        return MEDIEVIL_DAN_OUTSIDE;
    for (unsigned i = 0; i < DAN_SLOTS; ++i) {
        if (size < (uint64_t)s->function[i] + medievil_dan_heads[i].length + 4) return MEDIEVIL_DAN_OUTSIDE;
        if (medievil_dan_u64(image + s->vtable + medievil_dan_slot_offsets[i]) != (uint64_t)base + s->function[i]) {
            if (slot) *slot = i;
            return MEDIEVIL_DAN_SLOT_DIFFERS;
        }
        if (memcmp(image + s->function[i], medievil_dan_heads[i].bytes, medievil_dan_heads[i].length)) {
            if (slot) *slot = i;
            return MEDIEVIL_DAN_FUNCTION_DIFFERS;
        }
    }
    int32_t rel;
    memcpy(&rel, image + s->function[DAN_SLOT_RESOLVE] + sizeof(medievil_dan_head_resolve), 4);
    if ((int64_t)s->function[DAN_SLOT_RESOLVE] + (int64_t)sizeof(medievil_dan_head_resolve) + 4 + rel !=
        (int64_t)s->super_resolve) {
        if (slot) *slot = DAN_SLOT_RESOLVE;
        return MEDIEVIL_DAN_FUNCTION_DIFFERS;
    }
    const uint64_t exec = medievil_dan_u64(image + s->native_slot), text = medievil_dan_u64(image + s->native_slot - 8);
    if (exec != (uint64_t)base + s->native_exec || text < (uint64_t)base ||
        text - base + sizeof(medievil_dan_native_name) > size ||
        memcmp(image + (text - base), medievil_dan_native_name, sizeof(medievil_dan_native_name)) ||
        memcmp(image + s->native_exec, medievil_dan_exec_head, sizeof(medievil_dan_exec_head)))
        return MEDIEVIL_DAN_NATIVE_DIFFERS;
    const uint32_t call = s->function[DAN_SLOT_PENADJ] + MEDIEVIL_DAN_WEAK_CALL;
    memcpy(&rel, image + call + 1, 4);
    if (image[call] != 0xe8 || (int64_t)call + 5 + rel != (int64_t)s->weak_get ||
        memcmp(image + s->weak_get, medievil_dan_weak_head, sizeof(medievil_dan_weak_head)))
        return MEDIEVIL_DAN_WEAK_DIFFERS;
    return MEDIEVIL_DAN_MATCH;
}
static inline const MedievilDanTraceSites *medievil_dan_trace_find(const unsigned char *image, uint64_t size,
                                                                   uintptr_t base,
                                                                   int reasons[MEDIEVIL_DAN_TRACE_BUILDS],
                                                                   unsigned slots[MEDIEVIL_DAN_TRACE_BUILDS]) {
    const MedievilDanTraceSites *found = NULL;
    for (unsigned b = 0; b < MEDIEVIL_DAN_TRACE_BUILDS; ++b) {
        unsigned slot;
        const int r = medievil_dan_trace_check(image, size, base, &medievil_dan_trace_builds[b], &slot);
        if (reasons) reasons[b] = r;
        if (slots) slots[b] = slot;
        if (r == MEDIEVIL_DAN_MATCH && !found) found = &medievil_dan_trace_builds[b];
    }
    return found;
}
#endif
