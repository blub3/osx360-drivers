/*
 * XTBController.m
 * XenosTestBench: see XTBController.h.
 *
 * Defaults (com.osx360.XenosTestBench), for automated runs over SSH with `defaults write` and `open`:
 *   XTBAutoRun <test name|all>        run once at launch, one test after the other
 *   XTBAutoRepeat <test or group>     start Repeat at launch
 *   XTBAutoRepeatSeconds <n>          stop Repeat after n seconds (default 60)
 *   XTBQuitWhenDone YES               quit when the automatic run is over
 *   XTBTextureCacheInvalidate NO      leave out the texture cache invalidate (shows step 1.4's stale cache)
 *   XTBSeed <n>                       the first seed (default 1)
 * Every run is logged to ~/Library/Application Support/XenosTestBench/bench.log.
 */

#import "XTBController.h"
#import "XTBPixelView.h"
#include "XenosGPUProtocol.h"
#include <openssl/md5.h>
#include <sys/time.h>

#ifndef XTB_COMMIT
#define XTB_COMMIT "unknown"
#endif

static NSString *const kXenosGPUBinary = @"/Library/OSX360Dev/XenosGPU.kext/Contents/MacOS/XenosGPU";

static const char *kReasons[] = {
  "ok", "truncated", "packet type", "opcode", "register", "register value", "constant range",
  "resolve target", "resolve bounds", "vertex fetch", "texture fetch", "shader", "draw", "packet form", "empty"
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
      for (uint32_t i = 0; name != nil && i < xenos_test_count; i++) {
        if ([name isEqualToString:[NSString stringWithUTF8String:xenos_tests[i].name]]) {
          [test setObject:[NSNumber numberWithUnsignedInt:i] forKey:@"Index"];
        }
      }
    }
  }
}

- (NSString *)directoryForTest:(NSDictionary *)test {
  return [supportPath stringByAppendingPathComponent:[test objectForKey:@"Name"]];
}

- (void)makeDirectory:(NSString *)path {
  NSFileManager *files = [NSFileManager defaultManager];
  BOOL isDirectory = NO;
  if (![files fileExistsAtPath:path isDirectory:&isDirectory]) {
    [self makeDirectory:[path stringByDeletingLastPathComponent]];
    [files createDirectoryAtPath:path attributes:nil];
  }
}

/* The last saved result of each runnable test, from its plists. */
- (void)loadLastResults {
  NSEnumerator *g = [groups objectEnumerator];
  NSDictionary *group;
  while ((group = [g nextObject]) != nil) {
    NSEnumerator *t = [[group objectForKey:@"Tests"] objectEnumerator];
    NSMutableDictionary *test;
    while ((test = [t nextObject]) != nil) {
      if (![self isRunnable:test]) continue;
      NSString *directory = [self directoryForTest:test];
      NSArray *names = [[[NSFileManager defaultManager] directoryContentsAtPath:directory]
          sortedArrayUsingSelector:@selector(compare:)];
      NSEnumerator *n = [names reverseObjectEnumerator];
      NSString *name;
      while ((name = [n nextObject]) != nil) {
        if (![[name pathExtension] isEqualToString:@"plist"]) continue;
        NSDictionary *saved = [NSDictionary dictionaryWithContentsOfFile:[directory stringByAppendingPathComponent:name]];
        if (saved == nil) continue;
        [test setObject:[saved objectForKey:@"Result"] forKey:@"LastResult"];
        [test setObject:[saved objectForKey:@"Date"] forKey:@"LastDate"];
        break;
      }
    }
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

- (void)buildWindow {
  NSFont *small = [NSFont systemFontOfSize:11], *bold = [NSFont boldSystemFontOfSize:12];
  window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 1120, 700)
      styleMask:NSTitledWindowMask | NSClosableWindowMask | NSMiniaturizableWindowMask
      backing:NSBackingStoreBuffered defer:NO];
  [window setTitle:@"XenosTestBench"];
  [window center];
  NSView *content = [window contentView];

  /* Library on the left. */
  NSScrollView *libraryScroll = [[[NSScrollView alloc] initWithFrame:NSMakeRect(12, 52, 270, 636)] autorelease];
  [libraryScroll setHasVerticalScroller:YES];
  [libraryScroll setBorderType:NSBezelBorder];
  library = [[NSOutlineView alloc] initWithFrame:[[libraryScroll contentView] bounds]];
  NSTableColumn *titleColumn = [[[NSTableColumn alloc] initWithIdentifier:@"title"] autorelease];
  [[titleColumn headerCell] setStringValue:@"Test"];
  [titleColumn setWidth:140];
  NSTableColumn *resultColumn = [[[NSTableColumn alloc] initWithIdentifier:@"result"] autorelease];
  [[resultColumn headerCell] setStringValue:@"Last result"];
  [resultColumn setWidth:104];
  [library addTableColumn:titleColumn];
  [library addTableColumn:resultColumn];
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
  [content addSubview:label(NSMakeRect(294, 208, 160, 18), @"Reference", bold)];
  [content addSubview:label(NSMakeRect(550, 208, 160, 18), @"Difference", bold)];
  referenceView = [[[XTBPixelView alloc] initWithFrame:NSMakeRect(294, 48, 160, 160) mode:kXTBPixelReference] autorelease];
  differenceView = [[[XTBPixelView alloc] initWithFrame:NSMakeRect(550, 48, 160, 160) mode:kXTBPixelDifference] autorelease];
  [content addSubview:referenceView];
  [content addSubview:differenceView];

  /* Explanation and details on the right. */
  verdictField = label(NSMakeRect(722, 656, 386, 32), @"", [NSFont boldSystemFontOfSize:22]);
  [content addSubview:verdictField];
  NSScrollView *textScroll = [[[NSScrollView alloc] initWithFrame:NSMakeRect(722, 230, 386, 420)] autorelease];
  [textScroll setHasVerticalScroller:YES];
  [textScroll setBorderType:NSBezelBorder];
  explanationView = [[NSTextView alloc] initWithFrame:[[textScroll contentView] bounds]];
  [explanationView setEditable:NO];
  [explanationView setTextContainerInset:NSMakeSize(6, 6)];
  [explanationView setAutoresizingMask:NSViewWidthSizable];
  [textScroll setDocumentView:explanationView];
  [content addSubview:textScroll];
  detailsField = label(NSMakeRect(722, 52, 386, 172), @"", [NSFont userFixedPitchFontOfSize:10]);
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

- (void)append:(NSString *)text font:(NSFont *)font to:(NSMutableAttributedString *)story {
  NSDictionary *attributes = [NSDictionary dictionaryWithObject:font forKey:NSFontAttributeName];
  [story appendAttributedString:[[[NSAttributedString alloc] initWithString:text attributes:attributes] autorelease]];
}

- (void)section:(NSString *)heading text:(NSString *)text to:(NSMutableAttributedString *)story {
  if (text == nil) return;
  [self append:[heading stringByAppendingString:@"\n"] font:[NSFont boldSystemFontOfSize:12] to:story];
  [self append:[text stringByAppendingString:@"\n\n"] font:[NSFont systemFontOfSize:12] to:story];
}

- (void)showExplanation:(NSDictionary *)item {
  NSMutableAttributedString *story = [[[NSMutableAttributedString alloc] init] autorelease];
  if (item == nil) {
    [self append:@"XenosTestBench\n\n" font:[NSFont boldSystemFontOfSize:16] to:story];
    [self append:@"Every 2D and 3D test of the Xbox 360 GPU driver, with what it checks and why it matters. "
                 @"Pick a test on the left and press Run. The tests in grey arrive in later steps of the plan."
            font:[NSFont systemFontOfSize:12] to:story];
  } else if ([self isGroup:item]) {
    [self append:[NSString stringWithFormat:@"%@\n\n", [item objectForKey:@"Group"]]
            font:[NSFont boldSystemFontOfSize:16] to:story];
    [self append:[NSString stringWithFormat:@"%@\n\n", [item objectForKey:@"About"]]
            font:[NSFont systemFontOfSize:12] to:story];
    unsigned runnable = 0, total = [[item objectForKey:@"Tests"] count];
    for (unsigned i = 0; i < total; i++) runnable += [self isRunnable:[[item objectForKey:@"Tests"] objectAtIndex:i]];
    [self append:[NSString stringWithFormat:@"%u of %u tests can run today. Repeat with this group selected runs "
                                            @"its tests back to back.", runnable, total]
            font:[NSFont systemFontOfSize:12] to:story];
  } else {
    [self append:[NSString stringWithFormat:@"%@\n", [item objectForKey:@"Title"]] font:[NSFont boldSystemFontOfSize:16] to:story];
    [self append:[NSString stringWithFormat:@"%@\n\n", [item objectForKey:@"Checks"]]
            font:[NSFont systemFontOfSize:11] to:story];
    if (![self isRunnable:item]) {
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
  [[explanationView textStorage] setAttributedString:story];
  [explanationView scrollRangeToVisible:NSMakeRange(0, 0)];
}

/* ---- Showing a run ---- */

- (void)showRun:(const XTBRun *)run {
  shown = *run;
  hasShown = YES;
  const XenosTest *test = &xenos_tests[run->index];
  [pictureLabel setStringValue:[NSString stringWithFormat:@"GPU picture: %s, seed %u", test->title, run->seed]];
  if (run->result == kXTBPass || run->result == kXTBFail) {
    [pictureView setPixels:run->report.image mask:NULL];
    [referenceView setPixels:run->report.reference mask:NULL];
    [differenceView setPixels:run->report.image mask:run->report.mask];
  } else {
    [pictureView clearWithText:run->result == kXTBRefused ? @"refused by the address check" : @"no picture"];
    [referenceView clearWithText:@""];
    [differenceView clearWithText:@""];
  }
  NSString *verdict;
  NSColor *color;
  if (run->result == kXTBPass) {
    verdict = [NSString stringWithFormat:@"PASS: %u of %u pixels right", run->report.pixels, run->report.pixels];
    color = [NSColor colorWithDeviceRed:0.1f green:0.55f blue:0.15f alpha:1];
  } else if (run->result == kXTBFail) {
    verdict = [NSString stringWithFormat:@"FAIL: %u wrong", run->report.mismatches];
    color = [NSColor colorWithDeviceRed:0.8f green:0.1f blue:0.1f alpha:1];
  } else {
    verdict = [NSString stringWithUTF8String:resultName(run->result)];
    color = [NSColor colorWithDeviceRed:0.8f green:0.1f blue:0.1f alpha:1];
  }
  [verdictField setStringValue:verdict];
  [verdictField setTextColor:color];
  NSMutableString *details = [NSMutableString string];
  [details appendFormat:@"test        %s (%s)\n", test->name, test->source];
  [details appendFormat:@"seed        %u\n", run->seed];
  if (run->result == kXTBPass || run->result == kXTBFail) {
    [details appendFormat:@"fence       %u\n", run->fence];
    [details appendFormat:@"commands    %u words (%u bytes)\n", run->words, run->words * 4];
    [details appendFormat:@"time        %.0f us, submit to fence\n", run->microseconds];
    [details appendFormat:@"pixels      %u checked, %u wrong\n", run->report.pixels, run->report.mismatches];
    [details appendFormat:@"hash        %08x\n", run->report.hash];
    if (run->report.mismatches != 0) {
      [details appendFormat:@"first wrong (%u,%u) 0x%08x, expected 0x%08x\n", run->report.firstX, run->report.firstY,
                            run->report.observed, run->report.expected];
    }
  } else if (run->result == kXTBRefused) {
    [details appendFormat:@"refused     reason %u (%s), packet at word %u, detail 0x%08x\n", run->reason,
                          reasonName(run->reason), run->word, run->detail];
  } else {
    [details appendFormat:@"error       %s\n", run->error];
  }
  [details appendFormat:@"XenosGPU    %@\n", [xenosMD5 length] > 8 ? [xenosMD5 substringToIndex:8] : xenosMD5];
  [details appendFormat:@"tex. cache  %s\n", xenos_texture_cache_invalidate ? "invalidated before each batch"
                                                                           : "NOT invalidated (XTBTextureCacheInvalidate NO)"];
  [detailsField setStringValue:details];
}

- (void)clearPictures {
  hasShown = NO;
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
    const char *verdict = shown.report.mask[i] == XENOS_PIXEL_WRONG ? "wrong"
                        : shown.report.mask[i] == XENOS_PIXEL_EITHER ? "edge, either colour allowed" : "right";
    [hoverField setStringValue:[NSString stringWithFormat:@"Pixel (%d, %d): GPU 0x%08x, reference 0x%08x, %s", x, y,
                                  shown.report.image[i], shown.report.reference[i], verdict]];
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
  if (!clientOpen) {
    snprintf(run->error, sizeof run->error, "XenosGPU is not loaded");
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
    xenos_last_refusal(&client, &run->reason, &run->word, &run->detail);
    run->result = run->reason != 0 ? kXTBRefused : kXTBError;
    snprintf(run->error, sizeof run->error, "submit: 0x%08x", kr);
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
  const XenosTest *test = &xenos_tests[run->index];
  if (run->result == kXTBPass || run->result == kXTBFail) {
    [self log:[NSString stringWithFormat:@"%-10s %s seed %u fence %u, %u words, %.0f us, %u pixels, %u mismatches, "
                                         @"hash %08x", test->name, resultName(run->result), run->seed, run->fence,
                                         run->words, run->microseconds, run->report.pixels, run->report.mismatches,
                                         run->report.hash]];
  } else {
    [self log:[NSString stringWithFormat:@"%-10s %s seed %u: %s (reason %u %s, word %u, detail 0x%08x)", test->name,
                                         resultName(run->result), run->seed, run->error, run->reason,
                                         reasonName(run->reason), run->word, run->detail]];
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

/* Saves the run as <test>/<date>_seed<n>.png, -reference.png and .plist. */
- (void)saveRun:(const XTBRun *)run {
  const XenosTest *test = &xenos_tests[run->index];
  NSString *name = [NSString stringWithUTF8String:test->name];
  NSString *directory = [supportPath stringByAppendingPathComponent:name];
  [self makeDirectory:directory];
  NSCalendarDate *date = [NSCalendarDate calendarDate];
  NSString *base = [NSString stringWithFormat:@"%@_seed%u",
      [date descriptionWithCalendarFormat:@"%Y-%m-%d_%H-%M-%S-%F"], run->seed];
  NSMutableDictionary *record = [NSMutableDictionary dictionary];
  [record setObject:name forKey:@"Test"];
  [record setObject:[NSString stringWithUTF8String:test->title] forKey:@"Title"];
  [record setObject:date forKey:@"Date"];
  [record setObject:[NSNumber numberWithUnsignedInt:run->seed] forKey:@"Seed"];
  [record setObject:[NSString stringWithUTF8String:resultName(run->result)] forKey:@"Result"];
  [record setObject:[NSNumber numberWithUnsignedInt:run->fence] forKey:@"Fence"];
  [record setObject:[NSNumber numberWithUnsignedInt:run->words] forKey:@"Words"];
  [record setObject:[NSNumber numberWithDouble:run->microseconds] forKey:@"Microseconds"];
  [record setObject:xenosMD5 forKey:@"XenosGPU"];
  [record setObject:appCommit forKey:@"App"];
  [record setObject:[NSNumber numberWithBool:xenos_texture_cache_invalidate != 0] forKey:@"TextureCacheInvalidate"];
  if (run->result == kXTBPass || run->result == kXTBFail) {
    [record setObject:[NSNumber numberWithUnsignedInt:run->report.pixels] forKey:@"Pixels"];
    [record setObject:[NSNumber numberWithUnsignedInt:run->report.mismatches] forKey:@"Mismatches"];
    [record setObject:[NSString stringWithFormat:@"%08x", run->report.hash] forKey:@"Hash"];
    if (run->report.mismatches != 0) {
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

- (NSMutableDictionary *)entryForIndex:(uint32_t)index {
  NSEnumerator *g = [groups objectEnumerator];
  NSDictionary *group;
  while ((group = [g nextObject]) != nil) {
    NSEnumerator *t = [[group objectForKey:@"Tests"] objectEnumerator];
    NSMutableDictionary *test;
    while ((test = [t nextObject]) != nil) {
      if ([[test objectForKey:@"Index"] unsignedIntValue] == index && [self isRunnable:test]) return test;
    }
  }
  return nil;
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

- (id)selectedItem {
  int row = [library selectedRow];
  return row >= 0 ? [library itemAtRow:row] : nil;
}

- (uint32_t)seed {
  int seed = [seedField intValue];
  return seed < 0 ? 0 : (uint32_t)seed;
}

- (void)updateButtons {
  BOOL busy = runAllTimer != nil || repeatTimer != nil;
  id item = [self selectedItem];
  BOOL canRun = clientOpen && item != nil && ![self isGroup:item] && [self isRunnable:item];
  [runButton setEnabled:!busy && canRun];
  [runAllButton setEnabled:!busy && clientOpen];
  [repeatButton setEnabled:clientOpen && (repeatTimer != nil || (!busy && item != nil))];
}

- (void)run:(id)sender {
  id item = [self selectedItem];
  if (item == nil || [self isGroup:item] || ![self isRunnable:item] || runAllTimer != nil || repeatTimer != nil) {
    return;
  }
  XTBRun run;
  [self runTest:[[item objectForKey:@"Index"] unsignedIntValue] seed:[self seed] into:&run];
  [self recordRun:&run save:YES];
  [self showRun:&run];
  [self setStatus:[NSString stringWithFormat:@"%s: %s", xenos_tests[run.index].title, resultName(run.result)]];
}

/* ---- Run all: one test after the other, each picture on screen for a moment ---- */

- (void)finishAutomatic {
  if (quitWhenDone) {
    [self log:@"automatic run done, quitting"];
    [NSApp terminate:self];
  }
}

- (void)runAllStep:(NSTimer *)timer {
  if ([runAllQueue count] == 0) {
    [runAllTimer invalidate];
    runAllTimer = nil;
    [self setStatus:[NSString stringWithFormat:@"Run all: %u of %u passed", runAllPassed, runAllCount]];
    [self log:[NSString stringWithFormat:@"run all: %u of %u passed", runAllPassed, runAllCount]];
    [self updateButtons];
    [self finishAutomatic];
    return;
  }
  NSDictionary *entry = [runAllQueue objectAtIndex:0];
  [[entry retain] autorelease];
  [runAllQueue removeObjectAtIndex:0];
  [self selectEntry:entry];
  XTBRun run;
  [self runTest:[[entry objectForKey:@"Index"] unsignedIntValue] seed:[self seed] into:&run];
  [self recordRun:&run save:YES];
  [self showRun:&run];
  runAllCount++;
  runAllPassed += run.result == kXTBPass;
  [self setStatus:[NSString stringWithFormat:@"Run all: %u of %u passed so far", runAllPassed, runAllCount]];
}

- (void)runAllNamed:(NSString *)name {
  [runAllQueue removeAllObjects];
  NSEnumerator *g = [groups objectEnumerator];
  NSDictionary *group;
  while ((group = [g nextObject]) != nil) {
    NSEnumerator *t = [[group objectForKey:@"Tests"] objectEnumerator];
    NSDictionary *test;
    while ((test = [t nextObject]) != nil) {
      if ([self isRunnable:test] && (name == nil || [name isEqualToString:@"all"] ||
                                     [name isEqualToString:[test objectForKey:@"Name"]])) {
        [runAllQueue addObject:test];
      }
    }
  }
  runAllPassed = runAllCount = 0;
  runAllTimer = [NSTimer scheduledTimerWithTimeInterval:0.7 target:self selector:@selector(runAllStep:)
                                               userInfo:nil repeats:YES];
  [self updateButtons];
}

- (void)runAll:(id)sender {
  if (runAllTimer == nil && repeatTimer == nil) [self runAllNamed:@"all"];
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
      [self showRun:&run];
      [self stopRepeat:[NSString stringWithFormat:@"stopped at a failure (%s, seed %u)",
                                                  xenos_tests[run.index].name, seed]];
      [self finishAutomatic];
      return;
    }
  }
  repeatRounds++;
  [self recordRun:&run save:NO];
  [self showRun:&run];
  double seconds = -[repeatStarted timeIntervalSinceNow];
  [self setStatus:[NSString stringWithFormat:@"Repeat: %u rounds, %u runs, all passed, %.0f s", repeatRounds,
                                             repeatRuns, seconds]];
  if (repeatLimit > 0 && seconds >= repeatLimit) {
    [self stopRepeat:@"finished"];
    [self finishAutomatic];
  }
}

- (void)startRepeatWith:(id)item {
  NSMutableArray *tests = [NSMutableArray array];
  NSArray *candidates = [self isGroup:item] ? [item objectForKey:@"Tests"] : [NSArray arrayWithObject:item];
  for (unsigned i = 0; i < [candidates count]; i++) {
    if ([self isRunnable:[candidates objectAtIndex:i]]) [tests addObject:[candidates objectAtIndex:i]];
  }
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
  if (item == nil || runAllTimer != nil) {
    [repeatButton setState:NSOffState];
    return;
  }
  [self startRepeatWith:item];
}

/* ---- Outline view ---- */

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

- (void)outlineView:(NSOutlineView *)view willDisplayCell:(id)cell forTableColumn:(NSTableColumn *)column
               item:(id)item {
  BOOL group = [self isGroup:item];
  [cell setFont:group ? [NSFont boldSystemFontOfSize:11] : [NSFont systemFontOfSize:11]];
  NSColor *color = [NSColor controlTextColor];
  if ([view isRowSelected:[view rowForItem:item]] && [[view window] firstResponder] == view &&
      [[view window] isKeyWindow]) {
    color = [NSColor alternateSelectedControlTextColor];   /* readable on the blue selection */
  } else if (!group && ![self isRunnable:item]) {
    color = [NSColor disabledControlTextColor];
  } else if (!group && [[column identifier] isEqualToString:@"result"]) {
    NSString *result = [item objectForKey:@"LastResult"];
    if ([result isEqualToString:@"PASS"]) color = [NSColor colorWithDeviceRed:0.1f green:0.55f blue:0.15f alpha:1];
    else if (result != nil) color = [NSColor colorWithDeviceRed:0.8f green:0.1f blue:0.1f alpha:1];
  }
  [cell setTextColor:color];
}

- (void)outlineViewSelectionDidChange:(NSNotification *)notification {
  id item = [self selectedItem];
  [self showExplanation:item];
  if (repeatTimer == nil && runAllTimer == nil) {
    NSData *last = item != nil && ![self isGroup:item] ? [item objectForKey:@"LastRun"] : nil;
    if (last != nil) {
      [self showRun:(const XTBRun *)[last bytes]];
    } else {
      [self clearPictures];
      if (item != nil && ![self isGroup:item] && ![self isRunnable:item]) {
        [pictureView clearWithText:[NSString stringWithFormat:@"arrives in step %@", [item objectForKey:@"Step"]]];
      }
    }
  }
  [self updateButtons];
}

/* ---- Start ---- */

- (void)start {
  NSUserDefaults *defaults = [NSUserDefaults standardUserDefaults];
  [defaults registerDefaults:[NSDictionary dictionaryWithObjectsAndKeys:
      [NSNumber numberWithBool:YES], @"XTBTextureCacheInvalidate",
      [NSNumber numberWithInt:1], @"XTBSeed",
      [NSNumber numberWithDouble:60], @"XTBAutoRepeatSeconds", nil]];
  xenos_texture_cache_invalidate = [defaults boolForKey:@"XTBTextureCacheInvalidate"] ? 1 : 0;
  supportPath = [[[NSHomeDirectory() stringByAppendingPathComponent:@"Library/Application Support"]
      stringByAppendingPathComponent:@"XenosTestBench"] retain];
  [self makeDirectory:supportPath];
  xenosMD5 = [[self md5OfFile:kXenosGPUBinary] retain];
  appCommit = [[NSString stringWithUTF8String:XTB_COMMIT] retain];
  runAllQueue = [[NSMutableArray alloc] init];

  [self loadLibrary];
  [self loadLastResults];
  [self buildMenu];
  [self buildWindow];
  [library reloadData];
  for (unsigned i = 0; i < [groups count]; i++) {
    NSDictionary *group = [groups objectAtIndex:i];
    NSEnumerator *t = [[group objectForKey:@"Tests"] objectEnumerator];
    NSDictionary *test;
    while ((test = [t nextObject]) != nil) {
      if ([self isRunnable:test]) {
        [library expandItem:group];
        break;
      }
    }
  }
  [self showExplanation:nil];
  [self clearPictures];

  kern_return_t kr = xenos_open(&client);
  clientOpen = kr == KERN_SUCCESS;
  NSString *opened = clientOpen
      ? [NSString stringWithFormat:@"Connected to XenosGPU (%@).", [xenosMD5 length] > 8 ? [xenosMD5 substringToIndex:8] : xenosMD5]
      : [NSString stringWithFormat:@"XenosGPU is not loaded (0x%08x): tests cannot run.", kr];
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

  /* Automatic runs. */
  quitWhenDone = [defaults boolForKey:@"XTBQuitWhenDone"];
  NSString *autoRun = [defaults stringForKey:@"XTBAutoRun"];
  NSString *autoRepeat = [defaults stringForKey:@"XTBAutoRepeat"];
  if (clientOpen && autoRun != nil) {
    [self runAllNamed:autoRun];
  } else if (clientOpen && autoRepeat != nil) {
    id target = nil;
    for (unsigned i = 0; target == nil && i < [groups count]; i++) {
      NSDictionary *group = [groups objectAtIndex:i];
      if ([autoRepeat isEqualToString:[group objectForKey:@"Group"]]) target = group;
      NSEnumerator *t = [[group objectForKey:@"Tests"] objectEnumerator];
      NSDictionary *test;
      while (target == nil && (test = [t nextObject]) != nil) {
        if ([autoRepeat isEqualToString:[test objectForKey:@"Name"]]) target = test;
      }
    }
    if (target != nil) {
      [self selectEntry:target];
      if ([self isGroup:target]) [library selectRow:[library rowForItem:target] byExtendingSelection:NO];
      repeatLimit = [defaults floatForKey:@"XTBAutoRepeatSeconds"];   /* doubleForKey: is 10.5 */
      [self startRepeatWith:target];
    } else {
      [self log:[NSString stringWithFormat:@"XTBAutoRepeat %@: no such test or group", autoRepeat]];
    }
  } else if (!clientOpen && (autoRun != nil || autoRepeat != nil)) {
    [self finishAutomatic];
  }
}

- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)application {
  return YES;
}

- (void)applicationWillTerminate:(NSNotification *)notification {
  if (clientOpen) xenos_close(&client);
}

@end
