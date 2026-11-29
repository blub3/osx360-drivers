/*
 * XTBPixelView.h
 * XenosTestBench: a 32 x 32 test picture, magnified without smoothing so single pixels are visible.
 * Shows the GPU's picture, the reference, or the difference (red = wrong, yellow = edge pixel where
 * either colour is allowed, the rest dimmed).
 */

#import <Cocoa/Cocoa.h>
#include <stdint.h>

enum {
  kXTBPixelImage = 0,
  kXTBPixelReference = 1,
  kXTBPixelDifference = 2
};

@interface XTBPixelView : NSView {
  int mode;
  BOOL hasPicture;
  uint32_t pixels[1024];             /* ARGB, row 0 at the top */
  uint8_t mask[1024];                /* XENOS_PIXEL_* */
  int hoverX, hoverY;                /* -1 when the mouse is elsewhere */
  NSString *emptyText;
}

- (id)initWithFrame:(NSRect)frame mode:(int)viewMode;
/* image: 1024 ARGB words (the GPU's picture or the reference); mask: 1024 verdicts, or NULL. */
- (void)setPixels:(const uint32_t *)image mask:(const uint8_t *)verdicts;
- (void)clearWithText:(NSString *)text;
- (void)setHoverX:(int)x y:(int)y;
/* The pixel under a point in window coordinates, or NO. */
- (BOOL)pixelAtWindowPoint:(NSPoint)point x:(int *)x y:(int *)y;

@end
