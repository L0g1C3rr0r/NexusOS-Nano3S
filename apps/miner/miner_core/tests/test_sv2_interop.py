# SPDX-License-Identifier: MIT
"""Loopback mixed mining test. Run with Python cryptography and path to test_sv2."""
import hashlib
import hmac
import json
import socket
import subprocess
import sys
import time
from struct import pack, unpack
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305

CLIENT = sys.argv[1]
KEY = "9bZBweHhn6px2Quf1hADVUTrWxX65vtRBweWHP66kfkKGFTQRHs"
ZERO = bytes(12)
CHANNEL = 17
GROUP = 83


def sha(msg):
    return hashlib.sha256(msg).digest()


def hkdf(chain, secret):
    tmp = hmac.digest(chain, secret, 'sha256')
    first = hmac.digest(tmp, b'\1', 'sha256')
    return first, hmac.digest(tmp, first+b'\2', 'sha256')


def read(sock, size):
    result = b''
    while len(result) < size:
        chunk = sock.recv(size-len(result))
        assert chunk, 'unexpected EOF'
        result += chunk
    return result


class Peer:
    def __init__(self, sock, fault):
        self.sock = sock
        e = read(sock, 64)
        now = int(time.time())
        cert = pack('<HII', 1, now-100, now-10 if fault == 'expired' else now+100)
        vector = subprocess.check_output([CLIENT, 'curve'], input=e+cert)
        server, ee, static, es, signature = unpack('<64s32s64s32s64s', vector)
        if fault == 'signature':
            signature = bytes(64)
        chain = sha(b'Noise_NX_Secp256k1+EllSwift_ChaChaPoly_SHA256')
        transcript = sha(sha(sha(sha(chain)+e))+server)
        chain, key = hkdf(chain, ee)
        sealed = ChaCha20Poly1305(key).encrypt(ZERO, static, transcript)
        chain, key = hkdf(chain, es)
        proof = ChaCha20Poly1305(key).encrypt(ZERO, cert+signature, sha(transcript+sealed))
        sock.sendall(server+sealed+proof)
        rx, tx = hkdf(chain, b'')
        self.rx, self.tx = ChaCha20Poly1305(rx), ChaCha20Poly1305(tx)
        self.inbound = self.outbound = 0

    def send(self, msg, body, corrupt=False):
        header = pack('<HBI', 0x8000 if msg >= 0x15 else 0, msg, len(body))[:6]
        for data in (header, body):
            encrypted = self.tx.encrypt(pack('<IQ', 0, self.outbound), data, b'')
            if corrupt and data is body:
                encrypted = encrypted[:-1]+bytes([encrypted[-1]^1])
            self.sock.sendall(encrypted)
            self.outbound += 1

    def receive(self, msg):
        def record(n):
            nonce = pack('<IQ', 0, self.inbound)
            self.inbound += 1
            return self.rx.decrypt(nonce, read(self.sock, n+16), b'')
        ext, kind, size = unpack('<HBI', record(6)+b'\0')
        assert kind == msg and ext == (0x8000 if msg >= 0x15 else 0)
        return record(size)


def listener():
    sock = socket.socket()
    sock.bind(('127.0.0.1', 0))
    sock.listen()
    sock.settimeout(6)
    return sock


def v1_handshake(sock):
    f = sock.makefile('rwb', buffering=0)
    for name, answer in [('configure', {}), ('subscribe', [[], 'abcd1234', 8]), ('authorize', True)]:
        msg = json.loads(f.readline())
        assert msg['method'] == 'mining.'+name
        if name == 'authorize':
            assert msg['params'] == ['worker', 'v1-only']
        f.write(json.dumps(dict(id=msg['id'], result=answer, error=None)).encode()+b'\n')
    params = ['v1', '00'*32, 'cafe', '42', [], '20000000', '1d00ffff', '65000000', True]
    f.write(json.dumps(dict(id=None, method='mining.notify', params=params)).encode()+b'\n')
    return f


def decline_extended(sock, fault):
    peer = Peer(sock, None)
    assert peer.receive(0)[:9] == pack('<BHHI', 0, 2, 2, 4)
    if fault == 'setup-declined':
        peer.send(2, pack('<IB', 0, 17)+b'unsupported-flags')
    else:
        peer.send(1, pack('<HI', 2, 0))
        assert len(peer.receive(0x13)) == 49
        if fault == 'closed':
            return
        if fault == 'silent':
            sock.settimeout(18)
            assert not sock.recv(1)
            return
        peer.send(0x12, pack('<IB', 1, 13)+b'standard-only')
    assert not sock.recv(1)


def exchange(peer, a, b, fault, standard):
    if fault in ('expired', 'signature'):
        assert not b.recv(1), 'sent data after a failed handshake'
        return
    setup = peer.receive(0)
    assert setup[:9] == pack('<BHHI', 0, 2, 2, 5 if standard else 4) and b'NexusOS/RC20' in setup
    flags = {'fixed': 1, 'extended-only': 2}.get(fault, 0)
    peer.send(1, pack('<HI', 2, flags), corrupt=fault == 'tag')
    if fault in ('tag', 'fixed', 'extended-only'):
        assert not b.recv(1)
        return
    request = peer.receive(0x10 if standard else 0x13)
    assert request[:11] == pack('<IB', 1, 6)+b'worker' and len(request) == (47 if standard else 49)
    assert abs(unpack('<f', request[11:15])[0]/3e12 - 1) < 1e-6
    assert b'v1-only' not in request
    assert standard or request[-2:] == b'\4\0'
    target = (65535 << 208)//4096
    if standard:
        opened = pack('<II32sB4sI', 1, CHANNEL, target.to_bytes(32, 'little'),
                      4, bytes.fromhex('abcd1234'), GROUP)
        peer.send(0x11, opened[:-1] if fault == 'short-open' else opened)
        if fault == 'short-open':
            assert not b.recv(1)
            return
        job = pack('<I32s', 0x20000000, bytes(range(32,64)))
        kind = 0x15
    else:
        kind = 0x1f
        peer.send(0x14, pack('<II32sHB4sI', 1, CHANNEL, target.to_bytes(32, 'little'),
                             8, 4, bytes.fromhex('abcd1234'), GROUP))
        job = pack('<IBB32sH2sHB', 0x20000000, 1, 1, bytes(32), 2, b'\xca\xfe', 1, 66)
    if fault:
        if fault == 'wrong-job-type':
            peer.send(0x1f if standard else 0x15, pack('<IIB', CHANNEL, 42, 0)+job)
        elif fault == 'channel':
            peer.send(kind, pack('<IIB', GROUP, 42, 0)+job)
        elif fault == 'truncated':
            peer.send(kind, pack('<IIB', CHANNEL, 42, 0)+job[:-1])
        else:
            peer.send(0x20, pack('<II32sII', CHANNEL, 99, bytes(32), 1, 1))
        assert not b.recv(1)
        return
    f = v1_handshake(a)
    peer.send(kind, pack('<IIB', CHANNEL, 42, 0)+job)
    peer.send(0x20, pack('<II32sII', GROUP if standard else CHANNEL, 42, bytes(range(32)), 0x65000000, 0x1d00ffff))
    # Keep both lanes' shares outstanding before either receives credit.
    v1 = json.loads(f.readline())
    assert v1['method'] == 'mining.submit' and v1['params'][1] == 'v1'
    def verify_submit(seq, job_id, nonce, ntime):
        expected = pack('<6I', CHANNEL, seq, job_id, nonce, ntime, 0x20002000)
        if standard:
            assert peer.receive(0x1a) == expected
        else:
            assert peer.receive(0x1b) == expected + bytes([8]) + bytes(range(1, 9))
    for i in range(2):
        verify_submit(i, 42, 0x12345678+i, 0x65000000)
    peer.send(0x1c, pack('<IIIQ', CHANNEL, 1, 2, 8192))
    f.write(json.dumps(dict(id=v1['id'], result=True, error=None)).encode()+b'\n')
    peer.send(0x21, pack('<I', GROUP if standard else CHANNEL)+(target//2).to_bytes(32, 'little'))
    peer.send(kind, pack('<IIBI', CHANNEL, 43, 1, 0x65000001)+job)
    verify_submit(2, 43, 0x12345678, 0x65000001)
    peer.send(0x1d, pack('<IIB', CHANNEL, 2, 11)+b'stale-share')
    f.close()


def run(fault, standard=False, decline=None):
    with listener() as one, listener() as two:
        url1 = 'invalid' if fault else f'stratum+tcp://127.0.0.1:{one.getsockname()[1]}'
        url2 = f'stratum2+tcp://127.0.0.1:{two.getsockname()[1]}/{KEY}'
        if fault in ('channel', 'truncated', 'unknown-job', 'wrong-job-type'):
            url1 = 'malformed'
        proc = subprocess.Popen([CLIENT, url1, url2], stdout=subprocess.PIPE)
        try:
            if standard:
                with two.accept()[0] as first:
                    first.settimeout(6)
                    decline_extended(first, decline)
            with two.accept()[0] as b, (one if fault else one.accept()[0]) as a:
                a.settimeout(6)
                b.settimeout(6)
                exchange(Peer(b, fault), a, b, fault, standard)
                output, _ = proc.communicate(timeout=5)
                assert proc.returncode == 0
                if not fault:
                    coinbase = bytes.fromhex('cafeabcd1234010203040506070842')
                    root = bytes(range(32,64)) if standard else sha(sha(sha(sha(coinbase))+bytes(32)))
                    prefix = pack('<I', 0x20002000)+bytes(range(32))+root
                    assert output == b''.join(prefix+pack('<III', 0x65000000+i, 0x1d00ffff,
                                                        0x12345678) for i in range(2))
        finally:
            if proc.poll() is None:
                proc.kill()
                proc.wait()
    print('PASS', 'standard' if standard else 'extended', decline or '', fault or 'V1 split, batch, retarget and rejection')


for mode in (False, True):
    for case in ('expired', 'signature', 'tag', 'fixed', 'channel', 'truncated',
                 'wrong-job-type', 'unknown-job', None):
        run(case, mode)
for case in ('extended-only', 'short-open'):
    run(case, True)
for decline in ('setup-declined', 'closed', 'silent'):
    run(None, True, decline)
