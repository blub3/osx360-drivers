/*
 * blit-probe.c
 * Asks Tiger for a 2D blit engine of the framebuffer in this process (the private IOPSAllocateBlitEngine, what
 * WindowServer does at its start) and tries one fill and one copy with it, with a copy of the screen before and
 * after (GPU driver plan step 4.2d, d3). With the null plug-in XenosNull2D both must be refused and the screen
 * must not change. Run it on the Xbox only as agreed: with a real plug-in the fill would draw.
 *   blit-probe --dry    two copies of the screen, no engine
 *   blit-probe --go     the engine as well; refuses to go on unless the plug-in is XenosNull2D's
 *
 * Build (G5): gcc -std=c99 -Wall -arch ppc -mmacosx-version-min=10.4 -isysroot
 *   /Developer/SDKs/MacOSX10.4u.sdk -framework IOKit -framework ApplicationServices -o blit-probe
 *   tools/gpu/blit-probe.c
 * Exit: 0 everything as expected, 1 not, 2 usage or no display.
 */

#include <ApplicationServices/ApplicationServices.h>
#include <IOKit/IOKitLib.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern IOReturn IOPSAllocateBlitEngine(io_service_t framebuffer, void **engine, int *quality);
extern IOReturn IOPSBlitFill(void *engine, int left, int top, int width, int height, int data);
extern IOReturn IOPSBlitCopy(void *engine, int sourceLeft, int sourceTop, int width, int height, int destLeft,
                             int destTop);
extern IOReturn IOPSBlitIdle(void *engine);
extern IOReturn IOPSBlitDeallocate(void *engine);
extern kern_return_t IOAccelFindAccelerator(io_service_t framebuffer, io_service_t *accelerator, UInt32 *index);

static size_t rowBytes, height, width;
static const uint8_t *base;

static void copyScreen(uint32_t *to) {
  size_t y, x;
  for (y = 0; y < height; y++) {
    const volatile uint32_t *row = (const volatile uint32_t *)(base + y * rowBytes);
    for (x = 0; x < width; x++)
      to[y * width + x] = row[x];
  }
}

static unsigned long compare(const char *name, const uint32_t *a, const uint32_t *b) {
  unsigned long different = 0;
  size_t i, x0 = width, y0 = height, x1 = 0, y1 = 0;
  for (i = 0; i < width * height; i++)
    if (a[i] != b[i]) {
      size_t x = i % width, y = i / width;
      different++;
      if (x < x0) x0 = x;
      if (x > x1) x1 = x;
      if (y < y0) y0 = y;
      if (y > y1) y1 = y;
    }
  if (different)
    printf("%s: %lu pixels differ, within (%lu, %lu) to (%lu, %lu)\n", name, different, (unsigned long)x0,
           (unsigned long)y0, (unsigned long)x1, (unsigned long)y1);
  else
    printf("%s: no pixel differs\n", name);
  return different;
}

/* How many pixels differ in one rectangle: where the fill and the copy would have drawn. */
static unsigned long inside(const char *name, const uint32_t *a, const uint32_t *b, size_t left, size_t top,
                            size_t w, size_t h) {
  unsigned long different = 0;
  size_t y, x;
  for (y = top; y < top + h; y++)
    for (x = left; x < left + w; x++)
      different += a[y * width + x] != b[y * width + x];
  printf("%s: %lu pixels differ\n", name, different);
  return different;
}

/* The plug-in the framebuffer names; the null one or nothing is run. */
static int nullPlugIn(io_service_t service) {
  CFStringRef key = CFSTR("ACCF0000-0000-0000-0000-000a2789904e");
  CFTypeRef types = IORegistryEntryCreateCFProperty(service, CFSTR("IOCFPlugInTypes"), NULL, 0);
  int ours = 0;
  char name[128] = "none";
  if (types != NULL && CFGetTypeID(types) == CFDictionaryGetTypeID()) {
    CFTypeRef value = CFDictionaryGetValue((CFDictionaryRef)types, key);
    if (value != NULL && CFGetTypeID(value) == CFStringGetTypeID()) {
      CFStringGetCString((CFStringRef)value, name, sizeof name, kCFStringEncodingUTF8);
      ours = !strcmp(name, "XenosNull2D.plugin");
    }
  }
  if (types != NULL)
    CFRelease(types);
  printf("plug-in of the framebuffer: %s\n", name);
  return ours;
}

int main(int argc, char **argv) {
  io_iterator_t iterator = 0;
  io_service_t framebuffer = 0, accelerator = 0;
  CGDirectDisplayID display = CGMainDisplayID();
  uint32_t *first, *second, *third;
  void *engine = NULL;
  int go, quality = -1, bad = 0;
  UInt32 index = 0;
  IOReturn result;
  if (argc != 2 || (strcmp(argv[1], "--dry") && strcmp(argv[1], "--go")))
    return 2;
  go = !strcmp(argv[1], "--go");
  setvbuf(stdout, NULL, _IOLBF, 0);
  alarm(60);
  base = (const uint8_t *)CGDisplayBaseAddress(display);
  rowBytes = CGDisplayBytesPerRow(display);
  width = CGDisplayPixelsWide(display);
  height = CGDisplayPixelsHigh(display);
  if (base == NULL || CGDisplayBitsPerPixel(display) != 32 || width == 0 || height == 0) {
    printf("ERROR no 32 bit display to read\n");
    return 2;
  }
  printf("screen %lu x %lu, %lu bytes per row\n", (unsigned long)width, (unsigned long)height, (unsigned long)rowBytes);
  first = (uint32_t *)malloc(width * height * 4);
  second = (uint32_t *)malloc(width * height * 4);
  third = (uint32_t *)malloc(width * height * 4);
  if (!first || !second || !third)
    return 2;
  if (IOServiceGetMatchingServices(kIOMasterPortDefault, IOServiceMatching("IOFramebuffer"), &iterator) ||
      (framebuffer = IOIteratorNext(iterator)) == 0) {
    printf("ERROR no framebuffer\n");
    return 2;
  }
  copyScreen(first);
  usleep(200000);
  copyScreen(second);
  compare("two copies, nothing done in between", first, second);
  if (go) {
    if (!nullPlugIn(framebuffer)) {
      printf("ERROR not the null plug-in: not touching anything\n");
      return 1;
    }
    printf("IOAccelFindAccelerator 0x%x\n", (unsigned)IOAccelFindAccelerator(framebuffer, &accelerator, &index));
    result = IOPSAllocateBlitEngine(framebuffer, &engine, &quality);
    printf("IOPSAllocateBlitEngine 0x%x, engine %s, quality %d\n", (unsigned)result, engine ? "made" : "none", quality);
    bad |= result != 0 || engine == NULL;
    if (engine) {
      result = IOPSBlitFill(engine, 100, 100, 64, 64, (int)0xffff00ffU);
      printf("fill 0x%x\n", (unsigned)result);
      bad |= result != (IOReturn)0xe00002c7U;
      result = IOPSBlitCopy(engine, 0, 0, 64, 64, 300, 300);
      printf("copy 0x%x\n", (unsigned)result);
      bad |= result != (IOReturn)0xe00002c7U;
      printf("idle 0x%x\n", (unsigned)IOPSBlitIdle(engine));
      printf("deallocate 0x%x\n", (unsigned)IOPSBlitDeallocate(engine));
    }
    copyScreen(third);
    compare("whole screen before and after the engine (a clock or a cursor may show)", second, third);
    bad |= inside("the fill's rectangle (100, 100, 64, 64)", second, third, 100, 100, 64, 64) != 0;
    bad |= inside("the copy's rectangle (300, 300, 64, 64)", second, third, 300, 300, 64, 64) != 0;
  }
  printf("%s\n", bad ? "NOT AS EXPECTED" : "AS EXPECTED");
  return bad;
}
