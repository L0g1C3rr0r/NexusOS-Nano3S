// SPDX-License-Identifier: MIT
#define _GNU_SOURCE
#include "setup_submit.h"
#include "nexus_setup_wire.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

static void test(const char *reply, int expected)
{
    char dir[]="/tmp/nexus-ipc-XXXXXX", path[100]; assert(mkdtemp(dir));
    snprintf(path,sizeof path,"%s/socket",dir);
    int fd=socket(AF_UNIX,SOCK_SEQPACKET,0); assert(fd>=0);
    struct sockaddr_un addr={.sun_family=AF_UNIX}; memcpy(addr.sun_path,path,strlen(path)+1);
    assert(bind(fd,(struct sockaddr *)&addr,sizeof addr)==0 && listen(fd,1)==0);
    pid_t child=fork(); assert(child>=0);
    if(!child){
        int c=accept(fd,NULL,NULL); unsigned char packet[NEXUS_SETUP_RECORD_SIZE];
        if(c<0 || recv(c,packet,sizeof packet,0)!=sizeof packet) _exit(1);
        if(packet[0]!=NEXUS_SETUP_VERSION || packet[1]!=4 || packet[2]!=8 ||
           memcmp(packet+3,"Home",4) || memcmp(packet+35,"password",8)) _exit(2);
        if(send(c,reply,strlen(reply),0)!=(ssize_t)strlen(reply)) _exit(3);
        close(c); _exit(0);
    }
    setup_form form={.ssid="Home",.ssid_len=4,.password="password",.password_len=8};
    assert(setup_submit_ipc(&form,path)==expected);
    int status; assert(waitpid(child,&status,0)==child && WIFEXITED(status) && WEXITSTATUS(status)==0);
    close(fd); unlink(path); rmdir(dir); setup_form_clear(&form);
}
int main(void)
{
    if(geteuid()!=0){puts("SKIP: mock setup controller must run as root"); return 77;}
    test("QUEUED",0); test("REJECTED",-1); test("INVALID",-2);
    puts("Setup IPC submission tests passed"); return 0;
}
