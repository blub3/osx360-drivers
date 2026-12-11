/*
 * test-hybrid.c
 * XenosGLD: the hybrid GLD against fake_stock.s, on the G5, without loading it into OpenGL.
 *   test-hybrid allowed   as the compositor program (the build sets its path to this program)
 *   test-hybrid other     as any other program: nothing changes
 * Formats are put where the fake leaves them (it writes nothing); the fake records what it was asked.
 */

#include "../src/xenos_gld_hybrid.h"
#include <dlfcn.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern uint32_t gldInitializeLibrary(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
extern uint32_t gldChoosePixelFormat(uint32_t, uint32_t);
extern uint32_t gldGetRendererInfo(uint32_t, uint32_t);
extern uint32_t gldAttachDrawable(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);

typedef struct { uint32_t index, sp, lr, pad, gpr[8]; } Record;   /* start of fake_record */

#ifdef TEST_WS
/* The WindowServer build on GLDriver (step 4.3, G3 "GPU alone"): the start guard of the limits file, a stand-in. */
static int armAnswer;
static unsigned armCalls;
int xenos_gld_display_arm(void) { armCalls++; return armAnswer; }
#endif

static volatile Record *record;
static volatile uint32_t *resultBase, *counts;
static unsigned failures, checks;

static const uint32_t list[12] = {80, 20, 8, 21, 8, 22, 8, 12, 0, 13, 0, 0};

static void check(int ok, const char *what, unsigned detail) {
  checks++;
  if (!ok && failures++ < 20)
    printf("FAIL %s (%x)\n", what, detail);
}

static void result(unsigned index, uint32_t value) {
  *resultBase = value - index;
}

static XenosGLDPixelFormat node(uint32_t mask, uint32_t flags, uint32_t color, uint32_t depth, uint32_t stencil,
                                uint16_t aux) {
  XenosGLDPixelFormat f;
  memset(&f, 0, sizeof f);
  f.renderer = 0x248;
  f.displayMask = mask;
  f.flags = flags;
  f.colorMode = color;
  f.depthMode = depth;
  f.stencilMode = stencil;
  f.auxBuffers = aux;
  return f;
}

/* Asks with a list; returns the result and where the fake was pointed to last. The fake writes nothing, so
   the list it "returns" is what out already points to; fallback: the hybrid must have dropped it. */
static uint32_t choose(const uint32_t *attributes, XenosGLDPixelFormat *first, uint32_t value, uint32_t *asked,
                       unsigned chooses, unsigned destroys, int fallback) {
  XenosGLDPixelFormat *out = first;
  uint32_t got, before = counts[kGLD_gldChoosePixelFormat], destroyed = counts[kGLD_gldDestroyPixelFormat];
  result(kGLD_gldChoosePixelFormat, value);
  errno = 1234;
  got = gldChoosePixelFormat((uint32_t)&out, (uint32_t)attributes);
  check(errno == 1234, "errno", 0);
  check(record->index == kGLD_gldChoosePixelFormat, "index", record->index);
  check(record->gpr[0] == (uint32_t)&out, "out pointer", record->gpr[0]);
  check(out == (fallback ? NULL : first), "list head", 0);
  check(counts[kGLD_gldChoosePixelFormat] - before == chooses, "number of chooser calls", chooses);
  check(counts[kGLD_gldDestroyPixelFormat] - destroyed == destroys, "number of destroy calls", destroys);
  *asked = record->gpr[1];
  return got;
}

static int sameWords(uint32_t address, const uint32_t *wanted, unsigned count) {
  return memcmp((const void *)address, wanted, count * 4) == 0;
}

static uint32_t videoMemory(uint32_t value, uint32_t before) {
  XenosGLDRendererInfo info, reference;
  memset(&info, 0x55, sizeof info);
  info.videoMemory = before;
  reference = info;
  result(kGLD_gldGetRendererInfo, value);
  check(gldGetRendererInfo((uint32_t)&info, 1) == value, "info result", value);
  reference.videoMemory = info.videoMemory;
  check(memcmp(&info, &reference, sizeof info) == 0, "info: another field changed", 0);
  return info.videoMemory;
}

static void pure(void) {
  static const uint32_t stock[9] = {53, 4, 8, 32, 11, 8, 7, 0, 0};
  XenosGLDPixelFormat f = node(1, 0x45d, 0x8000, 1, 1, 0);
  uint32_t i, changed[12], nodes;
  check(sameWords((uint32_t)xenos_hybrid_stock_list, stock, 9), "stock list", 0);
  check(xenos_hybrid_is_compositor_list(list), "list", 0);
  for (i = 0; i < 12; i++) {
    memcpy(changed, list, sizeof list);
    changed[i]++;
    check(!xenos_hybrid_is_compositor_list(changed), "changed list", i);
  }
  check(xenos_hybrid_format_fits(&f, 1), "fits", 0);
  f.colorMode = 0x4000; check(xenos_hybrid_format_fits(&f, 1), "colour 0x4000", 0);
  f.colorMode = 0x800; check(!xenos_hybrid_format_fits(&f, 1), "colour", 0);
  f.colorMode = 0x8000; f.displayMask = 2; check(!xenos_hybrid_format_fits(&f, 1), "mask", 0);
  f.displayMask = 1; f.flags = 0x2; check(!xenos_hybrid_format_fits(&f, 1), "flags", 0);
  f.flags = 0x100; check(xenos_hybrid_format_fits(&f, 1), "flag 0x100", 0);
  f.depthMode = 0x400; check(!xenos_hybrid_format_fits(&f, 1), "depth", 0);
  f.depthMode = 1; f.stencilMode = 0x81; check(!xenos_hybrid_format_fits(&f, 1), "stencil", 0);
  f.stencilMode = 1; f.auxBuffers = 1; check(!xenos_hybrid_format_fits(&f, 1), "aux", 0);
  check(xenos_hybrid_prepare(NULL, 1, &nodes) == 0 && nodes == 0, "empty list", nodes);
  {
    XenosGLDPixelFormat ring = node(0, 0x45d, 0x8000, 1, 1, 0);
    ring.next = (uint32_t)&ring;
    check(xenos_hybrid_prepare(&ring, 1, &nodes) == kXenosHybridNodes && nodes == kXenosHybridNodes, "endless list", nodes);
  }
}

/* Every drawable type passes as it is, except a surface in WindowServer: that one becomes the display, refused. */
static void drawables(int allowed) {
  static const uint32_t types[] = {0, 1, 0x35, 0x36, 0x37, 0x4f, 0x50, 0x51, 0x150, 0x10050, 0x80000050U, 0xffffffffU};
  static const uint32_t answers[] = {0, 1, 2, 3, 4, 5, 0x2714, 0x2715, 0x271a, 0x2720, 0xffffffffU};
  uint32_t t, r, i;
  for (t = 0; t < sizeof types / sizeof *types; t++)
    for (r = 0; r < sizeof answers / sizeof *answers; r++) {
      const int ours = allowed && types[t] == 0x50;
      const uint32_t before = counts[kGLD_gldAttachDrawable];
      uint32_t got;
      result(kGLD_gldAttachDrawable, answers[r]);
      errno = 4321;
      got = gldAttachDrawable(0x1001, types[t], 0x1003, 0x1004, 0x1005, 0x1006, 0x1007, 0x1008);
      check(errno == 4321, "drawable: errno", types[t]);
      check(record->index == kGLD_gldAttachDrawable, "drawable: index", record->index);
      check(counts[kGLD_gldAttachDrawable] - before == 1, "drawable: one call", types[t]);
      check(record->gpr[0] == 0x1001, "drawable: context", types[t]);
      check(record->gpr[1] == (ours ? 0x36 : types[t]), "drawable: type passed on", types[t]);
      check(record->gpr[2] == (ours ? 0 : 0x1003), "drawable: parameters", types[t]);
      for (i = 3; i < 8; i++)
        check(record->gpr[i] == 0x1001 + i, "drawable: other arguments", i);
      check(got == (ours ? 0x2715 : answers[r]), "drawable: result", got);
    }
}

static void run(int allowed) {
  XenosGLDPixelFormat good = node(0, 0x45d, 0x8000, 1, 1, 0);
  XenosGLDPixelFormat bad = node(0, 0x45d, 0x800, 0x400, 1, 0);
  XenosGLDPixelFormat other, copy;
  uint32_t asked, i, changed[12];
  gldInitializeLibrary(0, 0, 4, 0, 0);

  /* Before anything: the record is untouched. */
  check(videoMemory(0, 7) == 7, "memory before", 0);

  /* Other lists go through as they are; the formats stay. */
  for (i = 0; i < 12; i++) {
    memcpy(changed, list, sizeof list);
    changed[i]++;
    other = good;
    copy = other;
    check(choose(changed, &other, 0, &asked, 1, 0, 0) == 0, "other list result", i);
    check(asked == (uint32_t)changed, "other list pointer", i);
    check(memcmp(&other, &copy, sizeof other) == 0, "other list: format changed", i);
  }
  check(videoMemory(0, 7) == 7, "memory after other lists", 0);

  /* A failing chooser, no format and only unfit formats do not arm it. */
  other = good;
  check(choose(list, &other, 0x2712, &asked, allowed ? 2 : 1, 0, allowed) == 0x2712, "failure result", 0);
  check(asked == (uint32_t)list, "failure: original list asked last", asked);
  check(other.displayMask == 0, "failure: format changed", 0);
  check(videoMemory(0, 7) == 7, "memory after a failure", 0);
  check(choose(list, NULL, 0, &asked, allowed ? 2 : 1, 0, 0) == 0, "empty result", 0);
  check(videoMemory(0, 7) == 7, "memory after no format", 0);
  check(asked == (uint32_t)list, "no format: original list asked last", asked);
  check(choose(list, &bad, 0, &asked, allowed ? 2 : 1, allowed ? 1 : 0, allowed) == 0, "unfit result", 0);
  check(asked == (uint32_t)list, "unfit: original list asked last", asked);
  check(videoMemory(0, 7) == 7, "memory after unfit formats", 0);

  /* The compositor's request. */
  other = node(8, 0x45d, 0x8000, 1, 1, 0);       /* has a mask of its own */
  other.next = (uint32_t)&good;
  check(choose(list, &other, 0, &asked, 1, 0, 0) == 0, "result", 0);
  if (allowed) {
    check(asked == (uint32_t)xenos_hybrid_stock_list, "asked with the stock list", asked);
    check(good.displayMask == 4, "mask set", good.displayMask);
    check(other.displayMask == 8, "own mask kept", other.displayMask);
    check(videoMemory(0, 7) == 32 * 1024 * 1024, "32 MB in bytes", 0);
    check(videoMemory(0x2719, 7) == 7, "no 32 MB in a refused record", 0);
    for (i = 0; i < 12; i++) {
      memcpy(changed, list, sizeof list);
      changed[i]++;
      copy = good;
      choose(changed, &good, 0, &asked, 1, 0, 0);
      check(asked == (uint32_t)changed, "other list after it", i);
      check(memcmp(&good, &copy, sizeof good) == 0, "other list after it: format changed", i);
    }
  } else {
    check(asked == (uint32_t)list, "asked with the original list", asked);
    check(good.displayMask == 0 && other.displayMask == 8, "formats kept", 0);
    check(videoMemory(0, 7) == 7, "no 32 MB", 0);
  }
}

#ifdef TEST_WS
static void checkSurfaceLog(int armed) {
  char path[512], line[768];
  unsigned i, ordinary = 0, surface = 0;
  const unsigned marker = 0xaabbccdd;
  FILE *log;
  for (i = 0; i < 520; i++)
    gldAttachDrawable(1, kXenosDrawableDisplay, 0, 0, 0, 0, 0, 0);
  for (i = 0; i < 600; i++)
    gldAttachDrawable(marker, kXenosDrawableSurface, 0, 0, 0, 0, 0, 0);
  gldAttachDrawable(marker, kXenosDrawableDisplay, 0, 0, 0, 0, 0, 0);
  snprintf(path, sizeof path, XENOS_GLD_LOG_DIR "/xenos-gld.%d.0.log", (int)getpid());
  log = fopen(path, "r");
  check(log != NULL, "attach log exists", 0);
  while (log && fgets(line, sizeof line, log)) {
    unsigned context, type;
    if (sscanf(line, "C %*u %*u %*x gldAttachDrawable %*x %x %x", &context, &type) != 2 || context != marker) continue;
    surface += type == kXenosDrawableSurface;
    ordinary += type == kXenosDrawableDisplay;
  }
  if (log) fclose(log);
  check(surface == (armed ? 600u : 0u), "surface calls past the normal cap", surface);
  check(ordinary == 0, "ordinary attach still capped", ordinary);
}
#endif

int main(int argc, char **argv) {
  void *library = dlopen(XENOS_GLD_STOCK, RTLD_NOW);
  int allowed, compositor;
  alarm(30);                             /* a list that never ends must not hang the test */
  /* allowed: the compositor program, its format request answered; other: another program; ws-armed and ws-unarmed (built with
     TEST_WS): the compositor program in the WindowServer build on GLDriver, with a start of the limits file or without one */
  allowed = argc > 1 && (!strcmp(argv[1], "allowed") || !strcmp(argv[1], "ws-armed"));
  compositor = argc > 1 && (allowed || !strcmp(argv[1], "ws-unarmed"));
  counts = library ? (volatile uint32_t *)dlsym(library, "fake_counts") : NULL;
  if (argc != 2 || library == NULL) {
    printf("usage, or the fake renderer cannot be opened: %s\n", dlerror());
    return 2;
  }
  record = (volatile Record *)dlsym(library, "fake_record");
  resultBase = (volatile uint32_t *)dlsym(library, "fake_result");
  pure();
#ifdef TEST_WS
  armAnswer = allowed;
#endif
  run(allowed);
  drawables(compositor);
#ifdef TEST_WS
  check(armCalls > 0, "the guard was asked", armCalls);
  checkSurfaceLog(allowed);
#endif
  printf("%s hybrid %s: %u checks, %u failures\n", failures ? "FAIL" : "PASS", argv[1], checks, failures);
  return failures != 0;
}
