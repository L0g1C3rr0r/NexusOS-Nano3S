/* SPDX-License-Identifier: MIT */
/*
 * Copyright (c) 2026, Canaan Creative Co., Ltd.
 *
 * For the licensing terms, see the LICENSE file (MIT License).
 *
 * NO WARRANTY. The Software is provided "AS IS", without warranty of any kind, express or
 * implied, including but not limited to the warranties of merchantability, fitness for a
 * particular purpose and non-infringement. In no event shall the authors or copyright
 * holders be liable for any claim, damages or other liability arising from, out of or in
 * connection with the Software or the use or other dealings in the Software.
 */

#ifndef STATUS_H
#define STATUS_H

#include <stddef.h>

/* One configured pool as dashboard text */
typedef struct {
    const char *url;
    const char *worker;
    const char *passwd;
    const char *ticker, *coin;
    int known, active, dead, chips, has_share;
    unsigned accepted, rejected, share_age;
    unsigned chip_mask, share_trail, pulse_session;
    int has_accepted_rate, has_local_rate;
    double accepted_ths_5m, local_ths_5m, share_difficulty, session_best;
} mc_pool_view;

#define MC_PULSE_CHIPS 12
typedef struct {
    int temp_c, mv;
    double mhz, ghs, error_pct;
    long long nonces;
} mc_chip_view;

/* Dashboard fields as preformatted text, one per JSON key of the same name */
typedef struct {
    double lifetime_best;
    unsigned speed_window_s, chip_count;
    mc_chip_view chip[MC_PULSE_CHIPS];
    const char  *hwtype; /* hardware model name */
    const char  *sys_status;
    const char  *elapsed;     /* run time since core_miner start, s */
    const char  *workingmode; /* work mode index */
    const char  *workingstatus;
    const char  *power;
    const char  *realtime_hash;
    const char  *average_hash;
    const char  *accepted;
    const char  *reject;
    const char  *rejected_percentage;
    const char  *fan_status;
    const char  *chip_temp_c, *board_temp_c;
    const char  *session_phase, *share_age_s;
    const char  *fanr; /* fan duty, percent */
    const char *clock_mhz, *speed_age_s, *target_c, *fan_floor, *fan_custom;
    const char  *asic_status;
    const char  *ping;
    const char  *power_status;
    const char  *pool_status;
    const char  *current_pool;
    const char  *address; /* active pool URL */
    const char  *worker;  /* active worker name */
    const char  *mac;     /* MAC address, "xx:xx:xx:xx:xx:xx" */
    const char  *version;
    int split, percent[4];
    mc_pool_view pool[4]; /* pools, emitted as pool1..3, worker1..3, passwd1..3 */
} mc_dashboard;

size_t mc_status_dashboard_json(const mc_dashboard *d, char *buf, size_t cap);

#endif /* STATUS_H */
