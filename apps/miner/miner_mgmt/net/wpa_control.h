#ifndef NEXUS_WPA_CONTROL_H
#define NEXUS_WPA_CONTROL_H

/* Send an already hex-encoded SSID or 32-byte WPA2 PSK through the local
 * supplicant socket. No process is launched. This does not select a network,
 * save credentials, or modify the current connection. Socket operations return
 * -2 for an ambiguous response, -1 for a definite failure, or 0 for success. */
int wpa_set_network_hex(const char *control_path, unsigned network_id,
                        const char *field, const char *hex);
/* An add with an ambiguous response returns -2: the caller must stop and
 * reconcile the supplicant state. On an identified partial failure, id is set
 * so the caller can remove the staged network. */
int wpa_add_disabled(const char *control_path, unsigned *network_id);
int wpa_set_wpa2_personal(const char *control_path, unsigned network_id);
int wpa_remove_network(const char *control_path, unsigned network_id);
/* Set a disabled network to AP mode on the proposed channel 1. This does not
 * select it or configure an IP address, DHCP, regulatory domain, or portal. */
int wpa_set_ap_channel1(const char *control_path, unsigned network_id);
/* Select is unsaved and disables other networks in supplicant memory. */
int wpa_select_network(const char *control_path, unsigned network_id);
/* 1 means this exact network is associated, 0 means it is not; -2 is
 * indeterminate. An IP address and a fresh DHCP lease must be checked separately. */
int wpa_associated(const char *control_path, unsigned network_id);
/* Persists the entire supplicant configuration. The controller must remove the
 * temporary AP and confirm association plus a fresh lease before calling it. */
int wpa_save_config(const char *control_path);
#endif
