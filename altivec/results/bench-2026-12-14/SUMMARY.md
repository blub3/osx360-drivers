# Queue row 143 (B1): scalarbench on the Xbox, 2026-12-14

The owner's question (about 20:1x): can three Xenon cores above 3 GHz keep up with a G5 Dual? The G5 here is one
dual-core 970MP at 2.0 GHz (PowerMac11,2), so "a G5 Dual" is answered for that machine.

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

## The G5

`g5-checksums.tsv`: one thread, one repetition, `nice 10`, at 21:56:20 with a Carbon Copy Cloner backup running
(load 0.46): only for the checksums of criterion 3. **Its times are not a measurement** (the G5 part's own criteria:
load at most 0.30, no process above 5 %). The G5 part (`bench-run.sh g5`, two threads, three repetitions) is still
owed; a waiter starts it when the G5 is idle twice in a row. The two ratios the owner asked for (one Xbox core
against one G5 core, three against two) come from `bench-compare.py g5/out.tsv xbox/out.tsv` then.

Not judged: `hw.availcpu` and `kern.osrelease` read "-" in the program's I lines on Tiger (`before.txt` has
`hw.availcpu = 3`).
