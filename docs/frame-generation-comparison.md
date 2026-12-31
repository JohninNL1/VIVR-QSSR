# Frame generation on base PS5 with PS VR2

**[DEV.7 follow-up](dev7-inputs.md)** covers the early snapshot, GPU comparisons with the
adapted FSR 3 resolve and the research prototypes. The measurements below describe DEV.6.

## Recommendation for DEV.6

Start with **generation OFF** to measure ghosting. At a fixed game rate, compare **BLEND 60**
and **WARP 60** in the same scene. BLEND remains the default. Neither method wins every case.
A clean image with OFF and trails with BLEND points toward interpolation. Trails that remain
with OFF could originate in the game, temporal reconstruction, stereo, tracking or display cadence.
A static screenshot cannot resolve a headset pacing problem.

The strongest candidate for a subsequent quality improvement is **selective blending**.
Use both frames where the projected surfaces agree in depth, movement and colour. At
occlusions choose a single visible source. Reserve optical flow for unreliable vectors or
screen-space effects, and handle HUD separately. This is a research recommendation.
DEV.6 exposes the two approaches for comparison and does not claim a new hybrid is validated.

## What was measured

On the base PS5, v0.3.0-dev.4 at 900p → 1440p with two generated pairs per game frame missed
the 25 ms target. The measured first-person cycle was about 33.9 ms. Across the 22 timing
intervals the medians were 3.44 ms for MOTION from snapshot through resolves, 4.18 ms
for stereo marks and warps and 0.19 ms for copy-in. The median whole block was 7.83 ms.
Medians need not add. Replacing MOTION alone cannot recover the whole measured deficit
at those costs. Earlier QSSR reconstruction samples had a 2.06 ms median on that run.
The player experienced a blackout and shaking. The cause remains unresolved.
See [console evidence](qssr.md#console-results-2026-12-30).

For DEV.6, a temporary MoltenVK probe on an Apple M4 Pro ran the compiled resolve and
stereo shaders on synthetic images. The screen-space edge moved six test-eye pixels in
one 25 ms game step. The two eyes had four pixels of disparity. The check used 64 × 32
views and sampled the middle 52 × 24 pixels in each eye at one third and two thirds
of the game interval. The motion field was supplied directly. These are colour and projection
tests, excluding the game, temporal upscaler, tracking, live scattering and headset compositor.

| Scenario, 4,992 samples per path | BLEND 60 | WARP 60 |
| --- | --- | --- |
| Correct vectors in SDR and packed HDR | 0 wrong-side pixels | 0 wrong-side pixels |
| Pure synthetic camera yaw with matching orientation | 0 wrong-side pixels | 0 wrong-side pixels |
| Half the required motion | 288 mixed, 96 wrong side | 0 mixed, 144 wrong side |
| Zero motion for a moving edge | 576 mixed, 192 wrong side | 0 mixed, 288 wrong side |
| Linear red-to-blue fade, normalized red-channel mean absolute error | 0 | 0.50 |

Both the 1440P intermediate and DIRECT produced the same counts in this test. A mixed pixel
has more than 10/255 of both red and blue in an ideal hard-edged test. A wrong-side pixel
has the wrong dominant colour. Neither metric is a general visual-quality score.
The warp eliminated colour overlap in the edge test but displaced the edge when vectors
were wrong. In a separate hole test both paths selected the previous surface when the
foreground hid the background. The DIRECT shader also held the current frame at a camera
cut or missing current tag. Repeating the checks on game captures remains necessary.

## What reaches stereo

VI publishes the motion, reversed-Z depth and scene-colour descriptors before QSSR.
The QSSR path checks dimensions, formats and output identity. It makes a private linear
copy of depth with `1 - z` and uses render-pixel motion toward the previous frame.
The response writes the resolved scene. MOTION snapshots the original motion and reversed-Z
depth later and keeps three history slots. It dilates nearby depth, projects motion at the
requested time and fills gaps. Stereo uses that field and the depth history. The 1440p
colour target does not create a 1440p geometry buffer. At 720p input, edge detail and
disocclusions still depend on 1280 × 720 geometry.

The v0.3.0-dev.4 log confirmed 1600 × 900 motion and the expected input formats for accepted
calls. The early snapshot hook present in that build only worked for PSSR and was not
hooked in the QSSR session. An enabled preference log was insufficient evidence. DEV.6
removes this hook. The prior capture did not check in-frame texture lifetime.

With `/data/vivr/ps5-fg-vr-timing` present at startup, the GPU samples an 8 × 8 grid in the
QSSR staging buffers and compares it with a second read in the MOTION snapshot dispatch.
The comparison converts depth to the same convention and packs motion as two half floats.
`/data/vivr/ps5-worker.txt` records `QSSR inputs` for groups of 30 eligible blocks.
Each full group has 1,920 samples. Check matching counts, non-sky and moving samples,
invalid data and skipped blocks. A changed serial, dimension mismatch or missing block
can make a comparison ineligible. A mismatch warrants investigation of lifetime and frame
ordering. A match cannot establish pixel-perfect alignment outside the sampled grid, correct
jitter or the right colour history. The probe never substitutes data into the game.

In an offline GPU check, unchanged inputs matched at 64/64 points for both channels.
Changing only depth produced 0/64 depth matches and 64/64 motion matches. Changing only
motion reversed those results. Changing both produced zero matches for both.
No DEV.6 console results are available.

## Alternatives and evidence

- **Depth and motion with pose correction.** Meta uses depth and motion for application
  spacewarp and discusses artifacts on fast objects and transparency. Valve recommends
  motion, depth and app movement for VR reprojection. This supports retaining geometry
  and pose handling in VIVR. Neither platform exposes a drop-in PS5 implementation.
  [Meta App SpaceWarp](https://developers.meta.com/vr/essentials/app-spacewarp/) ·
  [Valve reprojection](https://partner.steamgames.com/doc/steamhardware/steamframe/reprojection) ·
  [Khronos layer contract](https://registry.khronos.org/OpenXR/specs/1.1/man/html/XrCompositionLayerSpaceWarpInfoFB.html)
- **FSR 3.1 interpolation.** AMD computes visibility against both source frames, compares
  engine vectors with image-based optical flow and fills remaining holes. A targeted
  adaptation for reflections, particles and exposed edges is worth evaluating. AMD
  recommends 60 fps before interpolation for image quality. Both our input rates are
  below that. The local TV generator has no ready-made interface for VIVR stereo depth.
  The Longshot PS5 port uses FSR4 Lite for reconstruction and FSR3 for its 2× FSR
  interpolation. The ML frame generator in AMD's SDK has separate hardware requirements.
  [AMD algorithm](https://gpuopen.com/manuals/fidelityfx_sdk/techniques/frame-interpolation/) ·
  [AMD input-rate guidance](https://gpuopen.com/fidelityfx-super-resolution-3/) ·
  [AMD SDK hardware support](https://gpuopen.com/learn/amd-fsr-sdk-2-4-rx-6000-ryzen-apus/)
- **PS5 implementations.** ViceFX reports 4.3 ms for FSR3 at 2× in one 1440p TV test
  and 6.9 ms for 3× in that scene. Its LSFG measurements and fast-turn fixes vary by
  version. The upstream LSFG 4 build documents missing UI masks and cut handling.
  None of these timings include VIVR eye projection. Image-only flow still needs
  separately synchronized geometry for left and right eyes. Their results cannot rank
  the new 40→60 mode without the same workload.
  [ViceFX](https://github.com/windystrife/ps5-vicefx) ·
  [LSFG measurements](https://github.com/windystrife/ps5-vicefx/blob/main/CHANGELOG-1.1.0.md) ·
  [Fast-turn changes](https://github.com/windystrife/ps5-vicefx/blob/main/CHANGELOG-1.1.1.md) ·
  [Upstream](https://github.com/Swordpdf/ps5-mvfg)
- **Future-frame prediction.** Extrapolation can avoid waiting for the next real frame.
  It cannot directly observe newly exposed content or unexpected changes in motion.
  DEV.6 WARP still operates between two known frames. [Intel GFFE](https://www.intel.com/content/www/us/en/developer/articles/technical/gffe-g-buffer-free-frame-extrapolation.html)
- **Ghostlight.** DEV.6 uses the firmware 13.60 half-rate configuration, 60 application
  slots and the 50 ms gaze freshness rule. Ghostlight also uses per-eye density maps.
  VIVR currently reduces peripheral work during stereo conversion. It does not control
  VI's scene shading density. A density map would have to match both the eye projection
  and the headset lookup tables and be profiled for distortion and stability.
  [PS VR2 panel specifications](https://www.playstation.com/en-us/ps-vr2/ps-vr2-tech-specs/)

## What would change the recommendation

1. Verify the input probes during motion. Resolve mismatches before comparing generators.
2. Compare generation OFF against both methods with identical game rate, target, render size,
   HDR, eye scale, path and scene. Separate head rotation, stick motion and moving objects.
   Inspect HUD, car silhouettes, fences, hair, foliage, glass, fades and cuts. Check both eyes.
3. If trails remain with generation OFF, isolate the temporal upscaler using matched input and
   output sizes and a no-QSSR control. Plain 60 FPS alone changes the resolution and cannot
   isolate that cause. Check native stereo and display timing as well.
4. Count misses, queue holds, camera alignment errors and end-to-end delay along with artifacts.
   Prefer the method with stable frame delivery and fewer visible errors in representative scenes.
   Suspend headset tests if the previous blackout or shaking recurs.
