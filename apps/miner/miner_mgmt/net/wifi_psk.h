#ifndef NEXUS_WIFI_PSK_H
#define NEXUS_WIFI_PSK_H
#include <stddef.h>

/* Derive a WPA2-Personal PSK without launching a process. SSID is raw bytes;
 * passphrase is 8..63 printable ASCII bytes. Output buffers are NUL-terminated
 * hex. The caller must securely erase the passphrase and PSK when finished. */
int wifi_derive_psk(const unsigned char *ssid, size_t ssid_len,
                    const char *passphrase, size_t pass_len,
                    char ssid_hex[65], char psk_hex[65]);
#endif
