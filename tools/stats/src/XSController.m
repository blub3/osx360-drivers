/*
 * XenonStats: the status item, its menu and the timer. See XSController.h.
 *
 * The cost rules of DESIGN.md, 4: one timer; the sources allocate nothing;
 * the menu bar text is set only when it changes; the menu's lines are filled
 * only when the menu opens; each tick has its own autorelease pool.
 */

#import "XSController.h"

#include <string.h>
#include <sys/resource.h>

#include "xs_format.h"

#define XS_INTERVAL_DEFAULT  2.0
#define XS_INTERVAL_MIN      2.0
#define XS_INTERVAL_MAX      60.0

static double xs_seconds(struct timeval tv) {
  return (double) tv.tv_sec + ((double) tv.tv_usec / 1000000.0);
}

@interface XSController (Private)
- (double)readInterval;
- (NSMenuItem *)addInfoRow;
- (void)buildMenu;
- (void)tick:(NSTimer *)sender;
- (void)setRow:(NSMenuItem *)row text:(const char *)text;
@end

@implementation XSController

- (id)init {
  self = [super init];
  if (self != nil) {
    xs_cpu_open(&cpu);
    xs_mem_open(&mem);
    gettimeofday(&started, NULL);
    lastTitle[0] = '\0';
    interval = [self readInterval];
  }
  return self;
}

- (void)dealloc {
  [timer invalidate];
  [timer release];
  if (item != nil) {
    [[NSStatusBar systemStatusBar] removeStatusItem:item];
    [item release];
  }
  [menu release];
  xs_cpu_close(&cpu);
  xs_mem_close(&mem);
  [super dealloc];
}

- (void)applicationDidFinishLaunching:(NSNotification *)notification {
  item = [[[NSStatusBar systemStatusBar] statusItemWithLength:NSVariableStatusItemLength] retain];
  [item setHighlightMode:YES];
  [self buildMenu];
  [item setMenu:menu];

  [self tick:nil];   /* the first sample: CPU shows ".." until the second */

  timer = [[NSTimer timerWithTimeInterval:interval target:self selector:@selector(tick:)
                                 userInfo:nil repeats:YES] retain];
  [[NSRunLoop currentRunLoop] addTimer:timer forMode:NSDefaultRunLoopMode];
  /* Keep the menu bar text going while the menu is open (NSRunLoopCommonModes is 10.5 only). */
  [[NSRunLoop currentRunLoop] addTimer:timer forMode:NSEventTrackingRunLoopMode];
}

/* The menu is about to open: fill its lines from the last tick (10.3 and later). */
- (void)menuNeedsUpdate:(NSMenu *)aMenu {
  char           line[160];
  struct rusage  usage;
  struct timeval now;
  double         used;
  double         elapsed;

  xs_cpu_counts(&cpu);

  xs_format_cpu_line(line, sizeof(line), &cpu);
  [self setRow:cpuRow text:line];
  xs_format_cpu_count_line(line, sizeof(line), &cpu);
  [self setRow:cpuCountRow text:line];
  xs_format_mem_line(line, sizeof(line), &mem);
  [self setRow:memRow text:line];
  xs_format_mem_detail_line(line, sizeof(line), &mem);
  [self setRow:memDetailRow text:line];

  gettimeofday(&now, NULL);
  elapsed = xs_seconds(now) - xs_seconds(started);
  if ((getrusage(RUSAGE_SELF, &usage) == 0) && (elapsed > 0.0)) {
    used = xs_seconds(usage.ru_utime) + xs_seconds(usage.ru_stime);
    snprintf(line, sizeof(line), "XenonStats itself: %.2f%% of a processor (%.1f s in %.0f min; %lu samples, %lu text changes)",
             100.0 * used / elapsed, used, elapsed / 60.0, ticks, titleChanges);
  } else {
    snprintf(line, sizeof(line), "XenonStats itself: not known");
  }
  [self setRow:selfRow text:line];
}

@end

@implementation XSController (Private)

- (double)readInterval {
  id      value = [[NSUserDefaults standardUserDefaults] objectForKey:@"Interval"];
  double  seconds = XS_INTERVAL_DEFAULT;

  if ((value != nil) && [value respondsToSelector:@selector(doubleValue)]) {
    seconds = [value doubleValue];
  }
  if (!(seconds >= XS_INTERVAL_MIN)) {   /* also catches NaN */
    seconds = XS_INTERVAL_MIN;
  } else if (seconds > XS_INTERVAL_MAX) {
    seconds = XS_INTERVAL_MAX;
  }
  return seconds;
}

- (NSMenuItem *)addInfoRow {
  NSMenuItem *row = [[NSMenuItem alloc] initWithTitle:@"" action:NULL keyEquivalent:@""];

  [row setEnabled:NO];
  [menu addItem:row];
  [row release];
  return row;
}

- (void)buildMenu {
  NSMenuItem *quit;

  menu = [[NSMenu alloc] initWithTitle:@"XenonStats"];
  [menu setAutoenablesItems:NO];
  [menu setDelegate:self];

  cpuRow       = [self addInfoRow];
  cpuCountRow  = [self addInfoRow];
  memRow       = [self addInfoRow];
  memDetailRow = [self addInfoRow];
  [menu addItem:[NSMenuItem separatorItem]];
  selfRow      = [self addInfoRow];
  [menu addItem:[NSMenuItem separatorItem]];

  quit = [[NSMenuItem alloc] initWithTitle:@"Quit XenonStats" action:@selector(terminate:) keyEquivalent:@""];
  [quit setTarget:NSApp];
  [menu addItem:quit];
  [quit release];
}

- (void)tick:(NSTimer *)sender {
  NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
  char              title[64];

  xs_cpu_sample(&cpu);
  xs_mem_sample(&mem);
  ticks++;

  xs_format_title(title, sizeof(title), &cpu, &mem);
  if (strcmp(title, lastTitle) != 0) {
    [item setTitle:[NSString stringWithUTF8String:title]];
    strlcpy(lastTitle, title, sizeof(lastTitle));
    titleChanges++;
  }

  [pool release];
}

- (void)setRow:(NSMenuItem *)row text:(const char *)text {
  [row setTitle:[NSString stringWithUTF8String:text]];
}

@end
