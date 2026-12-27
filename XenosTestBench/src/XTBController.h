/*
 * XTBController.h
 * XenosTestBench (GPU plan step 1.4b, docs/gpu-driver-plan.md): the window, the test library, running
 * tests through XenosGPU's command submission, saving every run, and the history of saved runs.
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

/* One run: a picture test from xenos_tests (index < xenos_test_count) or a driver test from
   xenos_driver_tests (index - xenos_test_count). */
typedef struct {
  int result;                        /* kXTB* */
  uint32_t index, seed, fence, words, reason, word, detail;
  int cacheInvalidate;
  double microseconds;
  char error[160];
  XenosTestReport report;
} XTBRun;

@interface XTBController : NSObject {
  NSWindow *window;
  NSOutlineView *library;
  XTBPixelView *pictureView, *referenceView, *differenceView;
  NSTextField *verdictField, *hoverField, *detailsField, *seedField, *statusField;
  NSTextField *pictureLabel, *referenceLabel, *differenceLabel;
  NSTabView *tabs;
  NSTextView *explanationView;
  NSTableView *historyTable;
  NSButton *runButton, *runAllButton, *repeatButton;

  NSMutableArray *groups;            /* Resources/Tests.plist, mutable */
  NSMutableArray *history;           /* saved runs of the selected test, newest first */
  NSMutableArray *runQueue, *runSummary;
  NSString *runTitle;
  NSArray *repeatTests;
  NSTimer *runTimer, *repeatTimer, *hoverTimer;
  NSDate *repeatStarted;
  double repeatLimit;
  unsigned repeatRounds, repeatRuns, runPassed, runCount;
  BOOL quitWhenDone;

  XenosClient client;
  BOOL clientOpen;
  NSString *supportPath, *xenosMD5, *appCommit;

  XTBRun shown;                      /* the run whose pictures are on screen */
  BOOL hasShown, comparing;
}

- (void)start;

@end
