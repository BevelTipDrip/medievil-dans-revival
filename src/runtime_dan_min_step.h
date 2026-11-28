/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef GOW3_RUNTIME_DAN_MIN_STEP_H
#define GOW3_RUNTIME_DAN_MIN_STEP_H
/* GOW3_DAN_MIN_STEP (fix (b): src/runtime_dan_min_step.c, src/dan_min_step_hook.h, card ue4/dan-min-step). Release
 * and dev builds; off by default (nothing installed). */
#include <stdint.h>
#ifndef ABI
#define ABI __attribute__((sysv_abi))
#endif
/* The wrapped UOBCharacterMovementComponent slots, in medievil_dms_slots order. */
enum { DMS_WRAP_TICK, DMS_WRAP_MOVE, DMS_WRAP_RESOLVE, DMS_WRAP_STEPUP, DMS_WRAP_WALK, DMS_WRAP_ALONG, DMS_WRAPS };
/* The sub-fixes (GOW3_DAN_MIN_STEP=1: all; b1 / b2 / b3 alone or joined by '+' or ','). */
enum { DMS_PROBE = 1, DMS_PULLBACK = 2, DMS_FROM_REST = 4, DMS_ALL = 7 };
/* The N rows' kinds in the Dan trace (dev build): b1's retries after a rejected step-up (the stock probe, the
 * length that stepped up or 0, the retries made, 1 / 0), a stand-off raised, a move from rest lengthened. */
enum { DMS_ROW_PROBE = 1, DMS_ROW_PULLBACK = 2, DMS_ROW_FROM_REST = 4 };
/* The numbers (study section 11). A tick takes part only when dt < 1/30 s - 1 ms (above ~31 FPS): at 30 FPS and
 * below nothing changes. Lengths are capped at 15 cm. From rest = |Velocity.xy| < 1 cm/s and |slide| < 1 cm/s at
 * the start of the walking tick, the stick held, and this tick's move one tick of acceleration (<= 2 a dt + 1). */
#define DMS_FRAME_RATE 30.0f
#define DMS_GATE_S (1.0f / 30.0f - 0.001f)
#define DMS_CAP_CM 15.0f
#define DMS_REST_CMS 1.0f
#define DMS_STICK_MIN 1.0f
/* b1's retry probes after a rejected step-up, in order (cm). */
#define DMS_RETRIES 4
#define DMS_RETRY_CM {2.0f, 4.0f, 8.0f, 15.0f}
#define DMS_MIN_GAIN_CM 0.01f

/* Before the game runs; mask = DMS_*. 1 on success. */
int runtime_dan_min_step_start(unsigned mask);
unsigned runtime_dan_min_step_mask(void);
/* The wrapper to store in slot `which` (DMS_WRAP_*); it calls `original`. */
uintptr_t runtime_dan_min_step_wrap(unsigned which, uintptr_t original);
/* The stub's helper (b2): -DesiredTimeBack for a sweep of this squared length (xmm0 in and out). */
ABI float runtime_dan_min_step_pullback(float dist_sq);
/* The rules alone (tests). */
int runtime_dan_min_step_gate(float dt);
float runtime_dan_min_step_game_pullback(float dist_sq);     /* exactly the game's block */
float runtime_dan_min_step_pullback_rule(float dist_sq, float k); /* k = (1/30) / dt; <= 1: the game's */
float runtime_dan_min_step_rest_move(float accel);            /* a (1/30)^2, capped */
extern const float runtime_dan_min_step_retries[DMS_RETRIES];      /* b1's retry probes */
/* Counters since start (tests, the trace): b1 retries made (and of them stepped up), stand-offs raised, moves from
 * rest lengthened. */
uint64_t runtime_dan_min_step_count(unsigned kind);
uint64_t runtime_dan_min_step_probe_taken(void);
/* Tests: the stand-off scale the helper sees on this thread (as the move wrapper sets it for one of Dan's sweeps). */
void runtime_dan_min_step_test_k(float k);
#endif
