/*
 * qe-probe.c
 * Prints, read-only, WindowServer's operation states (private CGSServerOperationState, a byte in a shared page:
 * 7 is set to 1 when CGXGLDisplayContextInitialize succeeds and to 0 when it starts; 13 and 15 are GPU
 * capabilities), and for each active display the public CGDisplayUsesOpenGLAcceleration, which said "off" on a
 * G5 whose GL compositor is on, so only the states count (GPU driver plan step 4.2b).   qe-probe
 *
 * Build (G5): gcc -std=c99 -Wall -arch ppc -mmacosx-version-min=10.4 -isysroot
 *   /Developer/SDKs/MacOSX10.4u.sdk -framework ApplicationServices -o qe-probe tools/gpu/qe-probe.c
 * Exit: 0 shown, 1 no display.
 */

#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>

extern int CGSServerOperationState(int state);

int main(void) {
  CGDirectDisplayID displays[8];
  CGDisplayCount count = 0, i;
  printf("server states: GL compositor (7) %d, 13: %d, 15: %d\n", CGSServerOperationState(7),
         CGSServerOperationState(13), CGSServerOperationState(15));
  if (CGGetActiveDisplayList(8, displays, &count) != kCGErrorSuccess || count == 0) {
    printf("ERROR no display\n");
    return 1;
  }
  for (i = 0; i < count; i++)
    printf("display %u: %ux%u, %u bits, Quartz Extreme %s\n", (unsigned)i, (unsigned)CGDisplayPixelsWide(displays[i]),
           (unsigned)CGDisplayPixelsHigh(displays[i]), (unsigned)CGDisplayBitsPerPixel(displays[i]),
           CGDisplayUsesOpenGLAcceleration(displays[i]) ? "on" : "off");
  return 0;
}
