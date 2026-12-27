/*
 * xenos_cmd.c
 * libxenos: PM4 command building (see xenos_cmd.h). Packet sequences follow XenonCoreGraphics'
 * XenosController (XenosController.cpp, XenosController_Setup.cpp), which ran on hardware.
 */

#include "xenos_cmd.h"

void xenos_cmd_init(XenosCmd *cmd, uint32_t *words, uint32_t capacity) {
  cmd->words = words;
  cmd->count = 0;
  cmd->capacity = capacity;
  cmd->overflow = 0;
}

void xenos_put(XenosCmd *cmd, uint32_t word) {
  if (cmd->count < cmd->capacity) {
    cmd->words[cmd->count++] = word;
  } else {
    cmd->overflow = 1;
  }
}

void xenos_type0(XenosCmd *cmd, uint32_t reg, uint32_t count) {
  xenos_put(cmd, ((count - 1) << 16) | (reg & 0x7FFF));
}

void xenos_type3(XenosCmd *cmd, uint32_t opcode, uint32_t count) {
  xenos_put(cmd, 0xC0000000U | ((count - 1) << 16) | ((opcode & 0xFF) << 8));
}

void xenos_reg(XenosCmd *cmd, uint32_t reg, uint32_t value) {
  xenos_type0(cmd, reg, 1);
  xenos_put(cmd, value);
}

void xenos_const(XenosCmd *cmd, uint32_t reg, uint32_t value) {
  xenos_type3(cmd, XENOS_OP_SET_CONSTANT, 2);
  xenos_put(cmd, (4 << 16) | (reg - 0x2000));
  xenos_put(cmd, value);
}

uint32_t xenos_float(float value) {
  union { float f; uint32_t u; } bits;
  bits.f = value;
  return bits.u;
}

uint32_t xenos_draw_initiator(uint32_t prim, uint32_t count) {
  /* Auto index, no index size, ignore visibility (XenosGPU drawInitiator). */
  return (count << 16) | prim | (2 << 6) | (1 << 14);
}

void xenos_wait_idle(XenosCmd *cmd) {
  xenos_reg(cmd, XENOS_REG_WAIT_UNTIL, 1 << 17);
}

void xenos_viewport(XenosCmd *cmd, uint32_t width, uint32_t height) {
  float halfWidth = width * 0.5f, halfHeight = height * 0.5f;
  xenos_type3(cmd, XENOS_OP_SET_CONSTANT, 5);
  xenos_put(cmd, (4 << 16) | (XENOS_REG_PA_CL_VPORT_XSCALE - 0x2000));
  xenos_put(cmd, xenos_float(halfWidth));
  xenos_put(cmd, xenos_float(halfWidth));
  xenos_put(cmd, xenos_float(-halfHeight));
  xenos_put(cmd, xenos_float(halfHeight));
}

void xenos_scissors(XenosCmd *cmd, uint32_t width, uint32_t height) {
  xenos_type3(cmd, XENOS_OP_SET_CONSTANT, 3);
  xenos_put(cmd, (4 << 16) | (XENOS_REG_WINDOW_SCISSOR_TL - 0x2000));
  xenos_put(cmd, 0);
  xenos_put(cmd, width | (height << 16));
  xenos_type3(cmd, XENOS_OP_SET_CONSTANT, 3);
  xenos_put(cmd, (4 << 16) | (XENOS_REG_SCREEN_SCISSOR_TL - 0x2000));
  xenos_put(cmd, 0);
  xenos_put(cmd, width | (height << 16));
}

void xenos_edram_mode(XenosCmd *cmd, uint32_t mode) {
  xenos_const(cmd, XENOS_REG_RB_MODECONTROL, mode);
}

void xenos_surface(XenosCmd *cmd, uint32_t edramPitch, uint32_t tile) {
  xenos_type0(cmd, XENOS_REG_RB_SURFACE_INFO, 2);
  xenos_put(cmd, edramPitch);
  xenos_put(cmd, tile);                       /* RB_COLOR_INFO: format 8_8_8_8 (0) in bits 16+, tile */
}

void xenos_resolve_target(XenosCmd *cmd, uint32_t address, uint32_t width, uint32_t height, uint32_t control,
                          uint32_t format) {
  xenos_type3(cmd, XENOS_OP_SET_CONSTANT, 5);
  xenos_put(cmd, (4 << 16) | (XENOS_REG_RB_COPY_CONTROL - 0x2000));
  xenos_put(cmd, control);
  xenos_put(cmd, address);
  xenos_put(cmd, width | (height << 16));
  xenos_put(cmd, format);
}

void xenos_vertices(XenosCmd *cmd, uint32_t positions, uint32_t positionBytes, uint32_t uvs, uint32_t uvBytes) {
  /* The SQ latches all three fetch pairs as one six-word group (XenosController::setGpuVertices). */
  xenos_type3(cmd, XENOS_OP_SET_CONSTANT, 7);
  xenos_put(cmd, (1 << 16) | 0x78);
  xenos_put(cmd, positions | 3);
  xenos_put(cmd, positionBytes | 2);
  xenos_put(cmd, uvs | 3);
  xenos_put(cmd, uvBytes | 2);
  xenos_put(cmd, 0);
  xenos_put(cmd, 0);
}

void xenos_vertices3(XenosCmd *cmd, uint32_t positions, uint32_t positionBytes, uint32_t uvs, uint32_t uvBytes, uint32_t uvs1,
                     uint32_t uv1Bytes) {
  xenos_type3(cmd, XENOS_OP_SET_CONSTANT, 7);
  xenos_put(cmd, (1 << 16) | 0x78);
  xenos_put(cmd, positions | 3);
  xenos_put(cmd, positionBytes | 2);
  xenos_put(cmd, uvs | 3);
  xenos_put(cmd, uvBytes | 2);
  xenos_put(cmd, uvs1 | 3);
  xenos_put(cmd, uv1Bytes | 2);
}

void xenos_texture(XenosCmd *cmd, uint32_t address, uint32_t width, uint32_t height, uint32_t filter) {
  uint32_t pitch = (width + 31) & ~31U;
  xenos_type3(cmd, XENOS_OP_SET_CONSTANT, 7);
  xenos_put(cmd, 0x00010000);
  xenos_put(cmd, ((pitch >> 5) << 22));       /* pitch; wrap in X and Y (0); linear */
  xenos_put(cmd, address | 6);                /* FMT_8_8_8_8 */
  xenos_put(cmd, ((height - 1) << 13) | (width - 1));
  xenos_put(cmd, (1 << 1) | (2 << 4) | (3 << 7) | (0 << 10) |   /* swizzle Y Z W X */
                 (filter << 19) | (filter << 21));
  xenos_put(cmd, 0);
  xenos_put(cmd, 0x00000200);                 /* 2D */
}

void xenos_texture_pixel_shader(XenosCmd *cmd, int explicit2D) {
  /* XenosController::setGpuTexturePixelShader: fetch slot 0 with normalized UVs. */
  xenos_type3(cmd, XENOS_OP_IM_LOAD_IMMEDIATE, 2 + 12);
  xenos_put(cmd, 1);
  xenos_put(cmd, 12);
  xenos_put(cmd, 0x00031002); xenos_put(cmd, 0x00001000); xenos_put(cmd, 0xc4000000);
  xenos_put(cmd, 0x00001003); xenos_put(cmd, 0x00002000); xenos_put(cmd, 0x00000000);
  xenos_put(cmd, 0x10000001); xenos_put(cmd, 0x1ffff688); xenos_put(cmd, explicit2D ? (1U << 14) : 0);
  xenos_put(cmd, 0x140f8000); xenos_put(cmd, 0x00000000); xenos_put(cmd, 0xe2000000);
}

void xenos_draw(XenosCmd *cmd, uint32_t prim, uint32_t count) {
  xenos_type3(cmd, XENOS_OP_DRAW_INDX, 2);
  xenos_put(cmd, 0);
  xenos_put(cmd, xenos_draw_initiator(prim, count));
}

void xenos_draw_indexed(XenosCmd *cmd, uint32_t prim, uint32_t count, uint32_t address) {
  xenos_type3(cmd, XENOS_OP_DRAW_INDX, 4);
  xenos_put(cmd, 0);
  xenos_put(cmd, (count << 16) | prim);           /* source DMA (0), 16-bit indices (0) */
  xenos_put(cmd, address);
  xenos_put(cmd, count | (1U << 30));
}

int xenos_sync_mode = XENOS_SYNC_BYTES;
int xenos_sync_status_last = 0;
int xenos_texture_cache_invalidate = 1;

void xenos_invalidate_texture_cache(XenosCmd *cmd) {
  xenos_reg(cmd, 0x0e00, 1);
}
uint32_t xenos_texture_sync_actions = XENOS_COHER_VERTEX_AND_TEXTURE;

void xenos_sync_memory(XenosCmd *cmd, uint32_t address, uint32_t bytes, uint32_t actions) {
  /* libxenon's Xe_pInvalidateGpuCache_Primitive rounds the range to 8 KiB. Without that, part of a
     reused texture stays in the texture cache (step 1.4 hardware run: the solid triangle sampled the
     previous test's texture). Align the base down too, so the whole range is covered. */
  uint32_t base = address & ~0x1FFFU;
  uint32_t size = (address - base + bytes + 0x1FFF) & ~0x1FFFU;
  if (xenos_sync_mode == XENOS_SYNC_UNITS256) {
    base >>= 8;
    size >>= 8;
  } else if (xenos_sync_mode == XENOS_SYNC_ALL) {
    base = 0;
    size = 0x20000000U;                        /* libxenon Xe_Init: "whole DRAM" */
  }
  /* libxenon order (Xe_pInvalidateGpuCache): status, then size and base, then the wait. */
  if (!xenos_sync_status_last) {
    xenos_reg(cmd, XENOS_REG_COHER_STATUS_HOST, actions);
  }
  xenos_type0(cmd, XENOS_REG_COHER_SIZE_HOST, 2);
  xenos_put(cmd, size);
  xenos_put(cmd, base);
  if (xenos_sync_status_last) {
    xenos_reg(cmd, XENOS_REG_COHER_STATUS_HOST, actions);
  }
  xenos_type3(cmd, XENOS_OP_WAIT_REG_MEM, 5);
  xenos_put(cmd, 3);                          /* equal, register */
  xenos_put(cmd, XENOS_REG_COHER_STATUS_HOST);
  xenos_put(cmd, 0);
  xenos_put(cmd, 1U << 31);                   /* busy */
  xenos_put(cmd, 8);
  if (xenos_texture_cache_invalidate) {
    xenos_invalidate_texture_cache(cmd);
  }
}

void xenos_flush_resolve(XenosCmd *cmd, uint32_t address) {
  /* XenosController::flushQuadResolve */
  xenos_type3(cmd, XENOS_OP_EVENT_WRITE, 1);
  xenos_put(cmd, 6);                          /* CACHE_FLUSH */
  xenos_reg(cmd, XENOS_REG_COHER_DEST_BASE_1, 0);
  xenos_sync_memory(cmd, address, 4096, XENOS_COHER_RESOLVE);
  xenos_wait_idle(cmd);
}

uint32_t xenos_tile_word(uint32_t x, uint32_t y) {
  /* Rows select the bank and flip the high pipe bit at y = 8 and y = 24 (Xenia's Tiled2D). */
  uint32_t pipe = (x >> 3) ^ ((y & 8) >> 2);
  uint32_t rows = (y & 30) << 5;
  uint32_t withinPipe = ((x & 4) << 1) | ((y & 1) << 2) | (x & 3);
  return rows | (pipe << 4) | withinPipe;
}
