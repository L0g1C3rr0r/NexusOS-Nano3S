// SPDX-License-Identifier: MIT
#ifndef NEXUS_SETUP_FORM_H
#define NEXUS_SETUP_FORM_H
#include <stddef.h>
typedef struct {
    unsigned char ssid[33];
    size_t ssid_len;
    char password[64];
    size_t password_len;
    unsigned char admin_digest[32];
} setup_form;
/* Input is bounded form data; caller owns and erases it, even on failure. */
int setup_form_parse(setup_form *out, const char *body, size_t len);
void setup_form_clear(setup_form *form);
#endif
