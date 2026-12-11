//
//  XenosGPUDebugProtocol.h
//  Shared between XenosGPU's debug client and tools/gpu/xenos-gpu.c (GPU plan step 1.2).
//

#ifndef XenosGPUDebugProtocol_h
#define XenosGPUDebugProtocol_h

enum {
  kXenosGPUDebugReadRegister    = 0,   // in: byte offset           out: value
  kXenosGPUDebugWriteRegister   = 1,   // in: byte offset, value    (interrupt registers only)
  kXenosGPUDebugSubmitFence     = 2,   //                           out: sequence
  kXenosGPUDebugWaitFence       = 3,   // in: sequence, timeout ms  out: elapsed us, completed
  kXenosGPUDebugStatistics      = 4,   // out: frames, busy ticks, fences submitted, fence word,
                                       //      interrupts, last CP_INT_STATUS
  kXenosGPUDebugInterrupt       = 5,   // in: 1 register and enable the GPU interrupt, 0 disable
  kXenosGPUDebugGPUWrite        = 6,   // in: GPU address in the managed heap, value (CP_MEM_WRITE)
  kXenosGPUDebugInjectHang      = 7,   // in: kXenosGPUHangMagic  out: the fence behind the hang (step 1.5)
  kXenosGPUDebugDisplayTest     = 8,   // in: kXenosGPUDisplayMagic, D1GRPH_CONTROL, surface,
                                       //     packed (below)  out: old control, old surface
                                       //     (step 1.6; Tiger's scalar calls carry 6 values in all)
  kXenosGPUDebugFlip            = 9,   // in: kXenosGPUFlipMagic, operation (below), seconds
  kXenosGPUDebugFlipStatistics  = 10,  // out: on, flips, late, retries, failed, last scanline
  kXenosGPUDebugMethodCount     = 11
};

enum {
  kXenosGPUFlipMagic            = 0x464C4950,  // "FLIP"
  kXenosGPUFlipOff              = 0,
  kXenosGPUFlipOn               = 1,          // 1 to 120 seconds
  kXenosGPUFlipTiledTest        = 2,          // XenosGPUTiledScanoutTest personality key required
  kXenosGPUTiledTestSeconds     = 3,
  kXenosGPUTiledTestWidth       = 1920,
  kXenosGPUTiledTestHeight      = 1080,
  kXenosGPUTiledTestScanout     = 0x0F800000  // Tested second scanout buffer on the gpudev profile
};

// kXenosGPUDebugDisplayTest: points the display at a framebuffer for 1 to 10 seconds, then the kernel
// restores the old values (also at stop and at a GPU hang). Whitelisted: surface = Tiger's linear
// framebuffer or the scanout buffer, pitch 1920 or 1280, D1GRPH_CONTROL keeps 32 bpp (low bits 2) and may
// change only bits 8-10, 16 and 20-22; 0x610C (R600's D1GRPH_SWAP_CONTROL: byte swap in bits 0-1, colour
// crossbars in bits 4-11) only those bits. Packed: pitch in bits 0-10, seconds 11-14, flags 15, swap 16-27.
// Flag 1 also writes the second surface register 0x2840 (under
// 0x65CC), as XenonPE does when it switches the surface.
enum {
  kXenosGPUDisplayMagic         = 0x44495350,  // "DISP"
  kXenosGPUDisplaySecondSurface = 1
};

// kXenosGPUDebugInjectHang: the command processor waits for an RBBM_STATUS value that never occurs. The
// GPU is lost for the rest of the boot (XenosGPU falls back to the CPU refresh). Test only.
enum {
  kXenosGPUHangMagic            = 0x48414E47   // "HANG"
};

enum {
  kXenosGPUFenceMemoryType      = 0    // clientMemoryForType: the fence page, read-only
};

// Fence page layout (32-bit words): word 0 is the last completed fence sequence.
enum {
  kXenosGPUFenceWordSequence    = 0
};

#endif
