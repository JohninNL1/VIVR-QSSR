"""Offline checks. Set VIVR_QSSR_TEST_PRX to exercise a private module without installing it."""
import os
from pathlib import Path
import struct
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import prepare_qssr as q


class InvalidInputTest(unittest.TestCase):
    def test_bad_headers(self):
        for data in (b"", b"not a module", q.ELF, *q.FSELF, q.ELF + bytes(128)):
            with self.subTest(header=data[:4]), self.assertRaises(ValueError):
                q.normalize(data)

    def test_bad_wrapper_table(self):
        for magic in q.FSELF:
            with self.assertRaisesRegex(ValueError, "entry table"):
                q.normalize(magic + bytes(20) + b"\xff\xff" + bytes(6))


@unittest.skipUnless(os.environ.get("VIVR_QSSR_TEST_PRX"), "provide a local QSSR module")
class ModuleTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(temp.cleanup)
        cls.work = Path(temp.name)
        cls.source = Path(os.environ["VIVR_QSSR_TEST_PRX"])
        cls.original = cls.source.read_bytes()
        cls.elf = q.normalize(cls.original)
        cls.parts, _ = q.headers(cls.elf)
        cls.output = q.prepare(cls.elf, cls.work, q.build_tool(cls.work))
        cls.entries = [32 + i * q.ENTRY.size for i in range(struct.unpack_from("<H", cls.output, 24)[0])]
        cls.segment = next(i for i in cls.entries if q.ENTRY.unpack_from(cls.output, i)[0] & 0x800)

    def test_title_versions_and_padding(self):
        table = q.single(self.parts, q.DYNLIB, "versions")
        self.assertEqual(struct.unpack_from("<II", self.elf, table.offset + 16), q.VI_VERSIONS)
        self.assertEqual(q.normalize(self.elf + bytes(4096)), self.elf)
        self.assertEqual(q.normalize(self.output + bytes(4096)), q.unwrap(self.output))
        self.assertEqual(self.original, self.source.read_bytes())

    def test_table_order_and_record_alignment(self):
        b = bytearray(self.output)
        b[32:64], b[64:96] = b[64:96], b[32:64]
        tail = max(o + n for _, o, n, _ in (q.ENTRY.unpack_from(b, i) for i in self.entries))
        b[tail:tail] = bytes(12)
        for magic in q.FSELF:
            b[:4] = magic
            q.verify_round_trip(self.elf, bytes(b))
        with self.assertRaisesRegex(ValueError, "version record"):
            q.normalize(bytes(b[:tail]))

    def test_invalid_segments(self):
        flags, offset, stored, memory = q.ENTRY.unpack_from(self.output, self.segment)
        for new_flags, new_offset, length in (
            (flags | 2, offset, stored), (flags | 8, offset, stored),
            (flags | (0xFFFF << 20), offset, stored), (flags, offset, 0),
            (flags, len(self.output), stored), (flags & ~0x800, offset, stored),
        ):
            b = bytearray(self.output)
            q.ENTRY.pack_into(b, self.segment, new_flags, new_offset, length, memory)
            with self.assertRaises(ValueError):
                q.normalize(bytes(b))

    def test_missing_and_conflicting_alias(self):
        for key in q.EXPORTS:
            with self.assertRaisesRegex(ValueError, "Missing QSSR exports"):
                q.normalize(self.elf.replace(key.encode(), b"X" * len(key)))
        tags = q.single(self.parts, q.DYNAMIC, "dynamic")
        dynamic = dict(struct.iter_unpack("<QQ", self.elf[tags.offset:tags.end]))
        def off(va):
            return next(p.offset + va - p.address for p in self.parts
                        if p.kind == q.LOAD and p.address <= va < p.address + p.filesz)
        symbols, names = off(dynamic[6]), off(dynamic[5])
        b = bytearray(self.elf)
        for at in range(symbols, symbols + dynamic[0x6100003F], q.SYMBOL.size):
            name, _, _, section, address, _ = q.SYMBOL.unpack_from(b, at)
            key = b[names + name:names + name + 11].decode("latin1")
            if section and key in q.EXPORTS:
                struct.pack_into("<Q", b, at + 8, address + 1)
                break
        with self.assertRaisesRegex(ValueError, "expected 0x"):
            q.normalize(bytes(b))

    def test_changed_segment(self):
        b = bytearray(self.output)
        _, offset, _, _ = q.ENTRY.unpack_from(b, self.segment)
        b[offset] ^= 1
        with self.assertRaisesRegex(ValueError, "segment .* changed"):
            q.verify_round_trip(self.elf, bytes(b))

    def test_check_only_and_output_collision(self):
        out = self.work / "private"
        with patch.object(sys, "argv", ["prepare", str(self.source), "--output-dir", str(out), "--check"]):
            q.main()
        self.assertFalse(out.exists())
        out.mkdir()
        target = out / q.NAME
        target.write_bytes(self.elf)
        with patch.object(sys, "argv", ["prepare", str(target), "--output-dir", str(out)]):
            with self.assertRaisesRegex(ValueError, "separate"):
                q.main()
        self.assertEqual(target.read_bytes(), self.elf)


if __name__ == "__main__":
    unittest.main()
