<p align="center"><img src="docs/vivr-logo.png" alt="VIVR" width="520"></p>

# VIVR QSSR for GTA VI

[![ko-fi](https://ko-fi.com/img/githubbutton_sm.svg)](https://ko-fi.com/Z1Z12DEHSE)

Play GTA VI in stereo on PS VR2 with head tracking, eye-tracked foveated rendering of the
eye images and an in-headset menu. This fork of [VIVR](https://github.com/thenayr/vivr)
targets **base PS5 and PS5 Slim on firmware 13.60** with **PPSA38500 version 01.002.001**.
PS5 Pro and other firmware or game versions are unsupported.

**[Download v0.3.1-dev.4 (prerelease)](https://github.com/JohninNL1/VIVR-QSSR/releases/tag/vr-v0.3.1-dev.4)**
 · [Install](#install) · [Prepare your QSSR module](docs/qssr.md#prepare-the-qssr-module)
 · [Settings](docs/SETTINGS.md) · [Hardware results](docs/qssr.md#dev4-tv-picture-and-presentation-cost)

## Start here

The default VR profile is **QSSR 40→60**. VI aims for 40 game frames per second at 1280 × 720.
QSSR reconstructs a 2560 × 1440 scene. BLEND 60 uses motion and depth to target 60 new
stereo pairs per second. PS VR2 handles the intervening panel refreshes. Leave forced 120 Hz
TV output and external FPS and resolution patches off.

| What you want | Game FPS | Frame generation |
| --- | ---: | --- |
| Default 40→60 | 40 | BLEND 60 |
| Fewer interpolation trails, 40→40 | 40 | OFF |
| More game-frame time, 30→60 | 30 | BLEND 60 |
| No interpolation at 30 fps | 30 | OFF |

**New in DEV.4.** Use **VR picture → TV picture → OFF** to skip the TV copy during stereo play.
The TV stays black while the headset menu remains available. ON is the default.

At 720p → 1440p, **Graphics → QSSR settings → QSSR picture**
offers ENHANCED and CONTROL. ENHANCED uses Balanced texture detail, scene exposure measurement,
reversed depth, matched jitter, 15% scene sharpening and 50% eye sharpening. CONTROL restores
the earlier reconstruction settings. Relaunch VI after changing these rows.
This release fixes the automatic exposure fallback to TAA in v0.3.1-dev.2. See [the comparison guide](docs/qssr.md#720p--1440p-picture-controls).

**Experimental.** [4K TEST](docs/qssr.md#experimental-720p--4k) adds 720p → 2160p under
**Graphics → QSSR settings → QSSR target**. It applies on relaunch. The v0.3.0 release
does not include this option. The default stays at 1440p.

**Bring your own `libScePsmlMfsr2b.prx`.** The release includes two ELF payloads and checksums.
The QSSR module is separate. If the check fails, the game uses its own upscaler.
Upgrading from alpha.1 requires the [VI-compatible module](docs/qssr.md#prepare-the-qssr-module).

Hold the **touchpad for 0.6 seconds** and open **Graphics → QSSR settings**. Close and relaunch
the game to apply changes. To recenter, face forward and **hold Options for 0.6 seconds**.

**What we measured.** The v0.3.0-dev.7 test on a base PS5 averaged **39.21 game fps** at 720p → 1440p
with generation **OFF**. The player reported more comfort and less ghosting at night in the headset.
With BLEND 60, [DEV.4 testing](docs/qssr.md#dev4-tv-picture-and-presentation-cost) measured
37.81 game fps with TV picture ON and 38.30 with it OFF. Skipping the copy cut presentation
work, but the game rate varied with the scene. Sustained 60-pair delivery remains unverified.

> **Exit stability is unresolved.** The console became unreachable after an automated VI close
> in an earlier CONTROL test. The launcher now waits 30 seconds before rearming. The console
> stayed reachable after five test exits. The original cause remains unknown.

> **Experimental VR software.** The older v0.3.0-dev.4 build at 900p → 1440p targeting 40→120 produced a
> blackout and shaking. The cause remains unresolved. Stop using the headset if the picture
> blacks out or becomes unstable.

## Contents

- [What it is](#what-it-is)
- [Disclaimer](#disclaimer)
- [Requirements](#requirements)
- [Install](#install)
- [Controls](#controls)
- [Customization](#customization)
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

- **QSSR 40→60 by default.** Adjust Game FPS, Frame generation, Render resolution and QSSR
  target independently. The 120 Hz headset panel runs with 60 application submission slots.
  Selecting STOCK restores the original VR scheduler, normally 30 game fps and 90 Hz output.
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

- **A base PS5 on firmware 13.60.** The launcher and loader reject other firmware and PS5 Pro.
- **A jailbreak with kstuff**, and an ELF loader (elfldr on port 9021, or a payload manager).
- **The game, version 01.002.001** (PPSA38500), with its own eboot.
- **A PS VR2**, connected by USB and set up, for VR.
- Optional: a PS4 / PS5 **flight stick** or a **Logitech G29** steering wheel.

## Install

Download [the v0.3.1-dev.4 prerelease](https://github.com/JohninNL1/VIVR-QSSR/releases/tag/vr-v0.3.1-dev.4).
Use the matching source archive for the module preparation helper. Verify the ELF downloads
against `SHA256SUMS`. With the game closed, [prepare your own QSSR module](docs/qssr.md#prepare-the-qssr-module)
and copy the verified **930,266-byte** VI package to `/data/vivr/libScePsmlMfsr2b.prx`.
The Longshot package has the same size and a different hash. STOCK and plain 60 FPS also
work without a QSSR module.

1. **Mark the game as a PS VR2 app (once).** With the game closed, send `vr-enable.elf` to your ELF loader. It sets
   the "PS VR2 supported" bit in the system's app database, backing the database up first to `/data/vivr/ps5-vi-vr/`.
   A notification says whether it worked. A system database refresh can undo the bit (it was lost once after a
   kstuff reinstall): a launch with the headset then stays on the TV with a notification, *no VR this time*; send
   `vr-enable.elf` again.
2. **Send `ps5-vi-vr-auto.elf`** once per console boot, or put it in your payload manager's autoload. It stays
   resident and arms every game launch. Wait for the notification. A clean VR install selects
   **40→60 BLEND**. Existing saved profile and generation settings take priority. To set the default
   on an older install, select QSSR, Game FPS 40, BLEND 60, AUTO render and 1440P target.
3. **Start the game with the headset on.** VR and head tracking are on by default. The headset switches to the game
   when you reach the game world; a few seconds later the menu opens by itself in the headset on the disclaimer
   (first launch only): accept it with Cross. Hold the touchpad for 0.6 s to open the menu again.

The game still launches flat whenever the PS VR2 is off or unplugged at launch, so you can play on the TV without
changing anything. To stay on the TV with the headset on, set **VR headset** OFF, the first row of the menu's main page
on the TV. Give the console at least 20 seconds after closing the game before replacing a resident
launcher. Never replace a payload during gameplay.

The v0.3.1-dev.4 launcher waits 30 seconds after VI exits before arming again.
If another title is running then, it waits until the display is free. Before a quick
relaunch, check for a new `frame generation armed` line in `/data/vivr/ps5-fg-auto.txt`.
A launch during that wait can miss frame generation and VR. The first launch after
sending the launcher has no extra delay.

**Verify the launch.** Look for `launch: VR` in `/data/vivr/ps5-fg-loader.txt` and advancing
`QSSR: GPU completed` entries in `/data/vivr/ps5-worker.txt`. A QSSR menu selection alone
does not confirm reconstruction. If ps5debug is running, allow another 25 seconds after the world loads.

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
| **VR graphics** | VR profile, QSSR settings or stock Render resolution, Draw distance, Volumetrics, GPU headroom, Reset |
| **QSSR settings** | Game FPS, Frame generation, Render resolution, QSSR target, Stereo path and QSSR picture when available |
| **Peripherals** | Wheel rumble, Wheel spring, Wheel dead zone, Force push to start, Windows (unstable) |
| **Spawn vehicles** | Fly like Superman (OFF / ON / NO CLIP), Helicopters, Planes, Cars, Motorcycles |

Without the headset the main page has the TV's rows (VR headset, Preset, Mode, Generator, Sharpness, Tuning, Game
patches, Spawn vehicles). Game patches holds the overlay, motion blur, skip intro logos, Graphics (the TV's render
resolution and draw distance), your own XML patches, VR settings (with VR graphics inside, to set them before a VR
launch) and Peripherals.

### Base PS5 frame rates

| Game FPS | Frame generation | Target new pairs per second |
| --- | --- | --- |
| 30 | OFF | 30 |
| 40 | OFF | 40 |
| 30 | BLEND 60 or WARP 60 | 60 |
| 40 | BLEND 60 or WARP 60 | 60 |

To check ghosting, leave the render and target sizes fixed and start with OFF. Compare the same
movement with BLEND 60. WARP 60 is an experiment for double edges and can introduce visible jumps.
Read [the evidence and limitations](docs/frame-generation-comparison.md).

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

A few options have no menu row: comfort third person for scripted moments and 6DoF movement (both on by default;
`ps5-fg-vr-comfort-3p-off` and `ps5-fg-vr-6dof-off` turn them off), and the headset's 120 Hz mode (`ps5-fg-vr-hz`). Every settings file, the VR patches applied at a
VR launch and the full graphics table per console and preset are in [docs/SETTINGS.md](docs/SETTINGS.md).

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
  HDR on the picture is softer and costs more GPU time. For dark scenes raise the game's brightness or VR picture >
  Dark-area lift.
- **Switch the headset on before starting the game.** Started with it off, the game launches flat; switching it on
  mid-game starts VR without the VR graphics settings.
- **Leave external frame-rate patches off in VR**. The QSSR 40 fps setting manages its own 40 FPS timing. Stock VR holds the game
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

The full technical breakdown, with the timings: [docs/HOW-IT-WORKS.md](docs/HOW-IT-WORKS.md).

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
corrects head rotation at display time. Latency has not been measured on DEV.7.

### Which game rate should I use?

30 fps gives the game and stereo work 33.3 ms per frame. At 40 fps they have 25 ms.
Check the PAIRS counter and missed flips before judging how smooth a mode is.

## Troubleshooting

- **The headset shows the game as a flat screen and the menu never opens.** That is the PS VR2's cinematic mode: VIVR
  did not start. Look for a VIVR notification at launch; it says why. Check the game version (on the home screen,
  the game > Options > Information): it must be exactly **01.002.001**. Check the firmware (13.60), and that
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
| `ps5-vr.txt` | the VR output: headset start, tracking, timings (`ps5-vr-prev.txt`: the launch before) |
| `ps5-worker.txt` | the frame generator, vehicle spawns, Fly like Superman |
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
