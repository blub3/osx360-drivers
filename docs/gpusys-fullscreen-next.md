# gpusys: from fs-test's full-screen path to the App GLD's (2026-12-15)

For `gpu` and the lead, after queue rows 173 (`ft1`, 0.0.6d3) and 175 (`ft3`, 0.0.6d5). Marks: **[measured]** on the
Xbox; **[source]** read in our code; **[not known]** with what would show it.

## What is shown

- Attach, two scanout buffers, Present(fence) flips at the first blank after the fence and returns the next back
  buffer [measured: 59.0 to 59.4 frames a second for 600 s, 0 late, 0 failed flips].
- Present's wait can be interrupted. A full-screen run raises no UWAIT alert in the stall logger [measured: 0 alerts on
  the `ft3` boot; fs-test in U 0 of 576 samples].
- The way back is the planned one at detach, kill and the watchdog [measured: desktop back in 33 to 34 ms after detach
  or kill; 3,017 ms after the last frame by the watchdog].
- A frame's GPU writes are in memory when its fence has passed [measured: compare, 600 frames, 0 stale].
- The GPU copies a CPU-drawn frame from the client's own allocation into the back buffer, at full size or stretched
  [measured: copy 12.0 frames a second, scaled 30.0].

## Still missing, in the order a game would meet it

1. **The attach is for root only.** It needs an administrator client (`XenosGPUClient.cpp:20`), and Tiger refused
   fs-test as the login user [measured, part 0]. Quake 3 runs as the login user.
   - Kernel: a key (for example `XenosGPUFullScreenUser`) that allows the console user's processes too.
   - What the key relies on is shown: the watchdog, and the way back at close.
2. **Only 1920 x 1080 exists.** The framebuffer offers mode 100; 720p only on a native 720p screen; no 640 x 480
   [source, IOGraphics and XenonFramebufferTest].
   - The game either asks for 1920 x 1080, or renders smaller and the GPU stretches its frame (scaled, 30.0/s).
   - What CGL does when Quake 3 asks for a mode that is not there is **not known**. `gpu`'s run with `r_mode` set to a
     missing mode would show it.
3. **The target is tiled** (`XENOS_2D_SCANOUT`, 1920 x 1080, 32-bit ARGB, 8 MiB per buffer; note to `gpu` of 17:24).
   - A resolve straight into the back buffer must write that tiling.
   - Otherwise: resolve into a linear surface of the GLD's own, then one GPU copy into the back buffer (fs-test's copy
     path; its GPU part is small: Present median 12.7 ms, the wait for the blank included).
   - Whether `gpu`'s resolve can write the scanout tiling is `gpu`'s to say.
4. **Frames Apple's renderer draws** (gpu's note of 17:47): there is no CPU mapping of the shown buffers, so the GLD
   copies such a frame into an allocation of its own, and the GPU copies or stretches it in.
   - fs-test spent 70.2 ms a frame at 1920 x 1080 and 17.6 ms at 960 x 540 [measured]. Its drawing writes every pixel
     with a test per pixel into the allocation, so these bound the cost from above [inference].
   - A plain `memcpy` of a finished frame into the allocation is **not measured**. A fs-test mode `memcpy` would
     measure it in one step.
5. **Present blocks until the flip.** With two buffers it must: the next back buffer is the one still shown.
   - In scaled, Present took 15.5 of 33.3 ms a frame.
   - A third buffer would let the next frame start at once. That needs 8 MiB more; where it would come from is
     **not known**.
6. **The watchdog ends full screen after 3 s without a present,** and the client is refused afterwards [measured,
   stall].
   - A level load that takes longer loses full screen for the rest of the game.
   - The key `XenosGPUFullScreenWatchdogMS` goes up to 30,000.
   - Kernel option: let the same client attach again after a watchdog end.
7. **The calls.** The full-screen selectors go through libxenos's general `xenos_screen` (fs-test uses only that).
   - Small wrappers (`xenos_fullscreen_attach`, `_present`, `_detach`) in `xenos_client.[ch]` would give the GLD named
     calls.
   - No kernel change.
8. **The test keys.** `XenosGPUScreenTest` and `XenosGPUFullScreenTest` are on only in the test archive. The game's
   sitting needs a test entry with them, plus item 1's key, as `ft3` has them now.

## Item 5 in numbers: a third buffer (a note, no build)

- **With two buffers a frame takes its work rounded up to the next blank (16.7 ms steps)** [measured, row 175]:
  - scaled: CPU drawing 17.6 ms, Present minimum 9.8 ms; frame median 33.3 ms (two blanks, 30.0/s).
  - copy: CPU 70.2 ms, Present minimum 11.5 ms; frame median 83.3 ms (five blanks, 12.0/s).
  - The wait inside Present is idle time, not work: in scaled, 15.5 of 33.3 ms.
- **With a third buffer a frame would take its work alone** [inference]: the CPU part plus the GPU part. The GPU part is
  at most Present's minimum (its copy, the fence and the shortest wait for a blank).
  - scaled: at most 17.6 + 9.8 = 27.4 ms, so at least 36/s instead of 30.
  - copy: at most 70.2 + 11.5 = 81.7 ms, so about 12/s as now.
  - The gain is largest when the work is just above a multiple of 16.7 ms. A game whose frame takes 35 ms would show
    about 28/s instead of 20.
- **The cost:** 8 MiB more of physically contiguous memory, aligned as the two scanout buffers are. Where they would come
  from is **not known**: the two buffers today are fixed places (0x0F800000 and 0x1F800000), and how much of the GPU heap
  is free during a game is not measured.
- **Conclusion:** the CPU's part decides first (item 4). A third buffer is worth a build only once a frame's work is near
  33 ms and above it.

## The next kernel build (the lead's GO of 18:36)

Built as 0.0.6d6 (`XFT4.MKE`, queue row 176):
- Item 1: the key `XenosGPUFullScreenUser`. With it, a client whose task's uid has an entry in the registry root's
  IOConsoleUsers list may attach too. That is Tiger's `kIOClientPrivilegeLocalUser`, read in xnu-792.25.20: a user logged
  in at the login window, on the console or switched out; any process of that uid passes, an SSH login of the same user
  included. Every other non-root process is refused as before.
- Item 6 needs no kernel change. After a watchdog end the kernel keeps no mark on the client: its lease is freed once
  the way back is done (`reapScanoutTest`), and its next attach is taken as any other. fs-test's mode `again` shows it.
  This keeps the owner's guarantee (the desktop is back within 3 s of the last present, at every attach). A longer
  watchdog would not: the screen would stand for up to 30 s.
- Item 7: `xenos_fullscreen_attach`, `_present`, `_detach` and `_status` in `xenos_client.[ch]`.
- fs-test modes `memcpy` (item 4), `again` (item 6) and `user` (item 1).

## The next kernel build, if the lead agrees (as proposed at 18:36)

0.0.6d6 with item 1 (the user key, off by default) and item 6 (attach again after a watchdog end), plus fs-test modes
`memcpy` (item 4) and `user` (the attach as the login user). The library wrappers (item 7) come in the same commit.
`gpu` answers items 2 and 3.

## 19:43: a second thread for the copy and Present (a), and an asynchronous Present (b): the lead's questions

From the code of 0.0.6d6 (no build, no Xbox). Quake 3 ran on the full screen through the attach (rows 177 and 178):
118 ms a frame, of which the GLD's thread spends 10 ms waiting for the GPU and 11.6 ms in the copy and Present.

### (a) The copy's submit and Present from a second thread of the same client

**Allowed and correct, under three rules for the GLD.** What the kernel guarantees:
- **Whole batches in order:** submit, Present, attach, detach and status all run inside the work loop's gate
  (`runAction`). Two threads' submits never interleave: each batch is copied, checked and written to the ring whole,
  with its own fence. Fences grow in the order the threads enter the gate, and the GPU runs the ring in that order
  (each batch starts with a wait until 3D is idle and clean).
- **Present does not block submits:** Present sleeps with `commandSleep`, which gives the gate up, so the other
  thread's submits go on while it waits for the flip.
- **The fence wait does not hold the gate:** `xenos_wait` (`waitFence`, IOSleep(1) polls) runs outside it.
- **Shared state is locked:** allocations and their maps are under the heap lock. The libxenos client struct is
  read-only after `xenos_open`. The only per-client field two threads can mix is `lastRefusal`'s detail, a diagnostic.
- Whether Tiger's IOKit serializes two calls on one connection is **not known** (not read). Nothing above depends on it.

The GLD's rules:
1. **The copy must read a finished picture.** The gate orders the ring by who enters first, not by frame. If the
   drawing thread's next batch into the same picture reaches the ring before the copy, the screen shows a half-drawn
   frame. Use two pictures (the GLD has picture and pictureOld), or make the drawing thread wait for the copy's
   submit.
2. **Present gets the copy's own fence or a later one.** The kernel checks only fence <= submitted. An earlier fence
   flips before the copy is done.
3. **Only the presenting thread writes into `back`.**

What breaks or costs:
- **The submit's drain wait.** A submit waits for an empty ring by spinning `IODelay(10)` inside the gate, up to
  100 ms (`kSubmitDrainPolls`), then answers busy. While it spins, the work loop's timer cannot run: no flip, no
  watchdog tick. If the presenting thread submits the copy while the frame's last batch is still on the GPU, it holds
  a processor and the work loop for up to about 10 ms, and a flip due then is late by a blank.
  - So the presenting thread keeps today's order: wait for the frame's last fence (`xenos_wait`), submit the copy,
    Present. The drawing thread's next submit then spins only while the copy runs.
- **A detach or close from the other thread while Present sleeps:**
  - `fullScreenEnd` clears the owner and wakes the sleeper. That Present answers kIOReturnAborted (0xe00002eb), not
    "not permitted", so the GLD reads the status after Aborted to tell an end from a signal.
  - The next Present answers kIOReturnNotPermitted.
  - A copy submitted after the end is refused by the check (bad argument): the scanout buffers are no longer the
    client's.
  - The way back records the desktop only once the ring is drained, so a copy already in flight finishes first.
  - The connection object stays alive while a call is inside it [inference: the call holds a reference through its
    port; not read in xnu-792].
- **The gain:** the drawing thread no longer waits through the 10 ms GPU wait and the 11.6 ms copy and Present: at
  most about 21.6 of the 118 ms, if it has that much work of its own.

### (b) An asynchronous Present with the two buffers: a plan for 0.0.6d7 (no build until the lead says so)

- **An attach flag**, `kXenosFullScreenAsync` (bit 2), off by default; the synchronous Present stays as it is.
- **Present:** if the previous flip is still pending, it sleeps in today's loop (`commandSleep` on the flip count)
  until that flip is done, where it answers busy today. Then it queues the flip (fence, target) and returns at once.
  `next` is the buffer shown now, which becomes the back buffer at the flip.
- **A submit into that buffer before its flip:** the kernel can tell, because the check marks each region a batch uses
  and the two scanout buffers have their own bases.
  - `submitAction` must not sleep: it works in shared scratch (`_submitWords`, `_submitRegions`, `_submitUsed`), which
    another thread's submit would overwrite while the gate is free.
  - So it refuses such a batch with an answer of its own. A new screen operation, "wait for the flip" (Present's wait
    loop alone), lets `xenos_fullscreen_submit` in libxenos wait and submit again.
  - The GLD sees one blocking call that waits only when the flip is not yet done.
- **Unchanged:** the watchdog (stamped at every Present), the way back, the forced return and the reap.
  `fullScreenEnd`, `fullScreenOff` and every tick already wake each sleeper on the flip count. The new wait counts in
  `_fsWaiters` and has Present's 250 ms limit.
- **Size:** about 60 lines in the kernel (the flag, the Present branch, the refusal in the submit, the wait operation).
  About 10 checks of the state machine in `test-full-screen`; in libxenos the flag, the wait and the submit wrapper;
  fs-test `async` and a step for `fs1-run.sh`. No new kernel import (`commandSleep` is used already). Built, composed
  and given its part 0 as XFT4 was: about two hours on the host.
- **Risk for the way back: low.** Its code is unchanged, and the one new sleeper wakes at the same points as Present.
  - What is new: the client holds the buffer still on screen as its next back buffer for up to one blank. A GPU write
    into it before the flip is refused. A CPU write is not possible: the scanout buffers are not a client's
    allocations, so no client maps them.
- **The lead's reasoning on two buffers holds.** From the copy's submit to its flip is the copy plus the wait for a
  blank: Present measured 9.8 ms at least and 33 ms at most, a late flip included. At 118 ms a frame the flip is done
  about 80 ms before the next copy, so nothing waits.
  - Two buffers stop being enough only when frames come faster than about 30 ms (above about 30 a second). There the
    next copy would wait for the previous flip, and a third buffer (item 5) would matter.
- **With (a) in the GLD, (b) adds nothing for Quake 3 at 118 ms:** the presenting thread absorbs the wait. (b) is for a
  GLD that stays single-threaded. Advice: (a) first. It needs no kernel change and runs on ft3 and ft4 as they are.

## 2026-12-26 22:42: what stands between the full-screen path and main (gpusys's side)

- **Off by default.** The path runs only when the personality has `XenosGPUScreenTest` and `XenosGPUFullScreenTest`
  true. The repository's `XenosGPU/Info.plist` has neither, nor `XenosGPUFullScreenUser` or
  `XenosGPUFullScreenWatchdogMS`: they exist only in the test archives' plists (XFT1 to XFT5).
  - Without them `_fullScreen` never becomes true, and every hook takes 0.0.6d2's path: the submit's grant of the
    scanout buffers, Present's dispatch, the present tick, `flipOff` and, from 0.0.6d7, the fence wait's sleep.
  - What runs on every start: 0.0.6d7 creates the fence timer, which stays idle.
- **Tested so far:** 0.0.6d5 on ft3 in rows 173 and 175 (fs-test) and in gpu's rows 177, 178 and 193 to 198 (Quake 3).
- **Not yet on the Xbox:**
  - 0.0.6d6 (row 176: the user key, attach again, memcpy).
  - 0.0.6d7 (the fence sleep). Its Tiger check `fs5-part0.sh` is owed.
- **Before a merge:**
  - XFT5's part 0.
  - Row 176's steps on ft5, and a play row with no UWAIT alert naming the game.
  - A boot of the merged XenosGPU without the test keys, checked as `l3t` is (nothing changed).
- **What a review should look at:**
  1. `XenosGPU_FullScreen.cpp` with `XenosFullScreen.h`: the attach, Present's interruptible wait in the gate, the
     watchdog, the way back with its 200 ms force, the reap.
  2. The submit's grant (`XenosGPU_Submit.cpp`, the scanout regions): the owner may draw into both scanout buffers,
     the one shown too. The kernel trusts the client to draw only into `back`.
  3. Who may attach: root, and with `XenosGPUFullScreenUser` every process of a console user's uid, an SSH login of
     that user included.
  4. The fence sleep (`XenosGPU_Debug.cpp`) and the fence timer at stop.
  5. The submit's drain wait, a spin of up to 100 ms inside the gate. It is old, but the full screen makes it matter:
     it holds off flips.
- **Still test-only:**
  - Everything named `*Test`.
  - Only 1920 x 1080 tiled: the client scales its frame itself.
  - Present blocks: no asynchronous Present and no third buffer.
  - The kernel logs no refused call.
  - fs-test, the part-0 scripts and `fs1-run.sh` are test tools.
- **The branch:** `gpusys/a1-submit-words` started from `gpu/xenos-driver` and carries 185 commits beyond main, among
  them gpu's App GLD work, XenosAccel's logs and A1. For a merge of the kernel side alone, the next step would be a
  branch from main with only `XenosGPU/`, `libxenos/xenos_client.[ch]` and these documents, built and tested as an
  archive of its own.

