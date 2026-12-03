#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Exercise the built RISC-V web server inside a disposable offline container."""
import hashlib
import http.client
import json
import os
import shutil
import socket
import ssl
import subprocess
import time
from pathlib import Path
from urllib.parse import urlencode


SDK = Path(__file__).resolve().parents[2]
BUILD = SDK/"build/yocto/xuantie-build/xuantie/tmp-glibc"
ROOT = BUILD/"work/k230_nano3s-oe-linux/nano3s-image-full/1.0-r0/rootfs"
QEMU = BUILD/"sysroots-components/x86_64/qemu-native/usr/bin/qemu-riscv64"
DATA = Path("/data/userconfig")
SETUP = Path("/run/nexus-setup")
AP = "192.168.4.1"


def request(host, path, *, tls=False, fields=None, headers=None):
    if tls:
        conn = http.client.HTTPSConnection(host, timeout=5, context=ssl._create_unverified_context())
    else:
        conn = http.client.HTTPConnection(host, timeout=5)
    try:
        conn.request("POST" if fields else "GET", path, urlencode(fields) if fields else None, headers or {})
        response = conn.getresponse()
        return response.status, response.read()
    finally:
        conn.close()


def main():
    assert Path("/.dockerenv").exists() and os.geteuid() == 0 and os.listdir("/sys/class/net") == ["lo"]
    # Each test runs in a fresh network namespace; add the simulated AP to loopback.
    subprocess.run(["busybox","ip","addr","add",AP+"/32","dev","lo"], check=True)
    DATA.mkdir(parents=True)
    Path("/data/factory").mkdir()
    Path("/data/userdata/log").mkdir(parents=True)
    SETUP.mkdir(mode=0o700)
    cfg = DATA/"systemcfg.ini"
    shutil.copyfile(SDK/"product/k230/miner/avalon-home/nano3s/files/usrcon/systemcfg.ini",cfg)
    with socket.socket(socket.AF_UNIX, socket.SOCK_SEQPACKET) as controller:
        path = str(SETUP/"control.sock")
        controller.bind(path)
        os.chmod(path, 0o600)
        controller.listen()
        controller.settimeout(10)
        native = BUILD/"sysroots-components/x86_64"
        host_libs = ":".join(str(native/pkg/"usr/lib") for pkg in ("glib-2.0-native","libpcre-native","libffi-native"))
        process = subprocess.Popen([QEMU, "-cpu", "c908v", "-U", "LD_LIBRARY_PATH", "-L", ROOT,
                                    ROOT/"usr/sbin/miner_web", "80", cfg],
                                   env={**os.environ, "LD_LIBRARY_PATH":host_libs})
        try:
            for _ in range(100):
                if process.poll() is not None:
                    raise RuntimeError(f"Target web server exited during startup ({process.returncode})")
                try:
                    status, page = request(AP,"/")
                    if status == 200:
                        break
                except OSError:
                    pass
                time.sleep(.1)
            else:
                raise RuntimeError("Target hotspot page unavailable")
            assert b"Connect your miner" in page
            status, body = request(AP,"/setup/session")
            session = json.loads(body)
            assert status == 200 and session["passwordRequired"] is True
            status, _ = request("127.0.0.1","/setup/session")
            assert status != 200
            status, page = request("127.0.0.1","/nexus-logo.png",tls=True)
            assert status == 200 and page == (ROOT/"usr/share/miner-web/www/nexus-logo.png").read_bytes()
            # A provisioned owner opening the same hotspot sees a Wi-Fi-only form.
            pw = hashlib.sha256(b"local test passphrase").hexdigest()
            tmp = cfg.with_suffix(".new")
            tmp.write_bytes(cfg.read_bytes().replace(b"0"*64,pw.encode()))
            os.utime(tmp,(time.time()+2,time.time()+2))
            tmp.replace(cfg)
            status, body = request(AP,"/setup/session")
            data = json.loads(body)
            assert status == 200 and data["passwordRequired"] is False
            # Emulate only the radio controller. The HTTP server and IPC sender are the target binaries.
            import threading
            reply = []
            def receive():
                with controller.accept()[0] as peer:
                    packet = peer.recv(256)
                    reply.append(packet)
                    peer.sendall(b"QUEUED")
            thread = threading.Thread(target=receive)
            thread.start()
            status, body = request(AP,"/setup/network",fields={"ssid":"Home","password":"password"},
                                   headers={"Content-Type":"application/x-www-form-urlencoded;charset=UTF-8",
                                            "Origin":"http://"+AP,"X-Setup-Token":data["token"]})
            thread.join(10)
            assert status == 200 and json.loads(body)["accepted"] and len(reply) == 1, f"Setup response {status}"
            record = reply[0]
            assert len(record) == 130 and record[:7] == b"\x02\x04\x08Home"
            assert record[35:43] == b"password" and record[-32:] == bytes(32)
            print("RISC-V dashboard passed HTTP hotspot, HTTPS asset, setup isolation, "
                  "first-run/owner selection, and credential handoff checks.")
        finally:
            process.terminate()
            try:
                process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()


if __name__ == "__main__":
    main()
