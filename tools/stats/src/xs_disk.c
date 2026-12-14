/*
 * XenonStats: the disk source.
 *
 * Space: statfs("/"), one system call. Throughput: the read and write byte
 * counters of the IOBlockStorageDriver above the device of "/", from its
 * public registry property "Statistics" (keys "Bytes (Read)" and
 * "Bytes (Write)", 64 bits; named in IOKit/storage/IOBlockStorageDriver.h
 * as kIOBlockStorageDriverStatisticsKey and its BytesRead and BytesWritten
 * keys). The driver is found once at the start; if there is none, or it
 * publishes no statistics, the throughput is XS_MISSING. Read only. Sampled
 * every 30 s (DESIGN.md, 4); the property read makes and frees a few
 * CoreFoundation objects each time.
 */

#include <errno.h>
#include <string.h>
#include <sys/param.h>
#include <sys/mount.h>

#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/IOBSD.h>

#include "xs_sources.h"

#define XS_DISK_STATISTICS  "Statistics"
#define XS_DISK_READ        "Bytes (Read)"
#define XS_DISK_WRITE       "Bytes (Write)"
#define XS_DISK_MAX_DEPTH   16

static unsigned int xs_bytes_to_mb(unsigned long long bytes) {
  return (unsigned int) ((bytes + (1ULL << 19)) >> 20);   // rounded
}

int xs_disk_open(xs_disk *d) {
  struct statfs           fs;
  const char              *device;
  CFMutableDictionaryRef  match;
  io_registry_entry_t     entry;
  io_registry_entry_t     parent;
  int                     depth;

  memset(d, 0, sizeof(*d));
  d->status      = XS_WARMING;
  d->rate_status = XS_WARMING;

  if (statfs("/", &fs) != 0) {
    return -1;   // the first sample says XS_FAILED
  }
  device = fs.f_mntfromname;
  if (strncmp(device, "/dev/", 5) == 0) {
    device += 5;
  }
  strlcpy(d->device, device, sizeof(d->device));

  // The media of "/", then up the service plane to its block storage driver.
  match = IOBSDNameMatching(kIOMasterPortDefault, 0, d->device);
  if (match == NULL) {
    return 0;
  }
  entry = IOServiceGetMatchingService(kIOMasterPortDefault, match);   // takes match
  for (depth = 0; (entry != 0) && (depth < XS_DISK_MAX_DEPTH); depth++) {
    if (IOObjectConformsTo(entry, "IOBlockStorageDriver")) {
      d->driver = entry;
      return 0;
    }
    if (IORegistryEntryGetParentEntry(entry, kIOServicePlane, &parent) != KERN_SUCCESS) {
      parent = 0;
    }
    IOObjectRelease(entry);
    entry = parent;
  }
  if (entry != 0) {
    IOObjectRelease(entry);
  }
  return 0;
}

static int xs_disk_counter(CFDictionaryRef stats, CFStringRef key, unsigned long long *value) {
  CFTypeRef number = CFDictionaryGetValue(stats, key);
  SInt64    n = 0;

  if ((number == NULL) || (CFGetTypeID(number) != CFNumberGetTypeID()) ||
      !CFNumberGetValue((CFNumberRef) number, kCFNumberSInt64Type, &n) || (n < 0)) {
    return 0;
  }
  *value = (unsigned long long) n;
  return 1;
}

xs_status xs_disk_sample(xs_disk *d) {
  struct statfs       fs;
  unsigned long long  blockSize;
  unsigned long long  read = 0;
  unsigned long long  written = 0;
  CFTypeRef           stats;
  int                 present = 0;

  if (statfs("/", &fs) != 0) {
    d->status = XS_FAILED;
    d->error  = errno;
  } else {
    blockSize   = (unsigned long long) fs.f_bsize;
    d->total_mb = xs_bytes_to_mb((unsigned long long) fs.f_blocks * blockSize);
    d->free_mb  = xs_bytes_to_mb((unsigned long long) fs.f_bavail * blockSize);
    d->used_mb  = xs_bytes_to_mb((unsigned long long) (fs.f_blocks - fs.f_bfree) * blockSize);
    d->status   = XS_OK;
    d->error    = 0;
  }

  if (d->driver != 0) {
    stats = IORegistryEntryCreateCFProperty(d->driver, CFSTR(XS_DISK_STATISTICS), kCFAllocatorDefault, 0);
    if (stats != NULL) {
      if (CFGetTypeID(stats) == CFDictionaryGetTypeID()) {
        present = xs_disk_counter((CFDictionaryRef) stats, CFSTR(XS_DISK_READ), &read) &&
                  xs_disk_counter((CFDictionaryRef) stats, CFSTR(XS_DISK_WRITE), &written);
      }
      CFRelease(stats);
    }
  }
  xs_disk_update_rate(d, present, read, written, xs_now());
  return d->status;
}

xs_status xs_disk_update_rate(xs_disk *d, int present, unsigned long long read,
                              unsigned long long written, double now) {
  double elapsed;

  if (!present) {
    d->rate_status = XS_MISSING;
    d->have_last   = 0;
    d->read_bps    = 0;
    d->write_bps   = 0;
    return d->rate_status;
  }

  d->read_total  = read;
  d->write_total = written;

  if (!d->have_last || (read < d->last_read) || (written < d->last_write)) {
    // The first read, or the counters started again (a new driver): start over.
    d->last_read   = read;
    d->last_write  = written;
    d->last_time   = now;
    d->have_last   = 1;
    d->rate_status = XS_WARMING;
    return d->rate_status;
  }

  elapsed = now - d->last_time;
  if (elapsed < 0.5) {
    return d->rate_status;
  }

  d->read_bps    = (unsigned int) (((double) (read - d->last_read) / elapsed) + 0.5);
  d->write_bps   = (unsigned int) (((double) (written - d->last_write) / elapsed) + 0.5);
  d->last_read   = read;
  d->last_write  = written;
  d->last_time   = now;
  d->rate_status = XS_OK;
  return d->rate_status;
}

void xs_disk_close(xs_disk *d) {
  if (d->driver != 0) {
    IOObjectRelease(d->driver);
    d->driver = 0;
  }
}
