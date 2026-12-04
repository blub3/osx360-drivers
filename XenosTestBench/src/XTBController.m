/*
 * XTBController.m
 * XenosTestBench: see XTBController.h.
 *
 * Defaults (com.osx360.XenosTestBench), for automated runs over SSH with `defaults write` and `open`:
 *   XTBAutoRun <test name|group|all>  run once at launch, one test after the other
 *   XTBAutoRepeat <test or group>     start Repeat at launch
 *   XTBAutoRepeatSeconds <n>          stop Repeat after n seconds (default 60)
 *   XTBQuitWhenDone YES               quit when the automatic run is over
 *   XTBTextureCacheInvalidate NO      leave out the texture cache invalidate (shows step 1.4's stale cache)
 *   XTBSeed <n>                       the first seed (default 1)
 * Every saved run is logged to ~/Library/Application Support/XenosTestBench/bench.log.
 */

#import "XTBController.h"
#import "XTBPixelView.h"
#include "xenos_driver_tests.h"
#include "XenosGPUProtocol.h"
#include <openssl/md5.h>
#include <sys/time.h>

#ifndef XTB_COMMIT
#define XTB_COMMIT "unknown"
#endif

static NSString *const kXenosGPUBinary = @"/Library/OSX360Dev/XenosGPU.kext/Contents/MacOS/XenosGPU";

static const char *kReasons[] = {
  "ok", "truncated", "packet type", "opcode", "register", "register value", "constant range",
  "resolve target", "resolve bounds", "vertex fetch", "texture fetch", "shader", "draw", "packet form", "empty", "index buffer"
};

static const char *reasonName(uint32_t reason) {
  return reason < sizeof(kReasons) / sizeof(kReasons[0]) ? kReasons[reason] : "?";
}

static const char *resultName(int result) {
  switch (result) {
    case kXTBPass: return "PASS";
    case kXTBFail: return "FAIL";
    case kXTBRefused: return "REFUSED";
    default: return "ERROR";
  }
}

static int resultFromName(NSString *name) {
  if ([name isEqualToString:@"PASS"]) return kXTBPass;
  if ([name isEqualToString:@"FAIL"]) return kXTBFail;
  if ([name isEqualToString:@"REFUSED"]) return kXTBRefused;
  return kXTBError;
}

/* The picture tests and the driver tests share one index space. */
static uint32_t testCount(void) {
  return xenos_test_count + xenos_driver_test_count;
}

static BOOL isDriverTest(uint32_t index) {
  return index >= xenos_test_count;
}

static const char *testName(uint32_t index) {
  return isDriverTest(index) ? xenos_driver_tests[index - xenos_test_count].name : xenos_tests[index].name;
}

static const char *testTitle(uint32_t index) {
  return isDriverTest(index) ? xenos_driver_tests[index - xenos_test_count].title : xenos_tests[index].title;
}

static const char *testSource(uint32_t index) {
  return isDriverTest(index) ? xenos_driver_tests[index - xenos_test_count].source : xenos_tests[index].source;
}

static double now(void) {
  struct timeval tv;
  gettimeofday(&tv, NULL);
  return tv.tv_sec + tv.tv_usec / 1e6;
}

static NSTextField *label(NSRect frame, NSString *text, NSFont *font) {
  NSTextField *field = [[[NSTextField alloc] initWithFrame:frame] autorelease];
  [field setStringValue:text];
  [field setFont:font];
  [field setBezeled:NO];
  [field setDrawsBackground:NO];
  [field setEditable:NO];
  [field setSelectable:NO];
  return field;
}

static NSButton *button(NSRect frame, NSString *title, id target, SEL action) {
  NSButton *b = [[[NSButton alloc] initWithFrame:frame] autorelease];
  [b setTitle:title];
  [b setBezelStyle:NSRoundedBezelStyle];
  [b setTarget:target];
  [b setAction:action];
  return b;
}

static NSColor *passColor(void) {
  return [NSColor colorWithDeviceRed:0.1f green:0.55f blue:0.15f alpha:1];
}

static NSColor *failColor(void) {
  return [NSColor colorWithDeviceRed:0.8f green:0.1f blue:0.1f alpha:1];
}

static NSString *runDate(NSDate *date) {
  NSCalendarDate *calendar = [date dateWithCalendarFormat:nil timeZone:nil];
  return [calendar descriptionWithCalendarFormat:@"%d.%m. %H:%M:%S"];
}

static NSString *shortMD5(NSString *md5) {
  return [md5 length] > 8 ? [md5 substringToIndex:8] : (md5 != nil ? md5 : @"?");
}

@implementation XTBController

/* ---- Library ---- */

- (BOOL)isGroup:(id)item {
  return [item objectForKey:@"Tests"] != nil;
}

- (BOOL)isRunnable:(id)item {
  return [item objectForKey:@"Index"] != nil;
}

- (void)loadLibrary {
  NSString *path = [[NSBundle mainBundle] pathForResource:@"Tests" ofType:@"plist"];
  NSData *data = [NSData dataWithContentsOfFile:path];
  NSString *error = nil;
  NSDictionary *root = [NSPropertyListSerialization propertyListFromData:data
      mutabilityOption:NSPropertyListMutableContainers format:NULL errorDescription:&error];
  groups = [[root objectForKey:@"Groups"] retain];
  if (groups == nil) {
    groups = [[NSMutableArray alloc] init];
    NSLog(@"XenosTestBench: cannot read %@: %@", path, error);
  }
  /* Link the entries with a name to libxenos' tests. */
  NSEnumerator *g = [groups objectEnumerator];
  NSMutableDictionary *group;
  while ((group = [g nextObject]) != nil) {
    NSEnumerator *t = [[group objectForKey:@"Tests"] objectEnumerator];
    NSMutableDictionary *test;
    while ((test = [t nextObject]) != nil) {
      NSString *name = [test objectForKey:@"Name"];
      for (uint32_t i = 0; name != nil && i < testCount(); i++) {
        if ([name isEqualToString:[NSString stringWithUTF8String:testName(i)]]) {
          [test setObject:[NSNumber numberWithUnsignedInt:i] forKey:@"Index"];
        }
      }
    }
  }
}

/* The runnable tests of an item: the test itself, a group's tests, or all of them for nil. */
- (NSMutableArray *)runnableIn:(id)item {
  NSMutableArray *tests = [NSMutableArray array];
  NSEnumerator *g = [groups objectEnumerator];
  NSDictionary *group;
  while ((group = [g nextObject]) != nil) {
    if (item != nil && [self isGroup:item] && item != group) continue;
    NSEnumerator *t = [[group objectForKey:@"Tests"] objectEnumerator];
    NSDictionary *test;
    while ((test = [t nextObject]) != nil) {
      if ([self isRunnable:test] && (item == nil || [self isGroup:item] || item == test)) [tests addObject:test];
    }
  }
  return tests;
}

- (NSDictionary *)entryNamed:(NSString *)name {
  NSEnumerator *t = [[self runnableIn:nil] objectEnumerator];
  NSDictionary *test;
  while ((test = [t nextObject]) != nil) {
    if ([[test objectForKey:@"Name"] isEqualToString:name]) return test;
  }
  return nil;
}

- (NSMutableDictionary *)entryForIndex:(uint32_t)index {
  NSEnumerator *t = [[self runnableIn:nil] objectEnumerator];
  NSMutableDictionary *test;
  while ((test = [t nextObject]) != nil) {
    if ([[test objectForKey:@"Index"] unsignedIntValue] == index) return test;
  }
  return nil;
}

- (NSString *)directoryForName:(NSString *)name {
  return [supportPath stringByAppendingPathComponent:name];
}

- (void)makeDirectory:(NSString *)path {
  NSFileManager *files = [NSFileManager defaultManager];
  BOOL isDirectory = NO;
  if (![files fileExistsAtPath:path isDirectory:&isDirectory]) {
    [self makeDirectory:[path stringByDeletingLastPathComponent]];
    [files createDirectoryAtPath:path attributes:nil];
  }
}

/* The saved runs of a test, newest first; each record gets _Directory and _Base. */
- (NSMutableArray *)savedRunsOf:(NSString *)name {
  NSMutableArray *runs = [NSMutableArray array];
  NSString *directory = [self directoryForName:name];
  NSArray *names = [[[NSFileManager defaultManager] directoryContentsAtPath:directory]
      sortedArrayUsingSelector:@selector(compare:)];
  NSEnumerator *n = [names reverseObjectEnumerator];
  NSString *file;
  while ((file = [n nextObject]) != nil) {
    if (![[file pathExtension] isEqualToString:@"plist"]) continue;
    NSMutableDictionary *record = [NSMutableDictionary dictionaryWithContentsOfFile:
        [directory stringByAppendingPathComponent:file]];
    if (record == nil) continue;
    [record setObject:directory forKey:@"_Directory"];
    [record setObject:[file stringByDeletingPathExtension] forKey:@"_Base"];
    [runs addObject:record];
  }
  return runs;
}

- (void)loadLastResults {
  NSEnumerator *t = [[self runnableIn:nil] objectEnumerator];
  NSMutableDictionary *test;
  while ((test = [t nextObject]) != nil) {
    NSArray *runs = [self savedRunsOf:[test objectForKey:@"Name"]];
    if ([runs count] == 0) continue;
    NSDictionary *last = [runs objectAtIndex:0];
    [test setObject:[last objectForKey:@"Result"] forKey:@"LastResult"];
    [test setObject:[last objectForKey:@"Date"] forKey:@"LastDate"];
  }
}

- (NSString *)md5OfFile:(NSString *)path {
  NSData *data = [NSData dataWithContentsOfFile:path];
  if (data == nil) {
    return @"not installed";
  }
  unsigned char digest[MD5_DIGEST_LENGTH];
  MD5([data bytes], [data length], digest);
  NSMutableString *text = [NSMutableString string];
  for (int i = 0; i < MD5_DIGEST_LENGTH; i++) [text appendFormat:@"%02x", digest[i]];
  return text;
}

/* ---- Window ---- */

- (void)buildMenu {
  NSMenu *menuBar = [[[NSMenu alloc] initWithTitle:@""] autorelease];
  NSMenu *appMenu = [[[NSMenu alloc] initWithTitle:@"XenosTestBench"] autorelease];
  [appMenu addItemWithTitle:@"About XenosTestBench" action:@selector(orderFrontStandardAboutPanel:) keyEquivalent:@""];
  [appMenu addItem:[NSMenuItem separatorItem]];
  [appMenu addItemWithTitle:@"Hide XenosTestBench" action:@selector(hide:) keyEquivalent:@"h"];
  [appMenu addItemWithTitle:@"Quit XenosTestBench" action:@selector(terminate:) keyEquivalent:@"q"];
  NSMenuItem *appItem = [[[NSMenuItem alloc] initWithTitle:@"" action:NULL keyEquivalent:@""] autorelease];
  [appItem setSubmenu:appMenu];
  [menuBar addItem:appItem];
  NSMenu *editMenu = [[[NSMenu alloc] initWithTitle:@"Edit"] autorelease];
  [editMenu addItemWithTitle:@"Copy" action:@selector(copy:) keyEquivalent:@"c"];
  [editMenu addItemWithTitle:@"Paste" action:@selector(paste:) keyEquivalent:@"v"];
  [editMenu addItemWithTitle:@"Select All" action:@selector(selectAll:) keyEquivalent:@"a"];
  NSMenuItem *editItem = [[[NSMenuItem alloc] initWithTitle:@"Edit" action:NULL keyEquivalent:@""] autorelease];
  [editItem setSubmenu:editMenu];
  [menuBar addItem:editItem];
  NSMenu *testMenu = [[[NSMenu alloc] initWithTitle:@"Test"] autorelease];
  [[testMenu addItemWithTitle:@"Run" action:@selector(run:) keyEquivalent:@"r"] setTarget:self];
  [[testMenu addItemWithTitle:@"Run All" action:@selector(runAll:) keyEquivalent:@"R"] setTarget:self];
  NSMenuItem *testItem = [[[NSMenuItem alloc] initWithTitle:@"Test" action:NULL keyEquivalent:@""] autorelease];
  [testItem setSubmenu:testMenu];
  [menuBar addItem:testItem];
  [NSApp setMainMenu:menuBar];
  [NSApp performSelector:@selector(setAppleMenu:) withObject:appMenu];
}

- (NSTableColumn *)column:(NSString *)identifier title:(NSString *)title width:(float)width {
  NSTableColumn *column = [[[NSTableColumn alloc] initWithIdentifier:identifier] autorelease];
  [[column headerCell] setStringValue:title];
  [column setWidth:width];
  [column setEditable:NO];
  return column;
}

- (NSScrollView *)scrollViewWithFrame:(NSRect)frame {
  NSScrollView *scroll = [[[NSScrollView alloc] initWithFrame:frame] autorelease];
  [scroll setHasVerticalScroller:YES];
  [scroll setBorderType:NSBezelBorder];
  [scroll setAutoresizingMask:NSViewWidthSizable | NSViewHeightSizable];
  return scroll;
}

- (void)buildWindow {
  NSFont *small = [NSFont systemFontOfSize:11], *bold = [NSFont boldSystemFontOfSize:12];
  window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 1120, 700)
      styleMask:NSTitledWindowMask | NSClosableWindowMask | NSMiniaturizableWindowMask
      backing:NSBackingStoreBuffered defer:NO];
  [window setTitle:@"XenosTestBench"];
  [window setReleasedWhenClosed:NO];         /* the hover timer and the views outlive the closing */
  [window setDelegate:self];
  [window center];
  NSView *content = [window contentView];

  /* Library on the left. */
  NSScrollView *libraryScroll = [self scrollViewWithFrame:NSMakeRect(12, 52, 270, 636)];
  library = [[NSOutlineView alloc] initWithFrame:[[libraryScroll contentView] bounds]];
  NSTableColumn *titleColumn = [self column:@"title" title:@"Test" width:140];
  [library addTableColumn:titleColumn];
  [library addTableColumn:[self column:@"result" title:@"Last result" width:104]];
  [library setOutlineTableColumn:titleColumn];
  [library setDataSource:self];
  [library setDelegate:self];
  [library setAllowsEmptySelection:YES];
  [libraryScroll setDocumentView:library];
  [content addSubview:libraryScroll];

  /* Pictures in the middle. */
  pictureLabel = label(NSMakeRect(294, 668, 416, 18), @"GPU picture", bold);
  [content addSubview:pictureLabel];
  pictureView = [[[XTBPixelView alloc] initWithFrame:NSMakeRect(294, 250, 416, 416) mode:kXTBPixelImage] autorelease];
  [content addSubview:pictureView];
  hoverField = label(NSMakeRect(294, 228, 416, 18), @"Point at a pixel to see its value.", small);
  [content addSubview:hoverField];
  referenceLabel = label(NSMakeRect(294, 208, 250, 18), @"Reference", bold);
  differenceLabel = label(NSMakeRect(550, 208, 160, 18), @"Difference", bold);
  [content addSubview:referenceLabel];
  [content addSubview:differenceLabel];
  referenceView = [[[XTBPixelView alloc] initWithFrame:NSMakeRect(294, 48, 160, 160) mode:kXTBPixelReference] autorelease];
  differenceView = [[[XTBPixelView alloc] initWithFrame:NSMakeRect(550, 48, 160, 160) mode:kXTBPixelDifference] autorelease];
  [content addSubview:referenceView];
  [content addSubview:differenceView];

  /* Right: the verdict, the Explanation and History tabs, the details. */
  verdictField = label(NSMakeRect(722, 656, 386, 32), @"", [NSFont boldSystemFontOfSize:22]);
  [content addSubview:verdictField];
  tabs = [[[NSTabView alloc] initWithFrame:NSMakeRect(714, 222, 402, 438)] autorelease];
  [tabs setFont:small];
  NSRect inside = [tabs contentRect];
  inside.origin = NSZeroPoint;

  NSTabViewItem *explanationItem = [[[NSTabViewItem alloc] initWithIdentifier:@"explanation"] autorelease];
  [explanationItem setLabel:@"Explanation"];
  NSScrollView *textScroll = [self scrollViewWithFrame:inside];
  explanationView = [[NSTextView alloc] initWithFrame:[[textScroll contentView] bounds]];
  [explanationView setEditable:NO];
  [explanationView setTextContainerInset:NSMakeSize(6, 6)];
  [explanationView setAutoresizingMask:NSViewWidthSizable];
  [textScroll setDocumentView:explanationView];
  [explanationItem setView:textScroll];
  [tabs addTabViewItem:explanationItem];

  NSTabViewItem *historyItem = [[[NSTabViewItem alloc] initWithIdentifier:@"history"] autorelease];
  [historyItem setLabel:@"History"];
  NSScrollView *historyScroll = [self scrollViewWithFrame:inside];
  historyTable = [[NSTableView alloc] initWithFrame:[[historyScroll contentView] bounds]];
  [historyTable addTableColumn:[self column:@"date" title:@"Date" width:92]];
  [historyTable addTableColumn:[self column:@"seed" title:@"Seed" width:34]];
  [historyTable addTableColumn:[self column:@"result" title:@"Result" width:44]];
  [historyTable addTableColumn:[self column:@"wrong" title:@"Wrong" width:40]];
  [historyTable addTableColumn:[self column:@"xenos" title:@"XenosGPU" width:58]];
  [historyTable addTableColumn:[self column:@"app" title:@"App" width:66]];
  [historyTable setAllowsMultipleSelection:YES];
  [historyTable setAllowsEmptySelection:YES];
  [historyTable setDataSource:self];
  [historyTable setDelegate:self];
  [historyScroll setDocumentView:historyTable];
  [historyItem setView:historyScroll];
  [tabs addTabViewItem:historyItem];
  [content addSubview:tabs];

  detailsField = label(NSMakeRect(722, 46, 386, 172), @"", [NSFont userFixedPitchFontOfSize:10]);
  [detailsField setSelectable:YES];
  [content addSubview:detailsField];

  /* Buttons along the bottom. */
  runButton = button(NSMakeRect(8, 8, 96, 32), @"Run", self, @selector(run:));
  runAllButton = button(NSMakeRect(104, 8, 96, 32), @"Run all", self, @selector(runAll:));
  repeatButton = [[[NSButton alloc] initWithFrame:NSMakeRect(210, 14, 80, 20)] autorelease];
  [repeatButton setButtonType:NSSwitchButton];
  [repeatButton setTitle:@"Repeat"];
  [repeatButton setTarget:self];
  [repeatButton setAction:@selector(toggleRepeat:)];
  [content addSubview:runButton];
  [content addSubview:runAllButton];
  [content addSubview:repeatButton];
  [content addSubview:label(NSMakeRect(294, 16, 36, 18), @"Seed", small)];
  seedField = [[[NSTextField alloc] initWithFrame:NSMakeRect(330, 14, 70, 22)] autorelease];
  [seedField setIntValue:[[NSUserDefaults standardUserDefaults] integerForKey:@"XTBSeed"]];
  [content addSubview:seedField];
  statusField = label(NSMakeRect(412, 16, 696, 18), @"", small);
  [content addSubview:statusField];
}

- (void)setStatus:(NSString *)text {
  [statusField setStringValue:text];
}

/* ---- Explanation ---- */

- (void)append:(NSString *)text font:(NSFont *)font color:(NSColor *)color to:(NSMutableAttributedString *)story {
  NSMutableDictionary *attributes = [NSMutableDictionary dictionaryWithObject:font forKey:NSFontAttributeName];
  if (color != nil) [attributes setObject:color forKey:NSForegroundColorAttributeName];
  [story appendAttributedString:[[[NSAttributedString alloc] initWithString:text attributes:attributes] autorelease]];
}

- (void)append:(NSString *)text font:(NSFont *)font to:(NSMutableAttributedString *)story {
  [self append:text font:font color:nil to:story];
}

- (void)section:(NSString *)heading text:(NSString *)text to:(NSMutableAttributedString *)story {
  if (text == nil) return;
  [self append:[heading stringByAppendingString:@"\n"] font:[NSFont boldSystemFontOfSize:12] to:story];
  [self append:[text stringByAppendingString:@"\n\n"] font:[NSFont systemFontOfSize:12] to:story];
}

- (void)setExplanation:(NSAttributedString *)story {
  [[explanationView textStorage] setAttributedString:story];
  [explanationView scrollRangeToVisible:NSMakeRange(0, 0)];
}

- (void)showExplanation:(NSDictionary *)item {
  NSMutableAttributedString *story = [[[NSMutableAttributedString alloc] init] autorelease];
  if (item == nil) {
    [self append:@"XenosTestBench\n\n" font:[NSFont boldSystemFontOfSize:16] to:story];
    [self append:@"Every 2D and 3D test of the Xbox 360 GPU driver, with what it checks and why it matters. "
                 @"Pick a test on the left and press Run. The tests in grey arrive in later steps of the plan.\n\n"
                 @"The History tab lists a test's saved runs. Select one to see its picture again, or select "
                 @"two (hold the Command key) to compare them pixel by pixel."
            font:[NSFont systemFontOfSize:12] to:story];
  } else if ([self isGroup:item]) {
    [self append:[NSString stringWithFormat:@"%@\n\n", [item objectForKey:@"Group"]]
            font:[NSFont boldSystemFontOfSize:16] to:story];
    [self append:[NSString stringWithFormat:@"%@\n\n", [item objectForKey:@"About"]]
            font:[NSFont systemFontOfSize:12] to:story];
    unsigned runnable = [[self runnableIn:item] count], total = [[item objectForKey:@"Tests"] count];
    [self append:[NSString stringWithFormat:@"%u of %u tests can run today. Run with this group selected runs them "
                                            @"one after the other; Repeat runs them back to back.", runnable, total]
            font:[NSFont systemFontOfSize:12] to:story];
  } else {
    [self append:[NSString stringWithFormat:@"%@\n", [item objectForKey:@"Title"]] font:[NSFont boldSystemFontOfSize:16]
              to:story];
    [self append:[NSString stringWithFormat:@"%@\n\n", [item objectForKey:@"Checks"]]
            font:[NSFont systemFontOfSize:11] to:story];
    if (![self isRunnable:item] && [item objectForKey:@"WaitsFor"] != nil) {          /* C-07: the task it waits for */
      [self section:[NSString stringWithFormat:@"Waiting for %@", [item objectForKey:@"WaitsForTask"]]
               text:[item objectForKey:@"WaitsFor"] to:story];
    } else if (![self isRunnable:item]) {
      [self section:@"Not yet runnable"
               text:[NSString stringWithFormat:@"This test is one of ChatGPT's earlier GPU milestones. It moves into "
                                               @"the bench in plan step %@.", [item objectForKey:@"Step"]] to:story];
    }
    [self section:@"What the GPU does" text:[item objectForKey:@"What"] to:story];
    [self section:@"Why a driver needs it" text:[item objectForKey:@"Why"] to:story];
    [self section:@"What a failure looks like" text:[item objectForKey:@"Failure"] to:story];
    [self section:@"Seed" text:[item objectForKey:@"Seed"] to:story];
    [self section:@"Source" text:[NSString stringWithFormat:@"%@ (ChatGPT's test it follows); plan step %@.",
                                     [item objectForKey:@"Source"], [item objectForKey:@"Step"]] to:story];
  }
  [self setExplanation:story];
}

/* ---- Showing a run ---- */

- (void)resetPictureLabels {
  comparing = NO;
  [referenceLabel setStringValue:@"Reference"];
  [differenceLabel setStringValue:@"Difference"];
}

/* caption: the picture label; md5 and commit: the driver and app the run was made with. */
- (void)showRun:(const XTBRun *)run caption:(NSString *)caption xenos:(NSString *)md5 app:(NSString *)commit {
  [self resetPictureLabels];
  shown = *run;
  hasShown = YES;
  [pictureLabel setStringValue:caption];
  if (run->result == kXTBPass || run->result == kXTBFail) {
    [pictureView setPixels:run->report.image mask:NULL];
    [referenceView setPixels:run->report.reference mask:NULL];
    [differenceView setPixels:run->report.image mask:run->report.mask];
  } else {
    [pictureView clearWithText:run->result == kXTBRefused ? @"refused by the address check" : @"no picture"];
    [referenceView clearWithText:@""];
    [differenceView clearWithText:@""];
    hasShown = NO;
  }
  if (run->result == kXTBPass) {
    [verdictField setStringValue:isDriverTest(run->index)
        ? @"PASS: every check right"
        : [NSString stringWithFormat:@"PASS: %u of %u pixels right", run->report.pixels, run->report.pixels]];
    [verdictField setTextColor:passColor()];
  } else {
    [verdictField setStringValue:run->result == kXTBFail
        ? [NSString stringWithFormat:@"FAIL: %u wrong", run->report.mismatches]
        : [NSString stringWithUTF8String:resultName(run->result)]];
    [verdictField setTextColor:failColor()];
  }
  NSMutableString *details = [NSMutableString string];
  [details appendFormat:@"test        %s (%s)\n", testName(run->index), testSource(run->index)];
  [details appendFormat:@"seed        %u\n", run->seed];
  if (run->result == kXTBPass || run->result == kXTBFail) {
    [details appendFormat:@"fence       %u\n", run->fence];
    if (isDriverTest(run->index)) {
      [details appendFormat:@"submitted   %u batches (refused ones included)\n", run->report.submissions];
    } else {
      [details appendFormat:@"commands    %u words (%u bytes)\n", run->words, run->words * 4];
    }
    [details appendFormat:@"time        %.0f us\n", run->microseconds];
    if (!isDriverTest(run->index)) {
      [details appendFormat:@"pixels      %u checked, %u wrong\n", run->report.pixels, run->report.mismatches];
    }
    [details appendFormat:@"hash        %08x\n", run->report.hash];
    if (run->report.mismatches != 0 && !isDriverTest(run->index)) {
      [details appendFormat:@"first wrong (%u,%u) 0x%08x, expected 0x%08x\n", run->report.firstX, run->report.firstY,
                            run->report.observed, run->report.expected];
    }
    if (run->report.summary[0] != 0) {
      NSArray *checks = [[NSString stringWithUTF8String:run->report.summary] componentsSeparatedByString:@"; "];
      for (unsigned i = 0; i < [checks count]; i++) {
        [details appendFormat:@"%@ %@\n", i == 0 ? @"checks     " : @"           ", [checks objectAtIndex:i]];
      }
    }
  } else if (run->result == kXTBRefused) {
    [details appendFormat:@"refused     reason %u (%s), packet at word %u, detail 0x%08x\n", run->reason,
                          reasonName(run->reason), run->word, run->detail];
  } else {
    [details appendFormat:@"error       %s\n", run->error];
  }
  [details appendFormat:@"XenosGPU    %@, app %@\n", shortMD5(md5), commit];
  [details appendFormat:@"tex. cache  %s\n", run->cacheInvalidate ? "invalidated before each batch"
                                                                 : "NOT invalidated (XTBTextureCacheInvalidate NO)"];
  [detailsField setStringValue:details];
}

- (void)showCurrentRun:(const XTBRun *)run {
  [self showRun:run caption:[NSString stringWithFormat:@"GPU picture: %s, seed %u", testTitle(run->index), run->seed]
          xenos:xenosMD5 app:appCommit];
}

- (void)clearPictures {
  hasShown = NO;
  [self resetPictureLabels];
  [pictureLabel setStringValue:@"GPU picture"];
  [pictureView clearWithText:@"not run yet"];
  [referenceView clearWithText:@""];
  [differenceView clearWithText:@""];
  [verdictField setStringValue:@""];
  [detailsField setStringValue:@""];
}

- (void)hover:(NSTimer *)timer {
  NSPoint point = [window mouseLocationOutsideOfEventStream];
  int x = -1, y = -1;
  BOOL inside = hasShown && ([pictureView pixelAtWindowPoint:point x:&x y:&y] ||
                             [referenceView pixelAtWindowPoint:point x:&x y:&y] ||
                             [differenceView pixelAtWindowPoint:point x:&x y:&y]);
  if (!inside) {
    x = y = -1;
  } else {
    int i = y * 32 + x;
    if (comparing) {
      [hoverField setStringValue:[NSString stringWithFormat:@"Pixel (%d, %d): newer 0x%08x, older 0x%08x, %s", x, y,
                                    shown.report.image[i], shown.report.reference[i],
                                    shown.report.mask[i] == XENOS_PIXEL_WRONG ? "different" : "same"]];
    } else {
      const char *verdict = shown.report.mask[i] == XENOS_PIXEL_WRONG ? "wrong"
                          : shown.report.mask[i] == XENOS_PIXEL_EITHER ? "within what the test allows" : "right";
      [hoverField setStringValue:[NSString stringWithFormat:@"Pixel (%d, %d): GPU 0x%08x, reference 0x%08x, %s", x, y,
                                    shown.report.image[i], shown.report.reference[i], verdict]];
    }
  }
  [pictureView setHoverX:x y:y];
  [referenceView setHoverX:x y:y];
  [differenceView setHoverX:x y:y];
}

/* ---- Running ---- */

- (void)runTest:(uint32_t)index seed:(uint32_t)seed into:(XTBRun *)run {
  memset(run, 0, sizeof *run);
  run->index = index;
  run->seed = seed;
  run->result = kXTBError;
  run->cacheInvalidate = xenos_texture_cache_invalidate;
  if (!clientOpen) {
    snprintf(run->error, sizeof run->error, "XenosGPU is not loaded");
    return;
  }
  if (isDriverTest(index)) {
    double t0 = now();
    int ok = xenos_driver_tests[index - xenos_test_count].run(&client, seed, &run->report);
    run->microseconds = (now() - t0) * 1e6;
    run->fence = run->report.fence;
    run->result = ok ? kXTBPass : kXTBFail;
    return;
  }
  const XenosTest *test = &xenos_tests[index];
  XenosBuffer buffer;
  kern_return_t kr = xenos_alloc(&client, XENOS_TEST_MEMORY, &buffer);
  if (kr != KERN_SUCCESS) {
    snprintf(run->error, sizeof run->error, "allocate: 0x%08x", kr);
    return;
  }
  XenosTestMemory memory = { buffer.gpu, buffer.cpu };
  XenosCmd cmd;
  xenos_test_prepare(&memory);
  xenos_cmd_init(&cmd, (uint32_t *)(buffer.cpu + XENOS_TEST_COMMANDS / 4), XENOS_TEST_COMMAND_WORDS);
  run->words = test->build(&memory, seed, &cmd);
  uint32_t completed = 0, elapsed = 0;
  double t0 = now();
  kr = run->words ? xenos_submit(&client, &buffer, XENOS_TEST_COMMANDS, run->words, &run->fence, &run->reason,
                                 &run->word) : KERN_FAILURE;
  if (run->words == 0) {
    snprintf(run->error, sizeof run->error, "command buffer overflow");
  } else if (kr != KERN_SUCCESS) {
    if (kr == kIOReturnBadArgument) xenos_last_refusal(&client, &run->reason, &run->word, &run->detail);
    run->result = run->reason != 0 ? kXTBRefused : kXTBError;
    snprintf(run->error, sizeof run->error, kr == kIOReturnNotResponding
             ? "submit: 0x%08x, the GPU stopped after a hang; reboot to use it again" : "submit: 0x%08x", kr);
  } else if ((kr = xenos_wait(&client, run->fence, 2000, &completed, &elapsed)) != KERN_SUCCESS) {
    snprintf(run->error, sizeof run->error, "wait for fence %u: 0x%08x (completed %u)", run->fence, kr, completed);
  } else {
    run->microseconds = (now() - t0) * 1e6;
    run->result = (test->verify)(&memory, seed, &run->report) ? kXTBPass : kXTBFail;
  }
  xenos_free(&client, &buffer);   /* a refused free (still in flight) is cleaned up when the app quits */
}

- (void)log:(NSString *)line {
  NSString *path = [supportPath stringByAppendingPathComponent:@"bench.log"];
  if (![[NSFileManager defaultManager] fileExistsAtPath:path]) {
    [[NSData data] writeToFile:path atomically:NO];
  }
  NSFileHandle *log = [NSFileHandle fileHandleForWritingAtPath:path];
  NSString *stamped = [NSString stringWithFormat:@"%@ %@\n",
      [[NSCalendarDate calendarDate] descriptionWithCalendarFormat:@"%Y-%m-%d %H:%M:%S"], line];
  [log seekToEndOfFile];
  [log writeData:[stamped dataUsingEncoding:NSUTF8StringEncoding]];
  [log closeFile];
  printf("%s", [stamped UTF8String]);
  fflush(stdout);
}

- (void)logRun:(const XTBRun *)run {
  if (isDriverTest(run->index) && (run->result == kXTBPass || run->result == kXTBFail)) {
    [self log:[NSString stringWithFormat:@"%-10s %s seed %u fence %u, %u batches, %.0f us: %s", testName(run->index),
                                         resultName(run->result), run->seed, run->fence, run->report.submissions,
                                         run->microseconds, run->report.summary]];
  } else if (run->result == kXTBPass || run->result == kXTBFail) {
    [self log:[NSString stringWithFormat:@"%-10s %s seed %u fence %u, %u words, %.0f us, %u pixels, %u mismatches, "
                                         @"hash %08x", testName(run->index), resultName(run->result), run->seed,
                                         run->fence, run->words, run->microseconds, run->report.pixels,
                                         run->report.mismatches, run->report.hash]];
  } else {
    [self log:[NSString stringWithFormat:@"%-10s %s seed %u: %s (reason %u %s, word %u, detail 0x%08x)",
                                         testName(run->index), resultName(run->result), run->seed, run->error,
                                         run->reason, reasonName(run->reason), run->word, run->detail]];
  }
}

- (NSData *)pngOf:(const uint32_t *)image {
  NSBitmapImageRep *rep = [[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:32 pixelsHigh:32
      bitsPerSample:8 samplesPerPixel:3 hasAlpha:NO isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace
      bytesPerRow:96 bitsPerPixel:24] autorelease];
  unsigned char *data = [rep bitmapData];
  for (int i = 0; i < 1024; i++) {
    data[3 * i] = (image[i] >> 16) & 0xff;
    data[3 * i + 1] = (image[i] >> 8) & 0xff;
    data[3 * i + 2] = image[i] & 0xff;
  }
  return [rep representationUsingType:NSPNGFileType properties:nil];
}

/* A saved 32 x 32 PNG as opaque ARGB words; NO if it cannot be read. */
- (BOOL)loadPNG:(NSString *)path into:(uint32_t *)pixels {
  NSData *data = [NSData dataWithContentsOfFile:path];
  NSBitmapImageRep *rep = data != nil ? [NSBitmapImageRep imageRepWithData:data] : nil;
  if (rep == nil || [rep pixelsWide] != 32 || [rep pixelsHigh] != 32 || [rep bitsPerSample] != 8 || [rep isPlanar] ||
      [rep samplesPerPixel] < 3) {
    return NO;
  }
  unsigned char *bytes = [rep bitmapData];
  int samples = [rep samplesPerPixel], row = [rep bytesPerRow];
  for (int y = 0; y < 32; y++) {
    for (int x = 0; x < 32; x++) {
      unsigned char *p = bytes + y * row + x * samples;
      pixels[y * 32 + x] = 0xff000000U | (p[0] << 16) | (p[1] << 8) | p[2];
    }
  }
  return YES;
}

/* Saves the run as <test>/<date>_seed<n>.png, -reference.png and .plist. */
- (void)saveRun:(const XTBRun *)run {
  NSString *name = [NSString stringWithUTF8String:testName(run->index)];
  NSString *directory = [self directoryForName:name];
  [self makeDirectory:directory];
  NSCalendarDate *date = [NSCalendarDate calendarDate];
  NSString *base = [NSString stringWithFormat:@"%@_seed%u",
      [date descriptionWithCalendarFormat:@"%Y-%m-%d_%H-%M-%S-%F"], run->seed];
  NSMutableDictionary *record = [NSMutableDictionary dictionary];
  [record setObject:name forKey:@"Test"];
  [record setObject:[NSString stringWithUTF8String:testTitle(run->index)] forKey:@"Title"];
  [record setObject:date forKey:@"Date"];
  [record setObject:[NSNumber numberWithUnsignedInt:run->seed] forKey:@"Seed"];
  [record setObject:[NSString stringWithUTF8String:resultName(run->result)] forKey:@"Result"];
  [record setObject:[NSNumber numberWithUnsignedInt:run->fence] forKey:@"Fence"];
  [record setObject:[NSNumber numberWithUnsignedInt:run->words] forKey:@"Words"];
  [record setObject:[NSNumber numberWithDouble:run->microseconds] forKey:@"Microseconds"];
  [record setObject:xenosMD5 forKey:@"XenosGPU"];
  [record setObject:appCommit forKey:@"App"];
  [record setObject:[NSNumber numberWithBool:run->cacheInvalidate != 0] forKey:@"TextureCacheInvalidate"];
  if (run->result == kXTBPass || run->result == kXTBFail) {
    [record setObject:[NSNumber numberWithUnsignedInt:run->report.pixels] forKey:@"Pixels"];
    [record setObject:[NSNumber numberWithUnsignedInt:run->report.mismatches] forKey:@"Mismatches"];
    [record setObject:[NSString stringWithFormat:@"%08x", run->report.hash] forKey:@"Hash"];
    [record setObject:[NSData dataWithBytes:run->report.mask length:sizeof run->report.mask] forKey:@"Mask"];
    if (isDriverTest(run->index)) {
      [record setObject:[NSNumber numberWithUnsignedInt:run->report.submissions] forKey:@"Submissions"];
      [record setObject:[NSString stringWithUTF8String:run->report.summary] forKey:@"Summary"];
    } else if (run->report.mismatches != 0) {
      [record setObject:[NSString stringWithFormat:@"(%u,%u) 0x%08x, expected 0x%08x", run->report.firstX,
                            run->report.firstY, run->report.observed, run->report.expected] forKey:@"FirstMismatch"];
    }
    [[self pngOf:run->report.image] writeToFile:[directory stringByAppendingPathComponent:
        [base stringByAppendingString:@".png"]] atomically:YES];
    [[self pngOf:run->report.reference] writeToFile:[directory stringByAppendingPathComponent:
        [base stringByAppendingString:@"-reference.png"]] atomically:YES];
    [record setObject:[base stringByAppendingString:@".png"] forKey:@"Picture"];
    [record setObject:[base stringByAppendingString:@"-reference.png"] forKey:@"Reference"];
  } else {
    [record setObject:[NSString stringWithUTF8String:run->error] forKey:@"Error"];
    [record setObject:[NSString stringWithFormat:@"%u %s, word %u, detail 0x%08x", run->reason,
                          reasonName(run->reason), run->word, run->detail] forKey:@"Refusal"];
  }
  [record writeToFile:[directory stringByAppendingPathComponent:[base stringByAppendingString:@".plist"]]
           atomically:YES];
}

- (id)selectedItem {
  int row = [library selectedRow];
  return row >= 0 ? [library itemAtRow:row] : nil;
}

/* ---- History ---- */

- (void)loadHistoryFor:(id)item {
  [history removeAllObjects];
  if (item != nil && ![self isGroup:item] && [self isRunnable:item]) {
    [history addObjectsFromArray:[self savedRunsOf:[item objectForKey:@"Name"]]];
  }
  [historyTable deselectAll:nil];
  [historyTable reloadData];
}

/* A saved run as an XTBRun. The mask is the saved one; records without one (part 1) compare the picture
   with its reference. */
- (BOOL)run:(XTBRun *)run fromRecord:(NSDictionary *)record {
  memset(run, 0, sizeof *run);
  NSNumber *index = [[self entryNamed:[record objectForKey:@"Test"]] objectForKey:@"Index"];
  if (index == nil) return NO;
  run->index = [index unsignedIntValue];
  run->seed = [[record objectForKey:@"Seed"] unsignedIntValue];
  run->result = resultFromName([record objectForKey:@"Result"]);
  run->fence = [[record objectForKey:@"Fence"] unsignedIntValue];
  run->words = [[record objectForKey:@"Words"] unsignedIntValue];
  run->microseconds = [[record objectForKey:@"Microseconds"] doubleValue];
  run->cacheInvalidate = [record objectForKey:@"TextureCacheInvalidate"] == nil ||
                         [[record objectForKey:@"TextureCacheInvalidate"] boolValue];
  run->report.pixels = [[record objectForKey:@"Pixels"] unsignedIntValue];
  run->report.mismatches = [[record objectForKey:@"Mismatches"] unsignedIntValue];
  run->report.submissions = [[record objectForKey:@"Submissions"] unsignedIntValue];
  NSString *hash = [record objectForKey:@"Hash"];
  run->report.hash = hash != nil ? (uint32_t)strtoul([hash UTF8String], NULL, 16) : 0;
  NSString *first = [record objectForKey:@"FirstMismatch"];
  if (first != nil) {
    sscanf([first UTF8String], "(%u,%u) 0x%x, expected 0x%x", &run->report.firstX, &run->report.firstY,
           &run->report.observed, &run->report.expected);
  }
  NSString *summary = [record objectForKey:@"Summary"];
  if (summary != nil) strlcpy(run->report.summary, [summary UTF8String], sizeof run->report.summary);
  NSString *error = [record objectForKey:@"Error"];
  if (error != nil) strlcpy(run->error, [error UTF8String], sizeof run->error);
  NSString *directory = [record objectForKey:@"_Directory"];
  if ([record objectForKey:@"Picture"] == nil) return YES;
  if (![self loadPNG:[directory stringByAppendingPathComponent:[record objectForKey:@"Picture"]] into:run->report.image] ||
      ![self loadPNG:[directory stringByAppendingPathComponent:[record objectForKey:@"Reference"]]
                into:run->report.reference]) {
    run->result = kXTBError;
    strlcpy(run->error, "saved picture missing or unreadable", sizeof run->error);
    return YES;
  }
  NSData *mask = [record objectForKey:@"Mask"];
  if (mask != nil && [mask length] == sizeof run->report.mask) {
    memcpy(run->report.mask, [mask bytes], sizeof run->report.mask);
  } else {
    for (int i = 0; i < 1024; i++) {
      run->report.mask[i] = run->report.image[i] != run->report.reference[i] ? XENOS_PIXEL_WRONG : XENOS_PIXEL_OK;
    }
  }
  return YES;
}

- (void)showSavedRun:(NSDictionary *)record {
  XTBRun run;
  if (![self run:&run fromRecord:record]) return;
  NSString *md5 = [record objectForKey:@"XenosGPU"], *commit = [record objectForKey:@"App"];
  [self showRun:&run
        caption:[NSString stringWithFormat:@"Saved run %@: %s, seed %u", runDate([record objectForKey:@"Date"]),
                                           testTitle(run.index), run.seed]
          xenos:md5 != nil ? md5 : @"?" app:commit != nil ? commit : @"?"];
}

/* Two saved runs: the newer large, the older in the reference slot, the pixels that differ in red. */
- (void)compareRecord:(NSDictionary *)newer with:(NSDictionary *)older {
  static XTBRun a, b;
  if (![self run:&a fromRecord:newer] || ![self run:&b fromRecord:older]) return;
  if ([newer objectForKey:@"Picture"] == nil || [older objectForKey:@"Picture"] == nil ||
      a.result == kXTBError || b.result == kXTBError) {
    [self setStatus:@"Only runs with a saved picture can be compared."];
    return;
  }
  unsigned differing = 0;
  for (int i = 0; i < 1024; i++) {
    a.report.reference[i] = b.report.image[i];
    a.report.mask[i] = a.report.image[i] != b.report.image[i] ? XENOS_PIXEL_WRONG : XENOS_PIXEL_OK;
    differing += a.report.image[i] != b.report.image[i];
  }
  shown = a;
  hasShown = YES;
  comparing = YES;
  [pictureLabel setStringValue:[NSString stringWithFormat:@"Newer run %@, seed %u",
                                   runDate([newer objectForKey:@"Date"]), a.seed]];
  [referenceLabel setStringValue:[NSString stringWithFormat:@"Older run %@, seed %u",
                                     runDate([older objectForKey:@"Date"]), b.seed]];
  [differenceLabel setStringValue:@"Pixels that differ"];
  [pictureView setPixels:a.report.image mask:NULL];
  [referenceView setPixels:a.report.reference mask:NULL];
  [differenceView setPixels:a.report.image mask:a.report.mask];
  [verdictField setStringValue:[NSString stringWithFormat:@"%u of 1024 pixels differ", differing]];
  [verdictField setTextColor:[NSColor controlTextColor]];
  [detailsField setStringValue:[NSString stringWithFormat:
      @"comparing   two saved runs of %s\n"
      @"newer       %@, seed %u, %@\n            XenosGPU %@, app %@\n"
      @"older       %@, seed %u, %@\n            XenosGPU %@, app %@\n"
      @"differ      %u pixels (red)\n",
      testName(a.index),
      runDate([newer objectForKey:@"Date"]), a.seed, [newer objectForKey:@"Result"],
      shortMD5([newer objectForKey:@"XenosGPU"]), [newer objectForKey:@"App"],
      runDate([older objectForKey:@"Date"]), b.seed, [older objectForKey:@"Result"],
      shortMD5([older objectForKey:@"XenosGPU"]), [older objectForKey:@"App"], differing]];
  [self log:[NSString stringWithFormat:@"compare %s %@ with %@: %u pixels differ", testName(a.index),
                                       [newer objectForKey:@"_Base"], [older objectForKey:@"_Base"], differing]];
}

/* Records a finished run in the library; saves and logs it when asked (Repeat saves only failures). */
- (void)recordRun:(const XTBRun *)run save:(BOOL)save {
  if (save) {
    [self logRun:run];
    [self saveRun:run];
  }
  NSMutableDictionary *entry = [self entryForIndex:run->index];
  [entry setObject:[NSString stringWithUTF8String:resultName(run->result)] forKey:@"LastResult"];
  [entry setObject:[NSDate date] forKey:@"LastDate"];
  [entry setObject:[NSData dataWithBytes:run length:sizeof *run] forKey:@"LastRun"];
  [library reloadItem:entry];
  if (save && [self selectedItem] == entry) [self loadHistoryFor:entry];
}

- (void)selectEntry:(NSDictionary *)entry {
  NSEnumerator *g = [groups objectEnumerator];
  NSDictionary *group;
  while ((group = [g nextObject]) != nil) {
    if ([[group objectForKey:@"Tests"] indexOfObjectIdenticalTo:entry] != NSNotFound) [library expandItem:group];
  }
  int row = [library rowForItem:entry];
  if (row >= 0) {
    [library selectRow:row byExtendingSelection:NO];
    [library scrollRowToVisible:row];
  }
}

- (uint32_t)seed {
  int seed = [seedField intValue];
  return seed < 0 ? 0 : (uint32_t)seed;
}

- (void)updateButtons {
  BOOL busy = runTimer != nil || repeatTimer != nil;
  id item = [self selectedItem];
  BOOL canRun = clientOpen && item != nil && [[self runnableIn:item] count] != 0;
  [runButton setEnabled:!busy && canRun];
  [runAllButton setEnabled:!busy && clientOpen];
  [repeatButton setEnabled:clientOpen && (repeatTimer != nil || (!busy && canRun))];
}

/* ---- Run, Run all, group runs: one test after the other, each picture on screen for a moment ---- */

- (void)finishAutomatic {
  if (quitWhenDone) {
    [self log:@"automatic run done, quitting"];
    [NSApp terminate:self];
  }
}

- (void)showRunSummary {
  NSMutableAttributedString *story = [[[NSMutableAttributedString alloc] init] autorelease];
  [self append:[NSString stringWithFormat:@"%@\n", runTitle] font:[NSFont boldSystemFontOfSize:16] to:story];
  [self append:[NSString stringWithFormat:@"%@: %u of %u passed\n\n",
                    [[NSCalendarDate calendarDate] descriptionWithCalendarFormat:@"%d.%m.%Y %H:%M"], runPassed, runCount]
          font:[NSFont boldSystemFontOfSize:12] color:runPassed == runCount ? passColor() : failColor() to:story];
  for (unsigned i = 0; i < [runSummary count]; i++) {
    NSString *line = [runSummary objectAtIndex:i];
    [self append:[line stringByAppendingString:@"\n"] font:[NSFont userFixedPitchFontOfSize:11]
           color:[line hasPrefix:@"PASS"] ? passColor() : failColor() to:story];
  }
  [self append:@"\nEvery run is saved. Select a test and open its History tab to see a run again."
          font:[NSFont systemFontOfSize:11] to:story];
  [self setExplanation:story];
  [tabs selectTabViewItemWithIdentifier:@"explanation"];
}

/* Runs the next queued test; the last step shows the summary. */
- (void)runStep:(NSTimer *)timer {
  if ([runQueue count] == 0) {
    [runTimer invalidate];
    runTimer = nil;
    NSString *text = [NSString stringWithFormat:@"%@: %u of %u passed", runTitle, runPassed, runCount];
    [self setStatus:text];
    [self log:text];
    if (runCount > 1) [self showRunSummary];
    [self updateButtons];
    [self finishAutomatic];
    return;
  }
  NSDictionary *entry = [[[runQueue objectAtIndex:0] retain] autorelease];
  [runQueue removeObjectAtIndex:0];
  if (runTimer != nil) [self selectEntry:entry];
  XTBRun run;
  [self runTest:[[entry objectForKey:@"Index"] unsignedIntValue] seed:[self seed] into:&run];
  [self recordRun:&run save:YES];
  [self showCurrentRun:&run];
  runCount++;
  runPassed += run.result == kXTBPass;
  [runSummary addObject:[NSString stringWithFormat:@"%-7s %@ (seed %u)", resultName(run.result),
                                                  [entry objectForKey:@"Title"], run.seed]];
  [self setStatus:[NSString stringWithFormat:@"%@: %u of %u passed so far", runTitle, runPassed, runCount]];
}

- (void)runEntries:(NSArray *)entries title:(NSString *)title {
  [runQueue removeAllObjects];
  [runQueue addObjectsFromArray:entries];
  [runSummary removeAllObjects];
  [runTitle release];
  runTitle = [title copy];
  runPassed = runCount = 0;
  if ([entries count] == 1) {
    [self runStep:nil];        /* one test: at once */
    [self runStep:nil];        /* and its result line */
    return;
  }
  runTimer = [NSTimer scheduledTimerWithTimeInterval:0.7 target:self selector:@selector(runStep:)
                                            userInfo:nil repeats:YES];
  [self updateButtons];
}

- (void)run:(id)sender {
  id item = [self selectedItem];
  if (item == nil || runTimer != nil || repeatTimer != nil) return;
  NSArray *entries = [self runnableIn:item];
  if ([entries count] == 0) return;
  [self runEntries:entries title:[self isGroup:item] ? [NSString stringWithFormat:@"Run %@", [item objectForKey:@"Group"]]
                                                     : [item objectForKey:@"Title"]];
}

- (void)runAll:(id)sender {
  if (runTimer == nil && repeatTimer == nil) [self runEntries:[self runnableIn:nil] title:@"Run all"];
}

/* ---- Repeat: the selected test, or a group's tests back to back, 10 times a second ---- */

- (void)stopRepeat:(NSString *)why {
  [repeatTimer invalidate];
  repeatTimer = nil;
  [repeatButton setState:NSOffState];
  [repeatTests release];
  repeatTests = nil;
  double seconds = repeatStarted != nil ? -[repeatStarted timeIntervalSinceNow] : 0;
  NSString *text = [NSString stringWithFormat:@"Repeat %@: %u rounds, %u runs in %.1f s", why, repeatRounds,
                                              repeatRuns, seconds];
  [self setStatus:text];
  [self log:text];
  [repeatStarted release];
  repeatStarted = nil;
  [self updateButtons];
}

- (void)repeatStep:(NSTimer *)timer {
  uint32_t seed = [self seed] + 1;
  [seedField setIntValue:seed];
  XTBRun run;
  for (unsigned i = 0; i < [repeatTests count]; i++) {
    NSDictionary *entry = [repeatTests objectAtIndex:i];
    [self runTest:[[entry objectForKey:@"Index"] unsignedIntValue] seed:seed into:&run];
    repeatRuns++;
    if (run.result != kXTBPass) {
      [self recordRun:&run save:YES];
      [self selectEntry:entry];
      [self showCurrentRun:&run];
      [self stopRepeat:[NSString stringWithFormat:@"stopped at a failure (%s, seed %u)", testName(run.index), seed]];
      [self finishAutomatic];
      return;
    }
  }
  repeatRounds++;
  [self recordRun:&run save:NO];
  [self showCurrentRun:&run];
  double seconds = -[repeatStarted timeIntervalSinceNow];
  [self setStatus:[NSString stringWithFormat:@"Repeat: %u rounds, %u runs, all passed, %.0f s", repeatRounds,
                                             repeatRuns, seconds]];
  if (repeatLimit > 0 && seconds >= repeatLimit) {
    [self stopRepeat:@"finished"];
    [self finishAutomatic];
  }
}

- (void)startRepeatWith:(id)item {
  NSArray *tests = [self runnableIn:item];
  if ([tests count] == 0) {
    [repeatButton setState:NSOffState];
    [self setStatus:@"Nothing to repeat: select a test that can run, or a group."];
    return;
  }
  repeatTests = [tests retain];
  repeatRounds = repeatRuns = 0;
  repeatStarted = [[NSDate date] retain];
  [repeatButton setState:NSOnState];
  [self log:[NSString stringWithFormat:@"repeat %@ (%u tests), texture cache invalidate %s",
                                       [item objectForKey:[self isGroup:item] ? @"Group" : @"Name"],
                                       [tests count], xenos_texture_cache_invalidate ? "on" : "OFF"]];
  repeatTimer = [NSTimer scheduledTimerWithTimeInterval:0.1 target:self selector:@selector(repeatStep:)
                                               userInfo:nil repeats:YES];
  [self updateButtons];
}

- (void)toggleRepeat:(id)sender {
  if (repeatTimer != nil) {
    [self stopRepeat:@"stopped"];
    return;
  }
  id item = [self selectedItem];
  repeatLimit = 0;
  if (item == nil || runTimer != nil) {
    [repeatButton setState:NSOffState];
    return;
  }
  [self startRepeatWith:item];
}

/* ---- Outline view (library) ---- */

- (int)outlineView:(NSOutlineView *)view numberOfChildrenOfItem:(id)item {
  return item == nil ? [groups count] : [[item objectForKey:@"Tests"] count];
}

- (id)outlineView:(NSOutlineView *)view child:(int)index ofItem:(id)item {
  return item == nil ? [groups objectAtIndex:index] : [[item objectForKey:@"Tests"] objectAtIndex:index];
}

- (BOOL)outlineView:(NSOutlineView *)view isItemExpandable:(id)item {
  return [self isGroup:item];
}

- (id)outlineView:(NSOutlineView *)view objectValueForTableColumn:(NSTableColumn *)column byItem:(id)item {
  BOOL title = [[column identifier] isEqualToString:@"title"];
  if ([self isGroup:item]) {
    return title ? [item objectForKey:@"Group"] : @"";
  }
  if (title) {
    return [item objectForKey:@"Title"];
  }
  if (![self isRunnable:item] && [item objectForKey:@"WaitsForTask"] != nil) {
    return [NSString stringWithFormat:@"waits for %@", [item objectForKey:@"WaitsForTask"]];
  }
  if (![self isRunnable:item]) {
    return [NSString stringWithFormat:@"step %@", [item objectForKey:@"Step"]];
  }
  NSString *result = [item objectForKey:@"LastResult"];
  if (result == nil) {
    return @"not run";
  }
  NSCalendarDate *date = [[item objectForKey:@"LastDate"] dateWithCalendarFormat:nil timeZone:nil];
  BOOL today = [[date descriptionWithCalendarFormat:@"%Y-%m-%d"] isEqualToString:
      [[NSCalendarDate calendarDate] descriptionWithCalendarFormat:@"%Y-%m-%d"]];
  return [NSString stringWithFormat:@"%@ %@", result,
      [date descriptionWithCalendarFormat:today ? @"%H:%M" : @"%d.%m."]];
}

- (BOOL)rowIsHighlighted:(NSTableView *)view row:(int)row {
  return [view isRowSelected:row] && [[view window] firstResponder] == view && [[view window] isKeyWindow];
}

- (void)outlineView:(NSOutlineView *)view willDisplayCell:(id)cell forTableColumn:(NSTableColumn *)column
               item:(id)item {
  BOOL group = [self isGroup:item];
  [cell setFont:group ? [NSFont boldSystemFontOfSize:11] : [NSFont systemFontOfSize:11]];
  NSColor *color = [NSColor controlTextColor];
  if ([self rowIsHighlighted:view row:[view rowForItem:item]]) {
    color = [NSColor alternateSelectedControlTextColor];   /* readable on the blue selection */
  } else if (!group && ![self isRunnable:item]) {
    color = [NSColor disabledControlTextColor];
  } else if (!group && [[column identifier] isEqualToString:@"result"]) {
    NSString *result = [item objectForKey:@"LastResult"];
    if ([result isEqualToString:@"PASS"]) color = passColor();
    else if (result != nil) color = failColor();
  }
  [cell setTextColor:color];
}

- (void)outlineViewSelectionDidChange:(NSNotification *)notification {
  id item = [self selectedItem];
  if (runTimer == nil) [self showExplanation:item];
  [self loadHistoryFor:item];
  if (repeatTimer == nil && runTimer == nil) {
    NSData *last = item != nil && ![self isGroup:item] ? [item objectForKey:@"LastRun"] : nil;
    if (last != nil) {
      [self showCurrentRun:(const XTBRun *)[last bytes]];
    } else if (item != nil && ![self isGroup:item] && [self isRunnable:item] && [history count] != 0) {
      [self showSavedRun:[history objectAtIndex:0]];
    } else {
      [self clearPictures];
      if (item != nil && ![self isGroup:item] && ![self isRunnable:item]) {
        [pictureView clearWithText:[item objectForKey:@"WaitsForTask"] != nil
                                       ? [NSString stringWithFormat:@"waits for %@", [item objectForKey:@"WaitsForTask"]]
                                       : [NSString stringWithFormat:@"arrives in step %@", [item objectForKey:@"Step"]]];
      }
    }
  }
  [self updateButtons];
}

/* ---- Table view (history) ---- */

- (int)numberOfRowsInTableView:(NSTableView *)view {
  return view == historyTable ? (int)[history count] : 0;
}

- (id)tableView:(NSTableView *)view objectValueForTableColumn:(NSTableColumn *)column row:(int)row {
  if (view != historyTable || row < 0 || row >= (int)[history count]) return @"";
  NSDictionary *record = [history objectAtIndex:row];
  NSString *identifier = [column identifier];
  if ([identifier isEqualToString:@"date"]) return runDate([record objectForKey:@"Date"]);
  if ([identifier isEqualToString:@"seed"]) return [record objectForKey:@"Seed"];
  if ([identifier isEqualToString:@"result"]) return [record objectForKey:@"Result"];
  if ([identifier isEqualToString:@"wrong"]) {
    id wrong = [record objectForKey:@"Mismatches"];
    return wrong != nil ? wrong : @"";
  }
  if ([identifier isEqualToString:@"xenos"]) return shortMD5([record objectForKey:@"XenosGPU"]);
  if ([identifier isEqualToString:@"app"]) return [record objectForKey:@"App"];
  return @"";
}

- (void)tableView:(NSTableView *)view willDisplayCell:(id)cell forTableColumn:(NSTableColumn *)column row:(int)row {
  if (view != historyTable || row < 0 || row >= (int)[history count]) return;
  [cell setFont:[NSFont systemFontOfSize:10]];
  NSColor *color = [NSColor controlTextColor];
  if ([self rowIsHighlighted:view row:row]) {
    color = [NSColor alternateSelectedControlTextColor];
  } else if ([[column identifier] isEqualToString:@"result"]) {
    color = [[[history objectAtIndex:row] objectForKey:@"Result"] isEqualToString:@"PASS"] ? passColor() : failColor();
  }
  [cell setTextColor:color];
}

- (void)tableViewSelectionDidChange:(NSNotification *)notification {
  if ([notification object] != historyTable || runTimer != nil || repeatTimer != nil) return;
  NSIndexSet *rows = [historyTable selectedRowIndexes];
  if ([rows count] == 1) {
    [self showSavedRun:[history objectAtIndex:[rows firstIndex]]];
  } else if ([rows count] == 2) {
    /* Newest first: the upper row is the newer run. */
    [self compareRecord:[history objectAtIndex:[rows firstIndex]] with:[history objectAtIndex:[rows lastIndex]]];
  } else if ([rows count] > 2) {
    [self setStatus:@"Select one run to see it, or two to compare them."];
  }
}

/* ---- Automation over SSH ---- */

/* Selects history rows of a test by their file names (for checking the history and comparison views). */
- (void)selectHistoryOf:(NSString *)name rows:(NSArray *)bases {
  NSDictionary *entry = [self entryNamed:name];
  if (entry == nil) return;
  [self selectEntry:entry];
  [tabs selectTabViewItemWithIdentifier:@"history"];
  NSMutableIndexSet *rows = [NSMutableIndexSet indexSet];
  for (unsigned i = 0; i < [history count]; i++) {
    if ([bases containsObject:[[history objectAtIndex:i] objectForKey:@"_Base"]]) [rows addIndex:i];
  }
  [historyTable selectRowIndexes:rows byExtendingSelection:NO];
  [self log:[NSString stringWithFormat:@"history %@: %u runs listed, %u selected", name, [history count], [rows count]]];
}

/* ---- Start ---- */

- (void)start {
  NSUserDefaults *defaults = [NSUserDefaults standardUserDefaults];
  [defaults registerDefaults:[NSDictionary dictionaryWithObjectsAndKeys:
      [NSNumber numberWithBool:YES], @"XTBTextureCacheInvalidate",
      [NSNumber numberWithInt:1], @"XTBSeed",
      [NSNumber numberWithFloat:60], @"XTBAutoRepeatSeconds", nil]];
  xenos_texture_cache_invalidate = [defaults boolForKey:@"XTBTextureCacheInvalidate"] ? 1 : 0;
  supportPath = [[[NSHomeDirectory() stringByAppendingPathComponent:@"Library/Application Support"]
      stringByAppendingPathComponent:@"XenosTestBench"] retain];
  [self makeDirectory:supportPath];
  xenosMD5 = [[self md5OfFile:kXenosGPUBinary] retain];
  appCommit = [[NSString stringWithUTF8String:XTB_COMMIT] retain];
  runQueue = [[NSMutableArray alloc] init];
  runSummary = [[NSMutableArray alloc] init];
  history = [[NSMutableArray alloc] init];

  [self loadLibrary];
  [self loadLastResults];
  [self buildMenu];
  [self buildWindow];
  [library reloadData];
  for (unsigned i = 0; i < [groups count]; i++) {
    if ([[self runnableIn:[groups objectAtIndex:i]] count] != 0) [library expandItem:[groups objectAtIndex:i]];
  }
  [self showExplanation:nil];
  [self clearPictures];

  kern_return_t kr = xenos_open(&client);
  clientOpen = kr == KERN_SUCCESS;
  NSString *opened = clientOpen
      ? [NSString stringWithFormat:@"Connected to XenosGPU (%@).", shortMD5(xenosMD5)]
      : [NSString stringWithFormat:@"XenosGPU is not loaded (0x%08x): tests cannot run; saved runs can be viewed.", kr];
  uint32_t lost = 0, frames = 0, completed = 0;
  if (clientOpen && xenos_status(&client, &lost, &frames, &completed) == KERN_SUCCESS && lost) {
    opened = @"The GPU stopped after a hang (XenosGPU uses the CPU refresh): tests cannot run until the next boot; "
             @"saved runs can be viewed.";
  }
  if (!xenos_texture_cache_invalidate) {
    opened = [opened stringByAppendingString:@" Texture cache invalidate is OFF (XTBTextureCacheInvalidate NO)."];
  }
  [self setStatus:opened];
  [self log:[NSString stringWithFormat:@"start, app %@, XenosGPU %@, %@", appCommit, xenosMD5, opened]];
  [self updateButtons];
  [window makeKeyAndOrderFront:nil];
  [NSApp activateIgnoringOtherApps:YES];
  hoverTimer = [NSTimer scheduledTimerWithTimeInterval:0.05 target:self selector:@selector(hover:) userInfo:nil
                                               repeats:YES];

  /* Automatic runs: XTBAutoRun (all, a group or a test), XTBAutoRepeat, XTBAutoHistory "test base [base]". */
  quitWhenDone = [defaults boolForKey:@"XTBQuitWhenDone"];
  NSString *autoRun = [defaults stringForKey:@"XTBAutoRun"];
  NSString *autoRepeat = [defaults stringForKey:@"XTBAutoRepeat"];
  NSString *autoHistory = [defaults stringForKey:@"XTBAutoHistory"];
  if (autoHistory != nil) {
    NSArray *words = [autoHistory componentsSeparatedByString:@" "];
    if ([words count] >= 2) {
      [self selectHistoryOf:[words objectAtIndex:0]
                       rows:[words subarrayWithRange:NSMakeRange(1, [words count] - 1)]];
    }
    return;
  }
  NSString *wanted = autoRun != nil ? autoRun : autoRepeat;
  if (clientOpen && wanted != nil) {
    id target = nil;
    for (unsigned i = 0; target == nil && i < [groups count]; i++) {
      NSDictionary *group = [groups objectAtIndex:i];
      if ([wanted isEqualToString:[group objectForKey:@"Group"]]) target = group;
      NSEnumerator *t = [[group objectForKey:@"Tests"] objectEnumerator];
      NSDictionary *test;
      while (target == nil && (test = [t nextObject]) != nil) {
        if ([wanted isEqualToString:[test objectForKey:@"Name"]]) target = test;
      }
    }
    if (autoRun != nil && [autoRun isEqualToString:@"all"]) {
      [self runAll:nil];
    } else if (target == nil) {
      [self log:[NSString stringWithFormat:@"automatic run %@: no such test or group", wanted]];
      [self finishAutomatic];
    } else {
      [self selectEntry:target];
      if (autoRun != nil) {
        [self run:nil];
      } else {
        repeatLimit = [defaults floatForKey:@"XTBAutoRepeatSeconds"];   /* doubleForKey: is 10.5 */
        [self startRepeatWith:target];
      }
    }
  } else if (!clientOpen && wanted != nil) {
    [self finishAutomatic];
  }
}

/* Nothing may run after the window is closed: the timers use its views, and a run would go on on the GPU. */
- (void)stopTimers {
  [hoverTimer invalidate];
  hoverTimer = nil;
  if (repeatTimer != nil) [self stopRepeat:@"stopped (closed)"];
  if (runTimer != nil) {
    [runTimer invalidate];
    runTimer = nil;
    [runQueue removeAllObjects];
    [self log:[NSString stringWithFormat:@"%@: closed after %u of %u passed", runTitle, runPassed, runCount]];
  }
}

- (void)windowWillClose:(NSNotification *)notification {
  [self stopTimers];
}

- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)application {
  return YES;
}

- (void)applicationWillTerminate:(NSNotification *)notification {
  [self stopTimers];
  if (clientOpen) xenos_close(&client);
}

@end
