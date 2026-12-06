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
