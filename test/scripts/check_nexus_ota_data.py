#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Guard the Nano 3S OTA manifest against overwriting persistent data."""
import json
import re
from pathlib import Path

root = Path(__file__).resolve().parents[2]
scripts = root / 'product/k230/miner/avalon-home/nano3s/scripts'
manifest = json.loads((scripts / 'aup-ota.json').read_text())
flash = (scripts / 'genimage-spinand.cfg').read_text()
match = re.search(r'partition\s+data\s*\{([^}]*)\}', flash, re.S)
assert match, 'full-flash data partition not found'
part = match.group(1)
assert re.search(r'offset\s*=\s*200M\b', part), 'data offset changed; re-evaluate OTA layout'
assert re.search(r'erase-size\s*=\s*56M\b', part), 'data size changed; re-evaluate OTA layout'
assert re.search(r'image\s*=\s*"data\.ubi"', part), 'full flash no longer carries data image'
data_start, data_end = 200 * 1024 * 1024, 256 * 1024 * 1024
files = manifest['files']
assert manifest['totalbins'] == len(files)
assert {entry['name'] for entry in files} == {'uboot', 'uboot_env', 'linux', 'rootfs', 'app'}
for entry in files:
    for suffix in ('', '2'):
        start = int(entry['partofst' + suffix], 0)
        size = int(entry['partsize' + suffix], 0)
        assert size > 0 and start >= 0 and start + size <= data_start, entry['name']
        assert not (start < data_end and start + size > data_start), entry['name']
print('Nano 3S OTA manifest excludes the full-flash data partition')
