# Knights of the Old Republic: the owner's first start on the Xbox

Thread `altivec`, 2026-12-26, on the lead's order of 23:35.

- The owner copied the game onto the Xbox (desk note of 23:28:48) and starts it by a double click.
- This thread starts nothing and answers no prompt: a serial, disc or licence question is the owner's.
- Sources are marked as in `KOTOR-SURVEY.md`: **read**, **records**, **inferred**, **guess**.

## The copy on the Xbox

(Filled in after the copy, below.)

## The observation

`altivec/tools/kotor-watch.sh` (`9e1921f`) makes looks only, once a second, over one ssh session. Its output goes to
`gpu-work/kotor-first-start/<date>-<time>/`, which is never committed. It records:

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
   - Apple's software renderer may also refuse a full-screen pixel format (gpu's inference, `kotor-gl-needs.md`).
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
