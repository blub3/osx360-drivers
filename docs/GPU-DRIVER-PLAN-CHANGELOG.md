# Xenos GPU driver: plan changelog

What the audit of 2026-12-04 changed in the plan, and why. The plan before the audit is kept unchanged at `history/gpu-driver-plan-2026-12-04.md` and in version control at `5c7d777`. Nothing was removed from the log or the status table of `gpu-driver-plan.md`.

## 1. In one paragraph

The old plan was right about the foundations and they are done. It went wrong in phase 4 at one point: the compositor's GPU result was routed back into Tiger's linear framebuffer, which made acceleration impossible to feel, and the plan kept improving that path instead of leaving it. The revised plan makes the GPU surface the thing that is shown, keeps the old path as a referee for correctness, adds the pieces the old plan never listed (cursor, mode handover, texture cache, frame pacing, acceptance scenes), drops what measurement has made pointless, and cuts the first version of application OpenGL down to what Tiger's own GL engine leaves for a driver to do.

## 2. Structure

| Before | After |
| --- | --- |
| One file: status table, log, design, phases, test catalog, risks | `gpu-driver-plan.md` keeps status, log, handover rules and the test catalog. Design moved to `GPU-DRIVER-ARCHITECTURE.md`, tasks to `GPU-DRIVER-ROADMAP.md`, tests to `GPU-DRIVER-TEST-STRATEGY.md`, risks to `GPU-DRIVER-RISK-REGISTER.md` |
| Steps numbered by phase (0.1 to 6.3), described in a few lines | Tasks with an ID, status, reason, prerequisites, files, approach, validation, acceptance criteria and a definition of done |
| "Done" defined run by run in the log | A common definition of done, plus four maturity levels |
| No dependency picture | A dependency graph and a named critical path |
| Hypotheses and facts mixed in the text | Five evidence marks on every technical statement |

## 3. Changes to the strategy

| # | Change | Reason | Evidence |
| --- | --- | --- | --- |
| 1 | **The compositor's target is a GPU surface shown without readback.** The readback path becomes check mode | The round trip cancels the GPU's work | Audit 7.1; G4c to G4g show the direct path works |
| 2 | **Measure before building it** (E-03), with a stop rule | The old plan built first and measured later more than once (phase 3 was the good exception) | Roadmap E-03 |
| 3 | **Exactness is judged against a model of the hardware,** with a separate visual tolerance for filtered operations; owner decides | The ±1 rule against Apple's software renderer made a hardware property a blocker | Audit 7.2; C2 and C3 in the log |
| 4 | **The shader filter (C3) stays in the tree, off.** No more runs for it | With change 3 it is not needed on the live path | D-03 |
| 5 | **No more "whole update or nothing".** Unknown drawings become uploaded layers | One unknown drawing cost a full-screen CPU render | Audit 7.3 |
| 6 | **Phase 3 (2D plug-in speed-up) is removed.** The null plug-in stays | Measured: no gain | Log 2026-11-30 |
| 7 | **"Hang recovery" is renamed hang containment,** and containment in composite mode becomes a task | Recovery never existed; the old fallback shows a stale picture once the compositor draws elsewhere | Audit 5 (1.5); roadmap C-01 |
| 8 | **Once per boot is accepted as a property of the product,** and its investigation is a time-boxed side task | A shipped driver starts once; the search has no end in sight | Audit 6.1; E-05 |
| 9 | **The interrupt work gets two concrete leads and a budget of two reboots** | The old step had no lead | Audit 6.2; E-04 |
| 10 | **Application OpenGL starts as rasterization only** on Apple's `GLDriver`; vertex shaders become optional | GLEngine delivers transformed vertices | Audit 7.7; G-03, G-10 |
| 11 | **Software fallback is decided per context or render target,** not per draw | A per-draw fallback needs a readback and an upload each time | Audit 5 (5.6); G-07 |
| 12 | **Application OpenGL begins with a measuring task** | The application side of Tiger's GLD interface is unknown; phase 4 succeeded by measuring first | G-01 |
| 13 | **Integration is no longer one phase at the end.** Level 1 is a hand-loaded preview; level 2 is the boot-integrated, merged driver, before application OpenGL | `main` should get a tested accelerated desktop without waiting for the largest and least certain phase | Roadmap section 2 |

## 4. Old steps and where they went

| Old step | New home | Note |
| --- | --- | --- |
| 0.1 to 0.6 | Done | Unchanged |
| 1.1, 1.2a, 1.3, 1.4, 1.4b | Done | Unchanged |
| 1.2b GPU interrupt routing | E-04, then C-04 | Deferred → bounded experiment |
| 1.5 Hang recovery | Done as containment; C-01 for composite mode | Renamed |
| 1.6 Display | Done for the software desktop; B-01, B-09, C-02 for composite mode | The load goal is dropped |
| 2.1 to 2.5 | Done | Unchanged |
| 3.1, 3.2 | Removed | Obsolete |
| 4.1 | Done | Unchanged |
| 4.2 Hybrid GLD | Closed. Its gates: B-08 | The hybrid idea itself is a dead end |
| 4.3 Compositor on the GPU | A-01 (freeze as check mode), B-03 to B-06 | Data path replaced |
| 4.4 IOAccelSurface | WindowServer's surface: done, used by B-08. Applications' surfaces: G-02 | Split |
| 4.5 Quartz Extreme pass | A-02 (criteria), B-10 (run) | Criteria added |
| 5.1 Fixed-function shaders | G-04 (fragment side); G-10 optional (vertex side) | Scope cut |
| 5.2 Vertex data | G-03 | Scope cut |
| 5.3 Textures, framebuffer objects | G-05, G-08 | |
| 5.4 Raster state, queries, readback | G-03, G-06 | |
| 5.5 ARB programs, GLSL | G-09. GLSL: not planned until G-01 shows what GLEngine hands over | |
| 5.6 Software fallback per draw | G-07 | Restated |
| 5.7 Conformance | G-11 | |
| 6.1 In the mkext | C-05 | Moved before application OpenGL |
| 6.2 Desktop smoke test | C-06, C-08 | |
| 6.3 Merge | C-08 | |

## 5. New work that the old plan did not have

| Task | What |
| --- | --- |
| D-01 to D-03 | Three decisions for the owner |
| E-01, B-02 | Cursor |
| E-02 | Upload speed |
| E-03 | The frame cost that justifies the new path |
| E-06 | Memory export (optional) |
| A-02 | Acceptance scenes and baselines |
| B-01 | A product interface for the screen surface |
| B-05 | Unknown drawings as layers |
| B-06 | Texture cache with eviction |
| B-07 | Mode handover |
| B-09 | Frame pacing |
| C-01 | GPU loss in composite mode |
| C-03 | Submission cost |
| C-07 | New test bench groups |
| G-01 | Measuring the application side |
| P-01 to P-03 | Production phase |

## 6. Corrections of fact

| Where | Was | Is |
| --- | --- | --- |
| `XenosGPU_Ring.cpp`, comment above `libxenonCPRegisters`; plan log of 2026-11-25 | "XeLL runs [libxenon's init] at every boot, so a first session starts with XeLL's values" | XeLL's `main.c` calls only `xenos_init` and `console_init`. The first session starts from what the Xbox 360 system software left. To be corrected in the source with the next kernel build (E-05); this audit changed no source |
| Plan, "Target design" | "Mapped cacheable into the client's task with explicit cache flushes" | Built as uncached mappings; cached only for the read-only readback target |
| Plan, "Target design" | "The kernel ring holds only `CP_INDIRECT_BUFFER` packets and fence writes" | Built as checked words copied into the ring; indirect buffers are refused |
| Plan, "Target design" | "A wait call that uses the GPU interrupt" | Fences are polled |
| Plan, "Target design" | "The driver recovers GPU hangs itself" | It detects and contains them |
| Plan, risks | "The 2D plug-in from phase 3 gives a faster desktop either way" | Measured: it does not |
| Plan, step 1.5 title | "Hang recovery" | Hang detection and containment |
| Plan, step 4.2 | A hybrid on Apple's software renderer can give Quartz Extreme | Neither of Apple's two software renderers can serve the compositor |

## 7. What did not change

- Every hardware safety rule and the handover procedure.
- The shape of the kernel driver, the checker, `libxenos`, the host model and the test bench.
- The rule that criteria are written before a run.
- The test catalog.
- The log: all 249 entries stay as written.
