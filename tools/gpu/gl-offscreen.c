/*
 * gl-offscreen.c
 * Measures Apple's software renderer drawing into off-screen memory the way WindowServer's compositor would use it
 * (GPU driver plan step 4.2e, e1): row order, byte order, alpha, row bytes, sizes, glFlush, and the time of whole-screen
 * updates. Draws nothing on the screen.   gl-offscreen facts | times [RENDERER], or list
 *   facts   prints what it finds; the same text on every run
 *   times   how long one 1920 x 1080 update takes
 *   list    the renderers of this system
 *   RENDERER  its ID in hexadecimal (20200 Generic, 20400 the second software renderer); without it CGL chooses
 *
 * Build (G5): gcc -std=gnu99 -Wall -Wextra -arch ppc -mmacosx-version-min=10.4 -isysroot
 *   /Developer/SDKs/MacOSX10.4u.sdk -framework OpenGL -o gl-offscreen tools/gpu/gl-offscreen.c
 * Exit: 0 everything could be measured, 1 something is missing or an error, 2 usage.
 */

#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/time.h>
#include <unistd.h>

static CGLContextObj context;
static int failures, lastRowIsTop;

static void expect(const char *what, int ok) {
  if (!ok) failures++;
  printf("%s %s\n", ok ? "ok  " : "FAIL", what);
}

static int error(const char *what) {
  const GLenum e = glGetError();
  if (e == GL_NO_ERROR) return 0;
  printf("FAIL %s: GL error 0x%x\n", what, (unsigned)e);
  failures++;
  return 1;
}

/* Memory of exactly `bytes`, with a guard page before and after; the end touches the one after. */
static uint8_t *guarded(size_t bytes, int atEnd) {
  const size_t page = 4096, size = (bytes + page - 1) / page * page;
  uint8_t *all = mmap(NULL, size + 2 * page, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
  if (all == MAP_FAILED || mprotect(all, page, PROT_NONE) || mprotect(all + page + size, page, PROT_NONE)) exit(2);
  memset(all + page, 0xa5, size);
  return all + page + (atEnd ? size - bytes : 0);
}

static void freeGuarded(uint8_t *p, size_t bytes) {
  const size_t page = 4096, size = (bytes + page - 1) / page * page;
  munmap((void *)(((uintptr_t)p / page) * page - page), size + 2 * page);
}

static int attach(int w, int h, int rowBytes, void *memory) {
  const CGLError e = CGLSetOffScreen(context, w, h, rowBytes, memory);
  if (e) { printf("FAIL CGLSetOffScreen %d x %d, %d: %d\n", w, h, rowBytes, (int)e); failures++; return 0; }
  return 1;
}

/* As CoreGraphics sets it up: screen coordinates, y downwards, for bounds at (x, y). */
static void setUp(int x, int y, int w, int h) {
  glDrawBuffer(GL_FRONT_LEFT);
  glViewport(0, 0, w, h);
  glMatrixMode(GL_PROJECTION);
  glLoadIdentity();
  glOrtho(x, x + w, y + h, y, -1, 1);
  glMatrixMode(GL_MODELVIEW);
  glLoadIdentity();
  glDisable(GL_BLEND);
  glDisable(GL_SCISSOR_TEST);
  glDisable(GL_TEXTURE_RECTANGLE_EXT);
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_DITHER);
}

static void rectangle(int x, int y, int w, int h) {
  glBegin(GL_QUADS);
  glVertex2i(x, y); glVertex2i(x + w, y); glVertex2i(x + w, y + h); glVertex2i(x, y + h);
  glEnd();
}

static void textured(int x, int y, int w, int h) {
  glBegin(GL_QUADS);
  glTexCoord2i(0, 0); glVertex2i(x, y);
  glTexCoord2i(w, 0); glVertex2i(x + w, y);
  glTexCoord2i(w, h); glVertex2i(x + w, y + h);
  glTexCoord2i(0, h); glVertex2i(x, y + h);
  glEnd();
}

static void texture(int w, int h, const uint32_t *pixels) {
  static GLuint name;
  if (name) glDeleteTextures(1, &name);
  glGenTextures(1, &name);
  glBindTexture(GL_TEXTURE_RECTANGLE_EXT, name);
  glPixelStorei(GL_UNPACK_CLIENT_STORAGE_APPLE, GL_TRUE);
  glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
  glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glTexImage2D(GL_TEXTURE_RECTANGLE_EXT, 0, GL_RGBA8, w, h, 0, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, pixels);
}

/* The combiner set-up the compositor starts with: COMBINE, the texture's colour and alpha times the primary colour. */
static void combine(int on) {
  if (!on) { glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE); return; }
  glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE);
  glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_RGB, GL_MODULATE);
  glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE0_RGB, GL_TEXTURE);
  glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_RGB, GL_SRC_COLOR);
  glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE1_RGB, GL_PRIMARY_COLOR);
  glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND1_RGB, GL_SRC_COLOR);
  glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_ALPHA, GL_MODULATE);
  glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE0_ALPHA, GL_TEXTURE);
  glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_ALPHA, GL_SRC_ALPHA);
  glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE1_ALPHA, GL_PRIMARY_COLOR);
  glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND1_ALPHA, GL_SRC_ALPHA);
}

static uint32_t pattern(int x, int y, uint32_t alpha) {
  return alpha << 24 | ((uint32_t)(x * 7 + y) & 255) << 16 | ((uint32_t)(y * 5 + x) & 255) << 8 | ((uint32_t)(x ^ y) & 255);
}

static void facts(void) {
  static const char *const wanted[] = {"GL_EXT_texture_rectangle", "GL_APPLE_client_storage", "GL_ARB_multitexture",
    "GL_ARB_texture_env_combine", "GL_EXT_texture_env_combine", "GL_APPLE_fence", "GL_EXT_bgra", "GL_ARB_texture_rectangle",
    "GL_APPLE_texture_range", "GL_ARB_texture_border_clamp", "GL_ARB_fragment_program"};
  static const int sizes[][2] = {{1, 1}, {1, 7}, {3, 5}, {17, 1}, {1176, 1}, {1176, 18}, {1920, 22}, {105, 166},
    {817, 474}, {1920, 1080}, {1919, 1079}, {46, 22}, {2048, 3}, {3, 2048}};
  const char *extensions = (const char *)glGetString(GL_EXTENSIONS);
  unsigned i;
  GLint size = 0, units = 0;
  printf("renderer %s, version %s\n", (const char *)glGetString(GL_RENDERER), (const char *)glGetString(GL_VERSION));
  for (i = 0; i < sizeof wanted / sizeof *wanted; i++)
    printf("%s %s\n", extensions && strstr(extensions, wanted[i]) ? "has " : "LACKS", wanted[i]);
  glGetIntegerv(GL_MAX_RECTANGLE_TEXTURE_SIZE_EXT, &size);
  glGetIntegerv(GL_MAX_TEXTURE_UNITS, &units);
  printf("largest texture rectangle %d, texture units %d\n", (int)size, (int)units);
  error("limits");

  {                                     /* row order, byte order */
    uint32_t *m = (uint32_t *)guarded(64 * 32 * 4, 0);
    if (attach(64, 32, 256, m)) {
      setUp(100, 200, 64, 32);
      glClearColor(0x11 / 255.0f, 0x22 / 255.0f, 0x33 / 255.0f, 0x44 / 255.0f);
      glClear(GL_COLOR_BUFFER_BIT);
      glColor4ub(0xff, 0, 0, 0x80);
      rectangle(100, 200, 8, 4);        /* top left of the bounds on the screen */
      glDrawBuffer(GL_FRONT);
      glFlush();
      error("row order");
      printf("clear colour 11 22 33 44 is 0x%08x in memory, red with alpha 80 is 0x%08x\n", (unsigned)m[16 * 64 + 32],
             (unsigned)(m[0] != m[16 * 64 + 32] ? m[0] : m[31 * 64]));
      printf("the top of the screen is the %s row of the memory\n", m[0] != m[16 * 64 + 32] ? "first" : m[31 * 64] != m[16 * 64 + 32] ? "last" : "??");
      lastRowIsTop = m[31 * 64] != m[16 * 64 + 32];
      expect("red in exactly one of the corners", (m[0] != m[16 * 64 + 32]) != (m[31 * 64] != m[16 * 64 + 32]));
    }
    CGLClearDrawable(context);
    freeGuarded((uint8_t *)m, 64 * 32 * 4);
  }

  for (i = 0; i < sizeof sizes / sizeof *sizes * 4; i++) {  /* sizes, row bytes, both ends of a guarded block */
    const int w = sizes[i / 4][0], h = sizes[i / 4][1], row = w * 4 + (i & 1 ? 52 : 0);
    const size_t bytes = (size_t)row * (size_t)(h - 1) + (size_t)w * 4;
    uint8_t *m = guarded(bytes, (i & 2) != 0);
    char text[120];
    int x, y, inside = 0, padding = 0;
    if (w * 4 + 52 > 8192 && (i & 1)) { freeGuarded(m, bytes); continue; }
    if (attach(w, h, row, m)) {
      setUp(7, 9, w, h);
      glClearColor(0, 0, 0, 0);
      glClear(GL_COLOR_BUFFER_BIT);
      glColor4ub(0x12, 0x34, 0x56, 0xff);
      rectangle(7, 9, w, h);
      glDrawBuffer(GL_FRONT);
      glFlush();
      error("size");
      for (y = 0; y < h; y++) {
        for (x = 0; x < w; x++) inside += *(uint32_t *)(void *)(m + y * row + x * 4) != 0xff123456U;
        for (x = w * 4; y < h - 1 && x < row; x++) padding += m[y * row + x] != 0xa5;
      }
      snprintf(text, sizeof text, "%d x %d, row %d, at the %s: %d wrong, %d padding bytes changed", w, h, row,
               i & 2 ? "end" : "start", inside, padding);
      expect(text, inside == 0 && padding == 0);
    }
    CGLClearDrawable(context);
    freeGuarded(m, bytes);
  }

  {                                     /* one context, 300 drawables one after the other, without letting go */
    static const int w[] = {640, 1176, 1920, 1, 46}, h[] = {480, 18, 1080, 1, 22};
    uint32_t *m = (uint32_t *)guarded(1920 * 1080 * 4, 0);
    int wrong = 0, n, k;
    for (n = 0; n < 300; n++) {
      const int a = w[n % 5], b = h[n % 5];
      if (!attach(a, b, a * 4, m)) break;
      setUp(0, 0, a, b);
      glColor4ub((GLubyte)n, 1, 2, 0xff);
      rectangle(0, 0, a, b);
      glDrawBuffer(GL_FRONT);
      glFlush();
      for (k = 0; k < a * b; k += a * b > 5000 ? 997 : 1)
        wrong += m[k] != (0xff000102U | ((uint32_t)(n & 255) << 16));
    }
    error("many drawables");
    printf("300 drawables: %d done, %d wrong pixels\n", n, wrong);
    expect("300 drawables of changing size in one context", n == 300 && wrong == 0);
    CGLClearDrawable(context);
    freeGuarded((uint8_t *)m, 1920 * 1080 * 4);
  }

  for (i = 0; i < 8; i++) {             /* textured: combiner on or off, opaque or premultiplied, with scissor */
    enum { W = 300, H = 200 };
    uint32_t *m = (uint32_t *)guarded(W * H * 4, 0), *t = (uint32_t *)guarded(W * H * 4, 1), worst = 0;
    const int combined = i & 1, blended = (i & 2) != 0, scissor = (i & 4) != 0;
    int x, y, wrong = 0, outside = 0;
    char text[120];
    for (y = 0; y < H; y++)
      for (x = 0; x < W; x++) t[y * W + x] = blended ? 0x80000000U | ((pattern(x, y, 0) >> 1) & 0x7f7f7f) : pattern(x, y, 255);
    if (attach(W, H, W * 4, m)) {
      setUp(50, 60, W, H);
      glClearColor(0.2f, 0.4f, 0.6f, 1);
      glClear(GL_COLOR_BUFFER_BIT);     /* 0xff336699 */
      texture(W, H, t);
      glEnable(GL_TEXTURE_RECTANGLE_EXT);
      combine(combined);
      glColor4ub(255, 255, 255, 255);
      if (blended) { glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA); }
      if (scissor) { glEnable(GL_SCISSOR_TEST); glScissor(20, 30, 100, 50); }  /* from the bottom: rows 120 to 169 */
      textured(50, 60, W, H);
      glDrawBuffer(GL_FRONT);
      glFlush();
      error("textured");
      for (y = 0; y < H; y++)
        for (x = 0; x < W; x++) {
          /* in screen coordinates; row order as measured above */
          const int in = !scissor || (x >= 20 && x < 120 && y >= 120 && y < 170);
          const uint32_t s = t[y * W + x], got = m[(lastRowIsTop ? H - 1 - y : y) * W + x], back = 0xff336699U;
          uint32_t c, want = back;
          if (in && !blended) want = s;
          if (in && blended) {
            want = 0;
            for (c = 0; c < 32; c += 8) {
              uint32_t v = ((s >> c) & 255) + (((back >> c) & 255) * (255 - (s >> 24)) + 127) / 255;
              want |= (v > 255 ? 255 : v) << c;
            }
          }
          for (c = 0; c < 32; c += 8) {
            const uint32_t d = (uint32_t)abs((int)((got >> c) & 255) - (int)((want >> c) & 255));
            if (d > worst) worst = d;
            wrong += d > 2;
          }
          if (!in) outside += got != back;
        }
      snprintf(text, sizeof text, "textured%s%s%s: worst channel difference %u, %d channels wrong, %d pixels outside", combined ? ", combined" : "",
               blended ? ", blended" : "", scissor ? ", scissor" : "", (unsigned)worst, wrong, outside);
      expect(text, wrong == 0 && outside == 0);
      glDisable(GL_SCISSOR_TEST);
    }
    CGLClearDrawable(context);
    freeGuarded((uint8_t *)m, W * H * 4);
    freeGuarded((uint8_t *)t, W * H * 4);
  }
}

static double now(void) {
  struct timeval t;
  gettimeofday(&t, NULL);
  return t.tv_sec + t.tv_usec / 1e6;
}

static void times(void) {
  enum { W = 1920, H = 1080 };
  uint32_t *m = (uint32_t *)guarded(W * H * 4, 0), *t = (uint32_t *)guarded(W * H * 4, 0);
  static const char *const names[] = {"clear", "one colour", "texture, opaque, REPLACE", "texture, opaque, COMBINE",
    "texture, blended, COMBINE", "texture opaque, then texture blended over it, COMBINE", "attach and glFlush only"};
  int kind, x, y, n;
  for (y = 0; y < H; y++)
    for (x = 0; x < W; x++) t[y * W + x] = pattern(x, y, 255);
  for (kind = 0; kind < 7; kind++) {
    double best = 1e9, sum = 0;
    for (n = 0; n < 5; n++) {
      double start = now(), took;
      if (!attach(W, H, W * 4, m)) return;
      setUp(0, 0, W, H);
      combine(kind >= 3);
      glColor4ub(255, 255, 255, 255);
      if (kind == 0) { glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT); }
      if (kind == 1) rectangle(0, 0, W, H);
      if (kind >= 2 && kind <= 5) {
        texture(W, H, t);
        glEnable(GL_TEXTURE_RECTANGLE_EXT);
        if (kind == 4) { glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA); }
        textured(0, 0, W, H);
        if (kind == 5) { glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA); textured(0, 0, W, H); }
      }
      glDrawBuffer(GL_FRONT);
      glFlush();
      took = now() - start;
      sum += took;
      if (took < best) best = took;
    }
    if (error(names[kind])) return;
    printf("%-55s best %7.1f ms, mean %7.1f ms\n", names[kind], best * 1000, sum * 200);
  }
  {                                     /* the copy to the screen in plain 32 bit stores, to ordinary memory */
    double start = now();
    volatile uint32_t *to = t;
    for (n = 0; n < W * H; n++) to[n] = m[n];
    printf("%-55s      %7.1f ms\n", "copy of the picture, 32 bit at a time, cached memory", (now() - start) * 1000);
  }
  CGLClearDrawable(context);
}

static int listRenderers(void) {
  CGLRendererInfoObj info;
  long count = 0, n, value;
  if (CGLQueryRendererInfo(0xffffffff, &info, &count)) return 1;
  for (n = 0; n < count; n++) {
    CGLDescribeRenderer(info, n, kCGLRPRendererID, &value);
    printf("renderer 0x%lx", value);
    CGLDescribeRenderer(info, n, kCGLRPAccelerated, &value);
    printf(", accelerated %ld", value);
    CGLDescribeRenderer(info, n, kCGLRPOffScreen, &value);
    printf(", off-screen %ld", value);
    CGLDescribeRenderer(info, n, kCGLRPVideoMemory, &value);
    printf(", video memory %ld\n", value);
  }
  CGLDestroyRendererInfo(info);
  return 0;
}

int main(int argc, char **argv) {
  CGLPixelFormatAttribute list[10] = {kCGLPFAOffScreen, kCGLPFAColorSize, 32, kCGLPFAAlphaSize, 8, 0};
  CGLPixelFormatObj format = NULL;
  long count = 0;
  if (argc == 2 && !strcmp(argv[1], "list")) return listRenderers();
  if (argc < 2 || argc > 3 || (strcmp(argv[1], "facts") && strcmp(argv[1], "times"))) return 2;
  setvbuf(stdout, NULL, _IOLBF, 0);
  alarm(500);
  if (argc == 3) {
    list[5] = kCGLPFARendererID;
    list[6] = (CGLPixelFormatAttribute)strtoul(argv[2], NULL, 16);
    list[7] = (CGLPixelFormatAttribute)0;
  }
  if (CGLChoosePixelFormat(list, &format, &count) || !format || CGLCreateContext(format, NULL, &context) || CGLSetCurrentContext(context)) {
    printf("FAIL no software renderer context\n");
    return 1;
  }
  {
    static uint32_t first[64];
    if (!attach(8, 8, 32, first)) return 1;
  }
  {
    long id = 0;
    CGLDescribePixelFormat(format, 0, kCGLPFARendererID, &id);
    printf("renderer ID 0x%lx\n", id);
  }
  if (!strcmp(argv[1], "facts")) facts(); else times();
  printf("%s: %d failures\n", failures ? "FAIL" : "DONE", failures);
  return failures != 0;
}
