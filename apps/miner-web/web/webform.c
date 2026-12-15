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

#define _DEFAULT_SOURCE

#include "webform.h"
#include "sv2_url.h"
#include "hex.h"

#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

size_t web_url_decode(char *dst, size_t cap, const char *src, size_t len)
{
    size_t o = 0;
    for (size_t i = 0; i < len; i++) {
        int c = (unsigned char)src[i];
        if (c == '+')
            c = ' ';
        else if (c == '%') {
            if (i + 2 >= len)
                goto invalid;
            int h = hex_nibble((unsigned char)src[i + 1]);
            int l = hex_nibble((unsigned char)src[i + 2]);
            if (h < 0 || l < 0)
                goto invalid;
            c = (h << 4) | l;
            i += 2;
        }
        if (c < 0x20 || c == 0x7f || o + 1 >= cap)
            goto invalid;
        dst[o++] = (char)c;
    }
    if (cap)
        dst[o] = 0;
    return o;
invalid:
    if (cap)
        dst[0] = 0;
    return SIZE_MAX;
}

int web_form_get(const char *body, const char *key, char *out, size_t cap)
{
    if (cap)
        out[0] = '\0';
    if (!body || !key)
        return 0;
    size_t      klen  = strlen(key);
    int         found = 0;
    const char *p     = body;
    while (*p) {
        if (!strncmp(p, key, klen) && p[klen] == '=') {
            const char *v    = p + klen + 1;
            const char *e    = strchr(v, '&');
            size_t      vlen = e ? (size_t)(e - v) : strlen(v);
            if (found || web_url_decode(out, cap, v, vlen) == SIZE_MAX) {
                if (cap)
                    out[0] = 0;
                return -1;
            }
            found = 1;
        }
        const char *amp = strchr(p, '&');
        if (!amp)
            break;
        p = amp + 1;
    }
    return found;
}

/* Canonicalize the two-field editor and pasted Stratum endpoints. Older
 * clients that send only poolN retain their existing wire format. */
static int build_endpoint(char *address, size_t cap, const char *port, const char *authority)
{
    const char prefix[] = "stratum+tcp://";
    const char *host = address;
    if (!strncmp(host, prefix, sizeof prefix - 1)) host += sizeof prefix - 1;
    else if (strstr(host, "://")) return -1;
    const char *ext = strchr(host, '#');
    if (ext && strcmp(ext, "#xnsub")) return -1;
    size_t n = ext ? (size_t)(ext-host) : strlen(host);
    const char *end = memchr(host, ':', n);
    if (*host == '[') {
        const char *close = memchr(host, ']', n);
        if (!close || close == host+1) return -1;
        end = close+1 < host+n ? close+1 : NULL;
        if (end && *end != ':') return -1;
    }
    size_t len = end ? (size_t)(end-host) : n;
    if (!len || strcspn(host, " /\\?@\t\r\n") < len) return -1;
    char embedded[6] = "";
    if (end) {
        size_t digits = n-len-1;
        if (!digits || digits >= sizeof embedded) return -1;
        memcpy(embedded,end+1,digits);
        if (*port && strcmp(port,embedded)) return -1;
        port=embedded;
    }
    if (!*port || strlen(port)>5 || strspn(port,"0123456789")!=strlen(port)) return -1;
    int number=atoi(port);
    if (number<1 || number>65535) return -1;
    char url[POOL_URL_MAX];
    uint8_t pin[32];
    if (authority && (ext || host!=address || !sv2_authority(authority,pin))) return -1;
    int size=snprintf(url,sizeof url,"%s%.*s:%d%s%s",authority?SV2_SCHEME:prefix,
                      (int)len,host,number,authority?"/":"",authority?authority:(ext?ext:""));
    if (size<0 || (size_t)size>=cap) return -1;
    memcpy(address,url,(size_t)size+1);
    return 0;
}

int web_pools_from_form(const char *body, pool_set *ps)
{
    pool_set fresh;
    char     pass[POOL_PASS_MAX];
    int      rc = -1;
    pool_init(&fresh, 0, 0);
    char mode[16];
    if (web_form_get(body, "mode", mode, sizeof mode) < 0)
        goto out;
    fresh.split = !strcmp(mode, "split");
    if (*mode && !fresh.split && strcmp(mode, "failover"))
        goto out;
    for (int i = 1; i <= POOL_VALID_NUM; i++) {
        char kp[16], kw[16], kk[16];
        char url[POOL_URL_MAX], user[POOL_USER_MAX];
        snprintf(kp, sizeof kp, "pool%d", i);
        snprintf(kw, sizeof kw, "worker%d", i);
        snprintf(kk, sizeof kk, "passwd%d", i);
        if (web_form_get(body, kp, url, sizeof url) < 0 ||
                web_form_get(body, kw, user, sizeof user) < 0 ||
                web_form_get(body, kk, pass, sizeof pass) < 0)
            goto out;
        char port_key[16], port[6];
        snprintf(port_key,sizeof port_key,"port%d",i);
        int has_port=web_form_get(body,port_key,port,sizeof port);
        char field[24], protocol[4], authority[53];
        snprintf(field,sizeof field,"protocol%d",i);
        if (web_form_get(body,field,protocol,sizeof protocol)<0) goto out;
        int v2 = !strcmp(protocol,"v2");
        snprintf(field,sizeof field,"authority%d",i);
        if (web_form_get(body,field,authority,sizeof authority)<0 ||
                (*protocol && !v2 && strcmp(protocol,"v1")) || (v2 && !has_port) ||
                (!v2 && *authority) || has_port<0 ||
                (has_port && (*url || *port) &&
                 build_endpoint(url,sizeof url,port,v2?authority:NULL)<0)) goto out;
        if (v2 && *url) strcpy(pass,"x"); /* no V1 password on an extended channel */
        if (strchr(user, '"') || strchr(user, '\\') || strchr(pass, '"') || strchr(pass, '\\'))
            goto out;
        /* row i is slot i-1; an empty URL or worker leaves the slot free */
        char key[16], weight[4];
        snprintf(key, sizeof key, "percent%d", i);
        if (web_form_get(body, key, weight, sizeof weight) < 0)
            goto out;
        if (*mode && (*url || *user || *pass || *weight)) {
            if (!*url || !*user || (!fresh.split && (i > 2 || *weight)))
                goto out;
            if (fresh.split && (!*weight || strspn(weight, "0123456789") != strlen(weight)))
                goto out;
        }
        if (!url[0] || !user[0])
            continue;
        int idx = pool_add(&fresh, url, user, pass);
        if (idx < 0)
            goto out;
        snprintf(key, sizeof key, "ticker%d", i);
        if (web_form_get(body, key, fresh.pools[idx].ticker, sizeof fresh.pools[idx].ticker) < 0 ||
                !pool_ticker_valid(fresh.pools[idx].ticker)) goto out;
        fresh.pools[idx].slot = i - 1;
        fresh.pools[idx].percent = *weight ? atoi(weight) : 0;
    }
    if (!pool_plan_valid(&fresh) || (*mode && !fresh.split && fresh.count && fresh.pools[0].slot != 0))
        goto out;
    *ps = fresh;
    rc  = ps->count;
out:
    explicit_bzero(pass, sizeof pass);
    explicit_bzero(&fresh, sizeof fresh);
    return rc;
}
