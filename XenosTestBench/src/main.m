/*
 * main.m
 * XenosTestBench: the test library app for the Xbox 360 GPU driver (GPU plan step 1.4b).
 * No nib file: XTBController builds the menu and the window in code.
 */

#import <Cocoa/Cocoa.h>
#import "XTBController.h"

int main(int argc, const char *argv[]) {
  NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
  [NSApplication sharedApplication];
  XTBController *controller = [[XTBController alloc] init];
  [NSApp setDelegate:controller];
  [controller start];
  [pool release];
  [NSApp run];
  return 0;
}
