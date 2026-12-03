// SPDX-License-Identifier: MIT
#ifndef MM_TUNE_H
#define MM_TUNE_H
#include "mm_telem.h"
#include "ctrl_cmds.h"
#include "miner_ipc.h"
#include "mc_set_result.h"

#ifndef NEXUS_TUNE_STATUS
#define NEXUS_TUNE_STATUS "/run/nexus-autotune.status"
#endif
#ifdef NEXUS_AUTOTUNE
void mm_tune_tick(const mm_telem_t *t);
void mm_tune_ingest(const void *data, int len);
mc_set_result mm_tune_command(uint16_t op, const mc_ctrl_cmd *cmd);
int mm_tune_trial_mode(void);
void mm_tune_manual_begin(void);
void mm_tune_manual_end(int applied);
int mm_vf_settled_mode(void);
unsigned mm_power_tune_modes(void);
#endif
#endif
