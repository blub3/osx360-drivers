/*
 * XenonStats: the status item, its menu and the timer.
 *
 * Objective-C 1.0 and the AppKit of Mac OS X 10.4 only: no properties, no
 * fast enumeration, no garbage collection, no NSInteger. See DESIGN.md, 3-5.
 */

#import <Cocoa/Cocoa.h>
#include <sys/time.h>

#include "xs_sources.h"

@interface XSController : NSObject {
  NSStatusItem    *item;
  NSMenu          *menu;
  NSMenuItem      *cpuRow;          /* rows: owned by the menu */
  NSMenuItem      *cpuCountRow;
  NSMenuItem      *memRow;
  NSMenuItem      *memDetailRow;
  NSMenuItem      *selfRow;
  NSTimer         *timer;
  xs_cpu          cpu;
  xs_mem          mem;
  char            lastTitle[64];    /* the text in the menu bar now */
  struct timeval  started;
  double          interval;         /* seconds */
  unsigned long   ticks;            /* samples taken */
  unsigned long   titleChanges;     /* times the menu bar text was set */
}
@end
