# Queue row 143 (B1): scalarbench on the Xbox, 2026-12-14

The owner's question (about 20:1x): can three Xenon cores above 3 GHz keep up with a G5 Dual? The G5 here is one
dual-core 970MP at 2.0 GHz (PowerMac11,2), so "a G5 Dual" is answered for that machine. **Answer (scalar code): one
Xenon core does 0.51 of one G5 core's work, three Xenon cores 0.78 of two G5 cores' (geometric means of nine tests;
the G5's part ran 2026-12-15 02:15, below).**

**Ran 21:54:13 to 21:55:52 by `date` (the program 84 s): PASS**, under altivec's claim from 21:50:53 to 21:55:59.
Base: the default `l3s`, the boot of 21:11:22 (a cache boot, BootXCacheHits 0x000000c3), three processors (PIR 0, 2, 4),
`hw.ncpu` 3, `hw.cpufrequency` 3200000000, `hw.vectorunit` 0. User space only, nothing loaded. The lead's stall watch ran
alongside: two python processes (a 64 KiB fsync and a ps look every 5 s), 0.0 to 0.3 % CPU in the looks.
Binary: `scalarbench` `f090f50303379e2cd95c6c5dd8cecb29` (G5 build, ppc, -mcpu=G3, 10.4u SDK, 0 AltiVec words).

## The criteria

| | Criterion | Result |
|---|---|---|
| 1 | No Quake, Chess or screen saver; the top 7 without kernel_task at most 10 %; free + inactive pages at least 28,800 | PASS: none running (the saver ended 21:54:08, below); other processes 0.7 %; 43,047 pages |
| 2 | md5 there `f090f503`; rc=0 in at most 240 s; every thread and repetition the same checksum | PASS: md5 matched; rc=0 in 84 s; "checksums agree" |
| 3 | The six integer and memory checksums equal the G5's; the three floating-point ones reported | PASS: all nine equal the G5's (`g5-checksums.tsv`), the floating-point ones too |
| 4 | `/tmp/av-sb` removed, crash logs unchanged, HEALTH PASS, the row at most 5 minutes | PASS except the time: removed; 20 and 20; HEALTH PASS 21:55:52; the run 1 min 39 s, but the claim was held 5 min 6 s (the guard was fixed while holding the desk, below) |

## Two stops before the run (`xbox/try1`, `xbox/try2`)

- 21:50:59, try 1: the guard stopped at "other processes use 30.6 % CPU". That was the look's own connection: Tiger's
  root `sshd` at 29.7 % (0.20 s of key exchange in a process under a second old). Tiger's `ps` also has no keyword
  `comm`, so the names were missing. The dry run had not caught it: its fake state was a listing in a made-up layout,
  not Tiger's. Fixed in `bench-run.sh`: the state command prints `self SHELL SSHD SSHD-PARENT`; those, and the `ps`
  itself, are not counted; the listing is `ps -axo pid,pcpu,ucomm`. `bench-dry.sh` now uses Tiger's real layout with
  the look's own `sshd` at 32.6 %; all six dry cases as expected (b1 other 4.2 %, b5 stopped at 26.2 %). The G5 mode
  had the same flaw (its own `sshd` at about 20 %) and is fixed the same way.
- 21:53:20, try 2: the screen saver had started (the owner away). It was ended at 21:54:08 by `gpu`'s `saver-wake`
  (`310a660e`, the binary queue row 133 passed: the pointer 50 pixels aside and back, no click, no kill), copied to
  `/tmp/av-sw` and removed after; the saver was gone within 1 s (`xbox/wake.txt`).

## The Xbox's numbers (best of 3, milliseconds; each thread does the one thread's work)

| Test | 1 thread | 3 threads | scaling (3 x t1 / t3) |
|---|---:|---:|---:|
| int-alu | 1247.0 | 1254.5 | 2.98 |
| int-crc | 701.1 | 705.8 | 2.98 |
| int-sort | 1123.3 | 1183.0 | 2.85 |
| fp-mm | 1995.0 | 2071.4 | 2.89 |
| fp-xform | 1681.6 | 1695.4 | 2.98 |
| fp-mandel | 3671.0 | 3703.9 | 2.97 |
| mem-read | 1529.2 | 1597.8 | 2.87 |
| mem-write | 548.4 | 782.3 | 2.10 |
| mem-chase | 631.5 | 867.4 | 2.18 |

The spread of the three repetitions: one thread at most 0.8 %; three threads at most 11 % (int-alu's third
repetition, 1392.1 against 1254.5). Three cores scale almost fully on computing (2.85 to 2.98); writes to memory and
the dependent chase scale 2.10 and 2.18 (the shared L2 and the memory path).

## The G5 (2026-12-15 02:15:08 to 02:15:48 by `date`)

The G5: PowerMac11,2, one dual-core 970MP at 2.0 GHz, `hw.ncpu` 2, Leopard 10.5.8 (9L31a); the same binary,
`bench-run.sh g5`: two threads, three repetitions, 39.5 s. Checksums agree, and all nine equal the Xbox's.

- **The criterion was revised before the run** (queue row 143, 2026-12-15 01:57). The first two waiters (20:38 to
  01:55, 240 looks) found no idle G5. A Carbon Copy Cloner backup's `rsync` ran until 00:42 and gpu's `test-raster`
  until 01:00. Since 01:12 the only process above 5 % was Carbon Copy Cloner's app: the owner's, open since 20:02, a
  steady 2 s of CPU every 20 s with its disk image mounted. It was not quit.
  - The revised criterion: the 1-minute load at most 0.30, and nothing above 5 % except that app at no more than 10 %,
    on two looks a minute apart.
  - The rest of what the looks showed is the look's own work: DirectoryService at about 28 % in every second look,
    0.12 s after a login and nothing after; `update`, the 30-second disk flush (0.13 s per 20 s), in bursts.
- At the start: load 0.06 and the app at 6.3 %. Its cost is at most about 10 % of one of the two cores. The G5's own
  two-thread scaling on computing is 1.88 to 1.93 (2.00 would be perfect). So the G5's two-core numbers may be up to
  about 5 % slow, and "three against two" up to about 5 % too kind to the Xbox.
- The repetitions spread at most 6.6 % (fp-mm, two threads).
- `g5-checksums.tsv` (2026-12-14 21:56, one thread, one repetition, `nice 10`, under the backup) was only for
  criterion 3. Its times are not a measurement; they are 4 to 9 % slower than these.

## One Xbox core against one G5 core, three against two (`compare.md`)

Each value is the work done per time: above 1 the Xbox is faster. "Three against two": each of the Xbox's three
threads and each of the G5's two did the one thread's work.

| Test | G5 1 core ms | Xbox 1 core ms | Xbox core / G5 core | G5 2 cores ms | Xbox 3 cores ms | Xbox 3 / G5 2 |
|---|---:|---:|---:|---:|---:|---:|
| int-alu | 522.2 | 1247.0 | 0.42 | 554.9 | 1254.5 | 0.66 |
| int-crc | 727.6 | 701.1 | 1.04 | 755.5 | 705.8 | 1.61 |
| int-sort | 484.0 | 1123.3 | 0.43 | 507.6 | 1183.0 | 0.64 |
| fp-mm | 621.8 | 1995.0 | 0.31 | 649.1 | 2071.4 | 0.47 |
| fp-xform | 940.3 | 1681.6 | 0.56 | 996.7 | 1695.4 | 0.88 |
| fp-mandel | 1430.7 | 3671.0 | 0.39 | 1508.4 | 3703.9 | 0.61 |
| mem-read | 341.0 | 1529.2 | 0.22 | 524.8 | 1597.8 | 0.49 |
| mem-write | 557.2 | 548.4 | 1.02 | 684.5 | 782.3 | 1.31 |
| mem-chase | 506.0 | 631.5 | 0.80 | 556.6 | 867.4 | 0.96 |

Geometric means:

| Group | One core against one | Three cores against two |
|---|---:|---:|
| Integer | 0.57 | 0.88 |
| Floating point | 0.41 | 0.63 |
| Memory | 0.57 | 0.85 |
| **All nine** | **0.51** | **0.78** |

**For the owner's question:** in scalar code, one Xenon core at 3.2 GHz does about half the work of one 970MP core at
2.0 GHz (0.51; from 0.22 for streaming memory reads to 1.04 for CRC-32). Three Xenon cores together do about three
quarters of what the two G5 cores do (0.78; from 0.47 for the double-precision matrix product to 1.61 for CRC-32).

Not covered by this test:
- AltiVec. The G5 has it and the Xbox's default reports none, so code that uses it on the G5 (vImage, CoreGraphics'
  vector routines) widens the gap.
- The compiler's scheduling. The binary is `-mcpu=G3` code; GCC 4.0 has no scheduling model for an in-order core
  like the Xenon, which may lose more to that than the out-of-order 970 does (not measured).
- The operating system. Leopard on the G5 and Tiger on the Xbox; the timed parts make no system call.

Not judged: `hw.availcpu` and `kern.osrelease` read "-" in the program's I lines on Tiger (`before.txt` has
`hw.availcpu = 3`).
