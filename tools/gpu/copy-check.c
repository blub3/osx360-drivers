/*
 * copy-check: decision 16, route 2 (2026-12-07). xtc_copy_row with xtc_copy_doubles on (rows moved through the floating-point
 * registers, lfd/stfd, where both pointers are 8-byte aligned) must copy every bit pattern unchanged: signalling and quiet NaNs
 * of both signs, denormals, both zeros, infinities, all ones, and random words, at every alignment of source and destination
 * and every length from 0 to 67 words, without touching a word outside the row. Run on the G5 by make-gld.sh and once on the
 * Xbox before a run uses the word "doubles" (what the Xenon's unit does with those patterns is to be shown, not assumed).
 *   copy-check        prints PASS or FAIL with counts; exit 0 only on PASS.
 * Also times nothing; hash-speed and upload-speed measure.
 */
#include "xenos_texture_cache.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum { ROOM = 96, GUARD = 0x5a5aa5a5u };

static const uint32_t special[][2] = {     /* (high word, low word) of a double in memory, big-endian */
  {0x7ff00000u, 0x00000001u}, {0x7ff7ffffu, 0xffffffffu}, {0xfff00000u, 0x00000001u}, {0xfff40000u, 0x00000000u},   /* signalling NaNs */
  {0x7ff80000u, 0x00000000u}, {0xfff80000u, 0x00000001u}, {0x7fffffffu, 0xffffffffu},                             /* quiet NaNs */
  {0x00000000u, 0x00000001u}, {0x000fffffu, 0xffffffffu}, {0x80000000u, 0x00000001u}, {0x800fffffu, 0xffffffffu},   /* denormals */
  {0x00000000u, 0x00000000u}, {0x80000000u, 0x00000000u},                                                         /* both zeros */
  {0x7ff00000u, 0x00000000u}, {0xfff00000u, 0x00000000u},                                                         /* infinities */
  {0xffffffffu, 0xffffffffu}, {0x00ffffffu, 0xff000000u}, {0xff000000u, 0x00ffffffu}                              /* all ones, ARGB-like */
};

static uint32_t state = 12345;
static uint32_t rnd(void) { state = state * 1664525u + 1013904223u; return state; }

int main(void) {
  static uint32_t fromBuf[ROOM + 4] __attribute__((aligned(16))), toBuf[ROOM + 4] __attribute__((aligned(16)));
  const unsigned kinds = sizeof special / sizeof special[0];
  unsigned checks = 0, failures = 0, fill, a, b, n, i;
  xtc_copy_doubles = 1;
  for (fill = 0; fill < kinds + 3; fill++)
    for (a = 0; a < 4; a++)
      for (b = 0; b < 4; b++)
        for (n = 0; n < 68; n++) {
          uint32_t *from = fromBuf + a, *to = toBuf + b;
          for (i = 0; i < ROOM + 4; i++) { fromBuf[i] = rnd(); toBuf[i] = GUARD; }
          for (i = 0; i + 1 < n; i += 2) {
            /* each kind of pattern at both word phases: as an aligned double and straddling two */
            const unsigned k = fill < kinds ? fill : (fill == kinds ? (i / 2) % kinds : (unsigned)(rnd() % kinds));
            if (fill == kinds + 2 && (rnd() & 1)) continue;          /* mixed with random words */
            from[i] = special[k][0]; from[i + 1] = special[k][1];
          }
          xtc_copy_row(to, from, n);
          checks++;
          if (memcmp(to, from, n * 4) != 0) {
            if (failures++ < 10) printf("FAIL: copy differs (pattern %u, from +%u, to +%u, %u words)\n", fill, a, b, n);
            continue;
          }
          for (i = 0; i < ROOM + 4; i++)
            if ((toBuf + i < to || toBuf + i >= to + n) && toBuf[i] != GUARD) {
              if (failures++ < 10) printf("FAIL: a word outside the row written (pattern %u, from +%u, to +%u, %u words, word %u)\n", fill, a, b, n, i);
              break;
            }
        }
  printf("copy-check: %s (%u copies, %u failures; %u special patterns, sizes 0 to 67, every alignment)\n", failures ? "FAIL" : "PASS",
         checks, failures, kinds);
  return failures != 0;
}
