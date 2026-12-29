# The silence of 15:23:28 on dm1: what two frames in flight ask of XenosGPU

gpusys, 2026-12-29, written 15:42 to 15:58 (`date`), for the lead's question (2) of 15:42.
Host only: the source of XenosGPU 0.0.6d15 (`main` `90a9960f`, the same as the boot's), the lead's logger records
`session-baseline/2026-12-15-stallbeacon/watch-38` (beacon.log, kernel.log), queue rows 306 and 309, gpu's
`docs/gpu-inflight-design.md` (`911a0e0e`), and Apple's xnu-792.24.17 `IOLocks.cpp`, `IOCommandGate.cpp` and
`IOWorkLoop.cpp` (public source, read on GitHub, nothing saved).
On the Xbox: one look at 15:48 (gpu's claim, quiet=no): dc2's `system.log` has no line of XenonPE's panic record.
Marks: [S] read in source, [V] in a record, [I] my inference, [?] not known.

## 1. What the kernel saw: the same calls, at other times

- **The same calls in the same numbers.** Every map of the afternoon made 2 submits per present, with one frame or two in flight [V]:
  - 4,043 presents and 8,085 submits per 290 s map;
  - 1,263 to 1,268 presents and 2,525 to 2,535 submits per 150 s demo;
  - 0 present busy, 0 refused calls.
- **What changed with two in flight** [V, kernel.log "full screen test off" and "drain" lines]:

| | dm1, one frame in flight (attaches 10 to 34, 25 attaches; the table first named only 22 to 34) | dm1, two frames in flight (attaches 35 to 41, 7 attaches) | dc2, two frames in flight (row 310, attaches 1 to 10; added 17:00) |
| --- | --- | --- | --- |
| A submit found the ring not yet drained | 0 times | 5 times, in 4 of the 7 attaches; the longest 1,609 us | 0 times in 80,850 submits |
| The longest wait from a frame's fence to its flip ("longest wait for a blank", 22 to 34 only for one frame) | 32.2 to 34.8 ms | 46.0 to 50.0 ms | 45.8 to 54.2 ms |

- Both rows count the same event: `drainNote` (`XenosGPU_Submit.cpp` 219, 299 to 303) adds each submit's "waited" to the boot's count, which is the registry number `XenosGPUDrainWaited`, and to the attach's count, which is the kernel line "full screen test drain (attach N)" (`XenosGPU_FullScreen.cpp` 361).
- So dm1 and dc2 differed in the waits. 4 of 7 attaches against 0 of 10 has a one-sided Fisher chance of 1.5 %, but rests on only 5 waits.
- Row 310 also added gpu's two log tails and another q3config.
- The later flip came on both boots.

- So the GPU now works on frame N+1 while frame N is flipped [I].
- The flip comes up to one blank later. The work loop's tick reaches the flip later, for example while a submit holds the gate [I].
- **The memory is not the sign** [V, beacon.log, 14:40 to 15:23]:
  - free pages fell to about 1,000 in every map (maps 1 to 3 of the soak: 992 to 1,088);
  - active pages reached 45,502 in map 3, against 46,241 in map 4's last datagram.
- **The way the picture stood says the kernel stopped, not only the GPU** [S, with the owner's photo]:
  - If XenosGPU's work loop had run for 2 s after a standing ring, `fullScreenTick` would have declared a GPU hang (`XenosGPU_FullScreen.cpp` 226 to 236). That flips the display back to the desktop's buffer and starts the CPU refresh again (`declareHang`, `XenosGPU.cpp` 418 to 437).
  - After 25 s without a present, the watchdog would have brought the desktop back (`XenosGPU_FullScreen.cpp` 252 to 256).
  - The photo, 16 minutes later, shows frame 250. So XenosGPU's work loop did not run, or the GPU's frames still came, which the network's silence argues against [I].
- **A panic would look the same here** [S]:
  - The panic screen writes its text into the linear framebuffer and into `_gpuMem` (`XenonPE_Panic.cpp` 150 to 156).
  - `_gpuMem` is the desktop's tiled buffer, 0x1F800000 (`XenonPE_GPU.cpp` 247).
  - On the whole screen the display shows 0x0F800000 for every second frame. So for about half of the frames a panic's text is never seen [I].
  - The panic record at 0x08100000 is reported only at XenonPE's start (`XenonPE_Panic.cpp` 129 to 144). On these archives that line is lost from `system.log` (rule 12; my look of 15:48 found none).
  - Whether the record survived the owner's restart is not known [?].

## 2. The candidates, one by one

| | What two in flight asks | The place | Could it stop the whole machine within seconds? | What shows it |
| --- | --- | --- | --- | --- |
| K1 | The flip with interrupts off while frame N+1's draws run. With one in flight the GPU was idle at every flip: the drawing thread waited for the flip | `flipDuringVBlank`, `XenosGPU_Flip.cpp` 57 to 76 (up to 44 register reads and 3 writes with interrupts off), from `fullScreenTick` 269 | **Yes, if** one register read or the CRTC-apply poll does not complete while the GPU is busy. That processor then stays with interrupts off, and the other two stop at their next cross-processor TLB invalidation. Whether a Xenos register read can stall that way is not known [?] | A demo pair: two in flight with the full-screen flip held to a drained ring (a key of a test build, off by default) against without. Only the hang rate tells them apart, so it takes hours. Nothing on this computer shows register timing |
| K2 | The gate held longer, by three threads at once: the drawing thread's submit (an uncached copy of up to 15,360 words, the check, up to 100 ms of drain polling) against the presenter's copy submit, the Present's sleep and both 1 ms timers | `XenosGPU_Submit.cpp` 159 to 169 and 216 to 218, all inside `runAction` (325) | **No.** The gate is a sleeping mutex with interrupts on (`IOWorkLoop::init`: `IORecursiveLockAlloc`). XenosGPU's work loop is its own (`XenosGPU.cpp` 200), not the network's. At worst only the picture stands (it did) | The longest gate hold, by the time base around step 1 to 4, in the drain line (a test build). The records above already show the later flips |
| K3 | A second waiter in the gate: the presenter's fence sleep and the Present's sleep at the same time | `fenceSleepAction`, `XenosGPU_Debug.cpp` 183 to 199; `fullScreenPresentBody`, `XenosGPU_FullScreen.cpp` 137 to 152 | **No** [S]: <ul><li>both enter by `runAction` at depth 1, so Tiger's rule for an interruptible sleep holds (`IORecursiveLockSleep` asserts a count of 1);</li><li>both count under the gate and are woken all at once (`commandWakeup(…, false)`);</li><li>a lost wakeup costs one tick of 1 to 15 ms;</li><li>a stuck sleeper stops only the GLD's threads</li></ul> | A host test with two sleepers, a submit and the two timers in random order, on the model of `test-full-screen.cpp` (on this computer) |
| K4 | The watchdog and the way back while frames are in flight | `XenosGPU_FullScreen.cpp` 252 to 262, `fullScreenEnd` 195 to 203 | **No**: it never came. The silence was 8 s after the attach, and the watchdog is 25 s | Nothing to show |
| K5 | A lock order or a stale pointer between the two threads of one client | `_heapLock` in the gate (`XenosGPU_Submit.cpp` 172, 241; `reapZombies` from the tick); alone elsewhere (`XenosGPU_Memory.cpp`) | **None found** [S]: <ul><li>always the gate first, then `_heapLock`;</li><li>no path takes the gate under `_heapLock`;</li><li>the submit holds a retained source;</li><li>a zombie is freed only with no mapping and its fence passed</li></ul> | Nothing new to test |
| K6 | Not XenosGPU's own: Tiger's TLB-lock hang (rule 12) at a higher concurrency | every submit maps and unmaps the client's command memory in the kernel (`XenosGPU_Submit.cpp` 159, 168), as with one in flight; now the game's, the drawing and the presenter threads run beside it on all three processors | **Yes, as before**: every hang of rule 12 stopped the whole machine. But all of them had PIR 1 running, and dm1 runs PIR 0, 2, 4 | Platform's marks (the lock word's holder) in a demo; or a test build that maps the command memory once per allocation, with no map and unmap per submit, as an A/B |
| K7 | Outside the kernel (gpu's side): a GLD thread at real-time priority spinning on an answer | answers busy or timeout: `fullScreenPresentBody` 124, `waitFence` (`XenosGPU_Debug.cpp` 136) | **Yes**: three threads spinning above the kernel's threads on three processors starve the network and XenosGPU's work loop alike. That fits all four signs (no network, no logger, no watchdog, no panic). Whether Tiger's fail-safe demotes such a thread in time was not read [?] | The GLD's thread policy (gpu). The kernel's refusal count reaches the log only at the attach's end, which map 4 never reached |

## 3. Reading

- In XenosGPU's own code only **K1** stops a machine with its network. K2, K3 and K5 stop XenosGPU alone, and the network then answers. That was not so at 15:23 [I].
- **K6** and **K7** stop the whole machine without a fault in XenosGPU.
- **What would tell them apart next time:**
  - a panic text that can be seen: draw into the buffer the display shows, or point the display at 0x1F800000 first (platform's `XenonPE_Panic.cpp`);
  - the record's line written again later in the boot, as XenosGPU does at frame 50.
- **The night (row 311) does not use this path.** Its GPU client is gs1-submit with the desktop's present. The night has no full screen, no flips with interrupts off from a client and no GLD.

## 4. The K1 test, as a design (written 16:28 on 12-29, not built)

The lead's order of 16:24. A test build of XenosGPU (0.0.6d15 with only the two parts below; the mkext composition rule:
only XenosGPU replaced, in a test archive). No new kernel import (`mftb` and `getProperty` are already used), no 64-bit
division.

- **The key `XenosGPUFullScreenFlipIdle`** (boolean, only in the test archive's personality; absent means off, so every
  other archive behaves as 0.0.6d15):
  - In `fullScreenTick`'s Flip step (`XenosGPU_FullScreen.cpp` 266 to 296), before `flipDuringVBlank`, the flip waits
    until the GPU has done all its work: `fenceCompleted(_fenceSubmitted)`. That fence is written last, after a
    "3D idle and clean" wait, in every submit (`XenosGPU_Submit.cpp` 267 to 278), so the ring is drained and the 3D
    engine idle.
  - The tick holds the gate, so no submit can start between this check and the flip. The interrupts-off window then
    runs with the GPU idle, as it always did with one frame in flight.
  - A held flip polls again after 1 ms and is counted ("held").
  - **The limit:** after 100 ms of holding (under Present's 250 ms wait) the flip goes ahead anyway and is counted
    ("forced"). A session with a forced flip has met K1's condition again, and is reported apart from the others.
- **The measurement, in both arms:**
  - the interrupts-off window's length by the time base (read before `ml_set_interrupts_enabled(false)` and after it
    is restored, `XenosGPU_Flip.cpp` 57 and 76);
  - kept as two maxima, the longest window with the GPU busy and the longest with it idle (`fenceCompleted(_fenceSubmitted)` at the window's start);
  - with the held and forced counts, in the 600-flip line and the off line.
  - This tests K1's premise in every session, with no stop needed: if a register read slows while the GPU draws,
    the busy maximum grows against the idle one. A read that never returns leaves no line, of course.
- **The demo pair**, by the owner's standing word for scripted demos and maps:
  - A: GLD r56b `inflight 2`, the test build with the key off;
  - B: the same with the key on;
  - each a row-307 map (290 s).
- **Each pair shows:**
  - the pictures equal (20, 50, 80);
  - R of A and of B: B's cost, expected between `inflight 1`'s and `inflight 2`'s [I];
  - B's held and forced counts;
  - the two maxima of the window.
- **How many runs** for a rate of one stop in 13 sessions against none:
  - **One arm: 38 sessions of B without a stop** show, at 95 %, that B's rate is below 1 in 13 ((12/13)^38 = 0.048).
    58 sessions show it at 99 %. 38 maps of 290 s are about 3 h 04 min of play.
  - That holds only if 1 in 13 is the rate without the key. One stop in 13 sessions gives a 95 % interval of 0.2 % to
    36 % per session.
  - **Two arms measured alike:** with B at no stop and A at 1 in 13, a one-sided Fisher test at 5 % needs 5 stops in
    A. With 80 sessions in each arm it finds the difference 75 % of the time (120 each: 96 %).
  - Each stop in A ends the boot, and only the owner's power cycle brings it back (rule 12): about 6 power cycles
    for 80 sessions of A.
- **Recommendation:** the measurement first, as a pair of a few sessions. It is cheap and needs no stop. The 38-session
  arm only if the busy maximum shows anything.

## 5. Telling a panic from a hang next time without the owner's eyes (written 16:28)

- **What exists** [S]:
  - XenonPE writes a panic record (magic, text, time base) at 0x08100000 at panic time (`XenonPE_Panic.cpp` 262 to
    282). Its report at the next start is lost on these archives.
  - XenosGPU writes a boot mark (magic "XGPU", the time base at its start) at 0xF000 of its reserved heap,
    0x0820F000 (`claimBoot`, `XenosGPU_Ring.cpp` 1130 to 1160).
  - Its comment assumes that a power-off clears this RAM. That has not been checked.
- **The first question is whether this RAM keeps its words across the owner's power cycle.** It is answered at the
  next restart that happens anyway, with no sitting of its own:
  - at its start, `claimBoot` already reads the old mark, but says nothing when the mark's time base is later than now
    (a mark from an earlier boot);
  - the test build writes one start line ("the boot mark of an earlier boot found: time base T", or "no boot mark") and
    publishes it as a registry number;
  - the start line is kept for frame 50, as the others, so it reaches `system.log`, and a look can read the number by
    `ioreg`.
- **If the RAM keeps its words, the mark for next time:**
  - (a) **A "where" word** beside the boot mark, written by the test build. The tick writes its time base. The flip
    writes 1 before the interrupts-off window and 0 after it. The next start reads the word before its own first
    write and publishes it.
  - (b) **The panic record found at the next start, published as a registry property**, not only as a start line.
    That is platform's change in `XenonPE_Panic.cpp` 129 to 144. XenosGPU could read the magic itself through a
    read-only map, but it is platform's memory.
  - **Then:**
    - the record there: a panic;
    - no record and the word at 1: a stop inside the flip's window (K1);
    - no record, the word at 0 and a tick time base seconds before the end: a stop elsewhere (K6, K7).
  - It fits rule 12's limits: no restart for its own sake (it rides on the owner's power cycle after a stop), no boot
    arguments or NVRAM, no new kernel import, the key and the test build off by default.
- **If the RAM does not keep them:**
  - only a live sign remains. At panic time XenonPE could set the SMC's power light without locks, as it draws the
    screen without them. A hang runs no code, so a changed light means a panic.
  - That needs the owner's eyes at the power cycle, but no reading of the picture.
  - Which SMC command sets the Slim's light is not known [?].
- **A line over the network before the stop:** a panic runs no network code, and without boot arguments Tiger's kdp
  stays off. A polled send from the panic path would need XenonEthernet and XenonPE changed together: not cheap.

## 6. The overlap test and the test build, built (decision 135, 12-29 from 17:02; nothing run)

Decision 135 replaced section 4's plan: first a user program forces the overlap, with no driver change; one test build
carries the key and the marks for a later sitting. Queue row 313 holds the run, its criteria and the readings.

- **The client `ov1-overlap`** (`gpusys/overlap-test`, `XenosGPU/test/ov1-overlap.c` and `ov1-batch.h`; the G5's
  build a1bf666b):
  - It attaches to the whole screen. Thread A, per frame: 8 fills of 1920x1080 (1,776 words), a 480x270 copy
    stretched onto the back buffer (222 words), then Present.
  - Thread B starts on A's signal "copy submitted" and submits two 640x360 fills (444 words) back to back, for 10 ms
    and, unless `--b-strict`, until the flip (at most 100 ms). It counts the flips that came while it submitted.
  - The batches pass the kernel's command check: the host test `test-ov1-batch.c`, 17 of 17.
- **The runner `ov1-run.sh`** (f7b676bb, frozen in gpu-work/gpusys-ov1-frozen2):
  - three arms: `d15` on dc2's 0.0.6d15 with B until the flip, and `off` and `on` on the test build, both with B for
    10 ms alone, so that the two submit alike;
  - V3 per arm, as row 313 has it;
  - 39 dry cases behind fakes as expected.
  - **One fault found by the dry work:** the watchdog count was `grep -ci watchdog`, and every attach line says
    "watchdog 25000 ms". Every session would have failed. It now counts the watchdog's own line.
- **The test build, XenosGPU 0.0.6d16** (`gpusys/flip-idle-test` 0d9b63a6; not for main):
  - The key `XenosGPUFullScreenFlipIdle` (absent: off), read at each attach. With it on, the full-screen flip waits
    until the last submitted fence is done, at most 100 ms, then goes ahead and is counted as forced. The way back
    is never held.
  - The interrupts-off windows of `flipDuringVBlank` and `flipOff`, measured by the time base: the longest with the
    GPU busy and with it idle, with their counts. They are given per attach (a line every 600 flips and at the off)
    and per boot (the registry: `XenosGPUFlipWindowBusyUS`/`IdleUS`, `FlipWindowsBusy`/`Idle`, `FlipHeld`,
    `FlipForced`).
  - The boot mark's start line, and `XenosGPUBootMarkEarlier`: whether the mark at heap 0xF000 is an earlier boot's.
  - The "where" words at 0x0820F010, written uncached: 1 inside a flip's interrupts-off window, 2 inside flipOff's,
    0 outside, and the present timer's last time base and ticks. They are read at the next start of 0.0.6d16
    (`XenosGPUWhereState`, `XenosGPUWhereTicks`).
  - Whether the memory keeps its words through a power cycle is not known; that start line shows it.
  - Built from clean on the G5: XenosGPU 57540a3d, Info.plist d4e958c6, 0 warnings, the same 418 undefined symbols
    as 0.0.6d15 (no new kernel import). No 64-bit division: the µs are 32-bit ticks divided by 50. The Leopard VM's
    build is EQUAL (decision 132, count 1 of 5).
- **The archives** (`fi1-build.sh`, PASS): dc2's XDC2.MKE (4b0ddf8b) with only XenosGPU replaced.
  - XFI0.MKE 4b41c478: XDC2's plist with only CFBundleVersion 0.0.6d16 (the key absent).
  - XFI1.MKE cb619a54: the same with the key true.
  - Both are 514,880 bytes, with header checks PASS; decision 34's keys show only those differences.
  - `fi1-g5-check.sh` PASS on the G5 (mkextunpack, every file).
  - Tiger's no-load link check `fi1-tiger-check.sh` is written (10 dry cases as expected). It runs under gpusys's
    claim on the lead's word, before staging, and loads nothing.
