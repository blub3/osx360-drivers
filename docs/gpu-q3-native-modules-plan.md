# Quake 3's native game modules: the plan for the owner (nothing downloaded yet)

Written 2026-12-29 by the `gpu` thread, for the lead to put to the owner. The owner said "Yes" to "native game modules
(a download and a change to the game's folder)" (the lead's desk log, read at 08:03:05). Nothing has been fetched, built
or changed. Everything below was found by reading the game's own console logs and id's public source on GitHub.

## Why

- **Row 264** (a demo, sampled): the game thread spends 24.9 % of its samples in the cgame, run by Quake 3's bytecode
  interpreter (`VM_CallInterpreted`).
- **A live map** also runs the server's game module (qagame: game logic and the bots' AI) through the same interpreter.
  Row 273 measures its share.
- **Native modules** are the same id code compiled for the PowerPC, which the game loads instead of the bytecode.

## What the game does today (its console, records of 12-28 and 12-29)

- The game is "Q3 1.32c MacOSX-ppc May 8 2006", from "/Applications/Quake 3/Quake3.app".
- Its search path is "~/Library/Application Support/Quake3/baseq3", then the pk3 files and the folder
  "/Applications/Quake 3/baseq3".
- It already tries a native module first:
  - "Loading dll file ui.", "Loading 'ui.bundle/Contents/MacOS/ui'.", "Error loading dll: No such file or directory",
    "Failed to load dll, looking for qvm."
  - The same for qagame in every map.
  - The same for cgame in a demo (row 272's console, line 233).
- **In a live map the cgame is loaded straight from the qvm**, without a native try (row 270's console, lines 264 to
  269). id's source shows why (`code/client/cl_cgame.c` 732 to 735): "if sv_pure is set we only allow qvms to be loaded".
  `sv_pure` is 1 by default (`code/server/sv_init.c` 584) and is a system-info cvar only, not archived.
- **Where the game looks** (`code/macosx/macosx_sys.m` 85 to 130, `Sys_LoadDll`):
  - `dlopen("<name>.bundle/Contents/MacOS/<name>")`, a path relative to the process's working directory, then
    `dlopen("<name>")`;
  - then `dlsym` of "_dllEntry" and "_vmMain".
  - The game's files are not found through the working directory: the install path comes from the application's own
    location (`code/macosx/Q3Controller.m` 342; the search path above shows "/Applications/Quake 3" in every record).

## What would be fetched (the download)

- **From:** id Software's own GPL release on GitHub, `https://github.com/id-Software/Quake-III-Arena`, licence GPL-2.0, at
  commit `dbe4ddb10315479fc00086f08e25d968b4b43c49` (master, read on 12-29).
- **How:** fetched file by file from `https://raw.githubusercontent.com/id-Software/Quake-III-Arena/dbe4ddb10315479fc00086f08e25d968b4b43c49/<path>`,
  with no archive and nothing run. Each file's `git hash-object` is checked against the blob id in the manifest.
- **Which files:** the 87 files in `tools/gpu/q3-native-manifest.txt`, **1,980,513 bytes** in all:
  - cgame's 22 sources and qagame's 33 sources: the lists of id's `code/unix/Makefile` (Q3CGOBJ, Q3GOBJ), with q_math.c,
    q_shared.c and the three bg_*.c files shared;
  - every header they include, followed through all their includes: 35 files for cgame, 62 for qagame, 86 in all;
  - and COPYING.txt.
- **Where it goes:**
  - on this computer, a folder of its own: `gpu-work/dl-q3-gpl-dbe4ddb1/` (gpu-work is never committed);
  - for the build, a copy on the G5 in `~/osx360-build/gpu/q3native/src/`.
  - id's source is never committed to our repository. The fetch script and the build script are ours and are committed.
- **Not fetched:** the ui module (it stays bytecode: only the menus use it), the engine, the tools, any binary.

## The build (on the G5, our script `tools/gpu/q3-native-build.sh`, to be written after the owner's OK)

- **Flags:** GCC 4.2.1 of Xcode 3.1 with `-arch ppc -O2 -fno-strict-aliasing -DMACOS_X`, against the 10.4u SDK with
  `-mmacosx-version-min=10.4`. Link with `-bundle -undefined error`, id's own link flags for its Mac bundle targets
  (`code/macosx/Quake3.pbproj/project.pbxproj`, the targets qagame and cgame, without MISSIONPACK).
- **Products:** two Mach-O files, `cgame.bundle/Contents/MacOS/cgame` and `qagame.bundle/Contents/MacOS/qagame`.
- **One small source file of ours per module:** `_dllEntry` and `_vmMain` beside id's `dllEntry` and `vmMain`, each only
  calling id's. Whichever name Tiger's `dlsym` looks for is then there (see "not checked" 1).
- **The checks on the G5:**
  - no warnings beyond id's own;
  - `otool -L` shows only libSystem;
  - `nm -g` shows the four entry names;
  - a small loader of ours `dlopen`s each bundle and finds both spellings (no call into them).
- The build output stays in gpu-work and on the G5, never committed.

## Where the modules go, the copy before, and the way back

- **Nothing in "/Applications/Quake 3" changes.**
  - The two bundles go into a folder of ours that the run's wrapper application uses as its working directory:
    `/tmp/q3/native/` for scripted runs (q3.sh's Q3Run.app) and `/tmp/q3play/native/` for the owner's play (the
    play icons' Q3-play.app).
  - The wrapper does `cd` into it before `exec`. This is a change to our scripts only: Q3_NATIVE=1 in q3.sh, and the
    play stage's argument.
  - The game's own start from the Finder is unchanged, because it does not look in our folder.
  - The owner's "Yes" covered a change to the game's folder. This plan needs none, so the folder stays exactly as it is.
- **The copy before:** the listing with md5 of every file under "/Applications/Quake 3" and under
  "~/Library/Application Support/Quake3", taken before and after each run. After the run they must be equal, except
  q3config.cfg by the existing rules:
  - put back byte for byte after a scripted run;
  - kept as the play left it after the owner's own play, with the old one saved beside it.
- **The way back:** remove the `native` folder. Without the folder, or without Q3_NATIVE, the game loads the qvms as
  today ("Failed to load dll, looking for qvm."). Nothing of the game has to be restored.

## `sv_pure`

- A demo needs no change: there is no pure server, and the cgame bundle is tried today.
- A live map needs `+set sv_pure 0` on the game's command line, a word in our wrapper (q3.sh's Q3_EXTRA and the play
  icon's arguments). Then the local server sends no pure list, and the client loads the cgame by `vm_cgame`.
  - `vm_cgame` is 0 already, by the demo's console line 233. 0 is "native" in `code/qcommon/vm.c`.
  - So no `+set vm_cgame` is needed. That matters because the `vm_*` cvars are archived (`vm.c` 67 to 69) and would be
    written into q3config.cfg.
- The cost of `sv_pure 0` in a local game: the server no longer checks that the client's pk3 files match its own. Both
  are the same process and the same files.

## The rows, one change each

1. **The G5 build and its checks (host).**
2. **A demo round with the native cgame only:** the twice round's first demo, no `sv_pure`.
   - Criteria: the console's "Loading dll file cgame." with no "Failed to load dll" after it; the demo's result line
     with 1,260 frames; pictures 20, 50, 80 against row 272's; a row-264-like sample showing whether
     `VM_CallInterpreted` is gone from the cgame's share; q3config equal; HEALTH.
3. **A live map by script** (row 273's form) with `+set sv_pure 0` and both modules.
   - Criteria: both "Loading dll file" lines followed by success, and the sample against row 273's; own quit,
     q3config equal, HEALTH.
   - It needs the owner's words for the row, as every live map does.
4. **The owner's play with both modules**, on the owner's words.

## Not checked, and how to check each by reading

1. **Which name Tiger's `dlsym` looks for.** id's source asks for "_dllEntry", which suits the old dlcompat. Tiger's
   native `dlsym` may add the underscore itself. How to check:
   - read Darwin's dyld source of 10.4's era (`dlsym` in dyldAPIs.cpp, opensource.apple.com, public source);
   - and count, with no value printed, the strings "_dllEntry" and "dllEntry" in the 1.32c binary on the Xbox (a look:
     `strings`, read only).
   - The two spellings in our build make the answer not matter.
2. **Whether 1.32c's `Sys_LoadDll` is id's 1.32b code.** Its messages are the same words, as the console shows. How to
   check: the strings count of point 1 and the release notes of 1.32c (public documentation).
3. **Whether 1.32c's syscall numbers are the GPL headers' numbers** (cg_public.h, g_public.h). A mismatch would show as
   wrong behaviour or a crash in row 2. How to check by reading:
   - 1.32c's release notes;
   - that the pak files' qvms run on 1.32c, as they do. A qvm calls the engine by the same numbers, from the same
     headers in id's tools (`code/cgame/cg_syscalls.asm` beside `cg_public.h`).
   - Row 2's picture comparison checks it on the hardware.
4. **The working directory under our wrapper.** It does not matter: the wrapper sets it.
5. **That `sv_pure` is not archived in 1.32c** (the GPL source: system-info only). How to check: count, with no value
   printed, `seta sv_pure` lines in the q3config.cfg the game wrote in row 3, before it is put back.
6. **Native code against the interpreter:** floating-point rounding in bg_pmove.c may differ, so the client's
   prediction can differ from a bytecode server's. Rows 3 and 4 run both modules native, so client and server agree.
   Row 2 has no server. How to check: id's source, `cg_predict.c` and `cg_showmiss`; the console reports prediction
   misses only with that cvar on.
7. **Checked by reading on 12-29: the single-player progress is written by the ui, which stays bytecode.**
   - `code/q3_ui/ui_gameinfo.c` sets `g_spScores<skill>` (511), `g_spAwards` (540) and `g_spVideos` (619).
   - `code/game/g_arenas.c`, `g_main.c` and `g_bot.c` name none of them.
   - q3config.cfg is kept by the rules above either way.
8. **The modules' size and the build's warnings:** known after the G5 build.
9. **The licence:** GPL-2.0. The bundles are built and used privately, never published or committed. The source stays
   in gpu-work.
