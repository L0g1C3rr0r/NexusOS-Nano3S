// SPDX-License-Identifier: MIT
#define _GNU_SOURCE
#include "wifi_action_lock.h"
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

int wifi_action_lock_acquire(const char *path)
{
    struct stat st;
    if (!path) return -1;
    int fd = open(path, O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
    if (fd < 0) return -1;
    if (fstat(fd, &st) || !S_ISREG(st.st_mode) || st.st_uid != geteuid() ||
        (st.st_mode & 077) || st.st_nlink != 1 || flock(fd, LOCK_EX | LOCK_NB)) {
        close(fd);
        return -1;
    }
    return fd;
}

void wifi_action_lock_release(int fd)
{
    if (fd >= 0) close(fd);
}
