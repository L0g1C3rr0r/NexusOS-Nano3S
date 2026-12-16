// SPDX-License-Identifier: MIT
/* Stratum V2 mining protocol, one standard or extended channel per pool connection.
   Keep the existing ASIC work, dedup and share attribution interfaces. */
#include "sv2.h"
#include "jread.h"
#include "osif.h"
#include <openssl/crypto.h>
#include <math.h>
#include <pthread.h>
#include <stdlib.h>
#include <stdio.h>
#include <sys/socket.h>

enum { SETUP = 0, SETUP_OK = 1, SETUP_ERROR = 2,
       STD_OPEN = 0x10, STD_OPEN_OK = 0x11, OPEN_ERROR = 0x12,
       STD_JOB = 0x15, STD_SUBMIT = 0x1a, OPEN = 0x13, OPEN_OK = 0x14, SUBMIT = 0x1b,
       ACCEPT = 0x1c, REJECT = 0x1d, JOB = 0x1f, PREV = 0x20, TARGET = 0x21 };
enum { FUTURE = 8, PENDING = 64 };
typedef struct { uint32_t sequence; int id; } pending_share;
struct sv2_session {
    sv2_wire wire;
    sv1_client *client;
    stratum_on_event callback;
    void *ctx;
    uint32_t channel, group, bits, next;
    uint8_t suffix_size, prev[32], body[16384];
    sv1_job future[FUTURE];
    pthread_mutex_t lock; /* TX nonce, sequence and pending replies only */
    pending_share pending[PENDING];
    unsigned count;
    int failed, standard;
};

sv2_session *sv2_new(int fd)
{
    sv2_session *s = calloc(1,sizeof *s);
    if (!s) return NULL;
    if (pthread_mutex_init(&s->lock,NULL)) { free(s); return NULL; }
    s->wire.fd = fd;
    return s;
}

static void clear_future(sv2_session *s)
{
    for (int i=0; i<FUTURE; ++i) stratum_free_job(&s->future[i]);
}

void sv2_destroy(sv2_session *s)
{
    if (!s) return;
    clear_future(s);
    pthread_mutex_destroy(&s->lock);
    OPENSSL_cleanse(&s->wire,sizeof s->wire);
    free(s);
}

static int event(sv2_session *s, sv1_event_type type)
{
    sv1_event ev = {.type=type, .err_msg=""};
    return s->callback && s->callback(s->ctx,s->client,&ev) ? STRATUM_END_STOPPED : 0;
}

static void hex(char *out, const uint8_t *p, size_t n)
{
    static const char digits[] = "0123456789abcdef";
    for (size_t i=0; i<n; ++i) {
        *out++ = digits[p[i]>>4];
        *out++ = digits[p[i]&15];
    }
    *out = 0;
}

static char *hexdup(const uint8_t *p, size_t n)
{
    char *out = malloc(n*2+1);
    if (out) hex(out,p,n);
    return out;
}

static int target(sv2_session *s, const uint8_t *p)
{
    double value = 0;
    for (int i=31; i>=0; --i) value = value * 256 + p[i];
    if (!value) return -1;
    s->client->next_diff = ldexp(65535.0,208)/value;
    return event(s,SV1_EV_SET_DIFFICULTY);
}

static int activate(sv2_session *s, sv1_job *job, uint32_t ntime, int clean)
{
    if (!s->bits || !ntime) return -1;
    job->prevhash = hexdup(s->prev,32);
    if (!job->prevhash) return -1;
    snprintf(job->ntime,sizeof job->ntime,"%08x",ntime);
    snprintf(job->nbits,sizeof job->nbits,"%08x",s->bits);
    job->clean_jobs = clean;
    stratum_activate_job(s->client,job);
    return event(s,SV1_EV_NOTIFY);
}

static int previous(sv2_session *s, const uint8_t *p, size_t n)
{
    if (n != 48) return -1;
    char id[9];
    snprintf(id,sizeof id,"%08x",rd32(p+4));
    for (int i=0; i<FUTURE; ++i) {
        if (strncmp(s->future[i].job_id,id,8)) continue;
        /* The existing ASIC pipeline expects a word-swapped prevhash. */
        for (unsigned j=0; j<32; ++j) s->prev[j] = p[8+(j^3)];
        s->bits = rd32(p+44);
        int rc = activate(s,&s->future[i],rd32(p+40),1);
        clear_future(s);
        return rc;
    }
    return -1;
}

static int job_message(sv2_session *s, const uint8_t *p, size_t n)
{
    if (n < 9 || p[8]>1) return -1;
    int immediate = p[8];
    size_t off = immediate ? 13 : 9;
    if (n < off+4) return -1;
    uint32_t version = rd32(p+off);
    sv1_job job = {0};
    /* Store the original version with the job, including for late nonces. */
    snprintf(job.job_id,sizeof job.job_id,"%08x%08x",rd32(p+4),version);
    snprintf(job.version,sizeof job.version,"%08x",version);
    int result = -1;
    if (s->standard) {
        if (n != off+4+32) return -1;
        hex(job.standard_root,p+off+4,32);
    } else {
        if (n < off+6 || p[off+4] != 1 || p[off+5]>SV1_MAX_MERKLE) return -1;
        job.n_merkle = p[off+5];
        off += 6;
        if (off + job.n_merkle*32 + 4 > n) return -1;
        for (size_t j=0; j<job.n_merkle; ++j,off+=32) {
            job.merkle[j] = hexdup(p+off,32);
            if (!job.merkle[j]) goto out;
        }
        unsigned a = rd16(p+off);
        off += 2;
        if (off+a+2 > n) goto out;
        unsigned b = rd16(p+off+a);
        if (off+a+2+b != n) goto out;
        job.coinb1 = hexdup(p+off,a);
        job.coinb2 = hexdup(p+off+a+2,b);
        if (!job.coinb1 || !job.coinb2) goto out;
    }
    if (immediate) {
        result = activate(s,&job,rd32(p+9),0);
    } else {
        int slot = -1;
        for (int i=0; i<FUTURE; ++i) {
            if (!strncmp(job.job_id,s->future[i].job_id,8)) goto out;
            if (!s->future[i].job_id[0]) slot=i;
        }
        if (slot<0) goto out;
        s->future[slot] = job;
        return 0;
    }
out:
    stratum_free_job(&job);
    return result;
}

static int reply(sv2_session *s, const uint8_t *p, size_t n, int accepted)
{
    if (accepted ? n!=20 : (n<9 || n!=9u+p[8])) return -1;
    unsigned count = accepted ? rd32(p+8) : 1;
    if (!count || count>PENDING) return -1;
    int ids[PENDING];
    pthread_mutex_lock(&s->lock);
    unsigned end = 0;
    while (end<s->count && s->pending[end].sequence!=rd32(p+4)) ++end;
    /* Single replies can arrive out of order. Refuse ambiguous batches. */
    if (end==s->count || (count>1 && count!=end+1)) {
        pthread_mutex_unlock(&s->lock);
        return -1;
    }
    unsigned start = end+1-count;
    for (unsigned i=0; i<count; ++i) ids[i]=s->pending[start+i].id;
    memmove(s->pending+start,s->pending+end+1,(s->count-end-1)*sizeof *s->pending);
    s->count -= count;
    pthread_mutex_unlock(&s->lock);

    for (unsigned i=0; i<count; ++i) {
        /* Resolve the pipeline's existing owner-scoped in-flight record. */
        char line[96];
        sv1_event ev;
        snprintf(line,sizeof line,"{\"id\":%d,\"result\":%s,\"error\":null}",
                 ids[i],accepted?"true":"false");
        if (sv1_feed_line(s->client,line,&ev)) return -1;
        if (!accepted) {
            size_t len = p[8] < SV1_ERR_MAX ? p[8] : SV1_ERR_MAX-1;
            for (size_t j=0; j<len; ++j)
                s->client->err_msg[j] = p[9+j]>=32 && p[9+j]<127 ? p[9+j] : '?';
            s->client->err_msg[len] = 0;
            ev.err_msg = s->client->err_msg;
        }
        if (s->callback && s->callback(s->ctx,s->client,&ev)) return STRATUM_END_STOPPED;
    }
    return 0;
}

static int hexfield(const char *p, size_t n)
{
    return p && strlen(p)==n && strspn(p,"0123456789abcdefABCDEF")==n;
}

int sv2_submit(sv2_session *s, const char *line)
{
    /* Only the local pipeline uses JSON. The socket carries binary frames. */
    json_value *v = json_parse(line);
    if (!v) return -1;
    int id = (int)json_int(json_object_get(v,"id"));
    const json_value *args = json_object_get(v,"params");
    const char *job = json_string(json_array_get(args,1));
    const char *extra = json_string(json_array_get(args,2));
    const char *ntime = json_string(json_array_get(args,3));
    const char *nonce = json_string(json_array_get(args,4));
    const char *bits = json_string(json_array_get(args,5));
    int rc = -1;
    size_t argc = json_array_size(args);
    if (id<=0 || !hexfield(job,16) || !hexfield(extra,2u*s->suffix_size) ||
        !hexfield(ntime,8) || !hexfield(nonce,8) ||
        (argc!=5 && (argc!=6 || !hexfield(bits,8)))) goto done;
    uint8_t body[25+16];
    uint32_t version = (uint32_t)strtoul(job+8,NULL,16);
    if (argc==6)
        version = (version & ~SV1_VERSION_MASK_MAX) |
                  ((uint32_t)strtoul(bits,NULL,16) & SV1_VERSION_MASK_MAX);
    wr32(body,s->channel);
    wr32(body+8,(uint32_t)(strtoull(job,NULL,16)>>32));
    wr32(body+12,(uint32_t)strtoul(nonce,NULL,16));
    wr32(body+16,(uint32_t)strtoul(ntime,NULL,16));
    wr32(body+20,version);
    body[24] = s->suffix_size;
    for (int i=0; i<s->suffix_size; ++i) {
        char byte[3] = {extra[i*2],extra[i*2+1],0};
        body[25+i] = (uint8_t)strtoul(byte,NULL,16);
    }
    pthread_mutex_lock(&s->lock);
    if (!s->failed && s->count<PENDING) {
        wr32(body+4,s->next);
        rc = s->standard ? sv2_write(&s->wire,STD_SUBMIT,1,body,24)
                         : sv2_write(&s->wire,SUBMIT,1,body,25+s->suffix_size);
        if (!rc) s->pending[s->count++] = (pending_share){s->next++,id};
    }
    if (rc) {
        s->failed=1;
        shutdown(s->wire.fd,SHUT_RDWR);
    }
    pthread_mutex_unlock(&s->lock);
done:
    json_free(v);
    return rc;
}

static size_t field(uint8_t *p, const char *str)
{
    size_t n = strlen(str);
    p[0] = (uint8_t)n;
    memcpy(p+1,str,n);
    return n+1;
}

int sv2_run(sv2_session *s, int standard, const char *url, int percent, sv1_client *c, const char *user,
            const char *agent, stratum_on_event callback, void *ctx)
{
    char host[257];
    int port;
    uint8_t pin[32], type, *p=s->body;
    if (percent<1 || percent>100 || strncmp(url,SV2_SCHEME,sizeof SV2_SCHEME-1) ||
        !agent || !user || !*user || strlen(user)>255 || strlen(agent)>255 ||
        stratum_parse_url(url,host,sizeof host,&port) || strlen(host)>255 ||
        !sv2_authority(strrchr(url,'/')+1,pin)) return STRATUM_END_REFUSED;
    if (!sv2_handshake(&s->wire,pin)) {
        osif_log(OSIF_LOG_WARN,"V2 Noise handshake failed. Check the V2 port, authority key and miner clock.");
        return STRATUM_END_REFUSED;
    }
    s->client=c;
    s->callback=callback;
    s->ctx=ctx;
    /* Mining v2 only, require BIP320 rolling. Do not send a device ID. */
    p[0]=0;
    wr32(p+1,0x00020002);
    wr32(p+5,standard ? 5 : 4); /* require standard jobs on the retry */
    size_t off = 9+field(p+9,host);
    p[off++] = (uint8_t)port;
    p[off++] = (uint8_t)(port>>8);
    off += field(p+off,agent);
    off += field(p+off,"Nano 3S");
    off += field(p+off,agent);
    p[off++]=0;
    if (sv2_write(&s->wire,SETUP,0,p,off)) return STRATUM_END_SEND;
    int n = sv2_read(&s->wire,&type,0,p,sizeof s->body,12);
    /* A standard-only peer may close before answering SetupConnection.
       Never retry corrupt records, failed authentication or fixed versions. */
    if (!standard && (n==SV2_PEER_CLOSED ||
            (n>=5 && type==SETUP_ERROR && n==5+p[4] && !rd32(p))))
        return SV2_TRY_STANDARD;
    if (n!=6 || type!=SETUP_OK || rd16(p)!=2 || (rd32(p+2)&1) ||
            (standard && (rd32(p+2)&2))) {
        osif_log(OSIF_LOG_WARN,"V2 setup failed. This miner requires version rolling.");
        return STRATUM_END_REFUSED;
    }
    int extended_only = rd32(p+2)&2;
    wr32(p,1);
    off=4+field(p+4,user);
    /* Nexus derives starting difficulty from this per-channel estimate. */
    float nominal=6.0e12f * (percent/100.0f);
    uint32_t encoded;
    memcpy(&encoded,&nominal,4);
    wr32(p+off,encoded);
    off+=4;
    memset(p+off,0,34);
    p[off+26]=p[off+27]=255; /* maximum target at difficulty one */
    p[off+32]=4; /* min_extranonce_size is extended-only */
    if (sv2_write(&s->wire,standard ? STD_OPEN : OPEN,0,p,off+(standard ? 32 : 34)))
        return STRATUM_END_SEND;
    n = sv2_read(&s->wire,&type,0,p,sizeof s->body,12);
    if (!standard && !extended_only && (n==SV2_PEER_CLOSED || n==STRATUM_END_TIMEOUT ||
            (n>=5 && type==OPEN_ERROR && rd32(p)==1 && n==5+p[4])))
        return SV2_TRY_STANDARD;
    if (standard) {
        /* The pool has incorporated the prefix into the supplied root. */
        if (n<45 || type!=STD_OPEN_OK || rd32(p)!=1 || p[40]>32 || n!=45+p[40])
            return STRATUM_END_REFUSED;
        c->xnonce2_size=0;
        c->xnonce1[0]=0;
    } else {
        if (n<47 || type!=OPEN_OK || rd32(p)!=1 || rd16(p+40)<4 || rd16(p+40)>16 ||
            p[42]>16 || n!=47+p[42]) return STRATUM_END_REFUSED;
        c->xnonce2_size=s->suffix_size=(uint8_t)rd16(p+40);
        hex(c->xnonce1,p+43,p[42]);
    }
    s->channel=rd32(p+4);
    s->group=rd32(p+n-4);
    s->standard=standard;
    c->version_rolling=1;
    c->version_mask=SV1_VERSION_MASK_MAX;
    int rc=target(s,p+8);
    if (rc) return rc;
    osif_log(OSIF_LOG_INFO,"V2 %s channel active",standard ? "standard" : "extended");
    c->state=SV1_AUTHORIZED;
    if (event(s,SV1_EV_AUTHORIZED)) return STRATUM_END_STOPPED;
    for (;;) {
        n=sv2_read(&s->wire,&type,1,p,sizeof s->body,STRATUM_RECV_TIMEOUT_S);
        if (n<4) return n==-2 ? STRATUM_END_TIMEOUT : STRATUM_END_ERROR;
        /* Group broadcasts are valid for targets and chain tips only.
           Jobs and share results must address this specific mining channel. */
        if (rd32(p)!=s->channel && !((type==PREV || type==TARGET) && rd32(p)==s->group))
            return STRATUM_END_ERROR;
        switch (type) {
        case STD_JOB:
        case JOB:
            if ((type==STD_JOB)!=s->standard) return STRATUM_END_ERROR;
            rc=job_message(s,p,n);
            break;
        case PREV: rc=previous(s,p,n); break;
        case TARGET: rc=n==36 ? target(s,p+4) : -1; break;
        case ACCEPT:
        case REJECT: rc=reply(s,p,n,type==ACCEPT); break;
        default: return STRATUM_END_ERROR; /* close, redirect or unsupported extension */
        }
        if (rc) return rc;
    }
}
