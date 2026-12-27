/*
 * test-client-words.c: the client half of A1 (decision 50) in libxenos' xenos_client.c, on a Mac without XenosGPU (the
 * G5): the rule for XenosGPUSubmitWords, xenos_open without the service, and xenos_submit refusing above the limit
 * before any kernel call. With a client whose connection is MACH_PORT_NULL a kernel call answers an IPC error, never
 * kIOReturnBadArgument, so the answer tells which side refused.
 *   gcc -arch ppc -mmacosx-version-min=10.4 -isysroot /Developer/SDKs/MacOSX10.4u.sdk -std=gnu99 -Wall -Wextra \
 *       -I libxenos -I XenosGPU/src -o test-client-words XenosGPU/test/test-client-words.c libxenos/xenos_client.c \
 *       -framework IOKit -framework CoreFoundation
 * 0.0.6d10 (decision 73): the ceiling is kXenosCheckLimitWords = 15,360; a kernel with the 32 KiB ring publishes 7,680.
 */
#include <stdio.h>
#include <string.h>
#include "xenos_client.h"
#include "XenosCommandCheck.h"

static unsigned checks, failures;
static void expect(int ok, const char *what, long long a, long long b) {
  checks++;
  if (!ok) failures++;
  printf("  %s %-66s %lld %lld\n", ok ? "ok:  " : "FAIL:", what, a, b);
}

static kern_return_t submit(XenosClient *client, uint32_t words, uint32_t *s, uint32_t *r, uint32_t *w) {
  XenosBuffer buffer;
  memset(&buffer, 0, sizeof(buffer));
  *s = *r = *w = 0xFFFFFFFF;
  return xenos_submit(client, &buffer, 0, words, s, r, w);
}

int main(void) {
  static const struct { int found; long long value; uint32_t want; } rule[] = {
    { 0, 0, 4096 }, { 0, 7680, 4096 }, { 1, 0, 4096 }, { 1, -5, 4096 }, { 1, 4095, 4096 }, { 1, 4096, 4096 },
    { 1, 6000, 6000 }, { 1, 7680, 7680 }, { 1, 7681, 7681 }, { 1, 15360, 15360 }, { 1, 15361, 15360 },
    { 1, 1LL << 40, 15360 }
  };
  XenosClient client;
  uint32_t i, s, r, w;
  kern_return_t kr;
  char what[100];
  for (i = 0; i < sizeof(rule) / sizeof(rule[0]); i++) {
    snprintf(what, sizeof(what), "rule: found %d, value %lld", rule[i].found, rule[i].value);
    expect(xenos_submit_words_for(rule[i].found, rule[i].value) == rule[i].want, what,
           xenos_submit_words_for(rule[i].found, rule[i].value), rule[i].want);
  }
  memset(&client, 0, sizeof(client));
  expect(xenos_submit_words(&client) == kXenosCheckMaxWords, "a client not opened: 4096", xenos_submit_words(&client),
         kXenosCheckMaxWords);
  kr = xenos_open(&client);
  expect(kr == kIOReturnNotFound && xenos_submit_words(&client) == 4096, "xenos_open without XenosGPU: not found, 4096", kr,
         xenos_submit_words(&client));
  memset(&client, 0, sizeof(client));
  kr = submit(&client, 4097, &s, &r, &w);
  expect(kr == kIOReturnBadArgument && s == 0 && r == 0 && w == 0, "4097 words at 4096: refused here, all three 0", kr, r);
  kr = submit(&client, 4096, &s, &r, &w);
  expect(kr != kIOReturnBadArgument && kr != KERN_SUCCESS, "4096 words at 4096: passed to the kernel (an IPC error)", kr, 0);
  client.submitWords = 7680;
  expect(xenos_submit_words(&client) == 7680, "a client told 7680: 7680", xenos_submit_words(&client), 7680);
  kr = submit(&client, 7680, &s, &r, &w);
  expect(kr != kIOReturnBadArgument && kr != KERN_SUCCESS, "7680 words at 7680: passed to the kernel (an IPC error)", kr, 0);
  kr = submit(&client, 7681, &s, &r, &w);
  expect(kr == kIOReturnBadArgument && s == 0 && r == 0 && w == 0, "7681 words at 7680: refused here, all three 0", kr, r);
  client.submitWords = 15360;
  kr = submit(&client, 15360, &s, &r, &w);
  expect(kr != kIOReturnBadArgument && kr != KERN_SUCCESS, "15360 words at 15360: passed to the kernel (an IPC error)", kr, 0);
  kr = submit(&client, 15361, &s, &r, &w);
  expect(kr == kIOReturnBadArgument && s == 0 && r == 0 && w == 0, "15361 words at 15360: refused here, all three 0", kr, r);
  client.submitWords = 100000;
  expect(xenos_submit_words(&client) == kXenosCheckLimitWords && kXenosCheckLimitWords == 15360,
         "a client told 100000: 15360", xenos_submit_words(&client), kXenosCheckLimitWords);
  printf("test-client-words: %u checks, %u failures: %s\n", checks, failures, failures ? "FAIL" : "PASS");
  return failures ? 1 : 0;
}
