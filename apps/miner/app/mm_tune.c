// SPDX-License-Identifier: MIT
#include "mm_tune.h"
#include "mm_internal.h"
#include "mm_cfgstore.h"
#include "mm_factory.h"
#include "mm_fan.h"
#include "mm_vf.h"
#include "mm_ota.h"
#include "board_desc.h"
#include "cali.h"
#include "fan_dev.h"
#include "file_atomic.h"
#include "jwrite.h"
#include "nexus_tune.h"
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static nexus_tune session;
static atomic_int trial_mode = -1;
static mc_tune_stats counters;
static uint64_t counters_at;
static uint32_t starting_core;
static int starting_mv, start_requested, initialized;

/* The V/F thread sees only an admitted stock mode. A supervisor restart
 * clears this override without making any NAND change. */
int mm_tune_trial_mode(void) { return atomic_load(&trial_mode); }

static const char *mode_name(int mode)
{
    static const char *const names[] = {"Low", "Medium", "High"};
    return mode >= 0 && mode < 3 ? names[mode] : "Unknown";
}

static void write_comparison(const char *status)
{
    char buf[1536];
    jwriter w;
    jw_init(&w, buf, sizeof buf);
    jw_obj_open(&w);
    jw_kv_str(&w, "status", status);
    jw_kv_fmt(&w, "winner", "%d", session.phase == NT_FINISHED ? session.winner : -1);
    jw_key_arr(&w, "modes");
    for (int i = 0; i < 3; i++) {
        const nexus_mode_measurement *m = &session.measured[i];
        jw_obj_open(&w);
        jw_kv_fmt(&w, "mode", "%d", i);
        if (m->ghs > 0) {
            jw_kv_fmt(&w, "ths", "%.4f", m->ghs / 1000.0);
            jw_kv_fmt(&w, "watts", "%.2f", m->watts);
            jw_kv_fmt(&w, "peak_temp_c", "%d", m->peak_temp_c);
            jw_kv_fmt(&w, "accepted", "%llu", (unsigned long long)m->accepted);
            jw_kv_fmt(&w, "rejected", "%llu", (unsigned long long)m->rejected);
        }
        jw_obj_close(&w);
    }
    jw_arr_close(&w);
    jw_obj_close(&w);
    if (!jw_ok(&w) || file_write_atomic(NEXUS_TUNE_STATUS ".json", buf, jw_len(&w)))
        osif_log(OSIF_LOG_WARN, "Could not update tuning comparison");
}

static void status_write(void)
{
    char status[192];
    int n;
    if (nexus_tune_running(&session))
        n = snprintf(status, sizeof status, "Testing %s. %s. Original mode: %s.",
                     mode_name(session.trial), session.reason, mode_name(session.fallback));
    else if (session.phase == NT_FINISHED)
        n = snprintf(status, sizeof status, "Saved %s. %.2f TH/s during its comparison.",
                     mode_name(session.winner), session.best_ghs / 1000.);
    else
        n = snprintf(status, sizeof status, "%s", session.reason ? session.reason : "Idle");
    if (n > 0 && (size_t)n < sizeof status && file_write_atomic(NEXUS_TUNE_STATUS, status, (size_t)n))
        osif_log(OSIF_LOG_WARN, "Could not update tuning status");
    write_comparison(status);
}

static void drop_trial(void)
{
    if (atomic_exchange(&trial_mode, -1) >= 0)
        mm_fan_target_apply(mm_workmode_running());
}

void mm_tune_manual_begin(void) { pthread_mutex_lock(&lock); }

void mm_tune_manual_end(int applied)
{
    if (applied && (nexus_tune_running(&session) || start_requested)) {
        start_requested = 0;
        nexus_tune_cancel(&session, "Manual stock mode selected");
        session.reason = "Manual stock mode selected";
        drop_trial();
        status_write();
    }
    pthread_mutex_unlock(&lock);
}

void mm_tune_ingest(const void *data, int len)
{
    if (!data || len != (int)sizeof counters) return;
    pthread_mutex_lock(&lock);
    memcpy(&counters, data, sizeof counters);
    counters_at = osif_now_ms();
    pthread_mutex_unlock(&lock);
}

mc_set_result mm_tune_command(uint16_t op, const mc_ctrl_cmd *cmd)
{
    (void)op;
    pthread_mutex_lock(&lock);
    mc_set_result result = MC_SET_OK;
    if (!strcmp(cmd->v.text, "start") && !nexus_tune_running(&session) && !start_requested) {
        start_requested = 1;
        session = (nexus_tune){.reason = "Checking calibrated modes and mining telemetry"};
        status_write();
    } else if (!strcmp(cmd->v.text, "cancel")) {
        start_requested = 0;
        if (nexus_tune_cancel(&session, "Cancelled by owner") == NT_RESTORE) drop_trial();
        if (session.phase == NT_IDLE) session.reason = "Cancelled by owner";
        status_write();
    } else {
        result = MC_SET_ERR_ARG;
    }
    pthread_mutex_unlock(&lock);
    return result;
}

static nexus_tune_sample sample(const mm_telem_t *t)
{
    int mode = mm_workmode_running();
    int budget = mm_power_budget();
    uint64_t vf_at = mm_vf_beat_ms();
    uint64_t now = osif_now_ms();
    mm_periph p = {0};
    mm_vf_snapshot(&p);
    cali_param cp = {0};
    uint8_t aged = 0;
    int calibration_ok = !cali_resolve(CALI_INI_PATH, g_board.max_asic, (uint8_t)mode, 0, &cp, &aged);
    int settled = mm_vf_settled_mode() == mode;
    int temp_limit = cp.temp + 5;
    if (temp_limit > FAN_PID_TEMP_MAX - 5) temp_limit = FAN_PID_TEMP_MAX - 5;
    int safe = !g_startup_errors && !atomic_load(&g_fault_off) && !mm_asic_stopped() &&
               !atomic_load(&g_rebooting) && !atomic_load(&g_ota_reboot) && !mm_ota_transfer_active() &&
               !mm_factory_in_progress() && !mm_cfgstore_frozen() &&
               t->poll_fresh && t->asic_live && t->core_live && t->in_work &&
               t->asic_chips == g_board.max_asic && t->temp_valid_chips == t->asic_chips &&
               t->tmax > 0 && t->tmax <= temp_limit && fan_dev_get_rpm(0) > 0 &&
               calibration_ok && aged && vf_at && now >= vf_at && now - vf_at <= 10000 &&
               p.ps_valid && !p.ps_err && budget > 0 && t->pout_w > 0 &&
               t->pout_w <= budget && (!settled || (unsigned)t->pout_w <= cp.max_pout + PD_POWER_RESERVE_W) &&
               t->ps_vout_mv > 0 && (int64_t)t->ps_vout_mv * 10 >= (int64_t)starting_mv * 9;
    return (nexus_tune_sample){.now_ms=now, .accepted=counters.accepted, .rejected=counters.rejected,
        .hardware_errors=counters.verify_errors, .pool_session=counters.session,
        .mode=mode, .settled=settled, .safety_ok=safe,
        .pool_ok=counters_at && now >= counters_at && now-counters_at <= 10000 &&
                 counters.connected && counters.core_pid == starting_core && t->job_gap_s < 120,
        .allowed_modes=mm_power_tune_modes(), .ghs=t->ghs_spd, .watts=t->pout_w,
        .chip_temp_c=t->tmax};
}

void mm_tune_tick(const mm_telem_t *t)
{
    pthread_mutex_lock(&lock);
    if (!initialized) { initialized = 1; status_write(); }
    if (!start_requested && !nexus_tune_running(&session)) {
        pthread_mutex_unlock(&lock);
        return;
    }
    int begin = start_requested;
    start_requested = 0;
    if (begin) {
        starting_core = counters.core_pid;
        starting_mv = t->ps_vout_mv;
    }
    /* Core/VF heartbeats can arrive after the main loop sampled its clock. */
    nexus_tune_sample v = sample(t);
    enum nexus_tune_phase previous = session.phase;
    enum nexus_tune_result action = begin ? nexus_tune_begin(&session, &v) : nexus_tune_observe(&session, &v);
    if (action == NT_TRIAL && !(mm_power_tune_modes() & (1u << session.trial)))
        action = nexus_tune_cancel(&session, "Power or calibration changed before the next trial");
    if (action == NT_TRIAL) {
        atomic_store(&trial_mode, session.trial);
        mm_fan_target_apply((uint8_t)session.trial);
    } else if (action == NT_RESTORE) {
        drop_trial();
    } else if (action == NT_COMMIT) {
        char mode[] = {(char)('0' + session.winner), 0};
        const char *keys[] = {CALI_WORKMODE_KEY}, *values[] = {mode};
        if (!(mm_power_tune_modes() & (1u << session.winner)) ||
            mm_cfgstore_commit(CALI_WORKMODE_SECT, keys, values, 1)) {
            session.phase = NT_STOPPED;
            session.reason = "Could not save the verified mode";
        }
        drop_trial();
    }
    if (begin || action != NT_WAIT || session.phase != previous) status_write();
    pthread_mutex_unlock(&lock);
}
