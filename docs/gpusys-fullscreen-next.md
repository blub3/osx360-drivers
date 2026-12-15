# gpusys: from fs-test's full-screen path to the App GLD's (2026-12-15)

For `gpu` and the lead, after queue rows 173 (`ft1`, 0.0.6d3) and 175 (`ft3`, 0.0.6d5). Marks: **[measured]** on the
Xbox; **[source]** read in our code; **[not known]** with what would show it.

## What is shown

- Attach, two scanout buffers, Present(fence) flips at the first blank after the fence and returns the next back
  buffer [measured: 59.0 to 59.4 frames a second for 600 s, 0 late, 0 failed flips].
- Present's wait can be interrupted. A full-screen run raises no UWAIT alert in the stall logger [measured: 0 alerts on
  the `ft3` boot; fs-test in U 0 of 576 samples].
- The way back is the planned one at detach, kill and the watchdog [measured: desktop back in 33 to 34 ms after detach
  or kill; 3,017 ms after the last frame by the watchdog].
- A frame's GPU writes are in memory when its fence has passed [measured: compare, 600 frames, 0 stale].
- The GPU copies a CPU-drawn frame from the client's own allocation into the back buffer, at full size or stretched
  [measured: copy 12.0 frames a second, scaled 30.0].

## Still missing, in the order a game would meet it

1. **The attach is for root only.** It needs an administrator client (`XenosGPUClient.cpp:20`), and Tiger refused
   fs-test as the login user [measured, part 0]. Quake 3 runs as the login user.
   - Kernel: a key (for example `XenosGPUFullScreenUser`) that allows the console user's processes too.
   - What the key relies on is shown: the watchdog, and the way back at close.
2. **Only 1920 x 1080 exists.** The framebuffer offers mode 100; 720p only on a native 720p screen; no 640 x 480
   [source, IOGraphics and XenonFramebufferTest].
   - The game either asks for 1920 x 1080, or renders smaller and the GPU stretches its frame (scaled, 30.0/s).
   - What CGL does when Quake 3 asks for a mode that is not there is **not known**. `gpu`'s run with `r_mode` set to a
     missing mode would show it.
3. **The target is tiled** (`XENOS_2D_SCANOUT`, 1920 x 1080, 32-bit ARGB, 8 MiB per buffer; note to `gpu` of 17:24).
   - A resolve straight into the back buffer must write that tiling.
   - Otherwise: resolve into a linear surface of the GLD's own, then one GPU copy into the back buffer (fs-test's copy
     path; its GPU part is small: Present median 12.7 ms, the wait for the blank included).
   - Whether `gpu`'s resolve can write the scanout tiling is `gpu`'s to say.
4. **Frames Apple's renderer draws** (gpu's note of 17:47): there is no CPU mapping of the shown buffers, so the GLD
   copies such a frame into an allocation of its own, and the GPU copies or stretches it in.
   - fs-test spent 70.2 ms a frame at 1920 x 1080 and 17.6 ms at 960 x 540 [measured]. Its drawing writes every pixel
     with a test per pixel into the allocation, so these bound the cost from above [inference].
   - A plain `memcpy` of a finished frame into the allocation is **not measured**. A fs-test mode `memcpy` would
     measure it in one step.
5. **Present blocks until the flip.** With two buffers it must: the next back buffer is the one still shown.
   - In scaled, Present took 15.5 of 33.3 ms a frame.
   - A third buffer would let the next frame start at once. That needs 8 MiB more; where it would come from is
     **not known**.
6. **The watchdog ends full screen after 3 s without a present,** and the client is refused afterwards [measured,
   stall].
   - A level load that takes longer loses full screen for the rest of the game.
   - The key `XenosGPUFullScreenWatchdogMS` goes up to 30,000.
   - Kernel option: let the same client attach again after a watchdog end.
7. **The calls.** The full-screen selectors go through libxenos's general `xenos_screen` (fs-test uses only that).
   - Small wrappers (`xenos_fullscreen_attach`, `_present`, `_detach`) in `xenos_client.[ch]` would give the GLD named
     calls.
   - No kernel change.
8. **The test keys.** `XenosGPUScreenTest` and `XenosGPUFullScreenTest` are on only in the test archive. The game's
   sitting needs a test entry with them, plus item 1's key, as `ft3` has them now.

## Item 5 in numbers: a third buffer (a note, no build)

- **With two buffers a frame takes its work rounded up to the next blank (16.7 ms steps)** [measured, row 175]:
  - scaled: CPU drawing 17.6 ms, Present minimum 9.8 ms; frame median 33.3 ms (two blanks, 30.0/s).
  - copy: CPU 70.2 ms, Present minimum 11.5 ms; frame median 83.3 ms (five blanks, 12.0/s).
  - The wait inside Present is idle time, not work: in scaled, 15.5 of 33.3 ms.
- **With a third buffer a frame would take its work alone** [inference]: the CPU part plus the GPU part. The GPU part is
  at most Present's minimum (its copy, the fence and the shortest wait for a blank).
  - scaled: at most 17.6 + 9.8 = 27.4 ms, so at least 36/s instead of 30.
  - copy: at most 70.2 + 11.5 = 81.7 ms, so about 12/s as now.
  - The gain is largest when the work is just above a multiple of 16.7 ms. A game whose frame takes 35 ms would show
    about 28/s instead of 20.
- **The cost:** 8 MiB more of physically contiguous memory, aligned as the two scanout buffers are. Where they would come
  from is **not known**: the two buffers today are fixed places (0x0F800000 and 0x1F800000), and how much of the GPU heap
  is free during a game is not measured.
- **Conclusion:** the CPU's part decides first (item 4). A third buffer is worth a build only once a frame's work is near
  33 ms and above it.

## The next kernel build (the lead's GO of 18:36)

Built as 0.0.6d6 (`XFT4.MKE`, queue row 176):
- Item 1: the key `XenosGPUFullScreenUser`. With it, a client whose task's uid has an entry in the registry root's
  IOConsoleUsers list may attach too. That is Tiger's `kIOClientPrivilegeLocalUser`, read in xnu-792.25.20: a user logged
  in at the login window, on the console or switched out; any process of that uid passes, an SSH login of the same user
  included. Every other non-root process is refused as before.
- Item 6 needs no kernel change. After a watchdog end the kernel keeps no mark on the client: its lease is freed once
  the way back is done (`reapScanoutTest`), and its next attach is taken as any other. fs-test's mode `again` shows it.
  This keeps the owner's guarantee (the desktop is back within 3 s of the last present, at every attach). A longer
  watchdog would not: the screen would stand for up to 30 s.
- Item 7: `xenos_fullscreen_attach`, `_present`, `_detach` and `_status` in `xenos_client.[ch]`.
- fs-test modes `memcpy` (item 4), `again` (item 6) and `user` (item 1).

## The next kernel build, if the lead agrees (as proposed at 18:36)

0.0.6d6 with item 1 (the user key, off by default) and item 6 (attach again after a watchdog end), plus fs-test modes
`memcpy` (item 4) and `user` (the attach as the login user). The library wrappers (item 7) come in the same commit.
`gpu` answers items 2 and 3.
