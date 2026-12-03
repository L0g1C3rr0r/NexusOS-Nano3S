// SPDX-License-Identifier: MIT
#ifndef NEXUS_WARMUP_H
#define NEXUS_WARMUP_H

#include "telemetry.h"

#define WARMUP_CURRENT "/data/userdata/nexus-warmup.csv"
#define WARMUP_PREVIOUS "/data/userdata/nexus-warmup-previous.csv"
void warmup_sample(const char *current, const char *previous, const char *boot,
        unsigned uptime, const mw_telemetry *sample);

#endif
