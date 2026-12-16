// SPDX-License-Identifier: MIT
#include "sv2.h"
#include "osif.h"
#include "work.h"
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <unistd.h>
#include <secp256k1_ellswift.h>
#include <secp256k1_schnorrsig.h>

#define PIN "9bZBweHhn6px2Quf1hADVUTrWxX65vtRBweWHP66kfkKGFTQRHs"

void osif_log(osif_loglvl_t level, const char *fmt, ...)
{
    (void)level;
    (void)fmt;
}

/* Deterministic curve operations for the independent Python pool fixture.
   The test authority uses generator G. No production key material. */
static void responder(void)
{
    uint8_t remote[64], key[32]={0}, pub[64], dh[32], cert[42], hash[32], sig[64];
    secp256k1_context *ctx=secp256k1_context_create(SECP256K1_CONTEXT_NONE);
    assert(fread(remote,1,64,stdin)==64 && fread(cert,1,10,stdin)==10);
    for (int i=2; i<=3; ++i) {
        key[31]=i;
        assert(secp256k1_ellswift_create(ctx,pub,key,NULL));
        assert(secp256k1_ellswift_xdh(ctx,dh,remote,pub,key,1,
               secp256k1_ellswift_xdh_hash_function_bip324,NULL));
        fwrite(pub,1,64,stdout);
        fwrite(dh,1,32,stdout);
    }
    secp256k1_xonly_pubkey x;
    secp256k1_keypair kp;
    assert(secp256k1_keypair_create(ctx,&kp,key));
    assert(secp256k1_keypair_xonly_pub(ctx,&x,NULL,&kp));
    assert(secp256k1_xonly_pubkey_serialize(ctx,cert+10,&x));
    sha256(cert,sizeof cert,hash);
    key[31]=1;
    assert(secp256k1_keypair_create(ctx,&kp,key));
    assert(secp256k1_schnorrsig_sign32(ctx,sig,hash,&kp,NULL));
    fwrite(sig,1,64,stdout);
    secp256k1_context_destroy(ctx);
}

typedef struct {
    stratum_transport t;
    unsigned lane, jobs, results;
    const char *url;
    int invalid;
} test_lane;

static int handle(void *arg, sv1_client *c, const sv1_event *ev)
{
    test_lane *l=arg;
    assert(!l->invalid || (l->invalid==2 && ev->type!=SV1_EV_NOTIFY));
    if (ev->type==SV1_EV_NOTIFY) {
        l->jobs++;
        if (l->lane==2) {
            assert(!strcmp(c->job.prevhash,"03020100070605040b0a09080f0e0d0c13121110171615141b1a19181f1e1d1c"));
            if (c->job.standard_root[0]) {
                assert(!*c->xnonce1 && !c->xnonce2_size && !c->job.n_merkle);
                assert(!c->job.coinb1 && !c->job.coinb2 && strlen(c->job.standard_root)==64);
            } else {
                assert(!strcmp(c->xnonce1,"abcd1234") && c->xnonce2_size==8);
                assert(!strcmp(c->job.coinb1,"cafe") && !strcmp(c->job.coinb2,"42"));
                assert(c->job.n_merkle==1 && strlen(c->job.merkle[0])==64);
            }
            assert(c->job.clean_jobs==(l->jobs==1));
            assert(c->difficulty==(l->jobs==1 ? 4096 : 8192));
            mc_job work = {.version=c->job.version, .prevhash=c->job.prevhash,
                .coinb1=c->job.coinb1, .coinb2=c->job.coinb2, .merkle=c->job.merkle[0],
                .nbits=c->job.nbits, .ntime=c->job.ntime, .xnonce1=c->xnonce1,
                .xnonce2="0102030405060708", .nonce="12345678", .version_bits="00002000",
                .fixed_root=c->job.standard_root[0] ? c->job.standard_root : NULL,
                .mask="1fffe000"};
            uint8_t header[80], root[32];
            assert(!mc_build_header(&work,header,root));
            assert(fwrite(header,1,80,stdout)==80);
        }
        int batch=l->lane==2 && l->jobs==1 ? 2 : 1;
        for (int i=0; i<batch; ++i) {
            char *line=sv1_build_submit(c,"worker",c->job.job_id,c->job.standard_root[0]?"":"0102030405060708",
                    c->job.ntime,i?"12345679":"12345678","00002000");
            int id;
            assert(line && sscanf(line,"{\"id\":%d",&id)==1);
            sv1_inflight_set_share(id,c->difficulty,l->lane);
            assert(l->t.send_line(l->t.io,line)==0);
            free(line);
        }
    } else if (ev->type==SV1_EV_SUBMIT_RESULT) {
        assert(ev->submit_chip==l->lane && !ev->submit_lost);
        ++l->results;
        if (l->lane==1) return ev->submit_accepted;
        assert(ev->submit_accepted==(l->results<3));
        assert(ev->submit_difficulty==(l->results<3 ? 4096 : 8192));
        if (l->results==3) {
            assert(!strcmp(ev->err_msg,"stale-share"));
            return 1;
        }
    }
    return 0;
}

static void *client(void *arg)
{
    test_lane *l=arg;
    int port;
    char host[256];
    sv1_client c;
    sv1_init(&c);
    c.owner=l->lane;
    assert(!stratum_parse_url(l->url,host,sizeof host,&port) && !strcmp(host,"127.0.0.1"));
    assert(!stratum_tcp_connect(&l->t,host,port));
    int rc=stratum_run_pool(l->url,50,&c,&l->t,"worker","v1-only","NexusOS/RC20",handle,l);
    if (l->invalid==2) assert(rc==STRATUM_END_ERROR && !c.has_job && !c.accepted);
    else if (l->invalid) assert(rc==STRATUM_END_REFUSED && !stratum_session_established(&c));
    else assert(rc==STRATUM_END_STOPPED && c.accepted==l->lane && c.rejected==l->lane-1);
    stratum_tcp_close(&l->t);
    sv1_free(&c);
    return NULL;
}

int main(int argc, char **argv)
{
    if (argc==2 && !strcmp(argv[1],"curve")) { responder(); return 0; }
    if (argc==3) {
        test_lane a={.lane=1,.url=argv[1]}, b={.lane=2,.url=argv[2]};
        pthread_t tid;
        b.invalid=!strcmp(argv[1],"malformed") ? 2 : !strcmp(argv[1],"invalid");
        if (!b.invalid) assert(!pthread_create(&tid,NULL,client,&a));
        client(&b);
        if (!b.invalid) assert(!pthread_join(tid,NULL));
        assert(!sv1_inflight_count());
        return 0;
    }
    char host[64];
    int port, fd[2];
    assert(!stratum_parse_url(SV2_SCHEME "[::1]:1234/" PIN,host,sizeof host,&port));
    assert(!strcmp(host,"::1") && port==1234);
    assert(stratum_parse_url(SV2_SCHEME "a:1",host,sizeof host,&port)<0);
    assert(stratum_parse_url(SV2_SCHEME "a:1/" PIN "z",host,sizeof host,&port)<0);
    assert(!socketpair(AF_UNIX,SOCK_STREAM,0,fd));
    sv2_wire a={.fd=fd[0]}, b={.fd=fd[1]};
    uint8_t type, data[32]={7}, buf[32];
    assert(!sv2_write(&a,0x21,1,data,sizeof data));
    assert(sv2_read(&b,&type,1,buf,sizeof buf,1)==32 && type==0x21 && buf[0]==7);
    b.rx[0]=1;
    assert(!sv2_write(&a,0x21,1,data,sizeof data));
    assert(sv2_read(&b,&type,1,buf,sizeof buf,1)<0);
    close(fd[0]);
    close(fd[1]);
    return 0;
}
