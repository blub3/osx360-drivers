/*
 * xenos_cmd.h
 * libxenos, part 1: building Xenos PM4 command buffers in user space (GPU plan steps 1.4 and 2.1).
 *
 * Plain C99 without system headers beyond <stdint.h>, so the same code builds for Tiger (the tests
 * on the Xbox) and on the host (tools/gpu/test-command-check.c runs every test's commands through
 * XenosGPU's address check). The helpers reproduce the packets of XenonCoreGraphics' tests, which
 * ran on hardware; names follow its XenosController functions.
 */

#ifndef xenos_cmd_h
#define xenos_cmd_h

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  uint32_t *words;
  uint32_t count, capacity;
  int overflow;
} XenosCmd;

/* Packet types, opcodes, registers. */
enum {
  XENOS_OP_NOP = 16, XENOS_OP_DRAW_INDX = 34, XENOS_OP_IM_LOAD_IMMEDIATE = 43, XENOS_OP_SET_CONSTANT = 45,
  XENOS_OP_INVALIDATE_STATE = 59, XENOS_OP_WAIT_REG_MEM = 60, XENOS_OP_MEM_WRITE = 61,
  XENOS_OP_INDIRECT_BUFFER = 63, XENOS_OP_EVENT_WRITE = 70, XENOS_OP_WAIT_REG_EQ = 82
};
enum {
  XENOS_REG_WAIT_UNTIL = 0x05c8, XENOS_REG_COHER_SIZE_HOST = 0x0a2f, XENOS_REG_COHER_STATUS_HOST = 0x0a31,
  XENOS_REG_RB_SURFACE_INFO = 0x2000, XENOS_REG_COHER_DEST_BASE_1 = 0x2007,
  XENOS_REG_SCREEN_SCISSOR_TL = 0x200e, XENOS_REG_WINDOW_SCISSOR_TL = 0x2081,
  XENOS_REG_PA_CL_VPORT_XSCALE = 0x210f, XENOS_REG_RB_MODECONTROL = 0x2208,
  XENOS_REG_RB_COPY_CONTROL = 0x2318, XENOS_REG_RB_COLOR_CLEAR = 0x231e
};
enum { XENOS_EDRAM_COLOR_DEPTH = 4, XENOS_EDRAM_COPY = 6 };
enum { XENOS_PRIM_TRILIST = 4, XENOS_PRIM_TRISTRIP = 6, XENOS_PRIM_RECTLIST = 8 };
enum { XENOS_FILTER_POINT = 0, XENOS_FILTER_BILINEAR = 1 };
enum {
  XENOS_RESOLVE_CONVERT = 1 << 20,
  XENOS_RESOLVE_COLOR_CLEAR = 1 << 8,
  XENOS_RESOLVE_SCANOUT_FORMAT = (6 << 7) | (1 << 24), /* COLORX_S8_8_8_8, native scanout */
  XENOS_RESOLVE_FORMAT = XENOS_RESOLVE_SCANOUT_FORMAT | 2, /* 8-in-32 swap for CPU readback */
  XENOS_COHER_VERTEX_CACHE = 1 << 24,
  XENOS_COHER_VERTEX_AND_TEXTURE = (1 << 24) | (1 << 25),
  XENOS_COHER_RESOLVE = (1 << 24) | (1 << 25) | 0x100
};

void xenos_cmd_init(XenosCmd *cmd, uint32_t *words, uint32_t capacity);
void xenos_put(XenosCmd *cmd, uint32_t word);
void xenos_type0(XenosCmd *cmd, uint32_t reg, uint32_t count);          /* header only */
void xenos_type3(XenosCmd *cmd, uint32_t opcode, uint32_t count);       /* header only */
void xenos_reg(XenosCmd *cmd, uint32_t reg, uint32_t value);             /* type 0, one register */
void xenos_const(XenosCmd *cmd, uint32_t reg, uint32_t value);           /* SET_CONSTANT, one register */

uint32_t xenos_float(float value);
uint32_t xenos_draw_initiator(uint32_t prim, uint32_t count);           /* auto index */

void xenos_wait_idle(XenosCmd *cmd);
void xenos_viewport(XenosCmd *cmd, uint32_t width, uint32_t height);
void xenos_scissors(XenosCmd *cmd, uint32_t width, uint32_t height);
void xenos_edram_mode(XenosCmd *cmd, uint32_t mode);
void xenos_surface(XenosCmd *cmd, uint32_t edramPitch, uint32_t tile);
void xenos_resolve_target(XenosCmd *cmd, uint32_t address, uint32_t width, uint32_t height, uint32_t control,
                          uint32_t format);
void xenos_vertices(XenosCmd *cmd, uint32_t positions, uint32_t positionBytes, uint32_t uvs, uint32_t uvBytes);
/* r38 (2026-12-14): the same group with vertex fetch constant 62 (a third stream, e.g. the second texture unit's coordinates). */
void xenos_vertices3(XenosCmd *cmd, uint32_t positions, uint32_t positionBytes, uint32_t uvs, uint32_t uvBytes, uint32_t uvs1,
                     uint32_t uv1Bytes);
void xenos_texture(XenosCmd *cmd, uint32_t address, uint32_t width, uint32_t height, uint32_t filter);
void xenos_texture_pixel_shader(XenosCmd *cmd, int explicit2D);
void xenos_draw(XenosCmd *cmd, uint32_t prim, uint32_t count);
/* 16-bit indices in memory (big-endian halfwords: 8-in-16 swap); the address is even, inside the caller's memory. */
void xenos_draw_indexed(XenosCmd *cmd, uint32_t prim, uint32_t count, uint32_t address);
void xenos_sync_memory(XenosCmd *cmd, uint32_t address, uint32_t bytes, uint32_t actions);
/* How xenos_sync_memory encodes the range (step 1.4 experiment): bytes, 256-byte units, or the
   whole DRAM (base 0, size 512 MiB, as libxenon's Xe_Init). */
enum { XENOS_SYNC_BYTES = 0, XENOS_SYNC_UNITS256 = 1, XENOS_SYNC_ALL = 2 };
extern int xenos_sync_mode;
extern int xenos_sync_status_last;             /* 0: libxenon order (status first) */
extern uint32_t xenos_texture_sync_actions;    /* actions for the tests' vertex and texture sync */
void xenos_flush_resolve(XenosCmd *cmd, uint32_t address);
/* TC_CNTL_STATUS = L2_INVALIDATE: the texture cache invalidate (the COHER sync does not reach it). */
void xenos_invalidate_texture_cache(XenosCmd *cmd);
extern int xenos_texture_cache_invalidate;    /* 1: xenos_sync_memory also invalidates the texture cache */

/* Word index of pixel (x, y) in a resolved 32 x 32, 32-bit tile (XenonCoreGraphics resolveTileWord). */
uint32_t xenos_tile_word(uint32_t x, uint32_t y);

#ifdef __cplusplus
}
#endif

#endif
