/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef MEDIEVIL_RUNTIME_DT_BANK_H
#define MEDIEVIL_RUNTIME_DT_BANK_H
#include "dt_bank_hook.h"
#ifndef ABI
#define ABI __attribute__((sysv_abi))
#endif
/* GOW3_DT_BANK (src/runtime_dt_bank.c): the wrapper the stub jumps to (System V: called by the game), and its setup
 * (the game's own function and FApp::DeltaTime in the loaded image). */
ABI void runtime_dt_bank_tick(void *engine);
void runtime_dt_bank_start(unsigned char *image, const MedievilDtBankSites *s, int mode); /* 1 whole periods, 2 smoothed */
#endif
