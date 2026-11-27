/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef GOW3_RUNTIME_DAN_UNSTICK_H
#define GOW3_RUNTIME_DAN_UNSTICK_H
/* GOW3_DAN_UNSTICK=1 (fix D: src/runtime_dan_unstick.c, src/dan_unstick_hook.h, src/dan_unstick_logic.h, card
 * ue4/dan-unstick). Release and dev builds; off by default (nothing installed). */
#include <stdint.h>
#ifndef ABI
#define ABI __attribute__((sysv_abi))
#endif
enum { DUS_WRAP_TICK, DUS_WRAP_MOVE, DUS_WRAPS };
/* The engine functions fix D calls (absolute addresses in the loaded image). */
typedef struct {
    const char *build;
    uintptr_t move_component; /* UPrimitiveComponent::MoveComponentImpl: Dan's component's vtable +0x470 must hold it */
} DanUnstickGame;
/* Before the game runs. 1 on success. */
int runtime_dan_unstick_start(const DanUnstickGame *game);
/* The wrapper to store in UOB vtable slot DUS_WRAP_TICK (+0x320) / DUS_WRAP_MOVE (+0x470); it calls `original`. */
uintptr_t runtime_dan_unstick_wrap(unsigned which, uintptr_t original);
int runtime_dan_unstick_active(void);
/* Tests and the trace's header: unsticks done, searches that found no free spot. */
unsigned runtime_dan_unstick_count(void);
unsigned runtime_dan_unstick_failures(void);
/* Tests: the last unstick's line (as printed). */
const char *runtime_dan_unstick_last_line(void);
#endif
