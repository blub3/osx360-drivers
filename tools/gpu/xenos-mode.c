/*
 * xenos-mode: display modes with XenosGPU loaded (GPU plan step 1.6 part 3a, docs/gpu-driver-plan.md).
 *
 *   xenos-mode list                     the modes Tiger offers and the current one (reads only)
 *   xenos-mode test W H SECONDS         switch to W x H for SECONDS (1 to 60), then back
 *
 * CGDisplaySwitchToMode belongs to the process: Tiger restores the old mode when the tool exits.
 *
 * Build on the G5 (Mac OS X 10.5 with the 10.4 SDK):
 *   gcc -std=gnu99 -O2 -Wall -arch ppc -mmacosx-version-min=10.4 -isysroot /Developer/SDKs/MacOSX10.4u.sdk \
 *       -framework ApplicationServices -o xenos-mode tools/gpu/xenos-mode.c
 */
#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static long number(CFDictionaryRef mode, CFStringRef key) {
  long value = -1;
  CFNumberRef n = CFDictionaryGetValue(mode, key);
  if (n != NULL) CFNumberGetValue(n, kCFNumberLongType, &value);
  return value;
}

static void print(const char *label, CFDictionaryRef mode) {
  printf("%s%ldx%ld, %ld bits, %ld Hz, row %ld bytes, mode id %ld\n", label, number(mode, kCGDisplayWidth),
         number(mode, kCGDisplayHeight), number(mode, kCGDisplayBitsPerPixel), number(mode, kCGDisplayRefreshRate),
         number(mode, kCGDisplayBytesPerRow), number(mode, kCGDisplayMode));
}

int main(int argc, char **argv) {
  CGDirectDisplayID display = CGMainDisplayID();
  CFDictionaryRef old = CGDisplayCurrentMode(display);
  setvbuf(stdout, NULL, _IOLBF, 0);
  if (old == NULL) {
    fprintf(stderr, "no display (run it in the owner's session)\n");
    return 1;
  }
  if (argc > 1 && !strcmp(argv[1], "list")) {
    CFArrayRef modes = CGDisplayAvailableModes(display);
    print("current: ", old);
    for (CFIndex i = 0; modes != NULL && i < CFArrayGetCount(modes); i++)
      print("  ", CFArrayGetValueAtIndex(modes, i));
    return 0;
  }
  if (argc == 5 && !strcmp(argv[1], "test")) {
    long width = atol(argv[2]), height = atol(argv[3]), seconds = atol(argv[4]);
    CFArrayRef modes = CGDisplayAvailableModes(display);
    CFDictionaryRef wanted = NULL;
    for (CFIndex i = 0; modes != NULL && i < CFArrayGetCount(modes); i++) {
      CFDictionaryRef mode = CFArrayGetValueAtIndex(modes, i);
      if (number(mode, kCGDisplayWidth) == width && number(mode, kCGDisplayHeight) == height) wanted = mode;
    }
    if (wanted == NULL || seconds < 1 || seconds > 60) {
      fprintf(stderr, "no such mode, or seconds not 1 to 60\n");
      return 2;
    }
    CFRetain(old);
    CFRetain(wanted);
    print("before: ", old);
    CGError error = CGDisplaySwitchToMode(display, wanted);
    print("switch to: ", wanted);
    printf("switch: %d\n", (int)error);
    if (error != kCGErrorSuccess) return 1;
    print("now: ", CGDisplayCurrentMode(display));
    sleep(seconds);
    error = CGDisplaySwitchToMode(display, old);
    printf("switch back: %d\n", (int)error);
    print("after: ", CGDisplayCurrentMode(display));
    return error != kCGErrorSuccess;
  }
  fprintf(stderr, "usage: %s list | test W H SECONDS\n", argv[0]);
  return 2;
}
