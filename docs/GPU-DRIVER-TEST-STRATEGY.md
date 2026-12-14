# Xenos GPU driver: test strategy

How every milestone of `GPU-DRIVER-ROADMAP.md` is proven. Written 2026-12-04. Evidence marks as in the audit, section 1.

## 1. Principles

1. **Hardware decides.** A result from the host, from the software GPU model or from an emulator is a reason to try something on the Xbox, never a reason to call it working. Roadmap tasks become VERIFIED only by a hardware run with numbers in the log.
2. **Criteria first.** The pass criteria are in the log before the run starts. A run that passes criteria written afterwards does not count.
3. **A picture, not a return code.** A drawing test passes when its pixels match the reference within the stated tolerance.
4. **Every test must be able to fail.** A new test is accepted when it catches at least three deliberate faults (the project's practice since step 2.1: for example 23 of 23 in the GLD stub tests).
5. **Deterministic inputs.** Every random test takes a seed and logs it. A failure is reported with test, seed, driver version and the first wrong pixel.
6. **Health after every run:** SSH, WindowServer, Finder, Dock, network, audio, heap counters back at their start, no new crash or panic log.
7. **Cheap first.** Host before Xbox; a program over SSH (R0) before a GUI restart (R1) before anything that needs the owner.

## 2. What exists today

| Layer | Where | What it covers | State |
| --- | --- | --- | --- |
| Host unit tests | `tools/gpu/test-*.c`, `XenosGLD/test/`, `XenosAccel` checks, built by the file headers and `XenosGLD/make-gld.sh` | Checker (allow and refuse), `libxenos` (5.6 million checks with sanitizers), bands, 2D operations, compose decision, CPU renderer, tile reader, GLD stubs and variants, surface checks | [H] all passing at `5c7d777` by the log |
| Software GPU model | `tools/gpu/gpu-model.h`, `libxenos/xenos_2d.c` reference functions | Expected pixels for bands, 2D operations, the filter shader | [H]; corrected three times from hardware results |
| Host tools | `pm4-decode.py`, `xenos-shader.py`, `xenos-capture.py`, `xenos-gld-log.py`, `g3-log.py` | Decode, assemble, replay, log checks; each with `--selftest` | [H] |
| Xbox command-line tests | `xenos-test` (`run`, `all`, `stress`, `2d`, `bands`, `formats`, `reject`, `capture`, `replay`, `guard`, `probe2d`), `xenos-gpu` (debug client) | Kernel interface, catalog tests, refusals, replay | [V] |
| Test bench app | `XenosTestBench`, 33 catalog entries in 8 groups, 31 runnable | The catalog with pictures, explanations and history | [V], confirmed by the owner |
| GL and WindowServer probes | `gl-check` (14 scenes), `accel-probe`, `qe-probe`, `ws-transition`, `blit-probe`, `surface-probe`, `window-check`, `gl-offscreen`, `gld-format-check` | Tiger's GL stack and the Quartz Extreme gates | [V] |
| Speed | `window-bench`, `cpu-probe`, timers in `xenos_gpu_exec.c` | Window moves, memory copies, parts of a GPU update | [V], single measurements |
| Fault injection | Hang injection of step 1.5, `XENOS_FAULT` in the GLD, guard words | Watchdog, late and refused GPU answers | [V] |

**Gaps:** no scripted desktop scenes with pass rules; no speed baseline kept over time; no endurance run longer than about 10 minutes; no memory-pressure test; no test of mode handover, cursor or frame pacing; no OpenGL application tests on the GPU; the test bench has no group beyond the ported drawing tests.

## 3. Test levels

| Level | Name | Runs on | Cost | Proves |
| --- | --- | --- | --- | --- |
| T0 | Host unit tests | PC or G5 | none | Logic, layouts, the checker's rules |
| T1 | Model tests | PC or G5 | none | Expected pixels; that a test can fail |
| T2 | Kernel interface tests | Xbox | R0 | Memory, submission, fences, refusals, several clients |
| T3 | Catalog tests | Xbox, command line and test bench | R0 | Each GPU feature, over seeds |
| T4 | GL tests in a test process | Xbox | R0 | The GLD under a program we control |
| T5 | Desktop scenes | Xbox, WindowServer | R1 | Composition in the real compositor |
| T6 | Speed | Xbox | R0, R1 | Frame times, upload speed |
| T7 | Endurance and stress | Xbox | long | Leaks, stalls, memory pressure, six threads |
| T8 | Fault tests | Xbox | up to R5 | Refusals, watchdog, loss handling |

Order within a task: T0 and T1 on the host, then the lowest Xbox level that can fail for the change, then upwards. A kernel change always reruns T2 and `xenos-test all`.

## 4. Expected results and tolerances

The reference for a pixel is, in this order: (1) the model of the hardware's rule, where the rule has been measured; (2) the plain arithmetic of the operation.

| Class of operation | Reference | Tolerance per channel | Source of the rule |
| --- | --- | --- | --- |
| Fill, unscaled opaque copy, format conversion | Arithmetic | 0 | [V] step 2.5 |
| Unscaled blended copy (straight, premultiplied) | Arithmetic in doubles, one rounding | ±1 | [V] step 2.5 |
| Faded premultiplied copy | Arithmetic | ±2 | [V] 2026-12-01 |
| Stretched nearest copy, not shrinking | Model of the sample position | 0 | [V] C2 |
| Stretched linear copy, texture unit's filter | **Hardware model: 6-bit weights** | 0 against the model; and ±8 against GL's bilinear rule on synthetic scenes | Model [V] c2b; tolerance **decided by the owner (D-01, 2026-12-04)** |
| Shrinking copy | Hardware model, to be extended by measurement | 0 against the extended model | [V] that today's model is off by up to 0.11 texel |
| Shader filter (off; C3 stopped by the owner, D-03) | The shader's float arithmetic | ±1 | [V] c3b, c3c; no more runs |
| Depth, stencil, scissor | Arithmetic | 0 | [V] step 2.2 |
| Mip levels, trilinear, anisotropic | As the catalog tests state (±3 for bilinear magnification) | as stated | [V] step 2.2 |
| Application OpenGL scenes | Apple's software renderer | Stated for each scene before its first run | G-03 |

Sum over layers: tolerances add over blended layers at one pixel, as the owner's limits already say.

Rules that are **not** tolerances and must hold exactly: nothing is written outside the caller's allocations; nothing outside the scissor; a refused batch changes nothing; the picture outside an update's area is unchanged.

## 5. Tests for each milestone

### Experiments (phase E)

| Task | Test | Expected output |
| --- | --- | --- |
| E-01 | Six register reads, twice each; `RBBM_INT_STATUS` and frame counter after each | Six pairs of equal values; no read error bit; counter advancing |
| E-01 (c) | Cursor test picture | Seen moving by the owner; all six registers back at the values first read |
| E-02 | 100 uploads at each of 8 sizes | MB/s with spread under 10 % across two boots |
| E-03 | 3 recorded updates × 100 × 2 paths | Median and 95th percentile for upload, GPU, show; pictures equal within section 4 |
| E-04 | Interrupt counters for each thread | A table: thread, count, source bits; fences 100 of 100 by polling throughout |
| E-05 | Register dumps at four moments | A diff list; the stall count of the second start |

### Milestone 7 (level 1)

| Task | T0, T1 | Xbox |
| --- | --- | --- |
| B-01 | Checker: screen surface accepted for the attached client only; rectangles outside refused; 10 deliberate faults | T2: moving pattern, 36,000 presents; kill the client 10 times |
| B-02 | Model of the cursor rectangle logic (old and new place, clipping at edges) | T5: 1,000 scripted moves, readback around the cursor; four cursor shapes by eye |
| B-03 | Same layers through `check` and `direct` in the model | T5: ten scenes, readback after the run compared with check mode |
| B-04 | Model and compose tests for each newly allowed class, 1,000 seeds | T3: `xenos-test 2d` for each class; T5: refusal table |
| B-05 | 1,000 random updates with one unknown drawing | T5: scenes |
| B-06 | Cache model: random binds, changes, evictions; stale-copy detector | T5: scenes; 60-window stress |
| B-07 | State machine test with every transition | T5: 20 GUI cycles, 10 kills |
| B-08 | Key hash before and after | T5: 10 on/off cycles; profiler line |
| B-09 | Queue model (union of damage, one present per frame) | T6: 3,600 alternating frames, scanline at each present |
| B-10 | | Section 6, three times; two hours of use |

### Milestone 8 (level 2)

| Task | Test | Expected output |
| --- | --- | --- |
| C-01 | 3 injected hangs in composite mode | Software desktop back within 20 s each; SSH alive |
| C-02 | 20 mode switches | 20 correct desktops |
| C-03 | `xenos-test stress`, 100,000 submissions | Submit share halved; 0 refusals, 0 hangs |
| C-05 | 5 cold boots; the off switch | 5 accelerated logins; off works over SSH |
| C-06 | Section 7 | 8 h clean |
| C-08 | Sections 6 and 7 | Level 2 definition |

### Milestone 9 (level 3)

Section 8.

### Milestone 10 (level 4)

72 hours of section 7's loop in three runs; the speed group against level 4's targets; a clean build by the written steps.

## 6. Desktop scenes

Each scene is started over SSH where possible, at 1920 by 1080 and at 1280 by 720, recorded by the GLD's log (updates, layers, refusals, times), and judged by a rule.

| # | Scene | How started | Recorded | Pass rule |
| --- | --- | --- | --- | --- |
| 1 | Idle desktop, 60 s | nothing | Presents, GPU share | No present without damage in composite mode |
| 2 | Open and close a menu | AppleScript | Update times | Correct picture; under 33 ms per update |
| 3 | Move a window 400 pixels in 2 s | AppleScript, as `window-bench` | Frame times | Median under 33 ms (level 1), 17 ms (level 2) |
| 4 | Resize a window | AppleScript | Frame times, uploads | Correct; uploads only for changed rows |
| 5 | Three overlapping windows, bring each to front | AppleScript | Refusals | No refusal |
| 6 | Dock magnification sweep | Scripted mouse | Refusals, frame times | Correct by section 4; under 33 ms |
| 7 | Minimise and restore (genie) | AppleScript | Refusals | Completes; no stale picture |
| 8 | Exposé, all windows | Key event | Refusals, frame times | Completes; correct end picture |
| 9 | Dashboard in and out | Key event | Refusals | Completes; correct end picture |
| 10 | Part-window update (the c3d case; recording `gpu-work/c3d`, update 71: the window moved 8 px, only its inside drawn) | `window-check`, `ws-scene` | The update's area | Only that area changes; the frame stays |
| 11 | Cursor sweep | Scripted mouse | Readback around cursor | No trail in 1,000 moves |

"Correct" means: the end picture, read back from the screen surface, matches check mode's picture of the same scene within section 4. Scenes with animation are judged on their end picture and on completing; their middle frames are judged by eye by the owner at milestone runs.

The baseline of each scene on the software desktop is recorded once (A-02) and kept in the log, so "faster" always has a number to compare with.

## 7. Endurance and stress

| Test | Length | Watches | Pass |
| --- | --- | --- | --- |
| Scene loop (section 6 in a cycle) | 2 h (level 1), 8 h (level 2), 72 h in three runs (level 4) | Fence counter, heap free bytes, watchdog, WindowServer's memory, logs | No stall, no watchdog event, heap free bytes within 1 MiB of start after all windows close |
| Window storm | Open and close 60 windows, 100 times | Cache evictions, stale-copy detector | No stale copy, no exhausted heap |
| Memory pressure | A program takes RAM until the pager works, while the scene loop runs for 30 min | `vm_stat`, frame times | No hang; frame times may rise |
| Six threads | Scene loop while six CPU-bound processes run | Submission order, fences | Fences in order; no lost wake-up |
| Client death | Kill a GPU client in every state, 100 times | Allocations, zombies | Counters back at start |

## 8. OpenGL for applications

| Area | Tests |
| --- | --- |
| Rasterization | `gl-check`'s 14 scenes on the GPU against Apple's software renderer, with a tolerance stated for each scene; catalog groups rerun through OpenGL calls |
| Fragment pipeline | One generated test for each texture-environment mode and combine source, 1,000 seeds, against the model |
| Textures | One test for each format, size class, wrap and filter mode; an over-commit test |
| State | A random state walker: random legal state changes and draws, GPU against software renderer, seeded |
| Fallback | Toggle an unsupported state every frame, 10,000 frames |
| Programs | Each ARB instruction alone; then programs from Core Image |
| Applications | A fixed list chosen with the owner (for example: screen savers, a Quartz Composer piece, an OpenGL game of the time, iTunes' visualizer, Keynote transitions). For each: starts, draws correctly by eye, runs 10 minutes |
| Contexts | Two and four contexts at once; shared textures; threads |

A public conformance suite that builds on Tiger has not been chosen. Choosing one is part of G-11.

## 9. Emulation and the host: what they are good for

| Tool | Use | Limit |
| --- | --- | --- |
| The project's GPU model (`gpu-model.h`) | Expected pixels; fault tests; fast iteration | It knows only rules that were measured. It was wrong three times before hardware corrected it (8 by 8 resolve blocks, sample position, filter weights). **A model pass is never a hardware pass** |
| The G5 (10.5.8) | Building; host tests; GLD tests with stand-ins | Its GL stack is Leopard's, not Tiger's. Nothing about Tiger's GLD interface can be concluded from it |
| Xenia | Reading how an emulator understands packets, registers and shaders | It emulates the Xbox 360 system interface, not the bare machine; it cannot boot Tiger. Its GPU is a model written from games' behaviour. Every statement taken from it is marked [S, emulator] and needs a hardware test |
| QEMU and other system emulators | None found with a Xenos model | Not usable for this driver |
| libxenon, Free60 Linux | Reading register sequences that run on real consoles | Their paths differ from ours (single user, no restart, no protection). A sequence that works there is a lead, not a guarantee |

## 10. Rules for experiments on unknown hardware

1. One unknown at a time. Read before write. Log every value before changing it, and restore it after.
2. A register never read before is read alone, followed by `RBBM_INT_STATUS`, `RBBM_STATUS` and the frame counter.
3. Writes only to registers whose bits are named in a source, only through the kernel (never from a client's command stream), and only with the owner present.
4. State the abort rule before the run: which observation ends the experiment.
5. A fixed budget of reboots for each research task (E-04: 2, E-05: 3). When it is used up, write down what is known and stop.
6. A negative result is written up with the same care as a positive one.

## 11. Reporting

Each run's log entry holds: date, who, task, commit, kext and GLD versions, the criteria (copied from before the run), the numbers, the verdict, and what the owner saw. Pictures of failures go to `osx360/gpu-work` (never committed). The test bench keeps its own history with pictures.
