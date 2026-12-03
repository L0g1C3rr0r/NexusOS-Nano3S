// SPDX-License-Identifier: MIT
#include "warmup.h"
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* One writer (the web service main loop). Keep at most one record per
 * 30-second uptime bucket. Atomic replacement also handles service restarts. */
static double reading(const char *text)
{
    char *end;
    double v = strtod(text, &end);
    return *text && !*end && isfinite(v) && v >= 0 && v < 1000000 ? v : -1;
}

void warmup_sample(const char *current, const char *previous, const char *boot,
        unsigned uptime, const mw_telemetry *sample)
{
    if (!boot || strlen(boot) != 36 || strspn(boot, "0123456789abcdef-") != 36)
        return;
    char data[8192], temp[256];
    size_t size = 0;
    FILE *fp = fopen(current, "rb");
    if (fp) {
        size = fread(data, 1, sizeof data - 1, fp);
        int ok = !ferror(fp) && feof(fp);
        fclose(fp);
        if (!ok) return;
    } else if (errno != ENOENT) {
        return;
    }
    data[size] = 0;
    if (size && (size < 37 || strncmp(data, boot, 36) || data[36] != '\n')) {
        if (rename(current, previous)) return;
        size = 0;
    }
    if (!size)
        size = (size_t)snprintf(data, sizeof data, "%s\n", boot);
    else if (uptime > 1500 || !sample)
        return;
    if (sample && uptime <= 1500) {
        unsigned last = 0;
        for (char *row = strchr(data, '\n') + 1; *row; ) {
            if (sscanf(row, "%u,", &last) != 1) return;
            row = strchr(row, '\n');
            if (!row) return;
            row++;
        }
        if (size > 37 && last / 30 >= uptime / 30) return;
        int n = snprintf(data + size, sizeof data - size, "%u,%.3f,%.0f,%.0f\n", uptime,
                reading(sample->realtime), reading(sample->clock_mhz), reading(sample->power));
        if (n < 0 || (size_t)n >= sizeof data - size) return;
        size += (size_t)n;
    }
    if (snprintf(temp, sizeof temp, "%s.tmp", current) >= (int)sizeof temp) return;
    fp = fopen(temp, "wb");
    if (!fp) return;
    int ok = fwrite(data, 1, size, fp) == size && !fflush(fp) && !fsync(fileno(fp));
    if (fclose(fp) || !ok || rename(temp, current)) unlink(temp);
}
