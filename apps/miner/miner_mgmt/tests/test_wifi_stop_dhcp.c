// SPDX-License-Identifier: MIT
#define _GNU_SOURCE
#include "wifi_stop_dhcp.h"
#include <assert.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    if (argc == 5 && !strcmp(argv[1], "-i") && !strcmp(argv[3], "-p")) {
        assert(prctl(PR_SET_NAME, "udhcpc") == 0);
        if (!strcmp(argv[2], "wlan1")) assert(signal(SIGTERM, SIG_IGN) != SIG_ERR);
        FILE *f = fopen(argv[4], "w"); assert(f);
        assert(fprintf(f, "%ld\n", (long)getpid()) > 0 && fclose(f) == 0);
        for (;;) pause();
    }
    char dir[] = "/tmp/nexus-dhcp-stop-XXXXXX", path[128], link[128];
    assert(mkdtemp(dir));
    snprintf(path, sizeof path, "%s/pid", dir);
    snprintf(link, sizeof link, "%s/link", dir);
    assert(wifi_stop_tracked_dhcp(path, "wlan0", 1000) == 0);
    FILE *empty = fopen(path, "w"); assert(empty && fclose(empty) == 0);
    assert(wifi_stop_tracked_dhcp(path, "wlan0", 1000) == -1);
    assert(unlink(path) == 0);
    pid_t child = fork(); assert(child >= 0);
    if (!child) {
        execl("/proc/self/exe", "test-dhcp", "-i", "wlan0", "-p", path, (char *)0);
        _exit(127);
    }
    int seen = 0;
    for (int i = 0; i < 200; i++) {
        if (access(path, F_OK) == 0) { seen = 1; break; }
        usleep(10000);
    }
    assert(seen);
    assert(wifi_find_dhcp_client("wlan0") == 1);
    assert(wifi_find_dhcp_client("wlan1") == 0);
    assert(symlink(path, link) == 0);
    assert(wifi_stop_tracked_dhcp(link, "wlan0", 1000) == -1);
    assert(wifi_stop_tracked_dhcp(path, "eth0", 1000) == -1);
    assert(kill(child, 0) == 0);
    assert(wifi_stop_tracked_dhcp(path, "wlan0", 1000) == 0);
    int status; assert(waitpid(child, &status, 0) == child);
    assert(WIFSIGNALED(status) && WTERMSIG(status) == SIGTERM);
    assert(unlink(link) == 0 && unlink(path) == 0);
    child = fork(); assert(child >= 0);
    if (!child) {
        execl("/proc/self/exe", "test-dhcp", "-i", "wlan1", "-p", path, (char *)0);
        _exit(127);
    }
    seen = 0;
    for (int i = 0; i < 200; i++) {
        if (access(path, F_OK) == 0) { seen = 1; break; }
        usleep(10000);
    }
    assert(seen && wifi_stop_tracked_dhcp(path, "wlan1", 50) == -1);
    assert(wifi_find_dhcp_client("wlan1") == 1);
    assert(kill(child, 0) == 0 && kill(child, SIGKILL) == 0);
    assert(waitpid(child, &status, 0) == child);
    assert(unlink(path) == 0 && rmdir(dir) == 0);
    puts("Tracked DHCP stop verifies process identity and exit");
    return 0;
}
