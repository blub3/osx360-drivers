/*
 * ov1-batch.h: the batches of ov1-overlap, the overlap test (decision 135). Plain C over libxenos' 2D recorder, shared by
 * ov1-overlap (Tiger) and the host test test-ov1-batch.c.
 *
 * Three kinds of batch, each recorded once and submitted again and again (the kernel copies a batch's words at each
 * submit, and the vertices in the scratch never change):
 *   - the long batch (thread A): `fills` whole-surface fills of the client's own 1920 x 1080 surface, the stand-in for
 *     frame N's drawing;
 *   - the copy (thread A): a small linear picture (480 x 270) stretched onto the whole of the attached back buffer, the
 *     stand-in for the presenter's copy; one batch for each of the two buffers;
 *   - the small batch (thread B): `fills` whole-surface fills of a small surface of the client's own, the stand-in for
 *     frame N+1's first batches.
 * Each fill and the copy get their own scratch part (a fill's colour is in its vertices, xenos_2d.c putColorQuad).
 */
#ifndef ov1_batch_h
#define ov1_batch_h

#include <stdint.h>
#include <string.h>
#include "xenos_cmd.h"
#include "xenos_2d.h"
#include "fs-frame.h"

enum { kOv1SourceWidth = 480, kOv1SourceHeight = 270, kOv1SourcePitch = 512 };

/* The scratch bytes one whole-surface fill of dst needs (0: the surface cannot be filled in one operation). */
static inline uint32_t ov1_fill_part(const Xenos2DSurface *dst) {
  Xenos2DOp op;
  uint32_t chunks;
  memset(&op, 0, sizeof(op));
  op.kind = XENOS_2D_FILL;
  op.mode = XENOS_2D_REPLACE;
  op.dst = *dst;
  op.rect.right = dst->width;
  op.rect.bottom = dst->height;
  chunks = xenos_2d_chunks(&op);
  if (chunks == 0 || chunks > XENOS_2D_MAX_CHUNKS) return 0;
  return chunks * XENOS_2D_SCRATCH_CHUNK;
}

/* Records `fills` whole-surface fills of dst after what cmd holds, the colours from `colour` on (+0x010101 each), fill n
   at scratch part n. Returns 1, 0 if it does not fit (cmd or scratchBytes). */
static inline int ov1_fills(XenosCmd *cmd, const Xenos2DSurface *dst, const Xenos2DScratch *scratch, uint32_t scratchBytes,
                            uint32_t fills, uint32_t colour) {
  const uint32_t part = ov1_fill_part(dst);
  Xenos2DOp op;
  uint32_t n, chunk, chunks;
  if (part == 0 || fills == 0 || (uint64_t)fills * part > scratchBytes) return 0;
  memset(&op, 0, sizeof(op));
  op.kind = XENOS_2D_FILL;
  op.mode = XENOS_2D_REPLACE;
  op.dst = *dst;
  op.rect.right = dst->width;
  op.rect.bottom = dst->height;
  chunks = part / XENOS_2D_SCRATCH_CHUNK;
  for (n = 0; n < fills; n++) {
    Xenos2DScratch own;
    own.gpu = scratch->gpu + n * part;
    own.cpu = scratch->cpu + n * part / 4;
    op.color = 0xFF000000u | ((colour + n * 0x010101u) & 0x00FFFFFFu);
    for (chunk = 0; chunk < chunks; chunk++) {
      if (!xenos_2d_record(cmd, &op, chunk, &own)) return 0;
    }
  }
  return !cmd->overflow;
}

/* The copy's source: linear ARGB, kOv1SourceWidth x kOv1SourceHeight, pitch kOv1SourcePitch. Returns its bytes (the rows
   rounded up to 32, as the kernel's check counts them: fs-test.c, row 175), 0 on failure. */
static inline uint32_t ov1_source(Xenos2DSurface *src, uint32_t gpu) {
  const uint32_t needed = xenos_2d_linear_init(src, gpu, kOv1SourceWidth, kOv1SourceHeight, kOv1SourcePitch, XENOS_2D_ARGB);
  const uint32_t bytes = kOv1SourcePitch * ((kOv1SourceHeight + 31) & ~31u) * 4;
  return needed != 0 && needed <= bytes ? bytes : 0;
}

/* Records the copy of src stretched onto the whole of the buffer at `buffer` (fs-frame.h's copy, as fs-test scaled). */
static inline int ov1_copy(XenosCmd *cmd, uint32_t buffer, const Xenos2DSurface *src, const Xenos2DScratch *scratch) {
  Xenos2DSurface dst;
  fs_surface(&dst, buffer);
  return fs_record_copy(cmd, &dst, src, scratch);
}

#endif /* ov1_batch_h */
