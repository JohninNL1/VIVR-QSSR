# VIVR renderer selection

DEV.12 uses QSSR only on Base and Slim. PS5 Pro uses PSSR exclusively.
Firmware 13.60 and VI 01.002.001 or [01.003.001](vi-01.003.001.md) are required for VR
on either supported title ID. See [settings](SETTINGS.md#automatic-renderer).

**Use a matching launcher and module.** In earlier tests on a Base PS5 with PPSA38500
v01.002.001, the alpha.1 launcher required the Longshot package, which VI rejected with
`0x80020063`. Version 0.3.0 uses VI's SDK pair and a separate output scale.
Do not mix the v0.3.0 module with the alpha.1 launcher.

## DEV.7 rendering options

This section covers options added in v0.3.1-dev.7. Older DEV.7 measurements
below are from the earlier 0.3.0 series. No new hardware timings are available.

In **VR graphics**, choose **QSSR preset** to compare three 1440p scenes.
All three enable Enhanced, BLEND 60 and the 1440p stereo intermediate.
The preset leaves the other picture settings alone. The first launch
still uses AUTO at 40 game fps, with the original full context.

| Preset | Game input | Game fps target | INPUT working extent | Balanced mip bias target |
| --- | --- | --- | --- | --- |
| Performance | 1280 × 720 | 40 | 1280 × 720 | −1 |
| Balanced | 1600 × 900 | 40 | 1600 × 904 | −0.68 |
| Quality | 1984 × 1116 | 30 | 1984 × 1120 | −0.37 |

The bias targets follow log2(input width / output width). The existing
Balanced patch asks the game's sampler for the scale correction without
the additional level. Verify the actual bias in the worker log. The 1080p
target retains its previous path. 4K TEST still requires a 720p input.

**QSSR settings → QSSR work size** changes the context independently of
the input, output and eyes. FULL keeps the original module call. INPUT
rounds the internal extent up to multiples of eight. 1080P+ uses at
least 1920 × 1080. The dispatch still covers the exact game rectangle.
The kind 4 layout follows QSSR Bridge at c1bce81. A rejected requirements
query, unexpected alignment, multiple blocks or no saving selects FULL.
Creation or dispatch failure retains the existing VR shutdown policy.
The full 4K eye allocation reserve is intentionally retained before the
module reports requirements. Only a completed compact frame displays WORK
in the headset. Check the log for actual bytes and working dimensions.

**QSSR picture → Scene inputs → HYBRID** samples native colour and reversed
depth. It stages sanitized RG16F motion, preserving the early stereo snapshot.
It allocates 4 bytes per source pixel versus 16 for REVERSED and zero for
NATIVE, excluding shared scratch and fences. At 900p HYBRID saves 17,280,000
bytes of staging. Direct depth still relies on GTA's valid depth samples.
Scene and eye sharpening are independent. Compare scene 0/15 and eye
25/50 at fixed input before adding extra texture bias.

**Mask frames → BOTH** keeps GTA's mask-producing passes and QSSR colour.
GAME lets GTA alone resolve the first masked frame after an accepted
unmasked one. This can temporarily lose stereo motion and resets QSSR history.
Subsequent consecutive mask frames retain both paths. This does not implement
the Pro renderer's separate TAA2 layer. Earlier sampled sessions recorded
no mask frames, so leave BOTH selected unless specifically testing that path.

For acceptance compare Performance and Balanced at FULL first. Next vary
only work size, then only input staging. Hold HDR, eye scale, generation,
save and camera fixed. Check per-stage GPU times, actual stereo path, scene
completion, delivered pairs, early snapshots, map transitions and fine
edges in motion. Keep the existing 60-submission cadence. Stop at any
instability. No throughput gain or physical headset stability is implied.

## Release baseline

DEV.7 on 31 December 2026 held about 39.21 real fps in one measured interval with HDR and
generation OFF. The early motion and depth copy passed the frame checks. See
[the complete results](dev7-inputs.md) for what changed between the two read points.
The v0.3.0 default enables BLEND 60. Its on-console 60-pair target remains unverified.

## DEV.3 console comparison

On 31 December 2026, the same DEV.3 launcher ran three unattended 20-second
windows on a base PS5, firmware 13.60, PPSA38500 01.002.001. Each used HDR,
720p → 1440p, 1920 × 2160 per eye and 40 fps with BLEND 60. Collection began
after 15 seconds of warm-up following the first observed GPU and headset activity.
These were separate launches without camera or controller input. Scene content
was not locked. The test did not assess comfort, sharpness or ghosting.

| Path | Game fps | Input ms | QSSR ms | History ms | Stereo block ms | Flip ID gaps |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Control | 39.17 | 0.124 | 2.043 | Off | 3.10 | 73 / 1,223 (6.0%) |
| Enhanced, reversed depth | 38.33 | 0.1225 | 2.198 | 0.177 | 3.12 | 86 / 1,225 (7.0%) |
| Enhanced, native inputs | 38.81 | 0.048 | 2.195 | 0.178 | 3.11 | 302 / 1,173 (25.7%) |

Game rates use successive counter differences. The counters refresh periodically,
so the actual spans were 720 frames in 18.383 s, 840 in 21.915 s and 840 in
21.646 s respectively. GPU columns show median samples, with the stereo column
using the median of interval averages. A gap counts an ID between sampled
VideoOut flip arguments. Sampling can miss intermediate flips. Dividing gaps
by observed plus skipped IDs does not measure the percentage of visible drops.
The timing intervals covered 1,198, 1,174 and 1,135 dequeued pairs respectively
across 20, 20 and 19 intervals. Hmd2 catch-ups were 63, 63 and 0.

Each mode accepted 900 of 900 calls at the periodic report, with subsequent
GPU completions. All 780 sampled early copies per window were usable.
The enhanced paths logged flags 0xb and mip bias −1. Both copied map history
and skipped the original resolve. Native also skipped preparation and removed
14.0625 MiB of staging planes. Keep native optional pending repeated testing.
One window per mode does not establish a performance ranking or sustained 40→60.

**Exit warning.** The console remained reachable after the enhanced and native
runs. After the final Control run VI closed, then FTP, the control service and
ping stopped responding. The kernel trace ends with a one-second shell freeze
warning. No panic was captured. The same buffer-unregister return code
(0x80290009) also appeared on successful exits. The cause remains unknown.
Do not repeat automated exit tests until this is understood.

## Earlier console results, 2026-12-30

On a base PS5 with PS VR2 and HDR enabled, development build 3 loaded the VI package, created the
79,233,024-byte context and left a 176 MiB free extent for the headset. The game supplied a 1984 × 1116
scene and a 2560 × 1440 FP16 destination. The log showed 30 real plus 30 generated frames per second
with 120 Hz headset output. Of the first 5,400 apply calls, 5,220 used QSSR. The others kept TAA for
unrecognized commands. QSSR resumed automatically. The median of 62 GPU timestamp samples was
2.04 ms for reconstruction alone. The readback returned changing finite scene values.

The run also recorded late flips, queue holds and trims. The result demonstrates GPU execution.
It does not establish a stable frame rate in every scene, visual quality or a speedup over TAA.

**v0.3.0-dev.4, QSSR 40→120 at 900p → 1440p failed the headset test.** The player reported a blackout
followed by shaking. Keep 30→60 as the baseline. The 720p → 1080p option remains unverified.

The headset-paced 40 fps patch applied at all five sites. Motion and depth used 1600 × 900,
the resolve target was 2560 × 1440 and the seven eye slots each used 1920 × 2160 per eye.
The largest free extent after setup was 210 MiB. QSSR accepted its first 1,800 calls, and
GPU completion samples continued through 1,950. Median reconstruction time was 2.06 ms
across 66 samples, excluding input conversion and readback.

From the first-person transition to the first wheel/menu flag, the VR log recorded 654 blocks
and 1,959 dequeued pairs over 22 roughly one-second intervals. The headset reported 1,371 flips
and 1,292 intervals without a new flip, about 62 flips per second at 120 Hz. This works out to
about 29.5 real frames per second, or 33.9 ms per frame against a 25 ms target. Median VIVR
GPU block time was 7.83 ms. The display missed updates frequently even with no VR thread wake
over 2 ms late in those intervals. The log showed no headset restart, pose failure or submit
failure. These counters do not identify the cause of the blackout.

## Prepare the QSSR module

**Use your own trusted copy of `libScePsmlMfsr2b.prx`.** VIVR does not include
or download Sony's module. DEV.12 accepts a plain ELF or either plaintext FSELF
wrapper, including files with trailing padding. Encrypted, compressed, truncated
and incompatible inputs are rejected. The helper checks the eight required
exports and their addresses. This establishes interface compatibility only.
It cannot authenticate the file or establish that a different implementation
will render correctly. Do not install an unknown module.

**Use the [DEV.12 source archive](https://github.com/JohninNL1/VIVR-QSSR/archive/refs/tags/vr-v0.3.1-dev.12.zip)
with the DEV.12 launcher.** DEV.4 and earlier launchers still require the exact module
supported by that build. A working VI package from v0.3.0 through v0.3.1-dev.7
can stay installed.

### Prepare a copy on macOS or Linux

1. Open a terminal in the source checkout. Use Python 3.9 or later for inspection.
   Packaging also needs a C++20 compiler and zlib development headers. Xcode
   Command Line Tools supply these on macOS. On Debian or Ubuntu use `g++` and
   `zlib1g-dev`. No PS5 SDK or game executable is required.
2. Check the source file without writing a module. The example uses Downloads.

   ```bash
   module="$HOME/Downloads/libScePsmlMfsr2b.prx"
   python3 native/tools/prepare_qssr.py --check "$module"
   ```

3. If all eight exports match, build the VI copy, even if the input was already
   wrapped for another title. The check alone does not prepare an installable file.

   ```bash
   python3 native/tools/prepare_qssr.py "$module"
   ```

   The [helper](../native/tools/prepare_qssr.py) leaves the source untouched.
   It writes `dist/qssr-vi/data/vivr/libScePsmlMfsr2b.prx` and prints the full path.
   To keep a different existing output, add `--output-dir` with a separate directory.
   An identical result can be reused. Set `CXX` to select another compiler.
4. Close VI. Copy only the prepared output to `/data/vivr/libScePsmlMfsr2b.prx`
   on the PS5. VIVR runs inside VI and uses its own data directory. Leave the
   game installation alone. The console firmware and title restrictions still apply.
5. Start VI with PS VR2 connected, wait for the world and open **VR settings**.
   Confirm **QSSR active** and the expected resolutions. Check `/data/vivr/ps5-worker.txt`
   for advancing `QSSR: GPU completed` counts. Initialization alone is insufficient.

### How compatibility is checked

For plaintext FSELF files the helper uses the container's own segment table.
It recovers the version record after any alignment zeros and ignores trailing
padding. It accepts multiple library aliases for the same export only if their
addresses agree. A missing or moved function stops preparation and names the error.

The helper writes VI's SDK pair `0x10590001` and `0x07000038`, then repackages
the result and checks every program header and its bytes after extraction.
The standalone Longshot package returned `0x80020063` inside VI in the alpha.1
test. It can now be used as input to the helper. Do not install it directly.

On Base/Slim DEV.12 checks for the file and lets the system load it. Keep only the
helper's verified output on the console. If loading fails on DEV.12, VIVR leaves headset output off. The TV notification and VR settings show the error code when available. The worker
log records the stage and reason. A missing file has no loader error code.
If preparation fails, an older installed module is unaffected.

### DEV.5 offline compatibility results

The local samples below passed all eight export checks and a program-by-program
round trip. A second extraction with the native tool reproduced each normalized
ELF. The firmware labels identify the input files only. The VIVR launcher still
requires firmware 13.60 and VI version 01.002.001 or 01.003.001 for VR.

| Input | VI output | Console evidence |
| --- | --- | --- |
| Original dump, padded dump, FW12 from 13.60, Longshot package, existing VI package | Identical VI package | This module ran with earlier VIVR builds |
| FW12 and FW9–11 | Same output as each other | Offline only |
| FW7–8 | Distinct output | Offline only |
| FW4–6 | Distinct output | Offline only |

These are four different outputs in the same container format. No module
is distributed with VIVR. Keep a working VI copy before trying another revision.

## Switch profiles without reinstalling

These QSSR controls appear only on Base and Slim. On Pro use **Graphics → Render resolution** to adjust PSSR.
The clean-install default is **QSSR 40→60** with BLEND 60, 720p input and 1440p output. The older 40→120 experiment had a blackout followed by shaking.
Stop if output becomes unstable. The new options have only been tested offline.

1. Hold the touchpad for 0.6 seconds. In the headset choose **Graphics**.
   On the TV use **Game patches → VR settings → VR graphics**.
2. Open **QSSR settings**, then choose **Game FPS**, **Frame generation**,
   **Render resolution** and **QSSR target**. Close the menu to save.
3. Close the game normally. Once the launcher is armed again, relaunch with PS VR2 connected.
   The same launcher and QSSR module stay installed. Switch back the same way.
4. Put on PS VR2, sit upright and face forward. Hold Options for 0.6 seconds or press L1 + R1 + Triangle
   to recenter. A headset resting off to the side during setup can put the camera far from its intended position.

## Choose the rate and resolution

| Game FPS | Frame generation | Target | What the game supplies |
| --- | --- | --- | --- |
| 30 | OFF | 30→30 | One real stereo pair per game frame |
| 40 | OFF | 40→40 | One real stereo pair per game frame |
| 30 | BLEND 60 or WARP 60 | 30→60 | A midpoint followed by the real pair |
| 40 | BLEND 60 or WARP 60 | 40→60 | Three equally spaced samples per two game intervals |

At 40 fps a game interval lasts 25 ms. In every 50 ms, the generated views fall at 16.67 ms
and 33.33 ms, followed by a real view at 50 ms. This keeps 60 evenly spaced content times.
Showing every game endpoint plus an extra midpoint every other frame would make uneven steps.

PS VR2 uses the same half-rate configuration as Ghostlight. VIVR schedules 60 submissions each
second and the headset handles intervening 120 Hz panel refreshes. With generation OFF the same
pair and pose are resubmitted for unused slots. At 40→40 this means uneven holds on the 60 Hz
submission grid. Only 40 new pairs are drawn. A half-rate configuration failure stops VR output.
The TV stays at its own rate. Pro PSSR keeps the original VR scheduler.

AUTO gives 720p → 1440p at 40 and 1116p → 1440p at 30. A 1080p target accepts 720p or 900p input.
A 1440p target also accepts 1116p. UI and eye sizes are separate from these scene dimensions.
The [settings table](SETTINGS.md) lists persistence, conflict handling and defaults.
The legacy combined resolution file is ignored. The previous 40→120 profile value now selects
the 40 fps game cap. All options use one launcher. Only the next game launch picks up changes.

Frame generation OFF bypasses temporal scatter and colour synthesis while retaining stereo depth.
BLEND 60 is the default. WARP 60 is an experimental comparison. See
[the frame-generation analysis](frame-generation-comparison.md) for what each can and cannot fix.

The launcher contains no QSSR module. On Base/Slim, a missing module skips
VIVR before patches or VR startup. The launcher leaves unsupported releases
in 2D. A failed initialization or terminal renderer error disables VR and
reports the reason on TV. A late failure cannot undo already applied launch
patches. During menus and brief scene changes VI retains its own commands
when the renderer cannot safely replace a single frame.

Leave external FPS and forced TV output off. The 40 fps profile selects VI-Patch timing itself.
If the PS Patch System already forces 120 Hz TV output, the loader includes the matching lock.
If the 40 fps patch cannot be verified the module falls back to 30 game fps and preserves the
interpolation setting. External FPS patches can disable the experimental profile.
See [patch details](game-patches.md).

## 720p → 1440p picture controls

On PS5 the v0.3.1-dev.2 prerelease rejected the first automatic exposure command
and fell back to TAA. Select **FIXED** exposure for that build or use CONTROL.
DEV.3 recognizes the verified module's seven-word metering command at its measured
position. If a startup stream is still unrecognized, GTA renders that frame. The next
frame retries with fewer optional effects, preserving depth orientation. Check the
logged flags for reversed depth (1), scene metering (2) and sharpening (8).
A rejected minimal stream stops QSSR. The map copy validates the history views
independently because VI tiles them differently from the main scene.

The original 2x tests used 1280 × 720 → 2560 × 1440. DEV.7 extends the picture menu to the other 1440p inputs and 4K TEST. Use **Graphics → QSSR settings → QSSR picture**. Relaunch to apply.
CONTROL keeps the original sign, converted depth, fixed exposure, global eye sharpening
and original TAA preparation. ENHANCED defaults are in [Settings](SETTINGS.md).

* On the matching 01.002.001 dump, the TAA projection multiplies jitter by (+2, −2).
  The PSML projection uses (−2, +2) and passes the pixel sample through to dispatch.
  MATCH negates both components to preserve projection displacement. This comparison
  follows Clippy95/VI.QSSR at 17dc300. Check fine lines and slow pans in both modes.
* Linear scene colour keeps unit pre-exposure and motion stays in render pixels.
  AUTO requests QSSR scene measurement. REVERSED retains the original depth and sets
  the corresponding dispatch flag. LINEAR converts to near-zero. A positive scene
  sharpness requests the optional QSSR pass. Eye sharpness applies only after the
  GPU completion check succeeds. The enhanced defaults should report flags 0xb.
* NATIVE is opt-in. It sends the original colour, motion and depth descriptors to QSSR
  and removes 14.0625 MiB of staging planes. It retains the early stereo snapshot and
  GPU checks. Native motion bypasses the staging shader's invalid-vector cleanup.
  Only the recognized two-grid DEV.7 stream with matched release/wait pairs can
  skip preparation. Check the actual skip counter. A rejected layout stays on TAA.
* GTA retains auxiliary views. In BOTH mode a mask request with both handles keeps both original
  passes before QSSR so GTA produces its own masks. Missing handles leave TAA in charge.
  An eligible map history update copies resolved FP16 into the current history UAV
  without changing the selectors. If the pair cannot be verified, keep GTA's own work.
  Map copies have separate GPU timestamps and may cost more than the saved preparation.

For the next PS5 session keep both sizes, eye scale, HDR, save and time of day fixed.
Start with 40 fps and generation OFF. Compare CONTROL and ENHANCED, then NATIVE.
Check `/data/vivr/ps5-worker.txt` for advancing completions, `QSSR picture`, actual bias,
history time, retained TAA and skipped preparation. Check `/data/vivr/ps5-vr.txt`
for delivered pairs, holds and missed flips. After a map open/close and a camera cut,
look for stale frames. Compare slow daylight pans, vegetation, fine wires and night
lights before enabling BLEND 60. Use 20-second windows with no banners or menus for
at least six seconds beforehand. Stop immediately for instability or blackout.
The earlier DEV.7 results used a different renderer and frame generation was off.

## Experimental 720p → 4K

This option is in the v0.3.1 development build. The published v0.3.0 launcher does not include it.
Choose **Graphics → QSSR settings → QSSR target → 4K TEST** and restart VI. AUTO and 720P
use a 1280 × 720 scene, motion and depth. Selecting the target with a higher render setting
changes that setting to 720P. The game resolves into 3840 × 2160 before post-processing.
The eye resolution remains separate. Enlarged eye buffers may be stepped down for the memory budget.

For a matched comparison, keep 720P explicit, keep the same frame-generation and stereo path
settings, and compare the same view at 1440P and 4K TEST. Start with generation OFF to isolate
the change. Check `/data/vivr/ps5-worker.txt` for `scene 1280x720 to 3840x2160`,
`160x90` then `480x270`, accepted QSSR calls and advancing GPU completions.
A 4K selection alone does not establish that QSSR ran. Compare game FPS, pair counts, missed
flips and holds. Return to 1440P and relaunch if performance suffers.

A 4K scene has 2.25 times as many output pixels as 1440p. A separate base PS5 QSSR probe on
2026-12-30 measured 4.20 ms at 1080p → 4K and 1.93 ms at 960p → 1440p. Those figures are
for different inputs outside VI. VIVR at 720p → 1440p averaged 39.21 game fps in the
[DEV.7 control](dev7-inputs.md). No measurement establishes spare time for 4K within 25 ms.

The same probe reported a 162.56 MiB context at 4K, 87 MiB more than 1440p. With the
DEV.7 control's 260 MiB free after setup, this would leave about 173 MiB if all other costs
stayed equal. The 160 MiB headset reserve still applies. The 4K path verifies the matching
launch patch, exact context requirement, free memory and live texture/grid sizes. If these
checks fail VR stays off. That does not lower the game's allocated scene resolution.
4K quality, performance and stability in VI are unverified.

## Stereo paths

With generation enabled, the menu shows **Stereo path** for 1440p and 4K at either game rate. **Stereo path → 4K** controls the intermediate colour
image, independently of **QSSR target → 4K TEST**.
The loader verifies the game build and the module checks the current launch and timing patch.

| Selection | Generated views |
| --- | --- |
| 4K | Full 3840 × 2160 colour followed by the stereo warp |
| 1440P (default) | 2560 × 1440 active region inside existing 4K allocations |
| DIRECT | Resolve colour while projecting each eye, without a generated colour surface |

The intermediate paths reuse the existing 4K allocations so the TV path can resume. DIRECT keeps
motion preparation, the active scatter field, depth, visibility marks and HUD detection. It moves colour
interpolation into the stereo warp. For generated views it uses bilinear sampling with depth rejection,
skips separate sharpening and uses a single background sample for uncovered regions. Check for
shimmer, edge trails, HUD stability and differences between eyes. The real pair keeps its usual filters.
If DIRECT pipeline creation fails the module tries 1440P, then 4K. A different live motion size
uses full-size generation. Only full 4K intermediates may be presented on the TV.

Check `/data/vivr/ps5-worker.txt` for the actual path and QSSR GPU completions and
`/data/vivr/ps5-vr.txt` for headset flips, holds, catch-ups and GPU times.
In DIRECT, the resolves counter includes the HUD and camera metadata dispatch. Temporal colour
work appears in warp. Compare full blocks and delivered flips at the same location.
On 2026-12-30 the compiled shaders ran on an Apple M4 Pro with MoltenVK.
Synthetic frames checked the colours at one third and two thirds, independent occlusion keys,
eye guard bands, a camera cut and missing motion history. A moving edge with four pixels
of disparity landed at x=38/34 and then 36/32 in the left/right 64 × 32 test views
in both SDR and packed HDR, with both new paths. These checks cover shader math.
PS5 compilation at run time, QSSR dispatch, visual stability and frame times remain unverified
for this mode. The cause of the v0.3.0-dev.4 blackout is still unknown.

## What runs

MOTION provides motion and depth for the headset. FSR 3.1 frame interpolation is a TV option.
Pro presets and live PSSR controls are available on the Pro PSSR path. The experimental profiles use six
eye slots and size depth history to the render input. The TV receives real frames by default. DEV.4 can reuse black display buffers during stereo instead.
The default eye scale is 1.0. Remove custom eye scale settings for a matched comparison.

### What the executable establishes

The supplied 01.002.001 dump has SHA-256
`02f33b9f5c72b8e2e43ee32e5d44c358b5b3dda278563e11cf135da44c978f6a`.
All six VIVR fingerprint regions match, combined FNV-1a `0x7fa4caf7e90ffc0a`.
The loader additionally checks the full apply function, jitter code and dispatch helper for QSSR.
Addresses below are executable virtual addresses before adding the load base.

* Fallback apply at `0x62eae60` copies 176 bytes of input and obtains the render context from thread-local storage.
  Motion, depth and scene color come from input offsets `0x28`, `0x08` and `0x00`. The two floats at
  self offset `0xf8` come from the active jitter entry at apply offset `0x20f`. They precede projection scaling.
* The calls at apply offsets `0xc01`, `0x17e9` and optionally `0x1bee` use the helper at `0x920b80`.
  The first uses dimensions at `0x44/0x48`. The latter two use `0x4c/0x50`. Each rounds up to groups of eight.
  In CONTROL only the second dispatch is replaced. Input preparation, the optional follow-up and CPU bookkeeping remain.
* Apply loads the output view from self offset `0x60` at `+0xd0d`, binds it through the slot at `0x35a`
  and may swap output sets at `+0x1c4e`. It returns 56 bytes of resource references. The integration snapshots
  the primary pair before the swap and checks that the sampled and writable views identify the same surface.

### What the native path does

The render hook checks the actual view formats, dimensions, command segment, dispatch grids and space.
The worker prepares the conversion pipelines and private descriptor tables in advance. In CONTROL the GPU reads
the game's color, motion towards the previous frame in render pixels and reversed depth. It converts
depth to near zero and supplies single-level linear RGBA16F, RG16F and R32F planes to Mfsr2b.
The scene target is 2560 × 1440, 1920 × 1080 or experimental 3840 × 2160.
QSSR writes directly into the game's uncompressed scene target before later effects and HUD composition.
HYBRID stages only motion, NATIVE stages none, and the other modes stage motion, depth and input color. This avoids a separate 28.125 MiB output allocation at 1440p.
The second shader samples the scene target to confirm GPU completion.
VIVR also stores the original reversed-Z depth and motion before the game can reuse the images.
Each accepted dispatch labels the snapshot with the expected game frame. MOTION checks that
label, size, duplicate status and field validity before using it. See [input diagnostics](dev7-inputs.md).
The VR settings page reports active QSSR only after a completed GPU sample. An initialization
failure or sustained fallback triggers a headset warning.

On a matched frame the render hook reserves contiguous command space in the same segment.
It leaves original inline data at its original addresses, emits the conversion and QSSR commands,
replays shader state and keeps the remaining operations. A single NOP skips the superseded dispatch
and old suffix. The eight slots each have a completion fence. GPU timestamps measure the input,
module and readback steps. Hmd2 retains a 160 MiB reserve. No independent submit or queue idle is needed.

After a replacement, VI receives a private copy of its inputs with history reset for its next
recording, so a fallback frame can run without stale TAA history. QSSR tracks its own history and
resets after cuts, gaps and fallback. The implementation assumes linear scene color with unit
pre-exposure with the game’s own render target. Validate brightness, temporal stability, HDR and post effects
on hardware. The executable alone cannot establish the live resource descriptors or the emitted packets.

## Repeat the hardware comparison

Use the normal VIVR installation on a known supported system. Deploy only while the game is closed,
allowing at least 20 seconds after exit. Keep each measurement window to 20 seconds. Repeat each
condition from the same save and position, with identical output settings and no menu or message
visible for at least six seconds before measuring. Enable `/data/vivr/ps5-fg-vr-timing` for the windows.

1. Confirm a missing module leaves the Base game in 2D, then restore it before VR tests. Check stationary, slow head pan and driving with
   HUD visible. Compare dropped pairs, unexpected holds, catch-ups and game overruns.
2. Repeat in QSSR 30→60. In `/data/vivr/ps5-fg-loader.txt` confirm VR and the 1116p patch.
   In `/data/vivr/ps5-worker.txt` look for `QSSR: ready`, `native TAA resolve replaced` and `GPU completed`
   with advancing counts and finite center samples. Check the ratio of accepted to attempted frames.
   A recorded command alone cannot confirm output. The first GPU reading requires reuse of a slot.
3. In `/data/vivr/ps5-vr.txt` look for successful half-rate setup, 60 submissions per second,
   unique dequeues and planned holds. In `/data/vivr/ps5-worker.txt` check the QSSR inputs diagnostic.
   Enable `/data/vivr/ps5-fg-vr-timing` before launch for the comparison.
4. Hold render and target sizes fixed. Compare OFF, BLEND 60 and WARP 60 at the same game rate.
   Change game rate separately. Check real frame times against 25 ms at 40 fps or 33.33 ms at 30 fps.
   Record dropped pairs and camera motion alongside visible artifacts. The v0.3.0-dev.4 instability is unresolved.
5. Check the TV-only failure message and confirm a normal relaunch with a valid module.

If the worker reports a layout mismatch, retain its input formats, target size, packet sequence and grid
counts. The existing command capture can record an unmodified apply for comparison. Keep it off during
measurements because QSSR deliberately yields while that capture is armed.

## Exit timing follow-up on 31 December 2026

The original resident waited only two seconds after VI disappeared, independent
of the host's 25-second wait before checking connectivity. The failed Control
trace reached the next loader process start but did not show its first startup
message. The close event and the nonzero unregister result also occurred on
successful exits. No kernel panic was captured.

The exit test used the unchanged DEV.3 game payload and a launcher that waits
30 seconds before checking for another foreground title and rearming. Three
successive Control sessions stayed reachable through the 55-second observation
window. The new loader entered its normal waiting state each time. The third
exit reproduced the A53MM slow command warning during process suspension
and still recovered. That warning predates the new loader and does not by
itself predict a disconnect. The delay is a mitigation under test. These
runs do not establish which component caused the earlier disconnects.

The first run included headset mount changes and menu activity. The two
subsequent runs logged unmounted status, successful VR initialization,
1920 × 2160 images per eye and first-person camera mode 2 before measurement.
They both recorded 39.98 game fps. The last run captured a first-person
waterfront view from the TV source after measurement. Without eye tracking,
the foveation centre falls back to the middle. These measurements verify
rendering and submissions only. They cannot verify lit panels, worn-headset
performance, perceived stereo or comfort.

## DEV.4 TV picture and presentation cost

On a base PS5 on 31 December 2026, two Enhanced sessions used HDR, BLEND 60,
720p → 1440p and a 40 fps game cap. Four 20-second windows per session
followed a settling period after each setting change. The second session
reversed the order. The game counters refresh periodically, so their spans
differ slightly from the host windows.

| TV picture | Per-window game fps in session order | Pooled game fps | Presentation thread per real frame |
| --- | --- | ---: | ---: |
| ON | 39.95, 34.66, 38.42, 38.28 | 37.81 | 5.376 ms |
| OFF | 38.82, 38.77, 39.96, 35.58 | 38.30 | 0.057 ms |

OFF avoids a host read and write of 33,423,360 bytes each per real frame.
At 40 fps that is 2.67 GB/s of nominal copy traffic. This is arithmetic,
not a hardware bandwidth measurement. Presentation overlaps the GPU.
Timing includes presentation and any waits, not just memory operations.
All three complete OFF copy-counter windows had zero normal copies and
continued submitting TV flips. The first OFF starting sample was truncated
after the frame and timing fields, so it contributes no copy-count data.

QSSR completions advanced and all sampled camera modes were first person.
The headset initially reported unmounted. This tests stereo rendering and
submission. It does not establish panel visibility, active eye tracking,
comfort or the appearance at the lenses. The scene changed over time and the
last window was slowest in both sessions. There is no consistent fps gain.
Use OFF if nobody needs the TV image. The default is ON.

Both DEV.4 sessions also passed the 55-second exit observation, bringing
the delayed total to five. Both reproduced the slow A53MM suspension warning
and subsequently started the next loader. The immediate cause of the earlier
disconnects remains unknown. No stability claim is implied for repeated use.
