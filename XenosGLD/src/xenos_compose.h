/*
 * xenos_compose.h
 * XenosGLD: which drawings of an update the GPU can do exactly, and as which 2D operations (GPU plan step 4.3, g1c). Pure
 * functions on what xenos_gld_state.h reads; nothing here touches the GPU or GL. Portable C99.
 *
 * An update is taken whole or not at all: the first drawing that is not understood gives the update its reason, and every
 * reason has a name. The result says the colour of each pixel (R, G, B); the top byte of the picture is not part of it.
 */
#ifndef xenos_compose_h
#define xenos_compose_h
#include "xenos_gld_state.h"

typedef enum {
  XC_OK = 0, XC_SLOT, XC_VERTICES, XC_W, XC_SHAPE, XC_PIXELS, XC_COLOR, XC_TESTS, XC_MASK, XC_SHADE, XC_POLYGON, XC_BLEND, XC_UNIT1, XC_TARGET,
  XC_ENVIRONMENT, XC_TEXTURE_MISSING, XC_TEXTURE_FORMAT, XC_TEXTURE_SIZE, XC_TEXTURE_COORDINATES, XC_TOO_MANY, XC_AREA, XC_ALPHA_TEST,
  XC_LINEAR_STRETCH, XC_SHRINKING_STRETCH, XC_REASONS
} XenosComposeReason;
const char *xenos_compose_name(XenosComposeReason reason);

typedef enum { XC_FILL = 0, XC_COPY = 1 } XenosComposeKind;
typedef enum { XC_REPLACE = 0, XC_STRAIGHT = 1, XC_PREMULTIPLIED = 2 } XenosComposeMode;       /* as Xenos2DMode */
typedef enum { XC_SOURCE_ARGB, XC_SOURCE_OPAQUE, XC_SOURCE_ALPHA } XenosComposeSource;
typedef struct {
  XenosComposeKind kind;
  XenosComposeMode mode;
  uint32_t left, top, right, bottom;   /* in the picture, y from the top, right and bottom exclusive; never empty */
  uint32_t srcX, srcY;                 /* for a copy: in the texture */
  uint32_t color;                      /* for a fill: ARGB */
  uint32_t fade;                       /* for a copy: 255 - alpha, 0 to 255 */
  XenosGLDTexture texture;             /* for a copy */
  XenosComposeSource source;
  /* C2: a stretched copy (scaled): its source is the texture's srcW x srcH texels from (srcX, srcY); at the layer's left and
     top edges the texture coordinate is (s0, t0) in those texels, and it changes by ds per pixel to the right and dt per row
     down; linear: GL's bilinear filtering, else nearest; clamped to the texture's edges. xenos_compose_draw gives nearest
     ones only if they do not shrink, at most one texel per pixel in each direction (c2c: shrinking by 2.75 the GPU's nearest
     sample lands at least 0.11 texel further along than GL's; the owner chose non-shrinking only), and linear ones only
     with xenos_compose_shader_filter (c2b: the texture unit's bilinear weights are 6 bits, up to 7 off GL; C3: the filter
     shader). */
  int scaled, linear;
  uint32_t srcW, srcH;
  float s0, t0, ds, dt;
  int alphaTest;                       /* GL_GREATER with reference zero */
  /* B-04 (2026-12-04): GL's alpha test of a faded premultiplied copy, dropped: valid premultiplied texels (no colour above
     alpha, checked when the texels are taken) then give alpha 0 only with colour 0, which source-over leaves unchanged; a
     texel GL's fade takes to alpha 0 and the GPU's to 1/255 differs by at most 2 (D-01, faded). */
  int droppedTest;
  /* Decision 16, route 1 (2026-12-07, limits word "alphazero"): GL's alpha test GREATER 0 of a linear one-to-one premultiplied
     copy with opaque colour, dropped. Under blend ONE, ONE_MINUS_SRC_ALPHA a fragment of alpha 0 and colour 0 leaves the
     picture as it was, and a filtered alpha of 0 comes only from texels of alpha 0; so the test changes nothing where every
     texel of alpha 0 has colour 0. xenos_compose_alpha_zero_holds checks that on the taken texels; a copy that fails is drawn
     by the CPU path as before. */
  int alphaZero;
  /* B-05 (2026-12-04, work-ahead): a copy of the CPU picture's own pixels (xenos_compose_add_picture); its texels come from the
     display, never from texture.picture. */
  int fromPicture;
  /* r12 (limits word "warp"): a quad with w other than 1, drawn as the CPU path draws it (two triangles, no perspective): a
     scaled linear copy whose corners are (wx, wy) in GL's window coordinates (y from the bottom of the picture, warpHeight
     rows) with texture coordinates (ws, wt) in the texture's texels; left .. bottom bound its pixels (xenos_compose_covers). */
  int warp;
  float wx[4], wy[4], ws[4], wt[4];
  uint32_t warpHeight;
} XenosComposeLayer;

/* C1 (after h9): 256 layers; the magnified Dock drew 72 to 90 (h9), and since A one update costs one GPU wait, not one per layer.
   r12: 320; queue 69's part 4 had 5 of 44 Dock updates above 256 drawings, the largest 274. */
/* r14 (2026-12-13, queue 77: the six Dock updates shown in software for "too many layers" took 9.7 s of the CPU path's 10.4):
   XC_MAX_LAYERS is the arrays' size; the limit in use is xenos_compose_max_layers, XC_DEFAULT_LAYERS unless the limits word
   "layers" raises it to XC_MAX_LAYERS. */
enum { XC_MAX_LAYERS = 640, XC_DEFAULT_LAYERS = 320, XC_SLOT_QUADS = 14, XC_SLOT_POLYGON = 10, XC_SLOT_POINTERS = 18 };
typedef struct {
  uint32_t width, height;              /* of the picture */
  uint32_t drawn;                      /* drawings given */
  XenosComposeReason reason;           /* XC_OK while everything so far is understood */
  uint32_t refusedAt;                  /* number of the drawing that gave the reason, from 1 */
  uint32_t count;
  XenosComposeLayer layer[XC_MAX_LAYERS];
} XenosCompose;

/* C3 (c3c): 1 takes linear stretched copies (shrinking ones and alpha-tested blended ones from premultiplied texels included)
   for the 2D path's filter shader; set it only together with xenos_2d_shader_filter. 0 by default. */
extern int xenos_compose_shader_filter;
/* B-04 (b04s-3): 1 takes nearest stretched copies that shrink (more than one texel per pixel); 0 (the default) refuses them
   with XC_SHRINKING_STRETCH, the owner's c2c choice. Set from the limits word "shrink". */
extern int xenos_compose_shrink_nearest;
/* Decision 16, route 1: 1 takes linear one-to-one alpha-tested premultiplied copies without the test (alphaZero); 0 (the
   default) refuses them with XC_ALPHA_TEST as before. Set from the limits word "alphazero". */
extern int xenos_compose_alpha_zero;
/* r11: axis-aligned rectangles at fractional positions taken (xenos_compose.c); off by default, the limits word "frac". */
extern int xenos_compose_fractional;
/* r12: quads with w other than 1 (the Dock's genie) taken as warps (XenosComposeLayer.warp); needs xenos_compose_shader_filter.
   Off by default, the limits word "warp". At most kWarpRows (192) rows high. */
extern int xenos_compose_warp;
extern uint32_t xenos_compose_max_layers;
/* r15 (decision 36): whole-texture keys. On: a copy layer of a texture of at most XC_WHOLE_MAX_TEXELS texels (not the
   picture, not already the whole texture) also gets the whole texture's texels, taken once per texture and update, and
   the GPU path stages those under one key per texture and draws the part from them. The part's samples reach only its
   own texels (C2's margin; at the texture's edge the clamping is the texture's), so the texels read are the same. */
extern int xenos_compose_whole_textures;
/* r16 (decision 36, the refused drawings inside large updates; 78's Dock: 76 genie strips refused for "texture coordinates",
   42 tiles for "not at whole pixels"): a textured quad of w 1 refused for sheared texture coordinates (s along y or t along
   x) or for corners that are not a rectangle on whole or clear pixel edges goes to the warp (r12) instead, whose coverage
   and per-triangle sampling are GL's. Needs xenos_compose_warp. */
extern int xenos_compose_shear;
enum { XC_WHOLE_MAX_TEXELS = 512 * 512, XC_WHOLE_MAX_TAKES = 4 };
int xenos_compose_whole_wanted(const XenosComposeLayer *layer);
/* the whole texture's texels as the layer's source makes them (width x height words) */
void xenos_compose_copy_whole(const XenosComposeLayer *layer, uint32_t *out);   /* r14: the layers in use, at most XC_MAX_LAYERS */
/* r12: 1 if the layer draws pixel (x, y) of the picture: every pixel of its rectangle, but of a warp only those inside. */
int xenos_compose_covers(const XenosComposeLayer *layer, uint32_t x, uint32_t y);
/* 1 if every one of the layer's taken texels with alpha 0 has colour 0 (or the layer is not an alphaZero one). */
int xenos_compose_alpha_zero_holds(const XenosComposeLayer *l, const uint32_t *texels);
void xenos_compose_begin(XenosCompose *c, uint32_t width, uint32_t height);
/* B-05 (work-ahead): a drawing this step did not understand, drawn by the CPU path instead, comes back as an opaque copy of
   the CPU picture's rectangle [left, right) x [top, bottom) (clipped to the picture) as the CPU path left it right after that
   drawing; the caller takes its texels from the picture at once. XC_OK (also for an empty rectangle: no layer), or the
   update's reason when it is refused already, or XC_TOO_MANY when the layers are full (the update is then refused). */
XenosComposeReason xenos_compose_add_picture(XenosCompose *c, uint32_t left, uint32_t top, uint32_t right, uint32_t bottom);
/* One drawing: the slot, its vertices, the state, the rectangle texture of unit 0 (NULL: none is readable). */
XenosComposeReason xenos_compose_draw(XenosCompose *c, uint32_t slot, const XenosGLDVertex *v, uint32_t count,
                                      const XenosGLDState *s, const XenosGLDTexture *t);
/* C3: after the last drawing gave a layer, its texels as xenos_compose_copy_row gave them. An alpha-tested linear stretched
   copy from RGBA is kept only if they are premultiplied (red, green and blue at most alpha): where its filtered alpha is a
   sliver above 0, the GPU's and GL's tests may decide differently (c3b: 44 of the alpha-tested pixels), and blended ONE /
   ONE_MINUS_SRC_ALPHA such a pixel then adds at most its alpha. Otherwise the update is refused (XC_ALPHA_TEST) and 0 is
   returned. Every caller that takes layers from xenos_compose_draw calls it. */
int xenos_compose_texels_taken(XenosCompose *c, const uint32_t *texels);
/* Copy one clipped row into the 2D engine's ARGB staging layout. */
void xenos_compose_copy_row(const XenosComposeLayer *layer, uint32_t row, volatile uint32_t *out);
/* The texels a copy needs: the layer's size, or for a stretched copy srcW x srcH. */
void xenos_compose_source_size(const XenosComposeLayer *layer, uint32_t *width, uint32_t *height);
/* The layer's source at window pixel (x, y) from its texels as xenos_compose_copy_row gave them (rows of the source width):
   the texel itself for a 1:1 copy, GL's sample for a stretched one (C2). */
uint32_t xenos_compose_texel(const XenosComposeLayer *layer, const uint32_t *texels, uint32_t x, uint32_t y);
#endif
