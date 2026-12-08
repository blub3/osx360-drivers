# AV-6: the acceptance hour (draft run sheet, `altivec`, 2026-12-08)

Written before any run, for the lead to put to the owner once the speed
question (`platform`'s M1 to M3) is answered. Nothing here has run.

**The grand plan's AV-6 criterion:** "Tiger reports AltiVec; the desktop,
Safari, iTunes and QuickTime run for an hour; Apple's own vector libraries
pass a comparison against the G5."

- This sheet covers the first two parts.
- The third part needs a program that does not exist yet: fixed inputs
  through vDSP, vImage and BLAS, run on the G5 and on the Xbox. It is
  host-lane work for `altivec`, and its run fits into T0 below.

## The setting

- **The profile:** `avcold`, one processor. That is `XAVC.MKE`,
  XenonPlatform 0.0.5d11 with `XenonAltiVecEmulate` and
  `XenonAltiVecColdEmulate` on (the 12-07 run sheet
  `session-baseline/2026-12-07-avcold-sitting/`).
  - A later build in its place only with the lead's word (see M2 below).
  - No more processors on this boot (CLAUDE.md, section 12).
- **A fresh eject start.** The sitting needs the owner at the console for
  the start, the hour and the way back.

## Open before the sitting (looks, no runs; each needs the desk)

| # | What | Why it is open |
| --- | --- | --- |
| P1 | Are Safari, iTunes and QuickTime Player in `/Applications`, and their versions (`CFBundleShortVersionString`)? | Not read by me |
| P2 | An audio file and a movie on the Xbox's disk, which ones, and their length | Not known. If none: a source the owner chooses (a download needs the owner's OK) |
| P3 | What Safari opens: public pages if the Xbox reaches the internet, otherwise pages served from this PC on the LAN | Internet access from the Xbox is not known to me |
| P4 | The base read on a fresh `avcold` boot: the counter list below exists (27 `XenonAltiVec*` keys on 12-07) | Read on 12-07 20:10; it is the same build |

## Steps and reads

| Step | Who | What | Reads |
| --- | --- | --- | --- |
| S | lead | eject start of `avcold`; a look and the health check | `platform` `av-read.sh a0 H-start`; crash-log files and bytes; PIDs of WindowServer, loginwindow, Dock, Finder and SystemUIServer; `system.log` line count of `Illegal instruction` and `EXC_BAD_INSTRUCTION` |
| T0 | `altivec`, about 1 min, desktop idle, the owner's hands off | `tools/b2b-xbox.sh run H0` (BB1 to BB3); if AV-5 is not closed by then, AV-1 `B3` too (36 s) | the `XenonAltiVec*` counters before and after each run (my own `ioreg` reads) |
| H | the owner, 60 min | the use plan below | `platform` `av-read.sh count H05` … `H60`, every 5 minutes (12 reads), plus whatever the owner says, with the time |
| T61 | `altivec`, about 1 min | `tools/b2b-xbox.sh run H61` | counters before and after |
| E | lead | health; `a0 H-end`; the way back to the default | |

**The use plan (the owner):**
- Minutes 0 to 15, Safari: at least 10 pages, scrolled to the end; two
  windows or tabs at once.
- 15 to 30, iTunes: the audio file plays for at least 10 minutes in one go.
  Volume changed twice; pause and play.
- 30 to 45, QuickTime Player: the movie plays for at least 5 minutes, or to
  its end; one pause, one jump forward.
- 45 to 60, all three together: music in iTunes while Safari opens pages,
  then the movie. Finder, TextEdit and Preview once each.
- Each of Safari, iTunes and QuickTime Player is quit and opened again at
  least once in the hour.

## Pass criteria (with numbers)

**A1, Tiger reports AltiVec:**
- `hw.optional.altivec` is 1.
- The commpage word with the CPU count and kUP masked out (`& ~0x00FF8000`)
  is `0x00000813`. b2b's header line shows it; on 12-07 under `avcold` it
  was `0x00060813`.

**A2, the hour happened:**
- 60 minutes from the first application launch to the end.
- Each of Safari, iTunes and QuickTime Player in use for at least 10
  minutes, and quit and opened again at least once.

**A3, nothing crashed:**
- 0 new crash reports in the hour: no new file and no growth in
  `~/Library/Logs/CrashReporter/` or `/Library/Logs/CrashReporter/`.
- 0 new PIDs for WindowServer, loginwindow, Dock, Finder and SystemUIServer.
- 0 new `Illegal instruction` or `EXC_BAD_INSTRUCTION` lines in
  `system.log`.
- No `panic.log`; SSH answers at every read.

**A4, the counters over the hour, from read `H-start-after-T0` to `H60`:**

| Counter | Must be |
| --- | --- |
| `Mismatch`, `RefusedIntsOn` | +0 |
| `RefusedNoVec`, every `ColdRefused*` | +0 |
| `RefusedCaseB`, `RefusedVM`, `RefusedNotMine` | +0 |
| `RefusedNotPassed`, `RefusedNotIllegal` | recorded (program traps that are not the 22) |
| `EmulatedUser`, `EmulatedCold`, `HookTicks`, `ProgramTraps` | recorded per 5-minute read, as rates |

- `RefusedNotMine` is +0 only because no AV-1 runs in the hour.
- AV-1's self-test word 0 raises `RefusedNotMine` (VEC on) or
  `RefusedNoVec` (VEC off) by exactly 1 per run, and no `ColdRefused*`. In
  `9084ffc` (d11), `xenon_av_hook.c:327-329, 511-514`, `ColdRefused` counts
  only words of primary opcode 4 that are among the emulated ones.

**A5, what the owner saw and heard, in the owner's words:**
- Safari showed the pages.
- The audio played for at least 10 minutes.
- The movie played with picture and sound.

Breaks, stutter and slowness are recorded, but judged only as M1 and M3
allow (below).

**A6, after the hour:**
- `tools/host/xbox-health.sh` PASS.
- b2b at T61 equal to the G5 (122 of 122 lines). `EmulatedUser` +276
  exactly only if the desktop is idle then; otherwise "at least +276".

**AV-6's first two parts pass when A1 to A4 and A6 pass, and A5 has the
owner's yes on its three points.**

## Stops (the way back as in the `avcold` sheet)

- A panic, or no SSH for 5 minutes.
- `Mismatch` or `RefusedIntsOn` above 0.
- A new PID for WindowServer, loginwindow, Dock, Finder or SystemUIServer.

**Not a stop, but A3 fails:** Safari, iTunes or QuickTime Player crashes.
- It is recorded: the crash report's exception, `srr0`, `srr1` and the
  instruction word.
- The hour goes on, for the record.

## What depends on `platform`'s M1 to M3

- **M1, the full cost per trapped word, decides whether A5 can be judged at
  all.**
  - On 12-07, while the owner used the `avcold` desktop, the system trapped
    about **31,400 words per second**: `EmulatedUser` 1,918,465 at 19:55:22
    and 30,806,874 at 20:10:43, Xbox clock.
  - In my 20:10:43 to 20:11:03 window, `HookTicks` / `EmulatedUser` was
    53,526,304 / 543,156, about **98.5 ticks per word in the hook**. That
    is about 2 µs at Tiger's 50 MHz (`hw.tbfrequency`), or **about 5 % of
    the processor for the hook alone**. On the idle desktop at 19:51 it was
    110.6 ticks per word (30,516 / 276).
  - The full cost (exception entry, Tiger's `Emulate` path, exit) is M1's
    number, c µs per word. At 31,400 words per second the traps take
    31,400 × c µs of every second: c = 16 µs is half the processor, and
    c ≈ 32 µs is all of it.
  - **The rule I propose:** if 31,400 × c is above 50 % of one processor,
    the hour still runs for A1 to A4 and A6, which are correctness. A5's
    breaks and stutter are then recorded, not judged.
  - Whether AV-6 is then called done, or waits for AV-7, is the lead's and
    the owner's decision.
- **M3, `avoff` against `avcold`:** if `avoff` is as fast or faster
  (`platform`'s 10 % rule), the hour on `avcold` shows correctness, not a
  gain.
  - A5 then needs a reference: the same audio and movie for 15 minutes on
    `avoff`, judged the same way. That is one more start.
  - The audio file and the movie (P2) should be the same in both.
- **M2, the trapped pages:** if the hour runs on a profile composed with
  0.0.5d12 and `XenonAltiVecTrapPages` on, the same hour also gives AV-7
  the hot pages of Safari, iTunes and QuickTime, at no extra time.
  - That changes the profile, so it is the lead's word.
  - A1 to A6 hold as written for either build.
  - With d12, P4 must list its keys again.

## Time

- The start and look: about 5 minutes.
- T0: 1 to 2 minutes.
- The hour: 60 minutes, the owner's hands.
- T61 and the health check: about 3 minutes.
- The way back: about 5 minutes.

**About 75 minutes in all.**
