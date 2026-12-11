/*
 * accel-probe.c
 * Shows, read-only, what OpenGL will find for the displays (GPU driver plan step 4.1b): the properties of each
 * framebuffer (names, and a hash of each value, so that two outputs can be compared), and the accelerator that
 * IOAccelFindAccelerator finds for it with its IOGLBundleName.   accel-probe [--keys]
 *
 * Build (G5): gcc -std=c99 -Wall -arch ppc -mmacosx-version-min=10.4 -isysroot
 *   /Developer/SDKs/MacOSX10.4u.sdk -framework IOKit -framework CoreFoundation -o accel-probe tools/gpu/accel-probe.c
 * Exit: 0 shown, 1 no framebuffer or an error.
 */

#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern kern_return_t IOAccelFindAccelerator(io_service_t framebuffer, io_service_t *accelerator, UInt32 *index);

static void printValue(const char *label, CFTypeRef value) {
  char text[512];
  CFStringRef description;
  if (value == NULL) {
    printf("  %s: none\n", label);
    return;
  }
  if (CFGetTypeID(value) == CFNumberGetTypeID()) {
    long long number = 0;
    CFNumberGetValue((CFNumberRef)value, kCFNumberLongLongType, &number);
    printf("  %s: number %lld\n", label, number);
    return;
  }
  if (CFGetTypeID(value) == CFDictionaryGetTypeID()) {
    /* key -> value of a small dictionary of strings (IOCFPlugInTypes), without addresses */
    CFIndex i, count = CFDictionaryGetCount((CFDictionaryRef)value);
    const void *keys[16], *values[16];
    if (count > 16)
      count = 16;
    CFDictionaryGetKeysAndValues((CFDictionaryRef)value, keys, values);
    printf("  %s:", label);
    for (i = 0; i < count; i++) {
      char k[128] = "?", v[128] = "?";
      if (CFGetTypeID(keys[i]) == CFStringGetTypeID())
        CFStringGetCString((CFStringRef)keys[i], k, sizeof k, kCFStringEncodingUTF8);
      if (CFGetTypeID(values[i]) == CFStringGetTypeID())
        CFStringGetCString((CFStringRef)values[i], v, sizeof v, kCFStringEncodingUTF8);
      printf(" %s = %s", k, v);
    }
    printf("\n");
    return;
  }
  if (CFGetTypeID(value) == CFStringGetTypeID())
    description = CFStringCreateCopy(NULL, (CFStringRef)value);
  else
    description = CFCopyDescription(value);
  if (description == NULL || !CFStringGetCString(description, text, sizeof text, kCFStringEncodingUTF8))
    strcpy(text, "?");
  printf("  %s: %s\n", label, text);
  if (description)
    CFRelease(description);
}

static void printProperty(io_registry_entry_t entry, const char *name) {
  CFStringRef key = CFStringCreateWithCString(NULL, name, kCFStringEncodingUTF8);
  CFTypeRef value = IORegistryEntryCreateCFProperty(entry, key, NULL, 0);
  printValue(name, value);
  if (value)
    CFRelease(value);
  CFRelease(key);
}

static uint32_t hash(CFTypeRef value) {
  uint32_t result = 2166136261U;
  CFDataRef data = CFPropertyListCreateXMLData(NULL, value);
  CFIndex i;
  if (data == NULL)
    return 0;
  for (i = 0; i < CFDataGetLength(data); i++)
    result = (result ^ CFDataGetBytePtr(data)[i]) * 16777619U;
  CFRelease(data);
  return result;
}

static int compareText(const void *a, const void *b) {
  return strcmp(*(char *const *)a, *(char *const *)b);
}

/* One line per property, sorted: "key NAME HASH". */
static void printKeys(io_registry_entry_t entry) {
  CFMutableDictionaryRef properties = NULL;
  const void **keys, **values;
  char **lines;
  CFIndex count, i;
  kern_return_t kr = IORegistryEntryCreateCFProperties(entry, &properties, NULL, 0);
  if (kr != KERN_SUCCESS || properties == NULL) {
    printf("  properties: error 0x%x\n", kr);
    return;
  }
  count = CFDictionaryGetCount(properties);
  keys = (const void **)calloc((size_t)count + 1, sizeof *keys);
  values = (const void **)calloc((size_t)count + 1, sizeof *values);
  lines = (char **)calloc((size_t)count + 1, sizeof *lines);
  CFDictionaryGetKeysAndValues(properties, keys, values);
  for (i = 0; i < count; i++) {
    char name[256] = "?";
    CFStringGetCString((CFStringRef)keys[i], name, sizeof name, kCFStringEncodingUTF8);
    lines[i] = (char *)malloc(320);
    snprintf(lines[i], 320, "  key %s %08x", name, (unsigned)hash(values[i]));
  }
  qsort(lines, (size_t)count, sizeof *lines, compareText);
  for (i = 0; i < count; i++) {
    puts(lines[i]);
    free(lines[i]);
  }
  free(lines);
  free(values);
  free(keys);
  CFRelease(properties);
}

static void printService(const char *label, io_service_t service) {
  io_name_t name;
  io_string_t path;
  if (IOObjectGetClass(service, name) != KERN_SUCCESS)
    strcpy(name, "?");
  if (IORegistryEntryGetPath(service, kIOServicePlane, path) != KERN_SUCCESS)
    strcpy(path, "?");
  printf("%s: class %s, path %s\n", label, name, path);
}

int main(int argc, char **argv) {
  io_iterator_t iterator;
  io_service_t service;
  int framebuffers = 0, keys = argc > 1 && !strcmp(argv[1], "--keys");
  kern_return_t kr = IOServiceGetMatchingServices(kIOMasterPortDefault, IOServiceMatching("IOFramebuffer"), &iterator);
  if (kr != KERN_SUCCESS) {
    printf("ERROR matching 0x%x\n", kr);
    return 1;
  }
  while ((service = IOIteratorNext(iterator)) != 0) {
    io_service_t accelerator = 0;
    UInt32 index = 0xffffffffU;
    framebuffers++;
    printService("framebuffer", service);
    printProperty(service, "IOAccelTypes");
    printProperty(service, "IOAccelIndex");
    printProperty(service, "IOAccelRevision");
    printProperty(service, "IOGLBundleName");
    printProperty(service, "IOCFPlugInTypes");
    if (keys)
      printKeys(service);
    kr = IOAccelFindAccelerator(service, &accelerator, &index);
    printf("IOAccelFindAccelerator: 0x%x, accelerator %s, index %u\n", kr, accelerator ? "found" : "none",
           (unsigned)index);
    if (accelerator) {
      printService("accelerator", accelerator);
      printProperty(accelerator, "IOGLBundleName");
      printProperty(accelerator, "AccelCaps");
      if (keys)
        printKeys(accelerator);
      IOObjectRelease(accelerator);
    }
    IOObjectRelease(service);
  }
  IOObjectRelease(iterator);
  if (framebuffers == 0)
    printf("ERROR no framebuffer\n");
  return framebuffers == 0;
}
