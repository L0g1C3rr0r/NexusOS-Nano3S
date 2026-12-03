# SPDX-License-Identifier: MIT
"""Run with amqtt 0.11.3, paho-mqtt 2.1.0 and cryptography. Uses loopback only."""
import asyncio
import datetime
import http.server
import json
import logging
import os
from pathlib import Path
import queue
import socket
import ssl
import subprocess
import sys
import tempfile
import threading
import time
from amqtt.broker import Broker
import paho.mqtt.client as mqtt
from cryptography import x509
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import rsa
from cryptography.x509.oid import NameOID

class Miner(http.server.BaseHTTPRequestHandler):
    available = True
    def log_message(self, *args):
        pass
    def do_GET(self):
        if not self.available:
            self.send_error(503)
            return
        assert self.path == "/api/v1/dashboard"
        data = dict(hwtype="Avalon Nano3s", version="RC05 fixture", elapsed=str(int(time.monotonic())),
                    realtime_hash="6.3",chip_temp_c="",fan_status="2100",power="125",
                    worker="private-test-worker",passwd1="private-test-pool")
        raw = json.dumps(data).encode()
        self.send_response(200)
        self.send_header("Content-Length",str(len(raw)))
        self.end_headers()
        self.wfile.write(raw)

async def scenario():
    with socket.socket() as sock:
        sock.bind(("127.0.0.1",0))
        port = sock.getsockname()[1]
    broker = Broker({"listeners":{"default":{"type":"tcp","bind":f"127.0.0.1:{port}"}},
                     "plugins":{"amqtt.plugins.authentication.AnonymousAuthPlugin":{"allow_anonymous":True}}})
    await broker.start()
    try:
        await asyncio.to_thread(verify, port)
    finally:
        await broker.shutdown()

def verify(port):
    with tempfile.TemporaryDirectory() as directory:
        base = Path(directory)
        key = rsa.generate_private_key(public_exponent=65537,key_size=2048)
        name = x509.Name([x509.NameAttribute(NameOID.COMMON_NAME,"simulated miner")])
        now = datetime.datetime.now(datetime.timezone.utc)
        cert = (x509.CertificateBuilder().subject_name(name).issuer_name(name).public_key(key.public_key())
                .serial_number(x509.random_serial_number()).not_valid_before(now-datetime.timedelta(minutes=1))
                .not_valid_after(now+datetime.timedelta(days=1)).sign(key,hashes.SHA256()))
        (base/"cert").write_bytes(cert.public_bytes(serialization.Encoding.PEM))
        (base/"key").write_bytes(key.private_bytes(serialization.Encoding.PEM,serialization.PrivateFormat.PKCS8,serialization.NoEncryption()))
        miner = http.server.ThreadingHTTPServer(("127.0.0.1",0),Miner)
        tls=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        tls.load_cert_chain(base/"cert",base/"key")
        miner.socket=tls.wrap_socket(miner.socket,server_side=True)
        thread=threading.Thread(target=miner.serve_forever,daemon=True)
        thread.start()
        config = dict(os.environ,MINER_URL="https://127.0.0.1:"+str(miner.server_port), MINER_ID="local_test",
                      MINER_CERT_SHA256=cert.fingerprint(hashes.SHA256()).hex(), MQTT_HOST="127.0.0.1",MQTT_TLS="0",MQTT_PORT=str(port))
        watcher=mqtt.Client(mqtt.CallbackAPIVersion.VERSION2)
        messages=queue.Queue()
        watcher.on_message=lambda c,u,m:messages.put((m.topic,m.payload))
        watcher.connect("127.0.0.1",port)
        watcher.subscribe("#",qos=1)
        watcher.loop_start()
        config.pop("MQTT_USERNAME", None)
        config.pop("MQTT_PASSWORD", None)
        bridge = Path(__file__).resolve().parents[1] / "nexus_mqtt.py"
        proc = subprocess.Popen([sys.executable, "-B", str(bridge)], env=config)
        try:
            def until(test):
                end=time.monotonic()+28
                got={}
                while time.monotonic()<end:
                    try:
                        dest,payload=messages.get(timeout=1)
                    except queue.Empty:
                        if proc.poll() is not None: raise RuntimeError("Bridge exited")
                        continue
                    assert b"private-test" not in payload
                    got[dest]=payload
                    if test(got): return got
                raise RuntimeError("Timed out waiting for MQTT messages")
            avail="nexusos/local_test/availability"
            state="nexusos/local_test/state"
            got=until(lambda g:g.get(avail)==b"online" and state in g and len([k for k in g if k.endswith("/config")])==5)
            assert json.loads(got[state])=={"realtime_hash":6.3,"chip_temp_c":None,"fan_status":2100,"power":125}
            assert len({json.loads(v)["device"]["identifiers"][0] for k,v in got.items() if k.endswith("/config")})==1
            Miner.available=False
            until(lambda g:g.get(avail)==b"offline")
            Miner.available=True
            until(lambda g:g.get(avail)==b"online")
            proc.kill()
            proc.wait(timeout=5)
            # The broker sends the retained last will after the process dies.
            end=time.monotonic()+12
            while time.monotonic()<end:
                dest,payload=messages.get(timeout=10)
                if dest==avail and payload==b"offline": break
            else: raise RuntimeError("Missing offline will")
            print("MQTT broker verified five discovery entities, numeric readings, null sensor, offline/recovery, last will and private-field exclusion.")
        finally:
            if proc.poll() is None: proc.kill(); proc.wait(timeout=5)
            watcher.disconnect()
            watcher.loop_stop()
            miner.shutdown()
            miner.server_close()
            thread.join()

logging.disable(logging.WARNING)
asyncio.run(scenario())
