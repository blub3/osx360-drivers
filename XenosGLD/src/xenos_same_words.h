/* xenos_same_words.h (r55a, 2026-12-29, decision 124 (2)): whether two blocks of bytes are equal; the same answer as
 * memcmp(a, b, bytes) == 0, for any length and alignment.
 *
 * Why: `queue same` (xenos_raster_queue.c) compares each drawing's inputs with the last drawing's: 1,364 bytes for a drawing
 * with two textured units (the state 144, the raster settings 156, the units' biases 2 x 20, the containers 2 x 512, sizes
 * of the G5's 32-bit build), and 93 to 95 % of drawings are equal, so nearly every compare runs to the end. libSystem's
 * memcmp (Leopard's, read on the G5) is a loop of one word: two loads, an xor and a branch on its result, each turn waiting
 * for its own loads, which the Xbox's in-order core does not hide. Row 277's profile: memcmp 16.7 % of the game thread on
 * the live map, all of it from xenos_raster_queue_draw.
 * How: eight words a turn, their loads independent of each other, folded by xor and or into one word and tested once; the
 * rest word by word. Blocks that are not whole aligned words go to memcmp. The bytes compared are the same as memcmp's, so
 * equal here exactly when memcmp says 0. Header only, so the host test checks this very code. */
#ifndef XENOS_SAME_WORDS_H
#define XENOS_SAME_WORDS_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef uint32_t __attribute__((may_alias)) XenosSameWord;

static inline int xenos_same_words(const void *a, const void *b, size_t bytes) {
  const XenosSameWord *x = (const XenosSameWord *)a, *y = (const XenosSameWord *)b;
  size_t i = 0, n = bytes / 4;
  if (bytes % 4 || ((uintptr_t)a | (uintptr_t)b) % 4) return !memcmp(a, b, bytes);
  for (; n - i >= 8; i += 8) {
    const uint32_t d = (x[i] ^ y[i]) | (x[i + 1] ^ y[i + 1]) | (x[i + 2] ^ y[i + 2]) | (x[i + 3] ^ y[i + 3]) |
                       (x[i + 4] ^ y[i + 4]) | (x[i + 5] ^ y[i + 5]) | (x[i + 6] ^ y[i + 6]) | (x[i + 7] ^ y[i + 7]);
    if (d) return 0;
  }
  for (; i < n; i++)
    if (x[i] != y[i]) return 0;
  return 1;
}

#endif
