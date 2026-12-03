#define _GNU_SOURCE
#include "wifi_ap_stage.h"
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

static int add(void *c, unsigned *id) { return wpa_add_disabled(c, id); }
static int psk(void *c, unsigned id) { return wpa_set_wpa2_personal(c, id); }
static int set(void *c, unsigned id, const char *f, const char *v)
{ return wpa_set_network_hex(c, id, f, v); }
static int remove_net(void *c, unsigned id) { return wpa_remove_network(c, id); }
static int ap_mode(void *c, unsigned id) { return wpa_set_ap_channel1(c, id); }
static int uncertain_ap(void *c, unsigned id) { (void)c; (void)id; return -2; }

static void server_run(int fd, int fail_frequency)
{
    static const char *const commands[] = {
        "ADD_NETWORK", "DISABLE_NETWORK 7", "SET_NETWORK 7 key_mgmt WPA-PSK",
        "SET_NETWORK 7 proto RSN", "SET_NETWORK 7 ssid 49454545",
        "SET_NETWORK 7 psk f42c6fc52df0ebef9ebb4b90b38a5f902e83fe1b135a70e23aed762e9710a12e",
        "SET_NETWORK 7 mode 2", "SET_NETWORK 7 frequency 2412", "REMOVE_NETWORK 7"
    };
    for (unsigned i = 0; i < sizeof commands / sizeof commands[0]; i++) {
        char buf[160]; struct sockaddr_un peer; socklen_t len = sizeof peer;
        ssize_t n = recvfrom(fd, buf, sizeof buf - 1, 0, (struct sockaddr *)&peer, &len);
        if (n < 0) _exit(1);
        buf[n] = 0;
        if (strcmp(buf, commands[i])) _exit(2);
        const char *reply = i == 0 ? "7\n" : (i == 7 && fail_frequency ? "FAIL\n" : "OK\n");
        if (sendto(fd, reply, strlen(reply), 0, (struct sockaddr *)&peer, len) != (ssize_t)strlen(reply)) _exit(3);
    }
    _exit(0);
}

static void run_case(int fail_frequency)
{
    char dir[] = "/tmp/nexus-ap-XXXXXX", path[100];
    assert(mkdtemp(dir));
    snprintf(path, sizeof path, "%s/socket", dir);
    int fd = socket(AF_UNIX, SOCK_DGRAM, 0); assert(fd >= 0);
    struct sockaddr_un addr = { .sun_family = AF_UNIX };
    memcpy(addr.sun_path, path, strlen(path) + 1);
    assert(bind(fd, (struct sockaddr *)&addr, sizeof addr) == 0);
    pid_t child = fork(); assert(child >= 0);
    if (!child) server_run(fd, fail_frequency);
    const wifi_stage_ops ops = {add, psk, set, remove_net};
    const setup_identity identity = {"IEEE", "password", "192.168.4.1"};
    unsigned id;
    int rc = wifi_ap_stage(&ops, path, ap_mode, &identity, &id);
    if (fail_frequency) assert(rc == -1 && id == UINT_MAX);
    else { assert(rc == 0 && id == 7); assert(wpa_remove_network(path, id) == 0); }
    int status;
    assert(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    close(fd); unlink(path); rmdir(dir);
}

static int fake_add(void *c, unsigned *id) { (void)c; *id=7; return 0; }
static int fake_psk(void *c, unsigned id) { (void)c; (void)id; return 0; }
static int fake_set(void *c, unsigned id, const char *f, const char *v)
{ (void)c; (void)id; (void)f; (void)v; return 0; }
static int fake_remove(void *c, unsigned id) { (void)c; (void)id; return 0; }

int main(void)
{
    run_case(0); run_case(1);
    const wifi_stage_ops ops={fake_add,fake_psk,fake_set,fake_remove};
    const setup_identity identity={"Nexus-A19F","ABCDEFGH2345","192.168.4.1"};
    unsigned id=0;
    assert(wifi_ap_stage(&ops,NULL,uncertain_ap,&identity,&id)==-2 && id==UINT_MAX);
    puts("Wi-Fi AP profile staging against mock supplicant passed");
    return 0;
}
