/* u2-probe.c: G-07's unknown U2 by experiment (docs/gpu-app-frames.md, section 2, item 4): where Apple's software renderer
 * keeps an off-screen context's depth buffer, and in which form. It reads nothing of Apple's code: it clears the depth of
 * its own context to a known value, finds that value in its own memory, then draws a known shape and reads which words
 * changed. Prints the candidates and, for the best one, the encoding, the row stride, the row order and the bytes per pixel.
 *   u2-probe [RENDERER [W H]]   RENDERER in hex, default 20400 (GLRendererFloat); 0 lets CGL choose; W x H default 200 x 120
 * Build: cc -O2 -o u2-probe u2-probe.c -framework OpenGL  (Tiger and Leopard). A user-space program; it changes nothing. */
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <mach/mach.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MAXC = 64 };
static unsigned W = 200, H = 120;   /* u2-probe [RENDERER [W H]]: at least 100 x 40, at most 2048 square */
static const double kClear = 0.3125, kNear = 0.8125;   /* exact in binary */

typedef struct { const char *name; unsigned bytes; uint32_t clear, near; } Code;
typedef struct { vm_address_t at; unsigned code; unsigned run; } Cand;

static Code codes[8];
static unsigned ncodes;

static void addCode(const char *name, unsigned bytes, uint32_t c, uint32_t n) {
  codes[ncodes].name = name; codes[ncodes].bytes = bytes; codes[ncodes].clear = c; codes[ncodes].near = n; ncodes++;
}

static uint32_t word(const uint8_t *p, unsigned bytes) {
  return bytes == 4 ? *(const uint32_t *)p : *(const uint16_t *)p;
}

/* every readable, writable region: runs of at least W words equal to a code's clear value */
static unsigned scan(Cand *c) {
  vm_address_t at = 0;
  unsigned n = 0;
  for (;;) {
    vm_size_t size = 0;
    vm_region_basic_info_data_t info;
    mach_msg_type_number_t count = VM_REGION_BASIC_INFO_COUNT;
    mach_port_t object;
    if (vm_region(mach_task_self(), &at, &size, VM_REGION_BASIC_INFO, (vm_region_info_t)&info, &count, &object) != KERN_SUCCESS)
      break;
    if ((info.protection & (VM_PROT_READ | VM_PROT_WRITE)) == (VM_PROT_READ | VM_PROT_WRITE) && size >= W * 2) {
      unsigned k;
      for (k = 0; k < ncodes; k++) {
        const unsigned b = codes[k].bytes;
        const uint8_t *p = (const uint8_t *)at, *end = p + size - b;
        unsigned run = 0;
        const uint8_t *start = p;
        for (; p <= end; p += b) {
          if (word(p, b) == codes[k].clear) { if (run++ == 0) start = p; }
          else {
            if (run >= W && n < MAXC) { c[n].at = (vm_address_t)start; c[n].code = k; c[n].run = run; n++; }
            run = 0;
          }
        }
        if (run >= W && n < MAXC) { c[n].at = (vm_address_t)start; c[n].code = k; c[n].run = run; n++; }
      }
    }
    at += size;
  }
  return n;
}

int main(int argc, char **argv) {
  const long renderer = argc > 1 ? strtol(argv[1], NULL, 16) : 0x20400;
  CGLPixelFormatAttribute a[16];
  CGLPixelFormatObj pf;
  CGLContextObj ctx;
  GLint npf = 0, i = 0;
  uint32_t *colour;
  Cand c[MAXC];
  unsigned n, k, best = MAXC;
  float f;
  if (argc > 3) { W = (unsigned)atoi(argv[2]); H = (unsigned)atoi(argv[3]); }
  if (W < 100 || H < 40 || W > 2048 || H > 2048) { printf("u2-probe: size out of range\n"); return 2; }
  if ((colour = calloc(W * H, 4)) == NULL) return 1;
  a[i++] = kCGLPFAOffScreen; a[i++] = kCGLPFAColorSize; a[i++] = 32; a[i++] = kCGLPFAAlphaSize; a[i++] = 8;
  a[i++] = kCGLPFADepthSize; a[i++] = 24;
  if (renderer) { a[i++] = kCGLPFARendererID; a[i++] = (CGLPixelFormatAttribute)renderer; }
  a[i] = 0;
  if (CGLChoosePixelFormat(a, &pf, &npf) || pf == NULL) { printf("u2-probe: no pixel format for renderer %lx\n", renderer); return 1; }
  { GLint v = 0; CGLDescribePixelFormat(pf, 0, kCGLPFADepthSize, &v); printf("u2-probe: renderer %lx, depth size %d\n", renderer, (int)v); }
  if (CGLCreateContext(pf, NULL, &ctx) || CGLSetOffScreen(ctx, W, H, W * 4, colour) || CGLSetCurrentContext(ctx)) {
    printf("u2-probe: no context\n"); return 1;
  }
  printf("u2-probe: GL_RENDERER %s\n", (const char *)glGetString(GL_RENDERER));
  f = (float)kClear; addCode("float32", 4, *(uint32_t *)&f, 0);
  f = (float)kNear; codes[0].near = *(uint32_t *)&f;
  addCode("uint32", 4, (uint32_t)(kClear * 4294967295.0 + 0.5), (uint32_t)(kNear * 4294967295.0 + 0.5));
  addCode("uint24 low", 4, (uint32_t)(kClear * 16777215.0 + 0.5), (uint32_t)(kNear * 16777215.0 + 0.5));
  addCode("uint24 high", 4, (uint32_t)(kClear * 16777215.0 + 0.5) << 8, (uint32_t)(kNear * 16777215.0 + 0.5) << 8);
  addCode("uint16", 2, (uint32_t)(kClear * 65535.0 + 0.5), (uint32_t)(kNear * 65535.0 + 0.5));
  /* clear to kClear */
  glViewport(0, 0, W, H);
  glClearColor(0, 0, 0, 1);
  glClearDepth(kClear);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  glFinish();
  { GLfloat d = -1; glReadPixels(5, 5, 1, 1, GL_DEPTH_COMPONENT, GL_FLOAT, &d); printf("u2-probe: read back after clear %.6f\n", d); }
  n = scan(c);
  printf("u2-probe: %u x %u, %u runs of at least %u words equal to the clear\n", W, H, n, W);
  for (k = 0; k < n; k++) {
    printf("  run %u: %08lx %-11s %u words (%u bytes)\n", k, (unsigned long)c[k].at, codes[c[k].code].name, c[k].run, c[k].run * codes[c[k].code].bytes);
    if (c[k].run >= W * H && best == MAXC) best = k;
  }
  /* a known shape: depth kNear over x in [40, 80) and y in [10, 30) (GL rows, from the bottom), the depth test on */
  glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, W, 0, H, -1, 1);
  glMatrixMode(GL_MODELVIEW); glLoadIdentity();
  glEnable(GL_DEPTH_TEST); glDepthFunc(GL_ALWAYS);
  glBegin(GL_QUADS);
  { const GLfloat z = (GLfloat)(-(2 * kNear - 1));   /* glOrtho(-1, 1): z_ndc = -z; window depth = (z_ndc + 1) / 2 */
    glColor3f(1, 1, 1); glVertex3f(40, 10, z); glVertex3f(80, 10, z); glVertex3f(80, 30, z); glVertex3f(40, 30, z); }
  glEnd();
  glFinish();
  { GLfloat d = -1; glReadPixels(50, 20, 1, 1, GL_DEPTH_COMPONENT, GL_FLOAT, &d); printf("u2-probe: read back inside the shape %.6f (meant %.6f)\n", d, kNear); }
  for (k = 0; k < n; k++) {
    const Code *code = &codes[c[k].code];
    const uint8_t *p = (const uint8_t *)c[k].at;
    unsigned j, changed = 0, first = ~0u, last = 0, nearCount = 0;
    for (j = 0; j < c[k].run; j++) {
      const uint32_t v = word(p + j * code->bytes, code->bytes);
      if (v != code->clear) { changed++; if (first == ~0u) first = j; last = j; if (v == code->near) nearCount++; }
    }
    if (!changed) continue;
    printf("  run %u changed: %u words, %u equal to the shape's depth in this code; first %u, last %u\n", k, changed, nearCount, first, last);
    if (changed) {
      /* the stride: the distance between the first changed words of consecutive changed rows */
      unsigned second = ~0u;
      for (j = first + 1; j <= last; j++)
        if (word(p + j * code->bytes, code->bytes) != code->clear && word(p + (j - 1) * code->bytes, code->bytes) == code->clear) { second = j; break; }
      if (second != ~0u) {
        const unsigned stride = second - first, row = first / stride, col = first % stride;
        printf("    stride %u words (%u bytes), first changed at row %u column %u: rows from the %s (the shape's GL rows 10 to 29 of %u)\n",
               stride, stride * code->bytes, row, col, row == 10 ? "bottom (GL order)" : row == H - 30 ? "top" : "?", H);
      }
      { const uint32_t v = word(p + first * code->bytes, code->bytes); printf("    first changed word %08x\n", v); }
    }
  }
  if (best == MAXC) printf("u2-probe: no run as long as the whole buffer (%u words)\n", W * H);
  else {   /* the words that hold the buffer's address: where a renderer's context keeps it */
    vm_address_t at = 0;
    unsigned holders = 0;
    printf("u2-probe: words holding %08lx (the context %p, the colour %p):\n", (unsigned long)c[best].at, (void *)ctx, (void *)colour);
    for (;;) {
      vm_size_t size = 0;
      vm_region_basic_info_data_t info;
      mach_msg_type_number_t count = VM_REGION_BASIC_INFO_COUNT;
      mach_port_t object;
      if (vm_region(mach_task_self(), &at, &size, VM_REGION_BASIC_INFO, (vm_region_info_t)&info, &count, &object) != KERN_SUCCESS) break;
      if ((info.protection & (VM_PROT_READ | VM_PROT_WRITE)) == (VM_PROT_READ | VM_PROT_WRITE)) {
        const uint32_t *w = (const uint32_t *)at;
        vm_size_t j;
        for (j = 0; j < size / 4; j++)
          if (w[j] == (uint32_t)c[best].at && holders++ < 16) {
            unsigned q;
            printf("  at %08lx (region %08lx, +%lx):", (unsigned long)(at + 4 * j), (unsigned long)at, (unsigned long)(4 * j));
            for (q = 0; q < 8 && j + q < size / 4; q++) printf(" %08x", w[j + q]);   /* the words after it: width, height, row bytes? */
            printf("\n");
          }
      }
      at += size;
    }
    printf("u2-probe: %u holders\n", holders);
  }
  CGLSetCurrentContext(NULL); CGLDestroyContext(ctx); CGLDestroyPixelFormat(pf);
  return 0;
}
