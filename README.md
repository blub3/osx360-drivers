<p align="center">
  <img src="docs/osx360.png" alt="OSX360" width="250">
</p>

# OSX360 drivers for Mac OS X Tiger

This fork of [osx360/osx360-drivers](https://github.com/osx360/osx360-drivers) extends the Xbox 360 kernel extensions from the original [OSX360 project](https://github.com/osx360). The fork focuses on Ethernet reliability, native HDMI mode switching, SMP and a GPU driver for the Xenos chip. Hardware results below are from an Xbox 360 Slim running PowerPC Mac OS X Tiger 10.4.11.

## Where the project stands

State on 2026-12-04. The fork began on 2026-11-21, on top of the original drivers written between June and October 2026. In its first five days it brought the Ethernet fix, native HDMI modes, the dcbz patcher, six-thread SMP and the audio fix into `main`. Since 2026-11-25 the work is a GPU driver of its own for the Xenos chip, on the branch [`gpu/xenos-driver`](https://github.com/blub3/osx360-drivers/tree/gpu/xenos-driver). Its goal is Quartz Extreme, where Tiger's WindowServer composes the desktop on the GPU, and after that OpenGL for applications.

```mermaid
gantt
    title OSX360 drivers fork, 2026
    dateFormat YYYY-MM-DD
    axisFormat %d %b
    section Platform (in main)
    Ethernet transmit fix                          :milestone, 2026-11-21, 0d
    Native HDMI 720p and 1080p                     :milestone, 2026-11-21, 0d
    dcbz patcher fast scan                         :milestone, 2026-11-24, 0d
    Audio play position fix                        :milestone, 2026-11-25, 0d
    SMP on six hardware threads                    :milestone, 2026-11-25, 0d
    section GPU tests (in main)
    Xenos bring-up and WindowServer repaint tests  :milestone, 2026-11-23, 0d
    Test drivers merged                            :milestone, 2026-11-25, 0d
    section GPU driver (branch)
    Ground work and kernel driver XenosGPU         :done, 2026-11-25, 6d
    libxenos with EDRAM bands and 2D operations    :done, 2026-11-30, 1d
    GLD in WindowServer and compositor with readback :done, 2026-11-30, 4d
    Audit and new roadmap                          :milestone, 2026-12-04, 0d
    Direct composition (in work)                   :active, 2026-12-04, 1d
```

| Effort up to 2026-12-04 | |
| --- | --- |
| Fork commits in `main` | 97 since 2026-11-21, on top of 41 upstream commits |
| Commits on `gpu/xenos-driver` | 489 in eight working days |
| Added by the GPU branch | About 54,500 lines of code, tools and tests in 297 files, and about 7,900 lines of documents |
| Recorded steps and hardware runs | 350 dated log entries, each with its pass criteria and its numbers |
| Host tests | 23 test programs and a software model of the GPU, run before anything reaches the console |

**How the work is done.** [blub3](https://github.com/blub3) owns the console, starts every boot by hand (Aurora, XeLL, OpenBIOS, Tiger), watches the runs that need eyes and takes the decisions. The code and the documents are written with AI coding agents: Codex for the first three days, Claude since 2026-11-23. A result counts only when it was measured on the Xbox against criteria written down before the run. Results from the build host or the software model are named as such.

## What's working

| Area | Verified result |
| --- | --- |
| Ethernet | Fixed the transmit descriptor ring wrap marker for single- and multi-segment packets. The Slim transferred 72 MiB in one SSH session, answered 185 of 185 concurrent pings, and accepted a fresh SSH login. [Tested change](https://github.com/blub3/osx360-drivers/commit/87fd30a) |
| Native HDMI | Paired OpenBIOS and Tiger drivers switch the physical HDMI output between 720p and 1080p. A TV confirmed both timings, and iTunes audio was audible in both modes. [Tested change](https://github.com/blub3/osx360-drivers/commit/c4b62b4) |
| Xenos rendering | Hardware tests cover command-ring completion, offscreen drawing, texture sampling and filtering, alpha blending, depth, scissor and stencil, render-to-texture, and queued VBlank flips. |
| Tiger apps | Tests passed for reusable surfaces, shared drawables, concurrent client submissions, and process-local CGL/AGL rendering with pixel readback, buffer swaps, resizing and clipping. Tiger's stock CGL also discovered the native diagnostic GLD. |
| WindowServer | `gpuwinauto` passed two unarmed single-tile moves. `gpuwinoverlap` passed two unarmed overlapping moves with eight ordered WindowServer-owned GPU fences each. Per move, all 7,252 clipped pixels and 6,912 independently checked display pixels matched. |
| dcbz patcher | XenonPlatform rewrites the G5's 32-byte `dcbz` into an emulated form before a user page is mapped. A fast physical pre-scan, now on by default, cut scan time from 405 µs to 10 µs per page, so warm app launches got 10–18% faster with the same 41 instructions patched. A survey of all 4,454 PowerPC Mach-O slices on the Slim found real `dcbz` code outside `__TEXT,__text` (GLEngine, libGLImage), so the patcher keeps scanning whole executable pages. An optional commpage hook makes `dcbz` in generated code clear 32 bytes instead of 128. [Platform log](https://github.com/blub3/osx360-drivers/blob/main/docs/platform-log.md) |
| SMP | Tiger runs on all six of Xenon's hardware threads. XenonPlatform releases the secondary threads from the OpenBIOS parking loop into XNU's own CPU start path, at boot or later with `xenon-cpu-start`, and can stop and restart them. Waiting and idle threads run at low thread priority, and secondary threads take only IPIs. Six busy processes run in parallel in 3.8 s each against 2.5 s for one. A two-hour test with six CPUs passed with no missed heartbeat, the desktop up and 13 of 13 Ethernet checksum round trips. Off by default, enabled per profile. [SMP design](https://github.com/blub3/osx360-drivers/blob/main/docs/smp-design.md) · [Platform log](https://github.com/blub3/osx360-drivers/blob/main/docs/platform-log.md) |
| Audio | XenonAudio restarts its DMA channel at every engine start and reports the real play position, so sounds no longer repeat their end. The first 0.5–1 s after silence is still not heard. [Audio notes](https://github.com/blub3/osx360-drivers/blob/main/docs/audio-interrupt.md) |

**Quartz Extreme is still disabled in `main`.** The WindowServer result is a controlled repaint test. The remaining milestones are native WindowServer acceleration and an accelerated desktop smoke test, which are the work of the GPU driver branch described next. The tracker records the acceptance criteria, individual hardware runs and outstanding SMP checks. [GPU milestone tracker](https://github.com/blub3/osx360-drivers/blob/main/docs/gpu-milestones.md)

## Xenos GPU driver

The branch [`gpu/xenos-driver`](https://github.com/blub3/osx360-drivers/tree/gpu/xenos-driver) replaces the test drivers with a driver stack of its own. Nothing of it is in `main` yet.

| Part | What it does |
| --- | --- |
| `XenosGPU` | Kernel driver. Starts the GPU, manages GPU memory, checks every command batch before it runs, contains a hung GPU and shows the screen surface. |
| `XenosAccel` | The accelerator service that WindowServer and OpenGL look for. |
| `XenosGLD` | The OpenGL renderer plug-in. It draws WindowServer's compositing on the GPU. |
| `libxenos` | User-space library for render state, shaders, EDRAM bands and textures. |
| `XenosTestBench` | A Tiger app that runs the hardware tests and keeps their pictures. |

Verified on the console, in the order it was reached:

| Date | Result |
| --- | --- |
| 2026-11-26 | `XenosGPU` loads at run time, starts the GPU and presents the desktop for 10 min 21 s without a stall (41,452 frames), with Ethernet and audio clean. The GPU memory manager works on the 127 MiB of RAM that Tiger does not use. |
| 2026-11-29 | Command submission with an address check: 17 of 17 bad batches are refused with a reason, and three processes with 200 runs each complete every test in order. An injected GPU hang is detected in about 3 s and contained. |
| 2026-11-30 | 1080p with depth is drawn in two EDRAM bands in about 4 ms with every pixel right. Fill, copy and blending pass in four source formats. WindowServer creates an OpenGL context through `XenosAccel` and `XenosGLD`. |
| 2026-12-03 | Compositor operations are drawn by the GPU and compared pixel by pixel with the software result. A tiled surface is shown directly on the screen. |
| 2026-12-04 | Direct composition: WindowServer's compositor draws into a GPU surface that is shown without reading it back. The surface was presented 39,555 times in 11 minutes, and every pixel check was exact for updates of up to 4,400 pixels. A paced test picture shows no tearing by eye. |

On 2026-12-04 the whole GPU project was audited and its plan replaced by a roadmap of 43 tasks. The audit's main finding was measured the same day: without texture uploads a frame costs 5 to 9 ms on the direct path, against 27 to 460 ms on the earlier path that read every frame back. With today's uploads it is still 24 to 253 ms, which the texture cache is meant to remove.

**What is not there yet.** The desktop is not faster yet. Updates larger than 4,400 pixels still go through the CPU, Quartz Extreme is switched on only for test runs, and the driver is loaded by hand after boot. OpenGL for applications runs only against the software model of the GPU. The GPU can be started once per boot, and a stalled GPU needs a restart of the console.

| Level | Meaning | State on 2026-12-04 |
| --- | --- | --- |
| 1 | Accelerated desktop, with the driver loaded by hand and Quartz Extreme switched by one script | In work. Of the 11 steps on its critical path, 3 are done and 6 are under way. |
| 2 | Accelerated from the first login, stable for hours, merged into `main` | Begun with the test bench groups. |
| 3 | OpenGL for applications on the GPU | Begun. Rasterization, generated shaders and textures are built and tested against the model only. |
| 4 | Release quality | Not started. |

Of the 43 tasks, 8 are done, 14 are in work or built and waiting for a hardware run, and 21 are not started. [Roadmap](https://github.com/blub3/osx360-drivers/blob/gpu/xenos-driver/docs/GPU-DRIVER-ROADMAP.md) · [Progress report](https://github.com/blub3/osx360-drivers/blob/gpu/xenos-driver/docs/GPU-DRIVER-PROGRESS-REPORT.md) · [Architecture](https://github.com/blub3/osx360-drivers/blob/gpu/xenos-driver/docs/GPU-DRIVER-ARCHITECTURE.md) · [Technical audit](https://github.com/blub3/osx360-drivers/blob/gpu/xenos-driver/docs/GPU-DRIVER-TECHNICAL-AUDIT.md) · [Test strategy](https://github.com/blub3/osx360-drivers/blob/gpu/xenos-driver/docs/GPU-DRIVER-TEST-STRATEGY.md) · [Risk register](https://github.com/blub3/osx360-drivers/blob/gpu/xenos-driver/docs/GPU-DRIVER-RISK-REGISTER.md) · [Plan and log](https://github.com/blub3/osx360-drivers/blob/gpu/xenos-driver/docs/gpu-driver-plan.md)

## Branches and boot profiles

- [`main`](https://github.com/blub3/osx360-drivers/tree/main) carries the tested Ethernet and native HDMI fixes, the dcbz patcher, the audio fix, SMP, and XenonCoreGraphics `0.0.5d48` with XenonFramebufferTest `0.0.5d3`. [GPU handoff](https://github.com/blub3/osx360-drivers/blob/main/docs/handoff-gpu.md)
- [`gpu/xenos-driver`](https://github.com/blub3/osx360-drivers/tree/gpu/xenos-driver) is where the GPU driver is written. It started from `main` on 2026-11-25 and will be merged back after the level 2 acceptance.
- [`gpu/quartz-extreme`](https://github.com/blub3/osx360-drivers/tree/gpu/quartz-extreme) contains the GPU drivers merged into `main` and, only there, the GPU test source, plug-ins and build recipes under `gpu/lab`. The latest verified profile is [`gpu-0.0.5d48-gpuwinoverlap`](https://github.com/blub3/osx360-drivers/tree/gpu-0.0.5d48-gpuwinoverlap).
- [`claude/smp`](https://github.com/blub3/osx360-drivers/tree/claude/smp) holds the history of the SMP work, merged into `main`.

Each experimental boot entry pairs a specific OpenBIOS ELF with a driver archive. The profile index lists the pairing, component versions, source tags and recorded checksums. Keep the working XeLL entry and the 720p rollback when testing a new profile. [Boot profile index](https://github.com/blub3/osx360-drivers/blob/main/docs/gpu-boot-profiles.md) · [SHA-256 manifest](https://github.com/blub3/osx360-drivers/blob/main/docs/gpu-boot-checksums.txt)

## Build and boot

The WindowServer test download contains the project portions of the two verified mkexts and a tool that restores each byte-for-byte using your local Tiger graphics component. The OpenBIOS download supplies the matching ELFs. [Driver prerelease](https://github.com/blub3/osx360-drivers/releases/tag/gpu-0.0.5d48-gpuwinoverlap) · [Firmware prerelease](https://github.com/blub3/openbios/releases/tag/gpu-fw-windowserver)

The boot chain is XeLL → OpenBIOS → Tiger on a console that can run XeLL. Start with the original project's installation guide and use the matching firmware and mkext from the branch or profile you intend to test. The companion firmware fork documents the verified Tiger USB SSD autoboot setup. [Upstream installation guide](https://github.com/osx360/osx360-drivers#installation) · [Upstream support matrix](https://github.com/osx360/osx360-drivers#support-status) · [Companion OpenBIOS fork](https://github.com/blub3/openbios)

The standard driver build uses Linux with Darling and the legacy Xcode toolchain. With the prerequisites installed, run the following from the repository root. [Driver build instructions](BUILDING.md)

```sh
make
make package
```

Historical GPU tests use their own PowerPC build, Tiger link and archive packaging recipes. Use the GPU work index for the required SDK, reference inputs and verification steps. [GPU test source and rebuild guide](https://github.com/blub3/osx360-drivers/tree/gpu/quartz-extreme/gpu)

## Credits and license

The original OSX360 port and driver foundation are the work of [Goldfish64](https://github.com/Goldfish64), [JoJo](https://github.com/buddyjojo) and the other OSX360 contributors. The upstream project credits [Apple](https://www.apple.com) for Mac OS X, [Lilu](https://github.com/acidanthera/Lilu) for the kernel patching and hooking basis, and [Free60](https://free60.org), [libxenon](https://github.com/Free60Project/libxenon), [freedreno](https://github.com/freedreno-zz/freedreno) and [Xenon Emulator](https://github.com/xenon-emu/xenon) for graphics and hardware references. [BSD 3-Clause license](LICENSE) The dcbz patcher and SMP work in this fork were done by [blub3](https://github.com/blub3) together with Claude, and the Xenos GPU driver is being written the same way. The GPU driver work also reads [Xenia](https://github.com/xenia-project/xenia) for the behaviour of the hardware.
