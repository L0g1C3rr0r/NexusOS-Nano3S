// SPDX-License-Identifier: MIT
#define _GNU_SOURCE
#include "wifi_stop_dhcp.h"
#include <errno.h>
#include <dirent.h>
#include <fcntl.h>
#include <limits.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

static int read_small(const char *path, char *buf, size_t size, int nofollow)
{
    int fd = open(path, O_RDONLY | O_CLOEXEC | O_NONBLOCK | (nofollow ? O_NOFOLLOW : 0));
    if (fd < 0) return -1;
    struct stat st;
    if (fstat(fd, &st) || !S_ISREG(st.st_mode)) { close(fd); errno = EINVAL; return -1; }
    ssize_t n = read(fd, buf, size - 1);
    char extra;
    ssize_t more = n >= 0 ? read(fd, &extra, 1) : -1;
    int saved_errno = errno;
    close(fd);
    if (n <= 0 || more != 0) {
        errno = n < 0 || more < 0 ? saved_errno : EINVAL;
        return -1;
    }
    buf[n] = 0;
    return (int)n;
}

static int matches_process(pid_t pid, const char *pidfile, const char *interface)
{
    char path[64], buf[4096];
    snprintf(path, sizeof path, "/proc/%ld/comm", (long)pid);
    int n = read_small(path, buf, sizeof buf, 0);
    if (n <= 0 || strcmp(buf, "udhcpc\n")) return 0;
    snprintf(path, sizeof path, "/proc/%ld/cmdline", (long)pid);
    n = read_small(path, buf, sizeof buf, 0);
    if (n <= 0 || buf[n - 1] != 0) return 0;
    int iface_ok = 0, pidfile_ok = 0;
    for (int i = 0; i < n;) {
        const char *arg = buf + i;
        size_t len = strnlen(arg, (size_t)(n - i));
        if (len == (size_t)(n - i)) return 0;
        i += (int)len + 1;
        if ((!strcmp(arg, "-i") || !strcmp(arg, "-p")) && i < n) {
            const char *value = buf + i;
            size_t value_len = strnlen(value, (size_t)(n - i));
            if (value_len == (size_t)(n - i)) return 0;
            if (!strcmp(arg, "-i") && !strcmp(value, interface)) iface_ok = 1;
            if (!strcmp(arg, "-p") && !strcmp(value, pidfile)) pidfile_ok = 1;
            i += (int)value_len + 1;
        }
    }
    return iface_ok && pidfile_ok;
}

/* 1: interface matches; 0: a different explicit interface; -1: unknown. */
static int command_interface(const char *buf, int n, const char *interface)
{
    int found = 0, matched = 0;
    if (n <= 0 || buf[n - 1] != 0) return -1;
    for (int i = 0; i < n;) {
        const char *arg = buf + i;
        size_t len = strnlen(arg, (size_t)(n - i));
        if (len == (size_t)(n - i)) return -1;
        i += (int)len + 1;
        const char *value = NULL;
        if (!strcmp(arg, "-i")) {
            if (i >= n) return -1;
            value = buf + i;
            size_t vlen = strnlen(value, (size_t)(n - i));
            if (vlen == (size_t)(n - i)) return -1;
            i += (int)vlen + 1;
        } else if (arg[0] == '-' && arg[1] == 'i' && arg[2]) {
            value = arg + 2;
        }
        if (value) { found++; if (!strcmp(value, interface)) matched = 1; }
    }
    return matched ? 1 : found == 1 ? 0 : -1;
}

int wifi_find_dhcp_client(const char *interface)
{
    if (!interface || !*interface) return -1;
    DIR *proc = opendir("/proc");
    if (!proc) return -1;
    int result = 0;
    for (;;) {
        errno = 0;
        struct dirent *entry = readdir(proc);
        if (!entry) { if (errno) result = -1; break; }
        char *end;
        long pid = strtol(entry->d_name, &end, 10);
        if (!entry->d_name[0] || *end || pid <= 1 || pid > INT_MAX) continue;
        char path[64], buf[4096];
        snprintf(path, sizeof path, "/proc/%ld/comm", pid);
        int n = read_small(path, buf, sizeof buf, 0);
        if (n < 0) { if (errno == ENOENT || errno == ESRCH) continue; result = -1; break; }
        if (strcmp(buf, "udhcpc\n")) continue;
        snprintf(path, sizeof path, "/proc/%ld/cmdline", pid);
        n = read_small(path, buf, sizeof buf, 0);
        if (n < 0) { if (errno == ENOENT || errno == ESRCH) continue; result = -1; break; }
        int match = command_interface(buf, n, interface);
        if (match != 0) { result = match; break; }
    }
    closedir(proc);
    return result;
}

int wifi_stop_tracked_dhcp(const char *pidfile, const char *interface, int timeout_ms)
{
#if defined(SYS_pidfd_open) && defined(SYS_pidfd_send_signal)
    char buf[32], *end;
    if (!pidfile || !interface || !*interface || timeout_ms < 0) return -1;
    int n = read_small(pidfile, buf, sizeof buf, 1);
    if (n < 0) return errno == ENOENT ? 0 : -1;
    errno = 0;
    long pid = strtol(buf, &end, 10);
    if (errno || pid <= 1 || pid > INT_MAX || (*end != '\n' && *end != '\0') ||
        (*end == '\n' && end[1] != '\0')) return -1;
    int fd = (int)syscall(SYS_pidfd_open, (pid_t)pid, 0);
    if (fd < 0) return errno == ESRCH ? 0 : -1;
    struct pollfd pfd = { .fd = fd, .events = POLLIN };
    int ready = poll(&pfd, 1, 0);
    if (ready == 1 && (pfd.revents & POLLIN)) { close(fd); return 0; }
    if (ready != 0 || !matches_process((pid_t)pid, pidfile, interface) ||
        syscall(SYS_pidfd_send_signal, fd, SIGTERM, NULL, 0) != 0) {
        close(fd);
        return -1;
    }
    ready = poll(&pfd, 1, timeout_ms);
    close(fd);
    return ready == 1 && (pfd.revents & POLLIN) ? 0 : -1;
#else
    (void)pidfile; (void)interface; (void)timeout_ms;
    return -1;
#endif
}
