/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef MEDIEVIL_DAN_MIN_STEP_HOOK_H
#define MEDIEVIL_DAN_MIN_STEP_HOOK_H
#include <stdint.h>
#include <string.h>

/* MediEvil (CUSA11227) Dan's 30 FPS minimum steps, GOW3_DAN_MIN_STEP (fix (b); card ue4/dan-min-step,
 * research/docs/study-dan-stuck-p19.md section 11). Two kinds of change, both builds, checked here:
 * - Data writes: six slots of UOBCharacterMovementComponent's vtable (0x4ec97e0 in both builds) point at host
 *   wrappers (src/runtime_dan_min_step.c): +0x320 TickComponent (Dan found, the tick's dt), +0x470
 *   MoveUpdatedComponentImpl (the stand-off context of each of Dan's moves), +0x480 the character
 *   ResolvePenetrationImpl (its MTD sweeps keep the stock stand-off), +0x6c8 StepUp (b1: the forward probe),
 *   +0x7f8 UOB PhysWalking (the velocity a walking tick starts with), +0x830 MoveAlongFloor (b3: the move from rest;
 *   b1's debt). PhysWalking calls MoveAlongFloor through the vtable (`call [rax+0x830]`, walk + 0x571) and keeps
 *   CalcVelocity's velocity when bJustTeleported (+0x3b3 bit 5) is set after it (`test byte [rbx+0x3b3], 0x20`,
 *   walk + 0xb8a); MoveAlongFloor calls StepUp through the vtable (`mov rax, [rax+0x6c8]` + 0x29f, `call rax`
 *   + 0x2c8) and after a successful step-up ORs !bMaintainHorizontalGroundVelocity into bJustTeleported (+ 0x2d2).
 * - One code patch (b2): the game's copy of UPrimitiveComponent::MoveComponentImpl (Dan's custom-collider sweep,
 *   01.02 0x64d470, 01.00 0x64b190) pulls every hit back by PullBackHit's DesiredTimeBack = clamp(0.1, 0.1 / Dist,
 *   1 / Dist) + 0.001 (inlined: 1 / Dist by rsqrt + one Newton step, then the three cases), then a loop adds
 *   -DesiredTimeBack to each hit's Time, clamped to [0, 1]. The 0x7c-byte block that computes it (sweep + 0x59b)
 *   becomes: load DistSq, call a 15-byte stub (push rax; movabs rax, helper; call rax; pop rax; ret: al, the
 *   sweep's bHadBlockingHit, is live), reload the hits pointer, `cmp ebx, 8`, and jump into the block's own
 *   loops (vector at sweep + 0x96c, scalar at sweep + 0xa62); the rest of the block is int3. The helper returns
 *   -DesiredTimeBack computed exactly as the game does (same instructions) unless Dan's move asked for more. No
 *   jump enters the block except at its end (sweep + 0x617, the non-sweep path): a capstone scan of the whole sweep
 *   copy in both builds (study 11.1); the tests run the game's own block and loops, unpatched and patched.
 * Image offsets (base 0 = an unrelocated image file). Layout identical in both builds (rip displacements differ). */
typedef struct {
    const char *build;
    uint32_t vtable;
    uint32_t tick;     /* UOB TickComponent (+0x320) */
    uint32_t move;     /* UOB MoveUpdatedComponentImpl (+0x470) */
    uint32_t resolve;  /* UCharacterMovementComponent::ResolvePenetrationImpl (+0x480) */
    uint32_t stepup;   /* UCharacterMovementComponent::StepUp (+0x6c8) */
    uint32_t walk;     /* UOB PhysWalking (+0x7f8) */
    uint32_t along;    /* UCharacterMovementComponent::MoveAlongFloor (+0x830) */
    uint32_t sweep;    /* the game's MoveComponentImpl copy (the custom-collider sweep) */
} MedievilDmsSites;
static const MedievilDmsSites medievil_dms_builds[] = {
    {"01.00", 0x4ec97e0, 0x651830, 0x6519d0, 0x1e9f300, 0x1eac2a0, 0x64f1f0, 0x1ea5540, 0x64b190},
    {"01.02", 0x4ec97e0, 0x653b10, 0x653cb0, 0x1ea1f80, 0x1eaef20, 0x6514d0, 0x1ea81c0, 0x64d470},
};
enum {
    MEDIEVIL_DMS_BUILDS = sizeof(medievil_dms_builds) / sizeof(medievil_dms_builds[0]),
    MEDIEVIL_DMS_SLOT_TICK = 0x320, MEDIEVIL_DMS_SLOT_MOVE = 0x470, MEDIEVIL_DMS_SLOT_RESOLVE = 0x480,
    MEDIEVIL_DMS_SLOT_STEPUP = 0x6c8, MEDIEVIL_DMS_SLOT_WALK = 0x7f8, MEDIEVIL_DMS_SLOT_ALONG = 0x830,
    MEDIEVIL_DMS_VTABLE_BYTES = 0x838,
    MEDIEVIL_DMS_WALK_CALL = 0x571, MEDIEVIL_DMS_WALK_TELEPORTED = 0xb8a,
    MEDIEVIL_DMS_ALONG_LOAD = 0x29f, MEDIEVIL_DMS_ALONG_CALL = 0x2c8, MEDIEVIL_DMS_ALONG_AFTER = 0x2d2,
    /* the pull-back block in the sweep copy, and the places it jumps to / falls into */
    MEDIEVIL_DMS_PULL = 0x59b, MEDIEVIL_DMS_PULL_LENGTH = 0x7c, MEDIEVIL_DMS_PULL_BEFORE = 15,
    MEDIEVIL_DMS_PULL_VECTOR = 0x96c, MEDIEVIL_DMS_PULL_SCALAR = 0xa62, MEDIEVIL_DMS_PULL_AFTER = 0xd04,
    MEDIEVIL_DMS_STUB_LENGTH = 15
};
/* The six slots in the order of the wrappers (src/runtime_dan_min_step.h DMS_WRAP_*). */
static const unsigned medievil_dms_slots[6] = {
    MEDIEVIL_DMS_SLOT_TICK, MEDIEVIL_DMS_SLOT_MOVE, MEDIEVIL_DMS_SLOT_RESOLVE, MEDIEVIL_DMS_SLOT_STEPUP,
    MEDIEVIL_DMS_SLOT_WALK, MEDIEVIL_DMS_SLOT_ALONG
};
static inline uint32_t medievil_dms_function(const MedievilDmsSites *s, unsigned i) {
    const uint32_t f[6] = {s->tick, s->move, s->resolve, s->stepup, s->walk, s->along};
    return i < 6 ? f[i] : 0;
}
/* Function heads up to their first rip-relative operand (identical in both builds). */
static const unsigned char medievil_dms_head_tick[] = {0x55,0x48,0x89,0xe5,0x80,0xbf,0x50,0x07,0x00,0x00,0x00};
static const unsigned char medievil_dms_head_move[] = {
    0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x53,0x48,0x81,0xec,0xd8,0x02,0x00,0x00};
static const unsigned char medievil_dms_head_resolve[] = {0x55,0x48,0x89,0xe5,0x53,0x50,0x48,0x89,0xfb};
static const unsigned char medievil_dms_head_stepup[] = {
    0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x53,0x48,0x83,0xe4,0xe0,0x48,0x81,0xec,0x20,0x04,0x00,0x00};
static const unsigned char medievil_dms_head_walk[] = {
    0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x53,0x48,0x81,0xec,0xd8,0x02,0x00,0x00};
static const unsigned char medievil_dms_head_along[] = {
    0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x53,0x48,0x83,0xe4,0xe0,0x48,0x81,0xec,0x20,0x01,0x00,0x00};
static const unsigned char medievil_dms_head_sweep[] = {
    0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x53,0x48,0x83,0xe4,0xe0,0x48,0x81,0xec,0x60,0x02,0x00,0x00};
static const unsigned char medievil_dms_walk_call[] = {0xff,0x90,0x30,0x08,0x00,0x00};          /* call [rax+0x830] */
static const unsigned char medievil_dms_walk_teleported[] = {0xf6,0x83,0xb3,0x03,0x00,0x00,0x20}; /* test [rbx+0x3b3], 0x20 */
static const unsigned char medievil_dms_along_load[] = {0x48,0x8b,0x80,0xc8,0x06,0x00,0x00};     /* mov rax, [rax+0x6c8] */
static const unsigned char medievil_dms_along_call[] = {0xff,0xd0};                              /* call rax */
static const unsigned char medievil_dms_along_after[] = {                                        /* bJustTeleported |= */
    0x41,0x8b,0x85,0xb3,0x03,0x00,0x00,0xba,0x20,0x00,0x00,0x00,0x89,0xc1,0xc1,0xe1,0x05,0xc4,0xe2,0x70,0xf2,0xca,
    0x09,0xc1,0x41,0x89,0x8d,0xb3,0x03,0x00,0x00};
/* Before the block: mov ebx, [rsp+0x108] (Hits.Num()); test ebx, ebx; jle (none). */
static const unsigned char medievil_dms_pull_before[MEDIEVIL_DMS_PULL_BEFORE] = {
    0x8b,0x9c,0x24,0x08,0x01,0x00,0x00, 0x85,0xdb, 0x0f,0x8e,0x69,0x07,0x00,0x00};
/* The block; the five rip displacements (MEDIEVIL_DMS_PULL_RIP) are zero here, compared through the constants. */
static const unsigned char medievil_dms_pull_block[MEDIEVIL_DMS_PULL_LENGTH] = {
    0xc5,0xfa,0x10,0x8c,0x24,0xa0,0x00,0x00,0x00,          /* vmovss xmm1, [rsp+0xa0]      DistSq */
    0xc5,0xfa,0x10,0x15,0,0,0,0,                           /* vmovss xmm2, [rip]           0.1 */
    0x48,0x8b,0x94,0x24,0x00,0x01,0x00,0x00,               /* mov rdx, [rsp+0x100]         the hits */
    0xc5,0xf2,0x52,0xc1, 0xc5,0xf2,0x59,0xc8, 0xc5,0xf2,0x59,0xc8, /* vrsqrtss; x*r; *r */
    0xc5,0xf2,0x58,0x0d,0,0,0,0,                           /* vaddss xmm1, [rip]           -3 */
    0xc5,0xfa,0x59,0x05,0,0,0,0,                           /* vmulss xmm0, [rip]           -0.5 */
    0xc5,0xfa,0x59,0xc9, 0xc5,0xf8,0x2e,0xca, 0xc5,0xf2,0x59,0xc2, /* inv; ucomiss inv, 0.1; tenth = inv * 0.1 */
    0x0f,0x86,0x3b,0x03,0x00,0x00,                         /* jbe (Dist >= 10) */
    0xc5,0xfa,0x10,0x0d,0,0,0,0,                           /* vmovss xmm1, [rip]           -0.001 */
    0x83,0xfb,0x08, 0xc5,0xf2,0x5c,0xc8, 0xc5,0xea,0xc2,0xc0,0x01,
    0xc5,0xfa,0x10,0x15,0,0,0,0,                           /* vmovss xmm2, [rip]           -0.101 */
    0xc5,0xf8,0x54,0xc9, 0xc5,0xf8,0x55,0xc2, 0xc5,0xf8,0x56,0xc1,
    0x0f,0x83,0x5c,0x03,0x00,0x00,                         /* jae vector loop */
    0x31,0xc9, 0xe9,0x4b,0x04,0x00,0x00                    /* xor ecx, ecx; jmp scalar loop */
};
/* The rip displacements in the block (offset of the disp32, the instruction's end) and the constant each loads. */
static const struct { uint8_t disp, end; float value; } medievil_dms_pull_rip[5] = {
    {0x0d, 0x11, 0.1f}, {0x29, 0x2d, -3.0f}, {0x31, 0x35, -0.5f}, {0x4b, 0x4f, -0.001f}, {0x5f, 0x63, -0.101f}};
/* The loops' first bytes (rip displacements skipped: vector +4..+7, scalar +11..+14) and the scalar loop's body. */
static const unsigned char medievil_dms_pull_vector[] = {
    0xc5,0xfc,0x28,0x15,0,0,0,0, 0x89,0xd9, 0xc4,0xe3,0x79,0x04,0xc8,0x00, 0x48,0x8d,0xba,0xc0,0x03,0x00,0x00};
static const unsigned char medievil_dms_pull_scalar[] = {
    0x48,0x69,0xf1,0x88,0x00,0x00,0x00, 0xc5,0xfa,0x10,0x0d,0,0,0,0, 0xc5,0xe8,0x57,0xd2, 0x48,0x8d,0x54,0x32,0x08,
    0x48,0x89,0xde, 0x48,0x29,0xce, 0xc5,0xfa,0x58,0x1a, 0xc5,0xe2,0x5d,0xd9, 0xc5,0xe2,0x5f,0xda, 0xc5,0xfa,0x11,0x1a};
static const unsigned char medievil_dms_pull_after[] = {0x84,0xc0,0x74,0x64}; /* test al, al (bHadBlockingHit) */

enum {
    MEDIEVIL_DMS_MATCH = 0, MEDIEVIL_DMS_OUTSIDE, MEDIEVIL_DMS_SLOT_DIFFERS, MEDIEVIL_DMS_FUNCTION_DIFFERS,
    MEDIEVIL_DMS_CALLS_DIFFER, MEDIEVIL_DMS_PULL_DIFFERS
};
static const char *const medievil_dms_reasons[] = {
    "matches", "image too small", "a movement vtable slot differs", "a function's first bytes differ",
    "PhysWalking's / MoveAlongFloor's calls differ", "the sweep's pull-back block differs"
};
static inline uint64_t medievil_dms_u64(const unsigned char *p) {
    uint64_t v;
    memcpy(&v, p, 8);
    return v;
}
static inline int medievil_dms_masked(const unsigned char *at, const unsigned char *want, unsigned n, unsigned skip,
                                      unsigned skip_n) {
    for (unsigned i = 0; i < n; ++i)
        if ((i < skip || i >= skip + skip_n) && at[i] != want[i]) return 0;
    return 1;
}
/* vtable: the vtable's bytes as the game shipped them (NULL: image + s->vtable). The caller passes a copy taken
 * before other patches (fix B's site test, the Dan trace, fix D) replaced slots with their wrappers. */
static inline int medievil_dms_check(const unsigned char *image, uint64_t size, uintptr_t base, const MedievilDmsSites *s,
                                     const unsigned char *vtable) {
    for (unsigned i = 0; i < 6; ++i)
        if (size < (uint64_t)medievil_dms_function(s, i) + 0x1000) return MEDIEVIL_DMS_OUTSIDE;
    if (size < (uint64_t)s->sweep + 0x1000 || size < (uint64_t)s->vtable + MEDIEVIL_DMS_VTABLE_BYTES)
        return MEDIEVIL_DMS_OUTSIDE;
    if (!vtable) vtable = image + s->vtable;
    for (unsigned i = 0; i < 6; ++i)
        if (medievil_dms_u64(vtable + medievil_dms_slots[i]) != (uint64_t)base + medievil_dms_function(s, i))
            return MEDIEVIL_DMS_SLOT_DIFFERS;
    if (memcmp(image + s->tick, medievil_dms_head_tick, sizeof(medievil_dms_head_tick)) ||
        memcmp(image + s->move, medievil_dms_head_move, sizeof(medievil_dms_head_move)) ||
        memcmp(image + s->resolve, medievil_dms_head_resolve, sizeof(medievil_dms_head_resolve)) ||
        memcmp(image + s->stepup, medievil_dms_head_stepup, sizeof(medievil_dms_head_stepup)) ||
        memcmp(image + s->walk, medievil_dms_head_walk, sizeof(medievil_dms_head_walk)) ||
        memcmp(image + s->along, medievil_dms_head_along, sizeof(medievil_dms_head_along)) ||
        memcmp(image + s->sweep, medievil_dms_head_sweep, sizeof(medievil_dms_head_sweep)))
        return MEDIEVIL_DMS_FUNCTION_DIFFERS;
    if (memcmp(image + s->walk + MEDIEVIL_DMS_WALK_CALL, medievil_dms_walk_call, sizeof(medievil_dms_walk_call)) ||
        memcmp(image + s->walk + MEDIEVIL_DMS_WALK_TELEPORTED, medievil_dms_walk_teleported,
               sizeof(medievil_dms_walk_teleported)) ||
        memcmp(image + s->along + MEDIEVIL_DMS_ALONG_LOAD, medievil_dms_along_load, sizeof(medievil_dms_along_load)) ||
        memcmp(image + s->along + MEDIEVIL_DMS_ALONG_CALL, medievil_dms_along_call, sizeof(medievil_dms_along_call)) ||
        memcmp(image + s->along + MEDIEVIL_DMS_ALONG_AFTER, medievil_dms_along_after, sizeof(medievil_dms_along_after)))
        return MEDIEVIL_DMS_CALLS_DIFFER;
    const unsigned char *pull = image + s->sweep + MEDIEVIL_DMS_PULL;
    if (memcmp(pull - MEDIEVIL_DMS_PULL_BEFORE, medievil_dms_pull_before, sizeof(medievil_dms_pull_before)))
        return MEDIEVIL_DMS_PULL_DIFFERS;
    for (unsigned i = 0; i < MEDIEVIL_DMS_PULL_LENGTH; ++i) {
        int in_disp = 0;
        for (unsigned r = 0; r < 5; ++r)
            in_disp |= i >= medievil_dms_pull_rip[r].disp && i < medievil_dms_pull_rip[r].disp + 4u;
        if (!in_disp && pull[i] != medievil_dms_pull_block[i]) return MEDIEVIL_DMS_PULL_DIFFERS;
    }
    for (unsigned r = 0; r < 5; ++r) {
        int32_t disp;
        memcpy(&disp, pull + medievil_dms_pull_rip[r].disp, 4);
        const int64_t target = (int64_t)s->sweep + MEDIEVIL_DMS_PULL + medievil_dms_pull_rip[r].end + disp;
        float value;
        if (target < 0 || (uint64_t)target + 4 > size) return MEDIEVIL_DMS_PULL_DIFFERS;
        memcpy(&value, image + target, 4);
        if (value != medievil_dms_pull_rip[r].value) return MEDIEVIL_DMS_PULL_DIFFERS;
    }
    if (!medievil_dms_masked(image + s->sweep + MEDIEVIL_DMS_PULL_VECTOR, medievil_dms_pull_vector,
                             sizeof(medievil_dms_pull_vector), 4, 4) ||
        !medievil_dms_masked(image + s->sweep + MEDIEVIL_DMS_PULL_SCALAR, medievil_dms_pull_scalar,
                             sizeof(medievil_dms_pull_scalar), 11, 4) ||
        memcmp(image + s->sweep + MEDIEVIL_DMS_PULL_AFTER, medievil_dms_pull_after, sizeof(medievil_dms_pull_after)))
        return MEDIEVIL_DMS_PULL_DIFFERS;
    return MEDIEVIL_DMS_MATCH;
}
static inline const MedievilDmsSites *medievil_dms_find(const unsigned char *image, uint64_t size, uintptr_t base,
                                                        const unsigned char *vtable, int reasons[MEDIEVIL_DMS_BUILDS]) {
    const MedievilDmsSites *found = NULL;
    for (unsigned b = 0; b < MEDIEVIL_DMS_BUILDS; ++b) {
        const int r = medievil_dms_check(image, size, base, &medievil_dms_builds[b], vtable);
        if (reasons) reasons[b] = r;
        if (r == MEDIEVIL_DMS_MATCH && !found) found = &medievil_dms_builds[b];
    }
    return found;
}
/* The stub: push rax; movabs rax, helper; call rax; pop rax; ret. Entered by the block's call (rsp = 8 mod 16), the
 * helper is entered as a normal System V call (rsp = 8 mod 16 after the stub's push and call). */
static inline size_t medievil_dms_build_stub(unsigned char *code, uintptr_t helper) {
    code[0] = 0x50;
    code[1] = 0x48;
    code[2] = 0xb8;
    memcpy(code + 3, &helper, 8);
    code[11] = 0xff;
    code[12] = 0xd0;
    code[13] = 0x58;
    code[14] = 0xc3;
    return MEDIEVIL_DMS_STUB_LENGTH;
}
/* The block's new bytes. stub_rel = stub - (block + 0x0e). The loops are reached by rel32 jumps inside the image. */
static inline void medievil_dms_block_bytes(unsigned char out[MEDIEVIL_DMS_PULL_LENGTH], int32_t stub_rel) {
    static const unsigned char head[] = {0xc5,0xfa,0x10,0x84,0x24,0xa0,0x00,0x00,0x00}; /* vmovss xmm0, [rsp+0xa0] */
    memset(out, 0xcc, MEDIEVIL_DMS_PULL_LENGTH);
    memcpy(out, head, sizeof(head));
    out[0x09] = 0xe8;                                                                   /* call stub */
    memcpy(out + 0x0a, &stub_rel, 4);
    static const unsigned char reload[] = {0x48,0x8b,0x94,0x24,0x00,0x01,0x00,0x00, 0x83,0xfb,0x08};
    memcpy(out + 0x0e, reload, sizeof(reload));                                         /* mov rdx, hits; cmp ebx, 8 */
    const int32_t vector = MEDIEVIL_DMS_PULL_VECTOR - (MEDIEVIL_DMS_PULL + 0x1f);
    const int32_t scalar = MEDIEVIL_DMS_PULL_SCALAR - (MEDIEVIL_DMS_PULL + 0x26);
    out[0x19] = 0x0f;
    out[0x1a] = 0x83;                                                                   /* jae vector loop */
    memcpy(out + 0x1b, &vector, 4);
    out[0x1f] = 0x31;
    out[0x20] = 0xc9;                                                                   /* xor ecx, ecx */
    out[0x21] = 0xe9;                                                                   /* jmp scalar loop */
    memcpy(out + 0x22, &scalar, 4);
}
#endif
