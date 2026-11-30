# Xenos GPU driver plan

Plan for a complete Xenos graphics driver on Mac OS X 10.4.11 (Xbox 360 Slim), written 2026-11-25 from `main` at `9f0c40b`. Goal: Quartz Extreme, then OpenGL for applications, with as few reboots as possible.

The plan is shared: Claude and ChatGPT/Codex take turns on branch `gpu/xenos-driver`, never at the same time. The owner decides whose turn it is.

## Taking over

1. Fetch `blub3/osx360-drivers`, check out `gpu/xenos-driver`, and merge `main` into it if `main` has moved.
2. Read the status table and the newest log entry below, then `docs/handoff-gpu.md` (rules and boot stick) and `docs/platform-log.md` (platform state).
3. Continue at the first step that is not done. A step marked `in progress` was interrupted: its log entry says what is left.
4. Work on one step at a time. When it is finished or you stop:
   - update its row;
   - add a log entry (newest first) with the hardware result in numbers, or the reason it stopped;
   - commit and push.
5. Rules:
   - Define the pass criteria before a hardware run. Every run also checks SSH, WindowServer/Finder/Dock, Ethernet and audio.
   - Shut the Xbox down over SSH (`sudo shutdown -h now`). Every restart lands in the Aurora dashboard and needs the owner to start XeLL by hand; restart only the GUI (`tools/host/xbox-gui.sh restart`) where possible.
   - Back up `kboot.conf` before changing it and keep it at 64 entries or fewer.
   - Never enable a GPU interrupt source before vector `0x58` is routed (step 0.5): on thread 0 it panics today.
   - Never write all ones to `RBBM_SOFT_RESET` (`0x00F0`): it hangs the whole console without a panic screen. Reset only blocks whose bits are known.
   - Never add a kernel import that no booting kext already has. No 64-bit division in kernel code (the kernel exports no `__udivdi3`; `kextload -n -t` does not catch it).
   - Merge into `main` only after a passing hardware test and the owner's OK, with a merge commit named "Merge the tested …".

## Status

States: `open`, `in progress`, `done`, `failed`, `skipped`. "By" is Claude or ChatGPT. "Commit" is the commit that finished the step; a commit cannot name its own hash, so it writes "this commit" and the next person to edit the table fills in the hash (`git log -- docs/gpu-driver-plan.md`).

| Step | State | By | Commit | Result |
| --- | --- | --- | --- | --- |
| 0.1 Tiger GL stack and Quartz Extreme requirements | done | Claude | `ee56b82` | `docs/gpu-tiger-gl-stack.md`: Quartz Extreme needs ≥ 16 MB in the renderer record's video memory field; Xenos GLDs report 0 |
| 0.2 WindowServer restart over SSH | done | Claude | `443e1f3` | `tools/host/xbox-gui.sh restart`: desktop back in 8.5–9.1 s, 5 of 5; never use `killall loginwindow` |
| 0.3 Runtime kext loading, 64 MiB contiguous memory | done | Claude | `6808916` | Hand loading and unloading work; only 16 MiB contiguous; unused RAM `0x08100000`–`0x0FFFFFFF` (127 MiB) as heap, `docs/gpu-memory-map.md` |
| 0.4 Panic path, panic text, GPU interrupt line | done | Claude | `ec90e3e` | `docs/gpu-panic-and-interrupts.md`: hook `XenonPE::savePanicInfo`; GPU vector `0x58` is unrouted and panics on thread 0 |
| 0.5 Development boot profile `gpudev` (R4) | done | Claude | `542f003`, `06432f1` | Boots as stick default; heap, panic screen (owner read it) and vector `0x58` dispatch active; audio glitchy while the CPU refresh runs (fixed by step 1.1); `docs/gpu-dev-profile.md` |
| 0.6 Development loop script `tools/host/gpu-dev.sh` | done | Claude | `663e46a` | Build, import check, install, load, log, unload in about 13 s; `--key`, `--gui-down`, `--strict` tested |
| 1.1 Load once per boot, present, display handback | done | Claude | `c89ef99` (code), `d5c1614` | 10 min 21 s without a stall (41,452 frames), Ethernet and audio clean while loaded, clean unload, second load declines |
| 1.2 Debug client, fence page, GPU interrupt | done (1.2a) | Claude | `d59841c`, `c92e50c` | Debug client, 105/105 fences by polling, 60 Hz VBlank bit, clean unload |
| 1.2b GPU interrupt routing | deferred | | | Research topic: interrupt target register unknown, experiments can freeze the console; polling fences suffice for now |
| 1.3 GPU memory manager | done | Claude | `964c708` | `mem test` 0 failures, `mem exhaust` PASS, leak freed on exit, counters back at start; presenting, fences, Ethernet and audio clean |
| 1.4 Command submission with address check | done | Claude | `5830d3d`, `05dbd9c`, this commit | Clear, triangle, texture, scissor 40/40 back to back (texture cache invalidate); 17/17 refusals with reasons; 3 processes × 200 all tests in order; 1.3 regressions, Ethernet, presenting clean |
| 1.4b Test window (`XenosTestBench`) | done | Claude | `e0bc1b0`, `ee04709`, `a377864`, `cacb4c0`, this commit | Test library app: every 2D and 3D test with an explanation, run or rerun any of them, history of past runs with their pictures |
| 1.5 Hang recovery | done | Claude | `2b1dcd7`, `1816806`, this commit | Wait-forever batches refused (19/19); no false alarm in 10 min; injected hang detected in about 3 s and contained: CPU refresh (desktop and network keep working, audio choppy), `0xE00002ED` to clients, clean unload |
| 1.6 Display: linear scanout or damage copy, flips, modes | done, load goal not met | Claude | `1cc7e62`, `3c02ee4`, `3a34e46`, this commit | No linear scanout through the known registers (`D1GRPH_CONTROL` bits 20–22 and `0x610C` do not hold); damage copy measured (idle GPU share 7.8%) and deferred by the owner; 720p/1080p switching works unchanged; page flips at 60/s, off by default, audio clean. A lower idle load was not reached |
| 2.1 `libxenos` | done | Claude | this commit | State blocks, EDRAM allocator, shader loader, contexts with fences and deferred frees; host test 5.6 M checks with sanitizers, 7 of 7 breakages caught; 2,400 context runs of known streams on the Xbox, heap clean; state blocks not yet run on hardware (2.2) |
| 2.2 Earlier milestones as user-space tests | in progress: 22 of 22 catalog tests in `run all` and the app, each over 1,000 seeds, all confirmed by the owner in the app; waiting for the owner's word to mark it done | Claude | | References of five agree with ChatGPT's programs for 200 of 200 seeds each; the bilinear reference was corrected from hardware data (two triangles, two sets of weights) |
| 2.3 Host tools: PM4 decoder, shader tools, replay | in progress: PM4 decoder | Claude | | `pm4-decode.py`, selftest PASS; shader tools and replay open |
| 2.4 EDRAM manager, 1080p with depth | open | | | |
| 2.5 2D operations | open | | | |
| 3.1 Copy and fill plug-in on `libxenos` | open | | | |
| 3.2 2D pass: pixel-exact and faster than software | open | | | |
| 4.1 GLD interface (logging GLD) | open | | | |
| 4.2 Hybrid GLD, Quartz Extreme switch | open | | | |
| 4.3 Compositor operations on the GPU | open | | | |
| 4.4 IOAccelSurface for app GL windows | open | | | |
| 4.5 Quartz Extreme pass (milestone 7) | open | | | |
| 5.1 Fixed-function shaders | open | | | |
| 5.2 Vertex data | open | | | |
| 5.3 Textures and framebuffer objects | open | | | |
| 5.4 Raster state, queries, readback | open | | | |
| 5.5 ARB programs, GLSL | open | | | |
| 5.6 Software fallback per draw call | open | | | |
| 5.7 Conformance, multiple contexts, Core Image | open | | | |
| 6.1 `XenosGPU` in the mkext, plists in the repository | open | | | |
| 6.2 Desktop smoke test (milestone 8) | open | | | |
| 6.3 Merge into `main` | open | | | |

## Log

Newest first.

- 2026-11-30, Claude: step 2.2, the indexed quad (`indexedquad`, `gpu-indexed-quad`), by the owner's decision ("Do it now"); needs a kernel change (XenosCommandCheck) and a fresh boot. Written and host-checked before the boot; nothing has run with the new kext yet.
  - **What the check allows:** exactly the draw form of ChatGPT's test: `DRAW_INDX` with four words (viz query 0, draw initiator, index buffer address, size), index source DMA, 16-bit indices, a primitive type from point list to triangle strip, all other initiator bits 0; the address even, the swap bits (30 and 31) free, the other bits of the size word 0, the number of indices equal in both words and at least 1; the buffer, counted as 4 bytes per index (the unit of the size word is not proven), must lie inside one of the caller's allocations, as for vertices. Everything else is refused: 32-bit indices, the DRAW_INDX_2 and immediate forms, other lengths. A 16-bit index cannot address more vertices than the auto-index draws that are allowed already (count and index are 16 bits in both), so no new reach for vertex fetches. The index contents are not checked, as the vertex data is not.
  - **Criteria (fixed before the run):** (1) host: `test-command-check` PASS with the old cases and new ones (the form accepted; each condition above violated one at a time, refused with the right reason; a buffer ending exactly at the end of an allocation accepted, one byte further refused, one spanning two allocations and one wrapping past 4 GiB refused; the earlier reject case `draw with index DMA` replaced); the check rejected with each condition of the code disabled in turn (a deliberate breakage must make the host test fail); the 20 oldest command streams byte-identical; `test-libxenos` and `test-staged` PASS; the indexed quad's reference equals ChatGPT's `expectedQuadColor` (seeds 0 and 1) and a picture drawn without the indices is rejected; build with `gpu-dev.sh --strict` without a 64-bit import; (2) fresh boot, new kext loaded with page flips off, `kextload` and the start lines as before; `run all` 27 of 27, `reject` PASS (all cases, including the new ones), `context 20` without a failure; (3) `indexedquad` with the owner present: first run PASS, no refusal, `run all` 27 of 27 and no hang or stall line after it; (4) seeds 1 to 500, 3001 to 3500, 7001 to 7500 and the four edge seeds, 0 failures, the limit 1 (measured on 80 seeds, as for `texturepass`; ChatGPT's is 2); (5) 10 minutes with the desktop and a repeated `run all` without a hang or stall line, heap at its start values, WindowServer, Finder and Dock running, Ethernet md5 match and audio (a long sentence); (6) the desktop as the owner sees it.
  - **Host results (criterion 1, 2026-11-30):** `test-command-check` PASS with the old and the new cases (12 new reject cases, 162 checks). **15 of 15 deliberate breakages of the new check code caught** (two were missed at first: the test had no draw in copy mode and no vertex fetch outside the memory, both added; a condition `address == 0` was removed, the region check covers it). `test-staged` and `test-libxenos` PASS, the 20 oldest streams byte-identical, the six older vertex and composition tests build the same commands and data as before (300 seeds each). The commands of seeds 0 and 1 carry ChatGPT's vertices and indices (1, 3, 2, 3, 0, 2; the same initiator, size word and `VGT_MAX_VTX_INDX` 3, then back to 0xFFFFFFFF); seeds above 1 shuffle the vertex order and the colours. Pictures without the indices and one with a wrong pixel are rejected (400 of 400).
  - **Installed beside the running kext, not loaded:** `b4ce3dfc` (built with `--strict`, imports all used by main6 boot kexts; only `XenosCommandCheck.c/.h` changed) in `/Library/OSX360Dev`; the previous `e53e00c7` is kept in `~/staged-1.6/` on the Xbox. The tool for it is `~/xenos-test.index` (`99dddb1e`); the installed `xenos-test` still belongs to the running kext, whose `reject` expects the old rule.
  - **Boot (criterion 2, 2026-11-30):** shut down at 11:34, started by the owner, up at about 11:36, XenosGPU `b4ce3dfc` loaded at 11:37:40 with page flips off, the start lines as before. With the new tool (`99dddb1e`, installed as `xenos-test`; the old one is kept as `xenos-test.e53e00c7`): `run all --repeat 3` 81 of 81, `reject` PASS (30 cases, the 12 new ones with the expected reason), `context 20` 500 of 500, heap at its start values, WindowServer, Finder and Dock running, 0 hang or stall lines.
  - **First run of `indexedquad` (criterion 3, 11:39:16, seed 1, kext `b4ce3dfc`, tool `99dddb1e`):** PASS, 0 mismatches of 1,024 pixels, 250 words, 389 us; from the dump every one of the 4,096 channel values equals the reference (the limit is 2). No refusal reported by the tool, `run all` 27 of 27 right after, heap at its start values, the three desktop processes running, 0 hang or stall lines. This is the first draw on this hardware with an index list read from memory. Criteria 4 to 6 are open.
  - **Seeds (criterion 4, 11:40:05 to 11:40:43):** with the original limit of 2, 1,004 seeds, 0 failures, 500 different pictures per range; 80 dumped seeds (5001 to 5080) 1 off in 2,129 of 327,680 channel values, always lower, never more, so the limit went to 1; the same seeds and the fresh 7001 to 7500 again (tool `578d437d`): 1,504 runs, 0 failures. `run all --repeat 3` 81 of 81, `context 20` 500 of 500, `reject` PASS, heap at its start values.
  - **Load (criterion 5, 11:40:57 to 11:50:57):** 2,297 rounds of `run all` plus one `indexedquad` seed (9001 and up) in 10 minutes, 0 failures (64,316 tests); during the first minutes three 64 MiB copies over SSH each way with matching md5 (about 4 MiB/s up, 2.7 down, with the load). Afterwards `run all` 81 of 81, heap at its start values, 0 hang or stall lines in the hour, WindowServer, Finder and Dock running, uptime 16 minutes. Audio: a long sentence of 21 seconds (11:53:12 to 11:53:33) was clear apart from its first second (the known fault), the owner answered "Yes, clear"; no hang or stall line. The owner's word on the desktop is open. **Next:** promote `indexedquad` to `run all` and the app; with it all 22 catalog tests of step 2.2 are in (`indexedquad` is the last).
  - **Criteria for promoting it (fixed before the run):** (1) the 20 oldest command streams byte-identical, `test-command-check`, `test-staged` and `test-libxenos` PASS; (2) `run all --repeat 10` 280 of 280 (28 tests), `reject` PASS, `context 20` without a failure; (3) XenosTestBench Run all 28 of 28, the saved PNG of `indexedquad` within its tolerance (1) of its reference, 28 entries with explanations; (4) Repeat on Composition for 60 s without a failure, heap at its start values, no hang or stall line; (5) the owner looks at it in the app.
  - **Results for promoting it (2026-11-30, 11:55 to 11:57, kext `b4ce3dfc`, tool `367e684b`, app `8f4ef8a-dirty`):** criterion 1 passed (20 streams identical, all three host tests PASS). Criterion 2: `run all --repeat 10` 280 of 280, `reject` PASS, `context 20` 520 of 520. Criterion 3: Run all 28 of 28 (11:55:55); the PNG of `indexedquad` equals its reference, the other 27 as before; 28 entries have explanations. Criterion 4: Repeat on Composition 350 rounds, 1,750 runs in 60.1 s, 0 failed, heap at its start values, no hang or stall line. Criterion 5: the owner looked at it in the app (build `4fcb696`) and confirmed it ("Yes, works for me", 2026-11-30). Criteria 1 to 5 hold; the owner was asked about the desktop several times during these runs and reported nothing odd, but gave no separate answer on it.
- 2026-11-30, Claude: step 2.2, the moving texture (`moving`, group Presentation, `gpu-moving-composite`); not run on hardware yet. The owner chose it before the indexed quad, whose kernel change is to go with the next kernel change that needs a boot (the owner has not decided that yet).
  - **Difference to ChatGPT's program:** it moves two 128 x 128 layers over the desktop, resolves to the screen memory and reads the screen back. A program may not draw there (address check), so `moving` draws the same two layers (scaled to 16 x 16, 1 pixel per frame, 32 frames per cycle, as ChatGPT's 4 pixels per frame over 64 pixels at scale 4) into the test target. The screen itself is not tested here; that comes with the window-system steps.
  - **One run draws two frames in one batch** (the previous and the current one, each with its own geometry and clear) and checks every pixel of both: an unchanged frame cannot pass. The seed gives the frame (`seed % 32`) and, every 32 frames, other textures; so Repeat in the app animates it.
  - **Host results:** the batch passes the address check for 200 seeds (454 words), verification accepts its own reference, rejects one wrong pixel and the previous frame in place of the current one (200 of 200); all 32 frames equal a frame computed with ChatGPT's `movingLayerOrigins`, texel and blend functions (32,768 pixels, 0 different); the five older Composition and vertex tests build the same commands and data as before (300 seeds each); the 20 oldest command streams are byte-identical.
  - **Criteria (fixed before the run):** (1) the host results above; (2) Xbox with the owner present: first run PASS, no refusal reported by the tool, `run all` 26 of 26 and no hang or stall line after it; (3) seeds 1 to 500 and 3001 to 3500 and 0, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, 0 failures (32 frames per texture set; every run draws a different pair of frames, so 500 different pictures per range are expected); (4) `run all --repeat 3` 78 of 78, `context 20` without a failure, heap at its start values; (5) opaque pixels exact, blending at most 1 off, limits may only be tightened; (6) the desktop as the owner sees it, WindowServer, Finder and Dock running.
  - **First run (11:20:35, seed 1, tool `876d28f7`):** PASS, 0 mismatches of 2,048 pixels, 454 words, 537 us. In the current frame 124 of 4,096 channel values are 1 off (4 higher, 120 lower, all in the see-through front layer, the only part with a limit above 0), the rest equal. `run all` 26 of 26 right after, heap at its start values, the three desktop processes running, 0 hang or stall lines; no refusal reported. Criterion 2 is done.
  - **Seeds (criterion 3, 11:22:02 to 11:22:14):** 1,004 seeds, 0 failures, 500 different pictures per range. 80 dumped seeds (5001 to 5080, the current frame): 1 off in 16,896 of 327,680 channel values (3,936 higher, 12,960 lower), never more, so the limit of 1 is as tight as the hardware allows.
  - **Criterion 4 (11:22:19):** `run all --repeat 3` 78 of 78, `context 20` 480 of 480, `reject` PASS, heap at its start values, the three desktop processes running, 0 hang or stall lines (tool `876d28f7`, kext `e53e00c7`).
  - **Open:** criterion 6, the owner's word on the desktop. 
  - **Criteria for promoting it (fixed before the run):** (1) the 20 oldest command streams byte-identical, `test-command-check`, `test-staged` and `test-libxenos` PASS; (2) `run all --repeat 10` 270 of 270 (27 tests), `reject` PASS, `context 20` without a failure; (3) XenosTestBench Run all 27 of 27, the saved PNG of `moving` within its tolerance (1) of its reference, 27 entries with explanations; (4) Repeat on Presentation for 60 s without a failure (the picture changes with every round), heap at its start values, no hang or stall line; (5) the owner looks at it in the app, including Repeat.
  - **Results for promoting it (2026-11-30, 11:23 to 11:26, kext `e53e00c7`, tool `456239c9`, app `a4fea4e-dirty`):** criterion 1 passed (20 streams identical, all three host tests PASS). Criterion 2: `run all --repeat 10` 270 of 270, `reject` PASS, `context 20` 500 of 500. Criterion 3: Run all 27 of 27 (11:24:19); the PNG of `moving` differs by at most 1 (108 pixels, the see-through square), the other 26 as before; 27 entries have explanations. Criterion 4: Repeat on Presentation 388 rounds, 388 runs in 60.1 s, 0 failed, heap at its start values, no hang or stall line. Criterion 5: the owner looked at it in the app (build `5e2edbd`), Repeat included, and confirmed it ("Yes, works for me", 2026-11-30). Criteria 1 to 5 hold. Audio and Ethernet were not checked in this round. Of step 2.2 only the indexed quad is left.
- 2026-11-30, Claude: step 2.2, the App submission group: `appquad`, `appupload`, `appgeometry`, `approtate`, `appbatch` (`gpu-user-quad`, `gpu-quad-upload`, `gpu-quad-geometry`, `gpu-quad-rotate`, `gpu-quad-batch`); not run on hardware yet. New file `libxenos/xenos_quad_tests.c`.
  - **Difference to ChatGPT's programs:** its kernel had one method per test (`kXenosQuadSubmit` and so on) and built the commands itself. Here the app builds the commands in user space through the type 1 client and XenosGPU checks them, so the group tests the app's side and the driver's check rather than those methods. The pictures and their rules are the same: textured quads, opaque, point sampled, exact.
  - **Seeds:** 0 and 1 use the app programs' defaults. `appquad` chooses between ChatGPT's two built-in textures (2 pictures); the others vary texture, position, UVs, scale 1, 2 or 4, mirroring, 45 degree rotation either way, and for `appbatch` the layout and the order.
  - **Host results:** the batches pass the address check for 200 seeds (191 and 212 words), verification accepts its own reference and rejects one wrong pixel, a clear-only picture and the picture moved by one pixel (400 of 400 per test); every generated quad is accepted by ChatGPT's `xenosQuadDecodeGeometry` or `xenosQuadDecodeRotation` (12,000 quads) and covers and samples the same pixels as its `xenosQuadPointSample` and `xenosQuadRotatedPixel` (12,288,000 pixels, 0 different). The 20 oldest command streams are byte-identical; `test-libxenos` and `test-command-check` PASS.
  - **Criteria (fixed before the run):** (1) the host results above; (2) Xbox, one at a time with the owner present, in the order above: first run PASS, no refusal reported by the tool, `run all` 21 of 21 and no hang or stall line after each; stop at the first failure; (3) each over seeds 1 to 500 and 3001 to 3500 and 0, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, 0 failures (`appquad`: 2 different pictures expected, the others 500 per range); (4) `run all --repeat 3` 63 of 63, `context 20` without a failure, heap at its start values; (5) every pixel exact, limits are not loosened; (6) the desktop as the owner sees it, WindowServer, Finder and Dock running.
  - **First runs (11:09:12 to 11:09:13, seed 1, tool `6a3d4870`):** all five PASS with 0 mismatches of 1,024 pixels, exact: `appquad` (191 words, 367 us), `appupload` (366 us), `appgeometry` (363 us), `approtate` (638 us), `appbatch` (212 words, 1,394 us). After each: `run all` 21 of 21, heap at its start values, the three desktop processes running, 0 hang or stall lines; no refusal reported by the tool. Criterion 2 is done.
  - **Seeds (criterion 3, 11:09:48 to 11:10:05):** 1,004 seeds per test, 5,020 runs in all, 0 failures, every pixel exact; `appquad` 2 different pictures per range as expected, the others 500 per range.
  - **Criterion 4 (11:10:09):** `run all --repeat 3` 63 of 63, `context 20` 380 of 380, `reject` PASS, heap at its start values, the three desktop processes running, 0 hang or stall lines (tool `6a3d4870`, kext `e53e00c7`).
  - **Open:** criterion 6, the owner's word on the desktop. 
  - **Criteria for promoting the five (fixed before the run):** (1) the 20 oldest command streams byte-identical, `test-command-check`, `test-staged` and `test-libxenos` PASS; (2) `run all --repeat 10` 260 of 260 (26 tests), `reject` PASS, `context 20` without a failure; (3) XenosTestBench Run all 26 of 26, each saved PNG of the five equal to its reference, 26 entries with explanations; (4) Repeat on App submission for 60 s without a failure, heap at its start values, no hang or stall line; (5) the owner looks at them in the app.
  - **Results for promoting the five (2026-11-30, 11:12 to 11:14, kext `e53e00c7`, tool `923ee469`, app `a9cc8c7-dirty`):** criterion 1 passed (20 streams identical, all three host tests PASS). Criterion 2: `run all --repeat 10` 260 of 260, `reject` PASS, `context 20` 480 of 480. Criterion 3: Run all 26 of 26 (11:12:30); the saved PNGs of the five equal their references, the other 21 as before; 26 entries have explanations. Criterion 4: Repeat on App submission 368 rounds, 1,840 runs in 60.1 s, 0 failed, heap at its start values, no hang or stall line. Criterion 5: the owner looked at the five tests and their explanations in the app (build `8182b20`) and confirmed them ("Yes, work for me", 2026-11-30). Criteria 1 to 5 hold. Audio and Ethernet were not checked in this round.
- 2026-11-30, Claude: step 2.2, Composition tests `texturepass` (render to texture, `gpu-render-texture`) and `overlap` (overlapping textures, `gpu-texture-composite`); not run on hardware yet. Both are in `libxenos/xenos_vertex_tests.c`. Seeds 0 and 1 use ChatGPT's values.
  - **Difference to ChatGPT's program:** `gpu-render-texture` draws its first quad with 16-bit indices through index DMA, which the kernel's address check refuses; `texturepass` draws the same two triangles as six vertices. The second pass (the resolved picture as a mirrored texture on a second target) follows ChatGPT's. The indexed quad stays open (owner decision, kernel change).
  - **Host results:** the batches pass the address check for 200 seeds (413 and 399 words), verification accepts its own reference and rejects one wrong pixel in either picture and the pictures without the feature (an unmirrored or missing sample: 400 of 400; no blending: 200 of 200); the references equal ChatGPT's functions in 18,432 of 18,432 compared pixels (seeds 0 and 1, with the vertex tests); `vertexcolor`, `depthtriangles` and `alphatriangles` build the same commands and data as before for 300 seeds each.
  - **Criteria (fixed before the run):** (1) the host results above; (2) Xbox, one at a time with the owner present, `texturepass` then `overlap`: first run PASS, no refusal, `run all` 19 of 19 and no hang or stall line after each; stop at the first failure; (3) each over seeds 1 to 500 and 3001 to 3500 and 0, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, 0 failures; (4) `run all --repeat 3` 57 of 57, `context 20` without a failure, heap at its start values; (5) tolerances are ChatGPT's (2 for the interpolated colour, sampled pixels equal to the source exactly, 1 for blending, 0 else) and may only be tightened, after a measurement on seeds it was not made from; (6) the desktop as the owner sees it, WindowServer, Finder and Dock running.
  - **First run of `texturepass` (10:57:01, seed 1, tool `c7580f83`):** PASS, 0 mismatches, 413 words, 1,717 us. From the dump: all 3,072 channel values of the source picture equal the reference (the limit is 2), and the 576 sampled pixels equal the mirrored source pixels exactly; the background around them is exact. `run all` 19 of 19 right after, heap at its start values, the three desktop processes running, no hang or stall line.
  - **First run of `overlap` (10:57:55, seed 1):** PASS, 0 mismatches, 399 words, 1,449 us. In the blended picture 128 of 4,096 channel values are 1 off (16 higher, 112 lower), the rest equal; the control picture without blending is exact. `run all` 19 of 19 right after, heap at its start values, the three desktop processes running, no hang or stall line. Criterion 2 is done for both.
  - **Seeds (criterion 3, 10:58:35 to 10:59:45):** with the original limits 1,004 seeds per test, 0 failures, 500 different pictures per range. 80 dumped seeds (5001 to 5080): `texturepass` 1 off in 2,129 of 327,680 channel values of the sampled picture, always lower, never more, so its limit of 2 was wider than needed; `overlap` 1 off in 14,384 values (2,592 higher, 11,792 lower), never more. **`texturepass` tightened to 1** and both run again on those seeds and the fresh seeds 7001 to 7500: 1,504 runs per test, 3,008 in all, 0 failures (tool `90244611`).
  - **Criterion 4 (10:59:45):** `run all --repeat 3` 57 of 57, `context 20` 340 of 340, `reject` PASS, heap at its start values, the three desktop processes running, 0 hang or stall lines.
  - **Open:** criterion 6, the owner's word on the desktop. 
  - **Criteria for promoting both (fixed before the run):** (1) the 20 oldest command streams byte-identical, `test-command-check`, `test-staged` and `test-libxenos` PASS; (2) `run all --repeat 10` 210 of 210 (21 tests), `reject` PASS, `context 20` without a failure; (3) XenosTestBench Run all 21 of 21, each saved PNG within its test's tolerance of its reference (1 for both new ones), 21 entries with explanations; (4) Repeat on Composition for 60 s without a failure, heap at its start values, no hang or stall line; (5) the owner looks at them in the app.
  - **Results for promoting both (2026-11-30, 11:02 to 11:04, kext `e53e00c7`, tool `da54eff2`, app `a0f309c-dirty`):** criterion 1 passed (20 streams identical, all three host tests PASS). Criterion 2: `run all --repeat 10` 210 of 210, `reject` PASS, `context 20` 380 of 380. Criterion 3: Run all 21 of 21 (11:03:13); the 21 saved PNGs against their references: 0 for `texturepass`, 1 for `overlap` (112 pixels) and the blend family, 4 only in the stripes of `anisotropic` (thresholds as before); 21 entries have explanations. Criterion 4: Repeat on Composition 357 rounds, 1,428 runs in 60.1 s, 0 failed, heap at its start values, no hang or stall line. Criterion 5: the owner looked at both tests and their explanations in the app (build `f006597`) and confirmed them ("Yes, work for me", 2026-11-30). Criteria 1 to 5 hold. Audio and Ethernet were not checked in this round.
  - **Correction to the "no new refusal line" statements above (runs of `vertexcolor`, `depthtriangles`, `alphatriangles`):** XenosGPU logs only the first 20 refusals per load, and `reject` had used them up at 10:29:51, so a missing line in the log proves nothing after that. A refused batch still shows up in the tool: `xenos-test` prints the refusal and ends with an error, and all those runs ended with PASS, so no batch was refused. Later entries rely on that.
- 2026-11-30, Claude: step 2.2, the first three tests with position and colour in each vertex: `vertexcolor` (3D basics), `depthtriangles` and `alphatriangles` (Composition), ports of `gpu-color-triangle`, `gpu-depth-triangles` and `gpu-alpha-blend`; not run on hardware yet. New file `libxenos/xenos_vertex_tests.c` (shader pair from XSDK, MIT notice kept). Seeds 0 and 1 use ChatGPT's values, other seeds vary the colours, depths, draw order and alpha. Indexed quad, render to texture and overlapping textures of the Composition group stay open.
  - **Host results:** the batches pass the address check for 200 seeds, each verification accepts its own reference and rejects one wrong pixel in either picture, the pictures without the feature (a flat triangle; no depth test; no blending) are rejected for 200 of 200 seeds each; the references equal ChatGPT's functions in 10,240 of 10,240 compared pixels (seeds 0 and 1, both pictures); the 20 oldest command streams are byte-identical.
  - **Baseline before any new test ran (2026-11-30, fresh boot about 10:23, XenosGPU `e53e00c7` loaded 10:29:36, page flips off, tool `f189f6af`):** `run all --repeat 3` 48 of 48, `reject` PASS, heap at its start values, no hang or stall line (the only refusal lines are those `reject` provokes on purpose).
  - **Criteria (fixed before the run):** (1) the host results above; (2) Xbox, one at a time with the owner present, in the order vertexcolor, depthtriangles, alphatriangles: first run PASS, no refusal, `run all` 16 of 16 and no hang or stall line after each; stop at the first failure; (3) each over seeds 1 to 500 and 3001 to 3500 and 0, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, 0 failures; (4) `run all --repeat 3` 48 of 48, `context 20` without a failure, heap at its start values; (5) tolerances are ChatGPT's (2 interpolated colour, 1 blending, 0 else) and are not loosened; if a reference fails, find out why on dumps of several seeds and test any new rule on seeds it was not made from; (6) the desktop as the owner sees it, WindowServer, Finder and Dock running.
  - **First run of `vertexcolor` (10:32:06, seed 1, tool `f189f6af`):** PASS, 0 mismatches, 244 words, 378 us; from the dump every one of the 3,072 channel values equals the reference (largest difference 0, the limit is 2). `run all` 16 of 16 right after, heap at its start values, WindowServer, Finder and Dock running, no new hang, stall or refusal line. To the question whether the desktop looked normal and whether to run depth next, the owner answered "Yes, run depth" (one answer to both).
  - **First run of `depthtriangles` (10:42:37, seed 1):** PASS, 0 mismatches, 441 words, 1,556 us. From the dump, the 66 overlap pixels are the near triangle's colour with the depth test and the far one's without it (the control), as required; the other pixels match. `run all` 16 of 16 right after, heap at its start values, the three desktop processes running, no hang, stall or new refusal line. 
  - **First run of `alphatriangles` (10:44:05, seed 1):** PASS, 0 mismatches, 417 words, 1,469 us. From the dump: the overlap (66 pixels) is 0xFFBF0040, the blend of 25% blue over red, exactly the reference; over the cleared background 0xFF398569, 1 step off in green (the exact value is 133.5) and equal otherwise, within the limit of 1; the control without blending is 0x400000FF (the plain source with its own alpha), exactly. `run all` 16 of 16 right after, heap at its start values, the three desktop processes running, no hang, stall or new refusal line. Criterion 2 is done for all three.
  - **Seeds (criterion 3, 10:44:46 to 10:46:46):** first with the original limits: 1,004 seeds per test (1 to 500, 3001 to 3500, 0, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF), 0 failures, 500 different pictures per range. 80 dumped seeds per test (5001 to 5080, 327,680 channel values each): `depthtriangles` exact; `alphatriangles` 1 off in 11,002 values, never more; `vertexcolor` 1 off in 1,265 values, always lower, never more. So ChatGPT's limit of 2 for the interpolated colour was wider than needed and could hide an error; **tightened to 1** and run again on those seeds and the fresh seeds 7001 to 7500: 1,504 runs per test, 4,512 in all, 0 failures. (The always-lower bias is not explained; the reference rounds to the nearest, the GPU seems to round halves down.)
  - **Criterion 4 (10:45:53, 10:46:46):** `run all --repeat 3` 48 of 48 (twice), `context 20` 280 of 280, `reject` PASS, heap at its start values, the three desktop processes running, 0 hang or stall lines. Tool `95723262`, kext `e53e00c7`.
  - **Open:** criterion 6, the owner's word on the desktop for the seed runs. 
  - **Criteria for promoting the three (fixed before the run):** (1) the 20 oldest command streams byte-identical, `test-command-check`, `test-staged` and `test-libxenos` PASS; (2) `run all --repeat 10` 190 of 190 (19 tests), `reject` PASS, `context 20` without a failure; (3) XenosTestBench Run all 19 of 19, each saved PNG within its test's tolerance of its reference (0 depth, 1 alpha and colour), 19 entries with explanations; (4) Repeat on 3D basics and on Composition for 60 s each without a failure, heap at its start values, no hang or stall line; (5) the owner looks at them in the app.
  - **Results for promoting them (2026-11-30, 10:48 to 10:51, kext `e53e00c7`, tool `910f0150`, app `1782665-dirty`):** criterion 1 passed (20 streams identical, all three host tests PASS). Criterion 2: `run all --repeat 10` 190 of 190, `reject` PASS, `context 20` 340 of 340. Criterion 3: Run all 19 of 19 (10:49:07); the 19 saved PNGs against their references: largest difference 0 for `depthtriangles` and `vertexcolor`, 1 for `alphatriangles` and the blend family, 4 only in the stripes of `anisotropic` (thresholds as before); 19 entries have explanations. Criterion 4: Repeat on 3D basics 374 rounds, 1,496 runs in 60.2 s, on Composition 381 rounds, 762 runs in 60.1 s, 0 failed, heap at its start values, no hang or stall line. Criterion 5: the owner looked at the three tests and their explanations in the app (build `01608a5`) and confirmed them ("Yes, work for me", 2026-11-30). Criteria 1 to 5 hold. Audio and Ethernet were not checked in this round.
- 2026-11-30, Claude: step 2.2, the three remaining filtering tests (`mipmap`, `trilinear`, `anisotropic`), ports of `gpu-quad-batch-mipmap`, `-trilinear`, `-anisotropic`.
  - **Criteria (fixed before the run):** (1) host: the batches pass the address check for 200 seeds, each test's verification accepts its own reference and rejects a wrong pixel, and an unfiltered or non-anisotropic picture is rejected for every seed; (2) Xbox, one at a time with the owner present: first run PASS, no refusal, `run all` 13 of 13 and no hang after each; stop at the first failure; (3) seeds 1 to 500 and 3001 to 3500 and the edge seeds, 0 failures; (4) `run all` and `context` clean, heap at its start values; (5) if a reference fails on hardware, find out why on dumps from several seeds and test any new rule on seeds it was not made from, before it goes in; limits are not loosened. They stay out of `xenos_tests` until all of that holds.

  - **Results (2026-11-30, kext `e53e00c7`, boot 06:19):** criterion 1 passed (address check 200 seeds, own reference accepted, wrong pixel and 600 of 600 pictures without the feature rejected). Criterion 2: first run PASS for all three (0 mismatches, `run all` 13 of 13 after each, no hang). Criterion 3: seeds 1 to 500 and 3001 to 3500 and the edge seeds, 3,012 runs, 0 failures (500 different pictures per range; the hash includes the first pass, so for `anisotropic` it varies through that one).
    - **But the trilinear limit of 5 hid a wrong reference:** dumps of 80 seeds (5001 to 5080) show ChatGPT's level-0 rule (one 1/64 step less) off by up to 4, the programmed weights within 1. Checked on 80 other seeds (6001 to 6080): programmed weights within 1 at level 0 and level 1, ChatGPT's rule up to 4. The middle level is within 1 of the mean of the two others. Reference changed to the programmed weights and the limit from 5 to 2 (a tightening). The earlier bilinear finding (a different shape) stays as it is: where the extra step appears depends on the shape drawn.
    - **Run with the corrected reference (07:47:51):** `mipmap`, `trilinear`, `anisotropic`, `bilinear` and `rendertexture` seeds 7001 to 7500 (fresh; 2,500 runs), the three again for seeds 1 to 500 and the edge seeds, mixed order 160 of 160, 0 failures; `run all --repeat 3` 39 of 39, `context 20` 220 of 220, heap at its start values, no hang or stall line. Criteria 1 to 5 hold; the references of `mipmap` (exact) and `anisotropic` (ChatGPT's thresholds) are only checked against ChatGPT's rules and the missing-feature pictures. The owner's word on the desktop is pending.
    - **Criteria for promoting them (fixed before the run):** (1) the 20 oldest command streams byte-identical, `test-command-check`, `test-staged` and `test-libxenos` PASS; (2) `run all --repeat 10` 160 of 160 (16 tests), `reject` PASS, `context 20` without a failure; (3) XenosTestBench Run all 16 of 16, each saved PNG within its test's tolerance of its reference (anisotropic stripes: the test's thresholds), 16 entries with explanations; (4) Repeat on Filtering for 60 s without a failure, heap at its start values, no hang or stall line; (5) the owner looks at them in the app.
    - **Results for promoting them (2026-11-30, 07:5x, kext `e53e00c7`, app `47cb8d4-dirty`):** criterion 1 passed (20 streams identical, all three host tests PASS). Criterion 2: 160 of 160, `reject` PASS, `context 20` 280 of 280. Criterion 3: Run all 16 of 16 (07:52:23); the 16 saved PNGs against their references: largest difference 1 in the blend family, bilinear and trilinear, 0 in the others; the anisotropic picture differs only in the right strip, where the 72 stripe pixels are 20 and 236 instead of 16 and 240 in red (thresholds 96 and 160); 16 entries have explanations. Criterion 4: 357 rounds, 1,428 runs in 60.1 s, 0 failed, heap at its start values, no hang or stall line. Criterion 5: the owner looked at the three tests and their explanations in the app (build `a7d0fa1`) and confirmed them ("Yes, work for me", 2026-11-30). Criteria 1 to 5 hold. The anisotropic text was corrected between criteria 4 and 5 (the left strip is purple, not grey; the yellow strip is explained); after that only `anisotropic` was run again (PASS). Audio and Ethernet were not checked in this round.
- 2026-11-30, Claude: step 2.2 prepared on the host, not run on hardware (owner away).
  - **Ported:** five of ChatGPT's batched tests (`gpu-quad-batch-blend`, `-scissor`, `-stencil`, `-scissor-stencil`, `-depth`) as `libxenos/xenos_staged_tests.c`, on the new state blocks: `blend`, `quadscissor`, `stencil`, `scissorstencil`, `depth`. Packet order and values follow `XenosController::submitQuad`, the reference `stepQuad`. They are not in `xenos_tests`, so `run all` cannot start them; `xenos-test staged <name> confirm` runs one on request.
  - **Host checks (`tools/gpu/test-staged.c`):** all five pass XenosGPU's address check for 200 seeds (218 to 300 words); verification accepts its own reference and rejects one changed pixel. The reference pictures agree with ChatGPT's original programs (compiled on the host from `32d83c4`): **0 of 200 seeds differ in each of the five tests**.
  - **Added:** the two-pass tests `rendertexture` and `bilinear` (429 words each; references follow `verifyQuadTexturePass`, only checked against themselves: the two-pass rules of ChatGPT's programs were not compiled). `tools/gpu/pm4-decode.py` (step 2.3, selftest PASS, decodes all seven batches) and `tools/gpu/test-state-values.c` (nine state block values against the register headers).
  - **Not checked:** anything on hardware. Differences to ChatGPT's packets: the state blocks write their whole block before the first draw (ChatGPT wrote only what changed), and the batch ends by resetting the state instead of restoring saved register values (XenosGPU restores the display state).
  - **Criteria for each staged test (fixed before the first run, 2026-11-30):** (1) one run: no refusal, fence completed, every pixel within the test's rule (opaque exact, translucent at most 1 off per channel, bilinear at most 3); (2) `run all` 6 of 6 right after; (3) no `GPU hang` or stall line, the desktop normal (the owner looks); then (4) the test repeated 50 times in a row and `run all` again; heap at its start values. At the first failure or hang the rest is not run.
  - **`blend` on hardware (2026-11-30, 07:26, kext `e53e00c7`, boot 06:19, owner present):** first run PASS (seed 1, 218 words, 366 us, 1,024 pixels, 0 mismatches, hash `baa1bd66`), `run all` 6 of 6 right after, no hang or stall line. Then 50 of 50 with the same hash, `run all --repeat 3` 18 of 18, `context 25` 100 of 100, heap at its start values. Seed 1 only: the tool does not take a seed for staged tests. The one refused line is the driver test's own expected refusal (XenosGPU logs only the first 20 refusals of a load). **The owner's word on the desktop is pending.** This is the first hardware run of the state blocks (blend, depth control 0, colour mask, scissor).
  - **`quadscissor`, `stencil`, `scissorstencil`, `depth` on hardware (07:27):** each PASS on the first run, 1,024 pixels, 0 mismatches (hashes `b542d027`, `e3f8c6c1`, `1faa5c1a`, `2fc19686`), `run all` 6 of 6 after each. Then all five in mixed order 50 times, 250 of 250, one hash per test throughout, `run all --repeat 5` 30 of 30, `context 25` 100 of 100, heap at its start values, no hang or stall line. Seed 1 only. The owner's word on the desktop during these runs is pending.
  - **`rendertexture` and `bilinear` on hardware (07:29):** PASS on the first run (2,048 pixels, 0 mismatches each, hashes `107ee4b3` and `eb6fc509`), `run all` 6 of 6 after each. All seven staged tests in mixed order 50 times, 350 of 350, one hash per test, `run all --repeat 5` 30 of 30, `context 25` 100 of 100, heap at its start values, no hang or stall line. Seed 1 only. Checked on the host: an unfiltered picture fails the bilinear rule for 200 of 200 seeds (308 to 310 of 900 inside pixels wrong), so the pass means the GPU does filter. The owner's word on the desktop during the staged runs is pending.
  - **Next for 2.2:** a seed for `staged` and a run over many seeds; the staged tests into XenosTestBench and `run all`; then the remaining catalog tests (vertex-colour triangle, the app submission group, mip levels, trilinear, anisotropic, moving texture), of which the indexed quad needs index DMA, which the address check refuses.
  - **Criteria for the seed run (fixed before it):** seeds 1 to 500 and the edge seeds 0, 0x7FFFFFFF, 0x80000000 and 0xFFFFFFFF for each of the seven tests: 0 failures, no refusal, at least 450 of 500 different pictures per test (so the seed has an effect); then `run all` 6 of 6, heap at its start values, no hang or stall line. It stops at the first failure, with the seed printed.
  - **Seed run 1 (07:33): FAILED.** `blend`, `quadscissor`, `stencil`, `scissorstencil`, `depth` and `rendertexture` passed 500 seeds each with 500 different pictures. `bilinear` failed at seed 14 (one pixel of 2,048, off by 4; the limit was 3); the edge seeds were not run. Reproducible (5 of 5, same hash), and 53 of 500 seeds fail.
    - **Cause:** the reference, not the GPU. From dumps of 92 seeds: with separate weights per pixel, every sample is within 1. The weights depend on the quad's two triangles: below the diagonal (`y > x`) the programmed 16/64 and 48/64 exactly, above and on it 15/64 and 47/64. ChatGPT's reference used 15 and 47 everywhere. On 80 new seeds (2001 to 2080) the two-triangle rule has a largest error of 1 and is exact in 99.7% of 216,000 samples; the same rule with `y >= x`, and 16/48 everywhere, reach 4.
    - **Change:** the reference follows that rule and the limit is tightened from 3 to 2. The rule describes what this GPU does; it was taken from hardware, so it is a regression reference, not an independent proof of correctness.
    - **Run 2 criteria (fixed before it):** seeds 1 to 500, 3001 to 3500 (fresh) and the edge seeds for all seven tests, 0 failures, at least 450 of 500 different pictures per range, `run all` 6 of 6, heap at its start values, no hang or stall line.
  - **Seed run 2 (07:36:10–07:36:45, `5fc2614`): PASS.** All seven tests, seeds 1 to 500 and 3001 to 3500, 500 different pictures in each of the 14 ranges, 7,000 runs; seeds 0, 0x7FFFFFFF, 0x80000000 and 0xFFFFFFFF 7 of 7 each (28 runs); 0 failures. `run all --repeat 3` 18 of 18, `context 25` 100 of 100, heap at its start values, no hang or stall line, desktop processes running. Seeds 1 to 500 include ones the bilinear rule was fitted on; 3001 to 3500 do not.
  - **Criteria, staged tests into the library (fixed before the run):** the seven become part of `xenos_tests` (13 tests with the two driver tests; `run all` runs them); (1) the 20 existing command streams byte-identical, `test-command-check` and the host tests PASS; (2) `run all --repeat 10` 130 of 130, three `stress 20` at once without a failure, `reject` 19 of 19, `context 20` without a failure; (3) XenosTestBench Run all 13 of 13, 13 PNG pairs each equal pixel for pixel to the reference apart from pixels within the test's tolerance, an explanation for each; (4) Repeat on the Batched rendering group for 60 s without a failure, heap back at its start values, no hang or stall line; (5) the owner looks at the new tests in the app.
  - **Promoted (2026-11-30, 07:3x to 07:41, kext `e53e00c7`):** criteria 1 to 4 passed. (1) 20 streams byte-identical, `test-command-check`, `test-staged` and `test-libxenos` (5,639,035 checks) PASS; (2) `run all --repeat 10` 130 of 130, `reject` PASS, `context 20` 220 of 220, three `stress 20` at once 220 of 220 each; (3) app Run all 13 of 13; every saved PNG within its test's tolerance (largest difference 1, in blend 189 of 1,024 pixels, quadscissor 70, stencil 37, scissorstencil 17, depth 11, bilinear 4), the other six identical; 13 of 34 entries have explanations; (4) Repeat on Batched rendering 353 rounds, 2,118 runs in 60.1 s, no failure, heap at its start values, no hang or stall line. Criterion 5 passed: the owner confirmed that the new tests and explanations in the app (`6ab3d26`) work for them. **This part of 2.2 is done.**
  - **For the hardware run, with the owner present:** fresh boot not needed for the staged tests themselves; run `staged blend confirm` first, then each alone, watching for a `GPU hang` line. A hang costs the boot.

- 2026-11-30, Claude: step 2.1 started (`libxenos`), while the owner is away for about an hour (Xbox and G5 on, displays off). No restart, kernel load, mode change, flips or sound in that time, and on the Xbox only command streams identical to ones already proven; everything new is checked on the host and staged for a run with the owner.
  - **Design:** plain C99, in pieces that build on the host:
    - `xenos_types.h`: `XenosBuffer` without IOKit, result codes, refusals.
    - `xenos_state.h/.c`: state blocks (blend, depth, stencil, colour mask, scissor, depth viewport) with defaults and change-only emission. Register values follow ChatGPT's `XenosController` (`32d83c4`).
    - `xenos_edram.h/.c`: first-fit allocator for EDRAM tiles (5,120 bytes, 80 x 16 pixels at 32 bits, 2,048 tiles). EDRAM contents are not kept between batches: the desktop present uses it in between. The 1080p tiling is 2.4.
    - `xenos_shader.h/.c`: shader binaries (vertex or pixel, words, program control), checked locally before loading with `xenosCheckShader`, plus the display, texture and solid shaders.
    - `xenos_context.h/.c`: command buffer slots (4 of 16 KiB), fences, waits, buffers with deferred free until their fence has completed, the state of the last refusal, the GPU-lost state, and an optional local pre-check with the kernel's own `XenosCommandCheck.c`. It talks to a backend table, so host tests use a fake GPU; `xenos_backend_tiger.c` connects it to `XenosGPU`.
    - Existing files stay compatible; the test programs keep working.
  - **Pass criteria 2.1:**
    1. Host test `tools/gpu/test-libxenos`: state values equal ChatGPT's constants; only changes are emitted; every register it writes is accepted by the address check; EDRAM allocator: random allocations and frees, no overlap, full recovery; context: slot reuse waits for the fence, deferred frees release only after it, overflow, refusal, timeout and lost paths; wrap-around of the fence counter. No failures, and also none under the address and undefined-behaviour sanitizers.
    2. `test-command-check` PASS as before; the existing tests' command words are byte-identical before and after (their hashes compared).
    3. Xbox, with known streams only: `xenos-test run all --repeat 10` 60 of 60 with the new build; the same clear, triangle and texture streams driven through `XenosContext` 100 rounds with every pixel right, fences in order, heap at its start values afterwards and no hang or stall line.
    4. XenosTestBench builds and runs against the new library (6 of 6).
    5. The state blocks' hardware proof (blend, depth, stencil, scissor) is **not** part of 2.1: it is step 2.2 with the owner present.
  - **Results (2026-11-30, kext `e53e00c7`, boot 06:19, owner away):**
    1. `test-libxenos` PASS: 5,639,035 checks, 0 failures, with the address and undefined-behaviour sanitizers. Seven deliberate breakages of the library (deferred free ignoring the fence, slot reuse without waiting, unsigned fence comparison, release before the first batch, EDRAM merging, stencil depth function, change-only emission) were each caught. The first run had three failures, all from the fake GPU marking released buffers as used; the test was corrected, not the library.
    2. `test-command-check` PASS; the 20 command streams of the existing tests (4 tests, 5 seeds) byte-identical before and after.
    3. Xbox, known streams only: `run all --repeat 10` 60 of 60; `context` 12, 400 and 2,000 runs (4 batches in flight, deferred frees, local pre-check on) with every pixel right, 0 fences out of order, heap at its start value each time, no hang or stall line.
    4. XenosTestBench built on the new library: Run all 6 of 6 (`3f2ee5a-dirty` build), app quit by itself.
    5. State blocks, EDRAM allocator and shader loader have **not run on hardware** as such.
  - **Soak (known streams):** `context 20000`, 80,000 runs, 0 failed, 0 fences out of order, heap at its start value. Three processes `context 1000` at once: 4,000 runs each, 0 failed, 0 out of order; each reported the heap "NOT back" because the counter is shared and the other two still held memory, and it was back at its start values afterwards. No hang or stall line.
  - **Not covered:** several contexts in one process; threads; the lost state was tested with the fake GPU only. Sound was not checked while the owner was away.

- 2026-11-30, Claude: step 1.6 part 3b, page flips (kernel change, off by default, needs a fresh boot).
  - **What it is for:** today the GPU resolves into the scanout buffer at its own 15 ms pace while it is displayed. Flips let it draw into a second buffer and switch at VBlank. **Limit:** Tiger draws into the linear framebuffer itself, unsynchronised, so a window can still tear where the GPU reads it half drawn; flips remove only the second tear. They matter more from phase 4 on, where the GPU draws the whole frame. Page flips also cost up to one frame of delay.
  - **Design, after ChatGPT's working `gpu-vblank-retry` (`32d83c4`), read before designing:**
    - Flip when the VBlank bit (`0x6534` bit 12) is set and the scanline (`0x6530`) is in the first 12 blank lines, with interrupts off on that CPU and no CRTC, surface or scaler update pending: write `0x2840` and `0x6110`, commit with `0x60EC` = 1, poll until it clears, then check both addresses. Poll the scanline near blanking (120 us steps).
    - Second buffer: the top 8 MiB of the GPU heap, `0x0F800000`, taken from the managed heap (30,192 pages left). Whether the display can scan it out is **not proven**; ChatGPT's was at `0x1E800000`, which is Tiger's memory here.
    - A frame is drawn into the buffer not on screen, then flipped at the next VBlank, then the next frame starts, so about 60 presents/s.
    - Off by default. `xenos-gpu flip on SECONDS` (root, magic, at most 120 s, then off by itself) and `flip off`. It switches itself off after 100 ms without a flip, at stop, at a GPU hang and by the timer, and then points the display back at `0x1F800000`. It and the display test exclude each other.
    - With flips off the present is unchanged.
  - **Criteria (fixed before the run):**
    1. Fresh boot, flips off: `run all --repeat 10` 60 of 60, `reject` 19 of 19, `mem test` PASS, `flip` statistics all zero.
    2. `flip on 30`: 58 to 61 flips/s over 10 s, no failed read-back, at most 1% late flips; during it `run all` 6 of 6; the owner sees a normal, steady desktop without flicker or garbage. If the display cannot scan out `0x0F800000` the owner sees garbage or black and it ends by itself.
    3. After it: both registers at `0x1F800000`, `run all` 6 of 6, no hang, stall or panic line, Ethernet md5 match, a long sentence heard.
    4. `flip off` in mid-run, and flips on across a switch to 720p and back: no screen dark for more than 3 s, flips on again or cleanly off.
    5. Last, as it costs the boot: unload with flips on; the CPU refresh takes over with a readable desktop.
  - **Built** (`--strict` clean, kext `e53e00c7`, tool `788c3edf`).
  - **Hardware run 1 (`3a34e46`, boot at about 06:08, loaded 06:11:24):**
    1. Criterion 1 passed: `run all --repeat 10` 60 of 60, `reject` and `mem test` PASS, flip statistics zero, heap 120,768 KiB (30,192 pages).
    2. `flip on 30` at 06:11:46: 60.1 flips/s over 10 s, 1,803 flips in 30 s, 0 late, 0 failed, 1 retry, last scanline 1083 or 1084; `run all` 6 of 6 meanwhile. Off by itself at 06:12:16. The owner: **normal and steady**. With half of the frames in it, `0x0F800000` was therefore displayed correctly. Criterion 2 passed.
    3. After it: `0x2840` and `0x6110` at `0x1F800000`, `run all` 6 of 6, no hang or stall line, WindowServer, Finder and Dock running, Ethernet md5 match; a long sentence played 06:12:17–06:12:29 (owner's word pending).
    4. Criterion 4, by the numbers: `flip off` at 06:13:18 after 375 flips, both registers at `0x1F800000`, `run all` 6 of 6. Then flips on across 720p (06:13:23) and back (06:13:39): flips stayed on throughout, 60.1 flips/s at 720p (last scanline 725, so in the 720-line blanking) and again at 1080p, 2,104 flips in all, 0 late, 0 failed, 2 retries, `run all` 6 of 6 at 720p and at 1080p. Off at 06:13:54, registers at `0x1F800000`, heap at its start values, no hang or stall line, desktop processes running. A long sentence played 06:13:55–06:14:04. The owner: fine (picture). The sentences at 06:12:17 and 06:13:55 were not commented on, so **the audio part of criterion 3 is not confirmed**.
    5. Criterion 5, by the numbers: unload at 06:14:41 with flips on (283 flips): `page flips off (stop)`, display at `0x1F800000`, stop marker PASS, ring drained, GPU idle, command processor halted, CPU refresh started again; a second load at 06:14:47 declined as designed. WindowServer, Finder and Dock running, no panic line, Ethernet md5 match. The owner: the desktop works on the CPU refresh. Criterion 5 passed. The GPU is off until the next restart.
    - **3b result:** criteria 1, 2, 4 and 5 passed; criterion 3 except its audio part, which the owner did not confirm. **Audio checked on a fresh boot** (loaded 06:20:06, kext `e53e00c7`): the same passage with flips off (06:20:17–06:20:38) and on (06:20:42–06:21:03), **the owner heard both equally clean.** Criterion 3 passed, so all of 3b passed. With speech the retries rose to 32 (1 or 2 in the earlier runs), 1,216 flips, 0 late, 0 failed; whether a flip was missed was not measured. `run all` 6 of 6, no hang or stall line. Flips stay off by default and nothing uses them yet.
  - **Step 1.6 as a whole:** modes and flips work; linear scanout is not available through the known registers and the damage copy is deferred, so the step's goal of a lower load on an idle desktop is **not met**. All tests of the step have run. **The owner marked the step done with the goal unmet (2026-11-30)**; the idle load comes back with phase 4.

- 2026-11-30, Claude: step 1.6 part 3 started, in two parts: 3a mode switching with `XenosGPU` loaded (user space only, first), 3b page flips at VBlank (kernel change, needs a boot).
  - **Found in the code:** XenonFramebufferTest keeps the 1920-pixel stride in both modes; 720p scans out the top-left 1280 × 720 of the same surface (`0x6138` and the viewport change). `XenosGPU` redraws all of 1920 × 1080 in any mode. So the switch may work unchanged, at 720p with 56% of the redraw off screen. This corrects the entry above, which expected a kernel change. Each switch also re-sends the HDMI and PCM setup, so the audio is checked.
  - **Tool `xenos-mode`:** `list`; `test W H SECONDS` switches with `CGDisplaySwitchToMode` and back. The switch belongs to the process, so Tiger should restore the mode when it exits, also after a crash (to be checked in 4).
  - **Criteria 3a (fixed before the run):**
    1. `XenosGPU` presenting; `test 1280 720 20`: the owner sees a correct, complete 720p desktop (menu bar, Dock, pointer), not a cropped, stretched or torn one, and afterwards the 1080p desktop as before.
    2. While at 720p: `xenos-test run all` 6 of 6; afterwards 6 of 6 again, no `GPU hang` or stall line, frames rising, Ethernet md5 match.
    3. Audio: a sentence of about 10 s at 720p and another at 1080p afterwards, heard by the owner (the first second may be lost, a known fault).
    4. A second run killed with `kill -9` at 720p: Tiger returns to 1080p by itself within 10 s.
    5. Then 5 switches there and back without a fault.
  - **3a, first switch (2026-11-30, 05:59:01–05:59:24, kext `e96c2811`, same boot):** `switch: 0` both ways; log `native HDMI 1280x720` at 05:59:03 and `1920x1080` at 05:59:24, PCM enable read back `0x11` each time. At 720p `run all` 6 of 6 and a screenshot of 1280 × 720; afterwards 6 of 6, mode 1080p, frames 112,534 to 114,132, `busy_ticks` 0, no hang, stall or panic line, `0x6100`–`0x614C` as before, WindowServer, Finder and Dock running, Ethernet md5 match. Sentences were played at 720p and at 1080p (05:59:25–05:59:36). **The owner: picture and both sentences all fine.** Criteria 1 to 3 passed.
  - **3a, criteria 4 and 5 (06:00:14–06:01:26):** killed with `kill -9` at 720p at 06:00:20; Tiger was back at 1080p at the first check about 1 s later (log `native HDMI 1920x1080` 06:00:22). Then five switches to 720p (5 s each) and back: every switch returned 0, `run all` 6 of 6 at 720p each time, 6 and 6 switches in the log, no failure, hang or stall line; afterwards `run all` 6 of 6, heap at its start values, desktop processes running. A sentence was played at the end; the owner's word on the picture and sound after the five switches is pending. The CPU and GPU load at 720p was not measured.
  - **3a result:** `XenosGPU` works unchanged across mode switches; no driver change made. It still redraws 1920 × 1080 at 720p.

- 2026-11-30, Claude: step 1.6 part 2 started (damage copy), with measurements first. User space only; nothing is changed in the driver yet.
  - **Questions:** (1) how much GPU time the full-screen present costs on an idle desktop, so whether copying less is worth anything; (2) whether a program can learn which areas changed. Candidate: CoreGraphics' screen refresh callback (`CGRegisterScreenRefreshCallback`) in the owner's session, which would pass rectangles to XenosGPU.
  - **Tool `xenos-damage`:** samples `RBBM_STATUS` bit 31 (`GUI_ACTIVE`) through the debug client while the desktop presents; logs the refresh rectangles; twice a second hashes the linear framebuffer in 32 × 32 tiles (through `CGDisplayBaseAddress`, reads only) and checks that each changed tile lies in a rectangle reported around that time.
  - **Decision rules (fixed before measuring):**
    1. **Benefit:** at least 2,000 samples on an idle desktop. Below 5% GPU busy the damage copy is not worth its risk, and I propose dropping it; above 15% it clearly is; in between the owner decides.
    2. **Completeness:** during at least 60 s with scripted activity (a Finder window opened, moved, scrolled and closed; the menu clock), no changed tile outside the reported rectangles, apart from the mouse pointer. Any other uncovered tile means the callback alone would leave stale areas on screen, so it would need a regular full present as a safety net or is not usable.
    3. **Idle saving:** the reported area on an idle desktop over 60 s, as a share of the full-screen presents in the same time.
  - **Results (2026-11-30, same boot as series 2, kext `e96c2811`; `tools/gpu/xenos-damage.c`; no driver change):**
    1. **Benefit:** idle desktop, 4,000 samples: GPU busy in 311, **7.8%** (about ±0.8 points, two standard errors), 66.6 presents/s. With Finder windows moving, 2,500 samples: 8.0%. Between 5% and 15%, so by rule 1 the owner decides. This counts GPU activity only; CPU load and memory traffic were not measured (by arithmetic the present reads and writes about 1.1 GB/s).
    2. **Completeness:** the callback API works on Tiger only in a foreground process with a Carbon event loop (a plain tool and `CGWaitForScreenRefreshRects` in a thread got 0 reports; the registration's return value, `0x601560` and similar, is no error code). With 8 × 8 tiles, 75 s active (261,290 changed tiles) and 60 s active (271,597): **0 uncovered**. Negative control (reports ignored): 83,903 of 99,475 flagged. Idle 60 s: 3 changed tiles, 0 uncovered.
       - **Limits:** the mouse pointer's surroundings (80 pixels) were excluded and the pointer never moved by the test, so **pointer damage is untested**; a tile counts as covered if a rectangle touches it and was reported up to the next scan (0.5 s); every 4th row only; scrolling was only attempted (selecting items), other applications, video and programs that draw straight into the framebuffer were not tried.
    3. **Idle saving:** 9 reports, 0.49 screens of area in 60 s, 0.012% of 4,009 full-screen presents. Active: 0.34% and 0.54%.
    4. **Delay:** without the tile scan (which blocks the event thread and inflated an earlier run to median 27 ms, maximum 319 ms): 70 changes, median -1 ms and 90% 1 ms after the drawing was seen, maximum 1,702 ms, and 1 of 70 not matched within 2 s. The two outliers may come from the probe reading a row late (up to 46 ms); not established.
    - No hang or stall line, desktop processes running afterwards.
  - **Assessment:** the damage information exists and is nearly free of delay, but it needs a helper in the owner's session, a partial present in the kernel and a solution for the pointer, and any missed rectangle leaves a stale area. The gain is at most the 7.8% GPU share plus memory traffic. Phase 4 (Quartz Extreme) changes how the desktop is drawn, which may make it moot. My recommendation is to defer it. **The owner decided to defer it (2026-11-30).** The tool and the numbers stay; the question comes back after phase 4.
  - **Left of 1.6 (part 3):** page flips at VBlank, and 720p/1080p switching with `XenosGPU` loaded. XenonFramebufferTest switches the modes, but `XenosGPU` reads the display size once at start, and switching under it was not tested. The step's pass criterion "lower CPU and GPU load on an idle desktop" is not met and will not be by 1.6, since both ways to it are closed or deferred.

- 2026-11-29, Claude: step 1.6 started (display), part 1: can the display controller scan out Tiger's linear framebuffer?
  - **What is known:**
    - Every public source treats the scanout buffer as 32 × 32-tiled and converts in software: XeLL's `xenos_pset32`, the Linux `xenonfb` driver (`xenon_convert`), and the Free60 wiki ("the framebuffer memory is not linear"). None writes `D1GRPH_CONTROL` (`0x6104`) or defines its bits, and none says linear scanout is impossible.
    - OpenBIOS reads `D1GRPH_CONTROL` = 2. On ATI's AVIVO display block, which the Xenos `D1GRPH` registers follow, that is 32 bpp with the tiling bit (bit 20) and the macro-address bit (bit 21) clear, yet the memory is tiled. So either the Xenos tiling is not controlled there, or those bits mean something else here.
    - The scanout buffer holds pixels byte-swapped (`XenonPE::refreshFramebuffer` writes `OSSwapHostToLittleInt32`), while Tiger's linear framebuffer is big-endian ARGB. Even a linear scanout may show wrong colours unless the display can swap bytes. No source names a swap control; AVIVO has a red/blue swap at bit 16.
    - 720p and 1080p switching already exists (XenonFramebufferTest with native HDMI); the scaler and pitch registers it uses are `0x6120`, `0x6134`, `0x6138`, `0x6144`, `0x6580`–`0x65e8`.
  - **Experiment (one boot, the owner watching):**
    1. `xenos-gpu display` dumps `0x6100`–`0x61FC` and `0x6500`–`0x65FC` (reads only).
    2. A new root-only debug method `kXenosGPUDebugDisplayTest` (magic argument) sets `D1GRPH_CONTROL`, the surface address and the pitch under the surface update lock (`0x6144`), with the second surface register `0x2840` under `0x65CC` as XenonPE does, and restores the old values from a kernel timer after at most 10 s (also at stop and at a GPU hang). Whitelisted: the surface is Tiger's linear framebuffer `0x1F000000` or the scanout buffer `0x1F800000`; the pitch 1920 or 1280; `D1GRPH_CONTROL` keeps 32 bpp (low bits 2) and may change only bits 8–10, 16, 20 and 21. The GPU keeps presenting into the scanout buffer throughout.
    3. Variants, 6 s each with a spoken label: A the linear surface with the control unchanged; B with bit 20; C with bit 21; D with bits 20 and 21; E variant A with bit 16 (red/blue swap). The owner reports for each: picture readable, tile-scrambled, or dark, and whether the colours look right.
  - **Part 1 pass criteria (fixed before the hardware run):** each variant is restored automatically on time (log line, and the desktop as before); no hang, no `GPU hang` line, no panic; after the series `xenos-test run all` 6 of 6, Ethernet md5 match, `say` heard. The owner's observations are recorded either way. Linear scanout with the right picture decides part 2: point the display at Tiger's framebuffer and stop the 15 ms present (with colours fixed in the display, or a byte-swapped framebuffer format if Tiger accepts one). Otherwise part 2 copies only changed areas.
  - **Hardware run (`1cc7e62`, kext `5e0c292e`, fresh boot at 23:34, XenosGPU loaded at 23:37:52):** display registers before: `D1GRPH_CONTROL` 2, surface `0x1F800000`, pitch 1920 (`0x780`), end 1920 × 1080, `0x6148` 1, `0x65E8` 479 (xenonfb's "fix pitch", 16-byte units). `display-series` 23:38:08–23:39:38: variants A–F applied and each restored by the kernel timer on time (log lines and read-back: control 2, surface `0x1F800000`). Afterwards `run all` 6 of 6, no `GPU hang` or stall line, WindowServer, Finder and Dock running, Ethernet 32 MiB md5 match in 5.5 s. The owner's report (2026-11-30): all looked like buffer errors, mostly blue, one violet (which variant is not known), and the desktop always came back. So no variant showed a readable desktop. The criterion's `say` check was not asked for separately; the spoken labels were played.
  - **Corrections to this entry (2026-11-30):**
    - Series 1 read the registers back only after the restore, never during a variant. Whether bits 16, 20 and 21 took effect is therefore **unknown**; series 1 does not rule them out.
    - The bit names were written from memory. They are now checked against Linux `radeon/r500_reg.h`: `AVIVO_D1GRPH_SWAP_RB` is bit 16, `AVIVO_D1GRPH_TILED` bit 20, `AVIVO_D1GRPH_MACRO_ADDRESS_MODE` bit 21. R600 reuses bits 20–22 as the array mode. That header describes PC GPUs; nothing confirms it for Xenos.
    - "Under the surface update lock" was unproven: that header puts `UPDATE_LOCK` at bit 16 of `0x6144`, while the test writes 1, as XenonPE, OpenBIOS and XenonFramebufferTest do.
  - **Simulation (host, a screenshot of the desktop):** reading Tiger's framebuffer through XenonPE's tile formula, with scanout byte order, gives a scrambled blue picture, because an alpha byte of `0xFF` lands in blue. Reading it linearly gives a readable blue desktop. The owner saw scrambled blue, which fits a display that still reads tiles. The simulated red/blue swap is red, not violet, so the violet variant is unexplained.
  - **Series 2 (kext `e96c2811`, tool `481a0e26`):** the test method also covers bit 22 and `0x610C` (R600 `D1GRPH_SWAP_CONTROL`: byte swap bits 0–1, colour crossbars bits 4–11; it reads 0 here, unproven on Xenos). `xenos-gpu display-series scanout` runs variants 1–5 on the normal tiled desktop (bit 20, 21, 22, 16, then 32-bit byte swap): an effective bit disturbs a good picture. `display-series linear` runs 6–9 on Tiger's framebuffer with the byte swap, alone and with bits 20, 21, 22. The tool reads the registers back 3 s into each variant.
  - **Series 2 pass criteria (fixed before the run):** every variant's read-back during the test is recorded, and every variant is restored on time (tool and log); no hang, stall or panic line; afterwards `run all` 6 of 6, Ethernet md5 match, and the owner hears a `say`. For each variant the owner reports: normal, colours changed, scrambled, or dark. If bits 20–22 read back as written but neither disturb the tiled desktop nor make variants 6–9 readable, linear scanout through `D1GRPH_CONTROL` is treated as unavailable and part 2 becomes the damage copy.
  - **Series 2, variants 1–5 (`3c02ee4`, kext `e96c2811`, boot at 05:22, loaded 05:30:51, run 05:31:08–05:32:15):**
    - Read back 3 s into each variant: bits 20, 21 and 22 of `0x6104` **do not hold** (control reads 2), and `0x610C` does not hold the byte swap (reads 0). Bit 16 **does** hold (control reads `0x00010002`), by the same write path, so the writes do reach the register.
    - All five restored on time (tool and log). The tool's "PASS" covers only acceptance and restore, not whether a setting took effect. Afterwards `run all` 6 of 6, no hang or stall line, WindowServer, Finder and Dock running, Ethernet md5 match.
    - **Reading:** on this chip the array-mode bits and R600's swap register are not implemented at these offsets, so neither linear scanout nor a byte swap is available there. The pass rule above did not foresee bits that do not hold; the conclusion is the same, for a stronger reason. Other, undocumented registers are not excluded; writing to them blindly is not worth the risk.
    - Series 1 fits: A, B, C, D and F wrote nothing that held beyond the surface address, so they must have looked the same, and only E (bit 16) could differ. The one violet variant was therefore probably E (inferred, not observed).
    - Variants 6–9 were not run: with those bits not holding they would only repeat series 1's A.
    - **The owner's report on 1–5:** for a short moment the desktop turned blue, clear and without framebuffer errors (no number given; it fits variant 4, bit 16, the only setting that held). No other change reported.
    - **Audio: open, see the correction below.** The owner heard "Variant 1" and then nothing, although the tool played a label before each of 2–5 and "Series done". The first label was played before the first display write and the silence came after it, so I first suspected the display writes. Tiger's side looks normal afterwards: `coreaudiod` running, volume 100, not muted, `say` takes its usual time, no audio line in the log. HDMI audio being lost around display changes is plausible: XenonFramebufferTest re-sends an HDMI PCM setup over I2C with each mode change. Whether audio also dropped in series 1 is not known; the owner was not asked then.
    - **Until this is understood: no more display register writes.** Two sentences were played without display writes after the series (05:35:19–05:35:33, owner's answer: the first sentence probably in full, of the second only "the sentence"; `0x6100`–`0x614C` then read exactly as before series 1). So the sound is not lost for good, and a sentence lost its start with no display write near it.
    - **Correction:** blaming the display writes was premature. `docs/audio-interrupt.md` already records that the first 0.5–1 s of a sound after silence is lost (probably the HDMI sink unmuting late; not confirmed there). A label of about one second is too short to be heard then, so **the spoken labels were never a usable audio check**, in series 1 either. Not fully explained: label 1 and the first long sentence were heard although both followed a long silence.
    - **Control run:** the same labels with the same 10 s gaps and no display writes, 05:36:49–05:37:55; **the owner heard nothing at all** (all six labels, the first included; whether the owner was already listening is not known, the run started unannounced). So labels can go missing with no display write in the control; this shows the silence does not need one, not that series 2's writes had no effect. Either the start loss swallowed every label or the sound had stopped; a long continuous passage (05:38:59–05:39:25, no display writes) was then played to tell them apart: **the owner heard most of it.** So the output works and the known start loss explains the missing labels well enough; why label 1 and the first sentence were heard is still not explained. Rule set beforehand: if labels are missing there too, the display writes are cleared of the silence. Future runs use a sentence of several seconds, not one-word labels.
  - **Part 1 result:** linear scanout is not available through `D1GRPH_CONTROL` (bits 20–22 do not hold), nor a byte swap through `0x610C`. Series 2 met its criteria on restore, stability, tests and Ethernet; on audio the owner heard long speech after the run, with the known start loss. The owner reported the one visible change (blue, clear desktop) without a variant number. **Part 1 is done; part 2 is the damage copy.** First question for part 2: where the driver can learn which areas changed, since Tiger does not report damage to the framebuffer driver as far as is known.

- 2026-11-29, Claude: step 1.5 started (hang recovery). A kext change, so its hardware run needs a fresh boot, and the hang test at its end costs another boot.
  - **What the plan asks, and what is known:** a stall is detected, the client gets an error, and the desktop keeps running on the CPU refresh. Recovering the GPU itself stays a reboot: in step 1.1 every software reset either left the GPU stalling again after about 72 resolves or could not clear a stalled one, and a full `RBBM_SOFT_RESET` hung the console. So step 1.5 detects, contains and falls back; it does not reset.
  - **Found while reading the check:** an ordinary client can still make the command processor wait forever. `WAIT_REG_EQ` on `RBBM_STATUS` and `WAIT_REG_MEM` on `COHER_STATUS_HOST` are allowed with any reference value and mask, so a batch can wait for a value that never comes. That blocks the desktop's present behind it.
  - **Design:**
    1. **Prevention (address check):** only the wait forms in use pass. `WAIT_REG_EQ` must be the kernel's own idle wait (`RBBM_STATUS`, value 0, mask a non-empty subset of `0x5F601000`), and `WAIT_REG_MEM` must be libxenos' cache-sync wait (function 3, `COHER_STATUS_HOST`, reference 0, mask `0x80000000`). Both end when the GPU is idle or the sync is done. Two new reject cases in `xenos-test reject` cover the old forms, 19 in all.
    2. **Detection:** the present timer already counts busy ticks. A hang is declared when the ring is not drained and the read pointer has not moved for 2 s (about 133 ticks; the longest batch so far takes under 2 ms). The 150 ms stall log line stays as an early report.
    3. **Containment, once per boot:** XenosGPU logs `GPU hang` with the ring pointers and status, halts the command processor (as unload does on a stalled GPU, tested in step 1.1), and restarts XenonPE's CPU refresh (`PlatformStartFB`, which only re-arms XenonPE's own timer). From then on `submit` returns `kIOReturnNotResponding` (`0xE00002ED`), and a fence wait that is not yet complete returns the same at once instead of timing out. Allocations still in flight stay reserved until the reboot, because the GPU may still hold them. Unload skips the drain and quiesce steps and does not start the CPU refresh twice.
    4. **Reporting:** a new client method `kXenosGPUStatus` (lost or running, frames, completed fence). `xenos-gpu status` and `xenos-test` print it, and XenosTestBench says "the GPU stopped after a hang; reboot to use it again" instead of an error code.
    5. **Test trigger:** a debug-client method `kXenosGPUDebugInjectHang` (root only, and only with the magic argument `0x48414E47`). It writes into the ring a `WAIT_REG_EQ` for an `RBBM_STATUS` value that never occurs, followed by a fence, and returns that fence's number. A command processor polling a register is the mildest stall there is; no 3D block is involved.
  - **Pass criteria (fixed before the hardware run):**
    1. Fresh boot, XenosGPU loaded by hand: the step 1.5 start line, markers and command processor PASS.
    2. No false alarm: `xenos-test run all --repeat 10` 60 of 60; `reject` 19 of 19 with the new wait cases refused (packet form); three `xenos-test stress 50` at once, 200 of 200 each; XenosTestBench Run all 6 of 6. No `GPU hang` line during any of it, nor in 10 minutes of normal desktop use.
    3. The hang test, last and with the owner present: `sudo xenos-gpu hang` makes XenosGPU log `GPU hang` within 2.5 s. `xenos-gpu wait` on the fence behind the hang returns `0xE00002ED` within 3 s of the injection, not after its 5 s timeout. `xenos-test run clear` is refused with `0xE00002ED`, and `xenos-gpu status` reports the GPU lost.
    4. After the hang: the desktop keeps updating on the CPU refresh (the owner moves the mouse and watches the clock). SSH answers, Ethernet md5 matches, `say` plays (glitches are expected under the CPU refresh, as in step 0.5), no panic.
    5. Unload after the hang logs the halted command processor and keeps the CPU refresh running; a second load declines. The owner then reboots to get the GPU back.
  - **Hardware run 1 (`2b1dcd7`, kext `05476d10`, fresh boot at 22:52, XenosGPU loaded by hand at 22:53:49):**
    1. Criterion 1 passed: the step 1.5 start line, the three markers and the command processor PASS on attempt 1.
    2. Criterion 2 passed: `run all --repeat 10` 60 of 60; `reject` 19 of 19 (the two new waits refused as packet form, detail `0x52` and `0x3C`); three `stress 50` at once, 200 of 200 each, in order; `mem test` and `mem exhaust` PASS; XenosTestBench Run all 6 of 6, then Repeat on 3D basics for 300 s, 5,706 runs without a failure. From 22:53:49 to 23:03:42 (39,471 frames, `busy_ticks` 0) no `GPU hang` line and no stall line. Ethernet 32 MiB md5 match in 5.6 s.
    3. Criterion 3 passed in function, **missed in timing by about 0.5 s**: `xenos-gpu hang confirm` at 23:03:54; the stall report at 23:03:55; `GPU hang: no progress for 2010 ms` with `rptr=0x0680 wptr=0x0687 RBBM_STATUS=0x80050110` at 23:03:57, then the command processor halted and the CPU refresh restarted. The wait for the fence behind the hang returned `0xE00002ED` after 3,030 ms (the criterion said within 3 s, the log line within 2.5 s). `xenos-test run clear` was refused with `0xE00002ED` and the message, and `status` reported the GPU lost. **Cause:** the hang time is counted as present-timer ticks times 15 ms, but while the ring is busy the ticks come about every 22 ms (134 ticks in about 3 s). Fix: measure the standstill with the CPU time base instead of counting ticks.
    4. Criterion 4, so far: after the hang WindowServer, Finder and Dock kept running, SSH answered, Ethernet 32 MiB md5 matched (12.7 s, slower under the CPU refresh), and `say` played 23:04:23–23:04:43 (a sentence that takes about 8 s took 20 s under the CPU refresh). No panic (today's only "panic" lines are XenonPE's boot messages). The owner saw the mouse and the clock keep working on the CPU refresh. The owner missed the first sentence; the replay at 23:07:49–23:07:59 the owner heard as choppy or not at all. That is step 0.5's known cause: `XenonPE::refreshFramebuffer` converts the whole screen with interrupts off on CPU 0, which starves the audio. So after a hang the desktop and the network keep working and the audio does not, until the reboot. Criterion 4 counts as passed with that known limit. **Follow-up (XenonPlatform, needs a stick change and a boot):** let `refreshFramebuffer` enable interrupts between rows (the fallback noted in `docs/gpu-dev-profile.md`), so the hang fallback also keeps the audio usable.
    5. Criterion 5 passed: unload at 23:05:04 logged `unload after a GPU hang: command processor halted, RBBM_STATUS 0x80010110; the CPU refresh keeps the display`; the load at 23:05:09 declined (`the GPU was already started in this boot`), and the desktop kept running.
  - **Timing fix (after run 1, kext `a60f11cc`):** the standstill is measured with the time base (50 MHz) from the first busy tick that sees the read pointer stand still; a drained ring restarts the measurement. The hang line now gives the measured time.
  - **Run 2 pass criteria (next fresh boot):** the step 1.5 start line; `xenos-test run all --repeat 10` 60 of 60, `reject` 19 of 19, XenosTestBench Run all 6 of 6, and 10 minutes without a `GPU hang` line; then `xenos-gpu hang confirm`: the wait returns `0xE00002ED` within 2.5 s of the injection and the hang line reports 2,000–2,100 ms; mouse and clock keep working, `say` heard; unload logs the halted command processor and a second load declines.
  - **Hardware run 2 (`1816806`, kext `a60f11cc`, fresh boot at 23:12, XenosGPU loaded by hand at 23:13:41; app `e68a51a` with the owner's icon, shown in the Dock):**
    1. Start line, markers and command processor PASS. `run all --repeat 10` 60 of 60, `reject` 19 of 19, XenosTestBench Run all 6 of 6 and Repeat 3D basics 300 s (5,721 runs, no failure). No `GPU hang` or stall line in this boot up to the test (23:13:41–23:23:31, 38,441 frames, `busy_ticks` 0). Ethernet 32 MiB md5 match in 6.1 s.
    2. The hang (`xenos-gpu hang confirm`): injected at 23:23:32 (log), stall report at :33, `GPU hang: no progress for 2012 ms` at :35, command processor halted, CPU refresh restarted. The wait returned `0xE00002ED` after 3,020 ms; `run clear` refused with the message; `status` lost. **The standstill is now measured exactly (2,012 ms), but the wait still took 3.0 s, so the 2.5 s criterion is missed again.** The extra second lies before the standstill clock starts: either the read pointer still moved for about a second after the injection, or the first busy ticks came late. `system.log` has whole seconds only, so this run cannot tell which.
    3. After the hang: WindowServer, Finder, Dock running, SSH answering, Ethernet md5 match (12.2 s under the CPU refresh), no panic. Audio not retested (known choppy under the CPU refresh, run 1). Unload at 23:24:45 logged `unload after a GPU hang: command processor halted`, and the load at 23:24:50 declined.
    4. **Owner's decision:** the owner saw the mouse and the clock keep working after the hang and accepted step 1.5 with the measured detection time of about 3 s from the injection (the 2.5 s criterion missed by about 0.5 s). **Step 1.5 is done.** Follow-ups, with the next changes that need a boot anyway: time-base stamps for the injection, the first busy tick and the last read-pointer change in the hang log line (to explain the extra second), and interrupts between rows in XenonPE's CPU refresh (audio after a hang).

- 2026-11-29, Claude: step 1.4b part 2 started (`XenosTestBench` history, comparison, group runs, two driver tests). User space only, no reboot.
  - **Design:**
    - **History:** the right column gets two tabs, Explanation and History. History lists the selected test's saved runs (date, seed, result, wrong pixels, `XenosGPU` md5, app commit), part 1's runs included. Selecting a run shows its saved picture, reference and difference. New runs also save their pixel mask in the plist. For older runs, the difference is computed from the picture and its reference.
    - **Comparison:** selecting two runs in the history shows the newer one large, the older one in the reference slot, and the difference marks every pixel where they differ. So a picture from an older driver can be compared with today's.
    - **Group runs:** Run with a group selected runs that group's tests one after the other. After Run all (or a group), the explanation tab shows a summary with each test's result.
    - **Two driver tests** in `libxenos/xenos_driver_tests.c`, also runnable as `xenos-test run reuse|clients`:
      - *Reused allocation* (catalog: Reusable surfaces): one allocation cleared three times in three colours, each checked. A second client then tries to submit with the first client's handle, and to draw into the first client's memory by its GPU address. The first client finally frees the allocation and tries its stale handle. Pass: the three clears right; the foreign handle and the stale handle fail with `kIOReturnNotFound`; the batch aimed at the other client's memory is refused by the address check (resolve target, vertex fetch or texture fetch) and that memory is unchanged.
      - *Several clients:* four clients (the app and three more connections) each submit a clear in their own colour, back to back without waiting. Pass: all four colours right, the fences in submission order, and after the three extra clients unmap their memory and close without freeing it, the heap is back at its start value within 2 s (the driver frees a closed client's memory once it is idle and unmapped; the app process stays alive). Separate processes are covered by `xenos-test stress` (1.4); the driver sees each connection as its own client.
    - *Shared drawable* moves to 4.4: XenosGPU has no memory shared between clients yet.
  - **Part 2 pass criteria (fixed before the hardware run):**
    1. `xenos-test run reuse` and `xenos-test run clients` pass, 10 times each.
    2. The History tab lists part 1's saved runs. The 22:18 textured triangle failure shows its picture with 276 red pixels in the difference.
    3. Comparing two clear runs with different seeds marks all 1,024 pixels; comparing two passing textured triangle runs marks none.
    4. Run all runs the 6 runnable tests one after the other and shows a summary of 6 of 6. Run with the Driver group selected runs its 3 tests.
    5. Repeat on the Driver group for 60 s: no failure. After quitting, `mem stats` is back at the start values.
    6. The owner tries the history and the comparison. Desktop presenting, no stall, Ethernet md5 match, `say` heard clearly.
  - **Results (same boot, XenosGPU `13fcba56`, no reboot):**
    1. Criterion 1 passed: `reuse` 10 of 10 and `clients` 10 of 10. In every run the foreign and the stale handle got `kIOReturnNotFound` (`0xe00002f0`), and the batch aimed at the other client's memory was refused with reason 9 (vertex fetch, the first reference the check meets), leaving that memory unchanged. The fences came back in submission order, and the closed clients' memory was free at once (they were idle and unmapped, so no zombie wait). `xenos-test run all` now runs 6 tests: 6 of 6. **Found on the way:** the first `reuse` build wrote one row past the 32 × 32 picture (band end 33), which overwrote the report's fence and batch fields; found by a debug build and fixed before any picture was trusted.
    2. Criterion 2 passed: the History tab lists part 1's runs. The 22:18 textured triangle failure shows its saved picture, 276 red pixels in the difference (computed from picture and reference, since part 1 saved no mask), and its first wrong pixel (4,4).
    3. Criterion 3 passed: clear seed 2 against clear seed 1, 1,024 of 1,024 pixels differ; two passing textured triangle runs (22:33 and 22:16, different app builds), 0 differ.
    4. Criterion 4 passed: Run all ran the 6 tests one after the other and showed the summary, 6 of 6. Run with the Driver group selected: 3 of 3.
    5. Criterion 5 passed: Repeat on the Driver group, 322 rounds and 966 runs in 60.2 s, no failure; each round opens and closes four extra clients. The heap was back at its start values after the app quit.
    6. Criterion 6 passed: the app built from `cacb4c0` (and `xenos-test` from the same commit, `run all` 6 of 6) was opened for the owner. 135,547 frames, `busy_ticks` 0, no stall line today, WindowServer, Finder and Dock running, Ethernet 32 MiB md5 match in 5.8 s, `say` played 22:37:34–22:37:41. The owner confirmed that the history and comparison work for them and the sentence was clear. **Step 1.4b is done.** New tests join the library as later steps port them (2.2, 2.5, 1.6).

- 2026-11-29, Claude: step 1.4b part 1 started (`XenosTestBench`). User space only, so no reboot is needed.
  - **Design:**
    - A Cocoa app in `XenosTestBench/`, built on the G5 with the 10.4 SDK by `XenosTestBench/make-app.sh`. No nib file: the window is built in code, so all of it stays text in git.
    - Library on the left: every test of the [test catalog](#xenostestbench-test-catalog). The runnable tests are Clear, Solid triangle, Textured triangle and the scissor driver test. The 30 not yet ported are greyed, with the step they arrive in.
    - Middle: the GPU's picture (32 × 32, magnified), the reference picture and a difference picture (red = wrong pixel, yellow = edge pixel where either colour is allowed). Pointing at a pixel shows its coordinates, observed and expected value.
    - Right: the explanation (what the GPU does, why a driver needs it, what a failure looks like), then seed, fence, words, time, mismatches and hash.
    - Run, Run all (one test after the other, so each picture can be seen), Repeat and a seed field. Repeat reruns the selected test, or a selected group's tests back to back, 10 times a second with a new seed each time. It saves only failures and stops at the first one, so the failure stays on screen.
    - Explanations and the catalog are in `XenosTestBench/Resources/Tests.plist`.
    - Every run is saved in `~/Library/Application Support/XenosTestBench/<test>/` as a PNG and a plist: date, seed, result, mismatches, hash, fence, words, time, the installed `XenosGPU` binary's md5 and the app's commit.
    - `libxenos`: each test's `verify` also fills a reference picture and a per-pixel mask, from the same rules that decide the pass. The scissor test's picture becomes the whole 64 × 64 target at half scale, so the untouched three quarters show as grey sentinel memory.
    - The history list, comparison view and group runs are part 2.
  - **Part 1 pass criteria (fixed before the hardware run):**
    1. `xenos-test run all --repeat 10 --seed 1`: 40 of 40, with the new scissor picture matching its reference.
    2. The app opens on the Xbox. The library shows the 4 runnable tests and the 30 catalog entries greyed with their step.
    3. Started with the default `XTBAutoRun all`, all 4 tests pass and 4 PNG and 4 plist files are saved. On the host, every saved PNG equals its reference PNG pixel for pixel, and clear, triangle and texture equal the `xenos-test --save` picture for the same seed.
    4. Repeat on the textured triangle for 60 s: no failure. After quitting, `mem stats` is back at the start values.
    5. Difference view: with the defaults `XTBTextureCacheInvalidate NO`, Repeat on the 3D basics group stops at a failure within 60 s, and the wrong pixels show red in the difference picture.
    6. The owner sees the window, runs and reruns tests, and reads the explanations. Desktop presenting, no stall, Ethernet md5 match, `say` heard clearly.
  - **Results (same boot as 1.4 run 2, XenosGPU `13fcba56`, no reboot):**
    1. Criterion 1 passed: 40 of 40, and the new scissor picture matches its reference. That confirms the 64 × 64 target is laid out as 32 × 32 tiles of 4 KiB, row by row.
    2. Criterion 2 passed: the window opens with `open` over SSH (and `screencapture` shows it). The library shows the 4 runnable tests and the 30 greyed entries with their steps.
    3. Criterion 3 passed: `XTBAutoRun all` ran 4 of 4 with the same hashes as `xenos-test`, and saved 4 PNG, 4 reference PNG and 4 plist files. On the host, each PNG equals its reference and the `xenos-test` picture pixel for pixel. **Found on the way:** the first triangle reference differed in 24 pixels (x + y = 31). The GPU leaves pixel centres exactly on the slanted edge uncovered: the top-left fill rule, because the slanted edge is a bottom-right edge. The pass rule already accepted both colours there; the reference now follows the rule (white for x ≥ 4, y ≥ 4, x + y ≤ 30), and the triangle's explanation teaches it.
    4. Criterion 4 passed: Repeat on the textured triangle, 381 runs in 60.1 s, no failure; the heap was back at its start values after the app quit. Repeat runs about 6 rounds a second, not 10: drawing the window takes the rest of each tick. Repeat now logs only failures and its summary.
    5. Criterion 5 passed: with `XTBTextureCacheInvalidate NO`, Repeat on 3D basics stopped in its first round. The textured triangle came out as the solid triangle's white, 276 pixels wrong, shown red in the difference picture, and the details name the texture cache as not invalidated. The default was deleted afterwards.
    6. Criterion 6 passed: 63,730 frames, `busy_ticks` 0, no stall line today, WindowServer, Finder and Dock running, Ethernet 32 MiB md5 match in 5.5 s. The app built from `ee04709` was opened for the owner and `say` played 22:20:20–22:20:27. The owner confirmed that the app works for them and the sentence was clear. **Part 1 is done.** Next for 1.4b: part 2 (history list, comparison view, group runs).

- 2026-11-29, Claude: step 1.4, hardware run 2 (`05dbd9c`, kext `13fcba56…`, fresh boot at about 21:58, XenosGPU loaded by hand at 22:03). The owner asked for the rerun because they were not in the room during run 1.
  - **Passed, against the run 2 criteria:**
    1. The step 1.4 start line; command processor and markers PASS; memory manager at `0x08210000`, 32,240 pages.
    2. `xenos-test run all --repeat 10 --seed 1` without a gap: 40 of 40, 0 mismatches. The same command with `XENOS_TCINV=0`: 7 of 40 fail (textured triangle shows the solid triangle's white, solid triangle shows the texture), and the run right after with the invalidate again 40 of 40. **The texture cache finding is fixed:** `TC_CNTL_STATUS = L2_INVALIDATE` after the `COHER_*` sync is what Xenos needs.
    3. `xenos-test reject`: 17 of 17 refused, each with the expected reason, packet index and detail returned by `kXenosGPULastRefusal` (for example the scanout resolve: reason 7, detail `0x1f800000`; the ring as a texture: reason 10, detail `0x08200000`). The clear afterwards passed.
    4. The saved pictures of clear, triangle, textured triangle and scissor look as expected; the scissor picture is byte-identical to run 1's.
    5. Three `xenos-test stress 50` (all four tests) at once: 200 of 200 each, 0 out of order, the fence never backwards; about 130 runs/s per process; average latency 0.7–1.1 ms, maximum 44 ms.
    6. `mem test` (as root, for its debug-client part) and `mem exhaust` PASS; after `mem leak` the heap was back at its start values within 2 s.
    7. 7,297 frames, 737 fences, `busy_ticks` 0, no stall line and no panic this boot. SSH, WindowServer, Finder and Dock running; Ethernet 32 MiB md5 match in 5.4 s; `say` played 22:04:47–22:04:58; the owner heard it clearly and saw the desktop intact. **Step 1.4 is done.**
- 2026-11-29, Claude: step 1.4, hardware run 1 (`5830d3d`, fresh boot at 19:11, XenosGPU loaded by hand at 19:26).
  - **Passed:**
    1. The step 1.4 start line, no `no command submission`.
    2. The first batches from an ordinary user process: clear, solid triangle and textured triangle with 0 mismatches. The scissor test wrote exactly 1,024 of 4,096 words, so the scissor bounds a resolve, as the check assumes.
    3. All 16 reject cases refused, with exactly the reasons the host test expects (in the kernel log). The clear afterwards passed.
    4. The saved pictures (clear with seeds 1 and 2, triangle, textured triangle, scissor target) look as expected.
    5. Three `xenos-test stress 100 clear scissor` at once: 600 of 600 passed, in order, the fence never backwards, sequences interleaved (last fences 890, 886, 893).
    6. `mem test` and `mem exhaust` PASS. After `mem leak` the zombie path freed the 3 blocks within a second.
    7. 31,933 frames, no stall, no panic. SSH, WindowServer, Finder, Dock and coreaudiod running; Ethernet 32 MiB md5 match in 5.9 s; `say` played 19:34:25–19:34:36.
  - **Found 1, texture cache:** when the solid and the textured triangle run back to back (about 1 ms apart, the same reused allocation address), the second samples the first one's texture. In 40 runs, 4 to 8 fail. With a 20 ms gap, so a present frame runs in between, 40 of 40 pass: the present's full-screen texture read evicts the cache. The `COHER_*` sync of ChatGPT and libxenon does not invalidate the texture cache, in any variant tried: bytes, 256-byte units, whole DRAM, actions `0x01000000` or `0x03000000`, status written first or last. Their tests never hit this because each one used fresh memory. Fix for run 2: the check allows `TC_CNTL_STATUS = L2_INVALIDATE` (register `0x0E00`, as freedreno's a2xx driver uses it) and `CACHE_FLUSH_AND_INV`; libxenos writes `TC_CNTL_STATUS` after every cache sync. `XENOS_TCINV=0` turns it off for the comparison.
  - **Found 2, refusal reasons:** Tiger returns no scalar outputs when a method returns an error, so a refused submit lost its reason. Fix: a new method `kXenosGPULastRefusal` returns the reason, packet index and detail of the client's last refused batch.
  - **Run 2 (next fresh boot) pass criteria:** criteria 1–7 above again. In addition, `xenos-test run all --repeat 10 --seed 1` without a gap: 40 of 40. And three `xenos-test stress 50` (all tests) at once: 200 of 200 each. `xenos-test reject`: 17 of 17 with the reason returned by `kXenosGPULastRefusal`. If the texture cache invalidate does not help, step 1.4 is still usable with the present as the eviction, and the cache becomes a research topic.

- 2026-11-29, Claude: step 1.4 built (`--strict` clean) and checked on the host; it needs a fresh boot for the hardware run.
  - **Submission** (`XenosGPU_Submit.cpp`): a client writes PM4 words into one of its allocations and calls submit (handle, offset, up to 4,096 words). Under the command gate, so all clients and the desktop present form one queue:
    1. XenosGPU copies the words once; the client cannot change them afterwards.
    2. It checks them.
    3. It waits for a drained ring.
    4. It writes: wait for idle, zero all fetch constants, the batch, wait for idle, the saved registers and the whole display state the present relies on (`initDisplayState`), and a fence.
    5. Every allocation the batch references stays allocated until that fence: a free returns busy before it.
  - **Address check** (`XenosCommandCheck.c`, plain C shared with the host tests). It is an allowlist of the packets and registers XenonCoreGraphics' tests use. Every GPU write must land in the caller's allocations:
    - resolve destination, pitch, height, format, and the scissor that bounds the resolve;
    - shader memory export refused (no `ALLOC` of export memory, no jumps, calls or loops in uploaded shaders);
    - `MEM_WRITE`, timestamp events, indirect buffers, microcode loads from memory and index DMA refused.

    Reads are checked by the declared fetch type. Known limit: a shader that reads a vertex constant as a texture (or the reverse) can read memory outside its allocations. Reads only; to close it, decode the fetch instructions of uploaded shaders (later step).
  - **Client exit:** a closed client's allocations become zombies. Nobody can reach them by handle, and the present timer frees them once their last batch has completed and IOKit has dropped every mapping. This closes the 1.3 limit (mappings outliving `IOServiceClose`).
  - **User side:**
    - `libxenos/`: `xenos_cmd` command builder, `xenos_tests` (ChatGPT's clear, solid triangle and textured triangle with their reference rules from `gpu/lab/`, plus a resolve scissor test), `xenos_client` (the type 1 client);
    - `tools/gpu/xenos-test` (run, reject, stress);
    - `tools/gpu/test-command-check.c` (host): the four tests pass the check, all 16 reject cases are refused for their reason, the display shaders pass, region edges hold. 31/31 on the host.
  - **Pass criteria (fixed before the run):**
    1. The load log shows the step 1.4 start line and no `no command submission`.
    2. `xenos-test run all` without sudo: clear, triangle and texture PASS with 0 mismatches. Scissor PASS (1,024 words cleared, 3,072 untouched in its 64 × 64 target); this confirms the check's assumption that the scissor bounds a resolve.
    3. `xenos-test reject`: all 16 refused with the expected reason and no fence; the clear afterwards passes; the kernel log has one line per refusal.
    4. `xenos-test run all --repeat 5 --seed 1 --save /tmp/xt`: all PASS; the PPMs viewed on the host look like ChatGPT's results.
    5. Three `xenos-test stress 50` at once: each 200 of 200 passed, 0 out of order, the fence never goes backwards, and the sequences interleave.
    6. 1.3 regressions: `mem test` and `mem exhaust` PASS; after `mem leak`, `mem stats` shows the start values within a second.
    7. Throughout: the desktop picture intact (the owner looks), frames rising, no stall line, no panic. SSH, WindowServer, Finder, Dock, Ethernet md5 and clean audio (`say`, the owner listens).

- 2026-11-29, Claude: by the owner's request, every one of ChatGPT's earlier GPU tests that draws something has an entry in the XenosTestBench library: 24 3D tests, 3 presentation, 3 driver and 3 2D tests. The new [test catalog](#xenostestbench-test-catalog) names each test's source in `gpu/lab/` (commit `32d83c4`, left out of `main`) and the plan step it arrives in. It also lists the tests left out and why: kernel start-up, Tiger's OpenGL stack, and WindowServer and platform experiments. Plan only. The tests are ported with 1.4b, 2.2, 1.6 and 2.5, because user programs cannot submit GPU commands before step 1.4.

- 2026-11-26, Claude: by the owner's request, the test window (1.4b) became a test library app. It lists every 2D and 3D test, runs or reruns any of them, keeps the history of past runs with their pictures and driver versions, and explains for each test what it checks and why a driver needs it. It is built in two parts. Plan only.

- 2026-11-26, Claude: the owner asked to see the 2D and 3D tests while they run. Added step 1.4b, a test window (`XenosTestBench`), after 1.4's command submission. Phase 2's visual tests (2.2 and 2.5) run in it too, and each result is saved as a PNG and compared with a reference. Plan only; nothing built yet.

- 2026-11-26, Claude: **step 1.3 done** on a fresh boot (`gpudev`, XenosGPU loaded by hand at 08:25), all six pass criteria met:
  1. Load log: `GPU memory manager: 0x08210000, 32240 pages (125 MiB)`.
  2. `mem stats` without sudo: heap and free 128,960 KiB, 0 allocations, largest 128,960 KiB. The debug client refused non-root (`0xe00002e2`).
  3. `sudo mem test`: PASS, 0 failures. The six blocks went to `0x08210000`–`0x09324000` without overlap; 17,488 KiB were zeroed, written and read back from the CPU in 2.26 s (uncached); GPU writes landed at the first and last word of every block. Free while mapped returned `kIOReturnBusy` (`0xe00002d5`); after unmapping, every free succeeded; reused pages came back zeroed; counters returned to their start values.
  4. `mem leak` held 3 blocks (6 MiB, mapped) and exited; the log shows `client closed holding 3 allocations; freed`; `mem stats` showed the start values.
  5. `mem exhaust`: 125 × 1 MiB in 1.32 s, then `kIOReturnNoMemory`; 1,024 pages, then `kIOReturnNoResources`; counters back.
  6. Frames rose (2,162 → 8,015), `fence 100` 100/100, 112 fences in total, no panic; SSH, WindowServer, Finder, Dock and coreaudiod running; a 32 MiB Ethernet transfer matched its md5 (5.5 s); the owner heard the spoken test sentence clean and complete.
  - **Known limit for 1.4:** a client that calls `IOServiceClose` while it still has blocks mapped gets them freed at close, but its mappings last until IOKit tears them down. Step 1.4 should check that the pages cannot be handed out again before then.
  - Next: step 1.4, command submission with an address check.

- 2026-11-26, Claude: step 1.3 built (`--strict` clean), not yet run on hardware; it needs a fresh boot because `XenosGPU` starts the GPU once per boot.
  - **Design:** `XenosGPU_Memory.cpp` manages the GPU heap from `XenosGPUHeapBase + 64 KiB` (the first 64 KiB stay `XenosGPU`'s own: ring, marker, vertices, fences, boot mark) to its end, 125 MiB, in 4 KiB pages: a bitmap, first fit, at most 1,024 allocations. Each allocation is zeroed (uncached word loop, no `bzero`), has a handle, a GPU address and an owner, and is described by its own `IODeviceMemory`.
  - **Interface:** a new client type 1 (`XenosGPUClient`, `XenosGPUProtocol.h`) for any process: allocate (size, flags 0 → handle, GPU address, size), free, heap statistics; `IOConnectMapMemory` with the handle as the memory type maps it uncached. Type 0 stays the root-only debug client, which gains method 6, a `CP_MEM_WRITE` to an address inside the managed heap.
  - **Safety:** a free is refused (`kIOReturnBusy`) while the owner still has the block mapped, so no process keeps a mapping of pages handed to another. Closing or exiting frees everything the client holds.
  - **Pass criteria (fixed before the run):**
    1. The load log shows `GPU memory manager: 0x08210000, 32240 pages (125 MiB)`.
    2. `xenos-gpu mem stats` without sudo: heap and free 128,960 KiB, 0 allocations, largest free 128,960 KiB.
    3. `sudo xenos-gpu mem test`: PASS, 0 failures. It covers 6 sizes from 1 byte to 16 MiB, map sizes, no overlap, zeroed pages, CPU pattern write and read-back, GPU writes at the first and last word followed by a fence, refused GPU writes outside the heap or unaligned, ownership, bad handles and sizes, free while mapped refused, unmap and free, double free refused, reused pages zeroed again, and counters back at their start values.
    4. `xenos-gpu mem leak`, then `mem stats`: start values; the log shows `client closed holding 3 allocations; freed`.
    5. `xenos-gpu mem exhaust`: PASS (125 blocks of 1 MiB fill the heap; 1,024 handles fill the table; counters back).
    6. Throughout: frames still rising, `fence 100` 100/100, no panic, SSH, WindowServer, Finder and Dock, Ethernet, and clean audio.

- 2026-11-26, Claude: step 1.2 done as 1.2a. The unload with the debug client was clean: 14,750 frames, quiesced, `RBBM_STATUS` `0x00040110` before and after the halt, CPU refresh back, kext gone, no panic. **1.2b (GPU interrupt routing) is deferred** with the owner's agreement; fences by polling are enough for now. Next: step 1.3, the GPU memory manager.
- 2026-11-26, Claude: step 1.2b, safe part (no handler registered, no routing changed).
  - **Interrupt status:** `CP_INT_CNTL`, `CP_INT_STATUS` and `RBBM_INT_CNTL` read 0. `RBBM_INT_STATUS` read `0x00080001`: GUI idle (bit 19) and **`RDERR` (bit 0, register read error)**; `MASTER_INT_SIGNAL` read 1 (RBBM).
  - **The read error:** `RBBM_READ_ERROR` read `0x400087E4`. The read error came from reading `0x87E4`, which `XenosGPU`'s register dump did at every load; libxenon only writes it. After acknowledging bit 0 it stayed clear, also through a VBlank scan. `0x87E4` is removed from the dump and from the reset snapshot (built, not yet loaded).
  - **GUI idle** re-asserts immediately after an acknowledgement (the GPU idles between frames), so `MASTER_INT_SIGNAL` stays 1 with `RBBM_INT_CNTL` 0.
  - **Open:** whether that, or the read error XeLL or XenonCoreGraphics left behind, is what held vector `0x58` toward PIR 2 in SMP stage 1a; and which register picks the target thread. Both need documentation or experiments that can freeze the console. Proposal: defer 1.2b (fences by polling work) and continue with 1.3.
- 2026-11-26, Claude: step 1.2a on a fresh `gpudev` boot.
  - **The pieces:** `XenosGPU` has a root-only debug client (`XenosGPUDebugClient`, protocol in `XenosGPU/src/XenosGPUDebugProtocol.h`) and a fence page at heap `+0xB000`, mapped read-only and uncached into the client. Fences are a `CP_MEM_WRITE` of an increasing sequence under the work loop's command gate. The GPU interrupt is registered only on request. The test tool is `tools/gpu/xenos-gpu` (`read`, `regs`, `write`, `fence`, `stats`, `vblank`, `irq`; built on the G5 with the 10.4 SDK and `-std=c99`, installed as `~/xenos-gpu` on the Xbox). The kernel imports pass `--strict`: `IODeviceMemory::withRange` for the fence page and the time base for timing, instead of three imports outside the `main6` set.
  - **Results:**
    - presentation as in 1.1;
    - non-root open refused (`0xE00002C2`); a write to `RBBM_SOFT_RESET` refused (`0xE00002E2`);
    - `read 0x1740` returned `0x00040110`;
    - **105 of 105 fences completed**, the mapped page showing each sequence; the GPU had finished each before the wait began, so the latency is the system call.
  - **VBlank:** `xenos-gpu vblank` sampled 21 display registers about 4,060 times in 1 s. **`0x6534` bit 12 toggles 120 times per second (60 Hz VBlank status)**, `0x6544` bit 4 likewise, `0x6530` is the current scanline (wraps 60 times per second; `0x652C` = `0x438` = 1080). No frame counter among the candidates.
  - **Not yet tested:** unloading with the debug client's gate and fence page. `XenosGPU` stays loaded for 1.2b.
- 2026-11-26 07:48–07:59, Claude: **step 1.1 done.** Confirmation run with `c89ef99` after a fresh boot (`gpudev`):
  - **Session:** `XenosGPU` presented from about 07:48:35 to 07:58:56 (**10 min 21 s, 41,452 frames**, no stall; markers, the page-crossing marker and the CP start passed on attempt 1).
  - **Ethernet while loaded:** the 10 MiB file, size checked on the Xbox, matched both ways: 2.35 s up and 1.49 s down, against 7.0 s and 3.5 s with the CPU refresh.
  - **Audio:** `say` at 07:48:37; the owner heard it clean and complete.
  - **Unload and reload:** the unload quiesced (marker ok, `RBBM_STATUS` `0x00040110` before and after the halt) and restarted the CPU refresh. A second load declined.
  - **System:** desktop up, no panic.
  - **Next:** step 1.2, the debug client, the fence page and the GPU interrupt. These are user clients of the loaded `XenosGPU`; the client programs can be restarted without a reboot, changes to `XenosGPU` itself cannot.
- 2026-11-26 07:30–07:41, Claude: step 1.1 run with `c89ef99` after a fresh boot (`gpudev`).
  - **Session:** `XenosGPU` loaded at about 07:30:58 (both markers and the page-crossing marker passed, CPU refresh stopped) and was unloaded at about 07:40:12, about **9 min 14 s**, with **36,561 frames** (about 66 per second) and no stall (`system.log` stall count unchanged). Idle CPU 87–90% free.
  - **Audio:** `say` at 07:31:05 while `XenosGPU` presented; **the owner heard it clean.** The GPU presentation removes the glitches the CPU refresh causes.
  - **Unload:** quiesce marker ok, `RBBM_STATUS` `0x00040110` before and after the halt, CPU refresh restarted.
  - **Second load:** declined ("the GPU was already started in this boot"); the desktop stayed on the CPU refresh, no panic.
  - **Ethernet:** the check during the session is invalid. The scratchpad test file had been cleared, so both checksums were of empty data. Repeated after the unload with a new 10 MiB file, it matched both ways.
  - **Open for the next boot:** a session of at least 10 minutes with an Ethernet round trip while `XenosGPU` is loaded. Then step 1.1 is done.
- 2026-11-26, Claude: **decision with the owner: `XenosGPU` starts the GPU once per boot.**
  - **The guard:** the first start in a boot writes a mark (magic `XGPU` plus the time base) at heap offset `0xF000`, and a later load in the same boot declines before touching the GPU. A power-off clears the RAM; after a restart the time base starts again near zero. `XenosGPUAllowRestart` overrides it.
  - **Tested on the stalled GPU:** the first load failed at the 3D reset as expected and wrote the mark; the second declined ("the GPU was already started in this boot"). The desktop stayed up, no panic.
  - **Plan changes:** step 1.1's pass criterion is now one long session with clean audio, a clean unload and a declining second load. The plan's restart table, phase 1 and step 1.5 are updated.
- 2026-11-26, Claude: step 1.1, two more tests after fresh boots.
  - **Quiesce at unload** (`78abf83`): session 0 ran 1,462 frames. The stop marker arrived and the GPU was idle before and after the halt (`RBBM_STATUS` `0x00040110`), yet session 1 stalled at frame 72 (`rptr=0x081F`). A clean, idle stop is not enough.
  - **XeLL's values** of the registers libxenon's `Xe_pInit1` writes, unchanged between sessions: `0x01A8` = 0, `0x0E6C` = `0x00F00F0C` (libxenon `0xC0F0000`), `0x3300` = `0x3A22`, `0x3400` = `0x40400`, `0x340C` = 0 (libxenon `0x1003F1F`), `0x00F4` = `0x1E`.
  - **Forced 3D reset with snapshot and restore** of 23 configuration registers (`XenosGPUForceReset`, now opt-in): on a fresh GPU the reset changed **none** of them, and the GPU still stalled at frame 74.
  - **Conclusion so far:** the libxenon 3D reset, like a completed session plus a CP reset, leaves the GPU in a state no readable configuration register shows, and from that state the next roughly 72 resolves complete and then the pipeline stalls. Only XeLL's initialization at boot gives a GPU that runs indefinitely. XenonCoreGraphics also started only once per boot. Hypothesis: a counter or credit between the CP and the render back end that a partial reset leaves mismatched.
  - **Open:** a reset that resets the CP and the 3D blocks in one write (`0x1 | 0x8064 | 0x11800`), or XeLL's own GPU and EDRAM initialization; both risk a console hang.
- 2026-11-26 00:05, Claude: stopped for the day at the owner's request; the Xbox was shut down over SSH. **Where to continue:**
  1. Boot `gpudev` (the stick's default).
  2. `tools/host/gpu-dev.sh XenosGPU load --wait 20`, then `unload`. The installed build `78abf83` quiesces before halting the CP; check the "quiesce:" and "command processor halted, RBBM_STATUS" lines.
  3. Load and unload again; the 20 cycles are the pass criterion.

  If the second session still stalls at about frame 72, compare XenonCoreGraphics' start at boot with ours step by step. Every GPU stall needs a reboot (the owner has to start XeLL), so test only with the owner present. While `XenosGPU` is not loaded, `gpudev` redraws through the CPU, the desktop is slow and audio glitchy; `main6` is the profile for normal use.
- 2026-11-25/26, Claude: step 1.1, register comparison and two follow-up tests.
  - **Diagnostics:** `XenosGPU` dumps 109 GPU registers at every load (named a2xx CP, RBBM and MH registers, plus those XeLL and libxenon set; no data ports). A page-crossing check pads the ring with NOPs to dword `0x420` and checks a marker there.
  - **Session 0 vs session 1 after a fresh boot:** the page-crossing marker passed in both, and session 1 still stalled at frame 72 (now at `rptr=0x081F`, because of the padding). **So the stall is count-based (about 72 resolves), not tied to the ring position.**
  - **Register differences** at load, session 0 (XeLL's state) against session 1:
    - `CP_RB_BASE`/`CP_RB_CNTL` (`0x00020309`, with rptr write-back) and scratch write-back (`0x0770` = `0x20037`, `0x0774` = `0x01B7B000`), which were ours during session 0 too, so not the cause;
    - **`CP_ME_PS_EVENT_ADDR`/`DATA`** (`0x1818`/`0x181C`): `0x01B7C002`/`0x6D` from XeLL, 0 after a session;
    - `SQ_INST_STORE_MANAGMENT` (`0x3408`) `0x10800` against `0x180`;
    - status registers (`CP_CSQ_*_STAT`, `CP_MEQ_STAT`, `CP_STAT`).
  - **PS event test:** setting `CP_ME_PS_EVENT_ADDR` to a heap scratch word at start did not stick (0 again at unload, scratch untouched), and the next load found the GPU busy (`RBBM_STATUS` `0x80050110`: `GUI_ACTIVE`, `CP_NRT`, `MH`), so the start aborted in the 3D reset. Now opt-in only (`XenosGPUPsEvent`).
  - **New lead:** the stop halts the CP as soon as the ring is read (`rptr` = `wptr`), while the last resolve can still be running. Next build quiesces first (`CP_WAIT_FOR_IDLE`, a marker, then waits for `GUI_ACTIVE` to clear) and logs `RBBM_STATUS` after the halt.
- 2026-11-25, Claude: step 1.1, libxenon init registers.
  - **What I tried:** after a fresh boot, `XenosGPU` wrote libxenon's `Xe_pSetup`/`Xe_pResetCP`/`Xe_pMasterInit` registers on every start.
  - **Result:** session 0 passed (1,447 frames in 20 s); session 1 stalled after 71 frames again (`rptr=0x0410`). **These registers are not the cause.**
  - **What XeLL leaves at boot** (read before writing): `0x3214` = 3, `0x3294` = 1, `0x3408` = `0x10800`, `0x07D4` = 0, `0x2054` = `0x2154` = `0xFF00`, `0x3C10` = 0, `0x3C40` = `0x1A`, `0x3C4C` = 0, `0x87E4` = 0. XeLL does not use libxenon's `Xe_Init` values. `0x3408` is `SQ_INST_STORE_MANAGMENT`, which `XenosGPU`'s display state sets to `0x180`.
  - **Change:** the writes are now opt-in (`XenosGPULibxenonInit`).
  - **Clear so far:** the first session after boot always works (4,127 and 1,447 frames). Every session after a `XenosGPU` stop and start stalls at frame 71.
  - **Next:** dump a set of GPU registers that is safe to read (no FIFO or data-port registers) at the start of session 0 and session 1, and compare them, instead of guessing.
- 2026-11-25, Claude: step 1.1, build `560c59e` (3D block reset only on a busy pipeline), after a fresh boot.
  - **First session: pass.** The reset was skipped (`RBBM_STATUS` `0x00040110`), both markers passed, **4,127 frames in 62 s** (about 66 per second) with no busy tick, and the unload drained the ring, halted the CP and restarted the CPU refresh. **The libxenon 3D reset without libxenon's `Xe_pInit1` register set was what made every run since 23:01 stall at frame 73.**
  - **Second session (cycle 1 of 20): fail.** It stalled after 71 frames (`rptr=0x0410`, `RBBM_STATUS=0xF3250110`), although the pipeline was idle at start and no 3D reset ran. This matches the first build's reload failure at 22:48. So after one complete session, the next stalls at about frame 71.
  - **Next candidate:** libxenon's `Xe_pSetup`, `Xe_pResetCP` and `Xe_pMasterInit`, which XeLL runs at boot, write registers neither XenonCoreGraphics nor `XenosGPU` writes:
    - around the CP: `0x07D0` = `0xFFFF`, `0x07F0` = 0, `0x0774` = 0, `0x0770` = 0, `0x3214` = 7, `0x3294` = 1, `0x3408` = `0x800`, `0x07EC` = `0x1A`;
    - after the CP start: `0x07D4` = 0 then 1, `0x2054` = `0x1E`, `0x2154` = `0x1E`, the EDRAM `0x3C10` = `0xD`, `0x3C40` = `0x17` with `0x3C48`/`0x3C4C`, then `0x3C40` = `0x1017` and `0x87E4` = `0x17`.

    If the CP reset clears some of them, a first session still has XeLL's values and a second does not. Next build: the same writes on every start.
- 2026-11-25, Claude: step 1.1, GUI restart test.
  - **Result:** fresh boot, `xbox-gui.sh restart` (desktop after 20.8 s), then `XenosGPU` for 60 s: stall after 73 frames again (`rptr=0x0428`). The GUI restart is not the difference.
  - **New lead:** the only long run (22:47) was the first build, which reset only the CP. Every build since 23:01 resets the 3D blocks at start (libxenon values) **without** libxenon's following `Xe_pInit1` register set (`0x01A8` = 0, `0x0E6C` = `0xC0F0000`, `0x3400` = `0x40401` then `0x40400`, `0x3300` = `0x3A22`, `0x340C` = `0x1003F1F`, `0x00F4` = `0x1E`). Every one of those runs stalled at frame 71–73, even on a fresh boot.
  - **Next build:** the 3D reset runs only when `RBBM_STATUS` shows `GUI_ACTIVE` at start, so an idle GPU starts exactly as in the 22:47 run. If that runs long, the recovery path must add the `Xe_pInit1` registers after the reset.
  - **Still unexplained:** the reload failure of the first build (cycle 1, 71 frames).
- 2026-11-25, Claude: step 1.1, two more tests (`520626e`), each after a shutdown and restart by the owner.
  - **Ring in the GPU heap:** `XenosGPU` takes its ring, marker and vertex buffers from the heap at `0x08200000` (uncached; `XenosGPUTigerMemory` selects the old Tiger allocations). Both markers passed, then the GPU **stalled after 73 frames again**, at the same `rptr=0x0428` and `RBBM_STATUS=0xEAA50110`. The ring's physical address is not the cause.
  - **50 ms presentation** (`XenosGPUSlowPresent`): stall after 71 frames (about 3.5 s, `rptr=0x0410`, the resolve of frame 71). **The stall is count-based**, about 71–73 frames at any rate.
  - **Interrupts are not involved:** `CP_INT_CNTL` and `RBBM_INT_CNTL` were 0 at start and at the stall, and the only pending source was `RBBM_INT_STATUS` `0x00080000` (GUI idle) with `MASTER_INT_SIGNAL` 1.
  - **The one success** (2,089 frames at 22:47) came 16 minutes after boot and 6 minutes after a GUI restart (`xbox-gui.sh` at 22:41). All failures were on a fresh boot without a GUI restart, or a reload right after a session. XenonCoreGraphics, with the same per-frame commands, runs for hours from boot.
  - **Next experiment:** fresh boot, `xbox-gui.sh restart`, then `XenosGPU` for 60 s.
  - **Other candidates:** differences between XenonCoreGraphics' start at boot and a runtime start: the 1 s delay before its first frame, the `IOCFPlugInTypes` plug-in and the GLD that are absent on `gpudev`, and the display state WindowServer sets at its first start.
- 2026-11-25, Claude: step 1.1, after the owner's power cycle (`gpudev` booted at 23:00).
  - **libxenon 3D reset:** `XenosGPU` now resets the 3D blocks the way libxenon's `Xe_pReset` does (`RBBM_SOFT_RESET` = `0x8064`, then 0, then `0x11800`, then 0, repeated until `RBBM_STATUS` bit 31 is clear, at most 100 rounds), then resets the CP as before. It does not hang the console.
  - **Load on a fresh, idle GPU** (`RBBM_STATUS` `0x00040110`): the reset finished in 1 round, `0x00E0` read `0x10`, both markers passed. The GPU **stalled after 73 frames** (about 1.1 s; ring not drained at unload).
  - **Next load on the stalled GPU:** the reset cleared some bits (`0xEAA50110` → `0xE0250110`) but not `GUI_ACTIVE`, `RB_CNTX`, `MH` or `CP_NRT`, even after 100 rounds on each of 3 attempts. **A stalled GPU is not recoverable by software we know of; only a reboot clears it.**
  - **Where it stalls:** `rptr=0x0428`, `wptr=0x042A`, inside the resolve of frame 73, just past the ring's first 4 KiB (`0x400` dwords). The earlier failure stopped at about `0x412`. ChatGPT's tracker also records a ring stall at `0x03DF`.
  - **Leading hypothesis:** XenonCoreGraphics, which ran stably for hours, always gets its ring at `0x01780000` (Tiger's bank 0, below 32 MiB; `system.log` of every `main6` boot). `XenosGPU`, loaded at runtime, got rings at `0x1AA78000`–`0x1BA38000` (bank 1). OpenBIOS limits bank 0 with the comment "This reduces freezes, but they still may occur".
  - **Next experiment:** put the ring and vertex buffers into the GPU heap at `0x08200000` (low memory outside Tiger), on a fresh boot. Alternatively, present every 50 ms instead of 15 ms, to tell a time-based stall from a ring-position one.
  - **Also new:** a stall log line, with ring pointers, `RBBM_STATUS`, `CP_ME_STATUS` and `CP_STAT` after 150 ms without progress.
- 2026-11-25, Claude: step 1.1, full reset test: **console hang.**
  - **What I tried:** `XenosGPU` changed to reset every RBBM block at start and stop: halt the CP, `RBBM_SOFT_RESET` (`0x00F0`) = `0xFFFFFFFF`, `IOSleep(30)`, then 0, logging `RBBM_STATUS` and the display surface before and after.
  - **Result:** it was loaded once, on the GPU still hung from the earlier cycles. The Xbox stopped answering during the load, before any log line reached the host: no ping, "No route to host". The owner saw a frozen or black screen, not the panic screen, so it was a hard hang (a CPU access to the GPU or bus that never completes), not a kernel panic. The Xbox needed a power cycle and XeLL.
  - **Code:** that version is not committed; the branch keeps the CP-only reset of `da34871`.
  - **New rule:** never write all ones to `RBBM_SOFT_RESET`.
  - **Next:** find the Xenos bit layout of `RBBM_SOFT_RESET`. Then reset only the blocks `RBBM_STATUS` shows busy (`RB`, `SQ`, `PA`, `SC`, `SX`, `VGT`), not the memory hub or bus interface, and try it first on a freshly booted, idle GPU.
- 2026-11-25, Claude: step 1.1 in progress, stopped here.
  - **The driver:** `XenosGPU` (`da34871`, hand-loaded, `--strict` imports pass) uses XenonCoreGraphics' ring start-up, firmware load and display state. It stops XenonPE's CPU refresh and presents the desktop with the GPU every 15 ms.
  - **First load: pass.** Both `MEM_WRITE` markers passed, the CP started on attempt 1, 2,089 frames in 32 s (about 65 per second) with no busy tick. At unload the ring was drained, the CP halted and the CPU refresh restarted. Idle CPU was 88% free, against 72% with the CPU refresh.
  - **Second load: fail.** The GPU stopped completing frames after 71 frames (about 1 s; 170 ticks waited, ring not drained at unload).
  - **Every load after that:** the micro-engine init and the first marker pass, but the marker after the display state never arrives, on all 3 attempts. `RBBM_STATUS` stays busy, for example `0xF3250110`: `GUI_ACTIVE`, `RB`, `SQ`, `PA`, `SC`, `SX`, `CP_NRT` and `MH_BUSY`. 0 of 20 cycles passed.
  - **Diagnosis:** the start-up reset (`RBBM_SOFT_RESET` = 1) resets only the CP. The 3D blocks stay hung, so the display state's `CP_WAIT_REG_EQ` on `RBBM_STATUS` never completes. XenonCoreGraphics only ever started once per boot.
  - **State:** no panic; the desktop stays up on the CPU refresh.
  - **Next:** a full soft reset (kgsl does `RBBM_SOFT_RESET` = `0xFFFFFFFF`, 30 ms, then 0 on Adreno 2xx), with `RBBM_STATUS` logged before and after and the display surface address rewritten afterwards. Then also a full reset at unload, and the 20 cycles again. Whether the full reset touches the display is not known yet.
- 2026-11-25, Claude: step 0.6 done; phase 0 is complete.
  - **The script:** `tools/host/gpu-dev.sh KEXT [build|install|load|unload|cycle|log]`.
    - It syncs the tree to the G5, builds and checks the kernel imports.
    - Any `___` compiler helper fails the check: the Tiger kernel exports none of `__udivdi3`, `__divdi3`, `__umoddi3`, the 64-bit shifts or the float conversions.
    - Imports outside `tools/gpu/main6-boot-imports.txt` (1,419 symbols, the union of the `main6` boot kexts) are listed, and are fatal with `--strict`.
    - It installs in `/Library/OSX360Dev`, can set personality keys for one load (`--key`, the plist is restored afterwards), loads, waits, unloads (with `--gui-down` around the unload), and shows the kext's kernel log lines since that load.
  - **Tested with `XenosGPUProbe` on `gpudev`:**
    - full cycle in 12.8 s;
    - `build --strict` exits 1 on the probe's three non-`main6` imports;
    - a cycle with `--key XenosGPUProbeStopRefresh --gui-down` paused and resumed the refresh, restored the plist, and brought the desktop back (19.8 s on `gpudev`).
  - **Also seen:** on `gpudev` only XenonFramebufferTest is attached to the GPU next to the probe.
  - **Next:** step 1.1, `XenosGPU` load and unload with GPU presentation.
- 2026-11-25, Claude: `gpudev` audio.
  - **Result:** the owner heard the boot check glitchy. A `say` with XenonPE's CPU refresh paused (new probe switch `XenosGPUProbeStopRefresh`) was clean; one with it running was glitchy.
  - **Cause:** `refreshFramebuffer` keeps interrupts off on CPU 0 while it converts the whole screen, every 500 ms.
  - **Fix:** step 1.1 now requires `XenosGPU` to present the desktop with the GPU and stop the CPU refresh, with a clean `say` as a pass criterion. Fallback: make `refreshFramebuffer` enable interrupts between rows with the next XenonPlatform change that needs a boot.
- 2026-11-25, Claude: step 0.5 done. `gpudev` booted at 22:31 as the stick's default.
  - **Checks:**
    - seven Xenon kexts, 6 CPUs registered and 1 running, desktop up (very slow, as expected), no panic;
    - XenonPE logged the heap, the armed panic screen (with the kernel's font) and the `0x58` dispatch;
    - 10 MiB Ethernet round trip OK;
    - the panic screen test drew readable, correctly oriented text, confirmed by the owner, and the desktop came back.
  - **Costs:** the CPU refresh takes about 24% system time when idle and slows SSH transfers. Phase 1 removes it.
  - **RAM:** RAM does not survive a shutdown (the probe's pattern was gone).
  - **Still open:** the audio check by ear; the deliberate panic test (optional).
  - **Next:** step 0.6, the development loop script.
- 2026-11-25, Claude: `gpudev` staged as the stick's default (13 entries, backup `kboot.conf.before-gpudev.bak` with `default=main6`; only the four expected files changed). The Xbox was shut down over SSH at the owner's request; the owner boots it. Next: the boot test in `docs/gpu-dev-profile.md`. If `gpudev` does not come up, set `default=main6` on the stick from a PC.
- 2026-11-25, Claude: step 0.5 in progress: `gpudev` is built, not staged and not booted. Details, checksums and the boot test in `docs/gpu-dev-profile.md`.
  - **XenonPlatform**, three features, each off unless its personality key is set:
    - `XenonPanicScreen`: the panic text on screen with the kernel's own font, plus a record at `0x08100000`; test functions without a panic.
    - `XenonGPUInterrupt`: dispatch of vector `0x58` instead of the panic, and silencing at the GPU if nobody handles it.
    - `XenonGPUHeap`: publishes 126 MiB at `0x08200000`.
  - **Imports:** the same kernel imports as the tested XenonPlatform. A first version imported `IODelay` and `IOSleep`; both were removed. Tiger's offline link check accepts it.
  - **Packing:** `XGDV.MKE` = `XMN6.MKE` without XenonCoreGraphics, with XenonFramebufferTest's plist minus `IOGLBundleName` and `IOCFPlugInTypes`, and the new XenonPlatform; the other six kexts are byte-identical. It was made with the new `tools/host/mkext_edit.py`. `GPUDEV.ELF` differs from `WINOVR.ELF` only in the mkext name.
  - **Probe:** `XenosGPUProbe` got the two test switches, and its RAM test moved to the heap range. Its pattern written at 22:04:45 was fully intact at 22:25:12.
  - **Next:** stage on the stick and boot with the owner present.
- 2026-11-25, Claude: step 0.4 done (analysis only, no hardware change), details in `docs/gpu-panic-and-interrupts.md`.
  - **Panic path in the 10.4.11 kernel:** `Debugger` packs the panic text (up to 2,040 bytes) and calls `PESavePanicInfo`, which calls the platform expert's virtual `savePanicInfo`. In XenonPE (an `IODTPlatformExpert`) that ends in NVRAM code that returns 0, so the text is lost today.
  - **If a hook returns a length:** the kernel stops the other CPUs, draws the panic dialog, and hangs in `IOPlatformExpert::haltRestart(kPEHangCPU)` (`b .`), with no reboot.
  - **Plan:** `XenonPE::savePanicInfo` draws the text with a built-in public-domain font into both framebuffers, for a photo, and copies it to the unused RAM at `0x08100000`.
  - **GPU interrupt:** CPU vector `0x58`, not routed through the PCI bridge. `XenonInterruptController` panics on purpose if thread 0 takes it. The GPU already raises it on another thread, as seen in SMP stage 1a. `CP_INT_CNTL` provides ring, software and error interrupts.
  - **New rule:** no GPU interrupt source may be enabled before the `gpudev` boot routes `0x58`.
- 2026-11-25, Claude: correction from the owner. After every restart the Xbox starts the Aurora dashboard, and the owner has to start XeLL by hand. The reboots during step 0.2 ("no owner needed") came back only because the owner did that. A reboot (R3) is therefore never unattended; only R0–R2 are. The restart cost table, the rules, step 0.4 (panic text instead of an automatic reboot) and the risks are updated. The owner heard the step 0.3 `say` check clearly.
- 2026-11-25, Claude: step 0.3 done, details in `docs/gpu-memory-map.md`.
  - **Probe:** `XenosGPUProbe` (new, hand-loaded from `/Library/OSX360Dev`, not in the package) matches the Xenos PCI device in its own category.
  - **Runtime loading works:** `kextload` succeeded with the desktop up, and the probe attached next to XenonFramebufferTest, XenosController and XenosDisplayAccelerator. `kextunload` succeeded with the desktop up and with the GUI down (`xbox-gui.sh stop`), and it loaded again afterwards. The first build failed to load on `___udivdi3` even though `kextload -n -t` accepted it, so 64-bit division in kernel code is now in the rules.
  - **Contiguous memory:** 16 MiB passed on all five loads, 32, 64 and 128 MiB always failed. Tiger has only 272 MiB of RAM (OpenBIOS gives it `0x00000000`–`0x01FFFFFF` and `0x10000000`–`0x1EFFFFFF`), with 37–53 MiB free.
  - **Unused RAM:** the device tree marks `0x08100000`–`0x0FFFFFFF` (127 MiB) available, and Tiger does not manage it. A pattern written to every 256th byte (520,192 words, 88 ms) read back with 0 mismatches, again at unload 2.5 minutes later (across a WindowServer restart and an Ethernet transfer), and was fully intact at the next load. This is the planned GPU heap, without a firmware change. Retention over hours is checked by loading the probe again later in the same boot (it reports the intact words).
  - **Memory-pressure step skipped:** 32 MiB already fails on a fresh boot, and the unused range makes large allocations unnecessary.
  - **Regression checks:** 10 MiB Ethernet round trip OK, 6 CPUs registered and 1 running, eight Xenon kexts loaded, desktop up, no panic, `say` returned 0.
- 2026-11-25, Claude: step 0.2 done.
  - **Method:** `tools/host/xbox-gui.sh` with `stop`, `start` and `restart`.
    - `stop` switches the loginwindow console line in `/etc/ttys` off and sends `HUP` to launchd. launchd ends loginwindow, WindowServer exits, and nothing respawns.
    - `start` starts WindowServer `-daemon` by hand (it waits until loginwindow connects, then continues under a new PID), restores `/etc/ttys` and sends `HUP` again. loginwindow starts once and autologin brings the desktop back.
  - **Results:**
    - From a clean boot, 5 restarts in a row passed. GUI down after 0.9–1.1 s, Finder and Dock back after 8.5–9.1 s, new WindowServer, loginwindow, Finder and Dock PIDs each time, one loginwindow start per restart, no abort.
    - `stop`, 30 s with no WindowServer or loginwindow, then `start`: desktop after 8.4 s. Usable for unloading kexts in step 0.3.
    - Each new WindowServer loaded `XenosWinOverlap.plugin` again ("XenosWinOverlap start" in `system.log`), so the plug-in named in `IOCFPlugInTypes` is read at every WindowServer start. Whether a changed property is picked up can only be tested once a driver sets it (step 1.1). Re-reading `IOGLBundleName` is checked in step 4.2, because WindowServer loads no GLD today.
  - **Never `killall loginwindow`:** it races with launchd's respawn and was not repeatable. After a hand-started WindowServer has been ended that way, the service name is dead, loginwindow aborts in a loop and only a reboot helps. That happened once more during this step and was recovered with `sudo reboot` (desktop after 126 s).
  - **Regression checks afterwards:** 10 MiB Ethernet round trip matched its checksums, 6 CPUs registered and 1 running, no panic, and the owner heard the `say` check clearly.
- 2026-11-25, Claude: step 0.2 in progress, stopped here.
  - **How Tiger runs the GUI:** WindowServer runs as user `windowserver`, child of `launchd`, and is a mach_init on-demand service (`com.apple.windowserver`, `/etc/mach_init.d/WindowServer.plist`). loginwindow comes from the console line in `/etc/ttys`. Autologin is on (user 501).
  - **`sudo killall loginwindow`:** WindowServer exits within 1 s. The new loginwindow (root) waits forever in `CGSServerPort` → `_CGSGetCoreGraphicsServerVersion` (`sample`): the on-demand restart does not happen.
  - **WindowServer started by hand:** `sudo nohup …/WindowServer -daemon &` brought the desktop back in 6.2 s. The new WindowServer loaded `XenosWinOverlap.plugin` again and completed its startup fences, so plug-ins are re-read at each WindowServer start.
  - **Not repeatable:** the same sequence in `tools/host/xbox-gui.sh restart` worked once (7.7 s) and failed on the next run. loginwindow then aborts in a loop (`Abort trap`, launchd pauses 30 s), and a hand-started WindowServer came up and exited again without a crash report before any loginwindow connected. Starting it through `/usr/libexec/StartupItemContext` failed on the first run: no WindowServer process.
  - **Recovery:** each failure was recovered with `sudo reboot` over SSH, desktop back in 155 s and 112 s. (Correction: the owner started XeLL from the Aurora dashboard after each reboot; a reboot is never unattended.) Afterwards: 10 MiB Ethernet round trip OK, 6 CPUs registered and 1 running, no panic, and the owner heard the `say` check clearly.
  - **Also seen:** in a normal session WindowServer has no GLEngine or GLD loaded (`vmmap`), only `XenosWinOverlap`.
  - **Next ideas:**
    - re-register the on-demand service after WindowServer exits (`/usr/libexec/register_mach_bootstrap_servers /etc/mach_init.d`, in the system bootstrap context) and let loginwindow start WindowServer itself;
    - or stop the GUI with the `/etc/ttys` console line off before ending WindowServer.
  - **Fallback:** if no reliable WindowServer restart is found, WindowServer-side changes use a reboot over SSH (R3, about 2 min, with the owner starting XeLL), still cheaper than a stick change.
- 2026-11-25, Claude: step 0.1 done, read from the installed Tiger binaries (no hardware change). Results in `docs/gpu-tiger-gl-stack.md`. Main finding: CoreGraphics enables the GL compositor only if the first renderer record reports at least `GLCompositorMinimumVRAM` (16 MB) at `+0x30`. Every Xenos GLD so far copies Apple's software renderer record, which reports 0. The AGP requirement (`GLCompositorRequiredClasses` = `IOAGPDevice`) is bypassed by the non-zero `AccelCaps` XenonCoreGraphics already sets. All 63 GLD functions and the 56-byte renderer record layout are listed. Tools: `tools/gpu/macho.py`, `tools/gpu/annotate-ppc.py`. Also on that boot: `main6` booted for the first time (6 CPUs registered, 1 running, WindowServer/Finder/Dock up, all eight kexts loaded, no panic), a 10 MiB Ethernet round trip matched its checksums both ways, and the owner heard the `say` audio check clearly. Next: step 0.2. The smallest Quartz Extreme test, a GLD that changes only the VRAM field, needs only the WindowServer restart from 0.2.
- 2026-11-25, Claude: plan written from `main` at `9f0c40b`. No step started. The Xbox is shut down; its stick boots `main6` (not yet booted). Phase 0 needs the Xbox on.

## Where the GPU work stands

What works on hardware (details: `docs/gpu-milestones.md`):

- Command ring, fences, clears, triangles, textures and their filtering, blending, depth, stencil, scissor, render-to-texture, VBlank flips.
- User clients with several Tiger processes, CGL and AGL rendering in a test process, Tiger finding the Xenos renderer and its GLD.
- A WindowServer copy-region plug-in that moves one window area through the GPU.
- The desktop: Tiger draws into a linear 8 MiB framebuffer. Every 15 ms `XenosController::handleTimer` draws the whole framebuffer as a texture and resolves it into the tiled scanout buffer. Without XenonCoreGraphics, `XenonPE::refreshFramebuffer` does the same conversion on the CPU every 500 ms.

Why it is slow to develop, and why Quartz Extreme is still off:

- **Every test lives in the kernel.** XenonCoreGraphics has 28 user client selectors (`XenosQuadProtocol.h`), one for each test: quad, blended batch, stencil batch, mipmap batch and so on. Each one renders into a fixed 32 × 32 target and checks its own pixels in the kernel. Every new test therefore needed a new kext, a new mkext, a new boot entry and a cold boot: **56 GPU boot entries** were on the stick before the cleanup. Several of those boots failed (unresolved `proc_selfpid`, a ring stall at startup, a WindowServer crash from an empty plug-in slot), and some needed the owner at the console.
- **No generic path.** A user program cannot send its own commands or allocate GPU memory. The GLD can therefore only call the test selectors.
- **The GLD reports a software renderer** (`accelerated=0`), so WindowServer never turns Quartz Extreme on. The GPU window copy takes about 1.1 s for 7,252 pixels in 32 × 32 tiles, with the CPU writing the result to the screen, which is slower than software.
- No GPU interrupts (everything is polled by timers), no GPU hang recovery, and no memory manager.

The plan below replaces the test selectors with a small, generic kernel driver and moves all rendering logic to user space, where a change needs no reboot.

## Restart cost

| Kind | What it costs | When it is needed |
| --- | --- | --- |
| R0 | Nothing: run a program over SSH | User-space library, tests, GLD in a test process |
| R1 | WindowServer restart, about 9 s (`tools/host/xbox-gui.sh restart`), no owner needed | GLD or plug-in used by WindowServer changes |
| R2 | `kextunload` + `kextload`, seconds | Kexts loaded by hand that do not start the GPU (probes, user-client experiments). `XenosGPU` itself starts the GPU only once per boot, so a change to its core costs a reboot (R3) |
| R3 | `sudo reboot`, about 2–3 min; **the owner must start XeLL from the Aurora dashboard** | Boot-resident code changes, or recovery after a crash |
| R4 | Stick change + reboot | OpenBIOS or mkext changes |
| R5 | Owner power-cycles the Xbox and starts XeLL from Aurora | Hang or panic (grey screen) |

**Rules that keep restarts rare:**

- During development, the new GPU kernel driver is **not in the mkext**. It is loaded by hand from a folder outside `/System/Library/Extensions`, so Tiger never loads it at boot. A bad build can at most crash the running system, and the next boot is clean.
- Every kernel feature is generic. Tests, shaders and rendering logic are user-space programs. The kernel checks no pixels.
- Registry properties that WindowServer reads (`IOGLBundleName`, `IOCFPlugInTypes`, `IOAccelTypes`) are set by the running driver, not by personalities packed into the mkext.
- **Every reboot needs the owner:** after any restart the Xbox comes up in the Aurora dashboard, and the owner has to start XeLL by hand. Only R0–R2 run without the owner, so development runs there. Crashes are avoided rather than recovered: the address check stops bad command buffers before they reach the GPU, the driver recovers GPU hangs itself, and a panic should at least leave its text (step 0.4).
- Test on the host where possible: command-stream and shader decoding, and shader assembly, run on the PC.

**Expected boot-stick changes:** 1–2 in phase 0, none in phases 1–5, 1–2 in phase 6.

## Target design

Kernel driver `XenosGPU` (new bundle ID; it replaces XenonCoreGraphics in phase 6). **It starts the GPU once per boot** (decided 2026-11-26): after a session, or after the 3D block reset, a second start in the same boot stalls the GPU's 3D pipeline after about 72 resolves, and only a reboot clears it (step 1.1 log). So `XenosGPU` stays loaded for the whole boot, keeps its kernel interface small and stable, and the development loop runs in user space (debug client, tests, GLD, 2D plug-in), which can be restarted freely. A change to `XenosGPU`'s core costs a reboot.

- **GPU memory:** a contiguous heap (64–128 MiB; candidate: the 127 MiB at `0x08100000`–`0x0FFFFFFF` that Tiger does not manage, `docs/gpu-memory-map.md`), allocations as handles and owned by a client, mapped cacheable into the client's task with explicit cache flushes, and freed when the client exits. No cache-inhibited user mappings: Tiger's `memcpy` and `bzero` use `dcbz`.
- **Command submission:** clients build PM4 command buffers in their own GPU memory. The kernel ring holds only `CP_INDIRECT_BUFFER` packets and fence writes. The kernel checks that every address in a buffer belongs to the client. A root-only development mode skips the check.
- **Fences:** a timestamp written by the GPU into a page mapped read-only into every client, and a wait call that uses the GPU interrupt.
- **Hang recovery:** a watchdog on ring progress, an error returned to the client, and the display back on the CPU refresh. The 3D pipeline cannot be recovered without a reboot with the resets known so far (step 1.1 log), so the address check that keeps bad command buffers away from the GPU matters more than the recovery.
- **Display:** scanout address and format, page flip at VBlank, 720p/1080p switching together with XenonFramebufferTest, and handing the display back to XenonPE on unload (`kXenonFuncPlatformStartFB`, which already exists).
- **IOAccelerator:** the surface client WindowServer uses (`IOAccelSurfaceConnect.h`: create, shape, lock, read, flush), plus a private client for the GLD and the 2D plug-in.
- **Debug client (root only):** reads and writes registers and GPU memory, so most hardware questions are answered by a program, not a new kext.
- **SMP:** all state behind one lock or command gate. Interrupts arrive on CPU 0. Test with six CPUs.

User space:

- `libxenos`: GPU memory, a PM4 command builder, state blocks, loading shader binaries, fences, an EDRAM manager. The tests, the GLD and the 2D plug-in all use it.
- **GLD bundle:** starts as a wrapper around Apple's software renderer (`GLDriver.bundle`; `gpu/lab/gpu-compositor-retry` already forwards every call to it) and takes over operations one at a time.
- **2D plug-in:** the WindowServer copy and fill plug-in, rebuilt on `libxenos`.

Host tools (`tools/gpu/`):

- a PM4 decoder built from the register headers already in the tree (`a2xx.xml.h`, `adreno_pm4.xml.h`);
- a shader assembler and disassembler built on `instr-a2xx.h`;
- a record-and-replay format for command streams captured on Tiger.

## Phase 0: check the unknowns, build the development boot

All checks are R0 over SSH unless marked.

1. **Tiger's GL stack:**
   - List the GLDs installed on the Xbox; the ATI R300 GLD is a reference for a similar GPU.
   - List the exports of GLEngine and the GLDs.
   - Find what WindowServer checks before enabling Quartz Extreme: accelerated flag, video memory size, texture rectangle, `AccelCaps`.

   Result: a short requirements note.
2. **Restart WindowServer without rebooting.** Find a reliable way over SSH, for example `killall loginwindow`, or keeping the GUI down through the console line in `/etc/ttys`. Check that WindowServer reads `IOGLBundleName`, `IOCFPlugInTypes` and `IOAccelTypes` again when it starts. Time one restart.
3. **Runtime loading:**
   - Load a probe kext that matches the Xenos PCI device while WindowServer runs.
   - Unload it with the GUI down.
   - Allocate 64 MiB of physically contiguous memory after a long uptime.

   If the allocation fails, OpenBIOS reserves the heap instead (that is then part of the boot change in step 5).
4. **Panic and hang path:**
   - Find in the 10.4.11 kernel which platform call a panic ends in. XenonPE overrides no halt or restart function today.
   - Plan a way to keep the panic text: on screen instead of the grey panic screen, or sent over Ethernet. A RAM area kept across a reboot probably does not survive the Aurora dashboard, and every reboot needs the owner to start XeLL anyway.
   - Find the Xenos interrupt line. Free60 Linux and the interrupt controller in `XenonPlatform/src/Interrupts` are the sources.
5. **Development boot profile `gpudev` (R4, once).** The `main6` kexts without XenonCoreGraphics, plus the platform changes from steps 3 and 4: the `XenonPE::savePanicInfo` panic-text hook and the routing of GPU vector `0x58` (`docs/gpu-panic-and-interrupts.md`). Step 0.3 found the heap in RAM Tiger does not manage; the firmware should mark it reserved in the device tree, so it is not claimed by anything else. The desktop then runs on XenonPE's CPU refresh until `XenosGPU` is loaded. `main6` stays the stick default until `gpudev` passes the usual checks (SSH, desktop, Ethernet, audio).
6. **Development loop:**
   - sync the source to the G5 and build there;
   - copy the kext to the Xbox and load it;
   - run the tests;
   - collect `system.log`.

   One script, `tools/host/gpu-dev.sh`, does all of it, including the import check against the booting kexts (the import rule applies from the first build, so phase 6 has no surprises).

## Phase 1: kernel core (`XenosGPU` once per boot; its user-space clients without reboot)

1. Load once per boot: take the GPU from XenonPE, bring the ring up with the checked reset from 0.0.5d46, present the desktop with the GPU (stop XenonPE's CPU refresh with `PlatformStopFB`), and give the display back on unload (`PlatformStartFB`). A second load in the same boot declines and keeps the CPU refresh. Pass: one session of at least 10 minutes with no stall, a clean `say` while `XenosGPU` is loaded (on `gpudev` the CPU refresh makes audio glitchy), a clean unload, and a second load that declines. (The first pass criterion, 20 load and unload cycles, is not reachable; see the log.)
2. Debug client, fence page and the GPU interrupt, in two parts.
   - **1.2a:** root-only debug client (register reads, writes to the interrupt registers only), fence page mapped into the client, fences by polling, the VBlank status bit. Pass: fences complete, and the VBlank bit toggles at 60 Hz.
   - **1.2b:** find which register targets the GPU interrupt at a CPU thread and which source holds it asserted, acknowledge it, then route it to thread 0. Pass: a fence wait by interrupt.
3. GPU memory manager. Pass: allocate, map, free and exit with memory still held, without leaks (heap counters back at their start values).
4. Command submission with the address check, and the FIFO queue across clients. Pass: the existing clear, triangle and texture tests as user programs, run from several processes at once, fences in order.
   - **1.4b, test window (`XenosTestBench`, owner's request):** a Tiger Cocoa app, the library of all 2D and 3D tests. The owner can watch them run, pick any of them again later, and learn from each one what it checks and why.
     - **Window:**
       - On the left, the test library, grouped into 2D and 3D, then by topic (clears, triangles, textures, blending, depth and so on). Each test shows its last result (pass, fail or never run) and the date.
       - In the middle, the picture the GPU is drawing, live while a test runs. Next to it, the reference picture and, on a failure, a difference picture that marks the wrong pixels.
       - On the right, the explanation: a few sentences on what the GPU does in this test, why a driver needs it (which part of the desktop, Quartz Extreme or OpenGL depends on it), and what a typical failure looks like. Below it, the current step, timings and the fence sequence.
       - Buttons: run the selected test, run a whole group, run everything. A history list shows the test's previous runs; selecting one shows its saved picture, result and the driver version it ran on, so an old picture can be compared with today's.
     - **Tests and explanations:** each test is one entry with its name, group, explanation text, reference PNG and run function. New tests from later steps (2.2, 2.5, phase 4 and 5) appear in the library automatically. The explanation is written together with the test, in plain language. That is a small extra cost per test and also helps whoever takes over.
     - **Rendering:** the app allocates a render target in the GPU heap through client type 1 (step 1.3), maps it, submits the test's commands, waits for the fence, and copies the target into the window several times a second. Start with 512 × 512 at 32 bits per pixel, about 1 MiB per copy, uncached.
     - **Results:** every run is kept in `~/Library/Application Support/XenosTestBench/` as a PNG and a small plist: test, date, result, timings, and the `XenosGPU` and app versions. The host can fetch the folder and compare the PNGs pixel by pixel with their references. A test passes only when its picture matches, not only when no error is reported.
     - User space only: change and restart it without a reboot. Build it on the G5 with the 10.4 SDK, like `xenos-gpu`. Cocoa on Tiger has everything needed (split view, outline view, image view, text view); no Cocoa bindings, no newer APIs.
     - **Effort:** the window and the history are a few days of work on top of 1.4's tests; the explanations are a few sentences per test. Build it in two parts: first the library, live picture, PNG and explanation for the clear, triangle and texture tests, then the history, the comparison view and "run everything".
     - **Pass:** the clear, triangle and texture tests are in the library with their explanations, run and rerun from the window, and the owner confirms what they see. Their saved PNGs match the references, a previous run can be selected and shows its picture, and the desktop and audio stay clean while it runs.
     - Tests with nothing to show (memory, fences, errors) stay in the log and `xenos-gpu`.
     - **All of ChatGPT's drawing tests are in the library:** 33 to start with, with their sources and the step each one arrives in, in the [test catalog](#xenostestbench-test-catalog).
5. Hang recovery. Pass: a deliberately bad command buffer is rejected by the address check; a stall is detected, the client gets an error, and the desktop keeps running on the CPU refresh. Recovering the GPU itself needs a reboot until a working reset is found (side topic: study XeLL's GPU and EDRAM initialization in its source, without trial runs).
6. Display: check whether the display controller can scan out a linear surface (debug client, no rebuild).
   - If it can, the desktop needs no copy at all.
   - If not, copy only the changed areas instead of the whole screen every 15 ms.

   Then page flips at VBlank and 720p/1080p switching. Pass: lower CPU and GPU load on an idle desktop, both modes work.

## Phase 2: user-space library and tests (R0)

1. `libxenos`.
2. Port every earlier GPU milestone to a user-space test: clears, triangles, textures, filtering, blending, depth, stencil, scissor, render-to-texture, flips. All of them in one regression run of a few minutes, instead of one cold boot each. Every visual test is added to the test library from 1.4b, with its explanation and reference PNG, and runs there; the [test catalog](#xenostestbench-test-catalog) lists them with ChatGPT's sources.
3. Host tools: PM4 decoder, shader assembler and disassembler, capture and replay.
4. EDRAM manager: full-screen 1080p render targets with depth, through tiling (10 MiB EDRAM; 1080p colour alone is about 8 MiB).
5. 2D operations: fill, copy, blit with format conversion, alpha compositing. These also run as visual tests in the test window (1.4b).

## Phase 3: 2D acceleration in WindowServer (R1)

1. Rebuild the copy and fill plug-in on `libxenos`. Copies and fills run entirely on the GPU in the framebuffer: no 32 × 32 tiles, no CPU copy of the result. Implement every plug-in slot (the beam-position slot crashed WindowServer before). Set `IOCFPlugInTypes` from the driver at runtime.
2. Pass: window moves and fills match the software result pixel for pixel, and are faster than software. Measure it.

This gives a faster desktop even before Quartz Extreme, and is the fallback if phase 4 takes long.

## Phase 4: Quartz Extreme (R0 for test programs, R1 for WindowServer; milestone 7)

1. **GLD interface.** A logging GLD forwards every call to the software renderer and logs it, with its arguments, first in test programs and then in WindowServer. Compare with the installed ATI GLD. Result: a header with the GLD calls and structures WindowServer actually uses.
2. **Hybrid GLD.**
   - Still forward all drawing to the software renderer, but report an accelerated renderer with its video memory: at least 16 MB at record offset `+0x30` (`docs/gpu-tiger-gl-stack.md`).
   - The driver sets `IOGLBundleName` at runtime.
   - Find out whether WindowServer turns Quartz Extreme on and which GL operations its compositor uses.

   Everything stays correct, because the software renderer still draws.
3. **Take over the compositor's operations, one at a time:** rectangle textures and their upload (client storage), textured quads with blending, scissor, clears, then presenting the frame (resolve into the scanout buffer, flip at VBlank). In a check mode the GLD draws each frame both ways and logs differences.
4. **App GL windows:** complete the IOAccelSurface client so WindowServer can composite them.
5. **Pass:**
   - System Profiler reports Quartz Extreme.
   - Moving, overlapping and resizing windows works, as do the Dock effects and Exposé.
   - Frame times are measured.
   - No differences in check mode.

## Phase 5: OpenGL for applications (mostly R0)

1. Fixed-function pipeline as generated shaders (transform, lighting, texture generation, texture combine, fog, alpha test), with a shader cache.
2. Vertex data: immediate mode, vertex arrays, VBOs, index buffers, format and byte-order conversion.
3. Textures: formats and tiling, mipmaps, cube maps, DXT compression (native on Xenos), rectangle textures, render-to-texture, framebuffer objects.
4. Raster state: depth, stencil, blending, polygon offset, lines and points, occlusion queries, `glReadPixels`, `glCopyTexImage`.
5. Programmable shaders: ARB vertex and fragment programs translated to Xenos shaders. GLSL depends on what GLEngine passes to the GLD (found out in 4.1).
6. Everything unsupported goes to the software renderer for that draw call, so applications keep working.
7. Conformance: GL demos, Apple's OpenGL samples and a test subset that builds on Tiger, compared image by image with the software renderer. Then several contexts, shared objects, multi-threaded apps with six CPUs, and Core Image and Core Video.

## Phase 6: integration (R4, once or twice; milestone 8)

1. `XenosGPU` replaces XenonCoreGraphics in the mkext. Install the GLD and plug-ins in `/System/Library/Extensions`. Put all properties into the repository plists (no more pack-time plist changes). Remove the old test selectors.
2. Desktop smoke test with acceleration on:
   - windows: move, overlap, resize;
   - 720p and 1080p switching;
   - six CPUs;
   - a two-hour uptime test with GL load;
   - Ethernet and audio regression checks.
3. Merge into `main` after a passing test and the owner's OK.

## XenosTestBench test catalog

Every earlier GPU test from ChatGPT's milestones that draws something gets a place in the test library (step 1.4b), so the whole history can be rerun and watched from one app.

**Where the sources are:**
- ChatGPT's test programs and their software reference models are in `gpu/lab/` on the `gpu/quartz-extreme` history, commit `32d83c4`. The merge into `main` left `gpu/lab/` out; read it with `git show 32d83c4:gpu/lab/<directory>/...`.
- The kernel side of the quad tests, which builds the commands and shaders, is in `XenonCoreGraphics/src/XenosController.cpp` and `XenosQuadClient.cpp`, with the methods in `XenosQuadProtocol.h`.

**How a test is ported:**
- The command and shader building moves from XenonCoreGraphics into `libxenos` (2.1), in user space, behind `XenosGPU`'s address check (1.4).
- The reference model from the test program (its expected pixels or hash, its tolerance, its seed) becomes the test's reference picture.
- ChatGPT's 32 × 32 targets and 16 × 16 textures are kept, so the results stay comparable with the milestone records. The window shows them magnified, so single pixels are visible.
- Retry builds were fixes, not separate tests. Each test has one entry, with a seed field: the bench reruns it with any seed (for example the trilinear seed 67) and records the seed in its history.

### In the library

| Group | Test | ChatGPT source (`gpu/lab/`, or quad method) | What it checks | Plan step |
| --- | --- | --- | --- | --- |
| 3D basics | Clear | `gpu-clear-test` | The GPU fills a render target with one colour, and the resolve copies it out of EDRAM | 1.4b part 1 |
| 3D basics | Solid triangle | `gpu-triangle-test`, `gpu-triangle-retry` | Vertex and pixel shader, one triangle, coverage on its edges | 1.4b part 1 |
| 3D basics | Vertex-colour triangle | `gpu-color-triangle` | Colours interpolated across the triangle | 2.2 |
| 3D basics | Textured triangle | `gpu-textured-triangle` | Texture fetch with texture coordinates | 1.4b part 1 |
| Composition | Depth | `gpu-depth-triangles` | Depth buffer: the nearer triangle wins | 2.2 |
| Composition | Alpha blending | `gpu-alpha-blend` | Translucent colour mixed with the background | 2.2 |
| Composition | Indexed quad | `gpu-indexed-quad` | Index buffer: two triangles share vertices | 2.2 |
| Composition | Render to texture | `gpu-render-texture` | Draw into a texture, then use it in a second draw | 2.2 |
| Composition | Overlapping textures | `gpu-texture-composite` | Several textured layers in the correct order | 2.2 |
| App submission | Textured quad | `gpu-user-quad` (`kXenosQuadSubmit`) | An app asks for a draw and gets the result | 2.2 |
| App submission | Texture upload | `gpu-quad-upload` (`kXenosQuadUpload`) | App texture data reaches the GPU byte for byte | 2.2 |
| App submission | Vertex and UV upload | `gpu-quad-geometry` (`kXenosQuadUploadGeometry`) | App geometry and texture coordinates | 2.2 |
| App submission | Rotation | `gpu-quad-rotate` (`kXenosQuadUploadRotated`) | A non-axis-aligned quad, sampled correctly | 2.2 |
| App submission | Two quads in one submission | `gpu-quad-batch` (`kXenosQuadUploadBatch`) | Several draws in one command buffer | 2.2 |
| Batched rendering | Blending, batched | `gpu-quad-batch-blend` | Per-pixel alpha, tolerance ±1 | 2.2 |
| Batched rendering | Scissor | `gpu-quad-batch-scissor` | Drawing clipped to a rectangle | 2.2 |
| Batched rendering | Stencil | `gpu-quad-batch-stencil` (and retry) | A mask decides where drawing lands | 2.2 |
| Batched rendering | Scissor and stencil | `gpu-quad-batch-scissor-stencil` | Both at once | 2.2 |
| Batched rendering | Depth with clipping | `gpu-quad-batch-depth` | Depth test with geometry cut at the edges | 2.2 |
| Batched rendering | Two-pass render to texture | `gpu-quad-batch-render-texture` | The result of pass 1 is the texture of pass 2 | 2.2 |
| Filtering | Bilinear | `gpu-quad-batch-bilinear` (and retry) | Smooth magnification, tolerance ±3 | 2.2 |
| Filtering | Mip levels 0 and 1 | `gpu-quad-batch-mipmap` | The smaller copy of a texture is used at a distance | 2.2 |
| Filtering | Trilinear | `gpu-quad-batch-trilinear` (and retry, seed 67) | Blending between mip levels | 2.2 |
| Filtering | Anisotropic | `gpu-quad-batch-anisotropic` | Sharp textures at a slanted angle (stripes kept) | 2.2 |
| Presentation | Moving texture | `gpu-moving-composite` | A texture moved every frame, animated in the window | 2.2 |
| Presentation | Double-buffered flips | `gpu-vblank-flips`, `gpu-vblank-retry` | In the window: frames paced by VBlank. On the screen itself: with 1.6 | 1.6 |
| Presentation | Triple-buffer queue | `gpu-vblank-queue` | Queued flips in order, no dropped frame | 1.6 |
| Driver | Reusable surfaces (in the bench: Reused allocation) | `gpu-reusable-surface` (`kXenosSurface*`) | One surface cleared several times; stale and foreign handles refused | 1.4b part 2 |
| Driver | Shared drawable | `gpu-shared-drawable` | A second process reads what the first one drew. XenosGPU has no memory shared between clients yet, so this waits for the shared window surfaces | 4.4 |
| Driver | Several clients | `gpu-multi-client` (`kXenosSurfaceEnqueue`) | Two processes draw at once: their results side by side, FIFO order, a client that exits is cleaned up | 1.4b part 2 |
| 2D | Copy | `gpu-fb-blit-surface`, `gpu-window-repaint` | A rectangle copied by the GPU, pixel for pixel | 2.5 |
| 2D | Overlapping copy (scroll) | `gpu-window-batched-overlap`, `gpu-window-unarmed` | A copy whose source and destination overlap, as when a window scrolls | 2.5 |
| 2D | Copy in tiles | `gpu-window-tile-capture`, `gpu-window-full-region` | A large region copied as several GPU submissions | 2.5 |

That is 24 3D tests, 3 presentation tests, 3 driver tests and 3 2D tests to start with. Phase 2.5 adds fills, format conversion and alpha compositing.

### Not in the library, and why

| ChatGPT test | Why not in the bench |
| --- | --- |
| `gpu-ring-test`, `gpu-ring-buffer-retry`, `gpu-ring-startup-fix`, `gpu-marker-test` | Kernel start-up of the GPU. `XenosGPU` runs these itself at every load (the marker checks in its log), before any app can open a window. |
| `gpu-cgl-discovery`, `gpu-cgl-offscreen`, `gpu-cgl-window`, `gpu-native-gld` | They test Tiger's OpenGL stack (CGL, AGL, the GLD bundle), not the GPU. They come back in phases 4 and 5, as an OpenGL group in the library once that stack runs on `libxenos`. |
| `gpu-compositor-*`, `gpu-windowserver*`, `gpu-display-surface`, `gpu-fb-blit-beam`, `gpu-window-framebuffer-map`, `gpu-window-repaint-retry` | WindowServer integration experiments: plug-ins loaded by WindowServer at boot, not tests an app can run. Their GPU part is the 2D copy tests above; the integration itself is phase 3 and 4. |
| `framebuffer-test`, `native-hdmi`, `openbios-linux`, `tx-build` | Platform and build work, not GPU drawing. |

## Risks

- The GLD interface is undocumented; phase 4.1 may take longer than planned. The 2D plug-in from phase 3 gives a faster desktop either way.
- WindowServer may require something Xenos does not offer in the way Tiger expects. Phase 0.1 should find this before the larger work starts.
- The EDRAM size makes full-screen depth buffers need tiling. That costs time in phase 2.4, but the WindowServer compositor needs no depth.
- Every crash needs the owner (power cycle, then XeLL from Aurora). Phases 1 and 3 need the most care: bad command buffers are caught by the address check and the hang recovery.
