/*
 * XenosCommandCheck.c
 * The address check for command buffers from user programs (GPU plan step 1.4). See the header.
 *
 * Field layouts follow XenonCoreGraphics (which ran every one of these packets on hardware) and
 * Xenia's register and fetch constant definitions. No 64-bit arithmetic (kernel import rule):
 * sizes saturate at 0xFFFFFFFF, which no region can hold.
 */

#include "XenosCommandCheck.h"

/* PM4 opcodes (adreno_pm4.xml.h). */
enum {
  kOpNop = 16, kOpDrawIndx = 34, kOpImLoadImmediate = 43, kOpSetConstant = 45, kOpDrawIndx2 = 54,
  kOpInvalidateState = 59, kOpWaitRegMem = 60, kOpEventWrite = 70, kOpWaitRegEq = 82
};

enum { kEventCacheFlush = 6, kEventCacheFlushAndInvalidate = 22 };
enum { kSrcSelDma = 0, kSrcSelImmediate = 1, kSrcSelAutoIndex = 2 };
enum { kEdramNop = 0, kEdramColorDepth = 4, kEdramDepthOnly = 5, kEdramCopy = 6 };

/* The only wait forms allowed (step 1.5). */
static const uint32_t kCoherStatusBusy = 0x80000000u;   /* COHER_STATUS_HOST: sync in progress */
static const uint32_t kRbbmIdleMask = 0x5F601000u;      /* RBBM_STATUS busy bits XenosGPU's idle wait uses */

/* Registers (dword index). */
enum {
  kWaitFunctionEqual = 3,
  kRegWaitUntil = 0x05c8, kRegRbbmStatus = 0x05d0, kRegTcCntlStatus = 0x0e00,
  kRegCoherSizeHost = 0x0a2f, kRegCoherBaseHost = 0x0a30, kRegCoherStatusHost = 0x0a31,
  kRegInstStoreManagement = 0x0d02,
  kRegSurfaceInfo = 0x2000, kRegColorInfo = 0x2001, kRegDepthInfo = 0x2002,
  kRegCoherDestBase0 = 0x2006, kRegCoherDestBase7 = 0x200d,
  kRegScreenScissorTL = 0x200e, kRegScreenScissorBR = 0x200f,
  kRegWindowOffset = 0x2080, kRegWindowScissorTL = 0x2081, kRegWindowScissorBR = 0x2082,
  kRegModeControl = 0x2208,
  kRegCopyControl = 0x2318, kRegCopyDestBase = 0x2319, kRegCopyDestPitch = 0x231a,
  kRegCopyDestInfo = 0x231b, kRegCopyDestPixelOffset = 0x231c
};

/* Context and CP registers the tests write and that hold no memory address. */
static const uint16_t kPlainRegisters[] = {
  kRegWaitUntil, kRegCoherSizeHost, kRegCoherBaseHost, kRegCoherStatusHost, kRegInstStoreManagement,
  kRegSurfaceInfo, kRegColorInfo, kRegDepthInfo,
  0x2100, 0x2101, 0x2102,                 /* VGT_MAX_VTX_INDX, VGT_MIN_VTX_INDX, VGT_INDX_OFFSET */
  0x2104,                                 /* RB_COLOR_MASK */
  0x210c, 0x210d, 0x210e,                 /* RB_STENCILREFMASK_BF, RB_STENCILREFMASK, RB_ALPHA_REF */
  0x210f, 0x2110, 0x2111, 0x2112, 0x2113, 0x2114,   /* PA_CL_VPORT_X/Y/Z SCALE and OFFSET */
  0x2180, 0x2181, 0x2182,                 /* SQ_PROGRAM_CNTL, SQ_CONTEXT_MISC, SQ_INTERPOLATOR_CNTL */
  0x2200, 0x2201, 0x2202, 0x2203,         /* RB_DEPTHCONTROL, RB_BLEND_CONTROL, RB_COLORCONTROL, HiZ */
  0x2204, 0x2205, 0x2206,                 /* PA_CL_CLIP_CNTL, PA_SU_SC_MODE_CNTL, PA_CL_VTE_CNTL */
  0x2301, 0x2302,                         /* PA_SC_AA_CONFIG, PA_SU_VTX_CNTL */
  0x2303, 0x2304, 0x2305, 0x2306,         /* PA_CL_GB_* clip and discard adjust */
  0x2307, 0x2308,                         /* SQ_VS_CONST, SQ_PS_CONST */
  0x2312, 0x2316,                         /* PA_SC_AA_MASK, VGT_VERTEX_REUSE_BLOCK_CNTL */
  kRegCopyControl, 0x231d, 0x231e, 0x231f /* RB_COPY_CONTROL, RB_DEPTH_CLEAR, RB_COLOR_CLEAR(_LO) */
};

typedef struct {
  const XenosCheckContext *context;
  XenosCheckResult *result;
  uint32_t mode;
  uint32_t destBase, destPitch, destInfo;
  int destSet;
  uint32_t windowBR, screenBR;
  uint32_t fetch[kXenosCheckFetchWords];
  uint32_t dirty;                         /* one bit per fetch constant (32) */
} CheckState;

static uint32_t mulsat(uint32_t a, uint32_t b) {
  if (a == 0 || b == 0) {
    return 0;
  }
  return b > 0xFFFFFFFFU / a ? 0xFFFFFFFFU : a * b;
}

static uint32_t align32(uint32_t value) {
  return value > 0xFFFFFFE0U ? 0xFFFFFFFFU : (value + 31) & ~31U;
}

/* 1 if [address, address + bytes) lies inside one of the caller's regions; marks it used. */
static int inRegions(CheckState *state, uint32_t address, uint32_t bytes) {
  const XenosCheckContext *context = state->context;
  for (uint32_t i = 0; i < context->regionCount; i++) {
    const XenosCheckRegion *region = &context->regions[i];
    if (address < region->base) {
      continue;
    }
    uint32_t offset = address - region->base;
    if (offset < region->size && bytes <= region->size - offset) {
      if (context->used != 0) {
        context->used[i] = 1;
      }
      return 1;
    }
  }
  return 0;
}

static uint32_t fail(CheckState *state, uint32_t reason, uint32_t detail) {
  state->result->reason = reason;
  state->result->detail = detail;
  return reason;
}

/* Bytes per pixel of a resolve (RB_COPY_DEST_INFO) colour format; 16 when unknown. */
static uint32_t resolveBytesPerPixel(uint32_t format) {
  switch (format) {
    case 0: case 1: case 2: case 4: case 7: return 2;   /* 4444, 1555, 565, 8_8, 16_FLOAT */
    case 3: case 13: return 1;                          /* 8, 2_3_3 */
    case 5: case 6: case 8: case 10: case 14: return 4; /* 8888, S8888, 16_16F, 32F, 8_8_8 */
    case 9: case 11: return 8;                          /* 16_16_16_16F, 32_32F */
    default: return 16;
  }
}

/* Bytes per texel of a texture format (a2xx_sq_surfaceformat); 16 when unknown. */
static uint32_t textureBytesPerTexel(uint32_t format) {
  switch (format) {
    case 0: case 1: case 2: case 8: case 9:                  /* 1-bit formats counted as bytes */
    case 18: case 19: case 20: case 49: case 58: case 59: case 60:   /* block formats, at most 1 */
      return 1;
    case 3: case 4: case 5: case 10: case 11: case 12: case 13: case 15:
    case 24: case 27: case 30:
      return 2;
    case 6: case 7: case 14: case 16: case 17: case 22: case 23: case 25: case 28: case 31:
    case 33: case 36: case 39: case 40:
      return 4;
    case 26: case 29: case 32: case 34: case 37:
      return 8;
    case 35: case 38: case 57:
      return 16;
    default:
      return 16;
  }
}

static uint32_t checkResolve(CheckState *state) {
  if (!state->destSet) {
    return fail(state, kXenosCheckResolveTarget, 0);
  }
  uint32_t width = align32(state->destPitch & 0x3FFF);
  uint32_t height = align32((state->destPitch >> 16) & 0x3FFF);
  if ((state->destInfo & 0x8) != 0) {      /* 3D (array) destination */
    return fail(state, kXenosCheckResolveTarget, state->destInfo);
  }
  uint32_t bytes = mulsat(mulsat(width, height), resolveBytesPerPixel((state->destInfo >> 7) & 0x3F));
  /* The scissor bounds what the resolve rectangle can copy. */
  uint32_t right = state->windowBR & 0x7FFF, bottom = (state->windowBR >> 16) & 0x7FFF;
  if ((state->screenBR & 0x7FFF) < right) {
    right = state->screenBR & 0x7FFF;
  }
  if (((state->screenBR >> 16) & 0x7FFF) < bottom) {
    bottom = (state->screenBR >> 16) & 0x7FFF;
  }
  if (right > width || bottom > height) {
    return fail(state, kXenosCheckResolveBounds, (bottom << 16) | right);
  }
  if (bytes == 0 || !inRegions(state, state->destBase, bytes)) {
    return fail(state, kXenosCheckResolveTarget, state->destBase);
  }
  return kXenosCheckOK;
}

static uint32_t textureLevelBytes(uint32_t width, uint32_t height, uint32_t pitch, uint32_t bpp) {
  uint32_t row = align32(width);
  if (pitch > row) {
    row = pitch;
  }
  return mulsat(mulsat(row, align32(height)), bpp);
}

static uint32_t checkTexture(CheckState *state, const uint32_t *t) {
  uint32_t base = t[1] & 0xFFFFF000U;
  uint32_t bpp = textureBytesPerTexel(t[1] & 0x3F);
  uint32_t pitch = ((t[0] >> 22) & 0x1FF) * 32;
  uint32_t dimension = (t[5] >> 9) & 3;
  uint32_t width, height, layers;
  switch (dimension) {
    case 0:  width = (t[2] & 0xFFFFFF) + 1; height = 1; layers = 1; break;
    case 1:  width = (t[2] & 0x1FFF) + 1; height = ((t[2] >> 13) & 0x1FFF) + 1;
             layers = ((t[2] >> 26) & 0x3F) + 1; break;
    case 2:  width = (t[2] & 0x7FF) + 1; height = ((t[2] >> 11) & 0x7FF) + 1;
             layers = (((t[2] >> 22) & 0x3FF) + 4) & ~3U; break;
    default: width = (t[2] & 0x1FFF) + 1; height = ((t[2] >> 13) & 0x1FFF) + 1; layers = 6; break;
  }
  uint32_t bytes = mulsat(textureLevelBytes(width, height, pitch, bpp), layers);
  if (!inRegions(state, base, bytes)) {
    return fail(state, kXenosCheckTextureFetch, base);
  }
  uint32_t mipBase = t[5] & 0xFFFFF000U;
  if (mipBase != 0) {
    /* Every smaller level padded to whole 32 x 32 tiles: an upper bound for any packing. */
    uint32_t mipBytes = 0;
    for (uint32_t level = 1; level < 14; level++) {
      uint32_t w = width >> level, h = height >> level;
      uint32_t levelBytes = mulsat(textureLevelBytes(w ? w : 1, h ? h : 1, pitch >> level, bpp), layers);
      mipBytes = (mipBytes > 0xFFFFFFFFU - levelBytes) ? 0xFFFFFFFFU : mipBytes + levelBytes;
    }
    if (!inRegions(state, mipBase, mipBytes)) {
      return fail(state, kXenosCheckTextureFetch, mipBase);
    }
  }
  return kXenosCheckOK;
}

/* Fetch constants written in this batch, under the type their first word declares. */
static uint32_t checkFetches(CheckState *state) {
  for (uint32_t slot = 0; slot < kXenosCheckFetchWords / 6; slot++) {
    if ((state->dirty & (1U << slot)) == 0) {
      continue;
    }
    const uint32_t *t = &state->fetch[slot * 6];
    if ((t[0] | t[1] | t[2] | t[3] | t[4] | t[5]) == 0) {
      continue;
    }
    if ((t[0] & 3) == 3) {
      for (uint32_t pair = 0; pair < 3; pair++) {
        uint32_t address = t[2 * pair] & ~3U, words = (t[2 * pair + 1] >> 2) & 0xFFFFFF;
        if (words != 0 && !inRegions(state, address, words * 4)) {
          return fail(state, kXenosCheckVertexFetch, address);
        }
      }
    } else {
      uint32_t reason = checkTexture(state, t);
      if (reason != kXenosCheckOK) {
        return reason;
      }
    }
    state->dirty &= ~(1U << slot);
  }
  return kXenosCheckOK;
}

static uint32_t onDraw(CheckState *state) {
  state->result->draws++;
  uint32_t reason = checkFetches(state);
  if (reason != kXenosCheckOK) {
    return reason;
  }
  if (state->mode != kEdramNop && state->mode != kEdramColorDepth && state->mode != kEdramDepthOnly) {
    state->result->resolves++;
    return checkResolve(state);
  }
  return kXenosCheckOK;
}

static uint32_t writeRegister(CheckState *state, uint32_t reg, uint32_t value) {
  switch (reg) {
    case kRegModeControl:         state->mode = value & 7; return kXenosCheckOK;
    case kRegCopyDestBase:        state->destBase = value; state->destSet = 1; return kXenosCheckOK;
    case kRegCopyDestPitch:       state->destPitch = value; return kXenosCheckOK;
    case kRegCopyDestInfo:        state->destInfo = value; return kXenosCheckOK;
    case kRegWindowScissorTL:
    case kRegScreenScissorTL:     return kXenosCheckOK;
    case kRegWindowScissorBR:     state->windowBR = value; return kXenosCheckOK;
    case kRegScreenScissorBR:     state->screenBR = value; return kXenosCheckOK;
    case kRegTcCntlStatus:        /* texture cache: L2_INVALIDATE only (freedreno a2xx) */
      return value == 1 ? kXenosCheckOK : fail(state, kXenosCheckRegisterValue, reg);
    case kRegWindowOffset:
    case kRegCopyDestPixelOffset:
      return value == 0 ? kXenosCheckOK : fail(state, kXenosCheckRegisterValue, reg);
    default:
      break;
  }
  if (reg >= kRegCoherDestBase0 && reg <= kRegCoherDestBase7) {
    return value == 0 ? kXenosCheckOK : fail(state, kXenosCheckRegisterValue, reg);
  }
  for (uint32_t i = 0; i < sizeof(kPlainRegisters) / sizeof(kPlainRegisters[0]); i++) {
    if (kPlainRegisters[i] == reg) {
      return kXenosCheckOK;
    }
  }
  return fail(state, kXenosCheckRegister, reg);
}

uint32_t xenosCheckShader(const uint32_t *words, uint32_t count) {
  if (count == 0 || count % 3 != 0) {
    return kXenosCheckShader;
  }
  uint32_t slots = count / 3, cfEnd = slots;
  for (uint32_t slot = 0; slot < cfEnd; slot++) {
    const uint32_t *w = &words[slot * 3];
    uint32_t lo[2] = { w[0], (w[1] >> 16) | (w[2] << 16) };
    uint32_t hi[2] = { w[1] & 0xFFFF, w[2] >> 16 };
    for (uint32_t half = 0; half < 2; half++) {
      uint32_t opcode = (hi[half] >> 12) & 0xF;
      switch (opcode) {
        case 0: case 15:                                  /* NOP, MARK_VS_FETCH_DONE */
          break;
        case 1: case 2: case 3: case 4: case 5: case 6: case 13: case 14: {   /* exec forms */
          uint32_t address = lo[half] & 0x1FF, instructions = (lo[half] >> 12) & 7;
          if (instructions != 0) {
            if (address <= slot || address + instructions > slots) {
              return kXenosCheckShader;
            }
            if (address < cfEnd) {
              cfEnd = address;
            }
          }
          if (opcode == 2 || opcode == 4 || opcode == 6 || opcode == 14) {
            return slot < cfEnd ? kXenosCheckOK : kXenosCheckShader;   /* *_END */
          }
          break;
        }
        case 12:                                          /* ALLOC */
          if (((hi[half] >> 9) & 3) == 3) {
            return kXenosCheckShader;                     /* SQ_MEMORY: memory export */
          }
          break;
        default:                                          /* loops, calls, returns, jumps */
          return kXenosCheckShader;
      }
    }
  }
  return kXenosCheckShader;                               /* no end before the instructions */
}

static uint32_t setConstant(CheckState *state, const uint32_t *w, uint32_t values) {
  uint32_t type = w[0] >> 16, offset = w[0] & 0xFFFF;
  const uint32_t *v = &w[1];
  switch (type) {
    case 0:
      return offset + values <= kXenosCheckAluWords ? kXenosCheckOK : fail(state, kXenosCheckConstantRange, w[0]);
    case 1:
      if (offset + values > kXenosCheckFetchWords) {
        return fail(state, kXenosCheckConstantRange, w[0]);
      }
      for (uint32_t i = 0; i < values; i++) {
        state->fetch[offset + i] = v[i];
        state->dirty |= 1U << ((offset + i) / 6);
      }
      return kXenosCheckOK;
    case 2:
      return offset + values <= kXenosCheckBoolWords ? kXenosCheckOK : fail(state, kXenosCheckConstantRange, w[0]);
    case 3:
      return offset + values <= kXenosCheckLoopWords ? kXenosCheckOK : fail(state, kXenosCheckConstantRange, w[0]);
    case 4:
      for (uint32_t i = 0; i < values; i++) {
        uint32_t reason = writeRegister(state, 0x2000 + offset + i, v[i]);
        if (reason != kXenosCheckOK) {
          return reason;
        }
      }
      return kXenosCheckOK;
    default:
      return fail(state, kXenosCheckConstantRange, w[0]);
  }
}

/* DRAW_INDX with an index buffer in memory, only as ChatGPT's indexed quad uses it: viz query 0, DMA source,
   16-bit indices, a list of points, lines or triangles, no other initiator bits. The index buffer must
   lie inside the caller's memory; 4 bytes per index are counted, as the unit of the size word is not proven. */
static uint32_t drawIndexed(CheckState *state, const uint32_t *w) {
  uint32_t prim = w[1] & 0x3F, indices = w[1] >> 16, address = w[2], size = w[3] & 0x00FFFFFF;
  if (w[0] != 0 || (w[1] & 0x0000FFC0) != 0 || prim < 1 || prim > 6) {
    return fail(state, kXenosCheckDraw, w[1]);
  }
  if ((w[3] & 0x3F000000) != 0 || indices == 0 || size != indices) {
    return fail(state, kXenosCheckDraw, w[3]);
  }
  if ((address & 1) != 0 || !inRegions(state, address, size * 4)) {
    return fail(state, kXenosCheckIndexBuffer, address);
  }
  return onDraw(state);
}

static uint32_t type3(CheckState *state, uint32_t opcode, const uint32_t *w, uint32_t n) {
  switch (opcode) {
    case kOpNop:
      return kXenosCheckOK;
    case kOpInvalidateState:
      return n == 1 ? kXenosCheckOK : fail(state, kXenosCheckPacketForm, opcode);
    case kOpSetConstant:
      return n >= 2 ? setConstant(state, w, n - 1) : fail(state, kXenosCheckPacketForm, opcode);
    case kOpDrawIndx:
      if (n == 4) {
        return drawIndexed(state, w);
      }
      if (n != 2) {
        return fail(state, kXenosCheckDraw, n);
      }
      if (((w[1] >> 6) & 3) != kSrcSelAutoIndex) {
        return fail(state, kXenosCheckDraw, w[1]);
      }
      return onDraw(state);
    case kOpDrawIndx2: {
      uint32_t source = (w[0] >> 6) & 3;
      if (n < 1 || (source != kSrcSelAutoIndex && source != kSrcSelImmediate)) {
        return fail(state, kXenosCheckDraw, n ? w[0] : 0);
      }
      return onDraw(state);
    }
    case kOpImLoadImmediate:
      if (n < 3 || w[0] > 1 || (w[1] & 0xFFFF) != n - 2) {
        return fail(state, kXenosCheckPacketForm, opcode);
      }
      return xenosCheckShader(&w[2], n - 2) == kXenosCheckOK ? kXenosCheckOK
                                                               : fail(state, kXenosCheckShader, w[0]);
    case kOpEventWrite:
      return (n == 1 && (w[0] == kEventCacheFlush || w[0] == kEventCacheFlushAndInvalidate))
                 ? kXenosCheckOK : fail(state, kXenosCheckPacketForm, opcode);
    case kOpWaitRegMem:
      /* Only libxenos' cache-sync wait: until COHER_STATUS_HOST bit 31 (sync busy) reads 0. Any other
         reference or mask could wait forever and block every client and the desktop (step 1.5). */
      return (n == 5 && w[0] == kWaitFunctionEqual && w[1] == kRegCoherStatusHost && w[2] == 0 &&
              w[3] == kCoherStatusBusy && w[4] <= 0xFFFF)
                 ? kXenosCheckOK : fail(state, kXenosCheckPacketForm, opcode);
    case kOpWaitRegEq:
      /* Only an idle wait: RBBM_STATUS busy bits (a subset of the kernel's own mask) all 0. */
      return (n == 4 && w[0] == kRegRbbmStatus && w[1] == 0 && w[2] != 0 && (w[2] & ~kRbbmIdleMask) == 0 &&
              w[3] <= 0xFFFF)
                 ? kXenosCheckOK : fail(state, kXenosCheckPacketForm, opcode);
    default:
      return fail(state, kXenosCheckOpcode, opcode);
  }
}

uint32_t xenosCheckCommands(const uint32_t *words, uint32_t count, const XenosCheckContext *context,
                            XenosCheckResult *result) {
  CheckState state;
  uint32_t i;
  for (i = 0; i < kXenosCheckFetchWords; i++) {
    state.fetch[i] = 0;                    /* XenosGPU zeroes the fetch constants before each batch */
  }
  state.context = context;
  state.result = result;
  state.mode = kEdramCopy;                 /* what the desktop present leaves */
  state.destBase = state.destPitch = state.destInfo = 0;
  state.destSet = 0;
  state.windowBR = state.screenBR = (context->displayHeight << 16) | context->displayWidth;
  state.dirty = 0;
  result->reason = kXenosCheckOK;
  result->word = result->detail = result->draws = result->resolves = 0;
  for (i = 0; i < context->regionCount && context->used != 0; i++) {
    context->used[i] = 0;
  }
  if (count == 0) {
    return fail(&state, kXenosCheckEmpty, 0);
  }
  if (count > kXenosCheckLimitWords) {
    return fail(&state, kXenosCheckTruncated, count);
  }

  i = 0;
  while (i < count) {
    uint32_t header = words[i], reason = kXenosCheckOK, n;
    result->word = i;
    switch (header >> 30) {
      case 0:                              /* type 0: register writes */
        n = ((header >> 16) & 0x3FFF) + 1;
        if (n > count - i - 1) {
          return fail(&state, kXenosCheckTruncated, header);
        }
        for (uint32_t k = 0; k < n && reason == kXenosCheckOK; k++) {
          uint32_t reg = (header & 0x7FFF) + ((header & 0x8000) ? 0 : k);
          reason = writeRegister(&state, reg, words[i + 1 + k]);
        }
        i += 1 + n;
        break;
      case 2:                              /* type 2: filler */
        i += 1;
        break;
      case 3:                              /* type 3 */
        if ((header & 0xFF) != 0) {
          return fail(&state, kXenosCheckPacketType, header);
        }
        n = ((header >> 16) & 0x3FFF) + 1;
        if (n > count - i - 1) {
          return fail(&state, kXenosCheckTruncated, header);
        }
        reason = type3(&state, (header >> 8) & 0xFF, &words[i + 1], n);
        i += 1 + n;
        break;
      default:                             /* type 1 */
        return fail(&state, kXenosCheckPacketType, header);
    }
    if (reason != kXenosCheckOK) {
      return reason;
    }
  }
  result->word = count;
  return kXenosCheckOK;
}
