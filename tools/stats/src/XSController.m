/*
 * XenonStats: the status item, its menu and the timer. See XSController.h.
 *
 * The cost rules of DESIGN.md, 4: one timer; the menu bar text is set only
 * when it changes; the menu's lines are filled only when the menu opens,
 * by xs_format_menu (the same function as the text mode); each tick has its
 * own autorelease pool. Paces: processor, memory and network every tick;
 * the disk every 30 s; the sensors every SMCSensorSeconds; load, uptime and
 * the program's own share when the menu opens.
 */

#import "XSController.h"

#include <math.h>
#include <string.h>

#define XS_INTERVAL_DEFAULT  2.0
#define XS_INTERVAL_MIN      2.0
#define XS_INTERVAL_MAX      60.0
#define XS_DISK_SECONDS      30.0

@interface XSController (Private)
- (double)readInterval;
- (void)buildMenu;
- (void)tick:(NSTimer *)sender;
- (unsigned long)ticksFor:(double)seconds;
@end

@implementation XSController

- (id)init {
  NSString    *wanted;
  char        name[XS_IFNAME];

  self = [super init];
  if (self != nil) {
    name[0] = '\0';
    wanted = [[NSUserDefaults standardUserDefaults] stringForKey:@"NetworkInterface"];
    if (wanted != nil) {
      [wanted getCString:name maxLength:sizeof(name) encoding:NSASCIIStringEncoding];
    }
    xs_all_open(&all, name);
    lastTitle[0] = '\0';
    interval  = [self readInterval];
    diskEvery = [self ticksFor:XS_DISK_SECONDS];
    smcEvery  = [self ticksFor:(double) XS_SMC_SECONDS_DEFAULT];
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
  xs_all_close(&all);
  [super dealloc];
}

- (void)applicationDidFinishLaunching:(NSNotification *)notification {
  item = [[[NSStatusBar systemStatusBar] statusItemWithLength:NSVariableStatusItemLength] retain];
  [item setHighlightMode:YES];
  [self buildMenu];
  [item setMenu:menu];

  [self tick:nil];   /* the first sample of every source: rates show ".." until the second */

  timer = [[NSTimer timerWithTimeInterval:interval target:self selector:@selector(tick:)
                                 userInfo:nil repeats:YES] retain];
  [[NSRunLoop currentRunLoop] addTimer:timer forMode:NSDefaultRunLoopMode];
  /* Keep the menu bar text going while the menu is open (NSRunLoopCommonModes is 10.5 only). */
  [[NSRunLoop currentRunLoop] addTimer:timer forMode:NSEventTrackingRunLoopMode];
}

/* The menu is about to open: fill its lines (10.3 and later). */
- (void)menuNeedsUpdate:(NSMenu *)aMenu {
  char  lines[XS_MENU_LINES][XS_LINE];
  int   i;

  xs_cpu_counts(&all.cpu);
  xs_load_sample(&all.load);
  all.self.samples = ticks;
  all.self.changes = titleChanges;
  xs_self_sample(&all.self);

  xs_format_menu(lines, &all);
  for (i = 0; i < XS_MENU_LINES; i++) {
    if (rows[i] != nil) {
      [rows[i] setTitle:[NSString stringWithUTF8String:lines[i]]];
    }
  }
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

- (unsigned long)ticksFor:(double)seconds {
  double n = ceil(seconds / interval);

  return (n < 1.0) ? 1ul : (unsigned long) n;
}

- (void)buildMenu {
  NSMenuItem  *row;
  int         i;

  menu = [[NSMenu alloc] initWithTitle:@"XenonStats"];
  [menu setAutoenablesItems:NO];
  [menu setDelegate:self];

  for (i = 0; i < XS_MENU_LINES; i++) {
    if (xs_menu_separator_at(i)) {
      rows[i] = nil;
      [menu addItem:[NSMenuItem separatorItem]];
    } else {
      row = [[NSMenuItem alloc] initWithTitle:@"" action:NULL keyEquivalent:@""];
      [row setEnabled:NO];
      [menu addItem:row];
      [row release];
      rows[i] = row;
    }
  }
  [menu addItem:[NSMenuItem separatorItem]];

  row = [[NSMenuItem alloc] initWithTitle:@XS_MENU_QUIT action:@selector(terminate:) keyEquivalent:@""];
  [row setTarget:NSApp];
  [menu addItem:row];
  [row release];
}

- (void)tick:(NSTimer *)sender {
  NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
  char              title[64];

  xs_cpu_sample(&all.cpu);
  xs_mem_sample(&all.mem);
  xs_net_sample(&all.net);
  if ((ticks % diskEvery) == 0) {
    xs_disk_sample(&all.disk);
  }
  if ((ticks % smcEvery) == 0) {
    xs_smc_sample(&all.smc);
    smcEvery = [self ticksFor:(double) all.smc.poll_seconds];
  }
  ticks++;

  xs_format_title(title, sizeof(title), &all);
  if (strcmp(title, lastTitle) != 0) {
    [item setTitle:[NSString stringWithUTF8String:title]];
    strlcpy(lastTitle, title, sizeof(lastTitle));
    titleChanges++;
  }

  [pool release];
}

@end
