# VIVR DEV.7 | Motion, depth and frame generation

## Decision

Keep BLEND as the default. Use generation OFF for the control. WARP remains an experiment.
DEV.7 protects the original game inputs. The optical-flow and neural confidence experiments
remain offline. No console test has established a cause of the earlier blackout or shaking.

The pre-DEV.7 console log showed 10-bit HDR, a 1984 × 1116 motion grid and 2560 × 1440 QSSR.
At the last periodic acceptance report it had accepted 18,900 of 18,900 recorded calls.
A later GPU completion sample reached 19,710. The legacy PSSR-specific snapshot reported
that it did not hook. These are execution counters. There was no paired calibration capture
or early/late motion measurement in the available logs. Neither corruption nor its absence
can be inferred from those counters.

## Base PS5 hardware result, 31 December 2026

DEV.7 ran on firmware 13.60 with HDR, 720p → 1440p QSSR, 1920 × 2160 per eye and 40→40.
The headset accepted half-rate output. The timed capture ran without a wearer. Afterward
the player reported better comfort and significantly less ghosting inside PS VR2 at night.
Daylight and the release default of 40→60 BLEND still need a matched comparison.

| Measurement | Result |
| --- | ---: |
| Real game rate over 82.609 seconds | 39.21 fps |
| Median sampled QSSR time | 2.05 ms |
| Median interval-average stereo block time | 1.85 ms |
| Usable early copies | 3,870 of 3,870 |
| Sampled motion matches | 247,680 of 247,680 |
| Sampled depth differences | 6,694 of 247,680 (2.70%) |

All 129 windows passed the frame and input checks. There were no damaged or unmatched
blocks, duplicate tags or detected overlaps. The 54 consecutive windows with depth differences
peaked at 9.11% unequal samples in one window. The probe counts exact mismatches after conversion.
It does not measure their magnitude, diagnose their cause or establish that they were visible.
The sample found no evidence of late motion-vector corruption in this run.

## Why preserve inputs

[Darkatek7's v1.4.0 development notes](https://github.com/Darkatek7/ps5-fsr-framegen/blob/v1.4.0/CLAUDE.md)
describe an HDR test where the descriptor still identified the expected motion image but the
backing memory had been reused by presentation. SDR behaved differently. That was another
configuration. It motivates measuring lifetime in this build. Their
[validity check](https://github.com/Darkatek7/ps5-fsr-framegen/blob/v1.4.0/tools/fsr/mv_check.comp)
also distinguishes a no-motion marker from implausible vectors. Related work is credited there
to arctco and ps5-mvfg. The release's HUD and edge corrections are described at
https://github.com/Darkatek7/ps5-fsr-framegen/releases/tag/v1.4.0.

A visibility mask can help decide which colour sample to trust at an occlusion.
It cannot recover a motion field that is already overwritten. The HUD needs separate
coverage from both frames. A screen-stationary label over a moving vehicle is an example
where an image match gives a plausible but incorrect world vector. Per-frame HUD masks,
vehicle-specific adjustments and adaptive scheduling from Darkatek7 are not in DEV.7.

## What changed in the launcher

1. The render callback accepts one descriptor publisher at a time. An overlapping invocation
   follows the game's original path without replacing the in-flight inputs. Timing includes
   an overlap counter. This does not establish that the game invokes the callback concurrently.
2. At QSSR input conversion, store half-float XY motion and the original float depth side by side.
   The depth copy precedes the conversion to 1 − z used by QSSR. Far geometry retains its precision.
   The temporary store uses the existing scatter-key allocation between dispatches. Each sample
   needs eight bytes. The 2560 × 1440 capacity covers all supported inputs. This avoids an additional
   full-size allocation but still adds GPU traffic.
3. Frame identity is the flip sequence observed at recording plus one, matching the existing
   one-block delay. A private cache line per command slot carries this tag, reset state,
   invalid count and subsequent RGB completion proof. MOTION checks the expected frame and
   dimensions before copying into its three-frame history. The next preparation pass clears
   the scatter keys. A missed or duplicate frame cannot simply advance a separate counter.
4. Sample one point per 8 × 8 region during conversion. Treat invalid depth, non-finite motion
   or length above 4000 render pixels as suspect. The game's exact (−10000, −10000) marker
   becomes zero motion and does not count as damage. At least one bad sample per 900 sampled
   points, rounded up, rejects interpolation for the field. This threshold is provisional.
   The test rejects 16 bad samples at 1280 × 720, for example.
5. When either endpoint is rejected, both the intermediate and direct colour paths choose the
   current real image. A missing or mismatched early snapshot supplies zero motion and depth.
   A matched but damaged field retains sanitized depth and discards motion. This can temporarily
   reduce stereo depth. The check is armed after QSSR preparation succeeds. If the module never
   starts, ordinary TAA still uses the legacy snapshot path. A terminal failure after arming keeps
   the guard enabled. Neither standalone FSR 3 nor a learned generator is enabled in the headset.

### How to read the hardware capture

With `/data/vivr/ps5-fg-vr-timing` present before launch, read the `QSSR inputs` lines in
`/data/vivr/ps5-worker.txt`. Each window contains 30 recorded stereo blocks. A matched block
contributes 64 probe points. Unmatched blocks are excluded from the late-versus-early denominator.

| Counter | Interpretation |
| --- | --- |
| Early usable, damaged and unmatched | Check that sequence alignment is stable before interpreting image comparisons. Repeated unmatched blocks require investigation of scheduling or fallback. |
| Duplicate | Subset of unmatched. Multiple resolves claimed the same game frame. |
| Depth and motion match | Count of identical samples in QSSR and later reads after applying the same encoding. Check each against the actual number of probes. |
| Moving and non-sky | A stationary image or empty sky is weak evidence. |
| Invalid | Implausible samples in the late field. Distinct from the early validity gate. |
| Overlapping calls | Cumulative re-entries that used the game fallback. |

Compare the same route and settings under console HDR and SDR, first with generation OFF.
Verify camera timing, especially after menus, cuts and Focus. Hold render input and output
constant before comparing generation modes. Capture pair delivery, unexpected holds, and GPU
block time as well as late mismatches. Stop at any blackout or shaking. A mismatch can indicate
a frame-order error or resource reuse. Equal probes cannot verify all pixels or confirm
scene-colour alignment, TAA2 correctness, jitter or complete history continuity.

## Offline GPU findings

On an Apple M4 Pro with MoltenVK, the compiled QSSR conversion and MOTION snapshot shaders
ran in sequence with controlled writes between them. The proprietary QSSR network and PS5
driver were outside this test. All 1280 × 720 preserved values matched the intended source
on usable frames, including a reversed-Z sample of 0.000001 and command-slot wraparound.
Deliberately replacing both late surfaces changed the two diagnostic counts from 64/64 to
0/64, while the history still contained the early inputs. Separate motion-only and depth-only
changes affected only the corresponding count. Missing, duplicate, wrong-size and damaged
fields were rejected. A cut, no-motion marker, diagnostics disabled and invalid current or
previous endpoints were checked separately.

### Controlled resolve comparison

Lower mean absolute error is better. Units are 8-bit-equivalent intensity steps. Each entry
averages a central 512 × 256 crop at one third, one half and two thirds of the interval.
The input images were the same 3840 × 2160 synthetic frames. A translation of 24 display
pixels was simulated, with 1280 × 720 motion/depth and a constant 20 m surface.
The missing-motion cases used a 12-pixel vector. HDR used packed 10-bit values.
The overlay was a stationary 180 × 180 square over motion. No HUD mask was supplied.

| Case | MOTION blend | WARP | Selective + MOTION | FSR 3 without flow | FSR 3 with flow |
| --- | ---: | ---: | ---: | ---: | ---: |
| Correct motion, SDR texture | 1.95 | 0.00 | 1.95 | 0.00 | 0.00 |
| Correct motion, packed HDR texture | 1.24 | 0.00 | 1.24 | 0.00 | 0.00 |
| Half motion, SDR texture | 34.57 | 33.83 | 1.98 | 31.53 | 11.55 |
| Half motion, hard edge | 2.06 | 2.23 | 0.00 | 1.73 | 1.48 |
| Linear fade | 0.00 | 72.00 | 0.00 | 56.00 | 56.00 |
| Stationary overlay | 3.22 | 3.81 | 3.21 | 1.39 | 1.39 |

The FSR columns use VIVR's adapted FSR 3.1 resolve shaders with prepared equivalent depth
and game fields. The flow column uses the adapted luma and single-level search shaders at
480 × 270 with a 60 × 34 flow grid. The search result goes directly into the resolve.
This isolates the resolve and excludes full multilevel prediction, filtering, scatter,
presentation, VR and game captures. It is not a full SDK or Darkatek7 benchmark.

The offline selective shader evaluates the agreement of aligned endpoints and searches only
ambiguous tiles with consistent depth and motion. It reuses the same correction for both eyes.
Correct vectors triggered no searches. On the half-motion texture 39,861 of 43,200 tile-time
combinations triggered corrections. A fade triggered 40,248 searches but no corrections.
The last case is a performance warning. Add a frame-wide change detector and budget before
attempting a runtime version. The prototype does not implement head transform compensation
or HUD masks. The small test favours translations inside the search window.

## Redstone and the independent confidence experiment

I inspected the complete [AMD SDK tree at commit 7539ae8](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/tree/7539ae8b6568ad29ed78a753404351daf3b5cca7/Kits/FidelityFX/framegeneration).
The framegeneration directory has 89 FSR 3 files, seven public include files and one internal
header. The signed binary directory includes Windows DX12 and Vulkan frame-generation providers.
I found no corresponding standalone FSR 4 ML shader source or trained model in that tree.
[AMD's description](https://gpuopen.com/learn/amd-fsr-redstone-developers-neural-rendering/)
combines learned motion and appearance with motion-vector reprojection. The
[4.0.2 integration manual](https://gpuopen.com/manuals/fsr_sdk/techniques/frame-interpolation-ml/)
specifies camera data, Windows 11 and an RX 9000-series or newer GPU. Vulkan support alone
does not establish PS5 support. The
[analytical algorithm](https://gpuopen.com/manuals/fidelityfx_sdk/techniques/frame-interpolation/)
is a useful source for visibility masks and comparing competing motion estimates.

The separate research model has six input features, eight ReLU units and one logistic output,
65 parameters total. It predicts whether to accept a correction. It does not generate pixels.
Training used 10,727 eligible patches from 18,000 synthetic 1D strips, with two held-out sets
of 6,000 each. The second set had smoother textures. The comparison used an independent
NumPy implementation of the decision problem, separate from the 2D GPU figures above.
A harmful correction increases normalized absolute error by more than 0.01.
The tuned rule was selected by training-set mean error alone.

| Selector | Held-out error / harmful | Smoother textures error / harmful |
| --- | ---: | ---: |
| No correction | 29.19 / 0 | 24.93 / 0 |
| Conservative rule | 16.34 / 0 | 13.79 / 2 |
| Tuned rule | 12.03 / 148 | 9.57 / 195 |
| Learned, probability ≥ 0.5 | 12.07 / 70 | 9.53 / 88 |
| Learned, probability ≥ 0.8 | 12.31 / 32 | 10.00 / 28 |

The 0.5 model reduced harmful choices relative to the tuned rule at almost the same mean error.
The conservative rule caused fewer regressions than either. This small experiment cannot
establish a winning method on actual game footage. Keep all research paths offline until
paired inputs, both eye views and target GPU timings can be evaluated.
