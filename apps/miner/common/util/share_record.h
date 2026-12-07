/* SPDX-License-Identifier: MIT */
#ifndef NEXUS_SHARE_RECORD_H
#define NEXUS_SHARE_RECORD_H
#include "file_atomic.h"
#include <errno.h>
#include <math.h>

#define SHARE_RECORD_PATH "/data/userconfig/nexus-best-share"

static inline int share_record_read(const char *path, double *value)
{
    FILE *f = fopen(path, "re");
    if (!f) return errno == ENOENT ? 0 : -1;
    double n;
    char extra;
    int ok = fscanf(f, "%lf %c", &n, &extra) == 1 && !ferror(f) && isfinite(n) && n > 0;
    fclose(f);
    if (ok) *value = n;
    return ok ? 0 : -1;
}

/* The core mining process is the sole writer. Only new records reach NAND. */
static inline void share_record_update(const char *path, double peak, double *saved)
{
    double previous = 0;
    if (!isfinite(peak) || peak <= *saved || share_record_read(path, &previous) < 0) return;
    if (previous >= peak) {
        *saved = previous;
        return;
    }
    char text[48];
    int len = snprintf(text, sizeof text, "%.17g\n", peak);
    if (len > 0 && len < (int)sizeof text && file_write_atomic(path, text, len) == 0)
        *saved = peak;
}
#endif
