// SPDX-License-Identifier: MIT
#include "setup_form.h"
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <string.h>

void setup_form_clear(setup_form *f) { if (f) OPENSSL_cleanse(f, sizeof *f); }
static int digit(unsigned char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}
static int decode(const char *s, size_t len, unsigned char *out, size_t cap, size_t *outlen)
{
    size_t n = 0;
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c == '+') c = ' ';
        else if (c == '%') {
            if (i + 2 >= len) return -1;
            int a = digit((unsigned char)s[++i]);
            int b = digit((unsigned char)s[++i]);
            if (a < 0 || b < 0) return -1;
            c = (unsigned char)((a << 4) | b);
        }
        if (!c || n >= cap) return -1;
        out[n++] = c;
    }
    *outlen = n;
    return 0;
}
int setup_form_parse(setup_form *out, const char *body, size_t len)
{
    int seen_ssid = 0, seen_password = 0, seen_admin = 0;
    if (!out) return -1;
    setup_form_clear(out);
    if (!body || !len || len > 512 || memchr(body, 0, len)) return -1;
    for (size_t start = 0; start < len;) {
        size_t end = start, eq;
        while (end < len && body[end] != '&') end++;
        for (eq = start; eq < end && body[eq] != '='; eq++) {}
        if (eq == end) goto fail;
        const char *value = body + eq + 1;
        size_t vlen = end - eq - 1, keylen = eq - start;
        if (keylen == 4 && !memcmp(body + start, "ssid", 4) && !seen_ssid++) {
            if (decode(value, vlen, out->ssid, 32, &out->ssid_len) || !out->ssid_len) goto fail;
        } else if (keylen == 8 && !memcmp(body + start, "password", 8) && !seen_password++) {
            if (decode(value, vlen, (unsigned char *)out->password, 63, &out->password_len) ||
                out->password_len < 8) goto fail;
            for (size_t i = 0; i < out->password_len; i++)
                if ((unsigned char)out->password[i] < 32 || (unsigned char)out->password[i] > 126) goto fail;
        } else if (keylen == 5 && !memcmp(body + start, "admin", 5) && !seen_admin++) {
            unsigned char secret[64];
            size_t count = 0;
            int valid = decode(value, vlen, secret, sizeof secret, &count) == 0 && count >= 12;
            for (size_t i = 0; valid && i < count; i++)
                valid = secret[i] >= 32 && secret[i] <= 126 && secret[i] != ',';
            if (valid) valid = EVP_Digest(secret, count, out->admin_digest, NULL, EVP_sha256(), NULL) == 1;
            OPENSSL_cleanse(secret, sizeof secret);
            if (!valid) goto fail;
        } else goto fail;
        if (end == len) break;
        start = end + 1;
        if (start == len) goto fail;
    }
    if (seen_ssid && seen_password) return 0;
fail:
    setup_form_clear(out);
    return -1;
}
