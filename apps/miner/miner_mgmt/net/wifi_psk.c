#include "wifi_psk.h"
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <string.h>

static void encode_hex(const unsigned char *in, size_t len, char *out)
{
    static const char chars[] = "0123456789abcdef";
    for (size_t i = 0; i < len; i++) { out[i * 2] = chars[in[i] >> 4]; out[i * 2 + 1] = chars[in[i] & 15]; }
    out[len * 2] = '\0';
}

int wifi_derive_psk(const unsigned char *ssid, size_t ssid_len,
                    const char *passphrase, size_t pass_len,
                    char ssid_hex[65], char psk_hex[65])
{
    unsigned char psk[32];
    if (!ssid_hex || !psk_hex) return -1;
    OPENSSL_cleanse(ssid_hex, 65); OPENSSL_cleanse(psk_hex, 65);
    if (!ssid || !passphrase || !ssid_len || ssid_len > 32 || pass_len < 8 || pass_len > 63)
        return -1;
    for (size_t i = 0; i < pass_len; i++)
        if ((unsigned char)passphrase[i] < 32 || (unsigned char)passphrase[i] > 126)
            return -1;
    if (PKCS5_PBKDF2_HMAC_SHA1(passphrase, (int)pass_len, ssid, (int)ssid_len, 4096,
                               (int)sizeof psk, psk) != 1) {
        OPENSSL_cleanse(psk, sizeof psk);
        return -1;
    }
    encode_hex(ssid, ssid_len, ssid_hex);
    encode_hex(psk, sizeof psk, psk_hex);
    OPENSSL_cleanse(psk, sizeof psk);
    return 0;
}
