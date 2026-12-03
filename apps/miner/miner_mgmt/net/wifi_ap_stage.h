#ifndef NEXUS_WIFI_AP_STAGE_H
#define NEXUS_WIFI_AP_STAGE_H
#include "wifi_stage.h"
#include "setup_identity.h"

/* Creates an unsaved, disabled WPA2 setup AP profile; never activates it.
 * -2 means cleanup is uncertain. The caller must reconcile before continuing. */
int wifi_ap_stage(const wifi_stage_ops *ops, void *ctx,
                  int (*set_ap_channel1)(void *ctx, unsigned id),
                  const setup_identity *identity, unsigned *id);
#endif
