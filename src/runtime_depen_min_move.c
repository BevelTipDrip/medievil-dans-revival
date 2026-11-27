/* SPDX-License-Identifier: GPL-2.0-or-later */
/* GOW3_DEPEN_MIN_MOVE=1 (fix B; card research/patches/ue4/depen-min-move.md, research/docs/study-dan-stuck-p19.md 4):
 * UMovementComponent::ResolvePenetrationImpl's last fallback (iv) sweeps by MTD + this frame's attempted move. At
 * 237 FPS that move is 3.4 cm where the PS4 had 27, and the MTD (which already failed twice) sets the direction.
 * The helper below replaces the fallback's ConstrainDirectionToPlane call (src/depen_min_move_hook.h): it makes that
 * call, then lengthens the move to at least one 30 FPS frame of the component's velocity (Velocity / 30), at most
 * 50 cm, in the move's own direction (the velocity's when the move is near zero). Never shorter: at 30 FPS nothing
 * changes. Release and dev builds (a game patch). Runs only after three failed resolutions, for any movement
 * component (Dan, NPCs). No lock, no allocation, no log line. With the dev build's Dan trace (GOW3_DAN_TRACE=1) the
 * same site is hooked with adjust 0 to observe (iv) without changing it, and each of Dan's calls is a trace row. */
#define _GNU_SOURCE
#include "runtime.h"
#include <math.h>
#include <string.h>
#include "runtime_depen_min_move.h"
#if GOW3_DEV_TOOLS
#include "runtime_dan_trace.h"
#endif

static int dmm_adjust;
static uint64_t dmm_calls, dmm_adjusted;

void runtime_depen_min_move_start(int adjust) { dmm_adjust = adjust != 0; }
uint64_t runtime_depen_min_move_calls(void) { return __atomic_load_n(&dmm_calls, __ATOMIC_RELAXED); }
uint64_t runtime_depen_min_move_adjusted(void) { return __atomic_load_n(&dmm_adjusted, __ATOMIC_RELAXED); }

static inline float dmm_length(DmmVec v) { return sqrtf(v.x * v.x + v.y * v.y + v.z * v.z); }
static inline DmmVec dmm_scale(DmmVec v, float s) { return (DmmVec){v.x * s, v.y * s, v.z * s}; }

DmmVec runtime_depen_min_move_rule(DmmVec d, DmmVec velocity, unsigned *flags) {
    *flags = 0;
    const float speed = dmm_length(velocity);
    float minimum = speed / DMM_FRAME_RATE;
    if (minimum > DMM_CAP_CM) minimum = DMM_CAP_CM;
    if (!(minimum > 0.0f) || !isfinite(minimum)) return d; /* no velocity (or NaN / inf): as stock */
    const float length = dmm_length(d);
    if (!isfinite(length) || !(minimum > length)) return d;  /* already one 30 FPS frame or more */
    if (length >= DMM_NEAR_ZERO_CM) {
        *flags = DMM_ADJUSTED;
        return dmm_scale(d, minimum / length);
    }
    *flags = DMM_ADJUSTED | DMM_VELOCITY_DIRECTION;
    return dmm_scale(velocity, minimum / speed);
}

typedef ABI DmmVec (*DmmConstrain)(uintptr_t component, DmmVec direction);

ABI DmmVec runtime_depen_min_move(uintptr_t component, DmmVec raw) {
    /* The call this replaces: this->ConstrainDirectionToPlane(raw), virtual (vtable +0x4d8). */
    const DmmConstrain constrain = *(const DmmConstrain *)(*(const uintptr_t *)component + 0x4d8);
    const DmmVec constrained = constrain(component, raw);
    __atomic_store_n(&dmm_calls, dmm_calls + 1, __ATOMIC_RELAXED);
    DmmVec velocity;
    memcpy(&velocity, (const unsigned char *)component + 0x104, sizeof(velocity));
    unsigned flags = 0;
    DmmVec out = constrained;
    if (dmm_adjust) {
        out = runtime_depen_min_move_rule(constrained, velocity, &flags);
        if (flags & DMM_VELOCITY_DIRECTION) out = constrain(component, out);
        if (flags) __atomic_store_n(&dmm_adjusted, dmm_adjusted + 1, __ATOMIC_RELAXED);
    }
#if GOW3_DEV_TOOLS
    if (runtime_dan_trace_active()) {
        const float raw3[3] = {raw.x, raw.y, raw.z}, constrained3[3] = {constrained.x, constrained.y, constrained.z};
        const float out3[3] = {out.x, out.y, out.z};
        float minimum = dmm_length(velocity) / DMM_FRAME_RATE;
        if (minimum > DMM_CAP_CM) minimum = DMM_CAP_CM;
        runtime_dan_trace_fallback(component, raw3, constrained3, out3, dmm_length(velocity), minimum, flags,
                                   dmm_adjust);
    }
#endif
    return out;
}
