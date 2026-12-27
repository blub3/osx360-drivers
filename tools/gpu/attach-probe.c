/*
 * attach-probe.c
 * Attaches an ordinary off-screen drawable that stands in for the compositor's surface drawable (XENOS_STANDIN), draws
 * into it, and looks where the picture went (GPU plan step 4.3, g2a). The looking GLD (XenosGLD/src/xenos_gld_attach.c,
 * through GL_RESOURCES) answers with memory of its own: the program's own memory must stay as it was. Nothing is drawn on a
 * screen.   attach-probe
 */
#include <OpenGL/CGLCurrent.h>
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

enum { W = 64, H = 48 };

static uint32_t own[W * H];

int main(void) {
  CGLPixelFormatAttribute list[] = {kCGLPFAOffScreen, kCGLPFAColorSize, 32, kCGLPFAAlphaSize, 8, kCGLPFARendererID, (CGLPixelFormatAttribute)0x20400, 0};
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
  if (CGLChoosePixelFormat(list, &format, &count) || !format || CGLCreateContext(format, NULL, &context) || CGLSetCurrentContext(context)) {
    printf("FAIL no context\n");
    return 1;
  }
  if (!getenv("XENOS_GLD_LOADED")) {
    printf("FAIL the looking GLD is not loaded\n");
    return 1;
  }
  setenv("XENOS_STANDIN", "1", 1);
  for (x = 0; x < W * H; x++) own[x] = 0x5a5a5a5au ^ x;
  result = CGLSetOffScreen(context, W, H, W * 4, own);
  printf("CGLSetOffScreen answered 0x%x\n", (unsigned)result);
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
  for (x = 0, y = 0; x < W * H; x++) y += own[x] != (0x5a5a5a5au ^ x);
  printf("own memory: %u words changed\n", (unsigned)y);
  bad += y;
  CGLSetCurrentContext(NULL);
  CGLDestroyContext(context);
  printf("%s\n", bad || error ? "NOT AS EXPECTED" : "AS EXPECTED");
  return bad || error;
}
