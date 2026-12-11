# Xenos GPU driver: architecture

Current design (as built at `5c7d777`) and target design (as the roadmap builds it). Evidence marks **[V] [H] [S] [P] [U]** are defined in `GPU-DRIVER-TECHNICAL-AUDIT.md`, section 1. Written 2026-12-04.

## 1. Fixed facts of the platform

These hold for every design. Do not plan against them.

| Fact | Mark |
| --- | --- |
| Boot chain: Aurora dashboard → XeLL → OpenBIOS → BootX → Tiger with an mkext. Every restart needs the owner at the console | [V] |
| GPU registers at `0xEC800000`, 64 KiB. PCI ID `0x58411414`. Big-endian CPU; GPU memory accesses need the 8-in-32 swap | [V] |
| Tiger's RAM: 0 to 32 MiB and `0x10000000` to `0x1EFFFFFF`, 272 MiB in all. GPU heap `0x08200000`, 126 MiB, outside Tiger's RAM | [V] |
| Tiger's framebuffer: linear, 8 MiB at `0x1F000000`. Scanout: tiled (32 by 32 blocks, bytes swapped) at `0x1F800000`. A second scanout buffer is the top 8 MiB of the heap | [V] |
| The scanout cannot be made linear | [V], agrees with [S] |
| EDRAM: 10 MiB, 2,048 tiles of 80 by 16 pixels. Rendering goes into EDRAM and is copied out by a resolve, in blocks of 8 by 8, into tiled memory only | [V] |
| The GPU starts once per boot. A stalled GPU cannot be recovered by software | [V] |
| The GPU interrupt (`0x58`) is not routed to thread 0. Everything is polled | [V] |
| Uncached mappings: no `memcpy`, no `bzero`. Reads through them are about 15 times slower than cached reads | [V] |
| Tiger's GL stack is that of 10.4.11: GLD version 2.4.11, 63 entry points, measured state offsets | [V] |

## 2. Components as built

```mermaid
flowchart TB
  subgraph FW["Firmware"]
    XELL["XeLL: video mode, console"]
    OB["OpenBIOS: RAM banks, scanout handover, device tree"]
  end
  subgraph K["Tiger kernel"]
    PE["XenonPE: maps GPU, CPU refresh, heap and panic properties"]
    FB["XenonFramebufferTest: IOFramebuffer, linear 8 MiB, window client"]
    GPU["XenosGPU (hand-loaded): start, present timer, heap, checker, submit, fences, watchdog, flips"]
    ACC["XenosAccel (hand-loaded): IOAccelerator keys, surface client, query client"]
  end
  subgraph U["User space"]
    LIB["libxenos: client, commands, state, EDRAM, shaders, 2D, bands"]
    GLD["XenosGLD on Apple GLDriver: state decode, compose, GPU exec, CPU renderer"]
    N2D["XenosNull2D: 2D plug-in that opens and refuses"]
    WS["WindowServer, GLEngine"]
    TB["XenosTestBench, xenos-test, probes"]
  end
  HOST["Host tools: PM4 decoder, shader assembler, GPU model, host tests"]
  XELL --> OB --> PE
  PE --> FB
  PE --> GPU
  FB --> ACC
  WS --> GLD
  WS --> N2D
  WS --> ACC
  GLD --> LIB
  TB --> LIB
  LIB --> GPU
  GLD --> FB
  HOST -. "same checker and model sources" .-> LIB
```

| Component | Role | State |
| --- | --- | --- |
| `XenosGPU` | Owns the GPU for the boot. Client type 0: root debug. Client type 1: allocate, free, statistics, submit, wait, last refusal, status, scanout test | [V] |
| Checker (`XenosCommandCheck`) | Allowlist: no-op, draws, immediate shader load, set constant, invalidate, bounded waits, event write. Every GPU write must land in the caller's allocations. Refuses memory export, memory writes, indirect buffers, shader jumps and calls | [V], 17 of 17 refusals |
| Present | Every 15 ms: the whole linear framebuffer as a texture into EDRAM, resolve into the scanout. Up to b01 sampled bilinearly, which at 1:1 let 1/64 of the upper and left neighbours in (up to 7 levels at edges, measured 2026-12-04); point sampling from b02 | [V] |
| Watchdog | Read pointer still for 2 s: halt, CPU refresh back on, clients get `kIOReturnNotResponding` | [V] |
| `XenosAccel` | Publishes `IOAccelTypes`, `IOGLBundleName`, `AccelCaps`, `IOAccelRevision`, the plug-in name; surface client methods 0 to 17; a query client for the surface shape | [V] |
| `XenosGLD` | Variants built from one source: logging, hybrid, alone, alone for WindowServer, with and without the shader filter | [V] for the runs in the log |
| `libxenos` | Everything a client needs to build and submit command streams | [V] |

## 3. Current data paths

### 3.1 Software desktop (default, stable)

```mermaid
flowchart LR
  APP["Applications and WindowServer draw on the CPU"] --> LFB["Linear framebuffer 0x1F000000"]
  CUR["Kernel software cursor"] --> LFB
  LFB -- "every 15 ms, whole screen, as texture" --> ED["EDRAM"]
  ED -- "resolve" --> SC["Tiled scanout 0x1F800000"]
  SC --> TV["Screen"]
```

Verified for 10 min 21 s, 41,452 frames, with clean network and audio. Idle GPU share 7.8 %.

### 3.2 Step 4.3 "GPU alone" (the round trip)

```mermaid
flowchart LR
  BS["Window backing stores in WindowServer"] -- "1: copy in, uncached" --> TX["Textures in GPU heap"]
  TX -- "2: compose" --> OFF["Off-screen tiled target"]
  OFF -- "3: cached readback, 27.9 ms full screen" --> PIC["Picture in the GLD"]
  PIC -- "4: CPU writes" --> LFB["Linear framebuffer"]
  LFB -- "5: every 15 ms, whole screen" --> SC["Tiled scanout"]
  CPUR["Own CPU renderer for refused updates"] --> PIC
```

Steps 3 to 5 cancel step 2. This path stays as **check mode**: it is the only place where GPU and software pictures can be compared pixel by pixel.

## 4. Target design: direct composition

### 4.1 Principle

The compositor's result never leaves GPU memory. The linear framebuffer stays the home of the software desktop, and the kernel shows one or the other.

```mermaid
flowchart LR
  BS["Window backing stores"] -- "upload changed rows only" --> TC["Texture cache in GPU heap"]
  TC -- "compose in EDRAM bands, resolve" --> CS["Composite surface, tiled, in GPU heap"]
  SWL["Unknown drawings: CPU picture"] -- "upload as a layer" --> TC
  CS -- "damaged areas, at VBlank" --> SC["Tiled scanout"]
  CURS["Cursor image and position"] --> SC
  LFB["Linear framebuffer (software mode only)"] -. "when no compositor is attached" .-> SC
```

Two forms of the last step are possible. E-01 decides between them:

| | With a hardware cursor (if `0x6400` to `0x6424` work) | Without |
| --- | --- | --- |
| Compositor target | The back scanout buffer itself; flip at VBlank, or damage resolved into the single scanout | A separate composite surface |
| Showing a frame | Flip, or nothing at all | Kernel present pass: draw the damaged part of the composite surface into EDRAM, draw the cursor on top, resolve into the scanout |
| Cursor move | Two register writes | A present of two small areas (old and new cursor place), well under a millisecond of GPU time [P] |

Both forms use only operations already verified: textured draws from tiled memory, scissored resolves of 8 by 8 blocks, and the copy speed of 2.7 ms for a full 1080p screen [V].

**Chosen for B-01 (2026-12-04, build b01, not yet run on hardware):** the left column's target. The screen surface is the second scanout buffer (`0x0F800000`) itself, seeded by the kernel, granted to one client as a resolve destination, shown by one flip at VBlank after the first present, single-buffered. The cursor then comes from the cursor block if E-01 (c) works, else from B-02 (drawn by the GLD, or the present pass of the right column). Pacing or a second buffer against tearing: B-09.

### 4.2 Display modes

```mermaid
stateDiagram-v2
  [*] --> CpuRefresh: boot, XenosGPU not loaded
  CpuRefresh --> LinearPresent: XenosGPU starts
  LinearPresent --> Composite: WindowServer's GLD attaches its screen surface, composite seeded from the linear framebuffer
  Composite --> LinearPresent: GLD detaches, WindowServer exits or crashes, Quartz Extreme off
  LinearPresent --> CpuRefresh: unload at shutdown, or GPU lost
  Composite --> Lost: watchdog
  Lost --> CpuRefresh: accelerator unpublished, GUI restarted in software
```

Rules:

1. **Composite mode is entered only by an explicit call** from the one WindowServer client, and left automatically when that client closes. The kernel already knows the WindowServer process and has `closeScanoutTest` [S]; the test keys become a real interface.
2. **Seeding:** on entry the GPU copies the linear framebuffer into the composite surface (exists as `xenos_gpu_exec_live_seed` [V]). On exit the GLD or the kernel writes the last composite back once, so the software desktop continues from a correct picture.
   **B-03's first form (2026-12-04, host-tested):** the GLD keeps writing its CPU picture into the linear framebuffer, so the framebuffer is a correct desktop at every moment and no write-back is needed on exit; the kernel seeds from it at every attach. The GLD gives the surface up whenever WindowServer would draw something itself, and attaches again (seeded) at the next update it draws. The price is the CPU's drawing time, which stays until the surface can be read back cheaply.
3. **GPU lost in composite mode:** the linear framebuffer does not hold the desktop. The safe reaction is: CPU refresh on, `XenosAccel` takes its keys away, the GUI restarts (9 s [V]) and comes back as the software desktop. Applications survive a WindowServer restart only if they have no windows, so this is a contained failure, not a recovery.

### 4.3 Cursor

- Today: the kernel's software cursor draws into the linear framebuffer [P; nothing in the log says otherwise].
- Target: `XenonFramebufferTest` implements `IOFramebuffer`'s hardware cursor hooks (`setCursorImage`, `setCursorState`) [S, 10.4u SDK]. It passes image and position to `XenosGPU`, which draws the cursor. The display controller's cursor block at `0x6400` keeps no value on this GPU (E-01 (c), 2026-12-04: reads 0 while enabled, nothing shown), so it is not an option.
- Interim (B-02 first form, build b03, 2026-12-04, not yet run on hardware): while the CPU still draws every update into the linear framebuffer, that framebuffer holds the software cursor. `XenosGPU` reads IOFramebuffer's shared cursor memory (`StdFBShmem_t`, data only) on each present tick and, when the pointer changed, presents the framebuffer into the screen surface again [P]. The target above replaces it once the CPU stops drawing every update.
- The framebuffer kext is in the mkext, so this is a boot-stick change (R4). In software mode it must keep behaving exactly as today: the hooks answer "unsupported" unless composite mode is on.

### 4.4 The compositor's operations

Measured in Tiger's WindowServer [V, `gpu-tiger-gl-stack.md`]: rectangle textures only, quads, three texture units with combiners, two blend modes, alpha test "greater", scissor, linear filtering. The target is that **every** drawing of this set runs on the GPU:

| Operation | Today | Target |
| --- | --- | --- |
| Opaque and blended unscaled copies, fills | GPU, exact or ±1 [V] | Unchanged |
| Faded copies | GPU, ±2 [V] | Unchanged |
| Stretched nearest copies, not shrinking | GPU [V] | Unchanged |
| Stretched linear copies (Dock, Exposé, scaling) | Refused, or shader filter behind a flag [V] | GPU with the texture unit's filter, checked against the hardware model (D-01) |
| Shrinking copies | Refused [V: sample position differs] | GPU, hardware model extended by measurement (B-04) |
| More than 64 layers, large areas | 256 layers [V]; pixel limits from the owner's file | No limit in composite mode |
| Second and third texture unit | Refused (`XC_UNIT1`) | GPU when the logs show WindowServer needs it (B-04) |
| Anything else | Own CPU renderer, whole update | CPU renders only that drawing's rectangle; the GPU places it (B-05) |

### 4.5 Texture cache

- One GPU copy for each backing store WindowServer binds, keyed by GLEngine's texture object.
- Upload only the rows WindowServer marked changed (GLEngine's texture-modify calls say which [V for the logged calls]).
- Linear sources work as textures when a row is a multiple of 256 bytes [V]; otherwise upload into a padded copy.
- Budget: a fixed share of the heap. Least recently used copies are freed and uploaded again on next use. Never evict a texture of the frame being drawn.
- Upload speed is the main cost left after the round trip is gone. **Measured (E-02 [V]):** 237 MB/s with 64-bit stores, 118 MB/s with 32-bit stores; a whole 1080p window 66 ms. So a layer is uploaded only when its texture changed, and then only the changed rows; whole-window uploads per update are not an option. Cached upload mappings and wider stores are on the list "to optimize later".

### 4.6 Quartz Extreme gates

All measured on Tiger [V]; each has passed alone.

```mermaid
flowchart TB
  A["Accelerator with AccelCaps ≠ 0, named by the framebuffer's IOAccelTypes"] --> Q
  B["Renderer record: video memory ≥ 16 MB, and 37 to 47 MB wanted for 1080p transitions"] --> Q
  C["Pixel format: colour 0x8000 or 0x4000, depth 1, stencil 1"] --> Q
  D["Framebuffer aperture ≥ GLCompositorMinimumVRAM (settings file set to 8)"] --> Q
  E["2D plug-in that opens (IOCFPlugInTypes) and IOAccelRevision > 1"] --> Q
  F["IOAccelSurface client, methods 0 to 17, and a drawable of type 0x50 attached per update"] --> Q
  G["GLD version 2.4.11, loaded through IOGLBundleName"] --> Q
  Q["WindowServer creates its GL compositor"]
```

The aperture gate is met today by editing a settings file (`cg-config.sh`). The integration phase must decide whether to keep that or to report a larger aperture.

### 4.7 Kernel interface changes

| Today | Target | Why |
| --- | --- | --- |
| `kXenosGPUScanoutTest` with six test operations behind personality keys | A "screen surface" call set: attach, damage and present with a fence, detach. Built in b01 (method 8 `kXenosGPUScreen`: attach, present, detach, status; no damage list, since the surface is what is shown) | The same mechanism as G4d to G4g, as a product interface |
| Submit: 4,096 words, drained ring, full state re-emit | Larger batches or chained batches in one call; state re-emit only when another client ran in between | Fewer system calls per frame |
| Fence wait by polling | The same, then by interrupt if E-04 succeeds | Not needed for the first level |
| Allocate flags: plain, cached readback | Add: cached upload (if E-02 shows a gain) | Upload speed |
| No cursor | Cursor image and position from the framebuffer kext | Composite mode |
| Present timer every 15 ms, whole screen | Software mode unchanged; composite mode presents on damage | No work when nothing changes |

The checker's rules do not loosen. New packet kinds are added to the allowlist only with a host test that tries to break them.

## 5. Command submission as built

```mermaid
sequenceDiagram
  participant C as Client (libxenos)
  participant K as XenosGPU (command gate)
  participant G as GPU
  C->>C: write PM4 words into own allocation
  C->>K: submit(handle, offset, words)
  K->>K: copy words, run the checker
  alt refused
    K-->>C: bad argument, with reason, word and detail kept for the last-refusal call
  else accepted
    K->>G: wait for a drained ring, wait-for-idle, clear fetch constants
    K->>G: client words
    K->>G: restore 5 registers, display state, fence write
    K-->>C: fence sequence
    C->>K: wait(sequence, timeout), polls the fence page
  end
```

## 6. Application OpenGL (later phases)

```mermaid
flowchart LR
  APP["Application: OpenGL calls"] --> GLE["GLEngine: state, transform and lighting on the CPU"]
  GLE -- "transformed vertices, 256 bytes each, through dispatch slots" --> XG["XenosGLD"]
  XG --> RS["Rasterization on the GPU: depth, stencil, blend, textures"]
  XG --> FS["Pixel shaders generated from texture environment, fog and alpha test, cached"]
  RS --> SURF["The window's GPU surface"]
  SURF -- "as a texture, no copy" --> COMP["Compositor"]
```

- **First form:** rasterization only, on `GLDriver`, the same interception as for the compositor [P, based on V facts].
- **Application windows:** each GL window gets a GPU surface through `XenosAccel`'s surface client; WindowServer composes it as a texture. Shared memory between clients does not exist in `XenosGPU` yet (the catalog's "shared drawable" test waits for it).
- **Fallback:** decided per context when it is created, or per render target, not per draw (audit 5, step 5.6).
- **Programs:** ARB fragment programs need a compiler to Xenos pixel shaders; vertex programs can stay on the CPU in GLEngine [P]. What GLEngine hands a GLD for programs is unmeasured [U].
- **Native GLD:** only if G-01 shows that the interception approach cannot carry application OpenGL.

## 7. Open design questions

| Question | Decided by |
| --- | --- |
| Does the Xenos have the display controller's cursor block? | E-01 |
| How fast are uploads, and do cached upload mappings help? | E-02 |
| What does a composited frame cost end to end without readback? | E-03 |
| Can fences and VBlank raise interrupts on a thread we choose? | E-04 |
| Why does a second start stall? | E-05 (time-boxed) |
| Which tolerance applies to filtered operations? | D-01 (owner) |
| How does the cursor reach the screen under Quartz Extreme on a framebuffer without a hardware cursor? | E-01, second part |
| Does WindowServer ever draw into the framebuffer outside GL while Quartz Extreme is on? | B-07, with the query client's shape as the witness |
