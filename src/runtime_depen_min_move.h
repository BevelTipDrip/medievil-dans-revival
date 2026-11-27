/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef GOW3_RUNTIME_DEPEN_MIN_MOVE_H
#define GOW3_RUNTIME_DEPEN_MIN_MOVE_H
/* GOW3_DEPEN_MIN_MOVE (fix B: src/runtime_depen_min_move.c, src/depen_min_move_hook.h, card ue4/depen-min-move). */
#include <stdint.h>
#ifndef ABI
#define ABI __attribute__((sysv_abi))
#endif
/* An FVector as the game passes and returns it (System V: x, y in xmm0, z in xmm1). */
typedef struct { float x, y, z; } DmmVec;
/* The rule's numbers: one 30 FPS frame of the velocity, at most 50 cm; a move shorter than 0.05 cm counts as
 * "near zero" (world coordinates of 30-100 m resolve ~0.004-0.008 cm, so its own direction is unreliable) and takes
 * the velocity's direction. */
#define DMM_FRAME_RATE 30.0f
#define DMM_CAP_CM 50.0f
#define DMM_NEAR_ZERO_CM 0.05f
/* Flags of one (iv) call (the Dan trace's B rows). */
enum { DMM_ADJUSTED = 1, DMM_VELOCITY_DIRECTION = 2 };
/* Before the game runs. adjust: 1 = fix B on (lengthen the move), 0 = the site only observed (dev build, Dan trace:
 * every move returned unchanged). */
void runtime_depen_min_move_start(int adjust);
/* The stub's helper (System V, guest threads): ConstrainDirectionToPlane through this component's vtable, then the
 * rule. raw = Hit.TraceEnd - Hit.TraceStart. */
ABI DmmVec runtime_depen_min_move(uintptr_t component, DmmVec raw);
/* The rule alone (tests): the move `constrained` (already through the plane constraint), the component's velocity;
 * *flags gets DMM_*. When the velocity's direction is used, `out` is that direction scaled to the minimum length,
 * still to be constrained by the caller. */
DmmVec runtime_depen_min_move_rule(DmmVec constrained, DmmVec velocity, unsigned *flags);
/* Counters since start (the trace's summary, the tests): (iv) calls, moves lengthened. */
uint64_t runtime_depen_min_move_calls(void);
uint64_t runtime_depen_min_move_adjusted(void);
#endif
