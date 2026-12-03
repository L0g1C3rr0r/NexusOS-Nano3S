// SPDX-License-Identifier: MIT
#include "nexus_tune.h"
#include <math.h>

/* Benchmarks sample once per five seconds. Shares qualify a local hashrate
 * measurement. Vardiff makes raw share counts unsuitable for ranking modes. */
#define SETTLE_MS 120000u
#define MEASURE_MS 600000u
#define TRIAL_LIMIT_MS 1800000u
#define MAX_TICK_GAP_MS 10000u
#define SAMPLE_MS 5000u
#define MIN_ACCEPTED 16u

int nexus_tune_running(const nexus_tune *s)
{
    return s->phase == NT_SETTLING || s->phase == NT_MEASURING || s->phase == NT_VERIFYING;
}

enum nexus_tune_result nexus_tune_cancel(nexus_tune *s, const char *reason)
{
    if (!nexus_tune_running(s)) return NT_WAIT;
    s->reason = reason;
    s->phase = NT_STOPPED;
    return NT_RESTORE;
}

static enum nexus_tune_result trial(nexus_tune *s, int mode, uint64_t now)
{
    s->trial = mode;
    s->remaining &= ~(1u << mode);
    s->started = s->last_tick = now;
    s->stable_since = s->measured_since = s->last_observed = 0;
    s->ghs_sum = s->watts_sum = 0;
    s->samples = 0;
    s->peak_temp_c = 0;
    s->phase = NT_SETTLING;
    s->reason = s->confirming ? "Confirming selected stock mode" : "Waiting for stock mode to settle";
    return NT_TRIAL;
}

enum nexus_tune_result nexus_tune_begin(nexus_tune *s, const nexus_tune_sample *v)
{
    if (nexus_tune_running(s)) return NT_WAIT;
    *s = (nexus_tune){.phase = NT_STOPPED, .winner = -1, .fallback = v->mode};
    if (v->mode < 0 || v->mode > 2 || !v->safety_ok || !v->settled || !v->pool_ok ||
        !isfinite(v->ghs) || v->ghs <= 0 || !isfinite(v->watts) || v->watts <= 0) {
        s->reason = "Wait for stable mining, power, cooling and an active pool";
        return NT_WAIT;
    }
    s->remaining = v->allowed_modes & 7u;
    if (!(s->remaining & (1u << v->mode)) || !(s->remaining & (s->remaining-1u))) {
        s->reason = "At least two power-eligible modes need completed stock calibration";
        return NT_WAIT;
    }
    s->pool_session = v->pool_session;
    s->errors = v->hardware_errors;
    return trial(s, v->mode, v->now_ms);
}

enum nexus_tune_result nexus_tune_observe(nexus_tune *s, const nexus_tune_sample *v)
{
    if (!nexus_tune_running(s)) return NT_WAIT;
    uint64_t now = v->now_ms;
    if (now < s->last_tick || now - s->last_tick > MAX_TICK_GAP_MS || !v->safety_ok ||
        !(v->allowed_modes & (1u << s->trial)) || s->errors != v->hardware_errors)
        return nexus_tune_cancel(s, "Safety, telemetry or power limit changed");
    s->last_tick = now;
    if (!v->pool_ok || v->pool_session != s->pool_session)
        return nexus_tune_cancel(s, "Pool connection changed");
    if (now - s->started >= TRIAL_LIMIT_MS)
        return nexus_tune_cancel(s, "Insufficient stable time or accepted shares");
    if (v->mode != s->trial || !v->settled) {
        if (s->phase != NT_SETTLING)
            return nexus_tune_cancel(s, "Stock operating point changed during measurement");
        s->stable_since = 0;
        return NT_WAIT;
    }
    if (!isfinite(v->ghs) || v->ghs <= 0 || !isfinite(v->watts) || v->watts <= 0)
        return nexus_tune_cancel(s, "Hashrate or power reading unavailable");
    if (s->phase == NT_SETTLING) {
        if (!s->stable_since) s->stable_since = now;
        if (now - s->stable_since < SETTLE_MS) return NT_WAIT;
        s->phase = s->confirming ? NT_VERIFYING : NT_MEASURING;
        s->reason = s->confirming ? "Rechecking stability and pool shares" : "Measuring hashrate and pool shares";
        s->measured_since = now;
        s->accepted = v->accepted;
        s->rejected = v->rejected;
    }
    if (v->accepted < s->accepted || v->rejected < s->rejected)
        return nexus_tune_cancel(s, "Pool counters were reset");
    if (now - s->last_observed >= SAMPLE_MS) {
        s->last_observed = now;
        s->ghs_sum += v->ghs;
        s->watts_sum += v->watts;
        if (v->chip_temp_c > s->peak_temp_c) s->peak_temp_c = v->chip_temp_c;
        s->samples++;
    }
    uint64_t accepted = v->accepted - s->accepted, rejected = v->rejected - s->rejected;
    if (now - s->measured_since < MEASURE_MS || accepted < MIN_ACCEPTED || s->samples < 100)
        return NT_WAIT;
    if ((double)rejected / ((double)accepted + (double)rejected) > 0.02)
        return nexus_tune_cancel(s, "Share rejection exceeded the trial limit");
    double ghs = s->ghs_sum / s->samples, watts = s->watts_sum / s->samples;
    if (s->confirming) {
        if (ghs < s->best_ghs * 0.95)
            return nexus_tune_cancel(s, "Selected mode did not repeat its hashrate");
        s->reason = "Selected mode verified";
        s->phase = NT_FINISHED;
        return NT_COMMIT;
    }
    s->measured[s->trial] = (nexus_mode_measurement){.ghs = ghs, .watts = watts,
        .peak_temp_c = s->peak_temp_c, .accepted = accepted, .rejected = rejected};
    if (s->winner < 0 || ghs > s->best_ghs || (ghs == s->best_ghs && watts < s->best_watts)) {
        s->winner = s->trial;
        s->best_ghs = ghs;
        s->best_watts = watts;
    }
    for (int mode = 0; mode <= 2; mode++)
        if (s->remaining & (1u << mode)) return trial(s, mode, now);
    s->confirming = 1;
    return trial(s, s->winner, now);
}
