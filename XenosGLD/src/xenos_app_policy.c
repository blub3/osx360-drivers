/* xenos_app_policy.c: G-07's first form (xenos_app_policy.h). */
#include "xenos_app_policy.h"
#include <string.h>

void xenos_app_init(XenosAppPolicy *p, uint32_t enter, uint32_t backoffCap, uint32_t forgive) {
  memset(p, 0, sizeof *p);
  p->enter = enter ? enter : 1;
  p->backoffCap = backoffCap < p->enter ? p->enter : backoffCap;
  p->forgive = forgive ? forgive : 1;
  p->backoff = p->enter;
  p->mode = XA_STOCK;
}

XenosAppMode xenos_app_begin(XenosAppPolicy *p) {
  p->inFrame = 1; p->moved = 0; p->shadowRefused = 0; p->depthUsed = 0; p->moveDepth = 0;
  p->frames++;
  return p->mode;
}

XenosAppAction xenos_app_call(XenosAppPolicy *p, int refused, int depth) {
  if (!p->inFrame) return XA_DRAW_STOCK;              /* outside a frame (no clear seen): Apple's, as G-03 says */
  if (p->mode == XA_STOCK) {
    if (refused) p->shadowRefused = 1;
    return XA_DRAW_STOCK;
  }
  if (p->moved) return XA_DRAW_STOCK;                 /* the rest of a moved frame */
  if (!refused) { if (depth) p->depthUsed = 1; return XA_DRAW_GPU; }
  p->moved = 1; p->moves++;
  p->moveDepth = p->depthUsed;                       /* Apple's renderer needs the depth drawn so far */
  if (p->moveDepth) p->depthMoves++;
  return XA_MOVE;
}

XenosAppEnd xenos_app_end(XenosAppPolicy *p) {
  XenosAppEnd end = XA_END_STOCK;
  if (!p->inFrame) return end;
  p->inFrame = 0;
  if (p->mode == XA_GPU) {
    if (!p->moved) {                                  /* a whole GPU frame */
      end = XA_END_SUBMIT; p->gpuFrames++;
      if (++p->gpuStreak >= p->forgive) { p->backoff = p->enter; p->gpuStreak = 0; }
      return end;
    }
    p->stockFrames++;                                 /* moved: back to Apple's, with the back-off */
    p->mode = XA_STOCK; p->clean = 0; p->gpuStreak = 0;
    p->holdoff = p->backoff;
    p->backoff = p->backoff > p->backoffCap / 2 ? p->backoffCap : p->backoff * 2;
    return end;
  }
  p->stockFrames++;
  if (p->holdoff) p->holdoff--;
  p->clean = p->shadowRefused ? 0 : p->clean + 1;
  if (p->clean >= p->enter && !p->holdoff) { p->mode = XA_GPU; p->entries++; p->gpuStreak = 0; }
  return end;
}
