# gpusys: log

The thread `gpusys`, the system part of graphics (`docs/threads/gpusys.md` in the coordination repository). Set up
on 2026-12-15 with the owner's "Yes, set it up" (09:47:08, the lead's record). Since decision 49 (`gpu` confirmed the
boundary in writing; `THREADS.md`, section 2) it owns `XenosGPU/`, `XenosAccel/` (with `XenosCommandCheck.[ch]`: a rule
change goes through a `shared:` commit both threads read), libxenos' `xenos_client.[ch]`, `xenos_backend_tiger.[ch]`
and `xenos_types.h`, the archive's plist keys of the two Xenos kexts, and `docs/gpusys-*`. Shared with `gpu`:
`XenosGPUProtocol.h`, `XenosGPUDebugProtocol.h`, `XenosCommandCheck.h`, `include/XenosSurfaceQuery.h`,
`include/XenosRegs.hpp`.

Newest first. Clock times from `date`.

## 2026-12-30, 09:03 to 09:22: row 313, arm A (d15) on the pb3 boot: no stop, the condition not reached

The owner's "Yes start the test. I am at the xbox" (09:02:49, at the console), the lead's word of 09:03; the pb3 boot
of 08:58:50; kit gpu-work/gpusys-ov1-frozen3. O1 to O5 PASS. Three sessions of 300 s, no stop: V1, V2 and V4 PASS, V3
FAIL. Flips inside B's window were 83.6, 88.7 and 86.5 % of the frames (at least 90 % wanted). S1 waited for the drained
ring 13,266 times in 615,012 submits (3.0 a frame). S2's and S3's drain lines were written by the kernel, but the kit
kept only the first 12 matching lines (`head -12`, ov1-run.sh line 166) and lost them: a fault of the kit.

## 2026-12-29 20:57 to 2026-12-30 05:00: row 311, the candidate's night on dc2: PASS recomputed; Tiger's check of XFP0 and XFP1; fs-test copied

Row 311 (the owner's "Yes, run it", 16:24:27 on 12-29; the second start on the lead's word of 20:55:18): `dn2-night.sh`
from gpu-work/gpusys-dn2-frozen3 on dc2's boot of 12-29 15:39:42, fork-storm.sh on the three processors, a look every
15 minutes. It ran the whole 480 minutes (to 04:57:08, by its time): 31 looks and the final.
- The script's own lines: N1, N2, N4 and N5 PASS, N3 FAIL, `dn2 night: FAIL`. N3 failed only by L8's rate, which awk
  wrote with this computer's comma ("66,4") and the check takes digits and a point (decision 136).
- Recomputed under LC_ALL=C (`dn2-rejudge.sh`, frozen 983b47c6): every L8 rate 66.3 to 66.5 a second, N1 PASS (the
  heartbeat gap 3 s, the ping reply gap 0.6 s where the script read 1,0 s, 138,716 replies), N3 PASS: `PASS`.
- So: no hang, no GPU hang or stall line, no panic.log, three processors, the client 1000 of 1000 at every size with
  0 lost at every look, the storm alive (14,225 bursts), health PASS, crash reports 22 as at the start.
- Then, on the lead's word of about 02:20, under my own claim (04:58:44 to 04:59:44): `fi2-tiger-check.sh` (frozen,
  1d10d8d6) PASS, T1 to T7, on dc2's running boot; `fs-test` 6e28459e copied into `~/osx360-gpusys/hold/` (a new
  folder; the md5 and the exec bit checked there; not run). Nothing loaded, unloaded or staged.

## 2026-12-30, 01:52 to 02:16: decision 138's host work: row 315's program, row 313 on pb3, XFP0 and XFP1 (nothing on the Xbox)

The lead (01:51): platform's panic buffer (XenonPlatform 0.0.5d34, `XPB2.MKE` and `XPB3.MKE`, rows 314 and 315);
the sitting's order pb2, pb3, then row 313's first arm on the pb3 boot. Row 311's night ran on meanwhile, untouched.
- (1) Row 315's held picture: `fs-test hold SECONDS` (`gpusys/default-candidate` 3ef929b1): one green frame into the
  attach's first back buffer, one present, the line `HOLD 0x0f800000` once the kernel says it is shown, no present for
  SECONDS, the detach; output unbuffered. Host test 36 of 36; the G5's build 6e28459e; `fs-hold-dry.sh` 20 of 20 cases
  through a time-stamping pipe (the HOLD line 0.03 s after the start, the end 20.00 s after it, one present). For
  platform: `FSCMD='sudo osx360-gpusys/hold/fs-test hold 20'`, as root; not yet on the Xbox (one copy under my claim).
- (2) Row 313's runner on pb3's XenonPlatform: `ov1-run.sh` 3309fbbd, frozen in gpu-work/gpusys-ov1-frozen3 (11b232b7):
  the start check O5 (kextstat's (0.0.5) or (0.0.5d34), the two keys Yes, XenonPanicBufferSize 4096, Result 0,
  ScreenFrontArmed 1). Dry runs with this computer's own locale: the 38 earlier cases unchanged, 7 new ones as designed.
- (3) Arms B and C rebased: `XFP0.MKE` 803d93b2 and `XFP1.MKE` 8f55ad76 (`gpusys/flip-idle-test` 6b998b61): XPB3 with
  only XenosGPU replaced by 0.0.6d16. `fi2-build.sh` PASS, `fi2-g5-check.sh` PASS; Tiger's check `fi2-tiger-check.sh`
  (bf5e2874, 10 dry cases) not run. Not staged before row 315 has passed.
- A finding for platform (notes/platform.md, 02:15): kextstat showed XenonPlatform `(0.0.5)` on dc2's boot, and pb2's
  and pb3's plists say 0.0.5, so platform's B1 line `(0.0.5d34)` would very likely FAIL on a correct boot.
- The lead: RAM does not survive the owner's power cycle (measured 11-25), so 0.0.6d16's boot mark and "where" words
  cannot read a stopped boot after it; they are left out of the next build.

## 2026-12-29, 17:02 to 17:34: decision 135, the overlap test and the test build (host only, nothing run)

The lead (decision 135, 17:02): (1) the overlap test client, its runner dry-run, and a row; (2) one test build of
XenosGPU for a later sitting; (3) in the row, how the readings separate. Details in
`docs/gpusys-inflight2-kernel.md`, section 6; the run is queue row 313.
- (1) `gpusys/overlap-test`: `ov1-overlap` b7e9d0db (the G5's build a1bf666b; the host test 17 of 17) and
  `ov1-run.sh` f7b676bb, with three arms (d15, off, on), frozen in gpu-work/gpusys-ov1-frozen2. 39 dry cases as
  expected, 0 real ssh calls. The dry work found one fault: every attach line matched the watchdog count. Fixed.
- (2) `gpusys/flip-idle-test`: XenosGPU 0.0.6d16 (0d9b63a6). The G5 build 57540a3d, the VM's EQUAL, no new import.
  The archives XFI0.MKE 4b41c478 (the key absent) and XFI1.MKE cb619a54 (the key true) from XDC2 with only XenosGPU
  replaced (a3c841ca): checked on this computer and on the G5, PASS. Tiger's link check is written, not run.
- (3) Row 313: a stop with the key off and none with it on = K1. Stops in both = the submit's spin under the gate.
  No stop with the condition reached = the overlap alone is not enough. A run failing V3 says nothing.

## 2026-12-29, 16:59 to 17:01: the waits for a drained ring, dm1 against dc2 (host only, from the records)

The lead: my "4 of 7" against gpu's dc2 registry numbers after row 310's ten maps (XenosGPUDrainSubmits 81,610,
Waited 0).
- **The same event, counted twice:** `drainNote` (`XenosGPU_Submit.cpp` 219, 299 to 303) feeds the boot's count
  (the registry's `XenosGPUDrainWaited`) and the attach's count (the kernel line "full screen test drain (attach N)",
  `XenosGPU_FullScreen.cpp` 361) from the same flag. My "4 of 7" came from that kernel line, in watch-38's kernel.log.
- **dc2's ten maps:** the same line, in watch-39's kernel.log, says 0 waited in each of attaches 1 to 10 (8,085
  submits each), in agreement with gpu's 0.
- **So the boots differed:**
  - dm1: 5 waits in 4 of 7 two-frame attaches (35, 37, 39, 40; the longest 822 to 1,609 us);
  - dm1 with one frame in flight: 0 in 25 attaches (10 to 34);
  - dc2: 0 in 10;
  - a one-sided Fisher chance of 1.5 % per attach, on 5 events. Row 310 also had gpu's log tails and another q3config.
- **The later flip** ("longest wait for a blank") is the same on both boots: dc2 45.8 to 54.2 ms, dm1 46.0 to 50.0
  ms, against 32.2 to 34.8 ms with one frame.

## 2026-12-29, 16:24 to 16:29: the K1 test and a mark for panic or hang, as designs (host only)

The lead (16:24:34): the owner's "Yes, run it" (desk 16:24:27) for row 311 on this boot, started at about 21:00 on
the lead's word after gpu's soak. Until then: (1) the K1 test as a design; (2) a cheap mark to tell a panic from a hang
next time. Both are in `docs/gpusys-inflight2-kernel.md`, sections 4 and 5.

- **(1) The K1 test:**
  - the key `XenosGPUFullScreenFlipIdle`, off by default: the full-screen flip waits until the last submitted fence is
    done, so the interrupts-off window runs with the GPU idle; after 100 ms it goes ahead anyway, counted as "forced";
  - in both arms, the window's longest time with the GPU busy and with it idle;
  - the runs: 38 sessions of B without a stop show B below 1 in 13 at 95 % (58 at 99 %), about 3 h of play. That
    rests on 1 in 13 being right (one stop: 0.2 % to 36 %);
  - two arms measured alike need about 80 sessions each (75 %), with about 6 power cycles by the owner in A;
  - first the measurement, in a few pairs.
- **(2) The mark:**
  - XenosGPU's boot mark at 0x0820F000 already holds its boot's time base. One start line in a test build ("the boot
    mark of an earlier boot found", or none) says at the next restart, with no sitting of its own, whether this RAM
    survives the owner's power cycle.
  - If it does, a "where" word beside it (the tick's time base; 1 inside the flip's window) and the panic record
    published by platform tell a panic, K1 and the rest apart.
  - If it does not, only the SMC's light set at panic time is left: the owner's eyes, but no reading of the picture.
- Row 311's state: the owner's words given. A timed check is set for 20:55.

## 2026-12-29, 15:42 to 15:58: the silence of 15:23:28 on dm1: row 311 for dc2, and the kernel side (host only)

The lead (15:42): dm1 went silent at 15:23:28, about 8 s into gpu's soak map 4 (GLD r56b, two frames in flight); the
owner restarted, dc2 since 15:39:41. (1) Row 298 for a dc2 boot; (2) what two frames in flight ask of XenosGPU.

- **(1) Row 311** (`XenosGPU/test/dn2-night.sh`, `gpusys/default-candidate` `92025a75`; frozen
  `gpu-work/gpusys-dn2-frozen/`, `feeaad77`, r-xr-xr-x): row 298's night with B1 for dc2's boot (1798555181,
  hw.memsize 285212672) and B5 also counting a Quake3 process (gpu's row 310 plays on this boot). N1 to N5 keep their
  numbers: the load is a3p's, which ran 420 minutes with 272 MiB; on 272 MiB XenosGPU's contiguous buffers are back at
  256 MiB and above. The pageouts are recorded, not judged. Dry run: 36 cases as designed (row 298's 35, plus a
  running game: B5 FAIL, nothing started, released), 0 real ssh calls. Row 298 marked not run.
- **(2) The kernel side** (`docs/gpusys-inflight2-kernel.md`):
  - With two in flight the kernel saw the same calls (2 submits a present, 0 busy, 0 refusals). Only their timing
    changed: in 4 of 7 attaches a submit found the ring not yet drained (0 of 13 with one in flight), and the
    longest fence-to-flip wait rose from 32 to 35 ms to 46 to 50 ms. The memory was not new in map 4: free pages
    near 1,000 in every map.
  - XenosGPU's own way back (2 s for a standing ring, 25 s watchdog) would have changed the picture; the photo at
    15:39 still showed frame 250, so its work loop did not run: the kernel stopped, not only the GPU.
  - A panic is not excluded: its text goes only into the desktop's buffer 0x1F800000 (`XenonPE_GPU.cpp` 247),
    which on the whole screen is shown every second frame, and the record's start line is lost on these archives (my
    look of 15:48: none).
  - Candidates:
    - K1 is the only one in XenosGPU's own code that stops the machine with its network: the flip with interrupts
      off (`XenosGPU_Flip.cpp` 57 to 76) now runs while frame N+1 draws, if a register read can stall then [?].
    - K2 (the gate held longer), K3 (two sleepers in the gate) and K5 (lock order) stop XenosGPU alone.
    - K4 (the watchdog) never came.
    - K6 (Tiger's TLB-lock hang, through the per-submit map) and K7 (a GLD thread at real-time priority spinning,
      gpu's side) stop the whole machine without a XenosGPU fault.
- On the Xbox: one look (15:48, gpu's claim, quiet=no). My guard read only the status's first line; the claim said
  quiet=no, so the look was allowed, and the guard now reads the whole status.

## 2026-12-29, 12:37 to 12:57: row 298, the candidate's night, written before its run (host only, not run)

The lead (after 12:37): prepare the candidate's night for this dm1 boot as a row, host only; it runs only on the
owner's own words (asked 12:34, no answer yet) and the lead's word after them.

- **The night** (`XenosGPU/test/dn1-night.sh`, `gpusys/default-candidate` `5226624a`; frozen
  `gpu-work/gpusys-dn1-frozen/`, `048988b6`, with platform's `fork-storm.sh` `9af90e4f` and the health script
  `16dd8795`): a3p's load and length (row 88a: `fork-storm.sh`, 420 minutes; the script allows 420 to 480) on
  dm1's second start, with what the Xenos driver adds (`docs/gpusys-default-candidate.md` section 5):
  - XenosGPU presents the desktop all night. Level 2 is not part of it: it needs gpu's GLD install for a session,
    which this boot does not have. The night needs nothing the boot does not have: no restart, no install.
  - A look every 15 minutes, by a new SSH login: the pointer moves first (gpu's `saver-wake` `310a660e`, read from
    gpu's G5 folder; it ends a running saver, rows 133 and 143; whether it keeps the saver from starting is not
    known, so each look records the saver before and after); then `gs1-submit --sizes 1,4096,7680 1000` as rows
    281 and 293; the processors, the desktop, crash and panic logs, the storm, XenosGPU's frames and counters, its
    log lines since the last look (across the log's rotation), vm_stat, the logger's pid and CPU time.
  - Ping every 0.2 s and a heartbeat every 2 s on the PC; 300 s without a heartbeat is a hang (as row 226).
- **Start checks** B1 to B7, any FAIL and nothing starts. **Pass lines** N1 to N5, computed by the script:
  - N1 no hang: the 420 minutes ran out, every look answered at the first try, the heartbeat's and ping's longest
    gaps at most 60 s.
  - N2 the system: the start's pids, no panic.log, three processors, no new crash report.
  - N3 the GPU: the client 1000 of 1000 at each size, lost 0, at every look; 0 GPU hang and 0 stall lines; the
    present risen and at least 10 frames a second between looks (a floor: 66.7 at rest, not measured under the
    storm); no full-screen attach.
  - N4 the storm at least 10 bursts a minute (a3p 29.5); the move at every look, no saver after it.
  - N5 HEALTH PASS.
- **A STOP** at a break (the storm stopped, the final look, health, release). **A hang or no answer**: nothing more
  is sent to the Xbox; the record keeps the last heartbeat, ping and the lead's logger's status and last lines, read
  on this computer only (never its command line).
- **Dry run** behind fakes of ssh, ping, the desk, health and a logger folder, the night scaled to one minute (looks
  every 10 s): 35 of 35 cases as designed, 0 calls to the real ssh. Two faults found and fixed by the dry run
  before the freeze:
  - a final look right after a STOP failed the rate lines with no time between the looks (now judged only over at
    least 60 s since the last look, else recorded);
  - the lead's early end gave "FAIL" (now "ENDED EARLY", not a pass).
- **Not known until it runs:** how the storm changes the desktop's present and the client's rates on this boot;
  whether the pointer move keeps the screen saver away.

## 2026-12-29, 11:19 to 11:22: row 293 PASSED: not the logger

The lead (11:19): the logger stopped ("PASS stop" 11:19:24). Row 293 ran 11:19:53 to 11:21:22 from the frozen kit
(`f328b2db`): "dm1n run: PASS", 57 PASS, 0 FAIL; L1 (no pid 3928, nothing naming beacon) and L2 PASS; D5 recorded:
7 full-screen attaches first and after (gpu's maps 289 to 291 and demo row 294 since row 288), none during the run.

| 7,680 words, five runs | row 281 (10:39, no logger) | row 288 (10:56, logger) | row 293 (11:20, logger stopped) |
| --- | --- | --- | --- |
| rates (frames a second) | 31.4 to 34.9 (median 33.4) | 16.4 to 21.8 (median 18.9) | 17.4, 17.4, 21.1, 19.1, 17.1 (median 17.4) |
| waits of a millisecond (of 1000) | 803 to 843 | 976 to 997 | 993 to 999 |
| the submit call's p90 (us) | 3124 to 3160 | 2991 to 3008 | 2991 to 2997 |
| longest gaps, median (ms) | 129.8 | 209.4 | 193.3 |
| full-screen attaches on the boot | 0 | 3 | 7 |

- The outcome by the rule fixed before: "not the logger: the demo's or the touch's leftover"; the second line agrees
  (waits median 996). The pass lines held (median 193.3 at most 315.15, maximum 306.2 at most 387.60; controls 17.2
  and 30.3); HEALTH PASS.
- What it does not show: row 280 on dc2 was slow too, with 0 full-screen sessions (and the logger), so a full-screen
  leftover alone does not explain dc2. On this boot only row 281's state differs: the boot's first reading, 0
  full-screen sessions, right after firmware's 10-minute hold of 96 MiB (10:28:47 to 10:38:49), before firmware's
  160 MiB touch (10:51). Which of these made row 281 fast is not known; the six 272 MiB readings were all slow.
- What would separate them: the five as the first thing on a fresh boot (no logger, no full-screen session), then
  again right after a hold like firmware's; on the lead's word.

## 2026-12-29, 11:01 to 11:05: decision 127: row 293 written; why the logger could raise the millisecond waits

**Row 293** (the next free number by Python; gpu holds 289 to 292): the five again on dm1's boot of 10:09:47 after the
lead stops its logger. `dm1n-run.sh` (default-candidate `2414322e`, frozen `gpu-work/gpusys-dm1n-frozen/`, `f328b2db`):
L1 the logger stopped (pid 3928 not alive first nor after, nothing naming beacon in both); D5's attach count recorded,
not judged; the outcome: the median of the five 7,680-word rates at least 28 "the logger slowed it", below 24 "not the
logger: the demo's or the touch's leftover", between undecided; the second line: the waits' median at most 900 "as
without the logger", at least 970 "as with it", and whether the two agree. Dry runs PASS as written. It runs on the
lead's word after its stop.

**Why the logger could raise the waits (by reading; host only):**
- This client is not full screen, so its wait is one uncached look at the fence and then `IOSleep(1)` loops
  (`XenosGPU_Debug.cpp` 134 to 150; `fenceSleep` answers Unsupported outside the full screen, 178 to 181). IOSleep(1)
  does not round up to a clock tick: 1.003 to 1.034 ms a sleep in the probe of 12-27 (`gpu-work/gpusys-fo11/probe/`), and
  the waits' median 1010 to 1012 us in rows 280, 281 and 288 alike. The logger does not lengthen a wait.
- It changes how many submissions find their fence unwritten at the first look, about 30 us after the call returns
  (the wait's shortest round trip less the call's shortest: 3023 - 2989 us on dc2). The write pointer is written only at
  the end of the call (`XenosGPU_Ring.cpp` 326), so the GPU's batch (7,680 words plus about 170 of prefix, suffix and
  display state; its time on the command processor is not measured) must finish in those ~30 us to save the sleep.
  Without the logger that happened in 16 to 20 % of the submissions, with it in 0.3 to 2.4 %: the batch lies at that
  edge, and a small delay of the GPU turns a no-sleep into a sleep of 1 ms.
- Two ways a 100-a-second sampler on each processor could do that; neither is shown:
  1. Memory traffic: the GPU fetches the ring and the fence through the same memory as the processors. Against it: the
     CPU's own uncached work in the call did not slow with the logger (the call's median 2984 to 2995 us in row 288,
     3015 to 3019 us in row 281).
  2. The desktop's present: XenosGPU's 60 Hz present timer runs on its work loop and draws only on a drained ring; the
     client's batch begins with WAIT_UNTIL 3D idle (`XenosGPU_Submit.cpp` 256). A present that lands just before the
     batch makes the batch wait behind the screen copy; a present that finds the GPU busy is skipped (the frames drop).
     The samplers' wakeups move the work loop's and the client's threads in time.
  - Not explained by either: in row 281 the slowest tenth of the calls was about 140 us longer, and the no-sleep
    submissions were among them (the round trip's p10 3176 us). What would show it: a record per submission (call time,
    the wait, whether a present ran between), which gs1-submit does not keep.
- **The play path shares the work loop:** for a full-screen client the fence wait is not IOSleep but `commandSleep` in
  the gate, woken by the fence timer 1 ms after it is armed (an IOTimerEventSource on XenosGPU's work loop,
  `XenosGPU_Debug.cpp` 183 to 199); the desktop's present timer and the full-screen watchdog (25 s) are timers on the same
  work loop. Anything that delays the work loop's thread delays all three; the game's present thread waits there for
  each frame's fence. Whether a 100 Hz sampler delays that thread is not known; the play's own wait times would show it.

## 2026-12-29, 10:51 to 10:59: row 288, row 281's five again on the same dm1 boot with the lead's logger

The lead (10:51): the logger runs on dm1 since 10:48:47 (row 286, watch-37, kmem=1); repeat row 281's five with it
and fix the attribution before the run. Row 288 (287 is firmware's hold; my script's claim and release text said 287:
a desk note of 10:59 corrects it). `dm1l-run.sh` (default-candidate `c67bde31`, frozen `gpu-work/gpusys-dm1l-frozen/`,
`00d6f7ee`): row 281's script with L1 (the logger's pid 3928 alive first and after), L2 (the boot of 10:09:47) and the
rule: the median of the five 7,680-word rates below 24 the logger, above 28 the memory, 24 to 28 undecided.

Ran 10:56:40 to 10:58:09: "dm1l run: FAIL" by D5 alone, 57 PASS. Record `gpu-work/gpusys-dm1l-run/` (never committed;
it holds the logger's command line, which names an account: never copy it out).

| 7,680 words, five runs | row 281 (dm1, 10:39) | row 288 (dm1, 10:56) | row 280 (dc2, logger) |
| --- | --- | --- | --- |
| rates (frames a second) | 31.4 to 34.9 (median 33.4) | 18.9, 18.7, 21.8, 20.4, 16.4 (median 18.9) | 18.3 to 20.6 (median 19.6) |
| waits of a millisecond (of 1000) | 803 to 843 | 976 to 997 | 991 to 997 |
| the submit call's p90 (us) | 3124 to 3160 | 2991 to 3008 | 3001 to 3011 |
| longest gaps, median (ms) | 129.8 | 209.4 | 210.1 |
| the 4,096-word gap (ms) | 16.5 in all five | 30.3 in three | 30.5 to 30.6 in three |

- The pass lines held (D9 median 209.4 at most 315.15, maximum 242.0 at most 387.60; D10 17.3 and 30.3); 5,000 of
  5,000 at each size; L1 PASS (the logger's CPU time 1.01 to 1.12 s over the run), L2 PASS; pageouts 902 before and
  after; the heap all free; HEALTH PASS.
- D5 FAIL: XenosGPUFullScreenAttaches 3 first and after: gpu's demo (row 285, 10:41 to 10:46) attached three times
  before the run, none during it. D5 was written for the boot's first reading.
- By the rule fixed before: "the logger explains it". **But three things changed between rows 281 and 288, not
  one:** gpu's demo (three full-screen sessions), the logger (10:48:47), firmware's 160 MiB touch twice (10:51:36 to
  10:51:41, pageouts +648). Shown: the memory size alone does not give the 1.7 (the same 366 MiB boot fell back to
  dc2's numbers in every measure). Not shown: which of the three. The logger is the likeliest by row 280 and the six
  272 MiB readings, all with a logger. The separating step on this boot: the logger stopped and the five again (about
  90 s), on the lead's word. My rule should have named the other changes on the boot as a void; a lesson for the next.
- gpu's demo (the lead, 10:56): 30.4 fps on dm1 without the logger (row 285) against 29.0 on dc2 with it (row 282),
  1.05 times: the demo does not show the synthetic load's difference.

## 2026-12-29, 10:43 to 10:47: dm1's faster 7,680 words: memory or the logger? (host only, from the records)

The lead's question (10:43). From my records, nothing run.

**What the "rate" is.** D8's rate is the desktop's new frames a second while the client submits, not submissions:
1000 submissions of 7,680 words take 4.03 to 4.04 s on dc2 and 3.89 to 3.92 s on dm1 (4 % less).

| 7,680 words, five runs | dc2 (272 MiB, the logger watch-35 running) | dm1 (366 MiB, no logger) |
| --- | --- | --- |
| the submit call, median (us) | 2994.1 to 3000.2 | 3015.2 to 3019.3 |
| the submit call, p90 (us) | 3001.1 to 3010.6 | 3123.7 to 3160.2 |
| submissions whose wait slept 1 ms or more (of 1000) | 991 to 997 | 803 to 843 |
| desktop frames (in the stream's time) | 74 to 83 | 122 to 136 |
| the 4,096-word longest gap (ms) | 30.6, 30.5, 30.6, 15.9, 15.4 | 16.4, 16.5, 16.5, 16.5, 16.5 |

- The factors: 1 word 66.8 against 65.0 a second (median of five; 0.97), 4,096 words 64.7 against 64.6 (1.00), at rest
  66.7 against 66.8 (1.00); only 7,680 words differ, 19.6 against 33.4 (1.70).
- The CPU's part is not faster on dm1: the call's median is 17 us longer, its slowest tenth about 140 us longer. What
  changed is the GPU's side: on dm1 16 to 20 % of the fences are written at the wait's first look (0.3 to 0.9 % on dc2),
  and the desktop's frames get through more often.
- The other 272 MiB readings at 7,680 words, all with a logger running by the desk log: r64 (watch-14) 997 waits,
  19.5 frames a second; fo11 (watch-23, 285,212,672 bytes) 995, 21.8; pp2's control (watch-27) 992, 19.7; st1 (watch-33)
  991, 17.6; dc1 (watch-34) 996, 17.8; dc2 (watch-35) 991 to 997, 18.3 to 20.6. The 4,096-word gap was 30.4 to 45.6 ms in
  most of them. **No 7,680-word reading of mine on 272 MiB without a logger exists:** 7,680 words came with 0.0.6d10's
  64 KiB ring (12-27), and the logger ran on every such boot. Whether each logger read kernel memory (kmem=1) is in the
  lead's records, not mine.

**The submit path (0.0.6d15), and what could depend on the memory or the logger:**
1. The client's words are read from its buffer through a new cache-inhibited map each call (`XenosGPU_Submit.cpp`
   159 to 168: `source->map(kIOMapInhibitCache)`, 7,680 uncached reads, about 0.39 us a word); the map enters and removes
   Tiger's page table entries (the hash table Tiger sizes by its memory). CPU side, inside the call: its median did not
   change, so not this.
2. The check, then the words written one by one into the uncached ring at 0x08200000 (the same address on both); the
   write pointer is written only at the end (`XenosGPU_Ring.cpp` 326), so the GPU starts the batch after the call. The
   batch begins and ends with WAIT_UNTIL 3D idle (`XenosGPU_Submit.cpp` 256 and 267): a desktop present still drawing
   holds the client's batch back.
3. The wait (`XenosGPU_Debug.cpp` 123 to 150): one uncached look at the fence, else about 1 ms asleep (commandSleep in the
   gate, or IOSleep(1)). It is the GPU's progress that differs.
- So the candidates are outside our code: the GPU's reads of the ring and its 3D work against the memory traffic of
  three processors (the logger's reads of kernel memory are such traffic), or when the desktop's present lands against
  the client's batch (a busy processor moves it). Whether the memory controller treats 366 MiB differently is not known.

**The cheapest test that separates them on one boot** (what I would run; not written as a row):
- On the next dc2 start (the stick's default): six readings of 20 s each (gs1-submit `--sizes 1,4096,7680 1000`, as
  rows 280 and 281), the lead's logger stopped and started between them: stopped, running, stopped, running, stopped,
  running (a stop and start on 272 MiB is proven). Each reading records the waits of a millisecond and the desktop's
  frames at 7,680 words, the 4,096-word gap, vm_stat's pageouts, and `ps` of the logger. About 4 minutes, no restart
  beyond that start.
- Written beforehand: the logger is the cause if the three stopped readings give at most 900 waits and at least 28
  frames a second and the three running ones at least 980 and at most 23; the memory if all six give at least 980 and
  at most 23. Anything else: neither shown.
- On dm1 the counterpart (the logger started) is barred on a dm1 boot without the owner there. A complement without a
  restart on the running dm1 boot: the same readings while firmware's hold wires 96 MiB (Tiger left with about 270 MiB
  free): unchanged, the free memory is not the cause (the layout and the hash table stay as they are).

## 2026-12-29, 10:39 to 10:42: row 281 PASSED (the GPU reading with 366 MiB, dm1's second start)

Branch gpusys/default-candidate `5c0bcd00`, the frozen kit `gpu-work/gpusys-dm1-frozen2/` (`9e4b2799`), XDC2's drivers
(XenosGPU 0.0.6d15, XenosAccel 0.0.5d1), dm1's second start (booted 10:09:47, 366 MiB, three processors, a cache boot;
the stick's default dc2). Claimed 10:39 after firmware's release of row 279, run 10:39:50 to 10:41:19, released 10:41.
"dm1 run: PASS", D1 to D13, 0 FAIL lines; record `gpu-work/gpusys-dm1-run/` (never committed).

| Size | dm1: the longest gaps, five runs (ms) | dm1: rates (a second) | dc2, row 280 (gaps; rates) |
| --- | --- | --- | --- |
| 1 word | 15.2, 15.1, 17.2, 17.2, 15.1 | 64.6 to 65.4 | max 17.2 |
| 4,096 words | 16.4, 16.5, 16.5, 16.5, 16.5 | 64.5 to 65.2 | max 30.6 |
| 7,680 words | 144.9, 195.3, 81.2, 129.8, 128.9 (median 129.8) | 31.4 to 34.9 | 246.5, 177.6, 258.4, 161.5, 210.1 (median 210.1); 18.3 to 20.6 |

- Limits (1.5 times dc2's): median 315.15, maximum 387.60, controls 25.80 and 45.90: all met.
- 5,000 of 5,000 accepted and completed at each size, lost 0; no stall line, no refusal; the rest rate 66.8 a second;
  0 full-screen attaches; the accel values equal to 12-15's; HEALTH PASS (crash logs 22, not compared with a count
  before); the same desktop by pid.
- D13: the platform publishes XenosGPUHeapBase 136,314,880 and XenosGPUHeapSize 132,120,576; 0 "overlaps Tiger's memory"
  lines; XenosGPUTigerMemory absent; XenosGPU's heap 120,704 KiB, all free, 0 allocations (the ring at 0x08200000, the
  screen buffer at 0x0F800000), as on dc1 and dc2.
- Reported, not judged: at 7,680 words dm1 is faster than dc2 (rates about 1.7 times, gaps about 0.6 times). Why is not
  known; more of Tiger's memory for the client (less paging) is a guess, and vm_stat's pageouts during the runs would
  show it. One run on each boot.
- Not covered: no full-screen client and no level 2 on this boot; the stall of dm1's first start (inside the lead's
  logger's start) is not touched by this row.

## 2026-12-29, 10:22 to 10:25: row 281's script corrected before its run (host only)

The lead (10:22): dm1's second start runs since 10:09:47 without the lead's logger; the stick's default is dc2 again
(the owner's "Yes, put the default back to dc2", 10:10:12); firmware's row 279 claims first, row 281 follows its
release; at the first command without an answer stop and send nothing more. The first kit would have failed D1 (it
judged kboot.conf's default `dm1`) and sent a clean-up after a missing answer. `dm1-run.sh` corrected (default-candidate
`5c0bcd00`, frozen `gpu-work/gpusys-dm1-frozen2/`, `9e4b2799`, r-x; health `16dd8795`): D1 records the default and
names dm1 by hw.memsize 383,778,816 with D2's kexts; the limits to two decimals (315.15, 387.60, 25.80, 45.90; the lead's
315.2 was rounded); a command without an answer stops the run with no further command to the Xbox; ssh sessions end
after about 15 s without an answer. Dry runs, 0 real ssh: good and kboot dc2 PASS; 272 MiB FAIL; the bounds at the real
record PASS and 0.01 above FAIL; no answer at five places: stopped, 0 calls after it, one release. Row 281 carries the
correction (NF 7, only that row changed).

## 2026-12-29, 10:08 to 10:10: the dm1 stall, the lead's three questions, by reading (host only)

The lead (10:08): dm1's boot of 09:58:40 (366 MiB, XDC2's drivers) stalled about a minute in, the kernel alive (the
owner: desktop there, pointer moves); ram1's 366 MiB with XL3S's drivers ran 69 min with the logger. Read in
gpusys/default-candidate (XenosGPU 0.0.6d15, XenosAccel 0.0.5d1) against XL3S's b23 `8903ba4` and XenosAccel `960d431`:

1. **Fixed addresses.** With `XenosGPUTigerMemory` absent (dc2, dm1) XenosGPU takes no memory from Tiger's map for the
   GPU: the heap is XenonPE's published 0x08200000 to 0x10000000 (`XenosGPU_Ring.cpp` 105 to 160: the ring at +64 KiB
   with the 64 KiB ring, the marker, the vertices and the fences in the first 128 KiB); the second screen buffer must
   be 0x0F800000 (the heap's top 8 MiB); the scan-out is read from the display register and must be 0x1F800000
   (`XenosGPU.cpp` 187), Tiger's linear framebuffer 8 MiB below it; registers at 0xEC800000 and 0xED0A0000. A
   full-screen client maps 0x1F800000 and 0x0F800000 at its attach only. None of it lies in the new bank (0x02000000
   to 0x07E00000); the nearest is the heap, 4 MiB above its end, with OpenBIOS and the panic record between. One
   address the firmware leaves: CP_ME_PS_EVENT_ADDR 0x01B7C002 (physical 0x01B7C000, Tiger's bank 0 in both layouts)
   in 15 dumps at load, 0 in all 171 dumps after 100 presents and 3 at a stall: XenosGPU's start clears it, and it sets
   it only with `XenosGPUPsEvent` (absent). VS_EVENT_ADDR and CF_EVENT_ADDR 0 in every dump (290, 311).
2. **Against XL3S's versions:** the heap's reserved part 64 -> 128 KiB (inside the heap); the submit buffer by
   IOMalloc 16 -> 60 KiB and a new 4 KiB handle array (kernel virtual memory, no physical address); the full-screen
   maps at an attach (0 attaches on dc2); a fence timer. No contiguous allocation from Tiger in either (that path is
   only behind `XenosGPUTigerMemory`). XenosAccel: one 4 KiB IOMalloc in both; 0.0.5d1 adds only log counters.
3. **Address widths in our writes:** whole 32-bit words: CP_RB_BASE (0x0700) gets the ring's physical address
   (`XenosGPU_Ring.cpp` 1020), CP_MEM_WRITE's address word is the address with the swap in its 2 low bits, the copy
   destination the scan-out's address, and the scan-out at 0x1F800000 (above 256 MiB) works today. No 28-bit field and
   no "below 256 MiB" test, but the heap's end at 0x10000000 (the screen buffer's place). The chip's own limits are not
   in our sources.

So by reading, nothing of the two kexts lies in or relies on 32 to 126 MiB. Not excluded: other drivers' DMA in the
new bank, the map's two ranges "not available; owner unknown" (0x02000000 to 0x047FFFFF, 0x05000000 to 0x055FFFFF)
now given to Tiger (firmware's side), and the logger's reads of kernel memory on a new layout.

## 2026-12-29, 10:01 to 10:06: the kernel side's milestones for the owner (host only)

The lead (10:01): the desk is the lead's with quiet=yes; dm1 booted 09:58:40 with 366 MiB and lost SSH at 10:00:04
(cause not known); row 281 waits, nothing of mine ran on dm1. Written for the owner's question of about 10:00:
`docs/gpusys-kernel-milestones.md` (`6b2d7c39`): seven milestones with what exists, what is missing, what each depends
on and working days marked measured or judgment; the kernel side alone about 6 to 14 working days plus nights.

## 2026-12-29, 09:39 to 09:41: row 280 step 4, the dc2 reading: PASS

The dc2 boot of 09:38:26 (the owner's "Yes, run row 277 and then switch to dc2", 09:27:00), first after the lead's look.
`dc2-run.sh --run` from the frozen kit (`7111f608`), 09:39:43 to 09:41:14, gpusys's claim and release. **"dc2 run:
PASS", D1 to D12, 54 PASS lines.** Record gpu-work/gpusys-dc2-run/.

| At 7,680 words | Run 1 | Run 2 | Run 3 | Run 4 | Run 5 | Median | Maximum |
| --- | --- | --- | --- | --- | --- | --- | --- |
| dc2, the longest gap (ms) | 246.5 | 177.6 | 258.4 | 161.5 | 210.1 | 210.1 (at most 290) | 258.4 (at most 484) |
| dc1, row 276 (ms) | 193.4 | 193.5 | 322.4 | 242.2 | 177.5 | 193.5 | 322.4 |
| dc2, the rate a second | 18.3 | 19.6 | 18.8 | 20.6 | 19.8 | | |

- The controls' maxima: 17.2 ms at 1 word (at most 26), 30.6 ms at 4,096 words (at most 68).
- dc2's five above dc1's maximum: 0; below its minimum: 1. No consistent shift either way; a difference smaller than
  one boot's spread is not told apart (section 5a).
- The rest: 66.7 a second; the accel values equal to 12-15's; 0 surface log lines; HEALTH PASS; the heap 120,704 KiB
  all free. "SMP enabled for thread mask" and vm_page_bootstrap: 0 each in this boot's log (lost, as on l3s).

## 2026-12-29, 09:27: row 280 step 1, Tiger's check on XDC2: PASS

On the lead's word (the desk free; gpu released 09:17): claimed 09:27, `dc4-tiger-check.sh XDC2.MKE 4b0ddf8b… XDC1.MKE
2ae80195…` from the frozen kit 09:27:22 to 09:27:47, released 09:27. **"dc4 tiger check: PASS", T1 to T7**: 20 files
each, the same names; only XenosAccel's plist `1bdb6181` and executable `633a9d6d` differ, the plist in one line (0.0.5
-> 0.0.5d1); `kextload -n -t` valid for both XenosAccel, the link check valid; the no-load link exit 0 with 34 loaded
kexts, 0 error lines; nothing left. Record gpu-work/gpusys-dc2-tiger/tiger-check.txt. The owner, 09:27:00 (desk log):
"Yes, run row 277 and then switch to dc2".

## 2026-12-29, 09:17 to 09:26: decision 120: dc2's row 280 and the dm1 reading, row 281

- **Decision 120** (the lead): the compacted XDC2.MKE `4b0ddf8b` is dc2's (the appended `56256cb6` kept to assign a
  failure); section 5a's five against five accepted as written.
- **`XenosGPU/test/dc2-run.sh`** (`ea8827b3`, frozen `gpu-work/gpusys-dc2-frozen/`, `7111f608`): D1 to D12, dc1-run.sh's
  looks and keys, ak1-run.sh's accel values and surface-log count, row 276's sizes test five times, D9 the median at
  most 290 ms and the maximum at most 484 ms at 7,680 words, D10 the controls at most 26 and 68 ms, health, the pids.
  Dry runs behind fakes, 0 real ssh calls: the good case and the bounds PASS, 29 faults FAIL each on its own criterion,
  a quiet claim and a held desk stop before any Xbox command.
- **Queue row 280** (dc2): Tiger's check `dc4-tiger-check.sh XDC2.MKE 4b0ddf8b… XDC1.MKE 2ae80195…` under my claim when
  the desk is free, the lead's staging, then dc2-run.sh first on the boot. NF 7.
- **`XenosGPU/test/dm1-run.sh`** (`da72491f`, frozen `gpu-work/gpusys-dm1-frozen/`, `1894150b`): dc2-run.sh with D1
  naming dm1 (hw.memsize 383,778,816), D13 the heap published (136,314,880 and 132,120,576), 0 overlap lines,
  XenosGPUTigerMemory absent and XenosGPU's heap 120,704 KiB all free (so the ring at 0x08200000 and the screen buffer
  at 0x0F800000), and D9/D10 against dc2's five from row 280's record (1.5 times its median and maxima; it refuses
  without a passed record). **Queue row 281**, proposed between row 279's look and its touch. NF 7.

## 2026-12-29, 09:14 to 09:15: XDC2's header against Tiger's kernel checks, in numbers

The lead's question after firmware's reading (the firmware takes the length from the header and checks nothing). Read
in xnu-792.24.17's public source (the built-in browser, nothing saved): `libsa/catalogue.cpp`
`extractExtensionsFromArchive` line 958 (magic, signature), line 966 (the header's length equal to the memory-map
entry's), lines 974 to 979 (adler32 from `&mkext_data->version` to `mkext_data + length`); `libsa/libsa/mkext.h` 31 to
36 (version at byte 16); `libsa/mkext.c` 42 to 64 (adler32 with s1 1, s2 0, NMAX 5000, BASE 65521).
`XenosGPU/test/mkext-header-check.py` (`b27c15ef`) runs that loop as written:

| Archive | File and header length | Header adler32 | The kernel's over [16, length) |
| --- | --- | --- | --- |
| XDC1.MKE (booted 08:35:59) | 646,080 = 646,080 | 0x3ce09127 | 0x3ce09127 |
| XDC2.MKE (compacted) | 512,512 = 512,512 | 0xd85ea3d7 | 0xd85ea3d7 |
| XDC2 appended (`56256cb6`) | 676,896 = 676,896 | 0x9abfa2b3 | 0x9abfa2b3 |

XST1, XAK1 and XL3S pass the same way; every payload lies inside the length in all six. A byte flipped where no row
points in XDC1 changes the kernel's sum (the dead payload is covered), and a length 32 bytes short fails.
**XDC2.MKE is the compacted one** (`4b0ddf8b`, 512,512 bytes): its layout is `make-mkext.py`'s, the layout of XL3S
and so of every default boot, and it holds no bytes nothing reads; the appended one passes too and is kept.

## 2026-12-29, 09:04 to 09:08: decision 119's orders: the archive without dead bytes, XDC2 built, five against five

- **(2) The size.** `repack_kext.py` (the lead's, unchanged) appends and leaves the old payloads. My
  `XenosGPU/test/mkext-compact.py` (commit `b9299f39`) writes an archive again in `make-mkext.py`'s layout with every
  stored payload copied as it is. compact(XL3S) is XL3S byte for byte (`e50f827d`), compact(XH13) is XH13 (`5cf6d9f6`).
  compact(XDC1) is `2ee6dce7`, 509,632 bytes (136,448 removed), the same bytes when compacted again; on the G5 its
  mkextunpack gives the 20 files of XDC1's, every one equal.
- **(3) XDC2.MKE `4b0ddf8bb0b2d9393b06b758fbbde69e`, 512,512 bytes** (gpu-work/gpusys-xdc2/, G5 `dc4/`): the frozen
  `dc4-build.sh` from XDC1 `2ae80195` (676,896 bytes, `56256cb6`, kept in `appended/`), then the frozen compactor.
  Entry by entry: against XDC1 only XenosAccel's plist and executable differ, against XAK1 only XenosGPU's.
  `dc4-g5-check.sh` G0 to G4 PASS. Tiger's check waits for the desk (the owner's replay and gpu's rows first).
- **(1) Five against five** proposed in `docs/gpusys-default-candidate.md`, section 5a: the median of five at most
  290 ms and the maximum at most 484 ms at 7,680 words (1.5 times row 276's 193.5 and 322.4), with what five readings
  can and cannot tell apart.

## 2026-12-29, 09:00 to 09:01: row 276 run: "dc1 spread: PASS", outcome C

The lead's word of 09:00 (gpu released at 08:58). `dc1-spread.sh --run` from the frozen kit (`94999bbe`), 09:00:41 to
09:01:49 under my claim, released at once. Before it on the dc1 boot (the lead's list): row 274, row 273's one live map
(08:47:03 to 08:48:21) and row 275's two demo rounds (08:54:24 to about 08:58).

- **R1 to R9 all PASS:** every batch of the 15 sizes runs completed, 0 lost, 0 refusals, 0 stall lines, 0 hangs; the
  rate at every size at least 3/4 of st1's; health PASS; the same pids.
- **The five longest gaps at 7,680 words:** 193.4, 193.5, 322.4, 242.2 and 177.5 ms; min 177.5, median 193.5, max
  322.4; 1 of 5 above 242.9. The rates there 17.9, 17.9, 17.9, 20.8 and 21.1 a second.
- **Outcome C as the row fixes it:** row 274's 275.6 is inside the range, st1's 161.9 is not (15.6 ms below the
  minimum), and only one of five is above 242.9; so neither A nor B. The numbers go to the lead as they are.
- Controls: the gaps at 1 word 15.1 to 17.2 ms, at 4,096 words 30.4 to 45.6 ms (run 2).

## 2026-12-29, 08:40 to 08:50: row 276 written (decision 118), not run yet; step 4's scripts ready

- **Row 276** (the spread of row 274's reading): `dc1-spread.sh` (`94999bbe`, commit `fde50312`) runs row 274's sizes
  test word for word five times on the dc1 boot; R1 to R9 from what is on record; the five longest gaps at 7,680 words
  reported with no pass limit, the outcome A, B or C written in the row at 08:43, before the run. Dry runs: the outcomes
  and their edges as written, FAIL at the right criterion on 9 faults. The start of 08:43:29 stopped at its own desk
  check before any Xbox command: gpu had held the desk since 08:41 for rows 273 and 275 on the owner's "Yes, run
  both" (08:41:01). The lead's order of the boot: rows 273 and 275, the owner's replay, then row 276 on the lead's word.
- **Step 4, ready and not built for the stick** (the lead's order of 08:4x; commit `8f80f13b`, frozen in
  gpu-work/gpusys-dc4-frozen with the two repack tools): `dc4-build.sh NAME BASE BASE_MD5 OUT` (XDC1 with only
  XenosAccel replaced as XAK1 carries it, 633a9d6d and 1bdb6181; two entry-by-entry compares), `dc4-g5-check.sh`
  (mkextunpack on the G5 against the base and XAK1) and `dc4-tiger-check.sh` (from row 249's). A trial in the scratchpad,
  `TRIAL4.MKE` `56256cb6`, 676,896 bytes, the same bytes from the working and the frozen copy; the G5 check G0 to G4
  PASS on it (its G5 folder removed after), FAIL on XDC1 itself; the Tiger check PASS behind the fakes, FAIL or STOP on
  13 faults. The archive is 30,816 bytes larger than XDC1, the largest that has booted (repack_kext.py appends);
  whether the boot loader has a limit near that size is not known (BootX's source or a boot would show it).

## 2026-12-29, 08:37 to 08:38: row 274's run on the `dc1` boot: FAIL, S7 at 7,680 words alone

The lead's word of 08:37 (the owner's "Yes, make dc1 the default and shut it down", 08:32:36; booted 08:35:59, a cache
boot). `DC1_KIND=cache dc1-run.sh --run` from the frozen kit (`470c9786`), 08:37:41 to 08:38:31, under my claim
(released 08:38). The lead's logger watch-34 ran, as watch-33 ran through row 258's run.

- **FAIL S7 at 7,680 words:** the longest gap without a new frame 275.6 ms against the limit 242.9 (1.5 times st1's
  161.9). Its rate 17.8 a second (st1 17.6); the batch times as st1's (submit to the wait's return, median 4,035.9
  against 4,032.5 us; the submit call 3,010.6 against 3,006.5; 72 against 71 frames in 4.05 s).
- **The other 20 PASS:** S1 to S6, S8 and S9 as on st1 (1 word 65.6 a second and 15.1 ms, 4,096 words 63.3 and
  30.7 ms; 1000 of 1000 at each size, 0 lost, 0 refusals, 0 stall lines, 0 hangs; health PASS; the same pids); S10
  the keys from the registry (the nine true, the watchdog 25000, `XenosGPUSubmitWords` 7680 and
  `XenosGPUSubmitWordsFullScreen` 15360); S11 the rate at rest 66.8 a second; S12 0 full-screen attaches.
- **What it shows and what not:** the longest gap at 7,680 words on record is 161.9 ms (st1), 243.9 ms (the h13
  control of 12-28, an older kernel) and 275.6 ms (dc1), one run each. My limit came from st1's single sample.
  Whether dc1's keys (the 64 KiB ring is the one that touches submission) or the spread between runs make the
  difference is not known; repeated sizes readings on dc1 and on a boot with st1's keys would show it.

## 2026-12-29, 08:13 to 08:29: the candidate's entry `dc1`: XDC1.MKE built, row 274, Tiger's check PASSED

The lead's order of 08:13 (my proposal taken as the plan; decision 116, then decision 117 at 08:17), on the new branch
`gpusys/default-candidate` from main `90a9960f`.

- **XDC1.MKE `2ae801956421a1fcc69f4f10516b6787`, 646,080 bytes** (`dc1-build.sh 25000`, commit `4a154061`): XST1.MKE's
  content with only XenosGPU's Info.plist changed (`3eca84a2`): `XenosGPUFullScreenTest`, `XenosGPUFullScreenUser`,
  `XenosGPURing64K` and `XenosGPUSubmitWordsFullScreenOnly` true, `XenosGPUFullScreenWatchdogMS` 25000. Built from
  XH13.MKE as XST1 was: `repack_kext.py` appends the new payload and leaves the old one as dead bytes, so a repack of
  XST1 came out at 783,520 bytes. Repack reproducible; entry by entry against XST1 only XenosGPU's plist differs; Tiger's
  mkextunpack on the G5: 20 files, only `XenosGPU.kext/Contents/Info.plist` differs. Decision 34: XFO11's XenosGPU
  personality has the same four full-screen keys, all true; the other differences are CFBundleVersion (0.0.6d11 ->
  0.0.6d15) and the watchdog key (none there, so 3000).
- **The watchdog's value:** first built at 10000 (decision 116; `1d9588d6`, 08:16), rebuilt at 25000 after decision 117
  (08:26 note to the lead; the 10000 build kept aside as `xdc1-w10000`, not for the stick). My proposal's cap of
  20,000 came from decision 114's bound for `fshold`, not from the code: the kernel clamps to 500..30,000, the ticks are
  ms x 50,000 in 32 bits (1.25e9 for 25,000) and the compare is signed (good to 42.9 s).
- **Scripts** (`XenosGPU/test/`): `dc1-build.sh WATCHDOG_MS`, `dc1-tiger-check.sh` (from st1's; T3: exactly one
  differing file, the executables `af75aaad` in both, the ten added lines with the watchdog, none removed) and
  `dc1-run.sh` (st1's reading word for word, judged against row 258's numbers, plus S10 the keys from the registry,
  S11 the desktop's rate at rest over 20 s, at least 49.5 a second, and S12 no full-screen attach). The source shows
  that the timer's present counts a frame on every tick with the ring drained (`presentDesktop`), so the count grows at
  rest, and that `XenosGPUFullScreenAttaches` is published at 0 from the start. Dry runs behind rebuilt strict fakes
  (the scratchpad was cleared by this computer's restart): the Tiger check PASS on the good case and FAIL or STOP on 13
  faults, the run PASS and FAIL or STOP on 21; no unexpected call, no real ssh. Two faults of my own were found by
  them: S11's threshold was doubled, and the rate printed with a decimal comma in this computer's locale.
- **Queue row 274** written at 08:27, before any run.
- **Step 1 PASSED 08:28:06 to 08:28:28**, "dc1 tiger check: PASS", T1 to T7, under my claim on the st1 boot of 08:05:11
  (released 08:28): one differing file, the plist; `kextload -n -t` and the link check valid; the no-load link exit 0
  with 34 loaded kexts given, 0 error lines.

## 2026-12-29, 08:08: row 258 (XenosGPU 0.0.6d15 on `st1`) PASSED; the default candidate proposed

- **Row 258** ran 08:08:27 to 08:08:56 (29 s) under my claim, on the st1 boot of 08:05:11. It was a cache boot as
  predicted, on three processors, with the clock at 49875000. The verdict: S1 to S9 PASS, "st1 run: PASS".
  - **S6, the point:** 0 stall lines in the sizes' window (0 lines in all; the control had 32, two of them stall lines)
    and 0 in the boot's log.
  - **S4:** 1000 of 1000 batches at each size, lost 0.
  - **S7** (against the control that decision 99 left NOT VALID): 66.0, 64.0 and 17.6 frames a second; longest gaps
    15.1, 30.6 and 161.9 ms.
  - **S8:** HEALTH PASS. **S9:** the same four pids.
  - The record is in gpu-work/gpusys-st1-run/.
- **For main:** gpusys/stall-moving-ring (`29ac32b5`; the tested executable `af75aaad` built from `e77587a5`; from
  there to `29ac32b5` only the merge of main, which changed no kext input). A merge needs the owner's OK.
- **The default candidate:** proposed in `docs/gpusys-default-candidate.md` (the owner's order of 08:03). Nothing is
  built before the lead's word.

## 2026-12-29, 07:55 to 08:01: the lead's question on `fshold` (row 270), row 258 corrected, main merged

- **The full screen against gpu's `fshold`** (source of 0.0.6d11 `61ee624` and of main's 0.0.6d14; the answer is in
  coordination/notes/gpu.md):
  - A present always flips to the buffer not shown, so a hold without new drawing steps back one frame.
  - With an old fence a present is accepted and restarts the watchdog. It counts as a present and a flip, and writes no
    fence.
  - It must be serialized with the game's swap.
  - The key `XenosGPUFullScreenWatchdogMS` (500 to 30,000 ms) is the alternative with no plug-in change.
- **The refusal of 07:46:16 was expected:** the client loses both screen buffers at the watchdog's end, so the next
  frame's resolve into 0x1f800000 was refused (reason 7).
  - A fault in my log line: refusals during the way back lack the "after the end" mark.
- **Row 258:** the run takes about 35 s, not 6 min (the control: 14:59:45 to 15:00:17). S7's base is the control
  decision 99 left NOT VALID; noted in the row, and the lead may make S7 recorded only.
- **The frozen kit is unchanged since 20:59:** 918fb41f, 4e6b7e0b and 16dd8795, all r-x. On the host and the G5:
  XST1 eecc3c4e and the three tools.
- **Main `c664f268` merged:** into gpusys/stall-moving-ring (`29ac32b5`) and gpusys/log. My folders are unchanged by it.

## 2026-12-28, 20:58 to 20:59: row 258's step 1 (Tiger's check of XST1.MKE) PASSED

- On the lead's word of 20:57, on the fo11 boot of 19:57:05 under my claim, with the desk free before and after.
  The frozen `st1-tiger-check.sh` (`4e6b7e0b`) ran 20:58:58 to 20:59:21: T1 to T7 PASS.
- The copies were eecc3c4e and XL3S e50f827d: 20 files each, the same names, and only XenosGPU's plist and executable
  differ (af75aaad).
- XenosGPU's plist against XL3S's: the version 0.0.5 -> 0.0.6d15, and the same five true keys in XH13's order.
- `kextload -n -t` was valid for the old and the new kext, and so was the link check. The no-load link with 34 loaded
  kexts given: exit 0, 0 error lines, XenosGPU's symbol file 287,828 bytes.
- Nothing was loaded (fo11's XenosGPU 0.0.6d11 stays). Record: gpu-work/gpusys-st1-tiger/tiger-check.txt.

## 2026-12-28, 20:47 to 20:55: main 01045e1 merged into my branches; queue row 258 for XenosGPU 0.0.6d15

- Main is `01045e1`: XenosAccel 0.0.5d1 merged on the owner's "Yes, merge it" (desk log 20:46:47). Merged into
  gpusys/stall-moving-ring (`e77587a5`) and gpusys/log (`fbe1c886`); for the stall branch it brought only a test file.
- **The archive `XST1.MKE`** `eecc3c4e7a80e1003e6726d72e591a4d`, 645,984 bytes (host gpu-work/gpusys-xst1/, G5 xst1/):
  - XH13.MKE (`5cf6d9f6`: the h13 control's archive, XenosGPU 0.0.6d13) with only XenosGPU replaced;
  - the executable is the G5's clean build of `e77587a5` (`st2-src`): `af75aaad`, the same bytes as `2f7281c`'s;
  - the plist is XH13's own with only CFBundleVersion 0.0.6d15 (`5152654b`);
  - repack reproducible; on the G5 against XL3S and against XH13, only XenosGPU's two files differ;
  - the first G5 unpack gave exit 1 because its folder did not exist yet; done again in the right order.
- **The scripts** on gpusys/stall-moving-ring `1822b0cf`, frozen in gpu-work/gpusys-st1-frozen/:
  - `st1-run.sh` `918fb41f`: the h13 control's sizes reading word for word, criteria S1 to S9. S6 is the point: 0 stall
    lines, against the base's 2 at this load, twice. S7 holds the desktop's rate and longest gap against the
    control's numbers.
  - `st1-tiger-check.sh` `4e6b7e0b`: the XAK1 check for XenosGPU, with the no-load link.
- **The fakes follow the real tools now** (the lesson of row 249):
  - ssh takes only the three `-o` pairs, `xbox` or `g5`, and a known command;
  - the desk takes desk.sh's argument counts;
  - health requires OUT_FILE.
  - Dry runs: st1-run 15 cases and st1-tiger-check 10, each the designed verdict, 0 real ssh calls.
- **Row 258** written with two restarts (into `st1` and back) and the owner's two eject starts; Tiger's check is its
  step 1. Names proposed: `st1`, `ST1.ELF`, `XST1.MKE`.

## 2026-12-28, 19:41 to 19:55: row 249 on the `ak1` boot, FAIL as printed by A6; row 255, its health check, PASSED

- The `ak1` boot of 19:49:19: the owner's eject start, the lead's sitting on the owner's words of 19:39:05 ("ak1 now
  after that fo11"), with the cache as predicted, three processors. The lead did only `desk.sh state` before my run.
- **Row 249, step 4:** 19:50:47 to 19:51:04, the frozen `ak1-run.sh` `77a213fd`, `AK1_KIND=cache`. Verdict: **"ak1
  run: FAIL", by A6 alone.**
  - A1 to A5 PASS. A4: 0 lines differ. A3: pids 75, 79, 190, 187 the same after.
  - B1 PASS: 10 of 10 opens refused, code 0xe00002c7.
  - B2 PASS: 8 refusal lines, N 1 to 8, then the budget line once at window line 9, none after it.
  - B3 PASS. Per-client lines before the step: 0.
  - **A6 failed because the health check never ran:** line 151 called `xbox-health.sh` without its OUT_FILE argument,
    and it stopped at its usage line. My fake health did not need the argument, so the dry runs hid it.
  - Decision 106: row 249 stays FAILED AS PRINTED; the health check runs as a row of its own.
- **Row 255** (written 19:53:17, before the run): **PASSED 19:53:38 to 19:53:52**, under my claim.
  - HEALTH PASS: the suite's 31 runs with 0 failed, the 8 MiB Ethernet round trip, `say` returned 0; the GPU ran
    17,547 frames; crash logs 22; no panic log.
  - The nine kexts at XAK1's versions; the four pids as row 249 recorded them.
  - Nothing loaded; released 19:53:53. Record: gpu-work/gpusys-ak1-health/.
- **Fixed after the run** (decision 106, point 3), on gpusys/accel-surface-log `0428409c`: `ak1-run.sh` gives the
  health check its file (`health.txt`). The fake health now requires the argument as the real one does: with it the
  frozen `77a213fd` fails A6 behind the fakes, as on the Xbox.
- Lesson: a fake must take its arguments the way the real tool's source does. Mine took none, and the real tool exits
  without one.
- **Correction to the entry of 19:36 (ioreg):** Tiger's ioreg is the old kind, seen in the same claim.
  - Its usage line is `ioreg [-b] [-c class | -l | -n name] [-p plane] [-s] [-w width] [-x]`, as in IOKitTools-56 and
    -57.1, with no `-r` and no `-k`. My inference that it sat between -57.1 and -76 was wrong.
  - In it, an entry's properties are fetched with `-l` for every entry, or with `-c` / `-n` for the matching one only.
  - So the cheapest read is `ioreg -c CLASS -w0 | grep '"KEY"'`: `ioreg -c XenosAccel -w0` gave exit 0, 215 lines, no
    "can't obtain", `"AccelCaps" = <00000001>`. `ioreg -r -c XenosAccel` gave exit 1 (usage).
  - The cause (IODTNVRAM without an NVRAM controller) stands as written.

## 2026-12-28, 19:36 to 19:48: two host-lane analyses: the stall line on a moving ring, and ioreg's "can't obtain properties"

The lead's order of 19:36. No Xbox work: the desk was held by the lead's sitting (fo11 to ak1) when a look came due.

### 1. The stall line on a moving ring (decision 99's open point): a fix on gpusys/stall-moving-ring `2f7281c`

- **What prints it** (main `f6f902e`, `XenosGPU.cpp`, `present()`): the 10th busy tick in a row (`++_busyRun == 10`,
  once per busy run). A busy tick is any tick on a ring not drained (`ringDrained()`: rptr and wptr both at `_ringWrite`).
  - Nothing in that test looks at the read pointer. The hang check beside it does (`_lastReadPtr`, `_stillSince`,
    2,000 ms).
  - A client that submits again as soon as its fence is done keeps the ring busy at nearly every tick, so 10 busy
    ticks come with every batch completing.
  - The line reads its pointers after `dumpRegisters("at a stall")`. By then the ring has usually drained: hence
    rptr = wptr = sw in all four lines of decision 99 (frames 14,302 and 14,651 in the records here).
  - The real stalls in the records (frame 72: rptr 0x081f, wptr 0x082b) show R differing from S.
- **The fix, XenosGPU 0.0.6d15** (`XenosStallCheck.h`, plain C):
  - The line needs the read pointer still for 150 ms by the time base while work is queued: the hang's own
    measurement, 150 ms in.
  - Once per busy run, as before.
  - `_busyRun` is unchanged: the present priority counts it.
  - The line's first pointers are now the tick's own, read before the dump, so decision 99's test of "rptr=0xR
    wptr=0xW sw=0xS" reads true. It adds "still N ms, busy run N, after the dump rptr=… wptr=…".
- **Host tests:**
  - `test-stall-check` 19 checks, 0 failures. It models the timer's busy path with both rules.
    - On a ring moving at every tick, at every 5th tick, and in 20 short runs, the old rule writes 1, 1 and 20 lines;
      the new one writes none.
    - A ring stuck after 5 moving ticks gets one line 150 ms into the standstill, with the hang at the same tick as
      before.
    - Slow ticks give the line at 150 ms against 450 ms. The time base's wrap holds.
  - `test-present-priority` unchanged: 73 checks, 0 failures.
- **G5 clean build** (`st1b-src`; the first try `st1-src` got no files, as my `< /dev/null` replaced the archive's
  pipe):
  - make exit 0, 0 warnings;
  - executable `af75aaad`, 364,260 bytes, Info.plist 0.0.6d15;
  - 418 imports, the same as 0.0.6d14's (`3d6b97e8`, pp1b);
  - no 64-bit division helper.
- **Not known:** whether the read pointer can stand still for 150 ms while the GPU works through one long packet (a
  long draw). Such a line would show a long packet, not a stuck ring. The new line's standstill and its pointers
  after the dump would show which.
- **Before any merge question:** a hardware row with a test archive that differs from the default's only in XenosGPU.
  It would repeat row 248's 7,680-word batches (expected: 0 stall lines, against 2 on the base) and show a real stall
  still logged (a way to make one on purpose is not known to me yet).

### 2. Why `ioreg -l` fails on the Xbox

- **The entry:** `options <class IODTNVRAM>` under XenonPE, every boot since at least 12-13 (gpu 19:26, my gs1 part 1,
  the lead's looks).
- **Why, from Apple's source** (xnu-792.24.17, the Xbox's kernel; github.com/apple-oss-distributions/xnu,
  `iokit/Kernel/IONVRAM.cpp`, `IOPlatformExpert.cpp`, `IOUserClient.cpp`):
  1. OpenBIOS's device tree has `/options`. `IODTPlatformExpert::processTopLevel`, which XenonPE inherits, makes an
     IODTNVRAM on it.
  2. Its OF dictionary `_ofDict` is made only by `initOFVariables()`, which only `registerNVRAMController()` calls.
  3. No NVRAM controller is registered on this console: `XenonPE.cpp:62-64` publishes the `IONVRAM` resource itself
     only so that the kernel does not wait 30 s for it.
  4. So `IODTNVRAM::serializeProperties` returns false (`if (_ofDict == 0) return false;`), and
     `is_io_registry_entry_get_properties` answers `kIOReturnUnsupported`.
  5. ioreg asserts on that, "can't obtain properties", and exits.
- **Not our kexts:**
  - Every value they set is a number, an ASCII string, data or a boolean.
  - The only serialize override, XenonPE's (`XenonPE_Patcher.cpp:417`), calls `super`.
  - Tiger's `OSObject::serialize` writes "… is not serializable" for an object without one, and does not fail.
- **ioreg's side** (IOKitTools-76 source; Tiger's own ioreg sits between -57.1 and -76 by its options: not read on the
  Xbox yet):
  - `show()` fetches an entry's whole dictionary when `-l` is given, or when the entry matches `-c`, `-k` or `-n`.
  - `-r` starts only at matching entries.
  - `-k` asks each entry for one key (`IORegistryEntryCreateCFProperty`). IODTNVRAM answers that with "not found"
    (its `getProperty` returns 0 without `_ofDict`), which is no failure.
- **The cheapest read of one key, no change needed** (by that source, to be shown on Tiger by a look):
  - `ioreg -r -c XenosGPU -w0 | grep '"XenosGPUSubmitWords"'`: only XenosGPU's subtree, never options' dictionary.
    `ioreg -c XenosGPU -w0` without `-l` works the same way but walks the whole tree.
  - Cheaper still: a one-key read, as gs1-submit `--property` and accel-values already do. A generic `regkey CLASS
    KEY` is about 30 lines of C.
- **A root fix is not mine:**
  - (a) XenonPE registers a RAM-only NVRAM controller whose image holds an empty OF partition (platform's). Then
    `_ofDict` exists, `ioreg -l` and `nvram` work, and nothing is stored.
  - (b) The `/options` node is left out of the tree Tiger sees (firmware's or platform's). Then there is no
    IODTNVRAM at all; what else on Tiger looks for it is not known.
  - Either needs a row, off by default. Noted to platform.

## 2026-12-28, 16:22 to 16:26: row 249 step 1 again, with rule 9's no-load link: PASS

- The lead's point of 16:22: rule 9 asks for Tiger's no-load link with the dependencies resolved, and the 16:20 check had
  only `kextload -n -t`.
- `xak1-tiger-check.sh` now has that step, as gs1-part0.sh has it (commit d84bb1c, frozen `b372380f`; the 16:20 version
  kept beside it as `.e9488a61-ran-1620`):
  - `kextload -n -t -z`;
  - `kextload -n -z` with every loaded kext's address (the loaded XenosAccel left out) and the new one at 0x5a000000,
    symbols written;
  - a verdict T1 to T7;
  - the MD5 line kept in a variable instead of `tee /dev/stderr`.
- Dry runs: 14 cases, each the designed verdict, 0 real ssh calls. The text sent to the Xbox equals the script's block.
- **The run,** 16:25:41 to 16:25:57 on the pp2 boot of 15:37:45, under my claim: T1 to T7 PASS.
  - The copies' MD5s are in the record this time.
  - The link check is valid.
  - The no-load link against the 34 loaded kexts: exit 0, no error or undefined symbol, nine symbol files (XenosAccel's
    own and eight of its dependencies).
  - The nine project kexts at the same versions after; nothing loaded; the folder removed; released 16:26:16.
  - Record: gpu-work/gpusys-xak1/tiger-check2.txt.

## 2026-12-28, 16:20 to 16:21: row 249 step 1: Tiger's check of XAK1.MKE, PASS

- On the lead's word of 16:20, under my claim, 16:20:06 to 16:20:26, on the pp2 boot of 15:37:45.
- `xak1-tiger-check.sh` `e9488a61` from gpu-work/gpusys-ak1-frozen/.
- Tiger's mkextunpack of both: exit 0, 20 files each, the same names. Only XenosAccel's plist (`1bdb6181`, the version
  alone) and its executable (`633a9d6d`; the old one `2b786aec`) differ. `kextload -n -t` is valid for both.
- Nothing loaded; the nine project kexts as before; the folder removed; released 16:20:37.
- Seen in the script, not fixed: its MD5 line goes through `tee /dev/stderr`. With the output in a file on this host,
  that truncated the record, so the line is missing. The check held: the script stops on a mismatch, and it ran on.

## 2026-12-28, 16:11 to 16:19: queue row 249, the key-off case: XAK1.MKE built, the scripts frozen and dry-run

- The lead's order: no merge question before the key-off case has a passing row. Build its archive, write the row,
  dry-run the run script. Tiger's checks wait for a claim on a running boot, not during gpu's fo11 rows.
- **XAK1.MKE** `68d2adb0d1598bb6ae4713babd69cae1`, 523,680 bytes (host gpu-work/gpusys-xak1/, G5 xak1/):
  - XL3S.MKE `e50f827d` with only XenosAccel replaced (`repack_kext.py`; a second repack gives the same bytes);
  - the executable `633a9d6d`, with XL3S's own plist `9b9abc70` changed only to CFBundleVersion 0.0.5d1 (`1bdb6181`;
    plist-keys: that key alone);
  - XL3S's XenosAccel in the archive was `2b786aec`, as written on 12-15;
  - G5 mkextunpack: 20 files, the same names, only XenosAccel's plist and executable differ.
- **On gpusys/accel-surface-log `d43cd5f`:**
  - `accel-refuse.c`: opens XenosAccel by its registry path with a refused type. G5 build `ccf81394`, 0 warnings.
  - `xak1-tiger-check.sh`: xal-tiger-check.sh with only the names changed.
  - `ak1-run.sh`: criteria A1 to A6 and B1 to B3.
  - Frozen in gpu-work/gpusys-ak1-frozen/: ak1-run.sh `77a213fd`, xak1-tiger-check.sh `e9488a61`, xbox-health.sh
    `16dd8795`.
- **How B shows the budget:** each refused open writes "open N refused", a budgeted line. So k is at most 8, then the
  budget line, once. Main's XenosAccel writes all 10 while N <= 32.
- **Dry runs:** 18 cases, every one the designed verdict, 0 real ssh calls.
  - One fault found and fixed before the commit: B3's test ran `set --` inside `crit`, which overwrote the
    criterion's name.
  - The Tiger check's dry mode finds the real desk by its relative path, so it was tried from a copy against a fake
    desk: it prints its plan.
- Row 249 written; the names `ak1`, `AK1.ELF` and `XAK1.MKE` proposed to the lead.

## 2026-12-28, 16:07 to 16:11: gpusys/accel-surface-log, a merge proposal for a later day (the lead's order after 16:06)

- **The branch:** gpusys/accel-surface-log from main `f6f902e`, five new commits, pushed (`db78d43`).
  - `e2f749f`: the per-client log budget (from `62eae80`).
  - `37ddff9`: the surface log behind `XenosAccelSurfaceLog`, off by default (from `575068e`).
  - `9bfd083`: `xal-tiger-check.sh` (from `e21113e`).
  - `10ced19`: `accel-values.c` (from `27a5231`).
  - `db78d43`: `gs1-part0.sh` (from `30ab9c6`).
  - The ten files equal gpusys/a1-submit-words `96879c4`'s; nothing else differs from main; the privacy search is 0.
- **Host:** test-surface 93,430 checks and test-client 6,323 checks, 0 failures (`XenosAccel/test/test-client.sh`).
  `xal-tiger-check.sh` and `gs1-part0.sh` pass `bash -n`. `gs1-part0.sh --dry` prints its plan; `xal-tiger-check.sh
  --dry` stops until gpusys holds the desk, as written. 0 real ssh calls.
- **G5:** a clean build of XenosAccel from `git archive db78d43` in `~/osx360-build/gpusys/xal3-src`, the SDK linked as
  for `xal-src`. make exit 0, one warning (as on 12-15).
  - Executable `633a9d6d0deb443a008b0c8fef4f1916`, 86,476 bytes: byte for byte the one built from `575068e` on 12-15.
  - Built plist `7718d8cb`, equal to that build's.
- **The hardware test that covers it: queue row 170, PASS**, on `sl1` on 12-15 (16:34 to 17:00).
  - The archive was `XSL1.MKE` `9ecca299`: XL3S.MKE `e50f827d` with only XenosAccel replaced, by this executable
    `633a9d6d` and XL3S's plist with CFBundleVersion 0.0.5d1, `XenosAccelSurfaceLog` true and
    `XenosAccelSurfaceLogLines` 1500.
  - That run showed the surface log on and the 8-line budget used up (16:53:29). HEALTH PASS twice; no panic or hang.
- **Not covered:** the same executable with the key OFF (no `XenosAccelSurfaceLog` in the plist), which is what a
  default archive would carry. It has not run on the Xbox. Against main's XenosAccel (`l3s`'s `2b786aec`) it differs
  only by the budget: per-client lines stop after 8 (`XenosAccelLogLines`, 8 if absent).
  - The test archive a new row would need, one kext changed: the default's XL3S.MKE `e50f827d` with only XenosAccel
    replaced by `633a9d6d` and XL3S's XenosAccel plist with only CFBundleVersion 0.0.5d1. Not built; nothing staged.
  - Pass criteria to write before such a run: XenosAccel 0.0.5d1 loaded; no "surface log" line; the budget's "8
    per-client lines written, the rest left out" line after the eighth; the desktop, a level 2 session and HEALTH as on
    the default.
- **Times corrected:** the headers of the two entries before this one were estimates (16:00 to 16:15, 15:57 to
  16:10); now from the commits' times (16:03 to 16:07; 15:57 to 16:02).
- **Correction to the inventory of 16:03 to 16:07:** main's XenosAccel has NONE of the budget, not only the query half.
  `62eae80`'s message says gpu/main-r19 put main's XenosAccel back for the tested archives. I told the lead the wrong
  half in my line after 16:06:38; corrected in the line of 16:11.

## 2026-12-28, 16:03 to 16:07: decision 102: the log on gpusys/log; Tiger's bash and the kill; the old branch's inventory

- **The log moves (decision 102, b).** It is on gpusys/log from main `f6f902e` since `7c58d2c`. That commit carries
  `docs/gpusys-log.md` exactly as at gpusys/a1-submit-words `96879c4`, which holds the log's history commit by commit.
  gpusys/a1-submit-words stays as it is and takes no further commits.
- **The silenced kill on Tiger's bash** (decision 102; my claim 16:03 to 16:04 on the `pp2` boot of 15:37:45, a shell
  test only via `ssh xbox /bin/bash -s`, nothing written or loaded, the logger watch-29 untouched).
  - On GNU bash 2.05b.0, the old `kill $w` printed "/bin/bash: line 8: 2263 Terminated ( sleep 20; …)", the same line as
    row 241's record. `{ kill $w; wait $w; } 2>/dev/null` printed nothing.
  - The test's two `sleep 20` had ended at 16:04:41 (a look: 0 sleep processes).
  - This is what pp2-run.sh and pp2-control.sh on gpusys/pp2-scripts `7477337` do.
- **Inventory of gpusys/a1-submit-words `96879c4` against main `f6f902e`.** 289 commits not in main; 75 files differ
  besides the log; the merge base is `38a5f09` (12-27).
  - The method, per file: "behind main only" when main added the file, or when some main commit held the old branch's
    exact version; "work main does not hold" when no main commit ever held it, with the old branch's commits on it.
  - tools/gpu (16): 14 added by main, behind main only. 2 are gpu's work main does not hold: `gpu-model.h` (last
    `b8c774d`, App GLD r42) and `q3.sh` (last `4730bdc`). Both are also on gpu's branches (gpu/combine,
    gpu/combine-raster, gpu/dxt and others): gpu's to propose, not mine.
  - XenosGPU/test (15): 13 added by main and 1 held by main, behind main only. 1 is my work main does not hold:
    `gs1-part0.sh`, `30ab9c6` (12-27: check 0.6 by gs1-submit's own registry read, Tiger's ioreg only a note;
    10 lines in, 5 out against main).
  - XenosGLD/src (15): 2 added by main and 2 held by main, behind main only. 11 are gpu's work, also on gpu's branches
    (last `82bced8`, App GLD r46h; `19fd66d`, `9b3ea89`, `f8e4708`).
  - XenosGPU/src (8): 2 added by main, 6 held by main: behind main only.
  - XenosGLD/test (5): 1 held by main. 4 are gpu's work on gpu's branches (`82bced8`, `19fd66d`).
  - XenosAccel/src (4), XenosAccel/Makefile, XenosAccel/test (3) and test/fake (1): all my work main does not hold.
    - `575068e` (12-15): the surface log behind `XenosAccelSurfaceLog`, off by default (decision 54). Row 170 PASSED
      with it on `sl1` on 12-15.
    - `e21113e`: its Tiger check, `xal-tiger-check.sh`.
    - `27a5231`: the read-only reader `accel-values.c`.
    - `62eae80` (12-14): the per-client log budget (wrongly written here at first as its query part only; main has
      none of it: the correction of 16:11).
      `62eae80` is also on gpu/xenos-driver and gpu's other branches.
  - docs (4): 3 added by main. 1 is gpu's (`docs/gpu-driver-plan.md`, last `f6b0657`, on gpu's branches).
  - The rest, behind main only: `README.md` and 1 libxenos file, both held by main. Also `XenosGLD/make-gld.sh`, gpu's
    (last `64d1bdd`, on gpu's branches).
  - In all (counted from the per-file list): 46 behind main only, 19 gpu's work on gpu's branches, 10 mine (9 XenosAccel
    files and `gs1-part0.sh`). Commit `77a5fa1`'s message says 50, 21 and 9: wrong, by a count by hand.
  - So, to propose on a clean branch later: my XenosAccel commits (`575068e` with `e21113e`, `27a5231`, `62eae80`) and
    `30ab9c6`. Everything else is behind main or is gpu's and on gpu's branches.

## 2026-12-28, 15:57 to 16:02: main f6f902e (0.0.6d12 to 0.0.6d14 merged); the pp2 script fixes on gpusys/pp2-scripts

- The owner's "Yes, merge it" (15:57:06, by the lead): gpusys/present-priority `b838541` is in main as `f6f902e`.
- Main merged into gpusys/submit-free-race: `cefa416`, its tree equal to main's, pushed.
- Main into this branch (gpusys/a1-submit-words): NOT merged.
  - The merge conflicts in gpu's files: `XenosGLD/make-gld.sh`, `XenosGLD/src/xenos_app_conf.c`, `xenos_gld_app.[ch]`
    and `tools/gpu/q3.sh`. I aborted it and resolve nothing in another thread's files; told the lead.
- gpusys/interface, gs1 and fullscreen-calls are dormant, not merged: they take main when work on them resumes.
- **gpusys/pp2-scripts** (new, from main `f6f902e`; worktree drivers-gpusys-fix): `7477337`, pushed.
  - The three faults fixed in the originals, `pp2-run.sh` and `pp2-control.sh`:
    - P10/C6 read gs1-submit's own end;
    - the watchdog is killed and waited for with stderr closed;
    - P1's NOT SHOWN case.
  - The rows' frozen pairs (run2/judge2, run3/judge3) are unchanged.
  - The kill on the G5's bash 3.2.17: the old way printed bash's "Terminated" line, the new way prints nothing. Tiger's
    bash was not tried (it would need a claim).
  - Dry runs: every case as designed, 0 real ssh calls.
  - The control's fixture had shortened gs1-submit's last line to "sizes: PASS". It now holds the real
    "sizes: gs1-submit: PASS", as the control's record of 14:59 has it.

## 2026-12-28, 15:52 to 15:54: row 248 passed; gpusys/present-priority brought up to main for the merge question

- The lead at 15:52: row 248 is complete, with gpu's part 2 showing no harm (Q1 to Q6; 17.0 fps, P 59.8).
- I merged main f920e84 into gpusys/present-priority: `b838541`, pushed.
  - XPP2's XenosGPU `3d6b97e8` was built from `12be772`. No kext input changed from it to `b838541`.
  - Against main the branch touches only `XenosGPU/`, and no plist carries the key.
  - On the merged tree: test-present-priority 73, test-submit-hold 73, test-full-screen 100, test-submit-limit 51,
    all PASS.
- Row 248 is set to passed. The lead puts the merge question for this branch to the owner, in place of the one for
  gpusys/submit-free-race.

## 2026-12-28, 15:39 to 15:40: row 248 part 1 on a fresh `pp2` boot: PASS; the judge HELPS against row 215

- The boot: the owner's shutdown (the go of 15:30:01, by the lead) and eject start, booted 15:37:45, a cache boot as
  predicted, three processors. Only the desk's look and the lead's logger (15:38:37) ran before part 1.
- My look found 0 Quake processes and no `GLDriverXenosApp.bundle`. `pp2-run3.sh` `6e7d4961` ran once from the frozen
  copy, 15:39:19 to 15:39:55: "pp2 run: PASS", 28 PASS, 0 FAIL, and 2 NOT SHOWN as designed (P1's start line, P7's
  submission line). `pp2-judge3.sh`: "HELPS, against an older base (row 215)".
- At 7,680 words: 36.4 frames a second, 36.5 ms, 4.04 s (row 247: 36.5, 36.5 ms; the control 19.7, 243.9 ms). At 4,096
  words: 64.0, 30.8 ms, 1.70 s. 3,000 of 3,000 batches completed.
- The whole boot's log: 0 full-screen, stall or hang lines. The counter went 0 to 54. HEALTH PASS.
- Released; gpu told for part 2; one line to the lead at 15:40.

## 2026-12-28, 15:28 to 15:33: decision 101: row 248 for a fresh `pp2` boot; the refusals named; 0.0.6d13 ready

- Decision 101: row 247 stays FAIL as printed; no third run on that boot. Row 248 runs part 1 first on a fresh `pp2` boot.
- `pp2-run3.sh` `6e7d4961` and `pp2-judge3.sh` `bf8ca17c` (4c55e6d on gpusys/present-priority, frozen): row 247's pair
  with only the record folder and the row's name changed.
  - Dry runs on a fresh-boot record, 0 real ssh calls: the good, Terminated, reuse-refusal and start-line cases PASS. A
    full-screen line or a stall outside the window FAILs P5; a real WATCHDOG or a refusal in the window FAILs P10. A
    quiet claim stops the run.
- The "refused a batch of 98 words: reason 9 at word 52" lines come from the health suite's own "reuse" test
  (`xenos_driver_tests.c:105` to `124`). That test passes only when the batch is refused. There is one line per health
  suite run, on every boot since 12-27, including 14:59:17 and 15:00:08 on h13. No criterion counts them.
- 0.0.6d13: main f920e84 merged into gpusys/submit-free-race (81a6ebf, pushed).
  - Its kext inputs equal fb77fd1's, the commit XH13's `52d245d9` was built from.
  - test-submit-hold 73 and test-full-screen 100 PASS on the merged tree. Ready from my side; told the lead at 15:33.

## 2026-12-28, 15:25 to 15:26: row 247 on `pp2`: P10 HELPS against row 215; the run FAIL by P5 (part 2's line)

- After gpu's release of 15:24 (row 241 part 2 done, 16.7 fps, P 60.0, no harm; the App GLD removed) and my look (0
  Quake processes). `pp2-run2.sh` `5618ac4e` from the frozen copy, once, 15:25:05 to 15:25:39, under gpusys's claim.
- `pp2-judge2.sh`: "HELPS, against an older base (row 215)". `pp2-run2.sh`: "pp2 run: FAIL", by P5 only.
- At 7,680 words: 36.5 frames a second, 36.5 ms, 4.03 s (run 1: 37.8, 36.6 ms, 4.05 s; the control 19.7, 243.9 ms).
  At 4,096 words: 65.9, 15.2 ms, 1.69 s. 3,000 of 3,000 batches completed.
- The two new checks did their job:
  - (a) PASS: gs1-submit exit 0, its last line PASS, no WATCHDOG line.
  - (b) start lines 0: P1 NOT SHOWN, and the counter rose 62 to 117: PASS.
- P5 FAIL: "15:22:01 full screen attach refused for pid 1081: XenosGPUFullScreenTest is not true". That is gpu's App GLD
  in part 2, which its Q2 requires. Part 1's P5 assumed no GLD client had run on the boot; the repetition after part 2
  could not pass it. Told the lead at 15:25.
- Seen, judged by no criterion: three "refused a batch of 98 words: reason 9 at word 52" lines (15:11:44, 15:23:40,
  15:25:30). Each fell during a health suite run; what sends that batch is not known.

## 2026-12-28, 15:16 to 15:20: decision 100: row 241's part 1 stands as printed; row 247 repeats it with two checks put right

- Decision 100 (the lead 15:16): the row's words do not override the two script lines after the run.
  - Row 241's part 1 stands: FAIL, and the frozen judge says HARM. Nobody writes "helps" for it.
  - The repetition is row 247: once, on the same `pp2` boot, after gpu's part 2.
- `gpusys/present-priority` `019631f`: `pp2-run2.sh` (`5618ac4e`) and `pp2-judge2.sh` (`138b15d2`), frozen in
  `gpu-work/gpusys-pp2-frozen/`. Against row 241's scripts they differ only in the header, the record folder, the claim
  and release texts, one recorded line "start lines: N", and the two checks:
  - (a) gs1-submit's exit status 0, its last line "gs1-submit: PASS", and no "sizes: WATCHDOG:" line.
  - (b) P1 NOT SHOWN when the log holds no start line; then XenosGPUPriorityPresents must be published and rise.
- Dry runs (0 real ssh calls):
  - the good case, bash's Terminated message, and run 1's replayed readings PASS;
  - each new fault FAILs: a real WATCHDOG line, a FAIL or missing last line, the counter absent or flat, a missing or
    wrong start line;
  - the 12 earlier faults FAIL as before;
  - the judge's 10 records each give the designed verdict.
- Row 241's "by the row's words … HELPS" wording is removed from the queue; its status is "part 1 FAIL as printed".

## 2026-12-28, 15:11 to 15:14: row 241's part 1 on `pp2`: the rule acts; FAIL as written by two artefacts

- The `pp2` boot of 15:10:20 (the owner's "Yes, switch to pp2", the eject start; a cache boot, three processors,
  XenosGPU 0.0.6d14). `pp2-run.sh` `f62296cb` from the frozen copy, 15:11:20 to 15:11:55, under gpusys's claim.
- **The rule acts** at 7,680 words:
  - 37.8 frames a second, the longest gap 36.6 ms, 4.05 s.
  - The control on `h13`: 19.7, 243.9 ms, 4.05 s. Row 215: 19.5, 227.2 ms.
  - The client was not slowed (4.05 s both).
- At 4,096 words: 64.1, 30.7 ms, 1.70 s (the control 62.6).
- All 3,000 batches accepted and completed, none lost. XenosGPUPriorityPresents 0 to 43 over the sizes. No stall line
  in the window or in the boot. HEALTH PASS.
- **As written: FAIL, and the frozen judge says HARM, by two artefacts.** By the row's words, P10 PASSES (HELPS against
  an older base). Asked the lead at 15:13.
  1. `! grep WATCHDOG` matched bash's "Terminated ( sleep 600; kill $p … echo "WATCHDOG: …" )". Bash prints it when the
     script kills its idle watchdog. The control's record has it too, so its C6 failed twice over.
  2. The start line with K was lost from the boot's log, with every other start line (as P7's submission line on rows
     233 and 237). The key's counter is published, which it is only with the key non-zero.
- `ioreg -l` fails on the Xbox ("can't obtain properties"): K's value was not read on the Xbox.
- To fix in a new commit after the row (not in the frozen copies):
  - the watchdog check to `^sizes: WATCHDOG`, and the watchdog's kill silenced;
  - P1's start line NOT SHOWN when absent, as P7;
  - pp2-judge.sh to the lead's decision.
- Told gpu at 15:13: the desk is free for part 2, and the question is with the lead.

## 2026-12-28, 15:02 to 15:04: decision 99: the stall line in row 241's P10 (the lead's word of 15:02)

- Decision 99: the control stays NOT VALID; its numbers are reported beside pp2's, not as the base.
- In P10's log window, "stall after N frames: rptr=0xR wptr=0xW sw=0xS" is counted and reported. It fails P10 only
  when it shows the ring NOT moving, which is when R differs from S or W differs from S.
- Why: the line is written in the timer's callback after its register dump. The timer and every submission run under
  the same work loop's gate (`XenosGPU.cpp:200` and `:235`, `XenosGPU_Submit.cpp:325`), so no batch is written in
  between. All four lines seen had R = W = S.
- Not known: how long the dump takes against the command processor's read of a 7,680-word batch.
- A hang line, a refusal, a lost batch, or sizes that do not end by themselves fail P10 as written.
- pp2-run.sh runs from its frozen copy unchanged; pp2-judge.sh is brought into line after the run.
- Told the lead: pp2-run.sh keeps only the count of stall lines in the sizes window. If any is counted, read them from
  system.log right after the release, before gpu's claim. Asked whether point 2 covers P5 too: P5 counts the same line
  over the whole boot.

## 2026-12-28, 14:59 to 15:01: row 237 PASSED on `h13`; the control of row 241 ran and is NOT VALID as written

- The `h13` boot of 14:58:04 (the owner's eject start after the owner's "works for me" of 14:51:55, a cache boot, three
  processors, XenosGPU 0.0.6d13 from the archive). On the lead's word of 14:58, each step under its own gpusys claim and
  from its frozen copy.
- **Row 237** (`h13-boot.sh` `aea62097`, 14:59:02 to 14:59:29): **PASS**, 27 PASS and 1 NOT SHOWN of 28.
  - K10: the root full-screen attach without the key was refused with 0xe00002e2, value 0, with one refusal line for
    its pid and no screen surface attached.
  - P8: 0 lines "freed or closed" after the health suite's 31 runs through the hold.
  - HEALTH PASS.
  - NOT SHOWN: P7's submission line was not in the boot's log (the registry's 7680 stands).
  - Record: gpu-work/gpusys-h13-boot.
- **Row 241's control** (`pp2-control.sh` `c3b9cb9b`, 14:59:45 to 15:00:17): **NOT VALID as written**, 11 of 13 PASS,
  C6 and C8 FAIL.
  - Both failures count the driver's "stall after N frames" line. The timer logs it when it finds the ring busy 10
    ticks in a row, `XenosGPU.cpp:501`.
  - Without the rule, the 7,680-word batches did that twice: at 14:59:57 (rptr = wptr = 0x04d3) and at 14:59:59
    (0x1aff). The ring moved; it was not stuck. Row 215's r64 run (12-27 09:37) logged the same two lines.
  - My criterion took the starving it was meant to measure for a fault.
  - Recorded per size (frames a second, longest gap, time): 1 word 65.8, 17.2 ms, 0.21 s; 4,096 words 62.6, 30.8 ms,
    1.71 s; 7,680 words 19.7, 243.9 ms, 4.05 s. Row 215 had 19.5 and 227.2 at 7,680 words.
  - All 3,000 batches were accepted and completed, none lost.
  - By decision 98 as written, pp2's P10 is now judged against the written line alone. Whether to use these numbers
    anyway is the lead's decision. Record: gpu-work/gpusys-pp2-control.
- Looks for the stall lines (desk free, no quiet claim): grep of system.log, read only.

## 2026-12-28, 14:22 to 14:29: decision 98: row 241's control and verdict written (the lead's word of 12:43, after the reset)

- Decision 98 (the lead, 12:43): the rule is judged by part 1's P10, and part 2 decides only harm. The control is the
  same sizes reading on the `h13` boot, as a recorded step after row 237 is judged.
- `gpusys/present-priority` `1fd41e0`, pushed: `XenosGPU/test/pp2-control.sh` (`c3b9cb9b`) and `pp2-judge.sh`
  (`0bd3d730`), frozen in `gpu-work/gpusys-pp2-frozen/`.
  - The control runs only if `gpu-work/gpusys-h13-boot/boot.txt` ends "h13 boot: PASS", and stops before the sizes
    if that record's boot is not this boot.
  - Its sizes block and its log reading are pp2-run.sh's, byte for byte (`diff` of the two blocks empty).
  - 13 criteria (C0 to C8) decide whether the control is VALID. The commit message says 16 criteria: there are 13; 16
    is the number of planted faults.
- The numbers, in row 241 at 14:28, use r (the desktop's frames a second), g (the longest gap) and t (the size's time):
  - HARM: a batch not whole on pp2; or at 4,096 or 7,680 words r_p < 0.90 r_c, or t_p > 1.20 t_c.
  - HELPS: no harm, every P10 PASS, and at 7,680 words r_p >= 1.20 r_c, r_p >= r_c + 5.0 and g_p < g_c.
  - NO EFFECT: everything else.
  - The margin is above the spread of two earlier readings without the rule (7,680 words: 19.5 and 21.8 a second).
  - Without a VALID control: the written line alone, "against an older base (row 215)".
- Dry runs (0 real ssh calls): the control 13 of 13 PASS. Each of 16 planted faults stops or FAILs where expected:
  - row 237 not PASS, or its verdict absent;
  - a quiet desk, a held desk, another boot;
  - two processors, 0.0.6d14, a tool's MD5, the key or its line;
  - a lost batch, the watchdog, a stall in the sizes, health, a new Dock, a hang.
- The judge: ten made-up pairs, each the designed verdict. The same cases run again from the frozen copies.
- Row 237 got a pointer only: the control comes after it and cannot change its result.

## 2026-12-28, 12:39 to 12:44: the kits of rows 237 and 241 checked again (the lead's ask of 12:39; the Xbox hangs on `o1p`, no look)

- Host and G5 only. On the host and on the G5 the MD5s match the rows' lists: XH13.MKE `5cf6d9f6`, XL3S `e50f827d`,
  XPP2.MKE `fb8df222`, the executables `52d245d9` and `3d6b97e8`, the frozen scripts `a567250a`, `aea62097`, `a4d13a68`,
  `f62296cb`, plist-keys.py `a9d987f8` and xbox-health.sh `16dd8795` (each the same as on its branch), and the tools
  fs-test `b35b264b`, fs-props `00463bb1`, k10-attach `9d248225`, gs1-submit `f402b8ad` and xenos-gpu `6ac90631`.
- The dry runs from the frozen copies behind the fakes, with the real ssh replaced by the refusing shim: h13-boot 28 of 28
  PASS, pp2-run 29 of 29 PASS, 0 real ssh calls. With the desk as it is now (platform's claim, quiet=yes), both stop at
  "a claim says quiet=yes" before any ssh call.
- **Found: row 241's part 2 cannot reach "helps" as written.** The timer presents every 15 ms (`kPresentIntervalMS`,
  `XenosGPU.cpp:16`), so about 66.7 a second at most. A priority present only fills a tick that the timer found busy.
  The control's P (gpu, 10:04) was 59.9, which is 90 % of that, and "helps" needs 65.9. The demo does not starve the
  desktop's present: the game thread is its limit (row 230). Proposed in row 241, for gpu and the lead before the `pp2`
  boot: judge the rule by part 1's P10, and part 2 only for no harm. P10's base on this archive less the key would be
  the same sizes reading on the `h13` boot. That script is not yet written: the 5-hour window was at 64 %.

## 2026-12-28, 10:27 to 10:29: main (9b987d1, the App GLD path merged on the owner's word of 10:24:41) merged into my two branches

- On the lead's word of 10:27. `gpusys/submit-free-race` 7bcba8c and `gpusys/present-priority` 96cff20, merge
  commits, pushed. The merge changes XenosGLD, libxenos' `xenos_cmd.[ch]` and `xenos_bands.h`, `tools/gpu` and docs;
  no file of XenosGPU, XenosAccel, `include`, `common` or the SDK (the kexts' inputs by `common/kext.mk`). Both
  branches now differ from main only in XenosGPU's files.
- **XH13.MKE (`5cf6d9f6`) and XPP2.MKE (`fb8df222`) stand**, and so do their scripts and frozen copies.
- The host tests on the merged trees, with main's `xenos_cmd.c`: test-gs1-batch 6 checks, test-present-priority 73,
  test-full-screen 100 (both branches), test-submit-hold 73: all PASS, 0 failures. `gs1-submit` on the G5 is not
  rebuilt: the binary of the frozen scripts (`f402b8ad`) stays.

## 2026-12-28, 09:07 to 09:15: third review of the App GLD merge candidate (the lead's ask of 09:07)

- `gpu/main-appgld` 5b911d1 against main 4815bc5, the candidate's own change, read only (nothing built or run). The
  findings with file:line are in coordination/notes/gpu.md, section "gpusys, 2026-12-28 09:14": (a) 0, (b) 2, (c) 7.
- b1: on 0.0.6d11 a root attach without the full-screen key gets the screen surface. The GLD takes its fence number as a
  back buffer; the command check refuses the copy; the GLD never detaches.
- b2: `split` also runs windowed, where the kernel's desktop present (which takes no fence) can draw through EDRAM
  between its pieces. It is off by default.
- Decision 94 (the lead 09:17): the candidate stays 5b911d1; gpu fixes b1 and b2 after the merge.
- My report message was held back by this session's permission mode. The lead read the notes section instead and
  asked that it not be sent.

## 2026-12-28, 08:32: row 241's part 0 on the `mf3` boot: PASS, 11 of 11

- On the lead's word of 08:32. `pp2-part0.sh --run` from the frozen copy (`a4d13a68`), 08:32:20 to 08:32:37,
  under gpusys's claim, released at 08:32.
- The copies at XPP2 `fb8df222`, XL3S `e50f827d`, XH13 `5cf6d9f6`; only XenosGPU's plist `c0e3fa1c` and executable
  `3d6b97e8` differ; link check valid, no-load link exit 0; plist keys: CFBundleVersion and XenosGPUPresentPriority (2)
  against both; the nine kexts unchanged. Nothing loaded, no GPU client opened. Record: gpu-work/gpusys-pp2-part0.
- Decision 93 (the lead 08:30): row 241's base is a control run of the same demo with the sampler, right after row
  236 on the `mf3` boot; written into the row. The lead's entry `pp2` is prepared and rehearsed, nothing staged.

## 2026-12-28, 08:29: main (4815bc5, 0.0.6d11 merged on the owner's word of 08:26:10) merged into my two branches

- Main's tree `9e3e417e` equals gpusys/main-d11 2a816ca's (`git diff 2a816ca origin/main` empty).
- Merge commits, no rebase, each changing no file:
  - `gpusys/submit-free-race` `e00a64f` (tree `65b2cb4e` as before);
  - `gpusys/present-priority` `dd97452` (tree `5b57cc52` as before).
- XH13.MKE stays as built. The kext's inputs (Makefile, XenosGPU without test/, common, include, libxenos) are the same
  between its source fb77fd1 and e00a64f: 0 files differ. The same holds for XPP2.MKE between 12be772 and dd97452.
  The trees did not change, so the host tests' results stand without a new run.

## 2026-12-28, 08:27: row 241's part 2 written (gpu's sampler)

- gpu built the sampler (`gpu/xenos-driver` `5c7e08f`: q3-demo-run.sh `5905b884` with `Q3_DEMO_GPU_SAMPLE=1`,
  q3-gpu-sample.sh `8b14f1d6`; the MD5s checked on the fetched branch). Once a second "T N S" from my xenos-gpu
  status and fs-props; the span is "the game drawing", from the first rise of XenosGPUDrainSubmits to the last;
  P = ΔN/ΔT.
- Row 241's part 2 is in the queue:
  - Q1 to Q6 in numbers: fps at least row 236's less 5 %, the attach refused once, pictures 20/50/80 equal to row
    205's, late refusals at most 2 of reason d, q3config.cfg equal, the login user, the sampler's span at least 30 s.
  - The rule decides by P against row 236's P: at least 1.10 times is "helps", within ±10 % "no effect", below 0.90
    times "harm". This holds only if row 236 runs with the option, on the lead's word.
- A fact corrected in the row: the sampler opens one client a second (xenos-gpu status). fs-props reads the registry
  only.

## 2026-12-28, 08:25: row 237's part 0 on the `mf3` boot: PASS, 11 of 11

- On the lead's word of 08:25 (the desk free, the boot still `mf3` of 08:15:57). `h13-part0.sh --run` from the frozen
  copy (`a567250a`, plist-keys.py `a9d987f8`), 08:25:26 to 08:25:47, under gpusys's claim, released at 08:25.
- The copies at XH13 `5cf6d9f6`, XL3S `e50f827d`, XMF3 `59b61bd3`; 20 files each, only XenosGPU's two files differ
  against XL3S and XMF3; link check valid, no-load link exit 0; plist keys CFBundleVersion only; no full-screen, ring or
  submission key; the nine kexts the same before and after.
- Nothing loaded, no GPU client opened. Queue row 237 marked "part 0 passed". Record: gpu-work/gpusys-h13-part0.

## 2026-12-28, 08:21: row 233's reading on the `mf3` boot: PASS, 18 of 18

- On the lead's word of 08:17 (the desk free). The boot: the owner's eject start of 08:15:57 onto `mf3` (MF3.ELF +
  XMF3.MKE, XenosGPU 0.0.6d11), three processors, a cache boot (BootXCacheHits 0xc4).
- `mf3-boot.sh --run` from the frozen copies (`8a2bb82c`, xbox-health.sh `16dd8795`), 08:21:20 to 08:21:39, under
  gpusys's claim, released at 08:21.
- P1 to P7 all PASS:
  - P1: the desktop's four processes, 3 processors, 49875000, the cache as predicted.
  - P2: the nine kexts at XMF3's versions.
  - P3: no full-screen key; fs-test refused as root and as the login user.
  - P4: the six numbers twice; full-screen attaches and refusals 0, waited 0, busy 0; DrainSubmits 0 to 1 by the
    health suite.
  - P5: 12 XenosGPU lines; no full-screen, stall, hang or refused-batch line.
  - P6: HEALTH PASS.
  - P7: XenosGPUSubmitWords 7680, the three keys absent.
- Not shown: P7's submission line was not in this boot's log (the registry stands).
- Left: nothing loaded or unloaded, no GPU client open, the folder removed. Queue row 233 marked passed. Record:
  gpu-work/gpusys-mf3-boot.
- Row 241's part 2: gpu agreed the demo line (row 236's, unchanged) and four more criteria. I gave gpu the two
  tools (xenos-gpu `6ac90631` status, fs-props `00463bb1`) and asked for a 1 s sampler instead of a bracket around
  the whole game: idle ticks present at the timer's full rate and would hide the starvation. Waiting for gpu's choice.

## 2026-12-28, 08:15 to 08:20: row 241's host part: XPP2.MKE and its two scripts (the lead's word of 08:15)

- **XPP2.MKE** `fb8df222`, 509,376 bytes (G5 `~/osx360-build/gpusys/pp2/`, host `gpu-work/gpusys-pp2/`):
  - row 237's XH13.MKE with only XenosGPU replaced: the executable `3d6b97e8` (0.0.6d14) and the plist `c0e3fa1c`;
  - the plist is XH13's with CFBundleVersion 0.0.6d14 and `XenosGPUPresentPriority` = 2 (an integer);
  - G5 mkextunpack: 20 files, 10 executables, only XenosGPU's two files differ against XH13;
  - plist-keys against XH13: the version and the one extra key (2).
  One kext changed against XH13, so the boot comes only after row 237 has passed (in the row). The windowed limit
  stays 7,680 (main's keys).
- **Scripts** (`gpusys/present-priority` `9abee90`; frozen in `gpu-work/gpusys-pp2-frozen/`, pp2-part0.sh
  `a4d13a68`, pp2-run.sh `f62296cb`):
  - `pp2-part0.sh` (11 criteria): as h13-part0.sh against XL3S and XH13.
  - `pp2-run.sh` (29 criteria): as h13-boot.sh without P9, plus the start line naming K = 2, plus P10,
    gs1-submit --sizes 1,4096,7680 1000. P10 wants every batch done, the desktop at 25 frames a second or more and at
    most 100 ms without a frame at 4,096 and 7,680 words, and XenosGPUPriorityPresents up. P4 now judges only
    XenosGPUDrainBusy 0; XenosGPUDrainWaited is recorded, since a submit may now wait for a present.
  - Dry runs behind a fake ssh and desk, the real ssh replaced by a refusing shim, 0 real ssh calls: 11 of 11 with 5
    planted faults each FAIL; 29 PASS with 12 planted faults each FAIL.
- **Part 2, Quake's windowed play,** is gpu's: asked gpu at 08:16 for the demo line (row 236's line as the control on
  `mf3`, the desktop's frame counter before and after the demo). Not agreed yet.
- Queue row 241 brought up to this.

## 2026-12-28, 08:05 to 08:13: present priority, XenosGPU 0.0.6d14 behind `XenosGPUPresentPriority` (the lead's word of 07:52, item 3)

- **Why this piece:** the windowed play on main's key set reaches the screen through the desktop's present. Under
  back-to-back 7,680-word batches that present ran at 19.5 frames a second (row 215), and at 0.1 under 15,360. A
  windowed limit above 7,680 needs the present's share first (row 234: 781 of 1,978 live-map frames dropped, the
  fullest strip 8,081 words).
- **Code** (`gpusys/present-priority` `12be772`, cut from `gpusys/submit-free-race` `e9e679a`):
  - `XenosPresentPriority.h`: the key's value K (1 to 10; anything else off) and the rule: due when the timer has found
    the ring busy at K ticks in a row, on the desktop's own path.
  - The timer's drained branch moved unchanged into `XenosGPU::presentDesktop`. After its drain a submission draws it
    when due, resets the busy run, waits for that to drain, and only then takes the hold (so the hold's sequence comes
    after the present's fence).
  - Not while the full screen is attached or a flip is on. `XenosGPUPriorityPresents` is published with the drain
    numbers, only with the key. A start line names K.
- **Host:** test-present-priority 73 checks, 0 failures: the key, the rule, and a model of the timer against one
  client submitting back to back.
  - The model's times are the submit call's measured 167 us + 0.39 us a word. The present's GPU time of 1.5 ms is not
    measured. The client's turnaround (300 to 800 us) is spread pseudo-randomly; without the spread the model locks
    into one phase.
  - With K = 2: 28.6 to 38.6 presents a second at 4,096 to 15,360 words (NOP and drawing batches), the longest gap at
    most 45.8 ms, the client at least 95 % of its batches.
  - Without the rule: 0.0 to 22.4 presents a second. The commit message says "0.0 to 26" from a first, unspread run
    of the model; 22.4 is the right number.
  - test-submit-hold 73, test-full-screen 100, test-submit-limit 51 (it links XenosCommandCheck.c, as its header
    says): PASS.
- **G5:** two clean builds (`pp1-src`, `pp1b-src`), the same bytes. Executable `3d6b97e8`, 363,996 bytes, 0
  warnings; plist `5259bca1`, against 0.0.6d13's only the version. Imports 418, the same set as 0.0.6d13's; no
  64-bit division, no weak symbol, the same sections.
- **Queue row 241** proposed: entry `pp2`, XPP2.MKE (XH13 with XenosGPU 0.0.6d14 and the key at 2; not built yet).
  P10: gs1-submit --sizes 1,4096,7680 1000 with the desktop at 25 frames a second or more and at most 100 ms without
  a frame. Scripts and archive on the lead's word.

## 2026-12-28, 07:53 to 08:06: row 237's scripts, P9's k10-attach, XH13's facts for the lead's staging (the lead's word of 07:52)

- **The order:** host only while platform's control Kc holds the Xbox under a quiet claim (no look). Nothing ran on an
  Xbox; no stick.
- **Scripts** (`gpusys/submit-free-race` `e9e679a`, test files only; the kext's source is `fb77fd1`'s):
  - `h13-part0.sh`, as `mf3-part0.sh`: Tiger's checks of XH13.MKE before staging, 11 criteria (against XL3S and
    against XMF3 exactly XenosGPU's executable `52d245d9` and plist `fe92916b`; link check; no-load link; plist keys
    CFBundleVersion only against both; no full-screen, ring or submission key; the kexts the same before and after).
  - `h13-boot.sh`, as `mf3-boot.sh`: 28 criteria. P1 to P7 as row 233 with XenosGPU 0.0.6d13. P8: no "was freed or
    closed during the submission" line in this boot's log read after the health suite (its 31 runs of xenos-test
    submit through the hold), HEALTH PASS with the submits counted. P9: k10-attach's refusal (below).
  - `k10-attach.c` (new): one full-screen attach as root by libxenos' `xenos_fullscreen_attach`, the App GLD's call.
    It refuses before the attach unless root, XenosGPUFullScreenTest not true and ScreenStatus 0. If the attach were
    taken (the old path), it detaches at once, before any present; the client's close would detach as well
    (`clientClose`, `closeScanoutTest`). P9 wants 0xe00002e2 with value 0, the refusal line for its pid, exactly one
    such line more, no "screen surface attached" line, ScreenStatus 0 after (by its client and by a new one), and
    the same desktop processes after P9 and the health suite.
    - K10's refusal is not counted in XenosGPUFullScreenRefusals (it comes before the full-screen path), so P4's zeros
      stay as in row 233.
  - G5: `gcc` as fs-test, 0 warnings, two builds the same bytes `9d248225`; links IOKit, CoreFoundation, libSystem
    only. On the G5 at `~/osx360-build/gpusys/h13/tools/k10-attach`.
- **Dry runs** from frozen copies (`gpu-work/gpusys-h13-frozen/`: h13-part0.sh `a567250a`, h13-boot.sh `aea62097`,
  plist-keys.py `a9d987f8`, xbox-health.sh `16dd8795`, each as committed). A fake ssh and a fake desk; the real ssh
  replaced in PATH by a shim that logs and refuses: 0 real ssh calls.
  - part 0: 11 of 11 PASS; 5 planted faults, each FAIL (a third differing file, a full-screen key in the new plist,
    the kexts changed, a copy's MD5, XMF3's version);
  - the boot reading: 28 of 28 PASS; 11 planted faults, each FAIL (the old path's taken attach 4 FAILs; a refusal for a
    freed allocation; another pid; two refusal lines; a new Dock; ScreenStatus 1; XenosGPU 0.0.6d11; the key present;
    no P9 output; HEALTH FAIL; six processors);
  - a quiet=yes claim and a held desk stop both scripts before any ssh call.
  - One bug found by the dry run and fixed before the commit: a criterion read `$#` inside `crit`'s eval, which saw
    crit's own two arguments.
- **For the lead's staging of `h13`:** `XH13.MKE` `5cf6d9f69d9cab4a0f67a3edf2ee8d93`, 508,544 bytes, at
  `~/osx360-build/gpusys/h13/XH13.MKE` on the G5 (MD5 read there this morning). Composed from the default's
  `XL3S.MKE` `e50f827d` with only XenosGPU's executable and plist replaced. The plist is XMF3's (`4011de8d`) with
  CFBundleVersion 0.0.6d13. Decision 34 on the G5's unpacks: XenosGPU's plist against XMF3's "1 DIFFERENCES",
  CFBundleVersion 0.0.6d11 to 0.0.6d13, and the personality keys SAME; against XL3S's only CFBundleVersion (0.0.5).
  Personality keys: XenosGPUCachedReadbackWindowServer, XenosGPUCursorTest, XenosGPUEdramInit, XenosGPUScreen and
  XenosGPUScreenTest.
- **Queue row 237:** the criteria in numbers and the scripts' MD5s written in (08:02).

## 2026-12-28, 04:36 to 04:40 (the log's commit 04:40:54): K10's fix (0.0.6d13) beside the race fix, XH13.MKE, row 237 for both (decision 90)

- **Decision 90 (04:36):** the candidate `2a816ca` stays as it is. K10's fix is a commit of its own on
  `gpusys/submit-free-race`, with a host test if the path can be reached on the host, a clean G5 build and the imports
  compared, and row 237 brought up to it: one boot, one kext changed, both fixes.
- **`fb77fd1` (0.0.6d13, pushed):** `XenosGPUClient::screen` now asks `xenosFullScreenAttachRoute` (`XenosFullScreen.h`).
  - Without the bit: the screen surface's attach, as always.
  - The bit with `XenosGPUFullScreenTest`: the full screen's.
  - The bit without the key: refused with kIOReturnNotPermitted and the line "full screen attach refused for pid N:
    XenosGPUFullScreenTest is not true" (at most 20 a boot, with the other refusals).
  - Every attach without the bit passes 0 (WindowServer's, the desktop GLD's at `xenos_gpu_exec.c:728`, xenos-test's
    at `:1106`); only libxenos' `xenos_fullscreen_attach` and the App GLD set it.
- **Host:** test-full-screen 100 checks, 0 failed (3 new). test-submit-hold 73 and test-fs-frame 21 (C, includes the
  header): PASS.
- **G5:** two clean builds (`k10-src`, `k10b-src`, KEXT_VERSION 0.0.6d13): exit 0, 0 warnings, the same bytes.
  - Executable `52d245d9a523cf6b4b2f84760fd1e250`, 362,368 bytes. Plist `b4afa961`, which differs from 0.0.6d11's only
    in the version.
  - Imports 418, the same set as 0.0.6d11 and 0.0.6d12. No 64-bit division, no weak symbol, the same sections.
- **XH13.MKE** `5cf6d9f69d9cab4a0f67a3edf2ee8d93`, 508,544 bytes, at G5 `~/osx360-build/gpusys/h13/`:
  - XL3S.MKE with XenosGPU's executable and its plist replaced; the plist is XMF3's with 0.0.6d13 (`fe92916b`). The other
    9 kexts are byte-identical.
  - The G5's mkextunpack gives 20 files and 10 executables. Against XL3S and against XMF3, only XenosGPU's two files
    differ.
  - The inputs are in `gpu-work/gpusys-h13/`. **XH12.MKE (0.0.6d12 alone) is superseded: not to be staged.**
- **Row 237** (04:40): the entry is now `h13`, with both fixes. P9 is new: a full-screen attach as root is refused,
  and the screen surface stays unattached. The step that asks it needs a small tool (fs-test refuses before attaching
  when the key is absent), written with the scripts `h13-part0.sh` and `h13-boot.sh`.
- The names H13 and XH13 were free at 04:40: on the stick's list of 12-27 (490 files), in the queue, the desk log,
  the decisions and the lead's log.

## 2026-12-28, 04:14 to 04:35: the race K3 fixed on `gpusys/submit-free-race` (0.0.6d12), XH12.MKE, queue row 237 (the lead's word of 04:15)

- **The lead's word (04:15):** fix the race of K3 on a branch of its own, cut from `gpusys/main-d11`'s tip (the merge
  candidate stays `2a816ca`). With it: a host test that fails before and passes after, a clean G5 build, the imports
  compared, and a queue row proposal. Anything in 0.0.6d11 that bears on gpu's 17.5 fps on `mf2` against 26.7 on `r64`
  goes into `coordination/notes/gpu.md`. No Xbox, no stick.
- **The race (K3, 12-27 18:46):**
  - A submission takes the caller's allocations under the heap lock, then lets the lock go for the check and the
    drain (up to 100 ms).
  - It noted its fence on the allocations only after the ring words.
  - A free (`freeMemory`) or a close (`freeAllMemory`, then the reaper) of another thread in between went through. The
    batch then reached the GPU with pages that were free or already another client's. This has been so since step 1.4.
- **The branch** `gpusys/submit-free-race` (pushed), two commits:
  - **`c177651`:** the bookkeeping moves into the new `XenosGPU/src/XenosSubmitHold.h`, as static inline functions and
    templates without kernel headers, the way `XenosFullScreen.h` is written. They are the
    snapshot (now with each region's handle, `_submitHandles`), a hold between the drain and the first ring word that
    does nothing yet, the note after the ring words, the free's busy rule, the reaper's rule and the fence
    arithmetic. The kernel calls them in its old order.
    - The new `XenosGPU/test/test-submit-hold.cpp` runs a free, a free with the pages taken by another client, a
      close, a close with a mapping still held, and a free of an allocation the batch does not use. It runs each at
      every point where the submission does not hold the heap lock.
    - **On this commit: 61 checks, 20 failures (15 batches ran with a freed allocation): FAIL**, as it should before
      the fix.
    - G5 clean build `hold1b-src`: exit 0, 0 warnings, executable `74b0e61b`.
    - A first try did not compile: in the kernel SDK `UInt32` is `unsigned long`, so `UInt32 *` does not match the
      header's `uint32_t *`. `_submitHandles` is a `uint32_t *` since.
  - **`32eb3b6` (0.0.6d12):** the hold is now real. Under the heap lock, it notes the fence the batch will write
    (`_fenceSubmitted + 1`; all fences are taken under the command gate, and none between the hold and the fence) on
    every allocation the batch uses. It does so only if each one still has the snapshot's handle and owner and is no
    zombie. Otherwise it holds none, and the batch is refused with kIOReturnNotFound, the lost handle in detail, and
    the line "refused a batch of N words: allocation H was freed or closed during the submission" (five a boot).
    Nothing of the batch is written. The note after the ring words only reports the fixed scanout reservation.
    - **Host:** test-submit-hold **73 checks, 0 failures: PASS.**
    - Mutants (scratchpad only, not committed): a hold that checks but does not mark gives 12 failures; one that marks
      but does not check gives 12.
    - One without the zombie test gives 0 failures: the owner test covers it, since `freeAllMemory` sets the owner to
      NULL together with the zombie flag.
    - test-submit-limit 51 and test-full-screen 97: PASS.
    - **G5:** two clean builds (`hold2-src`, `hold2b-src`, KEXT_VERSION 0.0.6d12): exit 0, 0 warnings, the same bytes.
      Executable `69b1e9f64273d97129edf5d907148c4b`, 361,936 bytes. Plist `3ca5977f`, which differs from 0.0.6d11's
      built plist only in the version.
    - **Imports** 418, the same set as `d11-src`'s 0.0.6d11 (`c6f7879e`). No 64-bit division, no weak or coalesced
      symbol, the same sections.
- **XH12.MKE** `451ead20a991ffc2f77efc7ac764dc99`, 508,384 bytes, at G5 `~/osx360-build/gpusys/h12/`:
  - It is XL3S.MKE (`e50f827d`) with XenosGPU's executable and plist replaced by `mkext_edit.py`; the other 9 kexts are
    byte-identical.
  - The plist is XMF3's with CFBundleVersion 0.0.6d12 (`de2c6001`), so the four test keys are absent, as on `mf3`.
  - The G5's mkextunpack gives 20 files and 10 executables. Against XL3S and against XMF3, only XenosGPU's two files
    differ.
  - The inputs and the archive are in `gpu-work/gpusys-h12/` (never committed).
- **Queue row 237** (proposed, 04:31): one boot of XH12 after row 233 has passed, with criteria P1 to P7 as row 233 and
  P8 (the health suite's submissions accepted, 0 lines of the hold's refusal).
  - The boot does not show the race itself: no client of ours frees during its own submission. The host test stays
    the evidence for the fix.
  - The scripts `h12-part0.sh` and `h12-boot.sh` (from mf3's) are not written yet.
- **For gpu** (`coordination/notes/gpu.md`, 04:31):
  - The kernel agrees with gpu's reading of 04:22. Without `XenosGPUFullScreenTest`, the game's attach takes the
    screen surface's path, which answers it `e00002e2` (`XenosGPUClient.cpp:99-131`).
  - On `fo11`'s archive, the App GLD at `bfc31ce` still reads 7,680 words: it reads the size once, before its first
    attach. To use the 15,360, it must read the size again after each attach and after each end.
  - The App GLD does not reach the race by the paths read: its frees come after `presentIdle()`.
- **Not changed:** the merge candidate `2a816ca`, `gpusys/main-d11`, this branch's kernel.
- **Seen in passing, not fixed (not asked):**
  - **K9:** an allocation is in the table with its handle and owner from `allocateMemory`'s unlock
    (`XenosGPU_Memory.cpp:142`) until its zeroing ends (`:155-159`) and `memory` is set (`:172`).
    - The snapshot takes it, so a batch of another thread of the same client can name pages that are not zeroed yet.
      They may still hold another client's freed data.
    - Skipping an allocation whose `memory` is still NULL in `xenosSubmitSnapshot` would close it. The same host model
      fits a test.
    - This is read from the code; nothing has shown it.
  - **K10 (the lead's question, received after 04:33 and answered 04:35, on main's key set):** an attach with bit 0 is meant to be refused without
    `XenosGPUFullScreenTest`. Risky features stay off by default, and "without it, the attach as before" is the code's
    own comment (`XenosGPUClient.cpp:99-101`).
    - But "as before" is the screen surface's attach (`:124-131`), which ignores bit 0. On XL3S, XMF2 and XMF3
      (`XenosGPUScreenTest` true), it is allowed for an administrator client.
    - That client then holds the screen surface (`XenosGPU_Flip.cpp:488-515`), and the value it gets is the seed fence,
      not a back buffer.
    - The App GLD would take that number as `fsBack` (`xenos_gld_app_gpu.c:427-434`), and libxenos would set its attach
      mark (`xenos_client.c:43`).
    - Not reached on `mf2`: the refusal `e00002e2` there shows that the demo's process was no administrator.
    - So row 236 must run the game as the login user, as on `mf2`. A fix would refuse a bit-0 attach with
      kIOReturnNotPermitted when the key is absent (one condition in `XenosGPUClient::screen`). It is proposed only,
      and waits for the lead's word.
  - The fence `_fenceSubmitted + 1` is 0 after 2^32 fences, and a hold of 0 counts as complete. This was so before
    as well (`++`). At a thousand fences a second it would take 49 days of uptime.

## 2026-12-27, 19:01: row 233's part 0 on `l3t`: PASS 11 of 11 (the lead's word of 19:00)

- The lead's word: the desk free, the owner at the console and told of two short checks. `mf3-part0.sh --run` from
  a frozen copy (`gpu-work/gpusys-mf3-frozen`, the script `75759141`, the key tool `a9d987f8`, both as committed).
- On the default `l3t` (booted 16:00:21, XenosGPU 0.0.5 loaded) under gpusys's claim 19:01:13 to 19:01:34:
  - the copies by MD5: XMF3 `59b61bd3`, XL3S `e50f827d`, XFO11 `4833e58b`;
  - Tiger's mkextunpack of the three: exit 0, 20 files each, the names the same, 10 executables;
  - against XL3S only XenosGPU's executable `c6f7879e` and plist `4011de8d` differ; against XFO11 only the plist;
  - the link check: "appears to be valid"; the no-load link: exit 0, XenosGPU's symbol file 284,656 bytes;
  - the plist keys: against XL3S only CFBundleVersion (0.0.5 to 0.0.6d11); against XFO11 the four test keys
    missing (XenosGPUFullScreenTest, XenosGPUFullScreenUser, XenosGPURing64K, XenosGPUSubmitWordsFullScreenOnly);
    no full-screen, ring or submission key in the new plist;
  - the project's 9 loaded kexts the same before and after.
- **11 of 11 PASS.** Released "nothing loaded or unloaded; no GPU client opened; /tmp/osx360-gpusys-mf3check
  removed". Results: `gpu-work/gpusys-mf3-part0/` (never committed).

## 2026-12-27, 18:46 to 18:53: the kernel's side of a misbehaving or dying full-screen client (code read, the lead's word)

- **The order** (the lead, 18:46, after the owner's words of 18:45:31 in the desk log): read XenosGPU's client paths
  against a misbehaving or dying full-screen client, for the review's finding 4 (`coordination/notes/gpu.md` from
  line 1257: the App GLD never detaches; the kernel's 3 s watchdog is the way back). Findings with file and line,
  fixes only as proposals. Read on `gpusys/a1-submit-words` (XenosGPU 0.0.6d11, the same `XenosGPU/` as
  `gpusys/main-d11`); the GLD's lines are `origin/gpu/xenos-driver` `8b1a4f0`. Nothing changed, nothing run.
- **K1, the answer to finding 4: the kernel's quick way back exists and is measured; the GLD does not call it.**
  `xenos_fullscreen_detach` (`libxenos/xenos_client.c:172-174`) goes through `XenosGPUClient::screen`
  (`XenosGPUClient.cpp:124-132`: no privilege beyond being the owner) to the full screen's detach
  (`XenosGPU_Flip.cpp:447-451`) and `fullScreenEnd` (`XenosGPU_FullScreen.cpp:195-203`). The desktop was back 33.6 to
  34.2 ms after a detach (fs-test `short` and `long`, rows 173, 176 and 228) and 33.3 to 34.2 ms after SIGKILL (10 of
  10, row 173), against 3,016.9 ms by the watchdog (row 173 P2). In the play row (176 on `ft6`) all five of the
  game's attaches ended by the watchdog, each a picture standing for about 3 s. **Proposal (gpu's files):** the GLD
  calls `xenos_fullscreen_detach` at each way back to Apple's renderer while attached (the three places of finding 4)
  and when its context ends. An attach right after it answers busy until the way back is done (about 34 ms;
  `XenosGPU_FullScreen.cpp:52`). No kernel change; the hardware test exists (fs-test `short`).
- **K2, the watchdog** (`XenosGPU_FullScreen.cpp:60-61, 252-256`; `XenosFullScreen.h:32-34, 244`): 3,000 ms without an
  accepted present (key `XenosGPUFullScreenWatchdogMS`, clamped to 500..30,000). Busy, bad-fence and not-permitted
  presents do not count (`XenosFullScreen.h:209-223`). A client that keeps presenting a fence already completed keeps
  the screen without drawing (`:215` accepts any fence up to the last submitted): by design, ended only by its
  detach or close. A stopped or hung client: the watchdog. A shorter watchdog would shorten K1's stand but end
  attaches in slow stretches (loads); the longest gap between two presents of a game is not measured. **Proposal:**
  count the longest gap between two accepted presents of an attach in `XenosFullScreen::present` (one compare) and
  print it in the off line; host test in `test-full-screen.cpp`. Then the watchdog can be chosen by a number.
- **K3, a race, there since step 1.4 (not new in 0.0.6d11): a free or a close is not ordered against a submit.** The
  submit runs in the gate (`XenosGPU_Submit.cpp:289`), reads the client's regions under the heap lock (`:159-168`),
  waits up to 100 ms for a drained ring (`:205-213`), writes the ring (`:215-247`), and only then marks the regions'
  last use (`:249-258`). `freeMemory` (`XenosGPU_Memory.cpp:183-215`, from `XenosGPUClient::release`,
  `XenosGPUClient.cpp:189-191`) and `freeAllMemory` (`XenosGPU_Memory.cpp:220-236`, from `clientClose`,
  `XenosGPUClient.cpp:54`) take only the heap lock. An allocation that another thread of the same client unmaps and
  frees between `:168` and `:250` passes the fence test with its old last use; its pages go back to the heap (and may
  go to another client) while the queued batch reads or writes them. Needs two threads of one client; the drain wait
  makes the window up to 100 ms. The App GLD frees and grows its picture and texture memory
  (`xenos_gld_app_gpu.c:336, 342, 353`) while a player thread may submit (`raster pipeline` or `pair`): whether its
  drain orders the two is gpu's code. Whether a dying process's close can overlap its own submit: not known (xnu's
  order of task termination was not read). **Proposal:** in `submitActionBody`, after the drain wait and before the
  first ring word, one heap-locked section that checks each used region's slot still holds the same handle and
  owner (else kIOReturnNotFound, nothing written) and sets its last use to the sequence this batch takes
  (`_fenceSubmitted + 1`; the gate keeps any other fence out until `:234`). Host test: the check-and-mark as an inline
  function over a slot table (as `XenosSubmitLimit.h`): unchanged, marked; freed in between, refused; reused by
  another owner, refused. The race itself only on hardware (a two-thread fs-test mode).
- **K4, my libxenos (0.0.6d11): the attach mark can outlive the attach.** The kernel's status is one for all clients
  (`XenosGPU_Flip.cpp:443-445`): 1 or 2 while anyone holds the screen surface, also during the way back until
  `flipOff` (at most 200 ms, `XenosFullScreen.h:35`). libxenos clears the mark only on a status of 0, a detach or a
  not-permitted present (`xenos_client.c:40-58, 211-218`). So a large submit refused during the way back keeps the
  mark (one more refusal follows), and while another client holds the screen (`XenosGPUScreen` is true in the
  default's plist: WindowServer may attach the screen surface) every batch of this client above 7,680 is refused,
  each with a status call. Reached today: no. The GLD reads `xenos_submit_words` once at open, before any attach
  (`xenos_gld_app_gpu.c:329-330`), and decision 87 clamps it to 7,680. **Proposal:** in `xenos_submit`, after
  kIOReturnBadArgument with reason 0 for a size above the plain number, clear the mark when the call's other reason-0
  causes are ruled out on the client's side (offset a multiple of 4, offset + 4 x words within the buffer): then
  the size alone was refused, so this client is not attached. Host test: cases in `test-client-words.c`.
- **K5, for the review's finding 8: while attached, every batch between two of the client's own takes a fence.**
  `present()` hands each tick to `fullScreenTick` (`XenosGPU.cpp:442-445`), so the desktop's present (no fence,
  `:460-466`) and `pointerTick` do not run; stale and lift answer unsupported (`XenosGPU_Flip.cpp:464-466`); a hold's
  end writes no ring words (`XenosGPU_Pointer.cpp`, `holdEnd`). The way back's record takes a fence
  (`XenosGPU_FullScreen.cpp:214`, `XenosGPU_Debug.cpp:92-98`), and so does every other client's submit
  (`XenosGPU_Submit.cpp:234`). So the GLD's fence-gap guard sees every batch between two pieces of a frame; "the
  kernel's own present between two pieces" does not happen while attached. Not read: the debug client's operations
  (a test tool; `injectHang` writes with a fence).
- **K6, what a second client sees while one is attached.** Its attach: busy (`XenosGPU_FullScreen.cpp:52`;
  `XenosGPU_Flip.cpp:490` for the screen surface). Its present: not permitted (`XenosGPU_Flip.cpp:464-466`); stale and
  lift: unsupported; detach: not permitted (`:448`). Its submits go into the one FIFO between the attached client's,
  at most 7,680 words with the key (`XenosGPU_Submit.cpp:118-127`), and the address check gives it neither scanout
  buffer (`:171-182` add them only for the owner). Its fence waits as before. The status tells it the screen is
  attached (1 or 2), not by whom. After an end the old owner gets the same: in the play row the GLD's next batch drew
  into the old buffer and was refused by the address check (reason 7 at word 198, four times): the screen's guard
  after the end is measured.
- **K7, a dying client.** `clientClose` (`XenosGPUClient.cpp:52-61`) runs the gated close (`XenosGPU_Flip.cpp:344-370`):
  the way back starts; a present sleeping in the gate wakes and answers aborted (`XenosGPU_FullScreen.cpp:139-141,
  199`); its sleeps are interruptible (`:147`, `XenosGPU_Debug.cpp:191`); a submit in its drain wait ends within
  100 ms. Its allocations become zombies until their fences and mappings are gone (`XenosGPU_Memory.cpp:220-256`). The
  way back records only on a drained ring (`XenosFullScreen.h:241`) and starts with a wait for idle
  (`XenosGPU_FullScreen.cpp:207-208`), so the client's last batch finishes before the desktop is drawn; a batch whose
  read pointer stands still 2 s is a hang (`:226-236`): the GPU is lost for the boot and the CPU refresh comes back
  (`XenosGPU.cpp:402-424`). Minor, there before: once the attach has ended, the client's fence waits sleep with
  `IOSleep(1)` again (`XenosGPU_Debug.cpp:145`), uninterruptible, up to the wait's limit (at most 10 s), and a kill
  waits that out.
- **K8, the gate during a submit's drain wait:** up to 100 ms of `IODelay(10)` polls in the gate
  (`XenosGPU_Submit.cpp:205-213`); the tick, the watchdog, flips and closes wait behind it. Measured: 0 waited and 0
  busy in the game's 24,005 submits of the play row.
- **For the merge of 0.0.6d11:** nothing here is new in 0.0.6d11 or blocks it; K3 and K4 are proposals for a later
  version, K1 is gpu's.

## 2026-12-27, 18:20 to 18:23: the burst: `gs1-part0.sh`'s ioreg check fixed (host only)

- The lead's word after the merge branch ("At 18:20 then your other item (the ioreg fix), by the burst's
  rules"). The 5-hour window read 0 % right after 18:20:12 (its reset).
- **The fault** (found 12-15, part 0 of gs1): `ioreg -r -c XenosGPU -l -d 1` printed Tiger's usage text (Tiger's
  `ioreg` has no `-r` and no `-d`), so 0.6's ioreg half counted 0 lines whatever the registry held: a criterion that
  could not fail. And Tiger's `ioreg -c XenosGPU -l` stops at the IODTNVRAM entry before XenosGPU (gpu 2026-12-13;
  part 1, 2026-12-15), so no ioreg form can carry the criterion.
- **The fix:** 0.6 rests on `gs1-submit --property`'s own registry read: `XenosGPUSubmitWords absent` exactly (the
  tool prints `absent: no XenosGPU service` when XenosGPU itself is missing) and exit 2. The refusal criterion keeps
  only the refusal lines. `ioreg -c XenosGPU -l` runs once as a note (exit, lines, XenosGPU objects, property lines,
  stops, usage lines), printed under the criteria; no word of its output is in the checked lines, so 0.3/0.4's
  search for "error" cannot catch it. Still 11 criteria.
- **Search:** only `gs1-part0.sh` had the `-r`/`-d` form in `XenosGPU/test` and `XenosAccel/test` (between 18:20 and
  18:21); `fo11-steps.sh`'s `ioreg -p IODeviceTree -w0 -n chosen` is Tiger's form and read the boot kind in row 228.
- **Dry run behind fakes** (the canned answer is part 0's real answer of 12-15 with the ioreg lines replaced):
  - the good answer: 11 of 11, PASS, the note printed; 0 unexpected calls; desk status, claim, release;
  - the remote script holds the new form once and the `-r`/`-d` form 0 times;
  - planted faults: XenosGPU missing (`absent: no XenosGPU service`), the property present (`= 7680`, exit 0), and
    exit 0 alone: each 0.6 FAIL, the script's exit 1, released;
  - the note with a property line, and no note at all: PASS (the note is not a criterion; "ioreg note: none");
  - the two new remote lines run against a canned `ioreg` (XenosGPU, the property, the IODTNVRAM stop): one note
    line, 0 words that 0.3/0.4 would catch.
- The heading of 12-15's question (c), second part, said "18:40 to 18:37". Its commit `aa5fe41` is from 18:37:14;
  its start is not recorded. The heading now says so.
- **The lead's word after its check of `gpusys/main-d11` (7858c17 checked: privacy 0, my files only, no keys in the
  plist, XMF3 against XL3S only XenosGPU, 0 imports added):** the log's one line naming the second game (line 600 in
  main, in decision 67's entry: the owner's install before XFT6's no-load check) reworded to "the second game", a
  forward fix: `2a816ca` on `gpusys/main-d11` (its new tip) and `406860c` here. Both subjects say "row 205's entry" by
  my mistake: it is decision 67's entry. No other line names the game (a search of both branches and of main).

## 2026-12-27, 16:09 to 16:24: the merge branch `gpusys/main-d11`, XMF3.MKE, queue row 233 (the lead's word)

- **The order:** the lead's word (not the owner's) after row 228: the merge branch now, from main `38a5f09` with only
  gpusys's files as for 0.0.6d8, the keys absent from the repository's Info.plist; the candidate archive by the
  composition rule (two builds, the same bytes); part 0; a queue row for one short boot.
- **`gpusys/main-d11`** (from main `38a5f09`, in its own worktree):
  - `b588784`, `shared:`: XenosCommandCheck.h's ceiling 7,680 to 15,360 (as `90b4aba`);
  - `61ee624`: XenosGPU/ byte for byte as on this branch at `17d95cb` (0.0.6d9, 0.0.6d10, 0.0.6d11, tools, scripts);
  - `13d9ecb`: libxenos' `xenos_client.[ch]` byte for byte;
  - `f657c14`: mf3-part0.sh and mf3-boot.sh; then the docs.
  - Not in it: gpu's App GLD commits, XenosAccel, other libxenos files. Info.plist names none of the keys (0).
  - gpu's host test `tools/gpu/test-command-check.c` with the new ceiling: PASS, 0 failures (its build line needs
    `-lm` for `xenos_2d.c`'s fmin and fmax).
- **The builds** on the G5 (`mf3-src`, `mf3b-src`, from `git archive` of the branch, with `KEXT_VERSION=0.0.6d11`):
  exit 0, 0 warnings; executable `c6f7879ed668145bdf90ed59f431b68a`, 360,488 bytes, plist `eacd06f0`, both the same
  as XFO11's. A first pair built without `KEXT_VERSION` gave 0.0.5 (`e09fe741`); the trees were removed and sent
  again, since the makefile does not track the version.
- **XMF3.MKE** `59b61bd30686b70e73821f750738b858`, 507,776 bytes, G5 `~/osx360-build/gpusys/mf3/`:
  - the default's XL3S.MKE (`e50f827d`) with only XenosGPU's executable and plist replaced (`mkext_edit.py`);
  - the plist is XL3S's (`0855491e`) with CFBundleVersion 0.0.6d11 (`4011de8d`). The same method gives XMF2's plist
    `dff9e9e6` exactly;
  - G5 mkextunpack: 20 files each, the same names, 10 executables; only XenosGPU's two files differ;
  - plist-keys: against XL3S CFBundleVersion only; against XFO11 four keys missing (XenosGPUFullScreenTest,
    XenosGPUFullScreenUser, XenosGPURing64K, XenosGPUSubmitWordsFullScreenOnly);
  - the names MF3 and XMF3 are not on the stick (a look between 16:12 and 16:22, 390 names), in the queue, the desk
    log or the decisions.
- **Scripts** (`a15bdc8`): `mf3-part0.sh` (Tiger's checks, 11 criteria; dry run 11 of 11, 3 planted faults each FAIL)
  and `mf3-boot.sh` (row 206's 16 criteria and P7: XenosGPUSubmitWords 7680 and the other three keys absent in the
  registry, no line of the two keys, the submission line "up to 7680 words" if logged; dry run 19 of 19, 7 planted
  faults each FAIL or NOT SHOWN as written).
- **Queue row 233** (proposed): part 0 on `l3t`, one start of the entry, the reading; about 10 minutes on the Xbox;
  no owner's eye.

## 2026-12-27, 15:51 to 15:57: row 228 on `fo11` PASSED, P1 to P7 (the lead's word)

- **The order:** the owner's "Yes, switch to fo11 when the measurement is through" (15:40:50, the desk log); the
  lead's word after the start. The boot: `fo11` (FO11.ELF `c31de54d`, XFO11.MKE `4833e58b`), the owner's eject start
  of 15:50:08, cache boot, three processors, XenosGPU 0.0.6d11 from the archive.
- **The run:** `fo11-steps.sh` from its frozen copy (frozen 15:41: `7e4795a0`, fs1-run.sh `aea6c316`, probe-run.sh
  `a732535d`, xbox-health.sh `16dd8795`; the same bytes as `03359e4`). Claimed 15:51:30, released 15:56:11; the probe
  under its own claim to 15:56:47. quiet=no. Nothing was loaded or unloaded, no GPU client was left open, and no
  `/tmp/osx360-gpusys-*` folder was left.
- **P1 PASS:**
  - 3 processors, time base 49875000;
  - the boot kind by hand: BootXCacheHits 0xc4, as `next-boot.sh` predicted (WITH THE CACHE);
  - XenosGPUSubmitWords 7680 (gs1-submit 7680), XenosGPUSubmitWordsFullScreen 15360, both keys true;
  - CP_RB_BASE 0x08210000 (the heap base + 0x10000), CP_RB_CNTL 0x0802000d (field 13);
  - frames 7534 to 7669 in 2 s; no FAIL or refused start line.
  - The start lines by hand: dmesg holds "command processor PASS attempt 1" and the submission line letter for letter,
    both with the prefix "[again at frame 50]". The ring line is in neither log; the registers stand for it. The
    script counted the PASS line as 0 because its pattern does not allow that prefix: fix before any repeat.
- **P2 PASS:**
  - `sizes`: 1, 4096 and 7680 words, each 1000 of 1000 accepted and completed within 100 ms, lost 0;
  - the desktop at 21.8 frames a second during the 7680-word batches (row 215: 19.5; the limit 17.5);
  - the submit call's median 1672.9 us at 4096 words, 3002.1 us at 7680 (0.39 to 0.41 us a word, INFO);
  - `over`: 7681 words 0xe00002c2, LastRefusal 0/0/0, one NOP after it completes, the kernel's line once
    ("refusal 1").
- **P3 PASS** (`fs-test wide 300`):
  - w1: 7680 before the attach;
  - w2: 300 frames of 15,360 words in 5.0 s, 0 refused, failed, slow or wrong;
  - w3: 15361 refused; client B 7680, 7681 refused, 7680 completes;
  - w4: the desktop back 22.7 ms after the detach (limit 50); 15360 refused after it;
  - exactly three "above 7680" lines; 302 flips, 0 late, 0 failed.
- **P4 PASS:** row 176's fs steps 11 of 11 (boot, user, again, memcpy, memcpyh, wait, nouser, stall, short, kill,
  end); WindowServer 75 throughout; attaches 19 = offs 19.
- **P5 PASS:** the timed-out waits: 1 ms 1034 us, 10 ms 10126 us, 100 ms 101126 us, 1000 ms 1003050 to 1003377 us,
  10000 ms 10025474 us (N to N x 1.01 + 20 ms). Four waits completed with each child's NOP. Kernel / process: 0.9970
  (100 ms), 0.9972 (200), 0.9974 (500), 0.9974 (1000).
- **P6 PASS:** `fs-props --platform`: no IOPlatformExpert by its class; XenosGPUHeapBase found on XenonPE (depth 2,
  entry 3 of the search), 136314880 (0x08200000), XenosGPUHeapSize 132120576.
- **P7 PASS** for this row's part: HEALTH PASS at the boot step, at the end and in the probe; no GPU hang or stall
  line in this boot; crash logs 22 before and after. The way back to `l3t` with the stick's checksums is the lead's.
- Results: gpu-work/gpusys-fo11 (start, sizes, over, wide, fs, probe).

## 2026-12-27, 14:06 to 14:08: row 228's part 0 PASS 9 of 9 (the lead's word)

- **The order:** the lead's word after gpu's release at 14:04. Release by 14:14 at the latest.
- **The run:** firmware held the desk until 14:07. The run was `fo11-part0.sh --run` from a frozen copy (`2b74f252`,
  the same bytes as `6915937`). It claimed at 14:07:29 and released at 14:07:48. quiet=no.
- **The boot:** `r64`, eject start 13:45:59, up 22 minutes; XenosGPU 0.0.6d10 loaded.
- **All 9 PASS:**
  - the copies (XFO11 `4833e58b`, XR64 `2f095bc8`) and the unpacks;
  - 20 files, the same names, 10 executables;
  - only XenosGPU's plist `d6b88a55` and executable `c6f7879e` differ;
  - kextload -n -t -z "appears to be valid";
  - the no-load link exit 0, with symbol files for XenosGPU (284,656 bytes), the kernel, kpi.bsd and IOPCIFamily;
  - plist-keys: 2 differences (CFBundleVersion 0.0.6d10 to 0.0.6d11, `XenosGPUSubmitWordsFullScreenOnly` extra
    true);
  - Ring64K and the full-screen keys true;
  - kexts the same before and after (9).
- Nothing was loaded and no GPU client was opened; the folder was removed. Results are in gpu-work/gpusys-fo11-part0.

## 2026-12-27, to 13:50: row 228's scripts (the lead's word after the 0.0.6d11 report)

- **The lead's word:** part 0 is allowed under a short claim, but only after gpu's row 227 and the lead's message; no
  look at the Xbox while the owner plays. Until then, the scripts and their dry runs.
- **`fo11-part0.sh`** (`6915937`, from `r64-part0.sh`): Tiger's checks of XFO11 against XR64.
  - It checks Tiger's mkextunpack (20 files; only XenosGPU's executable `c6f7879e` and plist `d6b88a55` differ),
    kextload -n -t -z, the no-load link and plist-keys.py (CFBundleVersion and `XenosGPUSubmitWordsFullScreenOnly`
    extra; Ring64K and the full-screen keys true), and kextstat before = after. It loads nothing and opens no GPU client.
  - **Dry run:** behind fakes (the fake ssh parses the remote script with `bash -n`): 9 of 9 PASS. Four planted faults
    (another executable, XR64's plist, an invalid link, kexts changed) each FAIL their criterion.
- **`fo11-steps.sh`** (`03359e4`, from `r64-steps.sh`): steps start (P1, P6), sizes and over (P2), wide (P3), fs STEP
  (P4), probe (P5), and P7's hang line in every step. Stall lines are reported, not judged (row 228 does not judge
  them).
  - The fs steps run with 0.0.6d11, the new fs-test `b8c00f28` and fs-props `00463bb1`, so P4 also covers the new
    libxenos.
  - Each step refuses unless gpusys holds the desk, and refuses to overwrite a reading.
  - **Dry run:** start 11, sizes 9, over 6 and wide 10 criteria PASS on the expected answers. Each of 14 planted faults
    FAILs its criterion: the lost start lines give NOT SHOWN instead.
  - The desk guard, the overwrite guard, freeze, and the hand-over to fs1-run.sh (FS1_* as set) and probe-run.sh were
    checked behind stubs.
- **`probe-run.sh`:** sleep-probe now comes from G5 `fo11/tools` (`464579fb`): `probe2` does not exist on the G5.
- **Queue:** row 228's "before the sitting" now names both scripts and the order of the steps.
- Nothing ran on the Xbox.

## 2026-12-27, 13:26 to 13:40: XenosGPU 0.0.6d11 (the lead's job of 13:26), XFO11.MKE, row 228

- **The order:** the "Next step" of 519f085, host lane and G5 only.
- **1. The 15,360 words only for the attached full-screen client** (`78e8132`; row 215 on r64 found that a windowed
  client's back-to-back 15,360-word batches hold the desktop's present off: 0.1 frames a second, 6.9 s without one).
  - **Kernel.** The new personality key `XenosGPUSubmitWordsFullScreenOnly` is off by default. With it and
    `XenosGPURing64K`, only the attached full-screen client (`_fullScreen` and `_scanoutTestOwner` = the submitting
    client, read under the gate) may submit up to 15,360 words; every other client is held to 7,680
    (`xenosSubmitLimitFor`, `XenosSubmitLimit.h`).
    - `XenosGPUSubmitWords` then publishes 7,680, and the new `XenosGPUSubmitWordsFullScreen` publishes 15,360.
    - The start line names both numbers.
    - The first five refusals above 7,680 of a boot are logged ("above 7680, the limit of a client not attached full
      screen").
    - Without the key nothing changes: no new property, the same line.
  - **libxenos (`xenos_client`).**
    - `xenos_open` reads both numbers.
    - `xenos_screen` marks the client attached from its full-screen attach until one of: a detach, a status of 0, or a
      present answering kIOReturnNotPermitted.
    - A submit above the plain number that is refused while the client is marked asks for the status.
    - `xenos_submit_words` answers the full-screen number while the client is marked.
  - **For gpu:** the App GLD reads `xenos_submit_words` once, at `xenos_open`, before its attach. To use 15,360 when
    full screen, it must read it again after the attach and after the end. Until it does, it keeps 7,680, which is safe.
  - **What it does not change:** under back-to-back 7,680-word batches the desktop still drops to about 19.5 frames a
    second, as on 0.0.6d8 and r64. Only the 15,360 case is closed. Present priority remains option 1 of the plan note.
- **2. `fs-props --platform`:** when matching `IOPlatformExpert` finds nothing, as on the Xbox in row 215, the service
  plane is searched from its root, breadth first, three levels deep. With `FS_PROPS_SEARCH=1` the search is forced.
  - On the G5, "model" was found on IOPlatformExpertDevice (depth 1, entry 2), and an absent key searched 32 entries
    (exit 2).
  - Whether XenonPlatform's entry lies within three levels on the Xbox is not known; row 228's P6 shows it.
- **3. The two clocks:** the kernel's elapsed time came back 0 on every timed-out wait of row 215. `waitFence` sets it
  in every case (XenosGPU_Debug.cpp), so the cause is the answer: an error return carries no output values (the call's
  reply holds only its return code).
  - `sleep-probe --done N...` makes waits that complete: a child process submits a one-word NOP after N ms while the
    parent waits for the next fence.
  - `probe-run.sh` takes the two clocks from those waits (`a2ee4d2`: the child no longer waits for its fence, which kept
    `libgcc_s` out).
- **Host:** all PASS: test-submit-limit 51 (new H5, 12 checks), test-full-screen 97, test-gs1-batch 6, test-fs-frame 21,
  test-fs-span 28, test-fs-depth 25 and test-wait-again 9; initDisplayState 165 words.
- **G5:**
  - **Builds:** two clean builds (`d11-src`, `d11b-src`) give executable `c6f7879ed668145bdf90ed59f431b68a`, 360,488
    bytes, plist `eacd06f0`, version 0.0.6d11, 0 warnings.
  - **Imports:** 418, the same set as 0.0.6d10; no 64-bit division.
  - **test-client-words:** 52 of 52 PASS.
  - **Tools:** fs-test `b8c00f28` (104,996 bytes), fs-props `00463bb1`, sleep-probe `464579fb`. Each links only IOKit,
    CoreFoundation and libSystem. On the G5 each refuses as it should: no XenosGPU, or not root.
- **Archive:** `XFO11.MKE` `4833e58bf52a0189e098739c7df5bedd`, 507,840 bytes. It is XR64.MKE with only XenosGPU
  replaced (`mkext_edit.py`: the other 13 kexts byte-identical).
  - The plist `d6b88a55` differs from XR64's only in CFBundleVersion and `XenosGPUSubmitWordsFullScreenOnly` true.
  - G5 mkextunpack: 20 files and 10 executables; only XenosGPU's two files differ from XR64 and XFT6.
  - The files are in G5 `~/osx360-build/gpusys/fo11/`.
  - The names FO11 and XFO11 are free on the stick's list `2026-12-27-o-l3t-boot` (482 files), the queue, the desk log
    and the decisions.
- **Queue:** row 228 (P1 to P7, written before any run). Nothing is staged and nothing ran on the Xbox.

## 2026-12-27, 10:08 to 10:18: row 206, the main candidate's boot on `mf2`: PASS 16 of 16

- **The boot:** the lead's restart onto `mf2` (MF2.ELF `dd1c4d97` with XMF2.MKE `b74781d7`), the eject start of
  10:13:22 on the owner's "Yes, go ahead" of 10:10. The stick's default is `l3t` again.
- **The reading:** `mf2-boot.sh --run` under my claim on a free desk, from a frozen copy, with `MF2_KIND=cache` as
  `next-boot.sh` predicted. Results in `gpu-work/gpusys-mf2-boot2` (never committed).
- **First try, 10:15:17, stopped before any reading.** The awk program's comment "the year's end" closed the shell's
  single quote, so bash on the Xbox refused the remote script (syntax error at line 26). Only the folder was made,
  filled and removed. The claim was released by the script's trap.
  - The dry test's fake ssh had never parsed the remote script. It now runs `bash -n` on it: the old script fails, the
    fixed one passes (16 of 16).
  - The boot-time cut was tested on a sample log with mawk, busybox awk and Leopard's awk on the G5. It keeps only this
    boot's lines, also across the end of a year.
  - The fix is `f19df8d`, frozen into `gpu-work/gpusys-mf2-frozen2` (`99453d60`).
- **Second try, 10:16:39 to 10:16:57: PASS 16 of 16.**
  - P1: WindowServer 75, loginwindow 79, Finder 190 and Dock 187; processors running 3; `hw.tbfrequency` 49875000;
    the driver cache used (BootXCacheHits 0xc4), as predicted.
  - P2: the nine project kexts at XMF2's versions, XenosGPU 0.0.6d8.
  - P3: the tools at `b35b264b` and `6647c4a7`. `fs-test --property` says "XenosGPUFullScreenTest absent,
    XenosGPUScreenTest true". `fs-test short` as root and `fs-test user` as the login user are both REFUSED, nothing
    attached ("XenosGPUFullScreenTest is not true", status 9), exit 2.
  - P4: the six numbers before the health suite are 0, 0, 0, 0, 0, 0; after it XenosGPUDrainSubmits is 1 and the
    other five are 0.
  - P5: the log reaches back to 03:15:08. This boot's XenosGPU lines: 12, with 0 full screen, 0 stall, 0 hang and
    0 refused batches.
  - P6: HEALTH PASS (31 runs, 0 failed).
- **Why only 1 submit counted (from the code, `drainNote`):** the registry numbers are published at the start, at a
  busy answer, and at a submit 1 s or more after the last publication. The suite's first submit published 1. The
  rest of its submits (0.13 s of GPU time between them) fell within that second, and nothing has submitted since. So
  the registry shows 1 while the kernel's count is higher. The criterion asked only for "higher", which holds.
  - The lead's health of 10:14 had left the count at 0, and the log had no refused-batch line before mine. So that
    check submitted nothing on this path; whether its suite ran is not known from here.
- **For main:** nothing found against 0.0.6d8 on the default's archive. Released 10:16:57: nothing loaded or
  unloaded, no GPU client left open, the folder removed.

## 2026-12-27, 09:56 to 09:59: the refused 98-word batch, and a note for the plan

- **The lead's question:** gpu found "refused a batch of 98 words: reason 9 at word 52" three times during the
  owner's play on r64. The answer is in `docs/gpusys-r64-plan-note.md`, section 3.
  - Reason 9 is `kXenosCheckVertexFetch`, raised at the draw packet (word 52).
  - The batch is libxenos' isolation test (`xenos_driver_tests.c`, part 2): a second client's clear pointing into
    the first client's memory, which must be refused.
  - Built on the host and checked against the second client's memory only, it gives the same 98 words, reason 9 at
    word 52, with the detail = the first allocation + 0x2000 (0x08212000 on the 32 KiB layout, 0x08222000 on r64's).
  - `xbox-health.sh` runs it in every `xenos-test run all`. The records show the same line on every boot since 12-01.
  - Nothing of mine ran during the play. No look at the Xbox was needed.
- **The plan note** (same file, sections 1 and 2):
  - **Starved presents:** the desktop's present timer draws only on a tick that finds the ring free, and no share
    is kept for it. The full-screen client is not affected; a windowed client sending big batches back to back is.
  - **Options:** present priority in the submit path, the present queued behind the batch, or the large limit only
    for the full-screen client. My recommendation: the last first, the first as a row of its own.
  - **What XR32 and the way back need:** XR32 needs an entry and a restart, about 8 minutes of mine, then the way
    back. The way back needs one restart onto `l3t`; the stick's default is already `l3t`.

## 2026-12-27, 09:35 to 09:44: queue row 215 on r64: P1 to P5

- **The order:** the lead's message of 09:35, information and not the owner's go: run row 215's readings on the r64
  boot under my own claim, as short as the row allows. The boot was the eject start of 09:33:33: R64.ELF `d78cf037`
  with XR64.MKE `2f095bc8`, XenosGPU 0.0.6d10, three processors, cache boot.
- **The run:** claimed 09:36, with the picture changes named in the claim. `r64-steps.sh` `290623f`, run from a frozen
  copy (md5 `df86963b`):
  - `start` 09:36:18 to 09:36:26;
  - `sizes` and `over` 09:37:01 to 09:37:38;
  - `fs boot` to `fs end` 09:38:22 to 09:41:50, each step 5 s after the one before;
  - released 09:42:05;
  - `probe` under its own claim, 09:42:11 to 09:42:39.
- **P1 PASS, judged by hand.**
  - The script said FAIL twice, only because `fs-props --platform` found no IOPlatformExpert. Matching by that class
    finds nothing on this boot, so the heap base was not read that way.
  - The kept start lines came through the kernel's buffer (`sudo dmesg`), not system.log:
    - the three marker lines PASS;
    - "command processor PASS attempt 1";
    - "ring: 65536 bytes at 0x08210000 (XenosGPURing64K)";
    - "command submission: up to 15360 words (display state 165 ring words)";
    - "GPU memory manager: 0x08220000", which makes the heap base 0x08200000 (the base + the 128 KiB reserved part),
      XenonPlatform's constant.
  - Registry: XenosGPUSubmitWords 15,360, XenosGPURing64K true.
  - Registers: CP_RB_BASE 0x08210000, CP_RB_CNTL 0x0802000d (size field 13).
  - Frames: 11,308 to 11,444 in 2 s.
- **P2:**
  - Every size from 1 to 15,360 words: 1,000 of 1,000 accepted and completed within 100 ms, lost 0.
  - 15,361 words straight to the kernel: 0xe00002c2, LastRefusal 0/0/0, no "refused a batch" line.
  - **FAIL by the letter: 2 "stall after" lines in the sizes window.** rptr = wptr at the dump, no reset, no hang.
  - Frames a second during the sizes: 66.3, 64.6, 19.5, 18.8, 49.4 and **0.1** (1 frame in 6.9 s at 15,360 words).
    Back-to-back submissions of the ring's full size starve the desktop's present. Why 10,000 words did better than
    7,680 is not known; the present path's wait for room, logged per wait, would show it.
- **P3:** the submit call's median a word was 0.408 us at 4,096 words (FAIL by 0.008), 0.391 at 7,680, 0.391 at 7,816,
  0.388 at 10,000 and 0.382 at 15,360. The step seen on gs1 at 7,680 on 12-15 (0.525) is gone here.
- **P4 PASS:** row 176's steps, 11 of 11, with every criterion. Row 209's P10 counts were not judged by the script.
- **P5:** the time-base fix PASS: each wait of 10 ms and more lasted N to N x 1.01 + 20 ms (1,000 ms: 1,002.6 to
  1,002.8 ms). "The two clocks agree" is NOT SHOWN: the kernel's elapsed time came back 0 on every timed-out wait,
  while completed waits return it (1,011 us). Why is not known; a completed wait of 100 ms or more would show it.
- **P7 so far:** no hang line, the 2 stall lines of P2, HEALTH PASS three times, WindowServer 75 throughout. Nothing
  was loaded or unloaded, and the folders were removed.
- **fs counters, after gpu's play (row 223; gpu released 09:53:57):** run 09:54:23 to 09:54:35 under my claim,
  8 of 8 PASS.
  - XenosGPUDrainSubmits 22,789, with Waited, Busy and LongestUS all 0: no submission of the boot waited for the
    drained ring. That includes the owner's play with gpu's 15,360-word GLD.
  - Since the fs boot step: attached 21 = off 21 = drain 21, 5 refusal lines, 1 refused attach (nouser), 0 stall
    and 0 hang lines.
  - HEALTH PASS. Released 09:54:46, and gpu was told.
  - The owner, quoted in the desk log at 09:53: "The mirror scene got way faster and the gameplay at all feeled a lot
    smoother."
  - platform's stallbeacon noted sleep-probe in an uninterruptible wait at 09:42. That was probe's 10 s fence wait,
    which outside the full screen sleeps with the uninterruptible IOSleep(1), as in 0.0.6d2.
- **Open:** P6's numbers (gpu's), P8 (XR32), and the way back.
- **For later (not done):** `fs-props --platform` must find the platform expert another way (for example through
  IOPlatformExpertDevice's child), and probe-run.sh's "two clocks" criterion needs a completed long wait.

## 2026-12-27, 08:48 to 08:59: row 215's readings as a script (`r64-steps.sh`) and the App GLD's limit on r64

- **The order:** the lead's message of 08:48, which is information and not the owner's go. The lead quotes the owner
  ("1. your suggestion"): the owed restart goes onto `r64` after the owner's play and the second game's start. My part
  is host only: have row 215's reading ready as a script with a dry mode, and answer what the App GLD needs for
  15,360 words.
- **Tools** (`146cbfd`; G5 `~/osx360-build/gpusys/r64t2/`, built from the committed tree with the same bytes as a first
  build):
  - fs-props `9d27b3dd`: booleans print true or false, and `--platform KEY` reads the IOPlatformExpert entry.
  - gs1-submit `f402b8ad`: built on the new header, with `--over` (the limit + 1 words straight to the kernel, then a
    NOP).
  - xenos-gpu `6ac90631`: tools/gpu/xenos-gpu.c unchanged; the same MD5 as an older build.
  - None of the three has warnings, and all link only IOKit, CoreFoundation and libSystem (xenos-gpu also links
    libgcc_s, as its older builds did).
- **`r64-steps.sh`** (`290623f`): steps `start`, `sizes`, `over`, `fs STEP`, `probe` and `freeze`, with `R64_KIND=xr32`
  for P8.
  - The start lines did not reach system.log on 12-15 (row 166), so P1 is read in three more ways: the registry, the
    ring's own registers (CP_RB_BASE and CP_RB_CNTL, which read back: libxenon's values were seen in a dump on 12-06),
    and the frame counter.
  - The lines are judged only if they arrived.
  - Dry run: good answers PASS for xr64 and xr32. 13 planted faults FAIL where they should. There are no ssh calls
    without the claim, and the folder is removed in 21 of 21 runs.
- **The App GLD** (read from `origin/gpu/xenos-driver`; in coordination/notes/gpu.md):
  - For the play on r64, no rebuild is needed. The kernel's check decides, the GLD's own header clamps its parts to
    7,680, and r64 takes those.
  - The rebuild on `90b4aba` is needed only for strips above 7,680 words (P6 as written), with "submit kernel".
- Nothing on the Xbox. gpu held the desk for the owner's play.

## 2026-12-27, 05:47 to 05:57: queue row 221, `depth`: does EDRAM keep its depth between two submissions? Yes (600 of 600 frames, HiZ off)

- **The order:** the lead's message of 05:47 (its word, not the owner's go). Ask row 216's question for depth, as a row
  of its own with its criteria before the run and a dry run first, under row 216's terms. Say whether HiZ is on or off.
- **The words** (`fs-depth.h`, `f0df7d8`) are libxenos' band test's (`xenos_band_build`, `xenos_band_begin`,
  `xenos_band_resolve`), whose 1080p with depth in two bands ran on this GPU (docs/GPU-DRIVER-TECHNICAL-AUDIT.md, 2.4,
  VERIFIED).
  - The whole frame with depth does not fit in EDRAM (2 x 1,632 tiles of 2,048), so the test draws one band: the top
    1,920 x 544 pixels, colour at EDRAM tile 0, depth at tile 816.
  - Submission 1 (125 words): the clear (the band at z = 1 in colour A, the test ALWAYS, depth written) and the near box
    [630, 1290) x [130, 410) at z = 0.25 in A, depth written; no resolve.
  - Submission 2 (314 words): the set-up again; the far shape (the band at z = 0.5 in colour B) with the test LESS; the
    resolves into the buffer not shown and into the client's read-back.
  - d1 draws it all in one submission (338 words). d2 is the split frame with the near box's depth not written.
  - `test-fs-depth` passes 25 checks on Linux and on the G5. The resolve is `xenos_band_resolve`'s words, and the check
    accepts each submission into either buffer.
- **HiZ: off.** The HiZ control 0x2203 is written 0 in each submission, as the band test writes it. So the test reads
  the EDRAM's own depth buffer; with HiZ on, its on-chip store would decide too, and its words are not known here.
- **fs-test depth** (G5 build `4f44b7d4a7479e3c13fb08e33141cb9c`, 100,712 bytes, no warnings; the same bytes from the
  committed tree) runs one attach with the kernel's compare off: the frames fill only the top 544 rows, and the compare
  reads places below them. After each Present the CPU reads 735 points of the band: 119 in the box, none within 10
  pixels of its edges.
- **depth-run.sh** (`27f11d6`): from span-run.sh, reading the test's off line (row 216's lesson). Dry run 9 of 9 PASS;
  four planted faults FAIL where they should. Criteria D1 to D5 went into row 221 before the run.
- **The run: 05:55:21 to 05:55:52** (`date`), on the running ft6 boot of 00:22:45, under gpusys's claim on a free desk.
  The script's verdict: 9 of 9 PASS.
  - D1: 600 split frames, 600 exact, 0 mismatched of 441,000 points. In every frame the far shape was hidden at all 119
    points where the near box stood, and shown at all 616 outside.
  - D2: d1's first frame read 0xffdfcfbf for 0xffdfcfbf; 100 of 100 exact.
  - D3: d2 100 of 100 exact, the far shape at all 735 points.
  - D4: 800 presented, 0 refused; the desktop back after 33.6 ms; the test's off line 800 presents; 1,500 submits.
  - D5: 0 stall and 0 hang lines; WindowServer 75 = 75; HEALTH PASS, crash logs 21.
  - Recorded: 0 of 600 split frames had another client's submission between their two. Presents: median 15.79 ms,
    max 32.64 ms.
- **What follows, with row 216:** a band's colour and its depth both survive the kernel's words between two
  submissions of the full-screen client. So a band may be split over two submissions, if no other client draws between
  them; holding other clients off is not in 0.0.6d10.
  - Not shown: HiZ's own store, stencil (the same buffer as depth here, but not read), and another client drawing
    between.
  - libxenos' `xenos_bands.h` says that EDRAM contents do not survive a batch. That was a design rule, never measured;
    these two runs measured the opposite on this kernel. The file is gpu's, so this goes to the lead.
- Nothing was loaded or unloaded, and the folder was removed. Results are in gpu-work/gpusys-depth (never committed).

## 2026-12-27, 05:31 to 05:46: queue row 216, `span`: does EDRAM keep its contents between two submissions? Yes, for colour (600 of 600 frames)

- **The order:** the lead's message of 05:31 (its word, as row 216 says; not the owner's go). Build `span` now and run it
  tonight on the running ft6 boot. The criteria in numbers go into the row before the run. Only a user program; health
  after; nothing left behind. If the picture or the read-back is wrong, that is a result: stop there.
- **The words** (`fs-span.h`, `e043b78`): xenos_2d_record's fill of the whole 1,920 x 1,080 frame (one chunk; EDRAM pitch
  1,920, base 0, 1,088 rows), cut in two.
  - Submission 1 (125 words): the chunk's set-up and the fill into EDRAM, with no resolve.
  - Submission 2 (253 words): the set-up again (the kernel's display state lies between), the resolve into the buffer
    not shown, and a second resolve into the client's own uncached read-back surface (8,355,840 bytes).
  - The control c1 (315 words): the recorder's 222 words unchanged, plus the read-back's resolve.
  - `test-fs-span` passes 28 checks on Linux and on the G5. The scratch is the recorder's byte for byte, and each part is
    the recorder's words, unchanged. XenosGPU's check accepts each part into either buffer, and refuses submission 2
    without the read-back's region (reason 7).
- **fs-test span** (`e043b78`; G5 build `770f2c8de7fadec9652398e7639f62b0`, 88,084 bytes, no warnings):
  - one attach with the kernel's compare: c1 100 frames, then 600 split frames; a detach;
  - a second attach: c2 100 frames, whose left half a submission between the fill and the resolve fills again in
    another colour;
  - after each Present, the CPU reads 1,372 points of the read-back. c1's first frame gives the byte order, and every
    point must then read fs_color(n) in it.
- **span-run.sh** (`0c5fa30`): claim, copy, run under a 120 s limit, the kernel's lines, WindowServer's PID, health (row
  176's frozen copy), K1 to K6, release. Dry run 10 of 10 PASS; five planted faults FAIL where they should. Run from a
  frozen copy. The criteria in numbers went into row 216 before the run.
- **Depth: not read.** The 2D recorder sets no depth buffer (RB_DEPTH_INFO is not written). Reading depth needs new
  state words: a second variant, not tonight.
- **The run: 05:43:21 to 05:43:52** (`date`), on the running ft6 boot of 00:22:45, under gpusys's claim on a free desk:
  - K1: 600 split frames, 600 exact; 0 mismatched points of 823,200.
  - K2: c1's first frame read 0xff203040 for 0xff203040 (the byte order as drawn); 100 of 100 exact.
  - K3: c2 100 of 100 exact; the overwrite was seen in the left half of every frame.
  - K4: the kernel's compare, attach 1: 700 presents, compared 700, 0 mixed, 0 stale. Attach 2: compared 100, 100
    mixed, as its two colours make.
  - K5: 800 frames presented of 800; refused 0; detaches 0x0, the desktop back after 34.0 and 33.8 ms. The drain lines
    say 1,300 and 300 submits (100 + 2 x 600 and 3 x 100). There was no watchdog, no forced way back and no time limit.
  - K6: 0 stall and 0 hang lines; WindowServer 75 = 75; HEALTH PASS, crash logs 21.
  - Recorded: 0 of 600 split frames had another client's submission between their two (no gap in the fences), so this
    run does not show what happens when another client draws between. Presents: median 15.45 ms, max 32.44 ms.
    fs-test's states: R 10, S 2, no U.
- **The script said FAIL on K4 and K5 by its own fault.** The kernel writes two "full screen test off" lines per attach:
  the display's (702 and 102 flips, 0 late, 0 failed) and the test's. span-run.sh took the display's for K4 and counted
  both kinds for K5 (4 for 2). Fixed in `ecc5b88`, with `--judge FILE`; the saved output, judged again on the host,
  passes 10 of 10. There was no second run.
- **What follows:** EDRAM keeps its colour across the kernel's words between two submissions of the full-screen client,
  so a band may be split over two submissions (`coordination/notes/gpu.md`, 04:04, (b)) for colour. It still needs
  other clients' submissions held off while a band is split; 0.0.6d10 does not do that. Depth and HiZ are not shown.
- Nothing was loaded or unloaded, and the folder was removed. Results are in gpu-work/gpusys-span (never committed).

## 2026-12-27, 04:06 to 04:21: XenosGPU 0.0.6d10 (decision 73): the 64 KiB ring behind a key; XR64.MKE and XR32.MKE; rows 215 and 216

- **The order:** decision 73, the lead's message of 04:06. Build the next development version as proposed in job 2b,
  from clean, host only, not staged. Compose two archives from the same build, write the row, and write the `span` row
  without building it.
- **`shared:` `90b4aba`:** `kXenosCheckLimitWords` 7,680 → 15,360 in `XenosCommandCheck.h`, nothing else.
  - gpu's `tools/gpu/test-command-check.c` needs no change: it expects the refusal at `kXenosCheckLimitWords + 1` by
    the name. Host (gcc, -lm): 176 ok, PASS, the same lines as before except the refused count's detail.
  - gpu's App GLD (`gpu/xenos-driver`, `xenos_gld_app_gpu.c:33`) sizes `kCommandBytes` by the constant, so it grows to
    60 KiB at its next build.
- **0.0.6d10** (`aae8514`, `a4042c0`). With the key `XenosGPURing64K`:
  - the ring is 64 KiB at the GPU heap + 0x10000, aligned to its size (checked at the start);
  - RB_CNTL's size field is set by the ring (12 or 13, `xenosRingSizeField`);
  - the heap's reserved part is 128 KiB (`_heapReserved`); marker, vertices, fence, tiled input and boot mark keep their
    places;
  - the copy buffer is `xenosSubmitCeiling(ring)`, 60 KiB, and `XenosGPUSubmitWords` is 15,360;
  - a kept start line names the ring, or why the key was refused (the heap too small, not aligned, or
    XenosGPUTigerMemory); then the 32 KiB ring stays.
  - Without the key every value is 0.0.6d9's, and no new line.
  - The first build had two GCC 4.2 warnings from the compile-time check (two anonymous enums compared); fixed in
    `a4042c0` by casts, with the same bytes.
- **Host:** test-submit-limit 39 (new H4: the 64 KiB ring's limit, the fit from all 16,384 starts, size fields 12 and
  13, RB_CNTL 0x0802000C unchanged for 32 KiB), test-full-screen 97, test-gs1-batch 6, test-fs-frame 21,
  test-wait-again 9, and test-client-words 22 on the G5: all PASS. initDisplayState: 165 ring words.
- **G5:** four clean builds (`r64-src`, `r64b-src`, then `r64c-src`, `r64d-src` after the fix) all give executable
  `119482a14b5a91fa6001aa3fb89e1cbb`, 359,288 bytes, plist `b632f579`, version 0.0.6d10, 0 warnings after the fix. The
  418 imports equal 0.0.6d8's, and there is no 64-bit division.
- **Archives** (G5 `~/osx360-build/gpusys/r64/`), each XFT6.MKE (`c6a94100`) with only XenosGPU replaced by that build:
  - `XR64.MKE` `2f095bc85b5122aece3072c2c9de1d33`, 507,296 bytes, plist `3291ab78`. Against XFT6: CFBundleVersion and
    `XenosGPURing64K` true. Against XL3S also XenosGPUFullScreenTest and XenosGPUFullScreenUser.
  - `XR32.MKE` `a6305be83dc8d5e8098a290f87564b02`, 507,296 bytes, plist `db878cee`. Against XFT6: CFBundleVersion only.
  - G5 mkextunpack: 20 files and 10 executables each; only XenosGPU's two files differ; both hold the same executable.
  - The names are free on the stick's list of 12-27 (473 files), in the queue, the desk log and the decisions.
- **Tiger's checks:** `r64-part0.sh` (`8baab13`). Dry run 10 of 10 PASS; 4 planted faults FAIL where they should; the
  remote script passes `bash -n`.
  - **Run 04:33:44 to 04:34:01 on the running ft6 boot: PASS 10 of 10**, on the lead's word of 04:33 (the desk free,
    gpu's rows not yet started), from a frozen copy. Both kexts are valid to `kextload -n -t -z`; the no-load link exits
    0 for both; only XenosGPU's two files differ; the plist keys are as above; the 9 project kexts are unchanged.
    Nothing was loaded and no GPU client was opened. Results in gpu-work/gpusys-r64-part0.
  - The lead has prepared and rehearsed the entry `r64` (R64.ELF `d78cf037`) on the host; nothing is staged.
- **probe-run.sh** (`dd765c4`) counts 0.0.6d10 as the time kind too.
- **Queue (04:21):**
  - row 215 (XR64 for a later sitting, P1 to P8, XR32 a boot later) replaces row 209;
  - row 216 (`span`, not built; only if the 64 KiB ring fails, or on the lead's word).
- Not staged. XFT7.MKE stays on the G5, unused. XMF2 is untouched.

## 2026-12-27, 03:58 to 04:05: job 2b: the submission's 7,680 words and a band over two submissions (decision 71 (2))

- **The order:** the lead's message of 03:46, a design only, host only, no staging. The answer is in
  `coordination/notes/gpu.md` (04:04, "the submission's 7,680 words"). gpu's numbers of 03:50 are in
  `coordination/notes/gpusys.md`: the play's maximum strip was 9,956 words, 0 frames were over 10,000, and a finer
  plan does not help (a band of 32 rows is one tile of the resolved picture).
- **(a) What bounds a submission:**
  - the hard bound is the 32 KiB ring, drained before each write; with 376 kernel words around a submission, the most
    is 7,815;
  - `kXenosCheckLimitWords` = 7,680 is the check's ceiling, the copy buffer's size and the published limit's cap;
  - 10,000 words need a 64 KiB ring (at most 16,007); 16,384 need 128 KiB (at most 32,391);
  - whether the command processor runs either size is not known; only 32 KiB has run on this console;
  - the cost: the submit call measured on 12-15 at 167 µs + 0.37 µs a word, with no step, so about 3.9 ms at
    10,000 words and 6.2 ms at 16,384 if it stays linear.
- **(b) A band over two submissions:**
  - while the full screen is attached the present is off and the kernel's suffix and prefix neither draw nor resolve,
    so XenosGPU writes nothing into EDRAM between two submissions;
  - whether EDRAM keeps its contents is not known; it can be tested without a restart by a fs-test mode `span` on a
    full-screen kernel (not built);
  - the state is reset to the present's, and the check starts fresh for each submission;
  - another client's submission is taken even while the full screen is attached, and may draw anywhere in EDRAM.
  - My study's sentence of 12-15 ("EDRAM keeps nothing between them") is corrected for the full screen in
    `docs/gpusys-larger-submission.md`.
- **(c) What I would build:** the 64 KiB ring behind a new key `XenosGPURing64K`, published at 15,360 words, with a
  60 KiB copy buffer; absent the key, the ring and the limit stay as now. Its test row (P1 to P6) is in the note; it is
  not yet in the queue (the lead's to order).
- XMF2, the candidate for `main`, is untouched.

## 2026-12-27, 03:43 to 03:57: jobs 2 and 3: XenosGPU 0.0.6d9 (XFT7.MKE, Tiger's check PASS), the IOSleep(1) probe, rows 208 and 209

- **The order:** the lead's of 03:29, jobs 2 and 3. Job 2: the two small fixes as the next development version, built
  from clean, not staged, its row proposed for a later sitting. Job 3: a way to measure what 10,000 IOSleep(1) last,
  as a design and a row, with no run tonight.
- **0.0.6d9** (`7d7c117`, `gpusys/a1-submit-words` only; `gpusys/main-fullscreen` stays at 0.0.6d8). A new version
  and a new archive; XFT6 and XMF2 stay.
  - (a) `waitFence` counts its limit by the time base after either sleep: `xenosTimeBaseMS` in XenosFullScreen.h,
    right across the 32-bit wrap. 0.0.6d2 to 0.0.6d8 counted the IOSleep(1) calls outside the full screen.
  - (b) `XenosGPU::screen` passes a refused present of the client that attached the full screen last (after its end,
    by `screenAction`) to the refusal log: counted in XenosGPUFullScreenRefusals and logged with ", after the full
    screen's end". The command check's refusal line has the same mark now (`xenosFullScreenEndMark`).
  - A comment's "0.25 % long" (ticks / 50 on 49.875 MHz) is corrected to short.
  - Host test test-full-screen: 97 checks PASS (93 before, 4 new), here and on the G5 (g++ 4.0).
- **The build:** two clean G5 builds (`fs7-src`, `fs7b-src`) are identical: executable
  `dd78af355674dd74ee73c95f7a91ed1c`, 356,088 bytes, 0 warnings, the same 418 imports as 0.0.6d8 (no new kernel call);
  plist `a2eaf856`, version 0.0.6d9.
- **XFT7.MKE:** G5 `~/osx360-build/gpusys/fs7/XFT7.MKE`, `7f93cd49f8695ceafdf17d20a1822c8c`, 506,080 bytes. XFT6.MKE
  with only XenosGPU's executable and plist replaced; the plist is XFT6's with CFBundleVersion 0.0.6d9 (`89448790`),
  the full-screen keys kept. G5 mkextunpack: 20 files each, only those two differ. The name is free (stick list of
  12-27, 473 files; the queue, the desk log, THREADS.md, decisions.md).
- **Tiger's check `fs7-part0.sh`** (`f44d2e0`; dry run 9 of 9, FAIL with XMF2's plist in 2 checks, with 0.0.6d8's
  executable in 1): on `ft6`, claimed 03:49:36, released 03:49:54: **9 of 9 PASS** (kextload -n valid, the no-load
  link exit 0, XenosGPU's symbol file 280,824 bytes; the keys: CFBundleVersion only; 9 project kexts unchanged). From
  a frozen copy, equal to the committed one.
- **What fs-test's steps will show on 0.0.6d9:** `stall` presents and submits once after the watchdog's end (0.0.6d8:
  one refusal line, the submit's); 0.0.6d9 must log 2, both marked. `again` presents once after the watchdog's end
  (0.0.6d8: no line); 0.0.6d9 must log 1. fs1-run.sh records the refusal lines but does not judge them: row 209's
  script gets that criterion behind a flag when the row is ordered.
- **Job 3, the design:** no new driver is needed. In 0.0.5 (the default's, the same loop on main) and in 0.0.6d1 to
  0.0.6d8, the fence wait outside the full screen counts its limit in IOSleep(1) calls. A wait for a sequence 2^30
  past the completed one with a limit of N ms makes exactly N calls and answers kIOReturnTimeout; the call's length
  divided by N is one sleep.
  - `sleep-probe` (`81b9a0e`): it calls the kernel's wait method itself (not libxenos' xenos_wait, which waits again
    after an abort) and times it with its own clock. The kernel's time base elapsed comes back as well.
  - It skips a wait that could pass the kernel's 32-bit time base (85.9 s).
  - The G5 build: `075bc80f5ca0108becd36bcb135e7415`, 14,464 bytes. Its clock is in doubles from two 32-bit halves,
    and -dead_strip drops libxenos' 64-bit clock; so it links IOKit, CoreFoundation and libSystem only (first builds
    linked libgcc_s for `__udivdi3`, `__floatdidf` and `__cmpdi2`). On the G5: "no XenosGPU client", exit 2.
  - `probe-run.sh` (`af031b9`): N = 1, 10, 100, 1000 three times, then 10000.
    - On 0.0.5 to 0.0.6d8 it measures; on 0.0.6d9 it tests fix (a): each wait of 10 ms or more lasts N to
      N x 1.01 + 20 ms.
    - Dry run behind fakes: PASS for both kinds. 7 planted cases behave as expected, among them 0.0.6d9 still
      counting sleeps (FAIL) and a long sleep with the 10000 skipped (PASS).
  - Known before: single sleeps inside the fence wait took 1009 to 1025 µs (row 168, 12-15).
- **Queue (03:56):** row 208 (the probe; no sitting, the claim only; the lead's to order) and row 209 (0.0.6d9 on
  `ft7`, for a later sitting: row 176's steps with P10 for the refusal lines and P11 for the probe). altivec took row
  207 at 03:51; my first insert found it and wrote nothing.
- **Results:** `gpu-work/gpusys-fs7-part0/` (never committed).

## 2026-12-27, 03:29 to 03:43: job 1: the main candidate XMF2.MKE, Tiger's check PASS, queue row 206

- **The order:** the lead's message of 03:29 (the usage window reset at 03:20). Job 1: the boot archive of the version
  that passed row 176, without the test keys, by the composition rule; decision 34's key lists; Tiger's no-load check
  under my own claim on a free desk; a proposed queue row for one boot; the privacy counts.
- **The build:** `gpusys/main-fullscreen` `be18d22` (its code the same as `8ffd537`'s; the branch contains main
  `de7e1a2`), built from clean on the G5 (`mf2t-src`): exit 0, 0 warnings, executable
  `bc7172f282100b75ed402f610eef3079`, the same as `mf2-src`'s and XFT6's; built plist `134e2c53`, with none of the
  seven screen and full-screen keys.
- **XMF2.MKE:** G5 `~/osx360-build/gpusys/mf2/XMF2.MKE`, `b74781d7602050634e8a15f27a0d3d1d`, 505,920 bytes.
  - The default's XL3S.MKE (`e50f827d`) with only XenosGPU's executable and plist replaced (`mkext_edit.py`). The
    plist is XL3S's (`0855491e`) with CFBundleVersion 0.0.6d8 (`dff9e9e6`).
  - G5 mkextunpack: 20 files each, the same names, 10 executables. Against XL3S only XenosGPU's two files differ;
    against XFT6 (`c6a94100`) only XenosGPU's plist.
  - The name is free on the stick list of 12-27 (`osx360boot.2026-12-27-d-l3t-default-back.md5`, 473 files), and in
    the queue, the desk log, THREADS.md and decisions.md.
- **The keys (decision 34):**
  - Against the default's XL3S: CFBundleVersion only (0.0.5 to 0.0.6d8), a bundle key; every personality key is the
    same. Right because the composition rule changes one kext's code and nothing else.
  - Against XFT6 (row 176's archive): XenosGPUFullScreenTest and XenosGPUFullScreenUser are missing. Right because
    they open a test path: a client other than WindowServer takes the scan-out, and a console user may attach. Risky
    features stay off by default (CLAUDE.md 2.5).
  - Against the branch's built plist: the archive has the default's four keys more (XenosGPUScreen,
    XenosGPUScreenTest, XenosGPUCursorTest, XenosGPUCachedReadbackWindowServer), as XL3S has them; the top-level keys
    are the same.
  - **XenosGPUScreenTest stays.** The lead's "three test keys" counts it, but the default's own XL3S has it (true
    since `l3s`). Without XenosGPUFullScreenTest it does not open the full screen (`XenosGPUClient::screen`: the
    full-screen attach needs both). It gives an administrator client the screen attach and the pointer hold, as on
    the default. Dropping it would change the default's behaviour beyond XenosGPU's code.
  - The full-screen keys are read only at the attach, never at the start (every `getProperty` of XenosGPU read), so
    XMF2's start is the start `ft6` made at 00:22:45.
- **Tiger's check `mf2-part0.sh`** (`619d4c7`, both branches): dry run 11 of 11 PASS; with XFT6's plist as the new
  one FAIL in 5 checks, with another executable FAIL in 1; 0 unexpected commands. It opens no GPU client (no fs-test),
  so it may run on `ft6`.
  - The run, from a frozen copy, on `ft6`, claimed 03:35, released 03:36:13: **11 of 11 PASS**.
  - Copies XMF2 `b74781d7`, XL3S `e50f827d`, XFT6 `c6a94100`. Tiger's mkextunpack: 20 files each, 10 executables;
    against XL3S only Info.plist `dff9e9e6` and XenosGPU `bc7172f2` differ, against XFT6 only the plist.
  - kextload -n -t: valid. The no-load link exit 0 (XenosGPU's symbol file 280,608 bytes). The keys as above. The 9
    project kexts unchanged. The script was its frozen copy (`1bdd373d`).
- **The privacy counts** on `gpusys/main-fullscreen` (tree `44bb808` and the 18 commits after main):
  - the owner's name 0, the owner's home path 0, the host names (this computer's and the G5's) 0;
  - the home-path pattern hits 28 lines, all already on main: 27 a third-party developer's path in quoted public
    freedreno material, 1 the placeholder "/Users/...".
- **The reading after the boot: `mf2-boot.sh`** (`4af57e1`, both branches), under its own claim on a free desk, about
  4 min. Dry run 16 of 16 PASS; each of 8 planted faults FAILs its criterion; 0 unexpected commands.
  - Tiger's awk ran its log filter once: a look at 03:40:42, the desk status in the same command, during gpu's claim
    of 03:40 (quiet=no). Exit 0.
  - The look found system.log rotated at 03:15:09 (9 lines), so the script reads system.log.0.gz too. A criterion
    checks that the log reaches back before the boot.
- **Queue row 206** (03:42, PROPOSED; gpu took 205 at 03:39): one boot of XMF2, then `mf2-boot.sh`. Pass P1 to P6:
  - P1 the desktop, three processors, `hw.tbfrequency` 49875000, the predicted boot kind;
  - P2 the nine kexts at XMF2's versions;
  - P3 the keys absent (fs-test refused three ways);
  - P4 the registry (0 attaches, 0 refusals, 0 waited, 0 busy, the submits rising);
  - P5 0 full-screen, stall and hang lines;
  - P6 HEALTH PASS.
  - Against using it instead of row 204: (a) it is still not the base state, so `l3t` needs its own start; (b) gpu's
    rows that need `ft6`'s keys must come before it; (c) three processors on a test entry need the owner's words for
    the start.
- **To the lead:** one message at 03:43 (the file, the keys, ScreenTest's reading, the counts, row 206, the look).
- **Results:** `gpu-work/gpusys-mf2-part0/` (never committed).

## 2026-12-27, 01:10 to 01:11: row 176 step 9 `counters` PASSED: P1 to P9 all PASS on `ft6`

- **The run:** on the lead's GO of 01:10, after gpu's release at 01:09:51. gpu's play row 201 had run on the same
  `ft6` boot of 00:22:45; the owner ended the game by 01:08:48 (01:04:48: "… the game was actually playable …";
  01:06:55: "Sound, keys and mouse work fine"; 01:08:12: "Finish now", desk log).
  - Under gpusys's claim from 01:10:28 to 01:10:45, released 01:11:04. fs-props `6647c4a7` was copied to its own
    folder and removed after. HEALTH PASS, WindowServer 75 as at the boot.
- **The six numbers (boot totals):**
  - XenosGPUDrainSubmits 28151, XenosGPUDrainWaited 0, XenosGPUDrainBusy 0, XenosGPUDrainLongestUS 0;
  - XenosGPUFullScreenAttaches 23, XenosGPUFullScreenRefusals 5.
- **Since the boot step:** 23 attaches = 23 offs = 23 drain lines; 1 refused attach (`nouser`); 0 stall and 0 hang
  lines. The 5 refusals equal the 5 logged lines: 1 is fs-test's in `stall`, 4 are the game's.
- **The game** (pid 5059, the login user, started by the owner's double-click): attaches 19 to 23.
  - Each attach logged "full screen attach by a console user's process (pid 5059, XenosGPUFullScreenUser):
    0x00000000".
  - Each ended by the watchdog (the lead: the key prompt, short stops and main menus).
  - Drains: 71, 4278, 10220, 231 and 9205 submits; 0 waited, 0 busy and 0 refused calls in every one.
  - Presents while on: 36, 738, 4100, 113 and 4603.
  - The 4 refusal lines are all of one kind: "refusal 1 of attach 19 (20, 21, 22): submit 0xe00002c2 (the command
    check refused the batch: reason 7 at word 198, detail 0x0f800000 or 0x1f800000)". After each end, the GLD's
    next submit drew into the old full-screen buffer, was refused, and the GLD attached again.
  - No attach after 23, and no refusal of attach 23.
- **The sleeper question** (the 00:57 entry):
  - In five game attaches no fence wait timed out or was aborted, and no present failed while the full screen was on.
  - The GLD learned of each end only at its next submit: 324 s after attach 19's end (00:47:20 to 00:52:44, the
    lead's times) and 81 s after attach 22's (00:58:29 to 00:59:50).
  - That matches a wait in the GLD between its threads, not in XenosGPU. gpu's thread sample would name it.
- **P1 to P9 all PASS on `ft6`.** From gpusys's side 0.0.6d8 (executable `bc7172f2`, `gpusys/main-fullscreen`) is
  proposed for main.
  - The archive without the test keys is composed again from 0.0.6d8 and passes Tiger's check before anything is
    staged; XMF1 is not used.
  - The merge is the lead's to put to the owner.
  - The two refusal-log gaps (the 00:30 entry) are for a later version.
- **Results:** `gpu-work/gpusys-fs6/counters.txt` (never committed).

## 2026-12-27, 00:57: the lead's question from row 201: can a full-screen client sleep past the end? (code only)

- **The finding (the lead's, from row 201 on `ft6`, the game as the login user):**
  - attach 19 at 00:47:12, 36 presents, then the watchdog's end at 00:47:20 (the menu drawn by Apple's renderer);
  - no kernel line from 00:47:20 to 00:52:44;
  - a thread sample at 00:52:40, then "refusal 1 of attach 19: submit 0xe00002c2 (reason 7 at word 198, detail
    0x0f800000)" and a new attach.
- **The waits, read in 0.0.6d8's code:**
  - Present (`fullScreenPresentBody`): interruptible, 250 ms limit; woken at each flip, at each tick while attached,
    and at the end (`fullScreenEnd` sets the owner to NULL: 0xe00002eb). After the end a present is answered
    0xe00002e2 at once by `screenAction` (`XenosGPU_Flip.cpp:580`).
  - Fence wait (`waitFence`): capped at 10,000 ms.
    - While on: 1 ms interruptible sleeps that the fence timer always wakes.
    - After the full screen is off: `IOSleep(1)`, uninterruptible, with the limit counted in sleeps (their real
      length is not known).
  - Screen wait (`screenWait`) and the submit's drain (100 ms): bounded.
  - So no XenosGPU wait of a full-screen client outlasts the end.
- **0.0.6d8's own record:** "refusal 1" came only at 00:52:44. `_fsRefusalClient` stays the game until it closes or
  another attach, so a fence wait of the game ending in 0xe00002d6 or 0xe00002eb in that time would have been logged
  first. None was.
  - The first call after the sample drew into the old full-screen buffer (0x0f800000). So the thread had waited
    since before the end and went on with stale state.
  - The wait is most likely outside XenosGPU; which one is not known. gpu's sample of 00:52:40 (the present
    thread's stack) is the record that names it.
- **For counters:**
  - refusal lines "wait 0xe00002d6" or "wait 0xe00002eb";
  - XenosGPUFullScreenRefusals above the number of logged lines;
  - XenosGPUDrainSubmits read twice a minute apart, to see whether the game still submits (on the lead's word;
    counters reads once as written).
- **For a later version, not the cause:**
  - count `waitFence`'s limit from the time base in both branches;
  - log a present refused after the end.

## 2026-12-27, 00:18 to 00:30: row 176 on `ft6` PASSED, steps 1 to 8 (P1 to P8)

- **The sitting:** the owner's go of 00:15:37, "Yes, as you suggested" (desk log), to the lead's proposal: the stick
  to `ft6` with `ft5` beside it, the shutdown and eject start, the driver test, then the play test.
  - The lead staged the stick (kboot.conf `deee8447`, default `ft6`; FT6.ELF `242fcf30`, XFT6.MKE `c6a94100`).
  - The owner's eject start: the boot of 00:22:45, with the cache, three processors, 49875000.
  - The lead checked the boot (HEALTH PASS 00:23; the stall logger as watch-13) and told the owner about all the
    watched steps at once.
  - The runner was frozen at 00:18 (`fs1-run.sh` `aea6c316`, `xbox-health.sh` `16dd8795` = main's).
  - Under gpusys's claim (quiet=no) from 00:24 to its release at 00:29:03. Each watched step had an ANNOUNCED note in
    the desk log and a 5 s wait before it.
- **The steps** (Xbox 360 Slim, Mac OS X 10.4.11, `ft6`: XenosGPU 0.0.6d8 from XFT6.MKE, fs-test `b35b264b`):
  - `boot` P1 PASS (00:24:32): 0.0.6d8, `--property` exit 0, HEALTH PASS, log offset 30061, WindowServer 75.
  - `user` P2 PASS (00:24:55), as the login user over SSH. The kernel logged "full screen attach by a console user's
    process (pid 478, XenosGPUFullScreenUser): 0x00000000". 300 frames in 5.1 s (58.8 a second); present median
    16.25 ms, longest 32.92; desktop back after 33.9 ms.
  - `again` P3 PASS (00:25:19): watchdog at 3013 ms, 2 steps back; the present after the stand-still was refused
    0xe00002e2; attached again on the first try; desktop back after 33.9 ms.
  - `memcpy` P4 PASS (00:25:56), 1920 x 1080: 15.9 frames a second (frame median 66.65 ms). The memcpy median is
    35.17 ms, 106 % of a 30 fps frame; the CPU's drawing median 47.67 ms.
  - `memcpyh` P4 PASS (00:26:31), 960 x 540: 59.3 frames a second; the memcpy median 8.80 ms, 26 % of a 30 fps frame.
    - Its summary line "does not meet the 30 fps rule" compares the CPU's 11.83 ms with the 16.67 ms frame (71 %),
      not with a 33.3 ms frame. That is fs-test's wording; it is recorded, not judged.
  - `wait` P7 PASS (00:26:52): 600 frames with fs-test waiting for its own fences; never in U (R 3, S 7 of 10
    samples).
  - `nouser` P8 PASS (00:27:11): the attach was refused 0xe00002e2, with the kernel's line "full screen attach refused
    for pid 915: not root, and its user is not the console's user now"; nothing attached; WindowServer the same.
  - `stall` P5 PASS (00:27:23): watchdog at 3004 ms, desktop back at 3016 ms, 1 step back. The batch that fs-test submits after
    the end was refused (reason 7 at word 198, detail 0x1f800000) and appears in the new refusal log as "refusal 1 of
    attach 7: submit 0xe00002c2 (the command check refused the batch: …)".
  - `short` P5 PASS (00:27:42): 600 frames in 10.2 s; desktop back after 34.0 ms.
  - `kill` P5 PASS (00:28:03): 10 of 10 rounds with the desktop back; the longest 50.8 ms (rounds 4 and 5), the
    others 33.4 to 34.3 ms.
  - `end` P6 PASS (00:28:45): HEALTH PASS; WindowServer 75 as at the boot; no stall or hang line; 18 attaches = 18
    offs since the boot step; the keys as the archive has them; the folder removed. The desk log shows no stall-logger
    alarm from 00:24 to 00:29; the logger's own record is the lead's.
- **Drain counters:** all 18 offs have a drain line. In every attach: 0 waited for the drained ring, the longest
  wait 0 us, 0 busy. The ring was never full at these rates.
- **Two gaps in the refusal log, no criterion:**
  - A present after the full screen's end does not reach the log. `XenosGPU::screen` sends a present to
    `fullScreenPresent` only while `_fullScreen` is true (`XenosGPU_Flip.cpp:580`); after the end it goes to
    `screenAction`, which answers 0xe00002e2 without `fullScreenRefusal` (seen in `again`).
  - A refused batch after the end is logged, but its line lacks the ", after the full screen's end" mark: the check
    form of the line has no mark (`XenosGPU_FullScreen.cpp`, `fullScreenRefusal`; seen in `stall`).
  - So the counters step may show fewer refusals than the game met after an end. Both are fixes for a later
    version, with a new archive; nothing is changed for this sitting.
- **What gpu's row 201 found:** the same boot; nothing attached; no fs-test folder; nothing loaded or unloaded; the
  three keys true, the watchdog 3000 ms; WindowServer not restarted.
- **Results:** `gpu-work/gpusys-fs6/` (never committed). The start times above are the host's `== fs1 STEP` lines.
  My one-line messages to the lead gave memcpy as 00:25:59 and memcpyh as 00:26:36; those were estimates, and the
  records say 00:25:56 and 00:26:31.

## 2026-12-26, 23:23 to 2026-12-27, 00:03: decision 67: XenosGPU 0.0.6d8 (XFT6.MKE), libxenos' wait-again, row 176 for `ft6`

- **The order:** the lead's message of 23:16, decision 67, "build both now":
  1. 0.0.6d8 as XFT6.MKE (XFT5 with only XenosGPU changed);
  2. libxenos' wait-again, with the commit to gpu;
  3. `gpusys/main-fullscreen` at 0.0.6d8 with the same proof;
  4. row 176 for `ft6` with a step for the counters after gpu's row, and the attach right tried every way it can
     be. `ft5` is the way back. XFT5 and XMF1 stay; XMF1 is not staged.
- **Tiger's "console" privilege, read in its source** (xnu-792.24.17, `IOUserClient::clientHasPrivilege` and
  `IOKitKeysPrivate.h`, public source, read by the web reader, nothing saved).
  - For every name but "secureprocess" the token is the task itself, and the uid comes from TASK_SECURITY_TOKEN.
  - "console" (kIOClientPrivilegeConsoleUser) needs the uid's IOConsoleUsers entry (kCGSSessionUserIDKey) with
    kCGSSessionOnConsoleKey true. "local" needs the entry only.
- **XenosGPU 0.0.6d8 (`a9ea182`):**
  - The full-screen attach reads root and, with XenosGPUFullScreenUser, "console" at the attach for
    current_task(). A refused attach is logged (at most 20 a boot).
  - The submit's drain wait is counted for the boot and for each attach. The six registry numbers are
    XenosGPUDrainSubmits, -Waited, -Busy, -LongestUS, XenosGPUFullScreenAttaches and -Refusals. They are published
    at the start, at a busy answer, at most once a second, and at each attach and off.
  - The refusal log: the first 8 refused calls of each attach (submit, present, fence wait), with what they mean.
  - A drain line after each off; the off line itself is unchanged.
  - The answer numbers are checked against the SDK's IOReturn names at compile time.
  - Host test: 93 checks PASS, here and on the G5 (g++ 4.0).
- **The build:** two clean G5 builds are identical:
  - executable `bc7172f282100b75ed402f610eef3079`, 355,776 bytes, 0 warnings;
  - the same 418 imports as 0.0.6d7;
  - plist `134e2c53`.
- **XFT6.MKE:** G5 `fs6/XFT6.MKE`, `c6a94100a6d5a250771861de5d7754b8`, 505,952 bytes. It is XFT5.MKE with
  XenosGPU's executable and its plist replaced; the plist is XFT5's (`48e7cb51`) with CFBundleVersion 0.0.6d8
  (`d6cb1c32`).
  - The G5's mkextunpack gives 20 files each, the same names, 10 executables; only those two differ.
  - plist-keys against XFT5's: CFBundleVersion only.
  - The names XFT6 and FT6 are free on the stick list of 12-26 (467 files) and in THREADS.md. gpu's row 201
    already names `ft6` after decision 67.
- **libxenos (`97851b0`):** `xenos_wait` waits again on 0xe00002eb for the rest of its limit.
  - The loop is `xenos_wait_again` in `xenos_types.h` (no IOKit). No kernel source includes libxenos.
  - test-wait-again: 9 PASS, here and on the G5.
  - test-client-words: 18 PASS with gcc 4.0.1 (10.4 SDK) and with gcc 4.2.
  - gpu was told in `coordination/notes/gpu.md` (23:37); no gpu session is in this family.
- **`gpusys/main-fullscreen`:** now at `8ffd537`, with `XenosGPU/` and libxenos' three files byte for byte as on
  `gpusys/a1-submit-words` `138a00a`. Its G5 build (`mf2-src`) gives executable `bc7172f2`, the same as XFT6's.
  Its plist has 0 of the 7 test keys.
- **Row 176 for `ft6`** (`fs6-steps.sh`, `138a00a`). It now has two more steps:
  - `nouser`: fs-test user 30 as the uid nobody; refused at the attach with the kernel's line.
  - `counters`: after gpu's row, the six numbers and the refusal, drain and attach lines since the boot step.
    Tiger's ioreg cannot reach XenosGPU's properties, so a small read-only tool reads them: `fs-props`
    `6647c4a7`, 9,780 bytes, linked like fs-test (`-Wl,-dead_strip_dylibs` drops an unused libgcc_s).
  - Every attach step needs a drain line for each off.
  - The attach right in four ways: root (the sudo steps); the login user over SSH (step `user`: expected to
    attach, since the kernel cannot tell it from the console session); the login user's program in the console
    session (gpu's play row, its line read by `counters`); nobody (refused). Not tried: a user switched away by
    fast user switching.
  - The dry runs behind fakes PASS, with their failure cases.
- **Tiger's no-load check of XFT6** (`fs6-part0.sh`, `0296058`): dry run 12 of 12 PASS, FAIL with XFT5's plist in
  its place.
  - It waited for the owner's install of the second game (23:28:48: "You can check it and than start
    your tests"). A watch looked at Finder once a minute: U until 23:57:51, S from 23:58:52.
  - The run, on `l3t` (boot 22:22:46), under gpusys's claim from 00:01:07 to 00:01:41 on 12-27: **12 of 12 PASS**.
    - The copies are XFT6 `c6a94100`, XFT5 `0b395101` and fs-test `b35b264b`.
    - Tiger's mkextunpack: 20 files each; only Info.plist `d6cb1c32` and XenosGPU `bc7172f2` differ.
    - kextload -n: valid; the no-load link exit 0 (XenosGPU's symbol file 280,608 bytes).
    - The keys: CFBundleVersion only. fs-test refused four ways; the 9 project kexts are unchanged.
    - The script was the same as its frozen copy before and after the run.
  - The owner's note of 00:01:30: "The install is finished, I already tried to start it, but of course it crashed.
    Now I am ready to help any where I can." The check loaded nothing and opened no GPU client. The game's crash is
    not this thread's to read.

## 2026-12-26, after the 23:00 job's report to 23:20: row 176 made ready for `ft5` (one sitting with gpu's play row, this row first)

- **The order:** the lead's message of 23:03. The owner's words, noted at 23:06:53 on 12-26 (the desk log): "Wait and
  run it together with the play test". That decides the order only; it is no go for the stick or a restart. Row
  176's steps must name ft5, XFT5.MKE and 0.0.6d7 everywhere, say how long the part takes and what the owner does,
  and leave the boot as gpu's row needs it.
- **`XenosGPU/test/fs5-steps.sh`** (fbe40fa; 4c756e3 on `gpusys/main-fullscreen`) runs every step from a frozen copy
  of `fs1-run.sh`. `freeze` makes that copy once and refuses a second. It pins XenosGPU 0.0.6d7 and fs-test
  `b35b264b` (`fs4/fs-test`), with results in `gpu-work/gpusys-fs5`.
- **`fs1-run.sh`, new:**
  - The step `wait`: `sudo env FS_TEST_WAIT=1 fs-test short`. fs-test waits for its own fences, which is the 0.0.6d7
    sleep; the criterion is that fs-test is never in `U`.
  - The end step's hand-over: the attaches equal the offs since the boot step (fullScreenOff's line, one per attach),
    `--property` exit 0, and the step folder removed.
- **Dry run** behind a fake ssh, desk and health:
  - boot PASS; wait PASS with R and S, FAIL with one U; end PASS when clean, FAIL with an attach left and the folder
    kept; 0 unexpected commands.
  - The remote scripts pass bash -n. End's remote part, run on a fake folder, counted 1 attach against 1 off and
    removed the folder.
- **Queue row 176:** rewritten for `ft5`. It names XFT5.MKE, 0.0.6d7, fs-test b35b264b, FT5.ELF, the menu and
  stick-ft5.sh (the lead's). It gives the steps in order (boot, user*, again*, memcpy*, memcpyh*, wait, stall, short,
  kill, end), P1 to P7, the owner's part, and what gpu's play row finds after it.
  - Time: about 10 minutes from boot to end, about 4 of them watched (steps 2 to 4). This is from row 175's steps on
    12-15: 4 to 31 s each, about 30 s around each.
  - The previous row text is kept outside the repository (the scratchpad), not in git.

## 2026-12-26, 23:00 to after 23:12 (the report's time, given as 23:20, was not read from `date`): the merge's branch `gpusys/main-fullscreen`, XMF1.MKE (13 of 13 on `l3t`), the five review points

- **The order:** the lead's of 23:00. (1) The kernel side alone on a branch from main, its XenosGPU byte-identical to
  XFT5's, the archive for a boot without the test keys under a free name, and Tiger's no-load check. (2) The five
  review points gone through, each with what was checked, found and changed. Report once.
- **`gpusys/main-fullscreen`** (from main de7e1a2, pushed):
  - `4b05172`, `shared:`: XenosCommandCheck's 7,680-word limit with gpu's host test;
  - `381ff49`: XenosGPU/;
  - `4b2232b`: xenos_client.[ch];
  - `9a56762`: docs/gpusys-*;
  - `40aa3d1`: mf1-part0.sh.
- **The broken test.** The shared commit 28eff66 (A1) had broken one case of gpu's `tools/gpu/test-command-check.c`
  ("batch over 4096 words": FAIL, reason 7). Fixed by `shared:` 17cefa4 on this branch: one word over 7,680, PASS,
  176 ok. On main's check the old test passes.
- **The proof:** XenosGPU built from clean on the G5 from `gpusys/main-fullscreen` (`mf1-src`) is byte-identical to
  XFT5's: `1edecfe1`, 342,476 bytes, 0 warnings, 418 imports. The branch's built plist (`56f073a3`) has none of the
  seven screen and full-screen keys (each counted: 0).
- **XMF1.MKE** `588f7714b112cbc1591f9d1a3940b462`, 500,864 bytes, at G5 `~/osx360-build/gpusys/mf1/`:
  - The default's XL3S.MKE (`e50f827d`, XenosGPU 0.0.5) with only XenosGPU's executable (`1edecfe1`) and plist
    replaced. The plist is XL3S's (`0855491e`) with CFBundleVersion 0.0.6d7 (`234e27fc`): the default's four keys,
    none of the full-screen ones.
  - G5 mkextunpack: 20 files each, only those two differ, 10 executables. plist-keys: CFBundleVersion only.
  - The name is free on the stick list of 12-26 (467 files).
- **Tiger's check `mf1-part0.sh`:** on `l3t`, claimed 23:07, released 23:07:49: **13 of 13 PASS**. The stall
  logger's alarm "UWAIT ... kextload" at 22:53 was fs5's no-load kextload, as on 12-15.
- **The five points:** `docs/gpusys-fullscreen-next.md`, 12-26 23:12. Tiger's `clientHasPrivilege` was read in
  xnu-792.24.17 (the Xbox's `uname -v`; Apple's public source): "local" checks only that the uid has an entry in
  IOConsoleUsers; the private "console" also checks the OnConsole key.
  - Nothing found blocks row 176.
  - Proposed, not built:
    - 0.0.6d8: a refusal log, drain counters, and the attach-time "console" privilege (a new archive, XFT6);
    - libxenos' `xenos_wait` waiting again on 0xe00002eb.
  - Two findings for gpu's GLD, in `coordination/notes/gpu.md`: 0.0.6d7's new Aborted answer to `xenos_wait`, and
    a copy submit's Busy giving up the full screen (a candidate for 12-15 23:02).

## 2026-12-26, 22:26 to 22:55: XenosGPU 0.0.6d7 (the fence wait interruptible in the full screen), XFT5.MKE, its part 0 PASS on `l3t`

- **The order:** the lead's message of 22:26, repeated unchanged at 22:51 after this computer's restart of 22:42. Job 1
  is 0.0.6d7 = 0.0.6d6 plus the present path's wait made interruptible, as XFT5.MKE from XFT4.MKE. Job 2 is what stands
  between the full-screen path and main. main (de7e1a2) is merged into the branch (2bc4ea6).
- **The wait changed is not the one the order named.**
  - The order named `XenosGPU_Flip.cpp:554`. In 0.0.6d6 that IOSleep is screenWait's (line 569, the B-09 scanline
    wait). Only level 2's `xenos_gpu_exec.c` calls it, so it is not on the game's path. It is unchanged.
  - The game's present thread and raster thread wait in `xenos_wait`, which is `XenosGPU::waitFence`: an `IOSleep(1)`
    loop, uninterruptible.
  - Since 0.0.6d7, while `_fullScreen` is on, that loop sleeps in the gate with `commandSleep(THREAD_INTERRUPTIBLE)`. An
    own IOTimerEventSource wakes it after 1 ms, the time limit is taken from the time base, and a signal ends the wait
    with kIOReturnAborted. Otherwise it uses `IOSleep(1)` as before.
  - No new import. The deadline form of commandSleep is in the SDK's reserved slot 0, but no kext of the archive uses
    it, so whether Tiger's kernel has it there is not known: it is avoided.
  - Only the user clients call waitFence, never from inside the gate, so the sleep cannot give up the gate under the
    submit's shared scratch.
- **Host:** test-full-screen 79 checks, 0 failed (4 new, `xenosFenceWaitAnswer`).
- **G5 builds:**
  - Built from clean twice, before the restart and at 22:52 from the committed tree in a fresh folder (`fs5b-src`).
    Both gave the same executable `1edecfe166bf05d63063a37e2b0e587e`, 342,476 bytes, 0 warnings, 418 undefined
    symbols (the same list as 0.0.6d6's).
- **XFT5.MKE:**
  - G5 `~/osx360-build/gpusys/fs5/XFT5.MKE`, `0b3951015cdb3b20c1327235adc5892c`, 500,896 bytes. Composed from XFT4.MKE
    with `mkext_edit.py`.
  - Its plist is XFT4's (`2f0ba912`) with only CFBundleVersion set to 0.0.6d7 (`48e7cb51`).
  - The G5's mkextunpack: 20 files each, and only XenosGPU's executable and plist differ.
  - plist-keys.py against XFT4's: 1 difference, CFBundleVersion (decision 34).
  - The stick's list `osx360boot.2026-12-15-o-ft3-evening.md5` has no XFT5 or FT5.
- **Part 0 (`fs5-part0.sh`):**
  - Ran on the default `l3t` (boot 22:22:46) under gpusys's claim from 22:53 to the release at 22:53:31: **12 of 12
    PASS**.
  - The copies were checked, Tiger's mkextunpack gave 20 files each with only those two differing, and kextload -n
    said valid, the no-load link exit 0.
  - plist keys: CFBundleVersion only. fs-test refused all four ways, nothing attached, 9 project kexts before = after.
  - `l3t`'s XenosGPU reads `XenosGPUScreenTest` true and `XenosGPUFullScreenTest` absent.
  - Results in `gpu-work/gpusys-fs5-part0`. Queue row 176 says XFT5 is ready in place of XFT4.
- **The play start of 12-15 23:02, from the kernel:** written to `coordination/notes/gpu.md`.
  - Every one of the 64 Presents was answered and flipped. The last one came about 23:02:21.5, and nothing was busy,
    late or failed.
  - The kernel would have taken a second attach from 23:02:24.519 on.
  - The GLD attaches again only after a Present answer of 0xe00002e2 or a copy answer of 0xe00002c2. It made no Present
    after 23:02:21.5, so it stopped by itself: either no GPU frame reached it, or an earlier answer set `fsState = -1`.
    Its own notes would tell which.
  - The 23:01:45 play run never reached XenosGPU: the game's 640 x 480 full-screen mode request failed.
- **Job 2:** `docs/gpusys-fullscreen-next.md`, the 12-26 section.

## 2026-12-15, 18:52: XFT4's part 0 PASS on ft3 (12 of 12)

- **When and how:** in gpu's slot (its note of 18:52), under gpusys's claim from 18:52:26 to the release at 18:52:46.
  The boot was `ft3` of 18:45:42 (XenosGPU 0.0.6d5 with the full-screen keys). The script was a frozen copy of
  `fs4-part0.sh` (813dcf7); results are in `gpu-work/gpusys-fs4-part0`.
- **Copies:** XFT4 `f6d484cd`, XGS1 `8721af6e`, fs-test `b35b264b`.
- **The archive:** Tiger's mkextunpack gives 20 files each, with the same names. Only XenosGPU's executable (`c3cb64a8`)
  and plist (`2f0ba912`) differ.
- **Link checks:** the link check says valid, and the no-load link exits 0 with 4 symbol files.
- **Plist keys:** 3 differences: CFBundleVersion, `XenosGPUFullScreenTest` extra and `XenosGPUFullScreenUser` extra.
- **fs-test on this boot:** `--property` answered true/true, so the root run was skipped. The login user was refused
  twice before any GPU client opened ("needs root"; "XenosGPUFullScreenUser is not true").
- **Nothing changed:** the 9 project kexts were the same before and after; nothing was loaded or attached.
- **The stall logger** (watch-10, the lead's record) had one alert in the slot: UWAIT from 18:52:41.356 to 18:52:51.356,
  naming `kextload`. That was this check's no-load link, and it ended by itself. The lead calls it the known alarm of
  that check.
- **Was anything tied to gs1?** Only the root run, which is skipped on a keyed boot. The archive comparison is against
  XGS1 from the G5, whatever runs, and the no-load link uses the loaded kexts of the running boot.

## 2026-12-15, 18:47 to 18:49: the named calls for gpu's App GLD tonight; part 0 may run on ft3

The lead's 18:47, after the owner's frame of 18:42: Quake 3 on the full screen tonight. The Xbox runs ft3 (0.0.6d5) and
is gpu's.

- **The calls alone:** branch `gpusys/fullscreen-calls`, commit `ee0d3bf`, from main. It touches only
  `libxenos/xenos_client.[ch]` and is the same lines as in `6c29764`. It cherry-picks cleanly onto `gpu/xenos-driver`
  71a786e (checked with git merge-tree); a merge would not do, because main is not in gpu's branch. No protocol change,
  so it works on ft3.
- **The worked example for gpu** is in `coordination/notes/gpu.md`. It covers one client for the attach, the source,
  the submit and the present; the source allocation with rows rounded up to 32; the copy (stretched with nearest texel)
  into the back buffer; Present's answers; and what row 175 measured.
- **`fs4-part0.sh` runs on ft3 too.** There `--property` answers 0, so the root run of `short` is skipped (it would
  attach). The login user's refusals are checked against that boot's keys (needs root; XenosGPUFullScreenUser is not
  true). It loads nothing and attaches nothing.
  - Dry runs: ft3-like PASS; with a root run on a keyed boot, FAIL; gs1 PASS as before.

## 2026-12-15, 18:36 to 18:46: 0.0.6d6 built (the user key, attach again, named calls); XFT4 checked on the G5; queue row 176

The lead's GO of 18:36 (decision 59). Commit `6c29764`. Host lane only; nothing staged, nothing on the Xbox.

- **Item 1, the key `XenosGPUFullScreenUser`.** With it, a client whose task's uid has an entry
  (`kIOConsoleSessionUIDKey`) in the registry root's `IOConsoleUsers` list may attach. That is Tiger's
  `kIOClientPrivilegeLocalUser`, read in xnu-792.25.20's `IOUserClient::clientHasPrivilege` through the web reader
  (public source, nothing saved).
  - It admits a user logged in at the login window, on the console or switched out: any process of that uid, an SSH
    login of the same user included.
  - Root is admitted as before. Any other uid is refused.
  - The rule is `xenosFullScreenMayAttach`; the host checks cover 4 cases. The kernel logs each such attach.
  - It is the same `clientHasPrivilege` call as before: the 418 imports are 0.0.6d5's.
- **Item 6, attach again after a watchdog end: no kernel change.**
  - After the end the client loses its calls (`_scanoutTestOwner` NULL). `reapScanoutTest` frees the lease once the way
    back is done and the fence has passed; the next attach is taken as any other.
  - The lead's preference holds: every attach keeps the 3 s watchdog, so the desktop is back by itself within seconds of
    the last present. A 30 s watchdog would let a stuck game stand that long.
  - fs-test's mode `again` shows it on the Xbox.
- **Item 7:** `xenos_fullscreen_attach`, `_present`, `_detach` and `_status`; fs-test uses them.
- **fs-test `b35b264b`:**
  - `memcpy [FRAMES] [1920|960]`: drawn in ordinary memory, then one memcpy into the source, timed apart.
  - `again [FRAMES]`.
  - `user [FRAMES]`: not as root; it needs the key.
  - The step script has steps memcpy, memcpyh, again and user. user runs without sudo.
- **Item 5:** a note with numbers in `docs/gpusys-fullscreen-next.md`, no build. A third buffer would lift scaled from
  30/s to at least 36/s and copy not at all [inference]. It costs 8 MiB of contiguous memory; where from is not known.
- **G5, from clean:**
  - XenosGPU `c3cb64a8`, 339,972 bytes, no warnings.
  - `XFT4.MKE` `f6d484cd`, 500,064 bytes = XGS1 with only XenosGPU replaced. Plist `2f0ba912`; plist-keys.py against
    XFT3's shows CFBundleVersion and `XenosGPUFullScreenUser` only.
  - The G5's mkextunpack: 20 files each; only XenosGPU's two differ.
- **Dry runs behind fakes:**
  - `fs4-part0.sh`: 12 of 12 PASS; FAIL with XFT3's plist (no key).
  - The new steps PASS. user FAILs without the kernel's user line; again FAILs with 0 steps back.
- **Queue row 176** (entry `ft4`, `FT4.ELF` = `L3T.ELF` with `XL3S.MKE` changed to `XFT4.MKE`): WRITTEN, NOT STAGED.
  Part 0 is not run yet (the Xbox is `gpu`'s for the evening and the night).

## 2026-12-15, to 18:37 (its commit aa5fe41 at 18:37:14; the start not recorded): question (c), second part: a public ATI dump; what the published source decides

- **A public ATI dump** (`johannes.sipsolutions.net/PowerBook/ioreg/`, read through the web reader, nothing saved):
  - The machine is a PowerBook5,6 (ATI RV360, Radeon 9600); its line reads "IOKit Component Version 7.8 … Dec 22 2004".
  - Darwin 7 is Panther 10.3, not 10.4: an inference from the major version (Tiger's IOKit is 8.x).
  - The framebuffers (IONDRVFramebuffer) carry `IOAccelTypes` (the path of `ATIRadeon9700`), `IOAccelIndex` 0 and 1,
    `IOAccelRevision` 2, and `IOCFPlugInTypes` = ATIRadeon9700GA.plugin.
  - The accelerator `ATIRadeon9700` is registered and matched, with `IOMatchCategory` "IOAccelerator", provider
    IOPCIDevice. It carries `IOGLBundleName` ATIRadeon9700GLDriver, `IOAccelRevision` 2, `IOCFPlugInTypes` (the same
    plug-in) and **no `AccelCaps`**.
  - Its children are ATIR3002DContext (2), ATIR300GLContext (2) and ATIR300Surface (1).
- **Ours against both references** (ATI on Panther, GeForce on the G5's Leopard):
  - XenosAccel never calls `registerService()` (`XenosAccel/src`, 0 calls), and its `IOMatchCategory` is "XenosAccel",
    under IOResources. That is why `IOServiceMatching("IOAccelerator")` finds nothing on the Xbox.
  - Both references are registered accelerators in category "IOAccelerator", under the GPU's PCI device. Both also carry
    `IOAccelRevision` 2 and `IOCFPlugInTypes` on the accelerator itself.
  - `AccelCaps`: absent on the ATI (Panther), the number 3 on the GeForce (Leopard), data 1 on ours. Tiger's
    WindowServer accepted data 1 (s4a, 2026-12-01: it made its GL context). What other readers want is not known.
- **The published source on binding a program window's surface:**
  - IOKitUser's `IOAccelSurfaceControl.c` takes the ID and mode from its caller and asks the window server nothing
    (`docs/gpusys-app-present.md`, read 15:32). IOGraphics' headers define only the methods.
  - So no published source decides whether a program's window gets an accelerator surface. The decision is in Tiger's
    binaries:
    - WindowServer's `CGXBindSurface` with the mode from its caller.
    - libGLSystem's `gls_drawable`: `CGSBindSurface` with a type chosen by the renderer's side; Apple's software
      renderer binds type 1, which opens nothing.
  - What makes libGLSystem or GLEngine choose type 2 for a renderer is **not known**. `gpu`'s reading of `gls_drawable`'s
    type argument in libGLSystem would show it.
- **What a test build could try, cheapest first**, each behind a key of its own, off by default:
  1. `registerService()` with `IOMatchCategory` "IOAccelerator".
  2. `IOAccelRevision` 2 and `IOCFPlugInTypes` on the accelerator too.
  3. `AccelCaps` as a number.
  - None of these is known to change row 170's answer; a row like 170 with the surface log would show it.
  - Item 1 makes XenosAccel visible to every program that enumerates accelerators, including Apple's own code. That is
    a risk at the boot: a test entry only.

## 2026-12-15, 18:14 to 18:31: queue row 175 on `ft3`, P1 to P6 PASS; the planned way back shown; copy 12.0/s, scaled 30.0/s

The owner chose this evening (the lead, 18:06); the owner's "Yes" 18:11:02 (the lead's record). The lead staged `ft3`
(FT3.ELF, XFT3.MKE: XenosGPU 0.0.6d5), boot 1797354763, SSH 18:13:05, three processors, the stick's default `gs1`.
The steps ran under gpusys's claim (18:14:23 to 18:30:32) from a frozen `fs1-run.sh`; the lead gave GO for each watched
step after announcing it to the owner. Raw: `gpu-work/gpusys-fs3`.

| Step | Numbers |
| --- | --- |
| P1 boot 18:14:23 | 0.0.6d5, both keys true, watchdog 3,000 ms, HEALTH PASS, WindowServer 75 |
| P2 stall 18:14:54 | the watchdog at 3,003 ms; **1 step back by the planned way**, not forced; the desktop back 3,016.9 ms after the child's frame; child refused afterwards |
| P3 short 18:15:20 | 600 frames at 57.4/s; Present median 16.25, max 33.0 ms; 602 flips, 0 late, 0 failed; desktop back 34.0 ms |
| P3 kill 18:16:02 | 10 of 10, desktop back 33.3 to 34.2 ms; 1,220 flips, 0 late |
| P4 copy 18:18:56 | 300 frames at **12.0/s**; frame median 83.3 ms; the CPU's drawing median **70.2 ms** (84 %); Present median 12.7 ms; 0 refused |
| P4 scaled 18:19:45 | 300 frames at **30.0/s**; frame median 33.3 ms; the CPU's drawing median **17.6 ms** (53 %); Present median 15.5 ms; 0 refused |
| P5 long 18:20 to 18:30:10 | 35,385 frames in 600 s (59.0/s); Present max 33.0 ms; 35,386 flips, 0 late, 0 failed; desktop back 17.5 ms |
| P6 end 18:30:17 | HEALTH PASS, WindowServer 75 as at the boot; no stall or hang line of this boot |

- **P2 shows the fix `b30288e`**: row 173 took the forced path at once; this time the watchdog's end flipped the desktop
  in one step at a blank.
- **The first copy (18:16:55) was refused** at frame 0: reason 10 at word 120, the texture's 1088 rows reach past a
  source that fs-test allocated with 1080 rows. The kernel's check was right. The desktop was back in 20.6 ms; nothing
  was drawn. fs-test `086925c1` (`2ca570b`) allocates the rows rounded up to 32. The G5 shows that size equals
  xenos_2d_linear_init's: 8,355,840 and 2,088,960 bytes. The lead's GO 18:18:13 for the repeat. Tools: `980c1268` for
  stall, short and kill; `086925c1` for copy, scaled and long.
- **The 30 fps rule** (at least 30/s and the CPU at most 8 ms) is met by neither path. scaled reaches 30/s with 17.6 ms of
  CPU drawing. fs-test's drawing writes every pixel, with a test per pixel, into uncached memory, so it bounds a plain
  copy of a frame from above (inference). The GPU side of a frame is small: copy's Present median 12.7 ms includes the
  wait for the blank. What the game's GLD spends to put its frame into a source is not measured here.
- **UWAIT:** fs-test's own states were U 0 of 576 in long, 0 of 49 in kill, 0 of 25 in copy and 0 of 10 in scaled. In
  short the sampler took 0 samples: its loop tested `kill -0` on sudo's root process. It was fixed to `ps -p` between
  the steps, in the frozen copy and in `2ca570b`. The stall logger (watch-8, 18:13:33 to 18:30:57, the lead's record) raised **0 alerts** on this boot, so no UWAIT naming fs-test (row 173's boot had 13). **P5's UWAIT criterion PASS.**
- **The owner** (18:30:52, the lead's record): "The copied were remarkable slower than the smooth one. About the stretched one I am not sure I think I missed them, sorry." The lead booted `gs1` again at 18:33 (the stick's default l3t); ROW 175 DONE 18:34.

## 2026-12-15, 18:05 to 18:08: question (c), first part: our accelerator's registry against a real Quartz Extreme Mac

- New read-only reader `XenosAccel/test/accel-values.c` (G5 `accel/accel-values` `781283fa`): every property of each
  framebuffer and of its accelerator, with values. Run on the G5 (Leopard 10.5.8, GeForce: a real Mac, but not 10.4)
  and, as a look, on the `gs1` boot of 17:58 at 18:06:50 (raw: `gpu-work/gpusys-accel-values-gs1.txt`).
- **Differences, ours against the G5's NVKernel:**
  1. `IOServiceMatching("IOAccelerator")` finds **0** services on the Xbox, 1 on the G5. IOAccelFindAccelerator still
     finds XenosAccel through `IOAccelTypes`. The cause (no `registerService`, or the matching category) is not checked.
  2. `AccelCaps` is **data** `<00000001>` on ours, a **number 3** on the G5. What bit 2 means is not known.
  3. The G5's accelerator also carries `IOAccelRevision` 2, `IOCFPlugInTypes` and `IOMatchCategory` "IOAccelerator";
     ours has them only on the framebuffer, or not at all. Ours hangs under IOResources, not under the GPU's PCI device.
  4. The G5's accelerator has its user clients as children (NV2DContext, NV30GLContext, NV40Surface) and a
     `SurfaceList` with each surface's pid. Ours had no child at 18:06 (level 2 off).
  5. The same on both: `IOAccelTypes`, `IOAccelIndex` 0, `IOFramebufferOpenGLIndex` 0, `IOAccelRevision` 2 on the
     framebuffer.
- Not done yet (usage limit): public 10.4 dumps (ATI and NVIDIA) and Apple's source for who chooses a program window's
  bind type.

## 2026-12-15, 18:00 to 18:03: XFT3's Tiger check PASS on gs1; fs-test no longer waits uninterruptibly; row 175's criteria in numbers

- **Part 0 of XFT3, twice on the `gs1` boot of 17:58** (the lead's slot: "take the free desk"), under gpusys's claim,
  nothing loaded:
  - From the 18:00 claim to 18:00:42, with fs-test `19e2db79`: PASS 11 of 11.
  - 18:01:52 to 18:02:02, with fs-test `980c1268`: PASS 11 of 11.
  - Tiger's mkextunpack: 20 files each; only XenosGPU's plist (`47ebb845`) and executable (`a899e416`) differ from
    XGS1. kextload -n -t valid; the no-load link exit 0; fs-test refused three times; kexts unchanged.
- **Why fs-test changed:** the kernel's fence wait (`waitFence`, `XenosGPU_Debug.cpp`) sleeps with `IOSleep(1)`, which
  is uninterruptible, for every client. It must stay as 0.0.6d2 has it with the key off. Present already waits for its
  frame's fence (the flip comes only after it), so fs-test `980c1268` calls Present right after the submit. Its waits
  are then all inside 0.0.6d5's interruptible sleep. `FS_TEST_WAIT=1` keeps row 173's order. The App GLD can do the same.
- **Row 175 rewritten** (`d238621` has the step script's checks):
  - **P2, the watchdog's way back:** the watchdog at 3,000 to 3,020 ms; 1 or 2 steps back; no "took too long"; the
    desktop back 2,950 to 3,100 ms after the child's frame.
  - **P4, copy and scaled:** frames a second, frame and CPU medians, and the CPU's share. **The 30 fps rule:** at least
    30 frames a second and the CPU's drawing median at most 8 ms, a quarter of 33.3 ms. If scaled meets it and copy
    does not, the game renders at 960 x 540 and the GPU stretches it.
  - **P5:** no stall beacon alarm "UWAIT … fs-test" in the desk log during the steps; fs-test's U share is recorded.
  - Stop rule as row 173's.

## 2026-12-15, 17:42 to 17:58: queue row 173 on `ft1`, P1 to P7 PASS; the watchdog's forced way back found and fixed; fs3 built (row 175)

**Row 173** ran on `ft1` (XFT1.MKE, XenosGPU 0.0.6d3, three processors, boot 1797352822). It started on the owner's
"Yes" of 17:33:32 and the lead's GO for each watched step. It ran from 17:42:09 to 17:55:45 under gpusys's claim
(`XenosGPU/test/fs1-run.sh`, frozen copy) and was released "ft1 still running". **P1 to P7 PASS by the row**:

| Step | Numbers | The owner |
| --- | --- | --- |
| P1 boot 17:42:23 | XenosGPU 0.0.6d3, both keys true, watchdog 3,000 ms, HEALTH PASS, WindowServer 67 | |
| P2 short | 600 frames, 59.2/s; Present median 14.2, max 31.4 ms; 602 flips, 0 late, 0 failed; desktop back 33.0 ms | "super smooth" |
| P3 kill | 10 of 10; desktop back 33.2 to 33.4 ms after SIGKILL; 1,220 flips, 0 late | "super smooth", the desktop between |
| P4 stall | desktop back 3,005.1 ms after the child's frame (watchdog line 3,009 ms); child's Present 0xe00002e2, frame 0xe00002c2 | the bar stood, then the desktop |
| P5 compare | 600 frames, 59.5/s; compared 600, 0 mixed, **0 stale** | |
| P6 long | 35,628 frames in 600 s (59.4/s); Present max 31.4 ms; 35,630 flips, 0 late, 0 failed; desktop back 33.0 ms | |
| P7 end | HEALTH PASS, WindowServer 67 as at the boot; no panic log | |

- No stall or hang line of this boot; the two in system.log are of 14:44.
- **P5's answer:** the GPU's writes of a frame are in memory when its fence has passed; no extra flush is needed before
  a flip.
- **The finding (P4):** on the watchdog the kernel logged "the way back took too long: the desktop's buffer at once"
  with 0 steps back. Detach and kill took the planned way, 2 steps.
  - Cause: the tick reads its time first. The watchdog's end then stamps a later time, and the same tick's `next()`
    computed the difference unsigned, so it wrapped past the 200 ms limit.
  - The desktop still came back at once: its own buffer still held the desktop from before the attach, then the 15 ms
    present ran again. A program that had drawn into that buffer would have shown one old frame for up to about 15 ms.
  - Fixed in `b30288e`, signed compares. Five host checks run in the kernel's order; two of them fail against the old
    header.
- **The script's flaw (P4):** its own extra criterion "no refusal line" printed FAIL on the one refusal that stall
  expects (the child's frame). Fixed in `e3098c5`: stall expects exactly one.

**fs3, the next test build** (the lead's 17:50 items 2 and 3; commits `b34aa47`, `d322e8c`):
- XenosGPU 0.0.6d5: the signed compare, and Present waits for its flip inside the gate, interruptibly.
  - It uses `commandSleep(event, THREAD_INTERRUPTIBLE)`, without the deadline form, which no kext in the archive uses.
    The work loop wakes it at a flip, at the way back's start, at the end and at every tick (the 250 ms limit). A
    signal ends it with kIOReturnAborted.
  - 0.0.6d3 waited outside the gate with `IOSleep(1)`, which the stall logger showed as UWAIT.
  - `commandSleep` and `commandWakeup` are virtual calls: the 418 imports are 0.0.6d3's.
- **fs-test `copy` and `scaled`, the game's path:** the CPU draws each frame into a linear ARGB source in fs-test's own
  allocation (1920 x 1080, or 960 x 540), and the GPU copies it (stretched for scaled) into the buffer not shown.
  - This is how the App GLD can show a frame of Apple's renderer. No CPU mapping of the shown buffers is needed (gpu's
    note of 17:24, point 1).
  - test-fs-frame, 21 checks PASS: each copy is 222 words, accepted with the source's region and refused without it.
- G5, from clean:
  - XenosGPU `a899e416`, 339,348 bytes, no warnings; fs-test `19e2db79`.
  - `XFT3.MKE` `d6b13922`, 499,744 bytes = XGS1.MKE with only XenosGPU replaced. Plist `47ebb845`; plist-keys.py shows
    the version and the key only; the G5's mkextunpack shows only the two files differ.
  - XFT2 (0.0.6d4 alone, `c929e5a2`) was built and checked on the G5 but is replaced by XFT3 and was never staged.
- Scripts:
  - `fs3-part0.sh` (Tiger's check, on `gs1`): dry PASS 11 of 11.
  - `fs1-run.sh` gains `copy` and `scaled`, the fs3 tool by parameter, a sample of fs-test's process state each second
    (the share of U answers the UWAIT question), and a check that fails any step whose way back was forced.
- **Queue row 175** (written 17:58, not staged): part 0 on `gs1`, then a sitting on `ft3` (two restarts), criteria
  P1 to P6 and the stop rule. The lead proposes it for 12-16, before the Xbox is shut down for a week.

## 2026-12-15, 17:29 to 17:32: readings for Quake 3's full-screen start (the lead's decision 56, (2) and (3))

Sources: our `XenonFramebufferTest.cpp` (the default's framebuffer, `4cd97a61` in XL3S.MKE) and Apple's IOGraphics
179.2.1. The lead matched that tag to the Xbox's IOGraphicsFamily 1.4.2 on 12-07; it is saved as text in `gpu-work/web/`.
Nothing on the Xbox was changed; one look found no "native HDMI" line in its system logs.

- **(2) The mode list.**
  - Mode 100 is 1920 x 1080 at 60 Hz, 32-bit direct (masks 0xFF0000, 0xFF00, 0xFF), rowBytes 7,680. It is valid, safe
    and the default.
  - Mode 101 is 1280 x 720, valid, offered only when the firmware's HDMI profile in `/chosen` and the live scan-out
    registers pass `prepareNativeModes`' check. It ran once, on 2026-11-30 (gpu-driver-plan 3a).
  - Whether today's default offers it is **not known**. The boot's "native HDMI switching available/disabled" line
    would show it, but l3s's boots lose their early lines. A `CGDisplayAvailableModes` list from a small tool would show
    it at any time.
  - There is no 640 x 480 or other mode, so r_mode 3 finds no matching mode. Only r_mode -1 with 1920 x 1080 (or
    1280 x 720 if offered) matches.
- **A switch to the current mode, by source:**
  - `IOFramebuffer::extSetDisplayMode` always calls our `setDisplayMode`; there is no same-mode test in 179.2.1. Our
    `setDisplayMode` returns success at once for `mode == currentMode` and touches no register.
  - Around it, IOFramebuffer delivers `kIOFBNotifyDisplayModeWillChange`. If this framebuffer is still the console, it
    calls `setConsoleInfo(kPEDisableScreen)`. It then runs `setupForCurrentConfig`, which re-reads the mode, the pixel
    information and the aperture. None of our drivers registers for framebuffer notifications.
  - So the scan-out is not touched, and a full-screen test attached at the time goes on.
  - Whether CoreGraphics calls the kernel at all for a switch to the current mode is **not known** (closed source). A
    log line in our `setDisplayMode` would show it.
- **A switch to 720p while attached:** `applyScanout` writes the timing and the surface's end Y. XenosGPU's tick then
  finds `tiledTestMode()` false (active height 720) and ends the test with "the display changed under it". In 720p the
  attach is refused for the same reason. So the full-screen path as built needs 1920 x 1080.
- **(3) CGDisplayCapture**, as far as IOGraphics shows it, reaches the framebuffer as
  `setAttribute(kIOCapturedAttribute)`. Our framebuffer does not override it, so IOFramebuffer's own code answers:
  - The bit `kIOCaptureDisableDisplayChange` sets `captured` on this framebuffer and its dependents. The flag only holds
    back connection-change handling (`checkConnectionChange`), and we have no connection-change interrupt.
  - The bit `kIOCaptureDisableDisplayDimming` goes to the power root domain's `setAggressiveness`.
  - On release, IOFramebuffer asks `getAttributeForConnection(0, kConnectionChanged)` (our class does not override it;
    the base answers unsupported) and then `checkConnectionChange`, which does nothing with no change counted.
  - The answer is success. **By source, capture asks nothing of our code and cannot fail there.**
  - The header's only duty for a driver (disable hot-plug interrupts while captured) does not apply: we have none.
  - What WindowServer does around the call (a shielding window, the other programs' drawing) is closed and **not
    known** from source. A capture and a release by a small tool on the Xbox, with WindowServer's PID and the screen
    before and after, would show it.
- **gpu's needs (`coordination/notes/gpusys.md`, 17:24) against the attach as built** (answered in
  `coordination/notes/gpu.md`):
  - The call, the format, the tiling, the present and the end match what gpu asks for.
  - The one gap: the attach gives GPU addresses only, no CPU mapping of the shown buffer. The App GLD's copy path would
    need it; a resolve by the GPU does not.

## 2026-12-15, 17:02 to 17:28: the full-screen test built (fs1); archive XFT1.MKE checked by Tiger; queue row 173

- Basis: the owner's words of 16:37:54 ("just for a test, it doesn't need to go live") and the lead's GO on the plan
  `82b67e7`. The lead added one condition, a watchdog: a client that presents nothing for a few seconds gets the
  desktop back without asking, with one log line.
- Built (commits `350e75e`, `e1c94a8`, `15424a0`; the scripts in the commit after this entry):
  - `XenosFullScreen.h`: the state, so that the host can test it. `XenosGPU_FullScreen.cpp`: the kernel's glue. Both
    scan-out buffers belong to the program: the second buffer `0x0F800000` and the desktop's own `0x1F800000`.
  - Present(fence) flips at the first blank after the fence. It waits for its flip outside the gate (at most 250 ms)
    and returns the next back buffer, read under the gate when the flip was asked for (three processors).
  - While attached, the desktop's 15 ms present is replaced by the test's tick, which keeps the present's hang
    measurement.
  - **The watchdog: 3,000 ms** (key `XenosGPUFullScreenWatchdogMS`, 500 to 30,000; absent in the test archive). Why:
    - the row's stop rule ends a sitting after 5 s of a standing picture, so the desktop must be back well before that;
    - the test's frames come every 17 to 33 ms, so 3 s is about 100 missed frames and not a slow frame;
    - the GPU path's slowest measured frame today is 302 ms (G-2), ten of which fit in 3 s;
    - the hang measurement (2,000 ms) catches a stuck GPU first.
  - The way back (detach, close, watchdog): the client loses its buffers and calls at once. The desktop is presented
    into the buffer not shown and flipped in at a blank, once or twice, until the desktop's own buffer shows the
    desktop. Then the 15 ms present runs again; the pointer is the desktop's own. After 200 ms the desktop's buffer is
    shown at once. A GPU hang or a display change shows it at once.
  - The read-back compare (the plan's item 4) needs bit 1 of the attach.
- **Key off = 0.0.6d2, by the code path:** against `82b67e7`, `XenosGPU/src` has 535 lines added and none removed or
  changed. `_fullScreen` is set only in `fullScreenAttachAction`. That is reached only from `XenosGPUClient::screen`
  when `XenosGPUFullScreenTest` is true, the argument has bit 0, and the client is an administrator with
  `XenosGPUScreenTest`. Every change in an existing file is one of these:
  - `XenosGPU.cpp:100` sets the new members at the start.
  - `XenosGPU.cpp:242`: `fullScreenUnmap()` at stop does nothing while both maps are NULL.
  - `XenosGPU.cpp:392`: `if (_fullScreen)` in `present()`.
  - `XenosGPU_Flip.cpp:155`: `tiledTestName`. `:231`: `flipOff`. `:353`: the close. `:446`: Detach. `:463`: Present,
    Stale and Lift. `:579`: `screen()`. Each tests `_fullScreen`.
  - `XenosGPU_Submit.cpp:147`: the desktop buffer's region, behind `_fullScreen`.
  - `XenosGPUClient.cpp:95-101`: the attach branch, behind the key and bit 0. Without them the attach goes on as before.
- Host tests:
  - `test-full-screen.cpp`: 66 checks PASS here and on the G5. It covers the clamp, the places, Present's answers, the
    alternation, the watchdog to the tick (also across the time base's wrap), the way back in one and in two steps, the
    forced end, the compare's three answers and the longest wait.
  - `test-fs-frame.c`: 12 checks PASS here and on the G5. A frame is 222 or 444 words. The check accepts frames into
    both buffers with the two regions, and refuses the desktop's buffer without its region. The compare's 16 words lie
    in rows up to 874 of 1,080 (by libxenos' tiled layout).
- G5 (load 0.60 to 1.19), from clean (`fs1-src` from `e1c94a8`, the documented make line with
  `KEXT_VERSION=0.0.6d3`):
  - XenosGPU `683c05ed4446bd7014d141b8a8fcafcb`, 338,996 bytes, no warnings.
  - `nm -u`: 418 imports, the same set as gs1's XenosGPU (`1a9afae3…`).
  - The first build stopped at a `UInt32 *` passed as `uint32_t *` (the kernel's UInt32 is a long); fixed in
    `e1c94a8`.
  - `fs-test` `4d021f8559be2cd6ceb06177e819402d`, 74,768 bytes. Its first link lacked `XenosCommandCheck.c` (fixed in
    `15424a0`). On the G5 it refuses (exit 2).
- Archive: G5 `~/osx360-build/gpusys/fs1/XFT1.MKE` `19d4f9705b1fb76acfeaa72afcf949b4`, 499,584 bytes, composed with
  `tools/host/mkext_edit.py` from `XGS1.MKE` (as gs1 was):
  - nine kexts byte-identical;
  - XenosGPU's executable and plist (`4e7748f3…`: gs1's with CFBundleVersion 0.0.6d3 and `XenosGPUFullScreenTest`
    true) replaced;
  - `plist-keys.py --versions`: exactly those two;
  - the G5's `mkextunpack`: 20 files each, the same names, the two expected differ.
  - First written as `XFST1.MKE`. It was renamed because the ELF's archive name is changed in place, at the same length
    as `XL3S.MKE`.
- Tiger, part 0 (`XenosGPU/test/fs1-part0.sh`, dry-tested behind fakes in eight cases), 17:23:36 to 17:23:56 on the gs1
  boot of 17:08, after the lead's "ROW 170 DONE" (17:10), under gpusys's claim, **PASS 11 of 11**:
  - Tiger's `mkextunpack`: 20 files each, only XenosGPU's two differ.
  - `kextload -n -t -z` valid; the no-load link exit 0.
  - `fs-test` refused with `--property`, as the login user and as root; nothing was attached.
  - The kexts were the same before and after. The desk was released.
- `XenosGPU/test/fs1-run.sh` runs the sitting's steps: `boot`, `short`, `compare`, `kill`, `stall`, `long`, `end`. It
  was dry-tested behind fakes, each step good and seven failure cases.
- Queue row 173 (written 17:28, not staged): two restarts (into `ft1` and back into the default `l3t`); criteria P1
  to P7 in numbers; the stop rule. Names proposed to the lead: entry `ft1`, `XFT1.MKE`, and `FT1.ELF` from `L3T.ELF`.

## 2026-12-15, 16:34 to 17:00: queue row 170 on `sl1`, the surface log: 0 further surface clients; PASS

- The owner's go "I am ready, go ahead." (16:34:15, the lead's record). The lead staged `sl1` (`SL1.ELF`, `XSL1.MKE`
  `9ecca299…`); the owner's eject; SSH 16:37:33; three processors. gpusys looked under its claim (16:38:43 to 16:42:59,
  16:59:07 to 16:59:35); `gpu` ran `q3.sh` and level 2 r19 under its own claim. Raw records: `gpu-work/gpusys-row170`.
- P1 PASS:
  - Versions: XenosAccel 0.0.5d1 and XenosGPU 0.0.5. The row named XenosGPU "0.0.6d2", which was my error: the
    archive carries `XL3S.MKE`'s XenosGPU, as composed and checked.
  - The "surface log on" line was lost with the start's early lines, as usual on this default.
  - The log is shown on by "surface log: open 1, WindowServer 1602: the held surface client" and the held surface's ID
    0x1, mode 0x24 (16:53:25, level 2 on).
  - HEALTH PASS at 16:39:21 and 16:59:35: 31 runs, 0 failed, crash logs 20 both times.
- P2 PASS:
  - No panic or hang.
  - WindowServer was pid 60 through part A and 1602 through part B (only `gpu`'s GUI restarts), then 2819.
  - 0 new XenosGPU stall lines (32 from earlier boots); 3 surface log lines in all.
- P3 PASS: there was nothing to close.
- Part A, level 2 off:
  - Chess was opened, moved three times and covered twice by the owner.
  - Quake 3 (Apple's renderer, windowed) could not be moved: the game holds the pointer. It was covered with Safari.
  - **No client of any type was opened on XenosAccel before 16:53:25**: WindowServer's surface then was open number 1,
    and the number counts every `newUserClient` call (`XenosAccel.cpp:451`).
- Part B, level 2 on (Chess; Quake 3 with the App GLD r46p):
  - **No further surface client.** That line is not under the 8-line budget (`XenosAccel.cpp:428-431`).
  - Opens of other types are not shown: decision 34's 8 per-client lines were used up at 16:53:29.
  - Both program windows were empty on level 2 (Chess white; Quake 3 "No picture"). That is `gpu`'s side: nothing went
    through XenosAccel.
  - The held surface closed after 707 calls at the GUI restart (16:58:35). After level 2's removal WindowServer opened
    no surface.
- Decision rule of the row: Tiger's WindowServer does not bind an accelerator surface for a program's GL window with our
  XenosAccel as it is. The surface route waits; the smaller route of `docs/gpusys-app-present.md` stands.

## 2026-12-15, 15:57 to 16:04: a Linux driver's rules; switching the scan-out address (section 6)

- The lead's two items after decision 54, read in source, nothing saved or run: `github.com/arelyx/xenos-linux-gpu`
  at `e7a8941` (exists: a Linux kernel module plus Mesa, AI-written, unreviewed, its rules measured on one Trinity),
  libxenon `6be28d94`, our XenosGPU and the check. Section 6 of `docs/gpusys-app-present.md`.
- Their rules against ours: the kernel keeps 3, 4, 11, 12, 18, 21, 22. The check does not keep 3 (ALU constants
  in whole 16-blocks), 4 (fetch constants in whole 6-word groups; a part did not hang there, resolves went nowhere)
  or 11 (nothing under 8 x 8). Not known on `l3s`: `SQ_GPR_MANAGEMENT` (16 pixel registers after libxenon's stream).
  The kernel sets the constant split with which they saw a pixel shader's relative reads fail. Their CP-only reset
  (bit 0) recovered a stuck command processor; the outside answer's "no reset without a power cycle" is too strong.
- Scan-out: libxenon sets the address once, at the mode, inside `D1GRPH_UPDATE` 1/0; the Linux driver writes it alone
  to show a full-size GL buffer. We already flip at the blank (debug) and show the screen surface by a flip after the
  client's fence (B-01). A flip does not remove the skipped ticks (the same ring gate); a present gated on its own
  fence saves at most one tick after a batch. A full-screen program's picture needs five things (6.2).
- Proposals (g) to (k) added.

## 2026-12-15, 15:41 to 15:56: the surface log built (decision 54); archive checked by Tiger; queue row 170

- The lead's order (decision 54, step 2): a logging-only XenosAccel behind a key, off by default. Commit `575068e`
  (XenosAccel 0.0.5d1). With `XenosAccelSurfaceLog` true, a surface client opened while one is held is taken as a
  further client: any ID and mode, shapes accepted as the held one's, every other method refused, no memory, nothing
  drawn, never the held one (the query and level 2 see only the display surface). Lines "XenosAccel: surface log: open
  N, NAME PID: ..." for the open, every call (method; ID and mode; a shape's options, rectangle count, bounds) and the
  close with its calls per method; 10 a second at most (the time base, no new import), `XenosAccelSurfaceLogLines`
  in all (400 if absent); the held client's open, first ID and close too. The process name is `proc_selfname`.
- Key off: every new branch needs `_logSurfaces` (read only from the key) or flags set only by `logAs` (called only with
  it), so the path is the branch's. That branch includes decision 34's 8-line budget (`9a0b61b`), which is in no archive
  yet: against `l3s`'s `2b786aec` the old per-client lines stop after 8; nothing else differs.
- Host test (fake IOKit): test-surface 93,430 checks, test-client 6,323 checks, 0 failures; the new tests cover the
  further client, the rate, the budget and the key off. The fake `OSNumber` needed `unsigned32BitValue` since `9a0b61b`.
- G5: clean build from `git archive 575068e` in `~/osx360-build/gpusys/xal-src`, the SDK's 799 headers the same as
  `12b9fac`'s; executable `633a9d6d0deb443a008b0c8fef4f1916`, 86,476 bytes; one warning, in code that was there before.
  Imports 407 against `l3s`'s 405: `_proc_selfname` (XenosGPU, XenonFramebufferTest import it) and
  `OSNumber::metaClass` (IOGraphicsFamily, XenonAudio, XenonSMC, XenosGPU).
- Archive: `XL3S.MKE` (`e50f827d…`) with only XenosAccel replaced (`tools/host/repack_kext.py`), G5
  `~/osx360-build/gpusys/xal/candidate.mkext` `9ecca2994d4e9b98f544f175ca429fe5`, 523,712 bytes. Plist
  `32bdb9d9a407106ceb0fa8aa412e9fdc` = `XL3S`'s XenosAccel plist with CFBundleVersion 0.0.5d1,
  `XenosAccelSurfaceLog` true, `XenosAccelSurfaceLogLines` 1500; `plist-keys.py --versions`: exactly those three.
  A first form without the budget key (`bdb3d634…`) was checked at 15:52 and replaced.
- Tiger's check under gpusys's claim, 15:53:51 to 15:54:11 (`XenosAccel/test/xal-tiger-check.sh`): `mkextunpack` of
  both, 20 files each, the same names, only XenosAccel's plist and executable differ; `kextload -n -t` valid for the old
  and the new XenosAccel. Nothing loaded, `/tmp/osx360-gpusys-xal` removed, the desk released. Nothing staged.
- Name proposed to the lead (THREADS.md section 6 is the lead's): entry `sl1`, `XSL1.MKE`, `SL1.ELF`.
- Queue row 170: a sitting; Chess and Quake 3 in windows, moved and covered, level 2 off then on; criteria P1 to P3 in
  numbers, the results recorded, a decision rule, a stop rule. Not known: what WindowServer does with a window whose
  surface is refused locks and flush (it may stay empty).

## 2026-12-15, until 15:41: the reading's addition: indirect buffers, waiting without the sleep, a resolve at the window's place

- The lead's addition to decision 53 (three points from an outside answer the owner brought; each to be read in source
  first). Section 5 of `docs/gpusys-app-present.md`. Read libxenon (`drivers/xenos/xe.c`, `xe_internal.h`, `xenos.c` at
  `6be28d94`) and Xenia (`command_processor.cc`, `xenos.h`, `graphics_system.cc`, `draw_util.cc`, master), in the built-in
  browser; nothing saved. Our XenosGPU, XenonPlatform and the G5's unpacked `XL3S.MKE` (`XenonGPUInterrupt` on).
- A: libxenon submits through indirect buffers (`0xC0013F00, address, length`, `xe.c:113-114`); our check refuses them in
  client words, our kernel never emitted one. It would remove the ring copy and the 7,680 limit, not the first copy;
  against it today: the present skips its tick while the ring is busy (part 1b's 162 ms gaps).
- B: fences are a memory write polled with `IOSleep(1)`; no interrupt used. libxenon polls too (scratch write-back);
  Xenia models a VBlank source and a stream packet with a CPU mask, not the chip's registers. On `l3s` a `0x58` aimed at
  PIR 2 would be dropped by the platform. E-04 first.
- C: a resolve copies 8 x 8 blocks of one rectangle at the same place in a tiled destination; the 15 ms present and the
  pointer's re-present would overwrite a picture resolved into the shown buffer. Proposals (d) to (f) added.

## 2026-12-15, until 15:35: a reading: a program's GL picture to the screen without the processor's copy (decision 53)

- The lead's task: one page, no build, no Xbox work. `docs/gpusys-app-present.md`.
- Read Apple's IOKitUser `IOAccelSurfaceControl.c`/`.h` (`IOKitUser-388`, a later version than Tiger's, with the same 22
  functions as the 10.4u SDK's IOKit exports: `nm` on the G5) and IOGraphics-193.2's three accelerator headers (web, nothing
  saved); our XenosAccel and XenosGPU; `gpu`'s earlier reading of Tiger's binaries.
- Answer, short: a program's context cannot get a surface from XenosAccel today (one surface client, taken by
  WindowServer's display surface; mode `0x24` and ID 1 to 256 only; the query client only for the holding task). Whether
  Tiger's WindowServer would bind a surface for Quake 3's window, which shapes it would send and whether it leaves that
  area alone are not known. Recommended first: a logging-only XenosAccel (more surface clients, any mode, under a key off
  by default) with `gpu`'s reading of libGLSystem's window or surface choice.

## 2026-12-15, 14:50 to 15:08: part 1's script fixed; part 1b (queue row 168) PASS: the 1 ms step is the wait's IOSleep(1)

- The lead's message of 14:50 (decision 52). `f1f3eae`: part 1's criterion 2 by the tool's own registry read, ioreg a note.
  Row 166's state set as decision 52 says.
- `b99b5b4`: `gs1-submit --sizes LIST COUNT` (G5 `a1af15fc…`) and `gs1-part1b.sh` (`29b2d338…`); row 168 written 14:58
  with criteria and reading rules; dry run behind fakes (the good answers PASS; 4 refusals before any claim; 7 failure
  cases FAIL in their criterion and release).
- Ran 15:05:41 to 15:06:37 after gpu's release of row 167 (15:05), on the gs1 boot of 14:40:50 (stallbeacon pid 272),
  under gpusys's claim; released "gs1 still running"; nothing loaded or unloaded. Kept in `gpusys-work/gs1-part1b-run1/`.
- All 15 criteria PASS: health before and after; the tool; this boot; the property 7680; 200 of 200 at 4608, 5120,
  5632 and 6144 words, 1000 of 1000 at 4096 and at 7680, lost 0, no watchdog; 6144 words' median 3469.3 us (part 1:
  3453.5); no hang line this boot; wired 10200 / 10221; 9 kexts the same.
- Per size (submit to the wait's return, median; the submit call, median; batches whose kernel wait slept, of all;
  frames a second; the longest time without a new frame):
  - 4096: 1695.8; 1684.4; 4 of 1000; 64.6; 30.8 ms
  - 4608: 2894.8; 1874.4; 164 of 200; 54.8; 33.0 ms
  - 5120: 3080.9; 2059.0; 186 of 200; 61.1; 30.0 ms
  - 5632: 3275.1; 2257.3; 162 of 200; 43.5; 61.9 ms
  - 6144: 3469.3; 2447.1; 187 of 200; 46.7; 52.3 ms
  - 7680: 4036.7; 3012.3; 1000 of 1000; 22.0; 162.1 ms
  The kernel's wait, when it slept: 1009 to 1025 us.
- Reading (W), by the rule written before the run: holds. At every size the batches above min + 500 us are exactly
  those whose kernel wait slept (164/164, 186/186, 162/162, 187/187, 4/4; at 7680 all 1000 slept, so the min slept
  too). The submit call is 167 + 0.37 us a word, with no step (0.361 to 0.387 us a word between neighbours). The step
  is one IOSleep(1) in `waitFence` (`XenosGPU_Debug.cpp:138`): the fence is not yet done at its first look.
- Why the fence is done at the first look at 4096 words (996 of 1000) and mostly not from 4608 on (81 to 100 %,
  not rising with the size) is not known. It is the GPU's own time against the time to the first look, which this
  wait shows only to 1 ms; the kernel's split would show it.
- Reading (S): no stall line in any window (L, C, T), so by the rule not shown. Under the same back-to-back load
  the frames differ: 64.6 a second and at most 30.8 ms without a new frame at 4096 words, 22.0 and 162.1 ms at 7680.
  This boot's stall lines are still part 1's two, so gpu's row 167 (14:58 to 15:04) left none.
- The present timer and submissions share one work loop (`XenosGPU.cpp:164` to `194`): a tick that comes during a
  submission runs right after it, just after the kick; if the batch is not done then, the tick is busy and its present
  skipped (`XenosGPU.cpp:428`). The code bounds a standstill only by the hang rule (the read pointer still for 2 s).
- The results went to the lead in one message, between 15:07:54 and 15:08:28 (`date` before and after).

## 2026-12-15, 14:42 to 14:50: part 1 of queue row 166 on gs1: FAIL by its criteria (no hang, nothing lost)

- State: `gs1` (`XGS1.MKE` `8721af6e…`), the eject start of 14:40:50 (the owner's "Go" 14:36:32, the lead's record),
  three processors, stallbeacon running (pid 272; decision 51). The boot before: `l3t`, 13:28:23.
- Ran `gs1-part1.sh --run` (`9a8baf25…`, committed as run in `44f9160`) from a frozen copy, under gpusys's claim,
  14:43:42 to 14:45:01. Released "gs1 still running"; nothing loaded or unloaded (9 project kexts before = after);
  the tool's folder removed. Kept in `gpusys-work/gs1-part1-run1/` (not committed).
- 1/11 health with the GPU suite: PASS before and after. 0 the tool `7ba5605a…`: PASS.
- 2a ioreg: FAIL by its letter. `ioreg -c XenosGPU -l` exit 1, 137 lines, in three tries 10 s apart: it stops at
  `options <class IODTNVRAM>` with "can't obtain properties" before XenosGPU. gs1-submit's own registry read gives
  `XenosGPUSubmitWords = 7680`: the property is there. The same stop was recorded by `gpu` on `l2b` on 12-13 19:26.
- 2b and 3 (the kept start lines, the limit's start line): not shown. No "again at frame 50" line is in `system.log`
  for any of today's boots (08:17, 13:28, 14:41); `sudo dmesg` (a look, 14:46) held 33 lines, only stall dumps.
- 4 PASS (1000 of 1000 accepted and completed within 100 ms at 1, 4096, 4097, 6144 and 7680 words; Status lost 0);
  5 PASS (7681 refused, `0xe00002c2`); 5b PASS (one refusal line, reason 2 at word 7000); 6 PASS (38.9 frames/s).
- 7 FAIL: median 4030.6 us for 7680 NOP words, against at most 2 x 1684.9 us. Medians 165.2 / 1684.9 / 1683.9 /
  3453.5 / 4030.6 us at 1 / 4096 / 4097 / 6144 / 7680 words: about 0.37 us a word below 4097 and from 6144 to 7680,
  and a step of about 1.0 ms between them. Cause not known; the same timing at 4608, 5120 and 5632 words, and the
  kernel path's own time split (copy, check, ring, GPU), would show it.
- 12: 6 of 6 rounds PASS (200 of 200 GPUWrite+fence pairs, busy answers 0, slots 200 of 200, pixels 9 of 9, lost 0).
  12b FAIL: 0 room waits, so the full ring was not reached and the room wait not exercised; no overwrite seen.
- 8: 0 GPU hang lines since 03:15. 2 stall lines, both under the tests (14:44:41 and 14:44:47), none on the 08:17
  and 13:28 boots: FAIL by the letter. A stall line is a log line only (`XenosGPU.cpp:439`: the present timer found
  the ring busy 10 ticks running); no reset follows. Whether `l3s` writes them under the same load is not known.
- 9: wired pages 10575 before, 10583 after.
- Script mistakes found by the run: Tiger's `date` has no `-j` (the time stamps were empty, so 8 passed wrongly and
  2b had no groups); 4-7 and 12 read the other tool's PASS line. Fixed in `2886c98` (awk; tested with the G5's awk
  and behind the fakes in three cases).
- The results went to the lead in one message, between 14:46:53 and 14:49:51 (`date` before and after).

## 2026-12-15, 13:13 to 13:22: part 1's run script; the client half (the lead's message of 13:13)

- Paused from 10:45 to 13:13 (the lead: the account's usage).
- `88a2f6e`: `XenosGPU/test/gs1-part1.sh` (`931fa538…`), part 1 of queue row 166, under gpusys's claim. It loads
  nothing and ends with the health check (with the GPU suite).
  - The log parsing was tested on the G5 with a made-up `system.log`.
  - The dry run behind a fake ssh, desk and health check: the good answers PASS; six failure cases FAIL in the right
    criterion and release; a quiet claim or a held desk stops it with no ssh call.
  - About 5 minutes; at most about 20 (the watchdogs). The Xbox's times are not known yet.
- `ab3fae6`: the client half.
  - `xenos_open` reads `XenosGPUSubmitWords`; `xenos_submit_words()` gives 4,096 to 7,680.
  - `xenos_submit` refuses above it before the kernel.
  - `gs1-submit.c`'s criterion 5 now calls the kernel's method directly. Row 166 keeps the binary `7ba5605a…` from
    `86c7414`.
  - `test-client-words` on the G5: 18 checks PASS with gcc 4.0.1 (10.4 SDK) and gcc 4.2.1.
- The lead asked whether anything in gs1 speaks against running on it for hours. Told the lead: nothing known.
  - The room wait is only in the debug client's paths, and logs at most 10 lines.
  - The kept start line is one more of 12.
  - The copy buffer is allocated once at the start, 14 KiB more wired.
  - But gs1 has run 0 minutes on the Xbox; it rests on part 1.

## 2026-12-15, 10:44 to 10:45: part 0 of queue row 166 PASS (the lead's slot: "go now if the desk is free")

- Ran on `l3s`, the boot of 12-15 08:17:13, with stallbeacon running in probe mode (pid 3624; decision 51; seen by a
  look after `desk.sh status` read free). It was named at the desk in a note.
- Ran `gs1-part0.sh --run` (`19bdf761…`) from a frozen copy, under gpusys's claim, 10:44:34 to 10:44:46. Released;
  nothing loaded or unloaded; `/tmp/osx360-gpusys-gs1check` removed.
- 0.1 to 0.7 all ok:
  - the copies by MD5; the stick's `XL3S.MKE` is the default's;
  - 20 files each, only XenosGPU's executable and plist differ;
  - `kextload -n -t -z`: valid;
  - the no-load link: exit 0, a symbol file of 258,576 bytes;
  - personality keys SAME;
  - `gs1-submit` refuses in all three modes (exit 2);
  - the project's 9 loaded kexts are the same before and after.
- **A weakness found:** `ioreg -r -c XenosGPU -l -d 1` printed Tiger's usage text (Tiger's `ioreg` has no `-r` and no
  `-d`), so 0.6's ioreg half counted nothing. 0.6 rests on `gs1-submit --property`, which read the registry itself:
  XenosGPU present, `XenosGPUSubmitWords` absent. Part 1's script uses `ioreg -c XenosGPU -l`.

## 2026-12-15, 10:32 to 10:43: the lead's three conditions for the room wait; branch `gpusys/a1-submit-words`

- Condition 1 (the room wait a commit of its own). `gpusys/gs1` is pushed and is not rewritten. The new branch
  `gpusys/a1-submit-words` from `28eff66` has:
  - `e3ee005` A1 without the room wait (host: test-submit-limit 20 checks PASS);
  - `9e19eea` the room wait, with a log line for the first 10 waits ("XenosGPU: ring room: wait N: P polls of 10 us
    for W words, room came" or "no room, busy"); test-submit-limit 25 checks PASS;
  - `86c7414` the tool with `--fences`, `gs1-batch.h`, `test-gs1-batch.c` and `gs1-part0.sh`;
  - then this log and the E3 rule.
  Against `gpusys/gs1`'s kernel the only difference is that log line (`XenosGPU_Ring.cpp`).
- Condition 2 (callers of the three debug paths, read at `82bced8`):
  - Only `tools/gpu/xenos-gpu.c` calls them, by hand; no script calls them.
    - `fence [N]` waits up to 1 s for each fence before the next; on an error it prints the code and exits 1.
    - `mem test` does a GPU write, a fence and a wait per step; an error counts as a FAIL of that step. Its two
      refused writes outside the heap never reach the ring.
    - `hang confirm` runs alone; on an error it prints and exits 1.
  - Each keeps at most 6 of its own words in the ring and waits for them. Behind 4,096 words 3,719 are free, behind
    7,680 words 135, so none can get `kIOReturnBusy` in today's use. None retries.
  - The health check's GPU suite (`xenos-test status` and `run all`, `xenos-gpu mem stats`) uses the GPU client and the
    debug Statistics only.
- Condition 3: `gs1-submit --fences` (root).
  - Per round: a 7,680-word batch of 34 fills of a 1920 x 1080 surface, then at once 200 debug GPU writes, each
    followed by a fence.
  - Pass: every pair accepted (a busy answer is tried again and counted), the fences increasing, all slots written, the
    surface in the round's last colour, lost 0.
  - The row says how an overwrite would show. Row 166 gets criteria 11 (the health GPU suite before and after) and 12
    (the ring test, with at least one "room came" line, or "not reached").
- `test-gs1-batch`: 6 checks PASS, on this computer and on the G5. The batch is 34 fills of 222 words and 132 NOPs; the
  check accepts it with the two allocations and refuses it without the surface.
- G5, load 1.00 at 10:36, from clean:
  - XenosGPU `1a9afae3892d9d6df0f184266ef4e36b`, 324,492 bytes, no warnings;
  - G1: 418 imports, the same as `XL3S.MKE`'s (IOLog was already imported).
  - The tool is `7ba5605ad321789e28e1dc8d737a8f57`, with warnings only in `libxenos/xenos_state.c`. On the G5 it
    refuses in all three modes (exit 2).
- `XGS1.MKE` `8721af6e66d8f89929d689a9f8e3ac17`, 493,792 bytes, G5 `~/osx360-build/gpusys/gs1/`:
  - nine kexts byte-identical; XenosGPU's executable and plist (0.0.6d2, `0aef149c…`) replaced;
  - `plist-keys.py`: SAME;
  - the G5's `mkextunpack`: 2 of 20 files differ, the two expected.
  - The earlier archive `12906cb1…` is kept there as `XGS1-a.MKE`, not for staging.
- `gs1-part0.sh` (`19bdf761…`) was dry-run behind a fake ssh and desk:
  - the good answers: PASS, 10 ssh calls, no -n;
  - without the `--fences` refusal: FAIL 0.6, released;
  - a quiet claim: no ssh call, no claim.
- Queue row 166 is revised (10:42). No Xbox look in this block; nothing staged or run.

## 2026-12-15, 10:15 to 10:31: gs1 (A1) built, archive XGS1.MKE, part 0 ready (decision 50; the lead's message, read at 10:15)

- Branch `gpusys/gs1` from `82bced8`; `origin/gpu/xenos-driver` (`8cc2dd2`) has the same kernel files. Worktree
  `worktrees/drivers-gpusys-gs1`. Commits:
  - `28eff66` **shared:** `XenosCommandCheck.[ch]`: `kXenosCheckLimitWords` = 7,680, the check refuses above it;
    `kXenosCheckMaxWords` stays 4,096 (the floor).
  - `2de9345` XenosGPU:
    - the display state's ring words counted at the start;
    - the limit from `XenosSubmitLimit.h` (7,680 with 165 words);
    - a 30 KiB copy buffer;
    - the property `XenosGPUSubmitWords` and a kept start line;
    - a check of each submission's ring words;
    - a room wait in the debug client's Fence, GPU write and hang test.
  - `537b732` the tool `gs1-submit` and `gs1-part0.sh`.
- Found in the code, not in the proposal: the debug client (root) appends to the ring without a drain: Fence 3 words,
  GPU write 3, hang test 7. Behind a 7,680-word submission only 135 ring words stay free (3,719 behind 4,096). Fixed by
  the room wait. Told the lead in one line before 10:21 (the G5's clock at the next build).
- `gpu`'s `tools/gpu/test-command-check.c:100-101` must ask for `kXenosCheckLimitWords + 1`. Measured on the host:
  - as it is: 175 ok, 1 FAIL;
  - with that line: 176 ok, as the base.
  The line goes to `gpu` through the lead.
- Host:
  - H1 and H2 PASS (25 checks): 7,681 refused before reading; the limit fits from all 8,192 starts with 165 to 600
    display words.
  - H3: 165 words.
- G5 (`~/osx360-build/gpusys`, load 1.0 to 1.4):
  - The base `82bced8` builds to `d4c6b686…`, `XL3S.MKE`'s own XenosGPU.
  - gs1 builds to `8dad1ed6…`, without warnings.
  - G1: 418 imports, the same as the default's XenosGPU.
  - G2 PASS with gcc 4.0.1 and 4.2.1.
  - G3: time per word at 7,680 against 4,096 words 0.93 (NOPs) and 1.00 (register writes, 64 ns a word).
- `XGS1.MKE` `12906cb1ca1f8a552fb17a23415c97fb`, G5 `~/osx360-build/gpusys/gs1/`, composed with
  `tools/host/mkext_edit.py`:
  - nine kexts byte-identical; XenosGPU's executable and plist (CFBundleVersion 0.0.6d1) replaced;
  - `plist-keys.py`: SAME;
  - the G5's `mkextunpack`: 2 of 20 files differ, the two expected.
- `gs1-submit` (`1ab72527…`) refuses without the property (on the G5: exit 2).
- `gs1-part0.sh` was dry-run behind a fake ssh and desk in seven cases. Queue row 166 is written: part 0, part 1 (the
  sitting) and part 2 (the way back), with criteria.
- **A slip, 10:23:** one `ssh xbox true` was sent from a command that listed the archive's versions on the G5, without
  `desk.sh status` first. It ran nothing else. The desk had been free since platform's release of 10:20 (quiet=no); read
  at 10:24.
- Nothing staged, nothing run on the Xbox otherwise.

## 2026-12-15, 10:09 to 10:14: task 2 revised on the lead's message (gpu's answers, the boundary)

- `docs/gpusys-larger-submission.md`, revised:
  - the limit near 7,800 against 7,680: the ring allows 7,815, which is 135 words (1.8 %) more and leaves no room
    for the kernel's own words to grow, so 7,680 stays the proposal;
  - what a larger ring would take: a ring constant of XenosGPU's own, because the shared `kXenosRingbufferLength` is
    also `XenonCoreGraphics`'s ring size; `RB_CNTL`'s BUFSZ 13 or 14; the reserved 64 KiB laid out again (8 or 24
    pages of the heap); a size never run on this console, and the failure would be soft (a boot without the GPU);
  - how the plug-in learns the limit: the rule "4,096 is the floor, more only when the kernel says so at run time";
    the property read once in `xenos_open`, with 4,096 when it is absent; the matrix of old and new kernels and
    plug-ins; a "Limits" method as the other way;
  - gpu's answers: no whole-band counts exist, and band D is off gpu's plan.
- `docs/gpusys-interface.md`, section 12: gpu's answers recorded. Read by gpusys: the desktop GLD's 2D path loads only
  its pixel shader for textured draws, so the first such draw in a batch uses the vertex shader and `SQ_PROGRAM_CNTL`
  of the kernel's display state. A change of those shaders in the kernel would break the desktop (E3, inferred).
- Seen in `coordination/decisions.md`: decision 50 (10:09) says "A1 is built now by `gpusys`". The lead's message says
  "build nothing in the kernel before my word". Nothing built; asked the lead which stands.

## 2026-12-15, 10:03 to 10:08: task 2, a larger submission (proposal only)

- `docs/gpusys-larger-submission.md`: what depends on the 4,096 words, what a Quake 3 band needs by row 161's logs (the
  fullest strip at most 4,095 words; four bands refused at 4,101 to 4,109, lower bounds only), ways A1, A2, B, C, D
  and a larger ring with their risks, the host and G5 tests, the archive by the composition rule and decision 34
  (`XGS1.MKE`, `GS1.ELF`, entry `gs1` proposed for the lead to reserve), and a draft queue row with numbers.
- Proposed: A1, the kernel takes up to 7,680 words in the present 32 KiB ring and publishes `XenosGPUSubmitWords`.
  4,096 stays the size every program may count on, so no program changes until `gpu` chooses A2.
- Nothing built, staged or run. At that time A1's files were `gpu`'s.

## 2026-12-15, until 10:03: task 1, the interface written down

- Branch `gpusys/interface` from `gpu/xenos-driver` at `82bced8`. Nothing built, run, loaded or staged; no look at the
  Xbox.
- `docs/gpusys-interface.md`: every way the GL plug-in and the tools reach `XenosGPU` and `XenosAccel`: the client
  types and methods, memory types, one submission step by step with its ring words, where the limit of 4,096 words is
  set and checked, the command checker, GPU memory and its cost, what the kernel does on its own, and "Entangled" (E1
  to E11) with five open questions for `gpu`. Every line cited was checked against `82bced8` before the commit.
- Found on the way:
  1. A submission adds 376 ring words of its own (196 before, 180 after, 165 of them the present's display state),
     counted from `XenosGPU_Submit.cpp:170-192` and `XenosGPU_Ring.cpp:373-492`. The ring holds 8,192 words and is
     drained before every submission.
  2. EDRAM keeps nothing between two submissions (the 15 ms present draws over it), so `gpu`'s planned split of a band
     over two submissions needs the kernel (E4).
  3. A third driver on the plug-in's path: `XenonFramebufferTest`'s window client, used by the display GLD.
  4. After any refused batch, a later plain bad argument is reported as that old refusal (E6, inferred).
  5. The limit is one constant in a kernel header, copied as literals in libxenos, the desktop GLD and six tools, and
     no program can ask the kernel for it (E1).
- `gpu/xenos-driver` moved on meanwhile (`3276e92`: GLD r46i and the plan log); no kernel file changed.

## Next step

Main is `90a9960f` (0.0.6d15 merged on the owner's "Yes, merge it", 08:12:50 on 12-29).

1. **Row 280 (dc2):** step 1 PASSED 09:27, step 4 PASSED 09:41 (median 210.1, maximum 258.4 ms). The boot one by
   one and the night are rows still to write, on the lead's word.
2. **Rows 281, 288, 293 (dm1)** done: 281 fast (median 33.4), 288 with the logger and 293 without it slow (18.9, 17.4):
   not the logger. Open: what made row 281 fast (the boot's first reading, no full-screen session yet, right after
   firmware's hold); a fresh-boot reading would show it, on the lead's word.
3. **Row 311 done:** the night's 480 minutes on dc2, PASS recomputed under LC_ALL=C (the script's own N3 FAIL only by
   the locale's comma). Every new host kit: `LC_ALL=C` at its top and one dry run with this computer's own locale.
4. **Decision 119's open point** (dc1's keys against st1's, five readings with st1's keys) is the owner's choice.
5. **Waiting for the lead:** gpusys/pp2-scripts `7477337` (the pp2 script fixes).
6. **Row 313 (the overlap test, decision 135), on pb3's XenonPlatform (decision 138):** the owner at the console;
   arm A (`d15`) on a pb3 boot after row 315; arms B and C on `XFP0.MKE` and `XFP1.MKE` (gpu-work/gpusys-fi2; Tiger's
   check PASS at 04:59 on 12-30) after the lead's staging; XFI0 and XFI1 are not staged. Runner:
   gpu-work/gpusys-ov1-frozen3 (11b232b7).
   Arm A ran on 12-30 09:04 on pb3: no stop, V3 not reached (flips in B's window under 90 %). Before any
   further arm: the record's `head -12` fixed and a way to reach 90 %, on the lead's word.
6a. **Row 315's program** is on the Xbox: `~/osx360-gpusys/hold/fs-test` (6e28459e); platform runs it as
   `sudo osx360-gpusys/hold/fs-test hold 20` in its sitting.
7. **Open, not started:** the per-submit map (K6); the full-screen refusal line's end mark during the way back (log only); K9 (the zeroing window, on the lead's word); the fence number's wrap at 2^32; the lead's
   piece of 18:46 on 12-27 (a row for a night on fo11's keys); for any repeat of row 170, a count of clients by type
   or a larger `XenosAccelLogLines`.
