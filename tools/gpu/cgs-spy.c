/*
 * cgs-spy.c
 * 2026-12-13: a library for DYLD_INSERT_LIBRARIES that logs the window server calls libGLSystem makes for a windowed GL
 * context on Tiger (the 10.4u SDK's libGLSystem imports them: gls_drawable CGSNewWindow, CGSSetWindowDepth,
 * CGSSetWindowShape, CGSBindSurface; gls_swap CGSLockWindowBits, CGSUnlockWindowBits, CGSFlushSurface). Each call is passed
 * on unchanged with its first eight integer words (PowerPC passes these calls' arguments in r3 to r10: integers and
 * pointers; none takes a float or a structure by value), and one line goes to /var/tmp/cgs-spy.PID.log: the time, the name,
 * the eight words and the result. Calls are counted; the first 200 of each name are logged, then every 100th.
 *   DYLD_INSERT_LIBRARIES=/tmp/cgs-spy.dylib PROGRAM ...
 */
#include <stdio.h>
#include <stdint.h>
#include <unistd.h>
#include <fcntl.h>
#include <string.h>
#include <pthread.h>
#include <sys/time.h>

typedef uint32_t W;
typedef W (*Call8)(W, W, W, W, W, W, W, W);

extern W CGSNewWindow(W, W, W, W, W, W, W, W);
extern W CGSSetWindowDepth(W, W, W, W, W, W, W, W);
extern W CGSSetWindowShape(W, W, W, W, W, W, W, W);
extern W CGSBindSurface(W, W, W, W, W, W, W, W);
extern W CGSLockWindowBits(W, W, W, W, W, W, W, W);
extern W CGSUnlockWindowBits(W, W, W, W, W, W, W, W);
extern W CGSFlushSurface(W, W, W, W, W, W, W, W);
extern W CGSGetSurfaceBounds(W, W, W, W, W, W, W, W);

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static int logFile = -1;
static struct timeval begun;

static void say(const char *name, unsigned *counter, const W a[8], W result) {
  char line[256];
  struct timeval t;
  long us;
  int n;
  pthread_mutex_lock(&lock);
  ++*counter;
  if (*counter > 200 && *counter % 100) { pthread_mutex_unlock(&lock); return; }
  gettimeofday(&t, NULL);
  if (logFile < 0) {
    char path[64];
    begun = t;
    snprintf(path, sizeof path, "/var/tmp/cgs-spy.%d.log", (int)getpid());
    logFile = open(path, O_WRONLY | O_CREAT | O_EXCL | O_APPEND | O_NOFOLLOW, 0644);
  }
  us = (t.tv_sec - begun.tv_sec) * 1000000L + (t.tv_usec - begun.tv_usec);
  n = snprintf(line, sizeof line, "%ld %s #%u %x %x %x %x %x %x %x %x -> %x\n", us, name, *counter, a[0], a[1], a[2], a[3],
               a[4], a[5], a[6], a[7], result);
  if (logFile >= 0 && n > 0) write(logFile, line, (size_t)n < sizeof line ? (size_t)n : sizeof line - 1);
  pthread_mutex_unlock(&lock);
}

#define SPY(name)                                                                                       \
  static unsigned count_##name;                                                                         \
  static W spy_##name(W a0, W a1, W a2, W a3, W a4, W a5, W a6, W a7) {                                 \
    const W a[8] = {a0, a1, a2, a3, a4, a5, a6, a7};                                                    \
    const W result = name(a0, a1, a2, a3, a4, a5, a6, a7);                                              \
    say(#name, &count_##name, a, result);                                                               \
    return result;                                                                                      \
  }
SPY(CGSNewWindow)
SPY(CGSSetWindowDepth)
SPY(CGSSetWindowShape)
SPY(CGSBindSurface)
SPY(CGSLockWindowBits)
SPY(CGSUnlockWindowBits)
SPY(CGSFlushSurface)
SPY(CGSGetSurfaceBounds)

/* dyld's interposing (Mac OS X 10.4 and later): each pair is (replacement, replaced) */
typedef struct { const void *replacement, *replaced; } Interpose;
#define PAIR(name) {(const void *)spy_##name, (const void *)name}
__attribute__((used, section("__DATA,__interpose"))) static const Interpose pairs[] = {
  PAIR(CGSNewWindow), PAIR(CGSSetWindowDepth), PAIR(CGSSetWindowShape), PAIR(CGSBindSurface),
  PAIR(CGSLockWindowBits), PAIR(CGSUnlockWindowBits), PAIR(CGSFlushSurface), PAIR(CGSGetSurfaceBounds)};
