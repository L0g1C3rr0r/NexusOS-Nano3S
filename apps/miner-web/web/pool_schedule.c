/* SPDX-License-Identifier: MIT */
#include "pool_schedule.h"
#include "cfgwr_client.h"
#include "pool_config.h"
#include "jwrite.h"
#include "../../miner/common/util/file_atomic.h"
#include <dirent.h>
#include <errno.h>
#include <pthread.h>
#include <stdlib.h>
#include <sys/stat.h>

enum { RULES = 8 };
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

int pool_schedule_time(const char *s)
{
    if (!s || strlen(s) != 5 || s[2] != ':' || strspn(s, "0123456789") != 2 ||
            strspn(s + 3, "0123456789") != 2) return -1;
    int hour = atoi(s), minute = atoi(s + 3);
    return hour < 24 && minute < 60 ? hour * 60 + minute : -1;
}

static int path_for(char path[512], const char *config, const char *name)
{
    if (!config) return -1;
    return snprintf(path, 512, "%s.schedule/%s", config, name) < 512 ? 0 : -1;
}

static int entries(const char *config, char times[RULES][6])
{
    char path[512];
    if (path_for(path, config, "") < 0) return -1;
    DIR *dir = opendir(path);
    if (!dir) return errno == ENOENT ? 0 : -1;
    struct dirent *d;
    int count = 0;
    while ((d = readdir(dir))) {
        if (pool_schedule_time(d->d_name) < 0) continue;
        if (count == RULES) { count = -1; break; }
        memcpy(times[count++], d->d_name, 6);
    }
    closedir(dir);
    return count;
}

int pool_schedule_save(const char *config, const char *at, const pool_set *plan)
{
    char path[512], times[RULES][6];
    if (pool_schedule_time(at) < 0 || !plan->count || !pool_plan_valid(plan) ||
            path_for(path, config, "") < 0) return -1;
    pthread_mutex_lock(&lock);
    int rc = -1;
    if (mkdir(path, 0700) == 0 || errno == EEXIST) {
        int n = entries(config, times);
        if (n >= 0 && path_for(path, config, at) == 0 &&
                (n < RULES || access(path, F_OK) == 0)) {
            pool_set only = *plan;
            only.inactive_count = 0;
            rc = pool_config_save(&only, path);
        } else if (n == RULES) rc = -2;
    }
    pthread_mutex_unlock(&lock);
    return rc;
}

int pool_schedule_remove(const char *config, const char *at)
{
    char path[512];
    if (pool_schedule_time(at) < 0 || path_for(path, config, at) < 0) return -1;
    pthread_mutex_lock(&lock);
    int rc = unlink(path);
    if (!rc) fsync_parent_dir(path);
    else if (errno == ENOENT) rc = 0;
    pthread_mutex_unlock(&lock);
    return rc;
}

int pool_schedule_list(const char *config, char *out, size_t cap)
{
    char times[RULES][6], path[512];
    jwriter w;
    jw_init(&w, out, cap);
    jw_obj_open(&w);
    pthread_mutex_lock(&lock);
    int n = entries(config, times);
    for (int i = 0; i < n; i++) {
        pool_set ps = {0};
        if (path_for(path, config, times[i]) < 0 || pool_config_load(&ps, path) <= 0) { n = -1; break; }
        jw_key_obj(&w, times[i]);
        jw_kv_str(&w, "mode", ps.split ? "split" : "failover");
        jw_key_arr(&w, "pools");
        for (int j = 0; j < ps.count; j++) {
            jw_obj_open(&w);
            jw_kv_str(&w, "url", ps.pools[j].url);
            jw_kv_fmt(&w, "percent", "%d", ps.pools[j].percent);
            jw_obj_close(&w);
        }
        jw_arr_close(&w);
        jw_obj_close(&w);
    }
    pthread_mutex_unlock(&lock);
    jw_obj_close(&w);
    return n < 0 || !jw_ok(&w) ? -1 : (int)jw_len(&w);
}

static int apply_plan(pool_set *current, void *arg)
{
    const pool_set *next = arg;
    if (current->split != next->split) {
        current->inactive_count = current->count;
        memcpy(current->inactive, current->pools, sizeof current->pools);
    }
    current->count = next->count;
    current->split = next->split;
    memcpy(current->pools, next->pools, sizeof current->pools);
    return 0;
}

static long long local_day(const struct tm *tm)
{
    return (tm->tm_year + 1900LL) * 10000 + (tm->tm_mon + 1) * 100 + tm->tm_mday;
}

/* Compare civil minutes so a repeated fall-back hour fires once. On boot
 * select only the most recent eligible transition, including yesterday's. */
static void apply_due(const char *config, time_t now)
{
    char times[RULES][6], marker[512], path[512], due_path[512];
    struct tm today;
    if (!localtime_r(&now, &today) || today.tm_year < 124) return;
    int n = entries(config, times);
    if (n <= 0 || path_for(marker, config, ".last") < 0) return;
    long long last = 0;
    FILE *f = fopen(marker, "re");
    if (f) {
        int ok = fscanf(f, "%lld", &last) == 1;
        fclose(f);
        if (!ok) return;
    } else if (errno != ENOENT) return;
    struct tm yesterday = today;
    yesterday.tm_mday--;
    yesterday.tm_hour = 12;
    yesterday.tm_isdst = -1;
    if (mktime(&yesterday) == (time_t)-1) return;
    int minute = today.tm_hour * 60 + today.tm_min;
    long long due = last;
    for (int i = 0; i < n; i++) {
        int at = pool_schedule_time(times[i]);
        long long key = local_day(at <= minute ? &today : &yesterday) * 1440 + at;
        struct stat st;
        struct tm saved;
        if (key <= due || path_for(path, config, times[i]) < 0 || stat(path, &st) ||
                !localtime_r(&st.st_mtime, &saved)) continue;
        long long created = local_day(&saved) * 1440 + saved.tm_hour * 60 + saved.tm_min;
        if (key <= created) continue;
        due = key;
        strcpy(due_path, path);
    }
    if (due == last) return;
    pool_set plan = {0};
    if (pool_config_load(&plan, due_path) <= 0 || cfgwr_update_pools(config, apply_plan, &plan)) return;
    char text[32];
    int len = snprintf(text, sizeof text, "%lld\n", due);
    file_write_atomic(marker, text, len);
}

void pool_schedule_tick(const char *config, time_t now)
{
    pthread_mutex_lock(&lock);
    apply_due(config, now);
    pthread_mutex_unlock(&lock);
}
