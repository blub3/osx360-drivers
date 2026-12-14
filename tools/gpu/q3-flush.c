/* q3-flush (2026-12-14, queue 131): a frame end for programs that swap with CGLFlushDrawable themselves (Quake 3's Mac build
   draws through CGL macros, never makes its context current and swaps with CGLFlushDrawable). Loaded with
   DYLD_INSERT_LIBRARIES and DYLD_FORCE_FLAT_NAMESPACE=1 (the __interpose of swap-finish.c caught no call on Tiger): its
   CGLFlushDrawable makes the context current (and leaves it so: the App GLD's window check reads CGLGetCurrentContext),
   calls glFinish (the App GLD's frame end), then Apple's CGLFlushDrawable (dlsym RTLD_NEXT). Q3_FLUSH_COUNT names a file
   that gets the count of flushes every 100. */
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>

static unsigned long flushes;

CGLError CGLFlushDrawable(CGLContextObj context) {
  static CGLError (*real)(CGLContextObj);
  static int looked;
  if (!looked) { looked = 1; real = (CGLError (*)(CGLContextObj))dlsym(RTLD_NEXT, "CGLFlushDrawable"); }
  if (context != NULL) {
    if (CGLGetCurrentContext() != context) CGLSetCurrentContext(context);
    glFinish();
  }
  if (++flushes % 100 == 1) {
    const char *name = getenv("Q3_FLUSH_COUNT");
    FILE *f = name ? fopen(name, "w") : NULL;
    if (f) { fprintf(f, "flushes %lu real %d\n", flushes, real != NULL); fclose(f); }
  }
  return real ? real(context) : kCGLBadContext;
}
