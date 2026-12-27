# The second game: the owner's first start on the Xbox

Thread `altivec`, 2026-12-26, on the lead's order of 23:35.

- The owner copied the game onto the Xbox (desk note of 23:28:48) and starts it by a double click.
- This thread starts nothing and answers no prompt: a serial, disc or licence question is the owner's.
- Sources are marked as in `SECOND-GAME-SURVEY.md`: **read**, **records**, **inferred**, **guess**.

## The copy on the Xbox

Read in looks from 23:36 to 00:05, every 2 to 3 minutes. Nothing was copied off the Xbox, and no data file or game
text was opened.

- **Where:** the game's folder in `/Applications`, copied by Finder from a disc image (Toast). It was first seen
  at 23:39:46. Its size was 1.30 GB at 23:44:35 and 4,477,648 KiB at 23:58:10. A second application appeared by
  00:00:18. The folder was 4,484,812 KiB at both 00:00:18 and 00:02:33, with Finder idle, so the copy had ended.
- **Two applications:** the folder has the G5's 14 top-level entries, plus one more application. The other entries'
  sizes equal the G5's (`du -sk`).

| Application on the Xbox | Version (`Info.plist`) | Executable | Against the G5's copy (`md5` per file; 64 KiB blocks of the executable) |
|---|---|---|---|
| `<the game>.app` | 1.03b | 5,507,392 bytes, Mach-O `ppc` | 150 files, not 160. The executable differs in blocks 0 to 73 of 85, its code section starts 292 bytes earlier and is 156 bytes longer: a different link of the program, not the same file. `Info.plist` differs in the two version keys and two text keys. |
| `<the game>_orig.app` | 1.03 | 5,507,392 bytes, Mach-O `ppc` | 160 files. The executable differs in block 0 only (the first 64 KiB: the header and the start of the code, where the launcher's checks are); blocks 1 to 84 are the same. `Info.plist` differs in one text key, and the `InfoPlist.strings` differ. |

- So **neither is the same file as on the G5**.
- `_orig` is the G5's program except for its first 64 KiB, so its counts in the survey hold, apart from that block
  (inferred; the block is counted below).
- The 1.03b program needs its own count.

**Counts in place** (below, `od` on the Xbox, no copy):
- The method counts words of primary opcode 4 and the 22 forms (encodings from `instructions.tsv`) inside the code
  section, whose range it reads from the file's own section header.
- On the G5's file it gives 2 words of opcode 4 in the code section (`mfvscr`, `mtvscr`) and 0 of the 22, as the
  survey's scan and disassembly do. The rest of the file holds 2,319 words that look like opcode 4, and they are data.

| Executable | Code section (offset, bytes) | Opcode 4 in it | Of the 22 in it | Whole file: opcode-4-like / 22-like words (data included) |
|---|---|---:|---:|---|
| the G5's (1.03) | 14,036, 3,721,048 | 2 | 0 | 2,321 / 123 |
| Xbox `_orig` (1.03) | 14,036, 3,721,048 | 2 | 0 | 2,321 / 123 |
| Xbox 1.03b | 13,744, 3,721,204 | 2 | 0 | 2,340 / 133 |

- These were read on the Xbox at 00:13:20 and 00:13:34; each count took 3 s.
- So **neither Xbox program has any of the 22 in its code**, and each has the G5 file's two VSCR moves.
- The vector loads, stores and VRSAVE moves were counted on the G5's file only: `lvx` 12, `stvx` 12, `lvewx` 1,
  `stvewx` 1, VRSAVE 2 + 4, as in the survey. On the Xbox, awk was too slow for the many primary-31 words: the count
  was stopped by its time limit, and its leftover processes were ended at 00:16:19. These words work on the Xenon, so
  they do not change the answer.
- Not checked for 1.03b: whether its vector save is guarded by `hw.vectorunit` as in 1.03, which needs a disassembly,
  and whether its launcher checks differ. I infer the guard is the same: it belongs to CodeWarrior's runtime, and both
  links have the same two VSCR moves.
- If the owner starts the game on another profile than `l3t` (the play sitting's `ft6`, with gpu's App GLD), steps 4
  and 5 below are `gpu`'s question (gpu's note on the game's GL needs). Steps 1 to 3 and 6 stand.

## The observation

`altivec/tools/second-game-watch.sh` (`9e1921f`) makes looks only, once a second, over one ssh session. Its output goes to
`gpu-work/second-game-first-start/<date>-<time>/` (the first start's record keeps its old folder name in gpu-work), which is never committed. It records:

- the game's processes: CPU share, resident and virtual size;
- `vm_stat`: free, inactive, wired, pageins, pageouts;
- WindowServer's CPU;
- the game's `console.log` lines;
- the kernel's and WindowServer's `system.log` lines;
- new crash logs, by name and size;
- the framebuffer's properties.

Two limits:
- `ps`'s CPU share on Tiger is a decaying average, not a share of the last second.
- The framebuffer driver publishes its two modes, but not the current one. A successful switch logs nothing, and a
  failed switch logs a kernel line (read, `XenonFramebufferTest.cpp`). So a change the driver does not log is seen only
  on the screen.

Before the run:
- dry run behind a fake ssh: every line kind came out, the fake user name 0 times, and a 14 s stall gave the gap line
  at 11 s;
- the real Xbox's layouts were read in looks: Tiger's `head` has no `-c` and its `ioreg` no `-r`, so the script uses
  `dd` and `ioreg -c`.

## What I expect, written before the start

The start goes through these steps in order. For each: what I expect, and which line shows it.

1. **The launcher's checks pass** (inferred from the survey).
   - Required: system 10.2.0 (Tiger is 10.4.11), QuickTime 4.0 (Tiger has 7), Sound Manager 3.4.
   - Also required: an MP3 sound decompressor and a JPEG graphics importer (QuickTime 7 has both: inferred, not
     listed on the Xbox), and free disk space (90 GB free at 23:36, read).
   - The CPU-type and 500 MHz tests cannot fail in the G5's copy. If the Xbox's copy differs (below), they may be live:
     Tiger reports 3,200 MHz (records), and its answer to Gestalt `'cput'` was never measured.
   - *Shown by:* a dialog of the launcher on the screen (the owner sees it), and the process ending within seconds
     (P end), with no crash log.
2. **The display is the most likely first stop** (inferred).
   - The program asks CoreGraphics for a mode and captures the display (`CGCaptureAllDisplays`,
     `CGDisplayBestModeForParameters…`, `CGDisplaySwitchToMode`; read).
   - The sizes it names are 800x600, 1024x768, 1280x960, 1280x1024 and 1600x1200 (read, one string each).
   - The framebuffer offers 1920x1080 (mode 100) and 1280x720 (mode 101) only (read, `IOFBConfig`).
   - Quake 3 stopped exactly here on 2026-12-15 ("No suitable display mode available", gpu's records).
   - Apple's software renderer may also refuse a full-screen pixel format (gpu's inference, gpu's note on the game's GL needs).
   - *Shown by:*
     - the game's console line or dialog, and P end;
     - for a switch to mode 101, either nothing (a success logs nothing) or the kernel line
       `XenonFramebufferTest: native mode 101 failed…` / `ANA preflight failed` (L);
     - a D line if the framebuffer's properties change.
   - The program has an `AllowWindowedMode` string (read). If there is a windowed setting, it is the way past this
     step, as for Quake 3 (inferred). It is the owner's choice in the game's options. I did not read the game's
     preferences.
3. **The processor does not stop it** (inferred from the survey).
   - None of the 22 forms is in the game's code.
   - The C++ runtime's vector save runs only if `hw.vectorunit` is non-zero. The watcher's first line records the
     value; it was 0 on every default boot measured.
   - *Shown by:* a crash log (K) whose exception is `EXC_BAD_INSTRUCTION` would contradict this. I expect none.
4. **If a window or screen opens: very slow drawing** (guess).
   - On the default the game draws on Apple's software renderer (no Xenos GLD for applications).
   - Quake 3 drew 1.32 frames a second there (row 134, median 696 ms a frame).
   - This game has vertex programs (run on the CPU) and more geometry and larger textures. I guess well under one
     frame a second at 800x600, and the intro movies (Bink, decoded on the CPU) at a few frames a second.
   - None of its three fragment paths is offered there, so it takes its paths without shaders (gpu's note).
   - *Shown by:* the game's CPU share near one processor's worth (S, game_cpu about 100 % with the renderer on one
     thread), WindowServer's share, and what the owner sees.
5. **Textures may fail** (guess).
   - The software renderer offers no S3TC (gpu's records).
   - If the packs hold S3TC data only and the program has no expand path, textures come out missing or white.
   - *Shown by:* the owner's eyes; maybe a console line.
6. **Memory: paging, not a stop** (guess).
   - Tiger has 272 MiB here; 168 MiB was free plus inactive at the idle desktop (records).
   - The program sets no RAM minimum (read).
   - I expect the game's resident size to pass 150 MiB within minutes of loading a level, and pageouts to rise. The
     game slows on the USB disk but goes on.
   - A stop by memory would show as free plus inactive under 5 MiB for a long stretch, then a crash log or the
     system's own "out of memory" lines (L).
7. **Sound and input** (inferred).
   - Sound goes through Miles to the Sound Manager and Core Audio, onto the default's audio driver.
   - Keyboard and mouse go through the program's DirectInput shim, which reads IOKit devices.
   - I expect both to work. A pad is `input`'s question.

So the first start most likely ends at step 2 with a dialog or message about the display. If the game has a windowed
setting, the second start gets to the menu, drawn at well under one frame a second. These are predictions, not
measurements.

## The first start, and why it crashed (read statically, 2026-12-27 00:10 to 00:27)

The owner started the game before the watcher was ready ("it crashed", desk note 00:01:30). It ran on `l3t`, the
default at the time. The lead read the crash report (a look at 00:01):
- 23:59:17, version 1.03b, `EXC_BAD_ACCESS` (`KERN_PROTECTION_FAILURE` at address 0);
- in `GLRender::RequestPool(…) + 52`, under `Model::Model`, `Scene::Scene`, the main menu's scene, and
  `CClientExoAppInternal::DisplayMainMenu`.

My expectation 2 (a display-mode stop) was wrong. The game got past its display settings and died at its first
drawing set-up.

What follows was read in the G5's 1.03, whose functions sit 216 bytes later than 1.03b's: `RequestPool` is at
0x311bd4 in 1.03 and at 0x311afc in 1.03b, by the crash report's +52. That 1.03b does the same is inferred.

1. **The null pointer.** `RequestPool` loads a global pointer to the vertex-buffer pool manager (1.03: 0x4f4294) and
   calls its third virtual method. With the pointer at 0, the vtable load at +52 faults at address 0.
2. **Who sets it.** Only three functions store to it, all called from `GLRender::InitExtensions`:
   - a manager for ARB vertex buffer objects if `AurVertexBufferObjectARBAvailable()`;
   - else one for the APPLE vertex array range with fences if `AurRangeFenceAvailable()`;
   - else a system-memory manager.

   `InitExtensions` always creates one, so a null pointer means it never ran.
3. **Why it never ran.** `InitExtensions` is called only from `CAurInternalGL::Initialize`, once an AGL context is
   current. That function builds one fixed pixel-format list:
   - `AGL_RGBA`, `AGL_DOUBLEBUFFER`, `AGL_NO_RECOVERY`, `AGL_ACCELERATED`;
   - `AGL_DEPTH_SIZE`, `AGL_STENCIL_SIZE` 8, multisample attributes if anti-aliasing is set;
   - `AGL_FULLSCREEN` only in full screen.

   The constants were checked in the 10.4u SDK's `agl.h`. `AGL_ACCELERATED` is stored unconditionally, and the
   instruction pair occurs once in the file, at the expected place. It also occurs once in 1.03b on the Xbox, 304
   bytes earlier (counted in place at 00:30:41), so 1.03b builds the same list (inferred from the pair). If `aglChoosePixelFormat` returns null, it calls
   `aglCreateContext` with no pixel format twice. Both fail, and it returns 0 before `InitExtensions`. Nothing retries
   without the attribute.
4. **The default has no accelerated renderer for applications.** The Xenos GLD for applications is not installed
   there, and Apple's software renderer is not hardware-accelerated. So the pixel format fails, the game goes on to
   its main menu without a context, and it dies at the first pool request. This is inferred from the code and from
   `agl.h`'s meaning of the attribute, not measured.
5. **The display is not what stops it.** The owner saw the resolution change, and the kernel logged 1280x720 and
   back (the lead's record of the start). In `Initialize` the display change comes before the pixel format: the game
   chose a mode the display has (the Win32 shim `EnumDisplaySettingsA`, then `ChangeDisplaySettingsA`, read), and the
   stop came after it. With no matching mode, 1.03's code clears its full-screen flag and uses a window (read). Either
   way the same pixel format follows.

**The settings** (names from the program's strings; the file read on the Xbox in a look at 00:32:51, only its section
names and its `Graphics Options` section):
- The file is `<short name>.ini` in the user's Preferences folder (`{kPreferencesFolderType}\<short name>.ini`). On the Xbox,
  the first start left it in `~/Library/Preferences/<the game>/`: 78 lines, sections
  `Sound Options`, `Game Options`, `Graphics Options` and `Keymapping`.
- Its `Graphics Options` hold one key, `EnableHardwareMouse=1`. None of the display keys is in the file, so the
  defaults in the code apply.
- `com.aspyr.<short name>.plist` holds one key, `ApplicationCrashedAfterRelaunch`.
- Its section is `Graphics Options`, with the keys `FullScreen`, `AllowWindowedMode`, `Width`, `Height`,
  `BitsPerPixel`, `RefreshRate`, `Frame Buffer` and `Disable Vertex Buffer Objects`.
- There is also a display-preferences dialog (`RunGameDisplayPreferencesDialog`).
- None of these removes `AGL_ACCELERATED`. The vertex-buffer key would at most choose another pool type (inferred,
  not traced).

**The way in: a renderer that passes this test.** This is the sequence of `CAurInternalGL::Initialize` in 1.03,
read on the G5. The constants are from the 10.4u SDK's `agl.h`. 1.03b has the same attribute pair (counted in
place); the rest is inferred.

1. `aglChoosePixelFormat(&device, 1, list)` returns a format. `device` is the main display's GDevice
   (`DMGetGDeviceByDisplayID` of `GameDisplay::GetDisplayID()`). The `list` is:
   - `AGL_RGBA`, `AGL_DOUBLEBUFFER`, `AGL_NO_RECOVERY`, `AGL_ACCELERATED`;
   - `AGL_DEPTH_SIZE` *d* (*d* is passed in by the caller, not traced: test 16, 24 and 32);
   - only with anti-aliasing set: `AGL_SAMPLE_BUFFERS_ARB` 1, `AGL_SAMPLES_ARB` *n*;
   - `AGL_STENCIL_SIZE` 8;
   - only in full screen: `AGL_FULLSCREEN`;
   - `AGL_NONE`.
2. `aglCreateContext(format, NULL)` succeeds twice, once for each of the two contexts the game makes from the format.
   On each it sets `aglSetInteger(ctx, AGL_BUFFER_NAME, 1)`.
3. In full screen: `aglDisable(ctx, AGL_FS_CAPTURE_SINGLE)`, then `aglSetFullScreen(ctx, 0, 0, 0, 0)` returns true.
   This is the current mode after the game's own mode change; on the console that was 1280x720. In a window:
   `aglSetDrawable(ctx, GetWindowPort(window))` returns true.
4. `aglSetCurrentContext(ctx)` returns true. Only then does the game read its extensions (`InitExtensions`) and set up
   its buffer pool.

On the default, step 1 fails (inferred: Apple's software renderer is not accelerated). Whether gpu's App GLD passes
steps 1 to 4 is gpu's question. A small program can answer it without the game, in the way of gpu's
`q3-pfcheck.m`. What the game needs after step 4 is in gpu's note on the game's GL needs.

**Not a way:** no setting removes the attribute, and this project does not change the game's program.

**1.03b was not read in full.** The only other copy of 1.03b within reach asks for a licence agreement when it is
attached. This thread does not answer that, so nothing was attached, and 1.03b stays known through its counts and
the instruction pair, read in place.
