// SPDX-License-Identifier: MIT
#ifndef NEXUS_SETUP_QUEUE_H
#define NEXUS_SETUP_QUEUE_H
#include "nexus_setup_ipc.h"
#include <pthread.h>

/* A single pending request; the controller opens it only after AP setup is
 * ready, and closes it before the portal or radio is torn down. */
typedef struct {
    pthread_mutex_t lock;
    nexus_setup_credentials pending;
    int accepting, occupied, busy;
} nexus_setup_queue;
int nexus_setup_queue_init(nexus_setup_queue *q);
int nexus_setup_queue_open(nexus_setup_queue *q);
void nexus_setup_queue_close(nexus_setup_queue *q);
void nexus_setup_queue_destroy(nexus_setup_queue *q);
int nexus_setup_queue_enqueue(const nexus_setup_credentials *credentials, void *context);
/* Returns 1 with an owned copy, 0 when empty, -1 for bad arguments. The caller
 * must securely clear the returned credentials after using them. */
int nexus_setup_queue_take(nexus_setup_queue *q, nexus_setup_credentials *out);
#endif
