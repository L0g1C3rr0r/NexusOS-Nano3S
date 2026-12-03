// SPDX-License-Identifier: MIT
#define _GNU_SOURCE
#include "setup_submit.h"
#include "setup_service.h"
#include "nexus_setup_ipc.h"
#include "nexus_setup_queue.h"
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>
int main(void)
{
    if(geteuid()!=0){puts("SKIP: setup IPC server requires root peer"); return 77;}
    char dir[]="/tmp/nexus-bridge-XXXXXX", path[100]; assert(mkdtemp(dir));
    snprintf(path,sizeof path,"%s/control.sock",dir);
    nexus_setup_listener listener;
    assert(nexus_setup_listener_open(&listener,dir)==0);
    pid_t child=fork(); assert(child>=0);
    if(!child){
        nexus_setup_queue q; nexus_setup_credentials c;
        if(nexus_setup_queue_init(&q) || nexus_setup_queue_open(&q)) _exit(1);
        if(nexus_setup_listener_poll(&listener,2000,0,nexus_setup_queue_enqueue,&q)!=1 ||
           nexus_setup_queue_take(&q,&c)!=1) _exit(2);
        const char *chosen = "distinct admin pass";
        unsigned char digest[32];
        assert(EVP_Digest(chosen,strlen(chosen),digest,NULL,EVP_sha256(),NULL)==1);
        int valid=c.ssid_len==4 && !memcmp(c.ssid,"Home",4) &&
                  c.password_len==8 && !memcmp(c.password,"password",8) &&
                  !memcmp(c.admin_digest,digest,sizeof digest);
        OPENSSL_cleanse(&c,sizeof c); nexus_setup_queue_destroy(&q); _exit(valid?0:3);
    }
    setup_service service; char token[33], previous[33];
    assert(setup_service_init(&service,dir,0)==0);
    assert(setup_service_session(&service,"192.168.4.1","192.168.4.1",token)==200);
    memcpy(previous,token,sizeof previous);
    const char *body="ssid=Home&password=password&admin=distinct+admin+pass";
    assert(setup_service_request(&service,"192.168.4.1","192.168.4.1","http://192.168.4.1",
           "application/x-www-form-urlencoded;charset=UTF-8",token,body,strlen(body))==200);
    int st; assert(waitpid(child,&st,0)==child && WIFEXITED(st) && !WEXITSTATUS(st));
    nexus_setup_listener_close(&listener);
    assert(setup_service_session(&service,"192.168.4.1","192.168.4.1",token)==503 && !token[0]);
    assert(nexus_setup_listener_open(&listener,dir)==0);
    assert(setup_service_session(&service,"192.168.4.1","192.168.4.1",token)==200);
    assert(strcmp(previous,token));
    assert(setup_service_request(&service,"192.168.4.1","192.168.4.1","http://192.168.4.1",
           "application/x-www-form-urlencoded;charset=UTF-8",previous,body,strlen(body))==403);
    setup_service_destroy(&service);
    nexus_setup_listener_close(&listener);
    char lock[100]; snprintf(lock,sizeof lock,"%s/lock",dir); unlink(lock); rmdir(dir);
    puts("Setup IPC client and receiver tests passed"); return 0;
}
