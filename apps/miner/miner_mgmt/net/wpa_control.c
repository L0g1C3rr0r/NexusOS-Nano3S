#define _GNU_SOURCE
#include "wpa_control.h"
#include <errno.h>
#include <limits.h>
#include <openssl/crypto.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

static int exchange(const char *path, const char *command, char *reply, size_t cap)
{
    char dir[] = "/tmp/nexus-wpa-XXXXXX", local[sizeof(((struct sockaddr_un *)0)->sun_path)] = {0};
    struct sockaddr_un client = { .sun_family = AF_UNIX }, server = { .sun_family = AF_UNIX };
    int fd = -1, rc = -1, made_dir = 0;
    if (!path || !command || !reply || cap < 2 || strnlen(path, sizeof server.sun_path) >= sizeof server.sun_path)
        return -1;
    reply[0] = '\0';
    if (!mkdtemp(dir)) goto done;
    made_dir = 1;
    int n = snprintf(local, sizeof local, "%s/ctrl", dir);
    if (n < 0 || n >= (int)sizeof local) goto done;
    memcpy(client.sun_path, local, strlen(local) + 1);
    memcpy(server.sun_path, path, strlen(path) + 1);
    fd = socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    if (fd < 0 || bind(fd, (struct sockaddr *)&client, sizeof client) < 0 ||
        connect(fd, (struct sockaddr *)&server, sizeof server) < 0) goto done;
    size_t command_len = strlen(command);
    if (send(fd, command, command_len, 0) != (ssize_t)command_len) goto done;
    struct pollfd pfd = { .fd = fd, .events = POLLIN };
    if (poll(&pfd, 1, 5000) != 1 || !(pfd.revents & POLLIN)) goto done;
    ssize_t got = recv(fd, reply, cap - 1, MSG_TRUNC);
    if (got < 0 || (size_t)got >= cap || memchr(reply, '\0', (size_t)got)) goto done;
    reply[got] = '\0'; rc = 0;
done:
    if (fd >= 0) close(fd);
    if (made_dir) { if (local[0]) unlink(local); rmdir(dir); }
    return rc;
}

static int request_ok(const char *path, const char *command)
{
    char reply[16] = {0};
    int rc = -2;
    if (exchange(path, command, reply, sizeof reply) == 0) {
        if (!strcmp(reply, "OK\n")) rc = 0;
        else if (!strcmp(reply, "FAIL\n")) rc = -1;
    }
    OPENSSL_cleanse(reply, sizeof reply);
    return rc;
}

int wpa_set_network_hex(const char *path, unsigned id, const char *field, const char *hex)
{
    char command[128] = {0}; int rc = -1;
    if (!path || !field || !hex) return -1;
    size_t len = strnlen(hex, 65);
    if (len == 65 || (!strcmp(field, "ssid") && (!len || len > 64 || (len & 1))) ||
        (!strcmp(field, "psk") && len != 64) ||
        (strcmp(field, "ssid") && strcmp(field, "psk"))) return -1;
    for (size_t i = 0; i < len; i++)
        if (!((hex[i] >= '0' && hex[i] <= '9') || (hex[i] >= 'a' && hex[i] <= 'f'))) return -1;
    int n = snprintf(command, sizeof command, "SET_NETWORK %u %s %s", id, field, hex);
    if (n >= 0 && n < (int)sizeof command) rc = request_ok(path, command);
    OPENSSL_cleanse(command, sizeof command);
    return rc;
}

int wpa_add_disabled(const char *path, unsigned *id)
{
    char reply[32] = {0}, command[48]; char *end; unsigned long value;
    if (!id) return -1;
    *id = UINT_MAX;
    /* No reply can mean ADD_NETWORK was processed but the response was lost. */
    if (exchange(path, "ADD_NETWORK", reply, sizeof reply) != 0) return -2;
    if (!strcmp(reply, "FAIL\n")) return -1;
    if (reply[0] < '0' || reply[0] > '9') return -2;
    errno = 0; value = strtoul(reply, &end, 10);
    if (errno || value > INT_MAX || strcmp(end, "\n")) return -2;
    *id = (unsigned)value;
    int n = snprintf(command, sizeof command, "DISABLE_NETWORK %u", *id);
    return n >= 0 && n < (int)sizeof command ? request_ok(path, command) : -1;
}

int wpa_set_wpa2_personal(const char *path, unsigned id)
{
    char command[64];
    int n = snprintf(command, sizeof command, "SET_NETWORK %u key_mgmt WPA-PSK", id);
    if (n < 0 || n >= (int)sizeof command) return -1;
    int rc = request_ok(path, command);
    if (rc != 0) return rc;
    n = snprintf(command, sizeof command, "SET_NETWORK %u proto RSN", id);
    return n >= 0 && n < (int)sizeof command ? request_ok(path, command) : -1;
}

int wpa_remove_network(const char *path, unsigned id)
{
    char command[48];
    int n = snprintf(command, sizeof command, "REMOVE_NETWORK %u", id);
    return n >= 0 && n < (int)sizeof command ? request_ok(path, command) : -1;
}

int wpa_set_ap_channel1(const char *path, unsigned id)
{
    char command[64];
    int n = snprintf(command, sizeof command, "SET_NETWORK %u mode 2", id);
    if (n < 0 || n >= (int)sizeof command) return -1;
    int rc = request_ok(path, command);
    if (rc != 0) return rc;
    n = snprintf(command, sizeof command, "SET_NETWORK %u frequency 2412", id);
    return n >= 0 && n < (int)sizeof command ? request_ok(path, command) : -1;
}

int wpa_select_network(const char *path, unsigned id)
{
    char command[48];
    int n = snprintf(command, sizeof command, "SELECT_NETWORK %u", id);
    return n >= 0 && n < (int)sizeof command ? request_ok(path, command) : -1;
}

int wpa_save_config(const char *path)
{
    return request_ok(path, "SAVE_CONFIG");
}

int wpa_associated(const char *path, unsigned id)
{
    char reply[4096] = {0}, *save = NULL, *end;
    int have_state = 0, completed = 0, have_id = 0, rc = -2;
    unsigned long observed = 0;
    if (exchange(path, "STATUS", reply, sizeof reply) != 0) goto done;
    for (char *line = strtok_r(reply, "\n", &save); line; line = strtok_r(NULL, "\n", &save)) {
        if (!strncmp(line, "wpa_state=", 10)) {
            if (have_state++) goto done;
            completed = !strcmp(line + 10, "COMPLETED");
        } else if (!strncmp(line, "id=", 3)) {
            if (have_id++ || line[3] < '0' || line[3] > '9') goto done;
            errno = 0;
            observed = strtoul(line + 3, &end, 10);
            if (errno || *end || observed > INT_MAX) goto done;
        }
    }
    if (!have_state || (completed && !have_id)) goto done;
    rc = completed && observed == id ? 1 : 0;
done:
    OPENSSL_cleanse(reply, sizeof reply);
    return rc;
}
