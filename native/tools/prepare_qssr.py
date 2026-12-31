#!/usr/bin/env python3
"""Check a trusted plaintext QSSR module and prepare a title-local copy for VI."""
# SPDX-License-Identifier: GPL-3.0-or-later
# Based on Longshot-PS5 / Project Hyrule's ps5/qssr_assets.py and the
# PS5_Vulkan QSSR bridge. VI has its own SDK pair and installation path.

import argparse
import os
from pathlib import Path
import struct
import subprocess
import tempfile
from typing import NamedTuple

ROOT = Path(__file__).resolve().parents[2]
NAME = "libScePsmlMfsr2b.prx"
OUTPUT = ROOT / "dist" / "qssr-vi" / "data" / "vivr"
ELF = b"\x7fELF"
FSELF = (b"\x54\x14\xf5\xee", b"\x4f\x15\x3d\x1d")
LOAD, DYNAMIC, DYNLIB, RECORD = 1, 2, 0x61000002, 0x6FFFFF01
# PPSA38500 01.002.001 on 13.60. The standalone title pair failed in VI.
VI_VERSIONS = (0x10590001, 0x07000038)
EXPORTS = {
    "qK6Ll0jePDs": 0xD0, "P8Nv6GNg6Ik": 0xE0,
    "xzuzGRZyEtc": 0xF0, "gSu+8EdfrVI": 0x100,
    "+f2lu7RLR8w": 0x110, "TYJO30eBgDU": 0x120,
    "SRRwSchoJ8Q": 0x130, "PZazHznDmRk": 0x140,
}
PHDR = struct.Struct("<II6Q")
SYMBOL = struct.Struct("<IBBHQQ")
ENTRY = struct.Struct("<4Q")


class Part(NamedTuple):
    kind: int
    flags: int
    offset: int
    address: int
    physical: int
    filesz: int
    memsz: int
    align: int

    @property
    def end(self):
        return self.offset + self.filesz


def span(data, at, size, what):
    """Bound all table reads by their container, independent of module revision."""
    if at < 0 or size < 0 or at + size > len(data):
        raise ValueError(f"Truncated or invalid {what}")
    return data[at:at + size]


def headers(data, base=0):
    header = span(data, base, 64, "ELF header")
    if header[:7] != ELF + b"\x02\x01\x01" or struct.unpack_from("<H", header, 18)[0] != 62:
        raise ValueError("Expected a little-endian x86-64 ELF module")
    first, = struct.unpack_from("<Q", header, 0x20)
    stride, count = struct.unpack_from("<HH", header, 0x36)
    if first != 64 or stride != PHDR.size or not count:
        raise ValueError("Unsupported ELF program header table")
    table = span(data, base + first, count * stride, "ELF program header table")
    return [Part(*row) for row in PHDR.iter_unpack(table)], first + len(table)


def single(parts, kind, name):
    matches = [p for p in parts if p.kind == kind]
    if len(matches) != 1:
        raise ValueError(f"Expected one {name} program header, found {len(matches)}")
    return matches[0]


def unwrap(data):
    """Reconstruct only plaintext, uncompressed FSELF entries using their own offsets."""
    span(data, 0, 32, "FSELF header")
    count, = struct.unpack_from("<H", data, 0x18)
    table = span(data, 32, count * ENTRY.size, "FSELF entry table")
    base = 32 + len(table)
    parts, head_end = headers(data, base)
    tail = base + head_end
    stored_parts = {}
    for flags, offset, stored, _ in ENTRY.iter_unpack(table):
        if offset + stored > len(data):
            raise ValueError("FSELF entry extends beyond the file")
        tail = max(tail, offset + stored)
        if not flags & 0x800:
            continue
        index = (flags >> 20) & 0xFFFF
        if flags & 0xA:
            raise ValueError(f"Encrypted or compressed FSELF segment {index} is unsupported")
        if index >= len(parts) or index in stored_parts:
            raise ValueError(f"Invalid or duplicate FSELF program header index {index}")
        part = parts[index]
        if stored < part.filesz or offset < base + head_end:
            raise ValueError(f"Truncated or misplaced FSELF segment {index}")
        stored_parts[index] = offset

    # Metadata like PT_DYNAMIC can be a view into a LOAD. Never infer
    # a missing LOAD from zero-filled gaps. Bound sparse expansion before
    # allocating, allowing a PS5 page of alignment per program header.
    for index, part in enumerate(parts):
        if part.kind in (LOAD, 0x6FFFFF00) and part.filesz and index not in stored_parts:
            raise ValueError(f"Missing FSELF segment for program header {index}")
    extent = max(p.end for p in parts)
    if not stored_parts or extent < head_end or extent > len(data) + (len(parts) + 1) * 0x4000:
        raise ValueError("Invalid FSELF segment layout")
    elf = bytearray(extent)
    elf[:head_end] = data[base:base + head_end]
    for index, offset in stored_parts.items():
        p = parts[index]
        if p.offset < head_end:
            raise ValueError("FSELF segment overlaps ELF headers")
        elf[p.offset:p.end] = data[offset:offset + p.filesz]
    # The unlisted PSML record follows the last stored entry, sometimes
    # after alignment zeros. Its two u16 fields are zero and payload length.
    record = single(parts, RECORD, "version record")
    if not 4 < record.filesz <= 0xFFFF + 4 or record.end != extent:
        raise ValueError("Invalid QSSR version record layout")
    marker = struct.pack("<HH", 0, record.filesz - 4)
    start = data.find(marker, tail)
    if start < 0 or any(data[tail:start]):
        raise ValueError("Missing or misplaced QSSR version record")
    elf[record.offset:record.end] = span(data, start, record.filesz, "version record")
    return bytes(elf)


def check_exports(elf, parts):
    """Validate all eight PSML entry points, including aliases across libraries."""
    def file_offset(va, size, executable=False):
        for p in parts:
            if p.kind != LOAD or (executable and not p.flags & 1):
                continue
            if p.address <= va and va + size <= p.address + p.filesz:
                return p.offset + va - p.address
        raise ValueError(f"Export address or table {va:#x} is outside a file-backed load segment")

    dynamic = single(parts, DYNAMIC, "dynamic")
    tags = {}
    for at in range(dynamic.offset, dynamic.end - 15, 16):
        tag, value = struct.unpack_from("<QQ", elf, at)
        if not tag:
            break
        if tag in (5, 6, 10, 11, 0x6100003F) and tags.setdefault(tag, value) != value:
            raise ValueError(f"Conflicting dynamic tag {tag:#x}")
    else:
        raise ValueError("Unterminated ELF dynamic table")
    if not all(k in tags for k in (5, 6, 10, 11, 0x6100003F)):
        raise ValueError("Missing QSSR export table metadata")
    size = tags[0x6100003F]
    if tags[11] != SYMBOL.size or size % SYMBOL.size:
        raise ValueError("Invalid QSSR symbol table layout")
    symbols = file_offset(tags[6], size)
    names = file_offset(tags[5], tags[10])
    found = set()
    for at in range(symbols, symbols + size, SYMBOL.size):
        name, info, visibility, section, address, _ = SYMBOL.unpack_from(elf, at)
        if not section or info not in (0x12, 0x22) or visibility & 3 in (1, 2):
            continue
        end = elf.find(b"\0", names + name, names + tags[10])
        if end < 0:
            raise ValueError("Invalid or unterminated export name")
        key = elf[names + name:end].split(b"#", 1)[0].decode("latin1")
        if key not in EXPORTS:
            continue
        if address != EXPORTS[key]:
            raise ValueError(f"QSSR export {key} at {address:#x}, expected {EXPORTS[key]:#x}")
        file_offset(address, 1, executable=True)
        found.add(key)
    missing = EXPORTS.keys() - found
    if missing:
        raise ValueError("Missing QSSR exports: " + ", ".join(sorted(missing)))


def normalize(data):
    if data[:4] in FSELF:
        data = unwrap(data)
    elif data[:4] != ELF:
        raise ValueError("Expected a plaintext ELF or FSELF module")
    parts, head_end = headers(data)
    extent = max(p.end for p in parts)
    if extent < head_end or extent > len(data):
        raise ValueError("Truncated or invalid ELF program segments")
    record = single(parts, RECORD, "version record")
    if not 4 < record.filesz <= 0xFFFF + 4 or data[record.offset:record.offset+4] != struct.pack("<HH", 0, record.filesz - 4):
        raise ValueError("Invalid QSSR version record")
    table = single(parts, DYNLIB, "module parameters")
    if table.filesz < 24 or table.offset < head_end or not any(
        p.kind == LOAD and p.flags & 2 and not p.flags & 1 and
        p.offset <= table.offset and table.end <= p.end for p in parts
    ):
        raise ValueError("Invalid QSSR SDK version fields")
    check_exports(data, parts)
    elf = bytearray(data[:extent])
    struct.pack_into("<II", elf, table.offset + 0x10, *VI_VERSIONS)
    return bytes(elf)


def verify_round_trip(elf, output):
    if output[:4] not in FSELF:
        raise ValueError("Packager did not produce FSELF")
    back = unwrap(output)
    parts, end = headers(elf)
    if headers(back)[0] != parts or back[:end] != elf[:end]:
        raise ValueError("Program headers changed during packaging")
    for i, p in enumerate(parts):
        if back[p.offset:p.end] != elf[p.offset:p.end]:
            raise ValueError(f"Program segment {i} changed during packaging")
    check_exports(back, parts)


def build_tool(work):
    sources = sorted((ROOT / "native" / "tool").glob("*.cpp"))
    if not sources:
        raise ValueError("Use the full VIVR source checkout or source archive")
    tool = work / "ps5-native-tool"
    subprocess.run([os.environ.get("CXX", "c++"), "-std=c++20", "-O2", *sources, "-lz", "-o", tool], check=True)
    return tool


def prepare(elf, work, tool):
    src, dst = work / "title.prx", work / "wrapped.prx"
    src.write_bytes(elf)
    subprocess.run([tool, "self", "--sign", "--in", src, "--out", dst], check=True, stdout=subprocess.DEVNULL)
    result = dst.read_bytes()
    verify_round_trip(elf, result)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="Your own plaintext ELF or unencrypted, uncompressed FSELF")
    parser.add_argument("--check", action="store_true", help="Validate the input without writing anything")
    parser.add_argument("--output-dir", type=Path, default=OUTPUT, help="Directory for the prepared copy")
    args = parser.parse_args()
    source = args.source.resolve()
    data = source.read_bytes()
    elf = normalize(data)
    print(f"{source} — {'ELF' if data.startswith(ELF) else 'FSELF'}, all eight QSSR exports match")
    if args.check:
        return
    target = args.output_dir.resolve() / NAME
    if target.is_symlink() or source == target or (target.exists() and source.samefile(target)):
        raise ValueError("Input and output must be separate. Choose another --output-dir.")
    with tempfile.TemporaryDirectory(prefix="vivr-qssr-") as directory:
        work = Path(directory)
        result = prepare(elf, work, build_tool(work))
    target.parent.mkdir(parents=True, exist_ok=True)
    if not target.exists():
        # Publish only a complete file. A concurrent build cannot overwrite a user's copy.
        with tempfile.TemporaryDirectory(dir=target.parent) as tmp:
            staged = Path(tmp) / NAME
            staged.write_bytes(result)
            os.link(staged, target)
    if target.read_bytes() != result:
        raise ValueError(f"Different file already at {target}. Choose another --output-dir.")
    print(f"Verified {target}\nCopy to /data/vivr/{NAME} on the PS5.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, struct.error, subprocess.CalledProcessError) as error:
        raise SystemExit(f"QSSR preparation failed: {error}") from None
