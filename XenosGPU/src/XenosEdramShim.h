//
//  XenosEdramShim.h
//  The names libxenon's drivers/xenos/edram.c uses, mapped onto XenosGPU (decision 7 of
//  coordination/decisions.md, 2026-12-06; plan log, entry of 22:10). XenosEdram.c carries edram.c's
//  text unchanged between its markers; this header is all that differs. The host test
//  tools/gpu/test-libxenon-edram.py compiles the same text with its own xeEdram* functions.
//
//  Provided by (kernel: XenosGPU_Edram.cpp, extern "C"; host: the test):
//    UInt32 xeEdramR32(int reg)              a register read; after a failure returns a value that ends
//                                            edram.c's busy waits
//    void   xeEdramW32(int reg, UInt32 v)    a register write; none after a failure
//    void   xeEdramPut(UInt32 word)          one ring word (libxenon's rput32); none after a failure
//    void   xeEdramDebugSync(void)           libxenon's Xe_pDebugSync: submit, wait for the GPU (bounded)
//    void  *xeEdramAlloc(unsigned int *base, UInt32 size, UInt32 align)
//    void   xeEdramDelay(UInt32 us)          libxenon's udelay; none after a failure
//    void   xeEdramFail(const char *why)     records the first failure; everything after it is a no-op
//    void   xeEdramBarrier(void)             libxenon's Xe_pSyncTo/FromDevice (the buffer is uncached)
//    void   xeEdramMemset(void *p, int v, UInt32 n), xeEdramMemcpy(void *d, const void *s, UInt32 n)
//    XE_EDRAM_LOG(...)                       libxenon's printf
//
#ifndef XenosEdramShim_h
#define XenosEdramShim_h

typedef unsigned int u32;   // as libxenon's xetypes.h: edram.c prints u32 with %08x
typedef unsigned int uint32_t;   // the kernel headers used here have none
struct XenosDevice;

// edram.c's six vertex tables are float arrays filled at run time. Kernel code here is not built with
// soft float, so no float may be loaded or stored at run time: "float" becomes constant data the compiler
// fills in, copied later as bytes (memcpy below), as libxenon copies them.
typedef union {
  float f;
  UInt32 u;
} XeFloatBits;

// The GPU's identity, which libxenon reads from PCI configuration space (xb360.c:665-668,
// read32(0xd0010000) >> 16). XenosGPU matches only IOPCIMatch 0x58411414, so it is 0x5841 (Slim) here.
static const u32 xenos_id = 0x5841;

#define xenos_write32(reg, val)              xeEdramW32((reg), (val))
#define xenos_read32(reg)                    xeEdramR32(reg)
#define w32(reg, val)                        xeEdramW32((reg), (val))
#define r32(reg)                             xeEdramR32(reg)
#define rput32(word)                         xeEdramPut(word)
#define udelay(us)                           xeEdramDelay(us)
#define printf(...)                          XE_EDRAM_LOG(__VA_ARGS__)
#undef assert   // the kernel headers' own
#define assert(e)                            ((e) ? (void)0 : xeEdramFail("assert: " #e))
#define abort()                              xeEdramFail("abort (edram_p2 failed)")
#define Xe_Fatal(xe, msg)                    do { xeEdramFail(msg); return; } while (0)
#define Xe_pAlloc(xe, base, size, align)     xeEdramAlloc((base), (size), (align))
#define Xe_pSyncToDevice(xe, data, len)      xeEdramBarrier()
#define Xe_pSyncFromDevice(xe, data, len)    xeEdramBarrier()
#define Xe_pDebugSync(xe)                    xeEdramDebugSync()
#define memset(p, v, n)                      xeEdramMemset((p), (v), (n))
#define memcpy(d, s, n)                      xeEdramMemcpy((d), (s), (n))
#define float                                static const XeFloatBits

#endif
