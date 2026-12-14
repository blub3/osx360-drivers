# Xenos GPU driver: roadmap

**This is the authoritative development plan** from 2026-12-04, written from `gpu/xenos-driver` at `5c7d777`. It replaces the phase list in `gpu-driver-plan.md` (kept at `history/gpu-driver-plan-2026-12-04.md`). The reasons for every change are in `GPU-DRIVER-TECHNICAL-AUDIT.md` and `GPU-DRIVER-PLAN-CHANGELOG.md`; the design is in `GPU-DRIVER-ARCHITECTURE.md`.

Work log, handover rules and the status of finished steps stay in `gpu-driver-plan.md`. When a task here is finished, its row there gets the result and the commit, as before.

## 1. Rules for every task

**Hardware safety (unchanged, from the plan):**

- Write the pass criteria before a hardware run. Every run also checks SSH, WindowServer, Finder, Dock, network and audio.
- Every reboot needs the owner. Never reboot unattended. Restart the GUI only with `tools/host/xbox-gui.sh`.
- Never write all ones to `RBBM_SOFT_RESET`. Never enable a GPU interrupt source before its handler is proven on the thread that receives it.
- No new kernel import that no booting kext has. No 64-bit division in kernel code.
- Never commit build output, Apple's binaries, disassemblies, keys or `Configuration.plist`.
- Merge into `main` only after a passing hardware test and the owner's OK.

**New rules from the audit:**

- **Reads of unknown registers are experiments,** not free looks (`0x87E4` set a read error). One register at a time, with `RBBM_INT_STATUS` and the present counter checked after each.
- **A host test or the model is never proof for hardware.** A task is VERIFIED only with a hardware result in the log.
- **Check mode is the referee.** Every change to composition must still pass in check mode (the readback path) before it runs in composite mode.
- **Copy no code from a source whose licence is not established** (libxenon has no licence header in the files read).

**Restart cost of a task** (as in the plan): R0 a program over SSH; R1 GUI restart; R2 hand-loaded kext other than `XenosGPU`; R3 reboot (owner); R4 boot-stick change (owner); R5 power cycle after a hang (owner).

**Definition of done, common to all tasks.** A task is done when all of these hold; each task adds its own points:

1. The acceptance criteria were written in the log before the run and are met with numbers.
2. Host tests pass, including at least three deliberate faults that the new test catches.
3. The usual health checks pass after the run (SSH, desktop, network, audio, no new crash or panic log).
4. The log entry and the status row in `gpu-driver-plan.md` are written, committed and pushed.

Status values used here: PLANNED, READY (no open prerequisite), BLOCKED, OPTIONAL. Complexity: S (up to a day), M (2 to 4 days), L (1 to 2 weeks), XL (more). These are working days of an agent with the owner available for runs.

## 2. Phases, milestones, releases

| Phase | Content | Ends with |
| --- | --- | --- |
| D | Decisions only the owner can take | D-01 to D-03 answered |
| E | Bounded experiments that decide the design | E-01 to E-03 done (E-04 to E-07 run alongside) |
| A | Close the open step 4.3 work | Check mode frozen and tagged |
| B | Direct composition and Quartz Extreme | **Milestone 7 = maturity level 1**: preview release, hand-loaded |
| C | Robustness and integration | **Milestone 8 = level 2**: in the mkext, merged into `main` |
| G | OpenGL for applications | **Milestone 9 = level 3** |
| P | Production quality | **Milestone 10 = level 4** |

The four maturity levels are defined in `GPU-DRIVER-PROGRESS-REPORT.md`, section 8.

## 3. Dependencies

```mermaid
flowchart LR
  D01["D-01 tolerance"] --> B04
  D02["D-02 direct composition"] --> A01
  D03["D-03 close C3"] --> A01
  A01["A-01 freeze check mode"] --> B03
  A02["A-02 scenes and targets"] --> B10
  E01["E-01 cursor"] --> B02
  E02["E-02 upload speed"] --> B06
  E03["E-03 frame cost"] --> B01
  B01["B-01 screen surface"] --> B03["B-03 compose direct"]
  B01 --> B07["B-07 mode handover"]
  B03 --> B04["B-04 full coverage"]
  B03 --> B05["B-05 unknown drawings"]
  B03 --> B06["B-06 texture cache"]
  B07 --> B02["B-02 cursor"]
  B02 --> B08["B-08 gate set"]
  B04 --> B08
  B05 --> B08
  B06 --> B08
  B08 --> B09["B-09 pacing"]
  B09 --> B10["B-10 level 1"]
  B10 --> C01["C-01 GPU loss"]
  B10 --> C02["C-02 modes"]
  B10 --> C03["C-03 throughput"]
  E04["E-04 interrupt"] -.-> C04["C-04 interrupt waits"]
  C01 --> C05["C-05 boot integration"]
  C02 --> C05
  C05 --> C06["C-06 endurance"]
  C06 --> C08["C-08 level 2, merge"]
  C08 -.-> E07["E-07 source pages"]
  C07["C-07 test bench groups"] --> C08
  B10 --> G01["G-01 interface spike"]
  G01 --> G02["G-02 app surfaces"]
  G01 --> G03["G-03 rasterization"]
  G03 --> G04["G-04 fragment shaders"]
  G03 --> G05["G-05 textures"]
  G02 --> G06["G-06 pixel paths"]
  G04 --> G07["G-07 fallback policy"]
  G05 --> G08["G-08 FBO"]
  G04 --> G09["G-09 fragment programs"]
  G07 --> G11["G-11 level 3"]
  G08 --> G11
  G09 --> G11
  C08 --> P01["P-01 endurance"]
  G11 --> P02["P-02 tuning"]
  P01 --> P03["P-03 level 4"]
  P02 --> P03
  E05["E-05 second-start stall"] -.-> P01
```

**Critical path to level 1:** D-02 → E-03 → B-01 → B-03 → B-07 → B-02 → B-04 and B-06 → B-08 → B-09 → B-10.

**What can run alongside** (host work while the hardware is busy or the owner is away): A-02, C-07, the host parts of B-04, B-05 and B-06, the reading parts of E-04 and E-05, and G-01's preparation.

**Postponed or dropped:** the 2D plug-in speed-up (dropped), the shader filter as a default (off), a native GLD, vertex shaders, GLSL, memory export, a fix for the second-start stall. None is needed for levels 1 and 2.

**Decisions to settle first:** D-01, D-02, D-03.

## 4. Tasks

### Phase D: decisions

#### D-01 Tolerance policy for composition

- **Status:** DONE (owner, 2026-12-04: as proposed). **Complexity:** S. **Risk:** low. **Repository:** `osx360-drivers`. **Cost:** none.
- **Description:** Decide what "correct" means for each class of compositor operation.
- **Reason:** The rule "±1 against `GLRendererFloat`" is the owner's, is written nowhere as policy, and made the hardware's 6-bit filter weights a blocker (audit 7.2).
- **Prerequisites:** none.
- **Files:** `docs/GPU-DRIVER-TEST-STRATEGY.md` (section 4), `XenosGLD/src/xenos_compose.c` (later, in B-04).
- **Approach:** Recommended: unscaled opaque exact; blended ±1; faded ±2; filtered operations **exact against the hardware model** and within ±8 of 255 against the GL reference, checked on synthetic scenes; the shader filter stays in the tree, off.
- **Validation:** none (a decision).
- **Expected results:** Stretched linear copies become acceptable on the GPU without C3.
- **Acceptance criteria:** The owner's answer is in the log, with the numbers.
- **Done when:** the test strategy's table carries the decided values.

#### D-02 Adopt direct composition

- **Status:** DONE (owner, 2026-12-04: yes). **Complexity:** S. **Risk:** low. **Cost:** none.
- **Description:** Confirm that the compositor's target becomes a GPU surface shown without readback, and that the readback path becomes check mode.
- **Reason:** Audit 7.1: the current live path cannot be faster than software.
- **Prerequisites:** none.
- **Files:** this roadmap.
- **Approach:** Read audit section 7 and 8 and architecture section 4; say yes, no, or "after E-03".
- **Validation:** none.
- **Expected results:** Phase B starts.
- **Acceptance criteria:** The owner's answer in the log.
- **Done when:** recorded.

#### D-03 Close C3 and the failed run c3d

- **Status:** DONE (owner, 2026-12-04: C3 stopped). **Complexity:** S. **Risk:** low. **Cost:** none.
- **Description:** Choose what happens to the open decision of 2026-12-04 (investigate c3d offline, rerun, or stop C3).
- **Reason:** c3d failed because WindowServer drew only the inside of a window in one update, not because of the filter. With D-01 as recommended the filter is not needed on the live path.
- **Prerequisites:** D-01.
- **Files:** `docs/gpu-driver-plan.md` (log).
- **Approach:** Recommended: stop C3 with the filter kept off; keep the c3d recording as a test case for B-03 (an update that draws part of a window is normal and must compose correctly).
- **Validation:** none.
- **Expected results:** No more runs for C3.
- **Acceptance criteria:** The owner's answer in the log.
- **Done when:** recorded, and the c3d scene is listed in A-02's scene set.

### Phase E: experiments

#### E-01 Cursor: the hardware block, and how the cursor is drawn today

- **Status:** DONE (2026-12-04: (a) software cursor in the framebuffer, not drawn by the GL compositor; (b) the registers decoded and zero; (c) the block keeps no value, nothing shown: the pointer must be drawn). **Complexity:** S. **Risk:** medium (register reads). **Cost:** R0, one session.
- **Description:** (a) Find out how the cursor reaches the screen today and under Quartz Extreme. (b) Read `0x6400`, `0x6408`, `0x6410`, `0x6414`, `0x6418`, `0x6424` with the debug client. (c) Only if (b) looks like the documented block: one guarded write test.
- **Reason:** The plan has no cursor. Direct composition needs one (audit 5 "missing", 6.4).
- **Prerequisites:** none.
- **Files:** `tools/gpu/xenos-gpu.c` (reads exist; a write to these six offsets must be added to the debug client's allowed list in `XenosGPU/src/XenosGPU_Debug.cpp`, which is a kernel change: R3).
- **Approach:** (a) R0: read the framebuffer's registry properties and the logging GLD's records while the mouse moves; a cursor-sized layer that follows the mouse would show a GL cursor. (b) R0: one register per command, checking `RBBM_INT_STATUS` and the frame counter after each. (c) After a reboot with the changed debug client: under the update lock (bit 16 of `0x6424`), point the cursor at a 64 by 64 test picture in the heap, enable, move, disable, restore every value read in (b).
- **Validation:** The owner sees the test picture move, or not. Health checks.
- **Expected results:** Either "hardware cursor works, with this format" or "no cursor block; emulate in the present pass".
- **Acceptance criteria:** (a) answered with evidence; (b) six values logged twice, equal, no read error; (c) seen and restored, or skipped with the reason.
- **Done when:** architecture 4.1 names the chosen form.

#### E-02 Upload speed

- **Status:** DONE (2026-12-04, two boots; 64-bit stores 237 MB/s, a 1080p upload 36 ms). **Complexity:** S. **Risk:** low. **Cost:** R0.
- **Description:** Measure how fast pixels get from a process into GPU memory: word stores through the uncached mapping, for 64 KiB to 8 MiB.
- **Reason:** After the round trip is gone, uploads are the main cost. The speed was never measured as a design input (audit 7.6).
- **Prerequisites:** none.
- **Files:** `tools/gpu/cpu-probe` (extend), `libxenos/xenos_client.c`.
- **Approach:** Time 100 uploads of each size from cached source memory; report MB/s and the spread. Compute what a full-screen window upload and a 256 by 256 change cost. If a full-screen upload costs more than 16 ms, plan a cached upload mapping with explicit flushes as an addition to B-06 (kernel change, R3) and measure it there.
- **Validation:** Numbers in the log; repeat once on another boot.
- **Expected results:** A table of sizes and times.
- **Acceptance criteria:** Spread under 10 % between the two boots.
- **Done when:** B-06's budget and upload rule are written from the numbers.

#### E-03 Frame cost of direct composition

- **Status:** DONE (2026-12-04). **Complexity:** S. **Risk:** low. **Cost:** R0/R1 with the existing test keys.
- **Description:** With the G4d to G4g paths as they are, measure a composed frame end to end without readback: upload, GPU time, show.
- **Reason:** It is the number that justifies phase B, and it sizes B-01.
- **Prerequisites:** none (uses `XenosGPUCompositorScanoutTest`, `XenosGPULiveScanoutTest`).
- **Files:** `XenosGLD/src/xenos_gpu_exec.c` (timers exist: `xenos_gpu_exec_seconds`), `tools/host/ws-g3.sh`.
- **Approach:** Replay three recorded updates (small menu, window move, full screen) 100 times each through the scanout path and through check mode. Report median and 95th percentile of each part.
- **Validation:** Pictures equal to check mode's within the D-01 limits.
- **Expected results:** [P] under 10 ms for a window move at 1080p without uploads; the check-mode figure for the same update is about 43 ms at the 95th percentile.
- **Acceptance criteria:** Numbers for all three updates on both paths.
- **Done when:** the result is in the log. ~~If direct composition is not at least twice as fast, stop and review phase B.~~ The owner cancelled this stop rule (2026-12-04): measure, record, continue.

#### E-04 GPU interrupt

- **Status:** READY for the reading part; hardware part needs the owner. **Complexity:** M. **Risk:** high (a wrong step can freeze the console). **Cost:** at most 2 reboots, then stop.
- **Description:** Test two leads: the command-stream interrupt packet with a CPU mask, and the VBlank interrupt with mask `0x6540` bit 0 and acknowledge `0x6534` bit 4.
- **Reason:** Step 1.2b was deferred for lack of a lead (audit 6.2).
- **Prerequisites:** vector `0x58` dispatch on `gpudev` (exists [V]); a handler that counts and acknowledges on **every** thread before any source is enabled.
- **Files:** `XenonPlatform/src/Interrupts/*`, `XenosGPU/src/XenosGPU_Ring.cpp`, `XenosGPU_Debug.cpp`, `docs/gpu-panic-and-interrupts.md`.
- **Approach:** Reading first: the packet's opcode and argument from Xenia's `xenos.h` and `command_processor.cc`; the acknowledge order from the Free60 Linux handler. Then one boot: read `0x6540` and `RBBM_INT_CNTL` (what did the system software leave enabled?), count arrivals of `0x58` per thread with all sources as found. Second boot only if the first explains the arrivals: emit one interrupt packet aimed at thread 0 from the kernel (never from a client) and count.
- **Validation:** Interrupt counters per thread; fences still complete by polling.
- **Expected results:** Either a fence interrupt on thread 0, or a written negative result with what was seen.
- **Acceptance criteria:** No freeze; counters logged; every changed register restored.
- **Done when:** `gpu-panic-and-interrupts.md` holds the result and C-04 is set to READY or dropped.

#### E-05 Second-start stall

- **Status:** IN PROGRESS (comment corrected; b01's dumps at load and after 100 presents seen on hardware; at stop and at a stall still to see). Hardware part OPTIONAL. **Complexity:** M. **Risk:** medium. **Cost:** at most 3 reboots in total, then stop and record.
- **Description:** Find why a second start stalls after 71 to 73 resolves, or record precisely what is known.
- **Reason:** It costs a reboot for every kernel change and makes a GPU hang final (audit 6.1). It does **not** block levels 1 to 3.
- **Prerequisites:** none.
- **Files:** `XenosGPU/src/XenosGPU_Ring.cpp` (the comment about XeLL is wrong and must be corrected in this task), `docs/gpu-driver-plan.md`.
- **Approach:** (1) Reading: libxenon `edram.c` `edram_init` step by step, written up as a list of register operations with their purpose where known. (2) One boot: dump the 108 registers of `kDumpRegisters` at four moments (first start, after 100 presents, after stop, at the stall of the second start) and diff. (3) Only with a specific suspect from (2): one test of that suspect. No reset experiments.
- **Validation:** The diff in the log.
- **Expected results:** [P] no fix; a narrower description. A fix would be a bonus.
- **Acceptance criteria:** The diff exists; the wrong comment is corrected.
- **Done when:** the risk register's entry R-02 is updated with the result.

#### E-06 Memory export (optional)

- **Status:** OPTIONAL. **Complexity:** M. **Risk:** high (unknown hardware behaviour, loosens the checker). **Cost:** R3.
- **Description:** Test whether a shader can write linearly addressed memory on this hardware.
- **Reason:** It would let the GPU write Tiger's linear framebuffer (audit 6.5). The target design does not need it.
- **Prerequisites:** B-10 done; a host test of a checker rule that bounds the export to one allocation.
- **Files:** `XenosGPU/src/XenosCommandCheck.c`, `libxenos/xenos_shader.c`, `tools/gpu/test-command-check.c`.
- **Approach:** Root-only test path; one 64-element export into a fenced allocation with guard words before and after.
- **Validation:** Guard words intact; elements as written.
- **Expected results:** Unknown.
- **Acceptance criteria:** No hang, or a hang contained by the watchdog and recorded.
- **Done when:** recorded. Do not start it before level 1.

### Phase A: close the open work

#### E-07 Source pages: change bits instead of the hash; in-place reads (optional)

- **Status:** WAITING until level 2 passes (decision 30, 2026-12-11). **Complexity:** M (route A), L (route B). **Risk:** medium (route A: a kext that clears change bits); high (route B: loosens the checker). **Cost:** R2 for route A's first step.
- **Description:** Route A: the kernel watches the change bits of the pages under each cached client-storage source, with one generation per page, so the GLD hashes a source only when one of its pages changed. Route B: the GPU reads those pages in place, row by row in pieces of at most one page, with no copy.
- **Reason:** In queue 49 (2026-12-11) almost all hash time (3,726.7 MiB, about 23.9 s of 24.5 s) went to proving that a source had not changed. GLEngine's revision is no change signal (texlog). Neither route brings an 800 x 600 move under 33 ms, so it does not replace the cap for level 1.
- **Prerequisites:** level 2 (C-08). For route B, also the owner's decision on the checker.
- **Files:** a test kext `XenosPageWatch` (first step), later `XenosGPU/src/XenosGPUClient.cpp`, `XenosGLD/src/xenos_texture_cache.c`; XenonPlatform's boot-time symbol resolver (a `shared:` change) for the mkext.
- **Approach:** `docs/gpu-source-pages-study.md` (`bf48b0c`): Tiger's interfaces read in xnu-792.24.17, the work, the risks and the unknowns.
- **Validation:** the study's section 6: one console run of the test kext and `page-watch-test`, seven criteria; then a scene run with `pages check`.
- **Expected results:** the hash of unchanged sources replaced by a poll of their pages (predicted at most 1 ms per 470 pages, against 8.7 ms).
- **Acceptance criteria:** 0 missed changes in the test program and in the scene run's check mode; wired pages back after unwatch and after a killed client; the change bits set again before unwiring.
- **Done when:** recorded, and route A either used or closed with its reason.

**Open question after level 2 (the lead, 2026-12-11; a question, not a task):** on the GPU path WindowServer still spends
about 30 ms of its own per 800 x 600 move (queue 49, run 2: 57.0 ms per move, of which 27.0 ms is the GPU path). What that
work is, and whether the GPU path could take any of it away, is the open question behind large window moves.

#### A-01 Freeze check mode

- **Status:** READY (D-02, D-03 done). **Complexity:** S. **Risk:** low. **Cost:** R0.
- **Description:** Declare the readback path ("GPU alone" as of `5c7d777`) the reference, give it a name in the build (`check`), and tag the commit.
- **Reason:** Phase B changes the live path; the referee must not move.
- **Prerequisites:** D-02, D-03.
- **Files:** `XenosGLD/make-gld.sh`, `docs/gpu-driver-plan.md`.
- **Approach:** No behaviour change. A tag `gpu-check-mode-1`; the variant names in `make-gld.sh` documented in one table.
- **Validation:** `make-gld.sh` host tests pass unchanged on the G5.
- **Expected results:** A fixed reference.
- **Acceptance criteria:** Tag pushed; host tests green.
- **Done when:** the tag exists and the log names it.

#### A-02 Acceptance scenes and targets

- **Status:** READY. **Complexity:** M. **Risk:** low. **Cost:** host work, then R1.
- **Description:** Define the scripted desktop scenes and the numbers that milestone 7 and 8 are judged by.
- **Reason:** Step 4.5 has no criteria (audit 5).
- **Prerequisites:** none.
- **Files:** `docs/GPU-DRIVER-TEST-STRATEGY.md` (section 6), `tools/host/ws-g3.sh`, `tools/gpu/window-check.c`, `tools/gpu/window-bench.m`.
- **Approach:** Ten scenes (list in the test strategy): idle desktop, menu, window move, resize, overlap, Dock magnify, minimise (genie), Exposé, Dashboard, fast user switch cube. For each: how it is started over SSH, what is recorded, the pass rule. Record today's software-desktop figures as the baseline.
- **Validation:** Each scene runs three times on the software desktop with repeatable figures.
- **Expected results:** A baseline table.
- **Acceptance criteria:** Ten scenes scripted or marked "owner by hand" with the reason.
- **Done when:** the baseline is in the log.

### Phase B: direct composition and Quartz Extreme

#### B-01 Kernel: screen surface interface

- **Status:** DONE (2026-12-04: every hardware criterion met on the b01 boot). Form: the second scanout buffer as the screen surface, shown directly; see the plan log of 2026-12-04. **Complexity:** M. **Risk:** medium. **Cost:** R3 for each kernel build.
- **Description:** Turn the scanout test operations into a product interface: attach a screen surface, present damaged rectangles after a fence, detach. Only the WindowServer process may attach; detach happens by itself when the client closes.
- **Reason:** Architecture 4.2 and 4.7.
- **Prerequisites:** E-03; E-01's result for the form (flip, or present pass with cursor).
- **Files:** `XenosGPU/src/XenosGPUProtocol.h`, `XenosGPUClient.cpp`, `XenosGPU_Flip.cpp`, `XenosGPU.cpp` (present), `XenosLiveScanoutGrant.h`, `libxenos/xenos_client.[ch]`, `tools/gpu/test-command-check.c`.
- **Approach:** Keep the test keys working until B-10. The composite surface is a kernel-owned allocation that the attached client may name as a resolve destination; the checker gets one more allowed destination for that client only. Present: the kernel draws the listed rectangles (8 by 8 aligned, at most 64) from the composite surface into EDRAM and resolves them into the scanout, after the given fence. In software mode nothing changes.
- **Validation:** Host: checker tests for the new destination (another client naming it is refused; rectangles outside the screen are refused). Xbox: `xenos-test` draws a moving pattern through the interface for 10 minutes; kill the client and see the software desktop return.
- **Expected results:** A composed 1080p frame shown in under 5 ms of GPU time.
- **Acceptance criteria:** 36,000 presents without a stall; client kill returns the desktop within one second, 10 of 10; software mode unchanged (step 1.1's checks).
- **Done when:** common points, and `XenosGPUProtocol.h` documents the calls.

#### B-02 Cursor in composite mode

- **Status:** IN PROGRESS (first form verified on hardware 2026-12-04 with b04: `pointer-sweep`, 1,000 moves by program, every check 0 pixels; b03's watch had been off on a version check. Open: other pointer shapes, the drawn pointer of the second form for when the CPU stops drawing every update). **Complexity:** M. **Risk:** medium. **Cost:** R4 (framebuffer kext is in the mkext).
- **Description:** The cursor is visible and follows the mouse in composite mode, and behaves exactly as today in software mode.
- **Reason:** Audit 5 "missing".
- **Prerequisites:** E-01, B-01, B-07.
- **Files:** `XenonFramebufferTest/src/*` (cursor hooks of `IOFramebuffer`), `XenosGPU/src/XenosGPU.cpp` or `XenosGPU_Flip.cpp`, `include/` (a small shared header for image and position).
- **Approach:** Hooks answer "unsupported" unless composite mode is on. Hardware form: program the cursor block. Emulated form: `XenosGPU` keeps the image (ARGB, up to 64 by 64) in the heap and draws it in the present pass; a move presents the old and the new rectangle.
- **Validation:** Scene "cursor sweep": 1,000 scripted moves; a camera-free check by reading the scanout area around the cursor through check mode's reader.
- **Expected results:** Cursor latency of one frame.
- **Acceptance criteria:** No trail, no missing cursor in 1,000 moves; arrow, I-beam, wait cursor and a drag image shown correctly (owner); software mode byte-identical to before in `window-check`.
- **Done when:** common points; the old boot entry stays on the stick as fallback.

#### B-03 GLD: compose into the screen surface

- **Status:** IN PROGRESS (b03-2 on b02, 2026-12-04: 88 updates drawn by the GPU, five of six whole-screen checks exact; one failed on the kernel's software pointer, which the seed copies from the framebuffer; rerun after B-02; A-02's ten scenes still to come). **Complexity:** M. **Risk:** medium. **Cost:** R1.
- **Description:** In composite mode the GLD draws the update's layers into the screen surface and asks for a present. No readback, no write into the linear framebuffer.
- **Reason:** Audit 7.1.
- **Prerequisites:** A-01, B-01.
- **Files:** `XenosGLD/src/xenos_gld_display.c`, `xenos_gpu_exec.c`, `xenos_display.c`, `XenosGLD/test/test-gpu-exec.c`.
- **Approach:** A build variant `direct` beside `check`. An update that draws only part of the screen (the c3d case) composes only that part; everything else in the screen surface stays. Updates the compose step refuses still go the old way in this task (B-05 changes that), which means: read the screen surface is **not** needed, the CPU picture is uploaded whole.
- **Validation:** Host model: same layers through `check` and `direct` give the same picture. Xbox: A-02's scenes, compared by reading the screen surface back **after** the run.
- **Expected results:** Window move at 1080p well under 16 ms for the GPU part.
- **Acceptance criteria:** All ten scenes: differences within D-01; no update slower than in check mode.
- **Done when:** common points; the owner calls the desktop "usable and normal".

#### B-04 GLD: every compositor operation on the GPU

- **Status:** BLOCKED on D-01, B-03. **Complexity:** L. **Risk:** medium. **Cost:** R0, R1.
- **Description:** Remove the refusals for operations the compositor uses: linear stretched copies, shrinking copies, areas of any size, the second and third texture unit where the logs show them.
- **Reason:** Architecture 4.4. In h9 only 28 of 1,104 updates were shown by the GPU.
- **Prerequisites:** D-01, B-03.
- **Files:** `XenosGLD/src/xenos_compose.c`, `xenos_compose.h`, `libxenos/xenos_2d.c`, `tools/gpu/gpu-model.h`, `XenosGLD/test/test-compose.c`.
- **Approach:** First count: run the ten scenes with the logging build and list every refusal reason with its number. Work the list from the top. For each operation: extend the hardware model from measurements (`xenos-test probe2d`), then allow it. Lift the pixel limits of the owner's file in composite mode only.
- **Validation:** Model tests with deliberate faults; `xenos-test 2d` random runs of at least 1,000 operations for each new class; the scenes.
- **Expected results:** More than 95 % of updates in the scenes fully on the GPU.
- **Acceptance criteria:** The refusal count for the ten scenes is under 5 % of updates, each remaining reason named.
- **Done when:** common points; the refusal table is in the log.

#### B-05 GLD: unknown drawings as uploaded layers

- **Status:** BLOCKED on B-03. **Complexity:** M. **Risk:** medium. **Cost:** R1.
- **Description:** A drawing the compose step does not understand no longer sends the whole update to the CPU. The CPU renderer draws only that drawing's rectangle into a picture; the GPU places it as a layer in order.
- **Reason:** Audit 7.3.
- **Prerequisites:** B-03.
- **Files:** `XenosGLD/src/xenos_compose.c`, `xenos_cpu_draw.c`, `xenos_gld_cpu.c`, `xenos_gpu_exec.c`.
- **Approach:** The CPU picture needs the pixels under it only if the drawing blends; then read just that rectangle back (cached). Opaque unknown drawings need no readback.
- **Validation:** Host: random updates with one unknown drawing among known ones, compared with all-CPU.
- **Expected results:** An unknown drawing costs its own area, not the screen's.
- **Acceptance criteria:** 1,000 random updates equal within D-01; the scenes unchanged.
- **Done when:** common points.

#### B-06 Texture cache

- **Status:** BLOCKED on E-02, B-03. **Complexity:** L. **Risk:** medium. **Cost:** R1; R3 if a cached upload mapping is added.
- **Description:** GPU copies of WindowServer's textures are kept between updates, updated by changed rows, and evicted by age under a budget.
- **Reason:** Architecture 4.5; without it every update uploads every layer.
- **Prerequisites:** E-02, B-03.
- **Files:** new `XenosGLD/src/xenos_texture_cache.[ch]`, `xenos_gpu_exec.c`, `XenosGLD/test/` (new test), `XenosGPU/src/XenosGPU_Memory.cpp` only if the mapping kind is added.
- **Approach:** Key: GLEngine's texture object and its storage address. Changed rows from the texture-modify calls the logging GLD already records. Budget: 64 MiB to start. A stale copy is the worst defect here: in check builds, hash the source rows at use and compare with the hash at upload.
- **Validation:** Host: a model of the cache with random binds, changes and evictions. Xbox: scenes; a stress that opens 60 windows.
- **Expected results:** A window move uploads nothing.
- **Acceptance criteria:** Zero stale-copy hits in the scenes and the stress; heap never exhausted; upload volume for "window move" under 1 % of what it is without the cache.
- **Done when:** common points; heap statistics before and after in the log.

#### B-07 Mode handover

- **Status:** BLOCKED on B-01. **Complexity:** M. **Risk:** medium. **Cost:** R1.
- **Description:** Entering composite mode seeds the screen surface from the linear framebuffer; leaving it writes the last picture back. Covers GUI start, GUI stop, a killed WindowServer and Quartz Extreme switched off.
- **Reason:** Architecture 4.2.
- **Prerequisites:** B-01.
- **Files:** `XenosGPU/src/XenosGPU_Flip.cpp`, `XenosGLD/src/xenos_gpu_exec.c` (`live_seed` exists), `XenosAccel/src/XenosAccel.cpp`.
- **Approach:** (2026-12-04: with B-03's first form the framebuffer is always current, so the write-back below is not needed; what remains is testing the transitions.) The write-back on a clean leave is done by the GLD (cached readback of the whole surface, 27.9 ms, once). On a kill there is no write-back: the kernel switches to the linear framebuffer as it is, and the restarting WindowServer repaints.
- **Validation:** 20 cycles of GUI stop and start; 10 kills; a check with the query client's shape that WindowServer draws nothing into the linear framebuffer while composite mode is on.
- **Expected results:** No black or stale frame longer than the GUI restart itself.
- **Acceptance criteria:** 30 of 30 transitions end in a correct desktop; the "nothing outside GL" check holds over all ten scenes, or the exceptions are listed and handled.
- **Done when:** common points.

#### B-08 Quartz Extreme gate set as one configuration

- **Status:** BLOCKED on B-02, B-04, B-05, B-06. **Complexity:** M. **Risk:** medium. **Cost:** R1, R2.
- **Description:** All gates on together, from one script, with one way back: accelerator keys, video memory in the renderer record, pixel format, aperture, null 2D plug-in, revision, surface client.
- **Reason:** Each gate passed alone (4.2a to 4.2d, s1 to s4b); the set is assembled by hand today.
- **Prerequisites:** B-02, B-04, B-05, B-06.
- **Files:** `tools/host/ws-g3.sh` (or a new `qe.sh`), `XenosAccel/Info.plist`, `tools/host/cg-config.sh`, `XenosGLD/src/xenos_gld.h` (renderer record).
- **Approach:** `qe.sh on|off|status`. Report video memory from the cache budget (at least 48 MB for 1080p transitions). `off` restores every key and the settings file from its backup.
- **Validation:** `qe-probe`, `accel-probe --keys` before and after; System Profiler's line. With the set on: a windowed OpenGL test program and one screen-saver preview, both drawn by Apple's software renderer through our GLD's pass-through. Windowed application OpenGL has not been run on the new stack (only off-screen, `gl-check`); if a window stays empty, the smallest part of G-02 that fixes it moves before B-10.
- **Expected results:** System Profiler reports Quartz Extreme as supported; WindowServer runs its GL compositor on our GLD; applications' OpenGL windows still show.
- **Acceptance criteria:** 10 of 10 `on`/`off` cycles end with identical key hashes; the profiler line is in the log; both OpenGL windows show the right picture.
- **Done when:** common points.

#### B-09 Frame pacing

- **Status:** BLOCKED on B-08. **Complexity:** M. **Risk:** medium. **Cost:** R3.
- **Description:** A composed frame becomes visible at a VBlank, never mid-frame; the GLD's flush returns when the frame is queued, not when it is shown.
- **Reason:** Audit 5 "missing". The flip code waits in a loop with interrupts off.
- **Prerequisites:** B-08.
- **Files:** `XenosGPU/src/XenosGPU_Flip.cpp`, `XenosGPU.cpp`.
- **Approach:** With polling: the present timer checks the VBlank bit and issues at most one present per frame; frames arriving faster replace the queued damage (union of rectangles). Interrupts off only for the register writes of a flip, not for the wait.
- **Validation:** A scene that alternates two colours every frame for 60 s, read back by the scanline counter: no present outside the blank lines.
- **Expected results:** No tearing; at most one frame of delay.
- **Acceptance criteria:** 3,600 frames, 0 presents outside VBlank; audio clean during the test.
- **Done when:** common points.

#### B-10 Milestone 7: level 1 acceptance

- **Status:** BLOCKED on B-09, A-02. **Complexity:** M. **Risk:** low. **Cost:** one long session with the owner.
- **Description:** The acceptance run for "minimum viable driver".
- **Reason:** Replaces step 4.5.
- **Prerequisites:** B-09, A-02.
- **Files:** `docs/gpu-driver-plan.md` (log), test strategy section 6.
- **Approach:** The ten scenes three times each; two hours of use by the owner; then check mode over the same scenes.
- **Validation:** As listed in the test strategy.
- **Expected results:** A desktop that is visibly smoother than the software one in window moves.
- **Acceptance criteria:** Level 1 definition (progress report, section 8) met point by point.
- **Done when:** the owner signs the log entry; a tag `gpu-qe-preview-1`; a preview release note.

### Phase C: robustness and integration

#### C-01 GPU loss in composite mode

- **Status:** BLOCKED on B-10. **Complexity:** M. **Risk:** high. **Cost:** R5 for each test (the hang is real).
- **Description:** When the watchdog fires in composite mode, the system returns to a working software desktop without a reboot.
- **Reason:** Architecture 4.2 rule 3. Today's fallback shows the linear framebuffer, which is stale in composite mode.
- **Prerequisites:** B-10.
- **Files:** `XenosGPU/src/XenosGPU.cpp` (`declareHang`), `XenosAccel/src/XenosAccel.cpp`, a small root helper that restarts the GUI.
- **Approach:** On loss: CPU refresh on; a kernel notification; `XenosAccel` removes its keys; the helper restarts the GUI. Test with the hang injection of step 1.5.
- **Validation:** Three injected hangs.
- **Expected results:** Desktop back in software within 20 s; SSH never lost.
- **Acceptance criteria:** 3 of 3.
- **Done when:** common points.

#### C-02 Display modes in composite mode

- **Status:** BLOCKED on B-10. **Complexity:** S. **Risk:** medium. **Cost:** R1.
- **Description:** Switching 720p and 1080p while composite mode is on.
- **Reason:** Works in software mode [V]; the screen surface has a size.
- **Prerequisites:** B-10.
- **Files:** `XenosGPU/src/XenosGPU_Flip.cpp`, `XenosGLD/src/xenos_gpu_exec.c`.
- **Approach:** Leave composite mode, switch, enter again with a new surface.
- **Validation:** 10 switches each way.
- **Expected results:** A correct desktop after each.
- **Acceptance criteria:** 20 of 20.
- **Done when:** common points.

#### C-03 Submission throughput

- **Status:** BLOCKED on B-10. **Complexity:** M. **Risk:** medium. **Cost:** R3.
- **Description:** Reduce the cost of a submission where measurement shows it matters.
- **Reason:** Audit 7.5.
- **Prerequisites:** B-10; a profile of the scenes that names the share of time in submit and wait.
- **Files:** `XenosGPU/src/XenosGPU_Submit.cpp`, `XenosCommandCheck.[ch]`, `libxenos/xenos_context.c`.
- **Approach:** In order, each only if the profile asks for it: several checked batches in one call; skip the display-state re-emit when the same client submits again with no present in between; raise the word limit. Indirect buffers only with a kernel-owned copy.
- **Validation:** `xenos-test stress`; checker host tests; the scenes.
- **Expected results:** Fewer system calls per frame.
- **Acceptance criteria:** The profile's submit share at least halved, with no new refusal or hang in 100,000 submissions.
- **Done when:** common points.

#### C-04 Waits by interrupt

- **Status:** BLOCKED on E-04 (dropped if E-04 is negative). **Complexity:** M. **Risk:** high. **Cost:** R4.
- **Description:** Fence waits and VBlank pacing by interrupt.
- **Reason:** Lower latency and no polling timer.
- **Prerequisites:** E-04 positive.
- **Files:** `XenonPlatform/src/Interrupts/*`, `XenosGPU/src/XenosGPU.cpp`.
- **Approach:** As E-04 found. Polling stays as the fallback, chosen at start.
- **Validation:** 100,000 fences; six threads.
- **Expected results:** Wait latency under 1 ms.
- **Acceptance criteria:** No lost wake-up in 100,000; no spurious interrupt storm.
- **Done when:** common points.

#### C-05 Boot integration

- **Status:** BLOCKED on C-01, C-02. **Complexity:** L. **Risk:** high. **Cost:** R4, once or twice.
- **Description:** `XenosGPU`, `XenosAccel`, the GLD and the plug-in are installed and loaded at boot; all properties are in the repository's plists; the firmware marks the heap reserved; `XenonCoreGraphics` and its test selectors are removed from the boot set.
- **Reason:** Old steps 6.1; audit 3.3.
- **Prerequisites:** C-01, C-02; the import check of `gpu-dev.sh --strict` clean.
- **Files:** all `Info.plist`s, the mkext build scripts, `openbios` `arch/ppc/xbox360/macosx/macosx.c` and the device tree (branch from `codex/usb2-ssd-boot`, never commit to it).
- **Approach:** A new boot entry beside the current default; the old one stays first until the new one passes. Quartz Extreme stays switchable off by one file, read at GUI start, so a bad GLD never locks the owner out.
- **Validation:** 5 cold boots; the scenes; the way back.
- **Expected results:** Acceleration from the first login.
- **Acceptance criteria:** 5 of 5 boots; the off switch works over SSH.
- **Done when:** common points; `handoff-gpu.md` updated.

#### C-06 Endurance: six threads and memory pressure

- **Status:** BLOCKED on C-05. **Complexity:** M. **Risk:** medium. **Cost:** long sessions.
- **Description:** Eight hours of scripted use with six threads; a run with Tiger's memory nearly full.
- **Reason:** Tiger has 272 MiB; nothing has been tested under pressure (audit 5 "missing").
- **Prerequisites:** C-05.
- **Files:** `tools/gpu/` (a scene loop), test strategy section 7.
- **Approach:** The scene loop, plus a program that takes memory until the pager is busy.
- **Validation:** Heap counters, fence counts, `vm_stat`, logs.
- **Expected results:** Flat counters.
- **Acceptance criteria:** 8 h without stall, leak (heap free bytes back within 1 MiB of start after closing all windows) or WindowServer crash.
- **Done when:** common points.

#### C-07 Test bench groups

- **Status:** READY (host work), runs need R0. **Complexity:** M. **Risk:** low.
- **Description:** New groups in `XenosTestBench`: "Compositor" (the 2D operation classes with model pictures), "Screen" (present, damage, cursor), "Speed" (the benchmarks with history), "Endurance" (start and stop of the loops). The three presentation and driver entries without a run function get one or are marked as waiting, with the task they wait for.
- **Reason:** Audit: the bench covers only the 33 ported drawing tests.
- **Prerequisites:** none for the compositor group; B-01 for the screen group.
- **Files:** `XenosTestBench/Resources/Tests.plist`, `XenosTestBench/src/XTBController.m`, `libxenos/xenos_tests*.c`.
- **Approach:** As the existing entries: explanation, reference, seed.
- **Validation:** The owner confirms the pictures in the app, as for step 2.2.
- **Expected results:** Every roadmap milestone has a group.
- **Acceptance criteria:** Each new test passes over 1,000 seeds where a seed applies.
- **Done when:** common points.

#### C-08 Milestone 8: level 2 acceptance and merge

- **Status:** BLOCKED on C-06, C-07. **Complexity:** M. **Risk:** low. **Cost:** owner session.
- **Description:** The desktop smoke test of old step 6.2, then the merge of old step 6.3.
- **Reason:** Level 2.
- **Prerequisites:** C-06, C-07.
- **Files:** `docs/gpu-driver-plan.md`.
- **Approach:** As the level 2 definition; merge commit "Merge the tested Xenos GPU driver".
- **Validation:** Test strategy sections 6 and 7.
- **Expected results:** `main` carries the driver.
- **Acceptance criteria:** Level 2 definition met; the owner's OK in the log.
- **Done when:** merged and pushed; tag `gpu-accel-1`.

### Phase G: OpenGL for applications

#### G-01 Interface spike: what an application context needs from the GLD

- **Status:** BLOCKED on B-10 (the reading part is READY). **Complexity:** M. **Risk:** medium. **Cost:** R0.
- **Description:** Measure, with the logging GLD under three programs (`gl-check`'s 14 scenes, a textured spinning cube, a screen saver), which entry points and dispatch slots are called, with what data: vertices, textures, drawables, programs.
- **Reason:** Decides between rasterization on `GLDriver` and a native GLD (audit 7.7), and sizes G-02 to G-09.
- **Prerequisites:** none for logging.
- **Files:** `XenosGLD/src/xenos_gld_log.c`, `tools/gpu/xenos-gld-log.py`, `docs/gpu-tiger-gl-stack.md` (new section).
- **Approach:** Log only; no drawing change.
- **Validation:** The pictures stay those of the software renderer.
- **Expected results:** A table: call, count, data layout known or not.
- **Acceptance criteria:** Every slot the three programs use is in the table.
- **Done when:** the decision "interception or native" is written with its reasons.

#### G-02 Application surfaces

- **Status:** BLOCKED on G-01. **Complexity:** L. **Risk:** high. **Cost:** R2, R1.
- **Description:** A GL window of an application gets a GPU surface; WindowServer composes it as a texture without a copy. Needs memory shared between two clients in `XenosGPU`.
- **Reason:** Old step 4.4, second part.
- **Prerequisites:** G-01.
- **Files:** `XenosAccel/src/XenosAccelSurface.cpp`, `XenosGPU/src/XenosGPU_Memory.cpp`, `XenosGPUProtocol.h`, `XenosCommandCheck.c`.
- **Approach:** A surface allocation owned by the accelerator, lent for writing to the application's client and for reading to WindowServer's. The checker learns "may read, may not write".
- **Validation:** The catalog's "shared drawable" test; a window drawn by the software path into the surface first.
- **Expected results:** An application's picture appears in its window through the compositor.
- **Acceptance criteria:** Shared-drawable test over 1,000 seeds; kill either process, no leak.
- **Done when:** common points.

#### G-03 Rasterization core

- **Status:** BLOCKED on G-01. **Complexity:** L. **Risk:** medium. **Cost:** R0.
- **Description:** Points, lines, triangles and quads from GLEngine's transformed vertices, with depth, stencil, blending, scissor, face culling and polygon offset, into a surface of any size through EDRAM bands.
- **Reason:** Old steps 5.2, 5.4 for the form GLEngine delivers.
- **Prerequisites:** G-01.
- **Files:** new `XenosGLD/src/xenos_raster.[ch]`, `libxenos/xenos_bands.c`, `libxenos/xenos_state.c`.
- **Approach:** One vertex layout in GPU memory; batches by state; power-of-two viewport (the 1/16-pixel rule).
- **Validation:** `gl-check` scenes against the software renderer with a stated tolerance; the catalog groups.
- **Expected results:** The 14 scenes drawn by the GPU.
- **Acceptance criteria:** Each scene within its tolerance over 100 runs.
- **Done when:** common points.

#### G-04 Fragment pipeline as generated shaders

- **Status:** BLOCKED on G-03. **Complexity:** L. **Risk:** medium. **Cost:** R0.
- **Description:** Pixel shaders built from the texture environment (replace, modulate, decal, blend, add, combine), fog, alpha test and colour sum, with a cache.
- **Reason:** Old step 5.1, fragment side only.
- **Prerequisites:** G-03.
- **Files:** `libxenos/xenos_shader.c` (the encoder exists), new `XenosGLD/src/xenos_fragment.[ch]`, `tools/gpu/xenos-shader.py`.
- **Approach:** A key from the state; a generator; the host model runs the shader's arithmetic as it does for the filter shader.
- **Validation:** Model against generated shader on the Xbox for every environment mode and combine source.
- **Expected results:** Multitexturing as applications use it.
- **Acceptance criteria:** Every mode within ±1 of the model over 1,000 seeds.
- **Done when:** common points.

#### G-05 Textures

- **Status:** BLOCKED on G-03. **Complexity:** L. **Risk:** medium. **Cost:** R0.
- **Description:** Formats, tiling, mip levels, cube maps, compressed textures, rectangle textures, partial updates, wrap and filter modes; eviction in the kernel heap or in the GLD.
- **Reason:** Old step 5.3.
- **Prerequisites:** G-03; B-06's cache.
- **Files:** `libxenos/xenos_formats.c`, `XenosGLD/src/xenos_texture_cache.c`, `XenosGPU/src/XenosGPU_Memory.cpp`.
- **Approach:** One format at a time, each with a catalog test.
- **Validation:** Format tests; a program that binds more texture memory than the heap holds.
- **Expected results:** Applications' textures appear correctly.
- **Acceptance criteria:** Each format exact against its model; the over-commit program runs without failure.
- **Done when:** common points.

#### G-06 Pixel paths

- **Status:** IN PROGRESS (work-ahead, 2026-12-12): correct already through G-07's move (a pixel slot in a GPU frame moves it first); what is left is speed, not G-02. **Complexity:** M. **Risk:** medium. **Cost:** R0.
- **Description:** Reading pixels, copying into textures, drawing pixels and bitmaps.
- **Reason:** Old step 5.4.
- **Prerequisites:** G-02.
- **Files:** `XenosGLD/src/`, `xenos_tile_read.c`.
- **Approach:** Cached readback for reads; uploads as layers for writes.
- **Validation:** Round-trip tests.
- **Expected results:** Screenshots and text drawing of applications work.
- **Acceptance criteria:** Exact round trips for unscaled 32-bit data.
- **Done when:** common points.

#### G-07 Fallback policy

- **Status:** IN PROGRESS (work-ahead, 2026-12-12): the first form of the policy is built and host-tested (`xenos_app_policy.[ch]`, `docs/gpu-app-frames.md`). The approach below is replaced: a refused GPU frame is moved once (colour, and depth if used) and the context backs off; there is no move back, since the next GPU frame begins with a clear. Open: U2, Apple's depth buffer form. **Complexity:** M. **Risk:** medium. **Cost:** R0.
- **Description:** Decide and build what happens when a context asks for something the GPU path lacks.
- **Reason:** Old step 5.6 is wrong as stated (audit 5).
- **Prerequisites:** G-04.
- **Files:** `XenosGLD/src/xenos_gld_hybrid.c`.
- **Approach:** At context creation and at each state change that leaves the supported set: move the whole render target to the software renderer (one readback), and back when the state returns (one upload). Count the moves.
- **Validation:** A test that toggles an unsupported state every frame.
- **Expected results:** Correct pictures always; slow only while unsupported state is on.
- **Acceptance criteria:** No wrong frame in 10,000 toggles.
- **Done when:** common points.

#### G-08 Framebuffer objects and off-screen buffers

- **Status:** BLOCKED on G-05. **Complexity:** L. **Risk:** medium. **Cost:** R0.
- **Description:** Rendering into textures and off-screen buffers as applications request them.
- **Reason:** Old step 5.3.
- **Prerequisites:** G-05.
- **Files:** `XenosGLD/src/`.
- **Approach:** A render target is a tiled texture; the resolve writes it directly.
- **Validation:** The catalog's render-to-texture tests at application level.
- **Expected results:** Effects that render to texture work.
- **Acceptance criteria:** Tests over 1,000 seeds.
- **Done when:** common points.

#### G-09 Fragment programs

- **Status:** BLOCKED on G-04. **Complexity:** XL. **Risk:** high. **Cost:** R0.
- **Description:** ARB fragment programs compiled to Xenos pixel shaders; then Core Image on the GPU.
- **Reason:** Old step 5.5.
- **Prerequisites:** G-04; G-01's finding on what GLEngine hands over.
- **Files:** new compiler directory under `libxenos/`.
- **Approach:** First establish whether Mesa's a2xx compiler is usable (its source was unreachable during the audit; its licence must be read first). Otherwise a small own compiler for the ARB instruction set. Vertex programs stay on the CPU.
- **Validation:** Each ARB instruction against a model; Core Image's filters against software Core Image.
- **Expected results:** Core Image effects on the GPU.
- **Acceptance criteria:** Every ARB instruction passes; ten Core Image filters within a stated tolerance.
- **Done when:** common points.

#### G-10 Vertex processing on the GPU (optional)

- **Status:** OPTIONAL. **Complexity:** XL. **Risk:** high.
- **Description:** Transform and lighting as vertex shaders.
- **Reason:** Only if profiling after G-11 shows GLEngine's CPU transform as the limit.
- **Prerequisites:** G-11.
- **Files:** to be named then.
- **Approach:** To be planned then.
- **Validation, expected results, acceptance:** to be written then.
- **Done when:** not before a profile asks for it.

#### G-11 Milestone 9: level 3 acceptance

- **Status:** BLOCKED on G-07, G-08, G-09. **Complexity:** L. **Risk:** medium.
- **Description:** Conformance subset, application list, several contexts, six threads.
- **Reason:** Old step 5.7.
- **Prerequisites:** G-07, G-08, G-09.
- **Files:** test strategy section 8.
- **Approach:** As the test strategy.
- **Validation:** As the test strategy.
- **Expected results:** Applications of the time run accelerated.
- **Acceptance criteria:** Level 3 definition met.
- **Done when:** the owner signs the log entry; tag `gpu-gl-1`.

### Phase P: production quality

#### P-01 Endurance qualification

- **Status:** BLOCKED on C-08. **Complexity:** M. **Risk:** medium.
- **Description:** 72 hours of the scene loop; a count of every watchdog event, refusal and fallback.
- **Reason:** A driver that cannot recover from a hang must show that hangs do not happen.
- **Prerequisites:** C-08; E-05's result.
- **Files:** test strategy section 7.
- **Approach:** Three runs of 24 h.
- **Validation:** Counters and logs.
- **Expected results:** Zero hangs.
- **Acceptance criteria:** Zero watchdog events, zero leaks, in 72 h.
- **Done when:** common points.

#### P-02 Performance tuning

- **Status:** BLOCKED on G-11. **Complexity:** L. **Risk:** low.
- **Description:** Profile-driven work on the benchmarks.
- **Reason:** Level 4.
- **Prerequisites:** G-11.
- **Files:** as the profile says.
- **Approach:** One hot spot at a time, each with a before and after figure.
- **Validation:** The speed group of the test bench.
- **Expected results:** Targets of level 4 met.
- **Acceptance criteria:** Each target, or a written reason why the hardware cannot.
- **Done when:** common points.

#### P-03 Milestone 10: release

- **Status:** BLOCKED on P-01, P-02. **Complexity:** M. **Risk:** low.
- **Description:** Reproducible build, installer steps, user notes, known limits, the final state of all documents.
- **Reason:** Level 4.
- **Prerequisites:** P-01, P-02.
- **Files:** `docs/`, build scripts.
- **Approach:** A clean build on the G5 from a fresh checkout by the written steps alone.
- **Validation:** A second person or agent follows the steps.
- **Expected results:** A release.
- **Acceptance criteria:** Level 4 definition met.
- **Done when:** tagged and merged with the owner's OK.

## 5. Quick wins

| Win | Task | Cost |
| --- | --- | --- |
| Know the cursor answer | E-01 (a) and (b) | An hour, R0 |
| Know the real gain of direct composition | E-03 | A session, existing test keys |
| Know the upload speed | E-02 | An hour, R0 |
| A baseline for every later claim of "faster" | A-02 | Host work and one session |
| Correct the wrong comment about XeLL before it misleads again | E-05 | Minutes, with the next kernel build |
