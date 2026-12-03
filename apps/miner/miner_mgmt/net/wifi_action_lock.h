// SPDX-License-Identifier: MIT
#ifndef NEXUS_WIFI_ACTION_LOCK_H
#define NEXUS_WIFI_ACTION_LOCK_H

#define WIFI_ACTION_LOCK_PATH "/run/nexus-wifi-action.lock"

/* Hold this descriptor while setup owns the radio. Acquire after the in-process
 * radio guard and before touching wpa_cli or udhcpc. Returns a descriptor on
 * success or -1 if the hook is running, the file is unsafe, or another error
 * occurs. Never unlink the file: doing so would permit two independent locks. */
int wifi_action_lock_acquire(const char *path);
void wifi_action_lock_release(int fd);
#endif
