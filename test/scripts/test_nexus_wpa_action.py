#!/usr/bin/env python3
"""Exercise the actual DHCP hook with isolated temporary paths and commands."""
import fcntl
import os
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
source = root / "product/k230/miner/avalon-home/nano3s/files/etc/wpa_action.sh"
with tempfile.TemporaryDirectory(prefix="nexus-wpa-action-") as tmp:
    tmp = Path(tmp)
    lock, marker = tmp / "radio.lock", tmp / "called"
    hook = tmp / "hook.sh"
    hook.write_text(source.read_text().replace("/run/nexus-wifi-action.lock", str(lock))
                    .replace("/var/run/udhcpc.$IFNAME.pid", str(tmp / "udhcpc.pid"))
                    .replace("/dev/console", str(tmp / "console")))
    udhcpc = tmp / "udhcpc"
    udhcpc.write_text('#!/bin/sh\nif [ -e /proc/$$/fd/9 ]; then exit 5; fi\nprintf called > "$NEXUS_TEST_MARKER"\n')
    udhcpc.chmod(0o700)
    env = dict(os.environ, PATH=f"{tmp}:{os.environ['PATH']}", NEXUS_TEST_MARKER=str(marker))
    with lock.open("w") as held:
        fcntl.flock(held, fcntl.LOCK_EX | fcntl.LOCK_NB)
        subprocess.run(["sh", str(hook), "wlan0", "CONNECTED"], env=env, check=True, timeout=3)
        assert not marker.exists(), "hook ran DHCP during setup radio ownership"
    subprocess.run(["sh", str(hook), "wlan0", "CONNECTED"], env=env, check=True, timeout=3)
    assert marker.read_text() == "called", "hook failed to start DHCP after radio release"
    print("Wi-Fi DHCP hook respects setup ownership and closes the inherited lock")
