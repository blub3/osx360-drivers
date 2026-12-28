/*
 * accel-refuse.c (gpusys, 2026-12-28; queue row 249)
 * Opens XenosAccel COUNT times with a client type it refuses, so that each open writes XenosAccel's line "open N
 * refused, type T, ...", a per-client line under the log budget (XenosAccelLogLines, 8 if absent). It creates no
 * client: XenosAccel::newUserClient refuses every type but the surface (0) and the query ('XNGS'), and this tool
 * refuses to ask for those two. An open that succeeds all the same is closed at once and reported.
 * XenosAccel is reached by its registry path, as the framebuffer's IOAccelTypes names it (accel-values on 12-15:
 * "IOService:/IOResources/XenosAccel"; no IOAccelerator service matches by class).
 *   accel-refuse TYPE COUNT        TYPE a number (0x... allowed), not 0 and not 0x584e4753; COUNT 1 to 32
 * Build (G5): gcc -std=c99 -Wall -Wextra -arch ppc -mmacosx-version-min=10.4 -isysroot /Developer/SDKs/MacOSX10.4u.sdk
 *   -o accel-refuse XenosAccel/test/accel-refuse.c -framework IOKit -framework CoreFoundation
 * Output: one line per open, then "accel-refuse: R of COUNT refused". Exit 0 if every open was refused, 1 if not or
 * if XenosAccel is not found, 2 on a usage error.
 */

#include <IOKit/IOKitLib.h>
#include <mach/mach.h>
#include <stdio.h>
#include <stdlib.h>

static const char kPath[] = "IOService:/IOResources/XenosAccel";

int main(int argc, char **argv) {
  if (argc != 3) {
    fprintf(stderr, "usage: accel-refuse TYPE COUNT\n");
    return 2;
  }
  char *end = NULL;
  const unsigned long type = strtoul(argv[1], &end, 0);
  if (end == argv[1] || *end != 0 || type == 0 || type == 0x584e4753UL || type > 0xffffffffUL) {
    fprintf(stderr, "accel-refuse: TYPE must be a number, not 0 (the surface) and not 0x584e4753 (the query)\n");
    return 2;
  }
  const long count = strtol(argv[2], &end, 10);
  if (end == argv[2] || *end != 0 || count < 1 || count > 32) {
    fprintf(stderr, "accel-refuse: COUNT must be 1 to 32\n");
    return 2;
  }
  io_registry_entry_t service = IORegistryEntryFromPath(kIOMasterPortDefault, kPath);
  if (service == IO_OBJECT_NULL) {
    printf("accel-refuse: %s not found\n", kPath);
    return 1;
  }
  long refused = 0;
  for (long i = 1; i <= count; i++) {
    io_connect_t connect = IO_OBJECT_NULL;
    const kern_return_t kr = IOServiceOpen(service, mach_task_self(), (uint32_t)type, &connect);
    if (kr == KERN_SUCCESS) {
      IOServiceClose(connect);
      printf("open %ld: OPENED, closed at once\n", i);
    } else {
      refused++;
      printf("open %ld: refused 0x%08x\n", i, (unsigned)kr);
    }
  }
  IOObjectRelease(service);
  printf("accel-refuse: %ld of %ld refused\n", refused, count);
  return refused == count ? 0 : 1;
}
