/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef GOW3_RUNTIME_DAN_TRACE_H
#define GOW3_RUNTIME_DAN_TRACE_H
/* GOW3_DAN_TRACE=1 (dev build only; src/runtime_dan_trace.c, src/dan_trace_hook.h, card tooling/dan-trace). */
#include <stdint.h>
#ifndef ABI
#define ABI __attribute__((sysv_abi))
#endif
/* The wrapped UOBCharacterMovementComponent vtable slots (src/dan_trace_hook.h medievil_dan_slot_offsets). */
enum {
    DAN_SLOT_TICK, DAN_SLOT_MOVE, DAN_SLOT_PENADJ, DAN_SLOT_RESOLVE, DAN_SLOT_SLIDE, DAN_SLOT_STEPUP, DAN_SLOT_STUCK,
    DAN_SLOT_WALK, DAN_SLOT_FALL, DAN_SLOT_FLY, DAN_SLOTS
};
typedef ABI void (*DanExec)(void *context, void *stack, void *result);
typedef ABI uintptr_t (*DanWeakGet)(const void *weak);
/* Before the game runs: the game build's name, the game's FWeakObjectPtr::Get, the dump folder (NULL:
 * <user_dir>/logs/dan-trace). Starts the writer thread. 1 on success. */
int runtime_dan_trace_start(const char *user_dir, const char *build, DanWeakGet weak_get, const char *dir);
/* The wrapper to store in vtable slot `slot` (DAN_SLOT_*), which calls `original` (the slot's value before). */
uintptr_t runtime_dan_trace_wrap(unsigned slot, uintptr_t original);
/* The SetInvoluntaryMove exec wrapper. */
DanExec runtime_dan_trace_wrap_native(DanExec original);
/* 1 once started (the fallback (iv) helper reports Dan's calls only then). */
int runtime_dan_trace_active(void);
/* The window thread's F7: asks for a dump at Dan's next tick. 1 if the trace is on (the key is consumed). */
int runtime_dan_trace_hotkey(void);
/* Fallback (iv) of ResolvePenetrationImpl (src/runtime_depen_min_move.c, host code on the game thread): the
 * attempted move as read, constrained, and as returned; the velocity's length, the rule's minimum, DMM_* flags,
 * whether fix B is on. Recorded for Dan's component only. */
void runtime_dan_trace_fallback(uintptr_t component, const float raw[3], const float constrained[3],
                                const float out[3], float speed, float minimum, unsigned flags, int adjust);
/* Fix D (src/runtime_dan_unstick.c) acted on Dan: stage 1 / 2, from, to, method (0 no free spot, 1 moved, 2 set
 * falling, 3 move failed), the spot's kind (DUS_SPOT_*, -1 none), candidates tested, occupied. A U row and an event. */
void runtime_dan_trace_unstick(int stage, const float from[3], const float to[3], int method, int kind, unsigned tested,
                               unsigned occupied);
/* Fix (b) (src/runtime_dan_min_step.c) changed one of Dan's moves inside his tick: an N row (kind = DMS_ROW_*;
 * the values per kind in runtime_dan_trace.c). */
void runtime_dan_trace_min_step(unsigned kind, float before, float after, float target, float extra);
/* The trace's wrapper of slot DAN_SLOT_* once started (fix D accepts it in the vtable), else 0. */
uintptr_t runtime_dan_trace_wrapper(unsigned slot);
/* Tests: event dumps on / off (on by default). */
void runtime_dan_trace_test_events(int on);
/* Tests and the start-up line. */
void runtime_dan_trace_wait_idle(void);
const char *runtime_dan_trace_dir(void);
unsigned runtime_dan_trace_dumps(void);
const char *runtime_dan_trace_last_file(void);
uint64_t runtime_dan_trace_bytes(void);
/* Tests: the dump rate limits off (every trigger dumps while a ring is free). */
void runtime_dan_trace_test_limits(int off);
#endif
