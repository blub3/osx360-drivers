# gpusys: a program's GL picture to the screen without the processor's copy (a reading, 2026-12-15)

The lead's task after decision 53. No build, no Xbox work. Marks: **[source]** read in published source or in ours;
**[binary, gpu]** read by `gpu` in Tiger's binaries (`docs/gpu-tiger-gl-stack.md`); **[measured]**; **[inferred]**.

**Read:** Apple's IOKitUser `graphics.subproj/IOAccelSurfaceControl.c` and `.h` at tag `IOKitUser-388`, and IOGraphics
`IOGraphicsFamily/IOKit/graphics/IOAccelSurfaceConnect.h`, `IOAccelClientConnect.h` and `IOAccelTypes.h` at `IOGraphics-193.2`
(github.com/apple-oss-distributions, raw.githubusercontent.com; nothing saved). `IOKitUser-388` calls `IOConnectCall*Method`,
which Tiger's IOKit does not export, so it is a later version. Its 22 functions are exactly the 22 `IOAccel…` functions
that the 10.4u SDK's IOKit exports [measured: `nm` on the G5, 15:32]. The method numbers of `IOGraphics-193.2` (the Tiger
series, March 2007) are those `gpu` read in Tiger's code, and `XenosAccel/test/check-abi.c` compares them with the 10.4 SDK.

**The evidence (gpu, row 169, `sample` of Quake 3):** `CGLFlushDrawable` 24 % of the main thread; under it,
`glsSwapBuffers` → `CGSLockWindowRectBits` 10 %, and our picture copy 6 % [measured, gpu]. That is a window drawable
presented through the window's backing store [inferred, the lead].

## 1. The surface calls and the kernel methods they reach [source]

| Library function | Kernel method (number) | What goes in / out |
|---|---|---|
| `IOAccelCreateSurface(accelerator, wID, mode, &c)` | `IOServiceOpen` type `kIOAccelSurfaceClientType` (0), then `SetIDMode` (7) | ID and mode bits (depth 0x3/0x4…, `0x10` stereo, `0x20` windowed) |
| `IOAccelDestroySurface` | closes the connection | |
| `IOAccelSetSurfaceFramebufferShape` | `SetShape` (9) | options, framebuffer index; `IOAccelDeviceRegion` (count, bounds, rectangles: 12 + 8 bytes each) |
| `…WithBacking`, `…WithBackingAndLength` | `SetShapeBackingAndLength` (17) | the same plus a backing address, row bytes, length (method 6 has no caller in this library) |
| `IOAccelSetSurfaceScale` | `SetScale` (8) | `IOAccelSurfaceScaling` |
| `IOAccelWriteLockSurface[WithOptions]`, unlock | 14 [3], 15 [4] | out: `IOAccelSurfaceInformation` (address[4], row bytes, width, height, pixel format, flags…); options "in backing / in accel / don't care" |
| `IOAccelReadLockSurface[WithOptions]`, unlock; `IOAccelQueryLockSurface` | 12 [0], 13 [1]; 11 | |
| `IOAccelFlushSurfaceOnFramebuffers(c, options, mask)` | `Flush` (10) | "Flush surface to visible region" |
| `IOAccelReadSurface`; `IOAccelSurfaceControl` | `Read` (5); `Control` (16) | `GetState` (2) has no library function |

- The library asks the window server nothing. Whoever calls it supplies the ID and the region. The region's
  `bounds` are the "unclipped surface rectangle in device coords", and only its rectangles are "copied to the frame
  buffer during a flush" (header comments). `IOAccelWaitForSurface` makes no call. [source]
- **On Tiger the callers are inside WindowServer** [binary, gpu]:
  - Its display surface: ID 1 to 256, mode `0x24`. At every update: shape (options `0x5` and frame or beam sync), query
    lock, write lock, write unlock, flush with mask `1 << index`, then the empty shape. With GL: shape, GL drawing,
    `glFlush`, empty shape.
  - `CGXBindSurface`, "accelerated windows of programs", with the mode from the caller.
  - `allocateBackingSurface`, a window's backing store as a texture.
  - No caller in a program's own process was read.

## 2. What XenosAccel does today, and a program's context [source]

- `l3s`'s archive (`XL3S.MKE`, unpacked on the G5) has all its keys on: Publish, PlugIn, Revision, Surface,
  SurfaceShape, SurfaceQuery, LogGLD and Caps.
- **The surface client (type 0):**
  - One at a time: a second open gets `kIOReturnExclusiveAccess` (`XenosAccel.cpp:321`).
  - `SetIDMode` (7) only with an ID of 1 to 256 and the mode exactly `0x24`.
  - `SetShape` (9) only with framebuffer index 0 and options up to `0xff`. The shape is kept and nothing is drawn with it.
  - **Every other method is refused:** locks 0–4 and 11–15, read 5, the backing shapes 6 and 17, scale 8, flush 10,
    control 16. No memory is mapped (`XenosAccelSurface.cpp:100` to `121`).
- **The query client** (`'XNGS'`, ours) gives the shape of the surface that the caller's own task holds. It is used by the
  level 2 GLD inside WindowServer.
- **WindowServer takes the one surface client for its display surface** (ID 1, mode `0x24`) [measured 2026-12-01, s3;
  for today's boot inferred].
- **So a program's GL context cannot get a surface from XenosAccel today:**
  - A second surface (`CGXBindSurface` in WindowServer) is refused while the display surface is open.
  - Its mode and ID need not be `0x24` and 1–256 [inferred].
  - The program's own task holds no surface, so the query client answers it "not permitted".
- **Whether WindowServer would even try for Quake 3's context is not known.** The sample shows a window drawable.

## 3. What the kernel side would have to add

The aim: at the App GLD's swap, the chip resolves from EDRAM, or copies the GLD's colour buffer, into the screen's
buffer, only inside the window's visible rectangles.

- **Several surfaces in XenosAccel** [inferred from 1 and 2]:
  - one surface client per surface ID, with the modes WindowServer uses for programs' windows;
  - a shape kept per surface;
  - perhaps the backing shapes 6 and 17, if WindowServer sends them for such surfaces [not known].
  - Locks and flush can stay refused if the picture comes only from the chip. WindowServer asks for them only on its
    path without GL [binary, gpu; inferred for programs' surfaces].
- **The link from the program to its surface:**
  - The GLD learns (connection, window, surface) when the drawable is attached [binary, gpu: `CGLSetSurface`'s
    arguments].
  - The kernel would have to let the GLD's own XenosGPU client, in the program's task, name that surface and use its
    current shape. Today the shape lives in XenosAccel and only the holding task may read it [source].
  - Crossing that boundary is the new part; it is not designed here.
- **The work on the chip:**
  - One resolve or copy per visible rectangle, at that rectangle's place in the screen's buffer.
  - The kernel would clip to the shape itself, so that a program never writes outside its window [inferred]. Today a
    submission may name only the caller's own allocations (`XenosGPU_Submit.cpp:129` to `145`) [source].
- **Which buffer is the screen, and who overwrites it** [source, `XenosGPU.cpp:369` to `378`; `XenosGPUProtocol.h` B-01]:
  - Without level 2, the shown picture is the scanout. The present timer draws the desktop into EDRAM and resolves it
    to the scanout every 15 ms.
  - With level 2, the shown picture is the screen surface. Only WindowServer's GLD resolves into it ("a resolve
    destination of that client only").
  - Either way a program's picture written there is drawn over at the next present or composite, unless that writer
    leaves the area alone or draws the program's picture itself [inferred].
  - Whether Tiger's WindowServer leaves a bound surface's area alone is not known.
- **What decides the shape:**
  - WindowServer. It knows the windows' places and order, so the rectangles are the window's visible parts, clipped by the
    windows above it [inferred from the header's comment and the display surface's use].
  - The kernel only receives the shape, by `SetShape`. When WindowServer sends it for a program's surface (move, resize,
    a window passing over), and with which options (frame sync, beam sync, non-blocking), was not read.
  - A blit would use the latest shape; what Apple's drivers do with the sync options is not in these sources.

## 4. Not known, and what would show it

1. **Does Quake 3's context get a surface at all, or stay a window drawable?** Which renderer property makes
   libGLSystem or AppKit choose a surface is not known. → `gpu` reads `glsAssignDrawable`, `CGLSetSurface` and the window
   drawable's path in Tiger's binaries.
2. **Does WindowServer open a surface client for a program's window with our accelerator?** If it does: with which ID
   and mode, and which shapes (bounds, rectangles when another window overlaps, options)? → A XenosAccel build that, under
   a new key off by default, accepts more surface clients and any mode and only logs (no memory, no drawing). Then a GL
   program in a window that is moved and overlapped. Needs a build, an archive and a start.
3. **Does WindowServer leave a bound surface's area alone?** → The same run: is the window's backing store still drawn
   there?
4. **What does the chip cost?** A resolve of a 640 × 480 picture per frame into a rectangle of the screen. → Timed later
   with the debug client.
5. **What would the change save?** 10 % + 6 % are measured [gpu]. What would replace them (the shape lookup, one more
   submission) is not.

## 5. Three points from an outside answer (the lead's addition to decision 53)

Read in libxenon (`Free60Project/libxenon` at `6be28d94`, `libxenon/drivers/xenos/`) and Xenia (`xenia-project/xenia`,
`master` on 2026-12-15, `src/xenia/gpu/`); nothing saved. libxenon runs on this chip. Xenia is an emulator: its code shows
what its authors implemented, not what the chip does; it is marked **[Xenia]**.

### A. Indirect buffers

- **libxenon submits through them** [source]:
  - It writes its commands into a "secondary" buffer (`rput32`, `xe_internal.h:14`).
  - A kick writes the CPU cache back for the segment (`xe.c:111`), makes the chip's view of it coherent with 11 words
    in the primary ring (`xe.c:83-94`, `:112`), and puts `0xC0013F00, address, length` into the primary ring (`xe.c:113-114`).
  - It then writes the ring's write pointer (`xe.c:97-106`). It kicks when 1,024 words have gathered
    (`xe.c:136-147`) and in `Xe_Execute` (`xe.c:1278-1282`).
- `0xC0013F00` is a type-3 packet, opcode `0x3F`, two data words [Xenia: `PM4_INDIRECT_BUFFER = 0x3f`, `xenos.h:1577`;
  the packet layout `xenos.h:1657-1664`]. Xenia runs the buffer at the address with up to `0xFFFFF` words
  (`command_processor.cc:943-953`). The chip's own limit is not known.
- **Our kernel has never emitted one** [source: no `0x3F` packet in `XenosGPU/src`]. The check refuses indirect buffers
  inside a client's words (`XenosCommandCheck.h:12`), and that must stay: only the kernel may point the chip at memory.
- **What it would change for us:**
  - **The limit [inferred]:** 7,680 words exists so that prefix, words and suffix fit into the drained ring
    (`XenosSubmitLimit.h:40`; `XenosGPU_Submit.cpp:14-15`). With the client's words in an indirect buffer, the ring takes
    only prefix + 3 + suffix. The limit becomes the size of the kernel's buffer and of the check (`kXenosCheckLimitWords`,
    `XenosCommandCheck.h:36`).
  - **The copy [source and inferred]:**
    - Today the words are copied twice: from the client's allocation into `_submitWords` ("the client cannot change them
      afterwards", `XenosGPU_Submit.cpp:7`, `:120-122`), then into the ring (`:185-187`).
    - The first copy must stay, or the client could change the words after the check. It would go into a kernel-owned
      buffer in GPU memory, which the indirect buffer then names. Only the second copy goes away.
    - How much of the measured 0.37 µs per word is the ring copy is not known: that needs the kernel's time split,
      proposal (a).
  - **The 376 words [inferred]:** they stay in the ring unless their fixed parts also become kernel buffers written once.
    Those parts are the 192 zeroed fetch constants and the 165 words of the display state, which change only with the
    display mode [inferred: `initDisplayState` (`XenosGPU_Ring.cpp:395`) writes the scissors from the width and height]. Each would then cost 3 ring words.
- **What speaks against it, as we drive the chip:**
  - **The present waits for a drained ring and otherwise skips its tick** (`XenosGPU.cpp:400`) [source]. One long
    indirect buffer keeps the ring busy as long as the same words in the ring would. Without the limit, a batch could hold
    the screen longer than today. Measured in part 1b with 7,680-word batches back to back: 22.0 frames a second and a
    longest gap of 162.1 ms [measured]. So an unlimited batch needs a present that queues behind the batch instead of
    skipping [inferred].
  - **The drain before each submission** (`XenosGPU_Submit.cpp:167-173`) is there for room in the ring [source:
    `:14-15`]. With an indirect buffer it would not be needed for room. Whether anything else relies on it (the
    present's state, the pointer) is not known: read `initDisplayState`'s users before dropping it.
  - **Coherence:** libxenon makes the chip's view of the buffer coherent before each kick (`xe.c:111-112`). We would have
    to do the same, or keep the buffer uncached [inferred]. Which of the two the GPU heap's mapping needs was not read.

### B. Waiting without the sleep

- **What we use today** [source]:
  - A fence is a `CP_MEM_WRITE` of a rising sequence into the fence page at the end of each submission
    (`XenosGPU_Submit.cpp:196-198`).
  - `waitFence` reads the page and calls `IOSleep(1)` between reads (`XenosGPU_Debug.cpp:123-145`, the sleep at `:138`).
    A sleeping wait took 1,009 to 1,025 µs in part 1b [measured]. No interrupt is used.
- **The interrupt as it stands** [source]:
  - With `XenonGPUInterrupt` on, which `l3s`'s archive has (XenonPlatform's plist, read on the G5), thread 0 sends vector
    `0x58` to a driver that has registered it (`XenonInterruptController.cpp:79-82`, `:266-273`). Otherwise the GPU's
    CP and RBBM sources are masked and acknowledged (`XenonPE_Panic.cpp:324-333`).
  - A secondary thread drops every device vector (`XenonInterruptController.cpp:257-260`).
  - XenosGPU registers a filter only on its debug client's request. The filter acknowledges and counts and wakes nothing
    (`XenosGPU_Debug.cpp:209-262`). No XenosGPU code enables a source.
  - Measured on 2026-11-26 [measured]: `CP_INT_CNTL`, `CP_INT_STATUS` and `RBBM_INT_CNTL` read 0;
    `RBBM_INT_STATUS` read `0x00080001` (`docs/gpu-driver-plan.md:4967-4971`).
  - Vector `0x58` once arrived on PIR 2 (`docs/gpu-panic-and-interrupts.md`). E-04, which would show the target thread,
    has not run.
- **The open code:**
  - **libxenon** uses no interrupt for the GPU [source: no interrupt in `xe.c` or `xenos.c`]. Its wait writes a scratch
    register from the stream (`xe.c:1286`). The chip copies that register into memory (scratch write-back set up at
    `xe.c:985-986`), and the processor polls it without a sleep, up to 2^24 times (`xe.c:1284-1300`).
  - **Xenia** has two sources:
    - 0, the VBlank, raised on CPU 2 (`graphics_system.cc:263-272`);
    - 1, the stream's `PM4_INTERRUPT` (opcode `0x54`, `xenos.h:1622`), whose one word is a mask of six CPUs, one callback
      for each set bit (`command_processor.cc:900-913`).

    These model the console system software's graphics callback, not the chip's registers: they do not show which
    register enables or acknowledges them on the chip [inferred from the code's form]. Xenia also has
    `PM4_EVENT_WRITE_SHD` (`0x58`), a memory write when the shaders are done (`command_processor.cc:1194-1217`).
  - The CP's own sources (ring, software, indirect buffer, error) are named after a related chip's Linux headers in
    `docs/gpu-panic-and-interrupts.md`. On this chip they have not been tried.
- **Would an interrupt replace `IOSleep(1)` and the skipped ticks?** [inferred]
  - Yes in principle: an interrupt packet after the fence could wake the waiter at once, and could start the present
    when the ring drains instead of at the next 15 ms tick.
  - Two things are not known: whether the chip raises it on thread 0 at all, and how fast the wake-up is.
  - **On `l3s` PIR 2 runs Tiger.** If the chip aims `0x58` at PIR 2, as it did once, the platform drops it there
    (`XenonInterruptController.cpp:257-260`) and the waiter never wakes. Whether the source then raises it again and again
    is not known. A fallback poll must stay.
  - The test is E-04: count `0x58` per thread with one interrupt packet emitted by the kernel. It may freeze the console
    and needs a restart, so it needs the owner.
  - Without an interrupt, proposal (b) (poll about 200 µs, then sleep) removes the 1 ms step for short batches.

### C. A resolve into the screen's buffer at the window's place

- **What a resolve can do:**
  - It copies one rectangle out of EDRAM, in blocks of 8 × 8 pixels: Xenia rounds the rectangle outward to 8
    (`draw_util.cc:893-902`, `xenos.h:983-984`) [Xenia]. libxenon: "NO, you can not resolve arbitrary areas or even
    shapes" (`xe.c:1076`); its resolve always starts at (0, 0) of the surface (`xe.c:1069-1081`) [source]. Our resolve of
    100 × 90 once hung the GPU, and resolves are now rounded to 8 × 8 [measured].
  - In Xenia the rectangle is the draw's corners plus the window offset (`PA_SC_WINDOW_OFFSET`), clipped by the scissor
    (`draw_util.cc:868-889`). It lands at the same x, y of the tiled destination (`RB_COPY_DEST_BASE`, `RB_COPY_DEST_PITCH`).
    The base can move only in whole 32 × 32 tiles for 4-byte pixels, the rest is an offset in steps of 8
    (`draw_util.cc:1002-1034`, `xenos.h:1160-1169`) [Xenia].
- **What follows for question 3** [inferred]:
  - The program's picture would have to sit in EDRAM at the window's screen place, or be shifted there by the window
    offset.
  - Each visible rectangle needs its own resolve.
  - Edges that do not lie on 8-pixel lines (most windows' edges, and the edges where another window covers) cannot be
    resolved exactly. They would need a draw instead: the picture as a texture, through EDRAM, under a scissor per
    rectangle.
  - Level 2's screen surface (1,920 × 1,080, tiled, B-01) already has the screen's pitch, and WindowServer's GLD already
    resolves into it [source: `XenosGPUProtocol.h` B-01].
- **What the 15 ms present does to that region** [source; the consequences inferred]:
  - **Without level 2:**
    - Each tick with a drained ring draws the whole linear framebuffer into EDRAM and resolves it over the whole scanout
      (`XenosGPU.cpp:369-378`, `:400-406`).
    - A program's picture resolved into the scanout would stand at most until the next tick (15 ms). The tick would then
      replace it with whatever WindowServer left in the framebuffer for that window.
  - **With level 2:**
    - The tick resolves the desktop into the old scanout, which is not shown (`XenosGPU.cpp:398`).
    - When the pointer has moved and the surface is not marked stale, the tick re-presents the whole framebuffer into the
      shown surface (`XenosGPU_Pointer.cpp:119-137`). That overwrites the program's picture on every pointer move. With
      stale on, only the pointer is drawn.
    - WindowServer's GLD composites into the same surface at each update, over any window area it draws.
  - **So a resolve straight into the shown buffer works only if every writer leaves the window's region alone.** Those
    writers are the tick, the pointer's re-present and WindowServer's GLD. Otherwise the picture flickers or is lost
    within one tick or one update.
  - The other way is for the compositor (WindowServer's GLD) to draw the program's picture itself, as a texture, inside
    the shape. That is the window path of question 3, without a second writer.

**Proposals added to (a) to (c) of decision 53 (nothing built):**
- **(d)** An indirect buffer for the client's checked words: the one copy goes into a kernel buffer in GPU memory, and
  the ring gets 3 words. Then the fixed parts of the 376 as kernel buffers.

  First read who relies on the drain. Not before the present queues behind a batch instead of skipping, or the 162 ms
  gaps grow. Measure before and after with part 1b's sizes.
- **(e)** No interrupt work before E-04. With three processors, E-04 must first learn which thread receives `0x58`.
- **(f)** For a program's picture: no second writer into the shown buffer. The compositor draws it (question 3).

**Recommendation:**
- **First:** item 2's logging-only XenosAccel together with item 1's reading. It is one build and one start, changes
  nothing on the screen, and decides whether the surface path is open to a program on Tiger at all.
- **Only if it is:** design the kernel's part:
  - several surfaces;
  - the shape to the program's own client;
  - the clipped resolve;
  - and, with the result of item 3, either the screen's writer leaving the area alone or compositing the program's
    picture.
- **If it is not:** a smaller route keeps the window drawable and has the chip write into the locked backing store. That
  saves only the copy (6 %), not the lock (10 %). It would need the kernel to wire a program's pages for the chip, which
  XenosGPU's client has no method for today [source: its method table].
