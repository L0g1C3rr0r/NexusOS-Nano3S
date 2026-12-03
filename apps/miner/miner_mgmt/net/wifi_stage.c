#include "wifi_stage.h"
#include "wifi_psk.h"
#include <limits.h>
#include <openssl/crypto.h>

int wifi_stage_personal(const wifi_stage_ops *ops, void *ctx,
                        const unsigned char *ssid, size_t ssid_len,
                        const char *passphrase, size_t pass_len, unsigned *id)
{
    char ssid_hex[65] = {0}, psk_hex[65] = {0};
    int rc = -1, created = 0;
    if (!id) return -1;
    *id = UINT_MAX;
    if (!ops || !ops->add_disabled || !ops->set_wpa_psk || !ops->set_hex || !ops->remove)
        return -1;
    if (wifi_derive_psk(ssid, ssid_len, passphrase, pass_len, ssid_hex, psk_hex) != 0)
        goto done;
    int add_rc = ops->add_disabled(ctx, id);
    created = *id != UINT_MAX;
    if (add_rc != 0 || !created) {
        if (add_rc == -2) rc = -2;
        goto done;
    }
    int set_rc = ops->set_wpa_psk(ctx, *id);
    if (set_rc == 0) set_rc = ops->set_hex(ctx, *id, "ssid", ssid_hex);
    if (set_rc == 0) set_rc = ops->set_hex(ctx, *id, "psk", psk_hex);
    if (set_rc != 0) { if (set_rc == -2) rc = -2; goto done; }
    rc = 0;
done:
    if (rc && created) {
        if (ops->remove(ctx, *id) != 0) rc = -2;
        else *id = UINT_MAX;
    }
    OPENSSL_cleanse(ssid_hex, sizeof ssid_hex);
    OPENSSL_cleanse(psk_hex, sizeof psk_hex);
    return rc;
}
