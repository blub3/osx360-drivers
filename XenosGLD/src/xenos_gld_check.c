/*
 * xenos_gld_check.c
 * XenosGLD, a build for checking only (GPU plan step 4.3, g1d): sits on GLRendererFloat, which draws everything into the
 * program's off-screen memory. The drawings of an update are collected (xenos_compose.h); at the finish or the flush, if
 * all of them are understood, the GPU draws the update into its own memory, starting from the picture as it was, and the
 * two pictures are compared. Nothing is shown and nothing of the GPU's goes back into GL. Compiled with XENOS_GLD_DRAW in
 * xenos_gld_log.c; used through GL_RESOURCES by tools/gpu/gl-compose.c, which says in XENOS_CHECK where the picture is:
 * "address,width,height" (rows are width * 4 bytes). Output on standard error; a summary at the context's end.
 */
#include "xenos_gld_draw.h"
#include "xenos_compose.h"
#include "xenos_2d.h"
#include "xenos_client.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { kContexts = 4, kSlots = 33, kArena = 16 << 20, kCommands = 0x10000, kFloatState = 0xd8, kMaxCover = 8 };
/* Slots with at most eight arguments, as in the measuring build. 10, 14, 18 are the ones collected. */
static const uint8_t taken[kSlots] = {
  0, 1, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 1, 0, 0, 0, 0};

typedef struct { uint32_t plugin; XenosGLDFunction original[kSlots]; } Context;
static Context contexts[kContexts];
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static const uint32_t *picture;
static uint32_t width, height;
static uint32_t *before;
static int open_, dead, active;
static XenosClient client;
static XenosBuffer arena;
static Xenos2DSurface target;
static uint32_t targetBytes, used;
static XenosCompose compose;
static Xenos2DOp ops[XC_MAX_LAYERS];
static unsigned opCount, tooBig;
/* The result. */
static unsigned updates, drawnByGPU, refused[XC_REASONS], errors, outside, wrong, gpuFailures, hist[kMaxCover + 1][8], maxBlend;
static unsigned long gpuPixels;

static Context *find(uint32_t plugin, int make) {
  unsigned i;
  for (i = 0; i < kContexts; i++) if (contexts[i].plugin == plugin) return &contexts[i];
  for (i = 0; make && i < kContexts; i++) if (!contexts[i].plugin) { contexts[i].plugin = plugin; return &contexts[i]; }
  return NULL;
}

static int ready(void) {
  const char *text;
  uint32_t address, w, h;
  if (open_ || dead) return open_;
  text = getenv("XENOS_CHECK");
  if (!text || sscanf(text, "%x,%u,%u", &address, &w, &h) != 3 || !w || !h || w > 512 || h > 512) { dead = 1; return 0; }
  picture = (const uint32_t *)(uintptr_t)address;
  width = w;
  height = h;
  before = malloc((size_t)w * h * 4);
  if (!before || xenos_open(&client) != KERN_SUCCESS) { fprintf(stderr, "check: no GPU client\n"); dead = 1; return 0; }
  if (xenos_alloc(&client, kArena, &arena) != KERN_SUCCESS) { fprintf(stderr, "check: no GPU memory\n"); xenos_close(&client); dead = 1; return 0; }
  targetBytes = xenos_2d_surface_init(&target, arena.gpu + kCommands + XENOS_2D_SCRATCH, w, h);
  xenos_2d_allow_fade = 1;
  open_ = 1;
  return 1;
}

/* A copy of the texture's rectangle into the arena, taken when the drawing comes, because it may change afterwards. */
static int takeLayer(const XenosComposeLayer *l) {
  Xenos2DOp *op = &ops[opCount];
  if (l->scaled) return 0;                     /* C2: stretched copies are left to the display path; the update is not compared */
  memset(op, 0, sizeof *op);
  op->kind = l->kind == XC_FILL ? XENOS_2D_FILL : XENOS_2D_COPY;
  op->mode = (Xenos2DMode)l->mode;
  op->dst = target;
  op->rect.left = l->left; op->rect.top = l->top; op->rect.right = l->right; op->rect.bottom = l->bottom;
  op->color = l->color;
  op->fade = l->fade;
  op->alphaTest = l->alphaTest;
  if (l->kind == XC_COPY) {
    const uint32_t w = l->right - l->left, h = l->bottom - l->top, pitch = (w + 63) & ~63u;
    const uint32_t bytes = (pitch * 4 * h + 4095) & ~4095u;
    uint32_t y;
    volatile uint32_t *to;
    if (used + bytes > kArena) return 0;
    to = arena.cpu + used / 4;
    if (!xenos_2d_linear_init(&op->src, arena.gpu + used, w, h, pitch, XENOS_2D_ARGB)) return 0;
    for (y = 0; y < h; y++) xenos_compose_copy_row(l, y, to + y * pitch);
    used += bytes;
  }
  opCount++;
  return 1;
}

static void startUpdate(void) {
  if (active || !ready()) return;
  memcpy(before, picture, (size_t)width * height * 4);
  xenos_compose_begin(&compose, width, height);
  opCount = 0;
  tooBig = 0;
  used = kCommands + XENOS_2D_SCRATCH + ((targetBytes + 4095) & ~4095u);
  active = 1;
}

static void collect(uint32_t slot, const uint32_t *args) {
  XenosGLDVertex v[4];
  XenosGLDState s;
  XenosGLDTexture t;
  uint32_t count = args[2], i, had;
  const uint8_t *plugin = (const uint8_t *)(uintptr_t)args[0], *state, *object, *textureState;
  startUpdate();
  if (!active || compose.reason != XC_OK) {
    if (active) xenos_compose_draw(&compose, slot, NULL, 0, NULL, NULL);
    return;
  }
  if (slot != XC_SLOT_QUADS && slot != XC_SLOT_POLYGON && slot != XC_SLOT_POINTERS) {
    xenos_compose_draw(&compose, slot, NULL, 0, NULL, NULL);
    return;
  }
  state = (const uint8_t *)(uintptr_t)xgs32(plugin + kFloatState);
  xenos_gld_read_state(state, &s);
  if (s.targets[0]) {
    object = (const uint8_t *)(uintptr_t)xgs32(plugin + XGS_C_TEXTURE0);
    if (object) {
      textureState = (const uint8_t *)(uintptr_t)xgs32(object);
      xenos_gld_read_texture(textureState - XGS_T_STATE_OFFSET, &t);
    }
  } else {
    object = NULL;
  }
  had = compose.count;
  if (count == 4) {
    for (i = 0; i < 4; i++)
      xenos_gld_read_vertex(slot == XC_SLOT_POINTERS ? (const uint8_t *)(uintptr_t)((const uint32_t *)(uintptr_t)args[1])[i]
                                                       : (const uint8_t *)(uintptr_t)(args[1] + i * XGS_VERTEX_BYTES), &v[i]);
    xenos_compose_draw(&compose, slot, v, 4, &s, object ? &t : NULL);
  } else if (slot == XC_SLOT_QUADS && count % 4 == 0 && count <= 64) {      /* several quads in one call */
    for (uint32_t q = 0; q < count / 4; q++) {
      for (i = 0; i < 4; i++) xenos_gld_read_vertex((const uint8_t *)(uintptr_t)(args[1] + (q * 4 + i) * XGS_VERTEX_BYTES), &v[i]);
      xenos_compose_draw(&compose, slot, v, 4, &s, object ? &t : NULL);
      if (compose.reason == XC_OK && compose.count == had + 1) { if (!takeLayer(&compose.layer[had])) tooBig = 1; had = compose.count; }
    }
    return;
  } else {
    xenos_compose_draw(&compose, slot, v, 5, &s, NULL);
  }
  if (compose.reason == XC_OK && compose.count == had + 1 && !takeLayer(&compose.layer[had])) tooBig = 1;
}

static void compareUpdate(void) {
  const uint32_t *soft = picture;
  volatile uint32_t *gpu = arena.cpu + (kCommands + XENOS_2D_SCRATCH) / 4;
  unsigned i, bad = 0;
  for (uint32_t y = 0; y < height; y++)
    for (uint32_t x = 0; x < width; x++) {
      const uint32_t a = gpu[xenos_2d_word(&target, x, y)], b = soft[y * width + x];
      unsigned cover = 0, blended = 0, limit = 0, worst = 0;
      for (i = 0; i < opCount; i++) {
        const Xenos2DOp *op = &ops[i];
        if (x < op->rect.left || x >= op->rect.right || y < op->rect.top || y >= op->rect.bottom) continue;
        if (op->alphaTest) {
          const uint32_t source = op->kind == XENOS_2D_FILL ? op->color :
            arena.cpu[(op->src.gpu - arena.gpu) / 4 + (y - op->rect.top) * op->src.pitch + x - op->rect.left];
          if (!(source >> 24)) continue;
        }
        cover++;
        /* The owner's limit of 2026-12-01: the sum over the blended layers, 1 each, 2 for a faded one; an opaque layer
           starts anew (0, a faded one 1, as in g1b). */
        if (op->mode == XENOS_2D_REPLACE) { blended = op->fade ? 1 : 0; limit = op->fade ? 1 : 0; }
        else { blended++; limit += op->fade ? 2 : 1; }
      }
      for (unsigned shift = 0; shift < 24; shift += 8) {
        const int d = (int)(a >> shift & 255) - (int)(b >> shift & 255);
        const unsigned m = (unsigned)(d < 0 ? -d : d);
        if (m > worst) worst = m;
      }
      if (cover == 0) {
        if (worst || ((before[y * width + x] ^ b) & 0xffffff)) { outside++; bad = 1; }
      } else {
        gpuPixels++;
        hist[limit > kMaxCover ? kMaxCover : limit][worst > 7 ? 7 : worst]++;
        if (worst > limit) { wrong++; bad = 1; if (wrong <= 12) fprintf(stderr, "check: update %u (%u,%u) GPU 0x%08x software 0x%08x, %u blended layers, limit %u, %u off\n", updates, (unsigned)x, (unsigned)y, (unsigned)a, (unsigned)b, blended, limit, worst); }
        if (blended > maxBlend) maxBlend = blended;
      }
    }
  if (bad) errors++;
}

static void finishUpdate(void) {
  if (!active) return;
  active = 0;
  updates++;
  if (tooBig) { refused[XC_AREA]++; return; }
  if (compose.reason != XC_OK) { refused[compose.reason]++; return; }
  if (opCount == 0) return;
  volatile uint32_t *cpu = arena.cpu + (kCommands + XENOS_2D_SCRATCH) / 4;
  Xenos2DScratch scratch = { arena.gpu + kCommands, arena.cpu + kCommands / 4 };
  for (uint32_t y = 0; y < height; y++)
    for (uint32_t x = 0; x < width; x++) cpu[xenos_2d_word(&target, x, y)] = before[y * width + x];
  for (unsigned i = 0; i < opCount; i++)
    for (uint32_t chunk = 0, chunks = xenos_2d_chunks(&ops[i]); chunk < chunks || chunks == 0; chunk++) {
      XenosCmd cmd;
      uint32_t sequence = 0, reason = 0, word = 0, completed = 0, elapsed = 0;
      kern_return_t kr;
      xenos_cmd_init(&cmd, (uint32_t *)arena.cpu, kCommands / 4);
      if (chunks == 0 || !xenos_2d_record(&cmd, &ops[i], chunk, &scratch) || cmd.overflow || cmd.count > 4096) kr = KERN_FAILURE;
      else kr = xenos_submit(&client, &arena, 0, cmd.count, &sequence, &reason, &word);
      if (kr == KERN_SUCCESS) kr = xenos_wait(&client, sequence, 2000, &completed, &elapsed);
      if (kr != KERN_SUCCESS) {
        fprintf(stderr, "check: GPU operation %u of update %u: 0x%08x (reason %u word %u)\n", i, updates, kr, reason, word);
        gpuFailures++;
        dead = 1;
        return;
      }
      if (chunks == 0) break;
    }
  drawnByGPU++;
  compareUpdate();
}

static void report(void) {
  unsigned i, k;
  if (!open_) return;
  fprintf(stderr, "check: %u updates, %u drawn by the GPU, %u with wrong pixels, %u wrong pixels, %u outside, %lu pixels compared, GPU failures %u, at most %u blended layers\n",
          updates, drawnByGPU, errors, wrong, outside, gpuPixels, gpuFailures, maxBlend);
  for (i = 1; i < XC_REASONS; i++) if (refused[i]) fprintf(stderr, "check: refused %u: %s\n", refused[i], xenos_compose_name((XenosComposeReason)i));
  for (i = 0; i <= kMaxCover; i++)
    for (k = 0; k < 8; k++) if (hist[i][k]) fprintf(stderr, "check: limit %u%s, difference %u: %u pixels\n", i, i == kMaxCover ? " or more" : "", k, hist[i][k]);
}

static uint32_t drawn(uint32_t slot, const uint32_t *args) {
  Context *context;
  XenosGLDFunction original;
  uint32_t result;
  pthread_mutex_lock(&lock);
  context = find(args[0], 0);
  original = context ? context->original[slot] : NULL;
  if (slot == 22 || slot == 23 || slot == 24) {
    pthread_mutex_unlock(&lock);
    result = original ? original(args[0], args[1], args[2], args[3], args[4], args[5], args[6], args[7]) : 0;
    pthread_mutex_lock(&lock);
    finishUpdate();
  } else {
    collect(slot, args);
    pthread_mutex_unlock(&lock);
    return original ? original(args[0], args[1], args[2], args[3], args[4], args[5], args[6], args[7]) : 0;
  }
  pthread_mutex_unlock(&lock);
  return result;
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
  Context *context;
  pthread_mutex_lock(&lock);
  if ((context = find(plugin, 0)) != NULL) {
    memset(context, 0, sizeof *context);
    report();
    if (open_) {
      xenos_free(&client, &arena);
      xenos_close(&client);
      open_ = 0;
      dead = 1;
    }
  }
  pthread_mutex_unlock(&lock);
}

void xenos_gld_draw_call(uint32_t index, const uint32_t *args) {
  (void)index;
  (void)args;
}
