// SPDX-License-Identifier: MIT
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

#include "status.h"
#include "jwrite.h"
#include <stdio.h>

static void pool_flat(jwriter *w, int n, const mc_pool_view *p)
{
    char key[16];
    if (p->known) {
        snprintf(key,sizeof key,"pool_stats%d",n);
        jw_key_obj(w,key);
        jw_kv_fmt(w,"active","%d",p->active);
        jw_kv_fmt(w,"dead","%d",p->dead);
        jw_kv_fmt(w,"chips","%d",p->chips);
        jw_kv_fmt(w,"accepted","%u",p->accepted);
        jw_kv_fmt(w,"rejected","%u",p->rejected);
        if (p->active) {
            jw_kv_fmt(w, "chip_mask", "%u", p->chip_mask);
            jw_kv_fmt(w, "share_trail", "%u", p->share_trail);
            jw_kv_fmt(w, "pulse_session", "%u", p->pulse_session);
        }
        if (p->session_best > 0) jw_kv_fmt(w, "session_best", "%.17g", p->session_best);
        if (p->has_local_rate)
            jw_kv_fmt(w, "local_ths_5m", "%.10g", p->local_ths_5m);
        if (p->has_accepted_rate)
            jw_kv_fmt(w, "accepted_ths_5m", "%.10g", p->accepted_ths_5m);
        if (p->active && p->share_difficulty > 0)
            jw_kv_fmt(w, "share_difficulty", "%.12g", p->share_difficulty);
        if (p->has_share) jw_kv_fmt(w,"share_age","%u",p->share_age);
        jw_obj_close(w);
    }
    snprintf(key, sizeof key, "pool%d", n);
    jw_kv_str(w, key, p->url);
    snprintf(key, sizeof key, "ticker%d", n);
    jw_kv_str(w, key, p->ticker);
    snprintf(key, sizeof key, "coin%d", n);
    jw_kv_str(w, key, p->coin);
    snprintf(key, sizeof key, "worker%d", n);
    jw_kv_str(w, key, p->worker);
    snprintf(key, sizeof key, "passwd%d", n);
    jw_kv_str(w, key, p->passwd);
}

static void chip_fields(jwriter *w, const mc_dashboard *d)
{
    if (!d->chip_count || d->chip_count > MC_PULSE_CHIPS)
        return;
    jw_kv_fmt(w, "speed_window_s", "%u", d->speed_window_s);
    jw_key_arr(w, "chip_stats");
    for (unsigned i = 0; i < d->chip_count; i++) {
        const mc_chip_view *c = &d->chip[i];
        jw_obj_open(w);
        if (c->ghs > 0) {
            jw_kv_fmt(w, "ghs", "%.3f", c->ghs);
            if (c->error_pct >= 0)
                jw_kv_fmt(w, "error_pct", "%.3f", c->error_pct);
        }
        if (c->temp_c > -273)
            jw_kv_fmt(w, "temp_c", "%d", c->temp_c);
        if (c->mv > 0)
            jw_kv_fmt(w, "mv", "%d", c->mv);
        if (c->mhz > 0)
            jw_kv_fmt(w, "mhz", "%.2f", c->mhz);
        if (c->nonces >= 0)
            jw_kv_fmt(w, "nonces", "%lld", c->nonces);
        jw_obj_close(w);
    }
    jw_arr_close(w);
}

static void dashboard_fields(jwriter *w, const mc_dashboard *d)
{
    chip_fields(w, d);
    if (d->lifetime_best > 0) jw_kv_fmt(w, "lifetime_best", "%.17g", d->lifetime_best);
    jw_kv_str(w, "hwtype", d->hwtype);
    jw_kv_str(w, "sys_status", d->sys_status);
    jw_kv_str(w, "elapsed", d->elapsed);
    jw_kv_str(w, "workingmode", d->workingmode);
    jw_kv_str(w, "workingstatus", d->workingstatus);
    jw_kv_str(w, "power", d->power);
    jw_kv_str(w, "realtime_hash", d->realtime_hash);
    jw_kv_str(w, "average_hash", d->average_hash);
    jw_kv_str(w, "accepted", d->accepted);
    jw_kv_str(w, "reject", d->reject);
    jw_kv_str(w, "rejected_percentage", d->rejected_percentage);
    jw_kv_str(w, "fan_status", d->fan_status);
    jw_kv_str(w, "chip_temp_c", d->chip_temp_c);
    jw_kv_str(w, "board_temp_c", d->board_temp_c);
    jw_kv_str(w, "fanr", d->fanr);
    jw_kv_str(w, "clock_mhz", d->clock_mhz);
    jw_kv_str(w, "speed_age_s", d->speed_age_s);
    jw_kv_str(w, "target_c", d->target_c);
    jw_kv_str(w, "fan_floor", d->fan_floor);
    jw_kv_str(w, "fan_custom", d->fan_custom);
    jw_kv_str(w, "asic_status", d->asic_status);
    jw_kv_str(w, "ping", d->ping);
    jw_kv_str(w, "power_status", d->power_status);
    jw_kv_str(w, "pool_status", d->pool_status);
    jw_kv_str(w, "session_phase", d->session_phase);
    jw_kv_str(w, "share_age_s", d->share_age_s);
    jw_kv_str(w, "current_pool", d->current_pool);
    jw_kv_str(w, "address", d->address);
    jw_kv_str(w, "worker", d->worker);
    jw_kv_str(w, "mac", d->mac);
    jw_kv_str(w, "version", d->version);
    jw_kv_str(w, "pool_mode", d->split ? "split" : "failover");
    for (int i = 0; i < 4 && d->split; i++) {
        char key[16];
        snprintf(key, sizeof key, "percent%d", i + 1);
        jw_kv_fmt(w, key, "%d", d->percent[i]);
    }
    for (int i = 0; i < (int)(sizeof d->pool / sizeof d->pool[0]); i++)
        pool_flat(w, i + 1, &d->pool[i]);
}

size_t mc_status_dashboard_json(const mc_dashboard *d, char *buf, size_t cap)
{
    jwriter w;
    jw_init(&w, buf, cap);
    jw_obj_open(&w);
    dashboard_fields(&w, d);
    jw_obj_close(&w);
    return jw_len(&w);
}
