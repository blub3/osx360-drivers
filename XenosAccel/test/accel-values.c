/*
 * accel-values.c (gpusys)
 * Read-only: prints every registry property of each framebuffer, of the accelerator that IOAccelFindAccelerator finds
 * for it, and of every IOAccelerator service, with its value (strings, numbers, booleans, data, dictionaries and
 * arrays one level deep), to compare with public registry dumps of 10.4 Macs. Tiger's ioreg stops at the IODTNVRAM
 * entry before the Xenos services, so this reads the entries directly.   accel-values
 *
 * Build (G5): gcc -std=c99 -Wall -Wextra -arch ppc -mmacosx-version-min=10.4 -isysroot /Developer/SDKs/MacOSX10.4u.sdk
 *   -o accel-values XenosAccel/test/accel-values.c -framework IOKit -framework CoreFoundation
 * Data longer than 32 bytes is shown by its length and an FNV-1a hash (an EDID, for example). Exit: 0, 1 on an error.
 */

#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern kern_return_t IOAccelFindAccelerator(io_service_t framebuffer, io_service_t *accelerator, UInt32 *index);

static void text(CFStringRef s, char *out, size_t size) {
  out[0] = 0;
  if (s == NULL || !CFStringGetCString(s, out, (CFIndex)size, kCFStringEncodingUTF8))
    snprintf(out, size, "?");
}

static void printValue(CFTypeRef value, int depth);

static void printData(CFDataRef data) {
  CFIndex i, length = CFDataGetLength(data);
  const UInt8 *bytes = CFDataGetBytePtr(data);
  if (length <= 32) {
    printf("data %ld <", (long)length);
    for (i = 0; i < length; i++)
      printf("%02x", bytes[i]);
    printf(">");
  } else {
    uint32_t h = 2166136261U;
    for (i = 0; i < length; i++)
      h = (h ^ bytes[i]) * 16777619U;
    printf("data %ld bytes, hash %08x", (long)length, (unsigned)h);
  }
}

static int compareKeys(const void *a, const void *b) {
  char x[256], y[256];
  text(*(CFStringRef const *)a, x, sizeof x);
  text(*(CFStringRef const *)b, y, sizeof y);
  return strcmp(x, y);
}

static void printDictionary(CFDictionaryRef dict, int depth) {
  CFIndex i, count = CFDictionaryGetCount(dict);
  const void **keys = (const void **)calloc((size_t)count + 1, sizeof *keys);
  printf("dictionary %ld {", (long)count);
  CFDictionaryGetKeysAndValues(dict, keys, NULL);
  qsort(keys, (size_t)count, sizeof *keys, compareKeys);
  for (i = 0; i < count; i++) {
    char name[256];
    if (CFGetTypeID(keys[i]) != CFStringGetTypeID()) {
      printf(" (key not a string)");
      continue;
    }
    text((CFStringRef)keys[i], name, sizeof name);
    printf("%s %s = ", i ? ";" : "", name);
    if (depth < 2)
      printValue(CFDictionaryGetValue(dict, keys[i]), depth + 1);
    else
      printf("...");
  }
  printf(" }");
  free(keys);
}

static void printValue(CFTypeRef value, int depth) {
  CFTypeID type;
  if (value == NULL) {
    printf("none");
    return;
  }
  type = CFGetTypeID(value);
  if (type == CFStringGetTypeID()) {
    char s[512];
    text((CFStringRef)value, s, sizeof s);
    printf("\"%s\"", s);
  } else if (type == CFNumberGetTypeID()) {
    long long n = 0;
    CFNumberGetValue((CFNumberRef)value, kCFNumberLongLongType, &n);
    printf("%lld (0x%llx)", n, (unsigned long long)n);
  } else if (type == CFBooleanGetTypeID()) {
    printf("%s", CFBooleanGetValue((CFBooleanRef)value) ? "Yes" : "No");
  } else if (type == CFDataGetTypeID()) {
    printData((CFDataRef)value);
  } else if (type == CFDictionaryGetTypeID()) {
    printDictionary((CFDictionaryRef)value, depth);
  } else if (type == CFArrayGetTypeID()) {
    CFIndex i, count = CFArrayGetCount((CFArrayRef)value);
    printf("array %ld (", (long)count);
    for (i = 0; i < count && i < 8; i++) {
      printf("%s", i ? ", " : "");
      if (depth < 2)
        printValue(CFArrayGetValueAtIndex((CFArrayRef)value, i), depth + 1);
      else
        printf("...");
    }
    printf("%s)", count > 8 ? ", ..." : "");
  } else {
    printf("(type %lu)", (unsigned long)type);
  }
}

static void printEntry(const char *label, io_registry_entry_t entry) {
  io_name_t name;
  io_string_t path;
  CFMutableDictionaryRef properties = NULL;
  const void **keys;
  CFIndex i, count;
  kern_return_t kr;
  if (IOObjectGetClass(entry, name) != KERN_SUCCESS)
    strcpy(name, "?");
  if (IORegistryEntryGetPath(entry, kIOServicePlane, path) != KERN_SUCCESS)
    strcpy(path, "?");
  printf("== %s: class %s, path %s\n", label, name, path);
  kr = IORegistryEntryCreateCFProperties(entry, &properties, NULL, 0);
  if (kr != KERN_SUCCESS || properties == NULL) {
    printf("  properties: error 0x%x\n", kr);
    return;
  }
  count = CFDictionaryGetCount(properties);
  keys = (const void **)calloc((size_t)count + 1, sizeof *keys);
  CFDictionaryGetKeysAndValues(properties, keys, NULL);
  qsort(keys, (size_t)count, sizeof *keys, compareKeys);
  for (i = 0; i < count; i++) {
    char key[256];
    text((CFStringRef)keys[i], key, sizeof key);
    printf("  %s = ", key);
    printValue(CFDictionaryGetValue(properties, keys[i]), 0);
    printf("\n");
  }
  free(keys);
  CFRelease(properties);
}

static void printChildren(io_registry_entry_t entry) {
  io_iterator_t children;
  io_registry_entry_t child;
  if (IORegistryEntryGetChildIterator(entry, kIOServicePlane, &children) != KERN_SUCCESS)
    return;
  while ((child = IOIteratorNext(children)) != 0) {
    io_name_t name;
    if (IOObjectGetClass(child, name) != KERN_SUCCESS)
      strcpy(name, "?");
    printf("  child: class %s\n", name);
    IOObjectRelease(child);
  }
  IOObjectRelease(children);
}

int main(void) {
  io_iterator_t iterator;
  io_service_t service;
  int framebuffers = 0, accelerators = 0;
  if (IOServiceGetMatchingServices(kIOMasterPortDefault, IOServiceMatching("IOFramebuffer"), &iterator) != KERN_SUCCESS)
    return 1;
  while ((service = IOIteratorNext(iterator)) != 0) {
    io_service_t accelerator = 0;
    UInt32 index = 0xffffffffU;
    kern_return_t kr;
    framebuffers++;
    printEntry("framebuffer", service);
    kr = IOAccelFindAccelerator(service, &accelerator, &index);
    printf("IOAccelFindAccelerator: 0x%x, %s, index %u\n", kr, accelerator ? "found" : "none", (unsigned)index);
    if (accelerator) {
      printEntry("its accelerator", accelerator);
      printChildren(accelerator);
      IOObjectRelease(accelerator);
    }
    IOObjectRelease(service);
  }
  IOObjectRelease(iterator);
  if (IOServiceGetMatchingServices(kIOMasterPortDefault, IOServiceMatching("IOAccelerator"), &iterator) == KERN_SUCCESS) {
    while ((service = IOIteratorNext(iterator)) != 0) {
      io_name_t name;
      accelerators++;
      if (IOObjectGetClass(service, name) != KERN_SUCCESS)
        strcpy(name, "?");
      printf("IOAccelerator %d: class %s\n", accelerators, name);
      IOObjectRelease(service);
    }
    IOObjectRelease(iterator);
  }
  printf("framebuffers %d, IOAccelerator services %d\n", framebuffers, accelerators);
  return framebuffers == 0;
}
