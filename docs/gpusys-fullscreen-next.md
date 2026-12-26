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

## 2026-12-26 23:12: the merge's branch and archive, and the five review points gone through

### The branch for the kernel side alone: `gpusys/main-fullscreen`

- **What it holds:** from main (de7e1a2), in commits of their own:
  - a `shared:` commit with `XenosCommandCheck.[ch]` (A1's 7,680-word limit) and its host test;
  - `XenosGPU/`, byte for byte as on `gpusys/a1-submit-words`;
  - libxenos' `xenos_client.[ch]`;
  - the six `docs/gpusys-*.md`.
  - Not in it: gpu's App GLD, XenosAccel's logs, and libxenos' `xenos_cmd` (gpu's `xenos_vertices3`, which XenosGPU
    does not use).
- **A shared test was broken.** The limit change (shared commit 28eff66) had broken one case of gpu's
  `tools/gpu/test-command-check.c`: "batch over 4096 words". That case is now one word over 7,680
  (`shared:` 17cefa4); the test gives 176 ok, PASS. Only gpusys's branches carry 28eff66.
- **Byte-identical build.** Built from clean on the G5 from the branch (`mf1-src`), XenosGPU's executable is
  byte-identical to XFT5's: `1edecfe166bf05d63063a37e2b0e587e`, 342,476 bytes, 0 warnings, the same 418 imports. So
  the hardware rows on ft5 count for this branch.
- **The branch's plist has no test key.** The built `Info.plist` (`56f073a3`) has none of XenosGPUScreenTest,
  XenosGPUFullScreenTest, XenosGPUFullScreenUser, XenosGPUFullScreenWatchdogMS, XenosGPUScreen, XenosGPUCursorTest
  and XenosGPUCachedReadbackWindowServer (each counted: 0).

### The "one boot without the test keys": XMF1.MKE

- **The archive.** XMF1.MKE is the default's XL3S.MKE (`e50f827d`, XenosGPU 0.0.5) with only XenosGPU replaced:
  - the executable `1edecfe1` (0.0.6d7);
  - XL3S's own XenosGPU plist (`0855491e`) with CFBundleVersion set to 0.0.6d7 (`234e27fc`).
  - So it has the default's keys: XenosGPUScreenTest, XenosGPUScreen, XenosGPUCursorTest and
    XenosGPUCachedReadbackWindowServer true. It has none of the three full-screen keys, and without
    XenosGPUFullScreenTest the full screen cannot be switched on.
  - G5 `~/osx360-build/gpusys/mf1/XMF1.MKE`, `588f7714b112cbc1591f9d1a3940b462`, 500,864 bytes.
  - The name is free: the stick list of 12-26 (`osx360boot.2026-12-26-p-first-l3t.md5`, 467 files) has no XMF1 or
    MF1, and `THREADS.md` reserves neither.
- **The G5 check:** mkextunpack gives 20 files each, the same names, 10 executables; only XenosGPU's executable and
  plist differ from XL3S's.
- **Decision 34:** plist-keys.py against XL3S's XenosGPU gives 1 difference, CFBundleVersion ('0.0.5' to '0.0.6d7').
- **Tiger's check (`mf1-part0.sh`):** on `l3t` (boot 22:22:46) under gpusys's claim, released 23:07:49: 13 of 13
  PASS.
  - Tiger's mkextunpack: only the two differ.
  - kextload -n: valid; the no-load link exit 0.
  - plist keys: CFBundleVersion only; no XenosGPUFullScreen* key.
  - fs-test refused four ways; 9 project kexts unchanged.
- **What the boot itself would show:** an `l3t` start with XMF1 in place of XL3S. The checks are the default's own:
  health, three processors, level 2 when `gpu` installs it. One look is added: XenosGPU 0.0.6d7 loaded, and
  `XenosGPUSubmitWords` published (7,680). Staging it is the lead's (an entry `mf1`, `MF1.ELF` = `L3T.ELF` with the
  archive name).

### The five review points

1. **The full-screen state (XenosGPU_FullScreen.cpp, XenosFullScreen.h).**
   - *Checked:* every way out ends in `flipOff`. The client's close leads to `fullScreenEnd`, then the way back.
     Detach, the watchdog, a hang, a display change and stop end the same way. The way back records the desktop
     into the buffer not shown only once the ring is drained, so the client's last submissions are done first.
     Then it flips once or twice (the logs' "2 steps back"), and the 200 ms force points the display at the
     desktop's buffer at once. Present's sleep is interruptible, and a waiter is woken at its flip, at the end and at
     every tick.
   - *Found:*
     - (a) Present answers a timeout after 250 ms while its flip still comes. gpu's r48h then gives up the full
       screen (`fsState = -1`), though a status read would show it is still attached.
     - (b) The kernel logs no refused call. For 12-15 23:02 a log line of a refused submit or Present would have
       answered the question at once.
     - (c) The time constants assume 50 MHz, while `l3t`'s time base is 49,875,000 Hz. The watchdog's 3,000 ms are
       really 3,007.5 ms: harmless.
     - (d) After a forced end the desktop's buffer can show the program's last frame for one 15 ms tick, until the
       desktop's present has drawn it again (`_flipTargetDirty`): harmless.
   - *Would change, in a 0.0.6d8:* (b), a log of the first refusals per attach (the call, the answer, the reason).
     (a) is the GLD's to handle.
2. **The submit's grant (XenosGPU_Submit.cpp).**
   - *Checked:* while attached, the owner's submissions may address its own allocations plus both 1920 x 1080
     scanout buffers. That holds only while `_fullScreen` is on and the owner is the caller. The owner is cleared at
     the end's first step, so the grant ends there.
   - *Found:*
     - Drawing into the shown buffer only tears the program's own picture.
     - The desktop is drawn again on the way back.
     - No other client can reach either buffer: the lease is exclusive, and the second buffer is reaped only after
       the fence and the display are back.
     - The serial ring (each submit waits for a drained ring) orders a late submission of the old owner before
       anything of a new owner.
   - *Would change:* nothing for the test. Before the path stops being a test, the grant could be narrowed to
     `back()` while no flip is pending. That would refuse a GLD's draw into the shown buffer (reason 7) instead of
     letting it tear.
3. **Who may attach (XenosGPUClient.cpp).**
   - *Checked, in Tiger's own source:* xnu-792.24.17 (the Xbox's `uname -v`), `iokit/Kernel/IOUserClient.cpp`,
     `clientHasPrivilege`.
     - "root" (kIOClientPrivilegeAdministrator) means a security token uid of 0; no group is checked.
     - "local" (kIOClientPrivilegeLocalUser) means only that the uid has a dictionary in the registry's
       IOConsoleUsers. It has no check of `kCGSSessionOnConsoleKey`; only the private "console"
       (kIOClientPrivilegeConsoleUser, `IOKitKeysPrivate.h`) checks that.
   - *Found:*
     - (a) With `XenosGPUFullScreenUser`, any process of any uid with a console session may attach: an SSH login of
       that user, a background process, and also a user switched away by fast user switching.
     - (b) The privilege is read once, when the client is opened (`initWithTask`). A process that opened XenosGPU
       while its user was logged in keeps the right after the logout.
     - (c) An attach takes the whole screen until the program stops presenting (then the watchdog ends it after
       3 s) or closes. The desktop's present stops for that time, so the program can show a full-screen picture of
       its own choosing.
   - *Would change, in a 0.0.6d8:* read the privilege at the attach itself, with `current_task()` (the external
     method runs in the caller's context; `clientHasPrivilege` and `current_task` are imported already), and use
     "console" in place of "local". That limits it to the user on the console now, and it still admits that user's
     SSH processes: the kernel cannot tell them apart. Without the key (the default) only root may attach, as
     before.
4. **The fence sleep (XenosGPU_Debug.cpp) and its timer at stop.**
   - *Checked:*
     - Only the user clients' wait methods call `waitFence`, never from inside the gate, so the sleep cannot give
       up the gate under the submit's scratch.
     - The timer is armed once for all sleepers, and every sleeper is woken (`commandWakeup(..., false)`).
     - At stop, `fenceTimerOffAction` (in the gate) stops new sleeps and wakes the sleepers, who go on with
       IOSleep(1); then the timer is cancelled, disabled and removed; `free` releases it.
     - `setTimeoutUS` on the enabled timer cannot fail to arm it here.
   - *Found:*
     - (a) **A new answer.** With the full screen on, a signal ends `xenos_wait` with kIOReturnAborted (0xe00002eb),
       which no XenosGPU answered before. gpu's r48h then drops the frame in its present thread ("app present wait
       failed") or ends the frame in its raster thread ("app wait failed"). That is no stall, but it is a lost
       frame per signal.
     - (b) A sleeper woken while another thread holds the gate waits for the gate's lock, uninterruptibly. This is
       bounded by the submit's drain spin (point 5), at most 100 ms.
   - *Would change (libxenos, not the kernel):* `xenos_wait` in `xenos_client.c` waits again on 0xe00002eb, for the
     rest of its time limit by the caller's own clock. The signal's handler runs on the return to user space before
     the second wait, and a kill still ends the process. No new archive, but gpu's GLD gets it only when built
     with it. Not made yet: it waits for the lead's word, since the play row's GLD is gpu's.
5. **The submit's drain wait inside the gate (XenosGPU_Submit.cpp).**
   - *Checked:* each submit copies the client's words into the shared scratch, checks them, then spins
     `IODelay(10)` until the ring is drained, up to 10,000 polls (100 ms), all inside the gate. After 100 ms it
     answers Busy (0xe00002d5). The scratch is why it cannot sleep there: a sleep gives up the gate, and the next
     submit would overwrite the scratch.
   - *Found:*
     - (a) While it spins, nothing else of XenosGPU runs: no present tick (so no flip, no watchdog, no way back),
       no Present, no other submit, no fence sleeper's return. The threads waiting for the gate wait uninterruptibly
       on its lock. One processor spins for the time.
     - (b) **A candidate for 23:02.** gpu's r48h gives up the full screen on a copy submit's Busy (`fsState = -1`)
       and stops presenting, and the watchdog then ends it 3 s later: the pattern of 12-15 23:02 (64 presents,
       then none). This is not shown: the kernel does not log Busy, and the GLD's notes were not saved.
     - (c) The length of these spins in play is not known. The 32.8 ms "longest wait for a blank" of 23:02 could be
       a spin or the tick's timing.
   - *Would change, in two steps:*
     - In 0.0.6d8, count: the submits that waited, the longest wait, and the Busy answers, in the full screen's off
       line and in the refusal log of point 1 (b).
     - Then, if the waits are long: wait for the drained ring before the scratch is used, sleeping in the gate in
       1 ms steps (the fence sleep's timer), and do the copy, check and ring write after it without giving up the
       gate. That keeps the gate free while the GPU works, but loses the overlap of the check with the GPU's last
       batch.
     - In gpu's GLD: on a copy submit's Busy, keep the full screen and try the next frame.
- **Summary:**
  - Nothing found needs a change before row 176 on ft5. 0.0.6d7 stays as built; XFT5 and XMF1 are not replaced.
  - Proposed and not built: 0.0.6d8 with the refusal log, the drain counters, and the attach-time "console"
    privilege, which would be a new archive (XFT6) after the lead's word.
  - libxenos' wait-again on 0xe00002eb is a host change without an archive.


## 2026-12-26 23:50: what of the review is built (decision 67)

- **Built in XenosGPU 0.0.6d8** (`a9ea182`; archive XFT6.MKE `c6a94100`, for an entry `ft6`):
  - point 3: the attach right is read at the attach, for the calling task, with Tiger's "console";
  - point 1 (b): the refusal log, the first 8 refused calls of each attach;
  - point 5: the drain counters, for the boot in the registry (read by `fs-props`, since Tiger's ioreg cannot reach
    them) and for each attach in a line after its off.
- **Built in libxenos** (`97851b0`): point 4 (a), the wait-again after 0xe00002eb.
- **Not built:**
  - point 2's narrowing of the grant to `back()`;
  - point 5's sleep-based drain, which waits for the counters of a play row;
  - points 1 (a), (c) and (d), which need no change.
- **The proof** is row 176 on `ft6` (`fs6-steps.sh`): the steps of `ft5` plus `nouser` (a uid with no console
  session is refused), a drain line for each off, and `counters` after gpu's play row. XMF1 is not staged: the
  archive without the test keys is composed again from the version that passes the sitting.
