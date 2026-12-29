# Two frames in flight on the whole screen (GLD r56b, conf `inflight 2`)

Written 2026-12-29 by the `gpu` thread, for decision 131. Off by default: `inflight 1` keeps the path as before.

## Why

Row 305 profiled live play with GLD r55c, `r_primitives 2` and `enter 1`:
- Each of the two player threads waited 16 % of its samples in `presentIdle`.
- That wait covers the frame before's fence, its copy onto the screen and the flip. Present blocks until the flip.
- Only after it could the player build the next frame.
- The game thread then waited about 13 ms at every second frame's end for its player (row 304's times: the frame end
  6.6 ms on average against 1.5 ms on main).

## The rule

A frame on the whole screen, with the presenter thread and `background last`, waits only until at most one frame handed
is not yet done (instead of none). So when it starts:
- The frame two back has passed its fence: the presenter waited for it before its copy.
- The frame two back's copy has been submitted.

The frame then uses the command and vertex set that the last frame handed did not use. The presenter takes the frames
from two slots in turn. The bookkeeping is `xenos_app_flight.c` (pure C). The GPU path calls it under its two locks.

## What the CPU writes, and what guards each

The GPU runs one ring in order: every client's submissions are one FIFO under the kernel's command gate
(`XenosGPU_Submit.cpp`). So a command submitted after another runs after it.

| CPU write | Read by the GPU or the presenter | Guard |
| --- | --- | --- |
| Command memory (the parts) | the frame in flight's commands until its fence | two sets in turn; a set's last frame is two back, fence passed |
| Vertex memory | the same | the same sets (vertices follow the commands in each set) |
| Shaders and constants | inline in the commands (IM_LOAD_IMMEDIATE, SET_CONSTANT) | the sets |
| The picture the frame resolves into | the frame two back's copy reads it | that copy was submitted before this frame's draws (the rule), so it runs first |
| The background (the last picture) | read by this frame's draws | written by the last frame's draws, which run before |
| New texture copies (the cache's bottom, above every kept copy) | none: a kept copy is never overwritten while kept | xenos_texture_place keeps a copy's bytes until every copy is dropped |
| Copies dropped (a reset), a frame not placed, no cache | the frame in flight's textures | the frame waits until idle first (drain 1) |
| A texture never kept (written at the area's top every frame) | the frame in flight's at the same place | idle first (drain 1); the background read from the last picture is not written |
| The pictures or the texture area growing (freed, allocated again) | the frame in flight, the presenter's copy | idle first (drain 0) |
| A frame drawn again with more bands (`ready` may grow the picture) | the same | idle first (drain 2) |
| The presenter's command buffer and the back buffer | the presenter | only the presenter writes them; a frame shown by the drawing thread itself waits until idle first (drain 3) |
| The frame's texture table, the queue's ring and its saved words (`queue same`), the texture memo | nobody on the GPU | CPU only; frames in flight do not change who writes them (as since r48f) |

A frame refused or failed after a submit (the wait refused) leaves the next frame to wait until idle, as before.

## The host test

`test/test-app-flight.c` drives the module in changed orders:
- A random scheduler steps three actors: the drawing thread, the presenter, and a GPU model that runs its ring in order.
- At random, a frame is handed over, shown by the drawing thread, refused before its submit, or drained first.
- At every write it checks:
  - I1, the set's last frame has passed its fence;
  - I2, the picture's last frame's copy was submitted;
  - I3, the presenter's order and busy at 0 to 2;
  - I4, nothing in flight after a drain.
- At the end, every frame handed was done.
- Two broken rules must be caught: a third frame in flight, and the set not alternating.

On this computer, 2,000,000 frames over 40 seeds pass. More than half of the writes come while a frame is in flight. Both
broken rules are caught.

## What the hardware row shows

The demo round on the Xbox (B r55c, D r56b with `inflight 1`, I and I2 with `inflight 2`):
- Pictures 20, 50 and 80 byte-equal to r55c.
- At least 1.03 times r55c in the same round.
- The note "app inflight" counts the frames in flight and the drains by kind.

## The probe (r56c, conf `probe N`, decision 135 (4)): forcing the overlap in a demo

Row 309 stopped the Xbox on `dm1`. On that boot the kernel's per-attach drain line counted submissions that met a ring the
command processor had not yet fetched to its end: 5 in 4 of 7 attaches with two frames in flight. On `dc2` the count was 2 in
49 maps, without a stop. Whole maps are a weak test while the overlap is rare, so `probe N` makes it frequent:
- Right after each frame is handed to the presenter, the drawing thread submits N batches of 16 type-2 filler words. Each
  submission comes while the ring still holds the frame's last part, so the kernel's submit waits for the drained ring (its
  `IODelay(10)` loop under the command gate, up to 100 ms, then `kIOReturnBusy`).
- The words sit in their own 4 KiB, written once; nobody waits for their fences. The command checker passes type-2 filler.
- With `inflight 1` this is the overlap alone; with `inflight 2` it comes together with two frames in flight. So two arms of
  one demo row tell them apart.
- Notes: "app probe memory" once, "app probe" (submitted, refused) every 3,000, "app probe refused" (reason, word) the first
  four times. The kernel's counters `XenosGPUDrainWaited` and `XenosGPUDrainBusy` and its per-attach line give the waits.
- Default 0: no conf of a play has it, and without the word the code path is the same as r56b's.
- No row before gpusys's row 313 (decision 135). Its run needs its own criteria and the lead's order.
