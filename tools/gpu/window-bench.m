/*
 * window-bench: how fast are window moves, scrolling, redrawing and memory copies in the desktop today (GPU plan
 * phase 3, measuring first). Only window system calls and reads of the display's base address.
 *
 * Build on the G5:
 *   gcc -std=gnu99 -Wall -arch ppc -mmacosx-version-min=10.4 -isysroot /Developer/SDKs/MacOSX10.4u.sdk \
 *       -framework Cocoa -o window-bench tools/gpu/window-bench.m
 * Run in the logged-in session, for example: ssh xbox './window-bench all'
 */
#import <Cocoa/Cocoa.h>
#include <ApplicationServices/ApplicationServices.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/sysctl.h>
#include <mach/mach.h>

/* Private, stable since 10.2: a synchronous round trip to the window server. */
typedef int CGSConnection;
extern CGSConnection _CGSDefaultConnection(void);
extern CGError CGSGetWindowBounds(CGSConnection cid, int wid, CGRect *bounds);

static double now(void) {
  struct timeval tv;
  gettimeofday(&tv, NULL);
  return tv.tv_sec + tv.tv_usec / 1e6;
}

/* CPU time of WindowServer in seconds, from ps. */
static double serverTime(void) {
  FILE *f = popen("ps -axo time,command | grep '[W]indowServer' | head -1", "r");
  char line[256];
  double seconds = 0;
  if (f != NULL && fgets(line, sizeof line, f) != NULL) {
    double h = 0, m = 0, s = 0;
    if (sscanf(line, " %lf:%lf:%lf", &h, &m, &s) == 3) seconds = h * 3600 + m * 60 + s;
    else if (sscanf(line, " %lf:%lf", &m, &s) == 2) seconds = m * 60 + s;
  }
  if (f != NULL) pclose(f);
  return seconds;
}

@interface PatternView : NSView {
  int phase;
}
@end

@implementation PatternView
- (BOOL)isOpaque { return YES; }
- (void)drawRect:(NSRect)rect {
  NSRect b = [self bounds];
  int x, y;
  for (y = (int)NSMinY(rect) / 16 * 16; y < NSMaxY(rect); y += 16)
    for (x = (int)NSMinX(rect) / 16 * 16; x < NSMaxX(rect); x += 16) {
      unsigned v = ((x / 16) * 7 + ((y + phase) / 16) * 13) % 11;
      [[NSColor colorWithCalibratedRed:v / 11.0 green:((x / 16) % 8) / 8.0 blue:((y / 16) % 8) / 8.0 alpha:1] set];
      NSRectFill(NSMakeRect(x, y, 16, 16));
    }
  (void)b;
}
- (void)setPhase:(int)p { phase = p; }
@end

static double median(double *v, int n) {
  for (int i = 1; i < n; i++)
    for (int k = i; k > 0 && v[k - 1] > v[k]; k--) {
      double t = v[k];
      v[k] = v[k - 1];
      v[k - 1] = t;
    }
  return v[n / 2];
}

static NSWindow *makeWindow(int w, int h) {
  NSWindow *window = [[NSWindow alloc] initWithContentRect:NSMakeRect(60, 100, w, h) styleMask:NSTitledWindowMask
                                                   backing:NSBackingStoreBuffered defer:NO];
  [window setTitle:@"window-bench"];
  [window setContentView:[[[PatternView alloc] initWithFrame:NSMakeRect(0, 0, w, h)] autorelease]];
  [window makeKeyAndOrderFront:nil];
  [window display];
  [NSApp updateWindows];
  return window;
}

static void settle(void) {
  NSDate *until = [NSDate dateWithTimeIntervalSinceNow:0.3];
  NSEvent *event;
  while ((event = [NSApp nextEventMatchingMask:NSAnyEventMask untilDate:until inMode:NSDefaultRunLoopMode dequeue:YES]) != nil)
    [NSApp sendEvent:event];
}

/* A synchronous call: everything the server had to do for this connection before is done afterwards. */
static void sync_(NSWindow *window) {
  CGRect r;
  CGSGetWindowBounds(_CGSDefaultConnection(), [window windowNumber], &r);
}

static void benchMoves(void) {
  static const int sizes[3][2] = { { 400, 300 }, { 800, 600 }, { 1200, 900 } };
  for (int s = 0; s < 3; s++) {
    double wall[3], cpu[3];
    for (int run = 0; run < 3; run++) {
      NSWindow *w = makeWindow(sizes[s][0], sizes[s][1]);
      settle();
      double c0 = serverTime(), t0 = now();
      for (int n = 0; n < 100; n++) {
        NSPoint p = NSMakePoint(60 + (n % 50) * 8, 100 + (n / 50) * 8);
        [w setFrameOrigin:p];
        sync_(w);
      }
      double t1 = now();
      settle();
      wall[run] = (t1 - t0) * 10;        /* ms per move: 1000 ms / 100 moves */
      cpu[run] = (serverTime() - c0) * 10;
      [w close];
    }
    printf("moves   %4d x %4d: %7.2f ms per move (wall), %6.2f ms WindowServer CPU per move\n", sizes[s][0], sizes[s][1], median(wall, 3), median(cpu, 3));
  }
}

static void benchScroll(void) {
  double wall[3], cpu[3];
  for (int run = 0; run < 3; run++) {
    NSWindow *w = makeWindow(800, 600);
    PatternView *v = (PatternView *)[w contentView];
    settle();
    double c0 = serverTime(), t0 = now();
    for (int n = 0; n < 100; n++) {
      [v lockFocus];
      [v scrollRect:NSMakeRect(0, 0, 800, 600) by:NSMakeSize(0, 16)];
      [v setPhase:n * 16];
      [v drawRect:NSMakeRect(0, 0, 800, 16)];
      [v unlockFocus];
      [w flushWindow];
      sync_(w);
    }
    double t1 = now();
    settle();
    wall[run] = (t1 - t0) * 10;
    cpu[run] = (serverTime() - c0) * 10;
    [w close];
  }
  printf("scroll   800 x  600: %7.2f ms per step of 16 rows (wall), %6.2f ms WindowServer CPU\n", median(wall, 3), median(cpu, 3));
}

static void benchRedraw(void) {
  double wall[3], cpu[3];
  for (int run = 0; run < 3; run++) {
    NSWindow *w = makeWindow(800, 600);
    PatternView *v = (PatternView *)[w contentView];
    settle();
    double c0 = serverTime(), t0 = now();
    for (int n = 0; n < 100; n++) {
      [v setPhase:n * 5];
      [v display];
      sync_(w);
    }
    double t1 = now();
    settle();
    wall[run] = (t1 - t0) * 10;
    cpu[run] = (serverTime() - c0) * 10;
    [w close];
  }
  printf("redraw   800 x  600: %7.2f ms per redraw (wall), %6.2f ms WindowServer CPU\n", median(wall, 3), median(cpu, 3));
}

static void benchMemory(void) {
  enum { kBytes = 8 * 1024 * 1024 };
  char *a = malloc(kBytes + 4096), *b = malloc(kBytes + 4096);
  memset(a, 1, kBytes);
  memset(b, 2, kBytes);
  double t[3];
  for (int run = 0; run < 3; run++) {
    double t0 = now();
    for (int n = 0; n < 8; n++) memcpy(b, a, kBytes);
    t[run] = 8 * 8.0 / (now() - t0);
  }
  printf("memory  memcpy 8 MB: %8.1f MB/s\n", median(t, 3));
  for (int run = 0; run < 3; run++) {
    double t0 = now();
    for (int n = 0; n < 8; n++) memmove(a + 4096, a, kBytes - 4096);
    t[run] = 8 * 8.0 / (now() - t0);
  }
  printf("memory  memmove 8 MB by 4 KB: %8.1f MB/s\n", median(t, 3));
  const char *display = CGDisplayBaseAddress(kCGDirectMainDisplay);
  size_t row = CGDisplayBytesPerRow(kCGDirectMainDisplay), rows = CGDisplayPixelsHigh(kCGDirectMainDisplay);
  if (display != NULL) {
    if (row * rows > kBytes) rows = kBytes / row;
    for (int run = 0; run < 3; run++) {
      double t0 = now();
      for (size_t y = 0; y < rows; y++) memcpy(b, display + y * row, row);
      t[run] = row * rows / 1048576.0 / (now() - t0);
    }
    printf("memory  reading the display (%lu x %lu bytes): %8.1f MB/s\n", (unsigned long)row, (unsigned long)rows, median(t, 3));
  } else {
    printf("memory  no base address for the display\n");
  }
  free(a);
  free(b);
}

int main(int argc, char **argv) {
  NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
  const char *what = argc > 1 ? argv[1] : "all";
  [NSApplication sharedApplication];
  if (!strcmp(what, "memory") || !strcmp(what, "all")) benchMemory();
  if (!strcmp(what, "moves") || !strcmp(what, "all")) benchMoves();
  if (!strcmp(what, "scroll") || !strcmp(what, "all")) benchScroll();
  if (!strcmp(what, "redraw") || !strcmp(what, "all")) benchRedraw();
  [pool release];
  return 0;
}
