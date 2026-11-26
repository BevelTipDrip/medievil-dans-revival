/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef GOW3_RUNTIME_AK_REVERB_GATE_H
#define GOW3_RUNTIME_AK_REVERB_GATE_H
/* GOW3_AK_REVERB_GATE (src/runtime_ak_reverb_gate.c, src/ak_reverb_hook.h, card ue4/ak-reverb-gate). */
#include <stdint.h>
#ifndef ABI
#define ABI __attribute__((sysv_abi))
#endif
/* Before the game runs. mode 1: R1a (the stub skips tick-disabled components itself; the helper only counts),
 * 2: R1a + R1b (the helper's 1/60 s gate per component). counting: the dev build's GOW3_PHYSX_QUERY_STATS is on;
 * the stub then calls the helper for every lookup (tick-disabled ones too) and the helper counts each outcome. */
void runtime_ak_reverb_gate_start(int mode, int counting);
/* The stub's helper (System V, guest threads): 1 = run UpdateAkLateReverbComponentList for this component now,
 * 0 = skip it. tick_state: the component's PrimaryComponentTick.TickState byte (0 = tick disabled). */
ABI uint32_t runtime_ak_reverb_gate(uintptr_t component, uint32_t tick_state);
/* The gate's interval and clock unit (for the start-up line and the tests). */
double runtime_ak_reverb_gate_interval_ms(void);
#endif
