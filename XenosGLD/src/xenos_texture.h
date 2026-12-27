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
/* The level's picture (rows of level->row pixels) into the tiled surface of pitch texels. */
void xenos_texture_convert(const XenosTextureLevel *level, XenosTextureBase base, const uint8_t *pixels, uint32_t *tiled, uint32_t pitch);

/* GL's choice for one triangle: the level and the filter within it (0 nearest, 1 linear), and the clamp modes per axis;
   with *_MIPMAP_LINEAR between two levels (trilinear, 2026-12-04) also the next level and its weight, GL's frac(lambda), in
   fraction (0: level alone, level2 = level). */
typedef struct { uint32_t level, filter, clampS, clampT; float lambda; uint32_t level2; float fraction; } XenosTextureChoice;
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
#endif
