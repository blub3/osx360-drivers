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
 * 0.0.6d10 (decision 73): the check's ceiling is 15,360 words (H1 at 15,360 and 15,361); the 32 KiB ring still
 *   publishes at most 7,680 (H2); H4, the 64 KiB ring of XenosGPURing64K: the limit 15,360 for 165 to 1,012 display
 *   words, the fit from all 16,384 starts, RB_CNTL's size field 12 and 13, the room behind a 15,360-word submission.
 * 0.0.6d11: H5, xenosSubmitLimitFor: with XenosGPUSubmitWordsFullScreenOnly only the attached full-screen client keeps
 *   the 64 KiB ring's 15,360; the others have 7,680; without the key, or on the 32 KiB ring, the ring's limit for all.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "XenosCommandCheck.h"
#include "XenosSubmitLimit.h"

enum { kRingWords = 8192, kRingWords64K = 16384, kSaved = 5, kDisplayStateWords = 165 };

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
static int ringFitsIn(uint32_t ringWords, uint32_t start, uint32_t total) {
  static unsigned char written[kRingWords64K];
  uint32_t w = start, i;
  memset(written, 0, ringWords);
  for (i = 0; i < total; i++) {
    if (written[w]) return 0;
    written[w] = 1;
    if (++w == ringWords) w = 0;
  }
  return w != start || total == 0;
}

static int ringFits(uint32_t start, uint32_t total) {
  return ringFitsIn(kRingWords, start, total);
}

int main(void) {
  XenosCheckResult r;
  uint32_t i, reason;
  static const uint32_t accepted[] = { 1, 4096, 4097, 6144, 7680, 7681, 10000, 15360 };

  printf("H1: the checker's limit\n");
  expect(kXenosCheckMaxWords == 4096 && kXenosCheckLimitWords == 15360, "constants 4096 and 15360", kXenosCheckMaxWords,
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
         "15361 words refused as too long, before reading (reason, detail)", reason, r.detail);
  reason = check(0xFFFFFFFF, &r);
  expect(reason == kXenosCheckTruncated, "0xFFFFFFFF words refused as too long", reason, r.detail);
  reason = check(0, &r);
  expect(reason == kXenosCheckEmpty, "0 words empty", reason, r.word);
  gWords[kXenosCheckLimitWords - 1] = 0x00010000 | 0x2007;               /* type 0, two registers, one word left */
  reason = check(kXenosCheckLimitWords, &r);
  expect(reason == kXenosCheckTruncated && r.word == kXenosCheckLimitWords - 1,
         "a packet past the end of 15360 words refused (reason, word)", reason, r.word);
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
        if (limit < xenosSubmitCeiling(kRingWords) && ringFits(start, fixed + limit + 1)) badPlusOne++;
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

  printf("H4: the 64 KiB ring (0.0.6d10, XenosGPURing64K)\n");
  expect(xenosSubmitCeiling(kRingWords) == 7680 && xenosSubmitCeiling(kRingWords64K) == 15360,
         "ceilings 7680 (32 KiB) and 15360 (64 KiB)", xenosSubmitCeiling(kRingWords), xenosSubmitCeiling(kRingWords64K));
  expect(xenosRingSizeField(kRingWords) == 12 && xenosRingSizeField(kRingWords64K) == 13, "RB_CNTL size field 12 and 13",
         xenosRingSizeField(kRingWords), xenosRingSizeField(kRingWords64K));
  expect(((0x0802000Cu & ~0x3Fu) | xenosRingSizeField(kRingWords)) == 0x0802000Cu, "32 KiB: RB_CNTL 0x0802000C as before",
         (long)((0x0802000Cu & ~0x3Fu) | xenosRingSizeField(kRingWords)), 0x0802000C);
  expect(xenosSubmitLimit(kRingWords64K, kSaved, kDisplayStateWords) == 15360, "64 KiB: limit with 165 display words 15360",
         xenosSubmitLimit(kRingWords64K, kSaved, kDisplayStateWords), 15360);
  expect(xenosSubmitLimit(kRingWords64K, kSaved, 812) == 15360, "64 KiB: limit with 812 display words still 15360",
         xenosSubmitLimit(kRingWords64K, kSaved, 812), 15360);
  expect(xenosSubmitLimit(kRingWords64K, kSaved, 813) == 15359, "64 KiB: limit with 813 display words 15359",
         xenosSubmitLimit(kRingWords64K, kSaved, 813), 15359);
  expect(xenosSubmitLimit(kRingWords64K, kSaved, 0) == kXenosCheckMaxWords, "64 KiB: display state not counted: 4096",
         xenosSubmitLimit(kRingWords64K, kSaved, 0), kXenosCheckMaxWords);
  {
    static const uint32_t displays[] = { 165, 812, 813, 1200 };
    unsigned bad = 0, badPlusOne = 0;
    uint32_t d, start;
    for (d = 0; d < sizeof(displays) / sizeof(displays[0]); d++) {
      uint32_t limit = xenosSubmitLimit(kRingWords64K, kSaved, displays[d]);
      uint32_t fixed = kXenosSubmitPrefixWords + xenosSubmitSuffixWords(kSaved) + displays[d];
      for (start = 0; start < kRingWords64K; start++) {
        if (!ringFitsIn(kRingWords64K, start, fixed + limit)) bad++;
        if (limit < xenosSubmitCeiling(kRingWords64K) && ringFitsIn(kRingWords64K, start, fixed + limit + 1)) badPlusOne++;
      }
    }
    expect(bad == 0, "64 KiB: the limit fits from all 16384 starts (4 display sizes; misfits)", bad, 0);
    expect(badPlusOne == 0, "64 KiB: one word over a ring-bound limit never fits (fits)", badPlusOne, 0);
  }
  expect(xenosRingRoom(kRingWords64K, 100, 100) == 16383, "64 KiB: room on a drained ring 16383",
         xenosRingRoom(kRingWords64K, 100, 100), 16383);
  expect(xenosRingRoom(kRingWords64K, 9000, 9000 + 15360 + 376 - 16384) == 647, "64 KiB: room behind a 15360-word submission 647",
         xenosRingRoom(kRingWords64K, 9000, 9000 + 15360 + 376 - 16384), 647);

  /* H5 (0.0.6d11): XenosGPUSubmitWordsFullScreenOnly. With the key and the 64 KiB ring only the attached full-screen
     client keeps 15,360; every other client has the 32 KiB ring's 7,680; without the key, or on the 32 KiB ring,
     every client keeps the ring's limit. */
  printf("H5: the full-screen client's limit (0.0.6d11, XenosGPUSubmitWordsFullScreenOnly)\n");
  {
    const uint32_t wide = xenosSubmitLimit(kRingWords64K, kSaved, kDisplayStateWords);
    const uint32_t narrow = xenosSubmitLimit(kRingWords, kSaved, kDisplayStateWords);
    const struct { uint32_t limit; int only, attached; uint32_t want; const char *what; } rule[] = {
      { wide, 0, 0, 15360, "64 KiB, no key, not attached: 15360" },
      { wide, 0, 1, 15360, "64 KiB, no key, attached: 15360" },
      { wide, 1, 1, 15360, "64 KiB, the key, attached: 15360" },
      { wide, 1, 0, 7680, "64 KiB, the key, not attached: 7680" },
      { narrow, 1, 0, 7680, "32 KiB, the key, not attached: 7680" },
      { narrow, 1, 1, 7680, "32 KiB, the key, attached: 7680" },
      { narrow, 0, 0, 7680, "32 KiB, no key: 7680" },
      { 4096, 1, 0, 4096, "a limit below 7680 stays (4096)" },
      { 7681, 1, 0, 7680, "7681 with the key, not attached: 7680" },
      { 7681, 1, 1, 7681, "7681 with the key, attached: 7681" },
    };
    for (unsigned i = 0; i < sizeof rule / sizeof rule[0]; i++) {
      const uint32_t got = xenosSubmitLimitFor(rule[i].limit, rule[i].only, rule[i].attached);
      expect(got == rule[i].want, rule[i].what, got, rule[i].want);
    }
    expect(wide == 15360 && narrow == 7680, "the two ring limits 15360 and 7680", wide, narrow);
    expect(xenosSubmitLimitFor(wide, 1, 0) == kXenosSubmitCeiling32K, "the others' limit is the 32 KiB ring's ceiling",
           xenosSubmitLimitFor(wide, 1, 0), kXenosSubmitCeiling32K);
  }

  printf("test-submit-limit: %u checks, %u failures: %s\n", checks, failures, failures ? "FAIL" : "PASS");
  return failures ? 1 : 0;
}
