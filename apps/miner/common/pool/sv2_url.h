/* SPDX-License-Identifier: MIT */
#ifndef NEXUS_SV2_URL_H
#define NEXUS_SV2_URL_H
#include <string.h>
#include "../sha/sha256.h"
#define SV2_SCHEME "stratum2+tcp://"

/* SV2 authority keys use Base58Check of a LE16 version and x-only key. */
static inline int sv2_authority(const char *s, uint8_t key[32])
{
    static const char alphabet[] = "123456789ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz";
    uint8_t raw[38] = {0}, sum[32];
    if (!s || !*s || *s == '1' || strlen(s) > 52) return 0;
    for (; *s; ++s) {
        const char *digit = strchr(alphabet, *s);
        if (!digit) return 0;
        unsigned carry = (unsigned)(digit - alphabet);
        for (size_t i = sizeof raw; i; ) {
            carry += raw[--i] * 58u;
            raw[i] = (uint8_t)carry;
            carry >>= 8;
        }
        if (carry) return 0;
    }
    sha256d(raw, 34, sum);
    if (raw[0] != 1 || raw[1] || memcmp(raw+34, sum, 4)) return 0;
    memcpy(key, raw+2, 32);
    return 1;
}
#endif
