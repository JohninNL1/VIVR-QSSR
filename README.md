<p align="center"><img src="docs/vivr-logo.png" alt="VIVR" width="520"></p>

# VIVR QSSR for GTA VI

[![ko-fi](https://ko-fi.com/img/githubbutton_sm.svg)](https://ko-fi.com/Z1Z12DEHSE)

Play GTA VI in stereo on PS VR2 with head tracking, eye-tracked foveated rendering of the
eye images and an in-headset menu. This fork of [VIVR](https://github.com/thenayr/vivr)
targets **PS5, PS5 Slim and PS5 Pro on firmware 13.60**.

> **DEV.13 is an experimental prerelease.** One launcher selects QSSR on Base/Slim
> and PSSR on Pro. The combined build has passed offline checks. Console testing
> is pending. The performance results below come from earlier Base builds.

| Executable | PPSA01547 | PPSA38500 |
| --- | --- | --- |
| 01.002.001 | VR profile included, hardware verification pending | VR profile included, earlier Base build tested |
| 01.003.001 | VR profile included since DEV.8, no console test yet | VR profile included since DEV.8, no console test yet |
| Unknown or conflicting signature | Left untouched | Left untouched |

The launcher checks the running executable independently of the title ID.
01.003.001 has its own addresses and patch table. Phone mode works as on 01.002.001.
GTA6-FM's panel stays off on that version. [Details and test steps](docs/vi-01.003.001.md).
The integrated Pro path still needs console testing.

**[Download v0.3.1-dev.13 (prerelease)](https://github.com/JohninNL1/VIVR-QSSR/releases/tag/vr-v0.3.1-dev.13)**
 · [Install](#install) · [Prepare your QSSR module](docs/qssr.md#prepare-the-qssr-module)
 · [Settings](docs/SETTINGS.md) · [Hardware results](docs/qssr.md#dev4-tv-picture-and-presentation-cost)

## What changed in DEV.13

**HDR costs less GPU time in the headset.** With the console's HDR on, the GPU now
decodes the game's HDR colours itself. VIVR's shader used to do that by hand. On a
PS5 Pro its author measured about 0.8 ms less for each headset update. There are no
measurements with QSSR or on a Base PS5 yet.

Real frames, and on PS5 Pro the generated ones too, now get the same sharp filter as
with HDR off. The headset still shows an SDR picture. With HDR off nothing changes.

To compare while playing, create an empty file `/data/vivr/ps5-fg-vr-hdr-hw-off`:
that brings the old way back.

By esp1esp1 ([VIVR PR #7](https://github.com/thenayr/vivr/pull/7)). Only this part of
it is included: HDR white works as before. None of this has run on a console in this
build yet.

## What changed in DEV.12

**VIVR takes less of the console's memory.** Its motion buffers are now made for the
picture size the game really renders. Until now they were always made for 1440p.
Calculated savings in VR:

| Picture | Less memory |
| --- | --- |
| QSSR from 720p | about 158 MiB |
| QSSR from 900p | about 129 MiB |
| QSSR from 1116p | about 84 MiB |
| PSSR 45 % on PS5 Pro | about 153 MiB |

Building VIVR's shaders also takes more memory of its own when it runs short, before
it asks the game for any. The picture and the speed should be the same as in DEV.11.

If frame generation stops or VR fails to start, create an empty file
`/data/vivr/ps5-fg-fullring` and restart the game: that brings the old size back.

By esp1esp1 ([VIVR PR #13](https://github.com/thenayr/vivr/pull/13)), with the buffer
sizing by bsk193 from ps5-mvfg. None of this has run on a console in this build yet.

## What changed in DEV.11

**Less GPU time for the headset picture.** Two speed-ups by esp1esp1
([VIVR PR #14](https://github.com/thenayr/vivr/pull/14)), for both game versions:

- The full-quality part of each eye image is now drawn only around where you look.
  On a PS5 Pro that saved about 1.1 ms of each headset update.
- Foveation stays on while the menu or a message shows. That saved about 2 ms.

Both are on by default and can be [switched off while playing](docs/SETTINGS.md).
There are no measurements with QSSR or on a Base PS5 yet.

**"Shadow maps 1280" now really makes the sun's shadow map smaller.** It is on by
itself in VR, except with the Pro graphics tier. Until DEV.10 it only changed the shadow filter and
saved nothing. Distant or fine shadows can look coarser than before. Set **VR graphics →
GPU headroom** to OFF and restart to compare. Also found by esp1esp1.

None of this has run on a console in this build yet.

## What changed in DEV.10

**Fixes for VI 01.003.001.** Every address VIVR uses there was compared with
01.002.001's, using both decrypted executables. That found two mistakes in DEV.8 and DEV.9:

- **No motion blur (full)**, on by itself in VR, also set two unrelated game
  settings to zero.
- **PS5 preset with PSSR**, used on PS5 Pro in VR, changed one wrong place and
  missed a memory budget.

Phone mode now reads the same phone state as on 01.002.001. Nothing changed for
01.002.001. None of this has run on a console yet.

## What changed in DEV.9

Phone mode on VI 01.003.001, by way of the game's list of open screens. DEV.10
replaces it with the phone's own state, as on 01.002.001.

## What changed in DEV.8

**VI 01.003.001 now starts in VR.** The same launcher serves 01.002.001 and 01.003.001.
All 58 game patches are included for both. The new version passed offline checks
against its decrypted executable. It has not run on a console yet. Please report
results with the files listed under [Logs](#logs).

## What changed in DEV.7

On Base/Slim, **VR graphics → QSSR preset → Balanced** selects 900p → 1440p,
40 game fps and BLEND 60. Performance retains the 720p input. Quality uses
1116p at 30 game fps. The new [QSSR work size and input choices](docs/qssr.md#dev7-rendering-options)
are experimental and require a restart. No PS5 timing or image-quality result is
available for these settings.

## Start here

**Base and Slim** automatically use QSSR. If the required module is missing,
DEV.13 skips VIVR before patching VI. The game remains available in 2D.
There is no automatic TAA VR mode.

**PS5 Pro uses PSSR only.** The default scale is 45%, with 30 game fps and
90 Hz headset output. Skip QSSR preparation. VIVR ignores any installed QSSR
module and saved QSSR settings on Pro. If PSSR is unavailable, VI stays in 2D.

**For QSSR, start with 40→60 and BLEND 60.** VI targets 40 game frames per second at
1280 × 720. QSSR reconstructs a 2560 × 1440 scene. VIVR uses motion and depth
to generate intermediate views and build a left and right image for each moment.
VIVR targets 60 stereo pairs per second on the headset's 120 Hz display.

1. **First install?** Follow [Install](#install). QSSR requires your own compatible module.
   [Upgrading?](#upgrade) Keep the verified VI module and your VR registration.
2. **Before launching VI**, power on PS VR2 and connect it by USB. Leave external FPS
   and resolution patches and forced 120 Hz TV output off.
3. **Once the game world loads**, hold the touchpad for **0.6 seconds** to open the
   headset menu. Face forward and hold **Options for 0.6 seconds** to recenter.
   On foot, **R3 + D-pad right** toggles first and third person.
4. **Check the first row of VR settings.** Look for **QSSR active 720P → 1440P**
   or the Pro PSSR scale. If VI stays on the TV, [check your setup](#check-your-setup).

[Choose a profile](#base-ps5-frame-rates) · [Adjust the picture](#qssr-picture) · [Blank the TV](#tv-picture-during-vr) · [Read the counters](#how-to-read-40-real-and-60-pairs)

## Current status

DEV.13 checks the console and game version before applying patches. The table
below covers the earlier Base PS5 measurements on PPSA38500 v01.002.001.

| Feature | Base PS5 results in v0.3.1-dev.4 |
| --- | --- |
| QSSR reconstruction | Fixed the automatic exposure fallback to TAA seen in DEV.2. Both Enhanced console sessions accepted 4,500 of 4,500 calls at the last periodic report, with GPU completions continuing afterward. |
| Stereo and tracking | Tested 1920 × 2160 per eye on PS VR2. The headset can initialize while powered on and unworn. Without a valid gaze sample, the sharpest area stays centered. |
| Frame generation | BLEND 60 reached the target in some scenes. In busier moments the headset reused the last pair. See [the measured cadence](#how-to-read-40-real-and-60-pairs). |
| TV picture | Switch it off live to skip copying the 4K frame to the TV. Presentation work fell from 5.38 to 0.057 ms per real frame. Game FPS varied with the scene. |
| Experimental options | NATIVE inputs save 14.06 MiB but showed more gaps in sampled flip IDs. DIRECT stereo, WARP 60 and [4K TEST](docs/qssr.md#experimental-720p--4k) need more testing. |

### How to read 40 REAL and 60 PAIRS

**BLEND 60 can supply 60 new stereo pairs per second.** Open the headset menu
and give the counters a second to update. A pair is one left-eye image and one
right-eye image for the same moment.

| Reading | Meaning |
| --- | --- |
| **40 REAL** | VI supplies about 40 real game frames per second. |
| **60 PAIRS** | The VR thread takes about 60 new pairs per second from the queue, including interpolated views. A held pair does not increase this counter. |
| **120 Hz** | The headset refreshes its panels 120 times per second. Reprojection accounts for later head movement between submissions. |

At 40 fps, two game intervals span 50 ms. BLEND schedules views at about 16.7, 33.3
and 50 ms. The first two are interpolated and the third uses a real game frame.
That gives three evenly spaced pairs in 50 ms. **PAIRS already includes the real
views.** Adding REAL and PAIRS would double-count them.

**What the base PS5 recorded.** Across eight 20-second windows at 720p → 1440p
with ENHANCED, HDR and BLEND 60, the VR thread took **9,107 new pairs in
9,559 recorded slots (95.3%)**.
It reused the last pair in the other 452 slots. One window had 1,164 new pairs
and zero holds. Another had 1,065 new pairs and 161 holds. On a 60-slot clock,
the pooled ratio is equivalent to **about 57.2 new pairs per second**.

The counter advances before submission. A new pair can look identical to the last
one in a still scene. The count cannot confirm which frames reached the panels or
how smooth they felt. The tests covered rendering and submission with a powered
headset. Worn-headset image quality and comfort still need a matched comparison.

With the TV picture on, VI averaged **37.81 game fps**. With it off, VI averaged
**38.30 game fps**. The last window was slowest in both test orders. Turning off
the TV picture saved copying work without a consistent FPS gain.
[Hardware results and limitations](docs/qssr.md#dev4-tv-picture-and-presentation-cost)

> **Exit stability is unresolved.** The console became unreachable after an automated VI close
> in an earlier CONTROL test. The launcher now waits 30 seconds before rearming. The console
> stayed reachable after five test exits. The original cause remains unknown.

> **Experimental VR software.** The older v0.3.0-dev.4 build at 900p → 1440p targeting 40→120 produced a
> blackout and shaking. The cause remains unresolved. Stop using the headset if the picture
> blacks out or becomes unstable.

## Contents

- [Start here](#start-here)
- [Current status](#current-status)
- [How to read 40 REAL and 60 PAIRS](#how-to-read-40-real-and-60-pairs)
- [What it is](#what-it-is)
- [Disclaimer](#disclaimer)
- [Requirements](#requirements)
- [Install](#install) · [Upgrade](#upgrade) · [Check your setup](#check-your-setup)
- [Controls](#controls)
- [Customization](#customization) · [Frame rates](#base-ps5-frame-rates) · [QSSR picture](#qssr-picture) · [TV picture](#tv-picture-during-vr)
- [Tips for the best picture](#tips-for-the-best-picture)
- [FAQ](#faq)
- [Troubleshooting](#troubleshooting)
- [Known issues](#known-issues)
- [Logs](#logs)
- [Uninstall](#uninstall)
- [Building from source](#building-from-source)
- [Credits and license](#credits-and-license)

## What it is

VIVR is a payload you send to a jailbroken PS5. It stays resident and, each time the game starts, decides whether to
launch it in VR (VR switched on and a PS VR2 connected) or flat on the TV.

**In the headset:**

- **Base and Slim default to QSSR 40→60.** Adjust Game FPS, Frame generation, Render resolution and QSSR
  target independently. The 120 Hz headset panel runs with 60 application submission slots.
  Pro PSSR uses the original VR scheduler, normally 30 game fps and 90 Hz output.
  See [the full profile guide](docs/qssr.md).
- **Stereo 3D.** Each frame becomes a left and a right eye image, built from the game's own depth. 3D strength,
  nearest depth and screen size are adjustable.
- **Head tracking and 6DoF.** Your head turns the game's camera; optionally leaning, crouching and stepping move it.
  The headset's own reprojection keeps head turns smooth between frames.
- **Eye-tracked foveated sharpening.** The eye images are sharpened in a circle that follows where you look; outside
  it they are made more cheaply (no sharpening, softer filtering), saving GPU time. The game itself still renders the
  full picture. With no eyes tracked the circle stays in the middle, so no calibration is needed.
- **First person built for VR.** A first-person toggle with a wide VR field of view, aiming that follows your head, a
  dominant aiming eye so sights line up, a magnified scope view, and comfort options for scripted moments.
- **The HUD where you can see it.** The minimap, bars, money, notifications and phone are drawn again nearer the
  middle of the view, and prompts and subtitles sit in front of the scene.
- **The system's own PS VR2 library** (`libSceHmd2`) drives the headset, the way a VR title does.

**On the TV** (a flat launch): frame generation from 40 to 120 fps or 30 to 60 fps, with sharpening, colour and HUD
options, as in the upstream [ps5-mvfg](https://github.com/Swordpdf/ps5-mvfg) project VIVR builds on.

**Both:** a neon in-game menu for every setting, vehicle spawning, Fly like Superman, a flight stick for aircraft,
a Logitech G29 steering wheel for everything else, and your own XML patches without the PS Patch System.

## Disclaimer

- **Unofficial.** VIVR is an unofficial fan project. It is not affiliated with, endorsed by or sponsored by Rockstar
  Games, Take-Two Interactive, Sony Interactive Entertainment, or any of their subsidiaries or associated entities.
  All game titles, PlayStation, PS5 and PS VR2 are trademarks of their owners, and all rights to the game and its
  content belong to them.
- **No game files.** This repository ships no game files or assets. Its patches are short byte changes, each checked
  against the original bytes, made in memory to your own copy of the game.
- **At your own risk.** VIVR needs a jailbroken console and patches the game while it runs. That can crash the game,
  corrupt saves, cause software or hardware faults, or affect your warranty or account. The software is provided "as
  is", without warranty of any kind (GPL-3.0, sections 15 and 16 of [LICENSE](LICENSE)). The authors and contributors
  are not responsible or liable for any damage, data loss or other consequence to anyone's console, saves or account
  from using it. You are responsible for following the laws and terms of service that apply to you.
- **Other patches.** Patches from other authors that you add yourself are yours to install and are not part of VIVR.
- **In the game.** The menu opens on a short version of this disclaimer until you accept it (Cross on "I understand -
  continue"). Delete `/data/vivr/ps5-fg-disclaimer-ok` to see it again.

## Requirements

- **Firmware 13.60.** DEV.13 selects the renderer from the game’s memory budget. Other firmware is unsupported.
- **A jailbreak with kstuff**, and an ELF loader (elfldr on port 9021, or a payload manager).
- **VI 01.002.001 or 01.003.001** with its own executable. Both PPSA01547 and PPSA38500 are recognized.
- **A PS VR2**, connected by USB and set up, for VR.
- Optional: a PS4 / PS5 **flight stick** or a **Logitech G29** steering wheel.

## Install

Close VI and download the files below from the
[v0.3.1-dev.13 prerelease](https://github.com/JohninNL1/VIVR-QSSR/releases/tag/vr-v0.3.1-dev.13).
Check both ELF files against the checksums before sending them to your console.

| File | When to use it |
| --- | --- |
| [vr-enable.elf](https://github.com/JohninNL1/VIVR-QSSR/releases/download/vr-v0.3.1-dev.13/vr-enable.elf) | Once to register VI for PS VR2, or again if a database refresh removes registration. |
| [ps5-vi-vr-auto.elf](https://github.com/JohninNL1/VIVR-QSSR/releases/download/vr-v0.3.1-dev.13/ps5-vi-vr-auto.elf) | Once per console boot, manually or through your payload manager’s autoload. |
| [SHA256SUMS](https://github.com/JohninNL1/VIVR-QSSR/releases/download/vr-v0.3.1-dev.13/SHA256SUMS) | Check the two downloads on your computer. |

1. **Base and Slim only.** On Pro, skip to step 2. Download the
   [DEV.13 source archive](https://github.com/JohninNL1/VIVR-QSSR/archive/refs/tags/vr-v0.3.1-dev.13.zip) and follow the
   [module preparation guide](docs/qssr.md#prepare-the-qssr-module). Copy your verified VI
   package to `/data/vivr/libScePsmlMfsr2b.prx` on the PS5. The release excludes this file.
   A standalone Longshot package needs conversion for VI. Without the module,
   Base/Slim runs unmodified VI in 2D.
2. **Register VI.** Send `vr-enable.elf` to the ELF loader. It backs up the app database
   under `/data/vivr/ps5-vi-vr/` before marking VI as VR-capable. Check the notification.
3. **Start the resident launcher.** Send `ps5-vi-vr-auto.elf` to the ELF loader.
   Wait for **VIVR is running**. Leave it running while you play.
4. **Launch VI with PS VR2 powered on and connected.** Wait for the game world.
   On first use, press **✕** on **I understand - continue** in the headset.
   The game may start in third person before switching to first person on foot.

### Upgrade

On Base/Slim, keep your working VI package from v0.3.0 through v0.3.1-dev.7. If you have the older
alpha.1 or Longshot module, [prepare the VI package](docs/qssr.md#prepare-the-qssr-module)
before using it. The DEV.13 helper accepts compatible ELF and plaintext FSELF
inputs, checks all eight exports and creates a separate VI copy. Use trusted sources only.
[See which inputs were checked offline](docs/qssr.md#dev5-offline-compatibility-results).

Existing settings survive updates. Replace the old launcher
in your autoload list or send the new one with VI closed. To match the earlier Base/Slim
setup, use **40** game fps, **BLEND 60**, **720P** input, **1440P** target and
**ENHANCED** reconstruction. See [Choose a frame rate](#base-ps5-frame-rates).

**After closing VI**, allow at least 30 seconds before relaunching or replacing the launcher.
The resident waits for display teardown and for other titles to close. Check for a fresh
`frame generation armed` line in `/data/vivr/ps5-fg-auto.txt`. Starting too early can
leave that launch without VR. Never replace a payload during gameplay.

### Check your setup

- **In the headset**, hold the touchpad for 0.6 seconds. Open **VR settings** and
  check the first row. **Waiting for QSSR** means no GPU result has been confirmed yet.
  **QSSR active** includes the actual input and target. On Pro the PSSR status shows its scale.
  DEV.13 reports a renderer startup failure on the TV, including the error code when available.
  Close VI and check the worker log. A late failure cannot undo launch patches until you exit.
- **On the console**, `/data/vivr/ps5-fg-loader.txt` should show `launch: VR`.
  On Base/Slim, look for increasing `QSSR: GPU completed` counts in `/data/vivr/ps5-worker.txt`.
  With ps5debug running, allow another 25 seconds after the world loads.
- **On the TV**, the normal game image can appear even when stereo is active.
  Only the headset receives the generated stereo pairs. If you start with PS VR2
  off or disconnected, the game launches flat. Turn it on and relaunch for VR graphics.

## Controls

### DualSense

| Buttons | Does | Where |
|---|---|---|
| Hold the touchpad 0.6 s, or L1 + R1 + touchpad | Open / close the menu (a short tap still reaches the game: the map) | anywhere |
| L1 + R1 + △, or hold Options 0.6 s | Recentre the view: the way you face becomes straight ahead (a tap of Options still pauses) | VR |
| R3 + D-pad right | First / third person | in play |
| Double-tap ◯, standing still | Lie down prone / get up | on foot |

**In the menu:** D-pad up / down moves (hold to repeat), left / right changes a value, ✕ changes a value or opens a
page, ◯ goes back a page or closes the menu.

**Fly like Superman** (menu: Spawn vehicles > Fly like Superman): the left stick flies where you look (look up to
climb), the right stick turns you, R1 rises, L1 sinks, a click of L3 switches 3× speed on and off. Let go and you
hover.

### Flight stick

A PS4 / PS5 flight stick (tested: Thrustmaster T.Flight Hotas 4) flies helicopters and planes, which the game itself
does not support. Outside an aircraft it only recentres.

| Flight stick | Does |
|---|---|
| Stick | Pitch and roll (the left stick; the game's invert setting applies) |
| Twist | Yaw |
| Throttle lever | A plane's throttle (fully back is idle); a helicopter's climb / descend (the middle hovers) |
| Rocker | A plane's brake |
| Trigger | Shoot |
| Hat | Look around |
| Stick press (L3) | Recentre the VR view, anywhere |
| Other buttons | Passed on to the game |

### PS VR2 Sense controllers *(experimental, VR)*

In VR the Sense controllers play alongside the DualSense: their sticks, triggers and buttons reach the game as the
DualSense's would. Start the game with the DualSense (the game needs one to start), switch the Sense controllers on
whenever you like, and switch the DualSense off once you're playing if you want.

The Sense controllers have no D-pad, touchpad or PS button the game sees:

| Sense | Does |
|---|---|
| Hold both stick presses (L3 + R3) | The right stick is the D-pad while held. Let go quickly without tilting: a touchpad tap (the map). Hold 0.6 s: open / close the menu |
| Right stick left / right, on foot | Snap turn: 30° a push (let the stick back towards the middle before the next) |
| Either stick, menu open | Moves through the menu like the D-pad |
| Hold Options 0.6 s | Recentre the view (a tap still pauses) |

In vehicles, the menu and Fly like Superman, the right stick is the game's as usual. `ps5-fg-vr-snap` sets the
degrees a step (`0` turns smoothly instead). The controllers show in the headset as a ball with a pointer each, an
early marker for the hands to come (`ps5-fg-sense-hands-off` hides them); aiming with the controllers is not in yet.
`ps5-fg-sense-off` ignores the Sense controllers.

### Steering wheel (Logitech G29)

The PlayStation version of the G29, its switch on **PS4**, with its power brick (a G923 should work the same,
untested). It drives cars, bikes and boats; on foot it goes limp and only recentre and rumble strength work.

![Logitech G29 controls](docs/g29-controls.svg)

| Wheel | Does | Where |
|---|---|---|
| Wheel, accelerator, brake | Steer, accelerate, brake / reverse | in a vehicle |
| Clutch pedal, shifter, L2 button | Nothing | |
| ✕ / ○ / □ / △ | Handbrake / headlights (hold: duck) / door kick / get out | in a vehicle |
| D-pad left / right / down | Turn signals and the game's menus, as on the DualSense | in a vehicle |
| **D-pad up** | **Recentre the VR view** | anywhere |
| **R2 button** | **Engine off / on.** With Force push to start (default ON) an engine you turned off stays off until R2 again | in a vehicle |
| **Paddles** | **Radio station** next / previous, directly; the headset shows its name | in a vehicle, radio on |
| **R3** | **Headlights** | in a vehicle |
| **Red dial press** | **Horn** (nitrous in a car that has it) | in a vehicle |
| **Red dial turn** | **Rumble strength** up / down | anywhere |
| **+ / −** | **Eye height** for this ride, 2 cm a press (first person; not saved) | in a vehicle |
| **L3** | **Windows** all down / up. Off by default and unstable: the game crashed twice after a windows-down | in a vehicle |
| Options, PS | Pause, the console's | |

Each pedal calibrates itself: press it fully once after connecting. The game sends no force feedback, so VIVR drives
the wheel's rumble (from the game's controller haptics) and its centring spring itself. A change shows on the RPM
lights for 2 s. Rumble follows the game's DualSense vibration: if the DualSense stops vibrating (vibration intensity
off, low battery), the wheel stops too. Pushing the DualSense's left stick past about 30 % overrides the wheel's
steering.

Radio station names are built in. To change or add one, write `/data/vivr/ps5-radio-names.txt` (lines `#N name` for
place N on the radio wheel; the file replaces the built-in list); a station without a name shows as "station N".

### Connecting peripherals

Plug the flight stick or wheel in by USB, press its PS button once and pick your user; the DualSense keeps working
alongside. **One at a time:** the console gives each user one slot for a flight stick or wheel, so with both plugged
in, the one whose PS button you pressed last is the one read. The menu shows **HOTAS DETECTED** / **WHEEL DETECTED**
at the top right, with the device's name.

## Customization

Everything is set from the in-game menu, which writes small files in `/data/vivr/`. In the headset the menu floats in
front of you as a panel with a green **VR** mark. Most rows apply at once; graphics rows apply at the next launch
(their help line says so).

### Menu pages in the headset

| Page | Rows |
|---|---|
| **VR picture** | Dark-area lift, HDR white (with HDR on), Edge fade, Eye resolution, HUD in view (OFF / NEAR / MID / EDGE), UI in front, TV picture |
| **VR 3D & head** | 3D strength, Nearest depth, Gaps, Screen size, Wide 3rd person, Stick turns, Head turns camera, More head & ride: Head in generated frames, First-person start, Run direction, Tilt stereo |
| **VR eyes** | Foveation (OFF, 5° – 20°), Foveation type (EYE TRACKED / STATIONARY), Gaze ring, Gaze height |
| **VR aim** | Aim follows head (OFF / AIM / GUN / SMOOTH), Aim in 3rd person, Aim zoom, Aim field of view, Aiming eye, Aim pull-back, Phone distance, Scope view |
| **VR settings** | What this launch was, First person, Prone, Bike eye height, Car eye height, Clear picture (no vignette, dark edges, depth of field, motion blur), Exposure (fast eye adaptation), Heat haze |
| **VR graphics** | QSSR settings on Base/Slim or PSSR preset and scale on Pro, Draw distance, Volumetrics, GPU headroom, Reset |
| **QSSR settings** | Game FPS, Frame generation, Render resolution, QSSR target, Stereo path and QSSR picture when available |
| **Peripherals** | Wheel rumble, Wheel spring, Wheel dead zone, Force push to start, Windows (unstable) |
| **Spawn vehicles** | Fly like Superman (OFF / ON / NO CLIP), Helicopters, Planes, Cars, Motorcycles |

Without the headset the main page has the TV's rows (VR headset, Preset, Mode, Generator, Sharpness, Tuning, Game
patches, Spawn vehicles). Game patches holds the overlay, motion blur, skip intro logos, Graphics (the TV's render
resolution and draw distance), your own XML patches, VR settings (with VR graphics inside, to set them before a VR
launch) and Peripherals.

### Base PS5 frame rates

On Base and Slim open **Graphics → QSSR settings** to adjust the rows below. From a flat TV launch,
go through **Game patches → VR settings → VR graphics**. Close the menu to save.
An asterisk means you must close and relaunch VI for the change to take effect.

| Goal | Game FPS | Frame generation | Target new pairs/s |
| --- | ---: | --- | ---: |
| Start with the default | 40 | BLEND 60 | 60 |
| Check whether interpolation causes trails | 40 | OFF | 40 |
| Give the game more time per real frame | 30 | BLEND 60 | 60 |
| Use real frames only at 30 fps | 30 | OFF | 30 |

**For a fair comparison**, set **Render resolution → 720P** and **QSSR target → 1440P**
before changing the rate. AUTO uses 720p at 40 fps but 1116p at 30 fps with this target.
Try the same camera movement in the same scene. OFF keeps stereo and head tracking.
With generation off, the headset deliberately reuses pairs between real frames.
**WARP 60** is an experimental alternative for double edges and can introduce jumps.
[How the generation modes compare](docs/frame-generation-comparison.md)

### QSSR picture

In DEV.7, **Graphics → QSSR settings → QSSR picture** appears for 1440P and
4K TEST. Earlier builds limited the picture controls to **720P → 1440P**.
Start with **Reconstruction → ENHANCED**. Select **CONTROL** to compare the
earlier QSSR path at the same resolution and frame rate. CONTROL ignores the other
picture rows and preserves their saved values. Relaunch VI after changes.

| Setting | Starting value | What to try |
| --- | --- | --- |
| Texture detail | BALANCED | Try STOCK if foliage sparkles or AUTO for finer textures. |
| QSSR exposure | AUTO | Try FIXED to compare changes between dark and bright scenes. |
| Scene sharpness / Eye sharpness | 15% / 50% | Reduce one at a time if edges look harsh. These values are starting points. |
| Jitter | MATCH | Matches the game's projection. ORIGINAL restores the previous sample direction. |
| Scene inputs | REVERSED | Preserves depth precision. DEV.7 adds HYBRID to stage only cleaned motion. NATIVE skips all three staging planes. |
| Map history | ON | Refreshes the background when the game provides a matching surface. |

In DEV.7, start with **QSSR work size → FULL** and **Mask frames → BOTH** on
the QSSR settings page. Both settings require Enhanced. Test 1080P+ and INPUT
separately before changing scene inputs.

**QSSR target** changes the reconstructed scene before effects and HUD. **Stereo path**
changes how generated views are prepared for each eye. Leave both at **1440P** to start.
The optional **4K TEST** target keeps 720p input and does not increase eye resolution.
[Picture settings and experiments](docs/qssr.md#720p--1440p-picture-controls)

### Peripheral settings

| Row | Values |
|---|---|
| Wheel rumble | OFF to 100 %, default 30 %: the game's controller haptics as a buzz in the wheel |
| Wheel spring | OFF to 100 %, default 20 %: the centring spring |
| Wheel dead zone | OFF to 30 %, default OFF: gets small turns past the game's own stick dead zone |
| Force push to start | default ON: an engine turned off with R2 stays off until R2 |
| Windows (unstable) | default OFF: L3 rolls the windows |

Switches with no menu row: `ps5-fg-wheel-range` (degrees lock to lock, default `360`), `ps5-fg-wheel-off`,
`ps5-fg-hotas-off` and `ps5-fg-sense-off` (ignore the device).

### More settings

Comfort third person for scripted moments and 6DoF movement are enabled by default.
See [the settings reference](docs/SETTINGS.md) for their file switches and the
patches applied at launch. QSSR profiles select 120 Hz automatically.

### Your own XML patches

Put patches in the PS Patch System's XML format in `/data/vivr/ps5-fg-patches/` and switch them on under Game patches >
Your XML patches. The page also lists the PS Patch System's own entries: those switched on there show
**ON - PS PATCH** (read-only); the rest can be switched on here.

### TV picture during VR

**VR picture → TV picture → OFF** keeps the TV black while stereo pairs are
active. This skips copying the full game frame for the TV. VI still submits
display flips for timing. The headset menu stays active. The TV can show
the game during startup, capture, or fallback, and returns to normal outside
stereo mode. This is a performance option, not a privacy control. ON is
the default and changes apply live. [Base PS5 measurements](docs/qssr.md#dev4-tv-picture-and-presentation-cost)
show a large reduction in presentation-thread work but no consistent game fps gain.

## Tips for the best picture

- **Turn HDR off for VR** (PS5 Settings > Screen and Video > Video Output > HDR). The headset can't show HDR; with
  HDR on VR costs a little more GPU time. For dark scenes raise the game's brightness or VR picture >
  Dark-area lift.
- **Switch the headset on before starting the game.** If VI started in 2D, close it and relaunch
  with PS VR2 connected. DEV.13 selects the VR renderer at launch.
- **Leave external frame-rate patches off in VR**. The QSSR 40 fps setting manages its own 40 FPS timing. Pro PSSR normally holds the game
  at an even 30 fps.
- **Turn the PS Patch System's resolution entries off.** They overwrite VIVR's render resolution.
- **Busy places judder?** Lower the render resolution or set Draw distance to 75 %.

### Recommended settings in the game's own menu

These are the game's settings (its pause menu), not VIVR's menu:

- **Cinematic vehicle crashes:** off (crash frequency 0 or 1). The camera cuts away from your view in a crash.
- **UI elements:** as many off as you can. The HUD shows flat in the headset.
- **HDR:** off (and the console's, above).
- **Idle camera:** off. Left alone, the game moves the camera by itself.
- **Gameplay > Auto drive:** unrestricted.
- **Simplified mini games:** on.

## FAQ

See [QSSR timing and profiles](docs/qssr.md#choose-the-rate-and-resolution) and [the underlying VR design](docs/HOW-IT-WORKS.md).

### Is it real stereo 3D?

Real depth, one viewpoint. The game renders once; VIVR builds both eye images from that picture and the game's own
depth buffer. Distances are right, but each eye can't see behind near objects (the Gaps setting fills those areas),
and effects without depth, like glass, smoke and particles, sit at the depth of what's behind them.

### What makes the frame generation? DLSS? FSR?

VIVR uses MOTION from [ps5-mvfg](https://github.com/Swordpdf/ps5-mvfg) for headset frames.
It reads VI's motion vectors and depth. QSSR reconstructs the game scene before stereo.
In QSSR settings you can disable temporal interpolation while keeping stereo and head tracking.
The FSR 3.1 generator is a TV option.

### Is this just reprojection? Isn't reprojection choppy?

The headset reprojects each submitted pair for later head motion. Frame generation also
estimates movement inside the scene. The QSSR profiles let you turn that estimation off.
A stable panel refresh alone cannot tell you how often the scene changes.

### Why does turning with the right stick smear more than turning my head?

Head turns go to the headset's reprojection, which rotates finished images exactly. A stick turn moves the game's
camera, so it goes through frame generation like any other motion. In first person, VR 3D & head > Stick turns >
ROTATE turns the generated frames exactly, which reduces the smear.

### Does frame generation add input lag?

Interpolation uses two game frames, so it can add latency to controller actions. Hmd2 still
corrects head rotation at display time. End-to-end input latency has not been measured for this release.

### Which game rate should I use?

30 fps gives the game and stereo work 33.3 ms per frame. At 40 fps they have 25 ms.
Check [REAL and PAIRS](#how-to-read-40-real-and-60-pairs) in the headset menu. If PAIRS falls in busy areas, compare 30 fps with BLEND 60 at the same 720p input.

## Troubleshooting

- **The headset shows the game as a flat screen and the menu never opens.** That is the PS VR2's cinematic mode: VIVR
  did not start. Look for a VIVR notification at launch; it says why. Check the game version (on the home screen,
  the game > Options > Information): VR requires **01.002.001**, or **01.003.001** since DEV.8. Check the firmware (13.60), and that
  `ps5-vi-vr-auto.elf` said *VIVR is running* before you started the game. Then send `ps5-fg-loader.txt`,
  **`ps5-fg-loader-prev.txt`** and `ps5-fg-auto.txt` (see [Logs](#logs)): once the game closes, the launcher arms
  again and moves the session's report to `ps5-fg-loader-prev.txt`.
- **"VIVR could not load: other patches fill the space its code needs"** (a notification listing patches). VIVR's
  code goes into a small free area at the end of the game's code (11.5 KB), and patches that add code use the same
  area: in the PS Patch System's XML, entries such as FOV / Ultrawide, Weather fix, Freecam, First person, No Bloom and
  Dismemberment. They are written at every launch while switched on, even when the mod they came from (such as
  VI-Patch) is not running. Switch some of the listed ones off in the PS Patch System, or move its XML
  (`/data/user/patches/xml_prospero/PPSA38500.xml`) out of that folder, and launch again. VIVR applies its own first
  person, no vignette and the rest of its VR set itself, and its *Your XML patches* page can apply XML patches
  without the PS Patch System, placing its code around them. `ps5-fg-loader.txt`'s `code area:` lines say what uses
  each part of the area.
- **Rainbow colours in the headset** (blue, cyan and magenta speckle; the HUD looks right). The game outputs HDR and
  VIVR read it as SDR. Turn HDR off (Settings > Screen and Video > Video Output > HDR). To keep HDR on, create
  `/data/vivr/ps5-fg-hdr` instead (applies at once). The headset shows a hint when it can't tell.
- **No VR this time** (a notification): the game lost its PS VR2 mark. Send `vr-enable.elf` again with the game
  closed.
- **Frame generation loads 25 s after the world** (a notification says so): a debugger payload (ps5debug) is
  running. That wait avoids a crash at launch with tools that write into the game; create
  `/data/vivr/ps5-fg-nodbgwait` to skip it.
- **The FM radio mod** (mastersword64's): VIVR shows its panel on the TV and passes it the controller there, as
  upstream frame generation does; in VR the panel shows on the TV only. VIVR keeps an empty `/data/ps5-lsfg/` folder
  so the radio sees it — leave it there, or the radio writes over VIVR's data in the game's memory.
- **Your own music on 01.003.001:** [Radio 305](https://github.com/ZackBeal/radio305-ps5) (v1.1.1-alpha.2 or newer) is a
  separate mod that plays through the game's own radio. By its source it should not get in VIVR's way, but the
  two have not been tried together yet. GTA6-FM only supports 01.002.001.

## Known issues

- **Occasional crashes.** The game has crashed now and then with no cause found. Two crashes followed a windows-down
  on the wheel, which is why Windows is off by default.
- **GPU budget.** Busy places (clubs, dense downtown) can go over budget at higher render scales; the headset then
  gets fewer new frames and judders.
- **Resolution changes** apply on a new game launch. You can change them without reinstalling.
- **Stick turns** smear more than head turns, even with VR 3D & head > Stick turns at ROTATE (the default).
- **Rain** looks flat and large: the game draws falling rain without depth.
- **HUD depth.** Prompts, markers and subtitles sit just in front of the nearest surface beside them, so their depth
  changes with the scene. The HUD drawn in view is flat.
- **Menus and pauses** show flat and smaller, fixed where you were looking.
- **The phone.** Leaning with the phone out, nearby characters' hair can drift off their heads.
- **HUD detection.** HUD in view relies on VIVR finding the game's UI layer by itself (the VR log's
  `hud:` lines say whether it did; [docs/SETTINGS.md](docs/SETTINGS.md), `ps5-fg-vr-uifind-off`, `ps5-fg-dcbdump`).

## Logs

All logs are under `/data/vivr/`. Include the relevant session, firmware, game version, input and
target sizes and the selected generation mode in a report. Review logs before sharing them.

| File | Contents |
|---|---|
| `ps5-fg-loader.txt` | the launch: VR or flat and why, game checks, the patches applied. After the game closes, the launcher arms again and this report moves to **`ps5-fg-loader-prev.txt`**: send both |
| `ps5-vr.txt` | Headset startup, tracking and timing. With timing enabled, check `dequeued`, `planned holds` and `holds`. The previous launch is in `ps5-vr-prev.txt`. |
| `ps5-worker.txt` | QSSR initialization, GPU completion counts, frame generation, vehicle spawns and flight. |
| `ps5-fg-events.txt` | frame pacing anomalies (`ps5-fg-events-prev.txt`: the launch before) |
| `ps5-fg-auto.txt` | the auto launcher |
| `ps5-hotas.txt`, `ps5-wheel.txt`, `ps5-wheel-usb.txt` | the flight stick, the wheel, the wheel's spring and rumble |
| `ps5-vi-vr/vr-enable.txt` | `vr-enable.elf` |

## Uninstall

- **VR off:** VR headset OFF on the menu's main page (on the TV), or create `/data/vivr/ps5-fg-vr-off`. Frame generation on the TV keeps
  working.
- **Clear the PS VR2 bit:** create `/data/vivr/ps5-vi-vr/vr-disable`, then send `vr-enable.elf` again. The database
  backup it made is in `/data/vivr/ps5-vi-vr/`.
- **Remove everything:** delete `/data/vivr/`.

## Building from source

1. Build as [BUILD.md](BUILD.md) describes; VR is built in with `G6_MVFG=1`.
2. Build the payload with `TESTER=1` (no `Lossless.dll` inside), then wrap it in the auto launcher:

   ```
   PAYLOAD=native/one/ps5-fg-tester.elf OUT=ps5-vi-vr-auto.elf bash native/auto/build.sh
   ```

3. `vr-enable.elf`: `PS5_PAYLOAD_SDK=… bash native/vr-enable/build.sh` (fetches SQLite 3.54.1 and checks its hash).

[VR-DESIGN.md](VR-DESIGN.md) has the VR design and the measurements behind it. Working with an AI coding agent? Point
it at [AGENTS.md](AGENTS.md).

## Credits and license

**License:** GPL-3.0-or-later ([LICENSE](LICENSE)).

VIVR builds on, and took references from, these projects and people:

- **[Swordpdf/ps5-mvfg](https://github.com/Swordpdf/ps5-mvfg)** — the base: frame generation, the loader, the menu,
  FSR3 and LSFG support, by Swordpdf and the ps5-mvfg contributors. From its pull requests: native 13.60 support
  ([#26](https://github.com/Swordpdf/ps5-mvfg/pull/26)), the command-buffer probe that found the game's UI layer
  ([#138](https://github.com/Swordpdf/ps5-mvfg/pull/138), idarius), live render-size switching
  ([#157](https://github.com/Swordpdf/ps5-mvfg/pull/157), ljk1291) and PSSR at 35 %
  ([#164](https://github.com/Swordpdf/ps5-mvfg/pull/164), bsk193).
- **HLA-PSVR2 and Ghost-VR** by theghostonline (GPL-3.0) — how to drive the PS VR2 from a game.
- **[ZiZc3/VI-Patch](https://github.com/ZiZc3/VI-Patch)** — first person and its field of view, no vignette, no depth
  of field, no motion blur, skip intro, and the render resolution patches with HSgod. The 40 fps timing
  changes are by ZiZc3, Criminal and HSgod.
- **[Clippy95/VI.QSSR](https://github.com/Clippy95/VI.QSSR)** — reference for texture mip bias, projection jitter, exposure, native inputs and map history.
- **Longshot-PS5 and Mihawk's PS5_Vulkan QSSR bridge** — native dispatch and image format reference.
- **[HSgod/ps5-fpsunlocker-gta6](https://github.com/HSgod/ps5-fpsunlocker-gta6)** (GPL-3.0) — the GPU headroom,
  volumetrics, BVH and sun shadow map sites.
- **Game patch authors:** Criminal and Raul (the PS5 preset with PSSR), OverkillLabs3 (no dark edges), NBT, EizoVoid
  and leomars32012-cyber (PSSR 35 %). Per-patch credit is in [patches/PPSA38500.xml](patches/PPSA38500.xml).
- **[Kuroosh/vice-mod-menu-ps5](https://github.com/Kuroosh/vice-mod-menu-ps5)** — the vehicle spawner and player
  addresses.
- **[voidgrain/vice-suite](https://github.com/voidgrain/vice-suite)** — the engine calls behind Fly like Superman.
- **Leonida Menu** — a reference for the game's vehicle controls.
- **01.003.001 addresses:** [FGNG](https://github.com/Swordpdf/ps5-fgng) 1.0.1 (GPL-3.0),
  [Leonida Enhanced Edition](https://github.com/lowbit/leonida-enhanced-edition) 3.4.0 (GPL-3.0), VI.QSSR, OpenLeonidaMenu,
  the ps5-mvfg 0.9 port and [rawaim](https://github.com/soldsawn/ps5-gta6-rawaim).
- **[shadPS4](https://github.com/shadps4-emu/shadPS4)** — the PS4 / PS5 pad data structures for the wheel and flight
  stick.
- **[diegobarbosaa/OmniPad-PS5](https://github.com/diegobarbosaa/OmniPad-PS5)** — talking to USB devices on 13.60, used
  for the wheel's force feedback.
- **[AMD FidelityFX SDK](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK)** (MIT) — FSR 3.1, optical flow
  and RCAS sharpening.
- **[ps5-payload-dev/sdk](https://github.com/ps5-payload-dev/sdk)** and
  **[elfldr](https://github.com/ps5-payload-dev/elfldr)** — the payload toolchain and loader.
- **[Pharaoh2k/ps5debug-NG](https://github.com/Pharaoh2k/ps5debug-NG)** — live memory reads during research.
- **SQLite** (public domain) — in `vr-enable.elf`.

Lossless Scaling's `Lossless.dll` is not included; the TV's optional LSFG generator needs your own copy (Lossless
Scaling 3.2.2.0) in `/data/vivr/ps5-lsfg/`.
