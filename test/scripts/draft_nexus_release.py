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


def asset_digest(path):
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("tag", help="existing public source tag, e.g. rc11")
    parser.add_argument("images", type=Path, help="directory with the named .aup and .kdimg")
    parser.add_argument("notes", type=Path, help="public-facing changelog")
    parser.add_argument("--source-asset", action="append", default=[], metavar="FILENAME",
                        help="attach this reviewed source archive from the images directory (repeatable)")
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
    assets = [ota, usb]
    for name in args.source_asset:
        asset = args.images / name
        if (Path(name).name != name or asset.is_symlink() or not asset.is_file() or
                not name.endswith((".tar", ".tar.gz", ".tar.xz", ".tar.zst", ".zip")) or asset in assets):
            parser.error(f"expected a distinct source archive in the images directory: {name}")
        assets.append(asset)
    manifest = "".join(f"{asset_digest(p)}  {p.name}\n" for p in sorted(assets, key=lambda p: p.name))
    if args.source_asset:
        staged = args.images / "SHA256SUMS.txt"
        if staged.is_file() and sorted(staged.read_text(encoding="utf-8").splitlines()) != sorted(manifest.splitlines()):
            parser.error("release assets differ from the staged SHA256SUMS.txt")
    if args.verify_only:
        return
    with tempfile.TemporaryDirectory() as tmp:
        sums = Path(tmp) / "SHA256SUMS.txt"
        sums.write_bytes(manifest.encode("utf-8"))
        subprocess.run(["gh", "release", "create", args.tag, *map(str, assets), str(sums),
                        "--repo", REPO, "--verify-tag", "--draft", "--title", "NexusOS " + args.tag.upper(),
                        "--notes-file", str(args.notes)], check=True)


if __name__ == "__main__":
    main()
