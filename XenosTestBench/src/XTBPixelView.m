/*
 * XTBPixelView.m
 * XenosTestBench: see XTBPixelView.h.
 */

#import "XTBPixelView.h"
#include "xenos_tests.h"

@implementation XTBPixelView

- (id)initWithFrame:(NSRect)frame mode:(int)viewMode {
  self = [super initWithFrame:frame];
  if (self != nil) {
    mode = viewMode;
    hoverX = hoverY = -1;
    emptyText = [@"not run yet" retain];
  }
  return self;
}

- (void)dealloc {
  [emptyText release];
  [super dealloc];
}

- (void)setPixels:(const uint32_t *)image mask:(const uint8_t *)verdicts {
  memcpy(pixels, image, sizeof pixels);
  if (verdicts != NULL) {
    memcpy(mask, verdicts, sizeof mask);
  } else {
    memset(mask, 0, sizeof mask);
  }
  hasPicture = YES;
  [self setNeedsDisplay:YES];
}

- (void)clearWithText:(NSString *)text {
  [emptyText release];
  emptyText = [text copy];
  hasPicture = NO;
  [self setNeedsDisplay:YES];
}

- (void)setHoverX:(int)x y:(int)y {
  if (x != hoverX || y != hoverY) {
    hoverX = x;
    hoverY = y;
    [self setNeedsDisplay:YES];
  }
}

- (float)cell {
  NSRect bounds = [self bounds];
  return floorf((bounds.size.width < bounds.size.height ? bounds.size.width : bounds.size.height) / 32.0f);
}

- (BOOL)pixelAtWindowPoint:(NSPoint)point x:(int *)x y:(int *)y {
  if (!hasPicture) {
    return NO;
  }
  NSPoint local = [self convertPoint:point fromView:nil];
  float cell = [self cell];
  int px = (int)floorf(local.x / cell), row = (int)floorf(local.y / cell);
  if (local.x < 0 || local.y < 0 || px < 0 || px > 31 || row < 0 || row > 31) {
    return NO;
  }
  *x = px;
  *y = 31 - row;
  return YES;
}

/* The colour a pixel is drawn in. */
static void pixelColor(int viewMode, uint32_t argb, uint8_t verdict, unsigned char rgb[3]) {
  unsigned r = (argb >> 16) & 0xff, g = (argb >> 8) & 0xff, b = argb & 0xff;
  if (viewMode == kXTBPixelDifference) {
    if (verdict == XENOS_PIXEL_WRONG) {
      r = 255; g = 40; b = 40;
    } else if (verdict == XENOS_PIXEL_EITHER) {
      r = 235; g = 200; b = 40;
    } else {
      unsigned luma = (r * 30 + g * 59 + b * 11) / 100;
      r = g = b = 30 + luma / 4;
    }
  }
  rgb[0] = r;
  rgb[1] = g;
  rgb[2] = b;
}

- (void)drawRect:(NSRect)rect {
  NSRect bounds = [self bounds];
  [[NSColor colorWithDeviceWhite:0.12f alpha:1.0f] set];
  NSRectFill(bounds);
  float cell = [self cell];
  NSRect picture = NSMakeRect(0, 0, cell * 32, cell * 32);
  if (!hasPicture) {
    NSDictionary *attributes = [NSDictionary dictionaryWithObjectsAndKeys:
        [NSFont systemFontOfSize:11], NSFontAttributeName,
        [NSColor colorWithDeviceWhite:0.6f alpha:1.0f], NSForegroundColorAttributeName, nil];
    NSSize size = [emptyText sizeWithAttributes:attributes];
    [emptyText drawAtPoint:NSMakePoint((picture.size.width - size.width) / 2, (picture.size.height - size.height) / 2)
            withAttributes:attributes];
    return;
  }
  NSBitmapImageRep *rep = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:32 pixelsHigh:32
      bitsPerSample:8 samplesPerPixel:3 hasAlpha:NO isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace
      bytesPerRow:96 bitsPerPixel:24];
  unsigned char *data = [rep bitmapData];
  for (int i = 0; i < 1024; i++) {
    pixelColor(mode, pixels[i], mask[i], data + 3 * i);
  }
  [[NSGraphicsContext currentContext] setImageInterpolation:NSImageInterpolationNone];
  [rep drawInRect:picture];
  [rep release];
  if (cell >= 8) {
    /* A faint grid, so single pixels can be counted. */
    [[NSColor colorWithDeviceWhite:0.0f alpha:0.12f] set];
    for (int i = 1; i < 32; i++) {
      NSRectFillUsingOperation(NSMakeRect(i * cell, 0, 1, picture.size.height), NSCompositeSourceOver);
      NSRectFillUsingOperation(NSMakeRect(0, i * cell, picture.size.width, 1), NSCompositeSourceOver);
    }
  }
  if (hoverX >= 0 && hoverY >= 0) {
    NSRect pixel = NSMakeRect(hoverX * cell, (31 - hoverY) * cell, cell, cell);
    [[NSColor blackColor] set];
    NSFrameRectWithWidth(NSInsetRect(pixel, -1, -1), 1);
    [[NSColor whiteColor] set];
    NSFrameRectWithWidth(pixel, 1);
  }
}

@end
