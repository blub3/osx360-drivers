/*
 * xenos_null2d.c
 * XenosNull2D: a 2D plug-in (IOGraphicsAcceleratorInterface) that is there and does nothing (GPU plan step
 * 4.2d). IOPSAllocateBlitEngine gets its engine; every operation answers kIOReturnUnsupported, so the caller
 * takes its software path. Every slot of the interface is filled: CoreGraphics calls the beam position at
 * startup, and an empty slot crashes WindowServer.
 *
 * Only for XenonFramebufferTest. Log: one file per process in /var/tmp, one write() per line, bounded:
 *   X2D 1 <pid> <program>
 *   C <seq> <us> <thread> <slot> <words>        a call; the words are its first arguments in hex
 *   L <seq> <us> <thread> <slot> <count>        further calls are only counted, at each doubling
 */

#include <CoreFoundation/CoreFoundation.h>
#include <CoreFoundation/CFPlugInCOM.h>
#include <IOKit/graphics/IOGraphicsInterface.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <libkern/OSAtomic.h>
#include <mach-o/dyld.h>
#include <pthread.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>

#ifndef XENOS_NULL2D_CLASS
#define XENOS_NULL2D_CLASS "XenonFramebufferTest"
#endif
#ifndef XENOS_NULL2D_LOG_DIR
#define XENOS_NULL2D_LOG_DIR "/var/tmp"
#endif

/* ChatGPT measured these on Tiger (32d83c4:gpu/lab/gpu-fb-blit-beam/XenosBlitABI.h); the SDK's structure must
   have the same. */
#define XENOS_NULL2D_CHECK(name, condition) typedef char xenos_null2d_check_##name[(condition) ? 1 : -1]
XENOS_NULL2D_CHECK(probe, offsetof(IOGraphicsAcceleratorInterface, Probe) == 0x14);
XENOS_NULL2D_CHECK(sync, offsetof(IOGraphicsAcceleratorInterface, Synchronize) == 0x34);
XENOS_NULL2D_CHECK(beam, offsetof(IOGraphicsAcceleratorInterface, GetBeamPosition) == 0x38);
XENOS_NULL2D_CHECK(surface, offsetof(IOGraphicsAcceleratorInterface, AllocateSurface) == 0x3c);
XENOS_NULL2D_CHECK(destination, offsetof(IOGraphicsAcceleratorInterface, SetDestination) == 0x50);
XENOS_NULL2D_CHECK(blitter, offsetof(IOGraphicsAcceleratorInterface, GetBlitter) == 0x54);
XENOS_NULL2D_CHECK(wait, offsetof(IOGraphicsAcceleratorInterface, WaitComplete) == 0x58);
XENOS_NULL2D_CHECK(size, sizeof(IOGraphicsAcceleratorInterface) == 0x5c + 24 * 4);

enum { kCallLines = 512, kLines = 5000, kSlots = 64 };

typedef struct {
  const IOGraphicsAcceleratorInterface *interface;
  int32_t references;
  CFUUIDRef factory;
} XenosNull2D;

static const IOGraphicsAcceleratorInterface table;
static pthread_once_t once = PTHREAD_ONCE_INIT;
static int logFile = -1, logPid;
static int32_t sequence, counts[kSlots];
static struct timeval start;

static void openLog(void) {
  char path[128], program[512], text[640];
  uint32_t size = sizeof program;
  unsigned attempt;
  int length;
  gettimeofday(&start, NULL);
  logPid = getpid();
  for (attempt = 0; attempt < 16 && logFile < 0; attempt++) {
    snprintf(path, sizeof path, XENOS_NULL2D_LOG_DIR "/xenos-2d.%d.%u.log", logPid, attempt);
    logFile = open(path, O_WRONLY | O_CREAT | O_EXCL | O_APPEND | O_NOFOLLOW, 0644);
  }
  if (logFile < 0)
    return;
  fcntl(logFile, F_SETFD, FD_CLOEXEC);
  if (_NSGetExecutablePath(program, &size))
    strcpy(program, "?");
  length = snprintf(text, sizeof text, "X2D 1 %d %s\n", logPid, program);
  (void)write(logFile, text, (size_t)length);
}

/* slot: the offset in the interface / 4, or 0 for the factory, 60 and up for the blitters. */
static void called(unsigned slot, unsigned words, uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
  int saved = errno;
  struct timeval now;
  char text[200];
  uint32_t list[4] = {a, b, c, d};
  int32_t count, number;
  int length;
  unsigned i;
  pthread_once(&once, openLog);
  if (logFile < 0 || getpid() != logPid || slot >= kSlots) {
    errno = saved;
    return;
  }
  count = OSAtomicIncrement32(&counts[slot]);
  if (count > kCallLines && (count & (count - 1)) != 0) {
    errno = saved;
    return;
  }
  number = OSAtomicIncrement32(&sequence);
  if (number <= kLines) {
    gettimeofday(&now, NULL);
    length = snprintf(text, sizeof text, "%c %d %u %x %u", count > kCallLines ? 'L' : 'C', (int)number,
                      (unsigned)((uint32_t)(now.tv_sec - start.tv_sec) * 1000000U + (uint32_t)now.tv_usec -
                                 (uint32_t)start.tv_usec),
                      (unsigned)(uintptr_t)pthread_self(), slot * 4);
    if (count > kCallLines)
      length += snprintf(text + length, sizeof text - (size_t)length, " %d", (int)count);
    else
      for (i = 0; i < words; i++)
        length += snprintf(text + length, sizeof text - (size_t)length, " %x", (unsigned)list[i]);
    text[length++] = '\n';
    (void)write(logFile, text, (size_t)length);
  }
  errno = saved;
}
#define SLOT(field) ((unsigned)(offsetof(IOGraphicsAcceleratorInterface, field) / 4))
#define ID(x) ((uint32_t)(uintptr_t)(x))

static HRESULT queryInterface(void *self, REFIID iid, LPVOID *out) {
  CFUUIDRef wanted = CFUUIDCreateFromUUIDBytes(NULL, iid);
  int known = CFEqual(wanted, kIOGraphicsAcceleratorInterfaceID) || CFEqual(wanted, IUnknownUUID) ||
              CFEqual(wanted, kIOCFPlugInInterfaceID);
  CFRelease(wanted);
  called(SLOT(QueryInterface), 1, (uint32_t)known, 0, 0, 0);
  if (out == NULL)
    return E_POINTER;
  *out = NULL;
  if (!known)
    return E_NOINTERFACE;
  OSAtomicIncrement32(&((XenosNull2D *)self)->references);
  *out = self;
  return S_OK;
}

static ULONG addRef(void *self) {
  called(SLOT(AddRef), 0, 0, 0, 0, 0);
  return (ULONG)OSAtomicIncrement32(&((XenosNull2D *)self)->references);
}

static ULONG releaseRef(void *self) {
  XenosNull2D *plugin = (XenosNull2D *)self;
  int32_t left = OSAtomicDecrement32(&plugin->references);
  called(SLOT(Release), 1, (uint32_t)left, 0, 0, 0);
  if (left == 0) {
    CFPlugInRemoveInstanceForFactory(plugin->factory);
    CFRelease(plugin->factory);
    free(plugin);
  }
  return (ULONG)left;
}

/* IOObjectConformsTo from the IOKit the caller has loaded anyway; not linked, so the plug-in needs only
   libSystem and CoreFoundation. */
static int isOurs(io_service_t service) {
  typedef boolean_t (*ConformsTo)(io_object_t, const io_name_t);
  ConformsTo conforms = (ConformsTo)dlsym(RTLD_DEFAULT, "IOObjectConformsTo");
  return service != 0 && conforms != NULL && conforms(service, XENOS_NULL2D_CLASS);
}

static IOReturn probe(void *self, CFDictionaryRef properties, io_service_t service, SInt32 *order) {
  int ours = isOurs(service);
  (void)self; (void)properties;
  called(SLOT(Probe), 2, service, (uint32_t)ours, 0, 0);
  if (!ours || order == NULL)
    return kIOReturnUnsupported;
  *order = 100;
  return kIOReturnSuccess;
}

static IOReturn startService(void *self, CFDictionaryRef properties, io_service_t service) {
  int ours = isOurs(service);
  (void)self; (void)properties;
  called(SLOT(Start), 2, service, (uint32_t)ours, 0, 0);
  return ours ? kIOReturnSuccess : kIOReturnUnsupported;
}

static IOReturn stopService(void *self) {
  (void)self;
  called(SLOT(Stop), 0, 0, 0, 0, 0);
  return kIOReturnSuccess;
}

static IOReturn reset(void *self, IOOptionBits options) {
  (void)self;
  called(SLOT(Reset), 1, options, 0, 0, 0);
  return kIOReturnSuccess;
}

static IOReturn copyCapabilities(void *self, FourCharCode select, CFTypeRef *capabilities) {
  (void)self;
  called(SLOT(CopyCapabilities), 1, select, 0, 0, 0);
  if (capabilities != NULL)
    *capabilities = NULL;
  return kIOReturnUnsupported;
}

static IOReturn getBlitProc(void *self, IOOptionBits options, IOBlitType type, IOBlitSourceDestType kind,
                            IOBlitProcPtr *proc) {
  (void)self;
  called(SLOT(GetBlitProc), 3, options, type, kind, 0);
  if (proc != NULL)
    *proc = NULL;
  return kIOReturnUnsupported;
}

static IOReturn flush(void *self, IOOptionBits options) {
  (void)self;
  called(SLOT(Flush), 1, options, 0, 0, 0);
  return kIOReturnSuccess;
}

static IOReturn waitForCompletion(void *self, IOOptionBits options, IOBlitCompletionToken token) {
  (void)self;
  called(SLOT(WaitForCompletion), 2, options, (uint32_t)token, 0, 0);
  return kIOReturnSuccess;
}

static IOReturn synchronize(void *self, UInt32 options, UInt32 x, UInt32 y, UInt32 w, UInt32 h) {
  (void)self; (void)h;
  called(SLOT(Synchronize), 4, options, x, y, w);
  return kIOReturnUnsupported;
}

static IOReturn getBeamPosition(void *self, IOOptionBits options, SInt32 *position) {
  (void)self; (void)position;
  called(SLOT(GetBeamPosition), 1, options, 0, 0, 0);
  return kIOReturnUnsupported;
}

static IOReturn allocateSurface(void *self, IOOptionBits options, IOBlitSurface *surface, void *cgsSurface) {
  (void)self;
  called(SLOT(AllocateSurface), 3, options, ID(surface), ID(cgsSurface), 0);
  return kIOReturnUnsupported;
}

static IOReturn freeSurface(void *self, IOOptionBits options, IOBlitSurface *surface) {
  (void)self;
  called(SLOT(FreeSurface), 2, options, ID(surface), 0, 0);
  return kIOReturnUnsupported;
}

static IOReturn lockSurface(void *self, IOOptionBits options, IOBlitSurface *surface, vm_address_t *address) {
  (void)self; (void)address;
  called(SLOT(LockSurface), 2, options, ID(surface), 0, 0);
  return kIOReturnUnsupported;
}

static IOReturn unlockSurface(void *self, IOOptionBits options, IOBlitSurface *surface, IOOptionBits *swapFlags) {
  (void)self; (void)swapFlags;
  called(SLOT(UnlockSurface), 2, options, ID(surface), 0, 0);
  return kIOReturnUnsupported;
}

static IOReturn swapSurface(void *self, IOOptionBits options, IOBlitSurface *surface, IOOptionBits *swapFlags) {
  (void)self; (void)swapFlags;
  called(SLOT(SwapSurface), 2, options, ID(surface), 0, 0);
  return kIOReturnUnsupported;
}

static IOReturn setDestination(void *self, IOOptionBits options, IOBlitSurface *surface) {
  (void)self;
  called(SLOT(SetDestination), 2, options, ID(surface), 0, 0);
  return options == kIOBlitFramebufferDestination && surface == NULL ? kIOReturnSuccess : kIOReturnUnsupported;
}

/* The blitters: they refuse every operation and touch nothing. */
static IOReturn refuseFill(void *self, IOOptionBits options, IOBlitType type, IOBlitSourceType kind,
                           IOBlitOperation *operation, void *source) {
  (void)self; (void)operation; (void)source;
  called(60, 3, options, type, kind, 0);
  return kIOReturnUnsupported;
}

static IOReturn refuseCopy(void *self, IOOptionBits options, IOBlitType type, IOBlitSourceType kind,
                           IOBlitOperation *operation, void *source) {
  (void)self; (void)operation; (void)source;
  called(61, 3, options, type, kind, 0);
  return kIOReturnUnsupported;
}

static IOReturn refuseCopyRegion(void *self, IOOptionBits options, IOBlitType type, IOBlitSourceType kind,
                                 IOBlitOperation *operation, void *source) {
  (void)self; (void)operation; (void)source;
  called(62, 3, options, type, kind, 0);
  return kIOReturnUnsupported;
}

/* What IOPSAllocateBlitEngine asks for (disassembly): copy rectangles, solid fill, copy region. */
static IOReturn getBlitter(void *self, IOOptionBits options, IOBlitType type, IOBlitSourceType kind,
                           IOBlitterPtr *blitter) {
  IOBlitterPtr found = NULL;
  (void)self;
  called(SLOT(GetBlitter), 3, options, type, kind, 0);
  if (blitter == NULL)
    return kIOReturnBadArgument;
  if (type == kIOBlitTypeRects && kind == kIOBlitSourceSolid)
    found = refuseFill;
  else if (type == kIOBlitTypeCopyRects && (kind == kIOBlitSourceDefault || kind == kIOBlitSourceFramebuffer))
    found = refuseCopy;
  else if (type == kIOBlitTypeCopyRegion && kind == kIOBlitSourceFramebuffer)
    found = refuseCopyRegion;
  *blitter = found;
  return found != NULL ? kIOReturnSuccess : kIOReturnUnsupported;
}

static IOReturn waitComplete(void *self, IOOptionBits options) {
  (void)self;
  called(SLOT(WaitComplete), 1, options, 0, 0, 0);
  return kIOReturnSuccess;
}

/* The 24 reserved slots: never empty, whatever a future caller does. */
static IOReturn reserved(void *self) {
  (void)self;
  called(63, 0, 0, 0, 0, 0);
  return kIOReturnUnsupported;
}

static const IOGraphicsAcceleratorInterface table = {
  NULL, queryInterface, addRef, releaseRef,
  kCurrentGraphicsInterfaceVersion, kCurrentGraphicsInterfaceRevision, probe, startService, stopService,
  reset, copyCapabilities, getBlitProc, flush, waitForCompletion, synchronize, getBeamPosition, allocateSurface,
  freeSurface, lockSurface, unlockSurface, swapSurface, setDestination, getBlitter, waitComplete,
  {reserved, reserved, reserved, reserved, reserved, reserved, reserved, reserved, reserved, reserved, reserved,
   reserved, reserved, reserved, reserved, reserved, reserved, reserved, reserved, reserved, reserved, reserved,
   reserved, reserved}
};

#define FACTORY_UUID CFUUIDGetConstantUUIDWithBytes(NULL, 0x3b, 0x0c, 0x7d, 0x52, 0x6a, 0x41, 0x4e, 0x0d, \
    0x9c, 0x58, 0x1f, 0x2a, 0x7e, 0x6d, 0x4c, 0x90)

/* CFPlugIn's factory (the only exported symbol). */
void *XenosNull2DFactory(CFAllocatorRef allocator, CFUUIDRef type) {
  XenosNull2D *plugin;
  (void)allocator;
  called(0, 1, type != NULL && CFEqual(type, kIOGraphicsAcceleratorTypeID), 0, 0, 0);
  if (type == NULL || !CFEqual(type, kIOGraphicsAcceleratorTypeID))
    return NULL;
  plugin = (XenosNull2D *)calloc(1, sizeof *plugin);
  if (plugin == NULL)
    return NULL;
  plugin->interface = &table;
  plugin->references = 1;
  plugin->factory = (CFUUIDRef)CFRetain(FACTORY_UUID);
  CFPlugInAddInstanceForFactory(plugin->factory);
  return plugin;
}
