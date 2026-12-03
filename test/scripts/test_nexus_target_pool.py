#!/usr/bin/env python3
"""Run the built RISC-V mining core against an offline Stratum server."""
import json
import os
from pathlib import Path
import shutil
import socket
import subprocess
import tempfile

from test_nexus_target_dashboard import BUILD, QEMU, ROOT


def main():
    assert Path("/.dockerenv").exists() and os.listdir("/sys/class/net") == ["lo"]
    assert socket.gethostbyname("us.nexus-pool.com") == "127.0.0.1"
    app = BUILD/"work/k230_nano3s-oe-linux/nano3s-app-image/1.0-r0/rootfs/mntapp/release/linux"
    config = Path("/data/userconfig")
    config.mkdir(parents=True)
    Path("/data/userdata/log").mkdir(parents=True)
    for name in ("pools.conf", "systemcfg.ini"):
        shutil.copyfile(app/"confiles/usrcon"/name, config/name)
    native = BUILD/"sysroots-components/x86_64"
    libraries = ":".join(str(native/pkg/"usr/lib") for pkg in ("glib-2.0-native","libpcre-native","libffi-native"))
    with tempfile.TemporaryDirectory() as tmp, socket.create_server(("127.0.0.1",3333)) as server:
        # QEMU resolves /etc/hosts relative to its target prefix. Overlay only
        # that file, preserving the firmware's own C library and NSS settings.
        prefix = Path(tmp)
        for entry in ROOT.iterdir():
            if entry.name != "etc":
                (prefix/entry.name).symlink_to(entry)
        (prefix/"etc").mkdir()
        for entry in (ROOT/"etc").iterdir():
            if entry.name != "hosts":
                (prefix/"etc"/entry.name).symlink_to(entry)
        (prefix/"etc/hosts").write_text("127.0.0.1 localhost us.nexus-pool.com\n")
        server.settimeout(15)
        process = subprocess.Popen([QEMU,"-cpu","c908v","-U","LD_LIBRARY_PATH","-L",prefix,app/"app/core_miner"],
                                   env={**os.environ,"LD_LIBRARY_PATH":libraries})
        try:
            with server.accept()[0] as peer, peer.makefile("rb") as stream:
                peer.settimeout(5)
                for _ in range(8):
                    msg = json.loads(stream.readline(8192))
                    method = msg["method"]
                    if method == "mining.configure":
                        result = {"version-rolling":False}
                    elif method == "mining.subscribe":
                        result = [[["mining.notify","1"]],"00000001",4]
                    elif method == "mining.authorize":
                        assert msg["params"] == ["bc1qs0q0v2jphcaklxgnt9sg67p8vqerarvgm9eqah.defaultworker","x"]
                        result = True
                    else:
                        raise ValueError(f"Unexpected handshake method {method}")
                    peer.sendall((json.dumps({"id":msg["id"],"result":result,"error":None})+"\n").encode())
                    if method == "mining.authorize":
                        break
                else:
                    raise RuntimeError("No worker authorization received")
            print("Built core reached the configured pool and authorized the requested worker against the offline server.")
        finally:
            process.terminate()
            try:
                process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()


if __name__ == "__main__":
    main()
