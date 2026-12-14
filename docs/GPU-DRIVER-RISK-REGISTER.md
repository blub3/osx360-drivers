# Xenos GPU driver: risk register

Risks to finishing the driver, as of 2026-12-04 (`gpu/xenos-driver` at `5c7d777`). Likelihood and impact: low, medium, high. Evidence marks as in the audit, section 1. Update an entry when a roadmap task changes what is known; never delete one, mark it closed with the result.

## 1. Summary

| ID | Risk | Likelihood | Impact | Trend | Handled by |
| --- | --- | --- | --- | --- | --- |
| R-01 | A GPU hang is final until reboot | certain when a hang happens | high | unchanged | Checker, C-01, P-01 |
| R-02 | The second-start stall is never understood | high | medium | new lead | E-05 |
| R-03 | No cursor solution in composite mode | medium | high | new | E-01, B-02 |
| R-04 | Uploads are too slow for a smooth desktop | high | high | measured (E-02): 1080p window 66 ms | E-02, B-06 |
| R-05 | Direct composition is not much faster in practice | low without uploads, high with them | high | measured (E-03) | E-03, B-06 |
| R-06 | The compositor uses operations the GPU path cannot do | medium | medium | partly known | B-04, B-05 |
| R-07 | WindowServer draws outside GL while composited | low | high | unknown | B-07 |
| R-08 | The GPU heap fills | medium | medium | no eviction today | B-06, G-05 |
| R-09 | Tiger's 272 MiB under Quartz Extreme | medium | medium | untested | C-06 |
| R-10 | The owner as the only way to reboot | certain | medium | unchanged | Process |
| R-11 | Undocumented GLD interface for applications | high | high (level 3) | unchanged | G-01 |
| R-12 | No shader compiler for fragment programs | medium | medium (level 3) | source unreachable | G-09 |
| R-13 | An interrupt experiment freezes the console | medium | low | bounded | E-04 rules |
| R-14 | An unknown register access hangs or corrupts | medium | medium | known once | Test strategy 10 |
| R-15 | Stale texels or stale cache lines show wrong pixels | medium | medium | known mechanism | B-06 detector |
| R-16 | Boot integration locks the owner out of the desktop | low | high | planned for | C-05 off switch |
| R-17 | Exactness policy keeps blocking operations | medium | medium | owner's call | D-01 |
| R-18 | Two agents diverge or repeat failed work | medium | medium | process | Plan rules, this audit |
| R-19 | Licence of a source read for layout | low | medium | partly open | Audit 6.8 |
| R-20 | Firmware change moves the heap or scanout | low | high | undeclared dependency | C-05 |
| R-21 | Submission overhead caps application OpenGL | medium | medium (level 3) | by design | C-03 |
| R-22 | Frame pacing by polling tears or stutters | medium | low | untested | B-09, C-04 |
| R-23 | Unexplained one-off failures hide a real defect | low | medium | open | Recorded; watch |
| R-24 | Applications' OpenGL windows stay empty once the accelerator is published | medium | high (level 1) | untested | B-08, G-02 |

## 2. Entries

### R-01 A GPU hang is final until reboot

- **Evidence:** [V] every tried reset fails to recover the 3D pipeline; all ones in `RBBM_SOFT_RESET` hangs the console. Three hangs are on record: a resolve not in 8 by 8 blocks, a `SET_CONSTANT` write of one shader constant, and the injected one.
- **Effect:** After a hang the GPU is lost for the boot. In composite mode the desktop on screen is then stale.
- **Mitigation:** Keep hangs from happening: the checker refuses everything not on its list, and every new packet kind gets a host test that tries to break it. Contain: watchdog, CPU refresh, and in composite mode a GUI restart into the software desktop (C-01). Prove rarity: 72 h without a watchdog event (P-01).
- **Residual:** A hang from a state the checker allows cannot be excluded. The two unplanned hangs both came from allowed packets with unlucky values.
- **Trigger to revisit:** any watchdog event outside an injection test.

### R-02 The second-start stall is never understood

- **Evidence:** [V] stalls after 71 to 73 resolves; libxenon's register writes do not help. [S] XeLL does not run libxenon's 3D init; libxenon never calls its own 3D reset; `edram_init` is untested here.
- **Effect:** Every kernel change costs a reboot with the owner. No recovery path for R-01.
- **Mitigation:** Not on the critical path: a shipped driver starts once. E-05 gathers evidence within 3 reboots and stops. Keep kernel changes rare and batched.
- **Residual:** Development speed of kernel work stays tied to the owner's time.

### R-03 No cursor solution in composite mode

- **Evidence:** [S] the display controller family has a cursor block at `0x6400`; no Xenos source uses it. [P] the cursor today is the kernel's software cursor in the linear framebuffer.
- **Effect:** Without a cursor, direct composition is unusable.
- **Mitigation:** Two independent ways: hardware block (E-01) or the cursor drawn in the kernel's present pass. The second needs only verified GPU operations, so the risk is effort, not feasibility.
- **2026-12-04:** E-01 (b): the six registers are decoded and zero. B-01 is built in the form that shows the screen surface directly, so the software cursor is not visible while it is shown: until E-01 (c) or B-02 succeeds, composite mode has no cursor. The guarded write test is in the b01 build.
- **2026-12-04 (b02 boot):** E-01 (c): the block's six registers read 0 right after being written and while enabled, without a read error; nothing appeared on screen in four watched runs. The hardware way is closed as far as named sources go; the drawn pointer is the way (B-02).
- **Residual:** Cursor latency of one frame in the emulated form.

### R-04 Uploads are too slow

- **Evidence:** [V] uncached reads 38.7 MB/s (framebuffer). [V] E-02 (2026-12-04): uncached writes 118 MB/s with 32-bit stores, 237 MB/s with 64-bit stores (store-bound, about 34 ns per store); a full 1080p window 66 ms at the median with 64-bit stores, 132 ms with the GLD's word loop; a 256 x 256 change 2.1 ms. A full-screen window is 8.3 MiB.
- **Effect:** Resizing and scrolling large windows would stutter even with a fast compositor.
- **Mitigation:** E-02 measures. B-06 uploads changed rows only. If needed, cached upload mappings with explicit flushes (the plan's original design).
- **Residual:** Applications that repaint whole large windows every frame are bounded by the upload speed.

### R-05 Direct composition is not much faster in practice

- **Evidence:** [V] GPU composition takes milliseconds; the readback path's 95th percentile is about 43 ms. [P] the remainder after removing readback is uploads and submissions.
- **Measured (E-03, 2026-12-04) [V]:** without uploads the direct path takes 5.3 ms for a window move and 9.0 ms for a full screen (median), 22 and 51 times faster than check mode; with today's per-update uploads only 1.4 to 1.8 times. The gain depends on B-06 (keep texture copies, upload changed rows only).
- **Mitigation:** B-06 is needed for function. The owner cancelled the stop rule (measure, record, continue).

### R-06 The compositor uses operations the GPU path cannot do

- **Evidence:** [V] today's refusals: linear and shrinking stretches, second texture unit, areas over the owner's limits. [V] the compositor's set is small.
- **Mitigation:** B-04 by measured frequency; B-05 for the remainder.
- **Residual:** Rare effects may stay on the CPU path and be slow.

### R-07 WindowServer draws outside GL while composited

- **Evidence:** [U]. Not seen in the logs, never tested for.
- **Effect:** Such drawing would land in the linear framebuffer and not be shown.
- **Mitigation:** B-07 checks with the surface shape over all scenes. If it happens: treat the affected rectangle as a software layer and upload it.

### R-08 The GPU heap fills

- **Evidence:** [V] 126 MiB, first fit, no eviction, at most 1,024 allocations.
- **Mitigation:** Cache budget and eviction (B-06); for applications, eviction with re-upload from client memory (G-05).
- **Residual:** Fragmentation of a first-fit heap over days. Watch the largest free block in P-01.

### R-09 Tiger's 272 MiB under Quartz Extreme

- **Evidence:** [V] the RAM figure. [U] WindowServer's memory use with client-storage textures on this machine.
- **Mitigation:** C-06's pressure test. GPU copies live outside Tiger's RAM, which helps.

### R-10 The owner as the only way to reboot

- **Evidence:** [V] every restart lands in the dashboard.
- **Effect:** Hardware time is the scarce resource; a crash at night ends the session.
- **Mitigation:** Work at R0 and R1; batch kernel changes; host tests first; no unattended runs that can hang.

### R-11 Undocumented GLD interface for applications

- **Evidence:** [V] the compositor's use is measured; an application's use (textures, drawables, programs) is not. VMsvga2 documents Leopard's 92 entry points, not Tiger's 63.
- **Mitigation:** G-01 logs real programs before any design. The interception approach reuses `GLDriver` for everything not taken over.
- **Residual:** High. This is the largest unknown of level 3.

### R-12 No shader compiler for fragment programs

- **Evidence:** [U] Mesa's a2xx compiler could not be read during the audit. The project has an encoder for a few instruction forms and a tested assembler.
- **Mitigation:** G-09 starts with a licence and source check; fallback is an own compiler for the small ARB instruction set. Not needed before level 3.

### R-13 An interrupt experiment freezes the console

- **Evidence:** [V] `0x58` panics on thread 0 if unhandled.
- **Mitigation:** Handler on every thread before any enable; at most two reboots; kernel-only emission.

### R-14 An unknown register access hangs or corrupts

- **Evidence:** [V] reading `0x87E4` set a read error.
- **Mitigation:** Test strategy section 10.

### R-15 Stale texels or stale cache lines

- **Evidence:** [V] the texture cache needed an invalidate (step 1.4); cached readback needs a flush before each read.
- **Mitigation:** Invalidate in every batch that samples changed memory; hash check in check builds (B-06); the cached mapping stays read-only for clients.

### R-16 Boot integration locks the owner out

- **Evidence:** [V] earlier boots failed from an empty plug-in slot and an unresolved import.
- **Mitigation:** New boot entry beside the old; import check; Quartz Extreme switchable off by a file read at GUI start; SSH independent of the GUI.

### R-17 Exactness policy keeps blocking operations

- **Evidence:** Audit 7.2.
- **Mitigation:** D-01.

### R-18 Two agents diverge or repeat failed work

- **Evidence:** The plan is shared between Claude and Codex; the log is 249 entries and 700 KiB, too long to read at each handover.
- **Mitigation:** This roadmap and the audit's table of attempts (4.2) are the short form. Handover rule: read the roadmap's task, the audit's section 4.2 and 4.3, and the newest log entry.

### R-19 Licence of a source read for layout

- **Evidence:** Audit 6.8. libxenon's files carry no licence header.
- **Mitigation:** Copy no code from it; write from behaviour and register lists; note every outside source in the log entry that uses it.

### R-20 Firmware change moves the heap or scanout

- **Evidence:** [V] the heap is RAM OpenBIOS does not hand to Tiger; `XenosGPU` requires the scanout at `0x1F800000`.
- **Mitigation:** C-05 puts the reservation into the device tree and makes `XenosGPU` read it.

### R-21 Submission overhead caps application OpenGL

- **Evidence:** [S] 4,096 words, drained ring, full state re-emit for each submission.
- **Mitigation:** C-03, measured.

### R-22 Frame pacing by polling

- **Evidence:** [S] the flip waits with interrupts off; the present timer runs every 15 ms against a 16.7 ms frame.
- **Mitigation:** B-09; C-04 if interrupts become available.

### R-23 Unexplained one-off failures

- **Evidence:** [V] one guard failure at 800 by 600 in G4b, not reproduced.
- **Mitigation:** Guards stay in check builds; P-01 counts every such event.

### R-24 Applications' OpenGL windows stay empty once the accelerator is published

- **Evidence:** [V] our GLD under a test program has drawn off-screen only (`gl-check`, 21 of 21). [U] what Tiger does for a windowed context of an application when the display's renderer claims acceleration: it may expect a surface from the accelerator for that window. `XenosAccel` serves one surface client, WindowServer's.
- **Effect:** With Quartz Extreme on, programs with OpenGL views (screen savers, iTunes' visualizer, some preference panes) could show nothing.
- **Mitigation:** B-08 tests two such windows before level 1 is accepted. If they fail, the smallest part of G-02 (a surface for an application window, filled by the software renderer) moves into phase B.

## 3. Closed or retired risks from the old plan

| Old risk | Outcome |
| --- | --- |
| "The GLD interface is undocumented; 4.1 may take longer" | Closed for the compositor: measured and written down [V]. Open for applications as R-11 |
| "WindowServer may require something Xenos does not offer" | Closed: every gate has passed alone [V] |
| "EDRAM size makes full-screen depth need tiling" | Closed: bands work, about 4 ms for 1080p with depth [V] |
| "The 2D plug-in gives a faster desktop either way" (stated as a mitigation) | **Wrong**: measured, no gain. Removed |
