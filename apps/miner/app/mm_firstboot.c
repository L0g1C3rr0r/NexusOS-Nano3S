// SPDX-License-Identifier: MIT
#define _GNU_SOURCE
#include "mm_ble.h"
#include "mm_display.h"
#include "ui_screen.h"
#include "ui_types.h"
#include "mm_cfgstore.h"
#include "mm_cfgwr.h"
#include "hex.h"
#include "wifi_mgr.h"
#include "wifi_ap_stage.h"
#include "wpa_control.h"
#include "nexus_setup_queue.h"
#include "net_state.h"
#include "net_util.h"
#include "mc_paths.h"
#include "fsync_dir.h"
#include "osif.h"
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <openssl/crypto.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define PORTAL_DIR "/run/nexus-setup"
#define CONTROL "/var/run/wpa_supplicant/wlan0"
#define REQUEST_FILE USERCONFIG_DIR "/nexus-wifi-next-boot"
#define CHANGE_WINDOW_MS (5u * 60u * 1000u)

/* Only the local button can arm a configured miner. Consume the request
 * before the normal station manager starts, so no live daemon is displaced. */
enum setup_state { SETUP_OFF, SETUP_FIRST, SETUP_CHANGE, SETUP_CANCELLED, SETUP_COMMITTING };
static atomic_int setup_state;

int mm_wifi_setup_button(void)
{
    int state = atomic_load(&setup_state);
    if (state == SETUP_CHANGE) {
        atomic_compare_exchange_strong(&setup_state, &state, SETUP_CANCELLED);
        return 0;
    }
    if (state != SETUP_OFF || !wifi_has_ssid()) return 0;
    int fd = open(REQUEST_FILE, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (fd < 0) {
        if (errno != EEXIST || unlink(REQUEST_FILE)) return -1;
        fsync_parent_dir(REQUEST_FILE);
        return 0;
    }
    close(fd);
    fsync_parent_dir(REQUEST_FILE);
    return 1;
}

static int setup_expired(uint64_t deadline)
{
    return atomic_load(&setup_state) == SETUP_CANCELLED ||
           (deadline && osif_now_ms() >= deadline);
}
static int add(void *ctx, unsigned *id) { return wpa_add_disabled(ctx, id); }
static int personal(void *ctx, unsigned id) { return wpa_set_wpa2_personal(ctx, id); }
static int remove_profile(void *ctx, unsigned id) { return wpa_remove_network(ctx, id); }
static int ap_mode(void *ctx, unsigned id) { return wpa_set_ap_channel1(ctx, id); }
static int field(void *ctx, unsigned id, const char *name, const char *hex)
{
    return wpa_set_network_hex(ctx, id, name, hex);
}
static const wifi_stage_ops stages = { add, personal, field, remove_profile };

/* Both daemons run in the foreground. Keep ownership of the exact child and
 * arrange kernel cleanup if this manager exits between startup and teardown. */
static pid_t launch(const char *path, char *const argv[])
{
    pid_t parent = getpid(), child = fork();
    if (child == 0) {
        if (prctl(PR_SET_PDEATHSIG, SIGKILL) || getppid() != parent) _exit(126);
        execv(path, argv);
        _exit(127);
    }
    return child;
}

static void stop_child(pid_t child)
{
    if (child <= 0) return;
    kill(child, SIGTERM);
    for (int i = 0; i < 20; i++) {
        pid_t rc = waitpid(child, NULL, WNOHANG);
        if (rc == child || (rc < 0 && errno == ECHILD)) return;
        usleep(50000);
    }
    kill(child, SIGKILL);
    while (waitpid(child, NULL, 0) < 0 && errno == EINTR) {}
}

static int run(const char *const args[], int ms)
{
    char output[128];
    return exec_argv_timeout(args, output, sizeof output, ms);
}

static int wait_link(unsigned id, uint64_t deadline)
{
    for (int i = 0; i < 60 && !setup_expired(deadline); i++) {
        int rc = wpa_associated(CONTROL, id);
        if (rc == 1) return 0;
        if (rc < 0) return -1;
        usleep(500000);
    }
    return -1;
}

static int dashboard_password_needed(void)
{
    char current[65];
    if (mm_cfgstore_get("syscfg", "webpass", current, sizeof current)) return -1;
    int needed = current[strspn(current, "0")] == '\0';
    OPENSSL_cleanse(current, sizeof current);
    return needed;
}

static int accept_credentials(const nexus_setup_credentials *credentials, void *queue)
{
    static const unsigned char absent[32];
    int needed = dashboard_password_needed();
    if (needed < 0 || (needed && !memcmp(credentials->admin_digest, absent, sizeof absent)))
        return -1;
    return nexus_setup_queue_enqueue(credentials, queue);
}

static int get_credentials(const setup_identity *identity, nexus_setup_credentials *out,
                           uint64_t deadline)
{
    char *dhcp_args[] = {"udhcpd", "-f", "/etc/nexus-setup-udhcpd.conf", NULL};
    nexus_setup_listener socket = {.fd = -1, .lock_fd = -1};
    nexus_setup_queue queue;
    int result = -1;
    if (nexus_setup_queue_init(&queue)) return -1;
    pid_t server = launch("/usr/sbin/udhcpd", dhcp_args);
    if (server <= 0) goto done;
    /* udhcpd writes its pidfile after initialization. Check the PID so stale
     * files or an unrelated daemon cannot make the portal appear ready. */
    int ready = 0;
    for (int i = 0; i < 30 && !ready; i++) {
        FILE *file = fopen(PORTAL_DIR "/udhcpd.pid", "re");
        long pid;
        if (file) { ready = fscanf(file, "%ld", &pid) == 1 && pid == server; fclose(file); }
        if (!ready) usleep(100000);
    }
    if (!ready || nexus_setup_queue_open(&queue) ||
        nexus_setup_listener_open(&socket, PORTAL_DIR)) goto done;
    if (mm_display_setup_begin(identity->ssid, identity->password, identity->address)) goto done;
    while (!setup_expired(deadline)) {
        pid_t observed = waitpid(server, NULL, WNOHANG);
        if (observed < 0 && errno == EINTR) continue;
        if (observed != 0) {
            if (observed == server || errno == ECHILD) server = -1;
            break;
        }
        nexus_setup_listener_poll(&socket, 500, 0, accept_credentials, &queue);
        if (nexus_setup_queue_take(&queue, out) == 1) { result = 0; break; }
    }
    mm_display_setup_end();
done:
    nexus_setup_listener_close(&socket);
    nexus_setup_queue_destroy(&queue);
    stop_child(server);
    return result;
}

static int provision_dashboard(const unsigned char digest[32])
{
    char encoded[65];
    const char *keys[] = {"webpass"};
    const char *values[] = {encoded};
    int needed = dashboard_password_needed();
    if (needed <= 0) return needed;
    hex_encode(encoded, digest, 32);
    int rc = -1;
    if (strspn(encoded, "0") != 64 && mm_cfgstore_commit("syscfg", keys, values, 1) == 0) {
        mm_cfgwr_webpass_set(encoded);
        rc = 0;
    }
    OPENSSL_cleanse(encoded, sizeof encoded);
    return rc;
}

static int setup_once(const char *suffix, uint64_t deadline)
{
    static const char *const flush[] = {"ip", "-4", "addr", "flush", "dev", "wlan0", NULL};
    static const char *const address[] = {"ip", "addr", "add", "192.168.4.1/24", "dev", "wlan0", NULL};
    static const char *const lease[] = {"udhcpc", "-f", "-n", "-q", "-i", "wlan0",
                                       "-t", "5", "-T", "2", NULL};
    char *supp_args[] = {"wpa_supplicant", "-D", "nl80211", "-i", "wlan0",
                         "-c", WPA_CONF_PATH, NULL};
    struct stat dir;
    setup_identity identity = {0};
    nexus_setup_credentials credentials = {0};
    unsigned ap, station;
    char ip[16];
    int result = -1;
    if ((mkdir(PORTAL_DIR, 0700) && errno != EEXIST) || lstat(PORTAL_DIR, &dir) ||
        !S_ISDIR(dir.st_mode) || dir.st_uid || (dir.st_mode & 077) ||
        access(CONTROL, F_OK) == 0 || access(WPA_CONF_PATH, R_OK) ||
        setup_identity_create(&identity, suffix, setup_secure_random, NULL)) return -1;
    pid_t supp = launch("/usr/sbin/wpa_supplicant", supp_args);
    if (supp <= 0) goto done;
    for (int i = 0; i < 50 && access(CONTROL, F_OK); i++) usleep(100000);
    if (wifi_ap_stage(&stages, CONTROL, ap_mode, &identity, &ap) ||
        wpa_select_network(CONTROL, ap) || wait_link(ap, deadline) ||
        run(flush, 3000) || run(address, 3000) ||
        get_credentials(&identity, &credentials, deadline)) goto done;
    ui_show_update(UI_ACT_ADD, UI_SETUP_JOINING);
    if (wifi_stage_personal(&stages, CONTROL, credentials.ssid, credentials.ssid_len,
                            credentials.password, credentials.password_len, &station)) goto done;
    OPENSSL_cleanse(credentials.password, sizeof credentials.password);
    if (wpa_remove_network(CONTROL, ap) || run(flush, 3000) ||
        net_iface_ipv4("wlan0", ip, sizeof ip) == 0 || wpa_select_network(CONTROL, station))
        goto done;
    if (wait_link(station, deadline)) {
        osif_log(OSIF_LOG_WARN, "Wi-Fi setup: home network association did not complete");
        goto done;
    }
    if (run(lease, 20000) || setup_expired(deadline) || net_iface_ipv4("wlan0", ip, sizeof ip) ||
        wpa_associated(CONTROL, station) != 1) {
        osif_log(OSIF_LOG_WARN, "Wi-Fi setup: could not confirm a home network lease");
        goto done;
    }
    if (deadline) {
        int expected = SETUP_CHANGE;
        if (!atomic_compare_exchange_strong(&setup_state, &expected, SETUP_COMMITTING)) goto done;
    }
    if (wifi_cfg_save_begin()) goto done;
    if (!provision_dashboard(credentials.admin_digest) && !wpa_save_config(CONTROL))
        result = 0;
    wifi_cfg_save_end();
done:
    ui_show_update(UI_ACT_DELETE, UI_SETUP_JOINING);
    stop_child(supp);
    run(flush, 3000);
    OPENSSL_cleanse(&credentials, sizeof credentials);
    setup_identity_clear(&identity);
    return result;
}

static void *firstboot_worker(void *arg)
{
    char *suffix = arg;
    int change = atomic_load(&setup_state) != SETUP_FIRST;
    uint64_t deadline = change ? osif_now_ms() + CHANGE_WINDOW_MS : 0;
    while (!setup_expired(deadline)) {
        if (access("/sys/class/net/wlan0", F_OK) == 0 && wifi_setup_radio_acquire() == 0) {
            /* A station repair between attempts can occupy the control socket
             * needed to reopen the hotspot. Keep ownership until handoff. */
            while (!setup_expired(deadline) && setup_once(suffix, deadline) != 0 && !change) {
                osif_log(OSIF_LOG_WARN, "Wi-Fi setup will retry");
                sleep(3);
            }
            wifi_setup_radio_release();
            break;
        }
        sleep(3);
    }
    free(suffix);
    wifi_startup();
    atomic_store(&setup_state, SETUP_OFF);
    return NULL;
}

int mm_firstboot_start(const char *name)
{
    int saved = wifi_has_ssid();
    if (unlink(REQUEST_FILE) == 0)
        fsync_parent_dir(REQUEST_FILE);
    else if (saved)
        return errno == ENOENT ? 0 : -1;
    size_t length = strlen(name);
    if (length < 4) return -1;
    char *suffix = strdup(name + length - 4);
    pthread_t worker;
    atomic_store(&setup_state, saved ? SETUP_CHANGE : SETUP_FIRST);
    if (!suffix || pthread_create(&worker, NULL, firstboot_worker, suffix)) {
        free(suffix);
        atomic_store(&setup_state, SETUP_OFF);
        return -1;
    }
    pthread_detach(worker);
    return 1;
}
