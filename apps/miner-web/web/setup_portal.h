// SPDX-License-Identifier: MIT
#ifndef NEXUS_SETUP_PORTAL_H
#define NEXUS_SETUP_PORTAL_H
#include "setup_gate.h"
#include "setup_form.h"
#include <pthread.h>

/* The owner serializes AP lifecycle and closes this portal on every AP exit.
 * submit must be bounded, must copy its input before returning, and must not
 * re-enter this object. 0 means queued, -1 means definitely not queued, and
 * -2 means unknown; unknown blocks retries until the owner reconciles state. */
typedef int (*setup_portal_submit_fn)(const setup_form *form, void *context);
typedef struct {
    pthread_mutex_t lock;
    setup_gate gate;
    char token[33];
    int submitted;
    setup_portal_submit_fn submit;
    void *context;
} setup_portal;
int setup_portal_init(setup_portal *p, setup_portal_submit_fn submit, void *context);
int setup_portal_open(setup_portal *p);
void setup_portal_close(setup_portal *p);
void setup_portal_destroy(setup_portal *p);
int setup_portal_session(setup_portal *p, const char *local, const char *host, char token[33]);
int setup_portal_request(setup_portal *p, const char *local, const char *host, const char *origin,
                         const char *content_type, const char *token, const char *body, size_t len);
#endif
