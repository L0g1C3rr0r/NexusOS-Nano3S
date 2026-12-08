#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Inspect the USB image's three actual UBIFS volumes (requires ubi-reader)."""
import argparse
import base64
import configparser
import gzip
import hashlib
import json
import re
import tempfile
from pathlib import Path

from ubireader.ubi import ubi
from ubireader.ubi_io import ubi_file, leb_virtual_file
from ubireader.ubifs import ubifs, walk
from ubireader.ubifs.defines import UBIFS_ITYPE_DIR, UBIFS_ITYPE_REG
from ubireader.ubifs.misc import process_reg_file

from check_nexus_images import KEY_FINGERPRINT, require, usb_contents

SDK = Path(__file__).resolve().parents[2]
SEED = SDK / "product/k230/miner/avalon-home/nano3s/files/usrcon"
PRIVATE_KEY = re.compile(rb"-----BEGIN ([A-Z0-9 ]*PRIVATE KEY)-----\s+[A-Za-z0-9+/=\s]{64,}-----END \1-----")


def inspect_volume(partition, filename, expected, check):
    filename.write_bytes(partition)
    image_file = ubi_file(str(filename), 131072)
    try:
        device = ubi(image_file)
        require(len(device.images) == 1, "Unexpected UBI image count")
        volumes = device.images[0].volumes
        require(list(volumes) == [expected], f"Unexpected volume names: {list(volumes)}")
        fs = ubifs(leb_virtual_file(device, volumes[expected].get_blocks(device.blocks)))
        inodes, bad = {}, []
        walk.index(fs, fs.master_node.root_lnum, fs.master_node.root_offs, inodes, bad)
        require(not bad and 1 in inodes, f"{expected} incomplete index")
        found = set()

        def visit(directory, parent):
            for entry in inodes[directory].get("dent", ()):
                name = parent + "/" + entry.name
                if entry.type == UBIFS_ITYPE_DIR:
                    visit(entry.inum, name)
                elif entry.type == UBIFS_ITYPE_REG:
                    data = process_reg_file(fs, inodes[entry.inum], name, inodes)
                    require(not PRIVATE_KEY.search(data), f"Private key material at {name}")
                    check(name, data)
                found.add(name)
        visit(1, "")
        return found
    finally:
        image_file.close()


def main(path, revision=None, runtime_reference=None):
    with (gzip.open(path, "rb") if path.suffix == ".gz" else path.open("rb")) as usb:
        slots = usb_contents(usb.read())
    assets = {f"/usr/share/miner-web/www/{name}": (SDK/"apps/miner-web/assets"/name).read_bytes()
              for name in ("setup.html", "controls.html", "nexus-logo.png", "nexus.css", "dashboard.html", "upgrade.html",
                           "pools.html", "qr_login.html", "login.html", "performance.js", "share-pulse.js")}
    defaults = {name: (SEED/name).read_bytes() for name in ("pools.conf","systemcfg.ini","wpa_supplicant.conf")}
    runtime_files = {}
    checked_runtime = set()
    runtime_manifest = "/usr/share/common-licenses/license.manifest"
    if runtime_reference is not None:
        # The reference directory is populated from this build's glibc and
        # libgcc packages before checking the independently packed flash image.
        for binary in ("libc.so.6", "libgcc_s.so.1", "ld-linux-riscv64-lp64d.so.1"):
            files = list(runtime_reference.rglob(binary))
            require(len(files) == 1, f"Expected one reference file for {binary}")
            file = files[0].resolve()
            require(file.is_relative_to(runtime_reference.resolve()) and file.is_file(),
                    f"Invalid reference package path for {binary}")
            runtime_files["/" + file.relative_to(runtime_reference.resolve()).as_posix()] = file.read_bytes()
        require(len(runtime_files) == 3, "Runtime package paths overlap")
    if revision is not None:
        require(re.fullmatch(r"[0-9]{2}", revision), "Expected a two-digit revision")
        js = (SDK/"apps/miner-web/assets/github-updates.js").read_bytes()
        assets["/usr/share/miner-web/www/github-updates.js"] = js.replace(
            b"@NEXUS_REVISION@", revision.encode("ascii"))
    pools = json.loads(defaults["pools.conf"])["pools"]
    require(pools == {"pool0": {"url":"stratum+tcp://us.nexus-pool.com:3333",
            "user":"bc1qs0q0v2jphcaklxgnt9sg67p8vqerarvgm9eqah.defaultworker","pass":"x"}}, "Pool default")
    ini = configparser.ConfigParser()
    ini.read_string(defaults["systemcfg.ini"].decode())
    require(ini["syscfg"]["webpass"] == "0"*64, "First-run dashboard password sentinel")

    def root_check(name, data):
        if name in runtime_files:
            require(data == runtime_files[name], f"Packed runtime differs from release package: {name}")
            checked_runtime.add(name)
        if runtime_files and name == runtime_manifest:
            recipes = set(re.findall(rb"^RECIPE NAME: (.+)$", data, re.MULTILINE))
            require({b"glibc", b"libgcc"} <= recipes, "Missing source-built runtime providers")
            require(not any(recipe.endswith(b"-external") for recipe in recipes),
                    "External runtime provider in packed image")
            checked_runtime.add(name)
        if name == "/usr/sbin/miner_web":
            if revision is not None:
                require(b"github_install&" in data and b"/usr/bin/curl" in data and
                        b"https://github.com/L0g1C3rr0r/NexusOS-Nano3S/releases/download" in data,
                        "Missing direct GitHub installer in the packaged web server")
            require(all(token in data for token in (b"Work: In Fault,", b"Work: In Idle,",
                    b"chip_temp_c", b"board_temp_c", b"fan-min", b"tuning/results", b"share_age_s")), "Stale web telemetry or fan service")
        if name in assets:
            expected = assets[name]
            require(data == expected or (name.endswith(".html") and data == expected.replace(b"\r\n", b"\n")),
                    f"Stale dashboard asset {name}")
        if name == "/etc/shadow":
            require(any(line.startswith(b"root:!:") for line in data.splitlines()), "Root account unlocked")
        if name == "/etc/wpa_action.sh":
            require(data.startswith(b"#!/bin/sh\n") and b"\r" not in data, "DHCP hook line endings")

    def check_seed(name, data, prefix):
        if name.startswith(prefix) and name[len(prefix):] in defaults:
            expected = defaults[name[len(prefix):]]
            require(data.replace(b"\r\n", b"\n") == expected.replace(b"\r\n", b"\n"),
                    f"Stale factory setting {name}")

    def app_check(name, data):
        check_seed(name, data, "/linux/confiles/usrcon/")
        if name.endswith("/screen_pic/nexus-logo.png"):
            require(data == (SEED.parent/"lcd_img/screen_pic/nexus-logo.png").read_bytes(),
                    "Stale LCD boot logo")
        if name == "/linux/app/mm_miner":
            require(b"/run/nexus-autotune.status.json" in data, "Missing measured tuning comparisons")
            require(b"Saved %s." in data and b"fan_min" in data,
                    "Missing named stock profiles or persistent fan setting")
            require(b"Nexus setup" in data and b"Connecting to\nhome Wi-Fi" in data,
                    "Missing round LCD setup or home Wi-Fi handoff screen")
            keys = re.findall(rb"-----BEGIN PUBLIC KEY-----([A-Za-z0-9+/=\s]+)-----END PUBLIC KEY-----", data)
            require(any(hashlib.sha256(base64.b64decode(p)).hexdigest() == KEY_FINGERPRINT for p in keys),
                    "Wrong OTA public key in packed miner")
            require(b"Power or calibration changed before the next trial" in data and
                    b"nexus-wifi-next-boot" in data, "Missing tuning or first-boot controller")
        if name == "/linux/app/core_miner":
            require(b"Session Phase" in data and b"Share Age" in data, "Missing pool session telemetry")
            require(b"Applied saved pool configuration" in data, "Missing live pool reconfiguration")
            require(b"fan-min" in data, "Missing core fan command")
            require(b"/run/nexus-autotune.status" in data, "Missing core tuning command")

    with tempfile.TemporaryDirectory() as tmp:
        volume = Path(tmp)/"volume.ubi"
        root = inspect_volume(slots["rootfs_a"], volume, "ubi_rootfs_part", root_check)
        if runtime_files:
            require(checked_runtime == set(runtime_files) | {runtime_manifest},
                    "Incomplete packed runtime comparison or missing regular license manifest")
        if revision is not None:
            require({"/usr/bin/curl", "/etc/ssl/certs/ca-certificates.crt"} <= root,
                    "Missing GitHub HTTPS downloader or CA bundle")
        for name in (*assets, "/usr/sbin/miner_web", "/etc/shadow", "/etc/wpa_action.sh", "/usr/sbin/wpa_supplicant",
                     "/usr/sbin/udhcpd", "/sbin/udhcpc", "/sbin/ip", "/etc/nexus-setup-udhcpd.conf"):
            require(name in root, f"Missing root volume file {name}")
        require(root.isdisjoint({"/usr/sbin/sshd", "/usr/sbin/dropbear"}), "Unexpected SSH server")
        app = inspect_volume(slots["app_a"], volume, "ubi_app_part", app_check)
        require({"/linux/app/mm_miner", "/linux/app/core_miner"} <= app, "Missing miner binaries")
        require(any(p.endswith("/screen_pic/nexus-logo.png") for p in app), "Missing LCD logo")
        data = inspect_volume(slots["data"], volume, "ubi_data_part",
                              lambda n, b: check_seed(n, b, "/userconfig/"))
        for name in defaults:
            require("/linux/confiles/usrcon/"+name in app and "/userconfig/"+name in data,
                    f"Missing first-boot or reset seed {name}")
    print("Verified packed root, app and data files, Nexus assets, pool and dashboard defaults, "
          "locked root account, and OTA public key. No PEM private keys found.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("usb", type=Path)
    parser.add_argument("--github-revision", help="check the packaged GitHub downloader and its two-digit UI revision")
    parser.add_argument("--runtime-reference", type=Path, help="directory containing the extracted source-built glibc and libgcc release packages")
    args = parser.parse_args()
    main(args.usb, args.github_revision, args.runtime_reference)
