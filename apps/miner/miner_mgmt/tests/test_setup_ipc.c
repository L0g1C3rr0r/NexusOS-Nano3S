// SPDX-License-Identifier: MIT
#define _GNU_SOURCE
#include "nexus_setup_ipc.h"
#include "nexus_setup_wire.h"
#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>
static int enqueue(const nexus_setup_credentials *c, void *ctx)
{
    (void)ctx;
    assert(c->ssid_len==4 && !memcmp(c->ssid,"Home",4));
    assert(c->password_len==8 && !memcmp(c->password,"password",8));
    return 0;
}
static void run(int malformed)
{
    int fd[2]; assert(socketpair(AF_UNIX,SOCK_SEQPACKET,0,fd)==0);
    pid_t child=fork(); assert(child>=0);
    if(!child){close(fd[0]); int rc=nexus_setup_ipc_receive(fd[1],getuid(),enqueue,NULL); close(fd[1]); _exit(rc?1:0);}
    close(fd[1]); unsigned char packet[NEXUS_SETUP_RECORD_SIZE]={NEXUS_SETUP_VERSION,4,8};
    memcpy(packet+3,"Home",4); memcpy(packet+35,"password",8);
    if(malformed) packet[97]=1;
    assert(send(fd[0],packet,sizeof packet,0)==sizeof packet);
    char reply[16]; ssize_t n=recv(fd[0],reply,sizeof reply,0);
    assert(malformed ? n==8 && !memcmp(reply,"REJECTED",8) : n==6 && !memcmp(reply,"QUEUED",6));
    close(fd[0]); int st; assert(waitpid(child,&st,0)==child && WIFEXITED(st) && !WEXITSTATUS(st));
}
static void listener_test(void)
{
    char dir[]="/tmp/nexus-listener-XXXXXX", path[108], lock[108]; assert(mkdtemp(dir));
    nexus_setup_listener l, other;
    assert(nexus_setup_listener_open(&l, dir)==0);
    snprintf(path,sizeof path,"%s/control.sock",dir); snprintf(lock,sizeof lock,"%s/lock",dir);
    struct stat st; assert(!stat(path,&st) && S_ISSOCK(st.st_mode) && !(st.st_mode & 077));
    assert(nexus_setup_listener_open(&other, dir)==-1);
    pid_t child=fork(); assert(child>=0);
    if(!child){
        int fd=socket(AF_UNIX,SOCK_SEQPACKET,0); struct sockaddr_un addr={.sun_family=AF_UNIX};
        memcpy(addr.sun_path,path,strlen(path)+1);
        if(fd<0 || connect(fd,(struct sockaddr *)&addr,sizeof addr)) _exit(1);
        unsigned char packet[NEXUS_SETUP_RECORD_SIZE]={NEXUS_SETUP_VERSION,4,8}; memcpy(packet+3,"Home",4); memcpy(packet+35,"password",8);
        if(send(fd,packet,sizeof packet,0)!=sizeof packet) _exit(2);
        char reply[16]; ssize_t n=recv(fd,reply,sizeof reply,0);
        if(n!=6 || memcmp(reply,"QUEUED",6)) _exit(3);
        close(fd); _exit(0);
    }
    assert(nexus_setup_listener_poll(&l,1000,getuid(),enqueue,NULL)==1);
    int stc; assert(waitpid(child,&stc,0)==child && WIFEXITED(stc) && !WEXITSTATUS(stc));
    nexus_setup_listener_close(&l);
    int f=open(path,O_CREAT|O_WRONLY,0600); assert(f>=0); close(f);
    assert(nexus_setup_listener_open(&l,dir)==-1 && !stat(path,&st) && S_ISREG(st.st_mode));
    unlink(path); unlink(lock); rmdir(dir);
}
int main(void) { run(0); run(1); listener_test(); puts("Setup IPC receiver tests passed"); return 0; }
