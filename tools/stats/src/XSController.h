/*
 * XenonStats: the status item, its menu and the timer.
 *
 * Objective-C 1.0 and the AppKit of Mac OS X 10.4 only: no properties, no
 * fast enumeration, no garbage collection, no NSInteger. See DESIGN.md, 3-5.
 */

#import <Cocoa/Cocoa.h>

#include "xs_sources.h"
#include "xs_settings.h"
#include "xs_format.h"

@interface XSController : NSObject {
  NSStatusItem    *item;
  NSMenu          *menu;
  NSMenuItem      *rows[XS_MENU_LINES];  /* the menu's lines (nil at separators); owned by the menu */
  int             settingsAt;            /* the menu's index of the first settings item */
  NSTimer         *timer;
  xs_all          all;
  xs_settings     settings;              /* as read at the start, then as chosen in the menu */
  xs_menu_entry   entries[XS_SETTING_ENTRIES];  /* the settings items as last built; an item's tag is its index */
  int             entryCount;
  char            lastTitle[64];         /* the text in the menu bar now */
  double          interval;              /* seconds */
  unsigned long   ticks;                 /* samples taken */
  unsigned long   titleChanges;          /* times the menu bar text was set */
  unsigned long   diskEvery;             /* ticks between disk samples (30 s) */
  unsigned long   smcEvery;              /* ticks between sensor reads (SMCSensorSeconds) */
}
@end
