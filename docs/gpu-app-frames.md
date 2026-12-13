# Application frames on the GPU: what stands between G-03 to G-05 and a first triangle (2026-12-12)

Roadmap phase G, level 3, work-ahead on the host. Written for the lead's task of 2026-12-12 12:37 ("what still stands
between the first forms of G-03/G-04/G-05 and a first application triangle on the Xbox"). Nothing here ran on the console.

## 1. What exists

- **G-03 to G-05, first forms** (`XenosGLD/src/xenos_raster.[ch]`, `xenos_fragment.[ch]`, `xenos_texture.[ch]`): a frame
  of an application context, from its clear to finish, flush or swap, recorded from the slots' data
  (`xenos_raster_begin`, `_clear`, `_draw`, `_end`) and built into GPU commands in EDRAM bands (`xenos_raster_build`,
  `_build_part`). Host-tested against the GPU model only; the guesses are listed in `xenos_raster.h`.
- **G-01's decision** (decision 3): interception on Apple's `GLDriver`, off by default; the unit is the frame.
- **Submission and readback for WindowServer** (`xenos_gpu_exec.[ch]`, `xenos_tile_read.[ch]`): proven on the console
  for the compositor (levels 1 and 2), not for an application's context.
- **G-07, first form (this entry):** `XenosGLD/src/xenos_app_policy.[ch]` and `XenosGLD/test/test-app-policy.c`.

## 2. What is missing, in order

1. **G-07's policy:** which frames go to the GPU and what happens when a GPU frame meets a call the GPU path cannot do.
   Every refused frame depends on it, so it comes first. **First form built (section 3).**
2. **The application glue in the GLD** (a new variant `app`, off by default, only for programs named in the
   configuration):
   - the drawing slots of an application's context (clear, the draw slots G-01 found, finish, flush, swap) into
     `xenos_raster` in shadow while the frame is Apple's, and alone while it is the GPU's;
   - at a GPU frame's end: build, submit through the kernel client, wait, read the colour back;
   - at a move: the same for what is recorded, then Apple's renderer for the rest.
   Host-buildable on the G5 with a fake stock renderer, as the compositor's glue was.
   **First form built (2026-12-12, block 2):**
   - `xenos_gld_app.[ch]` routes each call: clear, G-03's drawing slots, refused slots, and finish, flush or swap.
   - The app form of the slot stubs (`gld_slot_stubs.sh 8 64 app`) can return to GLEngine without calling Apple's function. The count form is byte-identical to before.
   - `test-gld-app`, a fake renderer behind the real stubs on the G5: PASS, 83 checks.
   - **The bundle built (block 3):** `GLDriverXenosApp` (`xenos_gld_app_gpu.c`; G5 build `8a9abebe`).
     - It remembers each context's off-screen drawable (type 0x35); any other drawable gives no GPU frame.
     - A frame is built part by part, each part submitted and waited for through XenosGPU's client, and the resolved picture
       copied into the drawable.
     - The configuration `/Library/OSX360/XenosGLDApp.conf` names the programs. Without it, or for any other program, no slot
       is taken.
3. **The colour readback into Apple's drawable** (the stock renderer draws into an off-screen drawable's memory:
   width, height, row bytes, address; `gpu-tiger-gl-stack.md`, "Drawing one update with GL"):
   - U1, the row order: **answered** for an off-screen drawable, first row at the top (step 4.2e, part e1, `gl-offscreen` on
     the Xbox, 2026-12-01). The configuration says it (`rows top`).
   - Still open: whether the GPU's resolved words land in Apple's byte order and alpha. The first run shows it, because
     `gl-check` checks its own pictures.
4. **The depth move** (section 3's finding):
   - U2: where Apple's renderer keeps a context's depth buffer, and in which form (bits, float or integer, row order).
     **Answered for Tiger's float renderer (0x20400), off-screen, by experiment (queue 88, 2026-12-13 19:48, `tools/gpu/u2-probe.c`,
     at 200 x 120 and 640 x 480):** W x H float32 words, no padding (stride = width), rows from the top (as the colour with
     `rows top`), values exactly GL's window depth (0.3125 and 0.8125 stored as such). The buffer's address is held at the
     renderer's context + 0xc0 (the context the GLD gets in every call) and at the attach description + 0x30 (the words
     `gldAttachDrawable` gets for type 0x35, whose first four are width, height, row bytes, address). Both offsets held at both
     sizes. Until a build uses it, the console runs take only frames that use no depth (section 4).
   - **Not needed while depth is off (block 3):** GL writes depth only with the depth test on, and such drawings are
     refused, so a move's depth is exactly the frame's clear. The glue redoes it with Apple's own clear (depth bit only)
     instead of reading it back. `test-gld-app` checks that the redo comes before Apple's next call.
   - U3 (read from `XenosGPU/src/XenosGPUClient.cpp`, 2026-12-12): any process may open XenosGPU's client. The cached
     readback and the test functions need an administrator, or WindowServer with its key. So `gl-check`, started by the
     user, reads its picture back uncached: cheap at the scenes' size, slow at full screen. Whether that is enough is a
     number for the first run.
5. **G-02 (application surfaces) is not needed for a first triangle.** The readback puts the GPU's picture where Apple's
   renderer would have put it, and WindowServer composes the window as today. G-02 removes that readback later (R2,
   speed), with memory shared between two clients.
6. **G-06 (pixel paths)** builds on the same readback (`glReadPixels` is a readback of a GPU frame's colour), so it
   follows item 3.
   - **Correct already, by the move (block 3):** read pixels, draw pixels, bitmaps, copy pixels and the texture copies are
     refused slots. In a GPU frame each one moves the frame first: the GPU's picture is in Apple's drawable before Apple's
     function reads or draws.
   - What G-06 adds is speed: a read without a move. It is worth building once a program is seen to move often for it.
   - It needs one reading first: the arguments of the read-pixels slot (`+0x08`, slot 2), "not read" in
     `docs/gpu-tiger-gl-stack.md`'s dispatch table. A recording with the measuring GLD (as for G-03's slots) gives it; not
     guessed here. Run A1 shows how often `gl-check` moves for it (each scene ends with `glReadPixels`).

## 3. G-07's first form: the policy (`xenos_app_policy.h`)

- A context starts on Apple's renderer, and G-03's recorder follows each frame in shadow (reasons only, no drawing).
- After `enter` frames in a row that the shadow could have taken, and no back-off left, the next frame is the GPU's.
- A GPU frame that meets a call the GPU path cannot do is **moved**:
  - what the recorder holds is built and submitted;
  - the colour is read back into Apple's drawable, and the depth too if the frame used depth so far;
  - Apple's renderer draws this call and the rest of the frame.
- After a move, the context goes back to Apple's renderer with a back-off. It doubles with each move up to `backoffCap`
  frames, and returns to `enter` after `forgive` GPU frames without a move.
- So every call is drawn once, by one renderer, in the application's order, and within a frame the GPU's part comes
  first. A state that toggles every frame never reaches the GPU, so it costs no move at all.
- This replaces the roadmap's first idea for G-07 ("move the whole render target at each state change that leaves the
  supported set, and back"): moving back is never needed, because a frame begins with a clear and the next GPU frame
  starts from nothing.

**Host test** (`test-app-policy`, a model of the two renderers' colour and depth buffers as lists of calls, 2026-12-12):
PASS, 72,894,402 checks, 0 wrong frames, on this PC (0.8 s) and on the G5 (GCC 4.2, big-endian, 6.8 s), with the same numbers.

| Pattern (10,000 frames per seed) | Seeds | GPU frames | Moves per 1,000 frames | Moves that need depth |
| --- | --- | --- | --- | --- |
| A state toggled every frame (G-07's validation) | 20 | 0 | 0 | |
| All takeable, `enter` 1 to 4 | 4 | all but the first `enter` | 0 | |
| Unsupported per call 1/1000 | 100 | 90.9 % | 9.51 | 82 % |
| 5/1000 | 100 | 9.6 % | 5.10 | 82 % |
| 20/1000 | 100 | 2.0 % | 4.45 | 79 % |
| 100/1000 | 100 | 0.3 % | 4.40 | 72 % |
| 500/1000 | 100 | 0.0 % | 1.74 | 29 % |

- **Settings used:** `enter` 2, `backoffCap` 256, `forgive` 64.
- **The model's limit:** the random patterns draw each call's support independently. Real programs keep a state for
  many frames, which favours the policy (fewer moves). The program that toggles every frame is the roadmap's own test,
  and it passes with no move.
- **The finding:** most moves need the depth as well as the colour. U2 decides whether a move can be exact at all.
  Without it, a move in a frame that used depth would give Apple's renderer the wrong depth for the rest of that frame.

## 4. The first application triangle on the console (a proposal, not yet a queue entry)

- **When:** after level 2 (queue 57) and its merge, and only as its own test profile and entry, off by default.
- **What:** `GLDriverXenosApp` for one named program, `gl-check`. It draws off-screen (`CGLSetOffScreen`), so the bundle
  can take its frames, and it checks its own pictures. Only its scenes without depth and without texture are taken; which
  ones those are comes from run G1's table, not yet checked. Frames
  that use depth count as refused in the shadow, so no move ever needs depth (U2 stays open).
- **Readings first:** none for this run. U1 (row order) is answered for off-screen drawables (step 4.2e e1); the byte
  order and alpha show in the run itself (the corner pixel is the clear colour). U2 waits for a later step.
- **Prepared (block 3, not run, nothing of it on the Xbox):**
  - `tools/gpu/a1-run.sh`, as the console user in `/tmp/a1`: `gl-check` twice through `GLDriverXenosApp` on
    `GLRendererFloat` (`GL_RESOURCES`, nothing in `/System`). Once as `ref/gl-check`, which the configuration does not
    name (the control: Apple's renderer alone), once as `gl-check`, which it names. 60 s each at most; the GLD's `app` log
    lines collected.
  - `tools/gpu/a1-compare.py CONTROL APP`: per scene equal, or the pixels off by more than 2 and the corner pixel.
    Self-tested on made-up pictures (equal, 0.61 % off by 3, byte order swapped: the last one FAIL).
  - The configuration, by hand under the run's go, root's, mode 644, removed after:
    `program /private/tmp/a1/gl-check`, `rows top`, `depth off`.
- **Draft criteria (to be fixed with the lead before a queue entry):**
  1. Both runs exit 0 with 14 pictures.
  2. `a1-compare.py` PASS: each scene equal, or at most 1 % of its pixels off by more than 2 with the corner pixel equal.
  3. The log: `app on` for `gl-check` and `app off` (not named) for `ref/gl-check`; at least one drawable recorded; at
     least one GPU frame; no `app move failed`, `app submit refused`, `app build failed` or `app wait failed`.
  4. The regressions of section 11 (`xbox-health.sh`), XenosGPU still answering, no panic, no new crash log.
  5. No wrong picture by the owner's eye is not a criterion here: nothing is on the screen (off-screen only).
  6. (The lead, 2026-12-12.) After the run and GPU-OFF's removal, the desktop comes back on the GPU: Quartz Extreme on,
     updates shown by the GPU. The record names the boot, and that the desktop was on software during the run.
- **The safe form (2026-12-12, `tools/gpu/a1.sh`, queue 67):** the desktop on software first (GPU-OFF and a GUI
  restart), so that the app is XenosGPU's only client.
  - The control half runs first.
  - Afterwards, always, also after a failure: the configuration and the `GL_RESOURCES` folder are removed, GPU-OFF is
    removed, and the GUI restarts.
  - `GL_RESOURCES` holds only `GLDriverXenosApp` (no Apple `GLDriver` or `GLRendererFloat` beside it, so no second
    renderer has the same ID). The control and the app run use the same stack; only the configuration's naming differs.
  - A dry mode, the claim guard and the way back were rehearsed behind a fake ssh. Files: `GLDriverXenosApp`
    `8a9abebe4c2583bb7b7765a432844914` (G5 `gpu/gapp3/out`), `gl-check` `b591b61131df7a5b18e2909c58c4d00a` (G5
    `gpu/r10-out`).
  - Not known: whether `gl-check`'s 14 scenes all pass on `GLRendererFloat` (G1 ran them on `GLDriver`). So criterion
    1 is read as "the app run's exit and pictures as the control's".
