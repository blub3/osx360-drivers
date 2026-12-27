/*
 * hash-speed: decision 16, route 4 (2026-12-07). How fast the Xenon hashes the texture cache's bands (xtc_hash_band, the
 * GLD's own function) against plain reads and a copy, from cached memory, as a normal user program. Splits the scene run's
 * staging time (115 s) into hash and copy. No GPU, no driver: memory and the clock only.
 *   hash-speed [MiB] [rounds]      defaults 8 and 9; prints one line per method: the median and the best of the rounds.
 * Built by XenosGLD/make-gld.sh with the GLD's xenos_texture_cache.c.
 */
#include "xenos_texture_cache.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>

static double now(void) {
  struct timeval t;
  gettimeofday(&t, NULL);
  return t.tv_sec + t.tv_usec / 1e6;
}

static int byTime(const void *a, const void *b) {
  const double x = *(const double *)a, y = *(const double *)b;
  return x < y ? -1 : x > y;
}

static volatile uint32_t sink;

enum { WIDTH = 1920, ROWS = 16 };       /* one band of a 1080p-wide texture: 122,880 bytes */

int main(int argc, char **argv) {
  const unsigned mib = argc > 1 ? (unsigned)atoi(argv[1]) : 8, rounds = argc > 2 ? (unsigned)atoi(argv[2]) : 9;
  const size_t words = (size_t)mib << 18, band = (size_t)WIDTH * ROWS;
  uint32_t *from = malloc(words * 4), *to = malloc(words * 4), out[2];
  double *t = malloc(rounds * sizeof *t);
  const char *names[4] = {"xtc_hash_band", "read (sum)", "copy (32-bit words)", "memcpy"};
  unsigned m, r;
  size_t i, b;
  if (!from || !to || !t || mib == 0 || mib > 64 || rounds == 0 || rounds > 99) { fprintf(stderr, "usage: hash-speed [MiB 1-64] [rounds 1-99]\n"); return 2; }
  for (i = 0; i < words; i++) from[i] = (uint32_t)(i * 2654435761u);
  memset(to, 0, words * 4);
  printf("hash-speed: %u MiB, %u rounds, bands of %u x %u words\n", mib, rounds, (unsigned)WIDTH, (unsigned)ROWS);
  for (m = 0; m < 4; m++) {
    for (r = 0; r < rounds; r++) {
      const double t0 = now();
      if (m == 0) {
        for (b = 0; b + band <= words; b += band) { xtc_hash_band(from + b, WIDTH, ROWS, out); sink ^= out[0] ^ out[1]; }
      } else if (m == 1) {
        uint32_t s = 0;
        for (i = 0; i < words; i++) s += from[i];
        sink ^= s;
      } else if (m == 2) {
        volatile uint32_t *v = to;
        for (i = 0; i < words; i++) v[i] = from[i];
      } else {
        memcpy(to, from, words * 4);
        sink ^= to[words / 2];
      }
      t[r] = now() - t0;
    }
    qsort(t, rounds, sizeof *t, byTime);
    printf("%-20s median %8.1f MB/s, best %8.1f MB/s (%.2f ms per MiB at the median)\n", names[m], words * 4 / t[rounds / 2] / 1e6,
           words * 4 / t[0] / 1e6, t[rounds / 2] * 1e3 / mib);
  }
  return 0;
}
