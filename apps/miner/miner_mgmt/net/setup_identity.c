#define _POSIX_C_SOURCE 200809L
#include "setup_identity.h"
#include <openssl/crypto.h>
#include <openssl/rand.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

int setup_secure_random(unsigned char *out, size_t count, void *context)
{
    (void)context;
    if (!out || !count || count > INT_MAX) return -1;
    return RAND_bytes(out, (int)count) == 1 ? 0 : -1;
}

int setup_identity_create(setup_identity *out, const char *suffix,
                          setup_random_fn random_bytes, void *context)
{
    /* 32 unambiguous uppercase letters/digits; each random byte supplies five
     * unbiased bits. Twelve characters give a 60-bit WPA2 passphrase space. */
    static const char alphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    unsigned char random[12];
    if (!out) return -1;
    OPENSSL_cleanse(out, sizeof *out);
    if (!suffix || !random_bytes || strnlen(suffix, 5) != 4) return -1;
    for (size_t i = 0; i < 4; i++)
        if (!((suffix[i] >= '0' && suffix[i] <= '9') ||
              (suffix[i] >= 'A' && suffix[i] <= 'F') ||
              (suffix[i] >= 'a' && suffix[i] <= 'f'))) return -1;
    if (random_bytes(random, sizeof random, context) != 0) {
        OPENSSL_cleanse(random, sizeof random);
        return -1;
    }
    snprintf(out->ssid, sizeof out->ssid, "Nexus-%s", suffix);
    for (size_t i = 0; i < sizeof random; i++) out->password[i] = alphabet[random[i] & 31];
    out->password[12] = '\0';
    memcpy(out->address, "192.168.4.1", sizeof "192.168.4.1");
    OPENSSL_cleanse(random, sizeof random);
    return 0;
}

void setup_identity_clear(setup_identity *identity)
{
    if (identity) OPENSSL_cleanse(identity, sizeof *identity);
}
