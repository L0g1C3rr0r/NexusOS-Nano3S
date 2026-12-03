/* SPDX-License-Identifier: MIT */
#define _GNU_SOURCE
#include "github_ota.h"
#include "aup.h"
#include "hex.h"
#include "sha256.h"
#include "webform.h"
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#ifndef NEXUS_REVISION
#define NEXUS_REVISION "00"
#endif
#define RELEASE_ROOT "https://github.com/L0g1C3rr0r/NexusOS-Nano3S/releases/download"
#define OTA_LIMIT (64 * 1024 * 1024)
static int progress = -1;

int github_ota_percent(void)
{
    return __atomic_load_n(&progress, __ATOMIC_RELAXED);
}

static int start_download(const char *url, pid_t *pid)
{
    posix_spawn_file_actions_t actions;
    int fds[2], rc;
    char *args[] = {"/usr/bin/curl", "-q", "--fail", "--silent", "--location",
        "--proto", "=https", "--proto-redir", "=https", "--max-redirs", "3",
        "--cacert", "/etc/ssl/certs/ca-certificates.crt", "--connect-timeout", "15",
        "--speed-limit", "1024", "--speed-time", "90", "--max-time", "1800",
        (char *)url, NULL};
    char *env[] = {"LC_ALL=C", NULL};

    if (pipe2(fds, O_CLOEXEC) < 0)
        return -1;
    rc = posix_spawn_file_actions_init(&actions);
    if (!rc) {
        rc = posix_spawn_file_actions_adddup2(&actions, fds[1], STDOUT_FILENO);
        if (!rc)
            rc = posix_spawn(pid, args[0], &actions, NULL, args, env);
        posix_spawn_file_actions_destroy(&actions);
    }
    close(fds[1]);
    if (rc)
        close(fds[0]);
    return rc ? -1 : fds[0];
}

static ssize_t read_retry(int fd, void *buffer, size_t count)
{
    ssize_t n;
    do {
        n = read(fd, buffer, count);
    } while (n < 0 && errno == EINTR);
    return n;
}

static int reap(pid_t pid)
{
    int status;
    pid_t rc;
    do {
        rc = waitpid(pid, &status, 0);
    } while (rc < 0 && errno == EINTR);
    return rc == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

/* Verify the signed version field corresponds to the selected tag. Also check
 * that mm_ota cannot finish its last component before the release's last byte. */
static int header_matches(const struct aup_hdr *h, const char *revision, long size)
{
    const char prefix[] = "Avalon_Nano3s_nexus_OTA_";
    const char *date = h->version + sizeof(prefix) - 1;
    long long end = AUP_HDR_SIZE;
    int count = aup_be32(h->totalbins);
    if (aup_be32(h->totalsize) != size || count <= 0 || count > AUP_MAX_BINS ||
            strncmp(h->product, "Nano3s", sizeof h->product) ||
            strncmp(h->version, prefix, sizeof(prefix) - 1) ||
            memcmp(date + 8, revision, 2) || date[10] != '_')
        return 0;
    for (int i = 0; i < 8; ++i)
        if (!isdigit((unsigned char)date[i]))
            return 0;
    for (int i = 0; i < count; ++i) {
        int length = aup_be32(h->f[i].size);
        if (length <= 0 || aup_be32(h->f[i].ofst) != end)
            return 0;
        end += length;
    }
    return end == size;
}

int github_ota_install(const char *query, const char *socket_path, web_upload_status *result,
        const char **error)
{
    char rev[3], digest[65], length[12], url[192], *tail;
    unsigned char header[AUP_HDR_SIZE], block[16384], expected[32], calculated[32], last = 0;
    struct aup_hdr h;
    sha256_ctx hash;
    web_upload up = {.fd = -1};
    long size, received = 0;
    int fd, status = 502;
    pid_t pid;
    ssize_t n;

    *error = "Invalid release, or it is already installed";
    if (web_form_get(query, "rev", rev, sizeof rev) != 1 || strlen(rev) != 2 ||
            !isdigit((unsigned char)rev[0]) || !isdigit((unsigned char)rev[1]) ||
            !strcmp(NEXUS_REVISION, "00") || strcmp(rev, NEXUS_REVISION) <= 0 ||
            web_form_get(query, "sha256", digest, sizeof digest) != 1 || strlen(digest) != 64 ||
            hex_decode(expected, digest, sizeof expected) ||
            web_form_get(query, "size", length, sizeof length) != 1)
        return 400;
    size = strtol(length, &tail, 10);
    if (*tail || size <= AUP_HDR_SIZE || size > OTA_LIMIT)
        return 400;
    snprintf(url, sizeof url, RELEASE_ROOT "/rc%s/NexusOS-Nano3S-RC%s.aup", rev, rev);
    *error = "GitHub download failed. Check the miner's Internet connection and clock.";
    fd = start_download(url, &pid);
    if (fd < 0)
        return 503;
    __atomic_store_n(&progress, 0, __ATOMIC_RELAXED);
    while (received < AUP_HDR_SIZE) {
        n = read_retry(fd, header + received, AUP_HDR_SIZE - received);
        if (n <= 0)
            goto done;
        received += n;
    }
    memcpy(&h, header, sizeof h);
    if (!header_matches(&h, rev, size)) {
        *error = "GitHub image target, revision or length differs from the selected release";
        goto done;
    }
    *error = "The miner's OTA service refused the release";
    if (web_upload_open(&up, socket_path) || web_upload_write(&up, header, sizeof header))
        goto done;
    sha256_init(&hash);
    sha256_update(&hash, header, sizeof header);
    *error = "Incomplete GitHub download or invalid image checksum";
    while ((n = read_retry(fd, block, sizeof block)) > 0) {
        if (received + n > size)
            goto done;
        received += n;
        sha256_update(&hash, block, (size_t)n);
        /* mm_ota may activate the slot the moment it receives the last byte. */
        if (received == size)
            last = block[--n];
        if (web_upload_write(&up, block, (size_t)n)) {
            *error = "The miner's OTA service rejected the image or stopped receiving";
            goto done;
        }
        __atomic_store_n(&progress, (int)(received * 99LL / size), __ATOMIC_RELAXED);
    }
    if (n < 0 || received != size)
        goto done;
    int ok = reap(pid);
    pid = -1;
    sha256_final(&hash, calculated);
    if (!ok || memcmp(calculated, expected, sizeof calculated))
        goto done;
    *error = "The OTA service stopped receiving the verified image";
    if (web_upload_write(&up, &last, 1))
        goto done;
    __atomic_store_n(&progress, 100, __ATOMIC_RELAXED);
    web_upload_finish(&up, result);
    *error = NULL;
    status = result->valid ? 200 : 202;
done:
    web_upload_abort(&up);
    close(fd);
    if (pid > 0) {
        kill(pid, SIGKILL);
        reap(pid);
    }
    __atomic_store_n(&progress, -1, __ATOMIC_RELAXED);
    return status;
}
