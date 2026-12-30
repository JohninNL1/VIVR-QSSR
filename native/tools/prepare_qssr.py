#!/usr/bin/env python3
"""Prepare a user-supplied base PS5 QSSR module locally for VIVR."""
# SPDX-License-Identifier: GPL-3.0-or-later
# Adapted from Longshot-PS5's qssr_assets.py and Mihawk-99's PS5_Vulkan
# tools/qssr-link.sh. Only the title-local copy is packaged.

import argparse
import hashlib
import os
from pathlib import Path
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
NAME = "libScePsmlMfsr2b.prx"
RAW = (969078, "757ae2046fde3104548289a7908ec3b94a20eecff12a20fe2ea016bae84be75b")
READY = (930266, "1dbcd69a92d604a632d6f0cfa05f00b6e80ff928881efa025560ee02f704d06c")


def identity(data):
    return len(data), hashlib.sha256(data).hexdigest()


def read_module(path):
    if not path.is_file():
        raise ValueError(f"Expected a regular file at {path}")
    if path.stat().st_size not in (RAW[0], READY[0]):
        raise ValueError(f"Unsupported file size for {path}. Expected {RAW[0]} or {READY[0]} bytes.")
    with path.open("rb") as f:
        data = f.read(RAW[0] + 1)
    if identity(data) not in (RAW, READY):
        raise ValueError(f"Unsupported {NAME} (SHA-256 {identity(data)[1]}). See the QSSR guide.")
    return data


def prepare(data, work):
    # The verified original is a plaintext ELF. Use the same two loader
    # version fields as Longshot, without changing code or the source file.
    elf = bytearray(data)
    phoff, = struct.unpack_from("<Q", elf, 0x20)
    stride, count = struct.unpack_from("<HH", elf, 0x36)
    headers = (phoff + i * stride for i in range(count))
    tables = [struct.unpack_from("<Q", elf, pos + 8)[0] for pos in headers
              if struct.unpack_from("<I", elf, pos)[0] == 0x61000002]
    if len(tables) != 1 or struct.unpack_from("<II", elf, tables[0] + 16) != (0x13590001, 0x13000062):
        raise ValueError("Unexpected module version metadata")
    struct.pack_into("<II", elf, tables[0] + 16, 0x08050001, 0x02000009)
    src, dst, back = (work / name for name in ("title.prx", "wrapped.prx", "check.prx"))
    src.write_bytes(elf)
    sources = sorted((ROOT / "native" / "tool").glob("*.cpp"))
    if not sources:
        raise ValueError("Use the full VIVR source checkout or source archive")
    tool = work / "ps5-native-tool"
    subprocess.run([os.environ.get("CXX", "c++"), "-std=c++20", "-O2", *sources, "-lz", "-o", tool], check=True)
    subprocess.run([tool, "self", "--sign", "--in", src, "--out", dst], check=True, stdout=subprocess.DEVNULL)
    subprocess.run([tool, "self", "--extract", "--file", dst, "--out", back], check=True, stdout=subprocess.DEVNULL)
    if back.read_bytes() != elf:
        raise ValueError("Module round-trip check failed")
    return dst.read_bytes()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help=f"Path to your own {NAME}")
    parser.add_argument("--check", action="store_true", help="Identify the file without building or writing anything")
    args = parser.parse_args()
    source = args.source.resolve()
    data = read_module(source)
    raw = identity(data) == RAW
    print(f"{source} — {'original, preparation required' if raw else 'ready for VIVR'}")
    print(f"SHA-256 {identity(data)[1]}")
    if args.check:
        return
    target = ROOT / "dist" / "qssr" / "data" / "vivr" / NAME
    if target.exists():
        if identity(read_module(target)) != READY:
            raise ValueError(f"Refusing to overwrite {target}. Move the original outside the output directory.")
    else:
        with tempfile.TemporaryDirectory(prefix="vivr-qssr-") as directory:
            result = prepare(data, Path(directory)) if raw else data
            if identity(result) != READY:
                raise ValueError(f"Unexpected output SHA-256 {identity(result)[1]}. No module installed.")
            target.parent.mkdir(parents=True, exist_ok=True)
            with target.open("xb") as f:
                f.write(result)
    if identity(read_module(target)) != READY:
        raise ValueError("Output verification failed")
    print(f"Verified {target}\nSHA-256 {READY[1]}\nCopy to /data/vivr/{NAME} on the PS5.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        raise SystemExit(f"QSSR preparation failed: {error}") from None
