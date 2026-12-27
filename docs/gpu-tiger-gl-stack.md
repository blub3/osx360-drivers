# Tiger GL stack and Quartz Extreme requirements (step 0.1)

Mac OS X 10.4.11 (8S165) on the Xbox 360 Slim, profile `main6`, 2026-11-25. Read from the installed binaries: copied off the Xbox over SSH, disassembled with `otool` on the G5, and annotated with `tools/gpu/annotate-ppc.py`. Apple's binaries are not in the repository.

**Result:** CoreGraphics turns the GL compositor (Quartz Extreme) on for a display only if the first renderer record for that display reports **at least 16 MB of video memory**. All Xenos GLDs so far report 0, because they copy the record from Apple's software renderer. That is a cause found in the code, not yet tested: step 4.2 is the first run that reports a VRAM size. The other conditions are already met, or are met by Apple's renderer the Xenos GLD forwards to.

## What is installed

- **OpenGL framework:** `GLEngine.bundle` (the GL front end), `GLDriver.bundle` (Apple's software renderer, renderer ID `0x0200`), `GLRendererFloat.bundle`, the `GLRaster*` bundles and `libGLProgrammability.dylib`.
- **Apple's hardware drivers in `/System/Library/Extensions`:**
  - GLDs and 2D plug-ins (`*GA.plugin`) for ATI Rage 128, Radeon, Radeon 8500 and Radeon 9700, and for GeForce 2MX, 3 and FX.
  - The matching kernel drivers, for example `ATIRadeon9700.kext`.
  - The Radeon 9700 (R300) set is the closest reference for Xenos.
- **Earlier Xenos experiments, still installed:**
  - GLDs: `GLDriverXenosNative`, `GLDriverXenosWSProbe`, `GLDriverXenosCompositor`, `GLDriverXenosCompositorRetry` (the one `main6` uses).
  - 2D plug-ins: `XenosLegacyBlit`, `XenosBeamBlit`, and ten `XenosWin*` copy-region plug-ins.
- **No `otool`, `nm` or `gdb` on the Xbox.** Use the G5 (Mac OS X 10.5.8).
- **`ioreg -l` and `ioreg -c <class> -l` fail** ("can't obtain properties") because of the NVRAM entry. A small IOKit property tool is needed for later steps.
- **Accelerator connections:** IOKit's statistics show 0 accelerator user clients (`IOAccelerationUserClient`, `XenosDisplaySurfaceClient`) and one framebuffer user client, so WindowServer has no accelerator connection open.
- **Log noise:** `system.log` gets a `XenosRing: rptr=… wptr=…` line about every 5 s from XenonCoreGraphics.

## GLD interface

- **Exports:** every GLD exports the same 63 functions: `gldGetRendererInfo`, `gldChoosePixelFormat`, `gldCreateContext`, `gldAttachDrawable`, `gldInitDispatch`, `gldUpdateDispatch`, the texture, buffer, vertex array, program, query, fence, framebuffer and memory-plug-in calls, `gldFlush` and `gldFinish`. This holds for Apple's software renderer, the ATI R300 driver and the NVIDIA FX driver alike; the list is in each binary's `nm -g` output.
- **How GLEngine calls them:**
  - It exports only 17 `gli*` functions (`gliQueryRendererInfo`, `gliChoosePixelFormat`, `gliCreateContext`, `gliAttachDrawable`, `gliSwapBuffers`, and so on).
  - It keeps a list of loaded GLDs (`glepGetPlugins`) and calls their functions through a table; `gldGetRendererInfo` is at offset `0x120`.
  - CoreGraphics calls the `gli*` functions through its own table (`cgls*` wrappers).
- **`gliQueryRendererInfo`:**
  - Calls each GLD's `gldGetRendererInfo(record, displayMask)` with a 56-byte (`0x38`) record.
  - Returns the records unchanged, except that it ORs `0x20000` into the renderer ID and `0x8000` into the flags.
  - A GLD that returns `0x2719` (bad display) is skipped.

### How GLEngine loads a GLD (`glepLoadRenderers`, `glepPluginConnect`, `glepValidatePlugin`)

- Hardware GLDs come first, from the `IOGLBundleName` of each display's **accelerator**, not of the framebuffer (corrected 2026-11-30: `OpenGL` collects the accelerators that `IOAccelFindAccelerator` finds, and GLEngine reads the property from those): `/System/Library/Extensions/NAME.bundle/Contents/MacOS/NAME`. The same name on several displays is loaded once, with one display-mask bit each. Then come `GLDriver*` and `GLRendererFloat*` from the OpenGL framework's `Resources` (or `GL_RESOURCES`), with the mask of all displays.
- `IOAccelFindAccelerator` (IOKit 10.4.11, disassembly): the framebuffer's `IOAccelTypes` is a string, the registry path of a service; that service must be of class `IOAccelerator` or a subclass, otherwise it fails; `IOAccelIndex` is an optional number. The only users found among the frameworks checked (CoreGraphics, OpenGL, QuartzCore, QuickTime, CoreVideo, AppKit, HIToolbox) are CoreGraphics and OpenGL.
- Loading is `NSCreateObjectFileImageFromFile` and `NSLinkModule` (option 2, private).
- `gldInitializeLibrary` is looked up and called first with five arguments (the third is the display mask), its result ignored. Then `gldGetVersion`: it must return non-zero and 2, 4, 11.
- The fourth value of `gldGetVersion`, `& 0xff00`, is the GLD's ID. A GLD with an ID that another loaded GLD has is rejected. Apple's software renderer is `0x200`, `GLRendererFloat` is looked for as `0x400` or `0x500`.
- The other 61 functions are looked up by name in a fixed order (`XenosGLD/src/gld_exports.def`); one missing name rejects the GLD.
- The stock `gldInitializeLibrary` and `gldTerminateLibrary` do nothing.

### Renderer record (56 bytes, filled by `gldGetRendererInfo`)

| Offset | Field | Apple software renderer | ATI Radeon 9700 |
| --- | --- | --- | --- |
| `+0x00` | next (set by GLEngine) | 0 | 0 |
| `+0x04` | renderer ID | `0x200` | per-model ID ORed with the display index `<< 24` |
| `+0x08` | flags | `0x65d` | `0xa513` |
| `+0x0c` | buffer modes | `0xd` | `0xd` |
| `+0x10` | colour modes | from `glsGetRasterSpecs` | `0x8400` (ARGB8888, ARGB1555) |
| `+0x14` | accumulation modes | `0x00c0c000` | `0x00808000` |
| `+0x18` | depth modes | from `glsGetRasterSpecs` | `0x1c01` (0, 16, 24, 32 bit) |
| `+0x1c` | stencil modes | `0x81` | `0x80` |
| `+0x20`–`+0x28` | five 16-bit fields (`+0x24` is 4 for the software renderer) | 0 except `+0x24` | 0 |
| `+0x2a` | byte | 0 | 0 |
| `+0x2c` | word | 0 | 0 |
| `+0x30` | **video memory, bytes** (corrected 2026-11-30: `CGLDescribeRenderer` returns it as it is) | **0** | from its kernel driver |
| `+0x34` | texture memory, bytes | 0 | from its kernel driver |

- **Where ATI gets the memory sizes:** it opens its accelerator with `IOServiceOpen` type 1 and calls scalar method 3, which returns three values; two of them go into `+0x30` and `+0x34`.
- **Field names:** the buffer, colour, depth and stencil values match the public CGL mode bits (for example `0x8000` = ARGB8888, `0x4000` = RGB888, depth `0x1` = 0 bit).
- **Flag bits:** not decoded yet, except `0x1000` (below).

## When CoreGraphics enables the GL compositor

This is `CGXGLDisplayContextInitialize` in CoreGraphics, which runs inside WindowServer. The defaults come from `CoreGraphics.framework/Resources/Configuration.plist` → `GLCompositorConfiguration`:

| Key | Value on Tiger 10.4.11 |
| --- | --- |
| `GLCompositorMinimumVRAM` | 16 (MB) |
| `GLCompositorMinimumDisplayDepth` | 16 (code default 32) |
| `GLCompositorRequiredClasses` | `IOAGPDevice` |
| `GLCompositorUseOnPortable` | true |
| `tileWidth`, `tileHeight` | 256 |

Order of checks:

1. **For each display:**
   - `CGXAcceleratorForDisplayDevice` must find an accelerator (`IOAccelFindAccelerator` on the framebuffer's `IOAccelTypes`).
   - Its `AccelCaps` registry property is read.
   - **If no display has an accelerator with non-zero `AccelCaps`, the GL compositor is not used at all.**
   - Xenos: met. XenonCoreGraphics publishes `IOAccelTypes` and `IOAccelIndex` on XenonFramebufferTest and sets `AccelCaps` = 1.
2. **GL setup:** CoreGraphics (as root) initialises GL, then asks for a pixel format: Window (`80`), attributes 20, 21 and 22 = 8 (8-bit red, green, blue), depth size 0, stencil size 0.
3. **Renderers:** CoreGraphics queries the renderers for the display.
   - **The first record must report `+0x30` (video memory, bytes) ≥ `GLCompositorMinimumVRAM`, compared as the plain number 16** (not shifted to bytes; a record of 16 *bytes* passes; seen: 32 bytes passed in steps 4.2b and 4.2c). Xenos: **not met**, 0.
4. **Acceptance:** the renderer is accepted if either:
   - `isAccelUsable` is true **and** flag `0x1000` is set. `isAccelUsable` is true only with an `IOAGPDevice` among the accelerator's ancestors and no excluded instance. Xenos is an `IOPCIDevice`, so this path is closed.
   - **or** the display's `AccelCaps` is non-zero. Xenos: met. This is why the GPU branch sets `AccelCaps`.
5. **The returned pixel format must have:**
   - the display's bit in its display mask (`+0x30`);
   - `flags & 0x111` non-zero;
   - colour mode exactly `0x8000` or `0x4000`;
   - depth mode 1 and stencil mode 1 (0 bit);
   - the 16-bit field at `+0x22` = 0.

   This record is 52 bytes (`0x34`). Xenos: probably met, because the Xenos GLD forwards to Apple's renderer. Not checked.
6. **Display depth:** the display's depth must be ≥ `GLCompositorMinimumDisplayDepth`. Xenos: met, 32-bit desktop.
7. **Window acceleration:** `updateGLVRAMFlag` compares the display's GL VRAM (bytes) with the minimum (16 MB) again before it accelerates windows. `AllowClosedClamshellGLWindowAccel` concerns laptops only.

### When WindowServer gets that far (added 2026-11-30, disassembly of 10.4.11's CoreGraphics)

`CGXGLDisplayContextInitialize` is not called at WindowServer's start but from `CGXGLAccelForDisplayDevice` and `CGXGLDisplayDeviceVRAMSize`. Its result is kept (also a failure, as an empty record), so it runs once per WindowServer unless something resets it (no such reset was found). Callers:

- **Ordinary screen updates** (`CGXAcquireDisplayDeviceSurface`), only if the display's flags have `0x80` and `0x8`:
  - `0x8` (with `0x10`, `0x40`) is set when `IOPSAllocateBlitEngine` succeeded at WindowServer's start (the framebuffer's `IOCFPlugInTypes` names a 2D plug-in that opens) and the display's device is usable;
  - `0x80` is set only if the framebuffer also has `IOAccelRevision`, a number above 1 (the GeForce of the G5 has 2; the Xbox's framebuffer has none).
- **A window transition** (`CGXNewTransition`, `CGXGLDisplayDeviceVRAMSize`): no such flags. ChatGPT's earlier boots with `AccelCaps` 1 saw exactly this: no GLD in WindowServer from ordinary repaints, but a transition request (`CGSNewTransition`, type 2) made WindowServer load the GLD and choose a pixel format; the request then returned 1004 (no renderer with video memory).

So `AccelCaps` and 16 MB are not enough for Quartz Extreme on the Xbox: ordinary updates also need a 2D plug-in that opens and `IOAccelRevision` above 1 on the framebuffer. ChatGPT's boot with a working blit engine (`gpufbblitbeam`) had no `IOAccelRevision`.

The accelerator itself is looked up more often: `CGXAcceleratorForDisplayDevice` is called for every display in every `CGXUpdateDisplay` (and at mode changes and for surfaces), and it calls `IOAccelFindAccelerator` again as long as it has found none. **A running WindowServer therefore picks an accelerator up with the next screen update after it was published, and then keeps it** (seen indirectly in step 4.1c A2: WindowServer still had XenosAccel after its unload, which had succeeded).

**Quartz 2D Extreme is separate** (`Quartz2DExtremeConfiguration`: at least 64 MB VRAM and 512 MB RAM). Its check also asks for `GL_APPLE_float_pixels` and `GL_ARB_fragment_program`. With 512 MB of RAM shared with the GPU, the Xbox will not reach the RAM minimum. That does not matter for Quartz Extreme.

## What this means for the plan

- **Step 4.2** (hybrid GLD) must report a video memory size of at least 16 MB (in bytes) in `+0x30`, and later the real heap size from `XenosGPU`, as ATI does through its kernel driver. It should keep everything else from Apple's renderer, so that steps 2 and 5 still pass.
- **First Quartz Extreme test:** a GLD that changes only `+0x30` is the smallest possible test of whether CoreGraphics then turns the compositor on. It needs only a WindowServer restart (R1), not a boot. Expected effect if it works: CoreGraphics draws the desktop through GL on Apple's software renderer, which may be slower than now until step 4.3 moves the work to the GPU.
- **Still unknown:**
  - which GL calls the compositor makes once it is on;
  - which renderer flags beyond `0x1000` matter.

  Steps 4.1 and 4.2 answer this with the logging GLD.
- **Reference for phase 3:** `ATIRadeon9700GA.plugin` is the reference for the 2D plug-in.

## How to repeat

```sh
# On the Xbox: pack the binaries (read-only)
ssh xbox 'cd / && tar cf - System/Library/Frameworks/ApplicationServices.framework/Versions/A/Frameworks/CoreGraphics.framework/Versions/A/CoreGraphics System/Library/Frameworks/OpenGL.framework/Versions/A/Resources/GLEngine.bundle System/Library/Frameworks/OpenGL.framework/Versions/A/Resources/GLDriver.bundle System/Library/Extensions/ATIRadeon9700GLDriver.bundle' > tiger-gl.tar
# On the G5: disassemble
otool -arch ppc -tV <binary> > out.dis
# On the PC: resolve the PIC-relative strings and CFStrings
python3 tools/gpu/annotate-ppc.py <binary> out.dis > out.ann
```

Functions to read in CoreGraphics:

- `CGXGLDisplayContextInitialize`
- `getAccelCapsBits`
- `isAccelUsable`
- `updateGLVRAMFlag`
- `CGXGLDisplayContextCapabilities`
- `CGXDumpGLInfo`

Functions to read in GLEngine and the GLDs:

- GLEngine: `gliQueryRendererInfo`
- each GLD: `gldGetRendererInfo`

## What WindowServer asks of a GLD (logged 2026-11-30, step 4.1c)

At a window transition, with an accelerator with `AccelCaps` 1 published and the logging GLD (Apple's software renderer behind it): `gldInitializeLibrary` (display mask 1), `gldGetVersion` (must be 2.4.11), `gldChoosePixelFormat` with 80, 20 8, 21 8, 22 8, 12 0, 13 0, `gldGetRendererInfo` (one record). Then it refuses the transition (1004); no context is created.

Apple's `gldChoosePixelFormat` returns no format for that list, because attribute 4 is missing (it returns success and an empty list). A hybrid GLD has to make a format for it itself.

## What has to be true for Quartz Extreme on the Xbox (added 2026-11-30, disassembly, not tested)

Found by following `CGXGLDisplayContextForDisplayDevice`, `updateGLVRAMFlag`, `CGXGLAccelAccess` (CoreGraphics), `glsAssignDrawable` (libGLSystem) and `gldAttachDrawable` (stock GLDriver):

1. **Accelerator** with `AccelCaps` not 0 (`XenosAccel` with its third key; done in 4.1c).
2. **Initialisation** (`CGXGLDisplayContextInitialize`): the GLD must give a pixel format for the list 80, 20 8, 21 8, 22 8, 12 0, 13 0, with the display's bit in its mask, `flags & 0x111`, colour `0x8000` or `0x4000`, depth 1, stencil 1, 0 at `+0x22`; and a renderer record with at least 16 MB. Then it creates a GL context (`cglsCreateContext`) and asks for its extensions. Apple's renderer gives neither.
3. **Frame buffer aperture of at least 16 MB** (`updateGLVRAMFlag`, run when WindowServer starts a display; flag `0x02000000` of the display). It compares the size WindowServer gets when it maps the framebuffer with the configured minimum (`GLCompositorMinimumVRAM`, 16 MB, `Configuration.plist`). **The Xbox's framebuffer is 8 MiB** (`kXenosFramebufferLength`, `0x800000`, at `0x1f000000`; the next 8 MiB up to `0x20000000` are the tiled picture), so this flag is never set and `CGXGLDisplayContextForDisplayDevice` returns nothing: no transition (1004, whatever the GLD says), no GL compositor. Between 16 and 32 MB there are further conditions that seem to be met with one display (not followed to the end).
4. **Ordinary updates** additionally need a 2D plug-in that opens and `IOAccelRevision` above 1 (above).
5. **Drawing:** WindowServer attaches drawables of type `0x36` (the display) or `0x50` (a surface). The stock software renderer answers `0x2715` for `0x36`, so `CGXGLAccelAccess` fails and the caller goes on without GL (for `0x50` it does not simply refuse: see "The display surface"). A hybrid GLD has to make an off-screen drawable (`0x35`: width, height, row bytes, address) of the linear framebuffer out of it, and the surface path (`0x50`) asks CoreGraphics for the surface's bounds, needs an IOAccelSurface client and was not read further.

What sets and clears the flag of 3 also depends on display configuration changes; the state after a mode change was not looked at.

**Seen on the Xbox (2026-11-30, step 4.2b):** with conditions 1 and 2 met (the hybrid GLD), a transition request makes WindowServer create the context; it then asks `gldDestroyPixelFormat`, `gldCreateShared`, `gldCreateContext`, 32 `gldCreateTexture`, 2 `gldCreatePipelineProgram` and 1 `gldCreateVertexArray`, sets operation state 7 to 1, and refuses the transition with 1004. In WindowServer the stock formats come with display mask `0xffffffff` and flags `0x65d`.

**The configured minimum (read 2026-11-30):** CoreGraphics loads `Configuration.plist` from its own framework once per process (`CGXCoreGraphicsConfiguration`); a file that cannot be read or parsed is logged ("Cannot read my configuration", "Cannot instantiate my configuration") and the built-in values are used, with 16 MB as the minimum, so a broken file does not stop WindowServer by this code. `updateGLVRAMFlag` shifts the number to bytes and compares it with the size of the framebuffer mapping (flag cleared if smaller). With 8 in the file and our 8,388,608 byte mapping the comparison passes (equal is enough); the size is below twice the minimum, so the next step is the accelerator lookup, whose result is always success, and with one display the flag `0x02000000` is set. Further conditions before that: the display's online and active bytes and its depth against 32. All of this is the code, not a run.

**What a transition needs after that (read 2026-11-30, `CGXNewTransition`):** the display's context (condition 3), a window that intersects the display, and the memory: width times height of the part, times bytes per pixel, times a factor (2 plus up to three squared texture scales) must be below 0.85 times the video memory of the record divided by the number of displays in its mask. In bytes: a 112 x 72 window needs 64,512 to 161,280; the record's 32 (bytes) fail, 32 MB pass. Read again on 2026-11-30: the factor starts at 2 and two of the three scales (each 1.0 squared) are always counted, so it is 4 or 5 unless the transition changes the scales; the test is width x height x 4 x factor < 0.85 x video memory / number of displays, so the record needs more than 151,793 (factor 4) or 189,741 bytes (5) for the 112 x 72 window, 16.5 or 20.7 MiB for a whole 1280 x 720 screen, **37.2 or 46.5 MiB for a whole 1920 x 1080 screen** (taken when the request names no window, or one that is not found).

**Seen on the Xbox (2026-11-30, step 4.2c, with 8 in the settings file and the hybrid reporting 32 *bytes*):** the public `CGDisplayUsesOpenGLAcceleration` says on (off before and after, and off with the same hybrid and the original file), so the aperture condition of 3 is real and the edited number passes it. The transition still returned 1004, with the same calls as before. I first put that down to the memory test above (the hybrid's number was meant as MB); **with 33,554,432 bytes in the record (run of 21:18:58) the answer was again 1004 with the same calls, so the memory was not the (only) reason.** Other conditions in the same function, read but not checked by a run: `CGXDisplayDeviceSupportsTransitionEffects` (the display's depth field against `TransitionEffectMinimumDepth`, 32), the part of the window that lies on the display (an empty rectangle skips the display), and a check per display on the flags of the display. If no display passes, the request returns 1004. A request that succeeds marks the transition as started and schedules its callback (`__CGXNewTransition`).

## The 2D plug-in (read 2026-11-30 for step 4.2d)

- **Where:** the framebuffer's `IOCFPlugInTypes` (a dictionary; key `ACCF0000-0000-0000-0000-000a2789904e`, value the plug-in's name) is read by `IOCreatePlugInInterfaceForService` (IOKit, `IOPSAllocateBlitEngine`); CoreGraphics calls it once per framebuffer at WindowServer's start (`CGXMappedDisplayStart`). Another process can call it too.
- **The calls that must succeed** for `IOPSAllocateBlitEngine` (an interface table; slots by offset, ChatGPT's `XenosBlitABI.h` checked them): `+0x50` (set destination, options 0, no surface) if there is one, then `+0x54` (get blitter) for the copy and the fill with their types. The blitters themselves may refuse every operation: CoreGraphics then takes its software path (`MPHWFill` clears the display's flag on `0xe00002c7` or `0xe00002be`).
- **Slots that must not be empty:** ChatGPT's first plug-in left the beam-position slot (`+0x38`) empty; `IOFBBeamPosition` (startup fade) called it and WindowServer crashed at start. `synchronize` (`+0x34`) is called too. Both may return `0xe00002c7`.
- **What it sets:** on success `+0xa0` of the display driver's record gets `0x60` (both the blit and the fill bit), from which the display's flags get `0x58`; and only if the framebuffer also has `IOAccelRevision` above 1 the flag `0x80`.
- **After the flags `0x80` and `0x8`** (`CGXAcquireDisplayDeviceSurface`): WindowServer asks for the GL context; if there is none or `CGXGLAccelAccess` fails (as it does with a stock renderer and the display drawable), it logs "NO HW surface, using software path" and draws as before; the surface path is tried as well (`IOAccelCreateSurface` on the accelerator; a refusal clears the flag `0x8` of the display, so it is not tried again). By this code every failure ends in the software path.
- **The byte `+0xe9` of the display record** decides whether GL is tried before the surface path. No direct store to it on a display record was found in the disassembly (`+0xe8`, next to it, is stereo: `CGXGLAccelSetStereoForDisplayDevice`); a block copy or another pointer is not excluded.

**Seen on the Xbox (2026-11-30, d4b):** with the null plug-in and `IOAccelRevision` 2 published, WindowServer opened the accelerator with type 0 (`kIOAccelSurfaceClientType`) once, at the start of the session, and not again after the refusal; it wrote no "Accel caps" line, so GL was not tried. The order (surface first, GL later) is read from the code; that the surface is the only obstacle is not shown.

## The display surface (read 2026-11-30 for step 4.4; points 1 to 6 up to the refusals seen on the Xbox in s3 to s4b, 2026-12-01)

- **Creation** (`MPAccessSurfaceForDisplayDevice`): once per display, kept in the display driver's record (`+0x170` the ID, `+0x174` the connection). Needs the flag `0x8` and the byte `+0x178` (set when a number read at the display's start, not identified, is above 2; d4b shows that it is set on the Xbox). ID from `MPAcquireSurfaceID` (a bit table, first 1, at most 256); mode `0x20` (windowed) with `0x4` for 32 bits (`0x24`), `0x3` for 16 bits, `0x10` more for stereo. A refusal of the open **or** of the ID sets `+0x170` to -1 and clears flag `0x8`. `MPRebuildDevice` (display reconfiguration) and `MPResetSurfaceForDisplayDevice` destroy the surface and set the ID to 0, so it is made anew.
- **One update** (`CGXAcquireDisplayDeviceSurface`, then drawing, then `CGXReleaseDisplayDeviceSurface`), for flags `0x80` and `0x8`, no recording, some debug bits off:
  1. surface (above); accelerator (`CGXAcceleratorForDisplayDevice`); scale (method 8), only when zoomed;
  2. **`CGXGLAccelForDisplayDevice`: GL starts here**, and a failure only means "no GL";
  3. shape (method 9): region in display coordinates (bounds of the part that is drawn, its rectangles), options `0x5` (non-blocking, identity scale) plus `0x8` or `0x10` (frame or beam sync), framebuffer index;
  4. with a GL context `CGXGLAccelAccess`: drawable `0x50` with (0, 0, surface ID), then GL state; success means that everything is drawn by GL and the address is 0;
  5. otherwise query lock (11) and write lock (14, 68 bytes back): the address is the top left of the bounds, with row bytes; an address of 0 counts as a failure;
  6. any failure of 1, 3 or 5: "NO HW surface, using software path" (a trace, off by default), an empty shape (one rectangle 0 x 0, bounds 1 x 1, option 1), and drawing as before. Flag `0x8` stays.
- **The end of an update:** without GL write unlock (15), then flush (10, mask `1 << index`, options 0), then the empty shape. A flush that fails is logged (except `0xe00002be`) **and the update is lost**. With GL `glFlush` or swap, and the empty shape only.
- **Scrolling** (`CGXAccessDisplayDeviceSurface`): copies by the 2D plug-in if it can, otherwise by the CPU from the framebuffer into the locked surface.
- **Method numbers** (10.4 header and IOKit's code agree): 0 to 4 lock and unlock with options and state, 5 read, 6 shape with backing, 7 ID and mode, 8 scale, 9 shape, 10 flush, 11 query lock, 12 and 13 read lock and unlock, 14 and 15 write lock and unlock, 16 control, 17 shape with backing and length. `IOAccelDestroySurface` closes the connection; `IOAccelWaitForSurface` does nothing. Structure data goes inline, at most 4,096 bytes (510 rectangles).
- **Others that open the same client type, all inside WindowServer:** `CGXBindSurface` with type 2 (accelerated windows of programs, mode from the caller), `allocateBackingSurface` (a window's backing store as a texture, mode `0x24` or `0x23`, ID from `CGXUniqueSurfaceID`). The stock renderer binds with type 1 (a hidden window), which opens nothing.
- **Why the stock renderer must not get this drawable:** `glsAssignDrawable` (libGLSystem) for `0x50` calls `CGSGetSurfaceBounds` with the three numbers as connection, window and surface. Here the connection is 0; `CGSConnectionByID` can then make a new connection, which is a message to WindowServer, sent by WindowServer. Whether it would hang, fail or answer was not tried.

**Seen on the Xbox (2026-12-01, s3):** with a surface client that takes the ID and refuses shapes, WindowServer opened it once (ID 1, mode `0x24`), wrote "Accel caps: 00000000" in the same second, and at each update sent the shape (options `0xd`) and then the empty shape (option 1), all refused; it drew in software and the picture kept changing. No lock and no flush were asked.

**Seen on the Xbox (2026-12-01, s4a):** the same with `AccelCaps` 1, the hybrid GLD and 8 in the settings file: WindowServer made its GL context from the first screen update (the calls of 4.2b, without a transition request), state 7 went to 1 and `CGDisplayUsesOpenGLAcceleration` was on for the session; with the shapes refused no drawable was attached and everything was drawn in software. No second surface was opened.

**Seen on the Xbox (2026-12-01, s4b):** with shapes accepted and the surface drawable refused by the hybrid (`0x2715`), WindowServer did the same four steps at each of 33 updates: shape, `gldAttachDrawable` (`0x50`), query lock (refused), empty shape; then it drew in software. The parameters of the drawable call are (context, `0x50`, pointer to three words, 0). No write lock and no flush were asked.

## Drawing one update with GL (read 2026-12-01 for step 4.2e, not run)

- **What CoreGraphics does with an attached surface drawable** (`CGXGLAccelAccess`): `glDrawBuffer(GL_FRONT_LEFT)`, `glViewport(0, 0, w, h)` with the shape's bounds (the drawable is the part of the screen that is drawn, not the whole screen), an orthographic projection in screen coordinates with y downwards (top of the picture is the top of the bounds), then the layers (`CGXGLAccelPrepareLayers`, `CGXGLAccelCompositeLayers`): textured rectangles with blending, scissor, texture combiners (`GL_COMBINE`, two units), restricted to the update region's rectangles as far as I followed it (shapes are intersected, scissor is enabled for layers that have a region; not traced to the last call). At the end (`CGXGLAccelFinish`) `glDrawBuffer(GL_FRONT)` and **`glFlush`**, then the empty shape (option 1) to our client, **no flush of the surface**. So the picture has to be on the screen after `glFlush`.
- **The parameters of the drawable are (0, 0, surface ID); nothing tells the GLD where on the screen it is.** The shape that the surface client got just before has it (bounds and rectangles), and only there.
- **The stock renderer** draws straight into the memory of an off-screen drawable (`0x35`: width, height, row bytes, address), front and back buffer alike; at most 2048 wide and high; row bytes at least width times 4, positive. Its flush, finish and swap do nothing for such a drawable: `gldUpdateDispatch` fills the dispatch slots `+0x58` (finish), `+0x5c` (flush), `+0x60` (swap) of the table it is given (its second argument) with an empty function when the dirty word has `0x80`; GLEngine's `glFlush` calls slot `+0x5c` with the renderer's context. **A hybrid can set these slots after the stock call** and gets control at `glFlush`.
- **Row order** of the stock renderer's off-screen memory (first row top or bottom) and what the byte of alpha holds: not read, to be measured.
- **The framebuffer in WindowServer:** `XenonFramebufferTest` (the boot kext) already has a client for exactly this process: type `0x584e5741`, memory type 0, the linear framebuffer mapped uncached (`include/XenosWindowAperture.h`); it refuses every task but the one that opened the framebuffer as WindowServer. Uncached: no `memcpy`, `bzero` (they use `dcbz`), only plain loads and stores.
- **The cursor** is shielded by `CGXShieldCursor` in `CGXUpdateDisplay`, by region; that this holds for the GL path as for the software path was not traced.
- **Scrolling and moving windows:** `CGXUpdateDisplay` and `CGXAccessDisplayDeviceSurface` try `CGXHWCopyRegion` (2D plug-in; ours refuses). In the GL path the fallback copies into the locked surface's address, which is 0 there: the code writes "Copy screen to surface failed" and leaves the copy out. Whether an update then misses a part is **not known**; a moved window has to be looked at.

## How a drawable is attached (read 2026-12-01 for step 4.3 G2, not run)

- **`CGLSetSurface(context, connection, window, surface)` is not the compositor's way:** a connection of 0 gives 0x2721, a window or surface of 0 gives 0x2715, before anything else. So a program cannot pass (0, 0, ID) there; and with numbers that are not a real window it would ask WindowServer (`CGSGetSurfaceBounds`, `CGSOrderSurface`, `CGSSetSurfaceOpacity`, `CGSSetWindowSendExposed` if the context's byte `+0x59` is set).
- **CoreGraphics' compositor calls `cglsAttachDrawable(context, 0x50, pointer to three words, fourth argument)`,** an exported function of CoreGraphics. It clears three fields of the context's record, stores the fourth argument (`CGXGLDisplayContext` `+0x0c`, not identified) and jumps to the function at `+0x28` of the table that the context's record points to; nothing about the window server is asked. The three words are 0, 0, surface ID. **The context is CoreGraphics' own, not a `CGLContextObj`:** it comes from `cglsInitialize`, `cglsChoosePixelFormat` and `cglsCreateContext` (all exported, with CoreGraphics' own GL loader). **Tried on the Xbox on 2026-12-01 with a `CGLContextObj`: the program jumps to a garbage address (0x2f800000) inside `cglsAttachDrawable` and crashes, twice of two** (g2a). Whether the `cgls` family works in an ordinary program was not tried.

## Rectangle textures through a GLD on GLDriver (measured 2026-12-02, step 4.3 r1)

- **GLEngine's limits per renderer:** `gldCreateContext`'s fifth argument points to a structure GLEngine keeps per renderer (context `+0x185b0` + renderer x `0x2e0`; the context points to it at `+0x468c` after `gleSwitchToRenderer`). The renderer fills it. 16-bit fields: `+0xbc` the 2D limit, `+0xc0` the rectangle limit, `+0xc2` the cube limit (`gleCheckTexImage2DArgs`; a size above the limit gives 0x501, as e1 saw). `GLDriver` writes 4096 (`0x1000`) for 2D and 0 for rectangles; the word at `+0x124` is `0xfc0002b1` (its bit `0x80000` allows sizes that are not powers of two).
- **`glBindTexture` takes the rectangle target without asking the renderer.**
- **With `+0xc0` set to 4096 after `GLDriver`'s `gldCreateContext`, GLEngine accepts rectangle textures for `GLDriver`:** creating, filling (with and without client storage), parameters, enabling and drawing gave no GL error; `glGetIntegerv(GL_MAX_RECTANGLE_TEXTURE_SIZE_EXT)` still says 0 and the extension string does not name it (read elsewhere). The drawings reach the dispatch slots as with `GLRendererFloat`; the state pointer of `GLDriver`'s context is at `+0x0c`, and GLEngine's container of the bound texture is at state `+0x4dfc`, independent of the renderer. `GLDriver` itself was never given a rectangle drawing (our slots do not pass them on); what it does with `gldCreateTexture` for them is only that it was called and nothing crashed.

## More of the state, measured (2026-12-02, step 4.3 r3a, GLRendererFloat on the Xbox)

Found by `tools/gpu/gl-units.c` and `gl-units.py` in two recordings of 64 drawings each (the same text, the same analysis), each field by at least two drawings with different values; only CoreGraphics' combiner set-ups were drawn; no crash.
- **Per texture unit** (unit stride `0x7c` from g1a): the constant colour (`GL_TEXTURE_ENV_COLOR`) as four floats r, g, b, a at state `31c4` (unit 0), `3240` (unit 1); the LOD bias (`GL_TEXTURE_LOD_BIAS`) as a float at `3200` (unit 0). The targets word, mode, combiner modes, sources, operands and scales of units 1 and 2 at the same places plus `0x7c` and `0xf8`; the containers of units 0, 1, 2 at state `4dfc`, `4e10`, `4e24` (their names at container `+04` confirm it).
- **Alpha test:** function at `2d64` (16 bits), reference at `2d60` (float), as g1a.
- **Texture parameters** in GLEngine's container: wrap S `+44`, wrap T `+46` (16 bits, GL values), minification filter `+4a`, magnification filter `+4c`. **The minification filter's value is also at `+90`;** the recordings never had the two differ, so which one GLEngine uses was not measured; `+4a` is taken.
- **Vertex:** coordinates of unit 1 at `+90` (s, t), of unit 2 at `+a0`, as floats; the colour of each vertex at `+30` (r, g, b, a), as g1a.
- **CoreGraphics' sets in these words (from the targets word on):** the unit-1 set of constants `00000004 85700000 21002100 85768576 85768576 85768576 03000302 03020302 03020302`; the three-unit set on unit 1 `00000004 85700000 84e71e01 17028578 85768578 85788576 03000300 ...` (SUBTRACT, REPLACE) and on unit 2 `... 21002100 85788577 85768578 85778576 ...` (MODULATE of PREVIOUS and PRIMARY_COLOR).
- **Programs (r3d, `tools/gpu/gl-prog.c` and `gl-prog.py`, two recordings of 24 drawings, the same text and analysis):** `GL_FRAGMENT_PROGRAM_ARB` enabled is bit `0x01` of state byte `430c` (8 drawings on, 16 off, also with a program bound but off). `GL_VERTEX_PROGRAM_ARB` enabled went with bit `0x01` of byte `4304` and with many bits between `44fa` and `4d03` in all 24 drawings, but with 9 on and 15 off this is below the count set for r3d and not used. The bound program's name is not a word of the state. GLEngine takes a fragment program on `GLDriver`'s context without a GL error (r3d), although `GLDriver` itself has none.

## What the compositor can draw (read 2026-12-02, step 4.3 r2)

GL calls of `CGXGLAccelAccess`, `CGXGLLoadDefaultState`, `CGXGLAccelPrepareLayers`, `CGXGLAccelCompositeLayers`, `CGXGLAccelCompositeLayer`, `CGXGLAccelCompositeLayer_`, `CGXGLAccelCompositeLayerTileUpdate`, `CGXGLAccelFinish`, `CGXGLSetTextureFiltering`, `CGXGLConvertYUVtoRGB` and the Core Image functions, by the dispatch table of the 10.4 SDK (`gliDispatch.h`; CoreGraphics calls position x 4 + 4). Constant arguments only; the scan's register tracking is simple, so a call it names can be a wrong one where the register is not the GL table ("accum" and "clear_accum" here are such, by all likelihood).
- **Drawing:** `glBegin(GL_QUADS)`, `glVertex2f`, `glTexCoord2f`, `glMultiTexCoord2f` of unit 1; one call of `glColor4ub` with (0, 0) seen as constant. Units 0, 1 and 2 are set up (`glActiveTexture` 0x84c0 to 0x84c2).
- **Combiners:** `GL_COMBINE` with modes, sources and operands (0x8571, 0x8572, 0x8580, 0x8581, 0x8588 to 0x8599), `GL_TEXTURE_ENV_COLOR` (`glTexEnvfv` 0x2201: a constant colour, so constant alpha in set A), the LOD bias (`glTexEnvf` 0x8500 0x8501).
- **Filtering:** `glTexParameteri` 0x2800, 0x2801 (magnification and minification filter) and `glTexParameterf` 0x84fe (anisotropy) in `CGXGLSetTextureFiltering`: **scaled layers with linear filtering** exist.
- **Blending:** (ONE, ONE_MINUS_SRC_ALPHA) and (SRC_ALPHA, ONE_MINUS_SRC_ALPHA). **Alpha test:** `glAlphaFunc(GL_GREATER, ...)` and `glEnable(GL_ALPHA_TEST)`. Scissor on and off, colour mask, depth mask off, depth test and culling off, `GL_TEXTURE_2D`... not seen (rectangles only).
- **Textures:** `glGenTextures`, `glBindTexture(GL_TEXTURE_RECTANGLE_EXT)`, `glTexSubImage2D`, `glPixelStorei` (row length, skip rows and pixels, alignment), `glHint` 0x85b1, `glSetFenceAPPLE`, `glFlushRenderAPPLE`.
- **Core Image:** window filters are drawn by Core Image into the same context (`CGXCoreImageApplyFilter`, `CGXCoreImageRenderImage`); what Core Image draws there (fragment programs) was not read. `GLDriver` has no fragment programs.

## Renderers and texture rectangles (2026-12-01, step 4.2e e1)

- **Measured on the Xbox** (`gl-offscreen`, stock renderer "Generic", version "1.1 APPLE-1.1"): off-screen memory has the top of the screen in its first row, a pixel is A, R, G, B in memory, alpha is written as drawn; widths and heights from 1 to 2048, row bytes larger than the width (the padding is not touched) and 300 drawables of changing size in one context are drawn right; nothing is written outside the memory (guard pages). A clear of 1920 x 1080 takes 7 ms, one colour 18 ms. **It has no texture rectangles** (neither `GL_EXT_texture_rectangle` nor `GL_ARB_texture_rectangle`, largest size 0, the program's first texture call gives error 0x501); it has client storage, multitexture, `GL_ARB_texture_env_combine`, fences and BGRA; it has no fragment programs.
- **CoreGraphics composites only with texture rectangles** (disassembly): `0x84f5` is in the layer code, the backing store, surface and tile textures and the transitions; `GL_TEXTURE_2D` (`0xde1`) occurs nowhere. It asks the extension string only for `GL_APPLE_float_pixels` and `GL_ARB_fragment_program`, so the missing extension is not noticed when the context is made. **With the stock renderer behind it the compositor's drawing cannot work.**
- **Tiger has a second software renderer:** `GLRendererFloat.bundle` ("Apple Software Renderer", "1.2.1 APPLE"), renderer 0x400, version 2.4.11, all 63 `gld` functions, with a program emulator (`PPEmulator`, `PPStream` from libGLProgrammability). AltiVec only in `_glsSwap128Altivec`, and the bundle imports `__cpu_has_altivec` (that the one is asked before the other was not traced). It writes the fields of its renderer record at `+0x30` as 0 too. **Measured on the Xbox (2026-12-01, `gl-offscreen facts 20400`, two passes with the same text): it has texture rectangles (up to 16,384), and every test is exact:** 54 of 54 sizes, 300 drawables, 8 of 8 textured cases with a channel difference of 0 (blended ones included; Leopard's renderer on the G5 is 1 off there). Row order, byte order and alpha as the other one.
- **But it is slow on the Xbox** (`times 20400`, whole 1920 x 1080, best of 5): clear 5.5 ms, one colour 3.1 s, one texture 7.0 s (replace), 9.1 s (combiners), 10.5 s (combiners, blended), two layers 18.8 s; that is 1.5 to 5 us per pixel and layer. (G5 with Leopard's renderer: 34, 100, 113, 123, 213 ms.) A 112 x 72 window is about 35 to 41 ms per layer by that, a strip of 1176 x 58 about 0.3 s (calculated, not measured).

## Where a GLD gets the drawing (read 2026-12-01 for step 4.3, not run)

- **The dispatch table** (second argument of `gldInitDispatch` and `gldUpdateDispatch`) has one function per kind of drawing, the same in both of Tiger's software renderers (resolved from their pointers): `+0x00` accum, `+0x04` clear, `+0x08` read pixels, `+0x0c` draw pixels, `+0x10` copy pixels, `+0x14` bitmap, `+0x18` points, `+0x1c` lines, `+0x20` line strip, `+0x24` line loop, `+0x28` polygon, `+0x2c` triangles, `+0x30` triangle fan, `+0x34` triangle strip, `+0x38` **quads**, `+0x3c` quad strip, `+0x40`, `+0x44`, `+0x48` points, lines and polygons by pointers, `+0x4c` vertex buffer, `+0x50`, `+0x54` begin and end of a primitive buffer, `+0x58` finish, `+0x5c` flush, `+0x60` swap, `+0x64` nothing, `+0x70` vertex array, `+0x74` copy into a texture, `+0x78` change a part of a texture, `+0x7c` mipmaps, `+0x80` buffer data.
- **Quads:** (renderer context, vertices, number, edge flags); a vertex is 256 bytes (the code steps by `number << 8`, 4 per quad) and has been transformed by GLEngine already. The layout inside a vertex, and where the GL state and the bound textures are, were not read; they are to be measured with known drawings.
- **Both software renderers** call CoreGraphics for a surface drawable (`CGSGetSurfaceBounds`, `CGSNewWindow`; GLRendererFloat has its own copy of that code), so neither may ever get `0x50` in WindowServer. GLRendererFloat's renderer record says 0x400 and `gldGetVersion` gives 2.4.11.

## What a drawing looks like to a GLD (measured 2026-12-01, step 4.3 g1a, GLRendererFloat on the Xbox)

Found by looking for known random values in a recording of 124 drawings; the same recording program run twice printed the same text, and 55 drawings with one call of quads are behind each vertex field (39 or more different values), 19 to 40 behind the scissor. Offsets in hexadecimal.

- **Slots called for `glBegin`/`glEnd` and `glDrawArrays` quads:** `+0x38` (quads: context, vertices, number, flags) for `GL_QUADS` and `glDrawArrays(GL_QUADS)`; `+0x28` polygon, `+0x30` fan and `+0x34` strip for those kinds; **`+0x48` (polygon by pointers: context, array of vertex pointers, number) when GLEngine clipped the quad at the scissor rectangle; nothing at all when it lies outside.** Two quads in one `glBegin` come as one call with 8 vertices. `glFinish` calls `+0x58`.
- **A vertex (256 bytes):** `+00` x, y, z, w in window coordinates (y from the bottom, the edge moved by about 0.002 pixels), `+10` clip coordinates, `+20` object coordinates, `+30` colour r, g, b, a as floats (0 to 1), `+80` texture coordinates of unit 0 (s, t, r, q; in pixels for a texture rectangle).
- **The renderer's context:** the GL state at `+0xd8` (a pointer, for GLRendererFloat; GLDriver has it at `+0x0c`), the renderer's object of unit 0 at `+0x00`.
- **The state:** scissor x, y, width, height `3180`, `3184`, `3188`, `318c` (words), on `3190` (byte); blending on `2d84` (byte), factors source and destination, RGB `2d68`, `2d6a`, alpha `2d6c`, `2d6e` (16 bits, GL values); colour mask `2e40` to `2e43` (bytes); alpha test on `2d66`, function `2d64` (16 bits), reference `2d60` (float); depth test `2dc8`, stencil test `31c3`, logic operation `2e33`, fog `2e0a` (bytes); shade model `3196`, polygon mode `3170` and `3172` (16 bits); texture target of unit 0 `31d4` (word, 4 for a rectangle), environment mode `31d8` (16 bits); GLEngine's container of the bound rectangle texture `4dfc` (pointer). Each of the last group rests on one drawing and one counter-example, the colour mask on four.
- **Textures:** `gldCreateTexture(context, &object, GLEngine's texture state, ...)`: the object is stored at the container `+0x10`, the state is at the container `+0x34`; in GLRendererFloat's object the state's address is at `+0x00` and the picture of level 0 is at `+0x1ec`, the client's own address with client storage. `gldModifyTextureLevel` is called for a `glTexSubImage2D` (its x and y are the fifth and sixth argument).
- **Found in the second recording (142 drawings, the same result from two recordings, no crash):**
  - **The renderer's context:** `+0x00` and `+0x04` are its texture objects of unit 0 and 1. The object's first word minus 0x34 is GLEngine's container.
  - **The texture units in the state are 0x7c apart.** Unit 0: targets on `31d4` (word, 4 for a rectangle; unit 1 `3250`), environment mode `31d8` (16 bits), combiner modes RGB `31dc`, alpha `31de`, sources RGB `31e0`, `31e2`, `31e4`, sources alpha `31e6`, `31e8`, `31ea`, operands RGB `31ec`, `31ee`, `31f0`, operands alpha `31f2`, `31f4`, `31f6` (all 16 bits, GL values), scales `31f8` and `31fc` (floats). The bound rectangle texture's container: `4dfc` + unit * 0x14 (pointer).
  - **CoreGraphics' set A in these words (from `31d8`):** `85700000 21002100 85781702 85768578 17028576 03000300 03020302 03020302 3f800000 3f800000`; with the constant alpha `85768576` at `31e8`.
  - **GLEngine's texture container:** `+04` name, `+10` renderer's object, `+88` internal format (16 bits, 0x8058; first written down as `+80`, found wrong by `test-gld-state`), level 0: `+d4` a counter that changes with every change of the texture, `+d8` width, `+da` height (16 bits), `+dc` bit 0 of the word: client storage, `+e0` row length in pixels (16 bits, the width if none is set), `+e2` height, `+e4` format and `+e6` type (16 bits: 0x80e1 BGRA, 0x8367), `+e8` the picture's address.
- **GLRendererFloat can crash:** `PPEmulatorProgramConvertFromPPStream` (libGLProgrammability), called from `gldLoadFragmentProgram` in `gldUpdateDispatch`, reads address 0x0c for some combiner set-ups that name the texture of a certain unit (`GL_TEXTURE0`, `GL_TEXTURE1`). Seen five times in a test program, once or more with Apple's renderer alone (unit 1 named while off) and twice with our build on top (unit 0 named by unit 0). **In WindowServer such a crash would end WindowServer.** Plain combiner set-ups (texture and primary colour) worked 8 of 8 times (`gl-offscreen`). **Looked into (2026-12-01):** the program GLEngine makes of the set-up leads to `PPStreamChunkListChunkAtIndex` with a garbage index (0x6820), whose NULL answer is read; Apple alone and our plain build pass 5 of 5 times with the drawings with which a build that only puts one more C function in between crashes in every run (at least 8), so it looks like uninitialised memory (not proved). With the compositor's own set-ups (set A, with a constant alpha, with a second unit): no crash in 5 runs.


## What three applications ask of the GLD (measured 2026-12-04, G-01 reading part, run G1, Apple's GLDriver on the Xbox)

`GLDriverXenosSlots` (the logging GLD on `GLDriver`, the renderer applications get, with every stock function of the dispatch table behind a counting stub) under `gl-check` (14 off-screen scenes), `gl-cube` (a textured, lit cube turning in a 320 x 320 GLUT window, 10 s) and Flurry (`ScreenSaverEngine -module Flurry`, 20 s). Pictures and text of `gl-check` byte-identical to a run without it; `gl-cube` found in the framebuffer with and without it. Logs in `gpu-work/g01-2/` (not in the repository).

- **The dispatch table** has 33 slots, `+0x00` to `+0x80`; after it come numbers (`0x140`, `1.0` four times), so the list in "Where a GLD gets the drawing" is the whole table. 31 slots hold stock functions. `+0x68` and `+0x6c` hold the same function outside the stock renderer (`0x63708c`, GLEngine's or libGL's) and are not counted. `gldUpdateDispatch` rewrites only finish, flush and swap (`+0x58` to `+0x60`) after the first time.
- **Slots called** (calls in the run):

| Slot | Kind | gl-check | gl-cube | Flurry | Data layout |
| --- | --- | --- | --- | --- | --- |
| `+0x04` | clear | 15 | 291 | 2 | arguments not read |
| `+0x08` | read pixels | 15 | | | not read |
| `+0x0c` | draw pixels | 1 | | | not read |
| `+0x10` | copy pixels | 1 | | | not read |
| `+0x20` | line strip | 1 | | | guess: as quads (context, vertices, number) |
| `+0x2c` | triangles | 10 | | | guess: as quads |
| `+0x38` | quads | 19 | 291 | 4 | known: context, 256-byte vertices, number, flags (step 4.3 g1a) |
| `+0x48` | polygon by pointers | | | 277 | known: context, array of vertex pointers, number (clipped polygons) |
| `+0x58` | finish | 14 | | | context |
| `+0x5c` | flush | 1 | | 37 | context |
| `+0x60` | swap | | 291 | | context |
| `+0x64` | "nothing" | 1 | | | not read |
| `+0x74` | copy into a texture | 1 | | | not read |
| `+0x78` | change part of a texture | 1 | | | not read |

- **gld functions called** (besides the start: initialize, version, renderer info, pixel format, context, shared, attach): textures (`gldCreateTexture` 33 to 68, `gldCreateTextureLevel`, `gldModifyTexture`, `gldModifyTextureLevel`, `gldDeleteTexture`, `gldGetTextureLevelInfo`), pipeline programs (2 to 4 created, none modified), vertex arrays (1 or 2 created), one fence (gl-check), `gldGetError`, `gldGetString`, `gldSetInteger` (gl-cube), `gldUpdateDispatch` about once per frame (296 for 296 frames of gl-cube). No buffer objects, no queries, no framebuffer objects, no memory plug-in calls.
- **Drawables:** one `gldAttachDrawable` per context, answered 2 (attached) by the stock renderer; window programs ask display mask 1.
- **Speed on the software renderer:** gl-cube 296 and 297 frames in its 10 s of turning at 320 x 320 (runs G1, `gpu-work/g01.out` and `g01-2.out`), so about 29.6 a second (its timer caps it at 60). The time gl-cube prints (10.5 s and 13.5 s) also covers the half second with the cube still and the search of the framebuffer after it, so it is not the drawing time. [corrected 2026-12-05: "291 frames in 10 s" was in no output]; Flurry full screen 37 frames in 20 s (about 2 a second).
- **Not covered by these three:** fragment programs, buffer objects, framebuffer objects, multitexture combiners beyond what gl-check uses, line and point drawing beyond one line strip. G-03 to G-09 measure them with their own programs.

## What a rasterizer needs (measured 2026-12-04, roadmap G-03 reading part, run g03r, GLRendererFloat on the Xbox)

`gl-raster` (129 known drawings, every field random) under the measuring build `GLDriverXenosDraw`, twice: the same text, the same analysis (`gl-raster.py`). Offsets in GLEngine's state, hexadecimal; GL values. Recordings in `gpu-work/g03r/` (not in the repository). The reader is `xenos_gld_read_raster` (`xenos_gld_state.c`), checked against both recordings by `test-gld-raster.py` (83 states, 2,344 checks).

| Field | Offset | Kind | Note |
| --- | --- | --- | --- |
| depth function | `2dc4` | 16 bits | depth test on `2dc8` (byte, step 4.3) |
| depth mask | `2e44` | bit 0 | next to the colour mask `2e40` |
| depth range near, far | `1850`, `1854` | floats | also as doubles at `1830`, `1838` |
| front face | `3174` | 16 bits | |
| cull mode | `3176` | 16 bits | |
| culling on | `317a` | bit 0 | ambiguous: `317e` bit 0, `4c80` bit 0 and `4c83` bit 1 (clear when on) always agreed; `317a` taken by its place |
| polygon offset factor, units | `3168`, `316c` | floats | |
| polygon offset point, line, fill on | `317b`, `317c`, `317d` | bit 0 each | |
| stencil function, fail, depth fail, pass | `31a0`, `31a2`, `31a4`, `31a6` | 16 bits | the same four again at `31b8` to `31be` (guess: the back faces' set) |
| stencil reference, value mask | `319c`, `3198` | words | |
| stencil write mask | `2e38` | word | |
| blend equation | `2d80`, `2d82` | 16 bits | guess: RGB, then alpha |
| blend colour r, g, b, a | `2d70` to `2d7c` | floats | |
| line width, point size | `2e20`, `30bc` | floats | |
| dither | `2ddc` | bit 0 | |
| clear colour r, g, b, a | `2da0` to `2dac` | floats | |
| clear depth | `2d88` | double | |
| clear stencil | `2db4` | word | |

**What GLEngine does before a slot is called:**
- **Culling: GLEngine culls.** With culling on, none of the 13 triangles culled by GL's rule reached a slot, and all 11 others did (slot `+0x2c`). A GPU path never sees a culled triangle; it must not cull again.
- **Flat shading: left to the renderer.** With `GL_FLAT` the three vertices keep their own colours (8 of 8): the GPU path must give the triangle the provoking vertex's colour itself (the shade model is at `3196`).
- **Polygon offset: left to the renderer.** The same sloped triangle without and with `glPolygonOffset(factor, 0)` on has the same vertex z (6 pairs, z moved by 0 where GL's factor term was 0.0085 to 1.15): the GPU path applies it (the rasterizer's polygon offset registers, or z in the vertices).
- **Depth range: applied.** A vertex's z (`+08`) is its window depth, near + (far - near)(z + 1) / 2, within 6.4e-7 over 180 vertices.
- **Slots:** triangles `+0x2c`, lines `+0x1c`, points `+0x18`; a clear calls `+0x04` with (context, mask, a third word that stayed the same).
- **Under a perspective projection (run g03p, `gl-persp`):** a vertex's `+0x0c` is 1/w (48 of 48 vertices within 1.7e-8), `+0x10` to `+0x1c` the clip coordinates, `+08` the window depth; the window position is GL's within 0.0022 pixel (the edge shift of step 4.3). Tiger's software renderer interpolates colour with perspective correction (a floor quad's middle pixel: red 218; perspective-correct 218.6, affine 127.5). An off-screen picture's first row in memory is the top row.

**2D textures (run g05r, roadmap G-05 reading part, 2026-12-04, `gl-tex`, the same measuring build):** 120 drawings, each a new texture with random size, internal format, source format and type, levels, client storage, parameters and environment mode, and 12 partial updates; twice (g05r-3), the same text apart from the program's own addresses, the same analysis (`gl-tex.py`).
- **Where:** GLEngine's container of the 2D texture of unit 0 is at state `4e00` (pointer; the rectangle's is at `4dfc`, so the unit's targets lie side by side; `4e00 + unit * 0x14` for units 1 and 2 is a guess). The target word of unit 0 (`31d4`) is 8 for `GL_TEXTURE_2D` (4 for a rectangle). The environment mode at `31d8` as before.
- **The container's parameters** (16 bits unless said, GL values): wrap S `+44`, wrap T `+46`, minification filter `+4a` (also `+90`), magnification filter `+4c`, border colour r, g, b, a `+50` to `+5c` (floats), min LOD, max LOD, LOD bias `+64`, `+68`, `+6c` (floats), base level `+70`, maximum level `+72`, internal format `+88`. Each found in 118 drawings with at least two values and nowhere else, except the base level (also at `+9c` and as bytes at `+71`, `+92`, `+9d`; `+70` taken by its place next to the maximum level).
- **Level records:** level k's record is at `+d4 + 0x18 k`: `+0` the change counter, `+4` width, `+6` height, `+8` bit 0 client storage, `+c` row length in pixels including the alignment's padding (3 of 348 levels, all 1 pixel wide in a 2-byte format with 4-byte alignment, have 2), `+e` height again, `+10` format, `+12` type, `+14` the picture's address. 348 levels of 118 textures: every size, row and address as described; every level has level 0's format and type.
- **What GLEngine keeps:** with client storage the application's own picture (the address is the application's) in the application's format and type, whatever the internal format. Without, a copy, in the source's format and type when that is one GLEngine keeps for the internal format, else converted. Kept formats seen: `GL_ALPHA`, `GL_LUMINANCE`, `GL_LUMINANCE_ALPHA`, `GL_RGB`, `GL_RGBA` and `GL_BGRA` in bytes; `GL_RGB` 565; `GL_RGBA` 4444, 5551 and 8888; `GL_BGRA` 4444_REV, 1555_REV and 8888_REV. Converted to: ALPHA8 to ALPHA bytes, LUMINANCE8 and **INTENSITY8 to LUMINANCE bytes** (the internal format tells them apart), LUMINANCE8_ALPHA8 to LUMINANCE_ALPHA bytes, RGB5 to RGB 565, RGB8 and 3 to RGB bytes, RGBA4 to RGBA 4444, RGB5_A1 to RGBA 5551, RGBA8 to RGBA 8888, 4 to RGBA bytes; float sources always converted. A GPU path reads the level record's format and type, never the internal format alone.
- **Texture coordinates:** the vertex's `+80` (s, t, r, q of unit 0) holds them after the texture matrix (472 corners exact, 0 difference; untransformed differs by up to 10 where a matrix was set); r 0 and q 1 for `glTexCoord2f`.
- **Calls:** a new texture brings `gldCreateTexture`, one `gldCreateTextureLevel` per level, `gldModifyTexture` per parameter, `gldGetTextureLevelInfo`. **A partial update (`glTexSubImage2D`) is one `gldModifyTextureLevel`** with (context, object, level, 0, x, y, 0, width, ...): the height is past the eighth argument (not recorded).
- **Apple's float renderer crashed** (runs g05r-1 and g05r-2, `InterpreterTextureSamplerLoadTexel2D`, a bad address) at one drawing with `GL_MIRRORED_REPEAT` in T, nearest magnification and negative t; mirrored repeat drew in nine other drawings. A fallback to that renderer can crash an application there.

**Rectangle textures (run g05t-1, roadmap G-05, 2026-12-04, `gl-rect`, the same measuring build):** 120 drawings with `GL_TEXTURE_RECTANGLE_EXT` (sizes 1 to 100, one level, the clamp wrap modes, coordinates in texels, a texture matrix one in three) and 12 partial updates; twice, the same text apart from the program's own addresses, the same analysis (`gl-rect.py`); 118 drawings with one quads record and no parameter error.
- **Where:** the container is at state `4dfc` (as step 4.3 r1 saw), and `cs0` (the measuring build's `4dfc` block) is the bound texture's container in all 118; the target word of unit 0 (`31d4`) is 4.
- **The container is the 2D one:** wrap S, T `+44`, `+46`, filters `+4a`, `+4c`, border colour `+50` to `+5c`, internal format `+88`, level 0's record at `+d4` (width `+d8`, height `+da`, row, format, type, address as for 2D) and no level 1 record. Sizes that are not powers of two are kept as given.
- **What GLEngine keeps:** the same rules and formats as for 2D textures (client storage the application's picture, its row with the alignment's padding; without, the same conversions).
- **Texture coordinates: in texels.** The vertex's `+80` holds s and t as the application gave them, after the texture matrix (472 corners, worst difference 0.0002; divided by the size they differ by up to 254). A GPU path divides by the size, or fetches with unnormalised coordinates.
- **Calls:** as for 2D; a partial update is one `gldModifyTextureLevel`.

### Proposal for G-01's decision: interception on `GLDriver` first (work-ahead, 2026-12-04, Claude; not yet decided by the owner)

- **Interception:** keep `GLDriver` beneath; take the drawing slots and draw on the GPU what the GPU path can do, calling the stock function for everything else. [corrected 2026-12-05: the unit is the frame, not the call. As built in G-03 (`XenosGLD/src/xenos_raster.h`), a frame from its first clear to finish, flush or swap is taken whole or not at all, so no frame mixes GPU and stock drawing. The one gap: a frame without a depth clear after a GPU frame is drawn by the stock renderer with the depth of the last frame it drew itself (plan log, 2026-12-05, G-01 entry).] Applications' drawing arrives in very few slots (clear, quads, triangles, polygon by pointers, the strips; finish, flush and swap), all with vertices GLEngine has already transformed, and the stock renderer draws into any memory it is given as an off-screen drawable (`0x35`: width, height, row bytes, address). So a GPU colour buffer in the heap, mapped for the CPU, can be shared: the stock renderer draws the calls we do not take into the same memory after the GPU's work is fenced, and the GPU draws the calls we take after the CPU's writes. Each slot can be moved to the GPU on its own, with check-mode comparison against the stock renderer as the referee, as for the compositor.
- **Native GLD** (all 63 functions without `GLDriver`): would need every texture, program and vertex-array structure of GLEngine in its Tiger form, and gives nothing before all of it works.
- **Reasons for interception first:** it works from the first slot taken; the data the GPU path needs for the slots seen (vertex layout, state words, texture containers) is already measured (step 4.3); the gld object functions keep their stock answers. **What interception cannot do** is decided when G-03 meets it (for example a slot whose arguments cannot be read, or a state the stock renderer keeps privately): then that part moves to a native function. [guess: the colour buffer sharing costs one fence wait per switch between a GPU and a stock call; measured in G-03]
