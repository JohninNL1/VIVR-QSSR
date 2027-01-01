"""GTA VI 01.003.001 (PPSA38500): the same 58 game patches as make_xml.py's, at that version's addresses.

    python3 patches/make_xml_003.py [--eboot <decrypted eboot of 01.003.001>] \\
        patches/01.003.001/PPSA38500.xml native/one/game_patches_003.h

make_xml.py (01.002.001) stays the reference: names, notes, authors, ids and order come from what it generated
(PPSA38500.xml, game_patches.h), and the code this script writes into the text padding is built by functions that
must first reproduce 01.002.001's published bytes exactly (self_check).

WHERE THE ADDRESSES COME FROM. The sites and the original bytes are the ones public 01.003.001 projects ship, compared
with each other, plus the owner's own findings for the camera hooks. Then all of them were checked against the decrypted
01.003.001 eboot with --eboot (2027-01-01: every byte matched, docs/vi-01.003.001.md). Each line names its sources:
  F = FGNG 1.0.1 (GPL-3.0)   L = Leonida 3.4.0 (GPL-3.0)   E = the EU port of ps5-vi-vr (GPL-3.0)
  O = the owner's findings   M = the MVFG 0.9 port         V = VI.QSSR            A = OpenLeonidaMenu
The loader writes a line only where the game holds the original bytes, so a wrong site is refused, not written. What
that check cannot see is an address INSIDE the new bytes (a constant, a global, the place a stub goes back to): those
are derived from the originals' own operands where possible and marked where they are not. Run this with --eboot after
any change: it checks every original, every constant and the camera hooks, and prints the renderer's hashes.
"""
import re
import struct
import sys
from pathlib import Path

BASE = 0x400000  # patch address = ELF vaddr + BASE, as in make_xml.py. Everything below is an ELF vaddr
ROOT = Path(__file__).resolve().parent.parent


def le32(value):
    return struct.pack("<i", value).hex()


def u32(value):
    return struct.pack("<I", value).hex()


def f32(value):
    return struct.pack("<f", value).hex()


def rel(at, size, target):
    """The rel32 of an instruction at `at`, `size` bytes long with the operand last."""
    return le32(target - (at + size))


class Code:
    """Machine code laid down from one address: rip-relative operands by their target."""

    def __init__(self, va):
        self.va, self.hex = va, ""

    @property
    def here(self):
        return self.va + len(self.hex) // 2

    def raw(self, text):
        self.hex += text.replace(" ", "")
        return self

    def to(self, opcode, target, tail=""):
        """opcode, rel32 to target, then tail (an immediate): rip counts from the end of the instruction."""
        opcode, tail = opcode.replace(" ", ""), tail.replace(" ", "")
        size = (len(opcode) + len(tail)) // 2 + 4
        self.hex += opcode + rel(self.here, size, target) + tail
        return self

    def line(self):
        return (self.va, "00" * (len(self.hex) // 2), self.hex)


# ---- what differs between the versions, for the code that is built -------------------------------------------------
V002 = dict(
    # the text padding's places (native/one/cave_layout.h)
    c_fp=0x8f692e0, c_fps=0x8f69480, c_sun=0x8f694e0, c_blink=0x8f69f00, c_fov=0x8f6a300, c_fov_in=0x8f6a3c0, c_fov_aim=0x8f6bc00,
    c_pssr=0x8f6bd00, c_haze=0x8f6bdc0, c_tick=0x8f6be00, c_prone=0x8f6be60,
    # our words in the game's .bss (native/vi_addr.h)
    tick_slot=0xe7c5fa0, haze_off=0xe7c5fac, want=0xe7c5fb0, applied=0xe7c5fb4, fov_aim=0xe7c5fbc, fov_zoom=0xe7c5fc0,
    fov_unzoomed=0xe7c5fc4, fov_obj=0xe7c7ff8, prone_t=0xe7c7fe8,
    # the game's
    pads=0xe063630, clock=0xe799610, cam=0xd826970, in_reset=0xe3bdd41,
    fp_site=0x4bbe045, fp_third=0x4bbed4e, fp_first=0x4bbeeee, fp_flag=0xd4, fp_r14="80",
    fov_site=0x4726d54, fov_setter=0xa77140, fov_fn=0x4bbd320,
    blink=0x12fc140, pssr=0x62e6bc5, pssr_cont=0x62e6c07, haze=0x62a98f0, tick=0x6c7c1d0,
    prone=0xb64415, prone_orig="b3014183ff020f8477010000", prone_end=0xb6453e,
    fps_reader=0x1751e92, fps_ring=0xafad150, sun_site=0x3f73dba)
V003 = dict(
    # the padding moved by -0xa0000 as a whole (0x8ec9300..0x8ecc000: M F L), so every place keeps its offset in it
    **{k: v - 0xa0000 for k, v in V002.items() if k.startswith("c_")},
    # the .bss tail moved by -0xe4000 (the image ends at 0xe6e4000: M V L)
    **{k: V002[k] - 0xe4000 for k in ("tick_slot", "haze_off", "want", "applied", "fov_aim", "fov_zoom",
                                      "fov_unzoomed", "fov_obj", "prone_t")},
    pads=0xdf7fcb0,       # L (PAD0)
    clock=0xe6b5d30,      # L (PR_CLOCK), from the native that reads it
    cam=0xd7427b0,        # O (the publisher's rdi), L, E; A's camera_forward is its +0x10
    in_reset=0xe2da3c1,   # V F (the reset flag at -1), E
    fp_site=0x4a84d03, fp_third=0x4a85a66, fp_first=0x4a85c03, fp_flag=0xd8, fp_r14="88",  # L (g2); O and E: +0xd8
    fov_site=0x45d6116, fov_setter=0x9782b0, fov_fn=0x4a83f70,                              # O E
    blink=0x11407c0, pssr=0x61f56e5, pssr_cont=0x61f5727, haze=0x61b6eb0,                   # E (pssr: and F)
    tick=0x6b98eb0,       # E; A finds the same handler by the native's uid
    prone=0xfa7625, prone_orig="b3014183ff020f8470010000", prone_end=0xfa776e,              # L (PR_SITE, PR_END)
    fps_reader=0x194df72, fps_ring=0xaf06ce0,                                               # F, the reader's own operand
    sun_site=0x3d1dc6d)   # 01.002.001's 0x3f73dba by its code, alone in both executables (2027-01-01). The map's
#                           size is picked at 0x2eab52e (0x2f2db2e there), the filter's texel size at 0x3d1e2d8


# ---- the code in the padding ---------------------------------------------------------------------------------------
def first_person(v):
    """ZiZc3's toggle, VI-Patch's bytes: make_xml.py first_person."""
    back, flag = v["fp_site"] + 19, v["fp_flag"]
    c = Code(v["c_fp"]).raw("8b8398000000")                           # mov eax, [rbx+0x98] (the view mode)
    c.raw("80bb" + u32(flag) + "01").to("0f84", v["fp_third"])        # the flag set: the game's own branch
    c.raw("48837d" + v["fp_r14"] + "00").to("0f84", back)             # no controller: as it was
    c.raw("80bb" + u32(flag - 4) + "00").to("0f85", back)
    c.raw("6683bb" + u32(flag + 2) + "00").to("0f85", back)
    for word, jump in ((0x30, "0f85"), (0x34, "0f84")):               # R3 + right now, and not in the frame before
        c.to("8b0d", v["pads"] + word).raw("81e100240000 81f900240000").to(jump, back)
    c.to("810d", v["pads"] + 0x34, "00240000")
    c.raw("85c0").to("0f84", v["fp_first"]).raw("83f802").to("0f85", back)
    c.raw("48b90000000002000000 48898b98000000 31c0").to("e9", back)
    original = "80bb" + u32(flag) + "018b83980000000f84" + rel(v["fp_site"] + 13, 6, v["fp_third"])
    return [c.line(), (v["fp_site"], original, "e9" + rel(v["fp_site"], 5, v["c_fp"]) + "90" * 14)]


def fov_vr70(v):
    """First person 70 degrees tall, the aim wrapper: make_xml.py fov_vr70."""
    fov, height = v["cam"] + 0x50, v["cam"] + 0x60
    c = Code(v["c_fov"]).raw("4883ec08").to("e8", v["fov_setter"]).raw("4883c408").to("488b05", v["fov_obj"])
    c.raw("4885c0").to("0f84", v["c_fov"] + 0xae).raw("83b89800000002").to("0f85", v["c_fov"] + 0xae)
    c.raw("b809eda53fc5f96ec0").to("c5fa5905", fov).to("c5fa100d", height)
    c.raw("b8cdcc4c3ec5f96ed0 c5f25cca b84fec443fc5f96ed0 c5f259ca c5e857d2 c5f25fca")
    c.raw("b80000803fc5f96ed0 c5f25dca b820869442c5f96ed0 c5f259ca c5fa5fc1 b800008c42c5f96ed0 c5fa5fd2")
    c.to("c5fa1115", v["fov_unzoomed"]).to("833d", v["fov_zoom"], "00").raw("7504c5f828c2").to("c5fa1105", fov).raw("c3")
    c.to("c705", v["fov_unzoomed"], "00000000").raw("c3 0f1f8000000000")
    enter = Code(v["c_fov_in"]).to("48893d", v["fov_obj"]).raw("554889e54157").to("e9", v["fov_fn"] + 6)
    aim = Code(v["c_fov_aim"]).raw("4883ec08").to("e8", v["fov_setter"]).raw("4883c408").to("c5fa100d", v["fov_aim"])
    aim.raw("c5e857d2c5f82fca7626b800007041c5f96ed0").to("c5f82f15", fov).raw("7712").to("c5f82f0d", fov)
    aim.raw("7608").to("c5fa110d", fov).raw("c3").to("e9", v["c_fov"] + 13)
    site, fn = v["fov_site"], v["fov_fn"]
    return [c.line(), enter.line(), aim.line(),
            (site, "e8" + rel(site, 5, v["fov_setter"]), "e8" + rel(site, 5, v["c_fov_aim"])),
            (fn, "554889e54157", "e9" + rel(fn, 5, v["c_fov_in"]) + "90")]


def blink_off(v):
    c = Code(v["c_blink"]).raw("81ff455cbbb3740b554889e54157").to("e9", v["blink"] + 6).raw("c3")
    return [(v["blink"], "554889e54157", "e9" + rel(v["blink"], 5, v["c_blink"]) + "90"), c.line()]


def pssr_scale(v, scale):
    c = Code(v["c_pssr"]).to("803d", v["in_reset"], "00").raw("7410").to("8b05", v["want"]).raw("85c07406")
    c.to("8905", v["applied"]).to("8b05", v["applied"]).raw("85c07505b8" + f32(scale) + "c5f96ec0")
    c.to("e9", v["pssr_cont"])
    return [(v["pssr"], "4181f870080000751a81f9", "e9" + rel(v["pssr"], 5, v["c_pssr"]) + "90" * 6), c.line()]


def heat_haze_live(v):
    c = Code(v["c_haze"]).to("803d", v["haze_off"], "00").raw("750ac5fa104f64").to("e9", v["haze"] + 5).raw("31c0c3")
    return [(v["haze"], "c5fa104f64", "e9" + rel(v["haze"], 5, v["c_haze"])), c.line()]


def script_tick(v):
    c = Code(v["c_tick"]).raw("534889fb").to("e8", v["c_tick"] + 28).to("488b05", v["tick_slot"])
    c.raw("4885c074054889dfffd05bc3554889e54157").to("e9", v["tick"] + 6)
    return [(v["tick"], "554889e54157", "e9" + rel(v["tick"], 5, v["c_tick"]) + "90"), c.line()]


def prone(v):
    until, last, down = v["prone_t"], v["prone_t"] + 8, v["prone_t"] + 12
    s = v["c_prone"]
    c = Code(s).raw("50515256b30131f6").to("488d15", v["pads"]).raw("b9040000000b72304881c2c0050000ffc975f283e620")
    c.to("0fb605", down).to("408835", down).raw("85f6743985c07535").to("8b05", v["clock"]).raw("89c1").to("2b0d", last)
    c.to("8905", last).raw("81f9900100007719b3008d88bc020000").to("890d", until).raw("2d10270000").to("8905", last)
    c.raw("84db7422").to("8b05", until).to("2b05", v["clock"]).raw("7e143dbc020000770d5e5a595848c70424")
    c.raw(u32(v["prone_end"] + BASE) + "c3 5e5a5958 84db7405 4183ff02c3 4885e4c3")
    site, original = v["prone"], v["prone_orig"]
    lie = site + 12 + struct.unpack("<i", bytes.fromhex(original[-8:]))[0]
    return [c.line(), (site, original, "e8" + rel(site, 5, s) + "0f84" + rel(site + 5, 6, lie) + "90")]


def fps_counter(v, flag_checks):
    c = Code(v["c_fps"]).raw("56").to("488d05", v["fps_ring"])
    c.raw("8d710483fe05720383ee05488b0cc8482b0cf04889c8488b0cf25ec3")
    r = v["fps_reader"]
    return flag_checks + [c.line(), (r, "488d05" + rel(r, 7, v["fps_ring"]) + "c1e103488b0401488b0c11",
                                     "e8" + rel(r, 5, v["c_fps"]) + "90" * 13)]


# ---- the lines without code of their own, 01.003.001 ---------------------------------------------------------------
def nops(n):
    return "90" * n


fps = [(0x409e2a1, "c5fa1105373da606", nops(8)),                      # F L E
       (0x3d1dda6, "c5fa11053242de06", nops(8)),
       (0xab01fe0, "8988083d", "3ec3ae39")]
vr40 = fps + [(0x3d1dd04, "8b831c0e0000", "b82800000090"),            # L (g40)
              (0x3fc24f1, "418b8604020000", "b8280000006690")]
vr40_tv = vr40 + [(0x3d1dd0a, "c60517a59b0aff", "c60517a59b0a03"),
                  (0x3fc24d8, "c605495d710aff", "c605495d710a03")]


def flip(rate):                                                       # F E
    r = f"{rate:02x}000000"
    return [(0x4358240, "89de4531f683ee01410f42f6", "be" + r + "4531f6" + nops(4)),
            (0x8491658, "89de4531f683ee01410f42f6", "be" + r + "4531f6" + nops(4)),
            (0x84970d1, "4489f64531ff83ee01410f42f7", "be" + r + "4531ff" + nops(5))]


PRO_BYTE, ZERO_BYTE = 0xe003cd0, 0x9bf5438  # the cached "is this a Pro" (V M E); a byte that reads 0 (F: ZEROS - 8, as
ZEROS, ONES = 0x9bf5440, 0x9bdd370          # in 01.002.001); 16 zero bytes (F L) and 1.0 four times (F L E)
FIVE = 0x91da9ae                            # 5.0f, unaligned (vmovss does not mind): E alone
# the reader's operand, and how far behind it its instruction ends (F E). All 22 paired with 01.002.001's in both
# executables (2027-01-01): 0x6300fd0 is its 0x63ef6b0, a 700 / 500 MiB budget. Until v0.3.1-dev.9 0x633d30c stood here,
# 01.002.001's 0x642b77c, which that version's patch leaves alone (PSSR's own choice)
PRESET = [(0xf9b98a, 4), (0x1a65733, 4), (0x343d004, 5), (0x3c977bb, 5), (0x3d1ba9d, 4), (0x3d1bd90, 4), (0x40706a2, 4),
          (0x43596fd, 4), (0x445195d, 4), (0x44530a0, 4), (0x6300fd0, 5), (0x6e71037, 5), (0x83a09b3, 5),
          (0x83a09d0, 5), (0x83a0a90, 5), (0x83a0aad, 5), (0x83a2435, 5), (0x83a2452, 5), (0x83a2516, 5),
          (0x83a2533, 5), (0x849182b, 5), (0x8adb778, 4)]
ps5_preset = [(at, rel(at, n, PRO_BYTE), rel(at, n, ZERO_BYTE)) for at, n in PRESET]
TILEHEAP = [0x806e3b, 0xc41dd8, 0xc42009, 0x63b8558, 0x66c1db2, 0x83f7794, 0x83f7b84, 0x84b84b4, 0x8a6d8cc, 0x8a6df48]
gpumem = [(at, "0000c08501000000", "0000c04501000000") for at in TILEHEAP]  # M F E


def lod(scale):                                                       # E
    site, target = 0x3d1ddfa, 0xd6b2348
    return [(site, "c5fa1083e80c0000c5fa1105" + rel(site + 8, 8, target),
             "b8" + f32(scale) + "c5f96ec08905" + rel(site + 9, 6, target) + "90")]


def rt_sun(tier):                                                     # E
    i = u32(tier)
    return [(0x2eab661, "448bb134010000", "41be" + i + "90"),
            (0x2eaba66, "83bb3401000000", "4885e40f1f4000" if tier else "4839e40f1f4000"),
            (0x2eacaa4, "8bb334010000", "be" + i + "90"),
            (0x2eacabb, "8bb334010000", "be" + i + "90"),
            (0x2ead4e2, "448b8844050000", "41b9" + i + "90"),
            (0x40b8957, "418b8534010000", "b8" + i + "6690")]


def sun_map(v, quality):
    """The sun shadow map's quality written into the settings block, for both of its readers: make_xml.py sun_map."""
    site, lea = v["sun_site"], "4c8da3180c0000"
    c = Code(v["c_sun"]).raw("c783640c0000" + u32(quality) + lea).to("e9", site + 7)
    return [c.line(), (site, lea, "e9" + rel(site, 5, v["c_sun"]) + "9090")]


def bvh(quality):                                                     # E
    return [(0x3d1e310, "8b83bc0c0000", "b8" + u32(quality) + "90")]


def render(scale, output=None):                                       # F L V
    return [(0x61f98e0, "c4e27918051b099e03c5f8138790000000c3cccccc",
             "c78790000000" + f32(scale) + "c78794000000" + f32(scale if output is None else output) + "c3")]


def dark_edges(site, opcode, original, target, tail=""):              # the loads' constants: F L (E: other zeros)
    size = (len(opcode) + len(original) + len(tail)) // 2
    return (site, opcode + original + tail, opcode + rel(site, size, target) + tail)


EMPTY_JS = "31c090909090"
STRENGTH = 0x37cd830  # reads one of the game's settings by its hash (1390 callers, in both versions). The motion blur's two
#                       strengths are 0x7f06a17c and 0x9a53833d. Until v0.3.1-dev.9 the calls at 0x37cbf45 (0x20d1b775)
#                       and 0x37cc088 (0x889420f0) were here too: other settings, which 01.002.001's patch leaves alone
pssr = lambda scale: pssr_scale(V003, scale)
q_mip = [(0x61fa5e5, "418b86a8000000", "b8010000006690")]             # V's site; the bytes by its 01.002.001 pair
PATCHES = {
    "fps-unlock": fps, "fps-full": fps + flip(0), "fps-40": fps + flip(2), "fps-vr40": vr40, "fps-vr40-tv": vr40_tv,
    "pssr-off": [(0x8ec7540, "ff2512", "31c0c3")],                    # F E M
    "gpumem": gpumem,
    "fpscounter": fps_counter(V003, [(0x194decc, "74", "eb"), (0x51cfe0e, "0f85d5010000", nops(6)),
                                     (0x51293b0, "0f85a2000000", nops(6))]),                # F
    "noblur": [(0x3f53ac2, "8a8028050000", "30c0" + nops(4)), (0x63d20f6, "8a8028050000", "30c0" + nops(4))],  # F E
    "skipintro": [(0x432c793, "cc" * 9, "c7470801000000eb0f"),                              # F E
                  (0x432c7a0, "e94be8ffffcccccccccccccccccccccc", "817f04a45f0e057502ebe8e940e8ffff")],
    "closefix": [(0x64885d2, "20", "01")],                            # F M
    "pro-mode": [(0x61f4a3a, "800b10", "0f1f00")],                    # E
    "lod-75": lod(0.75), "lod-50": lod(0.5),
    "rt-sun": rt_sun(1), "rt-sun-pro": rt_sun(2) + sun_map(V003, 0), "rt-sun-off": rt_sun(0) + sun_map(V003, 2),
    "bvh-pro": bvh(3), "bvh-base": bvh(2),
    "fp-toggle": first_person(V003), "fp-fov-vr": fov_vr70(V003),
    "res-1368": render(1368 / 2160), "res-1344": render(1344 / 2160), "res-1296": render(0.6),
    "res-1116": render(1116 / 2160), "res-1080": render(0.5), "res-720": render(1 / 3),
    "vignette-off": [(0x9730cd, "0f84e5040000", nops(6)), (0x9730f4, "0f8463020000", nops(6))],                # L E
    "darkedges-off": [dark_edges(0x63cd689, "c5f81005", "4f842e07", ONES),
                      dark_edges(0x63cd6a4, "c5fa1005", "50842e07", ZEROS),
                      dark_edges(0x63cd6b2, "c5f8c605", "45842e07", ZEROS, "4c"),
                      dark_edges(0x63cd76e, "c5fa1005", "de832e07", ZEROS),
                      dark_edges(0x63cd77c, "c5f8c605", "d3832e07", ZEROS, "4c")],
    "dof-off": [(0x3f1b9db, "02", "00")],                             # F
    "exposure-fast": [(0x63cb691, "c5fa10051ba62e07", "c5fa1005" + rel(0x63cb691, 8, FIVE))],                  # E
    "stealth-expo-off": [(0x9730dc, "0f888d0f0000", nops(6))],        # E: the branch is the other way round here
    "prone": prone(V003),
    "noblur-full": [(at, "e8" + rel(at, 5, STRENGTH), "c5f857c090")
                    for at in (0x37cf7ef, 0x37cf932)],
    "blink-off": blink_off(V003),
    "vol-low": [(0x3d1e06c, "8b83a80d0000", EMPTY_JS), (0x3d1e078, "8b83a40d0000", EMPTY_JS)],                 # E
    "rtshadows-off": [(0x2238f88, "8a884d050000", "b100" + nops(4)), (0x2eaba7d, "8a8b3c010000", "b100" + nops(4)),
                      (0x3d1e211, "8b8068050000", EMPTY_JS)],         # E
    "bvh-low": [(0x3d1e310, "8b83bc0c0000", EMPTY_JS)], "shadows-1280": sun_map(V003, 1),
    "reflections-half": [(0x3d1ddc4, "83bb880c000000", "39c0" + nops(5))],                                     # E
    "pssr-35": pssr(0.35), "pssr-40": pssr(0.40), "pssr-45": pssr(0.45), "pssr-52": pssr(0.51666671), "pssr-60": pssr(0.60),
    "pssr-jitter": [(0x61f5538, "1f", "7f"), (0x61f5e1d, "1f", "7f")],                                         # F E
    "pssr-lodbias": [(0x61f4e79, "c5fa58054f4a9e03", "0f1f840000000000"),
                     (0x61f663e, "c5fa58058a329e03", "0f1f840000000000")],                                     # F E
    "ps5-preset": ps5_preset, "haze-live": heat_haze_live(V003), "script-tick": script_tick(V003),
    "res-qssr-1116": render(1116 / 2160, 1440 / 2160), "res-qssr-720": render(720 / 2160, 1080 / 2160),
    "res-qssr-900": render(900 / 2160, 1440 / 2160), "res-qssr-720x2": render(720 / 2160, 1440 / 2160),
    "res-qssr-900hd": render(900 / 2160, 1080 / 2160), "res-qssr-720x3": render(720 / 2160, 1.0),
    "q-mip-balanced": q_mip + [(0x61fb8da, "c5fa5805eedf9d03", "0f1f840000000000")], "q-mip-auto": q_mip,      # V
}


# ---- checks and output ---------------------------------------------------------------------------------------------
def reference():
    """01.002.001's patches as make_xml.py wrote them: [(id, name, note, author, lines)], lines as ELF vaddrs."""
    text = (ROOT / "native/one/game_patches.h").read_text()
    arrays = {k: bytes(int(x, 16) for x in v.split(", ")).hex()
              for k, v in re.findall(r"uint8_t (gp_[on]\d+_\d+)\[\] = \{([^}]*)\};", text)}
    notes = {name: (note, author) for name, note, author in
             re.findall(r'<Metadata Title="[^"]*" Name="([^"]*)" Note="([^"]*)" Author="([^"]*)"',
                        (ROOT / "patches/PPSA38500.xml").read_text())}
    result = []
    for pid, name, count, number in re.findall(r'\{"([^"]+)", "([^"]+)", (\d+), gp_l(\d+)\}', text):
        block = text.split(f"gp_l{number}[] = {{", 1)[1].split("};", 1)[0]
        lines = [(int(a, 16) - BASE, arrays[o], arrays[n])
                 for a, o, n in re.findall(r"\{(0x\w+), \d+, (\w+), (\w+)\}", block)]
        assert len(lines) == int(count)
        result.append((pid, name, *notes[name], lines))
    return result


def self_check(old):
    """The builders, given 01.002.001's addresses, must give its published bytes."""
    old = {pid: lines for pid, _, _, _, lines in old}
    flags = old["fpscounter"][:3]
    built = {"fp-toggle": first_person(V002), "fp-fov-vr": fov_vr70(V002), "blink-off": blink_off(V002),
             "haze-live": heat_haze_live(V002), "script-tick": script_tick(V002), "prone": prone(V002),
             "fpscounter": fps_counter(V002, flags), "pssr-35": pssr_scale(V002, 0.35),
             "pssr-40": pssr_scale(V002, 0.40), "pssr-45": pssr_scale(V002, 0.45),
             "pssr-52": pssr_scale(V002, 0.51666671), "pssr-60": pssr_scale(V002, 0.60),
             "shadows-1280": sun_map(V002, 1)}
    bad = [pid for pid, lines in built.items() if sorted(lines) != sorted(old[pid])]
    bad += [pid for pid, q in (("rt-sun-pro", 0), ("rt-sun-off", 2))  # the other lines: the same bytes in both versions
            if not set(sun_map(V002, q)) <= set(old[pid]) or sorted(n for _, _, n in old[pid] if n not in
               {n for _, _, n in sun_map(V002, q)}) != sorted(n for _, _, n in rt_sun(2 if q == 0 else 0))]
    # patches whose new bytes hold no address are the same in both versions
    same = [p for p in PATCHES if p.startswith("res-")] + [
        "fps-unlock", "fps-full", "fps-40", "fps-vr40", "gpumem", "noblur", "closefix", "pro-mode", "rt-sun",
        "bvh-pro", "bvh-base", "dof-off", "vol-low", "rtshadows-off", "bvh-low",
        "reflections-half", "pssr-off", "pssr-jitter", "pssr-lodbias", "q-mip-balanced", "q-mip-auto"]
    bad += [pid for pid in same if sorted(n for _, _, n in old[pid]) != sorted(n for _, _, n in PATCHES[pid])]
    if set(PATCHES) != set(old):
        bad += sorted(set(PATCHES) ^ set(old))
    for pid, lines in PATCHES.items():
        for at, o, n in lines:
            if len(o) != len(n) or len(o) % 2:
                bad.append(f"{pid} {at:#x}: {o} / {n}")
        spans = sorted((at, at + len(o) // 2) for at, o, _ in lines)
        if any(a[1] > b[0] for a, b in zip(spans, spans[1:])):
            bad.append(f"{pid}: its own lines overlap")
    if bad:
        raise SystemExit("SELF CHECK FAILED: " + "; ".join(bad))


class Eboot:
    def __init__(self, path):
        self.data = Path(path).read_bytes()
        if self.data[:4] != b"\x7fELF":
            raise SystemExit("not a decrypted ELF")
        phoff, size, count = (struct.unpack_from("<Q", self.data, 0x20)[0],
                              *struct.unpack_from("<HH", self.data, 0x36))
        heads = [struct.unpack_from("<IIQQQQQQ", self.data, phoff + i * size) for i in range(count)]
        self.segments = [(h[3], h[2], h[5]) for h in heads if h[0] in (1, 0x61000010)]

    def read(self, va, n):
        for start, offset, size in self.segments:
            if start <= va and va + n <= start + size:
                return self.data[offset + va - start:offset + va - start + n]
        if 0x8ec92cc <= va and va + n <= 0x8ecc000:
            return bytes(n)  # the text's zero-filled padding (not in the file)
        return None


def fnv(data, h=0xcbf29ce484222325):
    for b in data:
        h = (h ^ b) * 0x100000001b3 & 0xffffffffffffffff
    return h


def check_eboot(path):
    """Every original byte, the constants inside new bytes, the camera hooks; prints the renderer's hashes."""
    eboot, bad = Eboot(path), 0

    def expect(what, va, want):
        nonlocal bad
        got = eboot.read(va, len(want) // 2)
        if got is None or got.hex() != want:
            bad += 1
            print(f"MISMATCH {what} {va:#x}: eboot {got.hex() if got else 'not in the file'} expected {want}")

    for pid, lines in PATCHES.items():
        for at, original, new in lines:
            if pid == "pssr-off" and eboot.read(at, 3) == bytes.fromhex(new):
                print(f"note: {pid} {at:#x} already holds {new} (a backport eboot)")
                continue
            expect(pid, at, original)
    expect("16 zero bytes", ZEROS, "00" * 16)
    expect("the preset's zero byte", ZERO_BYTE, "00")
    expect("1.0 four times", ONES, f32(1.0) * 4)
    expect("5.0", FIVE, f32(5.0))
    # native/vi_addr.h: the loader's camera hooks (docs/vi-01.003.001.md)
    expect("camera hook", 0x979b1c, "488b8358020000")
    expect("look hook", 0x4a5d113, "c5f8104330c5f85903c5f81103")
    expect("aim hook", 0x45d6116, "e895213afc")
    print(f"the motion blur strength's start {STRENGTH:#x}: {eboot.read(STRENGTH, 16).hex()}")
    print("hashes for native/one/patches.inc gp_taa_matches (fingerprint_003.h: native/tools/eboot_fingerprint.py):")
    for va, size in ((0x61f9980, 0x2030), (0x931b60, 0x119), (0x61f96d0, 0x1b0)):
        print(f"  renderer {va:#x} {size:#x}: {fnv(eboot.read(va, size)):#018x}")
    if bad:
        raise SystemExit(f"{bad} mismatches: NOT WRITING")
    print("all original bytes and constants match this eboot")


def write_xml(path, entries):
    x = ['<?xml version="1.0" encoding="utf-8"?>', "<Patch>", "  <TitleID>", "    <ID>PPSA01547</ID>",
         "    <ID>PPSA38500</ID>", "  </TitleID>"]
    for pid, name, note, author, lines in entries:
        x.append(f'  <Metadata Title="the game" Name="{name}" Note="{note}" Author="{author}" PatchVer="1.0" '
                 f'AppVer="01.003.001" AppElf="eboot.bin">')
        x.append("    <PatchList>")
        x += [f'      <Line Type="bytes" Address="{at + BASE:#010x}" Value="{n}" />' for at, _, n in lines]
        x += ["    </PatchList>", "  </Metadata>"]
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("\n".join(x + ["</Patch>", ""]), encoding="utf-8", newline="\n")


def write_header(path, entries):
    carr = lambda h: ", ".join(f"0x{h[i:i + 2]}" for i in range(0, len(h), 2))
    h = ["/* generated by patches/make_xml_003.py - do not edit. The game patches for app 01.003.001: the ids and the",
         " * order of game_patches.h (01.002.001), each site with the original bytes it must hold before it is written. */",
         "#pragma once", '#include "game_patches.h"']
    for i, (pid, name, _, _, lines) in enumerate(entries):
        for j, (at, o, n) in enumerate(lines):
            h.append(f"static const uint8_t gp3_o{i}_{j}[] = {{{carr(o)}}};")
            h.append(f"static const uint8_t gp3_n{i}_{j}[] = {{{carr(n)}}};")
        h.append(f"static const struct gp_line gp3_l{i}[] = {{")
        h += [f"    {{{at + BASE:#010x}, {len(o) // 2}, gp3_o{i}_{j}, gp3_n{i}_{j}}}," for j, (at, o, _) in enumerate(lines)]
        h.append("};")
    h.append("static const struct gp_patch GP_PATCHES_003[] = {")
    h += [f'    {{"{pid}", "{name}", {len(lines)}, gp3_l{i}}},' for i, (pid, name, _, _, lines) in enumerate(entries)]
    h += ["};", f'_Static_assert(GP_COUNT == {len(entries)}, "the two versions\' patch tables go by the same indices");']
    path.write_text("\n".join(h) + "\n", encoding="utf-8", newline="\n")


def main():
    args = sys.argv[1:]
    eboot = None
    if args[:1] == ["--eboot"]:
        eboot, args = args[1], args[2:]
    if len(args) != 2:
        raise SystemExit(__doc__)
    old = reference()
    self_check(old)
    if eboot:
        check_eboot(eboot)
    else:
        print("NOT checked against a 01.003.001 eboot (--eboot): the originals are the published ones")
    entries = [(pid, name, note.replace("0x09369480", f"{V003['c_fps'] + BASE:#010x}"), author, PATCHES[pid])
               for pid, name, note, author, _ in old]
    write_xml(Path(args[0]), entries)
    write_header(Path(args[1]), entries)
    print(f"wrote {args[0]} and {args[1]}: {len(entries)} patches, {sum(len(e[4]) for e in entries)} lines")


if __name__ == "__main__":
    main()
