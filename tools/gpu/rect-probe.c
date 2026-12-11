/*
 * rect-probe.c
 * GPU plan step 4.3, r1: can GLEngine be given rectangle textures through our GLD on Apple's GLDriver (which has none)? The
 * rectangle build (GLDriverXenos-rect: limit raised, drawings kept from GLDriver, a CPU painter) through GL_RESOURCES, and
 * GLRendererFloat as the reference in the same program. Every texture call is checked for a GL error; random updates of
 * the compositor's kind are drawn in both and compared in memory (nothing on the screen; the "screen" is a buffer here).
 *   rect-probe UPDATES SEED
 */
#include <OpenGL/CGLCurrent.h>
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { SW = 300, SH = 200, TEXTURES = 3 };
static uint32_t screen[SW * SH], ref[160 * 120], own[160 * 120];
static uint32_t random32;
static GLuint texture[2][TEXTURES];
static uint32_t *image[TEXTURES];
static const int sizes[TEXTURES][3] = {{120, 90, 120}, {64, 64, 64}, {100, 50, 128}};
static unsigned errors;

static uint32_t pick(uint32_t limit) { random32 = random32 * 1664525u + 1013904223u; return (random32 >> 8) % limit; }

static void check(const char *what, int which) {
  GLenum e = glGetError();
  if (e) { errors++; if (errors < 20) printf("GL error 0x%x at %s (%s)\n", (unsigned)e, what, which ? "reference" : "ours"); }
}

static CGLContextObj context(GLint renderer) {
  CGLPixelFormatAttribute list[] = {kCGLPFAOffScreen, kCGLPFAColorSize, 32, kCGLPFAAlphaSize, 8, kCGLPFARendererID, (CGLPixelFormatAttribute)renderer, 0};
  CGLPixelFormatObj format = NULL;
  CGLContextObj c = NULL;
  long count = 0;
  if (CGLChoosePixelFormat(list, &format, &count) || !format || CGLCreateContext(format, NULL, &c)) return NULL;
  CGLDestroyPixelFormat(format);
  return c;
}

static void setup(CGLContextObj c, int which) {
  int i;
  GLint largest = -1;
  CGLSetCurrentContext(c);
  glDisable(GL_DITHER);
  glGetIntegerv(GL_MAX_RECTANGLE_TEXTURE_SIZE_EXT, &largest);
  printf("%s: renderer %s, largest rectangle texture %d, extension %s\n", which ? "reference" : "ours", (const char *)glGetString(GL_RENDERER), (int)largest,
         strstr((const char *)glGetString(GL_EXTENSIONS), "texture_rectangle") ? "named" : "not named");
  check("setup", which);
  glGenTextures(TEXTURES, texture[which]);
  for (i = 0; i < TEXTURES; i++) {
    glBindTexture(GL_TEXTURE_RECTANGLE_EXT, texture[which][i]);
    check("bind", which);
    glPixelStorei(GL_UNPACK_CLIENT_STORAGE_APPLE, i != 1);
    glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    check("parameters", which);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, sizes[i][2]);
    glTexImage2D(GL_TEXTURE_RECTANGLE_EXT, 0, GL_RGBA8, sizes[i][0], sizes[i][1], 0, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, image[i]);
    check("image", which);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
  }
  glPixelStorei(GL_UNPACK_CLIENT_STORAGE_APPLE, 0);
}

typedef struct { int textured, t, x, y, w, h, s, u, blend, src; unsigned a, r, g, b; } Layer;

static void draw(const Layer *l, int which) {
  static const float ones[4] = {0, 1, 1, 0}, downs[4] = {0, 0, 1, 1};
  int i;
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
  check("state", which);
  glBegin(GL_QUADS);
  for (i = 0; i < 4; i++) {
    if (l->textured) glTexCoord2f((float)l->s + ones[i] * (float)l->w, (float)l->u + downs[i] * (float)l->h);
    glVertex2f((float)l->x + ones[i] * (float)l->w, (float)l->y + downs[i] * (float)l->h);
  }
  glEnd();
  check("drawing", which);
}

int main(int argc, char **argv) {
  CGLContextObj ours, reference;
  unsigned updates, n, worstOpaque = 0, worst = 0, compared = 0, outside = 0, shown = 0;
  char text[96];
  int i, k;
  if (argc < 3) return 2;
  updates = (unsigned)atoi(argv[1]);
  random32 = (uint32_t)atoi(argv[2]) * 2654435761u + 3;
  setvbuf(stdout, NULL, _IOLBF, 0);
  alarm(300);
  for (i = 0; i < TEXTURES; i++) {
    image[i] = malloc((size_t)(sizes[i][2] * sizes[i][1] * 4));
    for (k = 0; k < sizes[i][2] * sizes[i][1]; k++) { const uint32_t a = pick(3) ? 255 : pick(256); image[i][k] = a << 24 | pick(a + 1) << 16 | pick(a + 1) << 8 | pick(a + 1); }
  }
  snprintf(text, sizeof text, "%lx,%u,%u,%u", (unsigned long)screen, (unsigned)(SW * 4), (unsigned)SW, (unsigned)SH);
  setenv("XENOS_SCREEN", text, 1);
  setenv("XENOS_DISPLAY", "show,100000,100000", 1);
  setenv("XENOS_CPU", "1", 1);
  ours = context(0x20200);
  reference = context(0x20400);
  if (!ours || !reference) { printf("FAIL no context (%p, %p)\n", (void *)ours, (void *)reference); return 1; }
  setup(ours, 0);
  setup(reference, 1);
  if (errors) { printf("NOT AS EXPECTED: texture calls with errors\n"); return 1; }
  for (n = 0; n < updates; n++) {
    const int w = 16 + (int)pick(140), h = 16 + (int)pick(100), x = (int)pick((uint32_t)(SW - w)), y = (int)pick((uint32_t)(SH - h)), layers = 1 + (int)pick(5);
    Layer list[6];
    uint32_t value;
    for (k = 0; k < layers; k++) {
      Layer *l = &list[k];
      memset(l, 0, sizeof *l);
      if (k == 0) { l->w = w; l->h = h; l->a = 255; l->r = pick(256); l->g = pick(256); l->b = pick(256); continue; }
      l->textured = pick(4) != 0; l->t = (int)pick(TEXTURES);
      l->w = 1 + (int)pick((uint32_t)w); l->h = 1 + (int)pick((uint32_t)h);
      if (l->textured && l->w > sizes[l->t][0]) l->w = sizes[l->t][0];
      if (l->textured && l->h > sizes[l->t][1]) l->h = sizes[l->t][1];
      l->x = (int)pick((uint32_t)(w - l->w + 1)); l->y = (int)pick((uint32_t)(h - l->h + 1));
      l->s = (int)pick((uint32_t)(sizes[l->t][0] - l->w + 1)); l->u = (int)pick((uint32_t)(sizes[l->t][1] - l->h + 1));
      l->a = pick(2) ? 255 : pick(256); l->r = pick(256); l->g = pick(256); l->b = pick(256);
      l->blend = pick(3) != 0;
      if (!l->textured && l->blend) { if (pick(2)) l->src = 1; else { l->r = l->r * l->a / 255; l->g = l->g * l->a / 255; l->b = l->b * l->a / 255; } }
    }
    /* the reference: GLRendererFloat into memory, starting from what the "screen" holds */
    unsetenv("XENOS_STANDIN");
    CGLSetCurrentContext(reference);
    for (k = 0; k < h; k++) memcpy(ref + k * w, screen + (y + k) * SW + x, (size_t)w * 4);
    if (CGLSetOffScreen(reference, w, h, w * 4, ref)) { printf("FAIL reference drawable\n"); return 1; }
    glViewport(0, 0, w, h); glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, w, h, 0, -1, 1); glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    for (k = 0; k < layers; k++) draw(&list[k], 1);
    glFinish();
    /* ours: the shape from the environment, the stand-in drawable */
    snprintf(text, sizeof text, "%u,5,%d,%d,%d,%d;%d,%d,%d,%d", n + 1, x, y, w, h, x, y, w, h);
    setenv("XENOS_SHAPE", text, 1);
    setenv("XENOS_STANDIN", "1", 1);
    CGLSetCurrentContext(ours);
    CGLClearDrawable(ours);
    if (CGLSetOffScreen(ours, w, h, w * 4, own)) { printf("FAIL our drawable (update %u)\n", n); return 1; }
    unsetenv("XENOS_STANDIN");
    glViewport(0, 0, w, h); glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, w, h, 0, -1, 1); glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    for (k = 0; k < layers; k++) draw(&list[k], 0);
    glFlush();
    if (getenv("XENOS_SHOWN")) shown++;
    for (k = 0; k < w * h; k++) {
      const uint32_t a = screen[(y + k / w) * SW + x + k % w], b = ref[k];
      unsigned covered = 0, limit = 0, d = 0;
      int c;
      for (c = 0; c < layers; c++) {
        const Layer *l = &list[c];
        if (k % w < l->x || k % w >= l->x + l->w || k / w < l->y || k / w >= l->y + l->h) continue;
        covered++;
        if (!l->blend) limit = (l->textured && l->a != 255) ? 1 : 0;
        else limit += (l->textured && l->a != 255) ? 2 : 1;
      }
      for (c = 0; c < 24; c += 8) { int v = (int)(a >> c & 255) - (int)(b >> c & 255); if (v < 0) v = -v; if ((unsigned)v > d) d = (unsigned)v; }
      compared++;
      if (d > limit) { if (worst < 12) printf("update %u pixel (%d,%d): ours 0x%08x reference 0x%08x, limit %u\n", n, k % w, k / w, a, b, limit); worst++; }
      if (limit == 0 && d > worstOpaque) worstOpaque = d;
      (void)covered;
    }
    value = 0;
    (void)value;
  }
  printf("%u updates, %u shown by ours, %u pixels compared, %u beyond the limit, worst opaque difference %u, texture or drawing errors %u, outside %u\n", updates, shown, compared, worst, worstOpaque, errors, outside);
  CGLSetCurrentContext(NULL);
  CGLDestroyContext(ours);
  CGLDestroyContext(reference);
  printf("%s\n", worst || errors || shown != updates ? "NOT AS EXPECTED" : "AS EXPECTED");
  return worst || errors || shown != updates;
}
