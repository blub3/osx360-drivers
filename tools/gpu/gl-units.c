/*
 * gl-units.c
 * Known drawings for the measuring build of XenosGLD, part two (GPU plan step 4.3, r3a): what g1a did not measure. The
 * constant colour of units 0 and 1, CoreGraphics' set on unit 1 and its three-unit set, the coordinates of units 1 and 2,
 * texture filters and wrap modes, the LOD bias, the alpha test, colours per vertex. Only CoreGraphics' own combiner set-ups
 * are used (random ones crash Apple's renderer, g1a). Each drawing is announced ("draw NUMBER GROUP name=value ..."),
 * drawn off-screen with renderer 0x20400 and ended with glFinish. Run through GL_RESOURCES with GLDriverXenosDraw.
 * Exit: 0 drawn, 1 a GL or CGL error.
 */
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { W = 200, H = 150, T = 4 };
static uint32_t picture[W * H];
static uint32_t random32 = 777;
static unsigned number;
static GLuint texture[T];
static uint32_t *image[T];
static const int sizes[T][2] = {{37, 23}, {64, 17}, {101, 50}, {30, 90}};

static unsigned pick(unsigned limit) { random32 = random32 * 1664525u + 1013904223u; return (random32 >> 8) % limit; }

static void done(const char *group) {
  const GLenum e = glGetError();
  glFinish();
  if (e) { printf("FAIL draw %u %s: GL error 0x%x\n", number, group, (unsigned)e); exit(1); }
}

static void env(GLenum name, GLint value) { glTexEnvi(GL_TEXTURE_ENV, name, value); }

/* CoreGraphics' set A on the active unit; the alpha's second source as given. */
static void setA(GLint alphaSource) {
  env(GL_TEXTURE_ENV_MODE, GL_COMBINE); env(GL_COMBINE_RGB, GL_MODULATE); env(GL_COMBINE_ALPHA, GL_MODULATE);
  env(GL_SOURCE0_RGB, GL_PREVIOUS); env(GL_SOURCE0_ALPHA, GL_PREVIOUS); env(GL_SOURCE1_RGB, GL_TEXTURE); env(GL_SOURCE1_ALPHA, alphaSource);
  env(GL_OPERAND0_RGB, GL_SRC_COLOR); env(GL_OPERAND0_ALPHA, GL_SRC_ALPHA); env(GL_OPERAND1_RGB, GL_SRC_COLOR); env(GL_OPERAND1_ALPHA, GL_SRC_ALPHA);
}

static void unitOff(GLenum unit) {
  glActiveTexture(unit);
  glDisable(GL_TEXTURE_RECTANGLE_EXT);
  glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
  glActiveTexture(GL_TEXTURE0);
}

/* Announces and draws one quad of whole pixels; the units' coordinates are offsets of the position. */
static void quad(const char *group, const char *extra, int units, int s1, int t1, int s2, int t2, int perVertex) {
  const int x = 1 + (int)pick(100), y = 1 + (int)pick(80), w = 5 + (int)pick(30), h = 4 + (int)pick(20), s = (int)pick(5), t = (int)pick(3);
  const float xs[4] = {(float)x, (float)(x + w), (float)(x + w), (float)x}, ys[4] = {(float)y, (float)y, (float)(y + h), (float)(y + h)};
  unsigned c[4][4];
  int i, k;
  number++;
  for (i = 0; i < 4; i++) for (k = 0; k < 4; k++) c[i][k] = perVertex || i == 0 ? pick(256) : c[0][k];
  printf("draw %u %s x=%d y=%d w=%d h=%d s=%d t=%d s1=%d t1=%d s2=%d t2=%d", number, group, x, y, w, h, s, t, s1, t1, s2, t2);
  for (i = 0; i < 4; i++) printf(" r%d=%u g%d=%u b%d=%u a%d=%u", i, c[i][0], i, c[i][1], i, c[i][2], i, c[i][3]);
  printf(" %s\n", extra);
  glBegin(GL_QUADS);
  for (i = 0; i < 4; i++) {
    glColor4ub((GLubyte)c[i][0], (GLubyte)c[i][1], (GLubyte)c[i][2], (GLubyte)c[i][3]);
    glTexCoord2f((float)s + xs[i] - (float)x, (float)t + ys[i] - (float)y);
    if (units > 1) glMultiTexCoord2f(GL_TEXTURE1, (float)s1 + xs[i] - (float)x, (float)t1 + ys[i] - (float)y);
    if (units > 2) glMultiTexCoord2f(GL_TEXTURE2, (float)s2 + xs[i] - (float)x, (float)t2 + ys[i] - (float)y);
    glVertex2f(xs[i], ys[i]);
  }
  glEnd();
  done(group);
}

int main(void) {
  CGLPixelFormatAttribute list[] = {kCGLPFAOffScreen, kCGLPFAColorSize, 32, kCGLPFAAlphaSize, 8, kCGLPFARendererID, (CGLPixelFormatAttribute)0x20400, 0};
  CGLPixelFormatObj format = NULL;
  CGLContextObj context = NULL;
  long count = 0;
  char extra[300];
  int i, k;
  setvbuf(stdout, NULL, _IOLBF, 0);
  alarm(120);
  if (CGLChoosePixelFormat(list, &format, &count) || !format || CGLCreateContext(format, NULL, &context) || CGLSetCurrentContext(context) ||
      CGLSetOffScreen(context, W, H, W * 4, picture)) { printf("FAIL no context\n"); return 1; }
  printf("renderer %s\n", (const char *)glGetString(GL_RENDERER));
  glViewport(0, 0, W, H);
  glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, W, H, 0, -1, 1);
  glMatrixMode(GL_MODELVIEW); glLoadIdentity();
  glDisable(GL_DITHER);
  glGenTextures(T, texture);
  for (i = 0; i < T; i++) {
    image[i] = malloc((size_t)(sizes[i][0] * sizes[i][1] * 4));
    for (k = 0; k < sizes[i][0] * sizes[i][1]; k++) image[i][k] = 0xff000000u | (uint32_t)(k * 1234567 + i * 99);
    glBindTexture(GL_TEXTURE_RECTANGLE_EXT, texture[i]);
    glPixelStorei(GL_UNPACK_CLIENT_STORAGE_APPLE, GL_TRUE);
    glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_RECTANGLE_EXT, 0, GL_RGBA8, sizes[i][0], sizes[i][1], 0, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, image[i]);
    printf("texture %u tw=%d th=%d\n", (unsigned)texture[i], sizes[i][0], sizes[i][1]);
  }
  glEnable(GL_TEXTURE_RECTANGLE_EXT);
  glBindTexture(GL_TEXTURE_RECTANGLE_EXT, texture[0]);
  /* the constant colour of unit 0, in set A with the constant alpha */
  setA(GL_CONSTANT);
  for (i = 0; i < 10; i++) {
    const unsigned r = pick(256), g = pick(256), b = pick(256), a = pick(256);
    const GLfloat color[4] = {r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f};
    glTexEnvfv(GL_TEXTURE_ENV, GL_TEXTURE_ENV_COLOR, color);
    snprintf(extra, sizeof extra, "cr0=%u cg0=%u cb0=%u ca0=%u texture0=%u", r, g, b, a, (unsigned)texture[0]);
    quad("envcolor0", extra, 1, 0, 0, 0, 0, 0);
  }
  /* CoreGraphics' set on unit 1: unit 0 MODULATE, unit 1 the constant times the constant */
  glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
  for (i = 0; i < 10; i++) {
    const unsigned r = pick(256), g = pick(256), b = pick(256), a = pick(256), t1 = pick(T);
    const GLfloat color[4] = {r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f};
    glActiveTexture(GL_TEXTURE1);
    glEnable(GL_TEXTURE_RECTANGLE_EXT);
    glBindTexture(GL_TEXTURE_RECTANGLE_EXT, texture[t1]);
    env(GL_TEXTURE_ENV_MODE, GL_COMBINE); env(GL_COMBINE_RGB, GL_MODULATE); env(GL_COMBINE_ALPHA, GL_MODULATE);
    env(GL_SOURCE0_RGB, GL_CONSTANT); env(GL_SOURCE0_ALPHA, GL_CONSTANT); env(GL_SOURCE1_RGB, GL_CONSTANT); env(GL_SOURCE1_ALPHA, GL_CONSTANT);
    env(GL_OPERAND0_RGB, GL_SRC_COLOR); env(GL_OPERAND0_ALPHA, GL_SRC_ALPHA); env(GL_OPERAND1_RGB, GL_SRC_ALPHA); env(GL_OPERAND1_ALPHA, GL_SRC_ALPHA);
    glTexEnvfv(GL_TEXTURE_ENV, GL_TEXTURE_ENV_COLOR, color);
    glActiveTexture(GL_TEXTURE0);
    snprintf(extra, sizeof extra, "cr1=%u cg1=%u cb1=%u ca1=%u texture1=%u", r, g, b, a, (unsigned)texture[t1]);
    quad("constunit1", extra, 2, (int)pick(5), (int)pick(5), 0, 0, 0);
  }
  /* the three-unit set: unit 0 set A, unit 1 texture minus previous (alpha previous), unit 2 previous times the primary colour */
  setA(GL_TEXTURE);
  for (i = 0; i < 10; i++) {
    const unsigned t1 = pick(T), t2 = pick(T);
    glActiveTexture(GL_TEXTURE1);
    glEnable(GL_TEXTURE_RECTANGLE_EXT);
    glBindTexture(GL_TEXTURE_RECTANGLE_EXT, texture[t1]);
    env(GL_TEXTURE_ENV_MODE, GL_COMBINE); env(GL_COMBINE_RGB, GL_SUBTRACT); env(GL_COMBINE_ALPHA, GL_REPLACE);
    env(GL_SOURCE0_RGB, GL_TEXTURE); env(GL_SOURCE0_ALPHA, GL_PREVIOUS); env(GL_SOURCE1_RGB, GL_PREVIOUS); env(GL_SOURCE1_ALPHA, GL_PREVIOUS);
    env(GL_OPERAND0_RGB, GL_SRC_COLOR); env(GL_OPERAND0_ALPHA, GL_SRC_ALPHA); env(GL_OPERAND1_RGB, GL_SRC_COLOR); env(GL_OPERAND1_ALPHA, GL_SRC_ALPHA);
    glActiveTexture(GL_TEXTURE2);
    glEnable(GL_TEXTURE_RECTANGLE_EXT);
    glBindTexture(GL_TEXTURE_RECTANGLE_EXT, texture[t2]);
    env(GL_TEXTURE_ENV_MODE, GL_COMBINE); env(GL_COMBINE_RGB, GL_MODULATE); env(GL_COMBINE_ALPHA, GL_MODULATE);
    env(GL_SOURCE0_RGB, GL_PREVIOUS); env(GL_SOURCE0_ALPHA, GL_PREVIOUS); env(GL_SOURCE1_RGB, GL_PRIMARY_COLOR); env(GL_SOURCE1_ALPHA, GL_PRIMARY_COLOR);
    env(GL_OPERAND0_RGB, GL_SRC_COLOR); env(GL_OPERAND0_ALPHA, GL_SRC_ALPHA); env(GL_OPERAND1_RGB, GL_SRC_COLOR); env(GL_OPERAND1_ALPHA, GL_SRC_ALPHA);
    glActiveTexture(GL_TEXTURE0);
    snprintf(extra, sizeof extra, "texture1=%u texture2=%u", (unsigned)texture[t1], (unsigned)texture[t2]);
    quad("three", extra, 3, (int)pick(5), (int)pick(5), (int)pick(5), (int)pick(5), 0);
  }
  unitOff(GL_TEXTURE2);
  unitOff(GL_TEXTURE1);
  glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
  /* filters and wrap modes of the bound texture */
  for (i = 0; i < 12; i++) {
    static const GLint filters[2] = {GL_NEAREST, GL_LINEAR}, wraps[3] = {GL_CLAMP, GL_CLAMP_TO_EDGE, GL_CLAMP_TO_BORDER};
    const unsigned t0 = pick(T);
    const GLint mag = filters[pick(2)], min = filters[pick(2)], ws = wraps[pick(3)], wt = wraps[pick(3)];
    glBindTexture(GL_TEXTURE_RECTANGLE_EXT, texture[t0]);
    glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_MAG_FILTER, mag);
    glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_MIN_FILTER, min);
    glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_WRAP_S, ws);
    glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_WRAP_T, wt);
    snprintf(extra, sizeof extra, "texture0=%u mag=%d min=%d wraps=%d wrapt=%d", (unsigned)texture[t0], (int)mag, (int)min, (int)ws, (int)wt);
    quad("filter", extra, 1, 0, 0, 0, 0, 0);
  }
  /* the LOD bias of unit 0 (in quarters) */
  for (i = 0; i < 8; i++) {
    const int quarters = (int)pick(17) - 8;
    glTexEnvf(GL_TEXTURE_FILTER_CONTROL, GL_TEXTURE_LOD_BIAS, quarters / 4.0f);
    snprintf(extra, sizeof extra, "lodq=%d", quarters);
    quad("lod", extra, 1, 0, 0, 0, 0, 0);
  }
  glTexEnvf(GL_TEXTURE_FILTER_CONTROL, GL_TEXTURE_LOD_BIAS, 0);
  /* the alpha test */
  glDisable(GL_TEXTURE_RECTANGLE_EXT);
  glEnable(GL_ALPHA_TEST);
  for (i = 0; i < 8; i++) {
    static const GLenum funcs[3] = {GL_GREATER, GL_GEQUAL, GL_LESS};
    const GLenum func = funcs[pick(3)];
    const unsigned ref = pick(256);
    glAlphaFunc(func, ref / 255.0f);
    snprintf(extra, sizeof extra, "func=%d ref=%u", (int)func, ref);
    quad("alpha", extra, 0, 0, 0, 0, 0, 0);
  }
  glDisable(GL_ALPHA_TEST);
  /* a colour for each vertex */
  for (i = 0; i < 6; i++) quad("smooth", "", 0, 0, 0, 0, 0, 1);
  printf("DONE %u drawings\n", number);
  return 0;
}
