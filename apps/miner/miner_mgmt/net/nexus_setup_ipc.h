// SPDX-License-Identifier: MIT
#ifndef NEXUS_SETUP_IPC_H
#define NEXUS_SETUP_IPC_H
#include <stddef.h>
#include <sys/types.h>
typedef struct {
    unsigned char ssid[32]; size_t ssid_len;
    char password[64]; size_t password_len;
    unsigned char admin_digest[32];
} nexus_setup_credentials;
/* Called synchronously; copy inputs if needed and erase every retained copy.
 * Return 0 queued, -1 definitely rejected, otherwise uncertain. */
typedef int (*nexus_setup_enqueue_fn)(const nexus_setup_credentials *, void *);
/* Serves one connected SEQPACKET socket. This does not create a listener.
 * The production caller must pass uid 0 and own a root-only socket directory. */
int nexus_setup_ipc_receive(int fd, uid_t expected_uid, nexus_setup_enqueue_fn enqueue, void *ctx);

typedef struct { int fd, lock_fd, bound; char path[108]; } nexus_setup_listener;
/* dir must be owned by this process's effective user and inaccessible to other
 * users; one locked listener per directory. Call only from a dedicated thread. */
int nexus_setup_listener_open(nexus_setup_listener *listener, const char *dir);
int nexus_setup_listener_poll(nexus_setup_listener *listener, int timeout_ms,
                              uid_t expected_uid, nexus_setup_enqueue_fn enqueue, void *ctx);
void nexus_setup_listener_close(nexus_setup_listener *listener);
#endif
