#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Verify a finished Nexus Nano 3S USB/OTA pair, offline, using the public key."""
import argparse
import gzip
import hashlib
import struct
import zlib
from pathlib import Path

from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import padding


MIB = 1024 * 1024
# Byte offsets and erase extents from the pinned Nano 3S NAND layout.
SLOTS = {}
for name, start, erase in (
    ("uboot_spl", 0, MIB // 2), ("uboot", MIB, 2*MIB),
    ("uboot_env", 5*MIB, MIB//2), ("rtt", 6*MIB, 4*MIB),
    ("linux", 14*MIB, 8*MIB), ("rootfs", 30*MIB, 48*MIB),
    ("app", 126*MIB, 14*MIB),
):
    SLOTS[name + "_a"] = (start, erase)
    SLOTS[name + "_b"] = (start + erase, erase)
SLOTS["data"] = (200*MIB, 56*MIB)
OTA_COMPONENTS = {"uboot", "uboot_env", "linux", "rootfs", "app"}
KEY_FINGERPRINT = "7fa169b7c85ed9f7d4a7e41db7cd62a43c8cd54e1b2d9ad403ec6faf55548f75"


def require(condition, message):
    if not condition:
        raise ValueError(message)


def field(raw):
    return raw.split(b"\0", 1)[0].decode("ascii")


def usb_contents(image):
    hdr = bytearray(image[:512])
    magic, crc, flags, version, count, table_crc = struct.unpack_from("<6I", hdr)
    require((magic, flags, version, count) == (0x27CB8F93, 0, 2, len(SLOTS)), "USB header")
    require(field(hdr[56:88]) == "K230" and field(hdr[88:152]) == "K230_nano3s", "USB board")
    struct.pack_into("<I", hdr, 4, 0)
    require(zlib.crc32(hdr) == crc, "USB header CRC")
    table = image[512:512 + count*256]
    require(zlib.crc32(table) == table_crc, "USB partition table CRC")
    slots = {}
    for i in range(count):
        row = table[i*256:(i+1)*256]
        magic, start, size, erase, limit, flags, offset, length = struct.unpack_from("<5I4xQII", row)
        name = field(row[72:104])
        require(magic == 0x91DF6DA4 and flags == 0 and name not in slots, "USB partition descriptor")
        require(SLOTS.get(name) == (start, erase), f"{name} USB flash extent")
        require(0 < length == size <= limit <= erase, f"{name} USB length")
        require(offset >= 65536 and offset % 4096 == 0 and offset + length <= len(image),
                f"{name} USB payload extent")
        data = memoryview(image)[offset:offset+length]
        require(hashlib.sha256(data).digest() == row[40:72], f"{name} USB SHA-256")
        slots[name] = data
    for name in SLOTS:
        if name.endswith("_a"):
            require(slots[name] == slots[name[:-1] + "b"], f"{name} USB A/B mismatch")
    for name in ("uboot_spl_a", "uboot_a", "linux_a"):
        data = slots[name]
        magic, length, crypto_type = struct.unpack_from("<4sII", data)
        require(magic == b"K230" and crypto_type == 0 and 0 < length <= len(data)-528,
                f"{name} K230 boot header")
        require(hashlib.sha256(data[528:528+length]).digest() == data[12:44],
                f"{name} K230 boot digest")
    env = bytes(slots["uboot_env_a"])
    require(zlib.crc32(env[5:]) == struct.unpack_from("<I",env)[0], "U-Boot environment CRC")
    entries = set(env[5:].split(b"\0\0",1)[0].split(b"\0"))
    require({b"HW=N_MM1v1_X1", b"SW=MM319", b"bootcmd=k230_boot auto auto_boot",
             b"uboot_partition=A", b"linux_partition=A", b"app_partition=A",
             b"rootfs_partition=A"} <= entries, "Factory slot selection or target mismatch")
    require(bytes(slots["data"][:4]) == b"UBI#", "USB data volume")
    return slots


def same_component(usb, ota):
    # The pinned kdimage stanza omits medium-type, selecting genimage's zero
    # padding. Each of the five OTA components is larger than one page.
    return (len(usb) == (len(ota) + 4095) // 4096 * 4096
            and usb[:len(ota)] == ota and not any(usb[len(ota):]))


def verify(usb, ota, key, revision=None):
    slots = usb_contents(usb)
    der = key.public_bytes(serialization.Encoding.DER, serialization.PublicFormat.SubjectPublicKeyInfo)
    require(hashlib.sha256(der).hexdigest() == KEY_FINGERPRINT, "Unexpected Nexus signing key")
    key.verify(ota[1192:1320], ota[:1192], padding.PKCS1v15(), hashes.SHA256())
    fmt, maker, product, chip, stamp, count, size, version, hw, sw, kind = struct.unpack_from(
        ">I8s16s16s20sII64s16s16s16s", ota)
    require((fmt, field(maker), field(product), field(chip), field(kind)) ==
            (16, "canaan", "Nano3s", "k230", "OTA"), "OTA target")
    require(count == len(OTA_COMPONENTS) and len(ota) == size, "OTA count or file length")
    if revision is not None:
        date = field(stamp).split(" ")[0].replace("-", "")
        require(len(revision) == 2 and revision.isdecimal() and len(date) == 8 and date.isdecimal() and
                field(version).startswith(f"Avalon_Nano3s_nexus_OTA_{date}{revision}_"),
                "Signed package revision differs from the requested miner release")
    required = OTA_COMPONENTS.copy()
    end = 2048
    for i in range(count):
        raw, offset, length, a, asize, b, bsize, digest = struct.unpack_from(">16s6I32s", ota, 184+i*72)
        name = field(raw)
        require(name in required, f"Unexpected or duplicate OTA component {name}")
        required.remove(name)
        require((a, asize) == SLOTS[name+"_a"] and (b, bsize) == SLOTS[name+"_b"],
                f"{name} OTA flash extents")
        require(offset == end and 0 < length <= min(asize,bsize) and length % 32 == 0,
                f"{name} OTA length")
        end += length
        data = memoryview(ota)[offset:end]
        require(end <= size and hashlib.sha256(data).digest() == digest, f"{name} OTA SHA-256")
        require(same_component(slots[name+"_a"], data), f"{name} differs between USB and OTA")
    require(end == size and not required, "Incomplete OTA")
    print(f"Verified {len(slots)} USB partitions, {count} matching signed OTA components, "
          f"and exclusion of persistent data from OTA. Target {field(hw)} / {field(sw)}.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("usb", "ota", "public_key"):
        parser.add_argument(arg, type=Path)
    parser.add_argument("--revision", help="expected two-digit release revision in the signed header")
    args = parser.parse_args()
    reader = gzip.open if args.usb.suffix == ".gz" else open
    with reader(args.usb, "rb") as f:
        verify(f.read(), args.ota.read_bytes(), serialization.load_pem_public_key(args.public_key.read_bytes()),
               args.revision)
