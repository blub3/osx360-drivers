/*
 * screen-draw.c
 * One update of the screen the whole way (GPU plan step 4.3, g2d): surface, shape, query, drawable, drawing, flush, GPU,
 * screen, compared pixel by pixel, the old picture put back. Needs XenosAccel with its surface, shape and query keys, XenosGPU,
 * and the display build of the GLD (XenosGLD/src/xenos_gld_display.c) through GL_RESOURCES. Draws only inside its own window
 * (a rectangle of at most 128 x 96 pixels), except the "offscreen" run.
 *   screen-draw refuse|check|show UPDATES SEED [FAULT]
 * FAULT: withdrawn, changed (the shape before the flush), offscreen (the shape reaches over the left edge), late, refused (the
 * GPU's answer is pretended), limit (the GLD takes 2 fewer updates than there are).
 * With SCREEN_DRAW_NOKEXT in the environment there is no XenosAccel: the shape goes to the GLD through XENOS_SHAPE.
 * Do not move the mouse or touch the keyboard meanwhile; the screen saver must be off.
 * Exit: 0 everything as expected, 1 not, 2 usage or not possible, 3 not started: no place where its window is all visible.
 */
#include <ApplicationServices/ApplicationServices.h>
#include <Carbon/Carbon.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/graphics/IOAccelSurfaceConnect.h>
#include <OpenGL/CGLCurrent.h>
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern kern_return_t IOAccelFindAccelerator(io_service_t framebuffer, io_service_t *accelerator, UInt32 *index);
extern IOReturn IOAccelCreateSurface(io_service_t accelerator, UInt32 id, UInt32 modes, io_connect_t *surface);
extern IOReturn IOAccelDestroySurface(io_connect_t surface);
extern IOReturn IOAccelSetSurfaceFramebufferShape(io_connect_t surface, void *region, UInt32 options, UInt32 index);

enum { WINW = 240, WINH = 160, MAXW = 128, MAXH = 96, TEXTURES = 3, MENU = 23 };
static const uint8_t *base;
static size_t rowBytes, sw, sh;
static uint32_t random32;
static GLuint texture[2][TEXTURES];
static uint32_t *image[TEXTURES];
static const int sizes[TEXTURES][3] = {{200, 140, 200}, {130, 100, 150}, {64, 64, 64}};
static unsigned failures, refusedByDecision;
typedef struct { uint32_t count; SInt16 x, y, w, h; SInt16 r[4 * 4]; } Region;
static int noKext;
static unsigned sequence;

static uint32_t pick(uint32_t limit) {
  random32 = random32 * 1664525u + 1013904223u;
  return (random32 >> 8) % limit;
}

static void bad(const char *what, long a, long b) {
  failures++;
  if (failures <= 12) printf("FAIL: %s (%ld, %ld)\n", what, a, b);
}

static uint32_t screenAt(size_t x, size_t y) { return ((const volatile uint32_t *)(base + y * rowBytes))[x]; }

static uint32_t *copyScreen(void) {
  uint32_t *to = malloc(sw * sh * 4);
  size_t y, x;
  if (to == NULL) exit(2);
  for (y = 0; y < sh; y++)
    for (x = 0; x < sw; x++) to[y * sw + x] = screenAt(x, y);
  return to;
}

static void fillImage(int i) {
  int k;
  for (k = 0; k < sizes[i][2] * sizes[i][1]; k++) {
    const uint32_t a = pick(3) ? 255 : pick(256);
    image[i][k] = a << 24 | pick(a + 1) << 16 | pick(a + 1) << 8 | pick(a + 1);
  }
}

static CGLContextObj context(void) {
  CGLPixelFormatAttribute list[] = {kCGLPFAOffScreen, kCGLPFAColorSize, 32, kCGLPFAAlphaSize, 8, kCGLPFARendererID, (CGLPixelFormatAttribute)0x20400, 0};
  CGLPixelFormatObj format = NULL;
  CGLContextObj c = NULL;
  long count = 0;
  if (CGLChoosePixelFormat(list, &format, &count) || !format || CGLCreateContext(format, NULL, &c)) return NULL;
  CGLDestroyPixelFormat(format);
  return c;
}

static void setup(CGLContextObj c, int which, uint32_t **imageOf) {
  int i;
  CGLSetCurrentContext(c);
  glDisable(GL_DITHER); glDisable(GL_DEPTH_TEST);
  glGenTextures(TEXTURES, texture[which]);
  for (i = 0; i < TEXTURES; i++) {
    glBindTexture(GL_TEXTURE_RECTANGLE_EXT, texture[which][i]);
    glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, sizes[i][2]);
    glTexImage2D(GL_TEXTURE_RECTANGLE_EXT, 0, GL_RGBA8, sizes[i][0], sizes[i][1], 0, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, imageOf[i]);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
  }
}

typedef struct { int textured, t, x, y, w, h, s, u, blend, src, scissor, sx, sy, sw, sh; unsigned a, r, g, b; } Layer;

static void makeLayer(Layer *l, int w, int h, int first) {
  memset(l, 0, sizeof *l);
  if (first) {                           /* the background, opaque, whole */
    l->w = w; l->h = h; l->a = 255; l->r = pick(256); l->g = pick(256); l->b = pick(256);
    return;
  }
  l->textured = pick(4) != 0;
  l->t = (int)pick(TEXTURES);
  l->w = 1 + (int)pick((uint32_t)w); l->h = 1 + (int)pick((uint32_t)h);
  if (l->textured && l->w > sizes[l->t][0]) l->w = sizes[l->t][0];
  if (l->textured && l->h > sizes[l->t][1]) l->h = sizes[l->t][1];
  l->x = (int)pick((uint32_t)w) - 8; l->y = (int)pick((uint32_t)h) - 8;
  l->s = (int)pick((uint32_t)(sizes[l->t][0] - l->w + 1)); l->u = (int)pick((uint32_t)(sizes[l->t][1] - l->h + 1));
  l->a = pick(2) ? 255 : pick(256);
  l->r = pick(256); l->g = pick(256); l->b = pick(256);
  l->blend = pick(3) != 0;
  if (!l->textured && l->blend) {
    if (pick(2)) l->src = 1; else { l->r = l->r * l->a / 255; l->g = l->g * l->a / 255; l->b = l->b * l->a / 255; }
  }
  l->scissor = pick(3) == 0;
  l->sx = (int)pick((uint32_t)w); l->sy = (int)pick((uint32_t)h); l->sw = (int)pick((uint32_t)w); l->sh = (int)pick((uint32_t)h);
}

static void drawLayer(const Layer *l, int which, int w, int h) {
  static const float ones[4] = {0, 1, 1, 0}, downs[4] = {0, 0, 1, 1};
  int i;
  if (l->scissor) { glEnable(GL_SCISSOR_TEST); glScissor(l->sx, l->sy, l->sw, l->sh); } else glDisable(GL_SCISSOR_TEST);
  if (l->blend) { glEnable(GL_BLEND); glBlendFunc(l->src ? GL_SRC_ALPHA : GL_ONE, GL_ONE_MINUS_SRC_ALPHA); } else glDisable(GL_BLEND);
  if (l->textured) {
    glEnable(GL_TEXTURE_RECTANGLE_EXT);
    glBindTexture(GL_TEXTURE_RECTANGLE_EXT, texture[which][l->t]);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glColor4ub((GLubyte)l->a, (GLubyte)l->a, (GLubyte)l->a, (GLubyte)l->a);
  } else {
    glDisable(GL_TEXTURE_RECTANGLE_EXT);
    glColor4ub((GLubyte)l->r, (GLubyte)l->g, (GLubyte)l->b, (GLubyte)l->a);
  }
  (void)w; (void)h;
  glBegin(GL_QUADS);
  for (i = 0; i < 4; i++) {
    if (l->textured) glTexCoord2f((float)l->s + ones[i] * (float)l->w, (float)l->u + downs[i] * (float)l->h);
    glVertex2f((float)l->x + ones[i] * (float)l->w, (float)l->y + downs[i] * (float)l->h);
  }
  glEnd();
}

static void viewport(int w, int h) {
  glDrawBuffer(GL_FRONT_LEFT);
  glViewport(0, 0, w, h);
  glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, w, h, 0, -1, 1);
  glMatrixMode(GL_MODELVIEW); glLoadIdentity();
}

/* The shape: bounds, and 1 to 3 rectangles of it. */
static void makeRegion(Region *r, int x, int y, int w, int h, int rects) {
  int i;
  memset(r, 0, sizeof *r);
  r->count = (uint32_t)rects;
  r->x = (SInt16)x; r->y = (SInt16)y; r->w = (SInt16)w; r->h = (SInt16)h;
  for (i = 0; i < rects; i++) {
    const int a = rects == 1 ? 0 : i * w / rects, b = rects == 1 ? w : (i + 1) * w / rects;
    r->r[i * 4] = (SInt16)(x + a); r->r[i * 4 + 1] = (SInt16)(y + (i & 1) * (h / 5));
    r->r[i * 4 + 2] = (SInt16)(b - a); r->r[i * 4 + 3] = (SInt16)(h - (i & 1) * (h / 5));
  }
}

/* The shape of the surface, to XenosAccel or (without it) into the environment. 0 if it was accepted. */
static int setShape(io_connect_t surface, void *region, UInt32 options, UInt32 index) {
  const Region *r = region;
  char text[400];
  int at, i;
  if (!noKext) return (int)IOAccelSetSurfaceFramebufferShape(surface, region, options, index);
  sequence++;
  if (r->count == 1 && r->r[2] == 0) { unsetenv("XENOS_SHAPE"); return 0; }
  at = snprintf(text, sizeof text, "%u,%u,%d,%d,%d,%d", sequence, (unsigned)options, r->x, r->y, r->w, r->h);
  for (i = 0; i < (int)r->count; i++) at += snprintf(text + at, sizeof text - (size_t)at, ";%d,%d,%d,%d", r->r[i * 4], r->r[i * 4 + 1], r->r[i * 4 + 2], r->r[i * 4 + 3]);
  setenv("XENOS_SHAPE", text, 1);
  return 0;
}

int main(int argc, char **argv) {
  CGDirectDisplayID display = CGMainDisplayID();
  io_service_t accelerator = 0;
  io_connect_t surface = 0;
  UInt32 index = 0;
  CGLContextObj ours, reference;
  Point mouse, mouseAfter;
  Rect bounds, all;
  WindowRef window = NULL;
  RGBColor color;
  uint32_t *before, *expected, *after, *own, *ref, *shownPicture;
  static uint32_t empty[5] = {1, 0, 0x00010001u, 0, 0};
  long left, top;
  unsigned updates, n, expectShown[3] = {0, 0, 0}, softwareWrong = 0, outsideWrong = 0, insideWrong = 0, mode, seen = 0;
  const char *fault = "";
  char text[96];
  int i;
  if (argc < 4) return 2;
  updates = (unsigned)atoi(argv[2]);
  random32 = (uint32_t)atoi(argv[3]) * 2654435761u + 11;
  if (argc > 4) fault = argv[4];
  mode = !strcmp(argv[1], "show") ? 2 : !strcmp(argv[1], "check") ? 1 : !strcmp(argv[1], "refuse") ? 0 : 9;
  if (mode == 9) return 2;
  setvbuf(stdout, NULL, _IOLBF, 0);
  alarm(600);
  base = (const uint8_t *)CGDisplayBaseAddress(display);
  rowBytes = CGDisplayBytesPerRow(display);
  sw = CGDisplayPixelsWide(display);
  sh = CGDisplayPixelsHigh(display);
  if (base == NULL || CGDisplayBitsPerPixel(display) != 32) { printf("ERROR no 32 bit display\n"); return 2; }
  noKext = getenv("SCREEN_DRAW_NOKEXT") != NULL;
  if (!noKext && (IOAccelFindAccelerator(CGDisplayIOServicePort(display), &accelerator, &index) || !accelerator)) { printf("ERROR no accelerator\n"); return 2; }
  if (!noKext && IOAccelCreateSurface(accelerator, 1, 0x24, &surface)) { printf("ERROR no surface\n"); return 2; }
  snprintf(text, sizeof text, "%lx,%u,%u,%u", (unsigned long)base, (unsigned)rowBytes, (unsigned)sw, (unsigned)sh);
  setenv("XENOS_SCREEN", text, 1);
  snprintf(text, sizeof text, "%s,%u,%u", argv[1], !strcmp(fault, "limit") ? updates - 2 : updates, (unsigned)(MAXW * MAXH));
  setenv("XENOS_DISPLAY", text, 1);
  if (!strcmp(fault, "late") || !strcmp(fault, "refused")) setenv("XENOS_FAULT", fault, 1);
  GetGlobalMouse(&mouse);
  /* A place where the window is all visible: what we write over another program's window would stay there, because the
     window system does not repaint what it thinks nobody saw (2026-12-01). */
  {
    static const long places[6][2] = {{240, 180}, {240, 420}, {1400, 180}, {1400, 700}, {100, 800}, {760, 640}};
    int place, free_ = 0;
    before = copyScreen();
    left = top = 0;
    for (place = 0; place < 6 && !free_; place++) {
      size_t px, py;
      uint32_t want;
      left = places[place][0]; top = places[place][1];
      if ((size_t)left + WINW + 4 > sw || (size_t)top + WINH + 4 > sh) continue;
      if (mouse.h >= left - 64 && mouse.h < left + WINW + 64 && mouse.v >= top - 64 && mouse.v < top + WINH + 64) continue;
      SetRect(&bounds, (short)left, (short)top, (short)(left + WINW), (short)(top + WINH));
      if (CreateNewWindow(kPlainWindowClass, kWindowNoShadowAttribute, &bounds, &window) || window == NULL) { printf("ERROR window\n"); return 2; }
      ShowWindow(window);
      color.red = 0x6000; color.green = 0x6000; color.blue = 0x9000;
      SetPortWindowPort(window);
      GetWindowPortBounds(window, &all);
      RGBForeColor(&color);
      PaintRect(&all);
      QDFlushPortBuffer(GetWindowPort(window), NULL);
      RunCurrentEventLoop(0.7);
      want = screenAt((size_t)left + WINW / 2, (size_t)top + WINH / 2);
      free_ = 1;
      for (py = (size_t)top + 3; py < (size_t)top + WINH - 3; py++)
        for (px = (size_t)left + 3; px < (size_t)left + WINW - 3; px++) if ((screenAt(px, py) ^ want) & 0xffffff) free_ = 0;
      if ((want & 0xff) < 0x80 || (want & 0xff) > 0xa0 || (want >> 16 & 0xff) < 0x50 || (want >> 16 & 0xff) > 0x70) free_ = 0;      /* not our colour */
      if (!free_) {
        DisposeWindow(window);
        window = NULL;
        RunCurrentEventLoop(0.7);
      }
    }
    if (!free_) {
      printf("NOT STARTED: no place where the window is all visible\n");
      return 3;
    }
  }
  printf("screen %lu x %lu, window at (%ld, %ld), mouse at (%d, %d), %s, fault \"%s\"\n", (unsigned long)sw, (unsigned long)sh, left, top, mouse.h, mouse.v, argv[1], fault);
  expected = copyScreen();
  own = malloc((MAXW + 16) * (MAXH + 16) * 4);
  ref = malloc((MAXW + 16) * (MAXH + 16) * 4);
  for (i = 0; i < TEXTURES; i++) { image[i] = malloc((size_t)(sizes[i][2] * sizes[i][1] * 4)); fillImage(i); }
  ours = context();
  reference = context();
  if (!ours || !reference) { printf("ERROR no context\n"); return 2; }
  setup(ours, 0, image);
  setup(reference, 1, image);
  for (n = 0; n < updates; n++) {
    const int offscreen = !strcmp(fault, "offscreen");
    const int w = 16 + (int)pick(MAXW - 15), h = 16 + (int)pick(MAXH - 15), x = offscreen ? -(int)pick((uint32_t)(w - 1)) - 1 : (int)left + 10 + (int)pick((uint32_t)(WINW - 20 - w)), y = offscreen ? 100 : (int)top + 10 + (int)pick((uint32_t)(WINH - 20 - h));
    const int rects = 1 + (int)pick(3), layers = 1 + (int)pick(5);
    Layer list[6];
    Region region;
    int k, clipped = 0, attached, what, sx, sy;
    unsigned long address = 0, soft = 0;
    unsigned width = 0, height = 0, shown = 0, why = 99;
    CGLError error;
    makeRegion(&region, x, y, w, h, rects);
    if (setShape(surface, &region, 5, index)) { bad("shape", n, 0); break; }
    for (k = 0; k < layers; k++) makeLayer(&list[k], w, h, k == 0);
    /* the reference: an ordinary off-screen drawable of the same size, black to begin with */
    unsetenv("XENOS_STANDIN");
    CGLSetCurrentContext(reference);
    memset(ref, 0, (size_t)w * (size_t)h * 4);
    error = CGLSetOffScreen(reference, w, h, w * 4, ref);
    if (error) { bad("reference drawable", error, n); break; }
    viewport(w, h);
    for (k = 0; k < layers; k++) drawLayer(&list[k], 1, w, h);
    glFinish();
    /* ours: it stands in for the compositor's surface drawable */
    setenv("XENOS_STANDIN", "1", 1);
    unsetenv("XENOS_SHOWN");
    CGLSetCurrentContext(ours);
    CGLClearDrawable(ours);
    error = CGLSetOffScreen(ours, w, h, w * 4, own);
    attached = error == 0;
    unsetenv("XENOS_STANDIN");
    clipped = mode == 0 || (!strcmp(fault, "limit") && n >= updates - 2);
    if (attached == clipped) { bad(clipped ? "an attach was not refused" : "an attach was refused", n, error); break; }
    if (attached) {
      viewport(w, h);
      for (k = 0; k < layers; k++) drawLayer(&list[k], 0, w, h);
      if (!strcmp(fault, "withdrawn")) setShape(surface, empty, 1, index);
      if (!strcmp(fault, "changed")) setShape(surface, &region, 5, index);
      glFlush();
      if (glGetError()) bad("gl error", n, 0);
    }
    what = attached ? (!strcmp(fault, "withdrawn") || !strcmp(fault, "changed") ? 0 : mode == 2 && strcmp(fault, "late") && strcmp(fault, "refused") ? 2 : 1) : 0;
    expectShown[what]++;
    if (getenv("XENOS_SHOWN") && sscanf(getenv("XENOS_SHOWN"), "%lx,%u,%u,%lx,%u,%u", &address, &width, &height, &soft, &shown, &why) == 6) seen++;
    /* An update that the decision refuses (why 4, XD_WHY_COMPOSE) is the software renderer's by design: shown exactly. */
    if (why == 4 && what == 2) { what = 1; refusedByDecision++; }
    if (attached && (width != (unsigned)w || height != (unsigned)h)) bad("size of the picture", width, height);
    if (attached && address && shown != (unsigned)what) bad("what was shown", shown, what);
    if (attached && soft) {                             /* the software renderer's picture is the reference, exactly (R, G, B) */
      const uint32_t *software = (const uint32_t *)soft;
      for (k = 0; k < w * h; k++) if ((software[k] ^ ref[k]) & 0xffffff) softwareWrong++;
    }
    shownPicture = address ? (uint32_t *)address : NULL;
    for (k = 0; k < (int)region.count; k++)
      for (sy = region.r[k * 4 + 1]; sy < region.r[k * 4 + 1] + region.r[k * 4 + 3]; sy++)
        for (sx = region.r[k * 4]; sx < region.r[k * 4] + region.r[k * 4 + 2]; sx++)
          if (shown && sx >= 0 && sy >= 0 && sx < (int)sw && sy < (int)sh && sx >= x && sx < x + w && sy >= y && sy < y + h)
            expected[(size_t)sy * sw + (size_t)sx] = shownPicture[(sy - y) * w + (sx - x)];
    after = copyScreen();
    for (k = 0; k < (int)(sw * sh); k++) {
      const size_t px = (size_t)k % sw, py = (size_t)k / sw;
      if (py < MENU || after[k] == expected[k]) continue;
      if (px >= (size_t)left - 2 && px < (size_t)left + WINW + 2 && py >= (size_t)top - 2 && py < (size_t)top + WINH + 2) insideWrong++;
      else if (offscreen && px < 200 && py >= 90 && py < 210) insideWrong++;
      else outsideWrong++;
    }
    if (softwareWrong || insideWrong || outsideWrong) bad("pixels: software, inside, outside", (long)softwareWrong, (long)insideWrong + (long)outsideWrong * 100000);
    free(after);
    if (failures > 8) break;
    if (!strcmp(fault, "late") && attached && why == 6) {      /* why 6: the GPU was lost */           /* after the latch nothing is taken: one more attach, refused */
      setShape(surface, &region, 5, index);
      setenv("XENOS_STANDIN", "1", 1);
      CGLClearDrawable(ours);
      if (CGLSetOffScreen(ours, w, h, w * 4, own) == 0) bad("an attach after the latch", n, 0);
      unsetenv("XENOS_STANDIN");
      break;
    }
  }
  CGLSetCurrentContext(NULL);
  CGLDestroyContext(ours);
  CGLDestroyContext(reference);
  {                                      /* the pixels we wrote outside the window (offscreen) go back by hand */
    size_t px, py;
    if (!strcmp(fault, "offscreen"))
      for (py = 90; py < 210; py++)
        for (px = 0; px < 200; px++) ((volatile uint32_t *)(uintptr_t)(base + py * rowBytes))[px] = before[py * sw + px];
  }
  DisposeWindow(window);
  RunCurrentEventLoop(1.0);
  after = copyScreen();
  {
    unsigned long changed = 0;
    for (i = 0; i < (int)(sw * sh); i++) if ((size_t)i / sw >= MENU && after[i] != before[i]) changed++;
    printf("after closing: %lu pixels differ from before\n", changed);
    if (changed) {                       /* where, and does it come back by itself? */
      size_t x0 = sw, y0 = sh, x1 = 0, y1 = 0, at;
      unsigned long later = 0, inWindow = 0;
      for (at = 0; at < sw * sh; at++) {
        const size_t px = at % sw, py = at / sw;
        if (py < MENU || after[at] == before[at]) continue;
        if (px < x0) x0 = px;
        if (px > x1) x1 = px;
        if (py < y0) y0 = py;
        if (py > y1) y1 = py;
        inWindow += px >= (size_t)left && px < (size_t)left + WINW && py >= (size_t)top && py < (size_t)top + WINH;
      }
      printf("they lie within (%lu, %lu) to (%lu, %lu), %lu of them in the window's place; first 0x%08x, before 0x%08x\n", (unsigned long)x0, (unsigned long)y0, (unsigned long)x1, (unsigned long)y1, inWindow,
             (unsigned)after[y0 * sw + x0], (unsigned)before[y0 * sw + x0]);
      free(after);
      RunCurrentEventLoop(2.0);
      after = copyScreen();
      for (at = 0; at < sw * sh; at++) if (at / sw >= MENU && after[at] != before[at]) later++;
      printf("two seconds later: %lu pixels differ from before\n", later);
      bad("the old picture is not back", (long)changed, (long)later);
    }
  }
  GetGlobalMouse(&mouseAfter);
  if (mouseAfter.h != mouse.h || mouseAfter.v != mouse.v) { printf("the mouse was moved\n"); bad("mouse", 0, 0); }
  if (!noKext) IOAccelDestroySurface(surface);
  printf("%u updates, expected: nothing %u, software %u, GPU %u; software picture wrong %u, inside wrong %u, outside wrong %u, pictures seen %u, left to software by the decision %u\n", n, expectShown[0], expectShown[1], expectShown[2],
         softwareWrong, insideWrong, outsideWrong, seen, refusedByDecision);
  printf("%s\n", failures ? "NOT AS EXPECTED" : "AS EXPECTED");
  return failures != 0;
}
