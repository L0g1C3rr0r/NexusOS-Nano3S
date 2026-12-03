/* SPDX-License-Identifier: MIT */
#define _GNU_SOURCE
#include "github_ota.h"
#include "aup.h"
#include "hex.h"
#include "sha256.h"
#include <arpa/inet.h>
#include <assert.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static unsigned char fixture[36000];
static size_t received;
static int finished, downloads;
int __real_posix_spawn(pid_t *, const char *, const posix_spawn_file_actions_t *,
        const posix_spawnattr_t *, char *const[], char *const[]);

int __wrap_posix_spawn(pid_t *pid, const char *path, const posix_spawn_file_actions_t *actions,
        const posix_spawnattr_t *attr, char *const args[], char *const env[])
{
    int i = 0;
    while (args[i]) i++;
    assert(!strcmp(path, "/usr/bin/curl"));
    assert(!strcmp(args[i-1], "https://github.com/L0g1C3rr0r/NexusOS-Nano3S/releases/download/rc12/NexusOS-Nano3S-RC12.aup"));
    char *cat[] = {"/bin/cat", "fixture", NULL};
    downloads++;
    return __real_posix_spawn(pid, cat[0], actions, attr, cat, env);
}

int web_upload_open(web_upload *u, const char *path)
{
    (void)path;
    u->fd = 42;
    return 0;
}
int web_upload_write(web_upload *u, const void *p, size_t n)
{
    assert(u->fd == 42 && n <= sizeof fixture - received);
    assert(!memcmp(fixture + received, p, n));
    received += n;
    return 0;
}
void web_upload_abort(web_upload *u) { u->fd = -1; }
int web_upload_finish(web_upload *u, web_upload_status *st)
{
    assert(received == sizeof fixture && github_ota_percent() == 100);
    u->fd = -1;
    st->valid = 1;
    finished++;
    return 0;
}

static void write_fixture(size_t len, int extra)
{
    FILE *f = fopen("fixture", "wb");
    assert(f && fwrite(fixture, 1, len, f) == len);
    if (extra) assert(fputc(1, f) != EOF);
    assert(!fclose(f));
}

static int run(const char *query)
{
    const char *error;
    web_upload_status st = {0};
    received = finished = downloads = 0;
    int rc = github_ota_install(query, "test", &st, &error);
    assert(github_ota_percent() == -1);
    assert((rc == 200) == (finished == 1 && error == NULL));
    return rc;
}

int main(void)
{
    char dir[] = "/tmp/nexus-github-test-XXXXXX", query[128], hex[65];
    unsigned char digest[32];
    struct aup_hdr h = {0};
    assert(mkdtemp(dir) && !chdir(dir));
    strcpy(h.product, "Nano3s");
    strcpy(h.version, "Avalon_Nano3s_nexus_OTA_2026120312_abcdef");
    h.totalsize = htonl(sizeof fixture);
    h.totalbins = htonl(1);
    h.f[0].ofst = htonl(AUP_HDR_SIZE);
    h.f[0].size = htonl(sizeof fixture - AUP_HDR_SIZE);
    memcpy(fixture, &h, sizeof h);
    sha256(fixture, sizeof fixture, digest);
    hex_encode(hex, digest, sizeof digest);
    snprintf(query, sizeof query, "rev=12&size=%zu&sha256=%s", sizeof fixture, hex);
    write_fixture(sizeof fixture, 0);
    assert(run(query) == 200 && downloads == 1);
    assert(run("rev=11") == 400 && !downloads);
    assert(run("rev=../&size=36000") == 400 && !downloads);
    write_fixture(sizeof fixture - 15, 0);
    assert(run(query) == 502 && received < sizeof fixture);
    write_fixture(sizeof fixture, 1);
    assert(run(query) == 502 && received < sizeof fixture);
    fixture[sizeof fixture-1] ^= 1;
    write_fixture(sizeof fixture, 0);
    assert(run(query) == 502 && received == sizeof fixture - 1);
    ((struct aup_hdr *)fixture)->version[0] = 'X';
    write_fixture(sizeof fixture, 0);
    assert(run(query) == 502 && received == 0);
    assert(!unlink("fixture") && !chdir("/") && !rmdir(dir));
    return 0;
}
