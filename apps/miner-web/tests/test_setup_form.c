// SPDX-License-Identifier: MIT
#include "setup_form.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static int parse(setup_form *f, const char *s) { return setup_form_parse(f, s, strlen(s)); }
int main(void)
{
    setup_form f;
    assert(parse(&f, "ssid=Home+Wi-Fi&password=abc%26defg") == 0);
    assert(!strcmp((char *)f.ssid, "Home Wi-Fi") && !strcmp(f.password, "abc&defg"));
    assert(parse(&f, "password=12345678&ssid=%E5%AE%B6") == 0 && f.ssid_len == 3);
    assert(parse(&f, "ssid=a&ssid=b&password=12345678") == -1 && !f.password[0]);
    assert(parse(&f, "ssid=a&password=1234567") == -1 && !f.ssid[0]);
    assert(parse(&f, "ssid=a%00b&password=12345678") == -1);
    assert(parse(&f, "ssid=a&password=1234567%0A") == -1);
    assert(parse(&f, "ssid=%GG&password=12345678") == -1);
    assert(parse(&f, "ssid=a&password=12345678&") == -1);
    assert(parse(&f, "ssid=a&password=12345678&other=x") == -1);
    assert(parse(&f, "ssid=12345678901234567890123456789012&password=12345678") == 0 && f.ssid_len == 32);
    assert(parse(&f, "ssid=123456789012345678901234567890123&password=12345678") == -1);
    assert(parse(&f, "ssid=a&password=1234567%") == -1);
    assert(setup_form_parse(&f, "ssid=a\0&password=12345678", 25) == -1 && !f.password[0]);
    setup_form_clear(&f);
    puts("Setup form parser tests passed");
    return 0;
}
