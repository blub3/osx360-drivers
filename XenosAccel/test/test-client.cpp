// XenosAccel and its surface client against stand-ins for the kernel classes (fake/): opening, closing, process
// death, refusals, reference counts, withdrawal. test-client.sh builds and runs it. Not a test of the kernel.
#include "../src/XenosAccel.cpp"
#include "../src/XenosAccelSurface.cpp"

bool later;
std::set<IOService *> waiting;
int live, failAttach, failStart, failInit, failNew, failLock, held;
std::string kernelLog;
task_t currentTask;
static OSBoolean trueObject;
OSBoolean *kOSBooleanTrue = &trueObject;
FakePlane gIOServicePlane, gIOMatchedNotification;
IOService *framebuffer;
static int process = 100;
extern "C" int proc_selfpid(void) { return process; }

void IOLog(const char *format, ...) {
  char line[600];
  va_list list;
  if (held) { printf("FAIL log with the lock held\n"); abort(); }
  va_start(list, format); vsnprintf(line, sizeof line, format, list); va_end(list);
  kernelLog += line;
}

IONotifier *IOService::addNotification(FakePlane, OSDictionary *m, bool (*f)(void *, void *, IOService *), void *target) {
  m->release();
  if (framebuffer) f(target, NULL, framebuffer);
  return new IONotifier;
}

static int checks, failures;
#define CHECK(x) do { checks++; if (!(x)) { failures++; printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)
static int lines(const char *what) {
  int n = 0;
  for (size_t at = 0; (at = kernelLog.find(what, at)) != std::string::npos; at++) n++;
  return n;
}

#define TASK(n) ((task_t)(uintptr_t)(n))
static const unsigned char goodShape[20] = {0, 0, 0, 1, 0, 3, 0, 4, 0, 10, 0, 11, 0, 3, 0, 4, 0, 10, 0, 11};

// What the kernel does with a call: the method, its counts, then the function.
static IOReturn scalar(IOUserClient *c, UInt32 index, uintptr_t a, uintptr_t b, UInt32 count) {
  IOService *target = NULL;
  IOExternalMethod *m = c->getTargetAndMethodForIndex(&target, index);
  if (!m) return kIOReturnUnsupported;
  if ((m->flags & 15) != kIOUCScalarIScalarO || m->count0 != count || m->count1 != 0) return kIOReturnBadArgument;
  CHECK(target == c);
  return (target->*m->func)((void *)a, (void *)b, 0, 0, 0, 0);
}
static IOReturn structure(IOUserClient *c, UInt32 index, uintptr_t a, uintptr_t b, const void *data, UInt32 length) {
  IOService *target = NULL;
  IOExternalMethod *m = c->getTargetAndMethodForIndex(&target, index);
  if (!m) return kIOReturnUnsupported;
  if ((m->flags & 15) != kIOUCScalarIStructI || m->count0 != 2 || (m->count1 != 0xffffffff && m->count1 != length))
    return kIOReturnBadArgument;
  CHECK(target == c);
  return (target->*m->func)((void *)a, (void *)b, (void *)data, (void *)(uintptr_t)length, 0, 0);
}

static XenosAccel *load(const char *k1, const char *k2, const char *k3) {
  XenosAccel *a = new XenosAccel;
  const char *keys[] = {k1, k2, k3};
  for (int i = 0; i < 3; i++) if (keys[i]) a->setProperty(keys[i], kOSBooleanTrue);
  kernelLog = "";
  return a;
}
static IOUserClient *open(XenosAccel *a, task_t t, IOReturn want, UInt32 type = 0) {
  IOUserClient *c = (IOUserClient *)0x1;
  currentTask = t;
  IOReturn r = a->newUserClient(t, NULL, type, NULL, &c);
  CHECK(r == want);
  CHECK((c != NULL) == (want == kIOReturnSuccess));
  return c;
}
static void close(IOUserClient *c) { c->clientClose(); c->release(); }   // the port goes away
static void terminations() {
  while (!waiting.empty()) { IOService *s = *waiting.begin(); waiting.erase(s); s->end(); s->release(); }
}
static void unload(XenosAccel *a) { a->terminate(); a->release(); }

int main() {
  IOService provider;
  const int before = live;

  // off: refuses everything, as before
  for (int keys = 0; keys < 3; keys++) {
    XenosAccel *a = load(keys == 1 ? "XenosAccelSurfaceShape" : NULL, keys == 2 ? "XenosAccelPublish" : NULL, NULL);
    CHECK(a->attach(&provider) && a->start(&provider));
    for (int type = 0; type < 4; type++) open(a, TASK(1), kIOReturnUnsupported, type);
    for (int i = 0; i < 40; i++) open(a, TASK(1), kIOReturnUnsupported);
    CHECK(lines(" refused, type") == 32);
    CHECK(lines("surface client") == 0);
    unload(a);
    CHECK(lines("surface clients opened") == 0);
    CHECK(live == before);
  }

  for (int shapes = 0; shapes < 2; shapes++) {
    XenosAccel *a = load("XenosAccelSurface", shapes ? "XenosAccelSurfaceShape" : NULL, "XenosAccelPublish");
    CHECK(a->attach(&provider) && a->start(&provider));
    CHECK(lines(shapes ? "shapes accepted" : "shapes refused") == 1);
    CHECK(a->newUserClient(TASK(1), NULL, 0, NULL, NULL) == kIOReturnBadArgument);
    for (UInt32 type = 1; type < 4; type++) open(a, TASK(1), kIOReturnUnsupported, type);

    IOUserClient *c = open(a, TASK(1), kIOReturnSuccess);
    open(a, TASK(2), kIOReturnExclusiveAccess);
    open(a, TASK(1), kIOReturnExclusiveAccess);
    currentTask = TASK(1);
    CHECK(structure(c, 9, 5, 0, goodShape, 20) == kIOReturnNotReady);          // no ID yet
    CHECK(scalar(c, 7, 0, 0x24, 2) == kIOReturnUnsupported);
    CHECK(scalar(c, 7, 1, 0x20, 2) == kIOReturnUnsupported);
    CHECK(scalar(c, 7, 0x584e0001, 0x24, 2) == kIOReturnUnsupported);
    CHECK(structure(c, 9, 5, 0, goodShape, 20) == kIOReturnNotReady);          // a refused ID is none
    CHECK(scalar(c, 7, 1, 0x24, 1) == kIOReturnBadArgument);
    CHECK(scalar(c, 7, 1, 0x24, 2) == kIOReturnSuccess);
    CHECK(scalar(c, 7, 1, 0x24, 2) == kIOReturnBusy);
    CHECK(scalar(c, 7, 2, 0x24, 2) == kIOReturnBusy);
    for (UInt32 i = 0; i < 40; i++) {
      if (i == 7 || i == 9) continue;
      CHECK(scalar(c, i, 1, 0, 2) == kIOReturnUnsupported);
      CHECK(structure(c, i, 1, 0, goodShape, 20) == kIOReturnUnsupported);
    }
    CHECK(scalar(c, 0xffffffff, 1, 0, 2) == kIOReturnUnsupported);
    CHECK(scalar(c, 0x80000007, 1, 0x24, 2) == kIOReturnUnsupported);
    CHECK(structure(c, 9, 5, 0, goodShape, 20) == (shapes ? kIOReturnSuccess : kIOReturnUnsupported));
    CHECK(structure(c, 9, 5, 1, goodShape, 20) == kIOReturnBadArgument);
    CHECK(structure(c, 9, 0x100, 0, goodShape, 20) == kIOReturnBadArgument);
    CHECK(structure(c, 9, 5, 0, goodShape, 12) == kIOReturnBadArgument);
    CHECK(structure(c, 9, 5, 0, goodShape, 0) == kIOReturnBadArgument);
    {
      IOMemoryDescriptor *m = (IOMemoryDescriptor *)0x1; IOOptionBits o = 0;
      CHECK(c->clientMemoryForType(0, &o, &m) == kIOReturnUnsupported && m == NULL);
    }
    currentTask = TASK(2);                                                     // not the owner
    CHECK(scalar(c, 7, 1, 0x24, 2) == kIOReturnUnsupported);
    CHECK(structure(c, 9, 5, 0, goodShape, 20) == kIOReturnUnsupported);
    currentTask = TASK(1);
    CHECK(lines("surface call") == 32);                                        // bounded
    for (int i = 0; i < 1000; i++) structure(c, 9, 5, 0, goodShape, 20);
    CHECK(lines("surface call") == 32);
    kernelLog = "";
    c->clientClose();                                                          // IOServiceClose, or death
    CHECK(lines("closed, ") == 1 && lines("method 7: 6") == 1 && lines("method 9: 1007") == 1);
    CHECK(lines("method above 17: 46") == 1 && lines("method 11: 2\n") == 1);
    CHECK(lines(", method ") == 19);
    CHECK(scalar(c, 7, 1, 0x24, 2) == kIOReturnUnsupported);                   // the port is still there
    CHECK(structure(c, 9, 5, 0, goodShape, 20) == kIOReturnUnsupported);
    c->clientClose();                                                          // and once more
    CHECK(lines("closed, ") == 1);
    IOUserClient *next = open(a, TASK(3), kIOReturnSuccess);                   // the old port is not gone yet
    c->release();
    open(a, TASK(1), kIOReturnExclusiveAccess);
    currentTask = TASK(3);
    CHECK(structure(next, 9, 5, 0, goodShape, 20) == kIOReturnNotReady);       // knows nothing of the first
    CHECK(scalar(next, 7, 256, 0x24, 2) == kIOReturnSuccess);
    close(next);

    for (int i = 0; i < 100; i++) close(open(a, TASK(1), kIOReturnSuccess));
    // failures on the way: nothing stays claimed
    failNew = 1; open(a, TASK(1), kIOReturnNoMemory); failNew = 0;
    failInit = 1; open(a, TASK(1), kIOReturnNotPermitted); failInit = 0;
    failAttach = 1; open(a, TASK(1), kIOReturnError); failAttach = 0;
    failStart = 1; open(a, TASK(1), kIOReturnError); failStart = 0;
    CHECK(a->clients.empty());
    close(open(a, TASK(1), kIOReturnSuccess));

    // the kernel stops a closed client later: the next open must not wait for it
    later = true;
    c = open(a, TASK(1), kIOReturnSuccess);
    c->clientClose();
    next = open(a, TASK(1), kIOReturnSuccess);
    CHECK(scalar(c, 7, 1, 0x24, 2) == kIOReturnUnsupported && scalar(next, 7, 1, 0x24, 2) == kIOReturnSuccess);
    c->release();
    terminations();                                                            // the late stop of the first one
    open(a, TASK(1), kIOReturnExclusiveAccess);                                // leaves the second one in place
    close(next);
    terminations();
    later = false;

    // unload with an open client: the client is ended, its late close does no harm
    c = open(a, TASK(1), kIOReturnSuccess);
    kernelLog = "";
    unload(a);
    CHECK(lines("closed, ") == 1);
    char want[100];
    snprintf(want, sizeof want, "surface clients opened %d, closed %d\n", 108, 108);
    CHECK(lines(want) == 1);
    CHECK(scalar(c, 7, 1, 0x24, 2) == kIOReturnUnsupported);
    open(a, TASK(1), kIOReturnExclusiveAccess);                                // inactive: gives out nothing
    CHECK(live > before);
    close(c);
    CHECK(live == before);
  }

  // published on a framebuffer as before, and taken away
  framebuffer = new IOService;
  {
    XenosAccel *a = load("XenosAccelSurface", "XenosAccelPublish", "XenosAccelPlugIn");
    CHECK(a->attach(&provider) && a->start(&provider));
    CHECK(framebuffer->getProperty("IOAccelTypes") && framebuffer->getProperty("IOCFPlugInTypes"));
    IOUserClient *c = open(a, TASK(1), kIOReturnSuccess);
    close(c);
    unload(a);
    CHECK(framebuffer->properties.empty() && framebuffer->references == 1);
  }
  framebuffer->release();
  framebuffer = NULL;

  failLock = 1;
  {
    XenosAccel *a = load("XenosAccelSurface", NULL, NULL);
    CHECK(!a->start(&provider));
    a->release();
  }
  failLock = 0;
  CHECK(live == before && held == 0);
  printf("%s test-client: %d checks, %d failures\n", failures ? "FAIL" : "PASS", checks, failures);
  return failures != 0;
}
