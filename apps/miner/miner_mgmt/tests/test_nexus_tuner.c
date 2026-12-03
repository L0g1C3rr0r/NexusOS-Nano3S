// SPDX-License-Identifier: MIT
/* Drive the shipping supervisor and policy with a virtual clock and board readings. */
#include "mm_tune.h"
#include "mm_internal.h"
#include "mm_cfgstore.h"
#include "mm_factory.h"
#include "mm_ota.h"
#include "mm_vf.h"
#include "mm_fan.h"
#include "board_desc.h"
#include "cali.h"
#include "fan_dev.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

board_desc_t g_board = {.max_asic = 12};
_Atomic int g_ota_reboot, g_rebooting, g_fault_off;
uint32_t g_startup_errors;
static uint64_t clock_ms = 1000;
static int saved_mode = 1, commits, fail_commit, fan_mode, rpm = 2000, ota;
static int speed_percent = 100;
static unsigned eligible = 7;
static mc_tune_stats stats = {.core_pid=123, .session=2, .connected=1};
static mm_telem_t tel = {.poll_fresh=1, .tmax=65, .temp_valid_chips=12, .in_work=1,
    .asic_live=1, .core_live=1, .ps_vout_mv=20000, .asic_chips=12};

void osif_log(osif_loglvl_t lvl, const char *fmt, ...) { (void)lvl; (void)fmt; }
uint64_t osif_now_ms(void) { return clock_ms; }
int mm_asic_stopped(void) { return 0; }
int mm_factory_in_progress(void) { return 0; }
int mm_cfgstore_frozen(void) { return 0; }
int mm_ota_transfer_active(void) { return ota; }
uint64_t mm_vf_beat_ms(void) { return clock_ms; }
int fan_dev_get_rpm(int fan) { assert(fan == 0); return rpm; }
void mm_vf_snapshot(mm_periph *p) { p->ps_valid = 1; }
uint16_t mm_power_budget(void) { return 140; }
unsigned mm_power_tune_modes(void) { return eligible; }
uint8_t mm_workmode_running(void)
{
    int override = mm_tune_trial_mode();
    return override < 0 ? saved_mode : override;
}
int mm_vf_settled_mode(void) { return mm_workmode_running(); }
void mm_fan_target_apply(uint8_t mode) { fan_mode = mode; }
int cali_resolve(const char *path, uint16_t chips, uint8_t mode, int8_t level,
                 cali_param *cp, uint8_t *aged)
{
    assert(path && chips == 12 && level == 0);
    *cp = (cali_param){.temp = 80, .max_pout = 130};
    *aged = !!(eligible & (1u << mode));
    return 0;
}
int mm_cfgstore_commit(const char *sect, const char *const *keys, const char *const *values, size_t n)
{
    assert(!strcmp(sect,CALI_WORKMODE_SECT) && n == 1 && !strcmp(keys[0],CALI_WORKMODE_KEY));
    commits++;
    if (fail_commit) return -1;
    saved_mode = atoi(values[0]);
    return 0;
}
static void command(const char *text)
{
    mc_ctrl_cmd cmd = {.op=CTRL_OP_AUTOTUNE};
    snprintf(cmd.v.text, sizeof cmd.v.text, "%s", text);
    assert(mm_tune_command(cmd.op, &cmd) == MC_SET_OK);
}
static void tick(int shares)
{
    static const int speed[] = {4000, 5000, 5500};
    int mode = mm_workmode_running();
    clock_ms += 5000;
    stats.accepted += shares;
    tel.ghs_spd = speed[mode] * speed_percent / 100.;
    tel.pout_w = 60 + mode * 30;
    mm_tune_ingest(&stats,sizeof stats);
    mm_tune_tick(&tel);
}
static void start(void)
{
    command("start");
    tick(1);
    assert(mm_tune_trial_mode() == saved_mode);
}
static void expect_status(const char *needle)
{
    FILE *f = fopen(NEXUS_TUNE_STATUS, "r");
    char line[192];
    assert(f && fgets(line, sizeof line, f) && strstr(line,needle));
    fclose(f);
}
static void complete(int allow_save)
{
    const int order[] = {1, 0, 2, 2};
    int before = commits;
    start();
    for (unsigned i = 0; i < sizeof order/sizeof order[0]; i++) {
        assert(mm_tune_trial_mode() == order[i] && commits == before && saved_mode == 1);
        for (int sample = 0; sample < 145; sample++) tick(1);
    }
    assert(commits == before + 1 && mm_tune_trial_mode() == -1);
    assert(saved_mode == (allow_save ? 2 : 1) && fan_mode == saved_mode);
    expect_status(allow_save ? "Saved High" : "Could not save");
    FILE *report = fopen(NEXUS_TUNE_STATUS ".json", "r");
    char data[1536];
    assert(report && fgets(data, sizeof data, report));
    fclose(report);
    assert(strstr(data, allow_save ? "\"winner\":2" : "\"winner\":-1"));
    assert(strstr(data, "\"mode\":2,\"ths\":5.5000,\"watts\":120.00,\"peak_temp_c\":65"));
    assert(strstr(data, "\"mode\":0,\"ths\":4.0000"));
}
int main(void)
{
    complete(1);
    saved_mode = 1;
    fail_commit = 1;
    complete(0);
    int before = commits;
    start();
    for (int i=0; i<3*145; i++) tick(1);
    speed_percent = 90;
    for (int i=0; i<145; i++) tick(1);
    speed_percent = 100;
    expect_status("did not repeat");
    assert(mm_tune_trial_mode() == -1 && commits == before && saved_mode == 1);
    start(); command("cancel"); expect_status("Cancelled by owner");
    start(); mm_tune_manual_begin(); mm_tune_manual_end(1); expect_status("Manual stock mode");
    start(); rpm=0; tick(1); rpm=2000; expect_status("Safety");
    start(); ota=1; tick(1); ota=0; expect_status("Safety");
    start(); tel.ps_vout_mv=16000; tick(1); tel.ps_vout_mv=20000; expect_status("Safety");
    start(); stats.core_pid++; tick(1); expect_status("Pool connection changed");
    start(); stats.session++; tick(1); expect_status("Pool connection changed");
    start(); clock_ms+=11000; tick(1); expect_status("Safety");
    start(); stats.verify_errors++; tick(1); expect_status("Safety");
    start();
    for (int i=0; i<360; i++) tick(0);
    expect_status("Insufficient stable time");
    start();
    for (int i=0; i<145; i++) { stats.rejected++; tick(1); }
    expect_status("Share rejection");
    start();
    eligible &= ~1u;
    for (int i=0; i<145; i++) tick(1);
    expect_status("before the next trial");
    assert(commits == before && mm_tune_trial_mode() == -1 && fan_mode == 1);
    unlink(NEXUS_TUNE_STATUS);
    unlink(NEXUS_TUNE_STATUS ".json");
    return 0;
}
