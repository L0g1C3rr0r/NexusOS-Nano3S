#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Verify a signed firmware pair and upload a draft to the public release repository."""
import argparse
import hashlib
import re
import subprocess
import sys
import tempfile
from pathlib import Path

REPO = "L0g1C3rr0r/NexusOS-Nano3S"
ROOT = Path(__file__).resolve().parents[2]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("tag", help="existing public source tag, e.g. rc11")
    parser.add_argument("images", type=Path, help="directory with the named .aup and .kdimg")
    parser.add_argument("notes", type=Path, help="public-facing changelog")
    parser.add_argument("--verify-only", action="store_true")
    args = parser.parse_args()
    if not re.fullmatch(r"rc(?!00)[0-9]{2}", args.tag):
        parser.error("expected a tag between rc01 and rc99")
    if not args.notes.read_text(encoding="utf-8").strip():
        parser.error("supply the public changelog")
    stem = "NexusOS-Nano3S-" + args.tag.upper()
    ota = args.images / (stem + ".aup")
    usb = args.images / (stem + ".kdimg")
    subprocess.run([sys.executable, str(ROOT / "test/scripts/check_nexus_images.py"),
                    str(usb), str(ota), str(ROOT / "docs/keys/nexus-ota-public.pem"),
                    "--revision", args.tag[2:]], check=True)
    if ota.stat().st_size > 64 * 1024 * 1024:
        parser.error("OTA exceeds the built-in downloader size limit")
    if args.verify_only:
        return
    with tempfile.TemporaryDirectory() as tmp:
        sums = Path(tmp) / "SHA256SUMS.txt"
        sums.write_bytes("".join(f"{hashlib.sha256(p.read_bytes()).hexdigest()}  {p.name}\n"
                                 for p in (ota, usb)).encode("ascii"))
        subprocess.run(["gh", "release", "create", args.tag, str(ota), str(usb), str(sums),
                        "--repo", REPO, "--verify-tag", "--draft", "--title", "NexusOS " + args.tag.upper(),
                        "--notes-file", str(args.notes)], check=True)


if __name__ == "__main__":
    main()
