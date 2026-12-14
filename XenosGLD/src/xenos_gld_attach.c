/*
 * xenos_gld_attach.c
 * XenosGLD, a build for looking only (GPU plan step 4.3, g2a): on GLRendererFloat, answers a surface drawable (0x50) with an
 * off-screen one of a fixed size in its own memory and counts what comes to the dispatch slots. Nothing reaches a screen.
 * Compiled with XENOS_GLD_DRAW and XENOS_GLD_DISPLAY in xenos_gld_log.c, used through GL_RESOURCES by tools/gpu/attach-probe.c.
 * XENOS_ATTACH in the environment is "width,height"; XENOS_GLD_LOADED is set when a context was made,
 * XENOS_ATTACHED to "address,width,height" when a drawable was attached. Output on standard error.
 */
#include "xenos_gld_display.h"
#include "xenos_gld_draw.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mach/mach.h>
#include <sys/mman.h>
#include <unistd.h>

enum { kSlots = 33, kContexts = 4, kPage = 4096 };
static const uint8_t taken[kSlots] = {
  0, 1, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 1, 0, 0, 0, 0};
typedef struct { uint32_t plugin; XenosGLDFunction original[kSlots]; } Context;
static Context contexts[kContexts];
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static unsigned counted[kSlots];

static Context *find(uint32_t plugin, int make) {
  unsigned i;
  for (i = 0; i < kContexts; i++) if (contexts[i].plugin == plugin) return &contexts[i];
  for (i = 0; make && i < kContexts; i++) if (!contexts[i].plugin) { contexts[i].plugin = plugin; return &contexts[i]; }
  return NULL;
}

static uint32_t drawn(uint32_t slot, const uint32_t *args) {
  Context *context;
  XenosGLDFunction original;
  pthread_mutex_lock(&lock);
  context = find(args[0], 0);
  original = context ? context->original[slot] : NULL;
  counted[slot]++;
  pthread_mutex_unlock(&lock);
  return original ? original(args[0], args[1], args[2], args[3], args[4], args[5], args[6], args[7]) : 0;
}

#define SHIM(n) static uint32_t shim##n(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f, uint32_t g, uint32_t h) { \
  const uint32_t args[8] = {a, b, c, d, e, f, g, h}; return drawn(n, args); }
SHIM(1) SHIM(6) SHIM(7) SHIM(8) SHIM(9) SHIM(10) SHIM(11) SHIM(12) SHIM(13) SHIM(14) SHIM(15) SHIM(16) SHIM(17)
SHIM(18) SHIM(19) SHIM(20) SHIM(21) SHIM(22) SHIM(23) SHIM(24) SHIM(28)
static const XenosGLDFunction shims[kSlots] = {
  NULL, shim1, NULL, NULL, NULL, NULL, shim6, shim7, shim8, shim9, shim10, shim11, shim12, shim13, shim14, shim15,
  shim16, shim17, shim18, shim19, shim20, shim21, shim22, shim23, shim24, NULL, NULL, NULL, shim28, NULL, NULL, NULL, NULL};

void xenos_gld_draw_take(uint32_t plugin, uint32_t *table) {
  Context *context;
  unsigned i;
  pthread_mutex_lock(&lock);
  context = find(plugin, 1);
  for (i = 0; context && table && i < kSlots; i++)
    if (taken[i] && table[i] && table[i] != (uint32_t)(uintptr_t)shims[i]) {
      context->original[i] = (XenosGLDFunction)(uintptr_t)table[i];
      table[i] = (uint32_t)(uintptr_t)shims[i];
    }
  pthread_mutex_unlock(&lock);
}

void xenos_gld_draw_forget(uint32_t plugin) {
  unsigned i;
  Context *context;
  pthread_mutex_lock(&lock);
  if ((context = find(plugin, 0)) != NULL) memset(context, 0, sizeof *context);
  for (i = 0; i < kSlots; i++) if (counted[i]) fprintf(stderr, "attach: slot 0x%02x called %u times\n", i * 4, counted[i]);
  pthread_mutex_unlock(&lock);
}

void xenos_gld_draw_call(uint32_t index, const uint32_t *args) {
  (void)index;
  (void)args;
  setenv("XENOS_GLD_LOADED", "1", 1);   /* called when the context is made, before any drawable */
}

uint32_t xenos_gld_display_attach(XenosGLDFunction stock, uint32_t plugin, const uint32_t *parameters, uint32_t screen) {
  static uint32_t offscreen[4];          /* width, height, row bytes, address */
  const char *text = getenv("XENOS_ATTACH");
  uint32_t width, height, bytes, result;
  uint8_t *memory;
  char where[64];
  fprintf(stderr, "attach: 0x50 with parameters (%u, %u, %u), fourth argument 0x%x\n", parameters ? parameters[0] : 0,
          parameters ? parameters[1] : 0, parameters ? parameters[2] : 0, screen);
  if (!text || sscanf(text, "%u,%u", &width, &height) != 2 || !width || !height || width > 512 || height > 512) return 0x2715;
  bytes = (width * height * 4 + kPage - 1) & ~(uint32_t)(kPage - 1);
  memory = mmap(NULL, bytes + 2 * kPage, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
  if (memory == MAP_FAILED) return 0x2715;
  mprotect(memory, kPage, PROT_NONE);
  mprotect(memory + kPage + bytes, kPage, PROT_NONE);
  offscreen[0] = width;
  offscreen[1] = height;
  offscreen[2] = width * 4;
  offscreen[3] = (uint32_t)(uintptr_t)(memory + kPage);
  result = stock(plugin, 0x35, (uint32_t)(uintptr_t)offscreen, screen, 0, 0, 0, 0);
  fprintf(stderr, "attach: stock answered 0x%x to the off-screen drawable %u x %u at 0x%x\n", result, width, height, offscreen[3]);
  snprintf(where, sizeof where, "%x,%u,%u", offscreen[3], width, height);
  if (result <= 4) setenv("XENOS_ATTACHED", where, 1);   /* what GLEngine takes as attached */
  return result;
}
