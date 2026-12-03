#define _POSIX_C_SOURCE 200809L
#include "wifi_ap_stage.h"
#include <limits.h>
#include <string.h>

int wifi_ap_stage(const wifi_stage_ops *ops, void *ctx,
                  int (*set_ap_channel1)(void *ctx, unsigned id),
                  const setup_identity *identity, unsigned *id)
{
    if (!id) return -1;
    *id = UINT_MAX;
    if (!ops || !set_ap_channel1 || !identity) return -1;
    size_t s = strnlen(identity->ssid, sizeof identity->ssid);
    size_t p = strnlen(identity->password, sizeof identity->password);
    if (!s || s == sizeof identity->ssid || p == sizeof identity->password) return -1;
    int rc = wifi_stage_personal(ops, ctx, (const unsigned char *)identity->ssid, s,
                                 identity->password, p, id);
    if (rc != 0) return rc;
    int ap_rc = set_ap_channel1(ctx, *id);
    if (ap_rc == 0) return 0;
    if (ops->remove(ctx, *id) != 0) return -2;
    *id = UINT_MAX;
    return ap_rc == -2 ? -2 : -1;
}
