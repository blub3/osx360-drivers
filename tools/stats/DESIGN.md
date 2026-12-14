# XenonStats: design

The `stats` thread's design for a menu bar program that shows the state of
the Xbox 360 it runs on, under Mac OS X 10.4 (Tiger) and 10.5 (Leopard) on
PowerPC. Written 2026-12-06 for task 1 (`docs/threads/stats.md` in the
`osx360` folder). The log of the work is `LOG.md` next to this file.

## 1. What it is, and what it is not

- **One status item in the menu bar**, with a few short figures as text, and
  a menu under it with the details. Nothing else on the screen: no window,
  no Dock icon (`LSUIElement`), no graph, no animation.
- **User space only.** It reads public interfaces of the system
  (`host_statistics`, `sysctl`, `getifaddrs`, `statfs`, IOKit's registry).
  It loads nothing into the kernel, needs no `sudo`, installs nothing, and
  is not a login item. It is started by hand from its folder.
- **It never talks to the system controller (SMC).** Temperatures and the fan
  value are read only from properties that the `XenonSMC` driver itself
  publishes on its registry node. No user client, no message, no write.
- **It never shows a made-up value.** A figure that cannot be read is shown
  as missing ("no sensor data", "--"), with the reason in the menu.
- **The model is a kind of tool, not a product.** The idea (small figures in
  the menu bar, details in a menu) is common to many tools. This one uses
  none of another product's name, code, pictures or layout: it has one
  item, text only, and a plain system menu (`NSMenu`) with one line per
  figure.

**Name.** `XenonStats`, the working name of the brief. It fits the
project's `Xenon*` driver names and says what the program does. I keep it
unless the lead prefers another. Bundle identifier:
`io.github.blub3.osx360.XenonStats` (decided by the lead on 2026-12-06 at
18:51, `coordination/decisions.md`, 6: the account's own domain is
`blub3.github.io`; the drivers' `fish.goldfish64.osx360.*` belongs to the
drivers' first author). The preferences file is named after it.

## 2. What it shows

### The menu bar

Default, two figures (the processor's busy share over the last interval, and
the memory in use):

```
CPU 12%  MEM 96M
```

With the temperature switched on (only once the sensor values exist on the
node; otherwise the figure is left out of the menu bar, see 2.3):

```
CPU 12%  MEM 96M  65°
```

- `CPU`: user + system + nice ticks of all running processors over the last
  interval, divided by all ticks; whole percent, rounded.
- `MEM`: wired + active pages, in MB (1 MB = 1,048,576 bytes, as Mac OS X
  10.4 and 10.5 write it). Inactive pages are not counted: the system takes
  them back when it needs them. The menu shows all four kinds.
- The temperature in the menu bar is the processor's (`SMCTempCPU`), in whole
  degrees Celsius.
- Before the first rate exists (the first interval after the start) a figure
  shows `..`; a figure that cannot be read shows `--`.

### The menu

A sketch on the Xbox with the sensor values present (the numbers are an
example of the format, not a measurement):

```
Processor        12%   user 8%, system 4%
                 1 of 6 processors running
                 load 0.48  0.49  0.43
Memory           96 MB in use of 272 MB
                 wired 42, active 54, inactive 120, free 56 (MB)
Network (en3)    in 1.2 KB/s, out 0.3 KB/s
Disk (/)         18.2 GB used of 111.7 GB, 93.2 GB free
Up               33 min
---------------------------------------------------------
Temperatures     CPU 65°  GPU 61°  eDRAM 57°  case 38°  (°C)
Fan target       27 of 100 (the controller's own value)
Sensor poll      every 10 s, last reply 4 s ago
---------------------------------------------------------
XenonStats       0.12% of the processor since the start
Update every     2 s  >  2 s / 5 s / 10 s
Show in the menu bar  >  CPU / MEM / temperature / network
Quit XenonStats
```

The same lines when the sensor values are absent (today's default boot):

```
Temperatures     no sensor data (XenonSMC's sensor poll is off)
```

and on a machine without the driver (the G5):

```
Temperatures     no sensor data (no XenonSMC driver on this machine)
```

The menu lines are text in disabled menu items (they cannot be chosen); the
last four lines are real menu items. The menu is filled when it opens, from
the latest sample, so an open menu costs nothing more than a closed one.

**As built (task 3, 2026-12-06):** 13 lines, two of them separators, then
a separator and "Quit XenonStats"; since task 4 the three settings items
(section 5) and a separator come before "Quit XenonStats", and `--menu`
first prints a "Preferences:" line (each key, its value, and whether it was
set, default or wrong). `XenonStats --menu` prints exactly these lines (the same
function, `xs_format_menu`, fills the menu). On the G5:

```
Menu bar: CPU 6%  MEM 594M
Processor: 6% (user 3%, system 3%)
2 of 2 processors running; load 0.18, 0.17, 0.16
Memory: 594 MB in use of 9728 MB
wired 391, active 203, inactive 50, free 9071 (MB)
Network (en1): in 387 B/s, out 0 B/s
Disk (/): 83.5 GB used of 238.3 GB, 154.6 GB free
Disk disk0s3: read 0 B/s, write 0 B/s
Up 2 h 45 min
-
Temperatures: no sensor data (no XenonSMC driver on this machine)
Fan target: --
-
XenonStats itself: 1.74% of a processor (0.0 s in 0 min; 2 samples, 0 text changes)
-
Quit XenonStats
```

With the sensor values (from the unit test's fixed values; not yet seen on
the Xbox): `Temperatures (°C): CPU 65, GPU 61, eDRAM 56, case 38` and
`Fan target: 27 of 100 (the controller's own value); last reply 4 s ago,
poll every 10 s`; when stale, `(stale)` after the temperatures and the
menu bar's `65°` in brackets.

### 2.3 Missing, stale, failed

Every figure has one of five states, and the menu says which:

| State | Meaning | Menu bar | Menu |
| --- | --- | --- | --- |
| OK | read in this interval | the value | the value |
| warming | the first sample; a rate needs two | `..` | "measuring" |
| missing | not on this system (no driver, no key, no interface) | left out (`--` for CPU and MEM) | "no ... (reason)" |
| stale | present, but not updated in its expected time | the value in brackets, `[65°]` | the value and "no reply for N s" |
| failed | the call returned an error | `--` | the error number |

## 3. The parts

Each figure has its own source, written in plain C (no Objective-C, so a
source can be tested in a command-line program and on either system), behind
the same small interface:

```c
typedef enum { XS_OK, XS_WARMING, XS_MISSING, XS_STALE, XS_FAILED } xs_status;

int       xs_<name>_open(xs_<name> *s);     /* once: find the node, port, interface */
xs_status xs_<name>_sample(xs_<name> *s);   /* each interval: fill the reading */
void      xs_<name>_close(xs_<name> *s);    /* release what open took */
```

`xs_<name>` is a struct with the reading (plain integers, already in the
units shown) and the source's private state (the last counters). The
Mach and system-call sources allocate nothing per sample; `net` takes the
interface list (`getifaddrs`, freed at once), and the two registry sources
(`disk`'s throughput, `smc`) make and free a few CoreFoundation objects per
read, every 30 s and every 10 s. A source that computes a rate or judges
staleness keeps that in a pure function (`xs_net_update`,
`xs_disk_update_rate`, `xs_smc_update`) that takes the raw values and the
time, so it is tested with fixed values (`make test`). A source that is
missing says so with
`XS_MISSING`, and the rest of the program works on.

| Source | Figures | Interface | Cost per sample | Missing when |
| --- | --- | --- | --- | --- |
| `cpu` | busy, user, system share; running and configured processors | `host_statistics(HOST_CPU_LOAD_INFO)`; `hw.activecpu`, `hw.ncpu` | one Mach call | never on a working system |
| `mem` | wired, active, inactive, free; total | `host_statistics(HOST_VM_INFO)`; `hw.memsize`, `hw.pagesize` | one Mach call | never |
| `load` | load averages, uptime | `getloadavg`, `kern.boottime` | two system calls | never |
| `net` | bytes in and out per second on one interface | `getifaddrs`, the `AF_LINK` entry's `if_data` (32-bit counters, wrap handled) | one `sysctl` and a list | no such interface, or it is down |
| `disk` | used and free space of `/`; read and write bytes per second of the disk under it | `statfs("/")`; the public `Statistics` property (`Bytes (Read)`, `Bytes (Write)`) of the `IOBlockStorageDriver` above the device of `/`, found once | one system call and one registry read, every 30 s | space: never; throughput: no driver found, or no `Statistics` |
| `smc` | `SMCTempCPU`, `SMCTempGPU`, `SMCTempEDRAM`, `SMCTempChassis`, `SMCFanTargetRaw`, `SMCSensorSeconds`, `SMCSensorReplies` | IOKit: the `XenonSMC` service found once (`IOServiceMatching("XenonSMC")`), then `IORegistryEntryCreateCFProperty` per key | 7 Mach calls, every `SMCSensorSeconds` (10 s) | no `XenonSMC` node (any machine but the Xbox), or the node without the keys (the poll is off: every default boot; or, with `SMCSensorSeconds` there, the poll on and no reply yet) |
| `self` | the program's own processor time since its start | `getrusage(RUSAGE_SELF)` | one system call, only when the menu opens | never |

The parts above the sources:

- `xs_format.c`: turns readings into the menu bar text and the menu lines,
  into a caller's buffer. Plain C, no allocation, so it can be tested with
  fixed readings in a test program (`make test`, a later task).
- `XSController.m`: the status item, the menu, the timer, the settings. The
  only Objective-C part. Objective-C 1.0 only (no properties, no fast
  enumeration, no garbage collection), the 10.4 AppKit only.
- `main.m`: starts the Cocoa program; with `--menu` it prints the menu's
  lines as text (two samples, an interval apart); with `--sample` it runs the sources
  without a window server and prints one line per interval, for tests over
  SSH and for measuring.

**The `smc` source in detail.** The values are present only while the
driver's poll runs (personality key `XenonSMCSensorPoll`). The driver
publishes the temperatures in hundredths of a degree Celsius, but the scale
of the reply's fraction byte has no source yet (`platform` thread), so the
program shows **whole degrees only** (rounded). The fan byte is shown as it
is, "27 of 100", because the public description calls it the controller's
fan target with a maximum of 100; it is not called a speed or a percentage.
Staleness: if `SMCSensorReplies` has not changed for 3 × `SMCSensorSeconds`,
the values are stale. The program reads; it never sets a property on the
node and never opens a connection to the driver.

## 4. Sampling

- **One timer** for everything, at the update interval: **2 s by default**,
  5 s or 10 s by choice (the brief: 2 s or more). Each source has its own
  pace as a multiple of the tick: `cpu`, `mem` and `net` every tick (as
  built in task 3: `net` every tick, so its rate is over the last interval;
  the first design had it only while shown); `load` and `self` when the menu
  opens; `disk` every 30 s (its rate is over those 30 s); `smc` every
  `SMCSensorSeconds` (the driver does not update faster).
- **The menu bar text is set only when it changes.** The text is made in a
  fixed C buffer and compared with the shown one; only a different text makes
  an `NSString` and calls `setTitle:`. No other drawing.
- **Little allocation per tick** (the interface list of `getifaddrs`, freed
  at once; the registry reads every 30 s and 10 s); the tick has its own autorelease
  pool (a program without events drains AppKit's pool only when an event
  comes, so objects made in a timer would otherwise pile up).
- The timer also runs in `NSEventTrackingRunLoopMode`, so the menu bar text
  goes on while the menu is open. (`NSRunLoopCommonModes` is 10.5 only.)
- The menu's lines are filled in `menuNeedsUpdate:` (10.3 and later), from
  the last tick's readings. (`menuWillOpen:` is 10.5 only.)
- The width of the menu bar text changes with the number of digits. A fixed
  width, measured once from the widest text in the menu bar font, is a later
  step if the moving neighbours bother.

## 5. Settings

In the program's own preferences domain
(`~/Library/Preferences/io.github.blub3.osx360.XenonStats.plist`), changed
from the menu, never needed by hand:

| Key | Values taken | Default |
| --- | --- | --- |
| `Interval` | 2, 5 or 10 (seconds), as a number or as those digits | 2 |
| `ShowCPU`, `ShowMemory` | yes/no: a boolean, 0 or 1, or the text YES, NO, true, false | yes |
| `ShowTemperature` | yes/no; shown only while the values exist | yes |
| `ShowNetwork` | yes/no; `NET 1.2K/350B` (in/out per second) in the menu bar | no |
| `NetworkInterface` | a BSD name (lower-case letters, then digits, at most 15 characters), or empty for automatic | automatic |

**As built (task 4, 2026-12-06):**

- One set of rules in plain C (`xs_settings.c`): a missing key means the
  default; a value the menu does not offer (7 s, "maybe", "en 0", an array)
  also means the default and is kept as "wrong" for the report. The
  program and the text mode read the preferences the same way
  (`xs_prefs.c`: `CFPreferencesCopyAppValue` of the program's domain only;
  each value turned into text first, so the unit test checks the rules and
  the conversion of each type).
- The program reads them once at the start and writes one key when a choice
  changes it (`CFPreferencesSetAppValue`, `CFPreferencesAppSynchronize`;
  "Automatic" removes the interface key). A wrong value at the start is
  written once to the console log.
- With nothing left to show (all off, or only the temperature and it is
  missing) the menu bar shows `XenonStats`, so the item can still be
  clicked.
- The menu's settings part: three items with submenus, built from
  `xs_format_settings` (the program's menu and `--menu` alike):

  ```
  Update every 2 s >
    * 2 s
      5 s
      10 s
  Show in the menu bar >
    * CPU
    * Memory
    * Temperature (while the sensors report)
      Network
  Network interface: automatic (en1) >
    * Automatic (the first one up)
      en0
      en1
      fw0
  ```

  The interfaces listed are those up and not loopback when the menu opens;
  a chosen one that is not up is listed as `en9 (not up)`.
- An interval change restarts the timer and the disk's and sensors' paces;
  an interface change starts the network rate again (`..` for one tick).

No preferences window (it would cost code and memory for six keys).

## 6. Build: one binary for 10.4 and 10.5

- **Where:** the G5 (Mac OS X 10.5.8, Xcode 3.1.4, `gcc-4.0` 4.0.1), in
  `~/osx360-build/stats/`. `g5-build.sh` (in this folder) copies this folder
  there and runs `make` there; on the G5 itself, `make rebuild` is the one
  command that builds from clean and runs the checks.
- **Against what:** `MacOSX10.4u.sdk`, `-mmacosx-version-min=10.4` and
  `MACOSX_DEPLOYMENT_TARGET=10.4`. Linking against the 10.4 SDK proves that
  every symbol exists on 10.4. Anything 10.5 only (`NSInteger`, Objective-C
  2.0, `menuWillOpen:`, `NSRunLoopCommonModes`) does not compile.
- **For what:** 32-bit `ppc`, `-mcpu=750 -mtune=750 -mno-altivec`; never
  `-maltivec` or `-faltivec`. The Mach-O subtype is `ppc750`, which a G3, a
  G4, a G5 and the Xbox (it says "970" to Tiger) all run.
- **The bundle** is put together by the Makefile: `Contents/Info.plist`
  (from `Info.plist` here, with the version filled in), `Contents/PkgInfo`,
  `Contents/MacOS/XenonStats`. No nib: the menu is made in code, so there is
  no Interface Builder file to keep right for both systems.
- **Frameworks:** Cocoa (AppKit and Foundation); IOKit from the `smc` source
  on. Nothing else, nothing downloaded.
- **Checks** (`make check`, part of `make rebuild`): `file`, `otool -hv`,
  `otool -L`, `nm -u` (every symbol the program takes from the system),
  `plutil -lint` of the bundle's `Info.plist`, the executable's `md5`, and
  the AltiVec scan (`check-altivec.sh`): the program's whole text section
  disassembled with `otool -tv`,
  searched for every AltiVec instruction (all mnemonics that begin with `v`,
  the vector loads and stores `lvx`, `lvxl`, `lvsl`, `lvsr`, `lve*x`,
  `stvx`, `stvxl`, `stve*x`, the stream instructions `dst*`, `dss*`, and
  `mfvscr`, `mtvscr`, and access to `VRSAVE`, SPR 256). The scan must find 0
  in the program and at least 1 in a control file built on purpose with
  `-faltivec` (so a scan that finds nothing has shown that it can find).
- **Git:** sources only. The build folder (`build/`) is ignored by the
  repository's `.gitignore` (`build*`).
- **CI:** the workflow builds the drivers with Darling and does not build
  this folder. Whether it should is the lead's (it owns `.github/`). On
  2026-12-06 the fork `blub3/osx360-drivers` had no workflow run at all
  (`LOG.md`, "Commit, push, CI").

## 7. Its own cost

**Budget (the brief):** at most **1 % of the processor on average** on the
Xbox at the default interval of 2 s. The Xbox runs one processor and copies
the screen by processor (`kernel_task` about 35 % at 1080p), so a
measurement there counts, not one on the G5.

How it is measured:

1. **The program's own time.** `ps -o time= -p PID` at the start and after
   300 s (or more); share = difference ÷ elapsed time. Also shown by the
   program itself in its menu (`getrusage`).
2. **What it costs the whole machine.** The idle share of all running
   processors over 300 s, taken by `XenonStats --sample` at a 300 s
   interval (one call at each end), once without and once with the program
   in the menu bar, on the same boot, with nothing else started. The
   difference includes what the program makes others do: WindowServer
   drawing the item, and the screen copy. Pass: the difference is at most 1
   point, and (1) is at most 1 %.
3. **Memory.** Resident and private size (`ps -o rss,vsz`; `top`'s `RPRVT`)
   after 5 minutes and after 1 hour. Pass: no growth after the first
   minutes (no leak). The size itself is written down; 272 MB is the whole
   machine.

On the G5 the same numbers are taken as a first check of the method; its
processors are faster, so they say nothing about the Xbox's share.

## 8. Tests: what, where

| What | G5, 10.5.8 | Xbox, 10.4.11 |
| --- | --- | --- |
| Builds from clean with one command, the checks pass | yes (task 1) | none (built on the G5) |
| Starts, the status item appears | yes (task 1; the G5 has a logged-in desktop) | yes (task 2, the desk's claim, a run by hand) |
| Figures right: `--sample` and the menu against `top -l 2`, `vm_stat`, `sysctl` | yes | yes |
| Processor share on one of six processors (see 10.1) | no (two of two) | yes |
| Own cost (7.1 to 7.3) | method check | the test that counts |
| The menu's lines without hands at a console: `XenonStats --menu` | yes (task 3) | yes |
| The pure parts with fixed values (`make test`: wraps, rates, all three `smc` paths, staleness, units) | yes (task 3; runs on the G5) | — |
| The settings' rules, the preference types and their writing (into `build/test-home`), the menu bar text with each switch, the settings' items and choices (`make test`) | yes (task 4) | — |
| The settings through the real preferences: none, right, wrong (`--menu` with `CFFIXED_USER_HOME` in `~/osx360-build/stats/`) | yes (task 4) | the defaults only (no file is written there) |
| A choice in the menu with a click | — (no hands at the G5) | the owner's click (`xbox-slot.sh`, S12) |
| The whole Xbox slot: every source against Tiger's tools, `Statistics`, `smc`, an hour's memory (`xbox-slot.sh`) | a trial of the script | the next slot (criteria S0 to S13 in `LOG.md`) |
| The temperatures against the registry with the poll on (`xbox-temps.sh`) | a trial of the script (no-driver path), its judges on made-up files | a boot with the poll on (criteria T0 to T9 in `LOG.md`) |
| `smc` missing path ("no XenonSMC driver") | yes | — |
| `smc` path "poll off" (node without keys) | — | yes, every default boot |
| `smc` path with values | — | only on a boot with the poll on (`smcsen`, an owner's restart; or once the poll is in the default set) |
| Regressions after a run on the Xbox | — | `tools/host/xbox-health.sh` before and after (SSH, WindowServer, Finder and Dock, Ethernet, audio) |

Pass criteria with numbers are written in `LOG.md` before each run.

## 9. What it needs from other threads

- **`platform`** (asked in `coordination/notes/platform.md`): the sensor
  keys as a stable interface. Names, types and units as on
  `platform/sc1-sensors` (`c595497`); "absent" means "poll off or no reply
  yet"; `SMCSensorReplies` and `SMCSensorSeconds` keep their meaning, so
  that staleness can be seen; a note before any key changes. And the scale of
  the fraction byte when it is known (until then whole degrees).
- **`network`:** nothing now. The driver keeps no packet counts yet (NW-2:
  `netstat -in` shows 0 packets on `en3`; the byte counts do move, seen on
  2026-12-06 18:29). The program shows bytes per second, not packets.
- **`gpu`:** nothing now. Whether a small change in the menu bar costs a copy
  of the whole screen is measured by 7.2, not asked.
- **The lead:** the decisions in section 11.

## 10. What I do not know

1. **The processor share with one of six processors running.** Tiger reports
   6 configured and 1 running. If `HOST_CPU_LOAD_INFO` also counts idle
   ticks for the five processors that never started, the share would read a
   sixth of the truth. Check on the Xbox against `top` (task 2). The fix
   would be `host_processor_info` per processor, counting only processors
   whose ticks move. **Answered 2026-12-06 18:53** (`LOG.md`, task 2): 503
   and 516 ticks per 5 s, one processor at 100 Hz; the share matched `top`
   to 0.1 points. No fix needed.
2. **What a change of the menu bar costs on the Xbox** through the
   processor's screen copy. Measured by 7.2.
3. **The program's memory on Tiger.** A Cocoa program with a status item;
   measured in task 2.
4. **Whether a program started over SSH reaches the console's window server
   on Tiger** (for tests by hand). On the G5 under 10.5 see `LOG.md`.
   **Answered for Tiger 2026-12-06 18:54:** `open` over SSH starts the
   program, and `screencapture` over SSH gives a real picture. Whether the
   status item draws on Tiger was not seen (the screen saver covered the
   screen).
5. **The fraction byte's scale and the fan byte's meaning** (`platform`): hence
   whole degrees, and the fan byte as it is.
6. **Disk throughput** (bytes read and written per second): the block storage
   driver's `Statistics` property is public, but I have not looked whether
   the USB SSD's driver publishes it under Tiger. Built in task 3 (the G5's
   drivers publish it; the program says "no throughput" where it is
   absent); on the Xbox it is S8 of the next slot.
7. **The Xbox's clock** loses about 8 s per hour (`platform` thread, SC-4).
   The uptime is computed from the clock and is off by as much.
8. **64-bit interface counters** (`NET_RT_IFLIST2`) on 10.4: not checked; the
   32-bit counters wrap after 4 GB, which at 100 Mbit/s takes more than 5
   minutes, far longer than an interval.

## 11. Decisions (asked 2026-12-06 18:48, decided by the lead at 18:51)

1. The name `XenonStats`: yes, as the working name. The bundle identifier:
   `io.github.blub3.osx360.XenonStats` (not the `com.github.…` I proposed).
2. On the Xbox: `~/osx360-stats/XenonStats.app`, started by hand. A login
   item or a place in `/Applications` only on the owner's word.
3. CI for `tools/stats/`: not now.

## 12. Steps

Done: the skeleton (task 1), on the Xbox (task 2), the sources `load`,
`net`, `disk`, `smc` and the text mode (task 3), the settings, the README
and the Xbox slot's script (task 4).

1. **The next Xbox slot** (`xbox-slot.sh`, `LOG.md` S0 to S13): every
   source against Tiger's tools, `Statistics` on the USB disk, `smc` "poll
   off", an hour's memory, the open menu with the owner's click.
2. `smc` with values on a boot with the poll on.

## 13. Files

| File | What |
| --- | --- |
| `README.md` | for the owner: what it shows, build, start and quit on the Xbox, the "missing" lines, what it never does |
| `DESIGN.md` | this design |
| `LOG.md` | the thread's log: work, evidence, numbers, "Next step" |
| `xbox-slot.sh` | the Xbox slot of task 4's criteria S0 to S13 (`start`, `shot`, `finish`); refuses without the desk's claim |
| `xbox-temps.sh` | the temperature lines on a boot with XenonSMC's poll on, task 5's criteria T0 to T9 (`check`, `judge`); refuses without the desk's claim |
| `Makefile` | the build on the G5: `make`, `make rebuild`, `make check`, `make test`, `make menu`, `make clean` |
| `g5-build.sh` | from the PC: copy this folder to the G5 and run `make` there |
| `check-altivec.sh` | the AltiVec scan of a Mach-O file (run by `make check` on the G5) |
| `Info.plist` | the bundle's property list (version filled in by `make`) |
| `src/xs_sources.h` | the source interface and the readings |
| `src/xs_cpu.c`, `src/xs_mem.c`, `src/xs_load.c` | processor, memory, load and uptime |
| `src/xs_net.c`, `src/xs_disk.c` | network rates; disk space and throughput |
| `src/xs_smc.c` | the system controller's values, read from the `XenonSMC` node |
| `src/xs_self.c` | the program's own share, the clock, all sources together |
| `src/xs_format.c`, `src/xs_format.h` | text for the menu bar and the menu (`xs_format_menu`) |
| `src/xs_settings.h`, `src/xs_settings.c` | the settings' rules, their report, the settings part of the menu (`xs_format_settings`) |
| `src/xs_prefs.c` | the preferences through CoreFoundation (the program's own domain only) |
| `src/XSController.h`, `src/XSController.m` | status item, menu, timer |
| `src/main.m` | the start; `--menu` and `--sample` modes |
| `test/xs_test.c` | the unit test (`make test`; a separate program, fixed values only there) |
| `test/altivec-control.c` | the control file for the AltiVec scan (built only by `make check`) |
