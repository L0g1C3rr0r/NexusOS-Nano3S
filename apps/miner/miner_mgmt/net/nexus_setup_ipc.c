// SPDX-License-Identifier: MIT
#define _GNU_SOURCE
#include "nexus_setup_ipc.h"
#include "nexus_setup_wire.h"
#include <openssl/crypto.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/file.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

void nexus_setup_listener_close(nexus_setup_listener *l)
{
    if (!l) return;
    if (l->fd >= 0) close(l->fd);
    if (l->bound && l->path[0]) unlink(l->path);
    if (l->lock_fd >= 0) close(l->lock_fd);
    l->fd = l->lock_fd = -1; l->bound = 0; l->path[0] = 0;
}

int nexus_setup_listener_open(nexus_setup_listener *l, const char *dir)
{
    char lock_path[108]; struct stat st;
    struct sockaddr_un address = { .sun_family = AF_UNIX };
    if (!l || !dir) return -1;
    *l = (nexus_setup_listener){ .fd = -1, .lock_fd = -1 };
    int n = snprintf(l->path, sizeof l->path, "%s/control.sock", dir);
    int m = snprintf(lock_path, sizeof lock_path, "%s/lock", dir);
    if (n < 0 || n >= (int)sizeof l->path || m < 0 || m >= (int)sizeof lock_path) goto fail;
    if (mkdir(dir, 0700) && errno != EEXIST) goto fail;
    if (lstat(dir, &st) || !S_ISDIR(st.st_mode) || st.st_uid != geteuid() || (st.st_mode & 077)) goto fail;
    l->lock_fd = open(lock_path, O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
    if (l->lock_fd < 0 || fstat(l->lock_fd, &st) || !S_ISREG(st.st_mode) ||
        st.st_uid != geteuid() || (st.st_mode & 077) || flock(l->lock_fd, LOCK_EX | LOCK_NB)) goto fail;
    if (!lstat(l->path, &st)) {
        if (!S_ISSOCK(st.st_mode) || st.st_uid != geteuid()) goto fail;
        int probe = socket(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
        if (probe < 0) goto fail;
        memcpy(address.sun_path, l->path, strlen(l->path) + 1);
        int connected = connect(probe, (struct sockaddr *)&address, sizeof address);
        int connect_errno = errno;
        close(probe);
        if (connected == 0 || connect_errno != ECONNREFUSED || unlink(l->path)) goto fail;
    } else if (errno != ENOENT) goto fail;
    l->fd = socket(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0);
    if (l->fd < 0) goto fail;
    memcpy(address.sun_path, l->path, strlen(l->path) + 1);
    if (bind(l->fd, (struct sockaddr *)&address, sizeof address)) goto fail;
    l->bound = 1;
    if (chmod(l->path, 0600) || listen(l->fd, 4)) goto fail;
    return 0;
fail:
    nexus_setup_listener_close(l);
    return -1;
}

int nexus_setup_listener_poll(nexus_setup_listener *l, int timeout_ms,
                              uid_t expected_uid, nexus_setup_enqueue_fn enqueue, void *ctx)
{
    if (!l || l->fd < 0 || timeout_ms < 0 || !enqueue) return -1;
    struct pollfd pfd = { .fd = l->fd, .events = POLLIN };
    int ready = poll(&pfd, 1, timeout_ms);
    if (ready == 0) return 0;
    if (ready != 1 || !(pfd.revents & POLLIN)) return -1;
    int fd = accept4(l->fd, NULL, NULL, SOCK_CLOEXEC);
    if (fd < 0) return -1;
    int result = nexus_setup_ipc_receive(fd, expected_uid, enqueue, ctx);
    close(fd);
    return result == 0 ? 1 : -1;
}

int nexus_setup_ipc_receive(int fd, uid_t expected_uid, nexus_setup_enqueue_fn enqueue, void *ctx)
{
    unsigned char packet[NEXUS_SETUP_RECORD_SIZE] = {0}; nexus_setup_credentials cred = {0};
    struct ucred peer; socklen_t peerlen = sizeof peer;
    int rc = -1, accepted = 0;
    if (fd < 0 || !enqueue || getsockopt(fd, SOL_SOCKET, SO_PEERCRED, &peer, &peerlen) ||
        peer.uid != expected_uid) goto done;
    struct pollfd pfd = { .fd = fd, .events = POLLIN };
    if (poll(&pfd, 1, 3000) != 1 || !(pfd.revents & POLLIN)) goto done;
    ssize_t n = recv(fd, packet, sizeof packet, MSG_TRUNC);
    if (n != sizeof packet || packet[0] != NEXUS_SETUP_VERSION || !packet[1] || packet[1] > NEXUS_SETUP_SSID_MAX ||
        packet[2] < 8 || packet[2] > NEXUS_SETUP_PASS_MAX) goto reject;
    for (size_t i = 0; i < NEXUS_SETUP_SSID_MAX; i++)
        if ((i < packet[1] && !packet[NEXUS_SETUP_SSID_OFFSET+i]) || (i >= packet[1] && packet[NEXUS_SETUP_SSID_OFFSET+i])) goto reject;
    for (size_t i = 0; i < NEXUS_SETUP_PASS_MAX; i++) {
        unsigned char c = packet[NEXUS_SETUP_PASS_OFFSET+i];
        if ((i < packet[2] && (c < 32 || c > 126)) || (i >= packet[2] && c)) goto reject;
    }
    cred.ssid_len = packet[1]; cred.password_len = packet[2];
    memcpy(cred.ssid, packet + NEXUS_SETUP_SSID_OFFSET, cred.ssid_len);
    memcpy(cred.password, packet + NEXUS_SETUP_PASS_OFFSET, cred.password_len);
    memcpy(cred.admin_digest, packet + NEXUS_SETUP_ADMIN_OFFSET, sizeof cred.admin_digest);
    accepted = enqueue(&cred, ctx);
    if (accepted != 0 && accepted != -1) goto done;
    if (accepted == 0) {
        if (send(fd, "QUEUED", 6, MSG_NOSIGNAL) != 6) goto done;
    } else {
reject:
        if (send(fd, "REJECTED", 8, MSG_NOSIGNAL) != 8) goto done;
    }
    rc = 0;
done:
    OPENSSL_cleanse(packet, sizeof packet);
    OPENSSL_cleanse(&cred, sizeof cred);
    return rc;
}
