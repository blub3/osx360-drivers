/*
 * a1-format-probe.c: which pixel formats a renderer folder answers (A1, docs/gpu-app-frames.md, section 4).
 * A1 run 3 (2026-12-12): with GL_RESOURCES naming a folder whose only renderer is GLRendererFloat (through
 * GLDriverXenosApp), CGLChoosePixelFormat gave 0 formats for gl-check's request (offscreen, colour 32, alpha 8, depth 32),
 * although the renderer reports colours 0xc00c000 (RGB888, ARGB8888, RGBFloat128, RGBAFloat128), depths 0x1000 (32 bits)
 * and buffers 0xd. This tries a list of requests, one property dropped or changed at a time, and prints each renderer's
 * offscreen, window and accelerated properties. Run it with GL_RESOURCES set the same way:
 *   GL_RESOURCES=/tmp/f/ ./a1-format-probe
 * Reads nothing else, writes nothing; builds on Tiger and on Leopard (cc -o a1-format-probe a1-format-probe.c
 * -framework OpenGL; for Tiger with make-gld.sh's flags: -arch ppc -mmacosx-version-min=10.4 -isysroot
 * /Developer/SDKs/MacOSX10.4u.sdk).
 */
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <stdio.h>

#define A(x) (CGLPixelFormatAttribute)(x)
typedef struct { const char *name; CGLPixelFormatAttribute list[16]; } Request;

static const Request requests[] = {
  { "gl-check: offscreen colour 32 alpha 8 depth 32",
    { kCGLPFAOffScreen, kCGLPFAColorSize, A(32), kCGLPFAAlphaSize, A(8), kCGLPFADepthSize, A(32), A(0) } },
  { "offscreen colour 32 alpha 8 depth 32 renderer 0x20400",
    { kCGLPFAOffScreen, kCGLPFAColorSize, A(32), kCGLPFAAlphaSize, A(8), kCGLPFADepthSize, A(32), kCGLPFARendererID, A(0x20400), A(0) } },
  { "offscreen colour 32 alpha 8 depth 32 renderer 0x20400 single",
    { kCGLPFAOffScreen, kCGLPFAColorSize, A(32), kCGLPFAAlphaSize, A(8), kCGLPFADepthSize, A(32), kCGLPFARendererID, A(0x20400),
      kCGLPFASingleRenderer, A(0) } },
  { "offscreen colour 32 alpha 8", { kCGLPFAOffScreen, kCGLPFAColorSize, A(32), kCGLPFAAlphaSize, A(8), A(0) } },
  { "offscreen colour 24 depth 16", { kCGLPFAOffScreen, kCGLPFAColorSize, A(24), kCGLPFADepthSize, A(16), A(0) } },
  { "offscreen alone", { kCGLPFAOffScreen, A(0) } },
  { "colour 32 alpha 8 depth 32 (no offscreen)", { kCGLPFAColorSize, A(32), kCGLPFAAlphaSize, A(8), kCGLPFADepthSize, A(32), A(0) } },
  { "pbuffer colour 32 alpha 8 depth 32", { kCGLPFAPBuffer, kCGLPFAColorSize, A(32), kCGLPFAAlphaSize, A(8), kCGLPFADepthSize, A(32), A(0) } },
  { "pbuffer alone", { kCGLPFAPBuffer, A(0) } },
  { "window colour 32 alpha 8 depth 32", { kCGLPFAWindow, kCGLPFAColorSize, A(32), kCGLPFAAlphaSize, A(8), kCGLPFADepthSize, A(32), A(0) } },
  { "renderer 0x20400 alone", { kCGLPFARendererID, A(0x20400), A(0) } },
  { "nothing (an empty list)", { A(0) } },
};

static void renderers(void) {
  static const struct { const char *name; CGLRendererProperty property; } list[] = {
    { "id", kCGLRPRendererID }, { "offscreen", kCGLRPOffScreen }, { "window", kCGLRPWindow },
    { "accelerated", kCGLRPAccelerated }, { "compliant", kCGLRPCompliant },
    { "colors", kCGLRPColorModes }, { "depths", kCGLRPDepthModes }, { "buffers", kCGLRPBufferModes },
  };
  CGLRendererInfoObj info;
  GLint count = 0, i, value;
  unsigned k;
  CGLError error = CGLQueryRendererInfo(0xffffffff, &info, &count);
  if (error) {
    printf("renderer info: error %d\n", (int)error);
    return;
  }
  for (i = 0; i < count; i++) {
    printf("renderer %d:", (int)i);
    for (k = 0; k < sizeof list / sizeof list[0]; k++) {
      error = CGLDescribeRenderer(info, i, list[k].property, &value);
      if (error) printf(" %s error %d", list[k].name, (int)error);
      else printf(" %s 0x%x", list[k].name, (unsigned)value);
    }
    printf("\n");
  }
  CGLDestroyRendererInfo(info);
}

int main(void) {
  unsigned r;
  setvbuf(stdout, NULL, _IOLBF, 0);
  renderers();
  for (r = 0; r < sizeof requests / sizeof requests[0]; r++) {
    CGLPixelFormatObj format = NULL;
    GLint count = 0, id = 0;
    CGLError error = CGLChoosePixelFormat(requests[r].list, &format, &count);
    if (format != NULL) {
      CGLDescribePixelFormat(format, 0, kCGLPFARendererID, &id);
      CGLDestroyPixelFormat(format);
    }
    printf("request %u (%s): error %d, formats %d, first renderer 0x%x\n", r, requests[r].name, (int)error, (int)count,
           (unsigned)id);
  }
  return 0;
}
