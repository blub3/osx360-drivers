# gpusys: a full-screen picture straight to the scan-out, a test build (plan, 2026-12-15)

The owner's words of 16:37:54 on 2026-12-15, at the desk: "You can do the kernel work for full screen in parallel, just
for a test, it doesn't need to go live". This is proposal (k) of `docs/gpusys-app-present.md`, section 6.2: a test build
of XenosGPU, off by default, never for the default. Nothing is built until the lead has read this plan.

Marks: [source] is read in our source at `e807690`, [inferred] is our inference, [not known] is not known.

## 1. What is there already [source]

**The screen surface (B-01, `XenosGPUProtocol.h:77-84`, `XenosGPU_Flip.cpp:432-501`):**
- One client attaches. Only two may: WindowServer under the key `XenosGPUScreen`, or an administrator client under
  `XenosGPUScreenTest` (`XenosGPUClient.cpp:92-110`).
- The kernel seeds the second scan-out buffer (`0x0F800000`, 1920 x 1080 only) with the desktop.
- The client's batches may resolve into that buffer: it is added to the client's regions for the check
  (`XenosGPU_Submit.cpp:142-143`).
- The first `Present` with a completed fence flips to the buffer at the next blank (`armFlip`, b07: fence-gated, not
  ring-gated).
- Every later `Present` is only counted, because the client draws into what is shown: single-buffered.
- Detach, the client closing, a display change or a GPU hang flip the desktop's buffer back (`flipOff`).

**Present and pointer while the surface is shown:**
- The 15 ms present still draws and resolves the desktop into its own buffer, which is not shown then
  (`XenosGPU.cpp:398-406`).
- The pointer is re-presented or drawn into the shown surface (B-02, `pointerTick`).

**Measured by us:**
- B-01: shown after 2 frames, 39,555 presents in 660 s, 10 of 10 kills with the desktop back after 0 ms (2026-12-04,
  `docs/gpu-driver-plan.md:3041`).
- Level 2 has used the screen surface since then.

## 2. What the test build adds

One key, `XenosGPUFullScreenTest`, false or absent by default. It is true only in the test archive's plist.
Without it, the code path is today's.

1. **A full-screen attach.** `kXenosGPUScreenAttach` with argument 1, for an administrator client under
   `XenosGPUScreenTest` (not WindowServer), takes two buffers: the second buffer and the desktop's own. Today's
   argument is 0.
   - The desktop's 15 ms present stops while attached: nothing of the desktop is shown.
   - The pointer watch is not started; nothing draws into the program's picture.
   - Out: the seed fence, as today, and the first back buffer's address.
2. **A double-buffered present.** `kXenosGPUScreenPresent` with the fence of the batch that resolved into the back
   buffer:
   - the kernel flips to that buffer at the first blank after the fence has passed (the existing `flipDuringVBlank`);
   - the client gets the next back buffer's address;
   - a second `Present` before the flip answers `kIOReturnBusy`, and the client waits.

   Both buffers are in the client's regions while attached. That is one more region in `XenosGPU_Submit.cpp:142`.
3. **The way back.** On detach, close, GPU hang or display change:
   - one desktop present is resolved into the desktop's buffer;
   - after its fence, the kernel flips to it;
   - the 15 ms present resumes.

   That is 1 to 2 frames of the old picture, never a black screen [inferred]. The kill case is the same path as B-01's.
4. **Memory before the flip.** Their rule 17 (a cache flush and a wait after a resolve) is **not known** to be needed.
   Our fence follows a `WAIT_UNTIL` 3D idle-and-clean after every batch (`XenosGPU_Submit.cpp:187-188`). The test
   measures it: before each flip the kernel reads 16 bytes in each of 4 rows of the buffer and compares them with the
   colour the test program drew. Off unless the test program asks; counted, not repaired.
5. **Log lines:** attach, detach, the reason for the way back, and every 600 flips the counts (flips, late, refused,
   busy, compare mismatches, the longest wait for a blank).

**Not changed:**
- the check's rules;
- WindowServer's B-01 path and level 2;
- any other kext.

**Base:** XenosGPU at `gpusys/a1-submit-words` (`gs1`'s A1 and the room wait, 0.0.6d2). The App GLD's runs need its
7,680-word batches (row 169). Version 0.0.6d3.

## 3. The test program (gpusys's own, `XenosGPU/test/fs-test.c`, built on the G5)

- As an administrator: open the client and attach full-screen.
- For N frames: one batch clears the EDRAM to a frame colour with a moving bar 64 pixels wide, resolves into the back
  buffer, and fences. The program then calls `Present` with that fence.
- It times each `Present` until the flip has happened (`ScreenStatus` plus the kernel's counts), then detaches.
- Modes:
  - **short:** 600 frames;
  - **long:** 10 minutes;
  - **kill:** SIGKILL in the middle, 10 times;
  - **compare:** item 4 on.
- Output: frames, flips, late, refused, busy, mismatches, median and longest frame time, and the time to the desktop
  after detach or kill.

Quake 3 full screen is the next step and `gpu`'s. The App GLD would attach for a full-screen context and resolve each
frame into the back buffer instead of sending it back through Apple's path. This build only gives it the kernel side.
Whether Quake 3's full-screen start (display capture, a mode of 1920 x 1080 via `r_mode -1`) works on our framebuffer is
**not known**.

## 4. Checks before anything goes to the Xbox

1. **Host:** the fake-kernel tests of XenosGPU with the new mode: attach, present, busy, detach, close, hang, the key
   off (every new branch behind the key, shown by the code path and by a test with the key absent).
2. **G5:** clean build; imports against `XGS1.MKE`'s XenosGPU (no new kernel import).
3. **Archive:** `XGS1.MKE` with only XenosGPU changed: the new executable and `gs1`'s plist with the version and
   `XenosGPUFullScreenTest` plus `XenosGPUScreenTest` true. The test archive is the only one with these keys.
   - Personality keys compared with `gs1`'s (decision 34).
   - Tiger's `mkextunpack`: every other file byte-identical.
   - `kextload -n -t` under a claim.
   - The name is proposed to the lead, not used.

## 5. The run (a sitting: one restart into the test entry, one back; the owner's go; the lead stages)

Criteria, to be written into the queue row before the run:
- **P1:** the boot, health PASS, the key's line in the log.
- **P2, short:**
  - 600 frames, 0 refused, 0 failed flips, at least 95 % of flips in the blank;
  - the desktop back within 50 ms of detach;
  - the owner sees moving bars without tearing, then the desktop.
- **P3, kill:** 10 of 10 with the desktop back within 100 ms, and WindowServer the same process.
- **P4, long:** 10 minutes, no stall or hang line.
- **P5:** compare mismatches recorded (not passed or failed). They decide whether item 4's cache flush is needed.
- **Stop rule:** a black or frozen screen for 5 s, or SSH silent for 60 s, ends the sitting with the restart.

## 6. Order and cost [inferred]

- About one working block for the kernel part and the host tests, and one for the test program, the G5 build and the
  Tiger checks.
- Then one sitting of about 20 minutes.
- Nothing here needs `gpu` before the sitting. After it, `gpu` decides on the App GLD's full-screen path.

## 7. As built (2026-12-15, `350e75e` to `15424a0`; docs/gpusys-log.md)

- The lead's condition: **a watchdog**. With no present for 3,000 ms (key `XenosGPUFullScreenWatchdogMS`, 500 to
  30,000), the driver takes the way back by itself and logs one line ("no present for …"). fs-test's `stall` mode tests
  it.
- **The way back** (detach, close, watchdog) differs from item 3 above. The desktop is presented into the buffer *not
  shown* and flipped in at a blank, once or twice, until the desktop's own buffer shows the desktop. So no frame is torn
  and no stale frame is shown. After 200 ms the desktop's buffer is shown at once.
- **Present waits** outside the gate until its flip has happened (at most 250 ms) and returns the next back buffer. A
  second Present before the flip answers busy.
- **Names:** archive `XFT1.MKE` (`19d4f970…`), proposed entry `ft1` with `FT1.ELF` from the default's `L3T.ELF`; the
  plan's "0.0.6d3" stands.
- **Run:** queue row 173 with `XenosGPU/test/fs1-run.sh`; part 0 (Tiger's checks) PASSED 17:23 on 12-15.

