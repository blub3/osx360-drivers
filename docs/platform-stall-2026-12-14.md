# The stall of 2026-12-14 16:25: what the records show, and what would decide the cause

`platform` thread, written 2026-12-15 from the records of 2026-12-14 and two read-only looks of
2026-12-15 (09:08 and 09:10, the desk free). Nothing was run on the Xbox for this text but those
looks. The records themselves are outside the repository (the lead's and the threads' folders on the
owner's computer); this file holds only what was read from them.

Words used here: **record** = something a file shows; **inference** = my reading of records;
**guess** = a possibility with nothing behind it yet. Every time is the host computer's clock unless
it says "Xbox": on that day the Xbox's clock was 52 to 54 s behind.

## 1. In short

- The kernel lived (ping answered for 30 minutes), the processors' hang of rule 12 does not fit the
  picture, and nothing shows a panic. What stopped is **the way from the file cache to the disk**:
  everything written after about Xbox 16:24:12 was gone after the power cycle, although programs
  went on writing and reading back for at least 100 s.
- The records do not decide between **the disk's command path standing still** (USB mass storage on
  EHCI through our interrupt controller, or the SSD's own bridge) and **a thread standing still in
  the file system above a healthy disk** (the 30-second sync, a lock, a page that stays busy). No
  record of that day can decide it: the kernel's messages were lost with the power cycle, and
  nothing read the disk's counters.
- The GUI stop is the trigger by time only (the write path stopped 2 to 35 s after it began; 42 GUI
  restarts before it on that boot went well). The mechanism is open.
- The logger of `tools/host/stallbeacon/` is built to decide exactly the open point the next time:
  section 6 says which of its fields answers which hypothesis.

## 2. Timeline (records)

| Host time | Xbox time | What | Source |
| --- | --- | --- | --- |
| 10:29:33 | | boot of the default `l3s` (three processors) | desk log |
| 10:47 to 14:04 | | 42 GUI restarts, 8 to 10 s each, no trend (the lead's first count: 40) | `gpu`'s runs, rule 12 |
| 15:26 | | the owner's USB disk `/Volumes/Q3A` mounted on the same EHCI; whether it was still plugged in at 16:25 is not known | `system.log` |
| 15:44 to 16:23 | | six Quake 3 runs on Apple's renderer, each ended by SIGTERM; crash report 16:19:21 | `gpu`'s log |
| | about 15:58 | the screen saver probably started (inferred from the 20 minutes' idle rule) | |
| 16:24:52 | | `xbox-health.sh`: PASS | `gpu`'s steps |
| | 16:23:16 | the last `system.log` line whose bytes are on the disk (a sudo line) | the lead's look |
| 16:25:02 | 16:24:10 | `GPU-OFF` touched; `xbox-gui.sh restart` begins: `/etc/ttys` copied and edited, SIGHUP to launchd | steps, file times |
| | 16:24:10 to 16:24:12 | the old WindowServer's last lines ("session workspace exited", "loginwindow connection closed; closing server", "can't set device gamma (e00002c7)") | `windowserver_last.log` |
| 16:25:04 to 16:26:44 | 16:24:11 to 16:25:50 | 11 new SSH logins 10 s apart (platform's temperature look), each on time; temperatures as at 15:39 (processor 73.2, GPU 70.1, EDRAM 64.8, chassis 42.1 °C) | `look4.txt` |
| 16:26:44 | 16:25:51 | the restart returns after 102 s; its output was not kept; no "desktop after" line | steps |
| 16:26:44 | 16:25:51 | `gpu` writes its control conf under `/Library/OSX360` and reads it back: correct | steps |
| 16:26:55 | 16:26:02 | a new SSH login: TCP port 22 connects, no banner, never | `look4.txt` |
| until 16:56:26 | | ping answers | `ping.txt` |
| 16:57:51 | | boot after the owner's power cycle; the journal is replayed | desk log |

After that boot the disk held (the lead's looks, 17:01 to 17:11): `/etc/ttys` with the console line
off and its backup (both Xbox 16:24:10), `windowserver_last.log` to Xbox 16:24:12, `GPU-OFF`;
**not** `gpu`'s conf of Xbox 16:25:51; and in `system.log` one run of 2,069 NUL bytes (about 14
lines) after the sudo line of Xbox 16:23:16: the file's length had reached the disk, the bytes had
not. The root volume had 93.8 GB free. No other file under `/private/var`, `/etc`, `/Library` and
the home's Library changed between Xbox 16:23:30 and 16:56.

## 3. What the records show

1. **The kernel, the network and at least processor 0 ran for 30 minutes more.** Ping needs the
   Ethernet interrupt (bridge line 10, taken on PIR 0), the network thread and the stack.
2. **For 100 s after the GUI stop began, user space was healthy:** 11 logins, each with `ioreg` and
   a system controller request answered through XenonSMC (bridge line 3), none late.
3. **Writes into the file cache worked at Xbox 16:25:51** (`gpu`'s conf: created, written, read
   back), 100 s after the stop began.
4. **Nothing written after about Xbox 16:24:12 reached the disk** in the 32 minutes that followed:
   not the conf, not the bytes of the last 14 log lines.
5. **A journal write completed at or after Xbox 16:24:12:** the edit of `/etc/ttys` (a new file
   and a rename), the time of `windowserver_last.log` and the new length of `system.log` are on
   the disk, and only the journal carries those.
6. **No heat event:** the four temperatures of 16:26:44 are within 0.5 °C of those of 15:39.
7. **The disk was not asked to sleep:** `pmset -g` on 2026-12-15 shows `disksleep 0`, `sleep 0`
   (a look on another boot; the setting is not changed by a boot).
8. **The 30-second sync exists on this system:** `/usr/sbin/update` runs (look of 2026-12-15).

## 4. What the records do not show

- The kernel's own messages after Xbox 16:23:16. `syslogd` wrote none of them to the disk, and the
  kernel's message ring (4 KiB) was lost with the power cycle. A USB error, a disk timeout or a
  journal error would have been there and only there.
- Whether the disk completed any command after Xbox 16:24:14. Nothing read the block driver's
  counters or the interrupt counts.
- Which processes waited, and on what. No process list was taken after 16:26:44 (no login).
- The last line of the GUI restart (`gpu`'s script did not keep it then; it does now).
- What the screen showed between 16:27 and 16:56.
- Whether processors 1 and 2 (PIR 2 and 4) still ran. Ping and the logins need only processor 0
  to take interrupts; the logins' programs could run on any of the three.
- Free and wired memory at the time (a health record holds them only since that evening).
- Whether the owner's second USB disk was still on the bus.

## 5. Three readings this analysis adds (inferences)

**5.1 The GUI stop itself passed, and it was the start that failed.** The script
(`xbox-gui.sh` as it was) runs wholly on the Xbox. One of its polls (a 0.5 s nap, `ps`, `awk`)
takes 0.55 s on the idle Xbox (10 polls in 5.50 s, look of 2026-12-15 09:10). Its ways out are:

| Way out | Polls | Expected time |
| --- | --- | --- |
| stop fails ("GUI still up") | 60 | 33 to 40 s |
| stop passes, the edit of `/etc/ttys` back fails | a few | under 15 s |
| stop and start pass (every restart before it that day) | a few | 8 to 10 s |
| stop passes, start waits twice in vain for Finder and Dock ("no desktop") | 160 and 4 naps | 90 to 100 s |
| the ssh's own limit | | 240 s |

The 102 s fit only the fourth, unless a poll took three times as long as measured (not excluded:
`ps` may be slower while a GUI goes down). So: WindowServer and loginwindow were gone within
seconds as always; the script then started a WindowServer, wrote `/etc/ttys` back and removed the
backup (both passed, else it would have ended at once), sent SIGHUP, and in 88 s no Finder and no
Dock appeared. After the power cycle the disk still held the stop's state (console line off, backup
present): **the start's two changes of about Xbox 16:24:16 to 16:24:22 are among the writes that
never reached the disk.** The first thing that failed was therefore the new GUI session, 10 to 100 s
before the logins.

**5.2 The journal was not blocked at Xbox 16:25:51.** Creating a file opens a journal
transaction. In xnu-792 a journal write waits for its disk transfer without a time limit and with
the journal's lock held (`do_journal_io`: `VNOP_STRATEGY`, then `buf_biowait`; read in the source,
the lock's extent is my reading of it). Had a journal write been waiting on a dead disk since
16:24:14, the conf's creation 97 s later would have waited too. It did not. So either no journal
write was tried in those 97 s (the 30-second sync never got as far as its journal step), or journal
writes still completed. Both mean the same for the sync: **`update`'s sync was not completing its
rounds**, because three rounds were due in that time and nothing they should have written arrived.

**5.3 "Length on the disk, bytes not" is the ordinary state of an appended file** between its
write and the next push of its data, when a journal write falls between the two (HFS+ journals
only the catalogue; this is how the file system works, not a fault by itself). It dates the last
completed journal write (after the 14 lines) and says the log's data was not pushed after it. Which
call wrote the journal last, and why the log's bytes were not pushed with it, is not known. Guess:
the sync of about Xbox 16:24:14 wrote the journal and passed over the log because `syslogd` was
inside a write to it at that second (the GUI stop's own lines); the next round, 30 s later, is the
one that did not finish.

## 6. Hypotheses, ranked

The rank is my judgement of how well each explains records 3 to 5 and reading 5.1 together.
"Beacon" names the field of the logger's line that would show it (README of
`tools/host/stallbeacon/`).

### H1. The disk's command path stopped completing commands (rank 1)

Between about Xbox 16:24:14 and 16:24:44 a command to the SSD neither completed nor failed. Pushed
pages stay busy, the next sync waits on them before its journal step (5.2), the new GUI session
blocks on the first block it must read back from the disk (the six Quake 3 runs had pushed the
GUI's files out of the cache: a guess that fits 5.1), and 100 s later a login needs the disk too.

- **H1a, our side:** an EHCI interrupt that does not arrive or stays masked. All device interrupts
  go to PIR 0 through `XenonInterruptController`; I read `handleInterrupt`, `disableVectorHard` and
  `enableVector` and found no hole in the handshake of the three flags, which is no proof. Against:
  Ethernet (line 10) and the system controller (line 3) went on, so it would be one line, not the
  controller. Apple's USB stack has timeouts; whether a lost completion ends in a retry, an error or
  a wait there I have not read.
- **H1b, the device:** the SSD's USB bridge stops answering. Then Apple's mass storage driver
  resets it, and either it recovers or the volume gets I/O errors. A silent wait without errors is
  less likely there (a guess; the driver's source was not read). The owner's second disk on the same
  bus (15:26) is a difference from other days.
- **Confirms:** the block driver's write count standing still while a write is in flight
  (beacon: `dk`, `fs`, `ff`), kernel lines from the USB family or the journal (beacon: `K` lines),
  PIR 0's external interrupt count falling to the network's rate (beacon: `ki`). Then H1a against
  H1b: a raw read of the boot stick on the same controller during the stall (a look) works under
  H1b and not under H1a.
- **Rules out:** the beacon's own write with `fsync` and `F_FULLFSYNC` completing in milliseconds
  while new logins are dead.

### H2. A thread stands still in the file system above a healthy disk (rank 2)

`update`'s sync, or a thread it waits for, stops on a lock or a busy page for a reason that is not
the disk. With the only periodic sync gone, nothing more is pushed, without any error: records 3 to
5 follow at once. The new GUI session and the login would then wait on the same lock, not on the
disk. The cause of the first stop is then anywhere a thread can stand while holding a file system
lock, including the hang of rule 12 on processor 1 or 2 (H2a): that hang has only ever been seen
with PIR 1 running, which the default never starts, so it would be a new form of it.

- **Confirms:** the beacon's own `fsync` goes on completing while `un=` names `update` (and others)
  in an uninterruptible wait in scan after scan; under H2a one processor's tick count stands
  (beacon: `pc`, `ki`).
- **Rules out:** as H1 confirms: the disk's counters stand and a write is in flight.

### H3. `syslogd` or launchd blocked on `/dev/console` (rank 3, a part of the picture at most)

`/etc/syslog.conf` sends `*.err;kern.*;auth.notice` to `/dev/console` (line 1). A write there
waits without limit when the console's output is stopped or redirected to a pseudo terminal whose
other end is open and not read (xnu-792 `cons.c`, `tty.c`, `tty_pty.c`: read). Tiger's loginwindow
redirects the console for `console.log` (from memory, not checked), and the GUI stop ends
loginwindow at exactly that second. `syslogd` writes its destinations one after another in one
loop (syslog-13.1 `bsd_out.c`: read), so a stuck console write silences `system.log` as well; its
socket holds 4,096 bytes (`net.local.dgram.recvspace`, look of 2026-12-15), about 25 lines. A
program that logs with `LOG_CONS` then writes to the console itself and waits too (Libc-391
`syslog.c`: read); if launchd does (not checked), no new `sshd` is started: "TCP connects, no
banner" exactly.

- It explains the silence of `system.log` and the login picture. **It does not explain record 4:**
  `update` logs nothing, so the conf would have reached the disk within 30 s. So it can be at most
  one half of the picture.
- **Confirms:** `log=` (the size of `system.log`) stands while the kernel ring gets lines, with the
  beacon's `fsync` healthy. **Rules out:** `log=` grows until the end.

### H4. Memory (rank 4)

Six Quake 3 runs before; swap was one 64 MB file after the boot. A pageout path that waits for the
disk while the disk path waits for memory would stop writes. Against: 93.8 GB free on the volume,
logins fine for 100 s, ping for 30 minutes. Not excluded: nobody recorded free pages.

- **Confirms:** free plus inactive pages near zero and pageouts rising before the stop (beacon:
  `vm`, `pg`, `sw`). **Rules out:** free pages as on any other day.

### H5. The GUI stop as the cause, through our drivers (rank 5 as a mechanism, rank 1 as the trigger)

The stop began 2 to 35 s before the write path stood. In the three kexts' close paths I found
nothing that waits without a limit (the earlier session's note, file and line in
`docs/platform-log.md`); the one place two drivers' locks meet is `moveCursor` inside XenosGPU's
gate, only with a GPU client. A driver thread standing there would be a case of H2. The screen
saver ran at the time; one GUI restart under the running saver passed that evening. One case
against 42 good restarts is a rate of about 2 %: **20 restarts without a stall would show nothing**
(a chance of 62 % even if the rate were real).

- **Confirms:** a second stall that again begins inside a GUI stop. **Weakens:** a stall with no
  GUI stop near it.

### H6. Power or a glitch of the SSD's cable or bridge (rank 6, a guess)

Nothing for it, nothing against it but record 6 (no heat). It is H1b by another name; the same
fields would show it.

### Looked at and put aside

- **Disk sleep:** off (record 7).
- **The disk was full:** no (93.8 GB free; the "low disk" lines were the owner's install disk).
- **The processors' hang of rule 12 in its known form:** there the network stops within 3 minutes
  and PIR 1 was always running; here ping ran 30 minutes and PIR 1 was parked. Not impossible in a
  new form (H2a).

## 7. What an fsync watch can and cannot see

The lead's watch since that evening (a 64 KiB write with `fsync` every 5 s over one SSH session,
recounted: 360, 1,954 and 7,380 writes in three runs, the slowest 0.726 s, none lost) shows that
the write path is healthy under that watch. It has two limits: it keeps the disk busy every 5 s, so
a cause that needs an idle disk cannot appear under it; and at a stall it would say "no answer"
and nothing about why. The beacon's probe has the first limit too, which is why its period is a
setting and it can be put on hold; the second is what the rest of its line is for.

## 8. Next observations

1. The beacon's console test (the queue row names its criteria), then the beacon running during
   `gpu`'s sessions, which are where GUI restarts happen. Whether it runs always is the owner's
   decision (it would be a start item: a persistent change).
2. At the next stall, before the power cycle: the receiver's `alerts.log` says which picture it is;
   then one raw read of the boot stick over a session that is still open, and a photo of the
   screen.
3. Without the beacon nothing new can be learned from a second stall but its date.

## 9. Sources and their standing

| Fact | Standing |
| --- | --- |
| `do_journal_io` waits without a limit (xnu-792.24.17 `vfs_journal.c`) | read |
| the journal lock is held across that wait | my reading of the same file |
| `sync` walks the files first and writes the journal last (`hfs_vfsops.c`) | from a summary of the source, not read line by line |
| a plain `fsync` does not write the journal; `F_FULLFSYNC` does | from a summary of the source |
| console and pseudo terminal behaviour (`cons.c`, `km.c`, `tty.c`, `tty_pty.c`) | read |
| `syslogd`'s one loop and blocking writes (syslog-13.1 `bsd_out.c`) | read; its dispatcher `aslevent.c` not read |
| `syslog()` falls back to the console only with `LOG_CONS` (Libc-391.5.22) | read |
| a full datagram socket gives an error, not a wait | from BSD's `uipc_usrreq.c` by memory; xnu's not read |
| launchd logs with `LOG_CONS`; loginwindow redirects the console | from memory, not checked |
| Apple's USB mass storage and EHCI timeouts | not read |
