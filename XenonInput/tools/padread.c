/*
 * padread.c: reads the wireless pads through the console's receiver 045e:02aa (the `input` thread's step I2,
 * docs/input-controller-study.md sections 7 and 7.1).
 *
 * Usage: padread [SECONDS [PROTOCOL]]    SECONDS of reading (default 180, at most 900); PROTOCOL the
 *                                        bInterfaceProtocol of the pad interfaces (default 129)
 *
 * What it does, in order, each step announced on its own line before the call:
 *   1  finds the device and creates IOUSBLib's device interface; counts the interfaces it has now (0: not configured)
 *   2  USBDeviceOpen
 *   3  SetConfiguration(the first configuration's value), only when the device had no interfaces: the first write
 *   4  opens the pad interfaces (class 255, subclass 93, PROTOCOL; at most four, in the order IOUSBFamily lists them)
 *      and starts a read on each one's interrupt-in pipe
 *   5  for SECONDS prints joins (08 80), leaves (08 00) and reports; on each join it sends that slot's LED command
 *      once (12 bytes on the slot's interrupt-out pipe); an info packet (byte 1 = 0x0F) is never printed raw
 *   6  puts back, in this order: aborts the pipes, closes the interfaces, SetConfiguration(0) only when step 3 ran,
 *      USBDeviceClose; then a summary per slot for the criteria
 * It never resets or re-enumerates the device, sends no request to the receiver beyond SET_CONFIGURATION and the LED
 * commands, and sends nothing to the system controller.
 *
 * If a call does not return: a watchdog ends the program 10 s after a step began (exit 3, the step named). When the
 * process ends, IOUSBFamily's user clients close what it held open (IOUSBDeviceUserClient::clientDied and
 * IOUSBInterfaceUserClient::clientClose, IOUSBFamily-281.4.1); a configuration set in step 3 then stays set.
 * SIGTERM, SIGINT, SIGHUP and SIGPIPE (the SSH connection gone) end the reading early and the put-back still runs.
 *
 * Exit: 0 read and put back; 1 no device; 2 an IOKit call failed (the put-back was still done as far as it goes);
 * 3 the watchdog fired; 4 more than one device; 5 the device is open by someone else (nothing changed).
 *
 * Build (G5, Mac OS X 10.5, Xcode 3.1, in ~/osx360-build/input/):
 *   gcc -std=c99 -Wall -Wextra -arch ppc -mmacosx-version-min=10.4 -isysroot /Developer/SDKs/MacOSX10.4u.sdk \
 *     -framework IOKit -framework CoreFoundation -o padread padread.c
 */
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOCFPlugIn.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/usb/IOUSBLib.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>
#include "padproto.h"

#define MAX_SLOTS 4
#define STEP_SECONDS 10
#define STICK_STEP 2048      /* a stick line only when it moved more than this */
#define QUIET_LIMIT 20       /* status and other packets printed per slot, then only counted */

struct slot {
  IOUSBInterfaceInterface **intf;
  CFRunLoopSourceRef src;
  int index, opened, reading, writing, errors, quiet;
  UInt8 number, in_pipe, out_pipe;
  UInt16 in_max;
  UInt8 buf[64], led[12];
  struct pad_state last;
  int have_last;
  struct pad_seen seen;
};

static volatile sig_atomic_t stopping = 0;
static const char *volatile g_step = "start";
static struct timeval t0;
static struct slot slots[MAX_SLOTS];
static int nslots = 0;

static double now(void) {
  struct timeval t;
  gettimeofday(&t, NULL);
  return (double)(t.tv_sec - t0.tv_sec) + (double)(t.tv_usec - t0.tv_usec) / 1e6;
}

static void watchdog(int sig) {
  static const char a[] = "padread: watchdog: no answer in 10 s in step '", b[] = "', exit 3\n";
  const char *s = g_step;
  (void)sig;
  write(1, a, sizeof a - 1);
  write(1, s, strlen(s));
  write(1, b, sizeof b - 1);
  _exit(3);
}

static void on_stop(int sig) {
  (void)sig;
  stopping = 1;
}

static void step(const char *name) {
  g_step = name;
  printf("%8.3f step: %s\n", now(), name);
  alarm(STEP_SECONDS);
}

static IOReturn done(IOReturn kr) {
  alarm(0);
  printf("%8.3f   -> 0x%08x%s\n", now(), kr, kr == kIOReturnSuccess ? " ok" : "");
  return kr;
}

static void start_read(struct slot *s);

static void led_done(void *refcon, IOReturn result, void *arg0) {
  struct slot *s = (struct slot *)refcon;
  (void)arg0;
  s->writing = 0;
  printf("%8.3f slot %d LED command: 0x%08x\n", now(), s->index, result);
}

static void handle_packet(struct slot *s, const UInt8 *p, unsigned n) {
  int k = pad_classify(p, n);
  struct pad_state st;
  char names[128];
  switch (k) {
    case PAD_JOIN:
      s->seen.joins++;
      s->have_last = 0;
      printf("%8.3f slot %d join (08 %02x)\n", now(), s->index, p[1]);
      if (s->out_pipe && !s->writing) {
        IOReturn kr;
        pad_led_command((unsigned)s->index, s->led);
        kr = (*s->intf)->WritePipeAsync(s->intf, s->out_pipe, s->led, sizeof s->led, led_done, s);
        if (kr == kIOReturnSuccess) s->writing = 1;
        printf("%8.3f slot %d LED command sent: 00 00 08 %02x, 0x%08x\n", now(), s->index, s->led[3], kr);
      }
      break;
    case PAD_LEAVE:
      s->seen.leaves++;
      s->have_last = 0;
      printf("%8.3f slot %d leave (08 %02x)\n", now(), s->index, p[1]);
      break;
    case PAD_REPORT:
      s->seen.reports++;
      pad_decode(p + 4, &st);
      pad_seen_add(&s->seen, &st);
      if (!s->have_last || pad_changed(&s->last, &st, STICK_STEP)) {
        pad_button_names(st.buttons, names, sizeof names);
        printf("%8.3f slot %d report: buttons %s; lt %u rt %u; left %d %d; right %d %d\n", now(), s->index, names,
               st.lt, st.rt, st.lx, st.ly, st.rx, st.ry);
        s->last = st;
        s->have_last = 1;
      }
      break;
    case PAD_INFO:
      s->seen.infos++;
      printf("%8.3f slot %d info packet, %u bytes (not printed: it differs per pad)\n", now(), s->index, n);
      break;
    default:
      if (k == PAD_STATUS) s->seen.statuses++;
      else if (k == PAD_SHORT) s->seen.shorts++;
      else s->seen.others++;
      if (s->quiet++ < QUIET_LIMIT) {
        unsigned i;
        printf("%8.3f slot %d %s packet, %u bytes:", now(), s->index, pad_kind_name(k), n);
        for (i = 0; i < n && i < 4; i++) printf(" %02x", p[i]);
        printf("\n");
      }
      break;
  }
}

static void read_done(void *refcon, IOReturn result, void *arg0) {
  struct slot *s = (struct slot *)refcon;
  unsigned n = (unsigned)(uintptr_t)arg0;
  s->reading = 0;
  if (result == kIOReturnAborted) return;
  if (result != kIOReturnSuccess) {
    s->errors++;
    printf("%8.3f slot %d read error 0x%08x (%d)\n", now(), s->index, result, s->errors);
    if (s->errors >= 10) {
      printf("%8.3f slot %d: 10 read errors, reading stopped on this slot\n", now(), s->index);
      return;
    }
  } else {
    handle_packet(s, s->buf, n > sizeof s->buf ? (unsigned)sizeof s->buf : n);
  }
  if (!stopping) start_read(s);
}

static void start_read(struct slot *s) {
  UInt32 size = s->in_max && s->in_max < sizeof s->buf ? s->in_max : (UInt32)sizeof s->buf;
  IOReturn kr = (*s->intf)->ReadPipeAsync(s->intf, s->in_pipe, s->buf, size, read_done, s);
  if (kr == kIOReturnSuccess) s->reading = 1;
  else printf("%8.3f slot %d ReadPipeAsync: 0x%08x\n", now(), s->index, kr);
}

/* Counts the interfaces the device has in the registry now (no request on the bus). */
static int count_interfaces(IOUSBDeviceInterface **dev) {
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

/* Opens one pad interface and finds its interrupt pipes. Returns 0 when it can be read. */
static int open_slot(struct slot *s, io_service_t svc) {
  IOCFPlugInInterface **plug = NULL;
  SInt32 score = 0;
  UInt8 neps = 0, i;
  IOReturn kr;
  kr = IOCreatePlugInInterfaceForService(svc, kIOUSBInterfaceUserClientTypeID, kIOCFPlugInInterfaceID, &plug, &score);
  if (kr != kIOReturnSuccess || plug == NULL) {
    printf("padread: slot %d: IOCreatePlugInInterfaceForService: 0x%08x\n", s->index, kr);
    return -1;
  }
  kr = (*plug)->QueryInterface(plug, CFUUIDGetUUIDBytes(kIOUSBInterfaceInterfaceID), (LPVOID *)&s->intf);
  (*plug)->Release(plug);
  if (kr != kIOReturnSuccess || s->intf == NULL) {
    printf("padread: slot %d: QueryInterface: 0x%08x\n", s->index, kr);
    s->intf = NULL;
    return -1;
  }
  step("USBInterfaceOpen");
  if (done((*s->intf)->USBInterfaceOpen(s->intf)) != kIOReturnSuccess) return -1;
  s->opened = 1;
  (*s->intf)->GetNumEndpoints(s->intf, &neps);
  for (i = 1; i <= neps; i++) {
    UInt8 dir = 0, num = 0, type = 0, interval = 0;
    UInt16 max = 0;
    if ((*s->intf)->GetPipeProperties(s->intf, i, &dir, &num, &type, &max, &interval) != kIOReturnSuccess) continue;
    printf("         slot %d pipe %u: endpoint %u %s, type %u, max packet %u, interval %u\n", s->index, i, num,
           dir == kUSBIn ? "in" : "out", type, max, interval);
    if (type != kUSBInterrupt) continue;
    if (dir == kUSBIn && !s->in_pipe) { s->in_pipe = i; s->in_max = max; }
    if (dir == kUSBOut && !s->out_pipe) s->out_pipe = i;
  }
  if (!s->in_pipe) {
    printf("padread: slot %d: no interrupt-in pipe\n", s->index);
    return -1;
  }
  kr = (*s->intf)->CreateInterfaceAsyncEventSource(s->intf, &s->src);
  if (kr != kIOReturnSuccess || s->src == NULL) {
    printf("padread: slot %d: CreateInterfaceAsyncEventSource: 0x%08x\n", s->index, kr);
    return -1;
  }
  CFRunLoopAddSource(CFRunLoopGetCurrent(), s->src, kCFRunLoopDefaultMode);
  return 0;
}

int main(int argc, char **argv) {
  long seconds = 180, proto = 129;
  CFMutableDictionaryRef match;
  CFNumberRef num;
  SInt32 v;
  io_iterator_t it = 0;
  io_service_t svc, dev_svc = 0;
  IOCFPlugInInterface **plug = NULL;
  IOUSBDeviceInterface **dev = NULL;
  IOUSBConfigurationDescriptorPtr cfg = NULL;
  IOUSBFindInterfaceRequest req;
  SInt32 score = 0;
  IOReturn kr;
  int found = 0, before, after, configured = 0, rc = 0, i, opened_dev = 0;
  double end, beat;

  setvbuf(stdout, NULL, _IONBF, 0);
  gettimeofday(&t0, NULL);
  if (argc >= 2) seconds = strtol(argv[1], NULL, 0);
  if (argc >= 3) proto = strtol(argv[2], NULL, 0);
  if (argc > 3 || seconds < 1 || seconds > 900 || proto < 0 || proto > 255) {
    fprintf(stderr, "usage: padread [SECONDS (1 to 900) [PROTOCOL]]\n");
    return 2;
  }
  signal(SIGALRM, watchdog);
  signal(SIGTERM, on_stop);
  signal(SIGINT, on_stop);
  signal(SIGHUP, on_stop);
  signal(SIGPIPE, on_stop);
  printf("padread: 045e:02aa, %ld s, pad interfaces 255/93/%ld; never a reset, nothing to the system controller\n",
         seconds, proto);

  step("find the device");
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
  if (kr != KERN_SUCCESS) { done(kr); return 2; }
  while ((svc = IOIteratorNext(it)) != 0) {
    if (found++ == 0) dev_svc = svc;
    else IOObjectRelease(svc);
  }
  IOObjectRelease(it);
  done(kIOReturnSuccess);
  if (found != 1) {
    printf("padread: %d devices 045e:02aa (1 expected); nothing changed\n", found);
    if (dev_svc) IOObjectRelease(dev_svc);
    return found == 0 ? 1 : 4;
  }

  step("create the device interface (no open)");
  kr = IOCreatePlugInInterfaceForService(dev_svc, kIOUSBDeviceUserClientTypeID, kIOCFPlugInInterfaceID, &plug, &score);
  IOObjectRelease(dev_svc);
  if (kr != kIOReturnSuccess || plug == NULL) { done(kr); return 2; }
  kr = (*plug)->QueryInterface(plug, CFUUIDGetUUIDBytes(kIOUSBDeviceInterfaceID), (LPVOID *)&dev);
  (*plug)->Release(plug);
  if (done(kr) != kIOReturnSuccess || dev == NULL) return 2;

  if ((*dev)->GetConfigurationDescriptorPtr(dev, 0, &cfg) != kIOReturnSuccess || cfg == NULL) {
    printf("padread: no configuration descriptor; nothing changed\n");
    (*dev)->Release(dev);
    return 2;
  }
  before = count_interfaces(dev);
  printf("state before: interfaces %d (%s); configuration value %u, %u bytes, max power %u mA\n", before,
         before == 0 ? "not configured" : before > 0 ? "configured: left as it is" : "not read", cfg->bConfigurationValue,
         USBToHostWord(cfg->wTotalLength), cfg->MaxPower * 2);
  if (before < 0) { (*dev)->Release(dev); return 2; }

  step("USBDeviceOpen");
  kr = done((*dev)->USBDeviceOpen(dev));
  if (kr == kIOReturnExclusiveAccess) {
    printf("padread: the device is open by someone else; nothing changed\n");
    (*dev)->Release(dev);
    return 5;
  }
  if (kr != kIOReturnSuccess) { (*dev)->Release(dev); return 2; }
  opened_dev = 1;

  if (before == 0) {
    static char name[48];
    snprintf(name, sizeof name, "SetConfiguration(%u): the first write", cfg->bConfigurationValue);
    step(name);
    if (done((*dev)->SetConfiguration(dev, cfg->bConfigurationValue)) != kIOReturnSuccess) {
      rc = 2;
      goto putback;
    }
    configured = 1;
  }

  step("list the interfaces");
  req.bInterfaceClass = req.bInterfaceSubClass = req.bInterfaceProtocol = req.bAlternateSetting =
      kIOUSBFindInterfaceDontCare;
  kr = (*dev)->CreateInterfaceIterator(dev, &req, &it);
  done(kr);
  if (kr != kIOReturnSuccess) { rc = 2; goto putback; }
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
      printf("         interface %u: class %u subclass %u protocol %u%s\n", inum, cls, sub, pr,
             cls == 255 && sub == 93 && pr == proto ? (nslots < MAX_SLOTS ? " -> pad slot" : " (more than four)") : "");
      if (cls == 255 && sub == 93 && pr == proto && nslots < MAX_SLOTS) {
        struct slot *s = &slots[nslots];
        memset(s, 0, sizeof *s);
        s->index = nslots++;
        s->number = inum;
        pad_seen_init(&s->seen);
        if (open_slot(s, svc) != 0) rc = 2;
      }
    }
    IOObjectRelease(svc);
  }
  IOObjectRelease(it);
  if (nslots == 0) {
    printf("padread: no pad interfaces (class 255, subclass 93, protocol %ld)\n", proto);
    rc = 2;
    goto putback;
  }

  for (i = 0; i < nslots; i++)
    if (slots[i].src) start_read(&slots[i]);
  printf("%8.3f reading %ld s on %d slots: switch a pad on, press each button, move the sticks, pull the triggers, "
         "switch it off\n", now(), seconds, nslots);
  end = now() + (double)seconds;
  beat = now() + 30.0;
  g_step = "read loop";
  while (!stopping && now() < end) {
    alarm(STEP_SECONDS);
    CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.5, false);
    if (now() >= beat) {
      unsigned r = 0;
      for (i = 0; i < nslots; i++) r += slots[i].seen.reports;
      printf("%8.3f alive: reports %u\n", now(), r);
      beat += 30.0;
    }
  }
  alarm(0);
  printf("%8.3f reading ended (%s)\n", now(), stopping ? "a signal" : "the time");

putback:
  printf("%8.3f put back: begin\n", now());
  for (i = 0; i < nslots; i++) {
    struct slot *s = &slots[i];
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
    struct slot *s = &slots[i];
    if (s->src) {
      CFRunLoopRemoveSource(CFRunLoopGetCurrent(), s->src, kCFRunLoopDefaultMode);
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
  }
  if (opened_dev) {
    step("USBDeviceClose");
    if (done((*dev)->USBDeviceClose(dev)) != kIOReturnSuccess) rc = 2;
  }
  for (i = 0; i < 10; i++) { /* removal is synchronous in SetConfiguration (IOUSBFamily-281.4.1); 1 s of margin */
    after = count_interfaces(dev);
    if (after == before) break;
    usleep(100000);
  }
  (*dev)->Release(dev);
  printf("state after: interfaces %d (before %d)%s\n", after, before, after == before ? "" : ": NOT as found");
  if (after != before) rc = 2;

  for (i = 0; i < nslots; i++) {
    struct slot *s = &slots[i];
    char names[128];
    int k, nb = 0;
    for (k = 0; k < 15; k++)
      if (s->seen.buttons & pad_buttons[k].bit) nb++;
    pad_button_names(s->seen.buttons, names, sizeof names);
    printf("summary slot %d interface %u: joins %u leaves %u reports %u info %u status %u other %u short %u errors %d\n",
           s->index, s->number, s->seen.joins, s->seen.leaves, s->seen.reports, s->seen.infos, s->seen.statuses,
           s->seen.others, s->seen.shorts, s->errors);
    if (s->seen.reports)
      printf("summary slot %d: buttons %d of 15 (%s); lt max %u rt max %u; left x %d..%d y %d..%d; right x %d..%d "
             "y %d..%d\n", s->index, nb, names, s->seen.lt_max, s->seen.rt_max, s->seen.min[0], s->seen.max[0],
             s->seen.min[1], s->seen.max[1], s->seen.min[2], s->seen.max[2], s->seen.min[3], s->seen.max[3]);
  }
  printf("padread: done, exit %d\n", rc);
  return rc;
}
