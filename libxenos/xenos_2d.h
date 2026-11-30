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

/* A tiled 32-bit ARGB surface; pitch in pixels, a multiple of 32, rows up to whole blocks of 32. */
typedef struct {
  uint32_t gpu;                      /* 4 KiB aligned */
  uint32_t width, height, pitch, rows;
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
} Xenos2DOp;

/* Where the vertices go: one allocation, 4 KiB aligned, at least XENOS_2D_SCRATCH bytes; chunk n uses its own part. */
typedef struct { uint32_t gpu; volatile uint32_t *cpu; } Xenos2DScratch;
enum { XENOS_2D_SCRATCH_CHUNK = 1024, XENOS_2D_MAX_CHUNKS = 64, XENOS_2D_SCRATCH = XENOS_2D_SCRATCH_CHUNK * XENOS_2D_MAX_CHUNKS };

/* Fills in pitch and rows. Returns the surface's bytes, 0 if the size is 0 or larger than 8,192. */
uint32_t xenos_2d_surface_init(Xenos2DSurface *surface, uint32_t gpu, uint32_t width, uint32_t height);
/* Word of a pixel. */
uint32_t xenos_2d_word(const Xenos2DSurface *surface, uint32_t x, uint32_t y);
/* Number of chunks of an operation; 0 if it is empty or not valid (outside the surfaces). */
uint32_t xenos_2d_chunks(const Xenos2DOp *op);
/* Records chunk n (in the order of execution) with its own sync and flush. Returns 1. */
int xenos_2d_record(XenosCmd *cmd, const Xenos2DOp *op, uint32_t chunk, const Xenos2DScratch *scratch);
/* The CPU result of an operation on a destination pixel (the reference): source is the copy's source pixel before the operation. */
uint32_t xenos_2d_reference(const Xenos2DOp *op, uint32_t source, uint32_t destination);

#ifdef __cplusplus
}
#endif

#endif
