/*
 * xenos_gld_state.h
 * XenosGLD: what Apple's GLRendererFloat is given for one drawing (GPU plan step 4.3, g1a): the layout of a vertex, of
 * GLEngine's state and of its texture container, measured on the Xbox (docs/gpu-tiger-gl-stack.md, "What a drawing looks
 * like to a GLD"). Read through bytes, big endian, so that a recording can be read on a little endian computer.
 * Portable C99; the values were measured with Tiger 10.4.11 only.
 */
#ifndef xenos_gld_state_h
#define xenos_gld_state_h
#include <stdint.h>

/* A vertex (256 bytes): window position (y from the bottom), colour and the texture coordinates of unit 0. */
enum { XGS_VERTEX_BYTES = 256, XGS_V_WINDOW = 0x00, XGS_V_COLOR = 0x30, XGS_V_TEX0 = 0x80 };
/* The renderer's context. */
enum { XGS_C_TEXTURE0 = 0x00, XGS_C_TEXTURE1 = 0x04, XGS_C_STATE = 0xd8 };
/* GLEngine's state (0x8000 bytes are known to be readable). */
enum {
  XGS_S_SCISSOR_X = 0x3180, XGS_S_SCISSOR_Y = 0x3184, XGS_S_SCISSOR_W = 0x3188, XGS_S_SCISSOR_H = 0x318c, XGS_S_SCISSOR_ON = 0x3190,
  XGS_S_BLEND_ON = 0x2d84, XGS_S_BLEND_SRC_RGB = 0x2d68, XGS_S_BLEND_DST_RGB = 0x2d6a, XGS_S_BLEND_SRC_A = 0x2d6c, XGS_S_BLEND_DST_A = 0x2d6e,
  XGS_S_COLOR_MASK = 0x2e40, XGS_S_ALPHA_REF = 0x2d60, XGS_S_ALPHA_FUNC = 0x2d64, XGS_S_ALPHA_TEST = 0x2d66,
  XGS_S_DEPTH_TEST = 0x2dc8, XGS_S_STENCIL_TEST = 0x31c3, XGS_S_LOGIC_OP = 0x2e33,
  XGS_S_FOG = 0x2e0a, XGS_S_SHADE = 0x3196, XGS_S_POLYGON_FRONT = 0x3170, XGS_S_POLYGON_BACK = 0x3172,
  XGS_S_UNIT = 0x7c, XGS_S_ENV_ALPHA = 0x31d0, XGS_S_TARGETS = 0x31d4, XGS_S_ENV = 0x31d8, XGS_S_ENV_WORDS = 10,
  XGS_S_CONTAINER = 0x4dfc, XGS_S_CONTAINER_STEP = 0x14
};
enum { XGS_TARGET_RECTANGLE = 4 };
/* GLEngine's texture container. */
enum {
  XGS_T_NAME = 0x04, XGS_T_OBJECT = 0x10, XGS_T_WRAP_S = 0x44, XGS_T_WRAP_T = 0x46, XGS_T_MIN = 0x4a, XGS_T_MAG = 0x4c, XGS_T_INTERNAL = 0x88, XGS_T_REVISION = 0xd4, XGS_T_WIDTH = 0xd8, XGS_T_HEIGHT = 0xda,
  XGS_T_ROW = 0xe0, XGS_T_FORMAT = 0xe4, XGS_T_TYPE = 0xe6, XGS_T_PICTURE = 0xe8, XGS_T_STATE_OFFSET = 0x34
};

typedef struct { float x, y, w, color[4], s, t; } XenosGLDVertex;
typedef struct { uint32_t name, internal, revision, width, height, row, format, type, picture, minFilter, magFilter, wrapS, wrapT; } XenosGLDTexture;
typedef struct {
  uint32_t scissorX, scissorY, scissorW, scissorH, scissorOn;
  uint32_t blendOn, srcRGB, dstRGB, srcA, dstA, colorMask, alphaTest, depthTest, stencilTest, logicOp, fog, shade, polygonFront, polygonBack;
  uint32_t targets[3], env[XGS_S_ENV_WORDS];       /* env: the ten words from 31d8 on of unit 0 */
  uint32_t alphaFunc;
  float alphaRef, envAlpha;
} XenosGLDState;

static inline uint32_t xgs16(const uint8_t *p) { return (uint32_t)p[0] << 8 | p[1]; }
static inline uint32_t xgs32(const uint8_t *p) { return xgs16(p) << 16 | xgs16(p + 2); }

void xenos_gld_read_vertex(const uint8_t *vertex, XenosGLDVertex *out);
void xenos_gld_read_state(const uint8_t *state, XenosGLDState *out);
void xenos_gld_read_texture(const uint8_t *container, XenosGLDTexture *out);
#endif
