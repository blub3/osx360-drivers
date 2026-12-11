/*
 * XenonStats: the status item, its menu and the timer. See XSController.h.
 *
 * The cost rules of DESIGN.md, 4: one timer; the menu bar text is set only
 * when it changes; the menu's lines are filled only when the menu opens
 * (and once at the start), by xs_format_menu and xs_format_settings, the
 * same functions as the text mode; each tick has its own autorelease pool.
 * Paces: processor, memory and network every tick; the disk every 30 s; the
 * sensors every SMCSensorSeconds; load, uptime and the program's own share
 * when the menu opens.
 *
 * The settings (DESIGN.md, 5) are read once at the start (xs_settings_read:
 * a wrong or missing value means the default) and written one key at a time
 * when a choice in the menu changes one.
 */

#import "XSController.h"

#include <stdio.h>
#include <string.h>

#define XS_DISK_SECONDS  30u

@interface XSController (Private)
- (unsigned long)ticksFor:(unsigned int)seconds;
- (void)setPaces;
- (void)startTimer;
- (void)buildMenu;
- (void)fillMenu;
- (void)fillSettings;
- (void)showTitle;
- (void)tick:(NSTimer *)sender;
- (void)choose:(id)sender;
@end

@implementation XSController

- (id)init {
  char report[768];
  int  which;

  self = [super init];
  if (self != nil) {
    xs_settings_read(&settings);
    for (which = 0; which < XS_SET_COUNT; which++) {
      if (settings.state[which] == XS_PREF_WRONG) {
        // Once, to the console log: which preference was not taken.
        xs_settings_report(report, sizeof(report), &settings);
        fprintf(stderr, "XenonStats: preferences: %s\n", report);
        break;
      }
    }
    xs_all_open(&all, settings.interface);
    lastTitle[0] = '\0';
    interval = (double) settings.interval;
    [self setPaces];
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
  [self fillMenu];   /* the whole menu once now, so the start runs what a click runs */
  [self startTimer];
}

/* The menu is about to open: fill its lines and its settings (10.3 and later). */
- (void)menuNeedsUpdate:(NSMenu *)aMenu {
  [self fillMenu];
}

@end

@implementation XSController (Private)

- (unsigned long)ticksFor:(unsigned int)seconds {
  unsigned long step = (unsigned long) settings.interval;

  return (seconds <= step) ? 1ul : (((unsigned long) seconds + step - 1ul) / step);
}

- (void)setPaces {
  diskEvery = [self ticksFor:XS_DISK_SECONDS];
  smcEvery  = [self ticksFor:((all.smc.poll_seconds != 0) ? all.smc.poll_seconds : XS_SMC_SECONDS_DEFAULT)];
}

- (void)startTimer {
  if (timer != nil) {
    [timer invalidate];
    [timer release];
  }
  timer = [[NSTimer timerWithTimeInterval:interval target:self selector:@selector(tick:)
                                 userInfo:nil repeats:YES] retain];
  [[NSRunLoop currentRunLoop] addTimer:timer forMode:NSDefaultRunLoopMode];
  /* Keep the menu bar text going while the menu is open (NSRunLoopCommonModes is 10.5 only). */
  [[NSRunLoop currentRunLoop] addTimer:timer forMode:NSEventTrackingRunLoopMode];
}

/* The lines, a separator, the settings (filled by fillSettings), a separator, Quit. */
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
  settingsAt = [menu numberOfItems];
  [menu addItem:[NSMenuItem separatorItem]];

  row = [[NSMenuItem alloc] initWithTitle:@XS_MENU_QUIT action:@selector(terminate:) keyEquivalent:@""];
  [row setTarget:NSApp];
  [menu addItem:row];
  [row release];
}

- (void)fillMenu {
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
  [self fillSettings];
}

/* The three settings items and their submenus, from xs_format_settings. */
- (void)fillSettings {
  char        names[XS_NET_LIST_MAX][XS_IFNAME];
  int         count;
  int         placed = 0;
  int         i;
  NSString    *title;
  NSMenuItem  *entry;
  NSMenu      *submenu = nil;

  while ([menu numberOfItems] > settingsAt + 2) {   /* the old ones: all before the last separator and Quit */
    [menu removeItemAtIndex:settingsAt];
  }

  count      = xs_net_list(names, XS_NET_LIST_MAX);
  entryCount = xs_format_settings(entries, XS_SETTING_ENTRIES, &settings, names, count, all.net.name);

  for (i = 0; i < entryCount; i++) {
    title = [NSString stringWithUTF8String:entries[i].title];
    if (entries[i].level == 0) {
      entry   = [[NSMenuItem alloc] initWithTitle:title action:NULL keyEquivalent:@""];
      submenu = [[NSMenu alloc] initWithTitle:title];
      [submenu setAutoenablesItems:NO];
      [entry setSubmenu:submenu];
      [submenu release];   /* kept by its item */
      [menu insertItem:entry atIndex:(settingsAt + placed)];
      [entry release];     /* kept by the menu */
      placed++;
    } else if (submenu != nil) {
      entry = [[NSMenuItem alloc] initWithTitle:title action:@selector(choose:) keyEquivalent:@""];
      [entry setTarget:self];
      [entry setTag:i];
      [entry setState:(entries[i].checked ? NSOnState : NSOffState)];
      [submenu addItem:entry];
      [entry release];
    }
  }
}

- (void)showTitle {
  char title[64];

  xs_format_title(title, sizeof(title), &all, settings.show);
  if (strcmp(title, lastTitle) != 0) {
    [item setTitle:[NSString stringWithUTF8String:title]];
    strlcpy(lastTitle, title, sizeof(lastTitle));
    titleChanges++;
  }
}

- (void)tick:(NSTimer *)sender {
  NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];

  xs_cpu_sample(&all.cpu);
  xs_mem_sample(&all.mem);
  xs_net_sample(&all.net);
  if ((ticks % diskEvery) == 0) {
    xs_disk_sample(&all.disk);
  }
  if ((ticks % smcEvery) == 0) {
    xs_smc_sample(&all.smc);
    smcEvery = [self ticksFor:all.smc.poll_seconds];
  }
  ticks++;
  [self showTitle];

  [pool release];
}

/* A choice in one of the settings' submenus. */
- (void)choose:(id)sender {
  int which;
  int index = [sender tag];

  if ((index < 0) || (index >= entryCount)) {
    return;
  }
  which = xs_settings_choose(&settings, &entries[index]);
  if (which < 0) {
    return;
  }
  if (xs_settings_write(&settings, which) != 0) {
    fprintf(stderr, "XenonStats: the preference %s could not be written\n", xs_setting_key(which));
  }

  if (which == XS_SET_INTERVAL) {
    interval = (double) settings.interval;
    [self setPaces];
    [self startTimer];
  } else if (which == XS_SET_INTERFACE) {
    xs_net_open(&all.net, settings.interface);   /* the rate starts again: ".." until the next tick */
    xs_net_sample(&all.net);
  }
  [self showTitle];
}

@end
