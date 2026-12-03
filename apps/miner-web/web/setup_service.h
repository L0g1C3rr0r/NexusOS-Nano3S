// SPDX-License-Identifier: MIT
#ifndef NEXUS_SETUP_SERVICE_H
#define NEXUS_SETUP_SERVICE_H
#include "setup_portal.h"
#include <sys/types.h>

/* The controller's root-only socket exists only while its AP setup is active.
 * Holding an O_PATH descriptor prevents an unlinked socket inode being reused
 * without rotating the portal token. */
typedef struct {
    pthread_mutex_t lock;
    setup_portal portal;
    char dir[108], path[108];
    int socket_ref;
    dev_t device; ino_t inode;
    uid_t owner;
} setup_service;
int setup_service_init(setup_service *s, const char *dir, uid_t owner);
void setup_service_destroy(setup_service *s);
int setup_service_session(setup_service *s, const char *local, const char *host, char token[33]);
int setup_service_request(setup_service *s, const char *local, const char *host, const char *origin,
                          const char *content_type, const char *token, const char *body, size_t len);
#endif
