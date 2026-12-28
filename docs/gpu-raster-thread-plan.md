# The raster on its own thread: a short plan (decision 63 (3b), 2026-12-15)

Why: the G5 against Xbox table (docs/gpu-driver-plan.md, 12-15) shows no hot spot. The Xbox's core runs our raster about 3.1 times
slower than the G5's, and the game thread is the limit:

| Part of the game thread (row 187) | ms |
| --- | --- |
| The game and Apple's GLEngine | ~17 |
| Our hooks besides the raster (state reads, build 4.6, IOKit) | ~15 |
| The raster calls (`xenos_raster_draw`) | ~30 |
| Median frame | 64 |

Apple's multithreaded engine is not there on Tiger PowerPC (mp-probe: `CGLEnable(313)` answers 10010). So the work moves by our
own means: the game thread records, and a raster thread plays the recording (raster-replay's path), then builds. The present
thread (r46z) follows it.

## What must be taken at call time (on the game thread)

The game and GLEngine reuse their memory after the call returns.

- **The state:** `xenos_gld_read_state` and `xenos_gld_read_raster`, as now (they read GLEngine's state words).
- **The vertices:** only the words the raster reads: position (16 bytes), colour (16), units 0 and 1 (16 each). That is 64 of the
  256 bytes. Frame 50: 6,348 vertices, about 400 KB a frame, about 0.4 ms of copying on the Xbox (the replay's memcpy rate).
- **The texture unit:** id, bias, environment colours, and the container (0x200 bytes) once per container per frame. Frame 50
  has 45 to 58 textures, about 30 KB. The containers are copied again only when a texture call changes them (below).
- **The answer:** the GLD must say at call time whether Apple draws the call. Today that answer is the raster's.
  - The cheap part can be taken at call time: the state (`stateOf`), the texture's format and filter (`xenos_texture_check`,
    `choose_chain`), and the per-vertex checks (w, q, z range: a loop over the copied words).
  - What remains for the thread can still refuse: "too many" and the band limits.
  - **A late refusal is the decision to make.** The frame is then not drawn by Apple (its mask was zeroed). Proposal: such a
    frame shows the previous picture, and the policy sends the next frames to Apple as it does today after a refused frame. It
    is a skipped frame, not a wrong one. In Quake 3, rows 182 to 187 had 0 refusals. **This loosens "every frame drawn"; it is
    the lead's (or the owner's) to decide.**

## Which calls must wait for the raster thread

- **The frame end** (the flush slot) hands the frame over and does not wait. The next frame's first recorded call waits only if
  the thread still holds that queue (two queues: frame n is played while frame n+1 is recorded).
- **Changes to texture pixels or containers:** a `glTexImage`, `glTexSubImage` or `glTexParameter` reaching the GLD while the
  thread may still read that texture (the build converts it from GLEngine's memory). Such a call waits until the thread has
  built.
  - Quake 3 uploads at level load and for dynamic textures (cinematics). The demo has few.
  - Unknown: which GLD slots these calls pass through. The census of the GLD's slots per frame will show it (`census` conf). It
    is the first host task.
- **Read-backs, finish, a context change, a drawable change, the end of the program:** wait for the thread to finish.
- **Apple's own calls in a GPU frame:** none in Quake 3 (0 stock frames). If there are any, the frame goes back to today's way.

## Memory

- Two queues, each: calls (1,434 x about 100 bytes), vertices (64 bytes x up to the raster's XR_MAX_VERTICES), and containers.
- About 1 MB each, allocated once.

## Expected time per thread (rough, from rows 186 and 187)

| Thread | ms per frame |
| --- | --- |
| Game thread: the game and GLEngine | 17 |
| Game thread: state reads and classification | ~6 |
| Game thread: the copies | ~1 |
| Game thread, in all | **~24** |
| Raster thread: the raster calls | 18 to 30 (18 in the replay; in the game up to 30 through the shared L2) |
| Raster thread: the build | ~5 |
| Raster thread, in all | **~25 to 35** |
| The present thread | as now |

- The frame takes the larger of the two threads: about 25 to 35 ms, about 30 to 40 fps, if the threads run on separate cores.
  The default runs three, PIR 0, 2 and 4, one per core.
- A risk: the three cores share the L2 (1 MB). The game, GLEngine and the raster's data compete for it. The replay showed 1.6
  times the time inside the game.

## Steps

1. Host: the census of one Quake 3 frame's slots, to learn which calls change textures. Then the split of
   `xenos_raster_draw` into a call-time part (classification and copy) and a thread part (`drawOne` from the copy). This is
   proven by replay: the same answers and hashes from one call to the next.
2. Host: the two-queue thread with a replay test on both machines. The answers and hashes must match the one-thread path's,
   and the raster thread's time must be measured.
3. Xbox: a row behind a conf word (`raster thread`, off by default). It is measured against row 187, with byte-for-byte
   pictures below row 48 and 0 late refusals.

## Stage 3: two raster threads on alternate frames (designed 2026-12-15 22:1x, after row 194)

Row 194: the raster thread is busy 40 to 50 ms a frame (build 5.2 ms of it), the game thread about 23 ms. Two raster
threads, each with its own queue and its own XenosRaster, take alternate frames; the builds are submitted in frame order.

- **Audit (done):** while drawing, xenos_raster writes no global but `xenos_raster_refused_z/w` (a statistic on a
  refusal); the shader tables (xenos_fragment_shader) are filled lazily only in the build, which runs in app_gpu's draw()
  under its lock; the texture cache (`r->textureCache`) is per XenosRaster. So two frames can be drawn at once.
- **Queue:** the file's statics become a struct, two instances; the game thread selects the current one
  (`xenos_raster_queue_select(i)`); each player gets its own; drain and pending cover both.
- **Glue (conf `raster pair`, value 3):** AppContext gets two frames; each GPU frame's begin picks the next queue and frame
  (alternating); the callbacks get {x, frame} slots instead of x. Every queued end takes a sequence number on the game thread;
  endOnPlayer waits until all earlier sequence numbers are submitted (or skipped as late), then submits and advances it.
  So every queued end advances the sequence, refused or not. appleDrew and every sync path settle both queues first.
  `queue_ahead(1)` per queue: the game thread is at most two frames ahead.
- **Proof:** the replay with two players (RASTER_REPLAY_THREAD=3; the same hashes for every play), test-gld-app with
  TEST_RASTER_THREAD=3, then a row on the speed conf. Expected 46 -> 30 to 35 ms (the game thread's work and the shared L2
  the limit).
