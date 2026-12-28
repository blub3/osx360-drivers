/* swap-finish.c: a frame end for the App GLD in programs that swap a window (2026-12-14, queue 116).
 *
 * The App GLD ends a frame at the dispatch table's finish, flush or swap slot (22, 23, 24). A window's swap,
 * CGLFlushDrawable, does not pass through the table: in queue 116 Chess called none of the three, so its first frame
 * began and never ended (A1's frames end at its readback's finish). This library, put into one test program by the
 * wrapper script (DYLD_INSERT_LIBRARIES, never system-wide), interposes CGLFlushDrawable and calls glFinish just before
 * the real swap: the finish slot then ends the frame while the picture can still go into the window's buffer.
 * Queue 117: in Chess the interposed CGLFlushDrawable was never called (0 swaps): AppKit's call to it, from
 * -[NSOpenGLContext flushBuffer], is most likely bound by Tiger's prebinding, which dyld's interposing does not reach.
 * So the helper also replaces flushBuffer's implementation in the Objective-C runtime (Tiger's runtime 1: the method's
 * imp is set before the program's first message) with one that finishes the context's GL, then calls the original.
 *
 * It changes nothing else: the real CGLFlushDrawable runs in every case, with its result returned. When
 * SWAP_FINISH_COUNT names a file, the count of swaps is written there when the program exits.
 * SWAP_FINISH_REDRAW_MS (queue 118): when set (20 to 60000), a timer on the main run loop sends -display to each
 * visible window at that interval, so a program that draws once (Chess draws one frame in 30 s) draws the same picture
 * again and again; the program's own state is not touched. The count of those redraws is written with the swaps.
 *
 * Build (G5, the 10.4u SDK): gcc -arch ppc -isysroot /Developer/SDKs/MacOSX10.4u.sdk -mmacosx-version-min=10.4
 *   -dynamiclib -o swap-finish.dylib swap-finish.c -framework OpenGL -framework AppKit (AppKit: its classes are there
 *   before this library's constructor runs)
 */
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <CoreFoundation/CoreFoundation.h>
#include <objc/objc-runtime.h>
#include <stdio.h>
#include <stdlib.h>

static unsigned long swaps, flushes, redraws;
static IMP flushOriginal;

/* SWAP_FINISH_KEEP=1 (2026-12-14, queue 130): the flushed context stays current after the glFinish. Quake 3's Mac build draws
   through CGL macros and never makes its context current, so the App GLD's window check (CGLGetCurrentContext's GLEngine
   state against the renderer's) refused its window (queue 129, "app window refused 3"). */
static int keep = -1;

static void finishOn(CGLContextObj context) {
  CGLContextObj current = CGLGetCurrentContext();
  if (context == NULL) return;
  if (keep < 0) { const char *k = getenv("SWAP_FINISH_KEEP"); keep = k != NULL && k[0] == '1'; }
  if (current != context) CGLSetCurrentContext(context);
  glFinish();
  if (current != context && !keep) CGLSetCurrentContext(current);
}

static CGLError finishThenFlush(CGLContextObj context) {
  swaps++;
  finishOn(context);
  return CGLFlushDrawable(context);   /* inside this library the name is not interposed: the real one */
}

static id flushBuffer(id self, SEL command) {   /* -[NSOpenGLContext flushBuffer] */
  flushes++;
  finishOn((CGLContextObj)objc_msgSend(self, sel_getUid("CGLContextObj")));
  return flushOriginal(self, command);
}

static void redraw(CFRunLoopTimerRef timer, void *info) {
  id application = objc_msgSend((id)objc_getClass("NSApplication"), sel_getUid("sharedApplication"));
  id windows = application ? objc_msgSend(application, sel_getUid("windows")) : nil;
  unsigned i, n = windows ? (unsigned)(unsigned long)objc_msgSend(windows, sel_getUid("count")) : 0;
  (void)timer; (void)info;
  for (i = 0; i < n; i++) {
    id window = objc_msgSend(windows, sel_getUid("objectAtIndex:"), i);
    if (window && objc_msgSend(window, sel_getUid("isVisible"))) { objc_msgSend(window, sel_getUid("display")); redraws++; }
  }
}

static void written(void) {
  const char *path = getenv("SWAP_FINISH_COUNT");
  FILE *f;
  if (path == NULL || (f = fopen(path, "w")) == NULL) return;
  fprintf(f, "swaps %lu flushBuffer %lu replaced %d redraws %lu\n", swaps, flushes, flushOriginal != NULL, redraws);
  fclose(f);
}

__attribute__((constructor)) static void start(void) {
  Class openGLContext = (Class)objc_getClass("NSOpenGLContext");
  Method m = openGLContext ? class_getInstanceMethod(openGLContext, sel_getUid("flushBuffer")) : NULL;
  const char *every = getenv("SWAP_FINISH_REDRAW_MS");
  const long ms = every ? strtol(every, NULL, 10) : 0;
  if (m != NULL && m->method_imp != NULL) { flushOriginal = m->method_imp; m->method_imp = (IMP)flushBuffer; }
  if (ms >= 20 && ms <= 60000) {      /* this constructor runs on the main thread: its run loop is the main one */
    CFRunLoopTimerRef t = CFRunLoopTimerCreate(NULL, CFAbsoluteTimeGetCurrent() + 2.0, ms / 1000.0, 0, 0, redraw, NULL);
    if (t) CFRunLoopAddTimer(CFRunLoopGetCurrent(), t, kCFRunLoopCommonModes);
  }
  atexit(written);
}

/* dyld's interpose list (Mac OS X 10.4 and later): pairs of {replacement, replaced} */
typedef struct { const void *replacement, *replaced; } Interpose;
__attribute__((used)) static const Interpose interposers[] __attribute__((section("__DATA,__interpose"))) = {
  {(const void *)(unsigned long)&finishThenFlush, (const void *)(unsigned long)&CGLFlushDrawable},
};
