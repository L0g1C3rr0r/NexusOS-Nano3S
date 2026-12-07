/* SPDX-License-Identifier: MIT */
#ifndef NEXUS_POOL_SCHEDULE_H
#define NEXUS_POOL_SCHEDULE_H
#include "pool.h"
#include <time.h>
#include <stddef.h>
int pool_schedule_time(const char *s);
int pool_schedule_save(const char *config, const char *at, const pool_set *plan);
int pool_schedule_remove(const char *config, const char *at);
int pool_schedule_list(const char *config, char *out, size_t cap);
void pool_schedule_tick(const char *config, time_t now);
#endif
