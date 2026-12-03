// SPDX-License-Identifier: MIT
#include "nexus_setup_queue.h"
#include <assert.h>
#include <openssl/crypto.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    nexus_setup_queue q;
    nexus_setup_credentials c={.ssid="Home",.ssid_len=4,.password="password",.password_len=8}, out;
    assert(!nexus_setup_queue_init(&q));
    assert(nexus_setup_queue_enqueue(&c,&q)==-1);
    assert(nexus_setup_queue_open(&q)==0);
    assert(nexus_setup_queue_enqueue(&c,&q)==0);
    assert(nexus_setup_queue_open(&q)==-1);
    assert(nexus_setup_queue_enqueue(&c,&q)==-1);
    assert(nexus_setup_queue_take(&q,&out)==1 && !memcmp(out.ssid,"Home",4) && !memcmp(out.password,"password",8));
    assert(!q.pending.password[0]); OPENSSL_cleanse(&out,sizeof out);
    assert(nexus_setup_queue_take(&q,&out)==0 && !out.password[0]);
    assert(nexus_setup_queue_enqueue(&c,&q)==-1);
    assert(nexus_setup_queue_open(&q)==-1);
    nexus_setup_queue_close(&q);
    assert(nexus_setup_queue_open(&q)==0); assert(nexus_setup_queue_enqueue(&c,&q)==0);
    nexus_setup_queue_close(&q); assert(!q.pending.password[0] && nexus_setup_queue_take(&q,&out)==0);
    nexus_setup_queue_destroy(&q); OPENSSL_cleanse(&c,sizeof c);
    puts("Setup request queue tests passed"); return 0;
}
