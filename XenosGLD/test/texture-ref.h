/*
 * texture-ref.h: GL's texturing, written for XenosGLD's host tests from the specifications (GL 1.5 tables 3.5, 3.8 to 3.13, 3.15,
 * 3.22 and 3.23; GL 2.0 section 3.8.8), not from xenos_texture.c or xenos_fragment.c: the texels of each format, type and base,
 * GLEngine's container (run g05r), the wrap modes with GL_CLAMP's border, GL's level and filter per pixel, nearest and linear
 * sampling, the texture environment; rectangle textures by ARB_texture_rectangle (coordinates in texels). Included by test-texture.c and test-raster.c after their rnd().
 */
#ifndef texture_ref_h
#define texture_ref_h
typedef struct { uint32_t format, type, bytes; } Source;
static const Source kSources[] = {
  {0x1906, 0x1401, 1}, {0x1909, 0x1401, 1}, {0x190a, 0x1401, 2}, {0x1907, 0x1401, 3}, {0x1908, 0x1401, 4}, {0x80e1, 0x1401, 4},
  {0x1907, 0x8363, 2}, {0x1907, 0x8364, 2}, {0x1908, 0x8033, 2}, {0x1908, 0x8034, 2}, {0x1908, 0x8035, 4}, {0x1908, 0x8365, 2},
  {0x1908, 0x8366, 2}, {0x1908, 0x8367, 4}, {0x80e1, 0x8033, 2}, {0x80e1, 0x8034, 2}, {0x80e1, 0x8035, 4}, {0x80e1, 0x8365, 2},
  {0x80e1, 0x8366, 2}, {0x80e1, 0x8367, 4}};
enum { kSourceCount = sizeof kSources / sizeof kSources[0] };
static const uint32_t kInternal[XT_BASES] = {0x803c, 0x8040, 0x8045, 0x804b, 0x8051, 0x8058};   /* one internal format per base */

static uint32_t to8(uint32_t v, uint32_t max) { return (uint32_t)floor(v * 255.0 / max + 0.5); }

/* R, G, B, A (0 to 255) of a pixel, by GL's tables for each type. */
static void decode(const Source *src, const uint8_t *p, uint32_t c[4]) {
  const uint32_t h = (uint32_t)p[0] << 8 | p[1], w = (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
  uint32_t f[4] = {0, 0, 0, 0};          /* the fields in the format's order */
  c[0] = c[1] = c[2] = 0; c[3] = 255;
  switch (src->type) {
    case 0x1401: f[0] = p[0]; f[1] = p[1]; f[2] = p[2]; f[3] = p[3]; break;
    case 0x8363: f[0] = to8(h >> 11, 31); f[1] = to8(h >> 5 & 63, 63); f[2] = to8(h & 31, 31); break;          /* 5_6_5 */
    case 0x8364: f[0] = to8(h & 31, 31); f[1] = to8(h >> 5 & 63, 63); f[2] = to8(h >> 11, 31); break;          /* 5_6_5_REV */
    case 0x8033: f[0] = (h >> 12) * 17; f[1] = (h >> 8 & 15) * 17; f[2] = (h >> 4 & 15) * 17; f[3] = (h & 15) * 17; break;
    case 0x8365: f[0] = (h & 15) * 17; f[1] = (h >> 4 & 15) * 17; f[2] = (h >> 8 & 15) * 17; f[3] = (h >> 12) * 17; break;
    case 0x8034: f[0] = to8(h >> 11, 31); f[1] = to8(h >> 6 & 31, 31); f[2] = to8(h >> 1 & 31, 31); f[3] = (h & 1) * 255; break;
    case 0x8366: f[0] = to8(h & 31, 31); f[1] = to8(h >> 5 & 31, 31); f[2] = to8(h >> 10 & 31, 31); f[3] = (h >> 15) * 255; break;
    case 0x8035: f[0] = w >> 24; f[1] = w >> 16 & 255; f[2] = w >> 8 & 255; f[3] = w & 255; break;
    case 0x8367: f[0] = w & 255; f[1] = w >> 8 & 255; f[2] = w >> 16 & 255; f[3] = w >> 24; break;
  }
  switch (src->format) {
    case 0x1906: c[3] = f[0]; break;
    case 0x1909: c[0] = f[0]; break;
    case 0x190a: c[0] = f[0]; c[3] = f[1]; break;
    case 0x1907: c[0] = f[0]; c[1] = f[1]; c[2] = f[2]; break;
    case 0x1908: c[0] = f[0]; c[1] = f[1]; c[2] = f[2]; c[3] = f[3]; break;
    case 0x80e1: c[2] = f[0]; c[1] = f[1]; c[0] = f[2]; c[3] = f[3]; break;
  }
}

/* The texel (R, G, B, A) GL's texture holds for a base (table 3.15), packed ARGB. */
static uint32_t texel(const Source *src, int base, const uint8_t *p) {
  uint32_t c[4], r, g, b, a;
  decode(src, p, c);
  switch (base) {
    case XT_ALPHA: r = g = b = 0; a = c[3]; break;
    case XT_LUMINANCE: r = g = b = c[0]; a = 255; break;
    case XT_LUMINANCE_ALPHA: r = g = b = c[0]; a = c[3]; break;
    case XT_INTENSITY: r = g = b = a = c[0]; break;
    case XT_RGB: r = c[0]; g = c[1]; b = c[2]; a = 255; break;
    default: r = c[0]; g = c[1]; b = c[2]; a = c[3]; break;
  }
  return a << 24 | r << 16 | g << 8 | b;
}

typedef struct {
  uint32_t width, height, levels, base, maxLevel, minFilter, magFilter, wrapS, wrapT, internal;
  const Source *source;
  int client;
  float minLod, maxLod, bias, border[4];
  uint8_t *picture[XT_MAX_LEVELS];
  uint32_t pictureBase;                    /* the container gives level k's picture as the address pictureBase + k + 1 */
  uint32_t row[XT_MAX_LEVELS];
  int rectangle;                           /* GL_TEXTURE_RECTANGLE_EXT: coordinates in texels (ARB_texture_rectangle), one level */
} Texture;

static void put16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void put32(uint8_t *p, uint32_t v) { put16(p, v >> 16); put16(p + 2, v); }
static void putReal(uint8_t *p, float v) { uint32_t w; memcpy(&w, &v, 4); put32(p, w); }

/* The container; picture addresses are pictureBase plus the index of the level plus one (the reader keeps them as words). */
static uint32_t gRevisionBase;   /* r46: added to every level's revision (test-raster raises it per texture made, so a texture
                                    made again with other texels never repeats a revision, as GLEngine's counters) */
static void container(const Texture *t, uint8_t c[0x800]) {
  memset(c, 0xEE, 0x800);
  put16(c + 0x44, t->wrapS); put16(c + 0x46, t->wrapT); put16(c + 0x4a, t->minFilter); put16(c + 0x4c, t->magFilter);
  for (int k = 0; k < 4; k++) putReal(c + 0x50 + 4 * k, t->border[k]);
  putReal(c + 0x64, t->minLod); putReal(c + 0x68, t->maxLod); putReal(c + 0x6c, t->bias);
  put16(c + 0x70, t->base); put16(c + 0x72, t->maxLevel); put16(c + 0x88, t->internal);
  for (uint32_t k = 0; k < XT_MAX_LEVELS; k++) {
    uint8_t *l = c + 0xd4 + 0x18 * k;
    memset(l, 0, 0x18);
    if (k >= t->levels) continue;
    put32(l, 1000 + k + gRevisionBase);
    put16(l + 4, t->width >> k ? t->width >> k : 1); put16(l + 6, t->height >> k ? t->height >> k : 1);
    put32(l + 8, (uint32_t)t->client);
    put16(l + 0xc, t->row[k]); put16(l + 0xe, t->height >> k ? t->height >> k : 1);
    put16(l + 0x10, t->source->format); put16(l + 0x12, t->source->type);
    put32(l + 0x14, t->pictureBase + k + 1);
  }
}

/* GL 2.0's wrap of a texel index (section 3.8.8). */
static int wrapIndex(int i, int size, uint32_t wrap) {
  if (wrap == 0x2901) return ((i % size) + size) % size;
  if (wrap == 0x8370) {
    const int m = ((i % (2 * size)) + 2 * size) % (2 * size) - size;
    return size - 1 - (m >= 0 ? m : -(1 + m));
  }
  return i < 0 ? 0 : i >= size ? size - 1 : i;      /* CLAMP_TO_EDGE (and CLAMP with nearest) */
}

typedef struct { int width, height; uint32_t *texels; uint32_t border; } Level;     /* ARGB by row; the border colour */

/* A texel of a level, or the border colour for GL_CLAMP's indices outside the image (GL 2.0 section 3.8.8, linear). */
static uint32_t texelOf(const Level *l, int i, int j, uint32_t wrapS, uint32_t wrapT) {
  if ((wrapS == 0x2900 && (i < 0 || i >= l->width)) || (wrapT == 0x2900 && (j < 0 || j >= l->height))) return l->border;
  return l->texels[wrapIndex(j, l->height, wrapT) * l->width + wrapIndex(i, l->width, wrapS)];
}

/* GL's sample of a level at (u, v) in texels; *edge set when a choice lies within 1e-6 of a boundary. */
static uint32_t sampleLevel(const Level *l, double u, double v, int linear, uint32_t wrapS, uint32_t wrapT, int *edge) {
  if (!linear) {
    /* the model, as the GPU, hands the coordinates on as 32-bit floats: a boundary is one within four of their steps */
    if (fabs(u - floor(u + 0.5)) < 1e-6 + fabs(u) * 4.8e-7 || fabs(v - floor(v + 0.5)) < 1e-6 + fabs(v) * 4.8e-7) *edge = 1;
    return l->texels[wrapIndex((int)floor(v), l->height, wrapT) * l->width + wrapIndex((int)floor(u), l->width, wrapS)];
  }
  {
    /* GL_CLAMP clamps the coordinate to [0, 1] first; its indices outside the image take the border colour. */
    if (wrapS == 0x2900) u = u < 0 ? 0 : u > l->width ? l->width : u;
    if (wrapT == 0x2900) v = v < 0 ? 0 : v > l->height ? l->height : v;
    const double a = u - 0.5 - floor(u - 0.5), b = v - 0.5 - floor(v - 0.5);
    const int i0 = (int)floor(u - 0.5), j0 = (int)floor(v - 0.5);
    const uint32_t t00 = texelOf(l, i0, j0, wrapS, wrapT), t10 = texelOf(l, i0 + 1, j0, wrapS, wrapT);
    const uint32_t t01 = texelOf(l, i0, j0 + 1, wrapS, wrapT), t11 = texelOf(l, i0 + 1, j0 + 1, wrapS, wrapT);
    uint32_t out = 0;
    for (unsigned shift = 0; shift < 32; shift += 8) {
      const double c = (1 - a) * (1 - b) * (t00 >> shift & 255) + a * (1 - b) * (t10 >> shift & 255) + (1 - a) * b * (t01 >> shift & 255) + a * b * (t11 >> shift & 255);
      if (fabs(c - floor(c) - 0.5) < 1e-4) *edge = 1;            /* rounding of exactly one half: either way */
      out |= (uint32_t)floor(c + 0.5) << shift;
    }
    return out;
  }
}

/* r39: how close lambda may come to a switch (magnification, a level) before the pixel is not compared: 1e-6 (rounding) as
   before; a test of the GPU's own level choice (mipmaps gpu) widens it, as the hardware's lambda is not GL's exactly. */
static double gRefLambdaBand = 1e-6;
static unsigned gRefBandPixels;              /* pixels inside a wider band */

/* GL's texel for one pixel; returns 0 if GL samples two levels (trilinear: referenceTexel), *edge on a boundary. */
static int reference(const Texture *t, const Level *levels, uint32_t q, float unitBias, double s, double tc, double dsdx, double dsdy,
                     double dtdx, double dtdy, uint32_t *out, int *edge) {
  /* a rectangle's u and v are s and t themselves, and so is rho's (ARB_texture_rectangle) */
  const double w = t->rectangle ? 1 : levels[t->base].width, h = t->rectangle ? 1 : levels[t->base].height;
  const double rho = fmax(hypot(dsdx * w, dtdx * h), hypot(dsdy * w, dtdy * h));
  double lambda = (rho > 0 ? log2(rho) : -1e30) + t->bias + unitBias;
  int level, linear;
  const int mipNearest = t->minFilter == 0x2700 || t->minFilter == 0x2701, mipLinear = t->minFilter == 0x2702 || t->minFilter == 0x2703;
  const double c = t->magFilter == 0x2601 && (t->minFilter == 0x2700 || t->minFilter == 0x2702) ? 0.5 : 0;
  lambda = lambda > t->maxLod ? t->maxLod : lambda < t->minLod ? t->minLod : lambda;
  if (fabs(lambda - c) < 1e-6) *edge = 1;
  if (gRefLambdaBand > 1e-6 && (mipNearest || mipLinear) && fabs(lambda - c) < gRefLambdaBand) { *edge = 1; gRefBandPixels++; }
  if (lambda <= c) { level = (int)t->base; linear = t->magFilter == 0x2601; }
  else if (!mipNearest && !mipLinear) { level = (int)t->base; linear = t->minFilter == 0x2601; }
  else if (mipNearest) {
    if (fabs(lambda - 0.5) < 1e-6 || fabs(t->base + lambda + 0.5 - floor(t->base + lambda + 0.5)) < 1e-6) *edge = 1;
    if (gRefLambdaBand > 1e-6 && lambda > 0.5 - gRefLambdaBand && t->base + lambda < q + 0.5 + gRefLambdaBand) {
      const double x = t->base + lambda + 0.5;
      if (fabs(lambda - 0.5) < gRefLambdaBand || fabs(x - floor(x + 0.5)) < gRefLambdaBand) { *edge = 1; gRefBandPixels++; }
    }
    level = lambda <= 0.5 ? (int)t->base : t->base + lambda <= q + 0.5 ? (int)ceil(t->base + lambda + 0.5) - 1 : (int)q;
    linear = t->minFilter == 0x2701;
  } else {
    if (t->base + lambda >= q) level = (int)q;
    else if (lambda == floor(lambda)) level = (int)(t->base + lambda);
    else return 0;
    linear = t->minFilter == 0x2703;
  }
  {
    const Level *l = &levels[level];
    *out = t->rectangle ? sampleLevel(l, s, tc, linear, t->wrapS, t->wrapT, edge)
                        : sampleLevel(l, s * l->width, tc * l->height, linear, t->wrapS, t->wrapT, edge);
  }
  return 1;
}

/* GL's texel for one pixel, R, G, B, A from 0 to 255 (not rounded: trilinear's blend of two levels, GL 2.0 3.8.8,
   (1 - frac(lambda)) tau1 + frac(lambda) tau2, each level's sample rounded to 8 bits as the model's); *edge on a boundary. */
static void referenceTexel(const Texture *t, const Level *levels, uint32_t q, float unitBias, double s, double tc, double dsdx,
                           double dsdy, double dtdx, double dtdy, double out[4], int *edge) {
  const double w = t->rectangle ? 1 : levels[t->base].width, h = t->rectangle ? 1 : levels[t->base].height;
  const double rho = fmax(hypot(dsdx * w, dtdx * h), hypot(dsdy * w, dtdy * h));
  double lambda = (rho > 0 ? log2(rho) : -1e30) + t->bias + unitBias;
  const int mipLinear = t->minFilter == 0x2702 || t->minFilter == 0x2703;
  const double c = t->magFilter == 0x2601 && (t->minFilter == 0x2700 || t->minFilter == 0x2702) ? 0.5 : 0;
  lambda = lambda > t->maxLod ? t->maxLod : lambda < t->minLod ? t->minLod : lambda;
  if (mipLinear && lambda > c && t->base + lambda < q) {
    const int d1 = (int)t->base + (int)floor(lambda), linear = t->minFilter == 0x2703;
    const double f = lambda - floor(lambda);
    const uint32_t a = sampleLevel(&levels[d1], s * levels[d1].width, tc * levels[d1].height, linear, t->wrapS, t->wrapT, edge);
    const uint32_t b = sampleLevel(&levels[d1 + 1], s * levels[d1 + 1].width, tc * levels[d1 + 1].height, linear, t->wrapS, t->wrapT, edge);
    if (fabs(lambda - c) < 1e-6) *edge = 1;
    for (int k = 0; k < 4; k++) {
      const unsigned shift = k == 3 ? 24 : 16 - 8 * k;
      out[k] = (1 - f) * (a >> shift & 255) + f * (b >> shift & 255);
    }
    return;
  }
  {
    uint32_t texel = 0;
    reference(t, levels, q, unitBias, s, tc, dsdx, dsdy, dtdx, dtdy, &texel, edge);
    for (int k = 0; k < 4; k++) out[k] = texel >> (k == 3 ? 24 : 16 - 8 * k) & 255;
  }
}

/* GL's texture environment for unit 0 (tables 3.22 and 3.23) by GL's base: f the fragment's colour, t the texel as the base makes
   it ((0, 0, 0, A), (L, L, L, 1), (L, L, L, A), (I, I, I, I), (R, G, B, 1), RGBA), c the environment colour; 0 to 1. DECAL is
   given for RGB and RGBA only (GL leaves it undefined for the others). */
static inline double clampUnit(double v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static inline void environment(uint32_t mode, int base, const double f[4], const double t[4], const double c[4], double out[4]) {
  const int hasColour = base != XT_ALPHA, hasAlpha = base == XT_ALPHA || base == XT_LUMINANCE_ALPHA || base == XT_RGBA;
  for (int k = 0; k < 3; k++) {
    if (!hasColour) { out[k] = f[k]; continue; }
    switch (mode) {
      case 0x1e01: out[k] = t[k]; break;                                  /* REPLACE */
      case 0x2100: out[k] = f[k] * t[k]; break;                           /* MODULATE */
      case 0x2101: out[k] = base == XT_RGB ? t[k] : f[k] * (1 - t[3]) + t[k] * t[3]; break;   /* DECAL */
      case 0x0be2: out[k] = f[k] * (1 - t[k]) + c[k] * t[k]; break;       /* BLEND */
      default: out[k] = clampUnit(f[k] + t[k]); break;                   /* ADD */
    }
  }
  if (base == XT_INTENSITY) {
    switch (mode) {
      case 0x1e01: out[3] = t[3]; break;
      case 0x2100: out[3] = f[3] * t[3]; break;
      case 0x0be2: out[3] = f[3] * (1 - t[3]) + c[3] * t[3]; break;
      default: out[3] = clampUnit(f[3] + t[3]); break;
    }
  } else if (!hasAlpha || mode == 0x2101) {
    out[3] = f[3];
  } else {
    out[3] = mode == 0x1e01 ? t[3] : f[3] * t[3];
  }
}

/* ---- S3TC (2026-12-27): the four formats of EXT_texture_compression_s3tc, written from the extension's own text (its
   section "S3TC Compressed Texture Image Formats", read at registry.khronos.org on 2026-12-27), not from xenos_texture.c.
   What the text gives: a block is c0_lo c0_hi c1_lo c1_hi bits_0 .. bits_3; color0 = c0_lo + c0_hi * 256 (color1 alike),
   unpacked as UNSIGNED_SHORT_5_6_5; code(x,y) = bits[2*(4*y+x)+1 .. 2*(4*y+x)]; with color0 > color1 the codes are RGB0, RGB1,
   (2*RGB0+RGB1)/3, (RGB0+2*RGB1)/3, else RGB0, RGB1, (RGB0+RGB1)/2, BLACK; RGB DXT1 is opaque, RGBA DXT1 has alpha 0.0 where
   color0 <= color1 and the code is 3; DXT3 is 8 bytes of alpha (4 bits a texel, alpha(x,y) / 15) and then an RGB block whose
   "two code bits always use the non-transparent encodings"; DXT5 is alpha0 alpha1 bits_0 .. bits_5 (3 bits a texel; six
   steps between the two with alpha0 > alpha1, else four steps, then 0.0 and 1.0) and the same RGB block; an image is
   ceil(w/4) * ceil(h/4) blocks, and texels of a block outside the image are "irrelevant and undefined". The text gives no
   rounding rule. The rule here is the one measured on the G5 on 2026-12-27 where its two renderers agree, and the nearest
   value where they do not: an end colour is each field with its top bits repeated below it (5 bits: 8 v + floor(v / 4);
   6 bits: 4 v + floor(v / 16)); a code between the ends is the fraction of the two 8-bit ends rounded to the nearest (a half
   up); an alpha step of DXT5 is the fraction of alpha0 and alpha1 rounded to the nearest; DXT3's alpha is alpha / 15. ---- */
static uint32_t dxtBlockBytes(uint32_t format) { return format == 0x83f0 || format == 0x83f1 ? 8 : 16; }
static uint32_t dxtImageBytes(uint32_t format, uint32_t w, uint32_t h) {
  return (uint32_t)(ceil(w / 4.0) * ceil(h / 4.0)) * dxtBlockBytes(format);
}
/* numerator / denominator of full scale as 8 bits; one correctly rounded division, so an exact half stays a half */
static uint32_t dxt8(double numerator, double denominator) { return (uint32_t)floor(255.0 * numerator / denominator + 0.5); }
/* an end colour's field (5 or 6 bits) as 8 bits, its top bits repeated below it */
static double dxtEnd(double field, double max) { return max == 31 ? 8 * field + floor(field / 4) : 4 * field + floor(field / 16); }
/* a fraction of 8-bit values to the nearest, a half up */
static uint32_t dxtNear(double numerator, double denominator) { return (uint32_t)floor(numerator / denominator + 0.5); }

/* R, G, B, A (0 to 255) of texel (x, y) of a compressed image width texels wide. */
static void dxtTexel(uint32_t format, const uint8_t *image, uint32_t width, uint32_t x, uint32_t y, uint32_t c[4]) {
  const uint32_t blockBytes = dxtBlockBytes(format);
  const uint8_t *block = image + ((y / 4) * (uint32_t)ceil(width / 4.0) + x / 4) * blockBytes;
  const uint8_t *rgb = blockBytes == 16 ? block + 8 : block;
  const uint32_t color0 = rgb[0] + rgb[1] * 256u, color1 = rgb[2] + rgb[3] * 256u;
  const uint32_t bits = rgb[4] + 256u * (rgb[5] + 256u * (rgb[6] + 256u * rgb[7]));
  const uint32_t at = 4 * (y % 4) + x % 4, code = bits >> (2 * at) & 3;
  const double f0[3] = {color0 >> 11, color0 >> 5 & 63, color0 & 31}, f1[3] = {color1 >> 11, color1 >> 5 & 63, color1 & 31};
  const double max[3] = {31, 63, 31};
  const int opaque = format == 0x83f2 || format == 0x83f3 || color0 > color1;
  for (int k = 0; k < 3; k++) {
    const double e0 = dxtEnd(f0[k], max[k]), e1 = dxtEnd(f1[k], max[k]);
    if (code == 0) c[k] = (uint32_t)e0;
    else if (code == 1) c[k] = (uint32_t)e1;
    else if (opaque) c[k] = code == 2 ? dxtNear(2 * e0 + e1, 3) : dxtNear(e0 + 2 * e1, 3);
    else c[k] = code == 2 ? dxtNear(e0 + e1, 2) : 0;
  }
  c[3] = 255;
  if (format == 0x83f1 && !opaque && code == 3) c[3] = 0;
  if (format == 0x83f2) {
    uint64_t alpha = 0;                                         /* a0 + 256 * (a1 + 256 * (...)) */
    for (int k = 7; k >= 0; k--) alpha = alpha * 256 + block[k];
    c[3] = dxt8((double)(alpha >> (4 * at) & 15), 15);
  }
  if (format == 0x83f3) {
    const double alpha0 = block[0], alpha1 = block[1];
    uint64_t abits = 0;                                         /* bits_0 + 256 * (bits_1 + ...), block[2] to block[7] */
    uint32_t acode;
    for (int k = 7; k >= 2; k--) abits = abits * 256 + block[k];
    acode = (uint32_t)(abits >> (3 * at) & 7);
    if (acode == 0) c[3] = block[0];
    else if (acode == 1) c[3] = block[1];
    else if (alpha0 > alpha1) c[3] = dxt8((8.0 - acode) * alpha0 + (acode - 1.0) * alpha1, 7 * 255.0);
    else if (acode < 6) c[3] = dxt8((6.0 - acode) * alpha0 + (acode - 1.0) * alpha1, 5 * 255.0);
    else c[3] = acode == 6 ? 0 : 255;
  }
}

/* The texel word GL's texture holds for a base (table 3.15), packed ARGB, as texel() above. */
static uint32_t dxtWord(uint32_t format, int base, const uint8_t *image, uint32_t width, uint32_t x, uint32_t y) {
  uint32_t c[4], r, g, b, a;
  dxtTexel(format, image, width, x, y, c);
  switch (base) {
    case XT_ALPHA: r = g = b = 0; a = c[3]; break;
    case XT_LUMINANCE: r = g = b = c[0]; a = 255; break;
    case XT_LUMINANCE_ALPHA: r = g = b = c[0]; a = c[3]; break;
    case XT_INTENSITY: r = g = b = a = c[0]; break;
    case XT_RGB: r = c[0]; g = c[1]; b = c[2]; a = 255; break;
    default: r = c[0]; g = c[1]; b = c[2]; a = c[3]; break;
  }
  return a << 24 | r << 16 | g << 8 | b;
}
#endif
