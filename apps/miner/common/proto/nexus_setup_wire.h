// SPDX-License-Identifier: MIT
#ifndef NEXUS_SETUP_WIRE_H
#define NEXUS_SETUP_WIRE_H
/* Local setup IPC protocol v2. The optional dashboard digest follows the Wi-Fi fields. */
#define NEXUS_SETUP_VERSION 2
#define NEXUS_SETUP_SSID_MAX 32
#define NEXUS_SETUP_PASS_MAX 63
#define NEXUS_SETUP_SSID_OFFSET 3
#define NEXUS_SETUP_PASS_OFFSET (NEXUS_SETUP_SSID_OFFSET + NEXUS_SETUP_SSID_MAX)
#define NEXUS_SETUP_ADMIN_OFFSET (NEXUS_SETUP_PASS_OFFSET + NEXUS_SETUP_PASS_MAX)
#define NEXUS_SETUP_RECORD_SIZE (NEXUS_SETUP_ADMIN_OFFSET + 32)
#define NEXUS_SETUP_SOCKET "/run/nexus-setup/control.sock"
#endif
