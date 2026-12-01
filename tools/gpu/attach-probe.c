/*
 * attach-probe.c
 * Attaches a surface drawable (0x50; 0, 0, 1) to a CGL context as CoreGraphics' compositor does, with
 * cglsAttachDrawable, and draws into it (GPU plan step 4.3, g2a). Needs the looking GLD (XenosGLD/src/xenos_gld_attach.c)
 * through GL_RESOURCES, which answers with memory of its own: without it the stock renderer would ask WindowServer, so the
 * program stops before the call if the GLD is not loaded. Nothing is drawn on a screen.
 *   attach-probe [fourth argument, default 0]
 */
#include <OpenGL/CGLCurrent.h>
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

enum { W = 64, H = 48 };

int main(int argc, char **argv) {
  CGLPixelFormatAttribute list[] = {kCGLPFAOffScreen, kCGLPFAColorSize, 32, kCGLPFAAlphaSize, 8, kCGLPFARendererID, (CGLPixelFormatAttribute)0x20400, 0};
  typedef uint32_t (*Attach)(CGLContextObj, uint32_t, const uint32_t *, uint32_t);
  Attach attach = (Attach)(uintptr_t)dlsym(RTLD_DEFAULT, "cglsAttachDrawable");
  const uint32_t parameters[3] = {0, 0, 1};
  CGLPixelFormatObj format = NULL;
  CGLContextObj context = NULL;
  long count = 0;
  uint32_t result, address = 0, width = 0, height = 0, bad = 0, x, y;
  GLenum error;
  char size[32];
  setvbuf(stdout, NULL, _IOLBF, 0);
  alarm(60);
  snprintf(size, sizeof size, "%d,%d", W, H);
  setenv("XENOS_ATTACH", size, 1);
  printf("cglsAttachDrawable %s\n", attach ? "found" : "not found");
  if (!attach) return 2;
  if (CGLChoosePixelFormat(list, &format, &count) || !format || CGLCreateContext(format, NULL, &context) || CGLSetCurrentContext(context)) {
    printf("FAIL no context\n");
    return 1;
  }
  if (!getenv("XENOS_GLD_LOADED")) {
    printf("FAIL the looking GLD is not loaded\n");
    return 1;
  }
  result = attach(context, 0x50, parameters, argc > 1 ? (uint32_t)strtoul(argv[1], NULL, 0) : 0);
  printf("cglsAttachDrawable answered 0x%x\n", result);
  if (!getenv("XENOS_ATTACHED") || sscanf(getenv("XENOS_ATTACHED"), "%x,%u,%u", &address, &width, &height) != 3) {
    printf("FAIL not attached\n");
    return 1;
  }
  glDrawBuffer(GL_FRONT_LEFT);
  glViewport(0, 0, W, H);
  glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, W, H, 0, -1, 1);
  glMatrixMode(GL_MODELVIEW); glLoadIdentity();
  glDisable(GL_DITHER); glDisable(GL_DEPTH_TEST);
  glColor4ub(10, 20, 30, 255);
  glRectf(0, 0, W, H);
  glColor4ub(200, 100, 50, 255);
  glRectf(4, 6, 24, 16);
  glFlush();
  error = glGetError();
  printf("gl error %u\n", (unsigned)error);
  {
    const uint32_t *picture = (const uint32_t *)(uintptr_t)address;
    for (y = 0; y < H; y++)
      for (x = 0; x < W; x++) {
        const uint32_t want = x >= 4 && x < 24 && y >= 6 && y < 16 ? 0xffc86432u : 0xff0a141eu;
        bad += picture[y * W + x] != want;
      }
    printf("%u of %u pixels are wrong, first pixel 0x%08x, (10, 10) 0x%08x\n", (unsigned)bad, (unsigned)(W * H), (unsigned)picture[0], (unsigned)picture[10 * W + 10]);
  }
  CGLSetCurrentContext(NULL);
  CGLDestroyContext(context);
  printf("%s\n", bad || error ? "NOT AS EXPECTED" : "AS EXPECTED");
  return bad || error;
}
