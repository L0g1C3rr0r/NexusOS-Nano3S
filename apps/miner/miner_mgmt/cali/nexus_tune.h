// SPDX-License-Identifier: MIT
#ifndef NEXUS_TUNE_H
#define NEXUS_TUNE_H

#include <stdint.h>

enum nexus_tune_phase { NT_IDLE, NT_SETTLING, NT_MEASURING, NT_VERIFYING, NT_FINISHED, NT_STOPPED };
enum nexus_tune_result { NT_WAIT, NT_TRIAL, NT_RESTORE, NT_COMMIT };

typedef struct {
    uint64_t now_ms, accepted, rejected;
    uint32_t hardware_errors, pool_session;
    int mode, settled, safety_ok, pool_ok;
    unsigned allowed_modes;
    double ghs, watts;
    int chip_temp_c;
} nexus_tune_sample;

typedef struct {
    double ghs, watts;
    int peak_temp_c;
    uint64_t accepted, rejected;
} nexus_mode_measurement;

typedef struct {
    enum nexus_tune_phase phase;
    int fallback, trial, winner, confirming;
    unsigned remaining;
    uint64_t started, last_tick, stable_since, measured_since, last_observed;
    uint64_t accepted, rejected;
    uint32_t errors, pool_session;
    double ghs_sum, watts_sum, best_ghs, best_watts;
    unsigned samples;
    int peak_temp_c;
    nexus_mode_measurement measured[3];
    const char *reason;
} nexus_tune;

/* Caller applies transient stock modes for NT_TRIAL, drops the override for
 * NT_RESTORE, and persists the reverified winner only on NT_COMMIT. */
enum nexus_tune_result nexus_tune_begin(nexus_tune *s, const nexus_tune_sample *sample);
enum nexus_tune_result nexus_tune_observe(nexus_tune *s, const nexus_tune_sample *sample);
enum nexus_tune_result nexus_tune_cancel(nexus_tune *s, const char *reason);
int nexus_tune_running(const nexus_tune *s);
#endif
