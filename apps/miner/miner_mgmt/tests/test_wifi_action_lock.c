// SPDX-License-Identifier: MIT
#define _GNU_SOURCE
#include "wifi_action_lock.h"
#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void)
{
    char dir[] = "/tmp/nexus-action-lock-XXXXXX", path[128], link[128];
    assert(mkdtemp(dir));
    assert(snprintf(path, sizeof path, "%s/lock", dir) > 0);
    assert(snprintf(link, sizeof link, "%s/link", dir) > 0);
    int fd = wifi_action_lock_acquire(path);
    assert(fd >= 0);
    assert(fcntl(fd, F_GETFD) & FD_CLOEXEC);
    assert(wifi_action_lock_acquire(path) == -1);
    assert(symlink(path, link) == 0);
    assert(wifi_action_lock_acquire(link) == -1);
    pid_t child = fork(); assert(child >= 0);
    if (child == 0) {
        close(fd);
        _exit(wifi_action_lock_acquire(path) == -1 ? 0 : 1);
    }
    int status; assert(waitpid(child, &status, 0) == child);
    assert(WIFEXITED(status) && WEXITSTATUS(status) == 0);
    wifi_action_lock_release(fd);
    fd = wifi_action_lock_acquire(path); assert(fd >= 0);
    wifi_action_lock_release(fd);
    assert(chmod(path, 0666) == 0);
    assert(wifi_action_lock_acquire(path) == -1);
    assert(unlink(link) == 0 && unlink(path) == 0 && rmdir(dir) == 0);
    puts("Wi-Fi action lock tests passed");
    return 0;
}
