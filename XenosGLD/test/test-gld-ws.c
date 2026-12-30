/*
 * test-gld-ws: the WindowServer build of the display glue (xenos_gld_display.c with XENOS_GLD_WINDOWSERVER, included) with
 * stand-ins (GPU plan step 4.3, g3-0). Runs on the G5. The guard: a start of the limits file is used before anything is taken,
 * none is taken without one; only the compositor takes; the picture begins as the screen.
 */
#include <stdio.h>
#include <unistd.h>
/* one file a process: two builds at once on the G5 failed on a shared one (2026-12-30, r57a's first check) */
static const char *limitFile(void) {
  static char path[64];
  if (!path[0]) snprintf(path, sizeof path, "/tmp/xenos-gld-ws-test-limit.%d", (int)getpid());
  return path;
}
#define XENOS_GLD_LIMIT_FILE limitFile()
#include "../src/xenos_gld_display.c"
#include "../src/xenos_gld_state.c"

int xenos_gpu_exec(const XenosDisplayLayer *l, uint32_t n, const uint32_t *b, uint32_t w, uint32_t h, uint32_t *o) { (void)l; (void)n; memcpy(o, b, w * h * 4); return XD_GPU_OK; }
void xenos_gpu_exec_end(void) {}
/* B-03: the screen surface is not there in this test (direct mode is tested in test-display and test-gpu-exec). */
int xenos_gpu_exec_screen_attach(void) { return XD_GPU_REFUSED; }
int xenos_gpu_exec_screen_compose_clipped(const XenosDisplayLayer *l, uint32_t n, int32_t x, int32_t y, const XenosRect *c, uint32_t k, uint32_t *f) {
  (void)l; (void)n; (void)x; (void)y; (void)c; (void)k; *f = 0; return XD_GPU_REFUSED;
}
int xenos_gpu_exec_screen_present(uint32_t fence) { (void)fence; return XD_GPU_REFUSED; }
void xenos_gpu_exec_screen_detach(void) {}
XenosPaceReport xenos_gpu_exec_pace;                     /* B-09: never waited here */
void xenos_gpu_exec_screen_pace(int on) { (void)on; }
void xenos_gpu_exec_screen_lazy(int on) { (void)on; }                                         /* b06 */
void xenos_gpu_exec_screen_private(int on) { (void)on; }                                      /* b14 */
int xenos_gpu_exec_screen_stale(void) { return XD_GPU_REFUSED; }
int xenos_gpu_exec_screen_lift(uint32_t top, uint32_t bottom) { (void)top; (void)bottom; return XD_GPU_REFUSED; }
int xenos_gpu_exec_screen_read_rect(const XenosRect *rect, uint32_t *out) { (void)rect; (void)out; return XD_GPU_REFUSED; }
int xenos_gpu_exec_screen_pointer_rect(XenosRect *r) { r->x = r->y = r->w = r->h = 0; return XD_GPU_REFUSED; }
static XenosPointerCounts stubPointerCounts;
/* b07-4b's band check: a stand-in snapshot of the surface model, with a pixel off in the first snapshot only (transient), a
   framebuffer pixel changed during the snapshot (move), or a failure */
static uint32_t *checkTestFb, *checkTestSurface;
static int checkTestTransient = -1, checkTestMove = -1, checkTestFail, checkTestCalls;
static int checkTestSnapshot(const XenosRect *r, uint32_t *out) {
  int32_t x, y;
  if (checkTestFail) return XD_GPU_REFUSED;
  for (y = 0; y < r->h; y++)
    for (x = 0; x < r->w; x++) {
      const int i = (r->y + y) * 64 + r->x + x;
      out[y * r->w + x] = checkTestSurface[i] ^ (i == checkTestTransient && checkTestCalls == 0 ? 0xff : 0);
      if (i == checkTestMove) { checkTestFb[i] ^= 0x4040; checkTestSurface[i] = checkTestFb[i]; }
    }
  if (checkTestTransient >= 0 && r->y <= checkTestTransient / 64 && checkTestTransient / 64 < r->y + r->h) checkTestCalls++;
  return XD_GPU_OK;
}
static void checkTestPause(void) {}   /* b07's pointer hold: never held here */
int xenos_gpu_exec_pointer_hold(const XenosRect *area, int *taken) { (void)area; *taken = 0; stubPointerCounts.refused++; return XD_GPU_REFUSED; }
void xenos_gpu_exec_pointer_release(void) { stubPointerCounts.releaseFailed++; }
const XenosPointerCounts *xenos_gpu_exec_pointer_counts(void) { return &stubPointerCounts; }
void xenos_gpu_exec_screen_cache(int on, uint32_t budget) { (void)on; (void)budget; }
const XtcCounts *xenos_gpu_exec_cache_counts(void) { return NULL; }
void xenos_gpu_exec_texlog(int on) { (void)on; }
const XenosTexLogCounts *xenos_gpu_exec_texlog_counts(void) { return NULL; }
void xenos_gpu_exec_stagetime(int on) { (void)on; }
void xenos_gpu_exec_reuse(int on) { (void)on; }
int xtc_copy_doubles;                    /* route 2's switch (xenos_texture_cache.c is not linked here) */
int xenos_gpu_exec_screen_read_back(uint32_t *out) { (void)out; return 1; }
double xenos_gpu_exec_seconds[3];
int xenos_gpu_exec_cached;
static int compositor;
int xenos_gld_is_compositor(void) { return compositor; }

static unsigned checks, failures, calls;
static void expect(int ok, const char *what, long a, long b) {
  checks++;
  if (!ok && failures++ < 20) printf("FAIL: %s (%ld, %ld)\n", what, a, b);
}
static uint32_t stock(uint32_t plugin, uint32_t type, uint32_t p, uint32_t d, uint32_t e, uint32_t f, uint32_t g, uint32_t h) {
  (void)plugin; (void)p; (void)d; (void)e; (void)f; (void)g; (void)h;
  calls++;
  return type == 0x35 ? 2 : 0x2715;
}
static XenosShape fakeShape;
static int fakeQuery(void *c, uint32_t id, XenosShape *s) { (void)c; if (id != 1) return 0; *s = fakeShape; return 1; }
static uint32_t memory[1024 + 64 * 64 + 1024];          /* the screen with other memory before and after it */
static uint32_t *const pixels = memory + 1024;
static XenosScreen fakeScreen = {memory + 1024, 64 * 4, 64, 64, NULL};
static const XenosScreen *fakeScreenHook(void *c) { (void)c; return &fakeScreen; }
static void put(const char *text) { FILE *f = fopen(XENOS_GLD_LIMIT_FILE, "w"); if (text) fputs(text, f); fclose(f); }
static void contents(char *out) { FILE *f = fopen(XENOS_GLD_LIMIT_FILE, "r"); size_t n = f ? fread(out, 1, 99, f) : 0; out[n] = 0; if (f) fclose(f); }
static void fresh(void) {
  ready = 0; limitsTaken = 0; owner = 0;
  memset(&display, 0, sizeof display);
}

static void testShow(const char *logPath) {
  static const uint32_t parameters[3] = {0, 0, 1};
  XenosGLDVertex quad[4];
  XenosGLDState state;
  uint32_t *const pixel = &pixels[20 * 64 + 10];
  char line[256];
  FILE *log;
  unsigned i, shownByGPU = 0, shownByCPU = 0, compared = 0;
  fresh();
  displayLog = -1; logged = 0;
  put("show 2147483647 4400 1\n");
  expect(xenos_gld_display_arm() && prepare() == 1 && display.mode == XD_SHOW &&
         display.limitUpdates == XD_UNLIMITED_UPDATES && display.limitPixels == 4400, "armed in unlimited show mode", display.mode, 0);
  /* C3: the filter shader only in the build made for c3d (GLDriverXenos-alonewsfilter) */
#if defined(XENOS_GLD_GPU_ALONE) && defined(XENOS_GLD_SHADER_FILTER_ON)
  expect(xenos_2d_shader_filter == 1 && xenos_compose_shader_filter == 1, "c3d: the filter switched on", xenos_2d_shader_filter, xenos_compose_shader_filter);
#elif defined(XENOS_GLD_GPU_ALONE)
  expect(xenos_2d_shader_filter == 0 && xenos_compose_shader_filter == 0, "the filter left off", xenos_2d_shader_filter, xenos_compose_shader_filter);
#else
  expect(xenos_compose_shader_filter == 0, "the filter left off", xenos_compose_shader_filter, 0);
#endif
  display.deferCpu = 0;                  /* this test is about the eager CPU path (pictures set by hand); the lazy one is tested in main */
  display.hooks.query = fakeQuery;
  display.hooks.screen = fakeScreenHook;
  fakeShape.bounds = (XenosRect){10, 20, 1, 1};
  fakeShape.rect[0] = fakeShape.bounds;
  memset(quad, 0, sizeof quad);
  memset(&state, 0, sizeof state);
  state.shade = 0x1d01;
  state.polygonFront = state.polygonBack = 0x1b02;
  state.colorMask = 15;
  quad[1].x = quad[2].x = quad[2].y = quad[3].y = 1;
  for (i = 0; i < 4; i++) quad[i].w = quad[i].color[1] = quad[i].color[3] = 1;

  display.done = XD_UNLIMITED_UPDATES;
  fakeShape.bounds.w = 65;
  fakeShape.bounds.h = 68;
  expect(xenos_display_attach(&display, 1) == XD_PIXELS, "unlimited show mode still has a pixel cap", 0, 0);
  fakeShape.bounds.w = 1;
  fakeShape.bounds.h = 1;

  /* The GPU stand-in returns the screen's original alpha byte. The CPU picture has the same RGB. */
  *pixel = 0x3000ff00u;
  expect(xenos_gld_display_attach(stock, 7, parameters, 0) == 2, "taken for GPU presentation", 0, 0);
  xenos_display_draw(&display, XC_SLOT_QUADS, quad, 4, &state, NULL);
  display.picture[0] = 0xff00ff00u;
  shown();
  expect(*pixel == 0x3000ff00u, "GPU picture is presented", *pixel, 0);

  expect(xenos_gld_display_attach(stock, 7, parameters, 0) == 2, "taken for CPU fallback in show mode", 0, 0);
  xenos_display_refuse(&display, 0);
  display.picture[0] = 0xff0000ffu;
  shown();
  expect(*pixel == 0xff0000ffu, "CPU picture is presented for an unsupported draw", *pixel, 0);

  log = fopen(logPath, "r");
  while (log && fgets(line, sizeof line, log)) {
    shownByGPU += !strcmp(line, "display: update 1: GPU shown (ok)\n");
    shownByCPU += !strcmp(line, "display: update 2: software shown (not understood: dispatch slot)\n");
    compared += !strcmp(line, "display: comparison 1: 1 pixels, 0 wrong, 0 outside\n");
  }
  if (log) fclose(log);
  expect(shownByGPU == 1 && shownByCPU == 1, "presentation paths logged", shownByGPU, shownByCPU);
  expect(compared == 1, "GPU comparison logged in show mode", compared, 1);
  xenos_display_end(&display);
}

int main(void) {
  static const uint32_t parameters[3] = {0, 0, 1};
  char text[100], logPath[64], comparison[100];
  unsigned i;
  {
    static const uint8_t alpha[] = {7, 7, 7, 7, 7, 0, 1, 7};
    static const uint32_t argb[] = {0x00102030u, 0x80405060u};
    XenosComposeLayer layer;
    uint32_t row[2];
    memset(&layer, 0, sizeof layer);
    layer.right = 2;
    layer.srcX = layer.srcY = 1;
    layer.texture.row = 4;
    layer.texture.picture = (uint32_t)(uintptr_t)alpha;
    layer.source = XC_SOURCE_ALPHA;
    xenos_compose_copy_row(&layer, 0, row);
    expect(row[0] == 0 && row[1] == 0x01000000u, "GPU shadow staging keeps alpha 0 and 1 across a padded row", row[0], row[1]);
    layer.srcX = layer.srcY = 0;
    layer.texture.row = 2;
    layer.texture.picture = (uint32_t)(uintptr_t)argb;
    layer.source = XC_SOURCE_OPAQUE;
    xenos_compose_copy_row(&layer, 0, row);
    expect(row[0] == 0xff102030u && row[1] == 0xff405060u, "GPU opaque staging keeps RGB and forces alpha 1", row[0], row[1]);
  }
  snprintf(logPath, sizeof logPath, "/var/tmp/xenos-display.%d.log", (int)getpid());
  unlink(XENOS_GLD_LIMIT_FILE);
  for (i = 0; i < sizeof memory / 4; i++) memory[i] = 0xeeeeeeeeu;
  for (i = 0; i < 64 * 64; i++) pixels[i] = 0x11000000u + i;
  /* no file: not armed, nothing taken, nothing written */
  fresh();
  compositor = 1;
  expect(xenos_gld_display_arm() == 0, "armed without a file", 0, 0);
  expect(xenos_gld_display_attach(stock, 7, parameters, 0) == 0x2715, "taken without a file", 0, 0);
  expect(access(XENOS_GLD_LIMIT_FILE, F_OK) != 0, "a file was made", 0, 0);
  /* no start left */
  fresh();
  put("check 5 5000 0\n");
  expect(xenos_gld_display_arm() == 0 && xenos_gld_display_attach(stock, 7, parameters, 0) == 0x2715, "armed with no start", 0, 0);
  contents(text);
  expect(!strcmp(text, "check 5 5000 0\n"), "the file changed", 0, 0);
  /* a start: used once, at the first arm */
  fresh();
  put("check 5 5000 2\n");
  expect(xenos_gld_display_arm() == 1, "not armed with a start", 0, 0);
  contents(text);
  expect(!strcmp(text, "check 5 5000 1\n"), "the start was not used", 0, 0);
  expect(xenos_gld_display_arm() == 1, "a second arm of the same process", 0, 0);
  contents(text);
  expect(!strcmp(text, "check 5 5000 1\n"), "a second arm used a start", 0, 0);
  /* not the compositor: nothing taken although armed */
  compositor = 0;
  expect(xenos_gld_display_attach(stock, 7, parameters, 0) == 0x2715 && ready == 2, "taken by another program", ready, 0);
  /* the compositor: taken, with the screen's pixels in the picture */
  ready = 0;
  compositor = 1;
  calls = 0;
  fakeShape.bounds.x = 10; fakeShape.bounds.y = 20; fakeShape.bounds.w = 8; fakeShape.bounds.h = 4; fakeShape.count = 1; fakeShape.rect[0] = fakeShape.bounds; fakeShape.sequence = 3;
  expect(prepare() == 1 && display.mode == XD_CHECK && display.limitUpdates == 5 && display.limitPixels == 5000 && display.fromScreen == 1, "the limits", display.mode, display.limitUpdates);
  display.hooks.query = fakeQuery;
  display.hooks.screen = fakeScreenHook;
  expect(xenos_gld_display_attach(stock, 7, parameters, 0) == 2 && owner == 7, "taken", (long)owner, 0);
  {
    unsigned x, y, wrong = 0;
    for (y = 0; y < 4; y++) for (x = 0; x < 8; x++) wrong += display.picture[y * 8 + x] != pixels[(20 + y) * 64 + 10 + x];
    expect(wrong == 0, "the picture begins as the screen", wrong, 0);
  }
  fakeShape.bounds.x = -3; fakeShape.bounds.y = 62; fakeShape.bounds.w = 6; fakeShape.bounds.h = 5; fakeShape.rect[0] = fakeShape.bounds;
  expect(xenos_gld_display_attach(stock, 7, parameters, 0) == 2, "taken at the edge", 0, 0);
  {
    unsigned x, y, wrong = 0;
    for (y = 0; y < 5; y++) for (x = 0; x < 6; x++) {
      const int sx = -3 + (int)x, sy = 62 + (int)y;
      const uint32_t want = sx >= 0 && sy < 64 ? pixels[sy * 64 + sx] : 0;
      wrong += display.picture[y * 6 + x] != want;
    }
    expect(wrong == 0, "the picture at the edge: the screen where there is one, black elsewhere", wrong, 0);
  }
  fakeShape.bounds.x = 60; fakeShape.bounds.y = -2; fakeShape.bounds.w = 7; fakeShape.bounds.h = 5; fakeShape.rect[0] = fakeShape.bounds;
  expect(xenos_gld_display_attach(stock, 7, parameters, 0) == 2, "taken at the other edge", 0, 0);
  {
    unsigned x, y, wrong = 0;
    for (y = 0; y < 5; y++) for (x = 0; x < 7; x++) {
      const int sx = 60 + (int)x, sy = -2 + (int)y;
      const uint32_t want = sx < 64 && sy >= 0 ? pixels[sy * 64 + sx] : 0;
      wrong += display.picture[y * 7 + x] != want;
    }
    expect(wrong == 0, "the picture at the right and top edges", wrong, 0);
  }
  /* The GPU stand-in returns the original picture. One changed opaque pixel must be logged at flush time. */
  {
    XenosGLDVertex quad[4];
    XenosGLDState state;
    memset(quad, 0, sizeof quad);
    memset(&state, 0, sizeof state);
    state.shade = 0x1d01;
    state.polygonFront = state.polygonBack = 0x1b02;
    state.colorMask = 15;
    quad[1].x = quad[2].x = 8;
    quad[2].y = quad[3].y = 4;
    for (i = 0; i < 4; i++) quad[i].w = quad[i].color[3] = 1;
    fakeShape.bounds = (XenosRect){10, 20, 8, 4};
    fakeShape.rect[0] = fakeShape.bounds;
    expect(xenos_gld_display_attach(stock, 7, parameters, 0) == 2, "taken for comparison", 0, 0);
    xenos_display_draw(&display, XC_SLOT_QUADS, quad, 4, &state, NULL);
    display.picture[0] ^= 1;
    shown();
    snprintf(comparison, sizeof comparison, "display: comparison %u: 32 pixels, 1 wrong, 0 outside\n", (unsigned)display.counts.taken);
  }
#ifdef XENOS_GLD_GPU_ALONE
  /* GPU alone (step 4.3, G3): a drawing the CPU path can draw is drawn; one it cannot (a fragment program) gives the update
     up, it shows nothing, and every later attach is refused. GLEngine's state and vertices made by hand, big endian. */
  {
    static uint8_t state[0x8000], plugin[0x40], vertex[4 * XGS_VERTEX_BYTES], texture[0xec];
    static const uint32_t rgbPixel = 0x00402010u;
    static const uint8_t alphaPixels[] = {0xf0, 0x80};
    static uint32_t pointers[4];                            /* slot 18 (XC_SLOT_POINTERS) takes the vertices' addresses */
    static const float corner[4][2] = {{0, 0}, {8, 0}, {8, 4}, {0, 4}};
    uint32_t place = (uint32_t)(uintptr_t)plugin, unchanged = 0;
    unsigned k, c;
    #define BE32(p, v) do { uint32_t w_ = (v); (p)[0] = (uint8_t)(w_ >> 24); (p)[1] = (uint8_t)(w_ >> 16); (p)[2] = (uint8_t)(w_ >> 8); (p)[3] = (uint8_t)w_; } while (0)
    #define BEF(p, f) do { float f_ = (f); uint32_t bits_; memcpy(&bits_, &f_, 4); BE32(p, bits_); } while (0)
    BE32(plugin + kFloatState, (uint32_t)(uintptr_t)state);
    state[XGS_S_POLYGON_FRONT] = 0x1b; state[XGS_S_POLYGON_FRONT + 1] = 0x02;
    state[XGS_S_POLYGON_BACK] = 0x1b; state[XGS_S_POLYGON_BACK + 1] = 0x02;
    for (k = 0; k < 4; k++) state[XGS_S_COLOR_MASK + k] = 1;
    for (k = 0; k < 4; k++) {
      BEF(vertex + k * XGS_VERTEX_BYTES + XGS_V_WINDOW, corner[k][0]);
      BEF(vertex + k * XGS_VERTEX_BYTES + XGS_V_WINDOW + 4, corner[k][1]);
      for (c = 0; c < 4; c++) BEF(vertex + k * XGS_VERTEX_BYTES + XGS_V_COLOR + 4 * c, c == 1 ? 1.0f : c == 3 ? 1.0f : 0.0f);   /* opaque green */
    }
    for (k = 0; k < 4; k++) pointers[k] = (uint32_t)(uintptr_t)(vertex + k * XGS_VERTEX_BYTES);
    fakeShape.bounds.x = 10; fakeShape.bounds.y = 20; fakeShape.bounds.w = 8; fakeShape.bounds.h = 4; fakeShape.rect[0] = fakeShape.bounds; fakeShape.sequence = 4;
    expect(xenos_gld_display_attach(stock, place, parameters, 0) == 2 && owner == place, "taken for the CPU path", 0, 0);
    shim18(place, (uint32_t)(uintptr_t)pointers, 4, 0, 0, 0, 0, 0);
    for (k = 0; k < 32; k++) unchanged += display.picture[k] != 0xff00ff00u;
    expect(!display.broken && cpuKinds[XCK_FILL].drawings == 1 && unchanged == 0, "a fill drawn by the CPU path", (long)display.broken, (long)unchanged);
    state[XGC_FRAGMENT_PROGRAM] = XGC_FRAGMENT_PROGRAM_ON;
    shim18(place, (uint32_t)(uintptr_t)pointers, 4, 0, 0, 0, 0, 0);
    expect(display.broken == 1 && cpuKinds[XCK_FILL].drawings == 1, "a drawing with a fragment program not given up", (long)display.broken, 0);
    state[XGC_FRAGMENT_PROGRAM] = 0;
    shim22(place, 0, 0, 0, 0, 0, 0, 0);                     /* the flush: nothing shown, given up */
    expect(display.givenUp == 1 && display.counts.shown[XD_SHOWN_NOTHING] >= 1, "the update after giving up", (long)display.givenUp, 0);
    expect(xenos_gld_display_attach(stock, place, parameters, 0) == 0x2715, "an attach after giving up", 0, 0);
    display.givenUp = 0;                                    /* for what follows */

    /* the lazy CPU path in show mode (after G4g): a fill the GPU part understands is not drawn by the CPU path, and the GPU's
       picture is shown without a comparison */
    {
      const uint32_t fills = cpuKinds[XCK_FILL].drawings;
      display.mode = XD_SHOW;
      display.limitUpdates++;            /* this update is one more than the limits file allows */
      state[XGS_S_SHADE] = 0x1d; state[XGS_S_SHADE + 1] = 0x01;            /* as the eager show-mode test: a fill the GPU part takes */
      for (k = 0; k < 4; k++) BEF(vertex + k * XGS_VERTEX_BYTES + XGS_V_WINDOW + 12, 1.0f);   /* w 1: no perspective */
      expect(display.deferCpu == 1 && display.cpuPaint == timedPaint && display.cpuLimitSeconds == 0.1, "the lazy CPU path and the slow-CPU latch are set up", display.deferCpu, 0);
      expect(xenos_gld_display_attach(stock, place, parameters, 0) == 2 && display.cpuBehind == 1, "taken, lazy", (long)display.cpuBehind, 0);
      shim18(place, (uint32_t)(uintptr_t)pointers, 4, 0, 0, 0, 0, 0);
      expect(cpuKinds[XCK_FILL].drawings == fills && display.counts.cpuDeferred == 1 && !display.broken, "the fill left to the GPU", (long)display.compose.reason, (long)display.counts.cpuDeferred);
      shim22(place, 0, 0, 0, 0, 0, 0, 0);
      expect(display.counts.gpuOnly == 1 && display.counts.shown[XD_SHOWN_GPU] == 1 && display.counts.cpuCatchUps == 0, "shown by the GPU alone", (long)display.counts.gpuOnly, (long)display.counts.shown[XD_SHOWN_GPU]);
      display.mode = XD_CHECK;
      state[XGS_S_SHADE] = state[XGS_S_SHADE + 1] = 0;
    }

    /* B-05: with "pictures", the same fill with a shade the compose step does not take (0) is drawn by the CPU path (after the
       lazy path's catch-up) and taken as a copy of the CPU picture; the GPU shows the update */
    {
      const uint32_t shownGpu = display.counts.shown[XD_SHOWN_GPU], layers = display.counts.pictureLayers, fills = cpuKinds[XCK_FILL].drawings;
      display.mode = XD_SHOW;
      display.limitUpdates++;
      xenos_display_picture_layers = 1;
      expect(xenos_gld_display_attach(stock, place, parameters, 0) == 2 && display.cpuBehind == 1, "B-05: taken, lazy", (long)display.cpuBehind, 0);
      shim18(place, (uint32_t)(uintptr_t)pointers, 4, 0, 0, 0, 0, 0);
      expect(display.counts.pictureLayers == layers + 1 && !display.broken && display.compose.reason == XC_OK && display.pending == 0 &&
             cpuKinds[XCK_FILL].drawings == fills + 1, "B-05: drawn by the CPU path and taken as a picture layer", (long)display.counts.pictureLayers,
             (long)display.compose.reason);
      shim22(place, 0, 0, 0, 0, 0, 0, 0);
      expect(display.counts.shown[XD_SHOWN_GPU] == shownGpu + 1, "B-05: shown by the GPU", (long)display.counts.shown[XD_SHOWN_GPU], (long)shownGpu);
      xenos_display_picture_layers = 0;
      display.mode = XD_CHECK;
    }

    expect(xenos_gld_display_attach(stock, place, parameters, 0) == 2, "taken for RGB8", 0, 0);
    BE32(state + XGS_S_TARGETS, XGS_TARGET_RECTANGLE);
    BE32(state + XGS_S_CONTAINER, (uint32_t)(uintptr_t)texture);
    BE32(state + XGS_S_ENV, (uint32_t)XCD_MODULATE << 16);
    BE32(texture + XGS_T_INTERNAL, 0x80510000u);
    BE32(texture + XGS_T_WIDTH, 0x00010001u);
    BE32(texture + XGS_T_ROW, 0x00010000u);
    BE32(texture + XGS_T_FORMAT, 0x80e18367u);
    BE32(texture + XGS_T_PICTURE, (uint32_t)(uintptr_t)&rgbPixel);
    BE32(texture + XGC_T_WRAP_S, (uint32_t)XCD_CLAMP_TO_EDGE << 16 | XCD_CLAMP_TO_EDGE);
    BE32(texture + XGS_T_MIN, (uint32_t)XCD_NEAREST << 16 | XCD_NEAREST);
    shim18(place, (uint32_t)(uintptr_t)pointers, 4, 0, 0, 0, 0, 0);
    shim22(place, 0, 0, 0, 0, 0, 0, 0);
    expect(!display.givenUp && pixels[20 * 64 + 10] == 0xff002000u, "RGB8 modulated by green and shown", (long)pixels[20 * 64 + 10], 0);

    expect(xenos_gld_display_attach(stock, place, parameters, 0) == 2, "taken for GL_ALPHA", 0, 0);
    BE32(texture + XGS_T_INTERNAL, 0x19060000u);
    BE32(texture + XGS_T_FORMAT, 0x19061401u);
    BE32(texture + XGS_T_PICTURE, (uint32_t)(uintptr_t)(alphaPixels + 1));
    shim18(place, (uint32_t)(uintptr_t)pointers, 4, 0, 0, 0, 0, 0);
    shim22(place, 0, 0, 0, 0, 0, 0, 0);
    expect(!display.givenUp && pixels[20 * 64 + 10] == 0x8000ff00u, "GL_ALPHA preserves green and applies byte alpha", (long)pixels[20 * 64 + 10], 0);
    BE32(state + XGS_S_TARGETS, 0);

    expect(xenos_gld_display_attach(stock, place, parameters, 0) == 2, "taken for texture diagnostics", 0, 0);
    BE32(state + XGS_S_TARGETS + XGS_S_UNIT, XGS_TARGET_RECTANGLE);
    BE32(state + XGS_S_CONTAINER + XGS_S_CONTAINER_STEP, (uint32_t)(uintptr_t)texture);
    BE32(state + XGS_S_TARGETS + 2 * XGS_S_UNIT, 2);
    BE32(state + XGS_S_CONTAINER + 2 * XGS_S_CONTAINER_STEP, 1);          /* non-rectangle container must not be read */
    BE32(texture + XGS_T_NAME, 42);
    BE32(texture + XGS_T_INTERNAL, 0x19080000);
    BE32(texture + XGS_T_WIDTH, 256u << 16 | 60u);
    BE32(texture + XGS_T_ROW, 1920u << 16);
    BE32(texture + XGS_T_FORMAT, 0x80e18367);
    BE32(texture + XGS_T_PICTURE, 1);                                  /* diagnostics report presence, never read pixels */
    shim18(place, (uint32_t)(uintptr_t)pointers, 4, 0, 0, 0, 0, 0);
    BE32(state + XGS_S_TARGETS + 2 * XGS_S_UNIT, 0);
    BE32(texture + XGS_T_INTERNAL, 0x80580000);
    BE32(texture + XGS_T_PICTURE, 0);
    shim18(place, (uint32_t)(uintptr_t)pointers, 4, 0, 0, 0, 0, 0);
    BE32(state + XGS_S_CONTAINER + XGS_S_CONTAINER_STEP, 0);
    shim18(place, (uint32_t)(uintptr_t)pointers, 4, 0, 0, 0, 0, 0);
    #undef BE32
    #undef BEF
  }
#endif
  /* the log: bounded, and the lines are there */
  {
    FILE *f = fopen(logPath, "r");
    char line[700];
    int limitsLine = 0, attachLine = 0, comparisonLine = 0;
#ifdef XENOS_GLD_GPU_ALONE
    static const char *const textures[] = {
      "(GLEngine state), unit 1: target 0x4, container present, name 42, internal 0x1908, format 0x80e1, type 0x8367, 256x60, row 1920 pixels, picture present",
      "(GLEngine state), unit 2: target 0x2, container present",
      "(rasterizer validation), unit 1: target 0x4, container present, name 42, internal 0x8058, format 0x80e1, type 0x8367, 256x60, row 1920 pixels, picture missing",
      "(GLEngine state), unit 1: target 0x4, container missing"
    };
    unsigned textureLines[sizeof textures / sizeof textures[0]] = {0};
#endif
    while (f && fgets(line, sizeof line, f)) {
      limitsLine += strstr(line, "display: limits: ok, mode 1, 5 updates, 5000 pixels, 2 starts were left") != NULL;
      attachLine += strstr(line, "display: attach (0, 0, 1)") != NULL;
      comparisonLine += !strcmp(line, comparison);
#ifdef XENOS_GLD_GPU_ALONE
      if (strstr(line, "display: CPU texture rejection "))
        for (i = 0; i < sizeof textures / sizeof textures[0]; i++) textureLines[i] += strstr(line, textures[i]) != NULL;
#endif
    }
    if (f) fclose(f);
    expect(limitsLine == 1 && attachLine >= 2, "the log", limitsLine, attachLine);
    expect(comparisonLine == 1, "comparison logged at flush", comparisonLine, 1);
#ifdef XENOS_GLD_GPU_ALONE
    for (i = 0; i < sizeof textures / sizeof textures[0]; i++) expect(textureLines[i] == 1, "texture rejection logged", textureLines[i], i);
#endif
    {
      /* b07-4b: the direct check in bands; each band from one moment, moving pixels not judged, a band over 2 measured again */
      static uint32_t fbModel[64 * 64], surfaceModel[64 * 64], bufs[3 * 64 * 16];
      XenosCheckCounts k;
      uint32_t i;
      for (i = 0; i < 64 * 64; i++) fbModel[i] = surfaceModel[i] = 0xff000000u | (i * 2654435761u >> 8);
      checkTestFb = fbModel; checkTestSurface = surfaceModel; checkTestCalls = 0; checkTestTransient = checkTestMove = -1;
      expect(checkBands(fbModel, 64, 64, 64, 16, checkTestSnapshot, checkTestPause, bufs, &k) == XD_GPU_OK && k.bands == 4 && k.over0 == 0 &&
             k.moving == 0 && k.rereads == 0, "direct check bands: equal", (long)k.over0, (long)k.bands);
      surfaceModel[20 * 64 + 30] ^= 0x80;                                   /* a real difference: stays, judged */
      surfaceModel[21 * 64 + 31] ^= 0x01;                                   /* 1 off: counted, not over 2 */
      expect(checkBands(fbModel, 64, 64, 64, 16, checkTestSnapshot, checkTestPause, bufs, &k) == XD_GPU_OK && k.over0 == 2 && k.over2 == 1 &&
             k.worst == 0x80 && k.left2 == 30 && k.top2 == 20 && k.right2 == 31 && k.bottom2 == 21 && k.rereads == 2,
             "direct check bands: a real difference judged, in its own box, after two more tries", (long)k.over2, (long)k.rereads);
      surfaceModel[20 * 64 + 30] ^= 0x80; surfaceModel[21 * 64 + 31] ^= 0x01;
      checkTestTransient = 40 * 64 + 5;                                     /* off in the first snapshot only (the re-present lagging) */
      expect(checkBands(fbModel, 64, 64, 64, 16, checkTestSnapshot, checkTestPause, bufs, &k) == XD_GPU_OK && k.over0 == 0 && k.rereads == 1,
             "direct check bands: a lagging copy measured again and equal", (long)k.over0, (long)k.rereads);
      checkTestTransient = -1; checkTestMove = 50 * 64 + 7;                 /* the desktop changes it while the snapshot is taken */
      expect(checkBands(fbModel, 64, 64, 64, 16, checkTestSnapshot, checkTestPause, bufs, &k) == XD_GPU_OK && k.over0 == 0 && k.moving == 1,
             "direct check bands: a moving pixel not judged, counted", (long)k.over0, (long)k.moving);
      checkTestMove = -1;
      checkTestFail = 1;
      expect(checkBands(fbModel, 64, 64, 64, 16, checkTestSnapshot, checkTestPause, bufs, &k) == XD_GPU_REFUSED, "direct check bands: a failed read", 0, 0);
      checkTestFail = 0;
    }
    {
      /* B-03's next form: the lazy direct and pointer-hold counts at each give-up of the surface, once per change (report() is
         not reached when the GUI stop takes WindowServer away, as b03-6 showed for the cache's counts) */
      const XenosDisplayCounts countsThen = display.counts;
      const XenosPointerCounts pointerThen = stubPointerCounts;
      const int lazyThen = display.directLazy;
      int lazy3 = 0, lazy4 = 0, holds = 0, given = 0;
      display.directLazy = 1;
      display.counts.directGpuOnly = 40; display.counts.writeBacks = 3;
      stubPointerCounts.holds = 5; stubPointerCounts.taken = 4;
      directAttached = 1; expect(directHook(NULL, XD_DIRECT_DETACH, NULL, 0, &display.shape) == XD_GPU_OK, "a give-up", 0, 0);
      directAttached = 1; (void)directHook(NULL, XD_DIRECT_DETACH, NULL, 0, &display.shape);       /* nothing changed: no lines */
      display.counts.writeBacks = 4;
      directAttached = 1; (void)directHook(NULL, XD_DIRECT_DETACH, NULL, 0, &display.shape);
      f = fopen(logPath, "r");
      while (f && fgets(line, sizeof line, f)) {
        lazy3 += !strcmp(line, "display: lazy direct at a give-up: 40 updates without a CPU picture, stale refused 0, later 0; 0 surface reads (0 failed), 3 write-backs (0 failed); 0 asked early\n");
        lazy4 += !strcmp(line, "display: lazy direct at a give-up: 40 updates without a CPU picture, stale refused 0, later 0; 0 surface reads (0 failed), 4 write-backs (0 failed); 0 asked early\n");
        holds += !strncmp(line, "display: pointer holds (b07) at a give-up: 5 holds, 4 taken,", 60);
        given += !strcmp(line, "display: direct: screen surface given up\n");
      }
      if (f) fclose(f);
      expect(given == 3 && lazy3 == 1 && lazy4 == 1, "the lazy direct counts at each give-up, once per change", lazy3, lazy4);
      expect(holds == 1, "the pointer holds at a give-up, once per change", holds, given);
      display.counts = countsThen; stubPointerCounts = pointerThen; display.directLazy = lazyThen; directAttached = 0;
    }
    {
      /* direct composition has 16 MiB (b07: b06-4's direct log was cut at 2 MiB); check mode keeps 2 MiB */
      const int mode = display.mode;
      display.mode = XD_DIRECT;
      logged = 2u << 20;
      say("direct: past 2 MiB\n");
      display.mode = mode;
    }
    logged = (2u << 20) - 128 - 10;
    say("123456789\n");                                           /* exactly the 10 bytes left before the reserve */
    say("display: this line must not be written\n");             /* over: the mark instead */
    say("x");
    say("display: nor this one\n");
    f = fopen(logPath, "r");
    {
      int last = 0, more = 0, direct = 0, marks = 0;
      char mark[64];
      snprintf(mark, sizeof mark, "display: log cut at %u bytes\n", (2u << 20) - 128);
      while (f && fgets(line, sizeof line, f)) {
        expect(strstr(line, "must not") == NULL && strstr(line, "nor this") == NULL, "the log is not bounded", 0, 0);
        last += !strcmp(line, "123456789\n"); more += line[0] == 'x'; direct += !strcmp(line, "direct: past 2 MiB\n");
        marks += !strncmp(line, "display: log cut", 16);
        expect(strncmp(line, "display: log cut", 16) || !strcmp(line, mark), "the cut's mark says where", 0, 0);
      }
      expect(direct == 1, "direct mode logs past 2 MiB", direct, 0);
      expect(last == 1 && more == 0 && marks == 1 && logged == (2u << 20), "the log's last bytes", last, marks);
    }
    if (f) fclose(f);
  }
  /* a WindowServer started again (a new process) finds 1, then 0 */
  fresh();
  displayLog = -1; logged = 0;
  expect(xenos_gld_display_arm() == 1, "the last start", 0, 0);
  fresh();
  expect(xenos_gld_display_arm() == 0, "a start after the last", 0, 0);
  contents(text);
  expect(!strcmp(text, "check 5 5000 0\n"), "the file at the end", 0, 0);
  /* a wrong line */
  fresh();
  put("check 5 5000\n");
  expect(xenos_gld_display_arm() == 0, "armed with a wrong line", 0, 0);
  unlink(logPath);
  testShow(logPath);
  unlink(XENOS_GLD_LIMIT_FILE);
  unlink(logPath);
  printf("test-gld-ws: %s (%u checks, %u failures)\n", failures ? "FAIL" : "PASS", checks, failures);
  return failures != 0;
}
