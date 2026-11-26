/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef MEDIEVIL_AK_REVERB_HOOK_H
#define MEDIEVIL_AK_REVERB_HOOK_H
#include <stdint.h>
#include <string.h>

/* MediEvil (CUSA11227) Wwise reverb gate, GOW3_AK_REVERB_GATE (card ue4/ak-reverb-gate,
 * research/docs/study-wwise-per-frame.md R1). UAkComponent::UpdateGameObjectPosition runs on every transform update
 * of an AkComponent (OnUpdateTransform) and ends with
 *     if (bUseReverbVolumes [+0x348] && Device->MaxAuxBus [+0x169])
 *         UpdateAkLateReverbComponentList(ComponentToWorld.Translation [+0x190]);   rdi = this, xmm0/xmm1 = the FVector
 * which tests every enabled late-reverb volume of the world (AVolume::EncompassesPoint, one PhysX read each). The list
 * it fills (ReverbFadeControls) is read only by ApplyAkReverbVolumeList, from TickComponent. The call's rel32 is
 * redirected to a stub:
 * - R1a (mode 1): skip the call when the component's tick is disabled: PrimaryComponentTick (UActorComponent +0x30)
 *   .TickState (FTickFunction +0xf; 0 Disabled, 1 Enabled, 2 CoolingDown) = the byte at component +0x3f, which
 *   UActorComponent::IsComponentTickEnabled compares with 0 (checked below, per build).
 * - R1b (mode 2): R1a, and a ticking component's lookup at most once per 1/60 s (runtime_ak_reverb_gate.c).
 * UAkComponent::BeginPlay's own lookup (its direct call after UpdateGameObjectPosition) is not touched.
 * Offsets per game build: the call site (01.00 = 01.02 + 0x1f0, the AkAudio code), its target, and
 * IsComponentTickEnabled (Engine code). Image offsets (base 0 = an unrelocated image file). */
typedef struct {
    const char *build;
    uint32_t update_position;  /* UAkComponent::UpdateGameObjectPosition */
    uint32_t call;             /* its call to UpdateAkLateReverbComponentList (e8 rel32) */
    uint32_t lookup;           /* UAkComponent::UpdateAkLateReverbComponentList(FVector) */
    uint32_t tick_enabled;     /* UActorComponent::IsComponentTickEnabled */
} MedievilAkReverbSites;
static const MedievilAkReverbSites medievil_ak_reverb_builds[] = {
    {"01.00", 0x533870, 0x5339ad, 0x51e890, 0x1e901a0},
    {"01.02", 0x533680, 0x5337bd, 0x51e6a0, 0x1e92e20},
};
enum { MEDIEVIL_AK_REVERB_BUILDS = sizeof(medievil_ak_reverb_builds) / sizeof(medievil_ak_reverb_builds[0]) };
/* The 0x24 bytes before the call (identical in both builds; one match in each image) and the call opcode. */
static const unsigned char medievil_ak_reverb_call_bytes[0x25] = {
    0x80,0xbb,0x48,0x03,0x00,0x00,0x00,      /* cmp byte [rbx+0x348], 0     bUseReverbVolumes */
    0x74,0x20,                               /* je ret */
    0x41,0x80,0xbe,0x69,0x01,0x00,0x00,0x00, /* cmp byte [r14+0x169], 0     the device's MaxAuxBus */
    0x74,0x16,                               /* je ret */
    0xc5,0xf9,0x10,0x83,0x90,0x01,0x00,0x00, /* vmovupd xmm0, [rbx+0x190]   ComponentToWorld.Translation */
    0x48,0x89,0xdf,                          /* mov rdi, rbx */
    0xc4,0xe3,0x79,0x05,0xc8,0x01,           /* vpermilpd xmm1, xmm0, 1     (z in xmm1) */
    0xe8                                     /* call UpdateAkLateReverbComponentList */
};
enum { MEDIEVIL_AK_REVERB_CALL_BEFORE = 0x24 };
/* UpdateGameObjectPosition: push rbp .. sub rsp, 0x68; mov r15, [rip+...] (the stack guard). */
static const unsigned char medievil_ak_update_position_head[] = {
    0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56,0x53,0x48,0x83,0xec,0x68,0x4c,0x8b,0x3d
};
/* UpdateAkLateReverbComponentList: push rbp .. sub rsp, 0x48; mov rbx, [rip+...] (the stack guard). */
static const unsigned char medievil_ak_lookup_head[] = {
    0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x53,0x48,0x83,0xec,0x48,0x48,0x8b,0x1d
};
/* IsComponentTickEnabled: push rbp; mov rbp, rsp; cmp byte [rdi+0x3f], 0; setne al; pop rbp; ret. */
static const unsigned char medievil_ak_tick_enabled_bytes[] = {
    0x55,0x48,0x89,0xe5,0x80,0x7f,0x3f,0x00,0x0f,0x95,0xc0,0x5d,0xc3
};
enum { MEDIEVIL_AK_TICK_STATE = 0x3f };

/* Why a build does not match (0: it does). */
enum {
    MEDIEVIL_AK_REVERB_MATCH = 0, MEDIEVIL_AK_REVERB_OUTSIDE, MEDIEVIL_AK_REVERB_CALL_DIFFERS,
    MEDIEVIL_AK_REVERB_TARGET_DIFFERS, MEDIEVIL_AK_REVERB_FUNCTION_DIFFERS, MEDIEVIL_AK_REVERB_TICK_DIFFERS
};
static const char *const medievil_ak_reverb_reasons[] = {
    "matches", "image too small", "call site bytes differ", "call target differs",
    "UpdateGameObjectPosition / UpdateAkLateReverbComponentList prologue differs", "IsComponentTickEnabled differs"
};
static inline int medievil_ak_reverb_check(const unsigned char *image, uint64_t size, const MedievilAkReverbSites *s) {
    if (size < (uint64_t)s->call + 5 || size < (uint64_t)s->lookup + sizeof(medievil_ak_lookup_head) ||
        size < (uint64_t)s->update_position + sizeof(medievil_ak_update_position_head) ||
        size < (uint64_t)s->tick_enabled + sizeof(medievil_ak_tick_enabled_bytes) ||
        s->call < MEDIEVIL_AK_REVERB_CALL_BEFORE || s->call < s->update_position)
        return MEDIEVIL_AK_REVERB_OUTSIDE;
    if (memcmp(image + s->call - MEDIEVIL_AK_REVERB_CALL_BEFORE, medievil_ak_reverb_call_bytes,
               sizeof(medievil_ak_reverb_call_bytes)))
        return MEDIEVIL_AK_REVERB_CALL_DIFFERS;
    int32_t rel;
    memcpy(&rel, image + s->call + 1, 4);
    if ((int64_t)s->call + 5 + rel != (int64_t)s->lookup) return MEDIEVIL_AK_REVERB_TARGET_DIFFERS;
    if (memcmp(image + s->update_position, medievil_ak_update_position_head, sizeof(medievil_ak_update_position_head)) ||
        memcmp(image + s->lookup, medievil_ak_lookup_head, sizeof(medievil_ak_lookup_head)))
        return MEDIEVIL_AK_REVERB_FUNCTION_DIFFERS;
    if (memcmp(image + s->tick_enabled, medievil_ak_tick_enabled_bytes, sizeof(medievil_ak_tick_enabled_bytes)))
        return MEDIEVIL_AK_REVERB_TICK_DIFFERS;
    return MEDIEVIL_AK_REVERB_MATCH;
}
/* The build whose call site, target, both prologues and IsComponentTickEnabled match, or NULL; reasons[b] (may be
 * NULL) gets each build's result. */
static inline const MedievilAkReverbSites *medievil_ak_reverb_find(const unsigned char *image, uint64_t size,
                                                                   int reasons[MEDIEVIL_AK_REVERB_BUILDS]) {
    const MedievilAkReverbSites *found = NULL;
    for (unsigned b = 0; b < MEDIEVIL_AK_REVERB_BUILDS; ++b) {
        const int r = medievil_ak_reverb_check(image, size, &medievil_ak_reverb_builds[b]);
        if (reasons) reasons[b] = r;
        if (r == MEDIEVIL_AK_REVERB_MATCH && !found) found = &medievil_ak_reverb_builds[b];
    }
    return found;
}

/* The stub the call goes to (entered by the game's `call`, so it returns to the instruction after it, or jumps to
 * the lookup with rdi, xmm0 and xmm1 as they came). Two shapes:
 * - tick only (helper 0): cmp byte [rdi+0x3f], 0; je skip; jmp lookup; skip: ret.
 * - helper: [the tick test first when `tick_first`]; saves rdi, xmm0, xmm1; helper(rdi, tick state byte) (System V,
 *   rsp 16-byte aligned: 8 at entry, push rdi, sub 0x20); restores them; jumps to the lookup when it returned
 *   non-zero, else returns. VEX moves (the game is AVX code: no SSE / AVX transition).
 * Returns the stub's length (at most MEDIEVIL_AK_REVERB_STUB_MAX). */
enum { MEDIEVIL_AK_REVERB_STUB_MAX = 96 };
static inline size_t medievil_ak_reverb_build_stub(unsigned char *code, uintptr_t helper, int tick_first,
                                                   uintptr_t lookup) {
    static const unsigned char tick_test[] = {0x80,0x7f,MEDIEVIL_AK_TICK_STATE,0x00, 0x74,0x00}; /* je: patched */
    static const unsigned char call_helper[] = {
        0x57,                               /* push rdi */
        0x48,0x83,0xec,0x20,                /* sub rsp, 0x20 */
        0xc5,0xf8,0x11,0x04,0x24,           /* vmovups [rsp], xmm0 */
        0xc5,0xf8,0x11,0x4c,0x24,0x10,      /* vmovups [rsp+0x10], xmm1 */
        0x0f,0xb6,0x77,MEDIEVIL_AK_TICK_STATE, /* movzx esi, byte [rdi+0x3f] */
        0x48,0xb8,0,0,0,0,0,0,0,0,          /* movabs rax, helper */
        0xff,0xd0,                          /* call rax */
        0xc5,0xf8,0x10,0x04,0x24,           /* vmovups xmm0, [rsp] */
        0xc5,0xf8,0x10,0x4c,0x24,0x10,      /* vmovups xmm1, [rsp+0x10] */
        0x48,0x83,0xc4,0x20,                /* add rsp, 0x20 */
        0x5f,                               /* pop rdi */
        0x85,0xc0,                          /* test eax, eax */
        0x74,0x0e                           /* je skip (over the jump and its target) */
    };
    static const unsigned char jump[] = {0xff,0x25,0,0,0,0};    /* jmp [rip+0]; the target follows */
    size_t n = 0, je = 0;
    if (!helper || tick_first) {
        memcpy(code, tick_test, sizeof(tick_test));
        je = sizeof(tick_test) - 1;
        n = sizeof(tick_test);
    }
    if (helper) {
        memcpy(code + n, call_helper, sizeof(call_helper));
        memcpy(code + n + 22, &helper, 8);
        n += sizeof(call_helper);
    }
    memcpy(code + n, jump, sizeof(jump));
    n += sizeof(jump);
    memcpy(code + n, &lookup, 8);
    n += 8;
    code[n] = 0xc3;                                         /* skip: ret */
    if (je) code[je] = (unsigned char)(n - (je + 1));
    return n + 1;
}

/* The R1b table: per AkComponent the time of its last lookup. 4,096 sets of two 64-bit words (64 KiB), word =
 * tag << 32 | time. Set = ((p >> 4) ^ (p >> 16)) & 4095, tag = p >> 16: (set, tag) give back p >> 4 for any user
 * address below 2^48 (UObjects are 16-byte aligned, so no two components share p >> 4). Tag 0 (p < 64 KiB) and
 * p >= 2^48 are never gated. A lookup is skipped only when this pointer's word holds a time less than `interval`
 * ago: the component (or a destroyed one at the same address: its replacement's BeginPlay ran its own lookup, so
 * that delays one lookup by at most the interval) ran one that recently. A miss replaces the empty or older way.
 * Each word is one relaxed atomic load / store: two threads racing on a set at worst lose an entry (an extra lookup)
 * or keep a stale one (one skip, at most the interval). Times wrap at 2^32 units (unsigned difference). */
enum { MEDIEVIL_AK_GATE_SETS = 4096 };
static inline int medievil_ak_gate_should_run(uint64_t *table, uintptr_t component, uint32_t now, uint32_t interval) {
    const uint64_t p = (uint64_t)component, tag = p >> 16;
    if (!tag || tag > 0xffffffffu) return 1;
    uint64_t *set = table + 2 * (((p >> 4) ^ tag) & (MEDIEVIL_AK_GATE_SETS - 1));
    const uint64_t w0 = __atomic_load_n(&set[0], __ATOMIC_RELAXED), w1 = __atomic_load_n(&set[1], __ATOMIC_RELAXED);
    unsigned way;
    if (w0 >> 32 == tag || w1 >> 32 == tag) {
        way = w0 >> 32 == tag ? 0 : 1;
        if ((uint32_t)(now - (uint32_t)(way ? w1 : w0)) < interval) return 0;
    } else if (!w0 || !w1) {
        way = w0 ? 1 : 0;
    } else {
        way = (uint32_t)(now - (uint32_t)w0) >= (uint32_t)(now - (uint32_t)w1) ? 0 : 1;
    }
    __atomic_store_n(&set[way], tag << 32 | now, __ATOMIC_RELAXED);
    return 1;
}
#endif
