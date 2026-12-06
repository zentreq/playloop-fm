#!/usr/bin/env python3
"""Fetch the pinned build inputs for the experimental FM-1 USB recovery build."""
import hashlib
import sys
import tarfile
import urllib.request
from pathlib import Path

TOOLCHAIN = "jieli-linux-toolchains-20260730.1"
TOOLCHAIN_SHA = "a1545cddbc451a06bac43eb5cd96d831470c42a97c5c0b1f98879a20fc7647bd"
SDK_BASE = "https://raw.githubusercontent.com/amitv87/fw-AC79_AIoT_SDK/d179b4484759423312073f5fbb232501aa491047/"
SDK_FILES = {
    "cpu/wl82/tools/uboot.boot": "4e3b4c220dc96641cb5a723f41e68ce41d5261ae9434bb33fbd7f2c59976ded4",
    "cpu/wl82/tools/cfg_tool.bin": "276579954f076886a6a7694f65dc71c034a63a2c204b76749065c0ac7b010d1b",
    "cpu/wl82/tools/cfg/eq_cfg_hw.bin": "41167491bffed4651750719c973d2758adeb9021a5670d02d6a53c85ed80ea7d",
}


def fetch(url, dest, expected):
    dest.parent.mkdir(parents=True, exist_ok=True)
    if dest.exists() and hashlib.sha256(dest.read_bytes()).hexdigest() == expected:
        return
    for attempt in range(3):
        try:
            data = urllib.request.urlopen(url, timeout=60).read()
            if hashlib.sha256(data).hexdigest() != expected:
                raise ValueError(f"SHA-256 mismatch: {url}")
            dest.write_bytes(data)
            print(f"Verified {dest.name}", flush=True)
            return
        except Exception:
            if attempt == 2:
                raise


def main():
    root = Path(sys.argv[1]).resolve()
    root.mkdir(parents=True, exist_ok=True)
    archive = root / (TOOLCHAIN + ".tar.xz")
    fetch("https://jl-update.oss-cn-shenzhen.aliyuncs.com/" + archive.name, archive, TOOLCHAIN_SHA)
    with tarfile.open(archive) as source:
        if any(Path(item.name).parts[0] != TOOLCHAIN for item in source.getmembers()):
            raise ValueError("Unexpected toolchain archive layout")
        source.extractall(root, filter="data")
    for name, sha in SDK_FILES.items():
        fetch(SDK_BASE + name, root / "ac79-sdk" / name, sha)
    print("Toolchain and SDK inputs verified.", flush=True)


if __name__ == "__main__":
    main()
