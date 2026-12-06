/*
 * XenonStats: the status item, its menu and the timer.
 *
 * Objective-C 1.0 and the AppKit of Mac OS X 10.4 only: no properties, no
 * fast enumeration, no garbage collection, no NSInteger. See DESIGN.md, 3-5.
 */

#import <Cocoa/Cocoa.h>

#include "xs_sources.h"
#include "xs_format.h"

@interface XSController : NSObject {
  NSStatusItem    *item;
  NSMenu          *menu;
  NSMenuItem      *rows[XS_MENU_LINES];  /* the menu's lines (nil at separators); owned by the menu */
  NSTimer         *timer;
  xs_all          all;
  char            lastTitle[64];         /* the text in the menu bar now */
  double          interval;              /* seconds */
  unsigned long   ticks;                 /* samples taken */
  unsigned long   titleChanges;          /* times the menu bar text was set */
  unsigned long   diskEvery;             /* ticks between disk samples (30 s) */
  unsigned long   smcEvery;              /* ticks between sensor reads (SMCSensorSeconds) */
}
@end
