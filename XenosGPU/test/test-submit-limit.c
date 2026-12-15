/*
 * test-submit-limit.c: host tests H1 and H2 of A1 (docs/gpusys-larger-submission.md, section 9). No Xbox needed.
 *   cc -std=c99 -Wall -I XenosGPU/src -o /tmp/test-submit-limit XenosGPU/test/test-submit-limit.c \
 *      XenosGPU/src/XenosCommandCheck.c && /tmp/test-submit-limit
 * H1, the checker: buffers of type-2 NOPs of 1, 4,096, 4,097, 6,144 and 7,680 words are accepted; 7,681 words are
 *   refused as too long before any word is read (the word after the 7,680th is a type-1 header, which would be
 *   refused for another reason); 0 words are empty; a packet that runs past the end of a 7,680-word buffer is refused.
 * H2, the ring: xenosSubmitLimit for the display state XenosGPU writes (165 words) and for others; for every start
 *   position of a drained ring of 8,192 words, a submission of the limit's size writes no ring word twice and does
 *   not leave the write pointer at the start; one word more would. xenosRingRoom at the edges.
 * H3 is test-display-state-words.py.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "XenosCommandCheck.h"
#include "XenosSubmitLimit.h"

enum { kRingWords = 8192, kSaved = 5, kDisplayStateWords = 165 };

static unsigned checks, failures;

static void expect(int ok, const char *what, long a, long b) {
  checks++;
  if (!ok) failures++;
  printf("  %s %-64s %ld %ld\n", ok ? "ok:  " : "FAIL:", what, a, b);
}

static uint32_t gWords[kXenosCheckLimitWords + 1];

static uint32_t check(uint32_t count, XenosCheckResult *result) {
  XenosCheckContext context = { 1920, 1080, NULL, 0, NULL };
  return xenosCheckCommands(gWords, count, &context, result);
}

/* Writes prefix + words + suffix into a drained ring from start, the way XenosGPU::ring wraps; returns 1 if no word
   was written twice and the write pointer did not come back to the start. */
static int ringFits(uint32_t start, uint32_t total) {
  static unsigned char written[kRingWords];
  uint32_t w = start, i;
  memset(written, 0, sizeof(written));
  for (i = 0; i < total; i++) {
    if (written[w]) return 0;
    written[w] = 1;
    if (++w == kRingWords) w = 0;
  }
  return w != start || total == 0;
}

int main(void) {
  XenosCheckResult r;
  uint32_t i, reason;
  static const uint32_t accepted[] = { 1, 4096, 4097, 6144, 7680 };

  printf("H1: the checker's limit\n");
  expect(kXenosCheckMaxWords == 4096 && kXenosCheckLimitWords == 7680, "constants 4096 and 7680", kXenosCheckMaxWords,
         kXenosCheckLimitWords);
  for (i = 0; i <= kXenosCheckLimitWords; i++) gWords[i] = 0x80000000;   /* type 2: filler */
  gWords[kXenosCheckLimitWords] = 0x40000000;                             /* type 1: refused if it were read */
  for (i = 0; i < sizeof(accepted) / sizeof(accepted[0]); i++) {
    char what[64];
    reason = check(accepted[i], &r);
    snprintf(what, sizeof(what), "%u NOP words accepted (reason, word)", accepted[i]);
    expect(reason == kXenosCheckOK && r.word == accepted[i], what, reason, r.word);
  }
  reason = check(kXenosCheckLimitWords + 1, &r);
  expect(reason == kXenosCheckTruncated && r.detail == kXenosCheckLimitWords + 1 && r.word == 0,
         "7681 words refused as too long, before reading (reason, detail)", reason, r.detail);
  reason = check(0xFFFFFFFF, &r);
  expect(reason == kXenosCheckTruncated, "0xFFFFFFFF words refused as too long", reason, r.detail);
  reason = check(0, &r);
  expect(reason == kXenosCheckEmpty, "0 words empty", reason, r.word);
  gWords[kXenosCheckLimitWords - 1] = 0x00010000 | 0x2007;               /* type 0, two registers, one word left */
  reason = check(kXenosCheckLimitWords, &r);
  expect(reason == kXenosCheckTruncated && r.word == kXenosCheckLimitWords - 1,
         "a packet past the end of 7680 words refused (reason, word)", reason, r.word);
  gWords[kXenosCheckLimitWords - 1] = 0x80000000;

  printf("H2: the ring\n");
  expect(kXenosSubmitPrefixWords == 196 && xenosSubmitSuffixWords(kSaved) == 15, "prefix 196, suffix without display 15",
         kXenosSubmitPrefixWords, xenosSubmitSuffixWords(kSaved));
  expect(xenosSubmitLimit(kRingWords, kSaved, kDisplayStateWords) == 7680, "limit with 165 display words is 7680",
         xenosSubmitLimit(kRingWords, kSaved, kDisplayStateWords), 7680);
  expect(xenosSubmitLimit(kRingWords, kSaved, 0) == kXenosCheckMaxWords, "display state not counted: 4096",
         xenosSubmitLimit(kRingWords, kSaved, 0), kXenosCheckMaxWords);
  expect(xenosSubmitLimit(kRingWords, kSaved, 300) == 7680, "limit with 300 display words still 7680",
         xenosSubmitLimit(kRingWords, kSaved, 300), 7680);
  expect(xenosSubmitLimit(kRingWords, kSaved, 301) == 7679, "limit with 301 display words 7679",
         xenosSubmitLimit(kRingWords, kSaved, 301), 7679);
  expect(xenosSubmitLimit(kRingWords, kSaved, 8000) == 0, "no room at all: 0", xenosSubmitLimit(kRingWords, kSaved, 8000), 0);
  expect(xenosSubmitLimit(kRingWords, kSaved, 7980) == 0, "fixed words = ring - 1: 0",
         xenosSubmitLimit(kRingWords, kSaved, 7980), 0);
  expect(xenosSubmitLimit(kRingWords, kSaved, 7979) == 1, "fixed words = ring - 2: 1",
         xenosSubmitLimit(kRingWords, kSaved, 7979), 1);
  {
    static const uint32_t displays[] = { 165, 300, 301, 600 };
    unsigned bad = 0, badPlusOne = 0;
    uint32_t d, start;
    for (d = 0; d < sizeof(displays) / sizeof(displays[0]); d++) {
      uint32_t limit = xenosSubmitLimit(kRingWords, kSaved, displays[d]);
      uint32_t fixed = kXenosSubmitPrefixWords + xenosSubmitSuffixWords(kSaved) + displays[d];
      for (start = 0; start < kRingWords; start++) {
        if (!ringFits(start, fixed + limit)) bad++;
        if (limit < kXenosCheckLimitWords && ringFits(start, fixed + limit + 1)) badPlusOne++;
      }
    }
    expect(bad == 0, "the limit fits from all 8192 starts (4 display sizes; misfits)", bad, 0);
    expect(badPlusOne == 0, "one word over a ring-bound limit never fits (fits)", badPlusOne, 0);
  }
  expect(xenosRingRoom(kRingWords, 100, 100) == 8191, "room on a drained ring 8191", xenosRingRoom(kRingWords, 100, 100), 8191);
  expect(xenosRingRoom(kRingWords, 100, 99) == 0, "room with the writer one behind the reader 0",
         xenosRingRoom(kRingWords, 100, 99), 0);
  expect(xenosRingRoom(kRingWords, 0, 8191) == 0, "room across the wrap 0", xenosRingRoom(kRingWords, 0, 8191), 0);
  expect(xenosRingRoom(kRingWords, 10, 8000) == 201, "room across the wrap 201", xenosRingRoom(kRingWords, 10, 8000), 201);
  expect(xenosRingRoom(kRingWords, 5000, 5000 + 8056 - 8192) == 135,
         "room behind a 7680-word submission 135", xenosRingRoom(kRingWords, 5000, 5000 + 8056 - 8192), 135);

  printf("test-submit-limit: %u checks, %u failures: %s\n", checks, failures, failures ? "FAIL" : "PASS");
  return failures ? 1 : 0;
}
