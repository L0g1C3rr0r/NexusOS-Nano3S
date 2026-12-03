#include "setup_identity.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int fake_random(unsigned char *out, size_t n, void *ctx)
{
    if (ctx) return -1;
    for (size_t i = 0; i < n; i++) out[i] = (unsigned char)i;
    return 0;
}
int main(void)
{
    setup_identity id;
    assert(setup_identity_create(&id, "A19f", fake_random, NULL) == 0);
    assert(!strcmp(id.ssid, "Nexus-A19f"));
    assert(!strcmp(id.password, "ABCDEFGHJKLM"));
    assert(!strcmp(id.address, "192.168.4.1"));
    setup_identity_clear(&id);
    assert(!id.ssid[0] && !id.password[0] && !id.address[0]);
    assert(setup_identity_create(&id, "bad!", fake_random, NULL) == -1);
    assert(setup_identity_create(&id, "A19F", fake_random, &id) == -1);
    assert(!id.password[0]);
    assert(setup_identity_create(&id, "A19F", setup_secure_random, NULL) == 0);
    assert(strlen(id.password) == 12);
    setup_identity_clear(&id);
    puts("setup identity prototype tests passed");
    return 0;
}
