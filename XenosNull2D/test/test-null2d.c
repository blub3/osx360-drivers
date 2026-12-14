/*
 * test-null2d.c
 * XenosNull2D on the G5, loaded through CFPlugIn as IOKit does it, and once directly: every slot is called and
 * must answer. test-null2d BUNDLE.plugin ours|other   (ours: built for IOFramebuffer, the G5's own framebuffer
 * stands in for the Xbox's; other: built for XenonFramebufferTest, so the G5's framebuffer is refused)
 */

#include <CoreFoundation/CoreFoundation.h>
#include <CoreFoundation/CFPlugInCOM.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/IOCFPlugIn.h>
#include <IOKit/graphics/IOGraphicsInterface.h>
#include <dlfcn.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define FACTORY CFUUIDGetConstantUUIDWithBytes(NULL, 0x3b, 0x0c, 0x7d, 0x52, 0x6a, 0x41, 0x4e, 0x0d, \
    0x9c, 0x58, 0x1f, 0x2a, 0x7e, 0x6d, 0x4c, 0x90)

static unsigned checks, failures;

static void check(int ok, const char *what) {
  checks++;
  if (!ok && failures++ < 20)
    printf("FAIL %s\n", what);
}

static io_service_t framebuffer(void) {
  io_iterator_t iterator;
  io_service_t service = 0;
  if (IOServiceGetMatchingServices(kIOMasterPortDefault, IOServiceMatching("IOFramebuffer"), &iterator) == 0)
    service = IOIteratorNext(iterator);
  return service;
}

/* Calls every slot on the instance. interface(self) is (*instance)->slot(instance, ...). */
static void everything(IOGraphicsAcceleratorInterface **p, int ours, io_service_t service) {
  IOGraphicsAcceleratorInterface *i = *p;
  void *const *slots = (void *const *)i;
  SInt32 order = -1, beam = -1;
  CFTypeRef capabilities = (CFTypeRef)1;
  IOBlitProcPtr proc = (IOBlitProcPtr)1;
  IOBlitterPtr fill = NULL, copy = NULL, region = NULL, memory = (IOBlitterPtr)1, unknown = (IOBlitterPtr)1;
  IOBlitSurface surface;
  vm_address_t address = 7;
  IOOptionBits flags = 7;
  IOBlitOperation operation;
  LPVOID other = NULL;
  unsigned s;
  memset(&surface, 0, sizeof surface);
  memset(&operation, 0, sizeof operation);

  /* No empty slot, reserved ones included (the first word of the table is COM's reserved one). */
  for (s = 1; s < sizeof *i / 4; s++)
    if (s != 4)                        /* version and revision: numbers */
      check(slots[s] != NULL, "empty slot");
  check(i->version == 1 && i->revision == 2, "version");

  errno = 1234;
  check((*p)->Probe(p, NULL, service, &order) == (ours ? kIOReturnSuccess : kIOReturnUnsupported), "probe");
  check(ours ? order == 100 : order == -1, "probe order");
  check((*p)->Probe(p, NULL, 0, &order) == kIOReturnUnsupported, "probe of nothing");
  check((*p)->Probe(p, NULL, service, NULL) == kIOReturnUnsupported, "probe without order");
  check((*p)->Start(p, NULL, service) == (ours ? kIOReturnSuccess : kIOReturnUnsupported), "start");
  check((*p)->Start(p, NULL, 0) == kIOReturnUnsupported, "start of nothing");
  check((*p)->Reset(p, 3) == kIOReturnSuccess, "reset");
  check((*p)->CopyCapabilities(p, 'cspc', &capabilities) == kIOReturnUnsupported && capabilities == NULL, "capabilities");
  check((*p)->CopyCapabilities(p, 'cspc', NULL) == kIOReturnUnsupported, "capabilities without output");
  check((*p)->GetBlitProc(p, 0, 1, 1, &proc) == kIOReturnUnsupported && proc == NULL, "blit proc");
  check((*p)->GetBlitProc(p, 0, 1, 1, NULL) == kIOReturnUnsupported, "blit proc without output");
  check((*p)->Flush(p, 0) == kIOReturnSuccess, "flush");
  check((*p)->WaitForCompletion(p, 0, 5) == kIOReturnSuccess, "wait for completion");
  check((*p)->Synchronize(p, 1, 2, 3, 4, 5) == kIOReturnUnsupported, "synchronize");
  check((*p)->GetBeamPosition(p, 0, &beam) == kIOReturnUnsupported && beam == -1, "beam position");
  check((*p)->GetBeamPosition(p, 0, NULL) == kIOReturnUnsupported, "beam position without output");
  check((*p)->AllocateSurface(p, 1, &surface, (void *)9) == kIOReturnUnsupported, "allocate surface");
  check((*p)->FreeSurface(p, 0, &surface) == kIOReturnUnsupported, "free surface");
  check((*p)->LockSurface(p, 0, &surface, &address) == kIOReturnUnsupported && address == 7, "lock surface");
  check((*p)->UnlockSurface(p, 0, &surface, &flags) == kIOReturnUnsupported && flags == 7, "unlock surface");
  check((*p)->SwapSurface(p, 0, &surface, &flags) == kIOReturnUnsupported, "swap surface");
  check((*p)->SetDestination(p, kIOBlitFramebufferDestination, NULL) == kIOReturnSuccess, "destination: framebuffer");
  check((*p)->SetDestination(p, kIOBlitFramebufferDestination, &surface) == kIOReturnUnsupported, "destination: surface given");
  check((*p)->SetDestination(p, kIOBlitSurfaceDestination, NULL) == kIOReturnUnsupported, "destination: surface kind");

  /* What IOPSAllocateBlitEngine asks for, in its order. */
  check((*p)->GetBlitter(p, kIOBlitAllOptions, kIOBlitTypeCopyRects, 0, &copy) == kIOReturnSuccess && copy != NULL, "blitter: copy");
  check((*p)->GetBlitter(p, kIOBlitAllOptions, kIOBlitTypeRects, kIOBlitSourceSolid, &fill) == kIOReturnSuccess && fill != NULL, "blitter: fill");
  check((*p)->GetBlitter(p, kIOBlitAllOptions, kIOBlitTypeCopyRegion, kIOBlitSourceFramebuffer, &region) == kIOReturnSuccess && region != NULL, "blitter: region");
  check((*p)->GetBlitter(p, kIOBlitAllOptions, kIOBlitTypeCopyRects, kIOBlitSourceMemory, &memory) == kIOReturnUnsupported && memory == NULL, "blitter: memory source refused");
  check((*p)->GetBlitter(p, 0, kIOBlitTypeLines, 0, &unknown) == kIOReturnUnsupported && unknown == NULL, "blitter: lines refused");
  check((unknown = (IOBlitterPtr)1, (*p)->GetBlitter(p, 0, kIOBlitTypeRects, kIOBlitSourceFramebuffer, &unknown)) == kIOReturnUnsupported && unknown == NULL, "blitter: fill from the framebuffer refused");
  check((*p)->GetBlitter(p, 0, kIOBlitTypeCopyRects | kIOBlitBlendOperation, 0, &unknown) == kIOReturnUnsupported && unknown == NULL, "blitter: blend refused");
  check((*p)->GetBlitter(p, 0, kIOBlitTypeRects, kIOBlitSourceSolid, NULL) == kIOReturnBadArgument, "blitter without output");
  if (copy) check(copy(p, 0, kIOBlitTypeCopyRects, 0, &operation, NULL) == kIOReturnUnsupported, "copy refuses");
  if (fill) check(fill(p, 0, kIOBlitTypeRects, kIOBlitSourceSolid, &operation, NULL) == kIOReturnUnsupported, "fill refuses");
  if (region) check(region(p, 0, kIOBlitTypeCopyRegion, kIOBlitSourceFramebuffer, &operation, NULL) == kIOReturnUnsupported, "region refuses");
  check(copy != fill && fill != region && copy != region, "three different blitters");
  check((*p)->WaitComplete(p, kIOBlitWaitAll) == kIOReturnSuccess, "wait complete");
  for (s = 0; s < 24; s++)
    check(((IOReturn (*)(void *))i->__gaInterfaceReserved[s])(p) == kIOReturnUnsupported, "reserved slot");
  check((*p)->Stop(p) == kIOReturnSuccess, "stop");
  check(errno == 1234, "errno");

  check((*p)->QueryInterface(p, CFUUIDGetUUIDBytes(kIOGraphicsAcceleratorInterfaceID), &other) == S_OK && other == p, "query: graphics");
  check((*p)->Release(p) == 1, "release after query");
  check((*p)->QueryInterface(p, CFUUIDGetUUIDBytes(FACTORY), &other) == E_NOINTERFACE && other == NULL, "query: unknown");
  check((*p)->QueryInterface(p, CFUUIDGetUUIDBytes(IUnknownUUID), NULL) == E_POINTER, "query without output");
  check((*p)->AddRef(p) == 2, "add ref");
  check((*p)->Release(p) == 1, "release");
}

int main(int argc, char **argv) {
  CFURLRef url;
  CFPlugInRef plugin;
  CFArrayRef factories;
  IOGraphicsAcceleratorInterface **direct, **instance;
  void *library;
  void *(*factory)(CFAllocatorRef, CFUUIDRef);
  char path[1024];
  int ours = argc > 2 && !strcmp(argv[2], "ours");
  io_service_t service = framebuffer();
  alarm(30);
  if (argc != 3 || service == 0) {
    printf("usage, or no framebuffer\n");
    return 2;
  }
  /* Through CFPlugIn: Info.plist's factory and type must be right. */
  url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)argv[1], (CFIndex)strlen(argv[1]), true);
  plugin = CFPlugInCreate(NULL, url);
  check(plugin != NULL, "CFPlugInCreate");
  if (plugin == NULL)
    return 1;
  factories = CFPlugInFindFactoriesForPlugInTypeInPlugIn(kIOGraphicsAcceleratorTypeID, plugin);
  check(factories != NULL && CFArrayGetCount(factories) == 1 && CFEqual(CFArrayGetValueAtIndex(factories, 0), FACTORY), "factory");
  instance = (IOGraphicsAcceleratorInterface **)CFPlugInInstanceCreate(NULL, FACTORY, kIOGraphicsAcceleratorTypeID);
  check(instance != NULL, "instance");
  if (instance && strcmp(argv[2], "limit"))
    everything(instance, ours, service);
  check(CFPlugInInstanceCreate(NULL, FACTORY, kIOGraphicsAcceleratorInterfaceID) == NULL, "another type is refused");
  if (instance)
    check((*instance)->Release(instance) == 0, "last release");

  if (instance == NULL)
    return 1;
  /* The log is bounded: 3,000 calls of one slot leave 512 lines and the counts at each doubling. */
  if (argc == 3 && !strcmp(argv[2], "limit")) {
    unsigned n;
    IOGraphicsAcceleratorInterface **p = (IOGraphicsAcceleratorInterface **)CFPlugInInstanceCreate(NULL, FACTORY, kIOGraphicsAcceleratorTypeID);
    for (n = 0; n < 3000; n++)
      (*p)->Flush(p, 0);
    printf("limit done\n");
    return 0;
  }

  /* Directly through the exported symbol. */
  snprintf(path, sizeof path, "%s/Contents/MacOS/XenosNull2D", argv[1]);
  library = dlopen(path, RTLD_NOW);
  check(library != NULL, "dlopen");
  factory = library ? (void *(*)(CFAllocatorRef, CFUUIDRef))dlsym(library, "XenosNull2DFactory") : NULL;
  check(factory != NULL, "factory symbol");
  if (factory) {
    check(factory(NULL, NULL) == NULL, "factory without type");
    check(factory(NULL, kIOGraphicsAcceleratorInterfaceID) == NULL, "factory with another type");
    direct = (IOGraphicsAcceleratorInterface **)factory(NULL, kIOGraphicsAcceleratorTypeID);
    check(direct != NULL, "direct instance");
    if (direct) {
      everything(direct, ours, service);
      check((*direct)->Release(direct) == 0, "direct: last release");
    }
  }
  printf("%s null2d %s: %u checks, %u failures\n", failures ? "FAIL" : "PASS", argv[2], checks, failures);
  return failures != 0;
}
