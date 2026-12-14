/*
 * test-libxenos: host test of libxenos (GPU plan step 2.1): state blocks, EDRAM allocator, shaders and
 * contexts with a fake GPU.
 *
 *   gcc -std=c99 -Wall -Wextra -g -fsanitize=address,undefined -I libxenos -I XenosGPU/src -o test-libxenos \
 *       tools/gpu/test-libxenos.c libxenos/xenos_cmd.c libxenos/xenos_state.c libxenos/xenos_edram.c \
 *       libxenos/xenos_shader.c libxenos/xenos_context.c libxenos/xenos_tests.c libxenos/xenos_staged_tests.c libxenos/xenos_vertex_tests.c libxenos/xenos_quad_tests.c libxenos/xenos_2d.c libxenos/xenos_2d_probe.c libxenos/xenos_2d_tests.c libxenos/xenos_2d_catalog.c XenosGPU/src/XenosCommandCheck.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "xenos_context.h"
#include "xenos_edram.h"
#include "xenos_shader.h"
#include "xenos_state.h"
#include "xenos_tests.h"
#include "XenosCommandCheck.h"

static unsigned gFailures, gChecks;
#define CHECK(condition) do { \
    gChecks++; \
    if (!(condition)) { gFailures++; printf("FAIL line %d: %s\n", __LINE__, #condition); } \
  } while (0)

/* ---- Fake GPU ---- */

enum { kFakeBuffers = 4096 };
typedef struct {
  struct { XenosBuffer buffer; int live; uint32_t *memory; } table[kFakeBuffers];
  uint32_t nextHandle, nextGpu, fence, completed, submits, liveCount, frees, badFrees, waits;
  uint32_t lag;                      /* batches behind: 0 completes at once */
  int lost, full, refuse, failFree, stuck;
  uint32_t freedWhileBusy;
  uint32_t useFence[kFakeBuffers];   /* fence of the last batch that may use the buffer */
  const XenosContext *context;       /* a batch may use this context's live buffers, not released ones */
} Fake;

static XenosResult fakeAlloc(void *user, uint32_t bytes, XenosBuffer *buffer) {
  Fake *f = user;
  if (f->full) return XENOS_ERROR_MEMORY;
  for (int i = 0; i < kFakeBuffers; i++) {
    if (f->table[i].live) continue;
    f->table[i].memory = calloc(1, bytes);
    f->table[i].buffer.handle = ++f->nextHandle;
    f->table[i].buffer.gpu = f->nextGpu;
    f->table[i].buffer.size = bytes;
    f->table[i].buffer.cpu = f->table[i].memory;
    f->nextGpu += (bytes + 4095) & ~4095U;
    f->table[i].live = 1;
    f->liveCount++;
    f->useFence[i] = f->completed;
    *buffer = f->table[i].buffer;
    return XENOS_OK;
  }
  return XENOS_ERROR_MEMORY;
}

static XenosResult fakeFree(void *user, XenosBuffer *buffer) {
  Fake *f = user;
  if (f->failFree) return XENOS_ERROR_BUSY;
  for (int i = 0; i < kFakeBuffers; i++) {
    if (!f->table[i].live || f->table[i].buffer.handle != buffer->handle) continue;
    if ((int32_t)(f->completed - f->useFence[i]) < 0) f->freedWhileBusy++;
    f->table[i].live = 0;
    free(f->table[i].memory);
    f->liveCount--;
    f->frees++;
    buffer->cpu = 0;
    return XENOS_OK;
  }
  f->badFrees++;
  return XENOS_ERROR_DRIVER;
}

static XenosResult fakeSubmit(void *user, const XenosBuffer *buffer, uint32_t offset, uint32_t words, uint32_t *fence,
                              XenosRefusal *refusal) {
  Fake *f = user;
  (void)buffer;
  CHECK(words > 0 && offset + words * 4 <= XENOS_CONTEXT_SLOTS * XENOS_CONTEXT_SLOT_BYTES);
  if (f->lost) return XENOS_ERROR_LOST;
  if (f->refuse) {
    refusal->reason = kXenosCheckOpcode;
    refusal->word = 3;
    refusal->detail = 0x99;
    return XENOS_ERROR_REFUSED;
  }
  *fence = ++f->fence;
  f->submits++;
  for (int i = 0; i < kFakeBuffers; i++) {
    uint32_t handle = f->table[i].buffer.handle;
    int usable = f->context == 0 || handle == f->context->commands.handle;
    for (int b = 0; f->context != 0 && b < XENOS_CONTEXT_BUFFERS; b++) usable |= f->context->buffers[b].handle == handle;
    if (f->table[i].live && usable) f->useFence[i] = f->fence;
  }
  if (!f->stuck) f->completed = f->fence - f->lag;
  return XENOS_OK;
}

static XenosResult fakeWait(void *user, uint32_t fence, uint32_t milliseconds) {
  Fake *f = user;
  (void)milliseconds;
  f->waits++;
  if (f->lost) return XENOS_ERROR_LOST;
  if (f->stuck) return XENOS_ERROR_TIMEOUT;
  if ((int32_t)(fence - f->completed) > 0) f->completed = fence;
  return XENOS_OK;
}

static uint32_t fakeCompleted(void *user) {
  return ((Fake *)user)->completed;
}

static void fakeBackend(Fake *f, XenosBackend *backend, uint32_t firstFence) {
  memset(f, 0, sizeof *f);
  f->nextGpu = 0x08400000;
  f->fence = f->completed = firstFence;
  XenosBackend b = { f, fakeAlloc, fakeFree, fakeSubmit, fakeWait, fakeCompleted };
  *backend = b;
}

/* ---- State blocks ---- */

static const XenosCheckRegion kRegion = { 0x08400000, 0x00100000 };

static uint32_t checkWords(const XenosCmd *cmd) {
  XenosCheckContext context = { 1920, 1080, &kRegion, 1, 0 };
  XenosCheckResult result;
  return xenosCheckCommands(cmd->words, cmd->count, &context, &result);
}

static void testState(void) {
  XenosState s, t;
  uint32_t words[256];
  XenosCmd cmd;
  xenos_state_default(&s, 32, 32);
  /* ChatGPT's setQuadBlendState and stampQuadStencil constants (XenosController.cpp at 32d83c4). */
  CHECK(xenos_state_blend_control(&s) == 0x00010001);
  CHECK(xenos_state_color_control(&s) == 7);
  CHECK(xenos_state_depth_control(&s) == 0);
  xenos_state_source_over(&s);
  CHECK(xenos_state_blend_control(&s) == ((6u) | (7u << 8) | (1u << 16) | (7u << 24)));
  xenos_state_default(&s, 32, 32);
  s.depthTest = s.depthWrite = 1;
  CHECK(xenos_state_depth_control(&s) == (2u | 4u | (1u << 4)));              /* Z, write, LESS */
  xenos_state_default(&s, 32, 32);
  s.stencil = 1;
  s.stencilFunc = XENOS_FUNC_ALWAYS;
  s.stencilPass = XENOS_STENCIL_REPLACE;
  s.stencilRef = 1;
  CHECK(xenos_state_depth_control(&s) == (1u | 2u | (7u << 4) | (7u << 8) | (2u << 14)));   /* stamp */
  CHECK(xenos_state_stencil_refmask(&s) == (1u | (0xFFu << 8) | (0xFFu << 16)));
  s.stencilFunc = XENOS_FUNC_EQUAL;
  s.stencilPass = XENOS_STENCIL_KEEP;
  s.stencilWriteMask = 0;
  CHECK(xenos_state_depth_control(&s) == (1u | 2u | (7u << 4) | (2u << 8)));   /* test */
  CHECK(xenos_state_stencil_refmask(&s) == (1u | (0xFFu << 8)));
  s.depthTest = 1;
  CHECK(xenos_state_depth_control(&s) == (1u | 2u | (1u << 4) | (2u << 8)));   /* with LESS */
  CHECK(xenos_state_vte_control(&s) == 0x40F);
  s.directXClip = 1;
  CHECK(xenos_state_vte_control(&s) == 0x43F);

  /* Every register of the block passes the address check. */
  for (uint32_t i = 0; i < 4096; i++) {
    xenos_state_default(&s, 64, 48);
    s.blend = i & 1; s.depthTest = (i >> 1) & 1; s.depthWrite = (i >> 2) & 1; s.stencil = (i >> 3) & 1;
    s.directXClip = (i >> 4) & 1; s.colorMask = (i >> 5) & 15; s.stencilRef = (uint8_t)(i * 7);
    s.depthFunc = (i >> 9) & 7; s.stencilFunc = (i >> 6) & 7; s.scissorLeft = (i >> 7) & 31;
    xenos_cmd_init(&cmd, words, 256);
    xenos_state_emit(&cmd, &s);
    CHECK(!cmd.overflow && checkWords(&cmd) == kXenosCheckOK);
  }
  /* Only changes are emitted, and the same end state results: compare register by register. */
  srand(1);
  for (int round = 0; round < 5000; round++) {
    XenosState a, b;
    unsigned char *pa = (unsigned char *)&a, *pb = (unsigned char *)&b;
    xenos_state_default(&a, 32, 32);
    b = a;
    for (unsigned i = 0; i < sizeof a; i++) {
      if (rand() % 6 == 0) pa[i] = (unsigned char)rand();
      pb[i] = rand() % 4 ? pa[i] : (unsigned char)rand();
    }
    uint32_t full[256], diff[256], regsFull[0x3000], regsA[0x3000];
    XenosCmd c1, c2;
    xenos_cmd_init(&c1, full, 256);
    xenos_cmd_init(&c2, diff, 256);
    xenos_state_emit(&c1, &b);
    xenos_state_emit_changes(&c2, &b, &a);
    CHECK(c2.count <= c1.count);
    /* Apply to register images: a's full state then the changes must equal b's full state. */
    XenosCmd c3;
    uint32_t third[256];
    xenos_cmd_init(&c3, third, 256);
    xenos_state_emit(&c3, &a);
    memset(regsFull, 0, sizeof regsFull);
    memset(regsA, 0, sizeof regsA);
    for (int pass = 0; pass < 3; pass++) {
      const uint32_t *w = pass == 0 ? full : pass == 1 ? third : diff;
      uint32_t n = pass == 0 ? c1.count : pass == 1 ? c3.count : c2.count;
      uint32_t *regs = pass == 0 ? regsFull : regsA;
      for (uint32_t i = 0; i < n;) {
        uint32_t h = w[i++], cnt = ((h >> 16) & 0x3FFF) + 1;
        if ((h >> 30) == 0) {
          for (uint32_t k = 0; k < cnt; k++) regs[(h & 0x7FFF) + k] = w[i + k];
        } else {
          for (uint32_t k = 1; k < cnt; k++) regs[0x2000 + (w[i] & 0xFFF) + k - 1] = w[i + k];
        }
        i += cnt;
      }
    }
    CHECK(memcmp(regsFull, regsA, sizeof regsFull) == 0);
  }
  xenos_state_default(&s, 32, 32);
  t = s;
  xenos_cmd_init(&cmd, words, 256);
  xenos_state_emit_changes(&cmd, &s, &t);
  CHECK(cmd.count == 0);
}

/* ---- EDRAM ---- */

static void testEdram(void) {
  XenosEdram e;
  uint32_t pitch;
  CHECK(xenos_edram_tiles(1920, 1080, &pitch) == 1632 && pitch == 1920);
  CHECK(xenos_edram_tiles(32, 32, &pitch) == 2 && pitch == 80);
  CHECK(xenos_edram_tiles(81, 17, &pitch) == 4 && pitch == 160);
  XenosEdramSurface s;
  xenos_edram_init(&e, XENOS_EDRAM_DESKTOP_TILES, XENOS_EDRAM_TILES - XENOS_EDRAM_DESKTOP_TILES);
  CHECK(xenos_edram_free_tiles(&e) == 416);
  CHECK(!xenos_edram_alloc(&e, 0, 4, &s) && !xenos_edram_alloc(&e, 1920, 1080, &s) && !xenos_edram_alloc(&e, 9000, 4, &s));
  xenos_edram_init(&e, 0, XENOS_EDRAM_TILES + 1);
  CHECK(xenos_edram_free_tiles(&e) == 0 && !xenos_edram_alloc(&e, 8, 8, &s));
  xenos_edram_init(&e, 0, XENOS_EDRAM_TILES);
  XenosEdramSurface desktop, depth;
  CHECK(xenos_edram_alloc(&e, 1920, 1080, &desktop) && desktop.tile == 0 && !xenos_edram_alloc(&e, 1920, 1080, &depth));
  xenos_edram_free(&e, &desktop);
  CHECK(xenos_edram_free_tiles(&e) == XENOS_EDRAM_TILES && e.freeCount == 1);
  static XenosEdramSurface live[1024];
  static unsigned char owner[XENOS_EDRAM_TILES];
  unsigned count = 0, tableFull = 0;
  srand(2);
  for (int step = 0; step < 200000; step++) {
    if (count == 0 || (rand() % 2 && count < 1024)) {
      XenosEdramSurface n;
      if (xenos_edram_alloc(&e, 1 + rand() % 400, 1 + rand() % 200, &n)) {
        for (uint32_t i = 0; i < n.count; i++) {
          CHECK(owner[n.tile + i] == 0);
          owner[n.tile + i] = 1;
        }
        CHECK(n.tile + n.count <= XENOS_EDRAM_TILES);
        live[count++] = n;
      }
    } else {
      unsigned k = rand() % count;
      for (uint32_t i = 0; i < live[k].count; i++) owner[live[k].tile + i] = 0;
      xenos_edram_free(&e, &live[k]);
      live[k] = live[--count];
    }
    uint32_t used = 0;
    for (unsigned i = 0; i < count; i++) used += live[i].count;
    if (used + xenos_edram_free_tiles(&e) != XENOS_EDRAM_TILES) tableFull++;
    for (uint32_t i = 1; i < e.freeCount; i++)
      CHECK(e.free[i - 1].first + e.free[i - 1].count < e.free[i].first);
  }
  CHECK(tableFull == 0);
  while (count > 0) xenos_edram_free(&e, &live[--count]);
  CHECK(xenos_edram_free_tiles(&e) == XENOS_EDRAM_TILES && e.freeCount == 1);
}

/* ---- Shaders ---- */

static void testShaders(void) {
  uint32_t words[256], bad[21];
  XenosCmd cmd;
  CHECK(xenos_shader_valid(&xenos_shader_display_vs) && xenos_shader_valid(&xenos_shader_texture_ps) &&
        xenos_shader_valid(&xenos_shader_texture_explicit_ps));
  xenos_cmd_init(&cmd, words, 256);
  CHECK(xenos_shader_load(&cmd, &xenos_shader_display_vs) && cmd.count == 24);
  CHECK(xenos_shader_load(&cmd, &xenos_shader_texture_ps));
  xenos_shader_program(&cmd, XENOS_PROGRAM_DISPLAY);
  CHECK(checkWords(&cmd) == kXenosCheckOK);
  /* Identical to the helper the proven tests use. */
  uint32_t mine[64], theirs[64];
  XenosCmd a, b;
  for (int e = 0; e < 2; e++) {
    xenos_cmd_init(&a, mine, 64);
    xenos_cmd_init(&b, theirs, 64);
    xenos_shader_load(&a, e ? &xenos_shader_texture_explicit_ps : &xenos_shader_texture_ps);
    xenos_texture_pixel_shader(&b, e);
    CHECK(a.count == b.count && memcmp(mine, theirs, a.count * 4) == 0);
  }
  memcpy(bad, xenos_shader_display_vs.words, sizeof bad);
  XenosShader s = { XENOS_SHADER_VERTEX, 20, bad };
  xenos_cmd_init(&cmd, words, 256);
  CHECK(!xenos_shader_load(&cmd, &s) && cmd.count == 0);
  s.count = 21;
  s.kind = 2;
  CHECK(!xenos_shader_valid(&s));
}

/* ---- Contexts ---- */

static void record(XenosCmd *cmd) {
  xenos_wait_idle(cmd);
}

static void testContext(void) {
  static Fake f;
  XenosBackend backend;
  static XenosContext c;
  XenosCmd *cmd;
  uint32_t fence;

  fakeBackend(&f, &backend, 10);
  CHECK(xenos_context_init(&c, &backend) == XENOS_OK && f.liveCount == 1);
  CHECK(xenos_submit_batch(&c, &fence) == XENOS_ERROR_STATE);      /* not recording */
  cmd = xenos_begin(&c);
  CHECK(cmd != 0 && xenos_begin(&c) == 0 && c.lastError == XENOS_ERROR_STATE);
  CHECK(xenos_submit_batch(&c, &fence) == XENOS_ERROR_STATE);      /* empty */
  cmd = xenos_begin(&c);
  for (uint32_t i = 0; i <= XENOS_CONTEXT_SLOT_WORDS; i++) xenos_put(cmd, 0);
  CHECK(xenos_submit_batch(&c, &fence) == XENOS_ERROR_OVERFLOW && f.submits == 0);
  cmd = xenos_begin(&c);
  record(cmd);
  xenos_abandon(&c);
  CHECK(xenos_submit_batch(&c, &fence) == XENOS_ERROR_STATE);

  /* A slot is reused only after its fence: with the GPU 3 behind, four slots go out, the fifth waits. */
  f.lag = 3;
  for (int i = 0; i < 4; i++) {
    CHECK((cmd = xenos_begin(&c)) != 0);
    record(cmd);
    CHECK(xenos_submit_batch(&c, &fence) == XENOS_OK && fence == 11 + (uint32_t)i);
  }
  uint32_t waits = f.waits;
  CHECK((cmd = xenos_begin(&c)) != 0);
  CHECK(f.waits == waits);      /* slot 0's fence (11) has completed: 14 - 3 */
  record(cmd);
  f.lag = 10;
  CHECK(xenos_submit_batch(&c, &fence) == XENOS_OK);
  CHECK((cmd = xenos_begin(&c)) != 0 && f.waits == waits + 1);     /* slot 1 (12) not done: it waited */
  xenos_abandon(&c);
  CHECK(f.completed == 12);

  /* Deferred free: the buffer lives until the last batch has completed. */
  XenosBuffer buffer;
  CHECK(xenos_buffer_create(&c, 65536, &buffer) == XENOS_OK);
  uint32_t liveBefore = f.liveCount;
  f.lag = 100;
  CHECK((cmd = xenos_begin(&c)) != 0);
  record(cmd);
  XenosBuffer held = buffer;
  CHECK(xenos_buffer_release(&c, &buffer) == XENOS_ERROR_STATE);   /* while recording */
  CHECK(xenos_submit_batch(&c, &fence) == XENOS_OK);
  CHECK(xenos_buffer_release(&c, &buffer) == XENOS_OK && buffer.handle == 0 && f.liveCount == liveBefore);
  CHECK(xenos_buffer_release(&c, &held) == XENOS_ERROR_STATE);     /* released twice */
  CHECK(xenos_context_collect(&c) == 1 && f.liveCount == liveBefore && f.freedWhileBusy == 0);
  CHECK(xenos_context_finish(&c) == XENOS_OK && xenos_context_collect(&c) == 0 && f.liveCount == liveBefore - 1);
  CHECK(f.freedWhileBusy == 0);
  /* A free the driver refuses is tried again. */
  CHECK(xenos_buffer_create(&c, 4096, &buffer) == XENOS_OK);
  f.failFree = 1;
  CHECK(xenos_buffer_release(&c, &buffer) == XENOS_OK && xenos_context_collect(&c) == 1);
  f.failFree = 0;
  CHECK(xenos_context_collect(&c) == 0);

  /* Refusal: reported with its reason, nothing submitted, the context goes on. */
  f.refuse = 1;
  cmd = xenos_begin(&c);
  record(cmd);
  CHECK(xenos_submit_batch(&c, &fence) == XENOS_ERROR_REFUSED && c.refusal.reason == kXenosCheckOpcode &&
        c.refusal.detail == 0x99);
  f.refuse = 0;
  f.lag = 0;
  cmd = xenos_begin(&c);
  record(cmd);
  CHECK(xenos_submit_batch(&c, &fence) == XENOS_OK && c.refusal.reason == 0);

  /* Pre-check: XenosGPU's own check refuses locally, before the driver sees it. */
  xenos_context_precheck(&c, 1920, 1080);
  uint32_t submits = f.submits;
  cmd = xenos_begin(&c);
  xenos_type3(cmd, XENOS_OP_MEM_WRITE, 2);
  xenos_put(cmd, 0);
  xenos_put(cmd, 0);
  CHECK(xenos_submit_batch(&c, &fence) == XENOS_ERROR_REFUSED && c.refusal.reason == kXenosCheckOpcode &&
        f.submits == submits);
  /* A real test's batch passes, with the buffer known to the context, and is refused without it. */
  XenosBuffer memory;
  CHECK(xenos_buffer_create(&c, XENOS_TEST_MEMORY, &memory) == XENOS_OK);
  XenosTestMemory m = { memory.gpu, memory.cpu };
  cmd = xenos_begin(&c);
  CHECK(xenos_tests[2].build(&m, 1, cmd) != 0);
  CHECK(xenos_submit_batch(&c, &fence) == XENOS_OK);
  m.gpu += 0x01000000;
  cmd = xenos_begin(&c);
  xenos_tests[2].build(&m, 1, cmd);
  CHECK(xenos_submit_batch(&c, &fence) == XENOS_ERROR_REFUSED && c.refusal.reason != 0);
  xenos_context_precheck(&c, 0, 0);

  /* Timeout, then lost: begin refuses once lost. */
  f.stuck = 1;
  cmd = xenos_begin(&c);
  record(cmd);
  CHECK(xenos_submit_batch(&c, &fence) == XENOS_OK);
  CHECK(xenos_context_wait(&c, fence, 10) == XENOS_ERROR_TIMEOUT && !c.lost);
  f.lost = 1;
  CHECK(xenos_context_wait(&c, fence, 10) == XENOS_ERROR_LOST && c.lost);
  CHECK(xenos_begin(&c) == 0 && c.lastError == XENOS_ERROR_LOST);
  f.lost = f.stuck = 0;
  f.completed = f.fence;
  CHECK(xenos_context_destroy(&c) == XENOS_OK && f.liveCount == 0 && f.badFrees == 0);

  /* Out of memory: nothing leaks, the context stays usable. */
  fakeBackend(&f, &backend, 0);
  f.full = 1;
  CHECK(xenos_context_init(&c, &backend) == XENOS_ERROR_MEMORY);
  CHECK(xenos_context_destroy(&c) == XENOS_OK && f.badFrees == 0);
  f.full = 0;
  CHECK(xenos_context_init(&c, &backend) == XENOS_OK);
  static XenosBuffer many[XENOS_CONTEXT_BUFFERS + 1];
  unsigned made = 0;
  while (made <= XENOS_CONTEXT_BUFFERS && xenos_buffer_create(&c, 4096, &many[made]) == XENOS_OK) made++;
  CHECK(made == XENOS_CONTEXT_BUFFERS && c.lastError == XENOS_ERROR_MEMORY);
  for (unsigned i = 0; i < made; i++) CHECK(xenos_buffer_release(&c, &many[i]) == XENOS_OK);
  CHECK(xenos_context_collect(&c) == 0 && f.liveCount == 1);
  CHECK(xenos_context_destroy(&c) == XENOS_OK && f.liveCount == 0);

  /* The pending table fills: release waits for the GPU and goes on. */
  fakeBackend(&f, &backend, 0);
  CHECK(xenos_context_init(&c, &backend) == XENOS_OK);
  f.lag = 1000;
  cmd = xenos_begin(&c);
  record(cmd);
  CHECK(xenos_submit_batch(&c, &fence) == XENOS_OK);
  for (unsigned i = 0; i < XENOS_CONTEXT_PENDING + 5; i++) {
    CHECK(xenos_buffer_create(&c, 4096, &buffer) == XENOS_OK && xenos_buffer_release(&c, &buffer) == XENOS_OK);
  }
  CHECK(f.freedWhileBusy == 0);
  CHECK(xenos_context_destroy(&c) == XENOS_OK && f.liveCount == 0);

  /* Fence counter around its wrap, and random traffic. */
  for (uint32_t start = 0; start < 3; start++) {
    fakeBackend(&f, &backend, start == 0 ? 0xFFFFFFF0u : start == 1 ? 0x7FFFFFF0u : 5);
    CHECK(xenos_context_init(&c, &backend) == XENOS_OK);
    f.context = &c;
    srand(3 + start);
    XenosBuffer own[20];
    unsigned n = 0;
    for (int step = 0; step < 20000; step++) {
      f.lag = rand() % 6;
      int what = rand() % 4;
      if (what == 0 && n < 20) {
        CHECK(xenos_buffer_create(&c, 4096 * (1 + rand() % 8), &own[n]) == XENOS_OK);
        n++;
      } else if (what == 1 && n > 0) {
        unsigned k = rand() % n;
        CHECK(xenos_buffer_release(&c, &own[k]) == XENOS_OK);
        own[k] = own[--n];
      } else {
        cmd = xenos_begin(&c);
        CHECK(cmd != 0);
        if (cmd == 0) break;
        record(cmd);
        CHECK(xenos_submit_batch(&c, &fence) == XENOS_OK);
      }
    }
    CHECK(f.freedWhileBusy == 0 && f.badFrees == 0);
    CHECK(xenos_context_destroy(&c) == XENOS_OK && f.liveCount == 0);
  }
}

int main(void) {
  testState();
  testEdram();
  testShaders();
  testContext();
  CHECK(strcmp(xenos_result_name(XENOS_ERROR_LOST), "GPU lost") == 0);
  printf("test-libxenos: %s (%u checks, %u failures)\n", gFailures ? "FAIL" : "PASS", gChecks, gFailures);
  return gFailures != 0;
}
