<p align="center">
  <img src="docs/osx360.png" alt="OSX360" width="250">
</p>

# OSX360 drivers for Mac OS X Tiger

This fork of [osx360/osx360-drivers](https://github.com/osx360/osx360-drivers) extends the Xbox 360 kernel extensions from the original [OSX360 project](https://github.com/osx360). The project runs PowerPC Mac OS X Tiger 10.4.11 on the Xbox 360 Slim. The fork works on Ethernet reliability, native HDMI, a GPU driver for the Xenos chip, the system controller's sensors, audio, AltiVec, and more than one processor. All hardware results on this page are from one Xbox 360 Slim.

## Where the project stands

State on 2026-12-14. The fork began on 2026-11-21, on top of the original drivers written between June and October 2026. Tiger boots to the desktop on **three processors** since 2026-12-14: the default profile `l3s` runs hardware threads 0, 2 and 4, one on each of three cores. That rests on one night of 420 minutes under load without a stop; more than that (the first core's second thread, a fourth processor, six) still ends in a stop of the whole console after minutes to hours, and that is the largest open problem. The GPU driver is in `main`, and the default boot now loads its two kernel drivers from the boot archive; the desktop drawn by the GPU (level 2) is switched on for a session, not in the default. The work now is OpenGL for applications: Chess is drawn by the GPU and looks the same as under Apple's renderer, and Quake 3 Arena is the named goal. On 2026-12-13 Mac OS X Leopard (10.5.8) reached its desktop on the console and its Ethernet worked with our driver; it is a test and is set aside for now. [How the default is made](https://github.com/blub3/osx360-drivers/blob/main/docs/default-boot.md)

| Area | State | Last shown on the console |
| --- | --- | --- |
| Boot to the desktop, three processors | Works. The default profile is `l3s` since 2026-12-14 (10:44): the drivers of `au11` with three processors started from the boot, and `XenosGPU` and `XenosAccel` loaded from the boot archive. `main`'s own source still starts one processor; the three come from keys in the boot archive. [How it is made](https://github.com/blub3/osx360-drivers/blob/main/docs/default-boot.md). Before it: `a3p` (three processors, without the GPU drivers) from 07:20 the same day, and `au11` (one processor) from 2026-12-13 08:36, which is the way back to one processor. | 2026-12-14 |
| Start from the eject button, without the Aurora dashboard | Works. | 2026-12-13 |
| USB SSD with the Tiger system, USB boot stick | Works. | 2026-12-13 |
| Ethernet, Tiger | Works. Transmit fault fixed; tested with 72 MiB in one SSH session. | 2026-12-13 (in each run's health check) |
| HDMI at 720p and 1080p, chosen at boot | Works. A TV confirmed both modes. | 2026-11-21 (both), 2026-12-12 (1080p) |
| Audio, Tiger | Works. The new `XenonAudio` is in `main` and in the default profile since 2026-12-13. In listening rounds five of five test sentences were whole and clean, on 2026-12-12 and 2026-12-13. With the older driver the first 0.5–1 s after silence was not heard. Not tested: a sentence as the first sound of a boot. | 2026-12-13 |
| Temperatures of CPU, GPU, EDRAM and chassis | Works. Read from the system controller. | 2026-12-07 |
| dcbz patcher | Works, fast scan on. | 2026-11-24 |
| GPU, accelerated desktop with the driver loaded by hand (level 1) | Works on the test scenes. 95.6 % of their updates drawn fully on the GPU. Window moves of 800 × 600 and larger stay on WindowServer's own path. | 2026-12-11 |
| GPU, desktop on the GPU from the first login (level 2) | In test. The OpenGL plug-in of level 2 (GLD r19) is in `main` since 2026-12-14 (10:23); the default boot loads the two GPU drivers, and level 2 is switched on for a session by a script. On the default's three processors, in a session of 13 minutes (10:31 to 10:44): 4,662 updates, all drawn by the GPU, 0 give-ups, and the owner's look of 11 minutes: everything worked, the sound clean. On a test profile with three processors, 92 minutes (07:41 to 09:13, about 71 of them drawing): 13,017 updates, all drawn by the GPU, 0 give-ups, no stop. Hours of level 2 in use are not shown. | 2026-12-14 |
| AltiVec | In progress. Of 175 AltiVec instruction forms tried on the Xenon, 150 work, 22 trap and 3 differ as the manual allows. The 22 trapping forms are emulated in the kernel by `XenonPlatform`, switched on by a key in test profiles (not in `main`): on 2026-12-07 a Tiger desktop ran 889 s with 32.2 million emulated instructions and 0 mismatches counted, and on 2026-12-13 the Leopard desktop came up with it switched on. | 2026-12-07 (Tiger), 2026-12-13 (Leopard) |
| More than one processor | **Three work, more is open.** Three processors (hardware threads 0, 2 and 4) are the default since 2026-12-14: a night of 420 minutes under a load of six processes started every 2 seconds ran without a stop (2026-12-13 23:37 to 2026-12-14 06:37; with earlier runs of the same three, 920 minutes without one). One night is not a proof: what it shows is a mean time to a stop above 140 minutes (95 % confidence). With level 2 drawing on three processors about 110 minutes are behind it. Every setting that includes the first core's second thread, a fourth processor or six has stopped in a test, or has not run long enough to be trusted. | 2026-12-14 |
| A stall on the default boot | **Open, cause not known.** On 2026-12-14 at about 16:27, after 6 hours of use of `l3s` (42 GUI restarts and six Quake 3 runs that day), new logins stopped; ping and TCP still answered, the kernel was alive, until the owner switched the console off and on. The disk's write path had stopped: log lines written and never on the disk. By its picture it is not the stop with more processors (there the network went too). A GUI restart under the running screen saver passed the same evening; one stall in 44 stops so far. | 2026-12-14 |
| Clock | The console's clock runs about 2,500 ppm slow (9 s an hour) under the default, as under the earlier profiles. A fix in the firmware's time-base value is built and not yet started. | 2026-12-14 |
| OpenGL for applications on the GPU | **In test, not passed.** On 2026-12-14 the first frames in a real GL window were drawn by our GPU driver, and the test scene passes in a window (8 of 14 frames on the GPU, all 14 pictures equal to Apple's renderer's). Chess is drawn by the GPU for 95 of 96 frames, and by the owner's eye it looks the same as under Apple's renderer. The picture check is not passed: 0.37 % of the view differs by more than 8 levels, against a bound of 0.1 %. It is not faster yet: while a piece moves, 0.80 s a frame on the GPU path against 0.70 s on Apple's software renderer. Quake 3 Arena, the named goal, runs windowed on Apple's software renderer at 1.3 frames per second; its frames reach our driver, but none of them is drawn by the GPU during play (one while loading); the second texture unit is next. | 2026-12-14 |
| Mac OS X Leopard | **At the desktop and on the network, in test; not usable day to day yet.** On 2026-12-13 Leopard (10.5.8) came up to its desktop on the console from a Leopard disk, in a test profile (`lap1`; login at the console at 21:38; the owner reported that after some time nearly all of the desktop came up). One processor, software graphics. Earlier test runs of the day had found the root disk ("BSD root: disk2s3") and then ended in the console's own error screen (E 68). The reading of the day, not proved, is that Leopard's first process died on an AltiVec instruction; in `lap1` the kernel emulates such instructions, and there was no illegal-instruction line and no crash report. **Ethernet works** with our `XenonEthernet`: loaded by hand on the running system (22:57), one interface at 100 Mbit full duplex, an address by DHCP in 1 s, the router answered 3 of 3, then an SSH login from the development PC. It had not loaded at the start because its driver family is not in Leopard's start set, so the copy in the boot archive cannot link before the root disk. The driver is now installed on Leopard's disk; that it loads by itself at the next start is expected, not shown. **Sound:** our sound driver loads and plays without an error; whether it can be heard is not checked yet. **Limits:** slow, with 272 MB for the system and heavy paging; one processor; software graphics only, no GPU acceleration; no NVRAM; no host UUID (several background programs log an error); the boot messages are lost in a flooded message buffer. Fixes for two of these are built and wait for a start. The owner set Leopard aside on the morning of 2026-12-14 until told otherwise. The platform changes for Leopard are on test branches (`platform/leo5-pmtree-av`, `platform/leo6-refresh-uuid`), not in `main`. See the [firmware page](https://github.com/blub3/openbios). | 2026-12-13 |
| Installing Tiger from DVD onto the console's USB SSD | **Open.** The installer sees and formats the disk. Installing onto it remains open. | not tested again |
| Internal SATA disk and DVD drive, Wi-Fi, game controllers | **Open.** The SATA driver is the original project's and was not tested by this fork. Wi-Fi and controllers have no driver. | – |

**How the work is done.** [blub3](https://github.com/blub3) owns the console, starts every boot by hand (Aurora, XeLL, OpenBIOS, Tiger), watches the runs that need eyes and takes the decisions. The code and the documents are written with AI coding agents: Codex for the first three days, Claude since 2026-11-23. Several agents work at the same time, each on its own part. A result counts only when it was measured on the Xbox against criteria written down before the run. Results from the build host or a software model are named as such.

## The open problem: more than one processor

Tiger can start the other five hardware threads, and they run work in parallel (six busy processes took 3.8 s each against 2.5 s for one, on 2026-11-25). But the console then stops, all of it at once, the network too:

- Six processors: stops after 25 to 48 minutes in four runs on 2026-12-07 and 2026-12-08. A run of 121 minutes on 2026-11-25 could not be repeated.
- Three, four or five processors that include both threads of the first core: stops after 2 to 316 minutes in most runs. Exceptions: the first core's two threads alone ran 120 minutes, and in a profile with extra marks in the lock word three processors ran 20 and 120 minutes (five still stopped after 4.6 minutes with the marks).
- Without the first core's second thread no run has stopped: two processors ran 120 minutes, three on three cores ran 480 minutes once and, on the default's drivers, 420 minutes on 2026-12-14, four ran 480 and 163 minutes. Three of these runs, on profiles that record state for the analysis, add up to about 19 hours. Every stop so far had both threads of the first core running. A run is not a proof.
- On 2026-12-13 a read of the thread control and priority registers and the forward-progress timer gave the same values on every core, the first core included. What sets the first core apart is its load: all device interrupts go to it.
- In the stops where it could be read, the lock Tiger takes around the TLB flush (`tlbie`, `tlbsync`, `ptesync`) was held by a thread of the first core. Why that thread does not leave the lock is not known.

Three processors on three cores (hardware threads 0, 2 and 4) are the default since 2026-12-14, on the owner's decision after the night of 420 minutes; a fourth processor, any of threads 1, 3 and 5, and more than one processor on any other profile need the owner's words for each run. The cause of the stop is not found. [Processor log](https://github.com/blub3/osx360-drivers/blob/main/docs/platform-log.md) · [SMP design](https://github.com/blub3/osx360-drivers/blob/main/docs/smp-design.md)

## Latest milestones

Newest first. Each one has its numbers in the commit or the document it links to.

| Date | Milestone |
| --- | --- |
| 2026-12-14 | **Chess drawn by the GPU, watched by the owner** (a run of 90 s on Apple's renderer and one of 90 s through our driver): 95 of 96 frames drawn by the GPU, and the owner saw no difference between the two. The picture check did not pass: 0.37 % of the view differs by more than 8 levels against a bound of 0.1 %, mostly along two rows of pixels that the owner did not see. Not faster yet: while a piece moves, 0.80 s a frame on the GPU path against 0.70 s on Apple's software renderer, and most of a frame is CPU work before any GPU work (a reading, not measured by stage). The first run earlier that evening drew 30 of 31 frames on the GPU. In test; the plug-in is not in `main`. |
| 2026-12-14 | **Quake 3 Arena, the owner's named goal for OpenGL** (named at 11:04): installed, and it plays its demo windowed (640 × 480) on Apple's software renderer at 1.3 frames per second (1.33, and 1.32 measured again with the screen saver off). Since the evening its frames reach our driver (308 frame ends in the run). None is drawn by the GPU during play yet: every one is refused at the state of texture units 1 and 2, probably the game's lightmaps on a second texture unit that our driver does not have (a reading). That is the next piece of work. |
| 2026-12-14 | **OpenGL in a real window: the first frames drawn by our GPU driver** (11:44: 2 of 14 frames of the test scene, copied into the window and swapped, exact against Apple's renderer) and **the test scene passes in a window** (12:11: 8 of 14 frames on the GPU, all 14 pictures equal to Apple's, depth and textures included; the run passed the six criteria written before it). In test; not in `main`. |
| 2026-12-14 | **Level 2's plug-in merged into `main`** (GLD r19, 10:23) and **the default boot loads the two GPU drivers** (10:44, profile `l3s`): the owner kept it as the default after a look of 11 minutes (everything worked, the sound clean). 4,662 updates in 13 minutes on the default, all drawn by the GPU, 0 give-ups. Level 2 itself is switched on for a session only. [Merge](https://github.com/blub3/osx360-drivers/commit/85f9a83) |
| 2026-12-14 | **Level 2 on three processors, 92 minutes** (07:41 to 09:13, a test profile, nobody at the console): 13,017 updates, all drawn by the GPU, 0 give-ups, no stop. About 71 of the 92 minutes were drawing; the rest ran behind the screen saver. |
| 2026-12-14 | **Three processors are the default** (07:20, profile `a3p`; with the GPU drivers `l3s` since 10:44). The night before, the three (hardware threads 0, 2 and 4) had run 420 minutes under a load of six processes started every 2 seconds, from 23:37 to 06:37, without a stop. One night is not a proof. The way back to one processor is `au11`. |
| 2026-12-14 | **A stall on the default** (about 16:27, after 6 hours of use): new logins stopped, ping and TCP still answered, until the owner's power cycle. The cause is open; by its picture it is not the stop with more processors. A GUI restart under the screen saver passed the same evening. |
| 2026-12-14 | The console's clock runs about 2,500 ppm slow (9 s an hour), measured again on the default. A fix in the firmware's time-base value is built and not yet started. |
| 2026-12-13 | **Level 2: a watched survey of eleven actions** on the desktop drawn by the GPU, in a test profile (23:15 to 23:30): drag, resize, Exposé, Dashboard, menus, a sheet, zoom, QuickTime video, Safari scrolling, the Dock, typing. The owner reported that everything worked, the QuickTime video included, and named no defect. The check: 1,880 updates, all drawn by the GPU, the direct check exact, none given up. Speed is still not smooth. In test; the plug-in version of this run is not in `main`. |
| 2026-12-13 | **Ethernet works under Leopard with our `XenonEthernet`** (22:57, loaded by hand on the running system): one interface at 100 Mbit full duplex, an address by DHCP in 1 s, the router answered 3 of 3; an SSH login from the development PC followed. It had not loaded at the start because its driver family is not in Leopard's start set. The driver is now on Leopard's disk; loading by itself at the next start is expected, not shown. Sound: our driver loads and plays without an error; the listening check is owed. |
| 2026-12-13 | **Mac OS X Leopard reached its desktop on the Xbox 360 for the first time** (login at the console, 21:38), in a test profile with the AltiVec emulation switched on in the kernel. The owner reported that after some time nearly all of the desktop came up. One processor, software graphics, slow (272 MB for the system, heavy paging). Not usable day to day yet. |
| 2026-12-13 | **First application frames drawn by our own GPU driver** (17:56 to 17:58): 6 of 14 scenes of a test set, among them the first textured ones (2 of 14 in the morning). 12 of 14 scenes match Apple's renderer's picture; two do not yet (texture sampling on texel boundaries; a small filtering difference). A test set, not a real application; the check did not pass as a whole. |
| 2026-12-13 | The Dock under Quartz Extreme on the GPU, in a test profile: every build of the day was pixel-exact, and the genie animation is still slow, under 2 updates shown per second in five test rounds. The cause as read so far: each update copies the window's picture to the GPU again. Not the default; not in `main`. |
| 2026-12-13 | **Leopard found its root disk** (about 11:10, test profile `lgp1`, two runs): the kernel text ends "BSD root: disk2s3, major 14, minor 5". The fix registers power-managed devices under their own nub (key `XenonPMTreeByNub`, off by default, branch `platform/leo4-pmtree`). Then each run ended in the console's own error screen (E 68) shortly after; the cause was not known then. No desktop in these runs. |
| 2026-12-13 | The default boot profile is `au11`: the drivers of `rfsen` with the new `XenonAudio`, set at 08:36. |
| 2026-12-13 | **Leopard's kernel started on the Xbox 360 for the first time** (08:32). The firmware had sent every USB disk command with a wrong length byte; with that corrected, in a test firmware, it read the Leopard disk and BootX loaded the kernel. Our platform, screen and sensor drivers start under it. It stops at "Still waiting for root device", because Apple's USB 2.0 driver reports an error on both controllers. In test; ran once. ([firmware page](https://github.com/blub3/openbios)) |
| 2026-12-13 | A watched level 2 test with a newer GLD plug-in and its filter setting: dragging and resizing better than the evening before, the drive windows' animation mostly visible, the Dock still slow. In test, not in `main`. |
| 2026-12-13 | `XenonAudio` `au11` merged into `main`: work on the lost start of a sound after silence, the time base from the audio clock, and five settings on in the plist. Two listening rounds on one processor (2026-12-12 and 2026-12-13): five of five test sentences whole and clean each time. [Merge](https://github.com/blub3/osx360-drivers/commit/14f6f04) |
| 2026-12-13 | The firmware waits for a USB disk plugged in after XeLL. Tiger started from an SSD plugged in at that moment. In test, on firmware branches. |
| 2026-12-12 | Level 2: in a test profile the GPU driver is part of the boot archive and Tiger's desktop is drawn by the GPU from the first login. Five of five starts passed the check, for example 136 of 136 updates shown by the GPU in the fifth. By eye, dragging and resizing are slow but usable, and parts of the Dock and Finder animations are missing. |
| 2026-12-11 | The GPU driver `XenosGPU` (b23), the OpenGL plug-in `XenosGLD` and `XenosAccel` merged into `main`. Level 1 passed on the test scenes: 95.6 % of the updates drawn fully on the GPU. In a watched run on 2026-12-07 nothing tore, flickered or drew half. [Merge](https://github.com/blub3/osx360-drivers/commit/ae60570) · [Level 1 result](https://github.com/blub3/osx360-drivers/commit/a52188e) · [b23](https://github.com/blub3/osx360-drivers/commit/c5b75d0) |
| 2026-12-11 | Also merged: `XenonStats`, a menu bar tool for load, memory, network and temperatures; packet counts for `netstat -i` (not in the default archive); the start without the white display error (`XenonFBSwitchFirst`, off by default); the AltiVec test program, the G5's reference and the emulator. [XenonStats](https://github.com/blub3/osx360-drivers/commit/575751c) · [AltiVec](https://github.com/blub3/osx360-drivers/commit/38171ab) |
| 2026-12-07 | Default profile `rfsen`: the screen copy in bands (measured on 2026-12-06: longest ping answer 8.4 ms, 290 ms before, at 720p) and the temperature poll. [Screen copy](https://github.com/blub3/osx360-drivers/commit/8cf146b) · [Temperatures](https://github.com/blub3/osx360-drivers/commit/57f49da) |
| 2026-12-06 | The eject button starts Mac OS X from "off", without the dashboard. XenonSMC reads the temperatures (idle: CPU 65.0, GPU 61.2, EDRAM 56.7, chassis 37.8 °C). |
| 2026-12-04 | GPU: the compositor draws into a GPU surface that is shown without reading it back. |
| 2026-11-25 | Six-thread start, the audio fix and the first GPU test drivers merged into `main`. |
| 2026-11-24 | dcbz patcher: pre-scan cut the scan time from 405 µs to 10 µs per page. |
| 2026-11-21 | Ethernet transmit fix and native HDMI switching. |

```mermaid
gantt
    title OSX360 drivers fork, 2026
    dateFormat YYYY-MM-DD
    axisFormat %d %b
    section Platform
    Ethernet fix and native HDMI                    :milestone, 2026-11-21, 0d
    dcbz patcher fast scan                          :milestone, 2026-11-24, 0d
    Audio fix and six-thread start                  :milestone, 2026-11-25, 0d
    Temperatures and eject start                    :milestone, 2026-12-06, 0d
    Default rfsen                                   :milestone, 2026-12-07, 0d
    Default au11 and first Leopard kernel start     :milestone, 2026-12-13, 0d
    Default a3p, three processors                   :milestone, 2026-12-14, 0d
    Leopard at the desktop, Ethernet works          :milestone, 2026-12-13, 0d
    Search for the cause of the stop                :active, 2026-12-05, 2026-12-13
    section GPU
    Driver written on a branch                      :done, 2026-11-25, 2026-12-11
    Merged into main with level 1                   :milestone, 2026-12-11, 0d
    Level 2 starts on the GPU                       :milestone, 2026-12-12, 0d
    Level 2 plug-in merged, GPU drivers in the default :milestone, 2026-12-14, 0d
    Animations and OpenGL for applications          :active, 2026-12-12, 2026-12-14
```

## Xenos GPU driver

The driver stack is in `main` since 2026-12-11. The default boot (`l3s`, since 2026-12-14) loads `XenosGPU` and `XenosAccel` from its boot archive. Level 2 itself, the desktop drawn by the GPU, is not on in the default: the OpenGL plug-in is installed by a script for a session and removed after it.

| Part | What it does |
| --- | --- |
| `XenosGPU` | Kernel driver. Starts the GPU, manages GPU memory, checks every command batch before it runs, contains a hung GPU and shows the screen surface. |
| `XenosAccel` | The accelerator service that WindowServer and OpenGL look for. |
| `XenosGLD` | The OpenGL renderer plug-in. It draws WindowServer's compositing on the GPU. |
| `libxenos` | User-space library for render state, shaders, EDRAM bands and textures. |
| `XenosTestBench` | A Tiger app that runs the hardware tests and keeps their pictures. |

| Level | Meaning | State on 2026-12-13 |
| --- | --- | --- |
| 1 | Accelerated desktop, driver loaded by hand | Passed on the test scenes on 2026-12-11. The limit of 480,000 pixels per update is fitted to those scenes. |
| 2 | Accelerated from the first login, stable for hours, default boot | The first login on the GPU passed five of five starts in a test profile. Hours of use and the default profile are not shown. By the logs, large changing regions cost 40 to 120 ms per update on the GPU, where the CPU path is quicker; some Dock and Finder animations are missing. With the newer plug-in's filter setting (2026-12-13, by eye) the drive windows' animation is mostly visible. The Dock's genie is still slow, under 2 updates shown per second; the cause as read so far is that each update copies the window's picture to the GPU again. A watched survey of eleven actions on 2026-12-13 (drag, resize, Exposé, Dashboard, menus, a sheet, zoom, QuickTime video, Safari scrolling, the Dock, typing) showed no fault by the owner's report; speed is still not smooth. On 2026-12-14 the plug-in of this level (GLD r19) was merged into `main`, and on the default's three processors a session of 13 minutes drew 4,662 updates on the GPU with 0 give-ups (the owner: everything worked). |
| 3 | OpenGL for applications on the GPU | Rasterization, generated shaders and textures are built and tested against the model. On the console, on 2026-12-14: the first frames in a real GL window, the test scene passing in a window (8 of 14 frames on the GPU, 14 of 14 pictures equal to Apple's), Chess for 95 of 96 frames (the owner sees no difference; the picture check is not passed; not faster than software yet), and Quake 3's frames reaching our driver, none drawn by the GPU during play yet. |
| 4 | Release quality | Not started. |

[Roadmap](https://github.com/blub3/osx360-drivers/blob/main/docs/GPU-DRIVER-ROADMAP.md) (written 2026-12-04, its task counts are out of date) · [Architecture](https://github.com/blub3/osx360-drivers/blob/main/docs/GPU-DRIVER-ARCHITECTURE.md) · [Test strategy](https://github.com/blub3/osx360-drivers/blob/main/docs/GPU-DRIVER-TEST-STRATEGY.md) · [Plan and log](https://github.com/blub3/osx360-drivers/blob/main/docs/gpu-driver-plan.md)

## How the console boots

1. The Xbox starts XeLL, from the Aurora dashboard or, since 2026-12-06, from the console's flash by the eject button when the console is off. A restart from Mac OS X still ends in the dashboard.
2. XeLL loads the OpenBIOS firmware file from the USB stick. [Firmware](https://github.com/blub3/openbios)
3. OpenBIOS starts Tiger from the USB SSD with the drivers archive (`mkext`) of the chosen profile.

Each boot profile pairs one firmware file with one driver archive. The default is `l3s` (three processors, the GPU drivers in the archive); [how it is made](https://github.com/blub3/osx360-drivers/blob/main/docs/default-boot.md). [Boot profile index](https://github.com/blub3/osx360-drivers/blob/main/docs/gpu-boot-profiles.md) (the GPU test profiles as read on 2026-11-23; later profiles are named in the plan log) · [SHA-256 manifest](https://github.com/blub3/osx360-drivers/blob/main/docs/gpu-boot-checksums.txt)

## Branches

- [`main`](https://github.com/blub3/osx360-drivers/tree/main) carries what was tested on the console and approved: the Ethernet and HDMI fixes, the dcbz patcher, the audio fix, the processor start code, the sensor poll, the GPU driver stack, `XenonStats` and the AltiVec work in [`altivec/`](https://github.com/blub3/osx360-drivers/tree/main/altivec). Risky features are off by default and switched on by keys in a profile's archive.
- [`gpu/xenos-driver`](https://github.com/blub3/osx360-drivers/tree/gpu/xenos-driver) is where the GPU driver is written, ahead of `main`.
- [`gpu/quartz-extreme`](https://github.com/blub3/osx360-drivers/tree/gpu/quartz-extreme) holds the older GPU test source and build recipes under `gpu/lab`.
- [`claude/smp`](https://github.com/blub3/osx360-drivers/tree/claude/smp) holds the history of the first processor work.

## Read more

[Handoff note of 2026-11-25](https://github.com/blub3/osx360-drivers/blob/main/docs/handoff-gpu.md) (boot stick rules, build and test; its list of open items is older than this page) · [Processor log](https://github.com/blub3/osx360-drivers/blob/main/docs/platform-log.md) · [Audio notes](https://github.com/blub3/osx360-drivers/blob/main/docs/audio-interrupt.md) · [AltiVec work](https://github.com/blub3/osx360-drivers/blob/main/altivec/README.md) · [XenonStats](https://github.com/blub3/osx360-drivers/blob/main/tools/stats/README.md) · [GPU milestone tracker](https://github.com/blub3/osx360-drivers/blob/main/docs/gpu-milestones.md) (until 2026-11-23) · [Companion OpenBIOS fork](https://github.com/blub3/openbios) · [How today's default boot is made](https://github.com/blub3/osx360-drivers/blob/main/docs/default-boot.md)

## Build and boot

The standard driver build uses Linux with Darling and the legacy Xcode toolchain. With the prerequisites installed, run the following from the repository root. [Driver build instructions](BUILDING.md)

```sh
make
make package
```

The binaries that were tested on the console are built on a Power Mac G5 with GCC 4.2.1 and the classic PowerPC linker. Only the kext under test is replaced in an archive, and every other kext is checked to be byte for byte the same. See "Build and test" in the [handoff note](https://github.com/blub3/osx360-drivers/blob/main/docs/handoff-gpu.md).

The WindowServer test download contains the project portions of two verified mkexts and a tool that restores each byte-for-byte using your local Tiger graphics component. The OpenBIOS download supplies the matching ELFs. [Driver prerelease](https://github.com/blub3/osx360-drivers/releases/tag/gpu-0.0.5d48-gpuwinoverlap) · [Firmware prerelease](https://github.com/blub3/openbios/releases/tag/gpu-fw-windowserver)

For a first setup, start with the original project's installation guide and use the matching firmware and mkext from the branch or profile you intend to test. Keep a working XeLL entry and a rollback on the boot stick. [Upstream installation guide](https://github.com/osx360/osx360-drivers#installation) · [Upstream support matrix](https://github.com/osx360/osx360-drivers#support-status)

Historical GPU tests use their own PowerPC build, Tiger link and archive packaging recipes. [GPU test source and rebuild guide](https://github.com/blub3/osx360-drivers/tree/gpu/quartz-extreme/gpu)

## Credits and license

The original OSX360 port and driver foundation are the work of [Goldfish64](https://github.com/Goldfish64), [JoJo](https://github.com/buddyjojo) and the other OSX360 contributors. The upstream project credits [Apple](https://www.apple.com) for Mac OS X, [Lilu](https://github.com/acidanthera/Lilu) for the kernel patching and hooking basis, and [Free60](https://free60.org), [libxenon](https://github.com/Free60Project/libxenon), [freedreno](https://github.com/freedreno-zz/freedreno) and [Xenon Emulator](https://github.com/xenon-emu/xenon) for graphics and hardware references. [BSD 3-Clause license](LICENSE) The dcbz patcher and SMP work in this fork were done by [blub3](https://github.com/blub3) together with Claude, and the Xenos GPU driver is being written the same way. The GPU driver work also reads [Xenia](https://github.com/xenia-project/xenia) for the behaviour of the hardware.
