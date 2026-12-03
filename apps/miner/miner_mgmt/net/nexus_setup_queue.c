// SPDX-License-Identifier: MIT
#include "nexus_setup_queue.h"
#include <openssl/crypto.h>
#include <string.h>

int nexus_setup_queue_init(nexus_setup_queue *q)
{
    if (!q) return -1;
    memset(q, 0, sizeof *q);
    return pthread_mutex_init(&q->lock, NULL) ? -1 : 0;
}
void nexus_setup_queue_close(nexus_setup_queue *q)
{
    if (!q) return;
    pthread_mutex_lock(&q->lock);
    q->accepting = q->occupied = q->busy = 0;
    OPENSSL_cleanse(&q->pending, sizeof q->pending);
    pthread_mutex_unlock(&q->lock);
}
int nexus_setup_queue_open(nexus_setup_queue *q)
{
    if (!q) return -1;
    pthread_mutex_lock(&q->lock);
    int rc = -1;
    if (!q->accepting && !q->occupied && !q->busy) {
        OPENSSL_cleanse(&q->pending, sizeof q->pending);
        q->accepting = 1; rc = 0;
    }
    pthread_mutex_unlock(&q->lock);
    return rc;
}
void nexus_setup_queue_destroy(nexus_setup_queue *q)
{
    if (!q) return;
    nexus_setup_queue_close(q);
    pthread_mutex_destroy(&q->lock);
}
int nexus_setup_queue_enqueue(const nexus_setup_credentials *credentials, void *context)
{
    nexus_setup_queue *q = context;
    if (!q || !credentials) return -1;
    pthread_mutex_lock(&q->lock);
    int rc = -1;
    if (q->accepting && !q->occupied) {
        q->pending = *credentials; q->occupied = q->busy = 1; q->accepting = 0; rc = 0;
    }
    pthread_mutex_unlock(&q->lock);
    return rc;
}
int nexus_setup_queue_take(nexus_setup_queue *q, nexus_setup_credentials *out)
{
    if (!q || !out) return -1;
    OPENSSL_cleanse(out, sizeof *out);
    pthread_mutex_lock(&q->lock);
    int found = q->occupied;
    if (found) {
        *out = q->pending;
        OPENSSL_cleanse(&q->pending, sizeof q->pending);
        q->occupied = 0;
    }
    pthread_mutex_unlock(&q->lock);
    return found;
}
