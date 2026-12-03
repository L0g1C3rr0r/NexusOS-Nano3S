// SPDX-License-Identifier: MIT
#define _POSIX_C_SOURCE 200809L
#include "setup_gate.h"
#include <openssl/crypto.h>
#include <openssl/rand.h>
#include <string.h>

void setup_gate_end(setup_gate *g)
{
    if (g) OPENSSL_cleanse(g, sizeof *g);
}

int setup_gate_begin(setup_gate *g, char out[33])
{
    static const char hex[] = "0123456789abcdef";
    if (!g || !out) return -1;
    setup_gate_end(g);
    OPENSSL_cleanse(out, 33);
    if (RAND_bytes(g->token, sizeof g->token) != 1) {
        setup_gate_end(g);
        return -1;
    }
    for (unsigned i = 0; i < sizeof g->token; i++) {
        out[i * 2] = hex[g->token[i] >> 4];
        out[i * 2 + 1] = hex[g->token[i] & 15];
    }
    out[32] = 0; g->active = 1;
    return 0;
}

int setup_gate_local(const setup_gate *g, const char *local_addr, const char *host)
{
    return g && g->active && local_addr && !strcmp(local_addr, "192.168.4.1") &&
        host && (!strcmp(host, "192.168.4.1") || !strcmp(host, "192.168.4.1:80"));
}

int setup_gate_check(const setup_gate *g, const char *local_addr,
                     const char *host, const char *origin,
                     const char *content_type, const char *token_hex)
{
    unsigned char token[16];
    int valid = 0;
    if (!setup_gate_local(g, local_addr, host) ||
        !origin || strcmp(origin, "http://192.168.4.1") ||
        !content_type || strcmp(content_type, "application/x-www-form-urlencoded;charset=UTF-8") ||
        !token_hex || strnlen(token_hex, 33) != 32) return 0;
    for (unsigned i = 0; i < sizeof token; i++) {
        unsigned n[2];
        for (unsigned j = 0; j < 2; j++) {
            unsigned char c = (unsigned char)token_hex[i * 2 + j];
            if (c >= '0' && c <= '9') n[j] = c - '0';
            else if (c >= 'a' && c <= 'f') n[j] = c - 'a' + 10;
            else goto done;
        }
        token[i] = (unsigned char)((n[0] << 4) | n[1]);
    }
    valid = CRYPTO_memcmp(token, g->token, sizeof token) == 0;
done:
    OPENSSL_cleanse(token, sizeof token);
    return valid;
}
