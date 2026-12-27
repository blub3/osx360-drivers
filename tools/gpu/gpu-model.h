/*
 * gpu-model.h
 * A small model of the GPU for host tests (GPU plan steps 2.4 and 2.5): executes the command words of a batch on a
 * memory image: viewport, scissor, EDRAM mapped by tiles, depth test, vertex colours, point sampled tiled textures,
 * blending, resolves into tiled pictures in blocks of 8 x 8. It stops at the first thing the hardware would not do.
 */
#ifndef gpu_model_h
#define gpu_model_h

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "xenos_cmd.h"
#include "xenos_edram.h"

enum { kTilePixels = 80 * 16 };
typedef struct {
  uint32_t *memory, gpu, words;      /* one allocation */
  uint32_t regs[0x4000], fetch[192];
  uint32_t (*edram)[kTilePixels];
  uint8_t owner[XENOS_EDRAM_TILES];  /* 0 unused, 1 colour, 2 depth in the current picture */
  const char *error;
  uint32_t draws, textures;          /* textured draws */
  int vertexColor;                   /* the pixel shader is the vertex-colour one */
  int faded;                         /* the pixel shader multiplies the texture by its constant 0 */
  uint32_t alu[2048];
  int squared;                       /* the pixel shader multiplies the texture by itself */
  uint8_t dirty[8192];               /* per 4 KiB page: 2 resolved and not flushed, 1 flushed and not synchronised, 0 clean */
  uint32_t pendingBase, pendingBytes;
  /* C3: a pixel shader other than XenosGPU's 12-word ones, run instruction by instruction (step: its words, a fetch or not, or
     the ALLOC of the colours) */
  int program;
  uint32_t programWords[96], steps, step[32][2];       /* [0] word offset or ~0 for ALLOC, [1] 1 fetch */
  uint32_t fetches;                                    /* texture fetches the program made */
  int exactPositions;  /* c3b: every vertex must land on the 1/16-pixel grid exactly (the hardware truncates, c3b's second run) */
  /* G-04: the vertex shader hands the pixel program the colour as interpolator 0 and (s, t, 1, 1) as interpolator 1 (the model
     does not run vertex shaders; the test says what the one it loads delivers). A triangle list with 32-byte vertices and
     coordinates then goes through the loaded program. */
  int colorAndUV;
  /* S1 (2026-12-14): the stencil bits of the D24S8 depth surface, one byte per EDRAM pixel beside the depth word (the model
     keeps depth as a float word); a test that sets it gives XENOS_EDRAM_TILES * kTilePixels bytes. NULL: stencil is not
     modelled, as before S1 (the band tests' clears write RB_DEPTHCONTROL 0x8777, stencil on, and never read it back) */
  uint8_t *stencil;
  /* G-05: textures as GL samples them (sampleGL): tiled 8888, wrap, mirror or clamp, point or bilinear, at any coordinate; a
     program's fetch uses the fetch constant its instruction names. */
  int glTextures;
  /* r42: clamp mode 4 (Xenia's kClampToHalfway, GL_CLAMP: the coordinate clamped to [0, 1], indices outside the image take
     the border colour) with the border colour of fetch dword 5 bits 0-1: 0 black, as borderBlack (ARGB after the swizzle;
     its alpha is not named by Xenia, a test sets it; 0 by default), 1 white (0xFFFFFFFF) */
  uint32_t borderBlack;
  int drawPending;               /* G-05: a draw since the last wait for idle (with glTextures, texture constants 0 and 1 must not change then) */
  /* r39: the derivatives of interpolators 1 and 2 (u, v) at the pixel, d/dx then d/dy: (u(x+1) - u, v(x+1) - v, u(y+1) - u,
     v(y+1) - v), for a fetch from a mip chain; gradKnown 0 outside a textured pixel. chainFetches counts such fetches. */
  double grad[3][4];
  int gradKnown;
  unsigned chainFetches;
} Model;

static void fail(Model *m, const char *what) {
  if (!m->error) m->error = what;
}

static float asFloat(uint32_t v) {
  float f;
  memcpy(&f, &v, 4);
  return f;
}

static uint32_t *tilePixel(Model *m, uint32_t base, uint32_t pitch, uint32_t x, uint32_t y, int owner) {
  uint32_t tile = base + (y / 16) * (pitch / 80) + x / 80;
  if (tile >= XENOS_EDRAM_TILES) {
    fail(m, "EDRAM tile out of range");
    return NULL;
  }
  if (m->owner[tile] != 0 && m->owner[tile] != owner) fail(m, "colour and depth share an EDRAM tile");
  m->owner[tile] = (uint8_t)owner;
  return &m->edram[tile][(y % 16) * 80 + x % 80];
}

static uint32_t *memoryWord(Model *m, uint32_t address, const char *what) {
  if (address < m->gpu || (address - m->gpu) / 4 >= m->words) {
    fail(m, what);
    return NULL;
  }
  return &m->memory[(address - m->gpu) / 4];
}

/* rw: 1/w of the vertex (G-03 perspective; 1 for every other path). */
typedef struct { double x, y, z, u, v; float color[4]; double rw; double u1, v1; } Vertex;   /* r38: u1, v1 the third stream */

/* r38: the interpolators the program hands over (SQ_PROGRAM_CNTL's VS_EXPORT_COUNT, the count less one) */
static uint32_t interpolatorsOf(const Model *m) { return (m->regs[0x2180] >> 20 & 0xF) + 1; }

/* Vertex pair 60: positions (12 bytes) or position and colour (32 bytes); pair 61: texture coordinates. */
static Vertex vertexAt(Model *m, uint32_t stride, uint32_t index, int uvs) {
  Vertex v = { 0, 0, 0, 0, 0, { 0, 0, 0, 0 }, 1, 0, 0 };
  float p[8] = { 0, 0, 0, 1, 0, 0, 0, 0 };
  uint32_t values = stride == 12 ? 3 : 8, bytes = (m->fetch[121] >> 2 & 0xFFFFFF) * 4, base = m->fetch[120] & ~3U;
  index += m->regs[0x2102];   /* r50d: VGT_INDX_OFFSET added to the auto-generated index [an assumption on Xenos: the r50d row decides] */
  if (index * stride + values * 4 > bytes) {
    fail(m, "vertex fetch outside its buffer");
    return v;
  }
  for (uint32_t i = 0; i < values; i++) {
    uint32_t *w = memoryWord(m, base + index * stride + 4 * i, "vertex fetch outside the memory");
    if (w == NULL) return v;
    p[i] = asFloat(*w);
  }
  if (uvs) {
    uint32_t uvBase = m->fetch[122] & ~3U, uvBytes = (m->fetch[123] >> 2 & 0xFFFFFF) * 4;
    if (index * 8 + 8 > uvBytes) {
      fail(m, "texture coordinates outside their buffer");
      return v;
    }
    for (int i = 0; i < 2; i++) {
      uint32_t *w = memoryWord(m, uvBase + index * 8 + 4 * i, "texture coordinates outside the memory");
      if (w == NULL) return v;
      if (i == 0) v.u = asFloat(*w); else v.v = asFloat(*w);
    }
    if (m->colorAndUV && interpolatorsOf(m) >= 3) {   /* r38: the third stream, vertex fetch constant 62 */
      uint32_t uv1Base = m->fetch[124] & ~3U, uv1Bytes = (m->fetch[125] >> 2 & 0xFFFFFF) * 4;
      if (index * 8 + 8 > uv1Bytes) {
        fail(m, "the third stream outside its buffer");
        return v;
      }
      for (int i = 0; i < 2; i++) {
        uint32_t *w = memoryWord(m, uv1Base + index * 8 + 4 * i, "the third stream outside the memory");
        if (w == NULL) return v;
        if (i == 0) v.u1 = asFloat(*w); else v.v1 = asFloat(*w);
      }
    }
  }
  if (p[3] != 1.0f) {
    /* G-03 perspective (a guess from the register's names in Xenia, not seen on hardware): with PA_CL_VTE_CNTL's VTX_XY_FMT and
       VTX_Z_FMT 0 the GPU divides x, y and z by w; VTX_W0_FMT 1 says w is w, not 1/w. Every path sets 0x40F; w was always 1. */
    if ((m->regs[0x2206] & 0x700) != 0x400) { fail(m, "a vertex with w other than 1 without the division by w"); return v; }
    if (!(p[3] > 0)) { fail(m, "a vertex with w not above 0"); return v; }
    v.rw = 1.0 / p[3];
    p[0] = (float)(p[0] / p[3]);                 /* the division in float, as a GPU would do it [guess: its precision] */
    p[1] = (float)(p[1] / p[3]);
    p[2] = (float)(p[2] / p[3]);
  }
  v.x = (double)asFloat(m->regs[0x2110]) + (double)asFloat(m->regs[0x210f]) * p[0];
  v.y = (double)asFloat(m->regs[0x2112]) + (double)asFloat(m->regs[0x2111]) * p[1];
  if (v.rw != 1) {
    /* Not on the grid after the division: cut down to 1/16 as the hardware does (TRUNCATE), so a position a hair below the
       grid loses 1/16. The GLD puts such vertices 1/64 above the grid for that. */
    v.x = floor(v.x * 16) / 16;
    v.y = floor(v.y * 16) / 16;
    v.z = p[2];
    if (values == 8) for (int i = 0; i < 4; i++) v.color[i] = p[4 + i];
    return v;
  }
  /* The rasterizer works in 1/16 of a pixel. The hardware cuts down to it (PA_SU_VTX_CNTL round mode TRUNCATE) after its own
     float arithmetic, so a position a hair below the grid loses 1/16 (c3b's second run); with exactPositions only positions
     exactly on the grid are accepted (the product of two floats and the sum are exact in double). */
  if (m->exactPositions && (v.x * 16 != floor(v.x * 16) || v.y * 16 != floor(v.y * 16))) {
    if (getenv("XR_DUMP"))                         /* r50f debugging: the vertex and the viewport */
      printf("off grid: index %u x %.9g y %.9g p %.9g %.9g %.9g %.9g vport %08x %08x %08x %08x\n", (unsigned)index, v.x, v.y, p[0], p[1],
             p[2], p[3], m->regs[0x210f], m->regs[0x2110], m->regs[0x2111], m->regs[0x2112]);
    fail(m, "a vertex position off the 1/16-pixel grid");
  }
  v.x = floor(v.x * 16 + 0.5) / 16;
  v.y = floor(v.y * 16 + 0.5) / 16;
  v.z = p[2];
  if (values == 8) for (int i = 0; i < 4; i++) v.color[i] = p[4 + i];
  return v;
}

static uint32_t wide(uint32_t v, uint32_t max) {
  return (v * 255 + max / 2) / max;
}

/* The texel (tx, ty): tiled 8888, or linear 8888, 565 or 1555 with the settings the probe found (step 2.5 part 2): the fetch
   constant's format, byte order and component order. */
static uint32_t texelAt(Model *m, const uint32_t *f, uint32_t tx, uint32_t ty) {
  uint32_t base = f[1] & 0xFFFFF000U, pitch = (f[0] >> 22 & 0x1FF) * 32;
  uint32_t tiled = f[0] >> 31, format = f[1] & 0x3F;
  uint32_t swizzle = f[3] >> 1 & 0xFFF, component[6], value, address;
  if (tiled) address = base + (((ty / 32) * (pitch / 32) + tx / 32) * 1024 + xenos_tile_word(tx % 32, ty % 32)) * 4;
  else address = base + (ty * pitch + tx) * (format == 6 ? 4 : 2);
  uint32_t *w = memoryWord(m, address & ~3U, "texture outside the memory");
  if (w == NULL) return 0;
  uint32_t page = (uint32_t)(w - m->memory) / 1024;
  if (page < sizeof m->dirty && m->dirty[page]) fail(m, "texture read before the resolved memory was flushed and synchronised");
  value = *w;
  component[4] = 0;
  component[5] = 255;
  if (format == 6) {
    for (int i = 0; i < 4; i++) component[i] = value >> (24 - 8 * i) & 0xff;
  } else {
    uint32_t half = address & 2 ? value & 0xffff : value >> 16;
    uint32_t greens = format == 4 ? 63 : 31;
    component[0] = wide(half & 31, 31);
    component[1] = wide(half >> 5 & greens, greens);
    component[2] = format == 4 ? wide(half >> 11, 31) : wide(half >> 10 & 31, 31);
    component[3] = format == 4 ? component[0] : (half >> 15) * 255;
  }
  uint32_t r = component[swizzle & 7], g = component[swizzle >> 3 & 7], b = component[swizzle >> 6 & 7], a = component[swizzle >> 9 & 7];
  return a << 24 | r << 16 | g << 8 | b;
}

static uint32_t clampTexel(double v, uint32_t size) {
  const double f = floor(v);
  return f < 0 ? 0 : f > (double)size - 1 ? size - 1 : (uint32_t)f;
}

/* G-05: GL's texture sampling of a tiled 8888 texture at (x, y) in texels: per axis the clamp field's mode 0 (SQ_TEX_WRAP: GL_REPEAT),
   1 (SQ_TEX_MIRROR: GL_MIRRORED_REPEAT) or 2 (SQ_TEX_CLAMP_LAST_TEXEL: GL_CLAMP_TO_EDGE), point or bilinear filtering by GL's
   rule (GL 2.0 section 3.8.8: the index i of nearest, i0 and i1 of linear, each wrapped; each channel rounded). The modes' values
   are named in published a2xx sources and wrapping at the size, not the pitch, is a guess; mode 0 ran on the hardware only inside
   the texture, mode 1 never; the hardware's bilinear filter has 6-bit weights (c2b), so this is GL's rule, not the hardware's. */
static uint32_t wrapTexel(double i, uint32_t size, uint32_t mode) {
  const double n = size;
  if (mode == 4 && (i < 0 || i > n - 1)) return 0xFFFFFFFFu;    /* r42: the border (sampleGL) */
  if (mode == 2 || mode == 4) return i < 0 ? 0 : i > n - 1 ? size - 1 : (uint32_t)i;
  if (mode == 0) return (uint32_t)(i - n * floor(i / n));
  {
    const double k = i - 2 * n * floor(i / (2 * n)) - n;     /* (i mod 2n) - n */
    return (uint32_t)(n - 1 - (k >= 0 ? k : -(1 + k)));
  }
}

static uint32_t sampleGL(Model *m, const uint32_t *f, double x, double y) {
  const uint32_t pitch = (f[0] >> 22 & 0x1FF) * 32, width = (f[2] & 0x1FFF) + 1, height = (f[2] >> 13 & 0x1FFF) + 1;
  const uint32_t clampX = f[0] >> 10 & 7, clampY = f[0] >> 13 & 7, mag = f[3] >> 19 & 3, min = f[3] >> 21 & 3;
  if (!(f[0] >> 31) || (f[1] & 0x3F) != 6 || (f[1] >> 6 & 3) != 0) { fail(m, "a GL texture that is not tiled 8888"); return 0; }
  const uint32_t border = (f[5] & 3) == 1 ? 0xFFFFFFFFu : m->borderBlack;
  if ((clampX > 2 && clampX != 4) || (clampY > 2 && clampY != 4) || (f[0] & 0x3FF) || (f[0] >> 16 & 0x3F)) { fail(m, "a clamp mode the model does not know"); return 0; }
  if (mag != min || mag > 1) { fail(m, "a filter the model does not know"); return 0; }
  if (f[3] & ~(0xFFFu << 1 | 3u << 19 | 3u << 21) || f[4] || (f[5] & ~3u) != 0x200 || (f[5] & 3) > 1) { fail(m, "texture settings the model does not know"); return 0; }
  if (pitch < width) { fail(m, "texture pitch smaller than its width"); return 0; }
  /* r42: GL_CLAMP (mode 4) clamps the coordinate to [0, size] first; nearest at the far end takes the last texel (GL 2.1 3.23) */
  if (clampX == 4) x = x < 0 ? 0 : x > width ? width : x;
  if (clampY == 4) y = y < 0 ? 0 : y > height ? height : y;
  if (!mag) {
    const double nx = clampX == 4 && x >= width ? width - 1 : floor(x), ny = clampY == 4 && y >= height ? height - 1 : floor(y);
    return texelAt(m, f, wrapTexel(nx, width, clampX), wrapTexel(ny, height, clampY));
  }
  {
    const double a = x - 0.5 - floor(x - 0.5), b = y - 0.5 - floor(y - 0.5);
    const uint32_t i0 = wrapTexel(floor(x - 0.5), width, clampX), i1 = wrapTexel(floor(x - 0.5) + 1, width, clampX);
    const uint32_t j0 = wrapTexel(floor(y - 0.5), height, clampY), j1 = wrapTexel(floor(y - 0.5) + 1, height, clampY);
#define XM_AT(i, j) ((i) == 0xFFFFFFFFu || (j) == 0xFFFFFFFFu ? border : texelAt(m, f, i, j))
    const uint32_t c00 = XM_AT(i0, j0), c10 = XM_AT(i1, j0), c01 = XM_AT(i0, j1), c11 = XM_AT(i1, j1);
#undef XM_AT
    uint32_t out = 0;
    for (unsigned shift = 0; shift < 32; shift += 8) {
      const double c = (1 - a) * (1 - b) * (c00 >> shift & 255) + a * (1 - b) * (c10 >> shift & 255) + (1 - a) * b * (c01 >> shift & 255) + a * b * (c11 >> shift & 255);
      out |= (uint32_t)floor(c + 0.5) << shift;
    }
    return out;
  }
}

/* r39: a fetch from the GPU's mip chain (xenos_texture_fetch_chain's words; Xenia's layout, packed_mips 0): the level and the
   filter per pixel from the coordinates' derivatives by GL's rule (GL 2.0 3.8.8: rho the larger length of the scaled derivative
   in x and in y, lambda = log2(rho) + the fetch constant's bias; magnification at lambda <= 0; a level by ceil(lambda + 0.5) - 1
   past 0.5, at most the top). The hardware's own lambda and rounding are guesses: this is GL's rule, not the hardware's. */
static uint32_t sampleChain(Model *m, const uint32_t *f, double u, double v, const double *g) {
  const uint32_t width = (f[2] & 0x1FFF) + 1, height = (f[2] >> 13 & 0x1FFF) + 1, top = f[4] >> 6 & 15;
  const uint32_t mag = f[3] >> 19 & 3, min = f[3] >> 21 & 3, mipFilter = f[3] >> 23 & 3, mip = f[5] & 0xFFFFF000u;
  int32_t bias = (int32_t)(f[4] >> 12 & 0x3FF);
  uint32_t level = 0, filter, g6[6];
  double lambda, rho;
  if (bias & 0x200) bias -= 0x400;
  if (g == NULL) { fail(m, "a mip chain fetch without the coordinates' derivatives"); return 0; }
  if ((f[4] & ~(15u << 6 | 0x3FFu << 12)) || (f[4] >> 2 & 15) || (f[5] & 0xFFC) != 0x200 || mipFilter != 0 || mag > 1 || min > 1) {
    fail(m, "mip chain settings the model does not know"); return 0;
  }
  if ((width & (width - 1)) || (height & (height - 1)) || mip == 0) { fail(m, "a mip chain the model does not know"); return 0; }
  rho = fmax(sqrt(g[0] * width * g[0] * width + g[1] * height * g[1] * height), sqrt(g[2] * width * g[2] * width + g[3] * height * g[3] * height));
  lambda = (rho > 0 ? log2(rho) : -1e30) + bias / 32.0;
  if (lambda <= 0) filter = mag;
  else {
    filter = min;
    if (lambda > 0.5) level = (uint32_t)fmin(ceil(lambda + 0.5) - 1, (double)top);
  }
  memcpy(g6, f, sizeof g6);
  if (level > 0) {
    const uint32_t w = width >> level ? width >> level : 1, h = height >> level ? height >> level : 1;
    uint32_t offset = 0;
    for (uint32_t i = 1; i < level; i++) {
      const uint32_t wi = width >> i ? width >> i : 1, hi = height >> i ? height >> i : 1;
      offset += (((wi + 31) & ~31u) * ((hi + 31) & ~31u) * 4 + 4095) & ~4095u;
    }
    g6[0] = (f[0] & ~(0x1FFu << 22)) | (((w + 31) & ~31u) >> 5) << 22;
    g6[1] = ((mip + offset) & 0xFFFFF000u) | (f[1] & 0xFFF);
    g6[2] = (h - 1) << 13 | (w - 1);
  }
  g6[3] = (f[3] & ~(0x3Fu << 19)) | filter << 19 | filter << 21;
  g6[4] = 0;
  g6[5] = 0x200 | (f[5] & 3);                                   /* r42: the border colour */
  m->chainFetches++;
  return sampleGL(m, g6, u * ((g6[2] & 0x1FFF) + 1), v * ((g6[2] >> 13 & 0x1FFF) + 1));
}

/* The texel at (u, v). Without clamping or filtering: point sampled, and a sample must lie well inside a texel of the texture.
   C2: clamp mode 2 (to the last texel) in x and y, with point (0) or bilinear (1) filtering for both magnification and
   minification, by GL's rule (u - 1/2, the four texels around it, each channel rounded); how the hardware does it is c2b's. */
static uint32_t sampleTexture(Model *m, const uint32_t *f, double u, double v, const double *g) {
  uint32_t pitch = (f[0] >> 22 & 0x1FF) * 32, width = (f[2] & 0x1FFF) + 1;
  uint32_t height = (f[2] >> 13 & 0x1FFF) + 1, tiled = f[0] >> 31, format = f[1] & 0x3F;
  uint32_t endian = f[1] >> 6 & 3, clampX = f[0] >> 10 & 7, clampY = f[0] >> 13 & 7;
  uint32_t mag = f[3] >> 19 & 3, min = f[3] >> 21 & 3;
  double x = u * width, y = v * height;
  if (m->glTextures) return (f[4] || (f[5] & ~3u) != 0x200) ? sampleChain(m, f, u, v, g) : sampleGL(m, f, x, y);
  if (format != 6 && format != 4 && format != 3) fail(m, "texture format the model does not know");
  if (format == 6 && endian != 0) fail(m, "8888 with a byte order other than 0");
  if (format != 6 && endian != 1) fail(m, "a 16-bit format with a byte order other than 1");
  if (tiled && format != 6) fail(m, "a tiled 16-bit texture");
  if (!tiled && pitch * (format == 6 ? 4 : 2) % 256) fail(m, "a linear row that is not a multiple of 256 bytes");
  if (pitch < width) fail(m, "texture pitch smaller than its width");
  if (f[3] & ~(0xFFFu << 1 | 3u << 19 | 3u << 21)) fail(m, "texture settings the model does not know");
  if (clampX || clampY) {
    if (clampX != 2 || clampY != 2 || mag != min || mag > 1) { fail(m, "a clamping or filter the model does not know"); return 0; }
    if (!mag) return texelAt(m, f, clampTexel(x, width), clampTexel(y, height));
    {
      const double a = x - 0.5 - floor(x - 0.5), b = y - 0.5 - floor(y - 0.5);
      const uint32_t i0 = clampTexel(x - 0.5, width), i1 = clampTexel(floor(x - 0.5) + 1, width);
      const uint32_t j0 = clampTexel(y - 0.5, height), j1 = clampTexel(floor(y - 0.5) + 1, height);
      const uint32_t c00 = texelAt(m, f, i0, j0), c10 = texelAt(m, f, i1, j0), c01 = texelAt(m, f, i0, j1), c11 = texelAt(m, f, i1, j1);
      uint32_t out = 0;
      for (unsigned shift = 0; shift < 32; shift += 8) {
        const double c = (1 - a) * (1 - b) * (c00 >> shift & 255) + a * (1 - b) * (c10 >> shift & 255) + (1 - a) * b * (c01 >> shift & 255) + a * b * (c11 >> shift & 255);
        out |= (uint32_t)floor(c + 0.5) << shift;
      }
      return out;
    }
  }
  if (mag || min) fail(m, "filtering without clamping");
  if (x < 0 || y < 0 || x >= width || y >= height) {
    fail(m, "sample outside the texture");
    return 0;
  }
  if (fabs(x - floor(x) - 0.5) > 0.45 || fabs(y - floor(y) - 0.5) > 0.45) fail(m, "sample near a texel edge");
  return texelAt(m, f, (uint32_t)x, (uint32_t)y);
}

/* C3: reads a pixel shader's control flow (exec clauses, ALLOC of the colours, NOP, ending in EXEC_END) into steps; anything
   else fails. Field layout as published for Xenos / Adreno 2xx, decoded here without the encoder in xenos_shader.c. */
static void loadProgram(Model *m, const uint32_t *w, uint32_t count) {
  uint32_t slots = count / 3, slot, half, end = 0;
  m->program = 1;
  m->steps = 0;
  if (count % 3 || count > sizeof m->programWords / 4) { fail(m, "a pixel shader the model does not know"); return; }
  memcpy(m->programWords, w, count * 4);
  for (slot = 0; slot < slots && !end; slot++)
    for (half = 0; half < 2 && !end; half++) {
      const uint32_t *x = &w[slot * 3];
      const uint32_t lo = half ? (x[1] >> 16 | x[2] << 16) : x[0], hi = half ? x[2] >> 16 : x[1] & 0xFFFF, op = hi >> 12;
      if (op == 0 && lo == 0 && hi == 0) continue;
      if (op == 12) {
        if (lo != 0 || (hi & 0x0FFF) != 2u << 9) { fail(m, "an ALLOC the model does not know"); return; }
        m->step[m->steps][0] = ~0u; m->step[m->steps++][1] = 0;
        continue;
      }
      if ((op != 1 && op != 2) || (hi & 0x0FFF) || (lo >> 28)) { fail(m, "control flow the model does not know"); return; }
      {
        const uint32_t address = lo & 0xFFF, n = lo >> 12 & 7, sequence = lo >> 16 & 0xFFF;
        if (address + n > slots || n == 0 || n > 6 || m->steps + n > 32) { fail(m, "an exec clause outside the shader"); return; }
        for (uint32_t i = 0; i < n; i++) {
          m->step[m->steps][0] = (address + i) * 3;
          m->step[m->steps++][1] = sequence >> (2 * i) & 1;
        }
      }
      end = op == 2;
    }
  if (!end) fail(m, "a pixel shader without an end");
}

/* One ALU operand: register or constant (from SQ_PS_CONST's base), swizzled (each component an offset from itself), negated. */
static void aluOperand(Model *m, float r[][4], uint32_t sel, uint32_t reg, uint32_t swizzle, uint32_t negate, float out[4]) {
  const uint32_t base = m->regs[0x2308] & 0x1FF, registers = (m->regs[0x2180] >> 8 & 0x3F) + 1;
  float v[4];
  if (sel) {
    if (reg >= registers) { fail(m, "the shader reads a register SQ_PROGRAM_CNTL does not give it"); return; }
    memcpy(v, r[reg], sizeof v);
  } else {
    if ((m->regs[0x2308] >> 12 & 0x1FF) == 0 || base + reg >= 512) { fail(m, "no pixel shader constants"); return; }
    for (int i = 0; i < 4; i++) v[i] = asFloat(m->alu[(base + reg) * 4 + i]);
  }
  for (int i = 0; i < 4; i++) {
    out[i] = v[(i + (swizzle >> (2 * i) & 3)) & 3];
    if (negate) out[i] = -out[i];
  }
}

static float modelProduct(float a, float b) {
  volatile float p = a * b;
  return p;
}

static uint32_t sampleTexture(Model *m, const uint32_t *f, double u, double v, const double *g);

/* C3: runs the program for one pixel with r0 = (u, v, 1, 1); returns the colour export (red, green, blue, alpha, 0 to 1).
   G-04: with colorAndUV, r0 is the interpolated colour and r1 (u, v, 1, 1). */
static int runProgram(Model *m, double u, double v, double u1, double v1, const double *vertexColor, float colour[4]) {
  float r[64][4];
  int allocated = 0, exported = 0;
  uint64_t written = 0;                  /* r39: registers written by the program (their derivatives not known) */
  const uint32_t registers = (m->regs[0x2180] >> 8 & 0x3F) + 1;
  for (int i = 0; i < 64; i++) for (int k = 0; k < 4; k++) r[i][k] = NAN;    /* read before written: NaN reaches the colour */
  if (m->colorAndUV) {
    if (registers < 2 || vertexColor == NULL) { fail(m, "interpolators the program has no registers for"); return 0; }
    for (int k = 0; k < 4; k++) r[0][k] = (float)vertexColor[k];
    r[1][0] = (float)u; r[1][1] = (float)v; r[1][2] = 1; r[1][3] = 1;
    if (interpolatorsOf(m) >= 3) {                       /* r38: the third interpolator in r2 */
      if (registers < 3 || interpolatorsOf(m) > 3) { fail(m, "interpolators the program has no registers for"); return 0; }
      r[2][0] = (float)u1; r[2][1] = (float)v1; r[2][2] = 1; r[2][3] = 1;
    }
  } else {
    r[0][0] = (float)u; r[0][1] = (float)v; r[0][2] = 1; r[0][3] = 1;
  }
  for (uint32_t n = 0; n < m->steps && !m->error; n++) {
    if (m->step[n][0] == ~0u) { allocated = 1; continue; }     /* (checked before the marker is used as an index) */
    const uint32_t *w = &m->programWords[m->step[n][0]];
    if (m->step[n][1]) {                                 /* texture fetch: point sampled at a texel centre */
      const uint32_t src = w[0] >> 5 & 0x3F, dst = w[0] >> 12 & 0x3F, swizzle = w[0] >> 26;
      const uint32_t width = (m->fetch[2] & 0x1FFF) + 1, height = (m->fetch[2] >> 13 & 0x1FFF) + 1;
      const uint32_t slotMask = m->glTextures ? 0 : 0x1Fu << 20;     /* G-05: the fetch constant from the instruction */
      if ((w[0] & 0x1F) != 1 || (w[0] & (1u << 11 | 1u << 18 | 1u << 19 | slotMask | 1u << 25)) || w[1] != 0x1FFFF688u || w[2] != 1u << 14) {
        fail(m, "a texture fetch the model does not know"); return 0;
      }
      if (src >= registers || dst >= registers) { fail(m, "a fetch with a register SQ_PROGRAM_CNTL does not give it"); return 0; }
      if (m->glTextures) {
        const double *g = m->gradKnown && (src == 1 || src == 2) && !(written >> src & 1) && (swizzle & 15) == (0 | 1 << 2) && m->colorAndUV
                          ? m->grad[src] : NULL;
        const uint32_t texel = sampleTexture(m, m->fetch + 6 * (w[0] >> 20 & 0x1F), r[src][swizzle & 3], r[src][swizzle >> 2 & 3], g);
        written |= 1ull << dst;
        r[dst][0] = (float)(texel >> 16 & 255) / 255.0f; r[dst][1] = (float)(texel >> 8 & 255) / 255.0f;
        r[dst][2] = (float)(texel & 255) / 255.0f; r[dst][3] = (float)(texel >> 24) / 255.0f;
        m->fetches++;
        continue;
      }
      if ((m->fetch[3] >> 19 & 3) || (m->fetch[3] >> 21 & 3) || (m->fetch[0] >> 10 & 7) != 2 || (m->fetch[0] >> 13 & 7) != 2) {
        fail(m, "the filter shader needs a point sampled, clamped texture"); return 0;
      }
      {
        const double x = (double)r[src][swizzle & 3] * width, y = (double)r[src][swizzle >> 2 & 3] * height;
        if (!(fabs(x - floor(x) - 0.5) < 0.25 && fabs(y - floor(y) - 0.5) < 0.25)) { fail(m, "a filter fetch away from a texel centre"); return 0; }
        const uint32_t texel = sampleTexture(m, m->fetch, x / width, y / height, NULL);
        r[dst][0] = (float)(texel >> 16 & 255) / 255.0f; r[dst][1] = (float)(texel >> 8 & 255) / 255.0f;
        r[dst][2] = (float)(texel & 255) / 255.0f; r[dst][3] = (float)(texel >> 24) / 255.0f;
      }
      m->fetches++;
      continue;
    }
    {                                                    /* vector ALU operation, the scalar half writing nothing */
      const uint32_t dest = w[0] & 0x3F, exportData = w[0] >> 15 & 1, mask = w[0] >> 16 & 0xF, op = w[2] >> 24 & 0x1F;
      float a[4], b[4], c[4], out[4];
      if ((w[0] & (1u << 6 | 1u << 7 | 1u << 14 | 0xFu << 20 | 3u << 24)) || (w[1] >> 27)) { fail(m, "an ALU instruction the model does not know"); return 0; }
      aluOperand(m, r, w[2] >> 31, w[2] >> 16 & 0xFF, w[1] >> 16 & 0xFF, w[1] >> 26 & 1, a);
      aluOperand(m, r, w[2] >> 30 & 1, w[2] >> 8 & 0xFF, w[1] >> 8 & 0xFF, w[1] >> 25 & 1, b);
      aluOperand(m, r, w[2] >> 29 & 1, w[2] & 0xFF, w[1] & 0xFF, w[1] >> 24 & 1, c);
      for (int i = 0; i < 4; i++) {
        if (op == 0) out[i] = a[i] + b[i];
        else if (op == 1) out[i] = modelProduct(a[i], b[i]);
        else if (op == 2) out[i] = a[i] >= b[i] ? a[i] : b[i];
        else if (op == 8) out[i] = a[i] - floorf(a[i]);
        else if (op == 11) out[i] = modelProduct(a[i], b[i]) + c[i];
        else { fail(m, "an ALU operation the model does not know"); return 0; }
      }
      if (exportData) {
        if (dest != 0 || mask != 0xF || !allocated) { fail(m, "an export the model does not know"); return 0; }
        memcpy(colour, out, sizeof out);
        exported = 1;
      } else {
        if (dest >= registers) { fail(m, "the shader writes a register SQ_PROGRAM_CNTL does not give it"); return 0; }
        for (int i = 0; i < 4; i++) if (mask >> i & 1) r[dest][i] = out[i];
        if (mask) written |= 1ull << dest;
      }
    }
  }
  if (!exported) fail(m, "the shader exported no colour");
  for (int i = 0; i < 4 && exported; i++) if (colour[i] != colour[i]) fail(m, "the shader's colour is not a number");
  return !m->error;
}

/* C3: the program's colour (0 to 1, unrounded) blended as the faded source is: one rounding at the end. */
static uint32_t programPixel(Model *m, const float colour[4], uint32_t destination, int replace) {
  uint32_t result = 0;
  if (!replace && m->regs[0x2201] != 0x07010701) fail(m, "a blending the model does not know with the filter shader");
  for (unsigned shift = 0, i = 2; shift < 32; shift += 8, i--) {
    const double s = (double)colour[shift == 24 ? 3 : i] * 255, d = (destination >> shift) & 0xff;
    const double value = replace ? s : s + (255 - (double)colour[3] * 255) * d / 255;
    result |= (uint32_t)(fmax(fmin(value, 255), 0) + 0.5) << shift;
  }
  return result;
}

/* A faded source keeps its fraction until the blending is done: pixel times constant, channel values 0 to 255 as doubles. */
static uint32_t fadedPixel(Model *m, uint32_t source, uint32_t destination, int replace) {
  uint32_t base = m->regs[0x2308] & 0x1FF, control = m->regs[0x2201], result = 0;
  double c[4], alpha;
  if ((m->regs[0x2308] >> 12 & 0x1FF) == 0 || base * 4 + 4 > 2048) fail(m, "no pixel shader constants");
  if (!replace && control != 0x07010701) fail(m, "a blending the model does not know with a faded source");
  if (m->error) return 0;
  for (int i = 0; i < 4; i++) c[i] = asFloat(m->alu[base * 4 + i]);
  alpha = (source >> 24) * c[3];
  for (unsigned shift = 0, i = 2; shift < 32; shift += 8, i--) {
    double s = ((source >> shift) & 0xff) * c[shift == 24 ? 3 : i], d = (destination >> shift) & 0xff;
    double value = replace ? s : s + (255 - alpha) * d / 255;
    result |= (uint32_t)(fmin(value, 255) + 0.5) << shift;
  }
  return result;
}

static uint32_t blendChannel(uint32_t s, uint32_t d, uint32_t alpha, uint32_t srcFactor, uint32_t dstFactor) {
  uint32_t a = srcFactor == 1 ? s : srcFactor == 6 ? s * alpha : 0, b = dstFactor == 0 ? 0 : dstFactor == 7 ? d * (255 - alpha) : d * 255;
  uint32_t result = srcFactor == 1 ? s + (b + 127) / 255 : (a + b + 127) / 255;
  return result > 255 ? 255 : result;
}

static uint32_t blendPixel(Model *m, uint32_t source, uint32_t destination) {
  uint32_t control = m->regs[0x2201], alpha = source >> 24, result = 0;
  uint32_t cs = control & 31, cd = control >> 8 & 31, as = control >> 16 & 31, ad = control >> 24 & 31;
  for (unsigned shift = 0; shift < 32; shift += 8) {
    uint32_t s = (source >> shift) & 0xff, d = (destination >> shift) & 0xff;
    result |= blendChannel(s, d, alpha, shift == 24 ? as : cs, shift == 24 ? ad : cd) << shift;
  }
  return result;
}

/* S1: a stencil operation (XENOS_STENCIL_* order: keep, zero, replace, incr clamp, decr clamp, invert, incr wrap, decr wrap)
   on the stored byte, through the write mask. */
static void stencilApply(uint8_t *stored, uint32_t op, uint32_t ref, uint32_t writeMask) {
  const uint32_t old = *stored;
  uint32_t next = old;
  switch (op) {
    case 1: next = 0; break;
    case 2: next = ref; break;
    case 3: next = old == 255 ? 255 : old + 1; break;
    case 4: next = old == 0 ? 0 : old - 1; break;
    case 5: next = ~old & 0xff; break;
    case 6: next = (old + 1) & 0xff; break;
    case 7: next = (old - 1) & 0xff; break;
    default: break;
  }
  *stored = (uint8_t)((old & ~writeMask) | (next & writeMask));
}

/* S1: RB_COLOR_MASK's bits 0 to 3 (R, G, B, A, libxenos's xenos_state.h) on an ARGB pixel: the masked channels keep the old
   value [guess for the hardware: libxenos's order, not seen on hardware]. */
static uint32_t maskedPixel(uint32_t value, uint32_t old, uint32_t colorMask) {
  const uint32_t keep = (colorMask & 1 ? 0 : 0x00ff0000u) | (colorMask & 2 ? 0 : 0x0000ff00u) | (colorMask & 4 ? 0 : 0x000000ffu) |
                        (colorMask & 8 ? 0 : 0xff000000u);
  return (value & ~keep) | (old & keep);
}

/* r39: interpolators 1 and 2 (u, v, u1, v1) at any point (cx, cy) of the triangle's plane, perspective-correct as the pixels'. */
static void coordsAt(const Vertex v[3], double area, double cx, double cy, double out[4]) {
  double w[3], cw[3];
  for (int i = 0; i < 3; i++) {
    const int j = (i + 1) % 3, k = (i + 2) % 3;
    w[i] = ((v[j].x - cx) * (v[k].y - cy) - (v[k].x - cx) * (v[j].y - cy)) / area;
    cw[i] = w[i];
  }
  if (v[0].rw != 1 || v[1].rw != 1 || v[2].rw != 1) {
    const double sum = w[0] * v[0].rw + w[1] * v[1].rw + w[2] * v[2].rw;
    for (int i = 0; i < 3; i++) cw[i] = w[i] * v[i].rw / sum;
  }
  out[0] = cw[0] * v[0].u + cw[1] * v[1].u + cw[2] * v[2].u;
  out[1] = cw[0] * v[0].v + cw[1] * v[1].v + cw[2] * v[2].v;
  out[2] = cw[0] * v[0].u1 + cw[1] * v[1].u1 + cw[2] * v[2].u1;
  out[3] = cw[0] * v[0].v1 + cw[1] * v[1].v1 + cw[2] * v[2].v1;
}

static void rasterize(Model *m, const Vertex v[3], int textured) {
  uint32_t scissorL = m->regs[0x2081] & 0x7FFF, scissorT = m->regs[0x2081] >> 16 & 0x7FFF;
  uint32_t scissorR = m->regs[0x2082] & 0x7FFF, scissorB = m->regs[0x2082] >> 16 & 0x7FFF;
  uint32_t screenR = m->regs[0x200f] & 0x7FFF, screenB = m->regs[0x200f] >> 16 & 0x7FFF;
  uint32_t pitch = m->regs[0x2000] & 0x3FFF, colorBase = m->regs[0x2001] & 0xFFF, depthBase = m->regs[0x2002] & 0xFFF;
  uint32_t control = m->regs[0x2200], colorMask = m->regs[0x2104];
  double area = (v[1].x - v[0].x) * (v[2].y - v[0].y) - (v[2].x - v[0].x) * (v[1].y - v[0].y);
  if ((scissorL || scissorT) && (m->regs[0x2081] >> 31) == 0) fail(m, "a scissor away from the origin needs the window offset off");
  if (screenR < scissorR) scissorR = screenR;
  if (screenB < scissorB) scissorB = screenB;
  if (area == 0 || m->error) return;
  double minX = fmin(v[0].x, fmin(v[1].x, v[2].x)), maxX = fmax(v[0].x, fmax(v[1].x, v[2].x));
  double minY = fmin(v[0].y, fmin(v[1].y, v[2].y)), maxY = fmax(v[0].y, fmax(v[1].y, v[2].y));
  if (maxX < 0 || maxY < 0) return;
  int constant = !textured, replace = m->regs[0x2201] == 0x00010001;
  uint32_t solid = 0;
  if (constant) {
    for (int i = 0; i < 4; i++) {
      constant = constant && v[0].color[i] == v[1].color[i] && v[0].color[i] == v[2].color[i];
      solid |= (uint32_t)((double)v[0].color[i] * 255.0 + 0.5) << (i == 3 ? 24 : 16 - 8 * i);
    }
  }
  uint32_t x0 = minX > scissorL ? (uint32_t)minX : scissorL, x1 = maxX + 1 < scissorR ? (uint32_t)(maxX + 1) : scissorR;
  uint32_t y0 = minY > scissorT ? (uint32_t)minY : scissorT, y1 = maxY + 1 < scissorB ? (uint32_t)(maxY + 1) : scissorB;
  for (uint32_t y = y0; y < y1; y++) {
    for (uint32_t x = x0; x < x1; x++) {
      double cx = x + 0.5, cy = y + 0.5, w[3];
      int inside = 1;
      for (int i = 0; i < 3 && inside; i++) {
        /* The edge from vertex j to vertex k; clockwise on the screen when the area is positive (y grows downwards).
           Centres exactly on an edge belong to the triangle only if it is a top or a left edge (step 1.4b). */
        int j = (i + 1) % 3, k = (i + 2) % 3;
        w[i] = ((v[j].x - cx) * (v[k].y - cy) - (v[k].x - cx) * (v[j].y - cy)) / area;
        inside = w[i] > 0;
        if (w[i] == 0) {
          double ex = area > 0 ? v[k].x - v[j].x : v[j].x - v[k].x, ey = area > 0 ? v[k].y - v[j].y : v[j].y - v[k].y;
          inside = (ey == 0 && ex > 0) || ey < 0;
        }
      }
      if (!inside) continue;
      /* The depth goes with the screen-space weights w; colours and coordinates with perspective-correct ones (G-03, a guess
         for the hardware: D3D9's rule, which the GPU's interpolators are expected to follow when w is given). Only when a
         vertex has w other than 1, so every other path computes exactly as before. */
      double cw[3] = { w[0], w[1], w[2] };
      if (v[0].rw != 1 || v[1].rw != 1 || v[2].rw != 1) {
        const double sum = w[0] * v[0].rw + w[1] * v[1].rw + w[2] * v[2].rw;
        for (int i = 0; i < 3; i++) cw[i] = w[i] * v[i].rw / sum;
      }
      uint32_t source = 0;
      double alphaF = 0;                 /* the alpha the alpha test sees: the float before 8 bits */
      int fromProgram = 0;
      if (textured && m->program && m->glTextures) {     /* G-05: the program's export, as 8 bits, into the depth test and blending */
        float colour[4];
        const double u = cw[0] * v[0].u + cw[1] * v[1].u + cw[2] * v[2].u, t = cw[0] * v[0].v + cw[1] * v[1].v + cw[2] * v[2].v;
        const double u1 = cw[0] * v[0].u1 + cw[1] * v[1].u1 + cw[2] * v[2].u1, t1 = cw[0] * v[0].v1 + cw[1] * v[1].v1 + cw[2] * v[2].v1;
        double interpolated[4];
        for (int k = 0; k < 4; k++) interpolated[k] = cw[0] * v[0].color[k] + cw[1] * v[1].color[k] + cw[2] * v[2].color[k];
        {                                                /* r39: the derivatives for a mip chain fetch */
          double here[4], right[4], below[4];
          coordsAt(v, area, cx, cy, here); coordsAt(v, area, cx + 1, cy, right); coordsAt(v, area, cx, cy + 1, below);
          for (int k = 0; k < 2; k++) {
            m->grad[1 + k][0] = right[2 * k] - here[2 * k]; m->grad[1 + k][1] = right[2 * k + 1] - here[2 * k + 1];
            m->grad[1 + k][2] = below[2 * k] - here[2 * k]; m->grad[1 + k][3] = below[2 * k + 1] - here[2 * k + 1];
          }
          m->gradKnown = 1;
        }
        if (!runProgram(m, u, t, u1, t1, interpolated, colour)) return;
        m->gradKnown = 0;
        for (int i = 0; i < 4; i++) source |= (uint32_t)(fmin(fmax((double)colour[i], 0), 1) * 255.0 + 0.5) << (i == 3 ? 24 : 16 - 8 * i);
        alphaF = colour[3];                  /* unclamped: whether the GPU clamps the export before its alpha test is not known */
        fromProgram = 1;
      } else if (textured && m->program) {               /* C3: the colour from the program, alpha tested unrounded */
        float colour[4];
        const double u = cw[0] * v[0].u + cw[1] * v[1].u + cw[2] * v[2].u, t = cw[0] * v[0].v + cw[1] * v[1].v + cw[2] * v[2].v;
        const double u1 = cw[0] * v[0].u1 + cw[1] * v[1].u1 + cw[2] * v[2].u1, t1 = cw[0] * v[0].v1 + cw[1] * v[1].v1 + cw[2] * v[2].v1;
        double interpolated[4];
        for (int k = 0; k < 4; k++) interpolated[k] = cw[0] * v[0].color[k] + cw[1] * v[1].color[k] + cw[2] * v[2].color[k];
        if (!runProgram(m, u, t, u1, t1, interpolated, colour)) return;
        if (m->regs[0x2202] & 8) {
          if ((m->regs[0x2202] & 7) != 4 || m->regs[0x210e] != 0) { fail(m, "unexpected alpha test"); return; }
          if (!(colour[3] > 0)) continue;
        }
        if (control & 2) { fail(m, "depth with the filter shader"); return; }
        uint32_t *pixel = tilePixel(m, colorBase, pitch, x, y, 1);
        if (pixel == NULL || m->error) return;
        if (colorMask == 0xF) *pixel = programPixel(m, colour, *pixel, replace);
        else fail(m, "colour mask");
        continue;
      }
      if (fromProgram) {
      } else if (constant) {
        source = solid;
        alphaF = v[0].color[3];
      } else if (textured) {
        source = sampleTexture(m, m->fetch, cw[0] * v[0].u + cw[1] * v[1].u + cw[2] * v[2].u, cw[0] * v[0].v + cw[1] * v[1].v + cw[2] * v[2].v, NULL);
        alphaF = (source >> 24) / 255.0;
      } else {
        source = 0;
        for (int i = 0; i < 4; i++) {
          double value = cw[0] * v[0].color[i] + cw[1] * v[1].color[i] + cw[2] * v[2].color[i];
          source |= (uint32_t)(value * 255.0 + 0.5) << (i == 3 ? 24 : 16 - 8 * i);
          if (i == 3) alphaF = value;
        }
      }
      if (textured && m->squared) {
        uint32_t product = 0;
        for (unsigned shift = 0; shift < 32; shift += 8) product |= (((source >> shift) & 0xff) * ((source >> shift) & 0xff) + 127) / 255 << shift;
        source = product;
      }
      if (m->regs[0x2202] & 8) {
        /* RB_COLORCONTROL's ALPHA_FUNC against RB_ALPHA_REF, on the float alpha (G-03; before: GREATER 0 only, where the float
           and the 8 bits agree for textures). [guess for any other function and reference: not seen on hardware] */
        const uint32_t func = m->regs[0x2202] & 7;
        const double ref = asFloat(m->regs[0x210e]);
        if (textured && m->faded) { fail(m, "unexpected alpha test"); return; }
        const int pass = func == 7 || (func == 1 && alphaF < ref) || (func == 2 && alphaF == ref) || (func == 3 && alphaF <= ref) ||
                         (func == 4 && alphaF > ref) || (func == 5 && alphaF != ref) || (func == 6 && alphaF >= ref);
        if (!pass) continue;
      }
      if (control & 2) {
        float z = (float)(w[0] * v[0].z + w[1] * v[1].z + w[2] * v[2].z);
        uint32_t zBits, func = control >> 4 & 7;
        uint32_t *depth = tilePixel(m, depthBase, pitch, x, y, 2);
        uint8_t *stencil = NULL;
        memcpy(&zBits, &z, 4);
        if (depth == NULL) return;
        if ((control & 1) && m->stencil != NULL) {
          /* S1: RB_DEPTHCONTROL's STENCIL_ENABLE (bit 0), STENCILFUNC (8), STENCILFAIL (11), STENCILZPASS (14), STENCILZFAIL
             (17) and RB_STENCILREFMASK's ref, mask and write mask (bits 0, 8, 16), as D3D9 and GL define them: (ref & mask)
             FUNC (stored & mask), before the depth test [guess for the hardware: libxenos's encoding, from XenosController,
             whose stencil test ran on hardware; the operations on hardware not seen] */
          const uint32_t refMask = m->regs[0x210d], ref = refMask & 0xff, mask = refMask >> 8 & 0xff;
          const uint32_t sFunc = control >> 8 & 7, a = ref & mask;
          uint32_t b;
          int sPass;
          stencil = &m->stencil[depth - &m->edram[0][0]];
          b = *stencil & mask;
          sPass = sFunc == 7 || (sFunc == 1 && a < b) || (sFunc == 2 && a == b) || (sFunc == 3 && a <= b) || (sFunc == 4 && a > b) ||
                  (sFunc == 5 && a != b) || (sFunc == 6 && a >= b);
          if (!sPass) { stencilApply(stencil, control >> 11 & 7, ref, refMask >> 16 & 0xff); continue; }
        }
        {                                                /* G-03: every function, as GL's (the stored value is the float written) */
          const float stored = asFloat(*depth);
          const int pass = func == 7 || (func == 1 && z < stored) || (func == 2 && z == stored) || (func == 3 && z <= stored) ||
                           (func == 4 && z > stored) || (func == 5 && z != stored) || (func == 6 && z >= stored);
          if (!pass) {
            if (stencil) stencilApply(stencil, control >> 17 & 7, m->regs[0x210d] & 0xff, m->regs[0x210d] >> 16 & 0xff);
            continue;
          }
        }
        if (stencil) stencilApply(stencil, control >> 14 & 7, m->regs[0x210d] & 0xff, m->regs[0x210d] >> 16 & 0xff);
        if (control & 4) *depth = zBits;
      } else if ((control & 1) && m->stencil != NULL) { fail(m, "stencil without Z_ENABLE"); return; }
      uint32_t *pixel = tilePixel(m, colorBase, pitch, x, y, 1);
      if (pixel == NULL || m->error) return;
      {
        const uint32_t value = textured && m->faded ? fadedPixel(m, source, *pixel, replace) : replace ? source : blendPixel(m, source, *pixel);
        *pixel = maskedPixel(value, *pixel, colorMask);
      }
    }
  }
}

/* Copies the area [l, r) x [t, b) of EDRAM into the picture, in blocks of 8 x 8. */
static void resolveArea(Model *m, uint32_t l, uint32_t t, uint32_t r, uint32_t b) {
  uint32_t base = m->regs[0x2319], destPitch = m->regs[0x231a] & 0x3FFF, destRows = m->regs[0x231a] >> 16;
  uint32_t pitch = m->regs[0x2000] & 0x3FFF, colorBase = m->regs[0x2001] & 0xFFF;
  if (destPitch % 32 || destRows % 32) fail(m, "resolve destination not aligned");
  if (base % 4096) fail(m, "resolve base not aligned to 4 KiB");
  if (l % 8 || t % 8 || r % 8 || b % 8) fail(m, "resolve not in blocks of 8 x 8");
  if (r > destPitch || b > destRows) fail(m, "resolve larger than its destination");
  if (r > pitch) fail(m, "resolve wider than the EDRAM pitch");
  for (uint32_t y = t; y < b && !m->error; y++)
    for (uint32_t x = l; x < r; x++) {
      uint32_t block = (y / 32) * (destPitch / 32) + x / 32;
      uint32_t *pixel = tilePixel(m, colorBase, pitch, x, y, 1);
      uint32_t *word = memoryWord(m, base + (block * 1024 + xenos_tile_word(x % 32, y % 32)) * 4, "resolve outside the memory");
      if (pixel == NULL || word == NULL) return;
      *word = *pixel;
      if ((uint32_t)(word - m->memory) / 1024 < sizeof m->dirty) m->dirty[(uint32_t)(word - m->memory) / 1024] = 2;
    }
}

static void drawModel(Model *m, uint32_t prim, uint32_t count) {
  uint32_t mode = m->regs[0x2208] & 7;
  m->draws++;
  if (mode == XENOS_EDRAM_COPY) {
    Vertex a = vertexAt(m, 12, 0, 0), b = vertexAt(m, 12, 1, 0), c = vertexAt(m, 12, 2, 0);
    uint32_t right = m->regs[0x2082] & 0x7FFF, bottom = m->regs[0x2082] >> 16 & 0x7FFF;
    double l = fmin(a.x, b.x), t = fmin(c.y, a.y), r = fmax(a.x, b.x), edge = fmax(a.y, c.y);
    if (prim != XENOS_PRIM_RECTLIST) fail(m, "copy without a rectangle");
    if (m->regs[0x2081]) fail(m, "copy with a scissor origin");
    if (l != floor(l) || t != floor(t) || r != floor(r) || edge != floor(edge)) fail(m, "the resolve rectangle is not at whole pixels");
    if (l < 0 || t < 0 || r > right || edge > bottom) fail(m, "the resolve rectangle leaves the scissor");
    if (!m->error) resolveArea(m, (uint32_t)l, (uint32_t)t, (uint32_t)r, (uint32_t)edge);
    return;
  }
  if (prim == XENOS_PRIM_TRILIST && m->vertexColor) {
    for (uint32_t i = 0; i + 3 <= count && !m->error; i += 3) {
      Vertex v[3];
      for (int k = 0; k < 3; k++) v[k] = vertexAt(m, 32, i + k, 0);
      if (!m->error) rasterize(m, v, 0);
    }
  } else if (prim == XENOS_PRIM_TRISTRIP && count == 4 && !m->vertexColor) {
    Vertex v[4];
    for (uint32_t k = 0; k < 4; k++) v[k] = vertexAt(m, 12, k, 1);
    const Vertex one[3] = { v[0], v[1], v[2] }, two[3] = { v[1], v[3], v[2] };
    m->textures++;
    if (!m->error) rasterize(m, one, 1);
    if (!m->error) rasterize(m, two, 1);
  } else if (prim == XENOS_PRIM_TRILIST && m->program && m->colorAndUV) {     /* G-04: colour and coordinates into the program */
    for (uint32_t i = 0; i + 3 <= count && !m->error; i += 3) {
      Vertex v[3];
      for (int k = 0; k < 3; k++) v[k] = vertexAt(m, 32, i + k, 1);
      m->textures++;
      if (!m->error) rasterize(m, v, 1);
    }
  } else {
    fail(m, "a draw the model does not know");
  }
}

static void runModel(Model *m, const uint32_t *w, uint32_t count) {
  for (uint32_t i = 0; i < count && !m->error;) {
    uint32_t header = w[i], n = ((header >> 16) & 0x3FFF) + 1;
    const uint32_t *body = &w[i + 1];
    if (header >> 30 == 0) {
      for (uint32_t k = 0; k < n; k++) {
        uint32_t reg = (header & 0x7FFF) + ((header & 0x8000) ? 0 : k);
        if (reg < 0x4000) m->regs[reg] = body[k];
        if (reg == XENOS_REG_WAIT_UNTIL && (body[k] & (1u << 17))) m->drawPending = 0;
        /* Texture cache invalidate after a synchronised range: that memory may be read as a texture. */
        if (reg == 0x0E00 && body[k] == 1)
          for (uint32_t page = 0; page < sizeof m->dirty; page++) {
            uint32_t at = m->gpu + page * 4096;
            if (m->dirty[page] == 1 && at >= (m->pendingBase & ~0x1FFFU) && at < m->pendingBase + m->pendingBytes) m->dirty[page] = 0;
          }
      }
    } else if (header >> 30 == 3) {
      uint32_t op = header >> 8 & 0xFF;
      if (op == XENOS_OP_SET_CONSTANT && body[0] >> 16 == 4)
        for (uint32_t k = 1; k < n; k++) m->regs[0x2000 + (body[0] & 0xFFFF) + k - 1] = body[k];
      else if (op == XENOS_OP_SET_CONSTANT && body[0] >> 16 == 1) {
        if (m->glTextures && m->drawPending && (body[0] & 0xFFFF) < 12) fail(m, "a texture constant changed under a draw in flight");
        for (uint32_t k = 1; k < n; k++) m->fetch[(body[0] & 0xFFFF) + k - 1] = body[k];
      }
      else if (op == XENOS_OP_SET_CONSTANT && body[0] >> 16 == 0) {
        for (uint32_t k = 1; k < n && (body[0] & 0x7FF) + k <= 2048; k++) m->alu[(body[0] & 0x7FF) + k - 1] = body[k];
      } else if (op == XENOS_OP_IM_LOAD_IMMEDIATE && body[0] == 1 && n > 14) {
        m->vertexColor = m->faded = m->squared = 0;
        loadProgram(m, &body[2], n - 2);
      } else if (op == XENOS_OP_IM_LOAD_IMMEDIATE && body[0] == 1) {
        m->program = 0;
        m->vertexColor = n == 8;
        m->faded = n == 14 && body[13] == 0xA1000000u;
        m->squared = n == 14 && body[13] == 0xE1000000u;
        if (n == 14 && body[13] != 0xA1000000u && body[13] != 0xE1000000u && body[13] != 0xE2000000u) fail(m, "a pixel shader the model does not know");
      }
      else if (op == XENOS_OP_EVENT_WRITE && n == 1 && body[0] == 6) {
        for (uint32_t page = 0; page < sizeof m->dirty; page++) if (m->dirty[page] == 2) m->dirty[page] = 1;
      } else if (op == XENOS_OP_WAIT_REG_MEM && body[1] == XENOS_REG_COHER_STATUS_HOST) {
        m->pendingBase = m->regs[0x0A30];
        m->pendingBytes = m->regs[0x0A2F];
      } else if (op == XENOS_OP_DRAW_INDX) {
        drawModel(m, body[1] & 0x3F, body[1] >> 16);
        m->drawPending = 1;
      }
    }
    i += header >> 30 == 2 ? 1 : 1 + n;
  }
}

#endif
