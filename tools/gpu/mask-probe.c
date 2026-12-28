/* mask-probe.c: which words of GLEngine's memory change when a program calls glColorMask (2026-12-13, after queue 90 found
 * that Apple's renderer ignores the colour mask zeroed in the state block alone). Reads its own process only, nothing of
 * Apple's code. The GLD's context (the record whose word +0xd8 holds the state block's address, XGS_C_STATE) was the CGL
 * context + 0x1600 in queue 88's two runs; the program checks that the record's word +0xd8 points at a block whose colour
 * mask bytes (+0x2e40) read 1 1 1 1 before it relies on it. Then: snapshot the record (0x2000 bytes) and the state block
 * (0x8000), glColorMask(0, 0, 0, 0), snapshot again, list every changed word; then a drawing, snapshot, list; then
 * glColorMask(1, 1, 1, 1) and the same.
 *   mask-probe [RECORD_OFFSET]     hex, default 1600
 * Build: cc -O2 -o mask-probe mask-probe.c -framework OpenGL  (for 10.4). A user-space program; it changes nothing. */
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { W = 64, H = 64, kRecord = 0x2000, kState = 0x8000, kMask = 0x2e40, kStateWord = 0xd8, kCgl = 0x1600 };
static uint8_t cglBefore[kCgl];
static const uint8_t *cgl;   /* the CGL context itself, up to the record (queue 91: glColorMask changed nothing in the record) */
static uint8_t recordBefore[kRecord], stateBefore[kState];

static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

static void snap(const uint8_t *record, const uint8_t *state) { memcpy(recordBefore, record, kRecord); memcpy(stateBefore, state, kState); memcpy(cglBefore, cgl, kCgl); }

static void diff(const char *what, const uint8_t *record, const uint8_t *state) {
  unsigned i, n = 0;
  printf("== %s\n", what);
  for (i = 0; i < kCgl; i += 4)
    if (memcmp(cgl + i, cglBefore + i, 4) && n++ < 40) printf("  cgl    +%04x: %08x -> %08x\n", i, be32(cglBefore + i), be32(cgl + i));
  for (i = 0; i < kRecord; i += 4)
    if (memcmp(record + i, recordBefore + i, 4) && n++ < 40) printf("  record +%04x: %08x -> %08x\n", i, be32(recordBefore + i), be32(record + i));
  for (i = 0; i < kState; i += 4)
    if (memcmp(state + i, stateBefore + i, 4) && n++ < 80) printf("  state  +%04x: %08x -> %08x\n", i, be32(stateBefore + i), be32(state + i));
  printf("  %u words changed\n", n);
}

int main(int argc, char **argv) {
  const unsigned long offset = argc > 1 ? strtoul(argv[1], NULL, 16) : 0x1600;
  CGLPixelFormatAttribute a[] = {kCGLPFAOffScreen, kCGLPFAColorSize, 32, kCGLPFAAlphaSize, 8, kCGLPFADepthSize, 24,
                                 kCGLPFARendererID, (CGLPixelFormatAttribute)0x20400, 0};
  CGLPixelFormatObj pf;
  CGLContextObj ctx;
  GLint npf = 0;
  static uint32_t colour[W * H];
  const uint8_t *record, *state;
  uint32_t stateAddress;
  if (CGLChoosePixelFormat(a, &pf, &npf) || pf == NULL) { printf("mask-probe: no pixel format\n"); return 1; }
  if (CGLCreateContext(pf, NULL, &ctx) || CGLSetOffScreen(ctx, W, H, W * 4, colour) || CGLSetCurrentContext(ctx)) {
    printf("mask-probe: no context\n"); return 1;
  }
  glViewport(0, 0, W, H);
  glClearColor(0, 0, 0, 1);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  glFinish();
  record = (const uint8_t *)ctx + offset;
  cgl = (const uint8_t *)ctx;
  stateAddress = be32(record + kStateWord);
  state = (const uint8_t *)(uintptr_t)stateAddress;
  printf("mask-probe: CGL context %p, record %p, state %08x\n", (void *)ctx, (const void *)record, stateAddress);
  if (stateAddress == 0 || state[kMask] != 1 || state[kMask + 1] != 1 || state[kMask + 2] != 1 || state[kMask + 3] != 1) {
    printf("mask-probe: the record's +0xd8 does not lead to a state block with the colour mask 1 1 1 1; stopped\n");
    return 1;
  }
  snap(record, state);
  glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
  diff("after glColorMask(0, 0, 0, 0)", record, state);
  snap(record, state);
  glBegin(GL_TRIANGLES); glVertex2f(-1, -1); glVertex2f(1, -1); glVertex2f(0, 1); glEnd();
  glFinish();
  diff("after a drawing and glFinish", record, state);
  snap(record, state);
  glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
  diff("after glColorMask(1, 1, 1, 1)", record, state);
  snap(record, state);
  glBegin(GL_TRIANGLES); glVertex2f(-1, -1); glVertex2f(1, -1); glVertex2f(0, 1); glEnd();
  glFinish();
  diff("after a second drawing and glFinish", record, state);
  printf("mask-probe: the triangle's centre pixel %08x (white if the last drawing wrote colour)\n", colour[(H / 2) * W + W / 2]);
  CGLSetCurrentContext(NULL); CGLDestroyContext(ctx); CGLDestroyPixelFormat(pf);
  return 0;
}
