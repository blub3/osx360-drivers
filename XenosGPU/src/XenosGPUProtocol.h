//
//  XenosGPUProtocol.h
//  User client interface of XenosGPU (GPU plan steps 1.3 and 1.4, docs/gpu-driver-plan.md).
//
//  IOServiceOpen type 0 is the root-only debug client (XenosGPUDebugProtocol.h), type 1 the GPU
//  client for any process. GPU client methods use IOConnectMethodScalarIScalarO. An allocation is
//  mapped with IOConnectMapMemory using its handle as the memory type; the mapping is uncached.
//  Everything a client still holds is freed when it closes or its task exits, once the GPU and all
//  mappings are done with it. Memory type 0 maps the fence page read-only (word 0: last completed
//  sequence).
//  G4b: the cached-readback flag requires an administrator client and the
//  XenosGPUCachedReadback personality key. Such an allocation maps read-only and
//  cacheable, and can be a GPU destination but cannot hold a command stream.
//  h5 (step 4.3): or the client opened by the WindowServer process, used from that PID, while the
//  XenosGPUCachedReadbackWindowServer personality key is set (XenosCachedReadbackPolicy.h). The reader
//  flushes the lines (dcbf) before each read; the GPU writes past the cache.
//
//  Submit: the client writes PM4 words into one of its allocations and passes handle, byte offset
//  and word count (at most 4096). XenosGPU copies and checks them (XenosCommandCheck.h): every GPU
//  write must land in the caller's own allocations. A refused batch returns kIOReturnBadArgument
//  (Tiger returns no outputs with an error: read the reason (kXenosCheck*), the index of the
//  offending packet and its detail with kXenosGPULastRefusal). An accepted batch returns its fence
//  sequence; batches from all clients run in submission order.
//
//  After a GPU hang (step 1.5) XenosGPU falls back to the CPU refresh for the rest of the boot:
//  Submit returns kIOReturnNotResponding, Wait returns it at once for a fence not yet completed, and
//  kXenosGPUStatus reports the GPU lost. Allocations still in flight stay reserved until the reboot.
//

#ifndef XenosGPUProtocol_h
#define XenosGPUProtocol_h

enum { kXenosGPUTiledTestScanoutAddress = 0x0F800000 };   /* as kXenosGPUTiledTestScanout in XenosGPUDebugProtocol.h */

enum {
  kXenosGPUDebugClientType      = 0,
  kXenosGPUClientType           = 1
};

enum {
  kXenosGPUAllocate             = 0,   // in: size in bytes, flags  out: handle, GPU address, size
  kXenosGPUFree                 = 1,   // in: handle
  kXenosGPUHeapStatistics       = 2,   // out: heap bytes, free bytes, allocations, largest free block
  kXenosGPUSubmit               = 3,   // in: handle, byte offset, words  out: sequence, reason, word
  kXenosGPUWait                 = 4,   // in: sequence, timeout ms  out: completed sequence, elapsed us
  kXenosGPULastRefusal          = 5,   // out: reason, word, detail of this client's last refused batch
  kXenosGPUStatus               = 6,   // out: lost (1 after a GPU hang), frames presented, completed fence
  kXenosGPUScanoutTest          = 7,   // in: operation, fence or PID where required, no outputs
  kXenosGPUScreen               = 8,   // in: operation, argument  out: value (B-01, below)
  kXenosGPUClientMethodCount    = 9
};

// B-01 (roadmap): the screen surface. One client at a time shows its own picture: the fixed second scanout buffer
// (kXenosGPUTiledTestScanout, 1920 x 1080, tiled, the scanout's byte order) becomes a resolve destination of that
// client only, is seeded from the desktop by the kernel, and is shown at a VBlank after the first present. The client
// then draws straight into what is shown (single-buffered; pacing is B-09). Detach, the client closing, a display
// mode change or a GPU hang shows the desktop's own scanout buffer again at once.
// Who may attach: the WindowServer process with the XenosGPUScreen personality key, or an administrator client with
// XenosGPUScreenTest (xenos-test). Both keys are off by default. Not with a scanout test or flips running.
enum {
  kXenosGPUScreenAttach   = 0,  // out: the seed fence (the surface holds the desktop once it completes)
  kXenosGPUScreenPresent  = 1,  // in: a fence of this client; the first present flips when it has completed
  kXenosGPUScreenDetach   = 2,
  kXenosGPUScreenStatus   = 3,  // out: 0 not attached, 1 attached, 2 shown (any client may ask)
  // B-09, simplest form (b05; used only when the GLD's limits file says "paced"): the owner of the attached surface waits
  // until the scanout has just passed the rows it is about to draw, so that the drawing has nearly a whole frame before
  // the scanout reaches them again. in: top << 16 | bottom (rows, bottom exclusive, bottom at most the active height; a
  // bottom equal to the height means the start of the vertical blank). out: the scan line on return. kIOReturnTimeout
  // after 40 ms. Reads only the scan line, scan status and active height registers (as the flips do); no gate, no write.
  kXenosGPUScreenWait     = 4,
  kXenosGPUScreenAddress  = kXenosGPUTiledTestScanoutAddress
};

// G4d: an administrator client of the XenosGPUCompositorScanoutTest personality can reserve the
// fixed second scanout buffer for checked GPU commands. It has no CPU mapping or memory handle.
enum {
  kXenosGPUScanoutAcquire = 0,
  kXenosGPUScanoutShow    = 1,
  kXenosGPUScanoutRelease = 2,
  kXenosGPUScanoutArmLive = 3,  // administrator, argument is the WindowServer PID
  kXenosGPUScanoutAcquireLive = 4,
  kXenosGPUScanoutSecondArmed = 5  // WindowServer can check for its second grant without consuming it
};

enum {
  kXenosGPUAllocateCachedReadback = 1,
  kXenosGPUPageSize             = 4096,
  kXenosGPUMaxAllocations       = 1024,
  kXenosGPUFenceMemory          = 0    // IOConnectMapMemory type of the fence page
};

#endif
