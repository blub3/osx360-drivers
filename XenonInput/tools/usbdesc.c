/*
 * usbdesc.c: print a USB device's descriptors without touching its state (the `input` thread's step I1,
 * docs/input-controller-study.md section 7).
 *
 * Usage: usbdesc [VENDOR PRODUCT]     default 0x045e 0x02aa, the console's receiver for the wireless pads
 *
 * What it does: finds the device in the I/O Registry, creates the user-space USB device interface (IOUSBLib), prints the
 * device's fields as IOUSBFamily holds them, then each configuration descriptor as raw bytes and walked descriptor by
 * descriptor (configuration, interfaces, endpoints, anything else), and checks that the walk ends exactly at wTotalLength.
 *
 * What it does not do: open the device (USBDeviceOpen), set or read the current configuration, send any device request,
 * read string descriptors, or open an interface. Tiger's IOUSBLib (IOUSBFamily-281.4.1, which is 2.8.1, Tiger's version):
 * GetConfigurationDescriptorPtr and the Get...() fields need only an attached device, not an open one
 * (IOUSBDeviceClass.cpp). The configuration descriptor comes from IOUSBFamily's own copy; if the kernel had not read it
 * yet, IOUSBFamily reads it once with a standard GET_DESCRIPTOR, the request every host sends when a device appears
 * (IOUSBDevice::GetFullConfigurationDescriptor). Creating the device interface adds an IOUSBDeviceUserClient object
 * under the device for as long as the program runs.
 *
 * Output goes to standard output unbuffered, one line per step, so a host that reads it over SSH keeps everything up to a
 * stop. A watchdog ends the program after 10 s.
 *
 * Exit: 0 every configuration printed and its walk equal to wTotalLength; 1 no such device; 2 an IOKit call failed or a
 * descriptor did not walk; 3 the watchdog fired; 4 more than one such device (all are printed).
 *
 * Build (G5, Mac OS X 10.5, Xcode 3.1, in ~/osx360-build/input/):
 *   gcc -std=c99 -Wall -Wextra -arch ppc -mmacosx-version-min=10.4 -isysroot /Developer/SDKs/MacOSX10.4u.sdk \
 *     -framework IOKit -framework CoreFoundation -o usbdesc usbdesc.c
 */
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOCFPlugIn.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/usb/IOUSBLib.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static void watchdog(int sig) {
  static const char m[] = "usbdesc: watchdog: 10 s passed, exit 3\n";
  (void)sig;
  write(1, m, sizeof m - 1);
  _exit(3);
}

static const char *typeName(UInt8 t) {
  switch (t) {
    case 1: return "device";
    case 2: return "configuration";
    case 3: return "string";
    case 4: return "interface";
    case 5: return "endpoint";
    case 11: return "assoc";
    case 0x21: return "class (0x21)";
    default: return "other";
  }
}

static void hex(const UInt8 *p, unsigned n) {
  unsigned i;
  for (i = 0; i < n; i++) printf("%s%02x", i ? " " : "", p[i]);
}

/* Walks one configuration descriptor of `total` bytes. Returns the number of bytes walked, or -1 on a bad descriptor. */
static int walk(const UInt8 *p, unsigned total) {
  static const char *xfer[] = {"control", "isochronous", "bulk", "interrupt"};
  unsigned off = 0, ifs = 0, eps = 0, others = 0;
  while (off < total) {
    UInt8 len = p[off], type;
    if (len < 2 || off + len > total) {
      printf("walk: bad descriptor at offset %u (length %u, %u bytes left)\n", off, len, total - off);
      return -1;
    }
    type = p[off + 1];
    printf("  @%3u len %2u type 0x%02x %-13s ", off, len, type, typeName(type));
    if (type == 2 && len >= 9) {
      printf("wTotalLength %u, interfaces %u, value %u, iConfiguration %u, attributes 0x%02x, max power %u mA",
             p[off + 2] | (p[off + 3] << 8), p[off + 4], p[off + 5], p[off + 6], p[off + 7], p[off + 8] * 2);
    } else if (type == 4 && len >= 9) {
      ifs++;
      printf("interface %u alt %u, endpoints %u, class %u subclass %u protocol %u, iInterface %u", p[off + 2], p[off + 3],
             p[off + 4], p[off + 5], p[off + 6], p[off + 7], p[off + 8]);
    } else if (type == 5 && len >= 7) {
      UInt8 a = p[off + 2];
      eps++;
      printf("endpoint 0x%02x (%u %s), %s, max packet %u, interval %u", a, a & 0x0f, (a & 0x80) ? "in" : "out",
             xfer[p[off + 3] & 3], p[off + 4] | (p[off + 5] << 8), p[off + 6]);
    } else {
      others++;
      printf("bytes ");
      hex(p + off, len);
    }
    printf("\n");
    off += len;
  }
  printf("walk: %u bytes; %u interface, %u endpoint and %u other descriptors\n", off, ifs, eps, others);
  return (int)off;
}

/* Prints one device. Returns 0 when every configuration printed and walked to its wTotalLength, else 2. */
static int printDevice(io_service_t svc) {
  IOCFPlugInInterface **plug = NULL;
  IOUSBDeviceInterface **dev = NULL;
  SInt32 score = 0;
  IOReturn kr;
  UInt8 cls = 0, sub = 0, proto = 0, speed = 0, ncfg = 0, i;
  UInt16 vendor = 0, product = 0, release = 0;
  USBDeviceAddress addr = 0;
  UInt32 loc = 0, power = 0;
  int rc = 0;

  printf("step: create the IOUSBLib device interface (no open)\n");
  kr = IOCreatePlugInInterfaceForService(svc, kIOUSBDeviceUserClientTypeID, kIOCFPlugInInterfaceID, &plug, &score);
  if (kr != kIOReturnSuccess || plug == NULL) {
    printf("usbdesc: IOCreatePlugInInterfaceForService: 0x%08x\n", kr);
    return 2;
  }
  kr = (*plug)->QueryInterface(plug, CFUUIDGetUUIDBytes(kIOUSBDeviceInterfaceID), (LPVOID *)&dev);
  (*plug)->Release(plug);
  if (kr != kIOReturnSuccess || dev == NULL) {
    printf("usbdesc: QueryInterface: 0x%08x\n", kr);
    return 2;
  }

  printf("step: the device's fields as IOUSBFamily holds them\n");
  (*dev)->GetDeviceVendor(dev, &vendor);
  (*dev)->GetDeviceProduct(dev, &product);
  (*dev)->GetDeviceReleaseNumber(dev, &release);
  (*dev)->GetDeviceClass(dev, &cls);
  (*dev)->GetDeviceSubClass(dev, &sub);
  (*dev)->GetDeviceProtocol(dev, &proto);
  (*dev)->GetDeviceSpeed(dev, &speed);
  (*dev)->GetDeviceAddress(dev, &addr);
  (*dev)->GetLocationID(dev, &loc);
  (*dev)->GetDeviceBusPowerAvailable(dev, &power);
  (*dev)->GetNumberOfConfigurations(dev, &ncfg);
  printf("device %04x:%04x release 0x%04x class %u subclass %u protocol %u speed %s address %u location 0x%08lx "
         "bus power %lu mA configurations %u\n",
         vendor, product, release, cls, sub, proto, speed == 0 ? "low" : speed == 1 ? "full" : speed == 2 ? "high" : "?",
         addr, (unsigned long)loc, (unsigned long)power * 2, ncfg);

  for (i = 0; i < ncfg; i++) {
    IOUSBConfigurationDescriptorPtr c = NULL;
    unsigned total;
    int walked;
    printf("step: configuration descriptor index %u from IOUSBFamily's copy\n", i);
    kr = (*dev)->GetConfigurationDescriptorPtr(dev, i, &c);
    if (kr != kIOReturnSuccess || c == NULL) {
      printf("usbdesc: GetConfigurationDescriptorPtr(%u): 0x%08x\n", i, kr);
      rc = 2;
      continue;
    }
    total = USBToHostWord(c->wTotalLength);
    printf("configuration index %u: %u bytes\nraw: ", i, total);
    hex((const UInt8 *)c, total);
    printf("\n");
    walked = walk((const UInt8 *)c, total);
    if (walked != (int)total) {
      printf("check: walk %d bytes against wTotalLength %u: FAIL\n", walked, total);
      rc = 2;
    } else {
      printf("check: walk %d bytes = wTotalLength %u: ok\n", walked, total);
    }
  }
  (*dev)->Release(dev);
  return rc;
}

int main(int argc, char **argv) {
  long vid = 0x045e, pid = 0x02aa;
  CFMutableDictionaryRef match;
  CFNumberRef n;
  SInt32 v;
  io_iterator_t it = 0;
  io_service_t svc;
  int found = 0, rc = 0;
  kern_return_t kr;

  setvbuf(stdout, NULL, _IONBF, 0);
  if (argc == 3) {
    vid = strtol(argv[1], NULL, 0);
    pid = strtol(argv[2], NULL, 0);
  } else if (argc != 1) {
    fprintf(stderr, "usage: usbdesc [VENDOR PRODUCT]\n");
    return 2;
  }
  signal(SIGALRM, watchdog);
  alarm(10);
  printf("usbdesc: %04lx:%04lx; read only: no open, no configuration, no device request, no strings\n", vid, pid);

  match = IOServiceMatching(kIOUSBDeviceClassName);
  if (match == NULL) {
    printf("usbdesc: IOServiceMatching failed\n");
    return 2;
  }
  v = (SInt32)vid;
  n = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt32Type, &v);
  CFDictionarySetValue(match, CFSTR(kUSBVendorID), n);
  CFRelease(n);
  v = (SInt32)pid;
  n = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt32Type, &v);
  CFDictionarySetValue(match, CFSTR(kUSBProductID), n);
  CFRelease(n);

  printf("step: find the device in the I/O Registry\n");
  kr = IOServiceGetMatchingServices(kIOMasterPortDefault, match, &it); /* consumes `match` */
  if (kr != KERN_SUCCESS) {
    printf("usbdesc: IOServiceGetMatchingServices: 0x%08x\n", kr);
    return 2;
  }
  while ((svc = IOIteratorNext(it)) != 0) {
    int r;
    found++;
    printf("device %d:\n", found);
    r = printDevice(svc);
    if (r > rc) rc = r;
    IOObjectRelease(svc);
  }
  IOObjectRelease(it);
  alarm(0);
  if (found == 0) {
    printf("usbdesc: no device %04lx:%04lx\n", vid, pid);
    return 1;
  }
  if (rc == 0 && found > 1) rc = 4;
  printf("usbdesc: done, %d device%s, exit %d\n", found, found == 1 ? "" : "s", rc);
  return rc;
}
