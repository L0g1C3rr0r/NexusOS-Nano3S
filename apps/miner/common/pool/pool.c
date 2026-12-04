// SPDX-License-Identifier: MIT
/*
 * Copyright (c) 2026, Canaan Creative Co., Ltd.
 *
 * For the licensing terms, see the LICENSE file (MIT License).
 *
 * NO WARRANTY. The Software is provided "AS IS", without warranty of any kind, express or
 * implied, including but not limited to the warranties of merchantability, fitness for a
 * particular purpose and non-infringement. In no event shall the authors or copyright
 * holders be liable for any claim, damages or other liability arising from, out of or in
 * connection with the Software or the use or other dealings in the Software.
 */

#include "pool.h"
#include <string.h>

#include <strings.h>

int pool_ticker_valid(const char *ticker)
{
    return strlen(ticker) <= 8 && strspn(ticker, "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789") == strlen(ticker);
}

const char *pool_coin(const pool_t *pool)
{
    static const struct { const char *endpoint, *coin; } known[] = {
        {"us.nexus-pool.com:3333", "BTC"}, {"us.nexus-pool.com:3334", "BCH"},
        {"us.nexus-pool.com:4444", "BTC"}, {"us.nexus-pool.com:4454", "BCH"},
        /* Dedicated SHA256 ports documented at solopool.eu/help. */
        {"btc.solopool.eu:3337", "BTC"}, {"bch.solopool.eu:3333", "BCH"},
        {"dgb.solopool.eu:3335", "DGB"}, {"dgb-stratum.solominer.net:3333", "DGB"},
    };
    if (pool->ticker[0]) return pool->ticker;
    const char *host = pool->url;
    if (!strncasecmp(host, "stratum+tcp://", 14)) host += 14;
    size_t n = strcspn(host, "#");
    if (host[n] && strcmp(host+n, "#xnsub")) return "";
    for (size_t i = 0; i < sizeof known / sizeof known[0]; i++)
        if (strlen(known[i].endpoint) == n && !strncasecmp(host, known[i].endpoint, n))
            return known[i].coin;
    return "";
}

void pool_init(pool_set *ps, int backoff_base_ms, int backoff_max_ms)
{
    memset(ps, 0, sizeof *ps);
    ps->active          = -1;
    ps->backoff_base_ms = backoff_base_ms > 0 ? backoff_base_ms : 1000;
    ps->backoff_max_ms  = backoff_max_ms > 0 ? backoff_max_ms : 60000;
}

static int copy_field(char *dst, size_t cap, const char *src)
{
    if (!src || !*src)
        return -1;
    if (strlen(src) >= cap)
        return -1;
    strcpy(dst, src);
    return 0;
}

int pool_add(pool_set *ps, const char *url, const char *user, const char *pass)
{
    int capacity = ps->split ? POOL_VALID_NUM : POOL_LEGACY_SLOTS;
    if (ps->count >= capacity)
        return -1;
    pool_t *p = &ps->pools[ps->count];
    if (copy_field(p->url, sizeof p->url, url) != 0)
        return -1;
    if (copy_field(p->user, sizeof p->user, user) != 0)
        return -1;
    if (!pass || strlen(pass) >= sizeof p->pass)
        return -1;
    strcpy(p->pass, pass);
    p->ticker[0] = 0;
    p->alive   = 1;
    p->enabled = 1;
    if (ps->count && ps->pools[ps->count - 1].slot + 1 >= capacity)
        for (int i = 0; i < ps->count; i++)
            ps->pools[i].slot = i;
    p->slot = ps->count ? ps->pools[ps->count - 1].slot + 1 : 0;
    return ps->count++;
}

int pool_plan_valid(const pool_set *ps)
{
    if (ps->count < 0 || ps->count > POOL_VALID_NUM || (ps->split != 0 && ps->split != 1))
        return 0;
    int total = 0;
    for (int i = 0; i < ps->count; i++) {
        const pool_t *p = &ps->pools[i];
        if (ps->split && (!p->enabled || p->percent < 1 || p->percent > 100))
            return 0;
        if (!ps->split && (p->percent || p->slot >= POOL_LEGACY_SLOTS))
            return 0;
        total += p->percent;
    }
    return !ps->split || total == 100;
}

int pool_split_next(const pool_set *ps, int previous)
{
    for (int offset = 1; offset <= ps->count; offset++) {
        int i = (previous + offset) % ps->count;
        if (ps->pools[i].enabled && ps->pools[i].alive)
            return i;
    }
    return -1;
}

void pool_mark_dead(pool_set *ps, int idx)
{
    if (idx >= 0 && idx < ps->count)
        ps->pools[idx].alive = 0;
}

void pool_mark_alive(pool_set *ps, int idx)
{
    if (idx >= 0 && idx < ps->count)
        ps->pools[idx].alive = 1;
}

int pool_backoff_next(pool_set *ps)
{
    if (ps->backoff_ms == 0)
        ps->backoff_ms = ps->backoff_base_ms;
    else if (ps->backoff_ms < ps->backoff_max_ms) {
        long doubled   = (long)ps->backoff_ms * 2;
        ps->backoff_ms = doubled > ps->backoff_max_ms ? ps->backoff_max_ms : (int)doubled;
    }
    return ps->backoff_ms;
}

void pool_backoff_reset(pool_set *ps)
{
    ps->backoff_ms = 0;
}
