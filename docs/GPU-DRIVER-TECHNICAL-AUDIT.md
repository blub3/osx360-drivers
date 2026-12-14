# Xenos GPU driver: technical audit

Audit of the whole GPU project for Mac OS X 10.4.11 on the Xbox 360 (Xenos), written 2026-12-04 from `gpu/xenos-driver` at `5c7d777` (396 commits over `main` at `9f0c40b`). It covers both repositories (`blub3/osx360-drivers`, `blub3/openbios`), every branch, the plan and its 249 log entries, the sources, the test tools and outside references.

Companion documents, all in `docs/`:

- `GPU-DRIVER-ARCHITECTURE.md`: current and target design.
- `GPU-DRIVER-ROADMAP.md`: the revised task list. It is now the authoritative plan.
- `GPU-DRIVER-TEST-STRATEGY.md`, `GPU-DRIVER-RISK-REGISTER.md`, `GPU-DRIVER-PROGRESS-REPORT.md`, `GPU-DRIVER-PLAN-CHANGELOG.md`.
- `history/gpu-driver-plan-2026-12-04.md`: the plan as it was before this audit.

## 1. How to read the evidence marks

Every technical statement in these documents carries one of five marks. They are not interchangeable.

| Mark | Meaning |
| --- | --- |
| **[V]** | Verified on the Xbox, with numbers in the plan log or a commit. |
| **[H]** | Verified on the host only (G5 or PC tests, the software GPU model). Not proof for hardware. |
| **[S]** | Read in a source or a disassembly (ours, Apple's or an outside project's), not run by us. |
| **[P]** | Plausible hypothesis: fits the evidence, not tested. |
| **[U]** | Unverified assumption. Treat as unknown until a test decides it. |

## 2. Limits of this audit

- **No hardware run.** The Xbox and the G5 were not contacted. Nothing here is a new measurement; every [V] is the project's own earlier result, taken from the log.
- **No driver source was changed.** Only documents in `docs/` were written. Nothing was committed, pushed, stashed, reset or deleted.
- **Not read in full:** `XenosGLD/src` (headers and structure read, the 660-line display file by its function list), `XenonCoreGraphics` (the old kernel tests), `gpu/lab` at `32d83c4` (listed only), the recordings in `osx360/gpu-work` (not opened), Apple's binaries (not in the repository).
- **Outside sources that could not be reached:** Mesa's freedreno a2xx driver (GitLab's bot wall, and the GitHub mirror paths returned 404 on `main` and on three release tags). What this audit says about Mesa's `ir2` compiler is therefore **[U]**, from memory.
- **Outside sources read only in part:** XeLL (`source/lv2/main.c` only), libxenon (`xe.c`, `edram.c`, `xenos.c`, `edram.h`, `console.c`), Xenia (four files and the licence), the Free60 Linux patch (`patch-7.2-xenon0.30.diff`), Linux `r500_reg.h` and `avivod.h`, VMsvga2's file lists and `EntryPointNames.c`, Apple's `IOAccelSurfaceConnect.h` and `IOAccelSurfaceControl.c`.

## 3. Repository state

### 3.1 `osx360-drivers`

| Item | State |
| --- | --- |
| Working branch | `gpu/xenos-driver` at `5c7d777`, equal to `origin`, working tree clean |
| Size of the GPU work | 245 files, about 43,000 added lines: `tools/gpu` 14,300, `libxenos` 5,800, `XenosGLD` 4,200 source and 4,000 tests, `XenosGPU` 4,000, `XenosAccel` 1,700, `XenosTestBench` 1,600, documents 2,800 |
| `main` | `9f0c40b`: platform work (pmap `dcbz` patcher, SMP to six threads, audio), no GPU driver |
| Other branches | `claude/audio`, `claude/smp`, `claude/pmap-patcher`, `docs/*`, `xenon-*`, `origin/gpu/quartz-extreme` (`e663f26`): all contained in `main` |
| Uncommitted work | `stash@{0}` "On claude/merge-prep: gpu trial checkout": 7 files, +2,878 lines of `XenonCoreGraphics` and `XenonFramebufferTest`. **Keep it. Do not pop or drop it.** It is a trial checkout of the old kernel test code, already in history at `32d83c4` in other form |
| Stale worktree | One prunable worktree for `claude/merge-prep` at an old scratch path. Harmless; leave it for the owner |
| Old test lab | `gpu/lab/` exists only at `32d83c4` (`git show 32d83c4:gpu/lab/...`) |

### 3.2 `openbios`

| Item | State |
| --- | --- |
| Default branch | `codex/usb2-ssd-boot` (`a641d26` on `origin`). Never commit to it without the owner's OK |
| Checked out | `claude/smp` at `61f72d3` |
| GPU branch | `origin/gpu/quartz-extreme` at `76555e8`: reserves 16 MiB (`XBOX360_VBLANK_BASE`), publishes `/chosen` `xbox360-vblank-scanout`, loads `XenosVBQ.mkext` |
| What the firmware does for the GPU | It takes over XeLL's scanout (reads `0x6134`, `0x6138`, `0x6120`, `0x6104`), can set native 1080p over HDMI, draws a tiled console, and gives Tiger two RAM banks: 0 to 32 MiB and 256 MiB up (272 MiB in all). **It does no 3D initialization** [S] |

### 3.3 Dependencies between firmware, system and driver

- The GPU heap (`0x08200000`, 126 MiB) exists only because OpenBIOS does not give that RAM to Tiger [V]. A firmware change to the memory map moves or removes the heap. The device tree does not mark it reserved yet: `XenonPE` publishes it.
- `XenosGPU` refuses to start unless the scanout is at `0x1F800000` [S]. That address comes from `XenonPE::mapGPU`, which depends on the framebuffer OpenBIOS hands over.
- The 3D state `XenosGPU` starts from is **not** set by OpenBIOS, and by the reading of XeLL's `main.c` not by XeLL either (section 6.1). It is what the Xbox 360 system software left behind [P].
- Tiger's GL stack is version-locked: the GLD must report 2.4.11, and the state offsets the GLD reads are those of 10.4.11's GLEngine [V]. Another Mac OS X version needs all of it measured again.

## 4. Development history

### 4.1 Timeline

| Dates | Who | What happened |
| --- | --- | --- |
| before 2026-11-21 | John Davis (upstream), then ChatGPT/Codex | Platform kexts. `XenonCoreGraphics`: GPU tests in the kernel, 28 user-client selectors, one cold boot for each test, 56 boot entries. Milestones 1 to 6 (ring, clears, triangles, textures, filtering, blending, depth, stencil, flips, several clients, CGL/AGL test rendering) passed on hardware. Milestone 7 (WindowServer) and 8 (desktop) stayed open |
| 2026-11-23 to 25 | Claude | Platform: `dcbz` patcher, SMP to six threads, audio. Merged into `main` |
| 2026-11-25 | Claude | The plan is written. Phase 0: Tiger's GL stack read, GUI restart over SSH, heap found, panic screen, development profile `gpudev`, the loop script |
| 2026-11-25 to 28 | Claude | Phase 1: `XenosGPU` (once per boot), debug client, memory manager, checked submission, test bench app, hang detection, display work |
| 2026-11-28 to 30 | Claude | Phase 2: `libxenos`, 22 catalog tests, host tools, EDRAM bands, 2D operations |
| 2026-11-30 | Claude, owner | Phase 3 measured and skipped: a window move costs 24 ms, of which 22 ms is WindowServer's own CPU time |
| 2026-11-30 to 12-02 | Claude | Phase 4: logging GLD, accelerator kext, Quartz Extreme gates, null 2D plug-in, surface client, "GPU alone" GLD with its own CPU renderer |
| 2026-12-02 to 03 | Codex | G4a to G4g: cached readback (424.6 ms to 27.9 ms at 1080p), direct tiled scanout of test, compositor and live WindowServer frames |
| 2026-12-03 to 04 | Claude | h2 to h9 (speed), C1 (256 layers), C2 (stretched copies), C3 (shader filter). Last run c3d failed on scene step 1 |

### 4.2 What was tried, what came of it, and whether it still holds

| Attempt | Why | Result | Lesson | Still valid? |
| --- | --- | --- | --- | --- |
| Tests in the kernel (`XenonCoreGraphics`) | The first way to reach the GPU | Worked, but each change cost a kext, an mkext, a boot entry and a cold boot | Kernel must be generic; logic belongs in user space | The lesson, yes. The code is superseded |
| Reload `XenosGPU` during a boot | Fast kernel iteration | **Failed** [V]: a second start stalls after 71 to 73 resolves; only a reboot clears it | Cause unknown. Decision: once per boot | The decision is sound. The stated cause ("XeLL runs libxenon's init at every boot") is **wrong** (section 6.1) |
| libxenon's CP and master-init register writes | To make a second start work | No effect [V]; the values the first start inherits differ from libxenon's | The inherited state is not libxenon's | Yes |
| 3D block reset (`0x8064`, `0x11800` to `RBBM_SOFT_RESET`) | To recover a stalled GPU | Does not recover [V]; all ones hard-hangs the console [V] | No known reset recovers the 3D pipeline | Yes, and see 6.1: libxenon itself never calls this sequence |
| GPU interrupt routing (1.2b) | Fence waits without polling | Deferred. Vector `0x58` arrives on a secondary thread; the target register is unknown | Polling suffices for now | Deferral was right. Three new leads in 6.2 |
| Linear scanout | To drop the per-frame conversion | **Failed** [V]: `D1GRPH_CONTROL` bits 20 to 22 and `0x610C` do not hold | Scanout is tiled, fixed | Yes. Confirmed by outside sources (6.3) |
| Damage copy for the linear present | Lower idle load | Measured: idle GPU share 7.8 %; deferred | Not worth it for the software desktop | Yes for the software desktop. Damage returns in the target design for another reason |
| 2D plug-in acceleration (phase 3) | Faster desktop before Quartz Extreme | Skipped after measuring | The time is in WindowServer, not in the copy | Yes. Phase 3 as a speed path is obsolete |
| Hybrid GLD on Apple's software renderer (4.2) | Quartz Extreme with correct pictures for free | **Dead end** [V]: `GLDriver` has no texture rectangles; `GLRendererFloat` is exact but takes 1.5 to 5 µs per pixel and offers no acceptable pixel format | Apple's software renderers cannot be the compositor's renderer | Yes |
| "GPU alone" GLD (4.3 G3) | The only way left | Works [V]: GLD on `GLDriver` with the rectangle limit raised, dispatch slots intercepted, own CPU renderer for the rest. Owner: "usable and normal" (h9) | The interception approach is viable on 10.4.11 | Yes |
| Uncached readback of GPU results | To put the GPU's picture into Tiger's linear framebuffer | 424.6 ms for 1080p [V] | Uncached reads are unusable | Yes |
| Cached readback (G4b, h5, h6) | Same, faster | 27.9 ms for 1080p [V] | 15 times faster, still a round trip | The mechanism, yes. Its place on the live path, no (section 7) |
| Direct tiled scanout (G4c to G4g) | To show GPU results without readback | Works [V] for test frames, compositor frames and live WindowServer frames, behind test keys | The GPU can draw the desktop straight into what the screen shows | **Yes. This is the basis of the target design** |
| `SET_CONSTANT` for one shader constant | Faded copies | **Hung the GPU** [V]. The way that works: `SQ_PS_CONST` `0x000FF100`, constants written in groups of 16 from 256 | Do as libxenon does | Yes. libxenon writes constants as plain register writes at `0x4000` in dirty groups of 16, pixel constants from 256 [S] |
| Resolve of 100 by 90 pixels | Band rendering | **Hung the GPU once** [V]; resolves are now rounded to 8 by 8 | Resolves copy blocks of 8 by 8 | Yes. Xenia states the same granularity [S] |
| Texture-unit bilinear filter for stretched copies (C2) | Dock and scaled windows on the GPU | Up to 7 of 255 off `GLRendererFloat`: the hardware filter has 6-bit weights [V] | The hardware is deterministic but not GL-exact | Yes |
| Shader filter (C3) | To meet ±1 against the software renderer | c3a to c3c passed [V]; c3d failed for another reason (WindowServer drew only the inside of the window in that update) | The filter works. The cost was two days for a difference nobody would see | The code, yes. The requirement that made it necessary should be reviewed (section 7.2) |

### 4.3 Knowledge worth keeping from the failures

- **Never write all ones to `RBBM_SOFT_RESET`.** Never enable a GPU interrupt source before vector `0x58` is handled on the thread that receives it.
- **Reading `0x87E4` sets a read error** (`RBBM_INT_STATUS` RDERR) [V]. Unknown registers are not safe to scan.
- **Uncached mappings must not be touched with `memcpy` or `bzero`** (they use `dcbz`).
- **EDRAM contents do not survive a batch** while the kernel present draws from tile 0 in between.
- **Texture cache:** the GPU keeps old texels unless the cache is invalidated before a draw that samples changed memory (the 40/40 run of step 1.4).
- **Viewport sizes must be powers of two** to avoid 1/16-pixel position rounding (`PA_SU_VTX_CNTL`) [V].
- **Shrinking nearest copies sample up to 0.11 texel further** than the model says [V]; they stay refused.
- **One unexplained guard failure** at 800 by 600 in G4b was never reproduced. It is recorded, not explained.

## 5. Audit of every plan step

Classes: VERIFIED (works on hardware as planned), IMPLEMENTED (code exists, hardware proof incomplete), PARTIAL, BLOCKED, PLANNED, INCORRECT (the step's premise or method is wrong), OBSOLETE, MISSING (needed, absent from the plan).

| Step | Class | Finding |
| --- | --- | --- |
| 0.1 Tiger GL stack | VERIFIED | `docs/gpu-tiger-gl-stack.md` is the best asset of the project. Every Quartz Extreme gate is named with its evidence |
| 0.2 GUI restart | VERIFIED | 8.5 to 9.1 s, 5 of 5 |
| 0.3 Runtime loading, heap | VERIFIED | Heap found outside Tiger's RAM. The firmware does not reserve it yet (task C-05) |
| 0.4 Panic path, interrupt line | VERIFIED | Panic screen read by the owner. The interrupt target stays unknown |
| 0.5 Profile `gpudev` | VERIFIED | |
| 0.6 Loop script | VERIFIED | About 13 s per cycle |
| 1.1 Start, present, handback | VERIFIED, premise INCORRECT | 10 min 21 s, 41,452 frames. The explanation of the second-start stall in the source comments is wrong (6.1) |
| 1.2a Debug client, fences | VERIFIED | 105 of 105 fences by polling |
| 1.2b Interrupt routing | BLOCKED | Blocked on knowledge, not on code. New leads in 6.2 make a bounded experiment possible |
| 1.3 Memory manager | VERIFIED | First fit, at most 1,024 allocations, no eviction. Enough for the compositor; not for application textures (task G-05) |
| 1.4 Checked submission | VERIFIED | 40/40, 17/17 refusals, 3 processes. Design limits in 7.5 |
| 1.4b Test bench | VERIFIED | 33 catalog entries, 31 with a run function. No GL, WindowServer, speed or endurance group |
| 1.5 Hang recovery | PARTIAL | **Detection and containment** are verified (about 3 s). **Recovery** does not exist: after a hang the GPU is lost until reboot. The step's name promises more than it delivers |
| 1.6 Display | PARTIAL | Modes and flips work; flips are off by default and wait in a loop with interrupts off. The load goal was not met and no longer matters |
| 2.1 `libxenos` | VERIFIED | |
| 2.2 Catalog tests | VERIFIED | 22 of 22 over 1,000 to 1,504 seeds |
| 2.3 Host tools | VERIFIED | The shader assembler and PM4 decoder are host-tested; replay 78 of 78 on the Xbox |
| 2.4 EDRAM bands | VERIFIED | 1080p with depth in two bands, about 4 ms |
| 2.5 2D operations | VERIFIED | 7,115 operations. Whole 1080p copy 2.7 ms |
| 3.1, 3.2 2D plug-in speed-up | OBSOLETE | Measurement removed the reason. The **null** plug-in (4.2d) is still required as a Quartz Extreme gate |
| 4.1 Logging GLD | VERIFIED | |
| 4.2 Hybrid GLD | INCORRECT (as a design), gates VERIFIED | The idea "Apple's software renderer draws, we only report acceleration" cannot work (no rectangles, too slow). The gates it found (aperture, pixel format, plug-in, revision) are verified and stay |
| 4.3 Compositor on the GPU | PARTIAL, data path INCORRECT | Composition on the GPU works and is exact. The live path reads every result back and writes it into the linear framebuffer, so the GPU cannot be faster than software (section 7.1). Only 28 of 1,104 updates were shown by the GPU in h9, 72 in c3d (the owner's safety limits cap this too) |
| 4.4 IOAccelSurface | PARTIAL | WindowServer's own surface: s1 to s4b pass. Application surfaces: not started |
| 4.5 Quartz Extreme pass | PLANNED | No acceptance scenes or frame-time targets are defined yet |
| 5.1 Fixed-function shaders | PLANNED, scope INCORRECT | The step plans transform and lighting as shaders. On `GLDriver`, GLEngine delivers transformed vertices [V], so the first version needs only the fragment side |
| 5.2 Vertex data | PLANNED | Smaller than planned for the same reason |
| 5.3 Textures, FBO | PLANNED | |
| 5.4 Raster state, readback | PLANNED | |
| 5.5 ARB programs, GLSL | PLANNED | Needs a shader compiler; none is chosen. What GLEngine hands the GLD for programs has not been measured |
| 5.6 Software fallback per draw | INCORRECT (as stated) | With GPU render targets in tiled GPU memory, a fallback for single draws means reading back and uploading again. It has to be decided per context or per target, not per draw |
| 5.7 Conformance | PLANNED | No test suite is named |
| 6.1 to 6.3 Integration | PLANNED | |

### Missing from the plan

| Missing piece | Why it is needed |
| --- | --- |
| **Cursor** | The plan never mentions it. Today the cursor works because everything ends in Tiger's linear framebuffer, where the kernel's software cursor lives. Any design that shows GPU pictures directly must solve it |
| **Switching between software and composited display** | Boot, the login window, a crashed WindowServer and a lost GPU all need the linear path; the compositor needs the direct one. No design for the handover exists outside test keys |
| **Texture memory management** | Window backing stores must have copies in GPU memory. There is no cache, no eviction and no budget |
| **Upload speed** | Every texture goes through an uncached mapping with word stores. Its speed was never measured as a design input |
| **Frame pacing** | No rule for when a composed frame becomes visible, and no VBlank wait for clients |
| **What happens to Quartz Extreme when the GPU is lost** | The hang watchdog falls back to the CPU refresh of the linear framebuffer, which is not what a composited desktop shows |
| **Acceptance scenes and performance targets** | No step says how fast is fast enough |
| **A decision on exactness** | The ±1 rule against `GLRendererFloat` is written nowhere as policy, yet it steered a week of work |
| **Memory pressure** | Tiger has 272 MiB. No test covers WindowServer under memory pressure with client-storage textures |
| **Licence review** | Freedreno headers (MIT) are in the tree; reading Xenia (BSD) and libxenon (no licence header in the files read) for layout was noted in the log, but there is no list |

## 6. Findings from outside sources

Each finding names the file and function. Emulator behaviour is the emulator's model, never hardware fact.

### 6.1 The start state and the second-start stall

- libxenon `libxenon/drivers/xenos/xe.c` [S]: `Xe_Init` calls `Xe_pMasterInit`, which calls `Xe_pSetup` (ring, microcode, then `Xe_pResetCP`: `0x00F0` = 1, then 0). **`Xe_pReset`**, the function with the `0x8064` and `0x11800` writes and `Xe_pInit1`, **is defined but never called in that file.** There is no shutdown function.
- libxenon `edram.c` [S]: `edram_init` calibrates the EDRAM link and checks it with a CRC self test against a table (`good_crc`), up to four tries. `xe.c` does not call it. No call site was found in the files read.
- XeLL `source/lv2/main.c` [S]: the only Xenos calls are `xenos_init(VIDEO_MODE_AUTO)` and `console_init()`. **XeLL does not run `Xe_Init`.**

Consequences:

1. The comment in `XenosGPU_Ring.cpp` ("XeLL runs them at every boot, so a first session starts with XeLL's values") is **incorrect**. It also contradicts the project's own measurement that the inherited values are not libxenon's. The 3D state of a first start is most likely what the Xbox 360 system software set before XeLL [P].
2. The "libxenon-style 3D reset" in `XenosGPU` copies a function libxenon never uses. Nobody has shown that sequence to be survivable. It should never be used as a recovery step; today it runs only when the pipeline is busy or with a test key, which is right.
3. **Untested lead** [P]: the one complete re-initialization path in libxenon is `Xe_Init` followed (by the application) by `edram_init`. `XenosGPU` ported the register writes of `Xe_pMasterInit`, not `edram_init`. Whether a second start needs the EDRAM calibration is unknown.
4. The stall is count-based (71 to 73 resolves) [V]. A fixed count points at something that fills or runs out, not at a wrong register value [P]. The roadmap handles this as research task E-05 with a strict limit on reboots.
5. **None of this blocks finishing the driver.** A shipped `XenosGPU` is loaded once, at boot. The stall costs development time (kernel changes need a reboot with the owner) and robustness (no recovery from a hang).

### 6.2 The GPU interrupt

- Free60 Linux, `arch/powerpc/platforms/xenon/interrupt.c` in `patch-7.2-xenon0.30.diff` [S]: `PRIO_GRAPHICS` is `0x58`. In `xenon_pci_irq_map` graphics is −1: **it is not routed through the southbridge**, unlike disk, USB, audio and network. The handler silences it with `writel(0, graphics + 0xed0)` (`RBBM_INT_CNTL`) and `writel(0, graphics + 0x6540)` (display interrupt mask).
- Linux `drivers/gpu/drm/radeon/r500_reg.h` [S]: `AVIVO_DxMODE_INT_MASK` `0x6540` with `AVIVO_D1MODE_INT_MASK` bit 0; `AVIVO_D1MODE_VBLANK_STATUS` `0x6534` with `AVIVO_VBLANK_ACK` bit 4. These are the names of a desktop display controller. The project already uses `0x6534` (its bit 12 follows VBlank at 60 Hz [V]), so the block is at least partly the same.
- Xenia `src/xenia/gpu/command_processor.cc`, `ExecutePacketType3_INTERRUPT` [S, emulator]: the interrupt packet carries **a CPU mask**; each set bit raises the callback on that CPU. `graphics_system.cc`, `MarkVblank` raises the VBlank interrupt on **CPU 2**, with the comment that 2 is a guess.

Consequences:

1. The observed arrival of `0x58` on a secondary thread fits a VBlank interrupt left enabled by the system software and aimed at thread 2 [P].
2. For fences, the "target register" may not be a register: the command stream itself may name the thread [P, from the emulator]. `XenosGPU` never emitted that packet, and the checker's allowlist has no such opcode. The opcode must be read from Xenia's `xenos.h` before use; freedreno's `CP_INTERRUPT` (64) belongs to Adreno and may differ.
3. The VBlank source has a named mask and acknowledge bit to test [P].
4. Polling is enough for the compositor. Interrupts matter for frame pacing at production quality. Task E-04.

### 6.3 Scanout format

- Linux `r500_reg.h` [S]: in `AVIVO_D1GRPH_CONTROL` (`0x6104`) bit 16 is `SWAP_RB`, bit 20 `TILED`, bit 21 `MACRO_ADDRESS_MODE`. This matches the project's measurement exactly: bit 16 holds, bits 20 to 22 do not [V]. On the Xenos the tiling bits are fixed.
- The Free60 Linux DRM driver `drivers/gpu/drm/tiny/xenos.c` [S] converts a shadow buffer into the tiled layout on the CPU and never writes `D1GRPH_CONTROL`. libxenon's console does the same.
- Conclusion: **no known software scans out a linear surface on this hardware.** The project's negative result stands. The design must treat tiled scanout as given.

### 6.4 Hardware cursor

- Linux `r500_reg.h` [S]: `AVIVO_D1CUR_CONTROL` `0x6400` (enable bit 0, mode bits 8 to 9), `AVIVO_D1CUR_SURFACE_ADDRESS` `0x6408`, `AVIVO_D1CUR_SIZE` `0x6410`, `AVIVO_D1CUR_POSITION` `0x6414`, `AVIVO_D1CUR_HOT_SPOT` `0x6418`, `AVIVO_D1CUR_UPDATE` `0x6424` (lock bit 16).
- libxenon `xenos.c`, Xenia's `register_table.inc` and the Linux `xenos.h` contain **no** cursor register [S].
- Conclusion: whether the Xenos has this cursor block is **[U]**. The graphics, VBlank and lookup-table registers of the same family are present, so a read-only look at `0x6400` to `0x6424` with the debug client is a cheap first test (task E-01). Reads of unknown registers have gone wrong once (`0x87E4`), so the test follows the rules in the test strategy.

### 6.5 Memory export

- Xenia `src/xenia/gpu/xenos.h` [S, emulator]: memory export lets a shader write "arbitrary formatted" data to `base address + element size * (offset + 0…4)` in any colour format.
- Consequence: in the emulator's model the GPU can write linearly addressed memory. If the hardware does the same, the GPU could write Tiger's linear framebuffer [P]. `XenosGPU`'s checker refuses memory export, and nothing has been tried. It is an optional research task (E-06), **not** on the critical path: the target design does not need it.

### 6.6 Resolve and constants

- Xenia `xenos.h` [S, emulator]: `kResolveAlignmentPixels` is 8; resolves are described as copies into tiled textures. Both agree with the project's hardware results.
- libxenon `Xe_ResolveInto` [S]: comment "you can not resolve arbitrary areas or even shapes". The project resolves scissored areas of 8 by 8 blocks successfully [V], which is more than libxenon dared.
- libxenon `Xe_pUploadALUConstants` [S]: plain register writes at `0x4000`, groups of 16, pixel shader constants from 256. Same as the project's working way.
- libxenon `Xe_pRBKickSegment` [S]: uses indirect buffers (`0xC0013F00`). So indirect buffers work on this hardware in libxenon's use; `XenosGPU` copies words into the ring instead (section 7.5).

### 6.7 Tiger's interfaces

- Apple `IOGraphicsFamily/IOKit/graphics/IOAccelSurfaceConnect.h` [S]: `eIOAccelSurfaceMethods` has 18 methods, numbers 0 to 17. This matches what `XenosAccel` implements.
- Apple `IOFramebuffer.h` (10.4u SDK) [S]: `setCursorImage` and `setCursorState` are the hardware cursor hooks a framebuffer driver can implement.
- VMsvga2 (SourceForge, "Mac OS 10.5+") [S]: its `GLD/EntryPointNames.c` lists 92 GLD entry points for 10.5.8 and 10.6. Tiger's GLD has 63 [V]. It is a reference for structure, **not** for Tiger's layouts. Its files carry MIT-style notices; the project page names another licence.

### 6.8 Licences

| Source | Licence as read | Use so far |
| --- | --- | --- |
| freedreno headers in `XenonCoreGraphics/src` (`a2xx.xml.h`, `adreno_pm4.xml.h`, `instr-a2xx.h`) | MIT (Rob Clark), in the files | In the tree |
| Linux `r500_reg.h`, `avivod.h` | MIT-style | Register names only |
| Free60 Linux patch | GPL (kernel); its `xenos.h` is BSD-2-Clause | Read only |
| Xenia | BSD 3-clause | Read for field layout, no code copied (log) |
| libxenon | No licence header in `xe.c` or `edram.c` | Read only. **Copy no code from it until its licence is established** |
| Apple IOGraphics, IOKitUser | APSL | Headers from the SDK |
| Apple binaries (GLEngine, GLDriver, WindowServer) | Proprietary | Disassembled for interoperability; nothing of them is in the repository |

## 7. Architecture findings

### 7.1 The live data path is a round trip (most important finding)

How a pixel reaches the screen in step 4.3 today:

1. WindowServer holds a window's pixels in its own memory.
2. The GLD copies them into GPU memory (uncached word stores).
3. The GPU composes the update into an off-screen tiled surface. **Fast**: milliseconds.
4. The GLD reads the result back (27.9 ms for a full screen through the cached mapping).
5. The GLD writes it into Tiger's linear framebuffer through `XenonFramebufferTest`'s window client.
6. Every 15 ms the kernel draws the **whole** linear framebuffer as a texture and resolves it into the tiled scanout.

Steps 4 to 6 undo step 3. The GPU's work is paid for twice in transfers, and the measured 95th percentile of the GPU path is about 43 ms. No tuning of this path makes Quartz Extreme faster than software.

The reason for the path is historical and was reasonable: the linear framebuffer was the one place where the software picture, the GPU picture and the cursor could meet, and it allowed exact comparison. Codex's G4c to G4g then proved that the GPU can draw compositor frames straight into the scanout. **The plan never drew the conclusion.** The roadmap does: the scanout side becomes the compositor's target, and readback becomes a test tool only.

### 7.2 Exactness against the software renderer

The acceptance rule so far: opaque exact, blended ±1, faded ±2, all against `GLRendererFloat`. It found real defects (alpha test at 8 bits, sample positions, the 1/16-pixel rounding), so it was worth having. But:

- Nothing in Tiger requires it. Graphics cards of the time did not match Apple's software renderer.
- It turned a hardware property (6-bit filter weights) into a blocker and produced C3.
- It forces "refuse" on operations the GPU does well enough for a desktop.

Recommendation: keep exact tests, but **against a model of the hardware** (which is deterministic), with a separate stated visual tolerance against the GL reference for filtered operations. This is the owner's decision (D-01), because the owner set the limits.

### 7.3 All or nothing per update

`xenos_compose.c` takes an update whole or not at all. One drawing that is not understood sends the whole update to the CPU renderer (44,000 to 450,000 pixels per second: a full screen takes seconds). On the round-trip path this was safe. On a direct path it must change: every drawing of the compositor's small, known set is done by the GPU, and a drawing that is truly unknown is drawn by the CPU into a picture that the GPU then places.

### 7.4 What is sound and should stay

- The kernel driver's shape: small, generic, checked submission, no pixels in the kernel.
- The allowlist checker shared between kernel and host tests.
- `libxenos`, the EDRAM band logic and the 2D operations.
- The host model with deliberate-fault tests.
- The interception GLD on `GLDriver` for 10.4.11.
- The rule that pass criteria are written before a hardware run.

### 7.5 Submission path limits

- At most 4,096 words per submission, copied into the ring; before each one the kernel waits for a drained ring (up to 100 ms), emits a wait for idle, clears 192 fetch-constant words, and afterwards re-emits the whole display state.
- No indirect buffers, no interrupt: fences are polled.
- For a compositor frame of a few dozen layers this costs several system calls and state re-emits. For application OpenGL with thousands of draws per frame it is a hard ceiling.
- Copying into kernel memory before checking is **right** (a client could otherwise change words after the check). The limits and the per-submission overhead are what should change, driven by measurement (C-03).

### 7.6 Memory

- Tiger has 272 MiB. The GPU heap is outside it, so GPU copies of textures cost Tiger nothing [V].
- The heap is 126 MiB with 8 MiB reserved for the second scanout. A composited 1080p desktop needs about 8.3 MiB per full-screen surface. Many large windows will fill the heap; there is no eviction.
- Writable GPU mappings are uncached. The original design asked for cached mappings with explicit flushes; that was never built for writes. Upload speed is unmeasured as a design input (E-02).
- The Adreno header names memory-management registers (`MH_MMU_*`, register numbers `0x40` to `0x47`), and `XenosGPU` already saves the matching offsets across its reset. Whether the Xenos translates addresses is **[U]**. If it did, window memory could be used without copies. This is noted as an idea only; no task depends on it.

### 7.7 Application OpenGL

- The GLD sits on `GLDriver`. GLEngine does transform and lighting on the CPU and hands over transformed vertices of 256 bytes through the dispatch slots [V].
- So a first accelerated OpenGL needs **rasterization only**: triangles with depth, stencil, blending and textures, and pixel shaders generated from the texture environment. No vertex shaders beyond a pass-through.
- Core Image needs fragment programs. Without them Tiger runs Core Image in software, as it did on many cards of its time. The minimum viable driver does not need them.
- A full native GLD (all 63 entry points without `GLDriver` beneath) is the long-term form, but its structures are undocumented and Tiger-specific. It should be decided after measuring what the interception approach cannot do (G-01).

## 8. Strategy alternatives compared

| | Approach | For | Against | Verdict |
| --- | --- | --- | --- | --- |
| A | Status quo: compose on GPU, read back, write linear framebuffer | Exact comparison, cursor works, safe | Cannot beat software; most transfers are wasted | Keep as **check mode** only |
| B | **Direct composition**: the GLD composes into a tiled surface the kernel shows; no readback; unknown draws uploaded | Removes steps 4 to 6; feasibility shown in G4c to G4g; reuses every existing part | Needs cursor, mode handover, texture cache, full coverage of the compositor's operations | **Recommended** |
| C | Native GLD without `GLDriver` | Clean; needed eventually for full OpenGL | Largest unknown; nothing in it helps Quartz Extreme sooner | Later, after G-01 |
| D | 2D plug-in acceleration only | Small | Measured: no gain | Obsolete |
| E | Stay on the software desktop, tune the present | Already usable | No acceleration | The fallback if B fails |
| F | GPU writes the linear framebuffer by memory export | Keeps one framebuffer, cursor for free | Unverified on hardware; still pays the second conversion | Optional research |

## 9. Feasibility

- **Quartz Extreme with the compositor on the GPU: feasible** [P, well supported]. Every gate has passed alone on hardware, the compositor's operation set is small and known, and the GPU has drawn live frames to the screen. Open risks: cursor, upload speed, heap size.
- **Fixed-function OpenGL for applications: feasible** [P]. All GPU features it needs passed in the catalog tests. The unknowns are in Tiger's GLD interface for textures and drawables of applications.
- **ARB fragment programs and Core Image on the GPU: uncertain** [U]. It needs a compiler to Xenos shader code and knowledge of what GLEngine passes down. Not needed before the third maturity level.
- **Recovery from a GPU hang without reboot: not shown to be possible** [V that all tried resets fail]. The driver must be designed so that a hang is rare (the checker) and survivable (fallback to the software desktop).
- **Production quality in the strict sense** depends on the last point and on the second-start stall. A driver that needs a reboot after a GPU hang can be dependable if hangs do not happen; that has to be shown by endurance tests, not assumed.
