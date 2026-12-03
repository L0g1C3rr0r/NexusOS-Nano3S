// SPDX-License-Identifier: MIT
#define _GNU_SOURCE
#include "wpa_control.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

static void run_case(const char *reply, int expected)
{
    char dir[] = "/tmp/nexus-status-XXXXXX", path[100];
    assert(mkdtemp(dir));
    snprintf(path, sizeof path, "%s/socket", dir);
    int fd = socket(AF_UNIX, SOCK_DGRAM, 0); assert(fd >= 0);
    struct sockaddr_un addr = { .sun_family = AF_UNIX };
    memcpy(addr.sun_path, path, strlen(path) + 1);
    assert(bind(fd, (struct sockaddr *)&addr, sizeof addr) == 0);
    pid_t child = fork(); assert(child >= 0);
    if (!child) {
        char buf[32]; struct sockaddr_un peer; socklen_t len = sizeof peer;
        ssize_t n = recvfrom(fd, buf, sizeof buf - 1, 0, (struct sockaddr *)&peer, &len);
        if (n < 0) _exit(1);
        buf[n] = 0;
        if (strcmp(buf, "STATUS")) _exit(2);
        if (sendto(fd, reply, strlen(reply), 0, (struct sockaddr *)&peer, len) != (ssize_t)strlen(reply)) _exit(3);
        _exit(0);
    }
    assert(wpa_associated(path, 7) == expected);
    int status;
    assert(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    close(fd); unlink(path); rmdir(dir);
}
static void command_case(const char *command, const char *reply, int expected)
{
    char dir[] = "/tmp/nexus-select-XXXXXX", path[100];
    assert(mkdtemp(dir)); snprintf(path, sizeof path, "%s/socket", dir);
    int fd = socket(AF_UNIX, SOCK_DGRAM, 0); assert(fd >= 0);
    struct sockaddr_un addr = { .sun_family = AF_UNIX };
    memcpy(addr.sun_path, path, strlen(path) + 1);
    assert(bind(fd, (struct sockaddr *)&addr, sizeof addr) == 0);
    pid_t child = fork(); assert(child >= 0);
    if (!child) {
        char buf[64]; struct sockaddr_un peer; socklen_t len = sizeof peer;
        ssize_t n = recvfrom(fd, buf, sizeof buf - 1, 0, (struct sockaddr *)&peer, &len);
        if (n < 0) _exit(1);
        buf[n] = 0;
        if (strcmp(buf, command)) _exit(2);
        if (sendto(fd, reply, strlen(reply), 0, (struct sockaddr *)&peer, len) != (ssize_t)strlen(reply)) _exit(3);
        _exit(0);
    }
    assert((!strcmp(command, "SAVE_CONFIG") ? wpa_save_config(path) : wpa_select_network(path, 7)) == expected);
    int status;
    assert(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    close(fd); unlink(path); rmdir(dir);
}
int main(void)
{
    run_case("wpa_state=COMPLETED\nid=7\n", 1);
    run_case("wpa_state=COMPLETED\nid=8\n", 0);
    run_case("wpa_state=SCANNING\n", 0);
    run_case("wpa_state=COMPLETED\n", -2);
    run_case("wpa_state=COMPLETED\nid=7\nid=8\n", -2);
    run_case("wpa_state=COMPLETED\nid=7x\n", -2);
    command_case("SELECT_NETWORK 7", "OK\n", 0);
    command_case("SELECT_NETWORK 7", "FAIL\n", -1);
    command_case("SELECT_NETWORK 7", "unexpected\n", -2);
    command_case("SAVE_CONFIG", "OK\n", 0);
    command_case("SAVE_CONFIG", "unexpected\n", -2);
    puts("Wi-Fi association identity tests passed");
    return 0;
}
