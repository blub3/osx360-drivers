/*
 * xenos_2d.h
 * libxenos: 2D operations on tiled 32-bit surfaces (GPU plan step 2.5): fill, copy, alpha compositing. Portable C99.
 *
 * An operation is recorded in chunks (rows of 32 x 32 blocks that fit in EDRAM). Chunks can be recorded into one
 * batch or into one batch each. EDRAM contents do not survive a batch, so a chunk is complete in itself.
 */

#ifndef xenos_2d_h
#define xenos_2d_h

#include <stdint.h>
#include "xenos_cmd.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Pixel formats of sources (measured with xenos-test formats, GPU plan step 2.5): byte order in CPU memory. */
typedef enum {
  XENOS_2D_TILED = 0,                /* a tiled surface of 32-bit ARGB words */
  XENOS_2D_ARGB,                     /* linear, 32-bit ARGB words */
  XENOS_2D_BGRA,                     /* linear, bytes B G R A */
  XENOS_2D_RGB565,                   /* linear, 16-bit words */
  XENOS_2D_XRGB1555,                 /* linear, 16-bit words, the top bit is ignored */
  XENOS_2D_SCANOUT                   /* tiled, with the scanout's native byte order */
} Xenos2DFormat;

/* A surface. Tiled: pitch in pixels a multiple of 32, rows up to whole blocks of 32. Linear (sources only): pitch in
   pixels, a row a multiple of 256 bytes, rows as they are. */
typedef struct {
  uint32_t gpu;                      /* 4 KiB aligned */
  uint32_t width, height, pitch, rows;
  Xenos2DFormat format;
} Xenos2DSurface;

typedef struct { uint32_t left, top, right, bottom; } Xenos2DRect;   /* right and bottom exclusive */

typedef enum { XENOS_2D_FILL = 0, XENOS_2D_COPY = 1 } Xenos2DKind;
/* How the source is combined with the destination. */
typedef enum {
  XENOS_2D_REPLACE = 0,
  XENOS_2D_STRAIGHT = 1,             /* source-over, straight alpha */
  XENOS_2D_PREMULTIPLIED = 2         /* source-over, premultiplied alpha */
} Xenos2DMode;

typedef struct {
  Xenos2DKind kind;
  Xenos2DMode mode;
  Xenos2DSurface dst, src;           /* src for copies */
  Xenos2DRect rect;                  /* in dst; for a copy the same size in src at (srcX, srcY) */
  uint32_t color;                    /* ARGB, for fills */
  uint32_t srcX, srcY;
  uint32_t fade;                     /* copies, not STRAIGHT: all four channels of the source times (255 - fade) / 255; 0 to 255 */
  int alphaTest;                     /* accept alpha greater than zero; requires unfaded 32-bit sources */
  /* C2 (GPU plan step 4.3): a stretched copy. src then holds just the texels it needs (width x height), sampled at each pixel
     centre at s = s0 + (x + 0.5 - rect.left) * ds, t = t0 + (y + 0.5 - rect.top) * dt (in texels, 0 at src's left and top
     edges), clamped to src's edges; linear: GL's bilinear filtering (u = s - 0.5), else nearest. srcX, srcY are not used. */
  int scaled, linear;
  float s0, t0, ds, dt;
  /* r12: a warp, a stretched copy (scaled and linear, through the filter shader only) onto a quad of any shape, drawn as the
     GLD's CPU path draws it (xenos_cpu_draw): two triangles (0,1,2) and (0,2,3), the pixels whose centres are inside by its edge
     rule, s and t interpolated without perspective (w is not used). The corners are in a picture of warpHeight rows whose top
     left pixel is (warpLeft, warpTop) in dst: wx from its left, wy from its BOTTOM, as GL's window coordinates; ws, wt in the
     texture's texels, of which src holds those from (warpS, warpT) on. rect bounds what is drawn; s0 .. dt are not used. */
  int warp;
  float wx[4], wy[4], ws[4], wt[4];
  int32_t warpLeft, warpTop;
  uint32_t warpHeight;
  float warpS, warpT;
} Xenos2DOp;

/* Off by default (0: an operation with fade has no chunks). Passed on the Xbox on 2026-12-01 with faded PREMULTIPLIED pixels at most 2 off; the first way of writing the constant had hung the GPU. 0: an operation with fade has no chunks. */
extern int xenos_2d_allow_fade;

/* C3 (GPU plan step 4.3): off by default. 1: linear stretched copies are filtered by the filter pixel shader (four point
   fetches weighted in the shader's floats, xenos_shader_filter_ps) instead of the texture unit's bilinear filter (6-bit weights,
   c2b); then not in STRAIGHT mode (no chunks). Not yet measured on the Xbox (c3b). */
extern int xenos_2d_shader_filter;

/* Where the vertices go: one allocation, 4 KiB aligned, at least XENOS_2D_SCRATCH bytes; chunk n uses its own part. */
typedef struct { uint32_t gpu; volatile uint32_t *cpu; } Xenos2DScratch;
/* r19 (2026-12-13): 4 KiB a chunk (was 1 KiB), so that a warp's chunk holds 16 rows: a slow genie update's command words were
   about 389 a chunk whatever its rows (queue 80: 191 batches of 4,096 words in one update). */
enum { XENOS_2D_SCRATCH_CHUNK = 4096, XENOS_2D_MAX_CHUNKS = 64, XENOS_2D_SCRATCH = XENOS_2D_SCRATCH_CHUNK * XENOS_2D_MAX_CHUNKS };

/* Fills in pitch and rows. Returns the surface's bytes, 0 if the size is 0 or larger than 8,192. */
uint32_t xenos_2d_surface_init(Xenos2DSurface *surface, uint32_t gpu, uint32_t width, uint32_t height);
/* A linear source: pitch in pixels, at least the width and a row of whole 256 bytes (64 or 128 pixels). Returns its bytes, 0 if the sizes are not possible. */
uint32_t xenos_2d_linear_init(Xenos2DSurface *surface, uint32_t gpu, uint32_t width, uint32_t height, uint32_t pitch,
                              Xenos2DFormat format);
/* Bytes of a pixel of a format (4 or 2). */
uint32_t xenos_2d_pixel_bytes(Xenos2DFormat format);
/* The ARGB of a linear pixel, read from the CPU words (big-endian memory seen as words). */
uint32_t xenos_2d_linear_pixel(const Xenos2DSurface *surface, const uint32_t *words, uint32_t x, uint32_t y);
/* Word of a pixel of a tiled surface. */
uint32_t xenos_2d_word(const Xenos2DSurface *surface, uint32_t x, uint32_t y);
/* Number of chunks of an operation; 0 if it is empty or not valid (outside the surfaces). */
uint32_t xenos_2d_chunks(const Xenos2DOp *op);
/* Records chunk n (in the order of execution) with its own sync and flush. Returns 1. */
int xenos_2d_record(XenosCmd *cmd, const Xenos2DOp *op, uint32_t chunk, const Xenos2DScratch *scratch);
/* The CPU result of an operation on a destination pixel (the reference): source is the copy's source pixel before the operation. */
uint32_t xenos_2d_reference(const Xenos2DOp *op, uint32_t source, uint32_t destination);
/* C2: the source of a stretched copy at pixel (x, y), from texels (src's width x height, rows of `row` words), by GL's rule. */
uint32_t xenos_2d_sample(const Xenos2DOp *op, const uint32_t *texels, uint32_t row, uint32_t x, uint32_t y);
/* C3: what the filter shader gives for a linear stretched copy at pixel (x, y) over destination: the shader's arithmetic in
   floats in its order (texels as k / 255, the sample position s0 + (x + 1/2 - rect.left) * ds as a float), the fade, the alpha
   test of the unrounded alpha, the blending in doubles and one rounding at the end. */
uint32_t xenos_2d_filtered(const Xenos2DOp *op, const uint32_t *texels, uint32_t row, uint32_t x, uint32_t y, uint32_t destination);
/* C3: the filter itself: channels (by byte: 0 blue, 1 green, 2 red, 3 alpha) 0 to 1 at (s, t), as the filter shader computes. */
/* r12: a warp's pixels and coordinates: xenos_warp.h. */
void xenos_2d_filter_texels(const uint32_t *texels, uint32_t row, uint32_t width, uint32_t height, float s, float t, float out[4]);

#ifdef __cplusplus
}
#endif

#endif
