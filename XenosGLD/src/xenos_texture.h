/*
 * xenos_texture.h
 * XenosGLD, roadmap G-05 (textures), first form (2026-12-04, work-ahead: G-05 waits for G-03, which waits for the owner's word
 * on G-01; built and tested on the host against the GPU model only). An application's 2D texture as GPU textures: the reader of
 * GLEngine's container (run g05r, docs/gpu-tiger-gl-stack.md "2D textures"), the conversion of each level GLEngine keeps into a
 * tiled surface of ARGB words (the one tiled texture layout proven on the hardware, step 2.5), the fetch constant for GL's wrap
 * modes and filters, and GL's choice of level and filter for one triangle.
 *
 * The mip levels are not handed to the GPU as a mip chain: each level is a texture of its own, and the level GL samples is chosen
 * per triangle. That is GL's rule exactly while w is 1 (G-03 refuses the others): the texture coordinates are then affine in the
 * window position, so the scale factor rho, and with it lambda, is the same over the whole triangle. The GPU's own mip chain
 * (its packed levels, its LOD arithmetic) is neither needed nor guessed.
 *
 * Taken: the 2D target; the formats GLEngine keeps (13 seen in run g05r) and the same formats with client storage; levels up to
 * 2048 texels; GL_REPEAT, GL_MIRRORED_REPEAT, GL_CLAMP_TO_EDGE, and GL_CLAMP where it is GL_CLAMP_TO_EDGE (nearest filtering);
 * NEAREST and LINEAR within a level and the four mipmap filters; *_MIPMAP_LINEAR between two levels as two levels and GL's
 * weight, blended by the caller's shader (trilinear, 2026-12-04; XT_TRILINEAR is no longer given). Refused (the caller lets
 * Apple's renderer draw): GL_CLAMP with linear filtering (it blends the border colour), float textures, other targets,
 * coordinates with q other than 1, a minimum LOD above the maximum; under perspective, a triangle whose level or filter would change
 * across it (xenos_texture_choose_w).
 *
 * Guesses, each one constant or function: the clamp field's values (SQ_TEX_WRAP 0, SQ_TEX_MIRROR 1, SQ_TEX_CLAMP_LAST_TEXEL 2:
 * named in published a2xx sources; 0 and 2 ran on the hardware, 0 only inside the texture); that the GPU wraps at the size in the
 * fetch constant, not at the pitch; GL's exact rho (the spec allows an approximation; Apple's renderer's own was not read); no
 * limit on the LOD bias (GL_MAX_TEXTURE_LOD_BIAS of Tiger's renderers was not read). Known difference, not a guess: the GPU's
 * bilinear filter has 6-bit weights (c2b: up to 7 off GL's rule); the model follows GL's rule.
 *
 * Portable C99; reads GLEngine's memory through bytes, big endian, as xenos_gld_state.h.
 */
#ifndef xenos_texture_h
#define xenos_texture_h
#include <stdint.h>

enum { XT_MAX_LEVELS = 12, XT_MAX_SIZE = 2048 };

typedef enum {
  XT_OK = 0, XT_TARGET, XT_FORMAT, XT_SIZE, XT_LEVELS, XT_WRAP, XT_BORDER, XT_FILTER, XT_TRILINEAR, XT_PROJECTIVE, XT_LOD,
  XT_PERSPECTIVE, XT_REASONS
} XenosTextureReason;
const char *xenos_texture_name(XenosTextureReason reason);

/* GL's base internal formats: what the texel's R, G, B, A are (GL 1.5 table 3.15). */
typedef enum { XT_ALPHA = 0, XT_LUMINANCE, XT_LUMINANCE_ALPHA, XT_INTENSITY, XT_RGB, XT_RGBA, XT_BASES } XenosTextureBase;
/* The base of a GL internal format, -1 if not taken. */
int xenos_texture_base(uint32_t internalFormat);
/* Bytes per pixel of a format and type GLEngine keeps, 0 if not taken. */
uint32_t xenos_texture_pixel_bytes(uint32_t format, uint32_t type);

typedef struct { uint32_t revision, width, height, row, format, type, picture; int client; } XenosTextureLevel;
typedef struct {
  uint32_t internal, wrapS, wrapT, minFilter, magFilter, base, maxLevel;
  float border[4], minLod, maxLod, bias;
  XenosTextureLevel level[XT_MAX_LEVELS];      /* by level number */
} XenosTextureInfo;
/* GLEngine's container (at least 0x200 bytes) into info. */
void xenos_texture_read(const uint8_t *container, XenosTextureInfo *out);
/* The texture as a whole: the base level there, every level from the base to the top GL can use (q, given back) of the size GL
   says and of the base level's format and type, a format and size taken. */
XenosTextureReason xenos_texture_check(const XenosTextureInfo *t, uint32_t *top);

/* The tiled surface of a level: pitch in texels (a multiple of 32), rows (whole blocks of 32), bytes. */
uint32_t xenos_texture_pitch(uint32_t width);
uint32_t xenos_texture_rows(uint32_t height);
uint32_t xenos_texture_bytes(uint32_t width, uint32_t height);
/* One texel of the level's format and type, as the base makes it (ARGB): ALPHA (0, 0, 0, A), LUMINANCE (L, L, L, 1),
   LUMINANCE_ALPHA (L, L, L, A), INTENSITY (I, I, I, I), RGB (R, G, B, 1), RGBA; a luminance or intensity from an RGB source is
   its red (GL 1.5 table 3.15). Packed fields widened by GL's rule (c / (2^n - 1), rounded to 8 bits). */
uint32_t xenos_texture_texel(uint32_t format, uint32_t type, XenosTextureBase base, const uint8_t *pixel);
/* The level's picture (rows of level->row pixels; a compressed level's blocks, below) into the tiled surface of pitch texels. */
void xenos_texture_convert(const XenosTextureLevel *level, XenosTextureBase base, const uint8_t *pixels, uint32_t *tiled, uint32_t pitch);
/* r46 (G-2, conf `convert tile`): the same, each 32 x 32 block made in cached memory and then stored in address order with 8-byte
   stores (tiled 8-byte aligned); the block's words outside the level are 0. Texels as xenos_texture_convert's. Returns the texels
   converted. */
uint32_t xenos_texture_convert_blocks(const XenosTextureLevel *level, XenosTextureBase base, const uint8_t *pixels,
                                      volatile uint32_t *tiled, uint32_t pitch);

/* Compressed levels (2026-12-27, feature list item 3; host and G5 only, never run on the hardware): DXT1 (RGB and RGBA), DXT3 and
   DXT5 of EXT_texture_compression_s3tc, decoded on the CPU into the same texel words, so the fetch constant, the shaders and the
   raster are as for any other level. A level is compressed when its format word (XGS_T_FORMAT) is one of the four codes: then
   its picture is the blocks, in rows of ceil(width / 4) blocks, the image's first row first, ceil(width / 4) * ceil(height / 4)
   blocks of 8 bytes (DXT1) or 16 (DXT3, DXT5), and its row and type words are not asked. [guess, to be read on the Xbox before
   this is switched on: that GLEngine keeps a compressed level as the application's blocks with the code in the level's format
   word. No recording holds the container of a compressed level.] The base of the four internal formats: RGB for DXT1 RGB, RGBA
   for the others (the extension's table 3.16.1). The values: the extension gives the colours as exact fractions and no rounding
   rule. Measured on the G5 on 2026-12-27 (1,409,344 texels by each of its two renderers; XenosGLD/docs/dxt-log.md): both give a
   block's two end colours as the 5-bit and 6-bit fields with their top bits repeated below (3 is 24), so that is done here;
   the codes between the ends they round differently (Apple's CPU decoder down, the NVIDIA renderer to the nearest), and here
   they are (2 e0 + e1 + 1) / 3, (e0 + 2 e1 + 1) / 3 and (e0 + e1 + 1) / 2 of the 8-bit ends: the nearest, which is every DXT1
   texel as that NVIDIA renderer draws it and at most 1 above Apple's. DXT5's alpha steps rounded to the nearest (both
   renderers'), DXT3's alpha nibble * 17. Which table a block takes is the extension's, where each of those renderers departs
   from it in one place (Apple's CPU decoder: four colours always in DXT1 RGB, DXT3 alpha nibble * 16; the NVIDIA renderer:
   the three-colour table also in DXT3 and DXT5). */
enum { XT_DXT1_RGB = 0x83f0, XT_DXT1_RGBA = 0x83f1, XT_DXT3 = 0x83f2, XT_DXT5 = 0x83f3 };
/* 1 for the four codes above. */
int xenos_texture_compressed(uint32_t format);
/* The bytes of a compressed level's blocks (the extension's ceil(w / 4) * ceil(h / 4) * blocksize), 0 for another format. */
uint32_t xenos_texture_compressed_bytes(uint32_t format, uint32_t width, uint32_t height);
/* One block (8 or 16 bytes) as 16 texel words, out[4 * y + x], as the base makes them (xenos_texture_texel's rule). */
void xenos_texture_dxt_block(uint32_t format, XenosTextureBase base, const uint8_t *block, uint32_t out[16]);

/* GL's choice for one triangle: the level and the filter within it (0 nearest, 1 linear), and the clamp modes per axis;
   with *_MIPMAP_LINEAR between two levels (trilinear, 2026-12-04) also the next level and its weight, GL's frac(lambda), in
   fraction (0: level alone, level2 = level). */
typedef struct {
  uint32_t level, filter, clampS, clampT; float lambda; uint32_t level2; float fraction;
  /* r39 (the GPU's mip chain, xenos_texture_choose_chain): chain 1, level the base level, top the last, magFilter and filter
     (minification within a level) 0 nearest 1 linear, bias GL's texture and unit bias in 1/32 (the fetch constant's) */
  uint32_t chain, top, magFilter; int32_t bias;
  /* r42: the border colour for clamp mode 4 (GL_CLAMP with linear filtering): 0 black, 1 white (fetch dword 5 bits 0-1) */
  uint32_t border;
} XenosTextureChoice;
/* r42 (conf `border gpu`): GL_CLAMP with linear filtering taken as the fetch constant's clamp mode 4 when GL's border colour, as a
   texel of the texture's base, is white or xenos_texture_border_black (the hardware's black as ARGB, conf `border black 0|1`:
   its alpha; not named by Xenia). Off: refused XT_BORDER, as before. */
extern int xenos_texture_border_gpu;
extern uint32_t xenos_texture_border_black;
/* x, y window positions, s, t texture coordinates (after the texture matrix, q 1) of the three corners; unitBias the unit's
   LOD bias (state 3200). */
XenosTextureReason xenos_texture_choose(const XenosTextureInfo *t, float unitBias, const float x[3], const float y[3],
                                        const float s[3], const float tc[3], XenosTextureChoice *out);
/* The same with each corner's 1/w (rw; all 1: exactly xenos_texture_choose). Under a perspective projection lambda changes over
   the triangle, and one level and filter for the triangle are GL's choice only where that does not matter (2026-12-04,
   work-ahead): magnification everywhere, shown by an upper bound of rho over the whole triangle (s = S/Q with S, T, Q affine in
   the window, Q = 1/w > 0: |ds/dx| = |S_x - s Q_x| / Q, at most the larger of its values at the smallest and largest s, over the
   smallest Q), or a non-mipmapped minification filter equal to the magnification filter. Otherwise XT_PERSPECTIVE. The GPU
   interpolates s and t with perspective correction [guess, as G-03's colours]. */
XenosTextureReason xenos_texture_choose_w(const XenosTextureInfo *t, float unitBias, const float x[3], const float y[3],
                                          const float s[3], const float tc[3], const float rw[3], XenosTextureChoice *out);
/* The six words of the fetch constant: a tiled ARGB surface at gpu (4 KiB aligned), width x height texels, as chosen. */
void xenos_texture_fetch(uint32_t gpu, uint32_t width, uint32_t height, const XenosTextureChoice *choice, uint32_t out[6]);

/* r39 (2026-12-14, queue 141: Quake 3's perspective walls and floors): the level chosen per pixel by the GPU. The texture as
   the GPU's own mip chain: the base level at the texture's address, levels 1 to top - base from the mip address, each a tiled
   surface of whole 32 x 32 tiles and whole 4 KiB, one after the other, none packed (Xenia's GetGuestTextureLayout,
   texture_util.cc, with packed_mips 0; never run on the hardware). Only where the chain is exactly GL's levels: the base level a
   power of two in both sizes (each level then exactly half the one before, as the GPU's next_pow2 >> level), filters
   NEAREST_MIPMAP_NEAREST or LINEAR_MIPMAP_NEAREST (one level per sample, the fetch constant's mip filter point), GL's
   magnification switch at lambda 0 (not 0.5: magnification NEAREST, or minification LINEAR_MIPMAP_NEAREST), the LOD clamps
   wider than the chain, the bias within the fetch constant's field (-16 to 15.97). Otherwise the reason (XT_FILTER, XT_LOD,
   XT_SIZE, XT_TRILINEAR); the caller keeps its per-triangle choice. Guesses: the hardware's lambda (GL's rho assumed) and its
   rounding to a level (GL's ceil(lambda + 0.5) - 1 assumed); a pixel near a switch may take the other level. */
XenosTextureReason xenos_texture_choose_chain(const XenosTextureInfo *t, float unitBias, XenosTextureChoice *out);
/* r46s: one drawing's texture for many triangles. xenos_texture_memo_start once per drawing (the info must not change until the
   last choice), then xenos_texture_memo_choose_w per triangle gives xenos_texture_choose_w's reason and choice, except the
   choice's lambda, which is 0 under perspective (the raster zeroes it in any case), and xenos_texture_memo_choose_chain gives
   xenos_texture_choose_chain's, worked out once. Under perspective only "lambda <= c" depends on the triangle: rho squared
   against 4^(c - bias), and the full rule wherever rounding could decide (a relative 1e-9) or a value is not finite. */
/* r46x: values the memos of one context's drawings share (queue 180: Quake 3's ~1,400 drawings a frame, few triangles each,
   made the per-drawing bounds again each time: exp2 29 samples of 892). Each entry holds exactly what the function gives. */
enum { XT_CACHE_ENTRIES = 8 };
typedef struct {
  struct { int ready; double band; uint32_t switches; int32_t bias; uint32_t bounds; double lo[16], hi[16]; } b[XT_CACHE_ENTRIES];
  struct { int ready; double x, value; } e[XT_CACHE_ENTRIES];
  uint32_t nextB, nextE, hits, misses;
} XenosTextureCache;
void xenos_texture_cache_reset(XenosTextureCache *cache);

typedef struct {
  const XenosTextureInfo *t;
  float unitBias;
  XenosTextureCache *cache;          /* r46x: NULL: nothing shared */
  XenosTextureReason check, magR, minR, chainR;
  uint32_t top;
  int magNever, magAlways, fast, chainDone;
  double biasSum, c, bound;
  XenosTextureChoice mag, min, chain;
  /* r46u: the band's squared bounds (xenos_texture_memo_band_share), made for the last choice and band asked */
  int boundsReady;
  uint32_t bounds, boundsLevel, boundsTop;
  int32_t boundsBias;
  double boundsBand, lo[16], hi[16];
} XenosTextureMemo;
void xenos_texture_memo_start(XenosTextureMemo *m, const XenosTextureInfo *t, float unitBias);
/* r46x: the same with values shared through cache (may be NULL); checkedTop: xenos_texture_check(t) gave XT_OK with this top
   (NULL: the memo checks) */
void xenos_texture_memo_start_cached(XenosTextureMemo *m, const XenosTextureInfo *t, float unitBias, XenosTextureCache *cache,
                                     const uint32_t *checkedTop);
XenosTextureReason xenos_texture_memo_choose_w(XenosTextureMemo *m, const float x[3], const float y[3], const float s[3],
                                               const float tc[3], const float rw[3], XenosTextureChoice *out);
XenosTextureReason xenos_texture_memo_choose_chain(XenosTextureMemo *m, XenosTextureChoice *out);
/* r46u: xenos_texture_band_share with the bounds made once per choice and band (the memo's texture) */
double xenos_texture_memo_band_share(XenosTextureMemo *m, const XenosTextureChoice *c, const float x[3], const float y[3],
                                     const float s[3], const float tc[3], const float rw[3], double band, double *area);

/* r41 (decision 41, condition 3): the share of a chain triangle's area where GL's exact lambda (with the choice's bias) lies
   within band of a switch (magnification at 0, the levels at 0.5, 1.5, ... below the top), estimated at the centroids of the
   n x n equal sub-triangles of its lattice of order n (n from 2 to 8, about one point per 100 pixels); its area in pixels
   in *area. */
double xenos_texture_band_share(const XenosTextureInfo *t, const XenosTextureChoice *c, const float x[3], const float y[3],
                                const float s[3], const float tc[3], const float rw[3], double band, double *area);
/* Byte offset from the mip address of chain level k (1 to 13) of a base level width x height; and the bytes the command checker
   bounds from the mip address (levels 1 to 13, XenosCommandCheck.c), which the caller reserves. */
uint32_t xenos_texture_chain_offset(uint32_t width, uint32_t height, uint32_t k);
uint32_t xenos_texture_chain_bytes(uint32_t width, uint32_t height);
/* The fetch constant of a chain: the base level at gpu, levels 1 on at mip (4 KiB aligned). */
void xenos_texture_fetch_chain(uint32_t gpu, uint32_t mip, uint32_t width, uint32_t height, const XenosTextureChoice *choice, uint32_t out[6]);
#endif
