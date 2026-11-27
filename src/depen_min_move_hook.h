/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef MEDIEVIL_DEPEN_MIN_MOVE_HOOK_H
#define MEDIEVIL_DEPEN_MIN_MOVE_HOOK_H
#include <stdint.h>
#include <string.h>

/* MediEvil (CUSA11227) depenetration minimum move, GOW3_DEPEN_MIN_MOVE=1 (fix B; card ue4/depen-min-move,
 * research/docs/study-dan-stuck-p19.md sections 2 and 4). UMovementComponent::ResolvePenetrationImpl's last fallback
 * (iv) sweeps by MTD + this frame's attempted move:
 *     MoveDelta = ConstrainDirectionToPlane(Hit.TraceEnd - Hit.TraceStart);   call [rax+0x4d8]: rdi = this,
 *     if (!MoveDelta.IsZero()) MoveUpdatedComponent(Adjustment + MoveDelta, ...);  xmm0 = x, y; xmm1 = z, in and out
 * so at 237 FPS the attempted move is 1/8 of the PS4's and the MTD sets the direction. The 6-byte `call [rax+0x4d8]`
 * becomes `call stub; nop`; the stub jumps to runtime_depen_min_move (src/runtime_depen_min_move.c), which makes that
 * call itself and lengthens the result to at least one 30 FPS frame of the component's velocity, capped. The call's
 * block (0x24 bytes of set-up + the call, 0x2a) and the zero test after it are identical in both builds, one match
 * in each image. Image offsets (base 0 = an unrelocated image file). */
typedef struct {
    const char *build;
    uint32_t resolve;       /* UMovementComponent::ResolvePenetrationImpl */
    uint32_t call;          /* its fallback (iv) call to ConstrainDirectionToPlane (ff 90 d8 04 00 00) */
    uint32_t cmc_resolve;   /* UCharacterMovementComponent::ResolvePenetrationImpl (calls `resolve` at +9) */
    uint32_t constrain;     /* UMovementComponent::ConstrainDirectionToPlane */
    uint32_t vtable;        /* UOBCharacterMovementComponent's vtable (+0x480 cmc_resolve, +0x4d8 constrain) */
} MedievilDmmSites;
static const MedievilDmmSites medievil_dmm_builds[] = {
    {"01.00", 0x1ed8340, 0x1ed8651, 0x1e9f300, 0x1ed7c90, 0x4ec97e0},
    {"01.02", 0x1edafc0, 0x1edb2d1, 0x1ea1f80, 0x1eda910, 0x4ec97e0},
};
enum {
    MEDIEVIL_DMM_BUILDS = sizeof(medievil_dmm_builds) / sizeof(medievil_dmm_builds[0]),
    MEDIEVIL_DMM_BEFORE = 0x24,        /* set-up bytes before the call */
    MEDIEVIL_DMM_CALL_LENGTH = 6,
    MEDIEVIL_DMM_RESOLVE_TO_CALL = 0x311,
    MEDIEVIL_DMM_SLOT_RESOLVE = 0x480, MEDIEVIL_DMM_SLOT_CONSTRAIN = 0x4d8,
    MEDIEVIL_DMM_VELOCITY = 0x104      /* UMovementComponent::Velocity (FVector) */
};
/* (iv)'s set-up and the call (0x2a bytes, the study's block). */
static const unsigned char medievil_dmm_block[MEDIEVIL_DMM_BEFORE + MEDIEVIL_DMM_CALL_LENGTH] = {
    0x48,0x8b,0x4c,0x24,0x18,               /* mov rcx, [rsp+0x18]        the FHitResult */
    0x49,0x8b,0x45,0x00,                    /* mov rax, [r13]             the vtable */
    0x4c,0x89,0xef,                         /* mov rdi, r13               this */
    0xc5,0xfb,0x10,0x41,0x4c,               /* vmovsd xmm0, [rcx+0x4c]    TraceEnd.xy */
    0xc5,0xfb,0x10,0x49,0x40,               /* vmovsd xmm1, [rcx+0x40]    TraceStart.xy */
    0xc5,0xf8,0x5c,0xc1,                    /* vsubps xmm0, xmm0, xmm1 */
    0xc5,0xfa,0x10,0x49,0x54,               /* vmovss xmm1, [rcx+0x54]    TraceEnd.z */
    0xc5,0xf2,0x5c,0x49,0x48,               /* vsubss xmm1, xmm1, [rcx+0x48]   - TraceStart.z */
    0xff,0x90,0xd8,0x04,0x00,0x00           /* call [rax+0x4d8]           ConstrainDirectionToPlane */
};
/* After the call: `if (MoveDelta.IsZero()) bMoved = false` (rel8 jumps inside the function: same in both builds). */
static const unsigned char medievil_dmm_after[] = {
    0xc5,0xe8,0x57,0xd2, 0xc5,0xf8,0x2e,0xca, 0x75,0x34, 0xc5,0xf8,0x2e,0xc2, 0x75,0x2e,
    0xc5,0xfa,0x16,0xd0, 0xc5,0xe0,0x57,0xdb, 0xc5,0xf8,0x2e,0xd3, 0x75,0x20, 0x45,0x31,0xe4
};
/* ResolvePenetrationImpl: push rbp .. push rbx; and rsp, -32; sub rsp, 0x100; mov r14, [rip+...] (stack guard). */
static const unsigned char medievil_dmm_resolve_head[] = {
    0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x53,0x48,0x83,0xe4,0xe0,
    0x48,0x81,0xec,0x00,0x01,0x00,0x00,0x4c,0x8b,0x35
};
/* UCharacterMovementComponent::ResolvePenetrationImpl: push rbp; mov rbp, rsp; push rbx; push rax; mov rbx, rdi;
 * call Super (checked by target). */
static const unsigned char medievil_dmm_cmc_resolve_head[] = {0x55,0x48,0x89,0xe5,0x53,0x50,0x48,0x89,0xfb,0xe8};
/* ConstrainDirectionToPlane, whole (0x51 bytes, no rip-relative operand): if (bConstrainToPlane [+0x128 bit 4])
 * Direction -= Normal [+0x110] * (Direction . Normal). The tests run this copy. */
static const unsigned char medievil_dmm_constrain_bytes[0x51] = {
    0x55,0x48,0x89,0xe5,0xf6,0x87,0x28,0x01,0x00,0x00,0x10,0x74,0x42,0xc5,0xfb,0x10,0x9f,0x10,0x01,0x00,0x00,
    0xc5,0xfa,0x10,0xbf,0x18,0x01,0x00,0x00,0xc5,0xfa,0x16,0xd0,0xc5,0xe2,0x59,0xe0,0xc5,0xc2,0x59,0xf1,
    0xc4,0xe3,0x79,0x04,0xeb,0xf5,0xc5,0xd2,0x59,0xd2,0xc5,0xda,0x58,0xe6,0xc5,0xea,0x58,0xd4,0xc5,0xfa,
    0x12,0xe2,0xc5,0xea,0x59,0xd7,0xc5,0xd8,0x59,0xdb,0xc5,0xf2,0x5c,0xca,0xc5,0xf8,0x5c,0xc3,0x5d,0xc3
};

enum {
    MEDIEVIL_DMM_MATCH = 0, MEDIEVIL_DMM_OUTSIDE, MEDIEVIL_DMM_BLOCK_DIFFERS, MEDIEVIL_DMM_FUNCTION_DIFFERS,
    MEDIEVIL_DMM_CMC_DIFFERS, MEDIEVIL_DMM_VTABLE_DIFFERS, MEDIEVIL_DMM_CONSTRAIN_DIFFERS
};
static const char *const medievil_dmm_reasons[] = {
    "matches", "image too small", "fallback (iv) bytes differ", "ResolvePenetrationImpl prologue differs",
    "UCharacterMovementComponent::ResolvePenetrationImpl differs", "movement vtable slots differ",
    "ConstrainDirectionToPlane differs"
};
static inline uint64_t medievil_dmm_u64(const unsigned char *p) {
    uint64_t v;
    memcpy(&v, p, 8);
    return v;
}
/* base: the image's address (0 for an unrelocated image file; vtable slots hold base + offset). */
static inline int medievil_dmm_check(const unsigned char *image, uint64_t size, uintptr_t base, const MedievilDmmSites *s) {
    if (s->call < MEDIEVIL_DMM_BEFORE || s->call < s->resolve ||
        size < (uint64_t)s->call + MEDIEVIL_DMM_CALL_LENGTH + sizeof(medievil_dmm_after) ||
        size < (uint64_t)s->resolve + sizeof(medievil_dmm_resolve_head) ||
        size < (uint64_t)s->cmc_resolve + sizeof(medievil_dmm_cmc_resolve_head) + 4 ||
        size < (uint64_t)s->constrain + sizeof(medievil_dmm_constrain_bytes) ||
        size < (uint64_t)s->vtable + MEDIEVIL_DMM_SLOT_CONSTRAIN + 8)
        return MEDIEVIL_DMM_OUTSIDE;
    if (memcmp(image + s->call - MEDIEVIL_DMM_BEFORE, medievil_dmm_block, sizeof(medievil_dmm_block)) ||
        memcmp(image + s->call + MEDIEVIL_DMM_CALL_LENGTH, medievil_dmm_after, sizeof(medievil_dmm_after)))
        return MEDIEVIL_DMM_BLOCK_DIFFERS;
    if (s->call - s->resolve != MEDIEVIL_DMM_RESOLVE_TO_CALL ||
        memcmp(image + s->resolve, medievil_dmm_resolve_head, sizeof(medievil_dmm_resolve_head)))
        return MEDIEVIL_DMM_FUNCTION_DIFFERS;
    int32_t rel;
    memcpy(&rel, image + s->cmc_resolve + sizeof(medievil_dmm_cmc_resolve_head), 4);
    if (memcmp(image + s->cmc_resolve, medievil_dmm_cmc_resolve_head, sizeof(medievil_dmm_cmc_resolve_head)) ||
        (int64_t)s->cmc_resolve + (int64_t)sizeof(medievil_dmm_cmc_resolve_head) + 4 + rel != (int64_t)s->resolve)
        return MEDIEVIL_DMM_CMC_DIFFERS;
    if (medievil_dmm_u64(image + s->vtable + MEDIEVIL_DMM_SLOT_RESOLVE) != (uint64_t)base + s->cmc_resolve ||
        medievil_dmm_u64(image + s->vtable + MEDIEVIL_DMM_SLOT_CONSTRAIN) != (uint64_t)base + s->constrain)
        return MEDIEVIL_DMM_VTABLE_DIFFERS;
    if (memcmp(image + s->constrain, medievil_dmm_constrain_bytes, sizeof(medievil_dmm_constrain_bytes)))
        return MEDIEVIL_DMM_CONSTRAIN_DIFFERS;
    return MEDIEVIL_DMM_MATCH;
}
/* The build whose site and its function, the character override, the vtable slots and ConstrainDirectionToPlane all
 * match, or NULL; reasons[b] (may be NULL) gets each build's result. */
static inline const MedievilDmmSites *medievil_dmm_find(const unsigned char *image, uint64_t size, uintptr_t base,
                                                         int reasons[MEDIEVIL_DMM_BUILDS]) {
    const MedievilDmmSites *found = NULL;
    for (unsigned b = 0; b < MEDIEVIL_DMM_BUILDS; ++b) {
        const int r = medievil_dmm_check(image, size, base, &medievil_dmm_builds[b]);
        if (reasons) reasons[b] = r;
        if (r == MEDIEVIL_DMM_MATCH && !found) found = &medievil_dmm_builds[b];
    }
    return found;
}

/* The stub the call goes to: movabs rax, helper; jmp rax. The helper is entered as if the game had called it
 * (return address on the stack, rsp = 8 mod 16): System V, rdi = this, xmm0 / xmm1 = the move as they came, the
 * result in xmm0 / xmm1; it keeps rbx, rbp, r12-r15 (the game's live registers here: r13 this, rbx the saved move
 * flags, r14 the stack guard). The game treats every other register as clobbered by the call it replaces. */
enum { MEDIEVIL_DMM_STUB_LENGTH = 12 };
static inline size_t medievil_dmm_build_stub(unsigned char *code, uintptr_t helper) {
    code[0] = 0x48;
    code[1] = 0xb8;
    memcpy(code + 2, &helper, 8);
    code[10] = 0xff;
    code[11] = 0xe0;
    return MEDIEVIL_DMM_STUB_LENGTH;
}
/* The call site's new bytes: call rel32 (to the stub); nop. rel = stub - (site + 5). */
static inline void medievil_dmm_site_bytes(unsigned char out[MEDIEVIL_DMM_CALL_LENGTH], int32_t rel) {
    out[0] = 0xe8;
    memcpy(out + 1, &rel, 4);
    out[5] = 0x90;
}
#endif
