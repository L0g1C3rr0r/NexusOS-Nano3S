// SPDX-License-Identifier: MIT
#ifndef NEXUS_WIFI_STOP_DHCP_H
#define NEXUS_WIFI_STOP_DHCP_H

/* Called only while both setup radio locks are held. A verified pidfd protects
 * against signalling a reused PID. Success means the pidfile was absent or its
 * verified process exited; it does not rule out untracked DHCP clients. The
 * controller must separately verify there is no such client and must not start
 * AP mode after any error. This function never removes the pidfile. */
int wifi_stop_tracked_dhcp(const char *pidfile, const char *interface,
                           int timeout_ms);
/* Inspect running udhcpc processes. Returns 1 if one targets interface, 0 if
 * none were found, -1 if inspection is incomplete. This is only a snapshot;
 * the caller must prevent new clients and account for daemonization races. */
int wifi_find_dhcp_client(const char *interface);
#endif
