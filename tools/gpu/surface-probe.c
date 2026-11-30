/*
 * surface-probe.c
 * Asks XenosAccel's surface client through Tiger's own calls, good and bad, and compares every answer with the one
 * written here beforehand (GPU driver plan step 4.4, s2). Talks to XenosAccel only: with any other accelerator it
 * does nothing. Draws nothing.
 *   surface-probe --go refuse     XenosAccelSurface is set: good shapes are refused
 *   surface-probe --go accept     XenosAccelSurfaceShape as well: good shapes are accepted
 *   surface-probe --selftest      no accelerator needed: the shape table, the child processes
 * The --child-... modes are for itself.
 *
 * Build (G5): gcc -std=gnu99 -Wall -Wextra -arch ppc -mmacosx-version-min=10.4 -isysroot
 *   /Developer/SDKs/MacOSX10.4u.sdk -framework IOKit -framework CoreFoundation -o surface-probe
 *   tools/gpu/surface-probe.c
 * Exit: 0 everything as expected, 1 not, 2 usage or no XenosAccel.
 */

#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/graphics/IOAccelSurfaceConnect.h>
#include <mach/mach.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>
#include "../../XenosAccel/src/xenos_surface_check.h"

extern kern_return_t IOAccelFindAccelerator(io_service_t framebuffer, io_service_t *accelerator, UInt32 *index);
extern IOReturn IOAccelCreateSurface(io_service_t accelerator, UInt32 id, UInt32 modes, io_connect_t *surface);
extern IOReturn IOAccelDestroySurface(io_connect_t surface);
extern IOReturn IOAccelSetSurfaceScale(io_connect_t surface, UInt32 options, void *scaling, UInt32 size);
extern IOReturn IOAccelSetSurfaceFramebufferShape(io_connect_t surface, void *region, UInt32 options, UInt32 index);
extern IOReturn IOAccelSetSurfaceFramebufferShapeWithBackingAndLength(io_connect_t surface, void *region,
    UInt32 options, UInt32 index, void *backing, UInt32 rowBytes, UInt32 length);
extern IOReturn IOAccelSurfaceControl(io_connect_t surface, UInt32 selector, UInt32 argument, UInt32 *result);
extern IOReturn IOAccelReadLockSurface(io_connect_t surface, void *information, UInt32 size);
extern IOReturn IOAccelReadLockSurfaceWithOptions(io_connect_t s, UInt32 options, void *information, UInt32 size);
extern IOReturn IOAccelWriteLockSurface(io_connect_t surface, void *information, UInt32 size);
extern IOReturn IOAccelWriteLockSurfaceWithOptions(io_connect_t s, UInt32 options, void *information, UInt32 size);
extern IOReturn IOAccelReadUnlockSurface(io_connect_t surface);
extern IOReturn IOAccelReadUnlockSurfaceWithOptions(io_connect_t surface, UInt32 options);
extern IOReturn IOAccelWriteUnlockSurface(io_connect_t surface);
extern IOReturn IOAccelWriteUnlockSurfaceWithOptions(io_connect_t surface, UInt32 options);
extern IOReturn IOAccelQueryLockSurface(io_connect_t surface);
extern IOReturn IOAccelFlushSurfaceOnFramebuffers(io_connect_t surface, UInt32 options, UInt32 mask);
extern IOReturn IOAccelReadSurface(io_connect_t surface, void *parameters);

#define UNSUPPORTED 0xe00002c7U
#define BAD_ARGUMENT 0xe00002c2U
#define EXCLUSIVE 0xe00002c5U
#define BUSY 0xe00002d5U
#define NOT_READY 0xe00002d8U
#define TOO_LARGE 0xfffffecdU           /* MIG_ARRAY_TOO_LARGE, from the caller's own side of the call */

static unsigned checks, failures, granted;

static void expect(const char *name, uint32_t got, uint32_t want) {
  checks++;
  if (got != want) failures++;
  printf("%s %s: 0x%x%s", got == want ? "ok  " : "FAIL", name, (unsigned)got, got == want ? "\n" : "");
  if (got != want) printf(", expected 0x%x\n", (unsigned)want);
}

/* ---- shapes ---- */

typedef struct {
  const char *name;
  UInt32 options, index, rects, length;  /* length 0: the right one */
  SInt16 x, y, w, h;                     /* bounds */
  SInt16 rectW, rectH;                   /* of the last rectangle */
  UInt32 want;                           /* 0 good, else the answer */
} Shape;

static const Shape shapes[] = {
  {"WindowServer's empty shape",        1, 0,   1,    0,    0,    0,    1,    1,  0,  0, 0},
  {"whole screen, options 0x5",         5, 0,   1,    0,    0,    0, 1280,  720, 20, 20, 0},
  {"options 0xd",                     0xd, 0,   2,    0,   10,   20,  300,  200, 20, 20, 0},
  {"options 0x15",                   0x15, 0,   2,    0,   10,   20,  300,  200, 20, 20, 0},
  {"no options",                        0, 0,   1,    0,   10,   20,  300,  200, 20, 20, 0},
  {"all named options",              0xff, 0,   1,    0,   10,   20,  300,  200, 20, 20, 0},
  {"origin off the screen",             5, 0,   1,    0, -100, -200,  300,  200, 20, 20, 0},
  {"no rectangle",                      5, 0,   0,    0,    0,    0,  300,  200,  0,  0, 0},
  {"510 rectangles",                    5, 0, 510,    0,    0,    0,  300,  200, 20, 20, 0},
  {"511 rectangles",                    5, 0, 511,    0,    0,    0,  300,  200, 20, 20, TOO_LARGE},
  {"nothing sent",                      5, 0,   0, 9999,    0,    0,  300,  200,  0,  0, BAD_ARGUMENT},  /* length 0 */
  {"11 bytes",                          5, 0,   0,   11,    0,    0,  300,  200,  0,  0, BAD_ARGUMENT},
  {"one byte too few",                  5, 0,   1,   19,    0,    0,  300,  200, 20, 20, BAD_ARGUMENT},
  {"one byte too many",                 5, 0,   1,   21,    0,    0,  300,  200, 20, 20, BAD_ARGUMENT},
  {"a rectangle too few",               5, 0,   2,   20,    0,    0,  300,  200, 20, 20, BAD_ARGUMENT},
  {"a rectangle too many",              5, 0,   1,   28,    0,    0,  300,  200, 20, 20, BAD_ARGUMENT},
  {"count 0x20000000",                  5, 0, 0x20000000, 12, 0,  0,  300,  200,  0,  0, BAD_ARGUMENT},
  {"count -1",                          5, 0, 0xffffffff, 12, 0,  0,  300,  200,  0,  0, BAD_ARGUMENT},
  {"framebuffer index 1",               5, 1,   1,    0,    0,    0,  300,  200, 20, 20, BAD_ARGUMENT},
  {"framebuffer index -1",              5, 0xffffffff, 1, 0, 0,   0,  300,  200, 20, 20, BAD_ARGUMENT},
  {"option 0x100",                  0x105, 0,   1,    0,    0,    0,  300,  200, 20, 20, BAD_ARGUMENT},
  {"option 0x80000000",      0x80000005U, 0,   1,    0,    0,    0,  300,  200, 20, 20, BAD_ARGUMENT},
  {"bounds 0 wide",                     5, 0,   1,    0,    0,    0,    0,  200, 20, 20, BAD_ARGUMENT},
  {"bounds -1 high",                    5, 0,   1,    0,    0,    0,  300,   -1, 20, 20, BAD_ARGUMENT},
  {"last rectangle -1 wide",            5, 0,   3,    0,    0,    0,  300,  200, -1, 20, BAD_ARGUMENT},
  {"last rectangle -1 high",            5, 0, 510,    0,    0,    0,  300,  200, 20, -1, BAD_ARGUMENT}
};
enum { kShapes = sizeof shapes / sizeof *shapes, kBuffer = 12 + 520 * 8 };

/* Fills a kBuffer big buffer, returns the length to send. */
static UInt32 makeShape(const Shape *s, unsigned char *buffer) {
  IOAccelDeviceRegion *region = (IOAccelDeviceRegion *)buffer;
  const UInt32 there = s->rects <= 520 ? s->rects : 0;
  UInt32 i;
  memset(buffer, 0, kBuffer);
  region->num_rects = s->rects;
  region->bounds.x = s->x; region->bounds.y = s->y; region->bounds.w = s->w; region->bounds.h = s->h;
  for (i = 0; i < there; i++) {
    IOAccelBounds *rect = (IOAccelBounds *)(buffer + 12) + i;
    rect->x = (SInt16)(i % 100); rect->y = (SInt16)(i % 100); rect->w = rect->h = 2;
    if (i + 1 == there) { rect->w = s->rectW; rect->h = s->rectH; }
  }
  return s->length == 9999 ? 0 : s->length ? s->length : 12 + there * 8;
}

static IOReturn sendShape(io_connect_t c, const Shape *s) {
  static unsigned char buffer[kBuffer] __attribute__((aligned(16)));
  const UInt32 length = makeShape(s, buffer);
  return IOConnectMethodScalarIStructureI(c, kIOAccelSurfaceSetShape, 2, length, s->options, s->index, buffer);
}

/* ---- the accelerator ---- */

static io_service_t findAccelerator(void) {
  io_iterator_t iterator = 0;
  io_service_t framebuffer = 0, accelerator = 0;
  UInt32 index = 99;
  if (IOServiceGetMatchingServices(kIOMasterPortDefault, IOServiceMatching("IOFramebuffer"), &iterator))
    return 0;
  while ((framebuffer = IOIteratorNext(iterator)) != 0) {
    accelerator = 0;
    if (IOAccelFindAccelerator(framebuffer, &accelerator, &index) == 0 && accelerator != 0 && index == 0 &&
        IOObjectConformsTo(accelerator, "XenosAccel"))
      break;
    if (accelerator) IOObjectRelease(accelerator);
    accelerator = 0;
    IOObjectRelease(framebuffer);
  }
  IOObjectRelease(iterator);
  return accelerator;
}

/* IOAccelCreateSurface; `opens`: whether the kernel gives out a client for it (even if the ID is refused then). */
static io_connect_t create(io_service_t a, const char *name, UInt32 id, UInt32 mode, UInt32 want, int opens) {
  io_connect_t surface = 0x1234;
  const IOReturn result = IOAccelCreateSurface(a, id, mode, &surface);
  char text[120];
  granted += opens;
  expect(name, result, want);
  snprintf(text, sizeof text, "%s, a connection or none", name);
  expect(text, surface != 0, want == 0);
  return result == 0 ? surface : 0;
}

static void destroy(const char *name, io_connect_t surface) {
  expect(name, IOAccelDestroySurface(surface), surface ? 0 : 0xe00002bcU);
}

/* ---- child processes ---- */

static const char *self;
static int tell[2];

static pid_t child(const char *mode) {
  pid_t pid;
  fflush(stdout);
  if (pipe(tell)) return -1;
  pid = fork();
  if (pid == 0) {
    dup2(tell[1], 1);
    close(tell[0]); close(tell[1]);
    execl(self, self, mode, (char *)NULL);
    _exit(126);
  }
  close(tell[1]);
  return pid;
}

/* What the child says until its end; its exit status. */
static int finish(pid_t pid) {
  char line[400];
  ssize_t n;
  int status = -1;
  while ((n = read(tell[0], line, sizeof line - 1)) > 0) { line[n] = 0; printf("  child: %s", line); }
  close(tell[0]);
  if (waitpid(pid, &status, 0) != pid) return 125;
  return WIFEXITED(status) ? WEXITSTATUS(status) : 100 + WTERMSIG(status);
}

static double now(void) {
  struct timeval t;
  gettimeofday(&t, NULL);
  return t.tv_sec + t.tv_usec / 1e6;
}

static int childOpen(void) {            /* another process while a client is open */
  io_service_t a = findAccelerator();
  if (!a) return 2;
  create(a, "open from another process", 3, 0x24, EXCLUSIVE, 0);
  return failures ? 1 : 0;
}

static int childPort(int look) {        /* with the owner's port, which a child inherits by mach_ports_register */
  mach_port_array_t ports = NULL;
  mach_msg_type_number_t count = 0;
  mach_port_type_t type = 0;
  io_connect_t c;
  const kern_return_t result = mach_ports_lookup(mach_task_self(), &ports, &count);
  if (result || count < 1 || ports[0] == MACH_PORT_NULL || mach_port_type(mach_task_self(), ports[0], &type) ||
      !(type & MACH_PORT_TYPE_SEND)) {
    printf("no port: 0x%x, %u, type 0x%x\n", (unsigned)result, (unsigned)count, (unsigned)type);
    return 3;
  }
  if (look) { printf("a send right came through\n"); return 0; }
  c = (io_connect_t)ports[0];
  expect("owner's port, ID", IOConnectMethodScalarIScalarO(c, 7, 2, 0, 1, 0x24), UNSUPPORTED);
  expect("owner's port, good shape", sendShape(c, &shapes[0]), UNSUPPORTED);
  expect("owner's port, bad shape", sendShape(c, &shapes[11]), UNSUPPORTED);
  return failures ? 1 : 0;
}

static int childHold(void) {            /* waits to be killed with the client open */
  io_service_t a = findAccelerator();
  if (!a || create(a, "the one to be killed", 4, 0x24, 0, 1) == 0) return 1;
  printf("held\n");
  fflush(stdout);
  sleep(30);
  return 1;
}

/* Waits until the child has said "held". */
static int waitHeld(void) {
  char text[2000];
  size_t have = 0;
  ssize_t n;
  while (have < sizeof text - 1 && (n = read(tell[0], text + have, 1)) == 1) {
    text[++have] = 0;
    if (have >= 5 && !strcmp(text + have - 5, "held\n")) { printf("  child: %s", text); return 1; }
  }
  text[have] = 0;
  printf("  child: %s\n", text);
  return 0;
}

/* ---- the run ---- */

static int portGiven(mach_port_t port) {
  mach_port_t list[3];                  /* all three: with an empty list Tiger keeps the old ones */
  list[0] = port;
  list[1] = list[2] = MACH_PORT_NULL;
  return mach_ports_register(mach_task_self(), list, 3);
}

static void refusals(io_connect_t c) {  /* everything that is neither ID nor shape */
  unsigned char information[68], region[32];
  struct { long a[6]; } parameters;
  UInt32 scaling[11], out = 0;
  vm_address_t address = 0;
  vm_size_t size = 0;
  memset(information, 0, sizeof information);
  memset(scaling, 0, sizeof scaling);
  memset(&parameters, 0, sizeof parameters);
  memset(region, 0, sizeof region);
  region[9] = region[11] = 1;
  expect("query lock", IOAccelQueryLockSurface(c), UNSUPPORTED);
  expect("write lock", IOAccelWriteLockSurface(c, information, 68), UNSUPPORTED);
  expect("write lock with options", IOAccelWriteLockSurfaceWithOptions(c, 0, information, 68), UNSUPPORTED);
  expect("read lock", IOAccelReadLockSurface(c, information, 68), UNSUPPORTED);
  expect("read lock with options", IOAccelReadLockSurfaceWithOptions(c, 0, information, 68), UNSUPPORTED);
  expect("no address from the locks", *(UInt32 *)(void *)information, 0);
  expect("write unlock", IOAccelWriteUnlockSurface(c), UNSUPPORTED);
  expect("write unlock with options", IOAccelWriteUnlockSurfaceWithOptions(c, 0), UNSUPPORTED);
  expect("read unlock", IOAccelReadUnlockSurface(c), UNSUPPORTED);
  expect("read unlock with options", IOAccelReadUnlockSurfaceWithOptions(c, 0), UNSUPPORTED);
  expect("flush", IOAccelFlushSurfaceOnFramebuffers(c, 0, 1), UNSUPPORTED);
  expect("scale", IOAccelSetSurfaceScale(c, 2, scaling, 44), UNSUPPORTED);
  expect("read", IOAccelReadSurface(c, &parameters), UNSUPPORTED);
  expect("control", IOAccelSurfaceControl(c, 0, 0, &out), UNSUPPORTED);
  expect("shape with backing", IOAccelSetSurfaceFramebufferShapeWithBackingAndLength(c, region, 0, 0, information, 4, 4),
         UNSUPPORTED);
  expect("get state (method 2)", IOConnectMethodScalarIScalarO(c, 2, 0, 0), UNSUPPORTED);
  expect("method 18", IOConnectMethodScalarIScalarO(c, 18, 0, 0), UNSUPPORTED);
  expect("method -1", IOConnectMethodScalarIScalarO(c, 0xffffffffU, 0, 0), UNSUPPORTED);
  expect("memory type 0", IOConnectMapMemory(c, 0, mach_task_self(), &address, &size, kIOMapAnywhere), BAD_ARGUMENT);
  expect("no address from the mapping", (uint32_t)address, 0);
}

static void go(io_service_t a, int accept) {
  static const struct { const char *name; UInt32 id, mode; } bad[] = {
    {"ID 0", 0, 0x24}, {"ID 257", 257, 0x24}, {"ID -1", 0xffffffffU, 0x24}, {"ChatGPT's test ID", 0x584e0001, 0x24},
    {"mode 0x04", 1, 0x04}, {"mode 0x20", 1, 0x20}, {"mode 0x23", 1, 0x23}, {"mode 0x34", 1, 0x34},
    {"mode 0x8024", 1, 0x8024}, {"mode 0", 1, 0}
  };
  io_connect_t c = 0, second = 0;
  UInt32 out = 0;
  unsigned i;
  double start;
  pid_t pid;
  IOReturn result;

  expect("type 1", IOServiceOpen(a, mach_task_self(), 1, &c), UNSUPPORTED);
  expect("type -1", IOServiceOpen(a, mach_task_self(), 0xffffffffU, &c), UNSUPPORTED);
  for (i = 0; i < sizeof bad / sizeof *bad; i++)
    create(a, bad[i].name, bad[i].id, bad[i].mode, UNSUPPORTED, 1);

  /* before the ID */
  c = 0;
  granted++;
  expect("open without an ID", IOServiceOpen(a, mach_task_self(), 0, &c), 0);
  if (c) {
    expect("good shape before the ID", sendShape(c, &shapes[0]), NOT_READY);
    expect("bad shape before the ID", sendShape(c, &shapes[11]), NOT_READY);
    refusals(c);
    expect("ID refused", IOConnectMethodScalarIScalarO(c, 7, 2, 0, 0, 0x24), UNSUPPORTED);
    expect("a refused ID is none", sendShape(c, &shapes[0]), NOT_READY);
    expect("ID with one value", IOConnectMethodScalarIScalarO(c, 7, 1, 0, 1), BAD_ARGUMENT);
    expect("ID with three values", IOConnectMethodScalarIScalarO(c, 7, 3, 0, 1, 0x24, 0), BAD_ARGUMENT);
    expect("ID with an answer", IOConnectMethodScalarIScalarO(c, 7, 2, 1, 1, 0x24, &out), BAD_ARGUMENT);
    expect("ID as a structure", IOConnectMethodScalarIStructureI(c, 7, 2, 12, 1, 0x24, (void *)bad), BAD_ARGUMENT);
    expect("shape as scalars", IOConnectMethodScalarIScalarO(c, 9, 2, 0, 5, 0), BAD_ARGUMENT);
    expect("shape with one value", IOConnectMethodScalarIStructureI(c, 9, 1, 12, 5, (void *)bad), BAD_ARGUMENT);
    expect("still no ID", sendShape(c, &shapes[0]), NOT_READY);
    destroy("close without an ID", c);
  }

  c = create(a, "surface, ID 256", 256, 0x24, 0, 1);
  destroy("destroy", c);
  c = create(a, "surface, ID 1, at once after it", 1, 0x24, 0, 1);
  if (!c) return;
  create(a, "a second one, same process", 2, 0x24, EXCLUSIVE, 0);
  expect("a second client", IOServiceOpen(a, mach_task_self(), 0, &second), EXCLUSIVE);
  expect("ID once more", IOConnectMethodScalarIScalarO(c, 7, 2, 0, 1, 0x24), BUSY);
  expect("another ID", IOConnectMethodScalarIScalarO(c, 7, 2, 0, 2, 0x24), BUSY);
  for (i = 0; i < kShapes; i++)
    expect(shapes[i].name, sendShape(c, &shapes[i]), shapes[i].want ? shapes[i].want : accept ? 0 : UNSUPPORTED);
  {
    static const unsigned char empty[20] = {0, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0, 1};
    expect("empty shape by Tiger's call", IOAccelSetSurfaceFramebufferShape(c, (void *)empty, 1, 0), accept ? 0 : UNSUPPORTED);
  }
  refusals(c);
  for (result = 0, i = 0; i < 2000; i++)
    result |= sendShape(c, &shapes[1]) != (accept ? 0 : (IOReturn)UNSUPPORTED);
  expect("2000 shapes in a row", result, 0);

  pid = child("--child-open");
  expect("child: other process refused", finish(pid), 0);
  expect("give the port to a child", portGiven(c), 0);
  pid = child("--child-port");
  expect("child: owner's port refused", finish(pid), 0);
  expect("take it back", portGiven(MACH_PORT_NULL), 0);
  expect("the owner is still served", sendShape(c, &shapes[0]), accept ? 0 : UNSUPPORTED);
  destroy("destroy", c);

  for (i = 0; i < 20; i++) {
    c = 0;
    result = IOAccelCreateSurface(a, 1 + i, 0x24, &c);
    granted++;
    if (result || IOAccelDestroySurface(c)) break;
  }
  expect("20 surfaces one after the other", i, 20);

  pid = child("--child-hold");
  granted++;
  expect("child: holds a surface", waitHeld(), 1);
  create(a, "while it holds it", 5, 0x24, EXCLUSIVE, 0);
  start = now();
  kill(pid, SIGKILL);
  expect("child: killed", finish(pid), 100 + SIGKILL);
  for (i = 0; i < 200; i++) {
    c = 0;
    result = IOAccelCreateSurface(a, 6, 0x24, &c);
    if ((uint32_t)result != EXCLUSIVE) break;
    usleep(10000);
  }
  granted += result == 0;
  printf("  after the kill: %u refused tries, %.0f ms\n", i, (now() - start) * 1000);
  expect("a surface after the kill, within 2 s", result, 0);
  if (c) destroy("destroy", c);
}

static int selfTest(void) {
  static unsigned char buffer[kBuffer] __attribute__((aligned(16)));
  mach_port_t port = MACH_PORT_NULL;
  unsigned i;
  pid_t pid;
  for (i = 0; i < kShapes; i++) {
    XenosSurfaceShape shape;
    const UInt32 length = makeShape(&shapes[i], buffer);
    /* the same answers as the kext's own check, except that the caller's side refuses more than 4,096 bytes */
    const uint32_t want = length > 4096 ? TOO_LARGE
        : xenosSurfaceCheckShape(shapes[i].options, shapes[i].index, buffer, length, &shape) == kXenosSurfaceGood ? 0
        : BAD_ARGUMENT;
    expect(shapes[i].name, shapes[i].want, want);
  }
  {
    static const unsigned char empty[20] = {0, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0, 1};
    expect("the empty shape's length", makeShape(&shapes[0], buffer), 20);
    expect("the empty shape's bytes", memcmp(buffer, empty, 20) != 0, 0);
  }
  mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &port);
  expect("a send right", mach_port_insert_right(mach_task_self(), port, port, MACH_MSG_TYPE_MAKE_SEND), 0);
  expect("give the port to a child", portGiven(port), 0);
  pid = child("--child-look");
  expect("child: the port came through", finish(pid), 0);
  expect("take it back", portGiven(MACH_PORT_NULL), 0);
  pid = child("--child-look");
  expect("child: and no longer does", finish(pid), 3);
  pid = child("--child-sleep");
  expect("child: held", waitHeld(), 1);
  kill(pid, SIGKILL);
  expect("child: killed", finish(pid), 100 + SIGKILL);
  pid = child("--no-such-mode");
  expect("child: usage", finish(pid), 2);
  return 0;
}

int main(int argc, char **argv) {
  io_service_t a;
  int accept;
  self = argv[0];
  setvbuf(stdout, NULL, _IOLBF, 0);
  alarm(60);
  if (argc == 2 && !strcmp(argv[1], "--child-open")) return childOpen();
  if (argc == 2 && !strcmp(argv[1], "--child-port")) return childPort(0);
  if (argc == 2 && !strcmp(argv[1], "--child-look")) return childPort(1);
  if (argc == 2 && !strcmp(argv[1], "--child-hold")) return childHold();
  if (argc == 2 && !strcmp(argv[1], "--child-sleep")) { printf("held\n"); fflush(stdout); sleep(30); return 1; }
  if (argc == 2 && !strcmp(argv[1], "--selftest")) {
    selfTest();
  } else if (argc == 3 && !strcmp(argv[1], "--go") && (!strcmp(argv[2], "refuse") || !strcmp(argv[2], "accept"))) {
    accept = !strcmp(argv[2], "accept");
    if ((a = findAccelerator()) == 0) {
      printf("ERROR no XenosAccel at the framebuffer: nothing done\n");
      return 2;
    }
    go(a, accept);
    printf("surface clients given out: %u\n", granted);
  } else {
    return 2;
  }
  printf("%s: %u checks, %u not as expected\n", failures ? "NOT AS EXPECTED" : "AS EXPECTED", checks, failures);
  return failures != 0;
}
