/* agl-accel-check (gpu, 2026-12-27, the lead's question of 00:26): the pixel format a game asks for through AGL with
   AGL_ACCELERATED and AGL_NO_RECOVERY, found or not, on the main display's device: RGBA, double buffer, no recovery,
   accelerated, depth DEPTH (default 16), stencil 8. Then the same list without AGL_ACCELERATED, and without both, to show which
   attribute decides. For each: the renderer ID, its accelerated and no-recovery answers, and whether a context is made.
   No game is started or read. With GL_RESOURCES set, the renderers of that folder are the ones asked (as q3.sh does).

   Build (G5): gcc -O2 -o agl-accel-check tools/gpu/agl-accel-check.c -framework AGL -framework Carbon -framework OpenGL
   Run:        agl-accel-check [DEPTH [RENDERER_ID [fs]]] (a renderer ID in hex, e.g. 20400, asks that renderer only; 0 for any;
               fs adds AGL_FULLSCREEN to each list, as the second game asks in full screen: chosen only, the screen is not switched)
   Run:        agl-accel-check DEPTH RENDERER_ID fs set   (row 227 X1b, 2026-12-27): as fs, and with the first list's context
               aglSetFullScreen(context, 0, 0, 0, 0) (the display's current mode: no resolution change), two cleared and
               swapped frames (dark blue for 2 s, dark green for 1 s), then aglSetDrawable(context, NULL) to leave the full
               screen; the main display's size before, during and after is printed
               agl-accel-check DEPTH RENDERER_ID fs set WIDTH HEIGHT: the same with aglSetFullScreen(context, WIDTH, HEIGHT, 0, 0),
               AGL's own mode switch to that size (row 227 X1c)
               agl-accel-check modes: the main display's modes (width, height, bits a pixel, refresh), read only; nothing else
               agl-accel-check offscreen (row 227's control, the lead's condition 1): two lists with AGL_OFFSCREEN, (1) plain
               (RGBA, off-screen, depth 16) and (2) the second game's own with AGL_OFFSCREEN in AGL_FULLSCREEN's place (double
               buffer, depth 32, stencil 8, off-screen: what r50l gives Apple's chooser); for each, a context, aglSetOffScreen
               on a 64 x 64 buffer of its own, a red clear, glFinish, and the buffer's first and middle words read back.
               (3) the game's list without AGL_DOUBLEBUFFER, (4) without the stencil. No screen change                                                                                  */
#include <AGL/agl.h>
#include <OpenGL/gl.h>
#include <unistd.h>
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static int setFs;   /* row 227 X1b: the full-screen step for the first list */
static GLsizei setWidth, setHeight;   /* X1c: 0 0 for the current mode */

static void size(const char *when) {
  printf("display %s: %u x %u\n", when, (unsigned)CGDisplayPixelsWide(kCGDirectMainDisplay),
         (unsigned)CGDisplayPixelsHigh(kCGDirectMainDisplay));
}

static void fullScreen(AGLContext context) {
  GLboolean set;
  size("before");
  set = aglSetFullScreen(context, setWidth, setHeight, 0, 0);
  printf("asked %d x %d\n", (int)setWidth, (int)setHeight);
  printf("aglSetFullScreen: %s (agl error %d)\n", set ? "true" : "FALSE", (int)aglGetError());
  if (set) {
    aglSetCurrentContext(context);
    size("in full screen");
    glClearColor(0.0f, 0.0f, 0.4f, 1.0f); glClear(GL_COLOR_BUFFER_BIT); aglSwapBuffers(context);
    printf("frame 1 swapped (gl error %d)\n", (int)glGetError());
    sleep(2);
    glClearColor(0.0f, 0.3f, 0.0f, 1.0f); glClear(GL_COLOR_BUFFER_BIT); aglSwapBuffers(context);
    printf("frame 2 swapped (gl error %d)\n", (int)glGetError());
    sleep(1);
    aglSetCurrentContext(NULL);
    printf("aglSetDrawable NULL: %s\n", aglSetDrawable(context, NULL) ? "true" : "FALSE");
  }
  size("after");
}

static int askFormat(const char *what, const GLint *attributes) {
  GDHandle device = GetMainDevice();
  AGLPixelFormat format = aglChoosePixelFormat(&device, 1, attributes);
  GLint id = 0, accelerated = -1, noRecovery = -1, stencil = -1, depth = -1;
  AGLContext context;
  if (format == NULL) {
    printf("%s: pixel format NOT FOUND (agl error %d)\n", what, (int)aglGetError());
    return 0;
  }
  aglDescribePixelFormat(format, AGL_RENDERER_ID, &id);
  aglDescribePixelFormat(format, AGL_ACCELERATED, &accelerated);
  aglDescribePixelFormat(format, AGL_NO_RECOVERY, &noRecovery);
  aglDescribePixelFormat(format, AGL_STENCIL_SIZE, &stencil);
  aglDescribePixelFormat(format, AGL_DEPTH_SIZE, &depth);
  context = aglCreateContext(format, NULL);
  printf("%s: pixel format found, renderer id %08x, accelerated %d, no recovery %d, depth %d, stencil %d, context %s\n", what,
         (unsigned)id, (int)accelerated, (int)noRecovery, (int)depth, (int)stencil, context ? "made" : "NOT MADE");
  if (context && setFs) { fullScreen(context); setFs = 0; }
  if (context) aglDestroyContext(context);
  aglDestroyPixelFormat(format);
  return 1;
}

static int listModes(void) {
  CFArrayRef modes = CGDisplayAvailableModes(kCGDirectMainDisplay);
  CFIndex i, n = modes ? CFArrayGetCount(modes) : 0;
  printf("modes: %d\n", (int)n);
  for (i = 0; i < n; i++) {
    CFDictionaryRef m = (CFDictionaryRef)CFArrayGetValueAtIndex(modes, i);
    long w = 0, h = 0, b = 0;
    double hz = 0;
    CFNumberGetValue((CFNumberRef)CFDictionaryGetValue(m, kCGDisplayWidth), kCFNumberLongType, &w);
    CFNumberGetValue((CFNumberRef)CFDictionaryGetValue(m, kCGDisplayHeight), kCFNumberLongType, &h);
    CFNumberGetValue((CFNumberRef)CFDictionaryGetValue(m, kCGDisplayBitsPerPixel), kCFNumberLongType, &b);
    if (CFDictionaryGetValue(m, kCGDisplayRefreshRate))
      CFNumberGetValue((CFNumberRef)CFDictionaryGetValue(m, kCGDisplayRefreshRate), kCFNumberDoubleType, &hz);
    printf("mode %ld x %ld, %ld bits, %.0f Hz\n", w, h, b, hz);
  }
  size("now");
  return n > 0 ? 0 : 1;
}

static int offscreen(const char *what, const GLint *attributes) {
  static uint32_t buffer[64 * 64];
  AGLPixelFormat format = aglChoosePixelFormat(NULL, 0, attributes);
  AGLContext context;
  GLint id = 0;
  int ok = 0;
  if (format == NULL) { printf("%s: off-screen format NOT FOUND (agl error %d)\n", what, (int)aglGetError()); return 0; }
  aglDescribePixelFormat(format, AGL_RENDERER_ID, &id);
  context = aglCreateContext(format, NULL);
  if (context == NULL) {
    printf("%s: format found, renderer id %08x, context NOT MADE (agl error %d)\n", what, (unsigned)id, (int)aglGetError());
  } else if (!aglSetOffScreen(context, 64, 64, 64 * 4, buffer)) {
    printf("%s: format found, renderer id %08x, context made, aglSetOffScreen FALSE (agl error %d)\n", what, (unsigned)id, (int)aglGetError());
  } else {
    memset(buffer, 0, sizeof buffer);
    aglSetCurrentContext(context);
    glClearColor(1.0f, 0.0f, 0.0f, 1.0f); glClear(GL_COLOR_BUFFER_BIT); glFinish();
    aglSwapBuffers(context);
    printf("%s: format found, renderer id %08x, context made, aglSetOffScreen true, gl error %d, words %08x %08x\n", what,
           (unsigned)id, (int)glGetError(), (unsigned)buffer[0], (unsigned)buffer[32 * 64 + 32]);
    ok = buffer[32 * 64 + 32] != 0;
    aglSetCurrentContext(NULL);
  }
  if (context) aglDestroyContext(context);
  aglDestroyPixelFormat(format);
  return ok;
}

int main(int argc, char **argv) {
  if (argc > 1 && !strcmp(argv[1], "modes")) return listModes();
  if (argc > 1 && !strcmp(argv[1], "offscreen")) {
    const GLint plain[] = {AGL_RGBA, AGL_OFFSCREEN, AGL_DEPTH_SIZE, 16, AGL_NONE};
    const GLint game[] = {AGL_RGBA, AGL_DOUBLEBUFFER, AGL_DEPTH_SIZE, 32, AGL_STENCIL_SIZE, 8, AGL_OFFSCREEN, AGL_NONE};
    const GLint single[] = {AGL_RGBA, AGL_DEPTH_SIZE, 32, AGL_STENCIL_SIZE, 8, AGL_OFFSCREEN, AGL_NONE};
    const GLint noStencil[] = {AGL_RGBA, AGL_DOUBLEBUFFER, AGL_DEPTH_SIZE, 32, AGL_OFFSCREEN, AGL_NONE};
    const int a = offscreen("plain off-screen", plain), b = offscreen("the game's list, off-screen", game);
    const int c = offscreen("the game's list without double buffer", single), d = offscreen("the game's list without stencil", noStencil);
    return a && (b || c) ? 0 : 1 + 0 * d;
  }
  const GLint depth = argc > 1 ? (GLint)atoi(argv[1]) : 16;
  const GLint id = argc > 2 ? (GLint)strtoul(argv[2], NULL, 16) : 0;
  const GLint fs = argc > 3 && !strcmp(argv[3], "fs") ? AGL_FULLSCREEN : AGL_NONE;   /* AGL_NONE ends the list there */
  /* with an ID, AGL_RENDERER_ID id is the list's first pair; without one that pair is AGL_RGBA twice (harmless) */
  const GLint a0 = id ? AGL_RENDERER_ID : AGL_RGBA, a1 = id ? id : AGL_RGBA;
  const GLint full[] = {a0, a1, AGL_RGBA, AGL_DOUBLEBUFFER, AGL_NO_RECOVERY, AGL_ACCELERATED, AGL_DEPTH_SIZE, depth,
                        AGL_STENCIL_SIZE, 8, fs, AGL_NONE};
  const GLint noAccel[] = {a0, a1, AGL_RGBA, AGL_DOUBLEBUFFER, AGL_NO_RECOVERY, AGL_DEPTH_SIZE, depth, AGL_STENCIL_SIZE, 8,
                           fs, AGL_NONE};
  const GLint plain[] = {a0, a1, AGL_RGBA, AGL_DOUBLEBUFFER, AGL_DEPTH_SIZE, depth, AGL_STENCIL_SIZE, 8, fs, AGL_NONE};
  setFs = fs != AGL_NONE && argc > 4 && !strcmp(argv[4], "set");
  if (setFs && argc > 6) { setWidth = (GLsizei)atoi(argv[5]); setHeight = (GLsizei)atoi(argv[6]); }
  if (fs != AGL_NONE) printf("all lists with AGL_FULLSCREEN%s\n", setFs ? ", the first one set on the full screen" : "");
  int found = askFormat("accelerated, no recovery", full);
  askFormat("no recovery only", noAccel);
  askFormat("neither", plain);
  return found ? 0 : 1;
}
