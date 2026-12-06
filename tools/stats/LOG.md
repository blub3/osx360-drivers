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
  Actions tab. Told to the lead (`coordination/notes/lead.md`, 18:49); not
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
