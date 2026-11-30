/*
 * test-gld.c
 * XenosGLD: the stubs and the log, on the G5, without loading the GLD into OpenGL. The GLD's objects are
 * linked into this program; the stock renderer is fake_stock.s, loaded from a path fixed at build time.
 *   test-gld pass      every export, 64 rounds: registers, stack arguments, results, errno
 *   test-gld records   the wrapped calls with real records (for xenos-gld-log.py)
 *   test-gld threads   4 threads of 2,000 calls (limits, whole lines)
 *   test-gld refuse    the stock renderer is missing or lacks one export
 */

#include "../src/xenos_gld.h"
#include <dlfcn.h>
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GLD_EXPORT(name) extern void name(void);
#include "../src/gld_exports.def"
#undef GLD_EXPORT

typedef void (*Any)(void);
static const Any exports[kGLDExports] = {
#define GLD_EXPORT(name) name,
#include "../src/gld_exports.def"
#undef GLD_EXPORT
};

typedef struct {
  uint32_t index, sp, lr, pad, gpr[8];
  double fpr[13];
  uint32_t pad2[2], stack[4];
  uint32_t vectors[12][4];
} Record;

typedef uint32_t (*Ints)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t,
                         uint32_t, uint32_t, uint32_t, uint32_t);
typedef double (*Doubles)(double, double, double, double, double, double, double, double, double, double,
                          double, double, double);
typedef __vector unsigned int Vec;
typedef uint32_t (*Vectors)(Vec, Vec, Vec, Vec, Vec, Vec, Vec, Vec, Vec, Vec, Vec, Vec);

static volatile Record *record;
static volatile uint32_t *resultBase;
static unsigned failures, checks;

static void check(int ok, const char *what, unsigned index, unsigned detail) {
  checks++;
  if (!ok && failures++ < 20)
    printf("FAIL %s export %u (%x)\n", what, index, detail);
}

static uint32_t callVectors(Any function, unsigned index, unsigned round) {
  Vec v[12];
  union { Vec v; uint32_t w[4]; } u;
  unsigned i;
  for (i = 0; i < 12; i++) {
    u.w[0] = index; u.w[1] = round; u.w[2] = i; u.w[3] = 0xabcd0000U + i;
    v[i] = u.v;
  }
  return ((Vectors)function)(v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], v[9], v[10], v[11]);
}

static void checkVectors(unsigned index, unsigned round, const char *what) {
  unsigned i;
  for (i = 0; i < 12; i++)
    check(record->vectors[i][0] == index && record->vectors[i][1] == round && record->vectors[i][2] == i &&
          record->vectors[i][3] == 0xabcd0000U + i, what, index, i);
}

static void *stockLibrary;

static void openStock(void) {
  void *library = stockLibrary = dlopen(XENOS_GLD_STOCK, RTLD_NOW);
  record = library ? (volatile Record *)dlsym(library, "fake_record") : NULL;
  resultBase = library ? (volatile uint32_t *)dlsym(library, "fake_result") : NULL;
  if (record == NULL || resultBase == NULL) {
    printf("cannot open the fake stock renderer: %s\n", dlerror());
    exit(2);
  }
}

static int wrapped(unsigned index) {
  return index == kGLD_gldGetVersion || index == kGLD_gldGetRendererInfo ||
         index == kGLD_gldChoosePixelFormat || index == kGLD_gldCreateContext ||
         index == kGLD_gldAttachDrawable || index == kGLD_gldTerminateLibrary;
}

static void pass(void) {
  unsigned round, index, i;
  openStock();
  callVectors((Any)dlsym(stockLibrary, "gldFlush"), 999, 1);  /* control: the fake records correctly */
  checkVectors(999, 1, "control");
  for (round = 0; round < 64; round++) {
    for (index = 0; index < kGLDExports; index++) {
      uint32_t a[12], result;
      int pointers = index == kGLD_gldGetVersion || index == kGLD_gldGetRendererInfo ||
                     index == kGLD_gldChoosePixelFormat || index == kGLD_gldCreateContext;
      for (i = 0; i < 12; i++)
        a[i] = (index * 12 + i + 1) * 2654435761U + round * 7919;
      if (pointers)                    /* the wrappers read what these point to */
        a[0] = a[1] = a[2] = a[3] = 0;
      *resultBase = 0x1000 + round * 0x100;
      errno = 1234;
      result = ((Ints)exports[index])(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8], a[9], a[10], a[11]);
      check(errno == 1234, "errno", index, (unsigned)errno);
      check(record->index == index, "index", index, record->index);
      check(result == *resultBase + index, "result", index, result);
      for (i = 0; i < 8; i++)
        check(record->gpr[i] == a[i], "register", index, i);
      if (!wrapped(index)) {
        double f = round + index * 100, back;
        for (i = 0; i < 4; i++)
          check(record->stack[i] == a[8 + i], "stack argument", index, i);
        back = ((Doubles)exports[index])(f + 1, f + 2, f + 3, f + 4, f + 5, f + 6, f + 7, f + 8, f + 9, f + 10,
                                         f + 11, f + 12, f + 13);
        check(back == f + 2, "double result", index, 0);
        for (i = 0; i < 13; i++)
          check(record->fpr[i] == f + 1 + i, "double", index, i);
        result = callVectors(exports[index], index, round);
        check(result == *resultBase + index, "vector result", index, result);
        checkVectors(index, round, "vector");
      }
    }
  }
}

static void records(void) {
  static const uint32_t attributes[] = {80, 20, 8, 21, 8, 22, 8, 12, 0, 13, 0, 0};
  XenosGLDRendererInfo info;
  XenosGLDPixelFormat second, first, *list = &first;
  uint32_t version[4] = {2, 4, 11, 0x200};
  openStock();
  *resultBase = 0U - kGLD_gldGetRendererInfo;
  memset(&info, 0, sizeof info);
  memset(&first, 0, sizeof first);
  info.renderer = 0x200; info.flags = 0x65d; info.videoMemory = 16;
  second = first;
  first.next = (uint32_t)&second;
  first.renderer = second.renderer = 0x200;
  first.colorMode = 0x8000; second.colorMode = 0x4000;
  first.displayMask = second.displayMask = 1;
  check(((Ints)exports[kGLD_gldGetRendererInfo])((uint32_t)&info, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0) == 0, "info result", 0, 0);
  *resultBase = 0U - kGLD_gldChoosePixelFormat;
  check(((Ints)exports[kGLD_gldChoosePixelFormat])((uint32_t)&list, (uint32_t)attributes, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0) == 0,
        "choose result", 0, 0);
  *resultBase = 0x2712U - kGLD_gldCreateContext;
  check(((Ints)exports[kGLD_gldCreateContext])(0, (uint32_t)&first, 3, 4, 5, 6, 7, 8, 0, 0, 0, 0) == 0x2712, "context result", 0, 0);
  *resultBase = 1U - kGLD_gldGetVersion;
  check(((Ints)exports[kGLD_gldGetVersion])((uint32_t)&version[0], (uint32_t)&version[1], (uint32_t)&version[2],
                              (uint32_t)&version[3], 0, 0, 0, 0, 0, 0, 0, 0) == 1, "version result", 0, 0);
  *resultBase = 2U - kGLD_gldAttachDrawable;
  check(((Ints)exports[kGLD_gldAttachDrawable])(0x1111, 0x50, 0x2222, 0, 0, 0, 0, 0, 0, 0, 0, 0) == 2, "attach result", 0, 0);
  ((Ints)exports[kGLD_gldFlush])(0x3333, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
  ((Ints)exports[kGLD_gldTerminateLibrary])(0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
}

static void *worker(void *argument) {
  unsigned i;
  for (i = 0; i < 2000; i++)
    ((Ints)exports[kGLD_gldFlush])((uint32_t)argument, i, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
  return NULL;
}

static void threads(void) {
  pthread_t thread[4];
  unsigned i;
  openStock();
  for (i = 0; i < 4; i++)
    pthread_create(&thread[i], NULL, worker, (void *)(i + 1));
  for (i = 0; i < 4; i++)
    pthread_join(thread[i], NULL);
  ((Ints)exports[kGLD_gldTerminateLibrary])(0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
}

static void refused(void) {
  unsigned index;
  for (index = 0; index < kGLDExports; index++) {
    uint32_t result = ((Ints)exports[index])(0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    check(result == (index == kGLD_gldGetVersion ? 0 : kGLDBadDisplay), "refusal", index, result);
  }
}

int main(int argc, char **argv) {
  const char *mode = argc > 1 ? argv[1] : "pass";
  if (!strcmp(mode, "pass")) pass();
  else if (!strcmp(mode, "records")) records();
  else if (!strcmp(mode, "threads")) threads();
  else if (!strcmp(mode, "refuse")) refused();
  else return 2;
  printf("%s %s: %u checks, %u failures\n", failures ? "FAIL" : "PASS", mode, checks, failures);
  return failures != 0;
}
