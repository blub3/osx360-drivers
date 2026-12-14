/*
 * padusb.c: see padusb.h. The calls and their order are padread.c's (run in I2 on 2026-12-14: SetConfiguration(1) ok
 * in 0.255 s, the put-back all 0x0, interfaces 0 before and after).
 */
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOCFPlugIn.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/usb/IOUSBLib.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>
#include "padproto.h"
#include "padusb.h"

#define MAX_SLOTS 4
#define STEP_SECONDS 10

struct uslot {
  IOUSBInterfaceInterface **intf;
  CFRunLoopSourceRef src;
  int index, opened, reading, writing, errors;
  UInt8 number, in_pipe, out_pipe;
  UInt16 in_max;
  int rwriting[2], pwriting;
  UInt8 pres[12];
  UInt8 buf[64], led[12], rum[2][12]; /* rum[1]: "on", rum[0]: "off", each its own buffer so "off" is never blocked */
};

static struct uslot slots[MAX_SLOTS];
static int nslots, before = -1, configured, opened_dev, closing, closed = 1;
static IOUSBDeviceInterface **dev;
static FILE *lg;
static padusb_packet_fn cb;
static void *cbctx;
static const char *volatile g_step = "start";
static struct timeval t0;

static double now(void) {
  struct timeval t;
  gettimeofday(&t, NULL);
  return (double)(t.tv_sec - t0.tv_sec) + (double)(t.tv_usec - t0.tv_usec) / 1e6;
}

static void watchdog(int sig) {
  static const char a[] = "padusb: watchdog: no answer in 10 s in step '", b[] = "', exit 3\n";
  const char *s = g_step;
  int fd = lg ? fileno(lg) : 1;
  (void)sig;
  write(fd, a, sizeof a - 1);
  write(fd, s, strlen(s));
  write(fd, b, sizeof b - 1);
  _exit(3);
}

static void step(const char *name) {
  g_step = name;
  fprintf(lg, "%8.3f step: %s\n", now(), name);
  fflush(lg);
  alarm(STEP_SECONDS);
}

static IOReturn done(IOReturn kr) {
  alarm(0);
  fprintf(lg, "%8.3f   -> 0x%08x%s\n", now(), kr, kr == kIOReturnSuccess ? " ok" : "");
  fflush(lg);
  return kr;
}

static void start_read(struct uslot *s);

static void read_done(void *refcon, IOReturn result, void *arg0) {
  struct uslot *s = (struct uslot *)refcon;
  unsigned n = (unsigned)(uintptr_t)arg0;
  s->reading = 0;
  if (result == kIOReturnAborted || closing) return;
  if (result != kIOReturnSuccess) {
    s->errors++;
    fprintf(lg, "%8.3f slot %d read error 0x%08x (%d)\n", now(), s->index, result, s->errors);
    if (s->errors >= 10) {
      fprintf(lg, "%8.3f slot %d: 10 read errors, reading stopped on this slot\n", now(), s->index);
      return;
    }
  } else if (cb) {
    cb(cbctx, s->index, s->buf, n > sizeof s->buf ? (unsigned)sizeof s->buf : n);
  }
  if (!closing) start_read(s);
}

static void start_read(struct uslot *s) {
  UInt32 size = s->in_max && s->in_max < sizeof s->buf ? s->in_max : (UInt32)sizeof s->buf;
  IOReturn kr = (*s->intf)->ReadPipeAsync(s->intf, s->in_pipe, s->buf, size, read_done, s);
  if (kr == kIOReturnSuccess) s->reading = 1;
  else fprintf(lg, "%8.3f slot %d ReadPipeAsync: 0x%08x\n", now(), s->index, kr);
}

static void led_done(void *refcon, IOReturn result, void *arg0) {
  struct uslot *s = (struct uslot *)refcon;
  (void)arg0;
  s->writing = 0;
  fprintf(lg, "%8.3f slot %d LED command: 0x%08x\n", now(), s->index, result);
}

static void rum_done(void *refcon, IOReturn result, void *arg0) {
  UInt8 *b = (UInt8 *)refcon; /* the buffer written; arg0 is the byte count */
  int k, slot = -1, on = 0;
  (void)arg0;
  for (k = 0; k < nslots; k++) {
    if (b == slots[k].rum[0]) { slot = k; on = 0; }
    if (b == slots[k].rum[1]) { slot = k; on = 1; }
  }
  if (slot >= 0) slots[slot].rwriting[on] = 0;
  fprintf(lg, "%8.3f slot %d rumble %s: 0x%08x\n", now(), slot, on ? "on" : "off", result);
}

/* The rumble command of the wireless pad: 00 01 0f c0 00 LARGE SMALL 00 00 00 00 00 (12 bytes) on the slot's
 * interrupt-out pipe [read: Linux xpad, xpad360w; first tried by padview]. large = small = 0 stops it. */
int padusb_rumble(int slot, int large, int small) {
  struct uslot *s;
  IOReturn kr;
  int on = large || small;
  UInt8 *b;
  if (slot < 0 || slot >= nslots || closing) return -1;
  s = &slots[slot];
  if (!s->opened || !s->out_pipe || s->rwriting[on]) return -1;
  b = s->rum[on];
  memset(b, 0, 12);
  b[1] = 0x01; b[2] = 0x0f; b[3] = 0xc0; b[5] = (UInt8)large; b[6] = (UInt8)small;
  kr = (*s->intf)->WritePipeAsync(s->intf, s->out_pipe, b, 12, rum_done, b);
  if (kr == kIOReturnSuccess) s->rwriting[on] = 1;
  fprintf(lg, "%8.3f slot %d rumble sent: 00 01 0f c0 00 %02x %02x 00 00 00 00 00, 0x%08x\n", now(), s->index, b[5], b[6], kr);
  return kr == kIOReturnSuccess ? 0 : -1;
}

/* Any LED command of the table in Linux xpad's xpad_send_led_command (byte 3 = 0x40 + command, 0 to 15), e.g.
 * 10 rotate, 2 + slot "that quadrant blinks, then stays on" [read in the source on 2026-12-14]. */
int padusb_led_cmd(int slot, int command) {
  struct uslot *s;
  IOReturn kr;
  if (slot < 0 || slot >= nslots || closing) return -1;
  s = &slots[slot];
  if (!s->opened || !s->out_pipe || s->writing) return -1;
  pad_led_command((unsigned)s->index, s->led);
  s->led[3] = (UInt8)(0x40 + (command & 15));
  kr = (*s->intf)->WritePipeAsync(s->intf, s->out_pipe, s->led, sizeof s->led, led_done, s);
  if (kr == kIOReturnSuccess) s->writing = 1;
  fprintf(lg, "%8.3f slot %d LED command sent: 00 00 08 %02x, 0x%08x\n", now(), s->index, s->led[3], kr);
  return kr == kIOReturnSuccess ? 0 : -1;
}

int padusb_led(int slot) { return padusb_led_cmd(slot, 2 + slot); }

static void pres_done(void *refcon, IOReturn result, void *arg0) {
  struct uslot *s = (struct uslot *)refcon;
  (void)arg0;
  s->pwriting = 0;
  fprintf(lg, "%8.3f slot %d presence inquiry: 0x%08x\n", now(), s->index, result);
}

/* The presence inquiry of Linux xpad (xpad_inquiry_pad_presence: 08 00 0f c0 00 ... , 12 bytes on the slot's OUT pipe;
 * "This will force the controller to resend connection packets") [read in the source on 2026-12-14]: a pad that is
 * already linked answers with its join, so it shows without being switched off and on. */
int padusb_presence(int slot) {
  struct uslot *s;
  IOReturn kr;
  if (slot < 0 || slot >= nslots || closing) return -1;
  s = &slots[slot];
  if (!s->opened || !s->out_pipe || s->pwriting) return -1;
  memset(s->pres, 0, sizeof s->pres);
  s->pres[0] = 0x08; s->pres[2] = 0x0f; s->pres[3] = 0xc0;
  kr = (*s->intf)->WritePipeAsync(s->intf, s->out_pipe, s->pres, sizeof s->pres, pres_done, s);
  if (kr == kIOReturnSuccess) s->pwriting = 1;
  fprintf(lg, "%8.3f slot %d presence inquiry sent: 08 00 0f c0 00 00 00 00 00 00 00 00, 0x%08x\n", now(), s->index, kr);
  return kr == kIOReturnSuccess ? 0 : -1;
}

static int count_interfaces(void) {
  IOUSBFindInterfaceRequest req;
  io_iterator_t it = 0;
  io_service_t svc;
  int n = 0;
  req.bInterfaceClass = req.bInterfaceSubClass = req.bInterfaceProtocol = req.bAlternateSetting =
      kIOUSBFindInterfaceDontCare;
  if ((*dev)->CreateInterfaceIterator(dev, &req, &it) != kIOReturnSuccess) return -1;
  while ((svc = IOIteratorNext(it)) != 0) {
    n++;
    IOObjectRelease(svc);
  }
  IOObjectRelease(it);
  return n;
}

static int open_slot(struct uslot *s, io_service_t svc) {
  IOCFPlugInInterface **plug = NULL;
  SInt32 score = 0;
  UInt8 neps = 0, i;
  IOReturn kr;
  kr = IOCreatePlugInInterfaceForService(svc, kIOUSBInterfaceUserClientTypeID, kIOCFPlugInInterfaceID, &plug, &score);
  if (kr != kIOReturnSuccess || plug == NULL) return -1;
  kr = (*plug)->QueryInterface(plug, CFUUIDGetUUIDBytes(kIOUSBInterfaceInterfaceID), (LPVOID *)&s->intf);
  (*plug)->Release(plug);
  if (kr != kIOReturnSuccess || s->intf == NULL) { s->intf = NULL; return -1; }
  step("USBInterfaceOpen");
  if (done((*s->intf)->USBInterfaceOpen(s->intf)) != kIOReturnSuccess) return -1;
  s->opened = 1;
  (*s->intf)->GetNumEndpoints(s->intf, &neps);
  for (i = 1; i <= neps; i++) {
    UInt8 dir = 0, num = 0, type = 0, interval = 0;
    UInt16 max = 0;
    if ((*s->intf)->GetPipeProperties(s->intf, i, &dir, &num, &type, &max, &interval) != kIOReturnSuccess) continue;
    if (type != kUSBInterrupt) continue;
    if (dir == kUSBIn && !s->in_pipe) { s->in_pipe = i; s->in_max = max; }
    if (dir == kUSBOut && !s->out_pipe) s->out_pipe = i;
  }
  if (!s->in_pipe) return -1;
  kr = (*s->intf)->CreateInterfaceAsyncEventSource(s->intf, &s->src);
  if (kr != kIOReturnSuccess || s->src == NULL) return -1;
  CFRunLoopAddSource(CFRunLoopGetCurrent(), s->src, kCFRunLoopCommonModes);
  return 0;
}

int padusb_slots(void) { return nslots; }
int padusb_interfaces_before(void) { return before; }

int padusb_open(FILE *log, padusb_packet_fn fn, void *ctx) {
  CFMutableDictionaryRef match;
  CFNumberRef num;
  SInt32 v;
  io_iterator_t it = 0;
  io_service_t svc, dev_svc = 0;
  IOCFPlugInInterface **plug = NULL;
  IOUSBConfigurationDescriptorPtr cfg = NULL;
  IOUSBFindInterfaceRequest req;
  SInt32 score = 0;
  IOReturn kr;
  int found = 0, i, bad = 0;

  lg = log ? log : stdout;
  cb = fn;
  cbctx = ctx;
  gettimeofday(&t0, NULL);
  signal(SIGALRM, watchdog);
  closing = 0;
  closed = 0;
  nslots = 0;
  configured = 0;
  opened_dev = 0;
  dev = NULL;

  step("find the device 045e:02aa");
  match = IOServiceMatching(kIOUSBDeviceClassName);
  v = 0x045e;
  num = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt32Type, &v);
  CFDictionarySetValue(match, CFSTR(kUSBVendorID), num);
  CFRelease(num);
  v = 0x02aa;
  num = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt32Type, &v);
  CFDictionarySetValue(match, CFSTR(kUSBProductID), num);
  CFRelease(num);
  kr = IOServiceGetMatchingServices(kIOMasterPortDefault, match, &it);
  if (kr != KERN_SUCCESS) { done(kr); closed = 1; return 2; }
  while ((svc = IOIteratorNext(it)) != 0) {
    if (found++ == 0) dev_svc = svc;
    else IOObjectRelease(svc);
  }
  IOObjectRelease(it);
  done(kIOReturnSuccess);
  if (found != 1) {
    fprintf(lg, "padusb: %d devices 045e:02aa (1 expected); nothing changed\n", found);
    if (dev_svc) IOObjectRelease(dev_svc);
    closed = 1;
    return found == 0 ? 1 : 4;
  }

  step("create the device interface (no open)");
  kr = IOCreatePlugInInterfaceForService(dev_svc, kIOUSBDeviceUserClientTypeID, kIOCFPlugInInterfaceID, &plug, &score);
  IOObjectRelease(dev_svc);
  if (kr != kIOReturnSuccess || plug == NULL) { done(kr); closed = 1; return 2; }
  kr = (*plug)->QueryInterface(plug, CFUUIDGetUUIDBytes(kIOUSBDeviceInterfaceID), (LPVOID *)&dev);
  (*plug)->Release(plug);
  if (done(kr) != kIOReturnSuccess || dev == NULL) { dev = NULL; closed = 1; return 2; }
  if ((*dev)->GetConfigurationDescriptorPtr(dev, 0, &cfg) != kIOReturnSuccess || cfg == NULL) {
    fprintf(lg, "padusb: no configuration descriptor; nothing changed\n");
    (*dev)->Release(dev);
    dev = NULL;
    closed = 1;
    return 2;
  }
  before = count_interfaces();
  fprintf(lg, "state before: interfaces %d (%s); configuration value %u\n", before,
          before == 0 ? "not configured" : before > 0 ? "configured: left as it is" : "not read", cfg->bConfigurationValue);
  if (before < 0) { (*dev)->Release(dev); dev = NULL; closed = 1; return 2; }

  step("USBDeviceOpen");
  kr = done((*dev)->USBDeviceOpen(dev));
  if (kr != kIOReturnSuccess) {
    fprintf(lg, "padusb: the device could not be opened%s; nothing changed\n",
            kr == kIOReturnExclusiveAccess ? " (open by someone else)" : "");
    (*dev)->Release(dev);
    dev = NULL;
    closed = 1;
    return kr == kIOReturnExclusiveAccess ? 5 : 2;
  }
  opened_dev = 1;

  if (before == 0) {
    static char name[48];
    snprintf(name, sizeof name, "SetConfiguration(%u): the first write", cfg->bConfigurationValue);
    step(name);
    if (done((*dev)->SetConfiguration(dev, cfg->bConfigurationValue)) != kIOReturnSuccess) {
      padusb_close();
      return 2;
    }
    configured = 1;
  }

  step("list the interfaces");
  req.bInterfaceClass = req.bInterfaceSubClass = req.bInterfaceProtocol = req.bAlternateSetting =
      kIOUSBFindInterfaceDontCare;
  kr = (*dev)->CreateInterfaceIterator(dev, &req, &it);
  done(kr);
  if (kr != kIOReturnSuccess) { padusb_close(); return 2; }
  while ((svc = IOIteratorNext(it)) != 0) {
    IOCFPlugInInterface **ip = NULL;
    IOUSBInterfaceInterface **intf = NULL;
    UInt8 inum = 0, cls = 0, sub = 0, pr = 0;
    if (IOCreatePlugInInterfaceForService(svc, kIOUSBInterfaceUserClientTypeID, kIOCFPlugInInterfaceID, &ip, &score) ==
            kIOReturnSuccess && ip != NULL) {
      (*ip)->QueryInterface(ip, CFUUIDGetUUIDBytes(kIOUSBInterfaceInterfaceID), (LPVOID *)&intf);
      (*ip)->Release(ip);
    }
    if (intf != NULL) {
      (*intf)->GetInterfaceNumber(intf, &inum);
      (*intf)->GetInterfaceClass(intf, &cls);
      (*intf)->GetInterfaceSubClass(intf, &sub);
      (*intf)->GetInterfaceProtocol(intf, &pr);
      (*intf)->Release(intf);
      if (cls == 255 && sub == 93 && pr == 129 && nslots < MAX_SLOTS) {
        struct uslot *s = &slots[nslots];
        memset(s, 0, sizeof *s);
        s->index = nslots++;
        s->number = inum;
        fprintf(lg, "         interface %u -> slot %d\n", inum, s->index);
        if (open_slot(s, svc) != 0) bad = 1;
      }
    }
    IOObjectRelease(svc);
  }
  IOObjectRelease(it);
  if (nslots == 0 || bad) {
    fprintf(lg, "padusb: %s\n", nslots == 0 ? "no pad interfaces" : "a pad interface could not be opened");
    padusb_close();
    return 2;
  }
  for (i = 0; i < nslots; i++) start_read(&slots[i]);
  fprintf(lg, "%8.3f reading on %d slots\n", now(), nslots);
  fflush(lg);
  return 0;
}

int padusb_close(void) {
  int i, rc = 0, after = -1;
  if (closed) return 0;
  closing = 1;
  fprintf(lg, "%8.3f put back: begin\n", now());
  for (i = 0; i < nslots; i++) {
    struct uslot *s = &slots[i];
    if (!s->opened) continue;
    step("AbortPipe (in, out)");
    if (s->in_pipe) (*s->intf)->AbortPipe(s->intf, s->in_pipe);
    if (s->out_pipe) (*s->intf)->AbortPipe(s->intf, s->out_pipe);
    done(kIOReturnSuccess);
  }
  if (nslots) {
    g_step = "collect the aborted reads";
    alarm(STEP_SECONDS);
    CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.3, false);
    alarm(0);
  }
  for (i = 0; i < nslots; i++) {
    struct uslot *s = &slots[i];
    if (s->src) {
      CFRunLoopRemoveSource(CFRunLoopGetCurrent(), s->src, kCFRunLoopCommonModes);
      s->src = NULL;
    }
    if (s->opened) {
      step("USBInterfaceClose");
      if (done((*s->intf)->USBInterfaceClose(s->intf)) != kIOReturnSuccess) rc = 2;
      s->opened = 0;
    }
    if (s->intf) {
      (*s->intf)->Release(s->intf);
      s->intf = NULL;
    }
  }
  if (configured) {
    step("SetConfiguration(0): back to not configured");
    if (done((*dev)->SetConfiguration(dev, 0)) != kIOReturnSuccess) rc = 2;
    configured = 0;
  }
  if (opened_dev) {
    step("USBDeviceClose");
    if (done((*dev)->USBDeviceClose(dev)) != kIOReturnSuccess) rc = 2;
    opened_dev = 0;
  }
  if (dev) {
    for (i = 0; i < 10; i++) {
      after = count_interfaces();
      if (after == before) break;
      usleep(100000);
    }
    (*dev)->Release(dev);
    dev = NULL;
  }
  fprintf(lg, "state after: interfaces %d (before %d)%s\n", after, before, after == before ? "" : ": NOT as found");
  if (after != before) rc = 2;
  fflush(lg);
  closed = 1;
  return rc;
}
