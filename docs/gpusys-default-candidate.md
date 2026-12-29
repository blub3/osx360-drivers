# A new default candidate: the Xenos kexts (gpusys's part)

Proposed by `gpusys` on 2026-12-29 for the lead, on the owner's order of 08:03:05 that day ("Build a new candidate";
the larger memory: "Yes, can it go directly in the new candidate?"). Nothing is built before the lead's word. The
larger memory is the firmware's part: section 6 says only what in XenosGPU and XenosAccel depends on the memory's
size or layout.

## 1. The base

The default `l3t`'s archive `XL3S.MKE` (`e50f827d36f222f33f2ea49710ba7617`, 10 kexts; `docs/default-boot.md`).

| Kext | In XL3S | Its keys (all true) |
| --- | --- | --- |
| XenosGPU | 0.0.5 (b23, `8903ba4`) | `XenosGPUCachedReadbackWindowServer`, `XenosGPUCursorTest`, `XenosGPUEdramInit`, `XenosGPUScreen`, `XenosGPUScreenTest` |
| XenosAccel | 0.0.5 (`960d431`) | `XenosAccelCaps`, `XenosAccelLogGLD`, `XenosAccelPlugIn`, `XenosAccelPublish`, `XenosAccelRevision`, `XenosAccelSurface`, `XenosAccelSurfaceQuery`, `XenosAccelSurfaceShape` |

Read from the G5's unpacked XL3S (`~/osx360-build/gpusys/h13/u-XL3S/`).

## 2. The kexts that change

1. **XenosAccel 0.0.5 → 0.0.5d1** (main since `01045e1`).
   - The executable is `633a9d6d`, and the plist is XL3S's with only CFBundleVersion changed: the same 8 keys.
     `XenosAccelSurfaceLog` is absent, so the surface log is off.
   - Tested alone on XL3S as `XAK1.MKE`: rows 249 (A1 to A5 and B1 to B3 PASS) and 255 (HEALTH PASS).
2. **XenosGPU 0.0.5 → 0.0.6d15** if row 258 passes and the owner merges it; else **0.0.6d14** (main).
   - 0.0.6d15 differs from 0.0.6d14 only in when the stall line is written (a log line).
   - Each has been booted alone on XL3S's keys: 0.0.6d13 as `XH13` (row 237), 0.0.6d14 with the present priority as
     `XPP2` (rows 241 to 248), 0.0.6d15 as `XST1` (row 258).
   - The play ran on 0.0.6d11 (`fo11`, rows 228, 252, 270), on XR64's base, not on XL3S's.

## 3. XenosGPU's keys in the candidate

- **Kept as in XL3S:** the five above, true.
- **Added for the owner's play** (as on `fo11`, whose plist has exactly these four besides XL3S's five):

| Key | Value | Why |
| --- | --- | --- |
| `XenosGPUFullScreenTest` | true | The full-screen attach. Without it the attach is refused (0.0.6d13, K10). |
| `XenosGPUFullScreenUser` | true | A console user's program may attach. The play starts as the login user. |
| `XenosGPURing64K` | true | The 64 KiB ring in the GPU heap, so a submission may have up to 15,360 words. |
| `XenosGPUSubmitWordsFullScreenOnly` | true | More than 7,680 words only for the attached full-screen client; every other client keeps 7,680. |
| `XenosGPUFullScreenWatchdogMS` | N, from gpu's numbers | Decision 115: a map load longer than 3 s ends the attach (row 270: 3.014 and 3.011 s). |

- **The watchdog's time N:**
  - The kernel clamps it to 500 to 30,000 ms (`XenosFullScreen.h` 32 to 49) and reads it at each attach.
  - My rule: twice the longest no-frame gap of the measured loads, rounded up to a whole second, at most 20,000 (decision 114's bound).
  - Decided otherwise (decision 117, 08:17 on 12-29): 25,000 for `dc1`, from gpu's numbers (the longest gap in a load while
    attached on record 19.72 s). The 20,000 had no reason in the code, only decision 114's bound for `fshold`; the kernel
    clamps to 500..30,000 and its arithmetic holds to 42.9 s.
  - The cost: a client that hangs whole holds the screen for N ms instead of 3,000. A crash or an exit still ends it at once.
  - Not known: the longest load. gpu sends the numbers.
- **The present priority (`XenosGPUPresentPriority`, 2 in XPP2) stays off here.**
  - Its only use is the desktop while a client keeps the ring busy. While a full-screen client is attached the desktop
    is not presented.
  - Row 248 judged it HELPS only against an older base (row 215), and the control was NOT VALID (decision 99).
  - Leaving it out keeps the change set small. It can be a later step, after a valid control.
- **Never in a default (test switches):**
  - `XenosGPUTigerMemory`, `XenosGPUForceReset`, `XenosGPULibxenonInit`, `XenosGPUXeGInit`, `XenosGPUXeGInitFirst`,
    `XenosGPUXeInit1`;
  - `XenosGPUNoPageCheck`, `XenosGPUPsEvent`, `XenosGPUSlowPresent`, `XenosGPUAllowRestart`;
  - `XenosGPUCachedReadback`, `XenosGPUCompositorScanoutTest`, `XenosGPULiveScanoutTest`,
    `XenosGPULiveScanoutRepeatTest`, `XenosGPUTiledScanoutTest`, `XenosGPULogAllocationTail`.
- **The owner's word needed:** the full screen was written as a test. Its header says no default archive has it, on
  the owner's words of 2026-12-15 16:37:54: "You can do the kernel work for full screen in parallel, just for a test,
  it doesn't need to go live".
  - Putting `XenosGPUFullScreenTest` and `XenosGPUFullScreenUser` in a default changes that. It needs the owner's own
    words that the full screen goes into the default.
  - The order of 08:03 names the stick's default and the memory.
  - The header comments would change with it; the behaviour would not.

## 4. The order: one kext per test archive, every other plist equal to the tested one (decision 34)

| Step | Archive | Changed against the step it builds on | Rows |
| --- | --- | --- | --- |
| 1 (done) | XAK1 = XL3S + XenosAccel 0.0.5d1 | XenosAccel | 249, 255 |
| 2 (running) | XST1 = XL3S + XenosGPU 0.0.6d15, XL3S's five keys | XenosGPU | 258 |
| 3 | XL3S + XenosGPU 0.0.6d15 with the five keys of section 3 added | XenosGPU's plist only, against step 2 | Tiger's checks; the boot reading (as row 258); the owner's play with 0 watchdog ends at the map loads; the desktop without a full-screen client |
| 4 | the candidate = step 3 + XenosAccel 0.0.5d1 | XenosAccel, its plist XAK1's | Tiger's checks; the default's regressions on a cache boot and on a boot one by one; the night |
| 5 | step 4's archive with the firmware's larger memory | the firmware file only | its own rows (firmware's); the regressions and the GPU heap's place (section 6) |

Step 5 comes after step 4, not with it: the GPU heap and the screen buffers' places depend on the memory map
(section 6). One change per test keeps a fault traceable.

## 5. What must be measured again before it can be a default

- **Tiger's checks of each archive:** mkextunpack against XL3S, `kextload -n -t`, and the no-load link.
- **The default's regressions** (rule 11, `tools/host/xbox-health.sh`) on both kinds of boot. XenosGPU's start has
  changed a great deal since b23: the 64 KiB ring, the submit hold, the fence wait by the time base.
- **The desktop without a full-screen client**, the desktop drawn by the GPU, as on l3s:
  - GUI restarts (the 2026-12-14 stall came inside one);
  - the screen saver;
  - sound by ear;
  - a level 2 session with the GLD installed for it;
  - a program drawn in a window;
  - the owner's look.
- **The owner's play:** the map loads with 0 watchdog ends; the way back at the game's end.
- **A night under load on three processors (PIR 0, 2, 4).** Rule 12: the default's three processors with the Xenos
  driver have about 110 minutes behind them, no night; a3p's 420 minutes were without the Xenos kexts.
  - The night: 420 to 480 minutes under `fork-storm.sh`, with the candidate's XenosGPU presenting the desktop.
  - A GPU client runs at intervals, and the pointer moves at least every 15 minutes (the screen saver).
  - Health at the end. The night needs the owner's words.
- **Numbers to measure again:**
  - the boot's kernel lines lost to the message buffer (l3s lost "SMP enabled for thread mask" behind XenosGPU's
    register lines; 0.0.6d15's start lines differ);
  - the boot kind's page numbers (they belong to a profile);
  - any desktop timing measured on l3t.

## 5a. Step 4 (`dc2`): the longest gap, five readings against five (decision 119; proposed 2026-12-29 09:07)

**The archive.** `XDC2.MKE` `4b0ddf8bb0b2d9393b06b758fbbde69e`, 512,512 bytes: XDC1's content with only XenosAccel
replaced as XAK1 carries it (`633a9d6d`, `1bdb6181`), written without unreferenced payloads by `mkext-compact.py`
(`dc4-build.sh` gives 676,896 bytes, `56256cb6`, kept as the intermediate). Compacting XL3S and XH13 gives them back
byte for byte, so XDC2's layout is the one every default boot has had. Against dc1, two things differ: XenosAccel
(0.0.5 -> 0.0.5d1) and the archive's layout (XDC1 is 646,080 bytes with 136,448 unreferenced); every plist and
executable but XenosAccel's is byte-identical (entry by entry and by mkextunpack on the G5).

**The reading.** `dc1-spread.sh`'s test (row 274's sizes test five times in a row) FIRST on the `dc2` boot, R1 to R9 as
row 276 has them (with dc2's kexts and archive). Against row 276's five on dc1 (177.5, 193.4, 193.5, 242.2, 322.4 ms
at 7,680 words; median 193.5, maximum 322.4):

- **M, the median of the five at 7,680 words: at most 290 ms** (1.5 times row 276's 193.5).
- **X, the maximum of the five: at most 484 ms** (1.5 times row 276's 322.4).
- Controls, the same rule on the maximum: at most 26 ms at 1 word (1.5 times 17.2) and 68 ms at 4,096 words (1.5
  times 45.6).
- Reported, not judged: the ten sorted together and the count of step 4's five above row 276's maximum and below its
  minimum.

**What five against five can show:** a lengthening that moves the median by half or more, or a new gap beyond half
again the longest seen; and a consistent shift: if nothing changed, all five of one boot above all five of the other
happens by chance in 1 of 252 orders (0.4 % for one side, 0.8 % for either). **What it cannot show:** a change smaller
than the spread inside one boot (row 276 spans a factor of 1.8: a median moved by 10 to 30 % is not told apart from
it); a difference between boots (row 276 is one boot, and it ran after a live map and two demo rounds on that boot,
where step 4's runs first); and a cause (the archive's layout and XenosAccel change together in step 4). The open point
of decision 119 stays open: whether dc1's keys lengthen the gap against st1's needs five readings on a boot with st1's
keys.

## 6. What in XenosGPU and XenosAccel depends on the memory's size or layout

- **The GPU heap.**
  - All of XenosGPU's GPU memory is the heap XenonPE publishes as `XenosGPUHeapBase` and `XenosGPUHeapSize`:
    0x08200000 to 0x10000000, 126 MiB (`XenonPE_Panic.cpp` 29 and 30, platform's).
  - The panic record is at 0x08100000, and the whole range is RAM Tiger does not manage (`docs/gpu-memory-map.md`).
  - `XenosGPU::initHeap` only reads the two numbers. It checks nothing against Tiger's memory: if the larger memory
    gives Tiger any part of 0x08100000 to 0x0FFFFFFF, the GPU and Tiger write into the same pages.
- **The heap's edges.**
  - Its first 64 KiB (128 KiB with the 64 KiB ring) hold the ring, the marker, the vertices and the fences.
  - Its last 8 MiB are the second screen buffer, and only when they are 8 MiB aligned (`XenosGPU_Memory.cpp` 28 to 32).
  - The screen surface and the full screen refuse unless that buffer is exactly 0x0F800000 (`kXenosGPUScreenAddress`,
    `XenosGPUProtocol.h` 33; `XenosGPU_FullScreen.cpp` 56). So the heap must keep its end at 0x10000000.
  - The tools and host tests hold 0x0F800000 and 0x1F800000 as constants. Whether the GLD does: not checked (gpu's
    code).
- **The desktop's own buffer.** It is read from the display register (0x1F800000, the firmware's tiled screen in the
  top 16 MiB; Tiger's linear framebuffer is at 0x1F000000). The top 16 MiB must stay outside Tiger's memory
  (OpenBIOS: "XNU must not use the top 16MB").
- **Size.**
  - GPU allocations come from the heap only, not from Tiger's RAM (Tiger's RAM only with the test key
    `XenosGPUTigerMemory`).
  - A larger Tiger taken from below 0x08100000 changes nothing in XenosGPU. The candidates are the 8 MiB at 0x04800000,
    the 40 MiB at 0x05600000, and the two ranges whose owner is unknown.
  - If the heap shrinks instead, the programs get less GPU memory. How much the games use at most: not known to me;
    gpu's numbers show it.
- **Indirect.** A larger Tiger changes the kernel's memory layout: the boot's page numbers move, and numbers that could
  depend on memory are measured again.
- **XenosAccel:** no physical address or memory size of its own (a search of `XenosAccel/src` finds none). It works
  through IOGraphics and XenosGPU's clients.
