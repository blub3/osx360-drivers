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
  XENOS_RESOLVE_FORMAT = (6 << 7) | (1 << 24) | 2,   /* COLORX_S8_8_8_8, 8-in-32 swap */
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
void xenos_texture(XenosCmd *cmd, uint32_t address, uint32_t width, uint32_t height, uint32_t filter);
void xenos_texture_pixel_shader(XenosCmd *cmd, int explicit2D);
void xenos_draw(XenosCmd *cmd, uint32_t prim, uint32_t count);
void xenos_sync_memory(XenosCmd *cmd, uint32_t address, uint32_t bytes, uint32_t actions);
void xenos_flush_resolve(XenosCmd *cmd, uint32_t address);

/* Word index of pixel (x, y) in a resolved 32 x 32, 32-bit tile (XenonCoreGraphics resolveTileWord). */
uint32_t xenos_tile_word(uint32_t x, uint32_t y);

#ifdef __cplusplus
}
#endif

#endif
