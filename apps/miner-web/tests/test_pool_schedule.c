/* SPDX-License-Identifier: MIT */
#include "pool_schedule.h"
#include "pool_config.h"
#include "../../miner/common/util/share_record.h"
#include <assert.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <utime.h>

static int writes;
int cfgwr_update_pools(const char *path, pool_config_update_fn update, void *ctx)
{
    writes++;
    return pool_config_update(path, update, ctx);
}

static time_t moment(int day, int hour, int minute, int dst)
{
    struct tm tm = {.tm_year=126, .tm_mon=9, .tm_mday=day, .tm_hour=hour, .tm_min=minute, .tm_isdst=dst};
    return mktime(&tm);
}

static void save_rule(const char *at, const pool_set *plan, time_t saved)
{
    assert(pool_schedule_save("pools.conf", at, plan) == 0);
    char path[100];
    snprintf(path,sizeof path,"pools.conf.schedule/%s",at);
    struct utimbuf stamp = {saved,saved};
    assert(!utime(path,&stamp));
}

int main(void)
{
    char dir[]="/tmp/nexus-schedule-XXXXXX", json[8192];
    assert(mkdtemp(dir) && !chdir(dir));
    setenv("TZ","America/Denver",1);
    tzset();
    pool_set day={0}, night={0}, active={0};
    pool_init(&day,0,0);
    assert(pool_add(&day,"stratum+tcp://a:3333","worker","private-password")==0);
    night=day;
    assert(pool_add(&night,"stratum+tcp://b:3333","worker","private-password")==1);
    night.split=1;
    night.pools[0].percent=60;
    night.pools[1].percent=40;
    assert(!pool_config_save(&day,"pools.conf"));
    time_t saved=moment(29,12,0,-1);
    save_rule("20:00",&night,saved);
    save_rule("08:00",&day,saved);
    assert(pool_schedule_save("pools.conf","24:00",&night)<0);
    assert(pool_schedule_remove("pools.conf","../xx")<0);
    assert(pool_schedule_list("pools.conf",json,sizeof json)>0 && !strstr(json,"private-password"));
    assert(strstr(json,"20:00") && strstr(json,"60"));
    pool_schedule_tick("pools.conf",saved);
    assert(!writes);
    pool_schedule_tick("pools.conf",moment(29,20,0,-1));
    assert(writes==1 && pool_config_load(&active,"pools.conf")==2 && active.split &&
        active.pools[1].percent==40 && !strcmp(active.pools[1].pass,"private-password"));
    pool_schedule_tick("pools.conf",moment(30,7,30,-1));
    assert(writes==1);
    pool_schedule_tick("pools.conf",moment(30,10,0,-1));
    assert(writes==2 && pool_config_load(&active,"pools.conf")==1 && !active.split);
    assert(!pool_schedule_remove("pools.conf","08:00"));
    assert(!pool_schedule_remove("pools.conf","20:00"));
    save_rule("01:30",&night,saved);
    pool_schedule_tick("pools.conf",moment(32,1,30,1)); /* Nov 1, first 01:30 */
    pool_schedule_tick("pools.conf",moment(32,1,30,0)); /* repeat after DST */
    assert(writes==3);
    assert(!pool_schedule_remove("pools.conf","01:30"));
    double stored=0, after_restart=0;
    share_record_update("best",314159.125,&stored);
    share_record_update("best",4,&after_restart);
    assert(after_restart==314159.125);
    share_record_update("best",400000,&after_restart);
    assert(!share_record_read("best",&stored) && stored==400000);
    unlink("best"); unlink("pools.conf"); unlink("pools.conf.lock");
    unlink("pools.conf.schedule/.last"); rmdir("pools.conf.schedule");
    assert(!chdir("/") && !rmdir(dir));
    return 0;
}
