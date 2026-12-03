// SPDX-License-Identifier: MIT
#define _GNU_SOURCE
#include "setup_service.h"
#include "setup_submit.h"
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void disconnect_service(setup_service *s)
{
    setup_portal_close(&s->portal);
    if (s->socket_ref >= 0) close(s->socket_ref);
    s->socket_ref = -1; s->device = 0; s->inode = 0;
}
static int refresh_service(setup_service *s)
{
    struct stat dir_st, sock_st;
    int fd = -1;
    if (lstat(s->dir, &dir_st) || !S_ISDIR(dir_st.st_mode) || dir_st.st_uid != s->owner ||
        (dir_st.st_mode & 077)) goto unavailable;
    fd = open(s->path, O_PATH | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0 || fstat(fd, &sock_st) || !S_ISSOCK(sock_st.st_mode) ||
        sock_st.st_uid != s->owner || (sock_st.st_mode & 077)) goto unavailable;
    if (s->socket_ref >= 0 && s->device == sock_st.st_dev && s->inode == sock_st.st_ino) {
        close(fd); return 0;
    }
    disconnect_service(s);
    s->socket_ref = fd; s->device = sock_st.st_dev; s->inode = sock_st.st_ino;
    if (setup_portal_open(&s->portal)) { disconnect_service(s); return -1; }
    return 0;
unavailable:
    if (fd >= 0) close(fd);
    disconnect_service(s);
    return -1;
}
int setup_service_init(setup_service *s, const char *dir, uid_t owner)
{
    if (!s || !dir) return -1;
    memset(s, 0, sizeof *s); s->socket_ref = -1; s->owner = owner;
    int d = snprintf(s->dir, sizeof s->dir, "%s", dir);
    int p = snprintf(s->path, sizeof s->path, "%s/control.sock", dir);
    if (d < 0 || d >= (int)sizeof s->dir || p < 0 || p >= (int)sizeof s->path) return -1;
    if (pthread_mutex_init(&s->lock, NULL)) return -1;
    if (setup_portal_init(&s->portal, setup_submit_ipc, s->path)) {
        pthread_mutex_destroy(&s->lock); return -1;
    }
    return 0;
}
void setup_service_destroy(setup_service *s)
{
    if (!s) return;
    pthread_mutex_lock(&s->lock); disconnect_service(s); pthread_mutex_unlock(&s->lock);
    setup_portal_destroy(&s->portal); pthread_mutex_destroy(&s->lock);
}
int setup_service_session(setup_service *s, const char *local, const char *host, char token[33])
{
    if (!s || !token) return 503;
    pthread_mutex_lock(&s->lock);
    int rc = refresh_service(s) ? 503 : setup_portal_session(&s->portal, local, host, token);
    if (rc != 200) memset(token, 0, 33);
    pthread_mutex_unlock(&s->lock); return rc;
}
int setup_service_request(setup_service *s, const char *local, const char *host, const char *origin,
                          const char *content_type, const char *token, const char *body, size_t len)
{
    if (!s) return 503;
    pthread_mutex_lock(&s->lock);
    int rc = refresh_service(s) ? 503 : setup_portal_request(&s->portal, local, host, origin,
                                                            content_type, token, body, len);
    pthread_mutex_unlock(&s->lock); return rc;
}
