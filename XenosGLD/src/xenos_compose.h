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
  XC_ENVIRONMENT, XC_TEXTURE_MISSING, XC_TEXTURE_FORMAT, XC_TEXTURE_SIZE, XC_TEXTURE_COORDINATES, XC_TOO_MANY, XC_AREA, XC_ALPHA_TEST, XC_REASONS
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
  int alphaTest;                       /* GL_GREATER with reference zero */
} XenosComposeLayer;

/* C1 (after h9): 256 layers; the magnified Dock drew 72 to 90 (h9), and since A one update costs one GPU wait, not one per layer */
enum { XC_MAX_LAYERS = 256, XC_SLOT_QUADS = 14, XC_SLOT_POLYGON = 10, XC_SLOT_POINTERS = 18 };
typedef struct {
  uint32_t width, height;              /* of the picture */
  uint32_t drawn;                      /* drawings given */
  XenosComposeReason reason;           /* XC_OK while everything so far is understood */
  uint32_t refusedAt;                  /* number of the drawing that gave the reason, from 1 */
  uint32_t count;
  XenosComposeLayer layer[XC_MAX_LAYERS];
} XenosCompose;

void xenos_compose_begin(XenosCompose *c, uint32_t width, uint32_t height);
/* One drawing: the slot, its vertices, the state, the rectangle texture of unit 0 (NULL: none is readable). */
XenosComposeReason xenos_compose_draw(XenosCompose *c, uint32_t slot, const XenosGLDVertex *v, uint32_t count,
                                      const XenosGLDState *s, const XenosGLDTexture *t);
/* Copy one clipped row into the 2D engine's ARGB staging layout. */
void xenos_compose_copy_row(const XenosComposeLayer *layer, uint32_t row, volatile uint32_t *out);
#endif
