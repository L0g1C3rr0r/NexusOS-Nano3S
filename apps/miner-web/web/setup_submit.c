// SPDX-License-Identifier: MIT
#define _GNU_SOURCE
#include "setup_submit.h"
#include "nexus_setup_wire.h"
#include <errno.h>
#include <openssl/crypto.h>
#include <poll.h>
#include <stddef.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

/* Fixed-size wire record: version, lengths, SSID and passphrase. The receiver
 * must independently validate every field and erase its copy. */
int setup_submit_ipc(const setup_form *f, void *context)
{
    const char *path = context ? (const char *)context : NEXUS_SETUP_SOCKET;
    unsigned char packet[NEXUS_SETUP_RECORD_SIZE] = {0}; char reply[16];
    struct sockaddr_un address = { .sun_family = AF_UNIX };
    struct ucred peer; socklen_t peerlen = sizeof peer;
    int fd = -1, rc = -1;
    if (!f || !path || !f->ssid_len || f->ssid_len > NEXUS_SETUP_SSID_MAX ||
        f->password_len < 8 || f->password_len > NEXUS_SETUP_PASS_MAX ||
        strnlen(path, sizeof address.sun_path) >= sizeof address.sun_path) goto done;
    memcpy(address.sun_path, path, strlen(path) + 1);
    fd = socket(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    if (fd < 0 || connect(fd, (struct sockaddr *)&address, sizeof address) < 0 ||
        getsockopt(fd, SOL_SOCKET, SO_PEERCRED, &peer, &peerlen) < 0 || peer.uid != 0) goto done;
    packet[0] = NEXUS_SETUP_VERSION; packet[1] = (unsigned char)f->ssid_len; packet[2] = (unsigned char)f->password_len;
    memcpy(packet + NEXUS_SETUP_SSID_OFFSET, f->ssid, f->ssid_len);
    memcpy(packet + NEXUS_SETUP_PASS_OFFSET, f->password, f->password_len);
    memcpy(packet + NEXUS_SETUP_ADMIN_OFFSET, f->admin_digest, sizeof f->admin_digest);
    if (send(fd, packet, sizeof packet, MSG_NOSIGNAL) != sizeof packet) goto done;
    rc = -2; /* Once sent, a missing reply is not a definite rejection. */
    struct pollfd pfd = { .fd = fd, .events = POLLIN };
    if (poll(&pfd, 1, 3000) != 1 || !(pfd.revents & POLLIN)) goto done;
    ssize_t n = recv(fd, reply, sizeof reply, MSG_TRUNC);
    if (n == 6 && !memcmp(reply, "QUEUED", 6)) rc = 0;
    else if (n == 8 && !memcmp(reply, "REJECTED", 8)) rc = -1;
done:
    if (fd >= 0) close(fd);
    OPENSSL_cleanse(packet, sizeof packet);
    OPENSSL_cleanse(reply, sizeof reply);
    return rc;
}
