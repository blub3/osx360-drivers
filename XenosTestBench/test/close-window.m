/*
 * close-window.m
 * Test library for XenosTestBench, inserted with DYLD_INSERT_LIBRARIES: presses the close button of the
 * window after CLOSE_AFTER seconds (default 2), as the red button does; with CLOSE_QUIT set it quits the
 * app instead, as Command-Q does.
 *
 * Build: gcc -std=gnu99 -Wall -arch ppc -mmacosx-version-min=10.4 -isysroot
 *   /Developer/SDKs/MacOSX10.4u.sdk -dynamiclib -framework Cocoa -o close-window.dylib close-window.m
 */

#import <Cocoa/Cocoa.h>

@interface XTBWindowCloser : NSObject
@end

@implementation XTBWindowCloser
+ (void)load {
  const char *after = getenv("CLOSE_AFTER");
  [NSTimer scheduledTimerWithTimeInterval:after ? atof(after) : 2.0 target:self selector:@selector(close:)
                                 userInfo:nil repeats:NO];
}
+ (void)close:(NSTimer *)timer {
  NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
  NSEnumerator *e = [[NSApp windows] objectEnumerator];
  NSWindow *window;
  if (getenv("CLOSE_QUIT")) {
    fprintf(stderr, "quitting\n");
    [NSApp terminate:nil];
  }
  while ((window = [e nextObject]) != nil)
    if ([[window title] isEqualToString:@"XenosTestBench"]) {
      fprintf(stderr, "closing\n");
      [window performClose:nil];
    }
  [pool release];
}
@end
