/*
 * upload-speed.c: roadmap task E-02 (docs/GPU-DRIVER-ROADMAP.md). How fast a process gets pixels into GPU memory
 * through XenosGPU's uncached client mapping.
 *
 *   upload-speed [--repeat N] [--quick]      on the Xbox with XenosGPU loaded; any user (a GPU client, type 1)
 *   upload-speed --selftest                  anywhere: checks the copy loops and the statistics on ordinary memory
 *
 * For each size (64 KiB to 8 MiB) and each copy loop it times N uploads (default 100) from cached memory (malloc) into
 * one GPU allocation and prints the median, the 95th percentile, the minimum and the median's MB/s. Loops:
 *   word    one 32-bit load and store per word (the GLD's way today)
 *   word8   eight 32-bit loads, then eight stores
 *   double  64-bit floating-point loads and stores (stfd), eight per step
 * No memcpy or memset: they use dcbz, which faults on uncached memory. After every size and loop it reads 4,096 words
 * spread over the destination back and compares them (a wrong upload ends the program with exit 1). Nothing is
 * submitted to the GPU; the allocation is freed at the end. Then it prints what a full 1080p window (8,294,400 bytes)
 * and a 256 x 256 change (262,144 bytes) cost at the measured median speed of each loop.
 *
 * Build (G5, Tiger SDK): see XenosGLD/make-gld.sh ("upload-speed"). Host: cc -DUPLOAD_HOST -O2 upload-speed.c.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef UPLOAD_HOST
#include <mach/mach_time.h>
#include "xenos_client.h"
#else
#include <time.h>
#endif

enum { MaxRepeat = 1000, Checks = 4096 };
static const uint32_t sizes[] = {64u << 10, 256u << 10, 1u << 20, 4u << 20, 8u << 20};
enum { SizeCount = sizeof(sizes) / sizeof(sizes[0]) };

static double now_ms(void) {
#ifndef UPLOAD_HOST
  static mach_timebase_info_data_t scale;
  if (!scale.denom) mach_timebase_info(&scale);
  return mach_absolute_time() * ((double)scale.numer / scale.denom / 1e6);
#else
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
#endif
}

static void copy_word(volatile uint32_t *to, const uint32_t *from, uint32_t words) {
  uint32_t i;
  for (i = 0; i < words; i++) to[i] = from[i];
}

static void copy_word8(volatile uint32_t *to, const uint32_t *from, uint32_t words) {
  uint32_t i;
  for (i = 0; i + 8 <= words; i += 8) {
    uint32_t a = from[i], b = from[i + 1], c = from[i + 2], d = from[i + 3];
    uint32_t e = from[i + 4], f = from[i + 5], g = from[i + 6], h = from[i + 7];
    to[i] = a; to[i + 1] = b; to[i + 2] = c; to[i + 3] = d;
    to[i + 4] = e; to[i + 5] = f; to[i + 6] = g; to[i + 7] = h;
  }
  for (; i < words; i++) to[i] = from[i];
}

/* Doubles carry the bit pattern unchanged (lfd and stfd do not convert). */
static void copy_double(volatile uint32_t *to, const uint32_t *from, uint32_t words) {
  volatile double *t = (volatile double *)to;
  const double *f = (const double *)from;
  uint32_t i, n = words / 2;
  for (i = 0; i + 8 <= n; i += 8) {
    double a = f[i], b = f[i + 1], c = f[i + 2], d = f[i + 3], e = f[i + 4], g = f[i + 5], h = f[i + 6], k = f[i + 7];
    t[i] = a; t[i + 1] = b; t[i + 2] = c; t[i + 3] = d; t[i + 4] = e; t[i + 5] = g; t[i + 6] = h; t[i + 7] = k;
  }
  for (; i < n; i++) t[i] = f[i];
  if (words & 1) to[words - 1] = from[words - 1];
}

typedef void (*Copy)(volatile uint32_t *, const uint32_t *, uint32_t);
static const struct { const char *name; Copy copy; } loops[] = {
  {"word", copy_word}, {"word8", copy_word8}, {"double", copy_double}};
enum { LoopCount = sizeof(loops) / sizeof(loops[0]) };

static int cmp(const void *a, const void *b) {
  double x = *(const double *)a, y = *(const double *)b;
  return x < y ? -1 : x > y;
}

typedef struct { double median, p95, min; } Stats;

/* Median: the middle value (the lower middle for an even count); 95th percentile: the value at index ceil(0.95 n) - 1. */
static Stats stats(double *t, int n) {
  Stats s;
  int k = (95 * n + 99) / 100 - 1;
  qsort(t, n, sizeof(double), cmp);
  s.median = t[(n - 1) / 2];
  s.p95 = t[k < 0 ? 0 : k];
  s.min = t[0];
  return s;
}

static uint32_t pattern(uint32_t i, uint32_t seed) { return (i * 0x9E3779B1u) ^ (seed * 0x85EBCA6Bu) ^ 0x5bd1e995u; }

/* Reads Checks words spread over the first `words` words (always the first and the last) and compares. */
static int verify(const volatile uint32_t *to, const uint32_t *from, uint32_t words) {
  uint32_t k;
  for (k = 0; k < Checks; k++) {
    uint32_t i = (uint32_t)(((uint64_t)k * (words - 1)) / (Checks - 1));
    if (to[i] != from[i]) {
      fprintf(stderr, "word %u: 0x%08x, wanted 0x%08x\n", i, to[i], from[i]);
      return 0;
    }
  }
  return 1;
}

static int measure(volatile uint32_t *dst, uint32_t *src, int repeat, int quick, double medianMs[LoopCount][SizeCount]) {
  static double t[MaxRepeat];
  int l, z, r;
  printf("%-7s %9s %6s %10s %10s %10s %9s\n", "loop", "bytes", "runs", "median ms", "p95 ms", "min ms", "MB/s");
  for (l = 0; l < LoopCount; l++) {
    for (z = 0; z < SizeCount; z++) {
      uint32_t words = sizes[z] / 4, i;
      int n = quick && sizes[z] > (1u << 20) ? 10 : repeat;
      Stats s;
      for (i = 0; i < words; i++) src[i] = pattern(i, (uint32_t)(l * 16 + z));
      loops[l].copy(dst, src, words);           /* once untimed: touches the source and the TLB */
      for (r = 0; r < n; r++) {
        double a = now_ms();
        loops[l].copy(dst, src, words);
        t[r] = now_ms() - a;
      }
      if (!verify(dst, src, words)) {
        printf("FAIL %s %u bytes: the GPU memory does not hold what was written\n", loops[l].name, sizes[z]);
        return 0;
      }
      s = stats(t, n);
      medianMs[l][z] = s.median;
      printf("%-7s %9u %6d %10.3f %10.3f %10.3f %9.1f\n", loops[l].name, sizes[z], n, s.median, s.p95, s.min,
             s.median > 0 ? sizes[z] / 1e3 / s.median : 0.0);
    }
  }
  return 1;
}

static void costs(double medianMs[LoopCount][SizeCount]) {
  int l;
  for (l = 0; l < LoopCount; l++) {
    double perByte = medianMs[l][SizeCount - 1] / sizes[SizeCount - 1];
    printf("%-7s full 1080p window (8294400 bytes) %.2f ms, 256 x 256 change (262144 bytes) %.2f ms\n", loops[l].name,
           perByte * 8294400.0, perByte * 262144.0);
  }
}

static int selftest(void) {
  uint32_t *src = malloc((8u << 20) + 64), *dst = malloc((8u << 20) + 64);
  double t[7] = {5, 1, 4, 2, 3, 7, 6}, m[LoopCount][SizeCount];
  int l, failures = 0;
  Stats s;
  if (!src || !dst) return 1;
  s = stats(t, 7);
  if (s.median != 4 || s.min != 1 || s.p95 != 7) { printf("FAIL stats %g %g %g\n", s.median, s.p95, s.min); failures++; }
  for (l = 0; l < LoopCount; l++) {
    uint32_t words;
    for (words = 0; words < 40; words++) {
      uint32_t i;
      for (i = 0; i < 48; i++) { src[i] = pattern(i, words); dst[i] = 0xdeadbeef; }
      loops[l].copy(dst, src, words);
      for (i = 0; i < 48; i++)
        if (dst[i] != (i < words ? src[i] : 0xdeadbeef)) { printf("FAIL %s %u words at %u\n", loops[l].name, words, i); failures++; break; }
    }
  }
  {
    const uint32_t words = 1u << 21, at[3] = {0, (uint32_t)(((uint64_t)2048 * (words - 1)) / (Checks - 1)), words - 1};
    int k;
    uint32_t i;
    for (i = 0; i < words; i++) dst[i] = src[i] = pattern(i, 99);
    if (!verify(dst, src, words)) { printf("FAIL verify refused a right copy\n"); failures++; }
    for (k = 0; k < 3; k++) {           /* the first, a middle and the last word are always among those read */
      dst[at[k]] ^= 1;
      if (verify(dst, src, words)) { printf("FAIL verify missed a wrong word %u\n", at[k]); failures++; }
      dst[at[k]] ^= 1;
    }
  }
  if (!measure(dst, src, 3, 1, m)) failures++;
  costs(m);
  free(src); free(dst);
  printf("%s (%d failures)\n", failures ? "FAIL" : "PASS", failures);
  return failures != 0;
}

int main(int argc, char **argv) {
  int repeat = 100, quick = 0, a;
  (void)quick;
  for (a = 1; a < argc; a++) {
    if (!strcmp(argv[a], "--selftest")) return selftest();
    else if (!strcmp(argv[a], "--quick")) quick = 1;
    else if (!strcmp(argv[a], "--repeat") && a + 1 < argc) repeat = atoi(argv[++a]);
    else { fprintf(stderr, "usage: %s [--repeat N] [--quick] | --selftest\n", argv[0]); return 2; }
  }
  if (repeat < 1 || repeat > MaxRepeat) { fprintf(stderr, "--repeat 1 to %d\n", MaxRepeat); return 2; }
#ifdef UPLOAD_HOST
  fprintf(stderr, "host build: only --selftest\n");
  return 2;
#else
  {
    XenosClient client;
    XenosBuffer buffer;
    uint32_t *src = malloc(8u << 20), heap, freeBytes, count, largest;
    double m[LoopCount][SizeCount];
    int ok;
    if (!src || xenos_open(&client) != KERN_SUCCESS) { fprintf(stderr, "no XenosGPU client\n"); return 2; }
    if (xenos_alloc(&client, 8u << 20, &buffer) != KERN_SUCCESS) { fprintf(stderr, "allocation of 8 MiB failed\n"); return 2; }
    printf("GPU allocation 0x%08x, %u bytes, repeat %d%s\n", buffer.gpu, buffer.size, repeat, quick ? " (quick)" : "");
    ok = measure(buffer.cpu, src, repeat, quick, m);
    if (ok) costs(m);
    xenos_free(&client, &buffer);
    if (xenos_heap(&client, &heap, &freeBytes, &count, &largest) == KERN_SUCCESS)
      printf("heap after: %u KiB free, %u allocations\n", freeBytes >> 10, count);
    xenos_close(&client);
    free(src);
    printf("%s\n", ok ? "DONE" : "FAIL");
    return ok ? 0 : 1;
  }
#endif
}
