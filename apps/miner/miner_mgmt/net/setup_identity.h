#ifndef NEXUS_SETUP_IDENTITY_H
#define NEXUS_SETUP_IDENTITY_H
#include <stddef.h>

typedef struct { char ssid[16]; char password[13]; char address[16]; } setup_identity;
typedef int (*setup_random_fn)(unsigned char *out, size_t count, void *context);
int setup_secure_random(unsigned char *out, size_t count, void *context);

/* The caller supplies the last four hexadecimal digits of the device ID and
 * a cryptographically secure random generator. Do not log the result. */
int setup_identity_create(setup_identity *out, const char *device_suffix,
                          setup_random_fn random_bytes, void *context);
void setup_identity_clear(setup_identity *identity);
#endif
