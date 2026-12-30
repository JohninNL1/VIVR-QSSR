# Base PS5 VR profiles

Experimental, for PPSA38500 v01.002.001 on 13.60. No on-console VIVR performance or image quality result yet.
The Longshot 4K scene measured 13.3 ms with QSSR and 18.8 ms with FSR 4. VI has a different baseline.
Both QSSR profiles target the main TAA resolve before post-processing. Compare 60 FPS with QSSR 30→60
to isolate reconstruction, then compare the two QSSR profiles for pacing.

## Switch profiles without reinstalling

Install the owner-supplied module once and send the resident launcher once per boot. The public release
contains the launcher and VR setup tool only. A clean install starts on STOCK. Choose QSSR 30→60
for the initial comparison. Updating the launcher preserves your saved choice.

1. Hold the touchpad for 0.6 seconds. In the headset choose **Graphics → VR profile**. On the TV use
   **Game patches → VR settings → VR graphics → VR profile**.
2. Select **QSSR 30→60** or **QSSR 40→120** with left/right. Close the menu and let the setting save.
3. Close the game normally. Once the launcher is armed again, relaunch with PS VR2 connected.
   The same launcher and QSSR module stay installed. Switch back the same way.

The row sets the next launch. The setting is a single digit in `/data/vivr/ps5-fg-vr-profile`.
The loader records its decision for this process in `/data/vivr/ps5-fg-vr-launch.txt`.

| Profile | Value | Scene | Game and headset |
| --- | --- | --- | --- |
| STOCK | absent or 0 | Existing VR selection, 1116p by default | Default 30 → 90 |
| 60 FPS | 1 | 1280 × 720 | 30 → 60, each pair held for two 120 Hz refreshes |
| QSSR 30→60 | 2 | 1280 × 720 | Same cadence, QSSR in the game's scene pass |
| QSSR 40→120 | 3 | 1280 × 720 | 40 real and 80 generated, one new pair per 120 Hz refresh |

Both QSSR profiles need the owner's **already staged Longshot** module at `/data/vivr/libScePsmlMfsr2b.prx`.
The loader-ready file is 930,266 bytes, SHA-256
`1dbcd69a92d604a632d6f0cfa05f00b6e80ff928881efa025560ee02f704d06c`.
The launcher contains no copy. The VIVR module checks size and hash before loading. A missing or
incompatible file, loader refusal, insufficient memory or rejected dispatch leaves the selected cadence
using VI's TAA. An unsupported command layout leaves the original dispatch in place. The profile row shows
the selection. Check the worker log for actual use. Return to STOCK to stop requesting QSSR.

Leave external FPS options and forced TV output off. The 40→120 profile selects VI-Patch's
frame-time changes and 40 fps setters itself. Its normal path needs only a 120 Hz **headset**.
If PS Patch System is already configured to force the TV to 120 Hz, VIVR includes VI-Patch's TV
lock as well. See [patch details](game-patches.md). An external FPS entry disables the experimental
profile at launch. Missing 40 fps patch confirmation downgrades the headset to QSSR 30→60.
A mismatch in the TAA code check selects plain 60 FPS.

The headset uses its own 120 Hz mode. VIVR already has the same 720p and 1080p resolution writes as
VI-Patch. Let VIVR set 720p. Avoid the exact 1080p **scene** size because the HUD can overwrite motion
vectors there. See [the motion capture findings](upstream-v09-frame-time.md). The QSSR **output** has
its own allocation and cannot alias the game's HUD through that resolution patch.

## What runs

MOTION remains the VR frame generator. FSR 3.1 frame interpolation is a TV option. PS5 Pro keeps PSSR.
The loader gates profile selection by its firmware reading, model and VR launch. All profiles
keep the usual Hmd2 presence check and per-refresh reprojection. The 60 fps modes use six eye slots.
40→120 uses seven slots for three-pair blocks, with 720p depth history to leave room for QSSR.
The TV still receives a copy of the real frames. It shares the scene render with the headset. The default eye scale is 1.0. Remove custom eye scale settings for a matched comparison.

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
  Only the second dispatch is replaced. Input preparation, the optional follow-up and CPU bookkeeping remain.
* Apply loads the output view from self offset `0x60` at `+0xd0d`, binds it through the slot at `0x35a`
  and may swap output sets at `+0x1c4e`. It returns 56 bytes of resource references. The integration snapshots
  the primary pair before the swap and checks that the sampled and writable views identify the same surface.

### What the native path does

The render hook checks the actual view formats, dimensions, command segment, dispatch grids and space.
The worker prepares the conversion pipelines and private descriptor tables in advance. The GPU reads
the game's color, motion towards the previous frame in render pixels and reversed depth. It converts
depth to near zero and supplies single-level linear RGBA16F, RG16F and R32F planes to Mfsr2b.
QSSR reconstructs 1920 × 1080. A filtered expansion fills VI's 3840 × 2160 scene target before
later effects and HUD composition. The 1080p intermediate limits memory use. This is not a 4K QSSR dispatch.

On a matched frame the render hook reserves contiguous command space in the same segment.
It leaves original inline data at its original addresses, emits the conversion and QSSR commands,
replays shader state and keeps the remaining operations. A single NOP skips the superseded dispatch
and old suffix. The eight slots each have a completion fence. GPU timestamps measure the input,
module and output steps. Hmd2 retains a 160 MiB reserve. No independent submit or queue idle is needed.

After a replacement, VI receives a private copy of its inputs with history reset for its next
recording, so a fallback frame can run without stale TAA history. QSSR tracks its own history and
resets after cuts, gaps and fallback. The implementation assumes linear scene color with unit
pre-exposure and opaque output alpha. Validate brightness, temporal stability, HDR and post effects
on hardware. The executable alone cannot establish the live resource descriptors or the emitted packets.

## Hardware acceptance still required

Use the normal VIVR installation on a known supported system. Deploy only while the game is closed,
allowing at least 20 seconds after exit. Keep each measurement window to 20 seconds. Repeat each
condition from the same save and position, with identical output settings and no menu or message
visible for at least six seconds before measuring. Enable `/data/vivr/ps5-fg-vr-timing` for the windows.

1. Establish STOCK, then 60 FPS without the module. Check stationary, slow head pan and driving with
   HUD visible. Compare dropped pairs, unexpected holds, catch-ups and game overruns.
2. Repeat in QSSR 30→60. In `/data/vivr/ps5-fg-loader.txt` confirm VR and the 720p patch.
   In `/data/vivr/ps5-worker.txt` look for `QSSR: ready`, `native TAA resolve replaced` and `GPU completed`
   with advancing counts and finite center samples. Check the ratio of accepted to attempted frames.
   A recorded command alone cannot confirm output. The first GPU reading requires reuse of a slot.
3. In `/data/vivr/ps5-vr.txt` check successful 120 Hz configuration and a 30 fps game cap. Compare
   the 60 fps dequeue and planned repeat counts over whole seconds with successful flips. Aim for
   60 new pairs and 60 deliberate repeats per second. Inspect QSSR input, module and output times
   together with total block and game time. Check HUD, abrupt cuts, pause/resume, HDR and head turns.
4. Select QSSR 40→120 in the same menu and relaunch. Check for the applied VR 40 FPS patch in
   `/data/vivr/ps5-fg-loader.txt`, a 40 fps game cap, 120 new pairs and zero planned repeats per second.
   Compare game speed, hand-in delays, holds, catch-ups and visual quality at the same locations.
   The entire real-frame cycle must fit 25 ms. If it cannot, select QSSR 30→60 and relaunch.
5. Check missing-module fallback, then restore STOCK and verify ordinary VR and a flat launch.

If the worker reports a layout mismatch, retain its input formats, target size, packet sequence and grid
counts. The existing command capture can record an unmodified apply for comparison. Keep it off during
measurements because QSSR deliberately yields while that capture is armed.
