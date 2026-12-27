# XenonStats: the log of the `stats` thread

The thread's brief is `docs/threads/stats.md` in the `osx360` folder, the
design `DESIGN.md` next to this file. Newest block last. Every block ends with
"Next step".

## 2026-12-06 18:28 to 18:50, task 1: the design and a skeleton that builds

Branch `stats/menu-tool`, from `main` `94e63e8`. Host lane only: no run on the
Xbox, looks only. Nothing outside `tools/stats/` in the repository changed.

### Looks before the work (no claim needed; the desk was free, no quiet claim)

- **G5, 18:28:** Mac OS X 10.5.8 (9L31a), Xcode 3.1.4, `gcc-4.0` 4.0.1
  (Apple build 5493), SDKs 10.3.9, 10.4u, 10.5. A user is logged in at the
  console (loginwindow, WindowServer, Dock, Finder, SystemUIServer run), so
  a status item can be shown. Load 0.11. 2 processors, 9728 MB.
- **Xbox, 18:29:** Mac OS X 10.4.11 (8S165), the `au5` boot of 17:56 (not the
  base state), up 33 min, load 0.48. `hw.ncpu` 6, `hw.availcpu` 1,
  `hw.activecpu` 1, `hw.memsize` 285212672, `hw.pagesize` 4096,
  `hw.cpusubtype` 100. `vm_stat`: 14654 free + 13479 active + 30661 inactive
  + 10838 wired = 69632 pages = 272 MB. The `XenonSMC` node is there without
  any `SMC*` key (the poll is off). `en3` counts bytes (19,810,508 in,
  18,545,435 out) but 0 packets (known to `network` as NW-2).
  SystemUIServer runs. Nothing copied, nothing started.

### The design

`DESIGN.md`: the menu bar text and the menu (sketches), the parts (one C
source per figure behind `open`/`sample`/`close`, five states: OK, warming,
missing, stale, failed), sampling, settings, the build for 10.4 and 10.5,
how its own cost is measured, what is tested where, what it needs from other
threads, what I do not know, and the decisions I need.

The request to `platform` for the sensor keys as a stable interface:
`coordination/notes/platform.md`, entry of 18:41.

### The skeleton

`XenonStats.app` 0.0.1d1: one status item with the processor's busy share and
the memory in use (`CPU 12%  MEM 96M`), a menu with five lines (processor,
processors running, memory, the four kinds of pages, the program's own
processor share) and "Quit XenonStats"; `--sample` prints the same figures
without the window server. Sources `xs_cpu.c` (`HOST_CPU_LOAD_INFO`),
`xs_mem.c` (`HOST_VM_INFO`, `hw.memsize`), text `xs_format.c`, Cocoa
`XSController.m`, `main.m`. No nib, no IOKit yet.

### Build on the G5

One command from the PC: `tools/stats/g5-build.sh` (copies this folder to
`~/osx360-build/stats/src/` and runs `make rebuild` there). On the G5 itself:
`make rebuild` (= `make clean`, `make all`, `make check`).

The build line of every source (the same for `.c` and `.m`) and the link line:

```
gcc-4.0 -arch ppc -isysroot /Developer/SDKs/MacOSX10.4u.sdk -mmacosx-version-min=10.4 -mcpu=750 -mtune=750 -mno-altivec -Os -Wall -W -Wno-unused-parameter -Werror -c src/xs_cpu.c -o build/obj/xs_cpu.o
gcc-4.0 -arch ppc -isysroot /Developer/SDKs/MacOSX10.4u.sdk -mmacosx-version-min=10.4 -mcpu=750 -mtune=750 -mno-altivec -o build/XenonStats.app/Contents/MacOS/XenonStats build/obj/xs_cpu.o build/obj/xs_mem.o build/obj/xs_format.o build/obj/main.o build/obj/XSController.o -framework Cocoa
```

with `MACOSX_DEPLOYMENT_TARGET=10.4` in the environment. From clean at 18:38:
0 warnings (`-Werror`), exit 0. The executable:
`d9958ebc62c6b1cb1a97c095c6d1c35d` (`md5`).

```
$ file build/XenonStats.app/Contents/MacOS/XenonStats
build/XenonStats.app/Contents/MacOS/XenonStats: Mach-O executable ppc

$ otool -hv build/XenonStats.app/Contents/MacOS/XenonStats
      magic cputype cpusubtype  caps    filetype ncmds sizeofcmds      flags
   MH_MAGIC     PPC     ppc750  0x00     EXECUTE    18       2804   NOUNDEFS DYLDLINK TWOLEVEL

$ otool -L build/XenonStats.app/Contents/MacOS/XenonStats
	/System/Library/Frameworks/Cocoa.framework/Versions/A/Cocoa (compatibility version 1.0.0, current version 11.0.0)
	/usr/lib/libgcc_s.1.dylib (compatibility version 1.0.0, current version 1.0.0)
	/usr/lib/libSystem.B.dylib (compatibility version 1.0.0, current version 88.3.10)
	/System/Library/Frameworks/CoreServices.framework/Versions/A/CoreServices (compatibility version 1.0.0, current version 18.0.0)
	/usr/lib/libobjc.A.dylib (compatibility version 1.0.0, current version 227.0.0)
	/System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation (compatibility version 150.0.0, current version 368.33.0)
	/System/Library/Frameworks/AppKit.framework/Versions/C/AppKit (compatibility version 45.0.0, current version 824.47.0)
	/System/Library/Frameworks/Foundation.framework/Versions/C/Foundation (compatibility version 300.0.0, current version 567.37.0)
```

The versions are the 10.4u SDK's (AppKit 824, Foundation 567: Tiger's), not
the G5's own 10.5 libraries: the link was against the 10.4 SDK.
`plutil -lint` of the bundle's `Info.plist`: OK. `nm -u`: 10 Objective-C
classes of Foundation and AppKit, and `host_statistics`, `host_page_size`,
`mach_host_self`, `mach_port_deallocate`, `sysctlbyname`, `getrusage`,
`gettimeofday`, and the C library (`snprintf$LDBL128`, `strftime`, ...); no
private symbol.

### No AltiVec in the program: how it was shown

1. **The flags:** every build line of the program has `-mcpu=750 -mtune=750
   -mno-altivec` and no `-maltivec` or `-faltivec` (the Makefile's only
   `-faltivec` builds the control file below, which is never linked).
2. **The scan** (`check-altivec.sh`, run by `make check`): every code section
   of the program disassembled with `otool` (`__text`, and
   `__symbol_stub1`, the linker's jumps into the libraries; the file's other
   `__TEXT` sections are `__cstring`, `__literal4`, `__literal8`, data),
   every line searched for the AltiVec mnemonics (all that begin with `v`,
   the vector loads and stores, `dst*`, `dss*`, `mfvscr`, `mtvscr`, and
   `mfspr`/`mtspr` of SPR 256, VRSAVE).
3. **The control:** `test/altivec-control.c` built with `-mcpu=7400
   -faltivec`; the same scan must find its instructions.

The final build from clean (18:46, `make rebuild` through `g5-build.sh`,
0 warnings, exit 0, the executable again `d9958ebc62c6b1cb1a97c095c6d1c35d`:
the build is the same byte for byte):

```
altivec-scan: build/XenonStats.app/Contents/MacOS/XenonStats (__text __symbol_stub1): 1845 instructions, 0 AltiVec
altivec-scan: PASS (none expected)
altivec-scan: build/control/altivec-control.o (__text __picsymbolstub1): 4 instructions, 2 AltiVec
  00000000	vaddfp	v2,v2,v3
  00000008	vperm	v2,v2,v3,v4
altivec-scan: PASS (some expected: the control)
```

The 1845 instructions are this program's code, the start code linked from
the SDK's `crt1.o`, and 23 stubs of 4 instructions. The libraries (AppKit,
libSystem) are not in the file: they are the system's own, the same that
every program on the Xbox already uses. (The first scan, at 18:38, covered
`__text` only: 1753 instructions, 0 AltiVec; the stubs were added at 18:46.)

### The figures against the system's own tools (G5, 18:38)

`XenonStats --sample --interval 5 --count 2`, beside `top -l 3 -s 5`:

```
2026-12-06 18:38:08 cpu 5.0% (user 2.1%, system 3.0%; 1012 ticks; 2 of 2 running); mem 583 MB in use of 9728 MB (wired 389, active 194, inactive 40, free 9090); title "CPU 5%  MEM 583M"
2026-12-06 18:38:13 cpu 5.0% (user 2.0%, system 3.1%; 1015 ticks; 2 of 2 running); mem 583 MB in use of 9728 MB (wired 389, active 194, inactive 40, free 9090); title "CPU 5%  MEM 583M"
top:  CPU usage:  2.05% user,  3.03% sys, 94.92% idle
top:  CPU usage:  2.04% user,  3.21% sys, 94.75% idle
top:  PhysMem:  389M wired,  194M active,   41M inactive,  637M used, 9091M free.
```

The processor share matches `top` to 0.2 points; 1012 ticks in 5 s is
2 processors × 100 Hz. Memory matched to 1 MB; the 1 MB was my rounding down
(`inactive 40` against 41), so the program now rounds as `top` does (after
the change, 18:38:28: inactive 41, free 9090; `vm_stat` 10388 inactive pages
= 40.6 MB).

### Running on the G5 under 10.5.8

- **Start:** `open build/XenonStats.app` over SSH (exit 0, 18:38): the
  process runs in the desktop session (pid 1194, started by LaunchServices
  with `-psn_0_122910`), 3088 KB resident.
- **The status item, by the window server:** window 45 of the program, layer
  25 (the status bar's level), on screen, x 458, y 0, 146 × 22 pixels
  (18:40:05).
- **The status item, as a picture** (18:40:05, 180 × 22 pixels of the menu
  bar around it; kept outside git in the shared notes folder as
  `stats-g5-menubar.png`, `460464cd68f5d6f8db54be5a8b8f9d83`):
  `CPU 19%  MEM 598M` in the menu bar's font. (19 %: the capture itself was
  running.)
- **How the picture was taken:** the G5's display was asleep
  (`IODisplayWrangler` power state 0). Under 10.5 an SSH session has no
  window server: `screencapture` gave a black picture and
  `CGWindowListCopyWindowInfo` returned nothing; `launchctl bsexec` was
  refused (`task_for_pid`). What works: a small bundle started by `open` runs
  in the desktop session. Two test helpers in `~/osx360-build/stats/helper/`
  on the G5 only (not in git, never shipped): `winlist.c`
  (`UpdateSystemActivity` to wake the display, then the program's windows
  from `CGWindowListCopyWindowInfo`) and `Shot.app` (a script that runs
  `winlist` and `screencapture -x -m`). The full screen picture was cropped
  to the menu bar on this PC and deleted on both machines.
- **Not seen:** the open menu (no hands at the G5, and I sent no clicks), so
  `menuNeedsUpdate:`, the menu's five lines and the own-share line are not
  shown working yet. Task 2 (on the Xbox, with a screen) or the owner's look
  at the G5 can show them.

### Its own processor share over 5 minutes (G5, 18:40:31 to 18:45:31)

Criteria written before (DESIGN.md, 7): on the G5 a method check, not the
Xbox's 1 % test. The program at its default interval of 2 s, in the menu bar,
nothing started by me in the 300 s; G5 load 0.38 / 0.20 / 0.12 at the start
(the build and capture just before), 0.20 / 0.25 / 0.16 at the end.

| | 18:40:31 | 18:45:31 | difference |
| --- | --- | --- | --- |
| `ps -o time` of pid 1194 | 0:00.25 | 0:00.46 | 0.21 s |
| resident (`rss`) | 3096 KB | 3064 KB | -32 KB |
| virtual (`vsz`) | 138388 KB | 133796 KB | |

- **Own share: 0.21 s in 300 s = 0.070 % of one processor** (0.035 % of the
  G5's two). About 150 ticks in the 300 s: 1.4 ms of processor per tick.
- Memory did not grow over the 5 minutes.
- The whole machine over the same 300 s (`XenonStats --sample --interval 300
  --count 1`): busy 4.6 % of two processors (user 2.0, system 2.6; 60645
  ticks). The share of the program itself is far below the G5's own
  background, so a "without and with" difference (DESIGN.md, 7.2) would say
  nothing here; it is made on the Xbox.
- The G5's processor is faster than the Xbox's thread; the Xbox number comes
  in task 2. If the cost per tick were ten times the G5's there, the share
  would still be 0.7 %.
- The program was quit at 18:45:47 (`kill -TERM`; 0:00.48 in all).

### What is left on the G5 and the Xbox

- G5: `~/osx360-build/stats/src/` (the copy and its `build/`),
  `~/osx360-build/stats/helper/` (`winlist`, `Shot.app`, `out/` with two text
  files). XenonStats is not running. Nothing else touched.
- Xbox: nothing (looks only).

### Commit, push, CI

- **Commit `1db2117`** ("stats: the design of XenonStats and a skeleton that
  builds on the G5"), as the project (`blub3`), only `tools/stats/` (15 new
  files). Pushed at 18:46:47 to `github.com/blub3/osx360-drivers`, new branch
  `stats/menu-tool` (upstream `origin/stats/menu-tool`).
- **CI: no run.** Read from 18:46:52 to 18:47:53 and again after this log
  was written: `actions/runs?branch=stats/menu-tool` total 0; the whole
  repository's runs total 0 (no branch has ever had a run, the other threads'
  pushes of today too); commit `1db2117`: 0 check runs, status `pending` with
  0 statuses. Actions are enabled (`actions/permissions`: enabled, all
  actions) and the workflow `CI` (`.github/workflows/main.yml`, on every push)
  is `active`, but the repository is a fork of `osx360/osx360-drivers`, and
  GitHub does not run a fork's workflows until its owner turns them on in the
  Actions tab. Told to the lead (`coordination/notes/lead.md`, 18:48); not
  mine to change. This folder is not in the CI build anyway (the top
  `Makefile` builds the kexts only).

### Next step

Wait for the lead's task 2. Proposed (DESIGN.md, 12): XenonStats on the Xbox
under 10.4.11, by hand under the desk's claim, on the base state if the desk
has it. First the pass criteria with numbers, here. Then: copy the bundle to
`~/osx360-stats/`; start it with `open` over SSH (whether that reaches
Tiger's window server is not known); `xbox-health.sh` before; the figures
against `top -l 2` and `vm_stat`; the processor share with one of six
processors running (DESIGN.md, 10.1); its own cost (7.1 to 7.3) over
5 minutes, memory after 1 hour; a look at the open menu; `xbox-health.sh`
after; quit it and release with what is left. Until then nothing of this
thread is on the Xbox.

## 2026-12-06 18:52 to 19:15, task 2 (short form): the skeleton on the Xbox under 10.4.11

The lead's task of 18:51 (`coordination/notes/stats.md`): today only, the Xbox
is shut down at 19:25 on the owner's word; release by 19:18 whatever is done.
Decisions of 18:51 (`coordination/decisions.md`, 6): bundle identifier
`io.github.blub3.osx360.XenonStats` (changed in `Info.plist` before the run;
the G5 build of 18:52 is again `d9958ebc62c6b1cb1a97c095c6d1c35d`, the
identifier lives only in the bundle's `Info.plist`; no preference file of the
old name exists on the G5); on the Xbox `~/osx360-stats/XenonStats.app`,
started by hand.

State: the `au5` boot of 17:56:14 (eject start, 1920x1080, `XAU5.MKE`: the
default's XenonPlatform with a test XenonAudio), **not the base state**; one
processor. `platform`'s clock looks at 19:02:33, 19:12:33 and 19:22:33:
nothing started or stopped within a minute of them, no health check then.

### Pass criteria (written 18:53, before the run)

1. **Health:** `xbox-health.sh --no-gpu-suite` before, and `--crashes N` (the
   count before) after: `HEALTH PASS` both times.
2. **Runs on 10.4.11:** `XenonStats --sample --interval 5 --count 2` exits 0
   and prints 2 lines.
3. **Figures:** the processor's busy share within 3 points of `top -l 2 -s 5`
   over the same 5 s; wired, active, inactive and free each within 2 MB of
   `vm_stat` read right after.
4. **One of six processors (DESIGN.md, 10.1):** the ticks per 5 s interval.
   About 500 (1 processor x 100 Hz; pass: 450 to 550) means only the running
   processor is counted and the share is right; about 3000 means all six are
   counted and the share must be fixed. Criterion 3 decides which is true.
5. **The program:** `open ~/osx360-stats/XenonStats.app` over SSH: exit 0 and
   a running process within 10 s. The status item: seen in a screen capture,
   or written down as not seen (DESIGN.md, 10.4); either is a result, only a
   crash fails.
6. **Its own time (7.1):** `ps -o time` difference over 300 s at most 3.00 s
   (1 %). **Resident size:** at most 8192 KB, and it grows by at most 256 KB
   over the 300 s.
7. **Only if it fits (7.2):** the busy share of the whole machine over 300 s
   with the program, minus 300 s without it: at most 1.0 point.
8. **After:** XenonStats quit (no process), the crash-log count unchanged,
   the desk released by 19:18.

### The run

- **Claim** 18:52 (`desk.sh claim stats`, not quiet). The desk's state line:
  booted 12-06 17:56:14, `kboot.conf` `f158146bd958ffd6e914d6892b1ce131`
  default `rfsh1` (the lead's change of 18:42; this boot is still `au5`).
- **1, health before: PASS.** `xbox-health.sh --no-gpu-suite` 18:52:41 to
  18:53:11: WindowServer, Finder, Dock, loginwindow; crash logs 12; no panic
  log; Ethernet 8 MiB round trip `3c8c63ad8caa62ec70e5116806f0e275`; `say`
  returned 0. Load 2.06 / 1.85 / 1.37.
- **Copy:** the G5's bundle (build of 18:52) through this PC to
  `~/osx360-stats/XenonStats.app`; executable `d9958ebc62c6b1cb1a97c095c6d1c35d`
  on the Xbox, identifier `io.github.blub3.osx360.XenonStats`.
- **The machine during the run: the screen saver.** `ScreenSaverEngine`
  (pid 1158, 8:43 of processor time by 18:53) at 53 to 57 %, `kernel_task`
  31 to 34 %, WindowServer 8 to 10 %: the processor 98 to 99 % busy, load
  about 2. Not touched by me (not in my claim, and it would change the load
  during `platform`'s clock hour); noted on the desk at 18:55.
- **2 and 3, `--sample` against `top` and `vm_stat` (18:53:22 to 18:53:34):**

  ```
  2026-12-06 18:53:27 cpu 98.8% (user 60.8%, system 38.0%; 503 ticks; 1 of 6 running); mem 104 MB in use of 272 MB (wired 39, active 64, inactive 156, free 13); title "CPU 99%  MEM 104M"
  2026-12-06 18:53:32 cpu 98.1% (user 60.3%, system 37.8%; 516 ticks; 1 of 6 running); mem 104 MB in use of 272 MB (wired 39, active 64, inactive 156, free 13); title "CPU 98%  MEM 104M"
  sample exit 0
  top:  CPU usage:  61.6% user, 37.3% sys, 1.1% idle      (busy 98.9)
  top:  CPU usage:  57.0% user, 41.1% sys, 1.9% idle      (busy 98.1)
  top:  PhysMem:  39.3M wired, 64.3M active,  155M inactive,  259M used, 12.8M free
  vm_stat after: free 3582, active 16306, inactive 39689, wired 10055 pages
                 (14.0, 63.7, 155.0, 39.3 MB)
  ```

  2: **pass** (exit 0, 2 lines). 3: **pass**: busy 98.8 against 98.9 and
  98.1 against 98.1 (0.1 points); wired 39 / 39.3, active 64 / 63.7 to 64.3,
  inactive 156 / 155, free 13 / 12.8 to 14.0 (all within 1.1 MB).
- **4, one of six processors: answered, pass.** 503 and 516 ticks per 5 s:
  one processor at 100 Hz. `HOST_CPU_LOAD_INFO` counts only the running
  processor under Tiger here, so the share needs no fix (DESIGN.md, 10.1 is
  settled). `hw.ncpu` 6, `hw.activecpu` 1.
- **5, the program: started; the status item not seen.**
  `open XenonStats.app` over SSH at 18:54:04: exit 0; the process (pid 2746,
  `/Users/.../osx360-stats/XenonStats.app/Contents/MacOS/XenonStats`) runs,
  found at 18:54:21. (A first look at 18:54:12 missed it: Tiger's `ps`
  cuts the command column without `-ww`; not a slow start.) A screen
  capture over SSH works on Tiger (`screencapture -x`, 8 s, 1920 x 1080,
  real content, unlike 10.5 over SSH), so DESIGN.md 10.4 is answered for
  Tiger: an SSH session reaches the console's window server. But the
  picture shows only the screen saver, which covers the menu bar. Whether
  the status item draws on Tiger is therefore **not seen** today. No crash
  log, no preference file written.

**Amendment, 19:05, before the second start:** the screen saver ended (not
by me) between 18:59:29 and 19:04:26 (load 0.48 at 19:04:26). A second start
for criterion 5 (the status item in a capture) and criterion 7 with **240 s**
with and 240 s without (not 300: the time left before 19:18), the same
limit of 1.0 point; then health once more (criterion 1 after). Plan: start
19:05:30, capture, "with" 19:06:00 to 19:10:00, quit 19:10:10, "without"
19:10:15 to 19:14:15 (no start or stop between 19:11:33 and 19:13:33),
health 19:14:30, release by 19:16.

### Results of the first start (pid 2746, 18:54:04 to 19:04:33)

- **6, its own time: pass.** `ps -o time,rss` of pid 2746, by the Xbox's
  clock (which runs about 6 s behind this PC's):

  | Xbox time | `time` | `rss` | `vsz` |
  | --- | --- | --- | --- |
  | 18:54:35 | 0:00.18 | 3344 KB | 62584 KB |
  | 18:59:29 | 0:00.33 | 3356 KB | 62584 KB |
  | 19:04:26 | 0:00.45 | 3360 KB | 62584 KB |

  **0.15 s in 294 s = 0.051 % of the processor** (limit 1 %, 3.00 s);
  over the 591 s to 19:04:26, 0.27 s = 0.046 %. Resident 3344 to 3360 KB
  (+16 KB in 10 min; limit 8192 KB and +256 KB). Most of that time the
  screen saver kept the machine 98 to 99 % busy (at 18:59:29 still 25.9 %).
- **Quit** at 19:04:33 (`kill -TERM`, 0:00.46 in all): no XenonStats process
  after 2 s; crash logs for it 0; preference files 0.
- **1 after: PASS.** `xbox-health.sh --no-gpu-suite --crashes 12` 19:04:36 to
  19:04:54: the four desktop processes, crash logs 12 (unchanged), no panic
  log, Ethernet 8 MiB `b2c128ae360e7076a84fb10a3b70e904`, `say` 0. Load
  0.40 / 0.94 / 1.21: the screen saver had ended (not by me; how is not known).

### The second start (pid 2894, from 19:05:09)

- `open` over SSH at 19:05:09: exit 0; pid 2894 running at 19:05:15
  (3356 KB).
- **5, the status item on Tiger: seen, pass.** `screencapture -x` over SSH
  at 19:05:21 (3 s): the menu bar at 1920 x 1080 shows
  `CPU 50%  MEM 114M` to the left of the volume, the clock ("Sun 7:05 PM")
  and Spotlight. Crop 960 x 24 pixels kept outside git in the shared notes
  folder as `stats-xbox-menubar.png` (`d577b21bffef08fb6366bca435e38c7e`); the full picture
  was deleted on both machines. (50 %: the capture itself was running.)
- **7, the whole machine with and without (240 s each): pass.** One SSH
  session on the Xbox, `XenonStats --sample --interval 240 --count 1`:

  ```
  with start 19:06:00      pid 2894 time 0:00.19 rss 3368 KB; no screen saver
  2026-12-06 19:10:01 cpu 32.5% (user 0.0%, system 32.5%; 24000 ticks; 1 of 6 running); mem 114 MB in use of 272 MB (wired 39, active 75, inactive 126, free 32)
  with end 19:10:01        pid 2894 time 0:00.29 rss 3368 KB; no screen saver
  (quit: kill -TERM 2894)
  without start 19:10:04
  2026-12-06 19:14:04 cpu 32.8% (user 0.2%, system 32.6%; 24000 ticks; 1 of 6 running); mem 113 MB in use of 272 MB (wired 39, active 75, inactive 125, free 34)
  without end 19:14:04     no screen saver
  ```

  With minus without: **-0.3 points** (limit 1.0): what the program makes the
  machine do (its own time, WindowServer, the screen copy) is below what
  two quiet 240 s windows differ by. The 32.5 % is almost all system time:
  the screen copy (`kernel_task`) at 1080p. Its own time in the window:
  0.10 s in 241 s = 0.041 %. 24000 ticks in 240 s: again one processor.
  (The script's line "XenonStats processes after quit: 2" counted its own
  shell, whose command line holds the program's path; checked at 19:14:21:
  pid 2894 gone, no XenonStats process.)
- **8 and 1 after: pass.** At 19:14:21 no XenonStats process, no crash log
  for it, no preference file. `xbox-health.sh --no-gpu-suite --crashes 12`
  19:14:22 to 19:14:42: HEALTH PASS (the four desktop processes, crash logs
  12, no panic log, Ethernet `40ea39251d100c2cc70d30fe355eba09`, `say` 0).
- **Released** at 19:14:47. Left on the Xbox: `~/osx360-stats/XenonStats.app`
  only. Nothing loaded, no restart, the stick untouched; the `au5` boot of
  17:56 stays up.

### Summary of task 2

| Criterion | Result |
| --- | --- |
| 1 health before, after, after | PASS, PASS, PASS (crash logs 12 throughout) |
| 2 runs on 10.4.11 | pass |
| 3 figures against `top`, `vm_stat` | pass: 0.1 points, 1.1 MB |
| 4 one of six processors | answered: only the running one is counted (503, 516 ticks per 5 s) |
| 5 started over SSH, status item | pass: `CPU 50%  MEM 114M` in Tiger's menu bar (second start; the first was hidden by the screen saver) |
| 6 own time, resident size | pass: 0.051 % over 294 s, 0.046 % over 591 s; 3344 to 3360 KB |
| 7 whole machine with minus without | pass: -0.3 points (240 s each) |
| 8 quit, crash logs, release | pass; released 19:14:47 |

Not done: memory after 1 hour; the open menu (no hands at the console:
`menuNeedsUpdate:` and the menu's lines are still not seen on either system).

### Next step

Wait for the lead's task 3. Proposed: the open menu seen once (on the G5 or
the Xbox, with the owner's hands or a picture), the hour's memory reading,
then the next sources (`load`, `net`, `disk`) and the menu's settings
(DESIGN.md, 12). Nothing of this thread runs on the Xbox; the bundle stays in
`~/osx360-stats/`.

## 2026-12-06 19:18 to 19:31, task 3: the other sources and a text mode (host lane)

The lead's task of 19:16 (`coordination/notes/stats.md`): the sources
`load`, `net`, `disk` and `smc`, each with the five states; a text mode that
prints exactly the menu's lines; built and checked on the G5. Not in it:
the Xbox (off from 19:25), a login item, CI, a settings window.

### Pass criteria (written 19:19, before the build)

1. **Build:** `make rebuild` from clean on the G5: 0 warnings (`-Werror`),
   exit 0, the AltiVec scan 0 in the program and at least 1 in the control.
2. **Unit test** (`make test`, a separate program, never linked into
   XenonStats): every case passes. Cases: the network counters' 32-bit wrap;
   the first sample "warming"; the disk's 64-bit counters; `smc` with no
   driver, with the poll off, with values (65 from 6472 hundredths, 64 from
   6449), stale after 3 x `SMCSensorSeconds` without a new reply, and OK
   again when the replies move; the units of rates, sizes and uptime.
3. **Text mode:** `XenonStats --menu` prints the menu bar text and every
   line of the menu, from the same function that fills the menu
   (`xs_format_menu`), separators and "Quit XenonStats" included.
4. **`load`:** the three load averages within 0.05 of `sysctl vm.loadavg`
   read in the same second; the uptime within 1 minute of `uptime`.
5. **`net`:** the counters as read equal `netstat -ib`'s for the same
   interface, within the bytes that pass between the two reads (at most
   64 KB); with 20 MB sent to the G5 inside a 10 s interval, the receive
   rate within 10 % of what two `netstat -ib` reads give for that interval.
6. **`disk`:** total and free space within 0.1 GB of `df -k /`. Throughput:
   either from the public `Statistics` property of the disk's
   `IOBlockStorageDriver` (then: the counters equal `ioreg`'s within what
   is written between the reads, and a 64 MB write with `sync` inside a 10 s
   interval shows a write rate between 4 and 9 MB/s), or "missing".
7. **`smc` on the G5:** the line says "no sensor data (no XenonSMC driver on
   this machine)" and the menu bar shows no temperature. The other two
   paths are tested only by the unit test (2); on hardware they wait for the
   Xbox.
8. **Own share on the G5 over 5 minutes (method check):** at most 0.20 % of
   one processor (task 1: 0.070 %), resident size growing by at most 256 KB;
   the program quit afterwards.

### What was built

- Sources `xs_load.c` (`getloadavg`, `kern.boottime`), `xs_net.c`
  (`getifaddrs`, the `AF_LINK` entry's 32-bit `if_data` counters; the
  difference in unsigned 32-bit arithmetic, right across one wrap per
  interval), `xs_disk.c` (`statfs("/")`; throughput from the public
  `Statistics` property of the `IOBlockStorageDriver` above the device of
  `/`, found once by `IOBSDNameMatching` and a walk up the service plane),
  `xs_smc.c` (the `XenonSMC` service found once, then
  `IORegistryEntryCreateCFProperty` per key; no message, no connection, no
  property set), `xs_self.c` (`getrusage`, the clock, all sources
  together). Rates and staleness in pure functions (`xs_net_update`,
  `xs_disk_update_rate`, `xs_smc_update`).
- `xs_format_menu`: the menu's 13 lines (two separators), used by the menu
  (`menuNeedsUpdate:`) and by the new text mode `XenonStats --menu`, which
  also prints the menu bar text, the last separator and "Quit XenonStats".
  The menu bar shows the processor's temperature (`  65°`, `  [65°]` when
  stale) only while the values exist.
- Paces in the program: processor, memory, network every tick; disk every
  30 s; sensors every `SMCSensorSeconds`; load, uptime and own share when
  the menu opens. `--sample` now prints every source and the raw counters.
- `test/xs_test.c`, `make test`: the unit test, a separate program.
- `DESIGN.md` brought in line (the menu as built, the paces, the files, the
  tests).

### Results (G5, Mac OS X 10.5.8, 19:23 to 19:30)

- **1, build: pass.** `g5-build.sh rebuild` at 19:23: 0 warnings
  (`-Werror`), exit 0. Executable `d8308d913b3a6369d2f15c9811a2c839`,
  Mach-O `ppc750`; `otool -L` adds IOKit 275 (the 10.4u SDK's) to task 1's
  list. AltiVec scan: **4242 instructions, 0 AltiVec**; the control 2.
  `nm -u` from IOKit: `IOBSDNameMatching`, `IOObjectConformsTo`,
  `IOObjectRelease`, `IORegistryEntryCreateCFProperty`,
  `IORegistryEntryGetParentEntry`, `IOServiceGetMatchingService`,
  `IOServiceMatching`: no `IOServiceOpen`, no `IOConnect*` (no user client
  anywhere in the program).
- **2, unit test: pass, 46 cases, 0 failed** (in `make rebuild`). Among
  them: 8192 bytes in 1 s across the wrap from `0xFFFFF000` to `0x1000`; the
  first sample "warming"; 64-bit disk counters above 4 GB; `smc` no driver,
  poll off, 6472 → 65 and 6449 → 64, 30 s without a reply still OK and 31 s
  stale (poll 10 s), OK again on a new reply; the menu lines and the menu
  bar text of each `smc` path; units.
- **3, text mode: pass.** `XenonStats --menu --interval 2` at 19:23:23
  printed the menu bar text, all 13 lines and "Quit XenonStats" (in
  `DESIGN.md`, 2, "As built").
- **4, `load`: pass.** Same second: `load 0.18, 0.17, 0.16` against
  `vm.loadavg: { 0.18 0.17 0.16 }` (difference 0); `Up 2 h 45 min` against
  `uptime`'s `up 2:45`.
- **5, `net`: pass.** The program chose `en1` (the G5's active interface;
  `en0` shows 0 bytes in). `--sample --interval 10 --interface en1` with
  20 MB sent from this PC to the G5 inside the interval (0.96 s):

  ```
  netstat before (t 1796581425.05): en1 Ibytes 24633558  Obytes 4061241
  XenonStats 19:23:55: net ok en1 in 2235581 B/s out 43369 B/s (counters 46990146 4495278)
  netstat after  (t 1796581435.29): en1 Ibytes 46990146  Obytes 4495836
  ```

  Counters: in equal (46990146), out 558 bytes apart (traffic between the
  reads; limit 64 KB). Rate: 2235581 B/s over the program's 10 s = 22.36 MB,
  `netstat`'s difference 22356588 bytes = 22.36 MB over its 10.24 s bracket
  (2183260 B/s, 2.4 % lower only because the bracket is longer; limit 10 %).
- **6, `disk`: pass.** Space at 19:23:25: `83.5 GB used of 238.3 GB,
  154.6 GB free` against `df -k /`: 249927984 KB (238.35 GB), used 87565012
  KB (83.51 GB), available 162106972 KB (154.60 GB). Throughput: the driver
  under `disk0s3` publishes `Statistics` (the G5 has three
  `IOBlockStorageDriver`s). A 64 MB `dd` with `sync` inside a 10 s
  interval: `rate ok read 5325 B/s write 6734694 B/s (counters 389113344
  312356864)`; `ioreg` right after: `Bytes (Read)` 389113344, `Bytes
  (Write)` 312356864 (equal); write 6.42 MB/s (limit 4 to 9). The test
  file was deleted.
- **7, `smc` on the G5: pass.** `Temperatures: no sensor data (no XenonSMC
  driver on this machine)`, `Fan target: --`, and no temperature in the
  menu bar. The other two paths (poll off, values) and staleness are tested
  only by the unit test; on hardware they wait for the Xbox.
- **The program in the G5's menu bar:** `open` over SSH at 19:24 (pid 1908);
  the window server lists its window at the status level, 146 x 22 pixels;
  the capture at 19:24:32 shows `CPU 13%  MEM 598M` and no temperature
  (crop outside git: shared notes folder, `stats-g5-menubar-task3.png`,
  `d471d3e83e48a723a8ebe8d7df4535f7`).
- **8, own share on the G5 over 5 minutes: pass.** pid 1908, 19:24:51 to
  19:29:51 (G5 load 0.36 at the start, 0.12 at the end): `time` 0:00.12 to
  0:00.38, **0.26 s in 300 s = 0.087 % of one processor** (limit 0.20 %;
  task 1's skeleton 0.070 %: the network every tick, the disk every 30 s
  and the registry reads add about a quarter); resident 3112 KB both
  times. Quit at 19:29:51 (`kill -TERM`); no process after.

### Summary of task 3

| Criterion | Result |
| --- | --- |
| 1 build from clean, checks | pass: 0 warnings, 0 AltiVec in 4242 instructions |
| 2 unit test | pass: 46 cases, 0 failed |
| 3 text mode | pass: menu bar text, 13 lines, Quit |
| 4 `load` | pass: load averages equal, uptime equal to the minute |
| 5 `net` | pass: counters equal, rate within 2.4 % of `netstat` |
| 6 `disk` | pass: space within 0.01 GB of `df`; counters equal to `ioreg`; 64 MB write shown as 6.42 MB/s |
| 7 `smc` on the G5 | pass: "no XenonSMC driver"; the other paths only in the unit test |
| 8 own share, G5, 5 min | pass: 0.087 %, resident flat |

Left on the G5: `~/osx360-build/stats/src/` (copy and `build/`),
`~/osx360-build/stats/helper/`; XenonStats not running. Nothing on the Xbox
was touched in this task (it is off since 19:25).

### Next step

Wait for the lead's next task. Open, in order: on the Xbox at its next
start, this build by hand under the desk's claim (the figures of all
sources against Tiger's `top`, `vm_stat`, `netstat -ib`, `df`, `ioreg`;
whether the USB disk's driver publishes `Statistics`; the open menu seen
once; the memory after one hour; the `smc` "poll off" path on the default
boot); the values path of `smc` only on a boot with the poll on. Then the
settings in the menu (interval, what the menu bar shows, the interface).

## 2026-12-06 19:33 to 20:04, task 4: the settings, the README, the Xbox's next slot prepared (host lane)

The lead's task of 19:31 (`coordination/notes/stats.md`): the settings in
the menu (interval, what the menu bar shows, the network interface), kept in
the preferences, a wrong or missing value falling back to the default,
tested by the unit test and the text mode; `README.md` for the owner; the
Xbox's next slot as one script, prepared and not run, refusing without the
desk's claim, with its criteria here now; a clean build on the G5. The Xbox
is off since 19:26; nothing runs on it in this task.

### Pass criteria for the host part (written 19:38, before the code)

1. **Build:** `make rebuild` from clean on the G5: 0 warnings (`-Werror`),
   exit 0; the AltiVec scan 0 in the program, at least 1 in the control.
   `nm -u`: still no `IOServiceOpen` and no `IOConnect*`; the preferences
   only through `CFPreferencesCopyAppValue`, `CFPreferencesSetAppValue` and
   `CFPreferencesAppSynchronize` of the program's own domain.
2. **Unit test:** every case passes, task 3's 46 and new ones: the defaults
   (2 s; CPU, memory, temperature on; network off; interface automatic);
   each key's right values used; wrong values back to the default and named
   (`Interval` 7, 0, -2, 2.5, "abc", an array; `ShowCPU` 2 and "maybe";
   `NetworkInterface` "en 0", "EN0", 16 characters, a number); the
   conversion of a number, a boolean, a text, an array and a date as the
   preferences give them; the menu bar text with each switch, and
   "XenonStats" when nothing is left to show; the settings' items, their
   check marks, and choosing one changes exactly that setting.
3. **Text mode, no preference file** (G5, `CFFIXED_USER_HOME` pointing into
   `~/osx360-build/stats/`): the "Preferences" line says "default" for all
   six keys; the menu shows "Update every 2 s" with 2 s checked, CPU,
   memory and temperature checked, network not, the interface automatic;
   exit 0.
4. **Text mode, right values** written there by `defaults` (`Interval` 5,
   `ShowCPU` no, `ShowNetwork` yes, `NetworkInterface` en1): all four used
   ("set"), the menu bar text without `CPU` and with `NET`, 5 s checked,
   en1 checked. **Wrong values** (`Interval` 7, `ShowMemory` "maybe",
   `NetworkInterface` "en 1"): each back to its default and named "wrong";
   exit 0. No preference file of XenonStats in the G5's
   `~/Library/Preferences` before or after.
5. **The program on the G5:** `open` over SSH starts it; at the start it
   builds the whole menu, settings included (the code a click would run,
   without the click); the status item is seen in a capture with the
   default text; no crash log; quit afterwards. Choosing a setting with a
   click is not tested by hand here (no hands at a console); its logic is
   in the unit test (2).
6. **README.md:** what it shows, how to build, how to start and quit it on
   the Xbox by hand, what each "missing" line means, what it never does;
   short and plain.
7. **The slot script** (`xbox-slot.sh`): `bash -n` clean; with the desk
   free it refuses (exit 1) before it contacts any machine (tested now);
   a trial against the G5 (`XS_SLOT_HOST=g5`, the hour shortened to
   120 s, no claim and no health check, which are for the Xbox) runs every
   other step and its comparisons say PASS.

### Pass criteria for the Xbox's next slot (written 19:39; the slot is not run in this task)

The script is `tools/stats/xbox-slot.sh` (`start`, `shot`, `finish`); it
writes everything into `tools/stats/build/xbox-slot-<time>/` on this PC.
The slot takes about 66 minutes: about 5 minutes of checks, the hour
(the claim held, not quiet: other threads may look), 1 minute to finish.
It needs no restart and does not touch the boot stick.

- **S0, the claim:** `start`, `shot` and `finish` refuse (exit 1) unless
  `desk.sh check stats` passes, before they contact the Xbox.
- **S1, health before:** `xbox-health.sh --no-gpu-suite`: HEALTH PASS; the
  crash-log count N kept for S13.
- **S2, the state:** `desk.sh state stats` in the output (the boot, the
  profile's mkext, whether the driver cache was used).
- **S3, the build:** no XenonStats running; the G5's bundle copied to
  `~/osx360-stats/XenonStats.app`; the executable's MD5 on the Xbox equals
  the G5's.
- **S4, `cpu` and `mem`:** `--sample --interval 5 --count 1` beside
  `top -l 2 -s 5`: the busy share within 3 points of `top`'s second
  sample; 450 to 550 ticks (one processor at 100 Hz); wired, active,
  inactive and free each within 2 MB of `vm_stat` read right after.
- **S5, `load`:** the three load averages of `--menu` within 0.05 of
  `sysctl vm.loadavg` read right after; the uptime within 1 minute of
  `kern.boottime`.
- **S6, `net`:** the interface chosen by itself is the one with the Xbox's
  address; its counters within 64 KB of `netstat -ib` read right after;
  with 20 MB sent from this PC inside a 15 s interval, the receive rate
  times 15 s within 10 % of `netstat -ib`'s difference around it.
- **S7, `disk` space:** total and free within 0.1 GB of `df -k /`.
- **S8, `Statistics` on the USB disk** (a finding either way): (a) the
  driver of the disk under `/` publishes it: the program's counters within
  1 MB of that driver's in `ioreg`, and a 32 MB write with `sync` inside a
  10 s interval shows between 32 and 40 MB written (rate times 10 s); or
  (b) it does not: the line says "no throughput (its driver publishes no
  statistics)" and `ioreg` shows no `Statistics` for that disk. Pass when
  the program and `ioreg` agree.
- **S9, `smc`:** `ioreg -r -c XenonSMC` (a read of the registry; nothing
  goes to the controller). On the default boot expected: the node without
  `SMCTempCPU`, and the program says "no sensor data (XenonSMC's sensor
  poll is off)" with no temperature in the menu bar. On a boot with the
  poll on: the four temperatures equal the keys' hundredths rounded, the
  fan target equal to `SMCFanTargetRaw`. Without the node: "no XenonSMC
  driver". Pass when the program's path and values match the registry.
- **S10, text mode on Tiger:** `--menu` exits 0; no preference file of
  XenonStats on the Xbox, and the "Preferences" line says "default" for
  all six keys; the menu bar text, 13 lines, the three settings items with
  their choices, "Quit XenonStats".
- **S11, the hour:** the end time printed before the program starts;
  `open` starts it; a capture shows the status item; a recorder on the
  Xbox (`/tmp/osx360-stats-slot/`) writes `ps` of the program every
  5 minutes, 13 readings. Pass: resident at most 8192 KB; at most 256 KB
  more at 60 minutes than at 5 minutes; its own time over the hour at most
  7.2 s (0.20 % of the processor).
- **S12, the open menu (for the owner's click, not run by the script):**
  the owner clicks the status item once while the hour runs;
  `xbox-slot.sh shot` takes the picture. Recorded as seen or not seen; a
  crash fails.
- **S13, finish** (`finish`, at or after the end time): XenonStats quit with
  `kill -TERM`, no XenonStats process after 5 s, no crash log of it;
  `xbox-health.sh --no-gpu-suite --crashes N`: HEALTH PASS; the temporary
  folder on the Xbox removed; `~/osx360-stats/XenonStats.app` stays; no
  preference file unless the owner chose a setting in S12.

**Amendment (decided while writing the script, before its first trial at 19:51):** S8 (a)'s write check
becomes: the write rate times 10 s within 10 % of the driver's
`Bytes (Write)` difference in `ioreg` read around the interval, and that
difference at least 32 MB. The fixed band "32 to 40 MB" could fail for no
fault: the interval runs a little longer than 10 s, so rate times 10 s
understates what was written.

### What was built

- **The settings** (`src/xs_settings.c`, `src/xs_settings.h`): six keys in
  the program's own domain (`Interval` 2, 5 or 10; `ShowCPU`,
  `ShowMemory`, `ShowTemperature`, `ShowNetwork`; `NetworkInterface`). The
  rules are plain C on text: a missing key is the default; a value the
  menu does not offer is the default too and is kept as "wrong" for the
  report. `src/xs_prefs.c` reads and writes them through CoreFoundation
  (`CFPreferencesCopyAppValue`, `CFPreferencesSetAppValue`,
  `CFPreferencesAppSynchronize`, the program's domain only) and turns each
  value into text first (a number as digits, a boolean as 1 or 0, any other
  type as `<CFArray>` and so on), so the program and the text mode share
  one set of rules.
- **The menu bar text** takes the switches: `CPU 12%  MEM 96M  NET
  1.2K/350B  65°`, the parts in that order; `XenonStats` when nothing is
  left to show, so the item can still be clicked.
- **The menu:** after the 13 lines a separator, three items with submenus
  ("Update every 2 s", "Show in the menu bar", "Network interface:
  automatic (en1)") built from `xs_format_settings`, a separator, Quit. A
  choice writes its one key; an interval change restarts the timer and the
  paces; an interface change starts the network rate again. The program
  builds the whole menu once at the start (what a click runs) and again
  each time it opens. A wrong preference at the start goes once to the
  console log.
- **The text mode** `--menu` reads the preferences as the program does,
  prints a "Preferences:" line (each key, its value, set, default or
  wrong), the menu bar text, the 13 lines, the settings' items (a submenu's
  title ends in ` >`, its choices follow indented, `*` = checked) and Quit.
  `--interval` and `--interface` replace the settings for that run only;
  `--sample` reads no preferences (a fixed measuring tool).
- **`README.md`** for the owner.
- **`xbox-slot.sh`**: the next Xbox slot, S0 to S13 (`start`, `shot`,
  `finish`), refusing without the desk's claim before it contacts any
  machine; output into `build/xbox-slot-<time>-<host>/` (outside git).

### Results (G5, Mac OS X 10.5.8, 19:43 to 20:02; note to the lead 20:03)

- **1, build: pass.** `g5-build.sh rebuild` at 19:43: 0 warnings
  (`-Werror`; the first try at 19:43 stopped on one, a `char (*)[16]`
  passed as `const`, fixed), exit 0. Executable
  `0cf39db24ab3fe15fd6b06aed1421cb9`, Mach-O `ppc750`; `otool -L` as in
  task 3. AltiVec scan: **6035 instructions, 0 AltiVec**; the control 2.
  `nm -u`: `CFPreferencesAppSynchronize`, `CFPreferencesCopyAppValue`,
  `CFPreferencesSetAppValue`, and from IOKit the same seven reads as in
  task 3: no `IOServiceOpen`, no `IOConnect*`. Built again from clean at
  20:02 after the write test was added (below): the same executable,
  `0cf39db24ab3fe15fd6b06aed1421cb9`, 6035 instructions, 0 AltiVec.
- **2, unit test: pass, 151 cases, 0 failed** (20:02; task 3's 46 and 105
  new):
  the defaults; right values (`Interval` "5", "10"; `ShowCPU` "0", "YES";
  `ShowMemory` "false"; `ShowNetwork` "1"; `NetworkInterface` "en1",
  "bridge0", "", 15 characters); wrong ones back to the default (`Interval`
  "7", "0", "-2", "2.5", "abc", "<CFArray>", "0010"; `ShowCPU` "2";
  `ShowNetwork` "maybe"; `NetworkInterface` "en 0", "EN0", 16 characters,
  "5", "en"); the report line; the CoreFoundation values 5, -2, 2.5, true,
  false, "en3", an array (`<CFArray>`), a date (`<CFDate>`), a text too
  long; the menu bar text with each switch, `XenonStats` with none and with
  only a missing temperature, `NET ..` and `NET --`; the short rates; the
  settings' 13 items with two interfaces and their check marks, 14 with an
  interface not up; each choice changes exactly its own setting, a second
  choice of the same interval nothing, an item with a submenu nothing.
  Added at 20:00, after the criteria: **the writing of the preferences**
  (8 cases), by the program's own `xs_settings_write`, into
  `build/test-home` (`make test` sets `CFFIXED_USER_HOME` there; without
  it the test writes nothing and fails): six keys written, the file in
  that home, all read back as set (10 s, memory and network, en3),
  "automatic" removes its key, everything removed at the end. XenonStats
  files in the G5's `~/Library/Preferences`: 0 before and after.
- **3, text mode, no preference file: pass** (19:44:29,
  `CFFIXED_USER_HOME=~/osx360-build/stats/prefhome`; checked first that
  `defaults` then writes there and not into `~/Library/Preferences`):
  `Preferences: Interval 2 (default), ShowCPU yes (default), ShowMemory yes
  (default), ShowTemperature yes (default), ShowNetwork no (default),
  NetworkInterface automatic (default)`; `Menu bar: CPU 4%  MEM 596M`;
  `Update every 2 s >` with `* 2 s`; CPU, Memory, Temperature checked,
  Network not; `Network interface: automatic (en1) >` with `* Automatic`,
  then en0, en1, fw0; exit 0.
- **4, text mode, right and wrong values: pass.** Right (19:44:32; `defaults
  write` `Interval -int 5`, `ShowCPU -bool NO`, `ShowNetwork -bool YES`,
  `NetworkInterface en1`): all four "(set)", `Menu bar: MEM 595M  NET
  317B/195B`, `* 5 s`, CPU unchecked, Network checked, `Network interface:
  en1 >` with `* en1`; the two samples 5 s apart. Wrong (19:44:37;
  `Interval -int 7`, `ShowMemory maybe`, `NetworkInterface "en 1"`):
  `Interval 2 (wrong: "7")`, `ShowMemory yes (wrong: "maybe")`,
  `NetworkInterface automatic (wrong: "en 1")`, the others as set; `* 2 s`,
  Memory checked, `* Automatic`; exit 0 each time. XenonStats files in the
  G5's `~/Library/Preferences`: 0 before and after; the test file is in
  `~/osx360-build/stats/prefhome/` only.
- **5, the program on the G5: pass.** `open` over SSH at 19:44:52 (pid
  2317, 3120 KB), the start built the whole menu, settings included; the
  window server lists its item at x 458, 146 x 22 pixels; the capture at
  19:45:00 shows `CPU 6%  MEM 597M` (crop outside git: shared notes folder,
  `stats-g5-menubar-task4.png`, `0dbe7707e883f152b6a53adf0038438d`). Quit
  at 19:45:21 (`kill -TERM`, 0:00.12, 3124 KB): no process after 3 s, no
  crash log, no preference file. **Not tested:** a choice made with a
  click (no hands at the G5). What a choice runs is tested in parts: its
  logic and the writing of its key in the unit test (2), the timer's
  restart only by reading the code.
- **6, README.md: written** (what it shows, build, start and quit on the
  Xbox, a table of the "missing" lines, what it never does).
- **7, the slot script:** `bash -n` clean (no `shellcheck` on this PC).
  **S0 before the trials, the desk free: pass**: `start`, `shot` and `finish` each
  print "refused: the stats thread does not hold the Xbox" and exit 1, with
  fake `ssh` and `scp` first in `PATH` recording 0 calls, and no output
  folder made. **Trials against the G5** (`XS_SLOT_HOST=g5`, the hour
  120 s with readings every 30 s):
  - Trial 1 (19:51:53): the copy to the G5 failed (the new `scp` speaks
    SFTP, and the G5's old server cannot resolve a folder not yet there):
    the bundle now goes by `tar` over SSH.
  - Trial 1 again (19:52:02): S3, S4, S6 counters, S7, S8, S9, S10, S11,
    S13 PASS; two faults of the script, not of the program: S5 read the
    boot time from `usec = 0` (a greedy pattern), and S6's rate check
    compared "0,9" as text (this PC's locale prints decimal commas; the
    rate itself was within 0.03 % of `netstat`). Fixed: an anchored
    pattern and `LC_ALL=C`. `finish` also exited 1 on its last line; fixed.
  - Trial 2 (19:55:24): S5 PASS; S6's rate empty: on 10.5 `nohup` refused
    ("can't migrate to background session"). The background jobs now run
    without `nohup` and ignore SIGHUP themselves.
  - Trial 3 (19:58:42), every step: see below.
  - **Trial 3 (19:58:42 to 20:01:52): every step PASS.** S3 the copy
    (`0cf39db2…`); S4 busy 5.1 against `top` 5.27, 1017 ticks in 5 s on 2
    processors, wired 392/391.6, active 204/202.5, inactive 52/52.0, free
    9067/9068.2 MB; S5 load equal to `vm.loadavg`, up 200 min against 200;
    S6 `en1`, the interface of the SSH address (IPv6), counters equal to
    `netstat`, 20 MB in 0.9 s: 1491057 B/s x 15 s = 22365855 bytes against
    `netstat`'s 22373214 (0.03 %); S7 space equal to `df` to the MB; S8 (a)
    `disk0` publishes `Statistics`, counters equal to `ioreg` (write 4 KB
    apart), the 32 MB write 33702800 bytes against `ioreg`'s 33708032;
    S9 "no XenonSMC driver"; S10 32 lines, six "(default)"; S11 5 readings
    over 120 s, resident 3116 to 3124 KB, 0.11 s = 0.092 %; S13 no process
    after quit, no crash log, no preference file, the temporary folder
    removed. Not run in a trial (the Xbox's alone): the claim's pass, S1,
    S2, the health after, the captures S11 and S12.

  On the G5 the trials leave `~/osx360-build/stats/slot-trial/XenonStats.app`
  only; this PC keeps their output in `tools/stats/build/` (outside git).

### Summary of task 4

| Criterion | Result |
| --- | --- |
| 1 build from clean, checks | pass: 0 warnings, 0 AltiVec in 6035 instructions; preferences only by the three CoreFoundation calls |
| 2 unit test | pass: 151 cases, 0 failed (the writing of the preferences added at 20:00) |
| 3 text mode, no preference file | pass: all six default |
| 4 text mode, right and wrong values | pass: right ones set, wrong ones back to the default and named |
| 5 the program on the G5 | pass: `CPU 6%  MEM 597M`, the menu built at the start; a choice with a click not tested |
| 6 README.md | written |
| 7 the slot script | pass: refuses without the claim (0 calls); trial 3 against the G5 PASS in every step |

The slot is ready, not run: `tools/stats/xbox-slot.sh start` under the
desk's claim (about 3 minutes of checks, then the hour; the end time is
printed first), `shot` after the owner's click, `finish` after the end
time, then the release. It needs the Xbox up, nothing else; a sitting only
if the owner is to click the menu (S12), which is the one part that needs
hands.

### Next step

Wait for the lead's next task. Ready: the Xbox slot (`xbox-slot.sh`, S0 to
S13 above), about 66 minutes under the claim, not quiet, no restart; the
owner's one click for S12 during the hour. After it: the `smc` values path
on a boot with the poll on.

## 2026-12-06 22:36 to 23:39, the Xbox slot (queue entry 30): `xbox-slot.sh` on Tiger

The lead's go of 22:36 (`coordination/notes/stats.md`); the criteria S0 to
S13 above (19:39, amended before any run). State: the **T1 boot of
22:33:11**, an eject start of `RF1TBR.ELF`, **not the base state** (the
firmware declares a time base of 49,875,000 Hz, `hw.tbfrequency 49875000`);
drivers as the default `rfsh1` (`XRF1.MKE`; XenonSMC 0.0.5d1, sensor poll
off); nothing loaded by hand; one processor; the driver cache used
(`BootXCacheHits 0xc2`); 64684 free pages (the lead). During the hour:
the lead's clock looks, one SSH look every 10 minutes (date, ps, ntpq). The
owner at the console from 22:41 to at least 22:44.

- **Claim** 22:36 (`desk.sh claim stats`, not quiet). `start` 22:36:17.
- **S1 PASS** (health before 22:36:26, crash logs 12). **S2** recorded
  (booted 22:33:11, `kboot.conf` `e3929a85…` default `rfsh1`, the seven
  project drivers, 1 processor running, no panic log). **S3 PASS**
  (`0cf39db24ab3fe15fd6b06aed1421cb9` in `~/osx360-stats`).
- **S4 PASS:** busy 35.2 against `top` 36.5; 500 ticks in 5 s, 1 running;
  wired 41/41.4, active 47/46.4, inactive 146/145.7, free 38/38.5 MB.
- **S5 PASS:** load 0.82, 0.70, 0.32 equal to `vm.loadavg`; up 3 min against
  3 min.
- **S6 PASS:** `en3`, the interface of the SSH address; counters equal to
  `netstat -ib` (in 18538002, out 18308456); 20 MB sent in 3.6 s: 1471240
  B/s x 15 s = 22068600 bytes against `netstat`'s 22080816 (0.06 %).
- **S7 PASS:** `disk2s10`, total 114334 MB and free 95409 MB against `df`'s
  114334 and 95408.
- **S8 and S9: FAIL at 22:37 by a fault of the script, then PASS at 22:39.**
  Tiger's `ioreg` has no `-r`, and its `-l` stops with "can't obtain
  properties" long before the disks and XenonSMC; the trials on 10.5 could
  not show it. Fixed in the script: one class at a time (`ioreg -c
  XenonSMC`; `-c IOMedia` and `-c IOBlockStorageDriver` paired by their
  place in the tree, a whole disk's media being the object right after its
  driver). `xbox-slot.sh recheck` (new: S5, S7 to S10 again, the running
  program untouched) at 22:39:03: S5, S7, S10 PASS again;
  **S9 PASS:** the XenonSMC node without `SMCTempCPU`, the program says
  "no sensor data (XenonSMC's sensor poll is off)", no temperature in the
  menu bar; **S8 (a) PASS: the USB disk's driver publishes `Statistics`**:
  counters read 111462400/111462400, write 32231936/32240128
  (program/`ioreg`); the 32 MB write with `sync`: 3415034 B/s x 10 s =
  34150340 bytes against `ioreg`'s 34628608 (1.4 %).
- **S10 PASS:** no preference file before the click; six "(default)"; 30
  lines from "Preferences" to Quit (one interface listed, `en3`).
- **S11:** the end time printed first (23:37:25); `open` 22:37:20, pid 1367;
  the capture shows `CPU 41%  MEM 89M` left of the volume and the clock
  (crop of the menu bar, outside git). **PASS:** 13 readings over 3602 s;
  resident 3392 KB at the start, 6120 KB at 5 min (after the menu was
  opened), at most 6228 KB, 4468 KB from 23:07, 4472 KB at the end; own
  time 1.21 s = **0.034 %** of the processor (limit 0.20 %).
- **S12, the open menu: seen.** The owner, in the lead's thread at 22:41:
  "I clicked the stats text, the menu is open". The picture at 22:41:49
  (`build/xbox-slot-20261206-223617-xbox/s12-shot-224144-menu.png`, the
  menu only, 638 x 366, `952386d5c29a33e626a121d0c623ddf4`, outside git)
  shows under `CPU 38%  MEM 106M` every line as designed: Processor 35 %
  (user 1 %, system 34 %); "1 of 6 processors running; load 0.21, 0.54,
  0.36"; Memory 105 MB in use of 272 MB; Network (en3); Disk (/) 18.2 GB
  used of 111.7 GB; "Disk disk2s10: read 0 B/s, write 1.5 KB/s"; Up 7 min;
  "Temperatures: no sensor data (XenonSMC's sensor poll is off)"; "Fan
  target: --"; "XenonStats itself: 0.14% of a processor (0.3 s in 4 min;
  120 samples, 105 text changes)"; the three settings items; Quit. No
  crash. **A choice by hand:** the owner at 22:44, "I chose Update every
  5 s". Seen at 22:44:40: the program wrote
  `~/Library/Preferences/io.github.blub3.osx360.XenonStats.plist` at 22:43,
  `{Interval = 5; }`. The pace followed: its own time grew 0.29 s in the
  first 5 minutes (2 s pace, the menu opened), then 0.05 to 0.07 s per 5
  minutes from 22:47.
- **S13 PASS** (`finish` 23:37:56): XenonStats quit, no process after 5 s,
  no crash log of it; health after with `--crashes 12`: HEALTH PASS (crash
  logs 12); `/tmp/osx360-stats-slot` removed; the preference file stays
  (the owner's choice). `finish` exits 1 only because `results.txt` still
  holds the first S8 and S9 lines.
- **Released** 23:38. Left on the Xbox: `~/osx360-stats/XenonStats.app` and
  the preference file `{Interval = 5}`. Nothing loaded, no restart; the T1
  boot stays up.

### Findings

- The menu bar text changes almost every tick (105 changes in 120 samples
  at 2 s): the CPU figure moves. Its cost is within the measured
  0.034 %; no change needed.
- The resident size rises by about 2.7 MB when the menu is first opened
  (AppKit draws it) and falls back by 1.7 MB about 20 minutes later; no
  growth over the hour.

### Next step

Wait for the lead's next task. Open: the `smc` values path on a boot with
the poll on (the first boot that has it). The script's `ioreg` reads on
Tiger are now tested; its class pairing would need a look if a disk ever
had more than one driver above its media.

## 2026-12-07 06:47 to 06:54, task 5: the temperature lines, prepared for a boot with the poll on (host lane)

The lead's task at 06:47, after the owner's request at 06:40 in the lead's
thread ("the temperature readings today from XenosStats", that is
XenonStats). Host lane and the G5 only. Nothing on the Xbox but looks until
the lead names a boot with the poll on and the desk is mine.

### What XenonSMC publishes, from the source (read at 06:47)

- `main` `57f49da` (XenonSMC 0.0.5d2) and `platform/sc3-smc-watch`
  `325d348` (0.0.5d3, the `smcwr` profile's driver) publish the same keys
  on the `XenonSMC` node while the poll is on: `SMCTempCPU`,
  `SMCTempGPU`, `SMCTempEDRAM`, `SMCTempChassis` (hundredths of a degree
  Celsius, `((whole << 8) | fraction) * 100 >> 8`, 32 bits),
  `SMCFanTargetRaw` (the byte, 8 bits), `SMCTempReply` (16 bytes), and the
  counters `SMCSensorRequests`, `SMCSensorReplies`,
  `SMCSensorWriteFailures`, `SMCSensorSeconds` (2 to 300, default 10).
- `SMCSensorSeconds` appears when the poll starts; the temperatures appear
  at the first reply, about 1 s later (`kXenonSMCSensorFirstMS` 1000), and
  then once per poll, together with `SMCSensorReplies`.
- 0.0.5d3 adds `SMCAsyncMessages`, `SMCAsyncLast`,
  `SMCTempLimitCrossings`, `SMCTempOverLimit` (with limits set in its
  personality only); XenonStats does not read them. The personality key
  `XenonSMCSensorSeconds` is a different name from `SMCSensorSeconds`.
- The Xbox now (a look at 06:47:14 by its clock, eject boot of 06:29:36): XenonSMC
  0.0.5d1, no `SMC…` key at all; `~/osx360-stats/XenonStats.app` is the
  slot's build `0cf39db2…`; XenonStats not running.

### XenonStats against it

- **Names and units:** `xs_smc.c` reads exactly the four temperature keys,
  `SMCFanTargetRaw`, `SMCSensorSeconds` and `SMCSensorReplies`, as numbers,
  and takes the temperatures as hundredths. It shows whole degrees,
  rounded half up (`(v + 50) / 100`): the fraction byte's scale is still
  open (`docs/platform-log.md`), and either reading of it moves a value by
  less than one degree.
- **Stale:** when `SMCSensorReplies` has not moved for 3 polls (30 s at
  10 s): `(stale)` after the line, `[65°]` in the menu bar.
- **Missing:** no node: "no XenonSMC driver on this machine"; the node
  without the temperatures: "XenonSMC's sensor poll is off".
- **Found and changed (in this task, before the criteria):** with the poll on but no reply yet (the
  first second, or a controller that never answers) the program said "the
  poll is off", which is wrong. Now `SMCSensorSeconds` without the
  temperatures reads "no sensor data yet (XenonSMC's sensor poll is on, no
  reply so far)". And the text mode's `--sample` line now carries what the
  program read (`centi`, `fan`, `replies`, `age`, `every`), so the check
  can compare hundredths with `ioreg` exactly.
- **A driver swap on a running system:** the program finds the `XenonSMC`
  service once, at its start; after a swap it must be started again
  (README). The check script starts it fresh.

### Pass criteria (written 06:49, before the script and before any run)

The check is `xbox-temps.sh check` on a boot with the poll on, holding the
desk. Looks and the thread's own program only: nothing loaded, no restart,
nothing sent to the system controller.

- **T0** Without `desk.sh check stats` passing, the script exits 1 before
  any SSH call.
- **T1** Health before: `xbox-health.sh --no-gpu-suite` says HEALTH PASS;
  the crash log count is kept for T9.
- **T2** The state is recorded (`desk.sh state`, XenonSMC's `kextstat`
  line, the node's `SMC…` keys). Pass: the node has `SMCSensorSeconds` and
  `SMCSensorReplies` ≥ 1. Otherwise the script stops here: nothing copied,
  nothing started.
- **T3** The source, before XenonStats is judged against it: two `ioreg`
  reads 25 s apart. `SMCSensorReplies` grows by `25 / SMCSensorSeconds`
  rounded down, or one more (2 or 3 at 10 s);
  `SMCSensorWriteFailures` does not grow; each temperature is 20.00 to
  95.00 °C in both; the fan byte is 0 to 100. A FAIL stops the script.
- **T4** The build: XenonStats is not running; the G5's current build is on
  the Xbox (copied if its md5 differs); the md5 on the Xbox equals the G5's.
- **T5** The values, exactly: an `ioreg` read, `XenonStats --sample
  --interval 1 --count 1`, an `ioreg` read. A try counts when
  `SMCSensorReplies` is the same in both reads (no new value in between); at
  most 6 tries. In the first that counts: `smc ok reason 0`; the four
  hundredths equal `ioreg`'s exactly (difference 0.00 °C, inside the
  lead's 0.1 °C); fan, replies and `every` equal `SMCFanTargetRaw`,
  `SMCSensorReplies`, `SMCSensorSeconds`. FAIL if no try counts.
- **T6** The menu's text: `XenonStats --menu --interval 2` between two
  `ioreg` reads, the same rule for a try. The line `Temperatures (°C): CPU
  a, GPU b, eDRAM c, case d` has each value equal to `ioreg`'s hundredths
  rounded half up (so within 0.50 °C, and exact to the rule); `Fan target:
  N of 100 (the controller's own value); last reply A s ago, poll every P
  s` with N = `SMCFanTargetRaw`, P = `SMCSensorSeconds`, A ≤ 3; the `Menu
  bar:` line ends in the CPU's `a°`; no line says "no sensor data",
  "poll is off" or "(stale)".
- **T7** It follows the poll, 2 minutes: an `ioreg` read, `XenonStats
  --sample --interval 10 --count 12`, an `ioreg` read. Every line `smc ok
  reason 0` (never stale, never missing); `age` ≤ 21 s in every line (two
  polls and a second); `replies` never falls, and grows by 10 to 12 from the
  first line to the last (11 intervals of 10 s); the last line's `replies`
  lies between the two reads'; `ioreg`'s count grows by 11 to 13 over the
  run. Each value 20.00 to 95.00 °C, no step between two lines over
  5.00 °C, and at least one of the four changes in the 12 lines (not
  frozen; on 12-06 at idle every read differed by 0.02 °C or more).
- **T8** The program itself: `open ~/osx360-stats/XenonStats.app`; one
  process after 8 s; 25 s later (two polls at its pace) a screen capture,
  cut to the right half of the menu bar only (22 pixels high: no desktop
  picture, no window), and an `ioreg` read at once. Pass: the menu bar
  shows `CPU n%  MEM nM  T°` with T the read's `SMCTempCPU` rounded, ±1
  (the capture and the read are seconds apart). Judged by reading the
  picture; recorded here.
- **T9** Unless `--leave` (only on the lead's word, so the owner can see
  it): XenonStats quit, no process after 5 s. In both cases: no crash log
  of XenonStats; health after with `--crashes` from T1: HEALTH PASS; the
  temporary folder `/tmp/osx360-stats-temps` removed.

Not on the hardware: the stale path (it needs the controller to stop
answering; nothing is ever sent to it) and the "no reply yet" path (only
the first second after the driver starts). Both are covered by the unit
test.

### What was built

- `src/xs_smc.c`, `src/xs_sources.h`: the reason `XS_SMC_REASON_WAITING`
  (`SMCSensorSeconds` without the temperatures); `centi[]`, the hundredths
  as read.
- `src/xs_format.c`: the line "Temperatures: no sensor data yet
  (XenonSMC's sensor poll is on, no reply so far)"; the `--sample` line's
  `smc` part now `smc ok reason 0 centi 6472 6093 5645 3750 fan 27
  replies 32 age 0 every 10`.
- `test/xs_test.c`: 8 cases more (the waiting path, poll off after the keys
  go, the sample line).
- `xbox-temps.sh` (new): `check [--leave]` for T1 to T9, `judge DIR` to
  judge a run's files again on the PC. It reads the registry with `ioreg -c
  XenonSMC -w0` (Tiger has no `-r`); T5 and T6 retry until no new value lands
  between the two reads; the capture is cut to the menu bar's right half,
  22 pixels, and the whole picture is never kept.
- `README.md`: the new "missing" line; start again after a driver swap.
  `DESIGN.md`: the `smc` row, the test table, the file list.

### Results (PC and G5, 06:47 to 06:53)

- **Build** (G5, `g5-build.sh`, from clean): 0 warnings with `-Werror`;
  6097 instructions, 0 AltiVec (the control finds its 2); unit test
  **159/159**; md5 `388f078113e83c94c9e3fb7b611beeee`, the same in two
  clean builds. The G5's `--sample` line: `smc missing reason 1 centi 0 0
  0 0 fan -1 replies 0 age 0 every 10`.
- **T0 PASS** on the PC: without the claim, `check` exits 1 with 0 `ssh`
  and `scp` calls (counted through a shim) and makes no output folder.
- **The judges** on made-up files in the exact formats the unit test pins
  (`judge`): the good set passes T3, T5 (try 1 has a new value in between,
  try 2 counts), T6, T7; the bad set fails T5 (one hundredth off), T6
  (`(stale)`), T7 (replies fell, age 25 s).
- **T2 on Tiger's real output** (a second look before 06:53, the desk free): the
  Xbox's node now parses as "node yes, no `SMC…` key", so `check` would
  stop at T2 with nothing copied or started, as it should on this boot.
- **Trial on the G5** (`XS_TEMPS_HOST=g5 XS_TEMPS_COUNT=2`, exit 0): T4
  PASS (copied, md5 equal), T5, T6, T7 PASS on the no-driver path, T8 the
  program ran (pid 1628, no capture on 10.5), T9 PASS (quit, 0 crash logs,
  folder removed).
- **The build on the Xbox is not the current one** (`0cf39db2…`, the
  slot's); `check` copies `388f0781…` at T4, under the claim.

### Next step

Wait for the lead: a boot with the poll on (the `smcwr` profile, XenonSMC
0.0.5d3, poll every 10 s) and the desk. Then `desk.sh claim stats …`,
`tools/stats/xbox-temps.sh check` (about 6 minutes; `--leave` only on the
lead's word), read T8's picture, record T0 to T9 here, release.

## 2026-12-07 08:16 to 08:21, task 5 on the Xbox: `xbox-temps.sh check --leave` on rfsen

On the lead's word of 08:16 ("this is my word for xbox-temps.sh check
--leave"), after platform's release at 08:16. Claim 08:16, run 08:16:52 to
08:20:29. Criteria: T0 to T9 of the section before (written 06:49). They were
written for `smcwr` (XenonSMC 0.0.5d3); the boot was `rfsen` instead, main's
0.0.5d2 with the poll every 10 s, which publishes the same ten names
(checked in main `57f49da` at 08:05), so the criteria apply unchanged.

State (T2): rfsen's eject boot of 08:03:30 (`booted 12-07 08:03:30; firmware
handle 07e69a14; kboot.conf e3929a85… default=rfsh1; drivers: XenonPlatform
XenonPCI XenonFramebufferTest XenonSATA XenonEthernet XenonAudio XenonSMC;
processors running 1; no panic.log; driver cache used`). Not the base state
(the default rfsh1 with XenonSMC replaced). Branch `stats/menu-tool`,
XenonStats build md5 `388f078113e83c94c9e3fb7b611beeee` (`44d1f7f`).

### Results (exit 0, every criterion PASS)

| | Result | Numbers |
| --- | --- | --- |
| T0 | PASS | `desk.sh check stats` passed under the claim; the script went on (its refusal path was tested in the preparation, 06:47 to 06:53: 0 SSH calls) |
| T1 | PASS | health before 08:17:01: HEALTH PASS; 12 crash logs on the machine |
| T2 | PASS | XenonSMC 0.0.5d2; `SMCSensorSeconds` 10, `SMCSensorReplies` 81 |
| T3 | PASS | replies 81 → 83 in 25 s (+2, wanted 2 or 3); write failures 0 → 0; hundredths 6155 5792 5325 3459, then 6150 5788 5319 3451; fan 27 / 27 |
| T4 | PASS | the old build (`0cf39db2…`) replaced; on the Xbox now `388f0781…`, equal to the G5's |
| T5 | PASS | try 1 counted: ioreg 6147 5783 5316 3448, fan 27, replies 84, every 10; the program `smc ok reason 0 centi 6147 5783 5316 3448 fan 27 replies 84 … every 10`: difference 0.00 °C in all four |
| T6 | PASS | try 1: ioreg rounded 61 58 53 34; the menu `Temperatures (°C): CPU 61, GPU 58, eDRAM 53, case 34`, `Fan target: 27 of 100 (the controller's own value); last reply 2 s ago, poll every 10 s`; `Menu bar: CPU 36%  MEM 89M  61°`; no "no sensor data", "poll is off" or "(stale)" |
| T7 | PASS | 12 lines 10 s apart (08:17:47 to 08:19:37), every one `smc ok reason 0`, age 0 s in every line; the program's replies 85 → 96 (+11), ioreg's 84 → 96 (+12); CPU 61.67 → 60.90 °C (min 60.89, max 61.67), largest step 0.28 °C (CPU, the first interval); all four values changed |
| T8 | PASS | `open` at about 08:19:44, one process (pid 1539); capture at 08:20:19, the menu bar's right half reads `CPU 32%  MEM 89M  61°`, no brackets; ioreg's `SMCTempCPU` at the capture 6067 → 61: equal |
| T9 | PASS | `--leave`: one XenonStats process left running; 0 crash logs of XenonStats; health after with `--crashes 12`: HEALTH PASS (WindowServer, Finder, Dock, loginwindow; Ethernet 8 MiB round trip; `say` returned 0); `/tmp/osx360-stats-temps` removed |

The temperatures the menu bar showed against ioreg's (the lead asked for
these):

| When | XenonStats | ioreg (hundredths) |
| --- | --- | --- |
| T5 08:17:33 | CPU 61.47, GPU 57.83, eDRAM 53.16, case 34.48 (`--sample`) | 6147 5783 5316 3448 |
| T6 08:17:38 | CPU 61, GPU 58, eDRAM 53, case 34 (menu); menu bar `61°` | rounded 61 58 53 34 |
| T8 08:20:19 | menu bar `61°` (picture) | `SMCTempCPU` 6067 |

The machine cooled slowly during the run: CPU 66.63 °C at the lead's read
of 08:04, one minute after the desktop; 61.55 at 08:17; 60.67 at 08:20; the
case 40.19 → 34.59 → 33.84. Fan target 27 throughout.

Seen in passing, not a criterion: the processor was 32 to 33.5 % busy in
every T7 line, all of it system time (user 0.0 %), with nothing but
XenonStats started by hand. The same figure was recorded on 12-06 at 19:10
on rfsh1 (`cpu 32.5% (user 0.0%, system 32.5%`) before XenonSMC's poll
existed, so it is not the poll's cost.

The picture is kept outside git in
`build/xbox-temps-20261207-081652-xbox/t8-menubar.png` (960 × 22 pixels: the
right half of the menu bar only).

The owner, 08:20 in the lead's thread (desk log): "I see the temperatures in
the menu bar".

### Left on the Xbox

XenonStats 388f0781 running in the menu bar (pid 1539), started with `open`
for the owner; its preference is `Interval = 5` (5 s), set earlier and
unchanged. `~/osx360-stats/XenonStats.app` is the new build. Nothing loaded,
nothing sent to the controller, the boot stick untouched. Desk released
at 08:21.

### Next step

None open for the temperatures: the values path passed on the first boot
with the poll on. The stale and the "no reply yet" paths stay covered by the
unit test only. XenonStats stays running until the owner quits it (its
menu's last item) or the boot ends.

## 2026-12-11 12:31 to 12:32, the merge branch for `main` (host lane, the lead's request)

On the owner's word of 2026-12-11 10:13 for merges ("Yes please merge
whatever makes sense into main"), passed on by the lead with the rule of
decisions 29 and 30. Nothing on the Xbox.

- The tested state is `327a3e1`: its tools/stats/ is `44d1f7f`'s (the
  build tested in queue 31, md5 `388f0781…`) with only LOG.md added.
- `stats/main-xenonstats` `a108612`: `327a3e1` with `main` `a52188e`
  merged in (a merge commit), pushed. tools/stats/ is byte-identical to
  `327a3e1`, everything else to `a52188e` (`git diff` empty both ways).
- A clean build of it in the G5 folder `osx360-build/stats/main-merge/`:
  exit 0, 0 warnings, the AltiVec check and 159 of 159 unit cases pass,
  binary md5 `388f078113e83c94c9e3fb7b611beeee`, the tested one.

### Next step

The lead's check of the range and the merge into `main`. Nothing else
open in the `stats` thread.

## 2026-12-27 18:47 to 18:48, the burst: XenonStats against the default `l3t` (host lane)

The lead's message of 18:46, after the owner's words of 16:01 and 18:45:
the host part of this log's "Next step", by `coordination/burst-2026-12-27.md`.
The last "Next step" (the merge into `main`) is done: `575751c`, "Merge
the tested XenonStats" (2026-12-11), with tools/stats/ identical to
`327a3e1`. `main` `38a5f09` merged into this branch: `ccb6d2b`.

### Results (host and G5)

- **The source, unchanged since the test:** `main`'s tools/stats/ is
  `327a3e1`'s (`git diff` empty), and `main`'s XenonSMC is unchanged since
  `57f49da` (the 0.0.5d2 merge, `git diff` empty): the same ten names
  (`SMCTempCPU`, `SMCTempGPU`, `SMCTempEDRAM`, `SMCTempChassis`,
  `SMCFanTargetRaw`, `SMCTempReply`, `SMCSensorSeconds`,
  `SMCSensorRequests`, `SMCSensorReplies`, `SMCSensorWriteFailures`). By the
  stick's records (`THREADS.md`) the default `l3t`'s archive `XL3S.MKE`
  descends from `rfsen`'s by other drivers only (XenonAudio, XenonPE's
  thread mask, the two Xenos kexts), so its XenonSMC is the tested 0.0.5d2
  with the poll on. Read from records, not from the stick.
- **Three processors:** the processor line sums every processor's ticks
  (`HOST_CPU_LOAD_INFO`) and shows the share of the running ones, with
  `hw.activecpu` of `hw.ncpu` ("3 of 6 running" on `l3t`); a processor
  that was never started adds no ticks. `xbox-slot.sh`'s S4 already scales
  its tick count by the running processors (500 per processor in 5 s,
  ±50 each). `xbox-temps.sh` has no processor count in it. Nothing in
  either script assumes one processor.
- **The G5 (10.5.8):** `main`'s tools/stats/ built from clean in
  `osx360-build/stats/main-merge/`: exit 0, 0 warnings, 159 of 159 unit
  cases, binary md5 `388f078113e83c94c9e3fb7b611beeee`, the tested one.
- **Names:** `git grep` of `main`'s tools/stats/ for the owner's names and
  home paths: 0 hits.

Not shown: XenonStats has not run with three processors or with the Xenos
drivers loaded; every Xbox run so far had one processor.

### Next step

Needs the Xbox (a claim, no restart, about 10 minutes, on the default
`l3t`): `xbox-temps.sh check --leave` (T0 to T9 as written on 2026-12-07)
and `xbox-slot.sh`'s S4 (the processor share against `top` with three
processors), when the lead gives a slot. Nothing open on the host.
