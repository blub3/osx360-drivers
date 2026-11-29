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
  kXenosGPUDebugMethodCount     = 8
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
