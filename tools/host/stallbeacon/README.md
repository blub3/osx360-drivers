# stallbeacon: evidence that leaves the Xbox when its disk path stops

`platform` thread, 2026-12-15. Background: `docs/platform-stall-2026-12-14.md` (the stall of
2026-12-14: the kernel alive, nothing reaching the disk, new logins dead, and no record of why).

A user-space program on the Xbox sends one line of state every few seconds to this computer over
UDP; a receiver here writes the lines down and names what went wrong when they change or stop.
Nothing in that path needs the Xbox's disk, a login or `syslogd`.

| File | What |
| --- | --- |
| `stallbeacon.c` | the sender (Mac OS X 10.4, PowerPC; on Linux it builds with a fake machine for the tests) |
| `stall-recv.py` | the receiver: `beacon.log`, `kernel.log`, `alerts.log`, `status.txt` in a folder |
| `stall-beacon.sh` | start, stop, status, hold, resume, pause, cont, summary; `--dry`; refuses without the desk's claim |
| `console-test.sh` | the first run on the Xbox with its criteria C1 to C9 (the queue row) |
| `test-host.sh` | 37 host tests: no Xbox, no G5 |

## How it stays alive when the disk does not

- **Three threads.** The *heartbeat* sends the line. It calls only `mach_wait_until`,
  `host_statistics`, `gettimeofday` and `sendto` (`sendto` takes no kernel funnel in xnu-792, by
  `syscalls.master`; the others are Mach calls), and a mutex that is only ever held for a copy. It
  formats with its own code, allocates nothing, opens nothing. The *sampler*
  does everything that can block (process list, I/O registry, `stat`, `/dev/kmem`) and says in a
  shared word which step it is in. The *probe* writes 4 KiB and calls `fsync`. If the sampler or
  the probe never comes back, the heartbeat goes on and reports for how long they have been
  inside which call: that is the evidence.
- **Its memory is locked** (`mlock` of its own code and data and of the pages of the library
  routines the heartbeat calls), so it does not need a page from the disk. The START line says how
  many regions were locked and how many failed.
- **UDP, no connection, no name lookup, a socket that never blocks.** A lost datagram shows as a
  gap in the numbers; the receiver counts it.
- **Nothing is installed.** One file in `~/osx360-platform/stallbeacon/`, a pid file, a probe file
  and an error file in `/tmp`, all removed by `stop`. It does not start at a boot. Whether it
  should (a start item, a persistent change) is the owner's decision and is not built.

## The line

```
SB1 n=7 t=1797321273.606 up=35 late=0 vm=22000/19500/19000/9000 pg=1004/0 ct=1500/71
    sm=8:0.4:idle:0.4 fs=5:0.9:3.1:0.0 ff=1:5.0:21.3:0.0 pe=0 se=0 hold=0 |
    load=0.12,0.20,0.15 sw=6/64 pc=500/20,500/31,500/20 np=58 mp=4322 z=0 u=0 us=0 nr=0 kt=65/7
    un=- dk=3476757/2191292/0/0/3824842/3125726 log=181223 ki=5310/2015,0/2001,0/2003
```

Left of the bar is the heartbeat's own part, right of it the sampler's last finished scan.

| Field | Meaning | Why it is there (hypothesis of the analysis) |
| --- | --- | --- |
| `n`, `t`, `up`, `late` | number, the Xbox's clock, seconds running, ms the tick woke late | lost lines; the clock offset; a stopped processor shows as lateness |
| `vm`, `pg` | free/active/inactive/wired pages; pageins/pageouts | H4, memory |
| `ct` | clock ticks of all processors since the last line: total/busy | fewer than processors x 100 x period: a processor stands (H2a) |
| `sm` | scans finished : age of the last : the sampler's step : time in it | a step that does not end names the kernel service that blocks (H2) |
| `fs`, `ff` | `fsync` and `F_FULLFSYNC`: count : last duration ms : age : in flight for s | the write path itself (H1 against H2): a plain `fsync` pushes data, the full one also writes the journal and flushes the drive |
| `pe`, `se`, `hold` | the probe's last errno, send errors, on hold | |
| `load`, `sw` | load averages; swap used/total MB | H4 |
| `pc` | per processor: ticks total/busy between two scans | which processor stands |
| `np`, `mp`, `z` | processes, highest pid, zombies | whether new processes still start |
| `u`, `us`, `un`, `kt`, `nr` | processes with a thread in an uninterruptible wait; the same in two scans running; their names (`!` = both scans); kernel threads all/waiting so; processes that could not be read | who stands, and on what kind of wait: `update`, `syslogd`, launchd (H2, H3) |
| `dk` | the root disk's block driver: reads/writes completed, errors, retries, ms in reads/writes | H1: the write count stands while a write is in flight |
| `log` | size of `system.log` | H3: `syslogd` silent while the rest lives |
| `ki` | per processor: external interrupts/decrementer interrupts (from `/dev/kmem`) | H1a: the interrupt rate of processor 0 falls to the network's when the USB controller's interrupts stop |

Besides the lines: `SB1 START` (the settings and facts of the run), `SB1 NOTE` (the disk found,
what `/dev/kmem` gave), `SB1 K k=N text` (**new lines of the kernel's message ring**, read from
`/dev/kmem` as Tiger's `dmesg` does: on 2026-12-14 these were lost with the power cycle, and a USB
or journal error would have been among them) and `SB1 END`.

With `--note-cmd` (`NOTE_CMD` for `stall-beacon.sh`) the receiver hands each alarm once to a command, for
example `bash coordination/xbox/desk.sh note platform`: a silence with the first ping's answer, every other
alarm at its BEGIN, the same condition again only after 30 minutes (`--note-gap`). The receiver's alarms
(`stall-recv.py`, top of the file): SILENT with its own ping ("silent, ping
answers" is the picture of 2026-12-14), LOST, LATE, SAMPLER, FSYNC, FULLFSYNC, SLOWFSYNC, TICKS,
PROCESSORn, UWAIT, DISKERR, WSTOP, MEMORY, PROBE. It writes no address of either machine to a file
and replaces anything shaped like a hardware address in a kernel line.

## Cost

Measured on the G5 (Leopard 10.5.8, the real program, 2026-12-15 09:08 to 09:23): a line every
second for 900 s with `fsync` every 5 s and the full one every 20 s took 2.60 s of processor
(0.29 % of one processor; at the default period of 5 s a fifth of that), memory 1,436 to 1,440 KiB,
3 threads, 20 ports and 32 regions at both ends; 900 of 900 lines arrived over the network, none
late; the slowest `fsync` 3.8 ms, the slowest full one 13.6 ms. The Xbox's number is criterion C7.

## Two modes: with the probe, and passive

- **With the probe (`PROBE=on`, the default):** the probe thread writes 4 KiB every 10 s and asks for a full
  flush every 60 s. It measures the write path itself, and it keeps the disk from ever being idle for more than
  10 s, as the lead's watch does every 5 s: a cause that needs an idle disk cannot appear under either.
- **Passive (`PROBE=off`):** no probe thread, no probe file. After its start the program writes nothing to any
  disk and opens no file: the line then shows `fs=off ff=off`, and the disk is watched only from outside (the
  block driver's counters, processes in an uninterruptible wait, the size of `system.log` by `stat`, which reads
  no block while `syslogd` holds the file open). What it wrote at the start: its pid file (one line in `/tmp`).

Which mode a night runs in decides what that night can show, so nights of both kinds are needed. `hold` (with the
probe) stops probe and scans for a while as the line goes on; `FSYNC` and `FULL` set the periods.

## What runs as root, and what it touches

One process, `stallbeacon`, started by `sudo` from the control script. Root is needed for two things only:
`task_for_pid` on other processes (their threads' wait states, as `ps` and `top` read them) and opening
`/dev/kmem` **read-only** (the kernel's message ring and the per-processor interrupt counts, as Tiger's `dmesg`
and this project's counter scripts read it). It writes to no kernel memory, loads nothing, changes no setting and
sends no signal. Files it writes: the pid file, and with the probe on the 4 KiB probe file, both in `/tmp`, both
removed at the stop. It listens on no port; it sends UDP to the one address given at its start.

## What the lines can carry, and where the records go

Program names in `un=` are the kernel's short command name (the last part of the program's path, at most 16
characters, letters, digits, `.` and `-` only): never a path. Kernel lines are sent as the kernel wrote them; the
receiver replaces anything shaped like a hardware address and the name after `/Users/` before a line reaches a
file. The sender's address is never written. Still, the records are the Xbox's own words: **the receiver's folder
belongs under `session-baseline/`, outside the repository, and is never committed.**

## Build and use

```
# on the G5, in ~/osx360-build/platform/stallbeacon/ (two clean builds give eadf351cf49e3264ac5c203d748860ec)
gcc -std=gnu99 -O2 -Wall -Werror -arch ppc -isysroot /Developer/SDKs/MacOSX10.4u.sdk \
    -mmacosx-version-min=10.4 -o stallbeacon stallbeacon.c -framework IOKit -framework CoreFoundation
# on this computer, under platform's claim
BIN=<the program> BIN_MD5=<its MD5> tools/host/stallbeacon/stall-beacon.sh start <folder>
tools/host/stallbeacon/stall-beacon.sh stop <folder>
```

## What is tested, and what is not

- **Host (`test-host.sh`, 37 of 37; the fake ssh returns only when nothing holds its output, and the fake
  `sh` and `ps` behave as Tiger's, after the first start on the Xbox showed both):** the kernel ring reader (9 cases with wrap and overflow); six
  stall pictures through the fake machine (an `fsync` that never returns, a process scan that never
  returns, a stopped processor, falling memory, a disk that completes no write, kernel lines), each
  raising its alarm while the line goes on; a stopped sender over UDP (SILENT, "ping answers",
  LATE); hold; SIGTERM; lost lines; the replaced hardware address and home folder; the passive mode; the control script and the
  console test behind a fake ssh, a fake scp and a fake desk (`--dry` makes 0 calls; no claim, no
  call; another thread's quiet claim, no look).
- **G5:** the real program built against the 10.4 SDK and run as an ordinary user (numbers above);
  with `-k` it reports that `/dev/kmem` cannot be opened there and goes on.
- **Xbox (queue row 163, 2026-12-15 09:52:58 to 10:08:36, the default `l3s`, three processors):** the
  console test 9 PASS, 0 FAIL, then HEALTH PASS. Both `/dev/kmem` parts and the scan of other processes
  ran as root (`kmem=msg:on,irq:on`, `nr=0`); 166 lines, none lost; `fsync` at most 5.1 ms, full fsync
  at most 15.9 ms; the silent test said "ping answers"; 1.31 s of processor in 796 s (0.16 %), memory
  and ports flat; the passive mode 13 lines in 60 s with 2 threads and no probe file. Not shown: that a
  new kernel line arrives (none was written in those 16 minutes). Measured on the side: processor 0
  takes about 58 device interrupts a second at rest, PIR 2 and 4 almost none.
- **It cannot see:** which line of a driver a thread stands in (only that it stands, and in which
  call of ours); interrupts per source (the kernel counts them per processor only: a count per
  bridge line would be a change in XenonPlatform, proposed, not built); anything at all if
  processor 0 stops taking interrupts or the network dies, which is then itself the finding.
