#ifndef NEXUS_WIFI_STAGE_H
#define NEXUS_WIFI_STAGE_H
#include <stddef.h>

typedef struct {
    int (*add_disabled)(void *ctx, unsigned *network_id);
    int (*set_wpa_psk)(void *ctx, unsigned network_id);
    int (*set_hex)(void *ctx, unsigned network_id, const char *field, const char *hex);
    int (*remove)(void *ctx, unsigned network_id);
} wifi_stage_ops;

/* Stage only: never select or save. Return 0 on success, -1 on failure with
 * clean rollback, -2 for any ambiguous operation or failed removal. If the id
 * is known and removal fails it remains available to the caller. */
int wifi_stage_personal(const wifi_stage_ops *ops, void *ctx,
                        const unsigned char *ssid, size_t ssid_len,
                        const char *passphrase, size_t pass_len, unsigned *id);
#endif
