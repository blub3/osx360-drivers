/*
 * xenos_fragment.h
 * XenosGLD, roadmap G-04 (fragment pipeline as generated shaders), first form (2026-12-04, work-ahead: G-04 waits for G-03,
 * which waits for the owner's word on G-01; built and tested on the host against the GPU model only). GL's texture
 * environment of unit 0 as a Xenos pixel shader made by libxenos' encoder (xenos_shader.h), one per key, built on first use.
 *
 * Taken: the modes REPLACE, MODULATE, DECAL, BLEND and ADD (GL 1.5, tables 3.22 and 3.23) for textures whose base format is
 * RGBA or RGB, and (G-05, 2026-12-04) the other base formats as xenos_texture converts them: LUMINANCE (L, L, L, 1) and
 * LUMINANCE_ALPHA (L, L, L, A) give GL's tables exactly the RGB and RGBA shaders; ALPHA (the colour stays the fragment's) and
 * INTENSITY (I, I, I, I; its alpha follows the colour's formula in BLEND and ADD) have shaders of their own. DECAL is undefined
 * in GL for those four and not made. Not yet (the caller refuses them by name): a third unit, fog, colour sum. COMBINE
 * (2026-12-27): below, at the key; no caller makes such a key yet. Two units
 * (r38, 2026-12-14): unit 1's environment over unit 0's result, unit 0 not ADD (GL clamps between the units), no trilinear.
 *
 * The pair: a vertex shader that fetches position (x, y, z, w) and colour (r, g, b, a) from vertex fetch constant 60 (8 floats
 * a vertex, as libxenos' vertex-colour shader) and the texture coordinates (s, t) from constant 61 (2 floats, as the display
 * shader), and hands colour and coordinates to the pixel shader as interpolators 0 and 1. Pixel shader registers: r0 colour,
 * r1 (s, t, 1, 1), r2 the texel (fetch slot 0), r3 and r4 work (five registers). Pixel shader constant 0 (from 256, as the 2D path's): the
 * environment colour.
 *
 * Trilinear (G-05, 2026-12-04, work-ahead): the same shaders with a second fetch (slot 1, the next level, into r3) and GL's blend
 * r2 + f (r3 - r2) before the environment, f in pixel shader constant 1; G-05 chooses both levels and f per triangle (exact
 * while w is 1: lambda is constant over the triangle). Same registers, same program control word.
 *
 * Guesses, each one constant: the vertex shader's words are composed from the two proven shaders' fetches and exports, and the
 * program control word's fields (VS_EXPORT_COUNT 1 for two interpolators, both resources) are the published a2xx layout;
 * neither ran on hardware, and the model does not run vertex shaders. The GPU clamps the exported colour to [0, 1] as GL clamps
 * ADD's sum.
 *
 * Portable C99.
 */
#ifndef xenos_fragment_h
#define xenos_fragment_h
#include "xenos_shader.h"

enum { XF_REPLACE = 0x1e01, XF_MODULATE = 0x2100, XF_DECAL = 0x2101, XF_BLEND = 0x0be2, XF_ADD = 0x0104 };
typedef enum { XF_BASE_RGBA = 0, XF_BASE_RGB = 1, XF_BASE_ALPHA = 2, XF_BASE_INTENSITY = 3 } XenosFragmentBase;
/* trilinear: the texel is GL's blend of two levels (G-05): texture constant 0 the nearer level, 1 the next, pixel shader constant
   1 (x) the fraction of the next one. */
/* r38 (2026-12-14): two units: mode1 is unit 1's mode (0: one unit), base1 its texture's base; GL 1.5's chain, unit 1's
   environment applied to unit 0's result. Not with trilinear. */
/* COMBINE (gpu-combine, 2026-12-27; host only, the model only): a unit's mode XF_COMBINE with two words, combine[0] the
   colour's part and combine[1] the alpha's, each made by xenos_fragment_combine_part (0 for every other mode): bit 31 set,
   bits 0 to 2 the function (0 REPLACE, 1 MODULATE, 2 ADD, 3 ADD_SIGNED, 4 INTERPOLATE, 5 SUBTRACT), bits 3 and 4 the scale
   (0: 1, 1: 2, 2: 4), then four bits an argument (three of them, from bit 5; 0 where the function has no such argument): the
   source (0 TEXTURE, 1 CONSTANT, 2 PRIMARY_COLOR, 3 PREVIOUS) and above it the operand (0 SRC_COLOR, 1 ONE_MINUS_SRC_COLOR,
   2 SRC_ALPHA, 3 ONE_MINUS_SRC_ALPHA; the alpha's part only 2 and 3). combine1: unit 1's. Not with trilinear. */
typedef struct { uint32_t mode; XenosFragmentBase base; uint32_t trilinear; uint32_t mode1; XenosFragmentBase base1;
                 uint32_t combine[2], combine1[2]; } XenosFragmentKey;
enum { XF_COMBINE = 0x8570, XF_COMBINE_VALID = 1u << 31, XF_COMBINE_SHADERS = 64 };

enum { XF_PROGRAM = 0x10130403 };          /* 4 VS registers, 5 PS registers, both resources, two interpolators */
/* r38, two units: 5 VS registers, 8 PS registers, both resources, three interpolators [guess: the published a2xx fields as
   XF_PROGRAM's, not run on hardware]. Pixel registers: r0 colour, r1 (s0, t0), r2 (s1, t1), r3 and r4 the texels (fetch
   slots 0 and 1), r5 unit 0's result, r6 work, r7 unit 1's result. Constants: 0 unit 0's environment colour, 2 unit 1's. */
enum { XF_PROGRAM2 = 0x10230704 };
enum { XF_CONSTANT_BASE = 256 };

/* 1 if the key is one this form makes. */
int xenos_fragment_known(XenosFragmentKey key);
/* The shader's base of a GL internal format (LUMINANCE_ALPHA as RGBA, LUMINANCE as RGB), -1 not taken. */
int xenos_fragment_base(uint32_t internalFormat);
/* The key for a mode and a texture's internal format; 0 if not made (DECAL of a base GL leaves it undefined for). */
int xenos_fragment_key(uint32_t mode, uint32_t internalFormat, XenosFragmentKey *out);
/* The pixel shader for the key (NULL if not known); built once, kept. */
const XenosShader *xenos_fragment_shader(XenosFragmentKey key);
const XenosShader *xenos_fragment_vertex_shader(void);
/* Loads the pair, the program control word and the constants (the environment colour, 0 to 1; the fraction 0; for one
   unit's COMBINE the group of xenos_fragment_constants_combine). */
int xenos_fragment_load(XenosCmd *cmd, XenosFragmentKey key, const float environment[4]);
/* The two halves of it: the pair and the program control word; the group of constants (environment colour, trilinear fraction). */
int xenos_fragment_load_shaders(XenosCmd *cmd, XenosFragmentKey key);
void xenos_fragment_constants(XenosCmd *cmd, const float environment[4], float fraction);
/* r38: the vertex shader of two units (a third stream, vertex fetch constant 62, into interpolator 2), and the constants
   with unit 1's environment colour (constant 2). */
const XenosShader *xenos_fragment_vertex_shader2(void);
void xenos_fragment_constants2(XenosCmd *cmd, const float environment[4], const float environment1[4]);
/* COMBINE. One part of a unit's environment as a key word, from GL's names (the function; three sources and operands, of
   which the function's own count is read; the scale 1, 2 or 4; alpha: the alpha's part). 0: not taken (another function, a
   source TEXTUREn, an operand the part does not have, another scale). */
uint32_t xenos_fragment_combine_part(uint32_t function, const uint32_t source[3], const uint32_t operand[3], uint32_t scale, int alpha);
/* The shaders of keys with a COMBINE unit are built on first use and kept, XF_COMBINE_SHADERS of them; a key beyond that
   takes the oldest one's place (gpu/combine-raster: the raster may ask for any number of keys), so a pointer holds until
   XF_COMBINE_SHADERS other such keys were asked for: load it at once, as xenos_fragment_load_shaders does. This forgets
   them all (pointers given before are then void). */
void xenos_fragment_combine_reset(void);
/* The constants of a key with a COMBINE unit (a whole group of 16 from 256, as the others): 0 unit 0's environment colour,
   2 unit 1's, 3 = (1, -1/2, 2, 4), 4 = (0, 0, 0, 0), 5 = 1 - unit 0's environment colour, 6 = 1 - unit 1's. The shaders
   read no other. environment1 may be NULL with one unit. */
void xenos_fragment_constants_combine(XenosCmd *cmd, const float environment[4], const float environment1[4]);
#endif
