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
