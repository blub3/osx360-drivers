/*
 * surface-probe-fake.c
 * A stand-in for XenosAccel's surface client and IOKit's calls to it, linked with surface-probe.c to try its whole
 * --go run without an Xbox (G5; never install it). FAKE_ACCEPT in the environment: shapes accepted. FAKE_FAULT=N:
 * answers wrongly in one way, which surface-probe has to notice. One open client among all processes, by a file lock
 * that a killed process loses. Connections are real ports, unknown to other processes.
 */
#include <IOKit/IOKitLib.h>
#include <fcntl.h>
#include <mach/mach.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <unistd.h>
#include "../../XenosAccel/src/xenos_surface_check.h"

static mach_port_t port;
static int lockFile = -1, identified, opened;
static int fault(int n) { const char *f = getenv("FAKE_FAULT"); return f && atoi(f) == n; }

kern_return_t IOServiceGetMatchingServices(mach_port_t m, CFDictionaryRef d, io_iterator_t *i) {
  (void)m; (void)d; *i = 1; return 0;
}
io_object_t IOIteratorNext(io_iterator_t i) { static int n; (void)i; return n++ ? 0 : 2; }
kern_return_t IOObjectRelease(io_object_t o) { (void)o; return 0; }
boolean_t IOObjectConformsTo(io_object_t o, const io_name_t n) { (void)o; return !strcmp(n, "XenosAccel") && !fault(1); }
kern_return_t IOAccelFindAccelerator(io_service_t f, io_service_t *a, UInt32 *index) {
  (void)f; *a = 3; *index = fault(2) ? 1 : 0; return 0;
}

kern_return_t IOServiceOpen(io_service_t s, task_port_t t, unsigned int type, io_connect_t *c) {
  (void)s; (void)t;
  *c = 0;
  if (type != 0 && !(fault(3) && type == 1)) return 0xe00002c7;
  if (port && !fault(4)) return 0xe00002c5;
  lockFile = open("/tmp/surface-probe-fake.lock", O_RDWR | O_CREAT, 0600);
  if (flock(lockFile, LOCK_EX | LOCK_NB) && !fault(5)) { close(lockFile); return 0xe00002c5; }
  fcntl(lockFile, F_SETFD, FD_CLOEXEC);
  mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &port);
  mach_port_insert_right(mach_task_self(), port, port, MACH_MSG_TYPE_MAKE_SEND);
  identified = 0;
  opened++;
  *c = port;
  return 0;
}
kern_return_t IOServiceClose(io_connect_t c) {
  (void)c;
  if (!fault(6)) port = 0;
  flock(lockFile, LOCK_UN);             /* a child has a copy of the descriptor: unlock, do not only close */
  close(lockFile);
  return 0;
}

static IOReturn setID(UInt32 id, UInt32 mode) {
  if (xenosSurfaceCheckID(id, mode) != kXenosSurfaceGood && !(fault(7) && id == 257) && !(fault(8) && mode == 0x34))
    return 0xe00002c7;
  if (identified && !fault(9)) return 0xe00002d5;
  identified = 1;
  return 0;
}
kern_return_t IOConnectMethodScalarIScalarO(io_connect_t c, unsigned index, IOItemCount in, IOItemCount out, ...) {
  va_list l;
  UInt32 a, b;
  if (c != port && !fault(10)) return 0xe00002c7;
  if (fault(11) && index == 11) return 0;
  if (index != 7 && index != 9) return 0xe00002c7;
  if (index == 9 || in != 2 || (out != 0 && !fault(12))) return 0xe00002c2;
  va_start(l, out); a = va_arg(l, UInt32); b = va_arg(l, UInt32); va_end(l);
  return setID(a, b);
}
kern_return_t IOConnectMethodScalarIStructureI(io_connect_t c, unsigned index, IOItemCount in, IOByteCount size, ...) {
  static unsigned n;
  XenosSurfaceShape shape;
  va_list l;
  UInt32 a, b;
  const unsigned char *data;
  if (size > 4096) return fault(13) ? 0 : (kern_return_t)0xfffffecd;
  if (c != port && !fault(10)) return 0xe00002c7;
  if (index != 7 && index != 9) return 0xe00002c7;
  if (index == 7 || in != 2) return 0xe00002c2;
  va_start(l, size); a = va_arg(l, UInt32); b = va_arg(l, UInt32); data = va_arg(l, const unsigned char *); va_end(l);
  if (!identified && !fault(14)) return 0xe00002d8;
  if (xenosSurfaceCheckShape(a, b, data, size, &shape) != kXenosSurfaceGood)
    return fault(15) ? 0 : 0xe00002c2;
  if (fault(16) && ++n == 1500) return 0xe00002bc;
  return (getenv("FAKE_ACCEPT") != NULL) != fault(17) ? 0 : 0xe00002c7;
}
kern_return_t IOConnectMapMemory(io_connect_t c, unsigned int t, task_port_t k, vm_address_t *a, vm_size_t *s, IOOptionBits o) {
  (void)c; (void)t; (void)k; (void)s; (void)o;
  if (fault(18)) { *a = 4096; return 0; }
  return 0xe00002c2;
}

IOReturn IOAccelCreateSurface(io_service_t s, UInt32 id, UInt32 mode, io_connect_t *c) {
  IOReturn r = IOServiceOpen(s, 0, 0, c);
  if (r) return r;
  r = IOConnectMethodScalarIScalarO(*c, 7, 2, 0, id, mode);
  if (r && !fault(19)) { IOServiceClose(*c); *c = 0; }
  return r;
}
IOReturn IOAccelDestroySurface(io_connect_t c) { return c ? IOServiceClose(c) : (IOReturn)0xe00002bc; }
IOReturn IOAccelSetSurfaceFramebufferShape(io_connect_t c, const void *r, UInt32 options, UInt32 index) {
  return IOConnectMethodScalarIStructureI(c, 9, 2, 12 + *(const UInt32 *)r * 8, options, index, r);
}
#define NO { return IOConnectMethodScalarIScalarO(c, 11, 0, 0); }
#define P (void)
IOReturn IOAccelSetSurfaceScale(io_connect_t c, UInt32 o, void *s, UInt32 n) { P o; P s; P n; return 0xe00002c7 + 0 * c; }
IOReturn IOAccelSetSurfaceFramebufferShapeWithBackingAndLength(io_connect_t c, void *r, UInt32 o, UInt32 i, void *b,
                                                               UInt32 n, UInt32 l) { P r; P o; P i; P b; P n; P l; P c; return 0xe00002c7; }
IOReturn IOAccelSurfaceControl(io_connect_t c, UInt32 s, UInt32 a, UInt32 *r) { P c; P s; P a; P r; return 0xe00002c7; }
IOReturn IOAccelReadLockSurface(io_connect_t c, void *i, UInt32 n) { P c; P i; P n; return 0xe00002c7; }
IOReturn IOAccelReadLockSurfaceWithOptions(io_connect_t c, UInt32 o, void *i, UInt32 n) { P c; P o; P i; P n; return 0xe00002c7; }
IOReturn IOAccelWriteLockSurface(io_connect_t c, void *i, UInt32 n) {
  P c; P n;
  if (fault(20)) { *(UInt32 *)i = 4096; return 0xe00002c7; }
  return fault(21) ? 0 : (IOReturn)0xe00002c7;
}
IOReturn IOAccelWriteLockSurfaceWithOptions(io_connect_t c, UInt32 o, void *i, UInt32 n) { P c; P o; P i; P n; return 0xe00002c7; }
IOReturn IOAccelReadUnlockSurface(io_connect_t c) { P c; return 0xe00002c7; }
IOReturn IOAccelReadUnlockSurfaceWithOptions(io_connect_t c, UInt32 o) { P c; P o; return 0xe00002c7; }
IOReturn IOAccelWriteUnlockSurface(io_connect_t c) { P c; return 0xe00002c7; }
IOReturn IOAccelWriteUnlockSurfaceWithOptions(io_connect_t c, UInt32 o) { P c; P o; return 0xe00002c7; }
IOReturn IOAccelQueryLockSurface(io_connect_t c) NO
IOReturn IOAccelFlushSurfaceOnFramebuffers(io_connect_t c, UInt32 o, UInt32 m) { P c; P o; P m; return fault(22) ? 0 : 0xe00002c7; }
IOReturn IOAccelReadSurface(io_connect_t c, void *p) { P c; P p; return 0xe00002c7; }

static void __attribute__((destructor)) report(void) { fprintf(stderr, "fake: process %d gave out %d clients\n", (int)getpid(), opened); }
