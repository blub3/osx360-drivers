# One GLD for the display and for programs: plan (decision 56 (2))

Written by `gpu` on 2026-12-15 for the lead's reading. A plan only: nothing is built before the per-call work's next measured
step and the lead's reading.

## Why

With level 2 installed, every program loads the display's GLD (the level 2 GLD, `GLDriverXenosLog`) first, because GLEngine
loads the hardware GLD the display's accelerator names (IOGLBundleName). So Quake 3 never reaches the App GLD while level 2
is installed (row 170 part B: no App GLD frames). The same holds for full screen: Quake 3's full-screen pixel format has to
come from the display's GLD in the game's own process (fs-probe, row 172, says what Tiger offers today).

## The change

Today `XenosGLD/make-gld.sh` builds `xenos_gld_log.c` two ways. Both wrap the same stock driver,
`GLDriver.bundle/GLDriver`:

- The level 2 display GLD (variants `alonews` …), built with `XENOS_GLD_HYBRID XENOS_GLD_DRAW XENOS_GLD_DISPLAY
  XENOS_GLD_WINDOWSERVER XENOS_GLD_RECT`. Its own work runs only when `isCompositorProgram()` is true (the executable's real
  path is WindowServer's) and the compositor's format request was answered (`armed`).
- The App GLD (`app-g`), built with `XENOS_GLD_SLOTS XENOS_GLD_APP XENOS_GLD_STATE_AT=0x0c`. Its work runs only when
  `appOn` is true, that is, when `/Library/OSX360/XenosGLDApp.conf` names this program.

The one build defines both sets. The six `#ifdef XENOS_GLD_APP` places and the `#if … #elif defined(XENOS_GLD_APP)` in
gldCreateContext become run-time choices, fixed once at load:

- **In WindowServer (`compositorProgram`):** the display paths exactly as now, and no App path. The slot hooks
  (`xenos_gld_slots_setup`) are not installed. GLEngine's dispatch is not wrapped.
- **In the program the conf names (`appOn`):** the App paths exactly as now, and no display path.
- **In any other program:** neither. Every export goes straight to the stock driver, as the level 2 GLD already does for
  programs other than WindowServer.

The decision is made from the executable path at the library's load, before the first export runs. It is kept in one
static and never changes in the process's life. Neither path's code changes.

## Tests (host and G5, before any Xbox run)

1. `test-hybrid` and its WindowServer variant (`TEST_WS`), built as the one GLD with the test's program path: the same log
   lines as the display build, line for line.
2. `test-gld-app` built as the one GLD: PASS with the same count as the App build (182 on r46q).
3. A new test: the one GLD loaded in a third program (neither WindowServer nor the conf's program). No slot hook installed,
   GLEngine's dispatch unwrapped, each export a straight call to the stock driver (the fake's call log), and no file
   written under `/var/tmp`.
4. The binaries: the one GLD's exports and imports, listed with `nm -u` against both of today's builds. No new import that
   neither has.

## On the Xbox (each a row of its own, under the claim; level 2 is installed only for a session, as now)

1. A level 2 session with the one GLD in place of `GLDriverXenosLog`, on the gs1 boot: desktop, Chess, the window drag. The
   display's counters and pictures must match a level 2 session with today's GLD.
2. In the same session, Quake 3 windowed with the conf naming it: App GLD frames, and pictures byte for byte against row
   172's.
3. Only then, full screen (after gpusys's attach, `coordination/notes/gpusys.md` of 12-15).

## What could reach the level 2 path

- **A wrong program choice.** WindowServer taken for the conf's program would put the slot hooks and the dispatch wrapper
  into the compositor. Guard: the WindowServer test comes first, and the App path is refused in WindowServer even if the
  conf names it. Host test 1 covers both.
- **Shared statics.** Both paths use `stock[]`, `counts[]` and the log. They are per process, and one process takes one
  path, so they are not shared across paths.
- **Load order.** `xenos_gld_slots_setup` runs today at the library's load in the App build. In the one build it runs only
  after the program choice. Host test 3 shows that it does not run in a third program.
- **Size and start time.** The one GLD is the sum of both. In WindowServer, nothing of the App path runs at load (the conf is
  not read there). On the Xbox, row 1 measures it.

Nothing here loosens the command checker or changes direct composition.
