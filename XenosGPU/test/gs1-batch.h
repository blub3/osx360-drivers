/*
 * gs1-batch.h: a slow batch for gs1's ring test (the lead's condition 3 of 2026-12-15). Plain C over libxenos' 2D recorder,
 * shared by gs1-submit (Tiger) and the host test test-gs1-batch.c.
 *
 * The batch is whole-surface fills of dst, recorded by xenos_2d_record, as many as fit, then type-2 NOPs up to exactly
 * `words`. All fills but the last use `first`, the last uses `last`, so the surface ends in `last` only if the command
 * processor read the whole batch. The colour is in a fill's vertices (xenos_2d.c, putColorQuad), so each fill has its own
 * part of the scratch: chunks x XENOS_2D_SCRATCH_CHUNK bytes each, scratchBytes in all. Each fill draws and resolves
 * every pixel of dst, so a batch of a 1920 x 1080 surface keeps the GPU busy for milliseconds and the ring full behind it.
 */
#ifndef gs1_batch_h
#define gs1_batch_h

#include <stdint.h>
#include <string.h>
#include "xenos_cmd.h"
#include "xenos_2d.h"

enum { kGs1Nop = 0x80000000u };

/* Returns the fills recorded (0 on failure: no chunks, the scratch too small, or not two fills in `words`); *perFill gets
   one fill's words, *chunksOut a fill's chunks. cmd must have room for `words`. */
static inline uint32_t gs1_fill_batch(XenosCmd *cmd, uint32_t words, const Xenos2DSurface *dst, const Xenos2DScratch *scratch,
                                      uint32_t scratchBytes, uint32_t first, uint32_t last, uint32_t *perFill,
                                      uint32_t *chunksOut) {
  Xenos2DOp op;
  Xenos2DScratch own;
  uint32_t chunks, fills, n, chunk, start, part;
  memset(&op, 0, sizeof(op));
  op.kind = XENOS_2D_FILL;
  op.mode = XENOS_2D_REPLACE;
  op.dst = *dst;
  op.rect.left = op.rect.top = 0;
  op.rect.right = dst->width;
  op.rect.bottom = dst->height;
  chunks = xenos_2d_chunks(&op);
  *perFill = 0;
  *chunksOut = chunks;
  part = chunks * XENOS_2D_SCRATCH_CHUNK;
  if (chunks == 0 || chunks > XENOS_2D_MAX_CHUNKS || cmd->capacity < words || scratchBytes < part) return 0;
  /* One fill, to learn its size. */
  start = cmd->count;
  op.color = first;
  for (chunk = 0; chunk < chunks; chunk++) {
    if (!xenos_2d_record(cmd, &op, chunk, scratch)) return 0;
  }
  if (cmd->overflow) return 0;
  *perFill = cmd->count - start;
  if (*perFill == 0 || start + *perFill > words) return 0;
  fills = (words - start) / *perFill;
  if (fills > scratchBytes / part) fills = scratchBytes / part;
  for (n = 1; n < fills; n++) {
    own.gpu = scratch->gpu + n * part;
    own.cpu = scratch->cpu + n * part / 4;
    op.color = n + 1 == fills ? last : first;
    for (chunk = 0; chunk < chunks; chunk++) {
      if (!xenos_2d_record(cmd, &op, chunk, &own)) return 0;
    }
  }
  if (cmd->overflow || cmd->count > words) return 0;
  if (fills == 1) return 0;            /* the first fill's colour would be the last one's */
  while (cmd->count < words) cmd->words[cmd->count++] = kGs1Nop;
  return fills;
}

#endif
