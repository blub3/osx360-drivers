/*
 * fake-fs-hold.c: the dry run of fs-test's hold (row 315) on the G5, which has no XenosGPU. Linked in place of
 * libxenos/xenos_client.c, it answers fs-test's GPU client calls and the IOKit and uid calls fs-test makes itself
 * (property(), the root check); a definition in the program wins over the framework's at the static link. Never on the Xbox.
 * FAKE_CASE (default ok):
 *   ok          attach 0x0F800000, the present shown (status 2), next 0x1F800000; the detach brings the desktop (status 0)
 *   presentfail the present answers kIOReturnTimeout (status stays 1)
 *   status1     the present answers success, but the status stays 1
 *   samenext    the present answers success and status 2, but the next buffer is the frame's own
 *   other       attach 0x1F800000, next 0x0F800000 (the other buffer shown)
 *   busy        the screen not free before the attach (status 1)
 *   attachfail  the attach answers kIOReturnNotPermitted
 *   submitfail  the submit answers kIOReturnBadArgument (reason 7)
 *   lost        the status falls to 0 three seconds into the hold (as the watchdog would)
 *   nodesk      the detach answers success, but the status stays 2 (the desktop does not come back)
 * FAKE_WATCHDOG: XenosGPUFullScreenWatchdogMS (25000; "absent": no key); FAKE_UID: geteuid (0); FAKE_NOKEY=1:
 * XenosGPUFullScreenTest absent. Every call is written to stderr with its time since the start ("FAKE t call ...").
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <mach/mach_time.h>
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include "xenos_client.h"

static double t0 = -1;
static double since(void) {
  static mach_timebase_info_data_t base;
  double t;
  if (base.denom == 0) mach_timebase_info(&base);
  t = (double)mach_absolute_time() * base.numer / base.denom / 1e9;
  if (t0 < 0) t0 = t;
  return t - t0;
}
static const char *fakeCase(void) {
  const char *c = getenv("FAKE_CASE");
  return c != NULL ? c : "ok";
}
static int is(const char *name) { return strcmp(fakeCase(), name) == 0; }
static void say(const char *what, unsigned a, unsigned b) { fprintf(stderr, "FAKE %.3f %s 0x%08x 0x%08x\n", since(), what, a, b); }

static uint32_t gStatus, gBack, gPresents, gStatusCalls;
static double gShownAt = -1;

/* IOKit and the uid, as fs-test's property() and its root check call them. */
io_service_t IOServiceGetMatchingService(mach_port_t master, CFDictionaryRef matching) {
  (void)master;
  if (matching != NULL) CFRelease(matching);
  return 1;
}
kern_return_t IOObjectRelease(io_object_t object) { (void)object; return KERN_SUCCESS; }
CFTypeRef IORegistryEntryCreateCFProperty(io_registry_entry_t entry, CFStringRef key, CFAllocatorRef allocator,
                                          IOOptionBits options) {
  char name[128];
  const char *w = getenv("FAKE_WATCHDOG");
  (void)entry; (void)allocator; (void)options;
  if (!CFStringGetCString(key, name, sizeof name, kCFStringEncodingASCII)) return NULL;
  if (strcmp(name, "XenosGPUFullScreenTest") == 0) return getenv("FAKE_NOKEY") != NULL ? NULL : kCFBooleanTrue;
  if (strcmp(name, "XenosGPUScreenTest") == 0 || strcmp(name, "XenosGPUFullScreenUser") == 0) return kCFBooleanTrue;
  if (strcmp(name, "XenosGPUFullScreenWatchdogMS") == 0) {
    SInt32 ms = 25000;
    if (w != NULL && strcmp(w, "absent") == 0) return NULL;
    if (w != NULL) ms = (SInt32)atoi(w);
    return CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt32Type, &ms);
  }
  return NULL;
}
uid_t geteuid(void) {
  const char *u = getenv("FAKE_UID");
  return u != NULL ? (uid_t)atoi(u) : 0;
}

/* fs-test's GPU client calls. */
kern_return_t xenos_open(XenosClient *client) {
  memset(client, 0, sizeof *client);
  client->submitWords = 7680;
  gStatus = is("busy") ? 1 : 0;
  say("open", 0, 0);
  return KERN_SUCCESS;
}
void xenos_close(XenosClient *client) {
  (void)client;
  say("close", gPresents, gStatusCalls);
}
uint32_t xenos_submit_words(const XenosClient *client) { return client->submitWords ? client->submitWords : 4096; }
kern_return_t xenos_alloc(XenosClient *client, uint32_t bytes, XenosBuffer *buffer) {
  (void)client;
  uint32_t *words = calloc(bytes / 4 + 1, 4);
  if (words == NULL) return kIOReturnNoMemory;
  buffer->handle = 1;
  buffer->gpu = 0x09000000;
  buffer->size = bytes;
  buffer->cpu = words;
  say("alloc", bytes, buffer->gpu);
  return KERN_SUCCESS;
}
kern_return_t xenos_free(XenosClient *client, XenosBuffer *buffer) { (void)client; (void)buffer; return KERN_SUCCESS; }
kern_return_t xenos_fullscreen_attach(XenosClient *client, uint32_t flags, uint32_t *back) {
  (void)client;
  if (is("attachfail")) {
    say("attach-refused", flags, 0);
    return kIOReturnNotPermitted;
  }
  say("attach", flags, 0);
  gBack = is("other") ? 0x1F800000u : 0x0F800000u;
  *back = gBack;
  gStatus = 1;
  return KERN_SUCCESS;
}
kern_return_t xenos_submit(XenosClient *client, const XenosBuffer *buffer, uint32_t offset, uint32_t words,
                           uint32_t *sequence, uint32_t *reason, uint32_t *word) {
  (void)client; (void)buffer; (void)offset;
  say("submit", words, 0);
  if (is("submitfail")) {
    *reason = 7;
    *word = 3;
    return kIOReturnBadArgument;
  }
  *sequence = 41;
  return KERN_SUCCESS;
}
kern_return_t xenos_last_refusal(XenosClient *client, uint32_t *reason, uint32_t *word, uint32_t *detail) {
  (void)client;
  *reason = 7;
  *word = 3;
  *detail = 0;
  return KERN_SUCCESS;
}
kern_return_t xenos_wait(XenosClient *client, uint32_t sequence, uint32_t timeoutMS, uint32_t *completed, uint32_t *elapsed) {
  (void)client; (void)timeoutMS;
  *completed = sequence;
  *elapsed = 0;
  return KERN_SUCCESS;
}
kern_return_t xenos_fullscreen_present(XenosClient *client, uint32_t fence, uint32_t *next) {
  (void)client;
  gPresents++;
  say("present", fence, gPresents);
  usleep(16000);
  if (is("presentfail")) return kIOReturnTimeout;
  *next = is("samenext") ? gBack : gBack == 0x0F800000u ? 0x1F800000u : 0x0F800000u;
  if (!is("status1")) gStatus = 2;
  gShownAt = since();
  return KERN_SUCCESS;
}
kern_return_t xenos_fullscreen_detach(XenosClient *client) {
  (void)client;
  say("detach", gPresents, gStatusCalls);
  if (!is("nodesk")) gStatus = 0;
  return KERN_SUCCESS;
}
kern_return_t xenos_fullscreen_status(XenosClient *client, uint32_t *status) {
  (void)client;
  gStatusCalls++;
  if (is("lost") && gShownAt >= 0 && since() - gShownAt > 3.0) gStatus = 0;
  *status = gStatus;
  return KERN_SUCCESS;
}
