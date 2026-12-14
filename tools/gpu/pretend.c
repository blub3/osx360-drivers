/*
 * pretend.c
 * A program that pretends to be WindowServer's compositor for the WindowServer build of the GLD (GPU plan step 4.3, g3-0):
 * the build is made with this program's path, so the hybrid answers its format request as it would CoreGraphics'. Does
 * GLRendererFloat give a pixel format that CoreGraphics accepts (display mask, flags 0x111, colour 0x8000 or 0x4000, depth 1,
 * stencil 1, nothing at +0x22) and a record with 16 MB or more? Then a context, one drawing, every pixel compared.
 *   pretend LIMITFILE      (the build's limits file: written here "refuse 0 0 1", afterwards it must say 0 starts)
 * Draws nothing on the screen. The answer is in the GLD's logs (/var/tmp/xenos-gld.PID.*.log, line H of gldChoosePixelFormat).
 */
#include <OpenGL/CGLCurrent.h>
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { W = 40, H = 30 };
static uint32_t picture[W * H];

int main(int argc, char **argv) {
  CGLPixelFormatAttribute list[] = {kCGLPFAOffScreen, kCGLPFAColorSize, 32, kCGLPFAAlphaSize, 8, kCGLPFARendererID, (CGLPixelFormatAttribute)0x20400, 0};
  CGLPixelFormatObj format = NULL;
  CGLContextObj context = NULL;
  CGLRendererInfoObj info = NULL;
  long count = 0, renderers = 0, i, depth = -1, stencil = -1;
  unsigned wrong = 0, x, y;
  FILE *f;
  char text[100] = "";
  if (argc < 2) return 2;
  setvbuf(stdout, NULL, _IOLBF, 0);
  alarm(60);
  f = fopen(argv[1], "w");
  if (!f) { printf("ERROR limits file\n"); return 2; }
  fputs("refuse 0 0 1\n", f);
  fclose(f);
  setenv("XENOS_PRETEND", "1", 1);
  if (CGLChoosePixelFormat(list, &format, &count) || !format) { printf("FAIL no pixel format\n"); return 1; }
  CGLDescribePixelFormat(format, 0, kCGLPFADepthSize, &depth);
  CGLDescribePixelFormat(format, 0, kCGLPFAStencilSize, &stencil);
  printf("pixel formats %ld, the first: depth %ld, stencil %ld\n", count, depth, stencil);
  if (CGLQueryRendererInfo(0xffffffff, &info, &renderers) == 0) {
    for (i = 0; i < renderers; i++) {
      long id = 0, memory = 0;
      CGLDescribeRenderer(info, i, kCGLRPRendererID, &id);
      CGLDescribeRenderer(info, i, kCGLRPVideoMemory, &memory);
      printf("renderer 0x%lx: video memory %ld\n", id, memory);
    }
    CGLDestroyRendererInfo(info);
  }
  unsetenv("XENOS_PRETEND");
  if (CGLCreateContext(format, NULL, &context) || CGLSetCurrentContext(context) || CGLSetOffScreen(context, W, H, W * 4, picture)) { printf("FAIL no context\n"); return 1; }
  glViewport(0, 0, W, H);
  glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, W, H, 0, -1, 1);
  glMatrixMode(GL_MODELVIEW); glLoadIdentity();
  glDisable(GL_DITHER);
  glClearColor(0, 0, 0, 1);
  glClear(GL_COLOR_BUFFER_BIT);
  glColor4ub(200, 100, 50, 255);
  glRectf(5, 6, 25, 16);
  glFinish();
  for (y = 0; y < H; y++)
    for (x = 0; x < W; x++) wrong += (picture[y * W + x] & 0xffffff) != (x >= 5 && x < 25 && y >= 6 && y < 16 ? 0xc86432u : 0u);
  printf("drawing: %u of %u pixels wrong, GL error %u\n", wrong, (unsigned)(W * H), (unsigned)glGetError());
  CGLSetCurrentContext(NULL);
  CGLDestroyContext(context);
  CGLDestroyPixelFormat(format);
  f = fopen(argv[1], "r");
  if (f) { if (!fgets(text, sizeof text, f)) text[0] = 0; fclose(f); }
  printf("limits file afterwards: %s", text);
  printf("%s\n", wrong ? "NOT AS EXPECTED" : "DONE (the format's answer is in the GLD's log)");
  return wrong != 0;
}
