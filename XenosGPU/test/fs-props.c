/*
 * fs-props.c (2026-12-26, gpusys; decision 67): reads numbers from XenosGPU's registry entry, for row 176's step
 * "counters" (fs1-run.sh). Tiger's ioreg cannot: it has no -r, and with -l it stops at the IODTNVRAM entry before
 * XenosGPU ("can't obtain properties", docs/gpusys-log.md). It only reads; it opens no GPU client.
 *   fs-props KEY...    one line per key: "counter: KEY N", or "counter: KEY absent" / "counter: KEY not a number"
 *   fs-props --platform KEY...   the same from the platform expert's entry (IOPlatformExpert: XenonPlatform publishes
 *                      XenosGPUHeapBase and XenosGPUHeapSize there; row 215)
 *   (2026-12-27, row 215) a boolean prints "counter: KEY true" or "counter: KEY false" (XenosGPURing64K).
 *   (0.0.6d11) --platform: on the Xbox IOServiceMatching("IOPlatformExpert") found nothing (row 215, 12-27). Then (or
 *   always with FS_PROPS_SEARCH=1) the service plane is searched from its root, breadth first, three levels deep, at most
 *   256 entries, for the first entry that has the first KEY; one line names it: "fs-props: KEY found on CLASS (depth D,
 *   entry E of the search)", or "fs-props: KEY on no entry (E searched)" and exit 2. The other keys are read there too.
 *   exit 0; 2 without XenosGPU (or the platform expert) or without a key.
 * Build (G5): gcc-4.0 -arch ppc -mmacosx-version-min=10.4 -isysroot /Developer/SDKs/MacOSX10.4u.sdk -std=gnu99 -Wall \
 *   -Wextra -Wl,-dead_strip_dylibs -o fs-props XenosGPU/test/fs-props.c -framework IOKit -framework CoreFoundation
 *   (-dead_strip_dylibs drops the driver's unused libgcc_s: it then links only IOKit, CoreFoundation and libSystem,
 *   as fs-test does)
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>
#include <stdlib.h>

enum { kSearchEntries = 256, kSearchDepth = 3 };

/* --platform's search: the first entry of the service plane, from its root, that has keyName. 0 if none. */
static io_registry_entry_t searchForKey(const char *keyName) {
  io_registry_entry_t queue[kSearchEntries];
  unsigned depth[kSearchEntries], head = 0, tail = 0, seen = 0;
  io_registry_entry_t found = 0;
  CFStringRef key = CFStringCreateWithCString(kCFAllocatorDefault, keyName, kCFStringEncodingASCII);
  if (key == NULL) return 0;
  queue[tail] = IORegistryGetRootEntry(kIOMasterPortDefault);
  depth[tail] = 0;
  if (queue[tail] != 0) tail++;
  while (head < tail && found == 0) {
    io_registry_entry_t entry = queue[head];
    const unsigned d = depth[head++];
    CFTypeRef value = IORegistryEntryCreateCFProperty(entry, key, kCFAllocatorDefault, 0);
    seen++;
    if (value != NULL) {
      io_name_t name;
      CFRelease(value);
      if (IOObjectGetClass(entry, name) != KERN_SUCCESS) strcpy(name, "?");
      printf("fs-props: %s found on %s (depth %u, entry %u of the search)\n", keyName, name, d, seen);
      found = entry;
      break;
    }
    if (d < kSearchDepth) {
      io_iterator_t children = 0;
      if (IORegistryEntryGetChildIterator(entry, kIOServicePlane, &children) == KERN_SUCCESS) {
        io_object_t child;
        while ((child = IOIteratorNext(children)) != 0) {
          if (tail < kSearchEntries) {
            queue[tail] = child;
            depth[tail++] = d + 1;
          } else {
            IOObjectRelease(child);
          }
        }
        IOObjectRelease(children);
      }
    }
    IOObjectRelease(entry);
  }
  while (head < tail) IOObjectRelease(queue[head++]);
  CFRelease(key);
  if (found == 0) printf("fs-props: %s on no entry (%u searched)\n", keyName, seen);
  return found;
}

int main(int argc, char **argv) {
  io_service_t service;
  const int platform = argc > 1 && strcmp(argv[1], "--platform") == 0;
  const char *name = platform ? "IOPlatformExpert" : "XenosGPU";
  int i;
  if (argc < 2 + platform) {
    printf("usage: fs-props [--platform] KEY...\n");
    return 2;
  }
  service = platform && getenv("FS_PROPS_SEARCH") != NULL ? 0 :
            IOServiceGetMatchingService(kIOMasterPortDefault, IOServiceMatching(name));
  if (service == 0 && platform) {
    if (getenv("FS_PROPS_SEARCH") == NULL) printf("fs-props: no %s by its class; the search from the root\n", name);
    service = searchForKey(argv[2]);
    if (service == 0) return 2;
  }
  if (service == 0) {
    printf("fs-props: no %s\n", name);
    return 2;
  }
  for (i = 1 + platform; i < argc; i++) {
    CFStringRef key = CFStringCreateWithCString(kCFAllocatorDefault, argv[i], kCFStringEncodingASCII);
    CFTypeRef value = key != NULL ? IORegistryEntryCreateCFProperty(service, key, kCFAllocatorDefault, 0) : NULL;
    SInt32 n = 0;                              /* XenosGPU publishes its numbers with 32 bits */
    if (key != NULL) CFRelease(key);
    if (value == NULL) printf("counter: %s absent\n", argv[i]);
    else if (CFGetTypeID(value) == CFNumberGetTypeID() && CFNumberGetValue((CFNumberRef)value, kCFNumberSInt32Type, &n))
      printf("counter: %s %lu\n", argv[i], (unsigned long)(uint32_t)n);
    else if (CFGetTypeID(value) == CFBooleanGetTypeID())
      printf("counter: %s %s\n", argv[i], CFBooleanGetValue((CFBooleanRef)value) ? "true" : "false");
    else printf("counter: %s not a number\n", argv[i]);
    if (value != NULL) CFRelease(value);
  }
  IOObjectRelease(service);
  return 0;
}
