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

| | One frame in flight (attaches 22 to 34, 13 attaches) | Two frames in flight (attaches 35 to 41, 7 attaches) |
| --- | --- | --- |
| A submit found the ring not yet drained | 0 times | 5 times, in 4 of the 7 attaches; the longest 1,609 us |
| The longest wait from a frame's fence to its flip ("longest wait for a blank") | 32.2 to 34.8 ms | 46.0 to 50.0 ms |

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
