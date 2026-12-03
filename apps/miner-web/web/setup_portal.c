// SPDX-License-Identifier: MIT
#include "setup_portal.h"
#include <openssl/crypto.h>
#include <string.h>

int setup_portal_init(setup_portal *p, setup_portal_submit_fn submit, void *context)
{
    if (!p || !submit) return -1;
    memset(p, 0, sizeof *p);
    if (pthread_mutex_init(&p->lock, NULL)) return -1;
    p->submit = submit; p->context = context;
    return 0;
}
void setup_portal_close(setup_portal *p)
{
    if (!p) return;
    pthread_mutex_lock(&p->lock);
    setup_gate_end(&p->gate);
    OPENSSL_cleanse(p->token, sizeof p->token);
    p->submitted = 0;
    pthread_mutex_unlock(&p->lock);
}
void setup_portal_destroy(setup_portal *p)
{
    if (!p) return;
    setup_portal_close(p);
    pthread_mutex_destroy(&p->lock);
}
int setup_portal_open(setup_portal *p)
{
    if (!p) return -1;
    pthread_mutex_lock(&p->lock);
    p->submitted = 0;
    int result = setup_gate_begin(&p->gate, p->token);
    pthread_mutex_unlock(&p->lock);
    return result;
}
int setup_portal_session(setup_portal *p, const char *local, const char *host, char token[33])
{
    if (!p || !token) return 503;
    OPENSSL_cleanse(token, 33);
    pthread_mutex_lock(&p->lock);
    int status = 403;
    if (setup_gate_local(&p->gate, local, host)) {
        if (p->submitted) status = 409;
        else { memcpy(token, p->token, 33); status = 200; }
    }
    pthread_mutex_unlock(&p->lock);
    return status;
}
int setup_portal_request(setup_portal *p, const char *local, const char *host, const char *origin,
                         const char *content_type, const char *token, const char *body, size_t len)
{
    if (!p) return 503;
    setup_form form;
    memset(&form, 0, sizeof form);
    pthread_mutex_lock(&p->lock);
    int status = 403;
    if (setup_gate_check(&p->gate, local, host, origin, content_type, token)) {
        if (p->submitted) status = 409;
        else if (setup_form_parse(&form, body, len)) status = 400;
        else {
            int result = p->submit(&form, p->context);
            if (result == 0) { p->submitted = 1; status = 200; }
            else { if (result != -1) p->submitted = 1; status = 503; }
        }
    }
    setup_form_clear(&form);
    pthread_mutex_unlock(&p->lock);
    return status;
}
