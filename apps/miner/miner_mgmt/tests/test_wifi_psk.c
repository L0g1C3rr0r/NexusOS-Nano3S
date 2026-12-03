#include "wifi_psk.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    char ssid_hex[65], psk_hex[65];
    assert(wifi_derive_psk((const unsigned char *)"IEEE", 4, "password", 8,
                           ssid_hex, psk_hex) == 0);
    assert(!strcmp(ssid_hex, "49454545"));
    assert(!strcmp(psk_hex, "f42c6fc52df0ebef9ebb4b90b38a5f902e83fe1b135a70e23aed762e9710a12e"));
    assert(wifi_derive_psk((const unsigned char *)"x", 1, "short", 5,
                           ssid_hex, psk_hex) == -1);
    assert(!ssid_hex[0] && !psk_hex[0]);
    assert(wifi_derive_psk((const unsigned char *)"x", 1, "bad\npass", 8,
                           ssid_hex, psk_hex) == -1);
    assert(wifi_derive_psk((const unsigned char *)"", 0, "password", 8,
                           ssid_hex, psk_hex) == -1);
    puts("Wi-Fi credential derivation prototype tests passed");
    return 0;
}
