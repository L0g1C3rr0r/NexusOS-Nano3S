// SPDX-License-Identifier: MIT
/* SV2 specification §4. Initiator only. One reader and one serialized writer. */
#include "sv2.h"
#include <errno.h>
#include <poll.h>
#include <sys/socket.h>
#include <time.h>
#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <openssl/rand.h>
#include <secp256k1_ellswift.h>
#include <secp256k1_schnorrsig.h>

static uint64_t now_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

static int transfer(int fd, uint8_t *p, size_t n, int tx, uint64_t until)
{
    size_t initial = n;
    struct pollfd f = {.fd = fd, .events = tx ? POLLOUT : POLLIN};
    while (n) {
        uint64_t now = now_ms();
        if (now >= until) return -2;
        int ready = poll(&f, 1, (int)(until-now));
        if (ready < 0 && errno == EINTR) continue;
        if (ready <= 0) return ready ? -1 : -2;
        ssize_t k = tx ? send(fd,p,n,MSG_DONTWAIT|MSG_NOSIGNAL) : recv(fd,p,n,MSG_DONTWAIT);
        if (k < 0 && (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK)) continue;
        if (!tx && !k && n == initial) return SV2_PEER_CLOSED;
        if (k <= 0) return -1;
        p += k;
        n -= k;
    }
    return 0;
}

static int crypt_record(const uint8_t key[32], uint64_t nonce, const uint8_t *aad,
                        uint8_t *p, int n, uint8_t tag[16], int tx)
{
    uint8_t iv[12] = {0}, tail[16];
    wr32(iv+4, (uint32_t)nonce);
    wr32(iv+8, (uint32_t)(nonce >> 32));
    EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
    int k = 0;
    int ok = ctx && EVP_CipherInit_ex(ctx, EVP_chacha20_poly1305(), NULL, key, iv, tx) == 1 &&
        (tx || EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_AEAD_SET_TAG, 16, tag) == 1) &&
        (!aad || EVP_CipherUpdate(ctx, NULL, &k, aad, 32) == 1) &&
        EVP_CipherUpdate(ctx, p, &k, p, n) == 1 && k == n &&
        EVP_CipherFinal_ex(ctx, tail, &k) == 1 && !k &&
        (!tx || EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_AEAD_GET_TAG, 16, tag) == 1);
    EVP_CIPHER_CTX_free(ctx);
    return ok;
}

static void mix(uint8_t h[32], const uint8_t *data, size_t n)
{
    sha256_ctx c;
    sha256_init(&c);
    sha256_update(&c,h,32);
    sha256_update(&c,data,n);
    sha256_final(&c,h);
}

static int derive(const uint8_t ck[32], const uint8_t *input, size_t len,
                  uint8_t first[32], uint8_t second[32])
{
    uint8_t tmp[32], block[33] = {1};
    int ok = HMAC(EVP_sha256(),ck,32,input,len,tmp,NULL) &&
             HMAC(EVP_sha256(),tmp,32,block,1,first,NULL);
    if (ok) {
        memcpy(block,first,32);
        block[32] = 2;
        ok = HMAC(EVP_sha256(),tmp,32,block,sizeof block,second,NULL) != NULL;
    }
    OPENSSL_cleanse(tmp,sizeof tmp);
    OPENSSL_cleanse(block,sizeof block);
    return ok;
}

static int certificate(secp256k1_context *ctx, const secp256k1_xonly_pubkey *authority,
                       const uint8_t *server, const uint8_t *cert)
{
    secp256k1_pubkey pub;
    secp256k1_xonly_pubkey x;
    uint8_t fields[42], digest[32];
    time_t now = time(NULL);
    if (rd16(cert) != 1 || now < (time_t)rd32(cert+2) || now > (time_t)rd32(cert+6) ||
        !secp256k1_ellswift_decode(ctx,&pub,server) ||
        !secp256k1_xonly_pubkey_from_pubkey(ctx,&x,NULL,&pub) ||
        !secp256k1_xonly_pubkey_serialize(ctx,fields+10,&x)) return 0;
    memcpy(fields,cert,10);
    sha256(fields,sizeof fields,digest);
    return secp256k1_schnorrsig_verify(ctx,cert+10,digest,32,authority);
}

int sv2_handshake(sv2_wire *w, const uint8_t authority[32])
{
    static const char protocol[] = "Noise_NX_Secp256k1+EllSwift_ChaChaPoly_SHA256";
    struct { uint8_t sk[32], aux[32], ck[32], dh[32], k[32]; } secret;
    uint8_t e[64], response[234], h[32], aad[32];
    secp256k1_context *ctx = secp256k1_context_create(SECP256K1_CONTEXT_NONE);
    secp256k1_xonly_pubkey pin;
    int ok = 0;
    uint64_t until = now_ms()+12000;
    if (!ctx || !secp256k1_xonly_pubkey_parse(ctx,&pin,authority) ||
        RAND_bytes(secret.aux,32) != 1 || !secp256k1_context_randomize(ctx,secret.aux) ||
        RAND_bytes(secret.sk,32) != 1 || RAND_bytes(secret.aux,32) != 1 ||
        !secp256k1_ellswift_create(ctx,e,secret.sk,secret.aux) ||
        transfer(w->fd,e,64,1,until) || transfer(w->fd,response,sizeof response,0,until)) goto out;

    sha256(protocol,sizeof protocol-1,secret.ck);
    sha256(secret.ck,32,h);
    mix(h,e,64);
    mix(h,e,0); /* empty first payload */
    mix(h,response,64);
    /* ee decrypts the static key, then es decrypts its signed certificate.
       Each MixKey resets the handshake nonce. Hash before in-place decryption. */
    for (int i=0; i<2; ++i) {
        uint8_t *peer = response + (i ? 64 : 0);
        uint8_t *data = response + (i ? 144 : 64);
        int len = i ? 74 : 64;
        memcpy(aad,h,32);
        mix(h,data,len+16);
        if (!secp256k1_ellswift_xdh(ctx,secret.dh,e,peer,secret.sk,0,
                secp256k1_ellswift_xdh_hash_function_bip324,NULL) ||
            !derive(secret.ck,secret.dh,32,secret.ck,secret.k) ||
            !crypt_record(secret.k,0,aad,data,len,data+len,0)) goto out;
    }
    ok = certificate(ctx,&pin,response+64,response+144) &&
         derive(secret.ck,e,0,w->tx,w->rx);
out:
    OPENSSL_cleanse(&secret,sizeof secret);
    secp256k1_context_destroy(ctx);
    return ok;
}

/* Nano jobs fit in a single Noise payload record. Never allocate from a
   peer's 24-bit length or reuse nonces after a partial record. */
int sv2_read(sv2_wire *w, uint8_t *type, int channel, uint8_t *body, size_t cap, int timeout)
{
    uint8_t header[22], tag[16];
    uint64_t until = now_ms()+1000u*timeout;
    int rc = transfer(w->fd,header,sizeof header,0,until);
    if (rc) return rc;
    if (w->rx_nonce >= UINT64_MAX-1 ||
        !crypt_record(w->rx,w->rx_nonce++,NULL,header,6,header+6,0) ||
        rd16(header) != (channel ? 0x8000u : 0u) || header[5]) return -1;
    size_t n = rd16(header+3);
    if (!n || n > cap || n > 65519) return -1;
    *type = header[2];
    if ((rc=transfer(w->fd,body,n,0,until)) || (rc=transfer(w->fd,tag,16,0,until)))
        return rc == SV2_PEER_CLOSED ? -1 : rc;
    return crypt_record(w->rx,w->rx_nonce++,NULL,body,(int)n,tag,0) ? (int)n : -1;
}

int sv2_write(sv2_wire *w, uint8_t type, int channel, uint8_t *body, size_t len)
{
    uint8_t frame[22+1024+16] = {0};
    if (!len || len>1024 || w->tx_nonce >= UINT64_MAX-1) return -1;
    frame[1] = channel ? 128 : 0;
    frame[2] = type;
    wr32(frame+3,(uint32_t)len);
    memcpy(frame+22,body,len);
    if (!crypt_record(w->tx,w->tx_nonce++,NULL,frame,6,frame+6,1) ||
        !crypt_record(w->tx,w->tx_nonce++,NULL,frame+22,(int)len,frame+22+len,1)) return -1;
    return transfer(w->fd,frame,len+38,1,now_ms()+5000);
}
