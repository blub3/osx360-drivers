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
enum { XGS_VERTEX_BYTES = 256, XGS_V_WINDOW = 0x00, XGS_V_COLOR = 0x30, XGS_V_TEX0 = 0x80, XGS_V_TEX1 = 0x90 };   /* TEX1: g1a */
/* The renderer's context. */
enum { XGS_C_TEXTURE0 = 0x00, XGS_C_TEXTURE1 = 0x04, XGS_C_STATE = 0xd8 };
/* r24 (2026-12-14): where the wrapped renderer's context keeps the GL state pointer, per build: GLRendererFloat +0xd8 (the
   default), GLDriver (the generic renderer, GLDriverXenosAppG) +0x0c (g1a; queue 110 refused every window with +0xd8) */
#ifndef XENOS_GLD_STATE_AT
#define XENOS_GLD_STATE_AT XGS_C_STATE
#endif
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
/* 2D textures (roadmap G-05, the reading part, run g05r 2026-12-04: gl-tex on GLRendererFloat, two recordings, the same analysis;
   docs/gpu-tiger-gl-stack.md, "2D textures"): unit 0's container at 4e00 (the rectangle's at 4dfc; units 1 and 2 at + 0x14 a
   guess), the target word 8; the unit's LOD bias (step 4.3) at 3200. */
enum { XGS_TARGET_2D = 8, XGS_S_CONTAINER_2D = 0x4e00, XGS_S_UNIT_BIAS = 0x3200 };
/* GLEngine's texture container. */
enum {
  XGS_T_NAME = 0x04, XGS_T_OBJECT = 0x10, XGS_T_WRAP_S = 0x44, XGS_T_WRAP_T = 0x46, XGS_T_MIN = 0x4a, XGS_T_MAG = 0x4c, XGS_T_INTERNAL = 0x88, XGS_T_REVISION = 0xd4, XGS_T_WIDTH = 0xd8, XGS_T_HEIGHT = 0xda,
  XGS_T_ROW = 0xe0, XGS_T_FORMAT = 0xe4, XGS_T_TYPE = 0xe6, XGS_T_PICTURE = 0xe8, XGS_T_STATE_OFFSET = 0x34,
  /* run g05r: the border colour (4 floats), LOD limits and bias (floats), base and maximum level (16 bits); level k's record
     (revision, width, height, client storage bit 0 of the word at +8, row in pixels with the alignment's padding, format, type,
     picture) at XGS_T_REVISION + k * XGS_T_LEVEL_STEP, with the offsets above. */
  XGS_T_BORDER = 0x50, XGS_T_MIN_LOD = 0x64, XGS_T_MAX_LOD = 0x68, XGS_T_BIAS = 0x6c, XGS_T_BASE = 0x70, XGS_T_MAX_LEVEL = 0x72,
  XGS_T_CLIENT = 0xdc, XGS_T_LEVEL_STEP = 0x18
};

/* What a rasterizer needs beyond that (roadmap G-03, the reading part, run g03r 2026-12-04: gl-raster on GLRendererFloat, two
   recordings, the same analysis; docs/gpu-tiger-gl-stack.md, "What a rasterizer needs"). Offsets found at one place unless said:
   the stencil words are also at 0x18 further on (31b8 to 31be: the back faces' set, a guess from the order; glStencilFunc sets
   both); the blend equation at 2d80 and 2d82 (RGB and alpha, a guess from the order); the depth range also as doubles at 1830
   and 1838; "culling on" at four places that always agreed, 317a taken (next to front face and cull mode; a guess). */
enum {
  XGS_S_DEPTH_FUNC = 0x2dc4, XGS_S_DEPTH_MASK = 0x2e44, XGS_S_DEPTH_NEAR = 0x1850, XGS_S_DEPTH_FAR = 0x1854,
  XGS_S_FRONT_FACE = 0x3174, XGS_S_CULL_MODE = 0x3176, XGS_S_CULL_ON = 0x317a,
  XGS_S_OFFSET_FACTOR = 0x3168, XGS_S_OFFSET_UNITS = 0x316c, XGS_S_OFFSET_POINT = 0x317b, XGS_S_OFFSET_LINE = 0x317c, XGS_S_OFFSET_FILL = 0x317d,
  XGS_S_STENCIL_FUNC = 0x31a0, XGS_S_STENCIL_FAIL = 0x31a2, XGS_S_STENCIL_DEPTH_FAIL = 0x31a4, XGS_S_STENCIL_PASS = 0x31a6,
  XGS_S_STENCIL_BACK = 0x18, XGS_S_STENCIL_REF = 0x319c, XGS_S_STENCIL_VALUE_MASK = 0x3198, XGS_S_STENCIL_WRITE_MASK = 0x2e38,
  XGS_S_BLEND_EQUATION_RGB = 0x2d80, XGS_S_BLEND_EQUATION_ALPHA = 0x2d82, XGS_S_BLEND_COLOR = 0x2d70,
  XGS_S_LINE_WIDTH = 0x2e20, XGS_S_POINT_SIZE = 0x30bc, XGS_S_DITHER = 0x2ddc,
  XGS_S_CLEAR_COLOR = 0x2da0, XGS_S_CLEAR_DEPTH = 0x2d88, XGS_S_CLEAR_STENCIL = 0x2db4
};

typedef struct { float x, y, w, color[4], s, t; } XenosGLDVertex;
typedef struct { uint32_t name, internal, revision, width, height, row, format, type, picture, minFilter, magFilter, wrapS, wrapT; } XenosGLDTexture;
typedef struct {
  uint32_t scissorX, scissorY, scissorW, scissorH, scissorOn;
  uint32_t blendOn, srcRGB, dstRGB, srcA, dstA, colorMask, alphaTest, depthTest, stencilTest, logicOp, fog, shade, polygonFront, polygonBack;
  uint32_t targets[3], env[XGS_S_ENV_WORDS];       /* env: the ten words from 31d8 on of unit 0 */
  uint32_t env1;                                   /* r38: unit 1's first environment word (31d8 + 0x7c; mode in the high half) */
  uint32_t alphaFunc;
  float alphaRef, envAlpha;
} XenosGLDState;

/* Found in g03r besides: GLEngine culls before a slot is called (no culled triangle reached one, every kept one did); flat
   shading and polygon offset are left to the renderer (the vertices keep their own colours and their z); a vertex's z is its
   window depth, the depth range applied (within 6.4e-7). GL values throughout (functions 0x200 to 0x207, faces 0x404, 0x405,
   0x408, 0x900, 0x901, stencil operations, blend equations 0x8006 to 0x800b). */
typedef struct {
  uint32_t depthFunc, depthMask, frontFace, cullOn, cullMode, offsetFill, offsetLine, offsetPoint;
  uint32_t stencilFunc, stencilRef, stencilValueMask, stencilWriteMask, stencilFail, stencilDepthFail, stencilPass;
  uint32_t backStencilFunc, backStencilFail, backStencilDepthFail, backStencilPass;
  uint32_t equationRGB, equationAlpha, dither, clearStencil;
  float depthNear, depthFar, offsetFactor, offsetUnits, blendColor[4], lineWidth, pointSize, clearColor[4];
  /* gpu-combine (2026-12-27, a proposal): unit 1's environment words 1 to 9 (31d8 + 0x7c + 4 on; word 0 is XenosGLDState's
     env1), for GL_COMBINE on unit 1; the layout of XenosGLDState's env[1] to env[9]. Here and not in XenosGLDState because a
     recording's XenosGLDState must have this tree's size for raster-replay, while fewer words of this struct are taken (the
     part before clearDepth is what a recording holds): recordings made before stay readable, new ones hold the words. */
  uint32_t env1Words[XGS_S_ENV_WORDS - 1];
  double clearDepth;
} XenosGLDRaster;

static inline uint32_t xgs16(const uint8_t *p) { return (uint32_t)p[0] << 8 | p[1]; }
#if defined(__BIG_ENDIAN__)
/* r46t: GLEngine's order is the PowerPC's own: one load (queue 171: the vertex reader 17 samples of 892, byte by byte) */
static inline uint32_t xgs32(const uint8_t *p) { uint32_t v; __builtin_memcpy(&v, p, 4); return v; }
#else
static inline uint32_t xgs32(const uint8_t *p) { return xgs16(p) << 16 | xgs16(p + 2); }
#endif

void xenos_gld_read_vertex(const uint8_t *vertex, XenosGLDVertex *out);
void xenos_gld_read_state(const uint8_t *state, XenosGLDState *out);
void xenos_gld_read_raster(const uint8_t *state, XenosGLDRaster *out);
void xenos_gld_read_texture(const uint8_t *container, XenosGLDTexture *out);
#endif
