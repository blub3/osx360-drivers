# Quake 3's native game modules: the plan, the fetch and the G5 build

Written 2026-12-29 by the `gpu` thread, for the lead to put to the owner. The owner said "Yes" to "native game modules
(a download and a change to the game's folder)" (the lead's desk log, read at 08:03:05), and "Yes, fetch them" to the fetch
of the manifest's 87 files (desk log 08:21:43).

**Done on 12-29 (host and G5 only):**
- The fetch: tools/gpu/q3-native-fetch.sh, 87 files of 87, 1,980,513 bytes, 0 mismatches, into gpu-work/dl-q3-gpl-dbe4ddb1/.
- The build: tools/gpu/q3-native-build.sh, record gpu-work/q3native-1229-0827 (rebuilt at 08:27 with
  `-mno-fused-madd`, so the float rounding follows the qvm interpreter's separate multiply and add; 0 fused
  multiply-add instructions by `otool -tv`; the first build of 08:24, dc896f2b and 04fecb85, is replaced), products on the G5 in
  ~/osx360-build/gpu/q3native/out. Both bundles built with 0 warnings and 0 errors; each is a Mach-O ppc bundle linking
  only /usr/lib/libSystem.B.dylib; `nm` shows the four entries; q3-native-load found all four by dlopen and dlsym.
  - cgame: md5 64fbefa7a4be6ad4056552ab7a7d6c62, 256,892 bytes.
  - qagame: md5 4aff5650fc0f4f00c774bf864c2b3bc4, 358,876 bytes.
- The first hardware row: queue row 275 (the demo with the qvm cgame, then with the native cgame, on the dc1 boot).
- Nothing on the Xbox, nothing in the game's folder.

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
  - cgame's 24 sources and qagame's 33 sources: the lists of id's `code/unix/Makefile` (Q3CGOBJ, Q3GOBJ), with q_math.c,
    q_shared.c and the three bg_*.c files shared;
  - every header they include, followed through all their includes: 35 files for cgame, 62 for qagame, 86 in all;
  - and COPYING.txt.
- **Where it goes:**
  - on this computer, a folder of its own: `gpu-work/dl-q3-gpl-dbe4ddb1/` (gpu-work is never committed);
  - for the build, a copy on the G5 in `~/osx360-build/gpu/q3native/src/`.
  - id's source is never committed to our repository. The fetch script and the build script are ours and are committed.
- **Not fetched:** the ui module (it stays bytecode: only the menus use it), the engine, the tools, any binary.

## The build (on the G5, our script `tools/gpu/q3-native-build.sh`)

- **Flags:** the G5's default gcc (4.0.1, Apple build 5493) with our GLD's Tiger flags (XenosGLD/make-gld.sh: `-arch ppc
  -mlong-double-64 -static-libgcc -mmacosx-version-min=10.4 -isysroot /Developer/SDKs/MacOSX10.4u.sdk`), plus `-O2
  -fno-strict-aliasing -mno-fused-madd -DMACOS_X`. GCC 4.2.1 is the kexts' compiler, not used here. Link with `-bundle -undefined error`, id's own link flags for its Mac bundle targets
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

## Not checked, and how to check each by reading (results of 12-29 08:20 to 08:35, by reading only)

1. **Checked by reading: Tiger's `dlsym` adds the underscore itself.** Darwin's dyld-46.16 (`src/dyldAPIs.cpp` 1368 to
   1382, Apple's public source, github.com/apple-oss-distributions/dyld) says "dlsym() assumes symbolName passed in is
   same as in C source code" and looks up "_" + the name.
   - So id's `dlsym(h, "_dllEntry")` finds only a C function named `_dllEntry` (Mach-O `__dllEntry`), and its
     "_vmMain" only `_vmMain`.
   - Our build's second spelling is therefore needed if 1.32c kept id's strings, and harmless if it did not.
   - Still open, a look on the Xbox: whether 1.32c's binary holds "_dllEntry" or "dllEntry" (`strings`, a count only).
     With both spellings exported it does not matter.
2. **Not found: 1.32c's own release notes.** The web (MobyGames, GameWatcher) shows only that 1.32c (2006-05-08) is a
   binary update for Windows, Linux and Mac OS X. No changelog was found. id's GPL release has no version note beyond
   "1.32" in its file names.
   - What is checked: 1.32c's console prints `Sys_LoadDll`'s words exactly as id's source has them ("Loading dll file
     %s.", "Loading '%s'.", "Error loading dll: %s", "Failed to load dll, looking for qvm.").
   - How to check further: the 1.32c archive's readme. It is a download and is not proposed.
3. **Checked by reading, within id's source: the qvm traps and the native syscall numbers are the same table.**
   - In `code/cgame/cg_syscalls.asm` the 90 traps named after `cg_public.h`'s enum are numbered -1 - the enum's value,
     with 0 mismatches. The other 12 are the math helpers (memset, sin, sqrt and the like), named differently.
   - So a native cgame calls the engine by the numbers the qvm uses.
   - Still open: that the pak files' 1.32 qvms were built from these headers. Row 2's pictures check it on the
     hardware: a wrong number would draw wrongly or fail at CG_INIT.
4. **Checked by reading: the working directory decides.**
   - dyld-46.16's load path (`src/dyld.cpp`, loadPhase0 to loadPhase5) opens a path with a slash as given, with
     `open(2)`. "cgame.bundle/Contents/MacOS/cgame" is therefore relative to the process's working directory, which
     our wrapper sets by `cd`.
   - The second try, `dlopen("cgame")`, would search DYLD_FALLBACK_LIBRARY_PATH ($HOME/lib, /usr/local/lib, /usr/lib).
     The plan does not use it.
5. **Not checkable by reading 1.32c:** whether `sv_pure` is archived there (id's source: system-info only). How to check:
   the count of `seta sv_pure` lines in the q3config.cfg the game wrote in row 3, before it is put back.
6. **Checked by reading: prediction misses can be shown without changing a file.** `cg_showmiss` is created with flags
   0, so it is not archived and is not a cheat (`code/cgame/cg_main.c` 255). With it on, `cg_predict.c` (543 to 545)
   prints "prediction error". Rows 2 and 3 may add `+set cg_showmiss 1` to the command line and count those lines.
7. **Checked by reading on 12-29: the single-player progress is written by the ui, which stays bytecode.**
   - `code/q3_ui/ui_gameinfo.c` sets `g_spScores<skill>` (511), `g_spAwards` (540) and `g_spVideos` (619).
   - `code/game/g_arenas.c`, `g_main.c` and `g_bot.c` name none of them.
   - q3config.cfg is kept by the rules above either way.
8. **The modules' size and the build's warnings:** cgame 256,892 bytes, qagame 358,876 bytes, 0 warnings with -Wall.
9. **The licence:** GPL-2.0. The bundles are built and used privately, never published or committed. The source stays
   in gpu-work.

## A picture criterion that does not depend on the random head (12-29, after row 275; host only, nothing run)

Row 275's pictures 50 and 80 differed at the status bar's head (x 299 to 330, y 425 to 476 of 640 x 480). The head is
drawn at x 185 + 3 x CHAR_WIDTH (32) + TEXT_ICON_SPACE (4) = 285, 60 pixels square (ICON_SIZE 48 x 1.25), y 420 to 480
(cg_draw.c 565, 461; cg_local.h 69 to 72). It turns at times and to angles from random() and crandom() (cg_draw.c 444,
445, 457 and the head's end time).

- **No command-line word fixes the seed.** The 24 cgame sources hold no srand call. rand(), random() and crandom()
  (q_shared.h 750, 751) are used in cg_effects.c (51 times), cg_marks.c (36), cg_weapons.c (16), cg_draw.c (6),
  cg_localents.c (5) and elsewhere. In the qvm, rand is the qvm's own library function. By reading only, that is
  bg_lib.c, which is not among the 87 fetched files; its seed starts the same at each load. In the native module,
  rand is libSystem's, whose state the whole process shares. Whether the engine seeds it (srand) is not checked: the
  engine's source was not fetched. So the two sequences differ by construction, and no cvar reaches them.
- **Option 1: `+set cg_draw2D 0` in both steps** (a command-line word, no file changed). cg_draw2D (cg_main.c 217,
  CVAR_ARCHIVE) skips the 2D drawing (cg_draw.c 2505), the head included. The scripted rounds put q3config back byte
  for byte, so the archived value does not stay. Criterion: pictures 20, 50 and 80 equal byte for byte. It
  holds only if no random effect (smoke, marks, sparks) is visible in those frames. In row 275 nothing outside the
  head differed in 50 and 80, but that is one demo's three frames, not a proof.
- **Option 2: the native cgame built with the qvm's own rand** (bg_lib.c's rand and srand linked into the bundle
  before libSystem's). The sequence is then the qvm's whenever the same calls come in the same order, and the full
  pictures can be compared byte for byte. It needs bg_lib.c: one more file of the same GPL commit. That is a
  download, and "Yes, fetch them" covered the manifest only, so it needs the owner's word.
- **Option 3: native against native.** Run the native cgame twice and compare B1 with B2 byte for byte (is the module
  repeatable?), and compare A with B outside the head's 60 x 60 box only. The box is fixed by the defines above,
  before the run.

Option 1 is the cheapest: it adds one word to both steps and changes no module. The criterion is to be written in a
row before any run.
