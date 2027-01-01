# PS5 VR settings

DEV.13 requires firmware 13.60. It recognizes PPSA01547 and PPSA38500.
Versions 01.002.001 and [01.003.001](vi-01.003.001.md) have a VR profile.
The second needs DEV.8 or newer. [Installation](../README.md) covers controls and logs.

## Automatic renderer

Base and Slim require `/data/vivr/libScePsmlMfsr2b.prx`. The loader skips
the entire mod when it is missing. PS5 Pro uses PSSR exclusively with the
original scheduler and ignores QSSR settings and modules. If PSSR is
unavailable, VR stays off.

| Pro setting | Value |
| --- | --- |
| Graphics → Render resolution | `/data/vivr/ps5-fg-vr-res` stores 35, 40, 45, 52 or 60 percent. Absent selects 45. A saved 50 maps to 52. Lower PSSR scales can be selected live up to the launch scale. |
| Preset | PERFORMANCE 35%, BALANCED 45%, QUALITY 52% or EXTREME 60%. Pro settings expose the graphics tier, sun shadows and BVH detail. |

## QSSR settings

On Base/Slim, hold the touchpad for 0.6 seconds. Under **Graphics** open
**QSSR settings**. From the TV use **Game patches → VR settings → VR graphics**.
An asterisk means a change takes effect on the next launch. Close the menu to save.

| Control | Console file | Values |
| --- | --- | --- |
| VR profile and Game FPS | `/data/vivr/ps5-fg-vr-profile` | QSSR 30 (`2`), QSSR 40 (absent or `3`). Legacy `0` and `1` select 30 with QSSR. |
| Frame generation | `/data/vivr/ps5-fg-vr-qssr-gen` | OFF (`0`), BLEND 60 (absent or `1`), experimental WARP 60 (`2`) |
| Render resolution | `/data/vivr/ps5-fg-vr-qssr-render` | AUTO (absent or `0`), `720`, `900` or `1116` |
| QSSR target | `/data/vivr/ps5-fg-vr-qssr-target` | `1080`, `1440` (default) or experimental `2160` (development build only) |
| Stereo path | `/data/vivr/ps5-fg-vr-qssr-fg` | 4K (`0`), 1440P (absent or `1`), DIRECT (`2`). With generation on, available at either game rate for 1440p or 4K output. |

**VR graphics → QSSR preset** sets the game rate, input, 1440p target,
BLEND 60, 1440P stereo path and Enhanced. Performance uses 720p at 40,
Balanced uses 900p at 40 and Quality uses 1116p at 30. The label follows
the saved rows. Other combinations display CUSTOM. Picture tuning stays
independent, including work size and mask handling.

**QSSR picture** appears for 1440p and 4K targets. The two extra settings
below it on the QSSR settings page appear only in Enhanced. All rows apply on relaunch. CONTROL
ignores the other picture settings and leaves their saved values intact.

| Picture row | File | Values |
| --- | --- | --- |
| QSSR work size | `/data/vivr/ps5-fg-vr-qssr-work` | FULL (0, default), 1080P+ (1), INPUT (2) |
| Mask frames | `/data/vivr/ps5-fg-vr-qssr-mask` | BOTH (0, default), GAME (1, experimental) |
| Reconstruction | `/data/vivr/ps5-fg-vr-qssr-quality` | CONTROL (0), ENHANCED (1, default) |
| Texture detail | `/data/vivr/ps5-fg-vr-qssr-mip` | STOCK (0), BALANCED (1, default), AUTO (2) |
| QSSR exposure | `/data/vivr/ps5-fg-vr-qssr-exposure` | FIXED (0), AUTO (1, default) |
| Scene sharpness | `/data/vivr/ps5-fg-vr-qssr-detail` | Percent, default 15, zero disables the pass |
| Eye sharpness | `/data/vivr/ps5-fg-vr-qssr-eye` | Percent, default 50. GLOBAL (−1) uses `/data/vivr/ps5-fg-vr-sharp` |
| Jitter | `/data/vivr/ps5-fg-vr-qssr-jitter` | ORIGINAL (0), MATCH (1, default) |
| Scene inputs | `/data/vivr/ps5-fg-vr-qssr-input` | LINEAR (0), REVERSED (1, default), NATIVE (2), HYBRID (3). Both direct input modes are experimental |
| Map history | `/data/vivr/ps5-fg-vr-qssr-history` | OFF (0), ON (1, default) |

On a fresh VR install or after **Reset to defaults**, QSSR 40→60 uses BLEND 60, AUTO 720p input,
1440p target and the 1440P intermediate. Explicit QSSR settings survive upgrades. A missing profile file now selects QSSR 40.

With generation off, the game and new stereo pairs run at the selected 30 or 40 fps.
With either interpolation method the target is 60 new pairs per second. The menu displays
REAL for the game rate and PAIRS for the unique stereo pairs dequeued each second.
The panel refresh is separate. Hmd2 runs in half-rate mode with 60 submission slots.

AUTO selects 720p at 40 game fps. At 30 it selects 1116p for 1440p output and 900p for 1080p.
Choosing 1116p sets the target to 1440p. Choosing 1080p with 1116p selected lowers the input to 900p.
In the development build, **4K TEST** uses 720p for AUTO and changes a higher input to 720p.
Choosing 900p or 1116p afterward restores the 1440p target. With conflicting files, the explicit
render input takes priority and the target falls back to 1440p. The DEV.5 combined `/data/vivr/ps5-fg-vr-qssr-res`
setting is ignored, so older 900p tests cannot silently override AUTO.
These settings apply across QSSR profiles. See [the launch and timing guide](qssr.md).

## VR patches applied at a VR launch

At a **VR launch** (no `/data/vivr/ps5-fg-vr-off`, the PS VR2 connected over USB and the game marked as a PS VR2 app), the payload
applies a set of game patches recommended for the headset. Start the game without the headset and none of them go in:
the game plays as usual. Your own selections are left alone: a patch you switched on yourself stays on at every launch,
and a VR patch with an entry switched on in the PS Patch System at the same place is left to that entry. The payload's
log (`/data/vivr/ps5-fg-loader.txt`) has a `launch:` line saying VR or flat and why, and lists the VR patches it applied.

Under **VR graphics** you can change draw distance, volumetrics and GPU headroom.
VR settings also includes comfort and game effects.

| Row | Patches (ids) | Author |
|---|---|---|
| Render resolution | With default settings QSSR uses 720p at 40 fps and Pro PSSR uses 45%. See the renderer settings above for overrides. | VI-Patch and VIVR |
| Heat haze | AUTO keeps the game setting. Select OFF to disable. | VIVR |
| First person | First person toggle, R3 + D-pad right (`fp-toggle`); First person FOV, VR 70 (`fp-fov-vr`) | ZiZc3 |
| Clear picture | no vignette (`vignette-off`), no dark edges (`darkedges-off`), no depth of field (`dof-off`), no motion blur at all (`noblur-full`), no black wipe and blur when the phone comes out or the first-person camera otherwise cuts (`blink-off`: the game's 400 ms transition effect is never started) | ZiZc3; dark edges OverkillLabs3; blink nayr |
| Exposure | bright and dark scenes adjust in ~0.2 s instead of ~1.5 s (`exposure-fast`); crouching no longer applies the game's stealth exposure (`SPOTMETER_stealth`: darker by day, brighter at night) (`stealth-expo-off`) | nayr |
| Prone | stand still and double-tap Circle to lie down, again to get up (`prone`) | nayr |
| Volumetrics | AUTO uses low volumetric fog, clouds and light shafts. | VI-Patch |
| GPU headroom | Low shadows, smaller reflection maps and low BVH. | VI-Patch |

Without a headset at launch, VI stays in 2D. If the mod loaded, TV frame generation and the TV menu
remain available. The loader records USB presence in `/data/vivr/ps5-fg-vr-hmd`. To enter VR after a
flat launch, connect the headset and restart VI so the loader can select the right renderer and patches.
Turn the PS Patch System's resolution entries
off: they write the same place after us and win. Leave its **120 Hz forced** setting off too (its Settings,
`apply_120hz_videoout`): it puts the TV at 120 Hz from the game's launch, and until frame generation holds the game
(about 10 s after the world loads) the game runs 60 frames a second, twice its speed. Frame generation switches the TV
to 120 Hz itself once it holds the game (the menu's 120 Hz row); at a VR launch the TV keeps its own refresh.

## Settings files

Each setting is a file in `/data/vivr/` containing one value. "Live" means it takes effect while you play; the rest are read
when frame generation loads.

| File | Value | Default | Live |
|---|---|---|---|
| `ps5-fg-vr-off` | present = VR off: the game always starts on the TV (menu: VR headset, the TV main page's first row) | VR on | next launch |
| `ps5-fg-vr` | the VR screen size: `auto` (the window matches the game's field of view, also with no file), `auto0.9` / `auto1.1` (smaller / larger), or a number (a fixed half-width tangent) | `auto` | yes |
| `ps5-fg-vr-ipd` | eye baseline in mm (`0` = flat image) | 63 | yes |
| `ps5-fg-vr-cap` | the nearest depth: the largest disparity in eye pixels; nearer things show at that one depth (menu: VR 3D & head > Nearest depth, 64 / 96 / 128 / 160) | 160 | yes |
| `ps5-fg-vr-fill-mirror` | present = the gaps beside near objects mirror the background instead of blurring it (menu: VR 3D & head > Gaps) | blur | yes |
| `ps5-fg-vr-head-off` | present = your head no longer turns the game's camera (menu: VR 3D & head > Head turns camera) | head tracking on | yes |
| `ps5-fg-vr-head-aim` | how aiming follows your head (with head tracking on). Absent (or `7`) = SMOOTH, the default: the picture turns late, as with `0` (less lag, and the game's camera does not bump into your body or a car's interior); the game's camera frame turns after the picture is drawn from it (the sound follows your head), and the camera matrix the shots come from turns only while L2 or R2 is held and 0.5 s after (turned always, your first-person body leans with your head). `0` = OFF: your head turns only the picture (aiming and the sound stay the game camera's). `2` (or empty) = AIM: the camera system's own frame turns, so aiming, shots and the crosshair follow; `6` = GUN: your head turns the game's own look input, so the first-person gun turns too and the stick still works. `6` (GUN) acts as `2` (AIM) while you sit in a vehicle, and is back on foot. Works with the First person FOV patches. Experimental | SMOOTH | yes |
| `ps5-fg-vr-head-aim-3p` | the aim mode in third person (menu: VR aim > Aim in 3rd person). Absent (or `0`) = off (your head turns only the picture: plain head tracking); `same` = as `ps5-fg-vr-head-aim`; `2` = AIM; `6` = GUN; `7` = SMOOTH. Follows the view as you switch (R3 + D-pad Right) | absent (off) | yes |
| `ps5-fg-vr-hud-off` | present = the HUD is not drawn again in view (menu: HUD in view OFF) | absent | yes |
| `ps5-fg-vr-hud-pull` | how far in the HUD is drawn: the outer edges at this share of the view to the nose side, `0.3` .. `0.95` (menu NEAR `0.55`, MID `0.7`, EDGE `0.85`) | 0.55 | yes |
| `ps5-fg-vr-edge-guide` | 1 makes depth boundaries follow colour edges. This adds work to stereo projection. | off | yes |
| `ps5-fg-vr-tv-off` | VR picture → TV picture OFF. Reuse black TV buffers during active stereo, retaining real-frame flips and headset menus. Normal copies resume during fallback or capture. | absent (ON) | yes |
| `ps5-fg-vr-ui-depth-off` | present = the game's prompts, markers and subtitles take the depth of whatever is under them, as before (menu: VR picture > UI in front OFF). By default, where the UI layer covers the picture (and 16 4K px around it, so a prompt moves as one piece) it sits in front of the nearest surface that could slide over it in either eye, so an object's edges and the gap filled beside them no longer cover a prompt's text. The crosshair at the middle keeps its target's depth. Needs the UI layer (`ps5-fg-uidesc.txt` or a built-in descriptor) | absent (on) | yes |
| `ps5-fg-vr-ui-depth-show` | present = what the game draws into its UI layer is tinted green in the headset: a check that a prompt is in the UI layer (one that is not stays at the depth under it) | absent | yes |
| `ps5-fg-uidesc.txt` | Optional eight-word UI image descriptor. Base PS5 can discover the current UI layer while the game draws. | automatic discovery | at HUD in view ON |
| `ps5-fg-vr-uifind-off` | Present disables the automatic UI-layer search. A manual descriptor may then be needed. | search on | yes |
| `ps5-fg-dcbdump` | create it in game: a one-shot dump of one frame's GPU commands to `/data/vivr/ps5-dcb.bin` / `.txt` (one hitch). `python3 native/tools/dcb_probe_decode.py ps5-dcb.bin ps5-dcb.txt` names the pass that draws into the display buffer from a 3840x2160 fmt 56 layer: that layer is the UI's | absent | yes |
| `ps5-fg-vr-menu-scale` | the window's size while a pause menu, the map, the L1 loadout or the radio shows, 0.3 .. 1 (`1` = no change) | 0.6 | yes |
| `ps5-fg-vr-gaze` | present = eye tracking on: a green ring where you look and a `gaze:` line a second in the VR log | off | yes |
| `ps5-fg-vr-gaze-dx`, `ps5-fg-vr-gaze-dy` | degrees added to where the eye tracker says you look (right +, up +), -15 .. 15. Menu (up and down): More head & ride > Gaze height | 0 | yes |
| `ps5-fg-vr-haze` | Heat haze. AUTO is on. Use 1 for off or 2 for on. | AUTO | yes |
| `ps5-fg-vr-foveate` | degrees around where you look that the eye images are drawn at full quality (a further 4° blends); outside them they are drawn cheaper (bilinear, unsharpened, one warp per 2x2 pixels). Turns eye tracking on (not with `ps5-fg-vr-foveate-fixed`); with no eyes tracked the circle stays in the middle of the view, so it needs no calibration to save GPU time. Off costs ~1.3 ms a frame and can make head turns hitch. `0` = off. The menu offers 5, 10, 15, 20 | 10 | yes |
| `ps5-fg-vr-fovea-box-off` | present = the eye pass's first phase (a thread a pixel) runs over both whole eyes again. Absent (the default; console 2026-12-10: 1.09-1.13 ms a block saved, tester: looks good): with foveation on it runs only over a box round the fovea in each eye (~12 % of the eye at 10 degrees and lens matching 1.3), where all but the fovea's threads only checked and ended. The same picture (replay, 9 sets); a block the fovea reaches past the box (a fast glance) is drawn a pixel for four for that pair, never left undrawn. Not while the menu, a banner or the gaze ring shows. VR log `fovea box: on ...` and every 10 s `fovea box: N of M pairs boxed, the boxes X % of the eyes on average` | absent (the box on) | yes |
| `ps5-fg-vr-overlay-fovea-off` | present = foveation goes off while the menu, a banner or the gaze ring shows: every pixel is drawn (~2 ms a block more). Absent (the default; console 2026-12-10: 1.96-2.07 ms a block saved with the gaze ring up, tester: looks good): foveation stays on, only the blocks on their rectangles (and 0.02 tangent round them) are drawn a pixel at a time. VR log `fovea: kept while the menu, a banner or the gaze ring shows ...` | absent (foveation kept) | yes |
| `ps5-fg-vr-foveate-fixed` | present = the full-quality circle stays in the middle of the view and the headset's eye tracking is off (the gaze ring too). Menu: VR eyes > Foveation type STATIONARY (EYE TRACKED = absent) | absent | yes |
| `ps5-fg-vr-foveate-show` | present = the cheaper periphery is tinted red, to check that the sharp circle follows your eyes | off | yes |
| `ps5-fg-vr-aim-zoom` | aiming down the sights in first person: absent or `0` = no zoom: the view stays as it was drawn just before L2, so neither the picture nor the window changes; `1` = the game's view narrows to the Aim field of view while the window keeps its size, the picture zoomed in it (81° / 60° = x1.35), and through the ~1 s the view takes to widen again after. The game's own aim zoom (about 21°) is not used; scopes stay the game's. Menu: VR aim > Aim zoom | `0` | yes |
| `ps5-fg-vr-move-head` | with aim mode 6 (GUN): present = on foot you run where you look; absent = you run where your body faces (the left stick is turned back by the head's yaw) | off | yes |
| `ps5-fg-vr-pitch-hold-off` | present = the game's own levelling of the view's pitch (while running) is left alone. By default, with aim OFF or mode 6 (GUN), it is taken back each frame, so the view stays where your head points; this also cancels weapon recoil's kick to the view. With head tracking on, the game's camera auto-centre is off in every aim mode, except for 2 s after you sit down in a vehicle (the vehicle's camera centres, then where your head points is straight ahead) | absent (hold on) | yes |
| `ps5-fg-vr-pitch-hold` | the share of the levelling taken back, `0.1` .. `1` | 1 | yes |
| `ps5-fg-vr-comfort-3p` | comfort: third person where the game moves you itself. Cars, helicopters and planes: once the game starts getting you in (the walk, the unlock or break-in, Square's steal and the climb), third person until you are seated, then first person; an entry that ends without a seat goes back to first person. Triangle for anything else (a shop door, nothing near) leaves the view alone. Triangle in the seat: first person for `ps5-fg-vr-car-exit-delay` (1 s), then the rest of the exit in third person, then first person 2 s after you are on foot (getting thrown out too). Switching by hand while driving or flying is left alone. On foot, when the game turns the camera itself (a hijack, a fight, a locked animation), the view switches to third person and back to first after 2.5 s of calm: the camera's turn less what your head and stick asked for, over the file's text in degrees per second (no file or empty = `150`); not while flying, not while L2 is held or for 1 s after (the game turns the camera to whoever L2 locks onto, an NPC to talk to or a gun's aim assist), and not while the phone comes out, is up, or for 1 s after (the game levels the camera as it comes up). Needs the built-in first person. `ps5-fg-vr-comfort-3p-off` present = comfort off. Experimental | on (`150`) | yes |
| `ps5-fg-vr-car-exit-delay` | with comfort on: getting out of a vehicle (Triangle in the seat), the view stays first person this many seconds before third person shows the rest of the exit, `0` .. `4`. On foot before then: the whole exit in first person | 1 | yes |
| `ps5-fg-vr-min-fov` | the least field of view outside first person, in degrees tall: third person (about 49°) and cut scenes (28–45°) are drawn at least this wide, so they fill more of the headset, things still at their true size. `0` = the game's own. First person's aim field of view, aim zoom and scopes are left alone; third person's aim zoom is lost. In first person on foot, while you are not aiming, the view never narrows below the widest it has been (whatever this file says): taking the phone out used to drop it from your field of view setting to the game's base one. Needs head tracking. Menu: VR 3D & head > Wide 3rd person | 70 | yes |
| `ps5-fg-vr-turn` | how the camera's own turns reach the generated frames. `1` (first person): the whole turn of the drawn camera between two real frames (stick, head, comfort) is taken out of the motion, and each generated frame is turned to its point in between, so a stick turn no longer smears; the window's edges stay put and a thin strip at the trailing edge takes the window's edge pixels. `2` = every view (a third-person camera also moves as it orbits: that part is still interpolated, so the character can smear a little); `0` = off (the stick's turn interpolated by its motion vectors, as before). Turns over 29° between two real frames are left to the motion. Needs head tracking. The VR log's `turn:` line counts it. Menu: VR 3D & head > Stick turns (FRAMEGEN / ROTATE / ROTATE ALL) | 1 | yes |
| `ps5-fg-vr-bike-raise` | cm the first-person camera is raised on a motorbike, scooter or bicycle, where the game's sits low (`0` = off, `-30` .. `80`). Needs head tracking. The VR log's `vehicle:` line names each vehicle's class and model when you get in. Menu: VR settings > Bike eye height; the wheel's + / − adjust it for one ride | 20 | yes |
| `ps5-fg-vr-car-raise` | the same in cars, vans and boats (not aircraft): cm up, or down when negative, `-30` .. `40`. Menu: VR settings > Car eye height; the wheel's + / − adjust it for one ride | 0 | yes |
| `ps5-fg-vr-6dof` | the game's camera also moves with your head (lean, crouch, step), from where it was at the last recentre (L1+R1+Triangle), as far as you move; on by default, `ps5-fg-vr-6dof-off` present = off. Its text scales the movement, `0.1` .. `3` (no file or empty = `1`, true size). Needs `ps5-fg-vr-head-aim` other than `0` (the camera moves where it is turned) | on (`1`) | yes |
| `ps5-fg-vr-6dof-phone` | while the phone is out (first person on foot; the game narrows its field of view then): `1` = the head's move goes to the drawn view alone instead of where the game publishes its camera, so the phone the game holds before that camera stays in your hand as you lean; `2` = the drawn view and the camera's copies, in the camera function. `0` = as everywhere else (the phone follows your head); `3` / `4` = `1` / `2` all the time (tests). Known: with `1`, NPCs' hair near you drifts off their heads while you lean with the phone out. The VR log's `6dof:` lines show the switches | `1` | yes |
| `ps5-fg-vr-phone-back` | cm the view eases back while the phone is out, so the phone sits farther from your eyes (with `ps5-fg-vr-6dof-phone` `1` or `2`). `0` .. `30`; `0` = off. Menu: VR aim > Phone distance | `5` | yes |
| `ps5-fg-vr-idle-hold` | standing still in first person, the camera's position is held (the game moves it with the character's idle animation, ~1.5 cm, which sways the world in the headset); walking, driving or a move farther than the radius lets it follow. The text is the radius in metres, `0` .. `0.1` (`0` = off) | `0.02` | yes |
| `ps5-fg-vr-tilt-off` | present = the 3D stays level when you tilt your head (by default the eyes' baseline follows the tilt) | off | yes |
| `ps5-fg-vr-fp-start-off` | present = no first person at the start. By default, with VR on, the game is switched to first person once (R3 + D-pad right pressed for you) when it is on foot in third person and running for 3 s; switching back by hand stays. Menu: VR 3D & head > More head & ride > First-person start | on | yes |
| `ps5-fg-vr-aim-eye` | the aiming eye: while L2 is held in first person, that eye sees the game's picture as drawn (no 3D shift) and the other eye takes all of the depth, so a gun's sights and red dots line up with the target, as when you shoot with your dominant eye. Absent = right; `left`; `both` = off (each eye half the shift, as before). The VR log's `aim eye:` lines show it. Menu: VR aim > Aiming eye | right | yes |
| `ps5-fg-vr-aim-back` | cm the camera eases back along the view while L2 is held in first person: the game puts the sights a few cm from the camera, at your face in the headset; further back the gun sits naturally in front of you. `0` = off, up to `40`. Menu: VR aim > Aim pull-back | 15 | yes |
| `ps5-fg-vr-scope` | present = a scope's view magnified: while aiming in first person with the game's view narrower than 15° (a scope: the First person FOV patch leaves those as the game has them) the picture goes flat and the scope's view is magnified to 0.8 of the usual window. The VR log's `scope:` lines show it. Absent = a scope shows at true size (small). Menu: VR aim > Scope view | absent (off) | yes |
| `ps5-fg-vr-aim-fov` | with Aim zoom on, degrees tall the game's view narrows to while aiming down the sights in first person (the game's own: about 21°): the zoom is the window / this; `70` = hardly any. Scopes (under 15°) stay the game's. Menu: VR aim > Aim field of view | 60 | yes |
| `ps5-fg-patch-<id>-off` | present = that VR patch is not applied at a VR launch (ids: [VR patches](#vr-patches-applied-at-a-vr-launch)); the menu's Graphics and VR settings pages write them. Without VR, `ps5-fg-patch-<id>` switches one on | on at a VR launch | no (next launch) |
| `ps5-fg-vr-eye-scale` | eye image size, 1.0 .. 1.5, read at the game's start (a menu change shows from the next start). Higher is sharper and costs GPU time and memory; a scale that does not fit steps down by 0.05 to the largest that does (1.40, 2688x3024 per eye, fit with and without Pro mode on 2026-12-10) | 1.40 | no |
| `ps5-fg-vr-sharp` | sharpening, 0 .. 1 | 1.0 | yes |
| `ps5-fg-vr-gamma` | headset brightness lift, 1 .. 2.5 | 1 | yes |
| `ps5-fg-vr-hdr-hw-off` | present = with HDR output the eye pass unpacks the game's 10-bit frame by hand (bilinear only), the old path; absent = the hardware decodes it (2_10_10_10 views), with the Catmull-Rom read like SDR where the path has one, and ~0.8 ms a block less warp on a PS5 Pro (vivr PR #7). Nothing changes with HDR off. VR log `stereo: HDR frames ...` | absent | yes |
| `ps5-fg-vr-warp` | lens matching | 1.3 | yes |
| `ps5-fg-vr-edge-fade` | fade the window's edge to black over this many degrees | 3 | yes |
| `ps5-fg-vr-hz` | `120` = the headset's 120 Hz mode (the game at 40 fps: over the GPU budget in busy places). On no menu page | 90 Hz | no (next VR start) |
| `ps5-fg-vr-8bit` | present = 8-bit eye images instead of 10-bit | 10-bit | no |
| `ps5-fg-vr-gen92` | present = upstream's frame generator in VR (more GPU time; for comparisons) | the VR generator | yes |
| `ps5-fg-vr-timing` | Log GPU and headset timing. Enable before launch to also compare QSSR and MOTION input samples. | absent | timing live, input check at launch |
| `ps5-fg-patch-lod-75`, `ps5-fg-patch-lod-50` | present = draw distance 75% or 50% (the game's LOD scale: less CPU and GPU time, simpler far models; 50% shows pop-in). The menu's Game patches > Graphics page: Draw distance | full | no (next launch) |
| `ps5-fg-patch-res-1296`, `ps5-fg-patch-res-1080`, `ps5-fg-patch-res-720` | present = the game renders at 2304x1296, 1920x1080 or 1280x720 instead of its 1440p (ZiZc3 and HSgod's resolution patch, built in). One at a time; turn the PS Patch System's resolution entries off, as they write the same place after us and win. A base PS5 gets 1080p when none is there; `ps5-fg-patch-res-1440` keeps the game's 1440p there. The menu's Game patches > Graphics page: Render resolution | 1440p (base PS5: 1080p) | no (next launch) |
| `ps5-fg-disclaimer-ok` | present = the disclaimer was accepted in the menu: the menu no longer opens on it and the launcher's notice stops. Delete it to see the disclaimer again | absent | yes |
| `ps5-fg-fly-tasks` | present = a diagnostic: logs the player's active tasks to `ps5-worker.txt` (`fly tasks:` lines) standing and flying, to find the task behind the flailing animation while flying. Only while the file is there | off | yes |
| `ps5-fg-hdr`, `ps5-fg-sdr` | present = the game's frames are read as HDR (10-bit) or SDR (8-bit) instead of detecting it from the frame. For a headset showing rainbow colours with HDR on (`ps5-fg-hdr`), or a detection that picks wrongly. The worker log's `live: HDR detector says` lines show what it saw | detected | yes |
| `ps5-fg-gpucopy-off` | present = the worker copies the game's frame into the generator's ring on the CPU (~4.6 ms of CPU a real frame), as before c117. Absent (the default since c117) = the GPU copies it as the first work of each block (0.13-0.14 ms of GPU; headset flips taken > 5 ms late fell from 1.43 to 0.89 % in the club and 2.42 to 1.30 % driving, `docs/vr-tests.md` 2026-12-07). The first switch to flip when a picture or timing regression appears after c117. Falls back to the CPU copy by itself when the driver has no borrowed-memory entry point (`ps5vk_ps5_memory_at`) or the pipeline fails to create. Worker log `live: frame copy-in on the GPU/CPU`; `copyin:` counters in `ps5-lsfg-run.txt`; the GPU cost shows as `copyin` in the VR `stages` line (`ps5-fg-vr-timing`). Upstream `a788fb3` | absent (the GPU copy) | yes |
| `ps5-fg-nodbgwait` | Present skips the 25-second startup delay when a debugger is running. Leave it absent when other tools need time to finish. | wait | no (next launch) |
| `ps5-fg-patch-skipintro-off` | present = the startup logo movie plays (the Skip intro logos patch stays out). The menu's Game patches page (on the TV): Skip intro logos | skipped | no (next launch) |
| `ps5-fg-haze-reset-off` | Present disables clearing the heat-haze input after a renderer reset. | zeroing on | yes |
| `ps5-fg-fullring` | present = the frame generator's buffers (its snapshot ring, scatter keys, dilated motion, steadied depth, pyramid level 0 and the headset's disparity map) are allocated for a 2560x1440 render, as before. Absent = they are sized for the render the game has when frame generation loads (PSSR 45 % on a Pro: 1728x972, ~160 MB less of the driver's pool; QSSR on a Base PS5, calculated: ~158 MiB less at 720p, ~129 at 900p, ~84 at 1116p; nothing saved at the game's own 1440p). A render that later grows past that size (the game's own graphics settings changed mid-session) gets real frames only until the game restarts, and the hybrid (`ps5-fg-hybrid`) is refused with a ring smaller than 1440p. Worker log `mvfg: render size at bring-up WxH -> the ring WxH`; a refusal is `mvfg: render size WxH is larger than the ring`. Upstream #250 (`3898674`) | sized | no (next launch) |

In Pro PSSR mode the headset normally gets 2 generated frames per real one at 90 Hz whatever the TV's refresh: on a 60 Hz TV the game is still held to 30 fps (the TV shows the game's own frames while VR runs).
