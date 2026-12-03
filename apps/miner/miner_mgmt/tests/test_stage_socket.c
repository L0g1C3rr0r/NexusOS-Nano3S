#define _GNU_SOURCE
#include "wifi_stage.h"
#include "wpa_control.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

static int add(void *ctx, unsigned *id) { return wpa_add_disabled(ctx, id); }
static int psk(void *ctx, unsigned id) { return wpa_set_wpa2_personal(ctx, id); }
static int set(void *ctx, unsigned id, const char *field, const char *value)
{ return wpa_set_network_hex(ctx, id, field, value); }
static int remove_net(void *ctx, unsigned id) { return wpa_remove_network(ctx, id); }

static void server_run(int fd, int fail_psk)
{
    static const char *const commands[] = {
        "ADD_NETWORK", "DISABLE_NETWORK 7", "SET_NETWORK 7 key_mgmt WPA-PSK",
        "SET_NETWORK 7 proto RSN", "SET_NETWORK 7 ssid 49454545",
        "SET_NETWORK 7 psk f42c6fc52df0ebef9ebb4b90b38a5f902e83fe1b135a70e23aed762e9710a12e",
        "REMOVE_NETWORK 7"
    };
    for (unsigned i = 0; i < sizeof commands / sizeof commands[0]; i++) {
        char buf[160]; struct sockaddr_un peer; socklen_t peerlen = sizeof peer;
        ssize_t n = recvfrom(fd, buf, sizeof buf - 1, 0, (struct sockaddr *)&peer, &peerlen);
        if (n < 0) _exit(1);
        buf[n] = 0;
        if (strcmp(buf, commands[i])) _exit(2);
        const char *reply = i == 0 ? "7\n" : (i == 5 && fail_psk ? "FAIL\n" : "OK\n");
        if (sendto(fd, reply, strlen(reply), 0, (struct sockaddr *)&peer, peerlen) != (ssize_t)strlen(reply)) _exit(3);
    }
    _exit(0);
}

static void run_case(int fail_psk)
{
    char dir[] = "/tmp/nexus-stage-XXXXXX", path[100];
    assert(mkdtemp(dir));
    snprintf(path, sizeof path, "%s/socket", dir);
    int fd = socket(AF_UNIX, SOCK_DGRAM, 0); assert(fd >= 0);
    struct sockaddr_un addr = { .sun_family = AF_UNIX };
    memcpy(addr.sun_path, path, strlen(path) + 1);
    assert(bind(fd, (struct sockaddr *)&addr, sizeof addr) == 0);
    pid_t child = fork(); assert(child >= 0);
    if (!child) server_run(fd, fail_psk);
    const wifi_stage_ops ops = { add, psk, set, remove_net };
    unsigned id;
    int result = wifi_stage_personal(&ops, path, (const unsigned char *)"IEEE", 4, "password", 8, &id);
    if (fail_psk) assert(result == -1 && id == UINT_MAX);
    else { assert(result == 0 && id == 7); assert(wpa_remove_network(path, id) == 0); }
    int status;
    assert(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    close(fd); unlink(path); rmdir(dir);
}

int main(void)
{
    run_case(0);
    run_case(1);
    assert(wpa_set_network_hex("/tmp/nexus-no-such-supplicant", 7, "ssid", "49454545") == -2);
    puts("Wi-Fi staging over mock supplicant socket passed");
    return 0;
}
