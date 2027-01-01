# Building VIVR QSSR

This is research code for a jailbroken PS5. There is no one-command build: the payload links a PS5 Vulkan driver
(included here) and is compiled with a PS5 payload SDK and LLVM toolchain that you must supply yourself. This file
lists every piece, what is in the repo, and the build order.

## License

The PS5 Vulkan driver in `driver/` is **GPL-3.0-or-later**, `Copyright (C) 2026 Mihawk-99`. Because the payload
links it, the combined work is GPL-3.0 as well; the repo ships under **GPL-3.0-or-later** (see `LICENSE`). Keep the
per-file `Copyright` / `SPDX-License-Identifier` headers intact in anything you redistribute.

## What is in the repo

| Part | Where | Notes |
|---|---|---|
| The payload (launch hook, loader, module) | `native/` | the code this project is about |
| PS5 Vulkan driver — source | `driver/*.c`, `driver/*.h`, `driver/Makefile` | 27 files, GPL-3.0 (Mihawk-99). A Mesa-derived Vulkan driver |
| PS5 Vulkan driver — prebuilt archives | `driver/prebuilt/lib/*.a`, `.../mesa-util/*.o` | ~46 MB; what the module links. Build from `driver/` on firmware 13.00 |
| LSFG frame-gen backend | `third_party/lsfg-vk/` | GPL-3.0, **third-party** (lsfg-vk + Eden Emulator Project), not this project's code |
| FSR 3.1 shaders | `native/m3b3/fsr3/` | MIT, adapted from AMD `FidelityFX-SDK` (`native/m3b3/fsr3/README.md`) |
| VKLoader + VMA | `native/m3b3/vkloader/` | the Vulkan loader shim and AMD VMA (MIT) |
| ps5-native-tool source | `native/tool/` | the module's SCE link step |

The `mesa-util` objects (`u_thread.o`, `anon_file.o`, `os_file.o`) are compiled from **Mesa** (MIT); the driver is
derived from Mesa.

## What you must supply

None of these are ours to redistribute — get them from their own sources and point the build at them:

1. **A PS5 payload SDK + LLVM 22**, for the payload (`native/one/build.sh`). It expects
   `PS5_PAYLOAD_SDK=$HOME/rps5/toolchain/ps5-payload-sdk` and `LLVM_BIN=$HOME/rps5/toolchain/LLVM-22.1.8-Linux-X64/bin`
   (override both).
2. **The module toolchain**, for `native/m3b3/build-m3b3c.sh`: a prospero `clang++`/`ld.lld`/`llvm-objcopy` (the
   scripts default to the `-18` toolchain and `sdk285`; override `CC`, `LLD`, `OBJCOPY`, `PS5_PAYLOAD_SDK`).
3. **Vulkan headers** (Khronos) at `VULKAN_INC` (default `$HOME/build-328/3rdparty/vulkan/include`). VKLoader + VMA
   (AMD, MIT) are in the repo (`native/m3b3/vkloader/`), staged by `native/m3b3/setup.sh`.
4. **Lossless Scaling 3.2.2.0** — your own `Lossless.dll`, for the module's shaders. Put it at the repo root (the
   module build reads `$LOSSLESS_DLL`, default `<repo>/Lossless.dll`). It is a paid app; it is never committed.

The **LSFG backend sources** are now in the repo (`third_party/lsfg-vk/`, GPL-3.0, third-party); `setup.sh` uses
them automatically unless you override `LSFG_REF`.

## Building the QSSR module package

VIVR builds without a QSSR binary. Both QSSR profiles load the same user-supplied
`libScePsmlMfsr2b.prx` from `/data/vivr/libScePsmlMfsr2b.prx` on the console. The public release
does not include it. If you only need to prepare this file, skip the payload toolchain and follow
[the standalone instructions](docs/qssr.md#prepare-the-qssr-module). From the repository root on
macOS or Linux, with Python 3.9+, a C++20 compiler and zlib installed, run

```bash
python3 native/tools/prepare_qssr.py "$HOME/Downloads/libScePsmlMfsr2b.prx"
```

The output is `dist/qssr-vi/data/vivr/libScePsmlMfsr2b.prx`. DEV.13 accepts trusted
plain ELF and unencrypted, uncompressed FSELF inputs, including the alpha.1 package.
Use `--check` for a read-only export check. Run without it to create the VI package.
The helper normalizes the SDK pair and compares the program headers and segment
contents after repackaging. To exercise the host tests against your own sample, set
`VIVR_QSSR_TEST_PRX` to its path and run `python3 native/tools/tests/test_prepare_qssr.py`.
Keep both the original and the prepared module out of Git and
release assets. For changes to the conversion shader, regenerate the embedded SPIR-V with
`bash native/m3b3/gen_qssr_spv_h.sh` before building the module.

## Build order

```bash
# 0. the SCE link tool (needs clang++ with C++20)
mkdir -p /tmp/g6mod
clang++ -O2 -std=c++20 native/tool/*.cpp -lz -o /tmp/g6mod/ps5-native-tool

# 1. the in-game module (links driver/prebuilt by default; set VK to use your own driver build;
#    G6_FSR3=1 is on by default with G6_MVFG=1 — pass G6_FSR3=0 to omit FSR3)
G6_MULTIGEN=1 G6_INLINE=1 G6_MVFG=1 bash native/m3b3/build-m3b3c.sh

# 2. Build the release loader without the paid library and embed it in the resident launcher.
TESTER=1 VARIANT=120 bash native/one/build.sh
PAYLOAD=native/one/ps5-fg-tester.elf OUT=ps5-vi-vr-auto.elf bash native/auto/build.sh

# 3. Build the one-time VR enabler with the payload SDK.
bash native/vr-enable/build.sh
```

The two release files are `native/auto/ps5-vi-vr-auto.elf` and `native/vr-enable/vr-enable.elf`.
`VARIANT=120` identifies the underlying loader build. The default QSSR VR profile targets
40 game frames and 60 stereo pairs per second. VIVR handles game timing independently of TV refresh.

### Building without the owner's local paths

`toolchain/` holds a reproducible local setup (tried on Linux with LLVM 23 as the host compiler; the module it builds
has the same layout and import tables as the one built with LLVM 18, and runs on the console):

```bash
bash toolchain/setup.sh                      # downloads the two payload SDKs, makes the AGC link stubs, builds ps5-native-tool
PS5SX2=/path/to/PS5SX2 bash toolchain/build-all.sh   # module + native/one/ps5-fg-tester.elf
```

`PS5SX2` is a checkout of the PS5SX2 repository (its `ps5/proto/native/tooling`, `ehframe.ld` and Vulkan headers are
used). `toolchain/env.sh` exports the same settings for running the individual scripts by hand. Without `~/rps5`,
`native/one/build.sh` uses `toolchain/ps5-payload-sdk` and the host's LLVM by itself.

To build only the loader, without the module toolchain, take the module out of an existing payload:

```bash
MODULE_FROM=/path/to/ps5-fg-tester.elf VARIANT=120 TESTER=1 bash native/one/build.sh
```

The module build (`build-m3b3c.sh` → `setup.sh` → `build-lsfg.sh`) links the driver from `$VK`. By default `$VK` is
the owner's local `~/drv-203/ps5vk-133r57b-dbg` if present, otherwise this repo's `driver/prebuilt`. Set `VK` to
point at a driver you built yourself.

## Firmware 13.60 (native, no backport)

`native/m2r/fw_profiles.h` has a 13.60 row (`want_mod_region` = 1). With it the payload makes, with the game stopped
at launch and only after the fingerprint check, the changes 13.60 needs (`native/one/checks.inc`); nothing has to be
patched on disk:

- **Renderer selection.** The Pro VR path uses PSSR exclusively and keeps the game's PSSR availability check and cached
  answer intact. The QSSR path normally clears both because VI queries PSSR before launch patches run.
  Base/Slim skips VIVR entirely when the QSSR module is missing.
- **TileHeap budget.** The starting target is 4700 MiB (`TILEHEAP_ORIG` minus `TILEHEAP_SHRINK`).
  Keeping PSSR reserves another 640 MiB by default, leaving 4060 MiB for TileHeap. QSSR has a separate
  headroom setting. The game first-fits ~13.4 of its 13.65 GiB of direct memory on Pro, so this is where the frame generation's 4
  display buffers, module region and ~1.25 GiB pool (stacked at the top, `native/m2r/reghook.c`) come from. The game
  allocates more after boot: leaving it 130 MiB or less stalls it at a black screen, hence `TOP_MARGIN` 256 MiB.
- **Second registration:** the game registers its display buffers twice (three times with HDR output); the hook
  appends ours to every registration of the same handle/set/start.
- **No hook2:** with the early placement the second-allocator hook is not armed (`got2` = 0).

For VR, leave external frame rate, resolution and code-cave patches off. QSSR manages its own
40 fps timing. An external frame rate patch can prevent a QSSR launch.

## Reproducing the 01.002.001 tables

The generated files are included. A normal build needs no game executable. To regenerate the
exact union of the previously verified VIVR and QSSR tables from a checkout with both Git blobs, run

```sh
python3 patches/make_xml.py --combine-verified patches/PPSA38500.xml native/one/game_patches.h
```

This checks the archived entries only. Supply the matching decrypted 01.002.001 executable as the
first argument in place of `--combine-verified` for any new or changed patch. See
[game patches](docs/game-patches.md#dev6-version-checks).

## Reproducing the 01.003.001 tables

These are included too. With your own decrypted 01.003.001 executable, run

```sh
python3 patches/make_xml_003.py --eboot <eboot of 01.003.001> patches/01.003.001/PPSA38500.xml native/one/game_patches_003.h
python3 native/tools/eboot_fingerprint.py --app 01.003.001 --elf <eboot of 01.003.001>
```

The first checks every original byte before it writes. Without `--eboot` it writes the same files unchecked. After a change to
`native/m2r/reghook.c` or `reg_shared.h`, run `bash native/m2r/build.sh` before the payload build.

## Rebuilding the driver

`driver/` is the full driver source. Compiling it into the archives needs its own tree (Mesa build system, the PS5
graphics compiler, SDK bits) which is large and not included; the prebuilt archives in `driver/prebuilt/` are there
so you can link the payload without that. If you want to rebuild the driver, start from `driver/Makefile` and the
Mesa-derived layout.

## Not included (and why)

- **The SDK / toolchain / Vulkan headers**: third-party or SDK material, not ours to ship.
- **`Lossless.dll`**: a paid app.
- **The full driver build tree** (~11 GB) and frame captures: too large and not needed to link the payload.
