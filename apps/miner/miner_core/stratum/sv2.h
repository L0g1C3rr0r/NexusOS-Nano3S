/* SPDX-License-Identifier: MIT */
#ifndef NEXUS_SV2_H
#define NEXUS_SV2_H
#include "stratum_net.h"
#include "../../common/pool/sv2_url.h"

typedef struct sv2_session sv2_session;
/* Internal negotiation result, never exposed to the pool failover logic. */
enum { SV2_TRY_STANDARD = -20, SV2_PEER_CLOSED = -21 };
typedef struct {
    int fd;
    uint8_t tx[32], rx[32];
    uint64_t tx_nonce, rx_nonce;
} sv2_wire;

static inline uint32_t rd32(const uint8_t *p)
{
    return p[0] | p[1]<<8 | p[2]<<16 | (uint32_t)p[3]<<24;
}
static inline unsigned rd16(const uint8_t *p) { return p[0] | p[1]<<8; }
static inline void wr32(uint8_t *p, uint32_t n)
{
    for (int i=0; i<4; ++i) p[i] = (uint8_t)(n >> (8*i));
}

int sv2_handshake(sv2_wire *w, const uint8_t authority[32]);
int sv2_read(sv2_wire *w, uint8_t *type, int channel, uint8_t *body, size_t cap, int timeout);
int sv2_write(sv2_wire *w, uint8_t type, int channel, uint8_t *body, size_t len);
sv2_session *sv2_new(int fd);
void sv2_destroy(sv2_session *s);
int sv2_run(sv2_session *s, int standard, const char *url, int percent, sv1_client *c, const char *user,
            const char *agent, stratum_on_event on_event, void *ctx);
int sv2_submit(sv2_session *s, const char *line);
#endif
