/*
 * xenos_raster.h
 * XenosGLD, roadmap G-03 (rasterization core), first form (2026-12-04, work-ahead: G-03 waits for the owner's word on G-01;
 * built and tested on the host against the GPU model only). What an application's GL context hands the drawing slots, as one
 * GPU batch: triangles with colours from GLEngine's transformed vertices, depth test and mask, blending, scissor, flat shading
 * and polygon offset, drawn in EDRAM bands into a tiled 32-bit picture.
 *
 * A frame is taken whole or not at all, as the compositor's updates are (xenos_compose.h): it begins with a clear of the
 * whole colour buffer (and of the depth buffer, if anything in it tests depth) and ends at finish, flush or swap. The first
 * drawing the GPU path cannot do gives the frame its reason, and the caller lets Apple's renderer draw the frame instead.
 *
 * What run g03r found decides three things (docs/gpu-tiger-gl-stack.md, "What a rasterizer needs"): GLEngine has culled
 * already, so nothing is culled here; flat shading is done here (the provoking vertex's colour, GL's table); polygon offset is
 * done here (added to the triangle's z, GL's formula, r a guess: one step of a 24-bit depth buffer). The vertex's z is window
 * depth already.
 *
 * Guesses, each one constant or function: GL_FILL is the only polygon mode taken; positions are put on the GPU's 1/16-pixel grid by
 * rounding to the nearest (the software renderer's own grid is not known: edge pixels may differ).
 *
 * Perspective (run g03p): a vertex's +0x0c is 1/w, and Apple's renderer interpolates colours with perspective correction. A
 * coloured drawing with +0x0c other than 1 is taken (2026-12-04, work-ahead): the GPU gets (x, y, z, 1) times w and divides
 * itself, 1/64 pixel right of and below the grid point so that its cut to 1/16 lands on it. Guesses: the division by the
 * register's names (PA_CL_VTE_CNTL 0x40F), and that the GPU's interpolators correct for perspective. A textured one is taken
 * only where one level and filter are GL's choice over the whole triangle (xenos_texture_choose_w: magnification everywhere, or one
 * non-mipmapped filter); else XT_PERSPECTIVE.
 *
 * Alpha test (2026-12-04, work-ahead): GL's functions NEVER, LESS, LEQUAL, GREATER, GEQUAL and ALWAYS, compared as Apple's
 * renderer does at 8 bits; the GPU's float compare gets a reference half a step to the side (stateOf). EQUAL and NOTEQUAL are
 * refused (XR_ALPHA_TEST). Guess: the GPU tests the shader's float alpha.
 *
 * Textures (2026-12-04, G-05 joined, work-ahead as the rest): unit 0 with GL_TEXTURE_2D on, given by the caller as GLEngine's
 * container (xenos_texture.h); its environment by G-04's shaders (xenos_fragment.h). GL's level and filter are chosen per
 * triangle (exact while w is 1; trilinear as two levels, texture constants 0 and 1, blended by G-04's shader with the triangle's
 * fraction); each (texture, level) used in a frame is converted once into the texture memory at build, and the
 * batches break where the binding changes. A texture whose level changes (its revision) inside the frame gives the frame back
 * (XR_TEXTURE); one that changes between the drawing and the build makes the build give up (0). Other units, other targets,
 * coordinates with q other than 1: XR_TEXTURE. A frame whose batch does not fit one submission (4,096 words) is built in parts
 * between bands (xenos_raster_build_part); a band longer than one submission makes the build give up.
 *
 * Rectangle textures (2026-12-04, run g05t, work-ahead): unit 0's GL_TEXTURE_RECTANGLE_EXT (target word 4; the caller hands the
 * container at state 4dfc, the 2D one's layout) as the 2D path's texture of its one level, its coordinates (in texels) divided by
 * its size.
 *
 * Pure C99 and libxenos' command builders; nothing here touches the GPU or GL.
 */
#ifndef xenos_raster_h
#define xenos_raster_h
#include "xenos_gld_state.h"
#include "xenos_cmd.h"
#include "xenos_bands.h"
#include "xenos_state.h"
#include "xenos_texture.h"
#include "xenos_fragment.h"

typedef enum {
  XR_OK = 0, XR_SLOT, XR_VERTICES, XR_PERSPECTIVE, XR_TEXTURE, XR_ALPHA_TEST, XR_FOG, XR_LOGIC_OP, XR_STENCIL, XR_POLYGON_MODE,
  XR_MASK, XR_BLEND, XR_DEPTH_RANGE, XR_NO_CLEAR, XR_CLEAR, XR_TOO_MANY, XR_SIZE, XR_TOO_LONG, XR_REASONS
} XenosRasterReason;
const char *xenos_raster_name(XenosRasterReason reason);

/* GLEngine's slot numbers (dispatch table offset / 4). */
enum {
  XR_SLOT_CLEAR = 1, XR_SLOT_POLYGON = 10, XR_SLOT_TRIANGLES = 11, XR_SLOT_FAN = 12, XR_SLOT_STRIP = 13, XR_SLOT_QUADS = 14,
  XR_SLOT_QUAD_STRIP = 15, XR_SLOT_POINTERS = 18
};
/* r31 (2026-12-14, queue 122): XR_MAX_VERTICES 3 * 8192 to 3 * 16384, as Chess's frame needs about 32,500 (its board's and its
   reflection's quad strips as triangles); XR_GPU_VERTEX_BYTES, the GPU memory a full frame's vertices take at most (positions,
   coordinates and the clear's rectangle, xenos_raster_vertex_bytes), 1 MiB to 2 MiB. A draw's count is 16 bits: at most 65,535. */
enum { XR_MAX_VERTICES = 3 * 16384, XR_MAX_BATCHES = 512, XR_VERTEX_BYTES = 32, XR_UV_BYTES = 8, XR_MAX_TEXTURES = 1024,
       XR_GPU_VERTEX_BYTES = 2 << 20 };
/* GL's clear mask bits. */
enum { XR_CLEAR_COLOR = 0x4000, XR_CLEAR_DEPTH = 0x100, XR_CLEAR_STENCIL = 0x400 };

/* One window vertex: x and y from the bottom left of the drawable, z window depth, colour 0 to 1, unit 0's coordinates. */
typedef struct { float x, y, z, w, color[4], s, t, q, s1, t1, q1; } XenosRasterVertex;   /* r38: s1, t1, q1 unit 1's */    /* w: the vertex's +0x0c, which is 1/w (g03p) */
void xenos_raster_read_vertex(const uint8_t *vertex, XenosRasterVertex *out);

/* What the caller hands with a drawing while unit 0's GL_TEXTURE_2D (container at state 4e00) or GL_TEXTURE_RECTANGLE_EXT
   (container at 4dfc) is on (NULL otherwise). */
typedef struct {
  uint32_t id;                       /* the container's address: names the texture */
  const uint8_t *container;          /* GLEngine's container (at least 0x200 bytes) */
  float unitBias;                    /* the unit's LOD bias (state 3200) */
  float envColor[4];                 /* GL_TEXTURE_ENV_COLOR of unit 0 (state 31c4) */
  /* r38: unit 1, read only while unit 1's GL_TEXTURE_2D is on with unit 0's (state targets): its container (state 4e14), LOD
     bias (3200 + 0x7c), environment colour (3240); container1 NULL: such drawings are refused (XT_TARGET) */
  uint32_t id1;
  const uint8_t *container1;
  float unitBias1;
  float envColor1[4];
} XenosRasterUnit;
/* A level of a texture the frame uses: converted at build to texture memory + offset. */
typedef struct {
  uint32_t id, levelNumber, revision, offset; XenosTextureLevel level; XenosTextureBase base;
  /* r39: a mip chain (levelNumber XR_CHAIN | base): levels base to top in chain[], levels 1 on from offset + mipOffset */
  uint32_t top, mipOffset;
  XenosTextureLevel chain[XT_MAX_LEVELS];
  int placed;                        /* r46 (xenos_texture_place): its texels are at offset already; the build does not convert it */
} XenosRasterTexture;
enum { XR_CHAIN = 0x100 };

typedef struct {
  XenosState state;                  /* scissor in picture rows from the top */
  uint32_t first, count;
  uint32_t textured, texture, texture2;   /* the indices into the frame's table: the level, and (trilinear) the next level */
  XenosTextureChoice choice;
  XenosFragmentKey key;
  float env[4];
  uint32_t texture1;                 /* r38: unit 1's level (key.mode1 not 0) */
  XenosTextureChoice choice1;
  float env1[4];
} XenosRasterBatch;
/* r45 C (decision 47): a band as built so far: the shaders loaded (NULL the vertex-colour pair; else the batch whose key and
   constants are loaded), texture constants 0 and 1 as set (the first setWords words), the last state sent. */
typedef struct {
  const XenosRasterBatch *loaded;
  uint32_t fetchSet[12], setWords;
  XenosState previous;
  uint32_t constants[64], constantsSet;   /* r45: the fragment constants last sent in this band (constantsSet 0: none) */
  uint32_t streams, offsetKnown, indexOffset;   /* r50d: the shared stream group set (1: two streams, 2: three; 0: none), the offset */
} XenosRasterBandState;
/* r45 C: one band of the finest plan (rows of 32), as its batches would build it: the words of its batches, and the last batch
   in it (its index + 1; 0 none). */
typedef struct { XenosRasterBandState at; uint32_t words, last; } XenosRasterStrip;
/* One submission's words (kXenosCheckMaxWords, the kernel's limit; the GLD checks that they are equal); the strips' count at
   most; the words kept free in each strip for what the count does not know at the time (a later depth or stencil clear changes
   the clear's state, and with it the first batch's state changes). */
enum { XR_PART_WORDS = 4096, XR_MAX_STRIPS = (XENOS_BANDS_MAX_SIDE + 31) / 32, XR_STRIP_MARGIN = 64 };
typedef struct {
  uint32_t width, height;
  XenosRasterReason reason;          /* XR_OK while everything so far is taken */
  uint32_t drawn, refusedAt;         /* drawings given; the one that gave the reason, from 1 */
  int cleared, clearedDepth, usesDepth;
  uint32_t depthLeft, depthTop, depthRight, depthBottom;   /* r49: the part the frame's depth clears defined (all of it after a full one) */
  int clearedStencil, usesStencil;   /* S1 (2026-12-14): a stencil clear in the frame; a drawing with the stencil test */
  uint32_t clearStencil;             /* S1: the clear's value, 8 bits */
  uint32_t clearColor;               /* ARGB */
  float clearDepth;
  uint32_t vertices, batches;
  uint32_t bands;                    /* r45: 0 the band plan's own bands; else about this many (xenos_raster_more_bands) */
  XenosRasterVertex vertex[XR_MAX_VERTICES];   /* x, y in picture coordinates from the top left, on the 1/16 grid */
  XenosRasterBatch batch[XR_MAX_BATCHES];
  uint32_t textures, textureBytes;
  XenosRasterTexture texture[XR_MAX_TEXTURES];
  XenosTextureReason textureReason;              /* why a texture was refused (XT_OK if none was) */
  /* r55p (decision 128): where XT_LEVELS was refused, for the first refusal of the frame: XR_LW_* place, its detail
     (XR_LE_* for a table entry, XT_LW_* for a check), the texture's id, the level, its width and height; 0s if none */
  uint32_t levelsWhere[6];
  uint32_t levelsEntryWhy;           /* r55p: why textureEntry or chainEntry gave -1 (XR_LE_*), set by them */
  uint32_t begins;                   /* r57a: xenos_raster_begin's count: a kept setup is of one frame */
  uint32_t noClearAt;                /* r53d: which check gave XR_NO_CLEAR (XR_NC_*), 0 if none */
  uint32_t depthNeed, depthNeedSite; /* r53e: the drawing's depth test dropped (`depthfree on`): XR_DN_*, and its check */
  /* r36 (2026-12-14): a frame whose first drawing comes without a colour clear starts from the drawable's present picture,
     if the caller named it (xenos_raster_picture); the picture is then the frame's first drawing, a rectangle texture */
  uint32_t bgAddress, bgRowBytes;
  int bgRowsTop, background;
  int twoUnits;                                  /* r38: a batch with two units: a third vertex stream at build */
  XenosTextureCache textureCache;                /* r46x: shared by the frame's drawings (reset at begin) */
  int finestDepth, finestOk;                     /* r46s: finestPlan kept for the frame (its depth word; -1: none yet) */
  XenosBands finest;
  double chainArea, bandArea;                    /* r41: pixels drawn from a GPU mip chain, and of them estimated within 0.05
                                                    of a switch of GL's lambda (xenos_texture_band_share; per unit) */
  uint8_t bgContainer[0x200];                    /* GLEngine's container layout describing the picture (xenos_texture_read) */
  /* r45 C (decision 47): the frame counted at record time in the bands of the finest plan (xenos_raster_more_bands' last), so
     that every band the frame has taken fits one submission: a batch that would make one too long is refused (XR_TOO_LONG)
     and the frame taken so far still builds. strips 0: not planned yet. */
  uint32_t strips, stripRows;
  float lastLo, lastHi;                          /* the last batch's vertex rows, for a triangle that joins it */
  int lastNaN;
  uint32_t stripMembers;                         /* the batches' bands summed: more than batches when one reaches two bands */
  uint32_t tooLongWanted, tooLongStrip;          /* XR_TOO_LONG: the words the band would have needed, and which band */
  uint32_t keepBatches, keepCount;               /* r45: the batches before the drawing being taken, and the last one's count */
  XenosRasterStrip strip[XR_MAX_STRIPS];
  /* r46: stripsTake's scratch (each strip's state and words after the batch, whether the batch reaches it) */
  XenosRasterBandState stripAfter[XR_MAX_STRIPS];
  uint32_t stripAdd[XR_MAX_STRIPS];
  uint8_t stripIn[XR_MAX_STRIPS];
  uint32_t stripOwnMost[XR_MAX_STRIPS];          /* r46: an upper bound of stripOwn for any state before the band's close */
  /* r51b: set by the queue's player around a drawing whose vertices are its packed copies (XR_PACKED_*: 64 bytes a vertex, the
     words xenos_raster_read_vertex reads, one after another); 0 from xenos_raster_begin, so every other drawing reads GLEngine's
     layout */
  int packedVertices;
} XenosRaster;
enum { XR_PACKED_WINDOW = 0, XR_PACKED_COLOR = 16, XR_PACKED_TEX0 = 32, XR_PACKED_TEX1 = 48, XR_PACKED_BYTES = 64 };   /* r51b */
/* r51b: a packed vertex (the queue's copy) read as xenos_raster_read_vertex reads GLEngine's */
void xenos_raster_read_packed(const uint8_t *vertex, XenosRasterVertex *out);

/* GL's polygon offset unit for the GPU's depth buffer [guess: 24 bits]. */
extern const float xenos_raster_depth_unit;

void xenos_raster_begin(XenosRaster *r, uint32_t width, uint32_t height);
/* r36: the drawable's present picture (32 bits a pixel, ARGB, row bytes; rowsTop: its first row is the top), named for a
   frame that may begin without a colour clear; after xenos_raster_begin, before the first drawing. Address 0: none. */
void xenos_raster_picture(XenosRaster *r, uint32_t address, uint32_t rowBytes, int rowsTop);
/* The texture id that marks the picture (no GL container behind it). */
enum { XR_BACKGROUND_ID = 0xfffffff0u };
/* The clear slot: mask as GL's; colour, depth and the scissor from the state. Only a clear that begins the frame is taken. */
XenosRasterReason xenos_raster_clear(XenosRaster *r, uint32_t mask, const XenosGLDState *s, const XenosGLDRaster *rs);
/* A drawing slot with count vertices (each a 256-byte GLEngine vertex; vertices[i] points to vertex i); unit as above. */
XenosRasterReason xenos_raster_draw(XenosRaster *r, uint32_t slot, const uint8_t *const *vertices, uint32_t count,
                                    const XenosGLDState *s, const XenosGLDRaster *rs, const XenosRasterUnit *unit);
/* r57a (row 305's profile: the drawing threads read and check each drawing's textures again, and 94 % of the drawings have the
   last one's): what a drawing works out from its state and textures alone. The queue's player keeps one and gives it to each
   drawing; same: this drawing's s, rs and unit equal the last one's given with this setup (`queue same`). Used again only in
   the same frame of the same raster; otherwise, and for a NULL setup, worked out as before. */
typedef struct {
  int ready;
  const XenosRaster *raster;
  uint32_t begins;
  XenosTextureInfo info, info1;
  XenosTextureMemo memo, memo1;
  XenosTextureBase textureBase, textureBase1;
  XenosFragmentKey key;
  double scaleS, scaleT;
  int chainKept, chainKept1, levelKept, levelKept1;
  uint32_t levelKeptAt, levelKeptAt1;
} XenosRasterSetup;
XenosRasterReason xenos_raster_draw_kept(XenosRaster *r, uint32_t slot, const uint8_t *const *vertices, uint32_t count,
                                         const XenosGLDState *s, const XenosGLDRaster *rs, const XenosRasterUnit *unit,
                                         XenosRasterSetup *kept, int same);
/* The frame's end: XR_OK if the whole frame is taken (then build it), else its reason. */
XenosRasterReason xenos_raster_end(XenosRaster *r);
/* r45 C: the fullest strip's words (with the band's own and the margin) and the number of batches that reach more than one
   strip is stripMembers - batches. */
uint32_t xenos_raster_fullest_strip(const XenosRaster *r);
/* r46: strip k's words as C counts them (its batches' words and its own, the margin included); 0 past the strips */
uint32_t xenos_raster_strip_count(const XenosRaster *r, uint32_t k);
/* r50: the frame's first plan: the smaller of the coarsest plan whose bands' strip counts each fit partWords and the hint's
   (the caller's bands from the frames before; 0 or 1: the coarsest plan); returns its bands, sets r->bands */
uint32_t xenos_raster_start_bands(XenosRaster *r, uint32_t partWords, uint32_t hint);

/* Where the batch puts things: vertices (XR_VERTEX_BYTES each, then the 4 KiB resolve rectangle), the picture (tiled, rows
   of destPitch pixels, as xenos_bands plans it). The CPU addresses are for writing the vertices. */
typedef struct {
  uint32_t vertexGpu, pictureGpu;
  volatile uint32_t *vertexCpu;
  uint32_t vertexBytes;              /* room at vertexGpu */
  /* Textures (frames with a texture only): where the levels go (4 KiB aligned), and how to read GLEngine's memory: the bytes at
     an address GLEngine gave (a level's picture, a container); in the GLD the address itself. */
  uint32_t textureGpu, textureBytes;
  volatile uint32_t *textureCpu;
  const uint8_t *(*memory)(void *context, uint32_t address);
  void *context;
  int uploaded;                      /* r46 (conf `uploads once`): this frame's textures and vertices are written already (a frame
                                        built again with more bands): the first part only checks the textures' revisions */
  /* r46 (conf `background last`): when not 0, the frame's background (the drawable's picture, XR_BACKGROUND_ID) is read from
     here instead of being converted: a tiled ARGB picture of the frame's size and of pitch xenos_texture_pitch(width) (the
     previous GPU frame's picture, which the caller knows to be the drawable's bytes in the drawable's row order) */
  uint32_t backgroundGpu;
} XenosRasterMemory;
/* A1b (2026-12-13): a shift in texels of the chosen level, added to s and t of every triangle drawn with NEAREST (0: none);
   set by the App GLD from its configuration ("nearest N", N/65536 texel). */
extern double xenos_raster_nearest_offset;
/* r49 (conf `depth part`, the play start of 2026-12-15: Quake 3's menu clears the depth of its banner's viewport only): a frame's
   first depth clear may be of a part; a drawing with the depth test is then taken only when its scissor lies inside the parts its
   depth clears defined (GL leaves the rest as it was, which the GPU's bands do not keep). 0: such a clear is refused (XR_CLEAR). */
extern int xenos_raster_depth_part;
/* r50d (conf `streams shared`): textured batches share one stream group per band and name their first vertex in VGT_INDX_OFFSET */
extern int xenos_raster_shared_streams;
extern double xenos_raster_z_scale;        /* r25: a vertex's z times this (1: as given) */
/* r53d (row 252's first start: every frame Apple's with XR_NO_CLEAR, the check not known): which of the five checks refused */
enum { XR_NC_STENCIL = 1, XR_NC_DEPTH = 2, XR_NC_DEPTH_PART = 3, XR_NC_BACKGROUND = 4, XR_NC_END = 5 };
/* r55p: XT_LEVELS's places (levelsWhere[0]): the rectangle's level 0 empty; unit 0's chain entry, level entry, second level
   entry (trilinear); unit 1's entry; the check of unit 0's and unit 1's texture; the level choice of unit 0 and unit 1.
   A table entry's detail (levelsWhere[1]): the level's revision changed in the frame, its picture changed, the chain's top
   changed, a chain level's revision or picture changed, the frame's table full. */
enum { XR_LW_RECT = 1, XR_LW_CHAIN = 2, XR_LW_LEVEL = 3, XR_LW_LEVEL2 = 4, XR_LW_UNIT1 = 5, XR_LW_CHECK = 6, XR_LW_CHECK1 = 7,
       XR_LW_CHOOSE = 8, XR_LW_CHOOSE1 = 9 };
enum { XR_LE_REVISION = 1, XR_LE_PICTURE = 2, XR_LE_TOP = 3, XR_LE_CHAIN_LEVEL = 4, XR_LE_FULL = 5, XR_LE_BYTES = 6 };
/* r55q (decision 128 (2), row 300: the load's frame, id's RB_ShowImages, draws every image once and filled the 256 entries):
   the table holds 1,024 (xenos_texture_place's XTP_MAX), and a frame's textures at most XR_MAX_TEXTURE_BYTES, the area
   `cache 32` already holds, so the area never grows for such a frame; past it the entry is refused (XR_LE_BYTES), as a full
   table was before. */
enum { XR_MAX_TEXTURE_BYTES = 32 << 20 };
extern float xenos_raster_refused_z;       /* r25: the z (scaled, with offset) of the last vertex refused for its depth range;
                                              r27: also the q of the last vertex refused as projective */
extern float xenos_raster_refused_w;       /* r28: that vertex's +0x0c word (1/w) */
extern int xenos_raster_keep_constants;   /* r45 (conf `constants keep`, decision 48 b): the fragment constants not sent again
                                             after a shader switch when they are what the band last sent (0: off) */
/* r46 (G-2): a clock in microseconds (NULL: nothing timed); the time xenos_raster_build_part spent since the caller last zeroed
   these: [0] the textures (the revision checks and the conversion), [1] the vertices, [2] the bands' commands; the texels
   converted; and xenos_raster_build_uploaded, 1 when the last call wrote the textures and the vertices. */
extern uint32_t (*xenos_raster_clock)(void);
extern uint32_t xenos_raster_spent[3], xenos_raster_texels, xenos_raster_build_uploaded;
extern int xenos_raster_convert_blocks;
/* r46: the words each band of the last build took (band 0 with the first part's uploads and syncs before it), as C counts a
   strip without its margin; for tests (test-raster compares them with C's counts at the finest plan) */
extern uint32_t xenos_raster_band_words[XR_MAX_STRIPS];
/* r46n (conf `count on`): C refuses a strip (XR_TOO_LONG) over this many words; XR_PART_WORDS by default. Set higher, C refuses
   nothing as too long and xenos_raster_strip_count gives each band's whole count at the frame's end. */
extern uint32_t xenos_raster_strip_limit;
/* r46 (conf `margin N`): the words C adds to each strip's count before comparing with XR_PART_WORDS (XR_STRIP_MARGIN by default);
   test-raster finds C's count without the margin equal to the built band's words, or one more */
extern uint32_t xenos_raster_strip_margin;   /* r46 (conf `convert tile`): xenos_texture_convert_blocks (0: xenos_texture_convert) */
extern int xenos_raster_rgb_shared;       /* r45 (conf `programs shared`, decision 48 b): RGB batches on the RGBA program (0: off) */
extern int xenos_raster_lod_gpu;           /* gpulod (decision 61): conf `lod gpu`, default off */
extern int xenos_raster_mip_gpu;           /* r39: XT_PERSPECTIVE drawings with the GPU's mip chain (conf `mipmaps gpu`) */
/* r53e: conf `depthfree on`: a depth test that no stored depth can fail is dropped where the frame has no depth clear for it
   (checks 2 and 3): depth writes off, and GL_ALWAYS, or GL_LEQUAL with every vertex's window depth exactly 0 (a stored depth
   is never below 0). The drawing is then drawn without the depth test; any other vertex depth refuses it as before. */
enum { XR_DN_NONE = 0, XR_DN_ZERO = 1, XR_DN_ANY = 2 };
extern int xenos_raster_depth_free;   /* r53h: depth writes on too where the frame has no depth clear; range 0 to 1, no offset */
extern int xenos_raster_homogeneous;       /* r28: q equal to 1/w divided out of s and t (conf `homogeneous on`) */
/* Bytes of vertex memory and of texture memory the frame needs. */
uint32_t xenos_raster_vertex_bytes(const XenosRaster *r);
uint32_t xenos_raster_texture_bytes(const XenosRaster *r);
/* Writes the vertices and the whole batch (every band: clear, the batches, resolve; then the picture made visible to the CPU).
   Returns the number of words, 0 on overflow, too little vertex memory or a frame not taken. */
/* r44: why the last build (or part) gave 0: XR_BUILD_FRAME the frame refused, not cleared or its vertices too large;
   TEXTURE_ROOM the texture memory; PLAN no band plan, or the band past the last; REVISION / CHAIN_REVISION a level changed since
   its drawing; UPLOAD_OVERFLOW the uploads' synchronisation did not fit; SHADERS a fragment program not built; BAND_OVERFLOW one
   band's commands longer than one submission, xenos_raster_build_batch the first batch that did not fit (batches: the band's end).
   Set by every build; read under the caller's lock. */
enum { XR_BUILD_OK, XR_BUILD_FRAME, XR_BUILD_TEXTURE_ROOM, XR_BUILD_PLAN, XR_BUILD_REVISION, XR_BUILD_CHAIN_REVISION,
       XR_BUILD_UPLOAD_OVERFLOW, XR_BUILD_SHADERS, XR_BUILD_BAND_OVERFLOW };
extern uint32_t xenos_raster_build_why, xenos_raster_build_batch;

/* r45: the frame's band plan (its own, or more bands after xenos_raster_more_bands), for the build and the picture's copy alike.
   0 if no plan fits. */
int xenos_raster_plan(const XenosRaster *r, XenosBands *plan);
/* r45: a band longer than one submission (XR_BUILD_BAND_OVERFLOW): plan the frame again with about twice the bands, down to bands
   of 32 rows; each band builds only the batches whose rows touch it. 1 if there are more bands now (build again from band 0),
   0 if the bands are already the smallest. */
int xenos_raster_more_bands(XenosRaster *r);

uint32_t xenos_raster_build(const XenosRaster *r, const XenosRasterMemory *m, XenosCmd *cmd);
/* The same over several submissions, split between bands: call with *band 0 for the first part (it writes the vertices and the
   textures), then with the *band it left, each part in its own command buffer submitted after the one before, until *band is the
   plan's band count (the last part makes the picture visible). Returns the part's words; 0 if not even one band fits, or as above.
   [guess, not seen on hardware: memory written and synced in an earlier submission stays valid for the later ones] */
uint32_t xenos_raster_build_part(const XenosRaster *r, const XenosRasterMemory *m, XenosCmd *cmd, uint32_t *band);
/* r50f (conf `split N`): as xenos_raster_build_part, and with xenos_raster_split_words not 0 a band may also be split between two
   of its batches: when its piece in this part would pass xenos_raster_split_words words (its close counted) or the part's room, the
   part ends after the batch before, with no resolve, and *batch names the batch it stopped at; the next part (call with the same
   *band and *batch) sets the band's surface, viewport, scissor, shaders and state again (HiZ off, as every band), draws the rest
   in the EDRAM the piece before left and resolves. A piece holds at least one batch. Start a frame with *band and *batch 0.
   [rows 216 and 221, 0.0.6d8 under the full screen: EDRAM kept its colour and depth between two submissions, 600 of 600 frames;
   another client's submission in between is not guarded against: the GLD counts the gaps in the fence sequence] */
extern uint32_t xenos_raster_split_words;
extern uint32_t xenos_raster_split_pieces;   /* pieces ended without a resolve, since the caller last zeroed it */
uint32_t xenos_raster_build_split(const XenosRaster *r, const XenosRasterMemory *m, XenosCmd *cmd, uint32_t *band, uint32_t *batch);
#endif
