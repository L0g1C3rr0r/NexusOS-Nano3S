#!/usr/bin/env python3
"""Check the packed BusyBox hotspot DHCP service on a disposable virtual cable."""
import os
from pathlib import Path
import subprocess
import time

from test_nexus_target_dashboard import AP, BUILD, QEMU, ROOT, SETUP


def main():
    assert Path("/.dockerenv").exists() and os.geteuid() == 0 and os.listdir("/sys/class/net") == ["lo"]
    host_ip = ["busybox","ip"]
    subprocess.run(host_ip+["link","add","wlan0","type","veth"],check=True)
    peer, = set(os.listdir("/sys/class/net")) - {"lo", "wlan0"}
    subprocess.run(host_ip+["link","set",peer,"name","client0"],check=True)
    for dev in ("wlan0","client0"):
        subprocess.run(host_ip+["link","set",dev,"up"],check=True)
    subprocess.run(host_ip+["addr","add",AP+"/24","dev","wlan0"],check=True)
    SETUP.mkdir(mode=0o700)
    native = BUILD/"sysroots-components/x86_64"
    libs = ":".join(str(native/pkg/"usr/lib") for pkg in ("glib-2.0-native","libpcre-native","libffi-native"))
    env = {**os.environ,"LD_LIBRARY_PATH":libs}
    def applet(name):
        return [QEMU,"-cpu","c908v","-U","LD_LIBRARY_PATH","-L",ROOT,"-0",name,ROOT/"bin/busybox.nosuid"]
    server = subprocess.Popen(applet("udhcpd")+["-f","/etc/nexus-setup-udhcpd.conf"],env=env)
    try:
        pidfile = SETUP/"udhcpd.pid"
        for _ in range(30):
            if pidfile.exists() and int(pidfile.read_text()) == server.pid:
                break
            assert server.poll() is None, "target DHCP server exited"
            time.sleep(.1)
        else:
            raise RuntimeError("target DHCP server did not publish its own PID")
        client = subprocess.run(applet("udhcpc")+["-f","-n","-q","-i","client0","-t","4","-T","2",
                                "-s","/bin/true"],env=env,stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT,timeout=15,check=True,text=True)
        assert "192.168.4." in client.stdout and "lease" in client.stdout.lower(), client.stdout
        print("Target hotspot DHCP server passed the controller readiness check and issued a lease on a virtual link.")
    finally:
        server.terminate()
        try:
            server.wait(timeout=5)
        except subprocess.TimeoutExpired:
            server.kill()
            server.wait()


if __name__ == "__main__":
    main()
