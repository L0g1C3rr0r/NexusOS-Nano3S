// SPDX-License-Identifier: MIT
#ifndef NEXUS_SETUP_GATE_H
#define NEXUS_SETUP_GATE_H

typedef struct { unsigned char token[16]; int active; } setup_gate;
/* Use only from a serialized portal session; never log or persist the token. */
int setup_gate_begin(setup_gate *gate, char token_hex[33]);
void setup_gate_end(setup_gate *gate);
int setup_gate_local(const setup_gate *gate, const char *local_addr, const char *host);
/* local_addr must come from the accepted socket, never an HTTP header. */
int setup_gate_check(const setup_gate *gate, const char *local_addr,
                     const char *host, const char *origin,
                     const char *content_type, const char *token_hex);
#endif
