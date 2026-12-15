# The interface between the GL plug-in and the kernel drivers

Written by the thread `gpusys` on 2026-12-15 for `gpu`'s review (task 1 of `docs/threads/gpusys.md`). Read from branch
`gpu/xenos-driver` at `82bced8`; every file and line below is of that commit. Nothing was built, run or changed: this
file only describes.

Marks: **[read]** the code says so at the place named; **[counted]** counted by hand from the code named; **[inferred]**
my conclusion from code I read, not run or measured; **[not known]** nobody has shown it, and the line says what would.

Versions: the last commit that touched `XenosGPU/` is `e76b98e` (b23); `XenosAccel/` `62eae80` [read: `git log`]. That
the default archive `XL3S.MKE` holds exactly these builds is the lead's record (decision 34, `THREADS.md` section 6); I
did not unpack the archive to compare [not known: `mkextunpack` of `XL3S.MKE` against a clean build of `e76b98e`].

## 1. Who calls whom

| User-space side | Kernel side it reaches | How |
| --- | --- | --- |
| App GLD (`XenosGLD/src/xenos_gld_app_gpu.c`: Quake 3, Chess) | `XenosGPU`, GPU client | `libxenos/xenos_client.c` (`xenos_open`, `_alloc`, `_submit`, `_wait`, `_free`) |
| Desktop GLD (`XenosGLD/src/xenos_gpu_exec.c`: level 2) | `XenosGPU`, GPU client: memory, submit, wait, screen surface, pointer hold, scanout tests, cached readback | `xenos_client.c` |
| Display/compositor GLD (`XenosGLD/src/xenos_gld_display.c`) | `XenosAccel`, query client; `XenonFramebufferTest`, window client (section 8) | `IOServiceOpen` itself (`xenos_gld_display.c:180-187`, `:557-564`) |
| Check GLD (`XenosGLD/src/xenos_gld_check.c`) | `XenosGPU`, GPU client | `xenos_client.c` (`:59`) |
| `libxenos/xenos_context.c` (contexts for the tests and tools) | `XenosGPU`, GPU client | a backend table, `xenos_backend_tiger.c` |
| `tools/gpu/xenos-gpu.c` and about 15 other tools, `XenosTestBench` | `XenosGPU`, debug client (root) and GPU client | own `IOConnectMethodScalarIScalarO` calls or `xenos_client.c` |
| CoreGraphics and GLEngine (Apple's) | `XenosAccel`'s registry properties and surface client | Apple's own code |

All of it is [read] from the `grep` of `IOServiceOpen` and `xenos_open(` over `XenosGLD/src`, `tools/gpu` and
`XenosTestBench`.

## 2. Finding and opening `XenosGPU`

- `XenosGPU` matches the PCI device `0x58411414` (`XenosGPU/Info.plist:29-34`) and publishes itself only after the GPU
  started (`XenosGPU.cpp:203`, after `startGPU` at `:157`). If the start fails, `start` returns false (`:157-161`) and
  `xenos_open` gets `kIOReturnNotFound` (`libxenos/xenos_client.c:11-15`) [read].
- The start runs once per boot: a second start in the same boot is refused by a mark at heap + `0xF000`
  (`XenosGPU_Ring.cpp:1075-1106`), unless the key `XenosGPUAllowRestart` is set [read].
- Client types (`XenosGPU.cpp:274-301`, `XenosGPUProtocol.h:35-38`) [read]:
  - type 0: the debug client, root only (`XenosGPUDebugClient.cpp:11-20`);
  - type 1: the GPU client, any process.
- At open the GPU client notes whether the caller is an administrator and whether the calling process is named
  `WindowServer` (`XenosGPUClient.cpp:16-34`, `proc_selfname` at `:26-28`). Rights below depend on these and on
  personality keys read at `start` (`:36-46`) [read].
- Every method of both clients is `kIOUCScalarIScalarO`; Tiger carries at most six scalars per call, in and out together
  (`XenosGPUDebugProtocol.h:21`) [read].

## 3. The GPU client's methods (type 1)

Table at `XenosGPUClient.cpp:59-77`; numbers in `XenosGPUProtocol.h:40-52`. "Gate" means the call runs under the work
loop's command gate, in one order with the desktop present, every other client and the timers [read].

| # | Method | In | Out | Gate | Who may | Kernel code |
| --- | --- | --- | --- | --- | --- | --- |
| 0 | Allocate | bytes, flags (0, or 1 = cached readback) | handle, GPU address, bytes given (whole 4 KiB pages) | no (heap lock) | any; flag 1: see below | `XenosGPUClient.cpp:151-158`, `XenosGPU_Memory.cpp:87-178` |
| 1 | Free | handle | none | no (heap lock) | the owner | `XenosGPU_Memory.cpp:183-215` |
| 2 | HeapStatistics | none | heap bytes, free bytes, allocations, largest free block | no (heap lock) | any | `XenosGPU_Memory.cpp:280-299` |
| 3 | Submit | handle, byte offset, words | sequence, reason, word | yes | the owner of the handle | `XenosGPU_Submit.cpp:79-223` (section 5) |
| 4 | Wait | sequence, timeout ms | completed, elapsed µs | no | any | `XenosGPU_Debug.cpp:120-143` |
| 5 | LastRefusal | none | reason, word, detail of this client's last refused batch | no | any | `XenosGPUClient.cpp:183-188` |
| 6 | Status | none | lost (1 after a GPU hang), frames presented, completed fence | no | any | `XenosGPU_Debug.cpp:145-149` |
| 7 | ScanoutTest | operation, fence or PID | none | yes | keys `XenosGPUCompositorScanoutTest`, `XenosGPULiveScanoutTest`; administrator; for the live ones the WindowServer process | `XenosGPUClient.cpp:79-89`, `XenosGPU_Flip.cpp:265-340` |
| 8 | Screen | operation, argument | value | yes, except Wait | Attach: the WindowServer process with key `XenosGPUScreen`, or an administrator with `XenosGPUScreenTest`; the rest: the client that attached | `XenosGPUClient.cpp:93-104`, `XenosGPU_Flip.cpp:432-566` |
| 9 | Pointer | operation, x << 16 \| y, w << 16 \| h | value | yes | as Screen's Attach | `XenosGPUClient.cpp:107-114`, `XenosGPU_Pointer.cpp:555-691` |

Details [read unless marked]:

- **Allocate.** Refused: flags other than 0 and 1 (`kIOReturnBadArgument`); flag 1 without the right
  (`kIOReturnNotPermitted`; the right is an administrator with `XenosGPUCachedReadback`, or the WindowServer process with
  `XenosGPUCachedReadbackWindowServer`) (`XenosGPUClient.cpp:153-154`, `XenosCachedReadbackPolicy.h:17-19`); size 0 or
  larger than the heap (`kIOReturnBadArgument`); no free table entry of 1,024 (`kIOReturnNoResources`); no free run of
  pages (`kIOReturnNoMemory`) (`XenosGPU_Memory.cpp:92-126`). The memory is zeroed before the handle is returned
  (`:155-159`).
- **Free** is refused with `kIOReturnBusy` while the allocation is still mapped anywhere (retain count above 1) or while
  the last batch that referenced it has not completed; `kIOReturnNotPermitted` for another client's handle,
  `kIOReturnNotFound` for an unknown one (`XenosGPU_Memory.cpp:183-215`). `xenos_free` unmaps first
  (`xenos_client.c:109-112`).
- **Wait** polls the fence page once a millisecond (`IOSleep(1)`), at most 10,000 ms, and gives up at once after a GPU
  hang (`XenosGPU_Debug.cpp:127-142`). It is not under the gate.
- **LastRefusal** is overwritten only when a batch is refused by the check (reason not 0, `XenosGPUClient.cpp:175-179`);
  it is never cleared.
- **Screen** operations: Attach, Present, Detach, Status, Wait, Stale, Lift, PointerRect (`XenosGPUProtocol.h:78-118`).
  Wait reads the scan line without the gate and may sleep or spin up to 40 ms (`XenosGPU_Flip.cpp:517-559`).
- **Pointer**: Hold and Release, at most one hold, 100 ms at most (`XenosGPUProtocol.h:54-76`,
  `XenosGPU_Pointer.cpp:526-683`).
- **Memory types** for `IOConnectMapMemory` (`XenosGPUClient.cpp:116-149`): type 0 is the fence page, read only and
  uncached (word 0 = the last completed sequence, `XenosGPUDebugProtocol.h:60-63`); any other type is a handle: that
  allocation, uncached; a cached-readback allocation maps read-only and cacheable, and the cache mode cannot be changed by
  the caller (`:142-145`).
- **Close or exit** of the client: the screen surface or scanout lease ends, the pointer hold ends, and every allocation
  becomes a "zombie" freed once its last batch completed and no mapping holds it (`XenosGPUClient.cpp:48-57`,
  `XenosGPU_Memory.cpp:217-258`, `XenosGPU_Flip.cpp:342-368`). Zombies are reaped at the close and every 32 presents
  (`XenosGPU.cpp:401-403`).

## 4. The debug client (type 0, root only)

Methods `XenosGPUDebugProtocol.h:9-25`, table `XenosGPUDebugClient.cpp:35-54` [read]:

| # | Method | What the kernel allows |
| --- | --- | --- |
| 0 | ReadRegister | any 32-bit register in the 64 KiB window but three data ports (`XenosGPU_Debug.cpp:28-37`) |
| 1 | WriteRegister | only CP and RBBM interrupt control and acknowledge; the cursor block only with `XenosGPUCursorTest` (`:63-86`) |
| 2, 3 | SubmitFence, WaitFence | a fence alone; the same wait as method 4 above |
| 4 | Statistics | frames, busy ticks, fences submitted, fence word, interrupts, last CP interrupt status |
| 5 | Interrupt | registers or removes the GPU interrupt (vector 0x58) (`:222-250`) |
| 6 | GPUWrite | one `CP_MEM_WRITE` inside the managed heap (`XenosGPU_Memory.cpp:304-322`) |
| 7 | InjectHang | a wait that never ends; the GPU is lost for the boot (`XenosGPU_Debug.cpp:156-188`) |
| 8 | DisplayTest | the display pointed at a whitelisted surface for 1 to 10 s (`:272-334`) |
| 9, 10 | Flip, FlipStatistics | page flips 1 to 120 s, the tiled scanout test (`XenosGPU_Flip.cpp:369-425`) |

No plug-in uses the debug client [read: only `tools/gpu/xenos-gpu.c` and the tools open type 0].

## 5. A submission

### 5.1 What the client hands over

PM4 words already written into one of its own allocations, as handle, byte offset (a multiple of 4) and word count
from 1 to 4,096 (`XenosGPU_Submit.cpp:88-107`). Not from a cached-readback allocation (`:98-102`). The words must lie
inside the allocation (`:103-107`) [read].

### 5.2 What the kernel does, in order, under the gate (`XenosGPU_Submit.cpp:79-207`) [read]

1. Maps the allocation uncached into the kernel, for this call only (`:108`), copies the words once into its own buffer
   `_submitWords` with uncached loads (`:113-116`), and unmaps. So the client cannot change them after the check.
2. Lists the caller's live allocations, at most 1,024, under the heap lock (`:120-131`), plus the second scanout buffer
   if this client holds it as screen surface or scanout test (`:134-139`).
3. Runs the command checker over the copy (`:142-159`; section 6). A refusal: `kIOReturnBadArgument`, logged for the
   first 20 refusals of the load (`:153-158`).
4. Waits until the ring is drained: up to 10,000 polls of 10 µs, so up to 100 ms of busy waiting with the gate held;
   then `kIOReturnBusy` (`:161-168`).
5. Writes into the ring: `WAIT_UNTIL` 3D idle and clean; all 32 fetch constants set to 0 (a `SET_CONSTANT` of 192
   words); the client's words; `WAIT_UNTIL` again; five saved registers restored to their values at load
   (`COHER_DEST_BASE_1`, HiZ control, `RB_DEPTH_CLEAR`, `RB_COLOR_CLEAR`, `RB_COLOR_CLEAR_LO`, `:26-32`); the whole
   display state of the desktop present (`initDisplayState`, `XenosGPU_Ring.cpp:373-492`); a `CP_MEM_WRITE` of the new
   fence sequence into the fence page. Then the write pointer (`:171-192`).
6. Notes the fence on every allocation the batch referenced (`:195-204`): these cannot be freed before it completes.

Ring words per submission besides the client's: 196 before and 180 after (of which 165 are `initDisplayState`), so the
client's words + 376 **[counted]**. The ring holds 8,192 words (`include/XenosRegs.hpp:15`, 32 KiB) [read]; because step
4 waits for an empty ring, one submission never meets another in the ring [inferred].

### 5.3 Where the 4,096 is set and checked

There is one constant, `kXenosCheckMaxWords = 4096` (`XenosGPU/src/XenosCommandCheck.h:33`) [read]. It is used:

| Place | Use |
| --- | --- |
| `XenosGPU_Submit.cpp:88` | a submission of 0 or more than 4,096 words: `kIOReturnBadArgument`, before the check |
| `XenosCommandCheck.c:438-443` | the checker refuses 0 words (`kXenosCheckEmpty`) and more than 4,096 (`kXenosCheckTruncated`) |
| `XenosGPU_Submit.cpp:42`, `:56` | the kernel's copy buffer: 16 KiB, allocated at start, wired |
| `libxenos/xenos_context.h:32` | a context's four command slots of 4,096 words (one 64 KiB allocation, `xenos_context.c:25`) |
| `libxenos/xenos_context.c:139` | the precheck's static copy buffer |
| `XenosGLD/src/xenos_raster.h:127` | `XR_PART_WORDS = 4096`, held equal to the kernel's by a compile-time check (`xenos_gld_app_gpu.c:27`) |
| `XenosGLD/src/xenos_gld_app_gpu.c:28`, `:264`, `:327-328`, `:355` | the App GLD's work buffer: commands in the first 16 KiB, vertices after them |
| `XenosGLD/src/xenos_gpu_exec.c:219` | the desktop GLD's `kBatchWords = 4096`: a literal, not tied to the constant |
| `XenosGLD/src/xenos_gld_check.c:205`, `libxenos/xenos_tests.h:24`, `tools/gpu/test-2d.c:116`, `c2b-filter.c:703`, `g4-readback.c:218`, `warp-test.c:207`, `test-bands.c:31` | literals 4,096 |

No method and no registry property tells a program the kernel's limit [read: none in `XenosGPUProtocol.h`, no
`setProperty` of it in `XenosGPU/src`].

### 5.4 Answers of Submit

`kIOReturnSuccess` with the fence sequence; `kIOReturnBadArgument` for a bad count or offset **and** for a refusal by
the check; `kIOReturnNotFound` (no such handle of this client); `kIOReturnNotPermitted` (cached-readback allocation);
`kIOReturnNoMemory` (the kernel map failed); `kIOReturnBusy` (the ring did not drain in 100 ms); `kIOReturnNotReady`
(not presenting, no fence page or no heap); `kIOReturnNotResponding` (the GPU hung earlier in this boot)
(`XenosGPU_Submit.cpp:82-168`) [read]. With an error Tiger returns no output scalars (`XenosGPUProtocol.h:20-22`)
[read], so reason and word are only to be had from LastRefusal.

### 5.5 What a batch finds when it starts, and what it leaves

- All 32 fetch constants are 0 (step 5 above). A batch must set every fetch constant it draws with [read].
- The display state of the desktop present is loaded, with the present's two shaders (`XenosGPU_Ring.cpp:473-491`) and
  `SQ_PROGRAM_CNTL` (`:484`). A batch loads its own shaders [inferred from the order of step 5].
- `RB_MODECONTROL` is whatever the last batch or present left (the suffix does not set it); the checker assumes
  `EDRAM_COPY` at the start (`XenosCommandCheck.c:428`), so a draw before any mode is set is checked as a resolve [read].
- **EDRAM keeps nothing between two submissions.** The desktop present runs every 15 ms whenever the ring is empty
  (`XenosGPU.cpp:14`, `:392-400`) and draws Tiger's whole linear framebuffer into EDRAM before resolving it
  (`:361-370`); `initDisplayState` puts the colour surface at EDRAM base 0 with the screen's pitch (`XenosGPU_Ring.cpp:447-451`).
  libxenos says the same: "EDRAM contents do not survive a batch, so a band must be drawn and resolved in one batch"
  (`libxenos/xenos_bands.h:7`) [read]. That a present can land between two submissions of one client is [inferred]:
  nothing holds the gate between two user calls.
- After the batch: the five saved registers and the display state are written again (step 5) [read].

### 5.6 Order and waiting

All submissions of all clients and the desktop present form one sequence (the gate) [read]. Because every submission
first waits for an empty ring (step 4), a program that submits several batches "without waiting" (as the desktop GLD
does, `xenos_gpu_exec.c:214-218`) still waits in the kernel, with the gate held, until the command processor has read
the previous batch [inferred]. Whether "read" means "executed" there is [not known]: whether the CP's read pointer
passes a `WAIT_UNTIL` before its condition holds; a timed pair of submissions with a known long draw would show it.

## 6. The command checker

One plain C file, `XenosGPU/src/XenosCommandCheck.c`, compiled into the kernel, into `libxenos` (the precheck,
`xenos_context.c:138-163`, used by `tools/gpu/xenos-test.c:1003` and `test-libxenos.c`) and the host test
`tools/gpu/test-command-check.c` [read]. An allowlist (`XenosCommandCheck.h:7-21`).

**Packets** (`XenosCommandCheck.c:419-484`, `:368-417`) [read]:

| Packet | Allowed |
| --- | --- |
| type 0 | register writes, each register through the register rules below |
| type 1 | refused |
| type 2 | filler, skipped |
| type 3 with predicate bits | refused |
| `NOP` (16) | yes |
| `INVALIDATE_STATE` (59) | one word only |
| `SET_CONSTANT` (45) | ALU constants 0 to 2,047, fetch 0 to 191, booleans 0 to 7, loops 0 to 31; type 4 (registers) through the register rules |
| `DRAW_INDX` (34) | 2 words with auto index; or 4 words: 16-bit indices from memory, viz query 0, a list of points, lines or triangles (types 1 to 6), size equal to the index count; the index buffer inside the caller's memory, counted 4 bytes an index ("the unit of the size word is not proven", `:351-353`) |
| `DRAW_INDX_2` (54) | auto index or immediate indices |
| `IM_LOAD_IMMEDIATE` (43) | shader type 0 or 1, the size word matching, and the shader check below |
| `EVENT_WRITE` (70) | cache flush (6) or flush and invalidate (22), one word |
| `WAIT_REG_MEM` (60) | only "`COHER_STATUS_HOST` bit 31 equal to 0", poll interval at most 0xFFFF |
| `WAIT_REG_EQ` (82) | only `RBBM_STATUS` with a mask inside the kernel's own idle mask `0x5F601000`, value 0 |
| everything else | refused (`kXenosCheckOpcode`), among them `MEM_WRITE` (61), `INDIRECT_BUFFER` (63), `ME_INIT`, event timestamps |

**Registers** (`XenosCommandCheck.c:42-57`, `:248-275`) [read]: a fixed list of context and CP registers that hold no
address (wait, coherency size, base and status, instruction store, surface, colour and depth info, VGT index limits,
colour mask, stencil and alpha references, viewport, SQ program control and interpolators, depth, blend and colour
control, HiZ, clip, mode and VTE control, AA config and mask, vertex control, guard band, VS and PS constant bases,
reuse block, copy control, depth and colour clear). Tracked: `RB_MODECONTROL`, the resolve destination's base, pitch
and info, both scissors' bottom right. Restricted values: `TC_CNTL_STATUS` only 1 (texture cache invalidate);
`PA_SC_WINDOW_OFFSET` and `RB_COPY_DEST_PIXEL_OFFSET` only 0; `COHER_DEST_BASE_0` to `_7` only 0. Anything else is
refused (`kXenosCheckRegister`).

**At every draw** (`onDraw`, `:235-246`) [read]:
- every fetch constant written in this batch since the last draw is checked under the type its first word declares
  (`:208-233`): a vertex fetch (type 3) as three address and size pairs; a texture by base, size from format and
  dimensions (32-aligned rows, the pitch if larger, layers), and a mip chain at its own base as an upper bound (every
  level padded to whole 32 x 32 tiles) (`:165-205`);
- in a copy mode (not `NOP`, `COLOR_DEPTH`, `DEPTH_ONLY`) the resolve: a destination set, not a 3D one, its size from
  the aligned pitch, height and format, the smaller of the two scissors inside it (`:138-163`).
- "Inside the caller's memory" means inside **one** of its allocations (`inRegions`, `:82-98`): a span across two
  adjacent allocations is refused [read].

**Shaders** (`xenosCheckShader`, `:277-317`) [read]: whole 3-word slots; only `NOP`, `MARK_VS_FETCH_DONE`, the exec
forms with forward addresses inside the shader, and `ALLOC` other than memory export; an exec-end before the
instructions; loops, calls, returns and jumps refused.

**Not caught, by the file's own words**: a fetch constant read as the other type by a mismatched shader (reads only,
`XenosCommandCheck.h:18-20`) [read]. EDRAM addresses are not memory and are not checked [read: no rule names them].

**Cost**: one pass over the words; at each draw up to 32 fetch slots, each searched linearly through up to 1,024
regions (`:84`) [read]. Its time on the Xbox is [not known]: a host or G5 timing of the checker over row 161's captured
streams would bound it (the G5 is a different processor; only relative numbers carry over).

## 7. GPU memory

- **Where** [read]: the heap XenonPE publishes when its key `XenonGPUHeap` is set, `XenosGPUHeapBase` 0x08200000 to
  0x0FFFFFFF (`XenonPlatform/src/PE/XenonPE_Panic.cpp:24-30`, `:112-116`; RAM Tiger does not manage,
  `docs/gpu-memory-map.md:15`). Without it there is no memory manager and no submission (`XenosGPU.cpp:197-201`).
  `XenosGPU` keeps the first 64 KiB: ring 0x0000, marker 0x8000, vertices 0x9000 and 0xA000, fence page 0xB000, the
  tiled test input 0xC000, the boot mark 0xF000 (`XenosGPU_Ring.cpp:94-100`, `:1075`; `XenosGPU_Memory.cpp:16`). The top
  8 MiB, if 8 MiB aligned, become the second scanout buffer (`XenosGPU_Memory.cpp:27-32`), expected at 0x0F800000
  (`XenosGPU_Flip.cpp:283`, `:478`). Managed: 0x08210000 to 0x0F7FFFFF, 30,192 pages, about 118 MiB **[counted]**.
- **How** [read]: 4 KiB pages, one bit each, first fit from the bottom, a table of 1,024 allocations, handles counting
  up (`XenosGPU_Memory.cpp:95-141`). The EDRAM training at start borrows heap + 1 MiB and refuses to run while any
  allocation exists (`XenosGPU_Edram.cpp:28`, `:286-289`).
- **What one allocation costs** [read]: under the heap lock, a scan of the table and a bit-by-bit first-fit scan of up
  to 30,192 pages (`XenosGPU_Memory.cpp:96-126`); then outside it an `IODeviceMemory`, a kernel mapping, the whole
  allocation zeroed by uncached 32-bit stores, and the mapping released (`:144-171`); then `IOConnectMapMemory` in the
  library (`xenos_client.c:61`). **Measured** (plan log, `docs/gpu-driver-plan.md:1772`, 12-10): the kernel call 3.5 ms
  on average over 2,402 allocations (8.42 s), the mapping 0.07 ms (0.17 s); the sizes are not in that line. How the 3.5
  ms divide between the scan, the mapping and the zeroing is [not known]; the zeroing alone, at E-02's 118 MB/s for
  uncached 32-bit stores (measured from user space), would take about 8.5 ms per MiB [inferred].
- **Free** costs the bitmap clear and a release under the heap lock (`XenosGPU_Memory.cpp:183-215`) [read].

## 8. Shared memory

- The fence page (read only, uncached) and the client's own allocations (uncached; or cached and read only for
  readback) [read, section 3]. Uncached memory takes no `dcbz`: no `memcpy` or `memset` on it (`libxenos/xenos_types.h:15`,
  `XenosGPU_Ring.cpp:92`) [read].
- The second scanout buffer has no user mapping; a client draws into it only through resolves its lease allows
  (`XenosGPU_Submit.cpp:132-139`) [read].
- `XenosAccel` maps no memory to anyone (`XenosAccelSurface.cpp:116-121`, `XenosAccelQuery.cpp:71-76`) [read].
- **A third driver:** `XenonFramebufferTest` (`gpu`'s by `THREADS.md`) has a window client, type `0x584E5741`
  (`include/XenosWindowAperture.h:6-7`), that maps Tiger's linear framebuffer uncached, only to the task that holds
  WindowServer's framebuffer connection (`XenonFramebufferTest/src/XenonFramebufferTest.cpp:166-193`, `:283-301`). The
  display GLD opens it (`xenos_gld_display.c:557-576`) [read].
- The kernel itself reads `IOFramebuffer`'s shared cursor memory and its protected framebuffer fields on
  `XenonFramebufferTest` (`#define protected public`, `XenosGPU_Pointer.cpp:11-25`, `:194-216`); no plug-in sees that
  memory [read].

## 9. `XenosAccel`

Matches `IOResources` (`XenosAccel/Info.plist:19-28`); on the default `l3s` it comes from the boot archive
(`coordination/THREADS.md`, section 6), while its source still says "Loaded by hand, never at boot"
(`XenosAccel.cpp:7`). It never touches the GPU (`XenosAccel.cpp:13`) [read]. What the plug-in side meets:

- **Registry properties**, each behind a personality key (`XenosAccel.cpp:1-20`, `:53-195`) [read]: on
  `XenonFramebufferTest` `IOAccelTypes` (this service's path) and `IOAccelIndex` 0 (key `XenosAccelPublish`);
  `IOCFPlugInTypes` naming `XenosNull2D.plugin` (`XenosAccelPlugIn`) and `IOAccelRevision` 2 (`XenosAccelRevision`), only
  if the framebuffer has none; on `XenosAccel` `IOGLBundleName` = `GLDriverXenosNone`, or `GLDriverXenosLog` with
  `XenosAccelLogGLD`, and `AccelCaps` 1 with `XenosAccelCaps`. Removed again at unload.
- **Surface client** (type 0 = `kIOAccelSurfaceClientType`, key `XenosAccelSurface`, one at a time): method 7
  `SetIDMode` (ID 1 to 256, mode 0x24 only) and method 9 `SetShape` (two scalars and a structure of at most 4,092
  bytes, accepted only with `XenosAccelSurfaceShape`); every other method returns nothing, so the caller gets
  `kIOReturnUnsupported` (`XenosAccelSurface.cpp:100-182`, `xenos_surface_check.h:14-26`). Only the opening task may call
  (`:104`).
- **Query client** (type `'XNGS'` = 0x584E4753, keys `XenosAccelSurfaceQuery` with the two surface keys
  (`XenosAccel.cpp:67-69`), one at a time, only for the task that holds the surface client): method 0, the surface ID
  in, at most 4,096 bytes out: 28 bytes of header and 8 per rectangle, 508 at most (`include/XenosSurfaceQuery.h:10-15`,
  `XenosAccelQuery.cpp:63-89`, `XenosAccel.cpp:268-308`). Used by `xenos_gld_display.c:180-187`.
- **Log budget**: per-client lines limited by `XenosAccelLogLines` (8 if absent) (`XenosAccel.cpp:40-47`, `:70-74`)
  [read].

## 10. What the kernel does with the chip on its own

- **At start, once per boot** (`XenosGPU.cpp:50-205`, `XenosGPU_Ring.cpp:939-1136`) [read]: maps the registers; takes
  the display from XenonPE's CPU refresh (`PlatformStopFB`, `XenosGPU.cpp:173`); halts, resets the busy 3D blocks with
  the known-safe values (never all ones, `XenosGPU_Ring.cpp:494-563`), resets the CP, sets the ring (base at the heap,
  `RB_CNTL` 0x0802000C, `:962-974`), loads and verifies the microcode, `ME_INIT`, markers, pads the ring to 0x420 and
  checks a marker there, writes the display state. GPU interrupts off (`CP_INT_CNTL` 0, `:971`). The EDRAM training
  (libxenon's `edram_init`, key `XenosGPUEdramInit`, on in `XenosGPU/Info.plist:25-26`) runs only when 0x3C40, 0x3C44 and
  0x3C48 read 0, the eject route's state (`XenosGPU_Edram.cpp:247-270`, `XenosGPU_Ring.cpp:944-945`, `:1020-1024`). The
  libxenon streams behind other keys are off. Up to three attempts (`XenosGPU_Ring.cpp:23`, `:1117-1135`).
- **Every 15 ms** (50 with `XenosGPUSlowPresent`), when the ring is empty: Tiger's linear framebuffer drawn as a texture
  into EDRAM and resolved into the tiled scanout buffer (`XenosGPU.cpp:358-450`). When it is not empty: a busy tick; a
  read pointer standing still for 2 s with work queued is a hang: the CP is halted, the CPU refresh takes the display
  back, every later Submit and Wait answers `kIOReturnNotResponding` until the next boot (`:16`, `:338-356`, `:420-428`).
- **With the screen surface** (key `XenosGPUScreen`): the desktop resolved into the second buffer as seed; a flip at a
  VBlank (interrupts off only for the flip's register writes, `XenosGPU_Flip.cpp:57-76`, `:217-223`: the only places in
  either driver that turn interrupts off); the pointer re-presented into the surface (`XenosGPU_Pointer.cpp:119-138`) or,
  in stale mode, drawn into it by the CPU (`:470-498`); the pointer hold under `IOFramebuffer`'s shared lock
  (`:526-683`) [read].
- **Logging**: register dumps at load (again at frame 30), at frame 100, at a stall and at stop; the start's lines again
  at frame 50 (`XenosGPU.cpp:404-417`) [read].
- **At stop**: drain, idle, halt, the CPU refresh back (`XenosGPU.cpp:207-267`) [read].

## 11. Entangled

Where a change on one side breaks the other, and where the brief's boundary does not fit the code.

**E1. The word limit is one constant in a kernel header that user code compiles in.** `kXenosCheckMaxWords`
(`XenosCommandCheck.h:33`) is the kernel's limit, the checker's limit, and through `XR_PART_WORDS`'s compile-time
check the App GLD's band budget (`xenos_raster.h:127`, `xenos_gld_app_gpu.c:27-28`); libxenos and the desktop GLD use
literals (section 5.3). A plug-in built against a larger value and run on an older kernel gets `kIOReturnBadArgument`
for every larger submission; one built against the old value runs on a newer kernel unchanged. No program can ask the
kernel for its limit [read; consequences inferred].

**E2. The checker runs on both sides.** The same `XenosCommandCheck.c` is the kernel's check and libxenos' precheck
(`xenos_context.c:218-243`); `XenosCheckContext` and `XenosCheckResult` are shared structures. A rule changed in the
kernel but not rebuilt into the tools makes the precheck and the kernel disagree [inferred].

**E3. The state contract of a batch is written only in comments.** Fetch constants zeroed before, the display state
and five registers written after, the mode the checker assumes (section 5.5). Every builder in libxenos and the GLD
relies on it (for example every fetch constant set again in every batch). A kernel change of the prefix or suffix
changes what every batch finds [inferred].
The desktop GLD's 2D path also relies on the display state's shaders. Its textured draws load only a pixel shader, so
the first one in a batch runs on the vertex shader and `SQ_PROGRAM_CNTL` that `initDisplayState` left (section 12,
answer 2) [inferred].
**Rule for `gpusys` (the lead, 2026-12-15):** a kernel change does not touch the display state or its shaders unless
`gpu` has agreed to it. A1 (`gs1`) changes neither; it only counts the display state's words.

**E4. EDRAM does not survive between submissions; a band is one submission.** The 15 ms present overwrites EDRAM from
base 0 whenever the ring is empty (section 5.5). So a 32-row strip that needs more than 4,096 words cannot be drawn on
the GPU today, and splitting such a band over two submissions in the GLD (`gpu`'s next step 4 in
`docs/gpu-driver-plan.md:163` at `82bced8`, step 3 of the entry of 09:40 to 10:00 at `3276e92`) would lose the band's colour and depth between the parts, unless the kernel keeps the
present away between them or the GLD saves and restores EDRAM [inferred]. Restoring depth into EDRAM from memory has
never been done on this hardware [not known: a test that resolves a depth band, draws it back and compares].

**E5. Each submission costs a drain, a kernel mapping and 376 ring words.** The kernel waits for an empty ring with
the gate held before each submission (section 5.2, step 4), maps the source allocation anew each time (`:108`), and adds
376 words [counted]. Row 161 (c) needed up to 21 submissions in a Quake frame (`gpu-work/q3-161-c/gld-timedemo.log`,
"app bands", the parts field, which counts submissions, each followed by a wait: `xenos_gld_app_gpu.c:379-385`) and
queue 80 191 in one desktop update (`libxenos/xenos_2d.h:84`). What one submission's own cost is
on the Xbox is [not known]: a tool that submits N empty batches and N batches of 4,096 `NOP`s and times both would show
it.

**E6. A plain bad argument can look like an old refusal.** Submit answers `kIOReturnBadArgument` both ways; libxenos'
context backend then asks LastRefusal and takes any reason not 0 as this batch's (`xenos_backend_tiger.c:32-37`; its
comment at `:33` knows the code is shared), but the kernel keeps the last refused batch's reason forever
(`XenosGPUClient.cpp:175-179`). After any refusal, a later bad count or offset is reported as that old refusal
[inferred]. And since Tiger returns no outputs with an error, the App GLD's "app submit refused" line
(`xenos_gld_app_gpu.c:379`) can only show reason 0 and word 0 [inferred from `XenosGPUProtocol.h:20-22`; a refused
submission's log line would show it].

**E7. Rights and features hang on personality keys that the repository's `Info.plist` does not hold.** The kernel reads
`XenosGPUScreen`, `XenosGPUScreenTest`, `XenosGPUCachedReadback`, `XenosGPUCachedReadbackWindowServer`,
`XenosGPUCompositorScanoutTest`, `XenosGPULiveScanoutTest`, `XenosGPUCursorTest` and others (`XenosGPUClient.cpp:36-46`,
`:97-99`); `XenosGPU/Info.plist` has only `XenosGPUEdramInit`. The tested plists are packed into the archive separately
(decision 34; `docs/handoff-gpu.md:19-25`). The desktop GLD's level 2 needs `XenosGPUScreen` in the archive. The
brief does not say who owns the archive's plist of a Xenos kext [read; the ownership question is the brief's].

**E8. Which GL plug-in the system loads is named by kernel-side properties.** `XenosAccel` sets `IOGLBundleName`
(`XenosAccel.cpp:87-91`) and the profiles set other names at pack time (`docs/handoff-gpu.md:21-22`); the GLD bundle
must carry that name. A rename on either side breaks the other [read].

**E9. Rights depend on the process name `WindowServer`** (`XenosGPUClient.cpp:24-29`): a GLD loaded into another
process never gets the screen surface or the pointer hold [read].

**E10. Where the brief's boundary does not fit the files.**
- *libxenos is two things.* Only `xenos_client.[ch]`, `xenos_backend_tiger.[ch]` and `xenos_types.h` (and the context's
  submission bookkeeping in `xenos_context.[ch]`) are the way to the kernel. The rest (`xenos_cmd`, `xenos_2d`,
  `xenos_bands`, `xenos_shader`, `xenos_state`, `xenos_edram`, `xenos_formats`, `xenos_capture`, the tests) builds GPU
  commands for the GLD and the test bench: GPU programming, `gpu`'s daily work. Giving all of libxenos to `gpusys` would
  put `gpu`'s builders under a sitting-paced owner [read: the files; the judgement is mine].
- *The checker sits in `XenosGPU/src` but is user code too* (E2), and its host test is in `tools/gpu`
  (`test-command-check.c`), which stays `gpu`'s.
- *Kernel headers that user code includes:* `XenosGPUProtocol.h`, `XenosGPUDebugProtocol.h`, `XenosCommandCheck.h`,
  `include/XenosSurfaceQuery.h`: shared files whichever thread owns them.
- *A third driver on the plug-in's path:* the display GLD maps Tiger's framebuffer through `XenonFramebufferTest`'s
  window client (section 8). The brief names only `XenosGPU` and `XenosAccel`; `THREADS.md` gives
  `XenonFramebufferTest` to `gpu`.
- *Files the brief does not name:* `include/XenosRegs.hpp` (the ring and framebuffer lengths, `gpu`'s by `THREADS.md`);
  `XenonPlatform/src/PE/XenonPE_GPU.cpp` (the CPU refresh `XenosGPU` stops and starts, `gpu`'s); the GPU heap's
  publication in `XenonPE_Panic.cpp:26-30`, `:112-115` (`platform`'s); `XenonCoreGraphics/src/adreno_*.xml.h`,
  `a2xx.xml.h` and `XenosFirmware.hpp`, included by `XenosGPU` (`XenosGPU.hpp:55-57`, `XenosGPU_Ring.cpp:13`;
  `XenonCoreGraphics` is `gpu`'s); `XenosEdram.c` (libxenon's `edram.c`) inside `XenosGPU`.

**E11. Tiger's six scalars.** A new method or a wider Submit (for example one that returns the limit or a refusal with
the fence) needs a structure method or packed scalars (`XenosGPUDebugProtocol.h:21`) [read].

## 12. Open questions for `gpu`, and the answers

**Answers (`gpu` through the lead, 2026-12-15 10:10; the boundary is decision 49 and `THREADS.md`, section 2):**

1. Settled: `gpusys` owns `xenos_client.[ch]`, `xenos_backend_tiger.[ch]` and `xenos_types.h`. `gpu` keeps the rest of
   libxenos, with `xenos_context.[ch]`, whose submission bookkeeping changes only by agreement. `XenosCommandCheck.[ch]`
   are `gpusys`'s, and a rule change goes through a `shared:` commit both threads read. The five headers of E10 are
   shared.
2. The App GLD relies only on the fetch constants starting at 0, and every batch sets its own. Each band's start sets
   the vertex shaders, `RB_COPY_CONTROL` 0, HiZ 0 and the whole state, then surface and mode; each strip loads its own
   shaders (`gpu`, for the App GLD only).
   **The desktop GLD's 2D path, read by `gpusys` (10:10 to 10:12) [inferred]:** a chunk sets surface, copy control, viewport,
   scissors, state, mode, vertex fetch and its pixel shader (`libxenos/xenos_2d.c:349-412`). But its textured draws
   load only the pixel shader (`texturePixelShader`, `:240-244`, through `xenos_cmd.c:136-145`), and `xenos_state.c`
   loads no shaders. So the first textured draw of a batch uses the vertex shader and `SQ_PROGRAM_CNTL` the kernel's
   display state left (`XenosGPU_Ring.cpp:474-484`). Later chunks of the same batch use the display vertex shader the
   chunk before loaded for its resolve (`xenos_vertex_tests.c:253-259`). It also sets `SQ_PS_CONST` back "as XenosGPU
   sets it" (`xenos_2d.c:396`, `:404`). **So a change of the shaders in the kernel's display state would break the
   desktop 2D path** (E3). The fill path loads both shaders (`xenos_vertex_tests.c:244-251`).
3. No whole-band count exists: C stops at the refusal (4,101 to 4,109 words), and no call stream of those frames is
   recorded. `gpu` builds a counting mode into its next build.
4. Nothing of `gpu`'s uses LastRefusal. E6 is left to `xenos_backend_tiger` (`gpusys`'s) and to `xenos_context`'s
   callers.
5. The band over two submissions was never built and is off `gpu`'s plan. `gpu` looks at frame 4's remedy within one
   submission (bands of 16 rows).

**The questions as sent:**

1. Which libxenos files do you keep? Proposal: `gpusys` takes `xenos_client.[ch]`, `xenos_backend_tiger.[ch]`,
   `xenos_types.h`; `xenos_context.[ch]` either way by agreement; `gpu` keeps the rest (E10).
2. Does any GLD or tool rely on the state a batch finds (section 5.5) beyond "fetch constants zero" and "the present's
   display state"? For example on `RB_MODECONTROL`, the present's shaders or `SQ_PROGRAM_CNTL`?
3. For task 2: the whole band's words for the four frames refused as too long in row 161 (c) (frames 4, 0xf7, 0xff,
   0x108; C stopped counting at 4,101 to 4,109 words), and the largest band any Quake frame would need, counted without
   the limit (for example by `test-raster` on the captured streams).
4. E6: is the stale LastRefusal known, and does anything depend on it?
5. E4: have you planned how a band split over two submissions keeps its EDRAM, or does step 4 assume the kernel keeps
   it?
