/* fs-probe (2026-12-15, the lead's decision 56 (1)): which renderers offer a full-screen pixel format for the main display.
 * Prints CGLQueryRendererInfo for the main display's OpenGL mask (each renderer's ID and its full-screen, window,
 * off-screen and accelerated properties), then asks CGLChoosePixelFormat for Quake 3's full-screen request
 * (code/macosx/macosx_glimp.m GetPixelAttributes with r_fullscreen 1 and r_allowSoftwareGL 1: full screen, the display's
 * mask, double buffer, colour 32, depth 16, stencil 8) and its windowed request, and names the first renderer of each.
 * Queries only: no display capture, no context, no mode switch. Run on the Xbox as the console user over SSH.
 *
 * Build (G5): gcc -std=gnu99 -Wall -Werror -arch ppc -isysroot /Developer/SDKs/MacOSX10.4u.sdk -mmacosx-version-min=10.4
 *             -o fs-probe fs-probe.c -framework OpenGL -framework ApplicationServices
 */
#include <ApplicationServices/ApplicationServices.h>
#include <OpenGL/OpenGL.h>
#include <stdio.h>

static void choose(const char *name, int fullScreen, CGOpenGLDisplayMask mask) {
  CGLPixelFormatAttribute a[16];
  CGLPixelFormatObj pf = NULL;
  long count = 0, value = 0;
  int n = 0;
  CGLError error;
  if (fullScreen) { a[n++] = kCGLPFAFullScreen; a[n++] = kCGLPFADisplayMask; a[n++] = (CGLPixelFormatAttribute)mask; }
  a[n++] = kCGLPFADoubleBuffer;
  a[n++] = kCGLPFAColorSize; a[n++] = (CGLPixelFormatAttribute)32;
  a[n++] = kCGLPFADepthSize; a[n++] = (CGLPixelFormatAttribute)16;
  a[n++] = kCGLPFAStencilSize; a[n++] = (CGLPixelFormatAttribute)8;
  a[n] = (CGLPixelFormatAttribute)0;
  error = CGLChoosePixelFormat(a, &pf, &count);
  printf("request %s: error %d (%s), formats %ld", name, (int)error, CGLErrorString(error), count);
  if (error == kCGLNoError && pf != NULL) {
    if (CGLDescribePixelFormat(pf, 0, kCGLPFARendererID, &value) == kCGLNoError) printf(", first renderer 0x%lx", value);
    if (CGLDescribePixelFormat(pf, 0, kCGLPFAAccelerated, &value) == kCGLNoError) printf(", accelerated %ld", value);
    if (CGLDescribePixelFormat(pf, 0, kCGLPFAFullScreen, &value) == kCGLNoError) printf(", full screen %ld", value);
    CGLDestroyPixelFormat(pf);
  }
  printf("\n");
}

int main(void) {
  const CGDirectDisplayID display = CGMainDisplayID();
  const CGOpenGLDisplayMask mask = CGDisplayIDToOpenGLDisplayMask(display);
  static const struct { const char *name; CGLRendererProperty p; } list[] = {
    { "id", kCGLRPRendererID }, { "fullscreen", kCGLRPFullScreen }, { "window", kCGLRPWindow },
    { "offscreen", kCGLRPOffScreen }, { "accelerated", kCGLRPAccelerated }, { "colors", kCGLRPColorModes },
    { "depths", kCGLRPDepthModes }, { "buffers", kCGLRPBufferModes },
  };
  CGLRendererInfoObj info;
  long count = 0, value, i;
  unsigned k;
  CGLError error;
  printf("main display 0x%lx, OpenGL mask 0x%lx, %lu x %lu\n", (unsigned long)display, (unsigned long)mask,
         (unsigned long)CGDisplayPixelsWide(display), (unsigned long)CGDisplayPixelsHigh(display));
  error = CGLQueryRendererInfo(mask, &info, &count);
  if (error != kCGLNoError) { printf("renderer info: error %d (%s)\n", (int)error, CGLErrorString(error)); return 1; }
  printf("renderers for the display: %ld\n", count);
  for (i = 0; i < count; i++) {
    printf("renderer %ld:", i);
    for (k = 0; k < sizeof list / sizeof list[0]; k++) {
      error = CGLDescribeRenderer(info, i, list[k].p, &value);
      if (error) printf(" %s error %d", list[k].name, (int)error);
      else printf(" %s 0x%lx", list[k].name, value);
    }
    printf("\n");
  }
  CGLDestroyRendererInfo(info);
  choose("full screen (Quake 3's, r_fullscreen 1)", 1, mask);
  choose("windowed (Quake 3's, r_fullscreen 0)", 0, mask);
  return 0;
}
