/*
 * XTBController.h
 * XenosTestBench (GPU plan step 1.4b, docs/gpu-driver-plan.md): the window, the test library, running
 * tests through XenosGPU's command submission, and saving every run.
 */

#import <Cocoa/Cocoa.h>
#include "xenos_client.h"
#include "xenos_tests.h"

@class XTBPixelView;

enum {
  kXTBPass = 0,
  kXTBFail = 1,
  kXTBRefused = 2,
  kXTBError = 3
};

typedef struct {
  int result;                        /* kXTB* */
  uint32_t index, seed, fence, words, reason, word, detail;
  double microseconds;
  char error[160];
  XenosTestReport report;
} XTBRun;

@interface XTBController : NSObject {
  NSWindow *window;
  NSOutlineView *library;
  XTBPixelView *pictureView, *referenceView, *differenceView;
  NSTextField *verdictField, *hoverField, *detailsField, *seedField, *statusField, *pictureLabel;
  NSTextView *explanationView;
  NSButton *runButton, *runAllButton, *repeatButton;

  NSMutableArray *groups;            /* Resources/Tests.plist, mutable */
  NSMutableArray *runAllQueue;
  NSArray *repeatTests;
  NSTimer *runAllTimer, *repeatTimer, *hoverTimer;
  NSDate *repeatStarted;
  double repeatLimit;
  unsigned repeatRounds, repeatRuns, runAllPassed, runAllCount;
  BOOL quitWhenDone;

  XenosClient client;
  BOOL clientOpen;
  NSString *supportPath, *xenosMD5, *appCommit;

  XTBRun shown;                      /* the run whose pictures are on screen */
  BOOL hasShown;
}

- (void)start;

@end
