/*
 * XenosCommandCheck.h
 * The address check for command buffers from user programs (GPU plan step 1.4,
 * docs/gpu-driver-plan.md). Plain C: the same file runs in XenosGPU and in the host tests
 * (tools/gpu/test-command-check.c).
 *
 * The check is an allowlist. It accepts only the PM4 packets and registers XenonCoreGraphics'
 * tests use, and refuses everything else. Every GPU write to memory must land inside the
 * caller's own allocations:
 *   - resolves (EDRAM copies): destination base, pitch, height, format and the scissor bound;
 *   - shader memory export: refused (no ALLOC of export memory, no jumps or calls in shaders);
 *   - memory writes, event timestamps, indirect buffers, microcode loads from memory: refused;
 *   - waits: only the idle wait on RBBM_STATUS and the cache-sync wait on COHER_STATUS_HOST, so a
 *     batch cannot make the command processor wait forever (step 1.5).
 * The texture cache invalidate (TC_CNTL_STATUS = L2_INVALIDATE) is allowed: Xenos' COHER_* sync
 * does not invalidate the texture cache (step 1.4 hardware run).
 * Reads are checked by the declared fetch type: vertex fetches (type 3) by address and size,
 * texture fetches by base, size, format and mip chain, and index buffers by address and count. A fetch
 * constant read as the other type
 * by a deliberately mismatched shader is not caught (reads only; see the plan's 1.4 log).
 */

#ifndef XenosCommandCheck_h
#define XenosCommandCheck_h

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
  kXenosCheckMaxWords = 4096,        /* one submission every XenosGPU takes: 16 KiB of commands. A program sends
                                        more only when the kernel's property XenosGPUSubmitWords says so
                                        (docs/gpusys-larger-submission.md, section 6) */
  kXenosCheckLimitWords = 15360,     /* the longest buffer the check reads: 60 KiB (decision 73; 7,680 under A1,
                                        decision 50). XenosGPU publishes what it takes, at most this, as
                                        XenosGPUSubmitWords: 7,680 with its 32 KiB ring, 15,360 with the 64 KiB ring
                                        of the key XenosGPURing64K (0.0.6d10) */
  kXenosCheckFetchWords = 192,       /* 32 fetch constants of 6 words */
  kXenosCheckAluWords = 2048,
  kXenosCheckBoolWords = 8,
  kXenosCheckLoopWords = 32
};

/* Why a command buffer was refused (also in XenosGPUProtocol.h for the tools). */
enum {
  kXenosCheckOK = 0,
  kXenosCheckTruncated = 1,          /* a packet runs past the end of the buffer, or the buffer is longer
                                        than kXenosCheckLimitWords */
  kXenosCheckPacketType = 2,         /* type 1 packet, or type 3 with predicate bits */
  kXenosCheckOpcode = 3,             /* type 3 opcode not allowed */
  kXenosCheckRegister = 4,           /* register not allowed */
  kXenosCheckRegisterValue = 5,      /* allowed register, value not allowed */
  kXenosCheckConstantRange = 6,      /* SET_CONSTANT outside its constant space */
  kXenosCheckResolveTarget = 7,      /* resolve destination not set or outside the caller's memory */
  kXenosCheckResolveBounds = 8,      /* scissor larger than the resolve destination */
  kXenosCheckVertexFetch = 9,        /* vertex buffer outside the caller's memory */
  kXenosCheckTextureFetch = 10,      /* texture or mip chain outside the caller's memory */
  kXenosCheckShader = 11,            /* shader with memory export, jumps, or no end */
  kXenosCheckDraw = 12,              /* draw packet form not allowed (index DMA other than 16-bit DRAW_INDX) */
  kXenosCheckPacketForm = 13,        /* allowed opcode, wrong length or arguments */
  kXenosCheckEmpty = 14,
  kXenosCheckIndexBuffer = 15        /* index buffer outside the caller's memory */
};

typedef struct {
  uint32_t base;                     /* GPU (physical) address */
  uint32_t size;                     /* bytes */
} XenosCheckRegion;

typedef struct {
  uint32_t displayWidth, displayHeight;   /* the scissor the GPU holds before the batch */
  const XenosCheckRegion *regions;        /* the caller's allocations */
  uint32_t regionCount;
  uint8_t *used;                          /* out, regionCount entries: 1 if referenced */
} XenosCheckContext;

typedef struct {
  uint32_t reason;                   /* kXenosCheck* */
  uint32_t word;                     /* index of the offending packet header */
  uint32_t detail;                   /* register, opcode or address */
  uint32_t draws;                    /* draws seen */
  uint32_t resolves;                 /* draws in a copy mode */
} XenosCheckResult;

/* Returns kXenosCheckOK or the reason; fills result either way. */
uint32_t xenosCheckCommands(const uint32_t *words, uint32_t count, const XenosCheckContext *context,
                            XenosCheckResult *result);

/* Shader microcode as loaded by CP_IM_LOAD_IMMEDIATE: kXenosCheckOK or kXenosCheckShader. */
uint32_t xenosCheckShader(const uint32_t *words, uint32_t count);

#ifdef __cplusplus
}
#endif

#endif
