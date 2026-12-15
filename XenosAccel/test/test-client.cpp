// XenosAccel and its surface client against stand-ins for the kernel classes (fake/): opening, closing, process
// death, refusals, reference counts, withdrawal, the log budgets and the surface log. test-client.sh builds and runs
// it. Not a test of the kernel.
#define XENOS_ACCEL_TICKS
static unsigned fakeTicks;                       // the time base, 50 MHz
static inline unsigned accelTicks(void) { return fakeTicks; }
#include "../src/XenosAccel.cpp"
#include "../src/XenosAccelSurface.cpp"
#include "../src/XenosAccelQuery.cpp"

bool later;
std::set<IOService *> waiting;
int live, failAttach, failStart, failInit, failNew, failLock, failMalloc, held;
std::string kernelLog;
task_t currentTask;
static OSBoolean trueObject;
OSBoolean *kOSBooleanTrue = &trueObject;
FakePlane gIOServicePlane, gIOMatchedNotification;
IOService *framebuffer;
static int process = 100;
extern "C" int proc_selfpid(void) { return process; }
static const char *processName = "WindowServer";
extern "C" void proc_selfname(char *buf, int size) {   // as Tiger's: strncpy of p_comm (16 characters at most)
  char comm[17] = {0};
  strncpy(comm, processName, 16);
  strncpy(buf, comm, (size_t)size);
}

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

// lines: XenosAccelLogLines; the tests written before that budget (decision 34) see all their lines, 0 leaves it out.
static XenosAccel *load(const char *k1, const char *k2, const char *k3, const char *k4 = NULL, unsigned lines = 100000,
                        const char *k5 = NULL) {
  XenosAccel *a = new XenosAccel;
  const char *keys[] = {k1, k2, k3, k4, k5};
  for (int i = 0; i < 5; i++) if (keys[i]) a->setProperty(keys[i], kOSBooleanTrue);
  if (lines) a->setProperty("XenosAccelLogLines", (unsigned long long)lines, 32);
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
// The query: one scalar in, a structure out. Returns the answer and its bytes.
static IOReturn query(IOUserClient *c, uintptr_t id, unsigned char *out, UInt32 *size, UInt32 index = 0) {
  IOService *target = NULL;
  IOExternalMethod *m = c->getTargetAndMethodForIndex(&target, index);
  if (!m) return kIOReturnUnsupported;
  if ((m->flags & 15) != kIOUCScalarIStructO || m->count0 != 1 || m->count1 != 0xffffffff) return kIOReturnBadArgument;
  CHECK(target == c);
  return (target->*m->func)((void *)id, out, size, 0, 0, 0);
}
static unsigned word(const unsigned char *p) { return (unsigned)p[0] << 24 | (unsigned)p[1] << 16 | (unsigned)p[2] << 8 | p[3]; }
static void queryTests(IOService &provider);
static void close(IOUserClient *c) { c->clientClose(); c->release(); }   // the port goes away
static void terminations() {
  while (!waiting.empty()) { IOService *s = *waiting.begin(); waiting.erase(s); s->end(); s->release(); }
}
static void unload(XenosAccel *a) { a->terminate(); a->release(); }

// The query client: off without its key and without the two others, only for the surface's task, the right shape.
static void queryTests(IOService &provider) {
  static const unsigned char two[28] = {0, 0, 0, 2, 0, 3, 0, 4, 0, 10, 0, 11, 0, 3, 0, 4, 0, 10, 0, 1, 0, 5, 0, 6, 0, 7, 0, 8};
  static const unsigned char empty[20] = {0, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0};
  static const unsigned char thin[20] = {0, 0, 0, 1, 0, 0, 0, 0, 0, 9, 0, 9, 0, 0, 0, 0, 0, 5, 0, 0};
  const UInt32 type = kXenosSurfaceQueryClient;
  const int before = live;
  unsigned char out[5000];
  UInt32 size;
  const char *combination[7][3] = {{NULL, NULL, NULL}, {"XenosAccelSurfaceQuery", NULL, NULL}, {"XenosAccelSurface", "XenosAccelSurfaceQuery", NULL},
    {"XenosAccelSurface", "XenosAccelSurfaceShape", NULL}, {"XenosAccelSurfaceShape", "XenosAccelSurfaceQuery", NULL},
    {"XenosAccelSurface", NULL, NULL}, {"XenosAccelPublish", "XenosAccelSurfaceQuery", "XenosAccelSurfaceShape"}};
  for (int i = 0; i < 7; i++) {          // not all three keys: refused as ever
    XenosAccel *a = load(combination[i][0], combination[i][1], combination[i][2]);
    CHECK(a->attach(&provider) && a->start(&provider));
    IOUserClient *s = NULL;
    const bool surface = combination[i][0] && !strcmp(combination[i][0], "XenosAccelSurface");
    if (surface) { currentTask = TASK(1); a->newUserClient(TASK(1), NULL, 0, NULL, &s); CHECK(s != NULL); }
    open(a, TASK(1), kIOReturnUnsupported, type);
    CHECK(lines("query client") == 0);
    if (s) close(s);
    unload(a);
  }
  CHECK(live == before);
  for (int publish = 0; publish < 2; publish++) {
    XenosAccel *a = load("XenosAccelSurface", "XenosAccelSurfaceShape", "XenosAccelSurfaceQuery", publish ? "XenosAccelPublish" : NULL);
    CHECK(a->attach(&provider) && a->start(&provider));
    CHECK(lines(", query client on") == 1);
    open(a, TASK(1), kIOReturnNotPermitted, type);       // nobody holds a surface
    IOUserClient *s = open(a, TASK(1), kIOReturnSuccess);
    open(a, TASK(2), kIOReturnNotPermitted, type);       // another task
    {                                                    // the task named is not the calling one
      IOUserClient *c = (IOUserClient *)0x1;
      currentTask = TASK(2);
      CHECK(a->newUserClient(TASK(1), NULL, type, NULL, &c) == kIOReturnNotPermitted && c == NULL);
      currentTask = TASK(1);
    }
    IOUserClient *q = open(a, TASK(1), kIOReturnSuccess, type);
    open(a, TASK(1), kIOReturnExclusiveAccess, type);
    open(a, TASK(2), kIOReturnExclusiveAccess, type);
    open(a, TASK(1), kIOReturnUnsupported, type + 1);
    currentTask = TASK(1);
    size = sizeof out;
    CHECK(query(q, 1, out, &size) == kIOReturnBadArgument && size == 0);   // no ID yet
    size = sizeof out;
    CHECK(query(q, 0, out, &size) == kIOReturnBadArgument && size == 0);
    CHECK(scalar(s, 7, 1, 0x24, 2) == kIOReturnSuccess);
    CHECK(scalar(s, 7, 5, 0x24, 2) == kIOReturnBusy);                      // and 1 stays its ID
    size = sizeof out;
    CHECK(query(q, 1, out, &size) == kIOReturnNotReady && size == 0);      // no shape yet
    CHECK(structure(s, 9, 13, 0, two, 28) == kIOReturnSuccess);
    memset(out, 0xa5, sizeof out);
    size = sizeof out;
    CHECK(query(q, 1, out, &size) == kIOReturnSuccess && size == 28 + 16);
    CHECK(word(out) == 1 && word(out + 4) == 13 && word(out + 8) == 2 && word(out + 12) == 3 && word(out + 16) == 4 && word(out + 20) == 10 && word(out + 24) == 11);
    CHECK(memcmp(out + 28, two + 12, 16) == 0 && out[44] == 0xa5);
    CHECK(query(q, 2, out, &size) == kIOReturnBadArgument && size == 0);   // another ID
    size = 43;                                                              // one byte short
    memset(out, 0xa5, sizeof out);
    CHECK(query(q, 1, out, &size) == kIOReturnNoSpace && size == 0 && out[0] == 0xa5 && out[43] == 0xa5);
    size = 44;
    CHECK(query(q, 1, out, &size) == kIOReturnSuccess && size == 44);
    CHECK(structure(s, 9, 5, 0, two, 28) == kIOReturnSuccess);              // again: a new number
    size = sizeof out;
    CHECK(query(q, 1, out, &size) == kIOReturnSuccess && word(out) == 2 && word(out + 4) == 5);
    CHECK(structure(s, 9, 0x100, 0, two, 28) == kIOReturnBadArgument);      // a refused shape changes nothing
    size = sizeof out;
    CHECK(query(q, 1, out, &size) == kIOReturnSuccess && word(out) == 2);
    CHECK(structure(s, 9, 1, 0, empty, 20) == kIOReturnSuccess);            // WindowServer's empty shape
    size = sizeof out;
    CHECK(query(q, 1, out, &size) == kIOReturnNotReady && size == 0);
    CHECK(structure(s, 9, 5, 0, thin, 20) == kIOReturnSuccess);             // a rectangle without height
    size = sizeof out;
    CHECK(query(q, 1, out, &size) == kIOReturnNotReady);
    CHECK(structure(s, 9, 5, 0, two, 28) == kIOReturnSuccess);
    size = sizeof out;
    CHECK(query(q, 1, out, &size) == kIOReturnSuccess && word(out) == 5);
    CHECK(query(q, 1, out, NULL) == kIOReturnBadArgument);
    CHECK(query(q, 1, NULL, &size) == kIOReturnBadArgument);
    for (UInt32 i = 1; i < 40; i++) { size = sizeof out; CHECK(query(q, 1, out, &size, i) == kIOReturnUnsupported); }
    currentTask = TASK(2);                                                  // another task asks through the port
    size = sizeof out;
    CHECK(query(q, 1, out, &size) == kIOReturnUnsupported);
    currentTask = TASK(1);
    {
      IOMemoryDescriptor *m = (IOMemoryDescriptor *)0x1; IOOptionBits o = 0;
      CHECK(q->clientMemoryForType(0, &o, &m) == kIOReturnUnsupported && m == NULL);
    }
    {                                                                       // the most rectangles, and one more
      const UInt32 most = 508, bytes = 12 + most * 8;
      unsigned char *big = (unsigned char *)calloc(1, 12 + 510 * 8);
      big[2] = (unsigned char)(most >> 8); big[3] = (unsigned char)most; big[9] = 100; big[11] = 100;
      for (UInt32 i = 0; i < 510; i++) { big[12 + i * 8 + 5] = 5; big[12 + i * 8 + 7] = 7; big[12 + i * 8 + 1] = (unsigned char)i; }
      CHECK(structure(s, 9, 5, 0, big, bytes) == kIOReturnSuccess);
      size = 4096;
      CHECK(query(q, 1, out, &size) == kIOReturnSuccess && size == 4092 && memcmp(out + 28, big + 12, most * 8) == 0);
      big[2] = 1; big[3] = 0xfd;                                           // 509
      CHECK(structure(s, 9, 5, 0, big, 12 + 509 * 8) == kIOReturnSuccess);
      size = sizeof out;
      CHECK(query(q, 1, out, &size) == kIOReturnNoSpace && size == 0);
      big[3] = 0xfe;                                                       // 510: the most a shape may have
      CHECK(structure(s, 9, 5, 0, big, 12 + 510 * 8) == kIOReturnSuccess);
      size = sizeof out;
      CHECK(query(q, 1, out, &size) == kIOReturnNoSpace);
      ::free(big);
    }
    CHECK(structure(s, 9, 5, 0, two, 28) == kIOReturnSuccess);
    for (int i = 0; i < 1000; i++) { size = sizeof out; query(q, 1, out, &size); }
    CHECK(lines("query of process") == 16);                                 // bounded
    s->clientClose();                                                       // the surface goes first
    size = sizeof out;
    CHECK(query(q, 1, out, &size) == kIOReturnNotReady && size == 0);
    s->release();
    IOUserClient *other = open(a, TASK(2), kIOReturnSuccess);               // another task's surface
    currentTask = TASK(2);
    CHECK(scalar(other, 7, 1, 0x24, 2) == kIOReturnSuccess && structure(other, 9, 5, 0, two, 28) == kIOReturnSuccess);
    currentTask = TASK(1);
    size = sizeof out;
    CHECK(query(q, 1, out, &size) == kIOReturnNotPermitted && size == 0);   // not its shape
    open(a, TASK(2), kIOReturnExclusiveAccess, type);                       // the old query is still open
    close(q);
    CHECK(lines("query of process") == 17);
    IOUserClient *q2 = open(a, TASK(2), kIOReturnSuccess, type);
    currentTask = TASK(2);
    size = sizeof out;
    CHECK(query(q2, 1, out, &size) == kIOReturnSuccess && word(out) == 1);   // the second surface's own count
    close(other);
    size = sizeof out;
    CHECK(query(q2, 1, out, &size) == kIOReturnNotReady);
    q2->clientClose();
    q2->clientClose();                                                      // and once more
    CHECK(query(q2, 1, out, &size) == kIOReturnUnsupported);                // the port is still there
    q2->release();
    // failures on the way: nothing stays claimed
    s = open(a, TASK(1), kIOReturnSuccess);
    failNew = 1; open(a, TASK(1), kIOReturnNoMemory, type); failNew = 0;
    failInit = 1; open(a, TASK(1), kIOReturnNotPermitted, type); failInit = 0;
    failAttach = 1; open(a, TASK(1), kIOReturnError, type); failAttach = 0;
    failStart = 1; open(a, TASK(1), kIOReturnError, type); failStart = 0;
    CHECK(a->clients.size() == 1);                                          // the surface client only
    close(open(a, TASK(1), kIOReturnSuccess, type));
    later = true;                                                           // the kernel stops a closed one later
    q = open(a, TASK(1), kIOReturnSuccess, type);
    q->clientClose();
    q2 = open(a, TASK(1), kIOReturnSuccess, type);                          // the next open must not wait for it
    q->release();
    terminations();
    open(a, TASK(1), kIOReturnExclusiveAccess, type);                       // the late stop left the second in place
    close(q2);
    terminations();
    later = false;
    for (int i = 0; i < 100; i++) close(open(a, TASK(1), kIOReturnSuccess, type));
    close(s);
    failMalloc = 1; open(a, TASK(1), kIOReturnNotPermitted); failMalloc = 0;
    close(open(a, TASK(1), kIOReturnSuccess));
    // unload with both open
    s = open(a, TASK(1), kIOReturnSuccess);
    q = open(a, TASK(1), kIOReturnSuccess, type);
    kernelLog = "";
    unload(a);
    char want[100];
    snprintf(want, sizeof want, "query clients opened %d, closed %d\n", 108, 108);
    CHECK(lines(want) == 1);
    open(a, TASK(1), kIOReturnExclusiveAccess, type);
    close(q);
    close(s);
    CHECK(live == before);
  }
}

// The surface log (decision 54): without its key nothing changes; with it further surface clients are taken with any
// ID and mode, logged under their own budget and rate, never become the held one; the held one and the query as before.
static void surfaceLogTests(IOService &provider) {
  const int before = live;
  const unsigned second = 50000000;
  static const unsigned char two[28] = {0, 0, 0, 2, 0, 3, 0, 4, 0, 10, 0, 11, 0, 3, 0, 4, 0, 10, 0, 1, 0, 5, 0, 6, 0, 7, 0, 8};
  unsigned char out[5000];
  UInt32 size;

  // the key alone, or without XenosAccelSurface: as before
  for (int i = 0; i < 2; i++) {
    XenosAccel *a = load(i ? "XenosAccelSurfaceShape" : NULL, "XenosAccelSurfaceLog", NULL);
    CHECK(a->attach(&provider) && a->start(&provider));
    open(a, TASK(1), kIOReturnUnsupported);
    open(a, TASK(1), kIOReturnUnsupported);
    CHECK(lines("surface log") == 0);
    unload(a);
    CHECK(lines("surface log") == 0);
  }
  // all keys but this one: a second client is refused, and no surface log line anywhere
  {
    XenosAccel *a = load("XenosAccelSurface", "XenosAccelSurfaceShape", "XenosAccelSurfaceQuery");
    CHECK(a->attach(&provider) && a->start(&provider));
    IOUserClient *c = open(a, TASK(1), kIOReturnSuccess);
    open(a, TASK(1), kIOReturnExclusiveAccess);
    open(a, TASK(2), kIOReturnExclusiveAccess);
    currentTask = TASK(1);
    CHECK(scalar(c, 7, 1, 0x24, 2) == kIOReturnSuccess && structure(c, 9, 5, 0, goodShape, 20) == kIOReturnSuccess);
    close(c);
    unload(a);
    CHECK(lines("surface log") == 0 && lines("further") == 0);
  }
  // decision 34's budget: 8 per-client lines when XenosAccelLogLines is absent
  {
    XenosAccel *a = load("XenosAccelSurface", NULL, NULL, NULL, 0);
    CHECK(a->attach(&provider) && a->start(&provider));
    for (int i = 0; i < 20; i++) close(open(a, TASK(1), kIOReturnSuccess));
    CHECK(lines("XenosAccel: open ") + lines("closed, ") + lines("method ") == 8);
    CHECK(lines("8 per-client lines written, the rest left out") == 1);
    unload(a);
  }

  // with the key
  fakeTicks = 1000;
  processName = "WindowServer";
  XenosAccel *a = load("XenosAccelSurface", "XenosAccelSurfaceShape", "XenosAccelSurfaceQuery", "XenosAccelSurfaceLog");
  CHECK(a->attach(&provider) && a->start(&provider));
  CHECK(lines("surface log on: further surface clients taken with any ID and mode, 400 lines, 10 a second") == 1);
  IOUserClient *held = open(a, TASK(1), kIOReturnSuccess);
  CHECK(lines("open 1, WindowServer 100: the held surface client") == 1);
  currentTask = TASK(1);
  CHECK(scalar(held, 7, 1, 0x20, 2) == kIOReturnUnsupported);              // the held one's checks as before
  CHECK(lines("the held surface's ID 0x1, mode 0x20: 0x" ) == 1);
  CHECK(scalar(held, 7, 1, 0x24, 2) == kIOReturnSuccess);
  CHECK(lines("the held surface's ID") == 1);                               // once
  CHECK(structure(held, 9, 5, 0, two, 28) == kIOReturnSuccess);
  CHECK(lines("surface log: open 1, WindowServer 100: call") == 0);         // its calls are not in the surface log
  IOUserClient *q = open(a, TASK(1), kIOReturnSuccess, kXenosSurfaceQueryClient);

  processName = "ProgramNameLongerThanSixteen";
  process = 200;
  IOUserClient *f1 = open(a, TASK(1), kIOReturnSuccess);                   // a further client of the same task
  CHECK(lines("ProgramNameLonge 200: a further surface client (1 open)") == 1);
  CHECK(lines("ProgramNameLonger") == 0);
  process = 300;
  processName = "Quake3";
  IOUserClient *f2 = open(a, TASK(2), kIOReturnSuccess);                   // and of another task
  CHECK(lines("Quake3 300: a further surface client (2 open)") == 1);
  currentTask = TASK(1);
  CHECK(scalar(f1, 7, 0x1234, 0x2, 2) == kIOReturnSuccess);                 // any ID and mode
  CHECK(lines("call 1, ID 0x1234, mode 0x2: 0x0") == 1);
  CHECK(scalar(f1, 7, 5, 0x24, 2) == kIOReturnBusy);
  CHECK(scalar(f1, 7, 5, 0x24, 1) == kIOReturnBadArgument);                 // the kernel's count check, not logged
  CHECK(structure(f1, 9, 5, 0, goodShape, 20) == kIOReturnSuccess);
  CHECK(lines("call 3, shape options 0x5, index 0, check 0, 1 rectangles, bounds (3, 4) 10 x 11: 0x0") == 1);
  CHECK(structure(f1, 9, 5, 1, goodShape, 20) == kIOReturnBadArgument);     // as the held one's check
  CHECK(lines("call 4, shape options 0x5, index 1, check ") == 1);
  CHECK(scalar(f1, 14, 0, 0, 2) == kIOReturnUnsupported && scalar(f1, 17, 0, 0, 2) == kIOReturnUnsupported);
  CHECK(lines("call 5, method 14 refused") == 1 && lines("call 6, method 17 refused") == 1);
  {
    IOMemoryDescriptor *m = (IOMemoryDescriptor *)0x1; IOOptionBits o = 0;
    CHECK(f1->clientMemoryForType(0, &o, &m) == kIOReturnUnsupported && m == NULL);
  }
  CHECK(lines("surface log: open") == 10);                                  // ten in this second
  currentTask = TASK(2);
  CHECK(scalar(f1, 7, 1, 0x24, 2) == kIOReturnUnsupported);                 // only its own task
  CHECK(scalar(f2, 7, 0, 0, 2) == kIOReturnSuccess);                        // the rate leaves this line out
  CHECK(lines("Quake3 300: call 1") == 0);
  fakeTicks += second;
  CHECK(structure(f2, 9, 2, 0, two, 28) == kIOReturnSuccess);
  CHECK(lines("surface log: 1 lines left out (10 a second at most)") == 1);
  CHECK(lines("Quake3 300: call 2, shape options 0x2, index 0, check 0, 2 rectangles, bounds (3, 4) 10 x 11") == 1);

  // the query still answers with the held surface only
  currentTask = TASK(1);
  size = sizeof out;
  CHECK(query(q, 1, out, &size) == kIOReturnSuccess && word(out + 8) == 2 && word(out + 4) == 5);
  size = sizeof out;
  CHECK(query(q, 0x1234, out, &size) == kIOReturnBadArgument);              // not the further client's ID
  close(q);
  open(a, TASK(2), kIOReturnNotPermitted, kXenosSurfaceQueryClient);        // a further client gives no query
  q = open(a, TASK(1), kIOReturnSuccess, kXenosSurfaceQueryClient);

  // the rate: 10 lines a second, then one line with the number left out
  fakeTicks += 2 * second;
  kernelLog = "";
  currentTask = TASK(2);
  for (int i = 0; i < 100; i++) structure(f2, 9, 2, 0, two, 28);
  CHECK(lines("surface log: open") == 10);
  fakeTicks += second / 2;
  structure(f2, 9, 2, 0, two, 28);
  CHECK(lines("surface log: open") == 10);                                  // the same second
  fakeTicks += second / 2;
  structure(f2, 9, 2, 0, two, 28);
  CHECK(lines("surface log: 91 lines left out (10 a second at most)") == 1 && lines("surface log: open") == 11);
  fakeTicks += 0x80000000u;                                                 // the 32-bit time base wraps
  fakeTicks += 0x80000000u;
  fakeTicks += second;
  structure(f2, 9, 2, 0, two, 28);
  CHECK(lines("surface log: open") == 12);

  // the held one's close and a new held one: never a further client
  kernelLog = "";
  currentTask = TASK(1);
  processName = "WindowServer";
  process = 100;
  fakeTicks += second;
  close(held);
  CHECK(lines("WindowServer 100: the held surface closed after 3 calls") == 1);
  size = sizeof out;
  CHECK(query(q, 1, out, &size) == kIOReturnNotReady);                      // the further ones do not stand in
  IOUserClient *held2 = open(a, TASK(1), kIOReturnSuccess);
  CHECK(lines("the held surface client") == 1 && lines("a further surface client") == 0);
  CHECK(scalar(held2, 7, 2, 0x2, 2) == kIOReturnUnsupported);              // the held one: mode 0x24 only, as before
  CHECK(scalar(held2, 7, 2, 0x24, 2) == kIOReturnSuccess);
  CHECK(structure(held2, 9, 5, 0, goodShape, 20) == kIOReturnSuccess);
  size = sizeof out;
  CHECK(query(q, 2, out, &size) == kIOReturnSuccess && word(out + 8) == 1);

  // closes: one line each, also when closed twice or stopped later
  kernelLog = "";
  fakeTicks += second;
  f1->clientClose();
  f1->clientClose();
  CHECK(lines("ProgramNameLonge 200: the further surface closed after 6 calls (7: 2, 9: 2, others: 2)") == 1);
  f1->release();
  later = true;
  f2->clientClose();
  f2->release();
  terminations();
  later = false;
  CHECK(lines("Quake3 300: the further surface closed after 105 calls (7: 1, 9: 104, others: 0)") == 1);
  // failures on the way: nothing stays claimed, the counts stay even
  failNew = 1; open(a, TASK(1), kIOReturnNoMemory); failNew = 0;
  failInit = 1; open(a, TASK(1), kIOReturnNotPermitted); failInit = 0;
  failAttach = 1; open(a, TASK(1), kIOReturnError); failAttach = 0;
  failStart = 1; open(a, TASK(1), kIOReturnError); failStart = 0;
  for (int i = 0; i < 30; i++) close(open(a, TASK(3), kIOReturnSuccess));
  IOUserClient *f3 = open(a, TASK(3), kIOReturnSuccess);                   // open at unload
  close(q);
  kernelLog = "";
  fakeTicks += second;
  unload(a);
  CHECK(lines("further surface clients opened 35, closed 35;") == 1);
  CHECK(lines("the held surface closed") == 1 && lines("the further surface closed") == 1);
  open(a, TASK(1), kIOReturnExclusiveAccess);                               // inactive: gives out nothing
  close(f3);
  close(held2);
  CHECK(live == before);

  // the budget: XenosAccelSurfaceLogLines, then nothing more
  {
    XenosAccel *b = load("XenosAccelSurface", "XenosAccelSurfaceShape", "XenosAccelSurfaceLog");
    b->setProperty("XenosAccelSurfaceLogLines", 25ULL, 32);
    CHECK(b->attach(&provider) && b->start(&provider));
    CHECK(lines(", 25 lines, 10 a second") == 1);
    IOUserClient *h = open(b, TASK(1), kIOReturnSuccess);
    IOUserClient *f = open(b, TASK(1), kIOReturnSuccess);
    currentTask = TASK(1);
    CHECK(scalar(f, 7, 9, 9, 2) == kIOReturnSuccess);
    for (int i = 0; i < 200; i++) { fakeTicks += second / 20; structure(f, 9, 5, 0, goodShape, 20); }
    CHECK(lines("surface log: open") == 25);
    CHECK(lines("the next line is the last of 25") == 1);
    close(f);
    close(h);
    kernelLog = "";
    unload(b);
    CHECK(lines("further surface clients opened 1, closed 1; 25 lines written, 180 left out") == 1);
  }
  CHECK(live == before);
}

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

  queryTests(provider);
  surfaceLogTests(provider);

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
