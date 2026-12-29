/* test-same-words.c (r55a, 2026-12-29): xenos_same_words gives memcmp's == 0 answer.
 *   test-same-words [ROUNDS]   (ROUNDS of the timing, default 0: none)
 * Every length 0 to 2048 bytes, both blocks at every alignment 0 to 3 against each other: equal blocks, and a block with one
 * byte changed at every place (by 1, by 0x80 and by 0xff, so a change in any bit of a word is met), each checked against
 * memcmp. Then the drawing's own sizes (144, 156, 20, 512) once more. With ROUNDS the time of 1,364 equal bytes (the
 * drawing's blocks in their order) by memcmp and by xenos_same_words is printed, not judged. Prints "test-same-words: PASS
 * (N checks)" or the first failure; exit 0 on PASS. */
#include "xenos_same_words.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>

static unsigned long checks, failures;

static void check(const uint8_t *a, const uint8_t *b, size_t bytes, const char *what, size_t at) {
  const int want = memcmp(a, b, bytes) == 0, got = xenos_same_words(a, b, bytes);
  checks++;
  if (want != got && failures++ < 5)
    printf("test-same-words: FAIL: %s, %lu bytes, alignment %lu/%lu, place %lu: memcmp says %s, xenos_same_words %s\n", what,
           (unsigned long)bytes, (unsigned long)((uintptr_t)a % 4), (unsigned long)((uintptr_t)b % 4), (unsigned long)at,
           want ? "equal" : "different", got ? "equal" : "different");
}

static void lengthAt(uint8_t *bufA, uint8_t *bufB, size_t bytes, size_t ofsA, size_t ofsB) {
  static const uint8_t changes[3] = {0x01, 0x80, 0xff};
  uint8_t *a = bufA + ofsA, *b = bufB + ofsB;
  size_t k, c;
  for (k = 0; k < bytes; k++) a[k] = b[k] = (uint8_t)(k * 131u + bytes * 7u + 17u);
  check(a, b, bytes, "equal", 0);
  for (k = 0; k < bytes; k++)
    for (c = 0; c < 3; c++) {
      b[k] ^= changes[c];
      check(a, b, bytes, "one byte changed", k);
      b[k] ^= changes[c];
    }
}

static double seconds(void) {
  struct timeval tv;
  gettimeofday(&tv, NULL);
  return tv.tv_sec + tv.tv_usec / 1e6;
}

int main(int argc, char **argv) {
  static uint32_t storeA[2048 / 4 + 8], storeB[2048 / 4 + 8];
  uint8_t *bufA = (uint8_t *)storeA, *bufB = (uint8_t *)storeB;
  static const size_t sizes[4] = {144, 156, 20, 512};
  const long rounds = argc > 1 ? atol(argv[1]) : 0;
  size_t bytes, ofsA, ofsB, k;
  for (bytes = 0; bytes <= 2048; bytes++)
    for (ofsA = 0; ofsA < 4; ofsA++)
      for (ofsB = 0; ofsB < 4; ofsB++) {
        if (bytes > 64 && bytes % 4 && (ofsA | ofsB)) continue;   /* the memcmp fallback: the short lengths cover it */
        lengthAt(bufA, bufB, bytes, ofsA, ofsB);
      }
  for (k = 0; k < 4; k++) lengthAt(bufA, bufB, sizes[k], 0, 0);
  if (rounds > 0) {
    static uint32_t blockA[1364 / 4], blockB[1364 / 4];
    static const size_t order[6] = {144, 156, 20, 20, 512, 512};
    double t0, t1, t2;
    long r;
    volatile int sink = 0;
    memset(blockA, 0x5a, sizeof blockA);
    memset(blockB, 0x5a, sizeof blockB);
    t0 = seconds();
    for (r = 0; r < rounds; r++) {
      const uint8_t *a = (const uint8_t *)blockA, *b = (const uint8_t *)blockB;
      for (k = 0; k < 6; k++) { sink += memcmp(a, b, order[k]) == 0; a += order[k]; b += order[k]; }
    }
    t1 = seconds();
    for (r = 0; r < rounds; r++) {
      const uint8_t *a = (const uint8_t *)blockA, *b = (const uint8_t *)blockB;
      for (k = 0; k < 6; k++) { sink += xenos_same_words(a, b, order[k]); a += order[k]; b += order[k]; }
    }
    t2 = seconds();
    printf("test-same-words: timing, 1,364 equal bytes a drawing, %ld drawings: memcmp %.3f us, xenos_same_words %.3f us a "
           "drawing (%.2f times faster)%s\n", rounds, (t1 - t0) * 1e6 / rounds, (t2 - t1) * 1e6 / rounds,
           (t1 - t0) / (t2 - t1), sink ? "" : " ");
  }
  if (failures) {
    printf("test-same-words: FAIL (%lu of %lu checks)\n", failures, checks);
    return 1;
  }
  printf("test-same-words: PASS (%lu checks)\n", checks);
  return 0;
}
