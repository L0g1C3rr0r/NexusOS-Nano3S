// SPDX-License-Identifier: MIT
#include "setup_portal.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static int submit(const setup_form *f, void *context)
{
    int *calls = context; ++*calls;
    assert(!strcmp((const char *)f->ssid, "Home") && !strcmp(f->password, "password"));
    return *calls == 1 ? -1 : (*calls == 3 ? -2 : 0);
}
int main(void)
{
    setup_portal p; char token[33], stale[33]; int calls=0;
    const char *local="192.168.4.1", *host="192.168.4.1", *origin="http://192.168.4.1";
    const char *type="application/x-www-form-urlencoded;charset=UTF-8", *body="ssid=Home&password=password";
    assert(!setup_portal_init(&p, submit, &calls));
    assert(setup_portal_session(&p,local,host,token)==403);
    assert(!setup_portal_open(&p));
    assert(setup_portal_session(&p,local,host,token)==200);
    memcpy(stale,token,sizeof stale);
    assert(setup_portal_request(&p,"192.168.1.5",host,origin,type,token,body,strlen(body))==403 && !calls);
    assert(setup_portal_request(&p,local,host,origin,type,token,"ssid=Home",9)==400 && !calls);
    assert(setup_portal_request(&p,local,host,origin,type,token,body,strlen(body))==503 && calls==1);
    assert(setup_portal_request(&p,local,host,origin,type,token,body,strlen(body))==200 && calls==2);
    assert(setup_portal_request(&p,local,host,origin,type,token,body,strlen(body))==409 && calls==2);
    setup_portal_close(&p);
    assert(setup_portal_session(&p,local,host,token)==403);
    assert(!setup_portal_open(&p));
    assert(setup_portal_request(&p,local,host,origin,type,stale,body,strlen(body))==403);
    assert(setup_portal_session(&p,local,host,token)==200);
    assert(setup_portal_request(&p,local,host,origin,type,token,body,strlen(body))==503 && calls==3);
    assert(setup_portal_request(&p,local,host,origin,type,token,body,strlen(body))==409 && calls==3);
    setup_portal_destroy(&p);
    puts("Setup portal session tests passed");
    return 0;
}
