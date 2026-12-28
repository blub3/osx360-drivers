/*
 * k10-attach.c (2026-12-28, gpusys; queue row 237, P9): one full-screen attach as root on a boot whose XenosGPU has no
 * XenosGPUFullScreenTest, by libxenos' xenos_fullscreen_attach (the App GLD's call), and what the kernel answers.
 * XenosGPU 0.0.6d13 (K10's fix, XenosGPUClient.cpp screen()) refuses it with kIOReturnNotPermitted (0xe00002e2) and logs
 * "XenosGPU: full screen attach refused for pid N: XenosGPUFullScreenTest is not true" (at most 20 a boot). Through
 * 0.0.6d12 the attach went on to the screen surface's, which an administrator client gets with XenosGPUScreenTest (the
 * default's archive has it), the seed fence in the answer.
 *
 *   k10-attach        as root. Refused before the attach (exit 2) unless: root; XenosGPU there; XenosGPUFullScreenTest
 *                     not true (absent or false: with the key the attach would be a real full-screen attach); the
 *                     screen surface free (ScreenStatus 0).
 *
 * If the attach is answered with success (the old path), the tool detaches at once: before a present nothing is shown
 * (XenosGPU_Flip.cpp, screenAction: the attach seeds the second buffer, the flip waits for the client's first present),
 * and the client's close detaches too (XenosGPUClient::clientClose, closeScanoutTest). It then says FAIL.
 * Lines:
 *   k10-attach: pid N
 *   k10-attach: XenosGPUFullScreenTest absent|not true, XenosGPUScreenTest true|not true|absent
 *   k10-attach: status before S
 *   k10-attach: attach 0x%08x value V (0xe00002e2 is kIOReturnNotPermitted)
 *   k10-attach: status after S (this client), after its close T (a new client)
 *   k10-attach: PASS | FAIL (...)
 * exit 0 PASS (refused with kIOReturnNotPermitted, value 0, the status 0 before and after), 1 FAIL, 2 refused before the
 * attach. It allocates nothing and submits nothing.
 *
 * Build (G5, as fs-test):
 *   gcc -arch ppc -mlong-double-64 -static-libgcc -mmacosx-version-min=10.4 -isysroot /Developer/SDKs/MacOSX10.4u.sdk \
 *       -std=gnu99 -Wall -Wextra -O2 -I libxenos -I XenosGPU/src -o k10-attach XenosGPU/test/k10-attach.c \
 *       libxenos/xenos_client.c XenosGPU/src/XenosCommandCheck.c -framework IOKit -framework CoreFoundation
 */
#include <stdio.h>
#include <stdint.h>
#include <unistd.h>
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include "xenos_client.h"
#include "XenosGPUProtocol.h"

/* 1 true, 0 false or another type, -1 absent, -2 no XenosGPU (as fs-test's). */
static int property(const char *name) {
  io_service_t service = IOServiceGetMatchingService(kIOMasterPortDefault, IOServiceMatching("XenosGPU"));
  CFStringRef key;
  CFTypeRef value;
  int found;
  if (service == 0) return -2;
  key = CFStringCreateWithCString(kCFAllocatorDefault, name, kCFStringEncodingASCII);
  value = IORegistryEntryCreateCFProperty(service, key, kCFAllocatorDefault, 0);
  CFRelease(key);
  IOObjectRelease(service);
  if (value == NULL) return -1;
  found = CFGetTypeID(value) == CFBooleanGetTypeID() && CFBooleanGetValue((CFBooleanRef)value) ? 1 : 0;
  CFRelease(value);
  return found;
}

static const char *word(int found) {
  return found == 1 ? "true" : found == 0 ? "not true" : found == -1 ? "absent" : "(no XenosGPU)";
}

/* ScreenStatus by a client of its own: 0 not attached, 1 attached, 2 shown; 9 if it could not be read. */
static uint32_t statusByNewClient(void) {
  XenosClient client;
  uint32_t status = 9;
  if (xenos_open(&client) != KERN_SUCCESS) return 9;
  if (xenos_fullscreen_status(&client, &status) != KERN_SUCCESS) status = 9;
  xenos_close(&client);
  return status;
}

int main(void) {
  XenosClient client;
  uint32_t before = 9, after = 9, closed, value = 0;
  kern_return_t kr;
  const int full = property("XenosGPUFullScreenTest"), screen = property("XenosGPUScreenTest");
  const char *refusal = geteuid() != 0 ? "needs root" : full == -2 ? "no XenosGPU" :
                        full == 1 ? "XenosGPUFullScreenTest is true (this test needs a boot without it)" : NULL;
  printf("k10-attach: pid %d\n", (int)getpid());
  printf("k10-attach: XenosGPUFullScreenTest %s, XenosGPUScreenTest %s\n", word(full), word(screen));
  if (refusal == NULL) {
    before = statusByNewClient();
    if (before != 0) refusal = "the screen surface is not free";
  }
  printf("k10-attach: status before %u\n", before);
  if (refusal == NULL && xenos_open(&client) != KERN_SUCCESS) refusal = "the GPU client did not open";
  if (refusal != NULL) {
    printf("k10-attach: REFUSED, nothing attached: %s\n", refusal);
    return 2;
  }
  kr = xenos_fullscreen_attach(&client, 0, &value);
  printf("k10-attach: attach 0x%08x value %u (0x%08x is kIOReturnNotPermitted)\n", kr, value, kIOReturnNotPermitted);
  fflush(stdout);
  if (kr == KERN_SUCCESS) {   /* the old path: away again before any present */
    const kern_return_t detach = xenos_screen(&client, kXenosGPUScreenDetach, 0, NULL);
    printf("k10-attach: the attach was taken: detached at once, 0x%08x\n", detach);
  }
  if (xenos_fullscreen_status(&client, &after) != KERN_SUCCESS) after = 9;
  xenos_close(&client);
  closed = statusByNewClient();
  printf("k10-attach: status after %u (this client), after its close %u (a new client)\n", after, closed);
  if (kr == kIOReturnNotPermitted && value == 0 && after == 0 && closed == 0) {
    printf("k10-attach: PASS\n");
    return 0;
  }
  printf("k10-attach: FAIL (%s)\n", kr == KERN_SUCCESS ? "the attach was taken" :
         kr != kIOReturnNotPermitted ? "another answer than kIOReturnNotPermitted" :
         value != 0 ? "a value with the refusal" : "the screen surface not free after the refusal");
  return 1;
}
