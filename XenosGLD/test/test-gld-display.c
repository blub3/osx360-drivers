/*
 * test-gld-display: the glue of the display build (xenos_gld_display.c, which it includes) with a stand-in for the stock
 * renderer (GPU plan step 4.3, g2c). Runs on the G5 (32 bits). The main question: a surface drawable (0x50) is never given
 * to the stock renderer, whatever happens.
 */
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
static XenosPointerCounts stubPointerCounts;   /* b07's pointer hold: never held here */
int xenos_gpu_exec_pointer_hold(const XenosRect *area, int *taken) { (void)area; *taken = 0; stubPointerCounts.refused++; return XD_GPU_REFUSED; }
void xenos_gpu_exec_pointer_release(void) { stubPointerCounts.releaseFailed++; }
const XenosPointerCounts *xenos_gpu_exec_pointer_counts(void) { return &stubPointerCounts; }
void xenos_gpu_exec_screen_cache(int on, uint32_t budget) { (void)on; (void)budget; }
const XtcCounts *xenos_gpu_exec_cache_counts(void) { return NULL; }
void xenos_gpu_exec_texlog(int on) { (void)on; }
const XenosTexLogCounts *xenos_gpu_exec_texlog_counts(void) { return NULL; }
void xenos_gpu_exec_stagetime(int on) { (void)on; }
void xenos_gpu_exec_reuse(int on) { (void)on; }
void xenos_gpu_exec_part(int on) { (void)on; }
int xenos_gpu_exec_screen_read_back(uint32_t *out) { (void)out; return 1; }
double xenos_gpu_exec_seconds[3];

static unsigned checks, failures, calls, types[16], drawCalls[kSlots];
static uint32_t answer, lastParameters[4];
static void expect(int ok, const char *what, long a, long b) {
  checks++;
  if (!ok && failures++ < 20) printf("FAIL: %s (%ld, %ld)\n", what, a, b);
}

static uint32_t stock(uint32_t plugin, uint32_t type, uint32_t parameters, uint32_t d, uint32_t e, uint32_t f, uint32_t g, uint32_t h) {
  (void)plugin; (void)d; (void)e; (void)f; (void)g; (void)h;
  if (calls < 16) types[calls] = type;
  calls++;
  if (type == 0x35) memcpy(lastParameters, (const void *)(uintptr_t)parameters, 16);
  return type == 0x35 ? answer : 0x2715;
}

static uint32_t slotStock(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f, uint32_t g, uint32_t h) {
  (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h;
  drawCalls[0]++;
  return 77;
}

static XenosShape fakeShape;
static int fakeQuery(void *c, uint32_t id, XenosShape *s) { (void)c; if (id != 1) return 0; *s = fakeShape; return 1; }
static uint32_t pixels[64 * 64];
static XenosScreen fakeScreen = {pixels, 64 * 4, 64, 64, NULL};
static const XenosScreen *fakeScreenHook(void *c) { (void)c; return &fakeScreen; }

int main(void) {
  static const uint32_t parameters[3] = {0, 0, 1};
  uint32_t table[kSlots], table6[kSlots], result;
  unsigned i;
  static const char *modes[] = {NULL, "", "refuse,5,5000", "check,0,5000", "check,5,10", "nonsense", "show,5"};
  for (i = 0; i < 7; i++) {               /* everything that refuses: 0x2715, the stock renderer is told 0x36 at most */
    ready = 0;
    if (modes[i]) setenv("XENOS_DISPLAY", modes[i], 1); else unsetenv("XENOS_DISPLAY");
    memset(&display, 0, sizeof display);
    calls = 0;
    prepare();
    if (ready == 1) { display.hooks.query = fakeQuery; display.hooks.screen = fakeScreenHook; }
    fakeShape.bounds.w = 20; fakeShape.bounds.h = 10; fakeShape.count = 1; fakeShape.rect[0] = fakeShape.bounds; fakeShape.sequence = 1;
    result = xenos_gld_display_attach(stock, 1234, parameters, 0);
    expect(result == 0x2715, "a refusal", i, (long)result);
    { unsigned k; for (k = 0; k < calls && k < 16; k++) expect(types[k] == 0x36, "a refusal told the stock renderer something else", i, (long)types[k]); }
    expect(owner == 0, "nobody owns the drawable", i, 0);
    expect(ready == (i >= 2 && i <= 4 ? 1 : 2), "set up", i, ready);
  }
  ready = 0;
  setenv("XENOS_DISPLAY", "show,50,5000", 1);
  calls = 0;
  expect(xenos_gld_display_attach(stock, 1234, NULL, 0) == 0x2715 && calls == 0, "no parameters", 0, 0);
  ready = 0;
  prepare();
  display.hooks.query = fakeQuery;
  display.hooks.screen = fakeScreenHook;
  for (i = 0; i < 9; i++) {
    answer = i;
    calls = 0;
    result = xenos_gld_display_attach(stock, 1234, parameters, 3);
    expect(result == (i <= 4 ? i : 0x2715u), "the stock answer is passed on", i, (long)result);
    expect(calls == 1 && types[0] == 0x35, "the stock renderer gets the off-screen drawable only", calls, (long)types[0]);
    expect(lastParameters[0] == 20 && lastParameters[1] == 10 && lastParameters[2] == 80 && lastParameters[3] == (uint32_t)(uintptr_t)display.picture, "its parameters", (long)lastParameters[0], (long)lastParameters[1]);
    expect((owner == 1234) == (i <= 4), "the owner", i, (long)owner);
  }
  calls = 0;
  expect(xenos_gld_display_attach(stock, 99, (const uint32_t[]){0, 0, 2}, 0) == 0x2715, "another ID", 0, 0);
  expect(calls == 1 && types[0] == 0x36 && owner == 0, "another ID goes to 0x36", calls, (long)types[0]);
  /* Slots: a context that does not own the drawable is passed through and not collected; ours is flushed after the stock. */
  answer = 2;
  xenos_gld_display_attach(stock, 5, parameters, 0);
  for (i = 0; i < kSlots; i++) table[i] = table6[i] = (uint32_t)(uintptr_t)slotStock;   /* each context has its own */
  xenos_gld_draw_take(5, table);
  xenos_gld_draw_take(6, table6);
  for (i = 0; i < kSlots; i++) expect((table[i] != (uint32_t)(uintptr_t)slotStock) == taken[i], "slots taken", i, 0);
  display.drew = 0;
  expect(((XenosGLDFunction)(uintptr_t)table6[12])(6, 0, 4, 0, 0, 0, 0, 0) == 77 && display.drew == 0, "a drawing of another context", 0, display.drew);
  expect(((XenosGLDFunction)(uintptr_t)table[12])(5, 0, 4, 0, 0, 0, 0, 0) == 77 && display.drew == 1 && display.compose.reason == XC_SLOT, "a drawing of ours", display.drew, display.compose.reason);
  expect(((XenosGLDFunction)(uintptr_t)table6[23])(6, 0, 0, 0, 0, 0, 0, 0) == 77 && display.drew == 1, "a flush of another context", display.drew, 0);
  expect(((XenosGLDFunction)(uintptr_t)table[23])(5, 0, 0, 0, 0, 0, 0, 0) == 77 && display.drew == 0 && display.counts.shown[XD_SHOWN_SOFTWARE] == 1 && display.counts.why[XD_WHY_COMPOSE] == 1, "our flush", display.drew, 0);
  expect(drawCalls[0] == 4, "the stock functions were called", drawCalls[0], 0);
  {                                      /* a whole update through the slots: a fill, then the flush, shown by the GPU */
    static uint32_t context[1024], state[0x2000];
    static uint8_t vertices[4 * 256];
    uint8_t *st = (uint8_t *)state;
    unsigned k;
    context[kFloatState / 4] = (uint32_t)(uintptr_t)state;
    ((uint16_t *)(void *)(st + XGS_S_POLYGON_FRONT))[0] = 0x1b02;
    ((uint16_t *)(void *)(st + XGS_S_POLYGON_BACK))[0] = 0x1b02;
    ((uint16_t *)(void *)(st + XGS_S_SHADE))[0] = 0x1d01;
    memset(st + XGS_S_COLOR_MASK, 1, 4);
    for (k = 0; k < 4; k++) {
      float *f = (float *)(void *)(vertices + k * 256);
      f[0] = k == 1 || k == 2 ? 8.0f : 2.0f; f[1] = k < 2 ? 9.0f : 4.0f; f[3] = 1.0f;
      f[12] = 1.0f; f[13] = 0.0f; f[14] = 0.0f; f[15] = 1.0f;
    }
    for (k = 0; k < kSlots; k++) table[k] = (uint32_t)(uintptr_t)slotStock;
    xenos_gld_display_attach(stock, (uint32_t)(uintptr_t)context, parameters, 0);
    xenos_gld_draw_take((uint32_t)(uintptr_t)context, table);
    ((XenosGLDFunction)(uintptr_t)table[14])((uint32_t)(uintptr_t)context, (uint32_t)(uintptr_t)vertices, 4, 0, 0, 0, 0, 0);
    expect(display.layerCount == 1 && display.compose.reason == XC_OK, "a drawing is collected", display.layerCount, display.compose.reason);
    ((XenosGLDFunction)(uintptr_t)table[23])((uint32_t)(uintptr_t)context, 0, 0, 0, 0, 0, 0, 0);
    expect(display.counts.shown[XD_SHOWN_GPU] == 1 && display.counts.why[XD_WHY_OK] == 1, "the GPU's picture is shown", display.counts.shown[XD_SHOWN_GPU], display.counts.why[XD_WHY_OK]);
    ((XenosGLDFunction)(uintptr_t)table[22])((uint32_t)(uintptr_t)context, 0, 0, 0, 0, 0, 0, 0);
    expect(display.counts.shown[XD_SHOWN_GPU] == 1, "a second flush shows nothing", display.counts.shown[XD_SHOWN_GPU], 0);
    xenos_gld_draw_forget((uint32_t)(uintptr_t)context);
  }
  xenos_gld_draw_forget(5);
  expect(owner == 0 && ready == 1, "a context goes", (long)owner, ready);
  xenos_gld_draw_forget(6);
  expect(ready == 2 && display.map == NULL, "the last context goes", ready, 0);
  expect(xenos_gld_display_attach(stock, 5, parameters, 0) == 0x2715, "afterwards nothing is taken", 0, 0);
  printf("test-gld-display: %s (%u checks, %u failures)\n", failures ? "FAIL" : "PASS", checks, failures);
  return failures != 0;
}
