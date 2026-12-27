/*
 * xenos_texture.c: see xenos_texture.h (roadmap G-05, first form).
 */
#include "xenos_texture.h"
#include "xenos_gld_state.h"
#include "xenos_cmd.h"
#include <math.h>
#include <string.h>

enum {
  GL_ALPHA_ = 0x1906, GL_RGB_ = 0x1907, GL_RGBA_ = 0x1908, GL_LUMINANCE_ = 0x1909, GL_LUMINANCE_ALPHA_ = 0x190a, GL_BGRA_ = 0x80e1,
  GL_UNSIGNED_BYTE_ = 0x1401, GL_4444 = 0x8033, GL_5551 = 0x8034, GL_8888 = 0x8035, GL_565 = 0x8363, GL_565_REV = 0x8364,
  GL_4444_REV = 0x8365, GL_1555_REV = 0x8366, GL_8888_REV = 0x8367,
  GL_NEAREST_ = 0x2600, GL_LINEAR_ = 0x2601, GL_NEAREST_MIPMAP_NEAREST_ = 0x2700, GL_LINEAR_MIPMAP_NEAREST_ = 0x2701,
  GL_NEAREST_MIPMAP_LINEAR_ = 0x2702, GL_LINEAR_MIPMAP_LINEAR_ = 0x2703,
  GL_CLAMP_ = 0x2900, GL_REPEAT_ = 0x2901, GL_CLAMP_TO_EDGE_ = 0x812f, GL_MIRRORED_REPEAT_ = 0x8370
};
enum { kWrap = 0, kMirror = 1, kClampLastTexel = 2, kClampHalfway = 4 };  /* the fetch constant's clamp field [guess: a2xx
   names; 4 Xenia's kClampToHalfway, by Xenia's D3D12 comment GL_CLAMP: half edge, half border] */

int xenos_texture_border_gpu;
uint32_t xenos_texture_border_black;

/* r42: GL's border colour (GL 2.1 3.8.8) as the texel word xenos_texture_texel would give for the texture's base: 1, or 0 when a
   component is not exactly 0 or 1 (the hardware has only black and white) */
static int borderWord(const XenosTextureInfo *t, uint32_t *word) {
  uint32_t c[4];
  int k;
  for (k = 0; k < 4; k++) {
    if (t->border[k] == 0.0f) c[k] = 0;
    else if (t->border[k] == 1.0f) c[k] = 255;
    else return 0;
  }
  switch (xenos_texture_base(t->internal)) {
    case XT_ALPHA: *word = c[3] << 24; break;
    case XT_LUMINANCE: *word = 0xFF000000u | c[0] << 16 | c[0] << 8 | c[0]; break;
    case XT_LUMINANCE_ALPHA: *word = c[3] << 24 | c[0] << 16 | c[0] << 8 | c[0]; break;
    case XT_INTENSITY: *word = c[0] << 24 | c[0] << 16 | c[0] << 8 | c[0]; break;
    case XT_RGB: *word = 0xFF000000u | c[0] << 16 | c[1] << 8 | c[2]; break;
    case XT_RGBA: *word = c[3] << 24 | c[0] << 16 | c[1] << 8 | c[2]; break;
    default: return 0;
  }
  return 1;
}

static const char *const names[XT_REASONS] = {
  "ok", "not a 2D texture", "format", "size", "levels", "wrap mode", "border colour", "filter", "trilinear", "projective", "LOD range",
  "level changes under perspective"};
const char *xenos_texture_name(XenosTextureReason r) { return r < XT_REASONS ? names[r] : "?"; }

int xenos_texture_base(uint32_t f) {
  switch (f) {
    case GL_ALPHA_: case 0x803b: case 0x803c: case 0x803d: case 0x803e: return XT_ALPHA;                      /* ALPHA4 to ALPHA16 */
    case GL_LUMINANCE_: case 1: case 0x803f: case 0x8040: case 0x8041: case 0x8042: return XT_LUMINANCE;
    case GL_LUMINANCE_ALPHA_: case 2: case 0x8043: case 0x8044: case 0x8045: case 0x8046: case 0x8047: case 0x8048: return XT_LUMINANCE_ALPHA;
    case 0x8049: case 0x804a: case 0x804b: case 0x804c: case 0x804d: return XT_INTENSITY;
    case GL_RGB_: case 3: case 0x2a10: case 0x804f: case 0x8050: case 0x8051: case 0x8052: case 0x8053: case 0x8054: return XT_RGB;
    case GL_RGBA_: case 4: case 0x8055: case 0x8056: case 0x8057: case 0x8058: case 0x8059: case 0x805a: case 0x805b: return XT_RGBA;
    case XT_DXT1_RGB: return XT_RGB;                            /* EXT_texture_compression_s3tc, table 3.16.1 */
    case XT_DXT1_RGBA: case XT_DXT3: case XT_DXT5: return XT_RGBA;
    default: return -1;
  }
}

/* ---- Compressed levels (EXT_texture_compression_s3tc; xenos_texture.h, "Compressed levels") ---- */
int xenos_texture_compressed(uint32_t format) { return format >= XT_DXT1_RGB && format <= XT_DXT5; }

uint32_t xenos_texture_compressed_bytes(uint32_t format, uint32_t width, uint32_t height) {
  if (!xenos_texture_compressed(format)) return 0;
  return ((width + 3) / 4) * ((height + 3) / 4) * (format <= XT_DXT1_RGBA ? 8u : 16u);
}

/* round(255 * (a * v0 + b * v1) / (d * max)): the exact value of (a * c0 + b * c1) / d for components c = v / max, in 8 bits */
static uint32_t mix(uint32_t v0, uint32_t v1, uint32_t a, uint32_t b, uint32_t d, uint32_t max) {
  return (510 * (a * v0 + b * v1) + d * max) / (2 * d * max);
}

/* (R, G, B, A) as the base makes the texel word (xenos_texture_texel's last step) */
static uint32_t baseWord(XenosTextureBase base, uint32_t r, uint32_t g, uint32_t b, uint32_t a) {
  switch (base) {
    case XT_ALPHA: return a << 24;
    case XT_LUMINANCE: return 0xFF000000u | r << 16 | r << 8 | r;
    case XT_LUMINANCE_ALPHA: return a << 24 | r << 16 | r << 8 | r;
    case XT_INTENSITY: return r << 24 | r << 16 | r << 8 | r;
    case XT_RGB: return 0xFF000000u | r << 16 | g << 8 | b;
    default: return a << 24 | r << 16 | g << 8 | b;
  }
}

void xenos_texture_dxt_block(uint32_t format, XenosTextureBase base, const uint8_t *block, uint32_t out[16]) {
  const uint8_t *p = format <= XT_DXT1_RGBA ? block : block + 8;   /* the RGB block: c0_lo c0_hi c1_lo c1_hi bits_0 .. bits_3 */
  const uint32_t color0 = p[0] | (uint32_t)p[1] << 8, color1 = p[2] | (uint32_t)p[3] << 8;
  const uint32_t bits = p[4] | (uint32_t)p[5] << 8 | (uint32_t)p[6] << 16 | (uint32_t)p[7] << 24;
  const uint32_t r0 = color0 >> 11, g0 = color0 >> 5 & 63, b0 = color0 & 31, r1 = color1 >> 11, g1 = color1 >> 5 & 63, b1 = color1 & 31;
  /* DXT3 and DXT5: "the two code bits always use the non-transparent encodings" */
  const int four = format >= XT_DXT3 || color0 > color1;
  uint32_t rgb[4][3], alpha[8], i;
  rgb[0][0] = mix(r0, r1, 1, 0, 1, 31); rgb[0][1] = mix(g0, g1, 1, 0, 1, 63); rgb[0][2] = mix(b0, b1, 1, 0, 1, 31);
  rgb[1][0] = mix(r0, r1, 0, 1, 1, 31); rgb[1][1] = mix(g0, g1, 0, 1, 1, 63); rgb[1][2] = mix(b0, b1, 0, 1, 1, 31);
  if (four) {
    rgb[2][0] = mix(r0, r1, 2, 1, 3, 31); rgb[2][1] = mix(g0, g1, 2, 1, 3, 63); rgb[2][2] = mix(b0, b1, 2, 1, 3, 31);
    rgb[3][0] = mix(r0, r1, 1, 2, 3, 31); rgb[3][1] = mix(g0, g1, 1, 2, 3, 63); rgb[3][2] = mix(b0, b1, 1, 2, 3, 31);
  } else {
    rgb[2][0] = mix(r0, r1, 1, 1, 2, 31); rgb[2][1] = mix(g0, g1, 1, 1, 2, 63); rgb[2][2] = mix(b0, b1, 1, 1, 2, 31);
    rgb[3][0] = rgb[3][1] = rgb[3][2] = 0;                      /* BLACK */
  }
  if (format == XT_DXT5) {                                      /* alpha0 alpha1 bits_0 .. bits_5 */
    const uint32_t a0 = block[0], a1 = block[1];
    alpha[0] = a0; alpha[1] = a1;
    if (a0 > a1) for (i = 2; i < 8; i++) alpha[i] = mix(a0, a1, 8 - i, i - 1, 7, 255);
    else {
      for (i = 2; i < 6; i++) alpha[i] = mix(a0, a1, 6 - i, i - 1, 5, 255);
      alpha[6] = 0; alpha[7] = 255;
    }
  }
  for (i = 0; i < 16; i++) {                                    /* i = 4 * y + x */
    const uint32_t code = bits >> (2 * i) & 3;
    uint32_t a = 255;
    if (format == XT_DXT1_RGBA) a = !four && code == 3 ? 0 : 255;
    else if (format == XT_DXT3) a = (block[i / 2] >> (4 * (i & 1)) & 15) * 17;     /* alpha(x,y) / 15 */
    else if (format == XT_DXT5) {
      /* the 48 bits from block[2], bit 0 the lowest bit of bits_0: code i at bits 3 i .. 3 i + 2 */
      const uint32_t at = 3 * i, byte = at / 8, shift = at % 8;
      const uint32_t two = block[2 + byte] | (byte < 5 ? (uint32_t)block[3 + byte] << 8 : 0);
      a = alpha[two >> shift & 7];
    }
    out[i] = baseWord(base, rgb[code][0], rgb[code][1], rgb[code][2], a);
  }
}

static uint32_t tiledAt(uint32_t x, uint32_t y, uint32_t pitch) {
  return ((y / 32) * (pitch / 32) + x / 32) * 1024 + xenos_tile_word(x % 32, y % 32);
}

/* A compressed level texel by texel into the tiled surface: the blocks in rows of ceil(width / 4), the image's first row first */
static void convertDxt(const XenosTextureLevel *l, XenosTextureBase base, const uint8_t *blocks, uint32_t *tiled, uint32_t pitch) {
  const uint32_t size = l->format <= XT_DXT1_RGBA ? 8 : 16, across = (l->width + 3) / 4;
  uint32_t bx, by, x, y, word[16];
  for (by = 0; by < l->height; by += 4)
    for (bx = 0; bx < l->width; bx += 4) {
      xenos_texture_dxt_block(l->format, base, blocks + ((by / 4) * across + bx / 4) * size, word);
      for (y = 0; y < 4 && by + y < l->height; y++)             /* texels outside the image: "irrelevant and undefined" */
        for (x = 0; x < 4 && bx + x < l->width; x++) tiled[tiledAt(bx + x, by + y, pitch)] = word[4 * y + x];
    }
}

/* The same as xenos_texture_convert_blocks does it: each 32 x 32 tile made in cached memory, stored in address order, 0 outside */
static uint32_t convertDxtBlocks(const XenosTextureLevel *l, XenosTextureBase base, const uint8_t *blocks, volatile uint32_t *tiled,
                                 uint32_t pitch) {
  static uint16_t where[1024];                 /* the word of (x, y) within a tile: xenos_tile_word, made once */
  static int made;
  union { double d[512]; uint32_t w[1024]; } tile;
  const uint32_t size = l->format <= XT_DXT1_RGBA ? 8 : 16, across = (l->width + 3) / 4;
  uint32_t tx, ty, bx, by, x, y, i, word[16];
  if (!made) {
    for (y = 0; y < 32; y++)
      for (x = 0; x < 32; x++) where[y * 32 + x] = (uint16_t)xenos_tile_word(x, y);
    made = 1;
  }
  for (ty = 0; ty < l->height; ty += 32)
    for (tx = 0; tx < l->width; tx += 32) {
      const uint32_t w = l->width - tx < 32 ? l->width - tx : 32, h = l->height - ty < 32 ? l->height - ty : 32;
      volatile double *to = (volatile double *)(tiled + ((ty / 32) * (pitch / 32) + tx / 32) * 1024);
      if (w < 32 || h < 32) memset(tile.w, 0, sizeof tile.w);
      for (by = 0; by < h; by += 4)
        for (bx = 0; bx < w; bx += 4) {
          xenos_texture_dxt_block(l->format, base, blocks + (((ty + by) / 4) * across + (tx + bx) / 4) * size, word);
          for (y = 0; y < 4 && by + y < h; y++)
            for (x = 0; x < 4 && bx + x < w; x++) tile.w[where[(by + y) * 32 + bx + x]] = word[4 * y + x];
        }
      for (i = 0; i < 512; i++) to[i] = tile.d[i];
    }
  return l->width * l->height;
}

/* The components of a format in memory order (0 R, 1 G, 2 B, 3 A; a luminance is stored as R), how many. */
static int components(uint32_t format, int order[4]) {
  switch (format) {
    case GL_ALPHA_: order[0] = 3; return 1;
    case GL_LUMINANCE_: order[0] = 0; return 1;
    case GL_LUMINANCE_ALPHA_: order[0] = 0; order[1] = 3; return 2;
    case GL_RGB_: order[0] = 0; order[1] = 1; order[2] = 2; return 3;
    case GL_RGBA_: order[0] = 0; order[1] = 1; order[2] = 2; order[3] = 3; return 4;
    case GL_BGRA_: order[0] = 2; order[1] = 1; order[2] = 0; order[3] = 3; return 4;
    default: return 0;
  }
}

/* A packed type: its bits, the width of each component in format order, reversed (the first component in the lowest bits). */
static int packed(uint32_t type, uint32_t n, uint32_t *bits, const uint8_t **widths, int *reversed) {
  static const uint8_t w565[3] = {5, 6, 5}, w4444[4] = {4, 4, 4, 4}, w5551[4] = {5, 5, 5, 1}, w8888[4] = {8, 8, 8, 8};
  *reversed = type == GL_565_REV || type == GL_4444_REV || type == GL_1555_REV || type == GL_8888_REV;
  switch (type) {
    case GL_565: case GL_565_REV: *bits = 16; *widths = w565; return n == 3;
    case GL_4444: case GL_4444_REV: *bits = 16; *widths = w4444; return n == 4;
    case GL_5551: case GL_1555_REV: *bits = 16; *widths = w5551; return n == 4;
    case GL_8888: case GL_8888_REV: *bits = 32; *widths = w8888; return n == 4;
    default: return 0;
  }
}

uint32_t xenos_texture_pixel_bytes(uint32_t format, uint32_t type) {
  int order[4];
  const uint8_t *widths;
  uint32_t bits;
  int reversed;
  const int n = components(format, order);
  if (n == 0) return 0;
  if (type == GL_UNSIGNED_BYTE_) return (uint32_t)n;
  return packed(type, (uint32_t)n, &bits, &widths, &reversed) ? bits / 8 : 0;
}

static uint32_t widen(uint32_t v, uint32_t bits) {
  const uint32_t max = (1u << bits) - 1;
  return (v * 510 + max) / (2 * max);          /* round(v * 255 / max) */
}

uint32_t xenos_texture_texel(uint32_t format, uint32_t type, XenosTextureBase base, const uint8_t *p) {
  uint32_t c[4] = {0, 0, 0, 255};              /* GL's defaults for missing components (section 3.6.4) */
  int order[4], i;
  const int n = components(format, order);
  if (type == GL_UNSIGNED_BYTE_) {
    for (i = 0; i < n; i++) c[order[i]] = p[i];
  } else {
    const uint8_t *widths;
    uint32_t bits, word, at;
    int reversed;
    if (!packed(type, (uint32_t)n, &bits, &widths, &reversed)) return 0;
    word = bits == 16 ? (uint32_t)p[0] << 8 | p[1] : (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
    at = reversed ? 0 : bits;
    for (i = 0; i < n; i++) {
      uint32_t field;
      if (reversed) { field = word >> at & ((1u << widths[i]) - 1); at += widths[i]; }
      else { at -= widths[i]; field = word >> at & ((1u << widths[i]) - 1); }
      c[order[i]] = widen(field, widths[i]);
    }
  }
  switch (base) {
    case XT_ALPHA: return c[3] << 24;
    case XT_LUMINANCE: return 0xFF000000u | c[0] << 16 | c[0] << 8 | c[0];
    case XT_LUMINANCE_ALPHA: return c[3] << 24 | c[0] << 16 | c[0] << 8 | c[0];
    case XT_INTENSITY: return c[0] << 24 | c[0] << 16 | c[0] << 8 | c[0];
    case XT_RGB: return 0xFF000000u | c[0] << 16 | c[1] << 8 | c[2];
    default: return c[3] << 24 | c[0] << 16 | c[1] << 8 | c[2];
  }
}

static float real(const uint8_t *p) {
  const uint32_t word = xgs32(p);
  float value;
  memcpy(&value, &word, 4);
  return value;
}

void xenos_texture_read(const uint8_t *c, XenosTextureInfo *out) {
  uint32_t k;
  memset(out, 0, sizeof *out);
  out->internal = xgs16(c + XGS_T_INTERNAL);
  out->wrapS = xgs16(c + XGS_T_WRAP_S);
  out->wrapT = xgs16(c + XGS_T_WRAP_T);
  out->minFilter = xgs16(c + XGS_T_MIN);
  out->magFilter = xgs16(c + XGS_T_MAG);
  out->base = xgs16(c + XGS_T_BASE);
  out->maxLevel = xgs16(c + XGS_T_MAX_LEVEL);
  for (k = 0; k < 4; k++) out->border[k] = real(c + XGS_T_BORDER + 4 * k);
  out->minLod = real(c + XGS_T_MIN_LOD);
  out->maxLod = real(c + XGS_T_MAX_LOD);
  out->bias = real(c + XGS_T_BIAS);
  for (k = 0; k < XT_MAX_LEVELS; k++) {
    const uint8_t *l = c + XGS_T_LEVEL_STEP * k;
    XenosTextureLevel *v = &out->level[k];
    v->revision = xgs32(l + XGS_T_REVISION);
    v->width = xgs16(l + XGS_T_WIDTH);
    v->height = xgs16(l + XGS_T_HEIGHT);
    v->client = l[XGS_T_CLIENT + 3] & 1;
    v->row = xgs16(l + XGS_T_ROW);
    v->format = xgs16(l + XGS_T_FORMAT);
    v->type = xgs16(l + XGS_T_TYPE);
    v->picture = xgs32(l + XGS_T_PICTURE);
  }
}

static int knownWrap(uint32_t w) { return w == GL_REPEAT_ || w == GL_CLAMP_ || w == GL_CLAMP_TO_EDGE_ || w == GL_MIRRORED_REPEAT_; }
static int mipmapped(uint32_t f) { return f >= GL_NEAREST_MIPMAP_NEAREST_ && f <= GL_LINEAR_MIPMAP_LINEAR_; }

XenosTextureReason xenos_texture_check(const XenosTextureInfo *t, uint32_t *top) {
  const uint32_t b = t->base;
  const XenosTextureLevel *l;
  uint32_t bytes, k, p = 0, q;
  int dxt;
  if (b >= XT_MAX_LEVELS) return XT_LEVELS;
  l = &t->level[b];
  /* a compressed level has no row of pixels: its blocks are in rows of ceil(width / 4) by the specification, and the row field
     is not asked [guess: what GLEngine writes there for a compressed level was never recorded] */
  dxt = xenos_texture_compressed(l->format);
  if (!knownWrap(t->wrapS) || !knownWrap(t->wrapT)) return XT_WRAP;
  if ((t->magFilter != GL_NEAREST_ && t->magFilter != GL_LINEAR_) ||
      (t->minFilter != GL_NEAREST_ && t->minFilter != GL_LINEAR_ && !mipmapped(t->minFilter))) return XT_FILTER;
  if (!(t->minLod <= t->maxLod)) return XT_LOD;
  if (l->width == 0 || l->height == 0 || l->picture == 0) return XT_LEVELS;
  if (l->width > XT_MAX_SIZE || l->height > XT_MAX_SIZE || (!dxt && l->row < l->width)) return XT_SIZE;
  bytes = dxt ? 4 : xenos_texture_pixel_bytes(l->format, l->type);
  if (bytes == 0 || xenos_texture_base(t->internal) < 0) return XT_FORMAT;
  /* [guess] a client picture of 3-byte pixels whose rows may carry padding that is no whole pixel: GLEngine's row (in pixels)
     cannot say it (run g05r had none) */
  if (l->client && bytes == 3 && l->width * 3 % 4) return XT_FORMAT;
  while ((l->width > l->height ? l->width : l->height) >> (p + 1)) p++;
  q = mipmapped(t->minFilter) ? (b + p < t->maxLevel ? b + p : t->maxLevel) : b;
  if (q >= XT_MAX_LEVELS) return XT_LEVELS;
  for (k = b + 1; k <= q; k++) {
    const XenosTextureLevel *v = &t->level[k];
    const uint32_t w = l->width >> (k - b) ? l->width >> (k - b) : 1, h = l->height >> (k - b) ? l->height >> (k - b) : 1;
    if (v->width != w || v->height != h || v->format != l->format || (!dxt && v->type != l->type) || v->picture == 0 || (!dxt && v->row < w))
      return XT_LEVELS;                        /* a compressed level's type word is not asked either */
    if (v->client && bytes == 3 && w * 3 % 4) return XT_FORMAT;
  }
  *top = q;
  return XT_OK;
}

uint32_t xenos_texture_pitch(uint32_t width) { return (width + 31) & ~31u; }
uint32_t xenos_texture_rows(uint32_t height) { return (height + 31) & ~31u; }
uint32_t xenos_texture_bytes(uint32_t width, uint32_t height) { return xenos_texture_pitch(width) * xenos_texture_rows(height) * 4; }

void xenos_texture_convert(const XenosTextureLevel *l, XenosTextureBase base, const uint8_t *pixels, uint32_t *tiled, uint32_t pitch) {
  const uint32_t bytes = xenos_texture_pixel_bytes(l->format, l->type);
  uint32_t x, y;
  if (xenos_texture_compressed(l->format)) { convertDxt(l, base, pixels, tiled, pitch); return; }
  for (y = 0; y < l->height; y++)
    for (x = 0; x < l->width; x++)
      tiled[((y / 32) * (pitch / 32) + x / 32) * 1024 + xenos_tile_word(x % 32, y % 32)] =
          xenos_texture_texel(l->format, l->type, base, pixels + (y * l->row + x) * bytes);
}

/* r46: one texel of 8-bit RGBA, BGRA or RGB as RGB or RGBA makes it (xenos_texture_texel's rule), else that function's. */
static uint32_t texelQuick(uint32_t format, uint32_t type, XenosTextureBase base, const uint8_t *p) {
  if (type == GL_UNSIGNED_BYTE_ && (base == XT_RGB || base == XT_RGBA)) {
    const uint32_t a = base == XT_RGB ? 0xFF000000u : 0;
    switch (format) {
      case GL_RGBA_: return (a ? a : (uint32_t)p[3] << 24) | (uint32_t)p[0] << 16 | (uint32_t)p[1] << 8 | p[2];
      case GL_BGRA_: return (a ? a : (uint32_t)p[3] << 24) | (uint32_t)p[2] << 16 | (uint32_t)p[1] << 8 | p[0];
      case GL_RGB_: return 0xFF000000u | (uint32_t)p[0] << 16 | (uint32_t)p[1] << 8 | p[2];
      default: break;
    }
  }
  return xenos_texture_texel(format, type, base, p);
}

uint32_t xenos_texture_convert_blocks(const XenosTextureLevel *l, XenosTextureBase base, const uint8_t *pixels,
                                      volatile uint32_t *tiled, uint32_t pitch) {
  static uint16_t where[1024];                 /* the word of (x, y) within a block: xenos_tile_word, made once */
  static int made;
  union { double d[512]; uint32_t w[1024]; } block;
  const uint32_t bytes = xenos_texture_pixel_bytes(l->format, l->type);
  uint32_t bx, by, x, y, i;
  if (xenos_texture_compressed(l->format)) return convertDxtBlocks(l, base, pixels, tiled, pitch);
  if (!made) {
    for (y = 0; y < 32; y++)
      for (x = 0; x < 32; x++) where[y * 32 + x] = (uint16_t)xenos_tile_word(x, y);
    made = 1;
  }
  for (by = 0; by < l->height; by += 32)
    for (bx = 0; bx < l->width; bx += 32) {
      const uint32_t w = l->width - bx < 32 ? l->width - bx : 32, h = l->height - by < 32 ? l->height - by : 32;
      volatile double *to = (volatile double *)(tiled + ((by / 32) * (pitch / 32) + bx / 32) * 1024);
      if (w < 32 || h < 32) memset(block.w, 0, sizeof block.w);
      for (y = 0; y < h; y++) {
        const uint8_t *from = pixels + ((by + y) * l->row + bx) * bytes;
        const uint16_t *at = where + y * 32;
        for (x = 0; x < w; x++, from += bytes) block.w[at[x]] = texelQuick(l->format, l->type, base, from);
      }
      for (i = 0; i < 512; i++) to[i] = block.d[i];
    }
  return l->width * l->height;
}

static XenosTextureReason clampMode(const XenosTextureInfo *t, uint32_t wrap, uint32_t filter, uint32_t *out, uint32_t *border) {
  /* r43: for an RGB or LUMINANCE base the fragment program takes alpha from the fragment, never from the texel (GL 2.1 table
     3.20; xenos_fragment.c's stage, rgbBase): the border's alpha is not seen, and GL's black (0, 0, 0, 1) is the hardware's
     black (alpha 0, queue 150). Quake 3's RGB lightmaps clamp with a black border (queue 151: XT_BORDER). */
  const int base = xenos_texture_base(t->internal);
  const uint32_t keep = base == XT_RGB || base == XT_LUMINANCE ? 0xFF000000u : 0;
  uint32_t word;
  if (wrap == GL_REPEAT_) *out = kWrap;
  else if (wrap == GL_MIRRORED_REPEAT_) *out = kMirror;
  else if (wrap == GL_CLAMP_TO_EDGE_ || (wrap == GL_CLAMP_ && filter == 0)) *out = kClampLastTexel;
  else if (wrap == GL_CLAMP_ && xenos_texture_border_gpu && borderWord(t, &word) &&
           ((word | keep) == 0xFFFFFFFFu || (word | keep) == (xenos_texture_border_black | keep))) {
    *out = kClampHalfway;                                       /* r42: GL_CLAMP with linear filtering, the border black or white */
    *border = (word | keep) == 0xFFFFFFFFu;
  } else return wrap == GL_CLAMP_ ? XT_BORDER : XT_WRAP;
  return XT_OK;
}

XenosTextureReason xenos_texture_choose(const XenosTextureInfo *t, float unitBias, const float x[3], const float y[3],
                                        const float s[3], const float tc[3], XenosTextureChoice *out) {
  static const float one[3] = {1, 1, 1};
  return xenos_texture_choose_w(t, unitBias, x, y, s, tc, one, out);
}

/* An upper bound of |(W (S_x - s Q_x), H (T_x - t Q_x))| / Q over the triangle for one direction (gS = S_x, gT = T_x, gQ = Q_x):
   s and t take their extremes at the corners (each a ratio of affine functions with Q > 0), the numerators are linear in s
   and t, and Q is at least its smallest corner value. */
/* r46u: C99's fmax without the library call (queue 172: fmax 12 samples of 896 on the PowerPC): a NaN gives the other value */
static inline double maxOf(double a, double b) { return a != a ? b : b != b ? a : a > b ? a : b; }

static double perspectiveScale(double gS, double gT, double gQ, const double sr[2], const double tr[2], double w, double h,
                               double qMin) {
  const double a = maxOf(fabs(gS - sr[0] * gQ), fabs(gS - sr[1] * gQ)), b = maxOf(fabs(gT - tr[0] * gQ), fabs(gT - tr[1] * gQ));
  return sqrt(a * w * a * w + b * h * b * h) / qMin;
}

static XenosTextureReason fromLambda(const XenosTextureInfo *t, float unitBias, int perspective, double lambda, uint32_t q,
                                     XenosTextureChoice *out);

XenosTextureReason xenos_texture_choose_w(const XenosTextureInfo *t, float unitBias, const float x[3], const float y[3],
                                          const float s[3], const float tc[3], const float rw[3], XenosTextureChoice *out) {
  uint32_t q, b = t->base;
  const int perspective = rw[0] != 1.0f || rw[1] != 1.0f || rw[2] != 1.0f;
  XenosTextureReason r = xenos_texture_check(t, &q);
  double area, lambda = -1e30;
  memset(out, 0, sizeof *out);                                  /* r39's fields (chain, top, magFilter, bias) 0: no chain */
  if (r != XT_OK) return r;
  area = ((double)x[1] - x[0]) * ((double)y[2] - y[0]) - ((double)x[2] - x[0]) * ((double)y[1] - y[0]);
  if (area != 0 && perspective) {
    /* S = s/w, T = t/w and Q = 1/w are planes over the window; rho's upper bound over the triangle (perspectiveScale). */
    const double w = t->level[b].width, h = t->level[b].height;
    double S[3], T[3], g[3][2], sr[2] = {s[0], s[0]}, tr[2] = {tc[0], tc[0]}, qMin = rw[0];
    int i;
    for (i = 0; i < 3; i++) {
      if (!(rw[i] > 0)) return XT_PERSPECTIVE;
      S[i] = (double)s[i] * rw[i];
      T[i] = (double)tc[i] * rw[i];
      if (s[i] < sr[0]) sr[0] = s[i];
      if (s[i] > sr[1]) sr[1] = s[i];
      if (tc[i] < tr[0]) tr[0] = tc[i];
      if (tc[i] > tr[1]) tr[1] = tc[i];
      if (rw[i] < qMin) qMin = rw[i];
    }
    {
      const double *v[3] = {S, T, NULL};
      const double Q[3] = {rw[0], rw[1], rw[2]};
      v[2] = Q;
      for (i = 0; i < 3; i++) {                                  /* d/dx and d/dy of the plane through the corners' values */
        g[i][0] = ((v[i][1] - v[i][0]) * ((double)y[2] - y[0]) - (v[i][2] - v[i][0]) * ((double)y[1] - y[0])) / area;
        g[i][1] = (((double)x[1] - x[0]) * (v[i][2] - v[i][0]) - ((double)x[2] - x[0]) * (v[i][1] - v[i][0])) / area;
      }
    }
    {
      const double ax = perspectiveScale(g[0][0], g[1][0], g[2][0], sr, tr, w, h, qMin);
      const double ay = perspectiveScale(g[0][1], g[1][1], g[2][1], sr, tr, w, h, qMin);
      const double rho = ax > ay ? ax : ay;               /* at least rho anywhere on the triangle */
      if (rho > 0) lambda = log2(rho);
    }
  } else if (area != 0) {
    /* The texture coordinates are a plane over the window (w is 1): their constant derivatives, in texels of the base level. */
    const double w = t->level[b].width, h = t->level[b].height;
    const double dsdx = (((double)s[1] - s[0]) * ((double)y[2] - y[0]) - ((double)s[2] - s[0]) * ((double)y[1] - y[0])) / area;
    const double dsdy = (((double)x[1] - x[0]) * ((double)s[2] - s[0]) - ((double)x[2] - x[0]) * ((double)s[1] - s[0])) / area;
    const double dtdx = (((double)tc[1] - tc[0]) * ((double)y[2] - y[0]) - ((double)tc[2] - tc[0]) * ((double)y[1] - y[0])) / area;
    const double dtdy = (((double)x[1] - x[0]) * ((double)tc[2] - tc[0]) - ((double)x[2] - x[0]) * ((double)tc[1] - tc[0])) / area;
    const double ax = sqrt(dsdx * w * dsdx * w + dtdx * h * dtdx * h), ay = sqrt(dsdy * w * dsdy * w + dtdy * h * dtdy * h);
    const double rho = ax > ay ? ax : ay;
    if (rho > 0) lambda = log2(rho);
  }
  return fromLambda(t, unitBias, perspective, lambda, q, out);
}

/* choose_w's rule from the triangle's lambda (before the bias) on; r46s: also the memo's (xenos_texture_memo_start) */
static XenosTextureReason fromLambda(const XenosTextureInfo *t, float unitBias, int perspective, double lambda, uint32_t q,
                                     XenosTextureChoice *out) {
  const uint32_t b = t->base;
  uint32_t level, filter;
  double c, fraction = 0;
  XenosTextureReason r;
  lambda += (double)t->bias + unitBias;                         /* [guess: no limit on the bias] */
  if (lambda > t->maxLod) lambda = t->maxLod;
  if (lambda < t->minLod) lambda = t->minLod;
  c = t->magFilter == GL_LINEAR_ && (t->minFilter == GL_NEAREST_MIPMAP_NEAREST_ || t->minFilter == GL_NEAREST_MIPMAP_LINEAR_) ? 0.5 : 0;
  if (lambda <= c) {                                            /* magnification (under perspective: everywhere) */
    level = b;
    filter = t->magFilter == GL_LINEAR_;
  } else if (perspective && !(!mipmapped(t->minFilter) && (t->minFilter == GL_LINEAR_) == (t->magFilter == GL_LINEAR_))) {
    return XT_PERSPECTIVE;                                      /* the level or the filter could change across the triangle */
  } else if (!mipmapped(t->minFilter)) {
    level = b;
    filter = t->minFilter == GL_LINEAR_;
  } else if (t->minFilter == GL_NEAREST_MIPMAP_NEAREST_ || t->minFilter == GL_LINEAR_MIPMAP_NEAREST_) {
    if (lambda <= 0.5) level = b;
    else if (b + lambda <= q + 0.5) level = (uint32_t)ceil(b + lambda + 0.5) - 1;
    else level = q;
    filter = t->minFilter == GL_LINEAR_MIPMAP_NEAREST_;
  } else {
    if (b + lambda >= q) level = q;
    else {                                                    /* GL's d1 = floor(base + lambda), d2 = d1 + 1, frac(lambda) */
      level = b + (uint32_t)floor(lambda);
      fraction = lambda - floor(lambda);
    }
    filter = t->minFilter == GL_LINEAR_MIPMAP_LINEAR_;
  }
  out->level = level;
  out->level2 = fraction > 0 ? level + 1 : level;
  out->fraction = (float)fraction;
  out->filter = filter;
  out->lambda = (float)lambda;
  if ((r = clampMode(t, t->wrapS, filter, &out->clampS, &out->border)) != XT_OK ||
      (r = clampMode(t, t->wrapT, filter, &out->clampT, &out->border)) != XT_OK) return r;
  return XT_OK;
}

static int power2(uint32_t n) { return n != 0 && (n & (n - 1)) == 0; }

XenosTextureReason xenos_texture_choose_chain(const XenosTextureInfo *t, float unitBias, XenosTextureChoice *out) {
  uint32_t q, b = t->base, magLinear, minLinear;
  double bias;
  XenosTextureReason r = xenos_texture_check(t, &q);
  memset(out, 0, sizeof *out);
  if (r != XT_OK) return r;
  if (t->minFilter != GL_NEAREST_MIPMAP_NEAREST_ && t->minFilter != GL_LINEAR_MIPMAP_NEAREST_)
    return t->minFilter == GL_NEAREST_MIPMAP_LINEAR_ || t->minFilter == GL_LINEAR_MIPMAP_LINEAR_ ? XT_TRILINEAR : XT_FILTER;
  if (t->magFilter == GL_LINEAR_ && t->minFilter == GL_NEAREST_MIPMAP_NEAREST_) return XT_FILTER;   /* GL's switch at 0.5 */
  if (!power2(t->level[b].width) || !power2(t->level[b].height) || q - b > 13) return XT_SIZE;
  if (t->minLod > 0 || t->maxLod < (float)(q - b)) return XT_LOD;
  bias = (double)t->bias + unitBias;
  if (!(bias >= -16 && bias < 16)) return XT_LOD;
  magLinear = t->magFilter == GL_LINEAR_;
  minLinear = t->minFilter == GL_LINEAR_MIPMAP_NEAREST_;
  if ((r = clampMode(t, t->wrapS, magLinear | minLinear, &out->clampS, &out->border)) != XT_OK ||
      (r = clampMode(t, t->wrapT, magLinear | minLinear, &out->clampT, &out->border)) != XT_OK) return r;
  out->chain = 1;
  out->level = out->level2 = b;
  out->top = q;
  out->magFilter = magLinear;
  out->filter = minLinear;
  out->bias = (int32_t)floor(bias * 32 + 0.5);
  if (out->bias > 511) out->bias = 511;
  return XT_OK;
}

/* r46s: one drawing's texture chosen for many triangles (queue 171: xenos_texture_choose_w, its check, its square roots and its
   log2, and choose_chain were 7 % of Quake 3's main thread, for answers that under perspective depend on the triangle only
   through "lambda <= c"). */
void xenos_texture_cache_reset(XenosTextureCache *cache) { memset(cache, 0, sizeof *cache); }

/* r46x: exp2(x) through the cache (exactly exp2's value) */
static double cachedExp2(XenosTextureCache *cache, double x) {
  uint32_t i;
  double v;
  if (cache == NULL) return exp2(x);
  for (i = 0; i < XT_CACHE_ENTRIES; i++)
    if (cache->e[i].ready && cache->e[i].x == x) { cache->hits++; return cache->e[i].value; }
  cache->misses++;
  v = exp2(x);
  i = cache->nextE++ % XT_CACHE_ENTRIES;
  cache->e[i].ready = 1; cache->e[i].x = x; cache->e[i].value = v;
  return v;
}

void xenos_texture_memo_start(XenosTextureMemo *m, const XenosTextureInfo *t, float unitBias) {
  xenos_texture_memo_start_cached(m, t, unitBias, NULL, NULL);
}

void xenos_texture_memo_start_cached(XenosTextureMemo *m, const XenosTextureInfo *t, float unitBias, XenosTextureCache *cache,
                                     const uint32_t *checkedTop) {
  uint32_t q = checkedTop != NULL ? *checkedTop : 0;
  memset(m, 0, sizeof *m);
  m->t = t;
  m->unitBias = unitBias;
  m->cache = cache;
  m->check = checkedTop != NULL ? XT_OK : xenos_texture_check(t, &q);   /* r46x: the caller's check of the same info */
  if (m->check != XT_OK) return;
  m->top = q;
  /* under perspective the answer for "lambda <= c" and for "lambda > c": neither depends on the value of lambda (only out's
     lambda, which the caller zeroes and the memo leaves 0) */
  m->magR = fromLambda(t, unitBias, 1, -1e30, q, &m->mag);
  m->minR = fromLambda(t, unitBias, 1, 1e30, q, &m->min);
  m->mag.lambda = m->min.lambda = 0;
  m->biasSum = (double)t->bias + unitBias;
  m->c = t->magFilter == GL_LINEAR_ && (t->minFilter == GL_NEAREST_MIPMAP_NEAREST_ || t->minFilter == GL_NEAREST_MIPMAP_LINEAR_) ? 0.5 : 0;
  /* GL's clamp (lambda to [minLod, maxLod], minLod <= maxLod by the check) then "<= c": never if minLod > c, always if maxLod
     <= c, else exactly when the unclamped lambda is <= c */
  m->magNever = !(t->minLod <= m->c);
  m->magAlways = !m->magNever && t->maxLod <= m->c;
  /* unclamped lambda = log2(rho) + biasSum <= c exactly when rho squared <= 4^(c - biasSum); a bias beyond 1000 levels takes
     the full rule */
  m->bound = fabs(m->biasSum) < 1000 ? cachedExp2(cache, 2 * (m->c - m->biasSum)) : 0;
  m->fast = m->bound > 1e-300 && m->bound < 1e300;
}

XenosTextureReason xenos_texture_memo_choose_w(XenosTextureMemo *m, const float x[3], const float y[3], const float s[3],
                                               const float tc[3], const float rw[3], XenosTextureChoice *out) {
  const XenosTextureInfo *t = m->t;
  double area, rho2;
  int mag, i;
  if (m->check != XT_OK || (rw[0] == 1.0f && rw[1] == 1.0f && rw[2] == 1.0f))
    return xenos_texture_choose_w(t, m->unitBias, x, y, s, tc, rw, out);   /* a refusal or no perspective: the full rule */
  area = ((double)x[1] - x[0]) * ((double)y[2] - y[0]) - ((double)x[2] - x[0]) * ((double)y[1] - y[0]);
  if (area == 0) mag = !m->magNever;                            /* choose_w's lambda -1e30 */
  else {
    const double w = t->level[t->base].width, h = t->level[t->base].height;
    double S[3], T[3], g[3][2], sr[2] = {s[0], s[0]}, tr[2] = {tc[0], tc[0]}, qMin = rw[0], ax, ay, a, b;
    for (i = 0; i < 3; i++) {
      if (!(rw[i] > 0)) { memset(out, 0, sizeof *out); return XT_PERSPECTIVE; }   /* as choose_w */
      S[i] = (double)s[i] * rw[i];
      T[i] = (double)tc[i] * rw[i];
      if (s[i] < sr[0]) sr[0] = s[i];
      if (s[i] > sr[1]) sr[1] = s[i];
      if (tc[i] < tr[0]) tr[0] = tc[i];
      if (tc[i] > tr[1]) tr[1] = tc[i];
      if (rw[i] < qMin) qMin = rw[i];
    }
    if (m->magAlways || m->magNever) mag = m->magAlways;
    else {
      if (!m->fast) return xenos_texture_choose_w(t, m->unitBias, x, y, s, tc, rw, out);
      {
        const double *v[3] = {S, T, NULL};
        const double Q[3] = {rw[0], rw[1], rw[2]};
        v[2] = Q;
        for (i = 0; i < 3; i++) {
          g[i][0] = ((v[i][1] - v[i][0]) * ((double)y[2] - y[0]) - (v[i][2] - v[i][0]) * ((double)y[1] - y[0])) / area;
          g[i][1] = (((double)x[1] - x[0]) * (v[i][2] - v[i][0]) - ((double)x[2] - x[0]) * (v[i][1] - v[i][0])) / area;
        }
      }
      /* perspectiveScale squared, for d/dx and d/dy */
      a = maxOf(fabs(g[0][0] - sr[0] * g[2][0]), fabs(g[0][0] - sr[1] * g[2][0]));
      b = maxOf(fabs(g[1][0] - tr[0] * g[2][0]), fabs(g[1][0] - tr[1] * g[2][0]));
      ax = a * w * a * w + b * h * b * h;
      a = maxOf(fabs(g[0][1] - sr[0] * g[2][1]), fabs(g[0][1] - sr[1] * g[2][1]));
      b = maxOf(fabs(g[1][1] - tr[0] * g[2][1]), fabs(g[1][1] - tr[1] * g[2][1]));
      ay = a * w * a * w + b * h * b * h;
      rho2 = (ax > ay ? ax : ay) / (qMin * qMin);
      /* within a relative 1e-9 of the bound (rounding could decide), or not a finite positive number: the full rule */
      if (!(rho2 > 0 && rho2 < 1e300) || fabs(rho2 - m->bound) <= 1e-9 * m->bound)
        return xenos_texture_choose_w(t, m->unitBias, x, y, s, tc, rw, out);
      mag = rho2 < m->bound;
    }
  }
  *out = mag ? m->mag : m->min;
  return mag ? m->magR : m->minR;
}

XenosTextureReason xenos_texture_memo_choose_chain(XenosTextureMemo *m, XenosTextureChoice *out) {
  if (!m->chainDone) {
    m->chainR = xenos_texture_choose_chain(m->t, m->unitBias, &m->chain);
    m->chainDone = 1;
  }
  *out = m->chain;
  return m->chainR;
}

/* GL's lambda at barycentric b (with the choice's bias) is within band of a switch: 1, else 0. r46r: lambda = log2(rho) +
   bias / 32 is within band of a centre c exactly when rho squared lies strictly between 2^(2 (c - band - bias / 32)) and
   2^(2 (c + band - bias / 32)), so the caller gives those squared bounds once per triangle (centre 0, then k + 0.5 for each
   switch) and no square root or logarithm is taken per point (queue 171: sqrt and log2 here were 7 % of Quake 3's main
   thread). rho squared is the larger of the two squared lengths; 0, an infinity or a NaN is inside no bound. */
enum { kBandBounds = 16 };
static int bandAt(const double b[3], const double S[3], const double T[3], const float rw[3], double g[3][2], double w, double h,
                  const double lo[], const double hi[], uint32_t bounds) {
  const double q = b[0] * rw[0] + b[1] * rw[1] + b[2] * rw[2];
  const double ss = (b[0] * S[0] + b[1] * S[1] + b[2] * S[2]) / q, tt = (b[0] * T[0] + b[1] * T[1] + b[2] * T[2]) / q;
  const double dsdx = (g[0][0] - ss * g[2][0]) / q * w, dsdy = (g[0][1] - ss * g[2][1]) / q * w;
  const double dtdx = (g[1][0] - tt * g[2][0]) / q * h, dtdy = (g[1][1] - tt * g[2][1]) / q * h;
  const double rho2 = maxOf(dsdx * dsdx + dtdx * dtdx, dsdy * dsdy + dtdy * dtdy);
  uint32_t k;
  for (k = 0; k < bounds; k++)
    if (rho2 > lo[k] && rho2 < hi[k]) return 1;
  return 0;
}

/* r46u: the squared bounds of a choice and a band (r46r's, made per triangle there: queue 172, exp2 38 samples of 896) */
static uint32_t bandBounds(const XenosTextureChoice *c, double band, double lo[], double hi[]) {
  const uint32_t switches = c->top - c->level;
  uint32_t bounds = 0, k;
  for (k = 0; k <= switches && bounds < kBandBounds; k++) {   /* r46r: centre 0, then k - 0.5 for k = 1 .. switches */
    const double centre = k == 0 ? 0 : k - 0.5, b0 = c->bias / 32.0;
    lo[bounds] = exp2(2 * (centre - band - b0));
    hi[bounds] = exp2(2 * (centre + band - b0));
    bounds++;
  }
  return bounds;
}

static double bandShare(const XenosTextureInfo *t, const XenosTextureChoice *c, const float x[3], const float y[3],
                        const float s[3], const float tc[3], const float rw[3], const double lo[], const double hi[],
                        uint32_t bounds, double *area);

double xenos_texture_band_share(const XenosTextureInfo *t, const XenosTextureChoice *c, const float x[3], const float y[3],
                                const float s[3], const float tc[3], const float rw[3], double band, double *area) {
  double lo[kBandBounds], hi[kBandBounds];
  const double a = ((double)x[1] - x[0]) * ((double)y[2] - y[0]) - ((double)x[2] - x[0]) * ((double)y[1] - y[0]);
  if (a == 0) { *area = 0; return 0; }
  return bandShare(t, c, x, y, s, tc, rw, lo, hi, bandBounds(c, band, lo, hi), area);
}

/* r46u: the same with the bounds made once for the memo's chain choice and the band */
double xenos_texture_memo_band_share(XenosTextureMemo *m, const XenosTextureChoice *c, const float x[3], const float y[3],
                                     const float s[3], const float tc[3], const float rw[3], double band, double *area) {
  if (!m->boundsReady || m->boundsBand != band || m->boundsLevel != c->level || m->boundsTop != c->top || m->boundsBias != c->bias) {
    XenosTextureCache *k = m->cache;
    const uint32_t switches = c->top - c->level;
    uint32_t i = XT_CACHE_ENTRIES;
    if (k != NULL) {                                 /* r46x: bandBounds depends on the band, top - level and the bias only */
      for (i = 0; i < XT_CACHE_ENTRIES; i++)
        if (k->b[i].ready && k->b[i].band == band && k->b[i].switches == switches && k->b[i].bias == c->bias) break;
    }
    if (i < XT_CACHE_ENTRIES) {
      k->hits++;
      m->bounds = k->b[i].bounds;
      memcpy(m->lo, k->b[i].lo, sizeof m->lo);
      memcpy(m->hi, k->b[i].hi, sizeof m->hi);
    } else {
      m->bounds = bandBounds(c, band, m->lo, m->hi);
      if (k != NULL) {
        k->misses++;
        i = k->nextB++ % XT_CACHE_ENTRIES;
        k->b[i].ready = 1; k->b[i].band = band; k->b[i].switches = switches; k->b[i].bias = c->bias; k->b[i].bounds = m->bounds;
        memcpy(k->b[i].lo, m->lo, sizeof m->lo);
        memcpy(k->b[i].hi, m->hi, sizeof m->hi);
      }
    }
    m->boundsBand = band;
    m->boundsLevel = c->level;
    m->boundsTop = c->top;
    m->boundsBias = c->bias;
    m->boundsReady = 1;
  }
  return bandShare(m->t, c, x, y, s, tc, rw, m->lo, m->hi, m->bounds, area);
}

static double bandShare(const XenosTextureInfo *t, const XenosTextureChoice *c, const float x[3], const float y[3],
                        const float s[3], const float tc[3], const float rw[3], const double lo[], const double hi[],
                        uint32_t bounds, double *area) {
  const double w = t->level[c->level].width, h = t->level[c->level].height;
  const double a = ((double)x[1] - x[0]) * ((double)y[2] - y[0]) - ((double)x[2] - x[0]) * ((double)y[1] - y[0]);
  double S[3], T[3], Q[3], g[3][2], inside = 0;
  const double *v[3];
  int i, j, n;
  *area = fabs(a) / 2;
  if (a == 0) return 0;
  for (i = 0; i < 3; i++) { S[i] = (double)s[i] * rw[i]; T[i] = (double)tc[i] * rw[i]; Q[i] = rw[i]; }
  v[0] = S; v[1] = T; v[2] = Q;
  for (i = 0; i < 3; i++) {
    g[i][0] = ((v[i][1] - v[i][0]) * ((double)y[2] - y[0]) - (v[i][2] - v[i][0]) * ((double)y[1] - y[0])) / a;
    g[i][1] = (((double)x[1] - x[0]) * (v[i][2] - v[i][0]) - ((double)x[2] - x[0]) * (v[i][1] - v[i][0])) / a;
  }
  /* the centroids of the n x n equal sub-triangles of the triangle's lattice of order n, n from 2 to 8 by area (one point
     per 100 pixels or so) */
  n = (int)ceil(sqrt(*area / 100));
  if (n < 2) n = 2;
  if (n > 8) n = 8;
  for (i = 0; i < n; i++)
    for (j = 0; i + j < n; j++) {
      const double up[3] = {(i + 1 / 3.0) / n, (j + 1 / 3.0) / n, (n - 1 - i - j + 1 / 3.0) / n};
      inside += bandAt(up, S, T, rw, g, w, h, lo, hi, bounds);
      if (i + j < n - 1) {
        const double down[3] = {(i + 2 / 3.0) / n, (j + 2 / 3.0) / n, (n - 2 - i - j + 2 / 3.0) / n};
        inside += bandAt(down, S, T, rw, g, w, h, lo, hi, bounds);
      }
    }
  return inside / ((double)n * n);
}

uint32_t xenos_texture_chain_offset(uint32_t width, uint32_t height, uint32_t k) {
  uint32_t offset = 0, i;
  for (i = 1; i < k; i++) {
    const uint32_t w = width >> i ? width >> i : 1, h = height >> i ? height >> i : 1;
    offset += (xenos_texture_bytes(w, h) + 4095) & ~4095u;
  }
  return offset;
}

uint32_t xenos_texture_chain_bytes(uint32_t width, uint32_t height) {
  /* the checker's bound: every level 1 to 13 of whole 32 x 32 tiles, its rows at least the base pitch >> level */
  const uint32_t pitch = xenos_texture_pitch(width);
  uint32_t bytes = 0, i;
  for (i = 1; i < 14; i++) {
    uint32_t w = width >> i ? width >> i : 1, row = (w + 31) & ~31u;
    const uint32_t h = height >> i ? height >> i : 1;
    if ((pitch >> i) > row) row = pitch >> i;
    bytes += row * ((h + 31) & ~31u) * 4;
  }
  return (bytes + 4095) & ~4095u;
}

void xenos_texture_fetch_chain(uint32_t gpu, uint32_t mip, uint32_t width, uint32_t height, const XenosTextureChoice *c, uint32_t out[6]) {
  /* As xenos_texture_fetch, with the magnification and minification filters apart, the mip filter point (0), the levels 0 to
     top - base (dword 4, bits 2-5 and 6-9), the LOD bias (dword 4, bits 12-21, 5 fractional bits), the mip address (dword 5,
     bits 12-31), packed_mips 0 (Xenia's xenos.h; guesses) */
  out[0] = 1u << 31 | (xenos_texture_pitch(width) >> 5) << 22 | (c->clampT & 7) << 13 | (c->clampS & 7) << 10;
  out[1] = (gpu & 0xFFFFF000u) | 6;
  out[2] = (height - 1) << 13 | (width - 1);
  out[3] = 1u << 1 | 2u << 4 | 3u << 7 | 0u << 10 | (c->magFilter & 1) << 19 | (c->filter & 1) << 21;
  out[4] = ((c->top - c->level) & 15) << 6 | ((uint32_t)c->bias & 0x3FF) << 12;
  out[5] = (mip & 0xFFFFF000u) | 0x00000200 | (c->border & 1);   /* r42: the border colour (Xenia: dword 5 bits 0-1) */
}

void xenos_texture_fetch(uint32_t gpu, uint32_t width, uint32_t height, const XenosTextureChoice *c, uint32_t out[6]) {
  /* As libxenos' texture() for a tiled ARGB surface (format 6, byte order 0, channels Y Z W X), with GL's clamp modes and one
     filter for magnification and minification (the level is chosen already, so the GPU's own choice must not matter). */
  out[0] = 1u << 31 | (xenos_texture_pitch(width) >> 5) << 22 | (c->clampT & 7) << 13 | (c->clampS & 7) << 10;
  out[1] = (gpu & 0xFFFFF000u) | 6;
  out[2] = (height - 1) << 13 | (width - 1);
  out[3] = 1u << 1 | 2u << 4 | 3u << 7 | 0u << 10 | (c->filter & 1) << 19 | (c->filter & 1) << 21;
  out[4] = 0;
  out[5] = 0x00000200 | (c->border & 1);                        /* r42: the border colour (Xenia: dword 5 bits 0-1) */
}
