/*
 * gl-draws.c
 * Known drawings for the measuring build of XenosGLD (GPU plan step 4.3, g1a): each one is announced with the values
 * it uses ("draw NUMBER GROUP name=value ..."), drawn off-screen with renderer 0x20400, and ended with glFinish. The
 * values are found again in the recording by tools/gpu/gl-draws.py.   gl-draws
 *
 * Build: XenosGLD/make-gld.sh. Run it through GL_RESOURCES with GLDriverXenosDraw in the place of GLRendererFloat.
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

enum { W = 200, H = 150 };
static uint32_t picture[W * H];
static uint32_t random32 = 12345;
static unsigned number;
static int only = -1;                    /* this texture instead of a random one */
static GLuint texture[4];
static uint32_t *image[4];
static const int sizes[4][2] = {{37, 23}, {64, 17}, {101, 50}, {30, 90}};
static CGLContextObj context;

static unsigned pick(unsigned limit) {
  random32 = random32 * 1664525u + 1013904223u;
  return (random32 >> 8) % limit;
}

static void done(const char *group) {
  const GLenum e = glGetError();
  glFinish();
  if (e) { printf("FAIL draw %u %s: GL error 0x%x\n", number, group, (unsigned)e); exit(1); }
}

static void state(int scissor, int blend, int textured) {
  if (scissor) glEnable(GL_SCISSOR_TEST); else glDisable(GL_SCISSOR_TEST);
  if (blend) glEnable(GL_BLEND); else glDisable(GL_BLEND);
  if (textured) glEnable(GL_TEXTURE_RECTANGLE_EXT); else glDisable(GL_TEXTURE_RECTANGLE_EXT);
}

static void upload(int i, const uint32_t *pixels, int client, int rowLength) {
  glBindTexture(GL_TEXTURE_RECTANGLE_EXT, texture[i]);
  glPixelStorei(GL_UNPACK_CLIENT_STORAGE_APPLE, client ? GL_TRUE : GL_FALSE);
  glPixelStorei(GL_UNPACK_ROW_LENGTH, rowLength);
  glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glTexImage2D(GL_TEXTURE_RECTANGLE_EXT, 0, GL_RGBA8, sizes[i][0], sizes[i][1], 0, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, pixels);
  glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
}

/* One quad with everything chosen at random; kind 0 quad, 1 polygon, 2 fan, 3 triangle strip, 4 arrays. */
static void quad(const char *group, int kind, int textured, int blend, int scissor) {
  static const GLenum factors[] = {GL_ONE, GL_ZERO, GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_DST_COLOR};
  const int x = 1 + (int)pick(100), y = 1 + (int)pick(80), w = 5 + (int)pick(60), h = 4 + (int)pick(40);
  const int s = (int)pick(20), t = (int)pick(10), sx = (int)pick(50), sy = (int)pick(40), sw = 20 + (int)pick(100), sh = 15 + (int)pick(80);
  const unsigned r = pick(256), g = pick(256), b = pick(256), a = pick(256), src = pick(5), dst = pick(5), some = pick(4), tex = only < 0 ? some : (unsigned)only;
  const float xs[4] = {(float)x, (float)(x + w), (float)(x + w), (float)x}, ys[4] = {(float)y, (float)y, (float)(y + h), (float)(y + h)};
  const float ss[4] = {(float)s, (float)(s + w), (float)(s + w), (float)s}, ts[4] = {(float)t, (float)t, (float)(t + h), (float)(t + h)};
  static const int strip[4] = {0, 1, 3, 2};
  int i, k;
  number++;
  state(scissor, blend, textured);
  glScissor(sx, sy, sw, sh);
  glBlendFunc(factors[src], factors[dst]);
  if (textured) glBindTexture(GL_TEXTURE_RECTANGLE_EXT, texture[tex]);
  glColor4ub((GLubyte)r, (GLubyte)g, (GLubyte)b, (GLubyte)a);
  printf("draw %u %s kind=%d textured=%d blend=%d scissor=%d x=%d y=%d x1=%d y1=%d winy=%d winy1=%d s=%d t=%d s1=%d t1=%d sx=%d sy=%d sw=%d sh=%d "
         "r=%u g=%u b=%u a=%u src=0x%x dst=0x%x", number, group, kind, textured, blend, scissor, x, y, x + w, y + h, H - y, H - y - h, s, t,
         s + w, t + h, sx, sy, sw, sh, r, g, b, a, (unsigned)factors[src], (unsigned)factors[dst]);
  if (textured) printf(" texture=%u image=0x%lx tw=%d th=%d", (unsigned)texture[tex], (unsigned long)image[tex], sizes[tex][0], sizes[tex][1]);
  printf("\n");
  if (kind == 4) {
    float v[8], c[8];
    for (i = 0; i < 4; i++) { v[i * 2] = xs[i]; v[i * 2 + 1] = ys[i]; c[i * 2] = ss[i]; c[i * 2 + 1] = ts[i]; }
    glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glVertexPointer(2, GL_FLOAT, 0, v); glTexCoordPointer(2, GL_FLOAT, 0, c);
    glDrawArrays(GL_QUADS, 0, 4);
    glDisableClientState(GL_VERTEX_ARRAY); glDisableClientState(GL_TEXTURE_COORD_ARRAY);
  } else {
    glBegin(kind == 0 ? GL_QUADS : kind == 1 ? GL_POLYGON : kind == 2 ? GL_TRIANGLE_FAN : GL_TRIANGLE_STRIP);
    for (i = 0; i < 4; i++) {
      k = kind == 3 ? strip[i] : i;
      if (textured) glTexCoord2f(ss[k], ts[k]);
      glVertex2f(xs[k], ys[k]);
    }
    glEnd();
  }
  done(group);
}

int main(void) {
  CGLPixelFormatAttribute list[] = {kCGLPFAOffScreen, kCGLPFAColorSize, 32, kCGLPFAAlphaSize, 8, kCGLPFARendererID, (CGLPixelFormatAttribute)0x20400, 0};
  CGLPixelFormatObj format = NULL;
  long count = 0;
  int i, k;
  setvbuf(stdout, NULL, _IOLBF, 0);
  alarm(120);
  if (CGLChoosePixelFormat(list, &format, &count) || !format || CGLCreateContext(format, NULL, &context) || CGLSetCurrentContext(context) ||
      CGLSetOffScreen(context, W, H, W * 4, picture)) {
    printf("FAIL no context\n");
    return 1;
  }
  printf("renderer %s, picture 0x%lx, %d x %d\n", (const char *)glGetString(GL_RENDERER), (unsigned long)picture, W, H);
  glDrawBuffer(GL_FRONT_LEFT);
  glViewport(0, 0, W, H);
  glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, W, H, 0, -1, 1);
  glMatrixMode(GL_MODELVIEW); glLoadIdentity();
  glDisable(GL_DITHER); glDisable(GL_DEPTH_TEST);
  glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
  glGenTextures(4, texture);
  for (i = 0; i < 4; i++) {
    image[i] = malloc((size_t)(sizes[i][0] * sizes[i][1] * 4));
    for (k = 0; k < sizes[i][0] * sizes[i][1]; k++) image[i][k] = 0xff000000u | (uint32_t)(k * 1234567 + i * 99);
    upload(i, image[i], 1, 0);
    printf("texture %u image=0x%lx tw=%d th=%d client=1\n", (unsigned)texture[i], (unsigned long)image[i], sizes[i][0], sizes[i][1]);
  }
  glClearColor(0.25f, 0.5f, 0.75f, 1);
  glClear(GL_COLOR_BUFFER_BIT);
  done("clear");
  for (i = 0; i < 40; i++) quad("textured", 0, 1, 1, 1);
  for (i = 0; i < 10; i++) quad("plain", 0, 0, 0, 0);
  for (i = 0; i < 10; i++) quad("state", 0, (int)pick(2), (int)pick(2), (int)pick(2));
  for (k = 1; k < 5; k++)
    for (i = 0; i < 4; i++) quad("kinds", k, 1, 1, 0);

  number++;                             /* two quads in one glBegin */
  state(0, 0, 0);
  printf("draw %u two kind=0 textured=0\n", number);
  glColor4ub(10, 20, 30, 255);
  glBegin(GL_QUADS);
  glVertex2i(1, 1); glVertex2i(5, 1); glVertex2i(5, 5); glVertex2i(1, 5);
  glVertex2i(10, 10); glVertex2i(15, 10); glVertex2i(15, 15); glVertex2i(10, 15);
  glEnd();
  done("two");

  for (i = 0; i < 4; i++) {             /* a changed texture: the client's memory is written, then a part announced */
    const int tex = (int)pick(4), part = 1 + (int)pick(10);
    image[tex][0] ^= 0xffffff;
    glBindTexture(GL_TEXTURE_RECTANGLE_EXT, texture[tex]);
    glTexSubImage2D(GL_TEXTURE_RECTANGLE_EXT, 0, part, 2, 7, 3, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, image[tex]);
    printf("changed texture=%u image=0x%lx part=%d\n", (unsigned)texture[tex], (unsigned long)image[tex], part);
    only = tex;
    quad("changed", 0, 1, 0, 0);
    only = -1;
  }
  {                                     /* without client storage, and with a row length */
    static uint32_t wide[200 * 100];
    upload(0, image[0], 0, 0);
    printf("texture %u image=0x%lx client=0\n", (unsigned)texture[0], (unsigned long)image[0]);
    only = 0;
    for (i = 0; i < 4; i++) quad("copied", 0, 1, 0, 0);
    upload(1, wide, 1, 200);
    printf("texture %u image=0x%lx row=200 client=1\n", (unsigned)texture[1], (unsigned long)wide);
    only = 1;
    for (i = 0; i < 4; i++) quad("rowlength", 0, 1, 0, 0);
    only = -1;
  }
  {                                     /* two texture units */
    glActiveTexture(GL_TEXTURE1);
    glEnable(GL_TEXTURE_RECTANGLE_EXT);
    glBindTexture(GL_TEXTURE_RECTANGLE_EXT, texture[2]);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glActiveTexture(GL_TEXTURE0);
    for (i = 0; i < 4; i++) quad("units", 0, 1, 0, 0);
    glActiveTexture(GL_TEXTURE1);
    glDisable(GL_TEXTURE_RECTANGLE_EXT);
    glActiveTexture(GL_TEXTURE0);
  }
  {                                     /* texture environment, colour mask, filter: one value changed at a time */
    static const GLint modes[] = {GL_REPLACE, GL_MODULATE, GL_DECAL, GL_BLEND, GL_COMBINE};
    for (i = 0; i < 5; i++) {
      glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, modes[i]);
      printf("env mode=0x%x\n", (unsigned)modes[i]);
      quad("env", 0, 1, 0, 0);
    }
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    for (i = 0; i < 4; i++) {
      glColorMask((GLboolean)(i & 1), (GLboolean)(i >> 1 & 1), 1, (GLboolean)(i == 2));
      printf("mask red=%d green=%d blue=1 alpha=%d\n", i & 1, i >> 1 & 1, i == 2);
      quad("mask", 0, 0, 0, 0);
    }
    glColorMask(1, 1, 1, 1);
    for (i = 0; i < 4; i++) {
      glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_MAG_FILTER, i & 1 ? GL_LINEAR : GL_NEAREST);
      printf("filter=0x%x\n", i & 1 ? GL_LINEAR : GL_NEAREST);
      quad("filter", 0, 1, 0, 0);
    }
    glEnable(GL_ALPHA_TEST); glAlphaFunc(GL_GREATER, 0.25f);
    quad("alphatest", 0, 0, 0, 0);
    glDisable(GL_ALPHA_TEST);
    glEnable(GL_DEPTH_TEST);
    quad("depthtest", 0, 0, 0, 0);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_STENCIL_TEST);
    quad("stenciltest", 0, 0, 0, 0);
    glDisable(GL_STENCIL_TEST);
    glEnable(GL_COLOR_LOGIC_OP);
    quad("logicop", 0, 0, 0, 0);
    glDisable(GL_COLOR_LOGIC_OP);
    glShadeModel(GL_FLAT);
    quad("flat", 0, 0, 0, 0);
    glShadeModel(GL_SMOOTH);
    glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
    quad("polygonmode", 0, 0, 0, 0);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    glEnable(GL_CULL_FACE);
    quad("cull", 0, 0, 0, 0);
    glDisable(GL_CULL_FACE);
    glEnable(GL_FOG);
    quad("fog", 0, 0, 0, 0);
    glDisable(GL_FOG);
  }
  {                                     /* the combiner as CoreGraphics' compositor sets it up, nothing else (the engine makes a program of
                                           it, and random set-ups crash Apple's renderer; docs/gpu-tiger-gl-stack.md) */
    int set;
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE);
    glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_RGB, GL_MODULATE);
    glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_ALPHA, GL_MODULATE);
    glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE0_RGB, GL_PREVIOUS);
    glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE0_ALPHA, GL_PREVIOUS);
    glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE1_RGB, GL_TEXTURE);
    glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE1_ALPHA, GL_TEXTURE);
    glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_RGB, GL_SRC_COLOR);
    glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_ALPHA, GL_SRC_ALPHA);
    glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND1_RGB, GL_SRC_COLOR);
    glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND1_ALPHA, GL_SRC_ALPHA);
    for (i = 0; i < 18; i++) {
      set = i / 6;                      /* 0: alpha of the texture, 1: constant alpha, 2: a second unit, MODULATE */
      glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE1_ALPHA, set == 1 ? GL_CONSTANT : GL_TEXTURE);
      if (set == 2) {
        glActiveTexture(GL_TEXTURE1);
        glEnable(GL_TEXTURE_RECTANGLE_EXT);
        k = (int)pick(4);
        glBindTexture(GL_TEXTURE_RECTANGLE_EXT, texture[k]);
        glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
        glActiveTexture(GL_TEXTURE0);
        printf("unit1 texture1=%u\n", (unsigned)texture[k]);
      }
      quad(set == 0 ? "setA" : set == 1 ? "setAconstant" : "setAunit1", 0, 1, i & 1, 0);
    }
    glActiveTexture(GL_TEXTURE1); glDisable(GL_TEXTURE_RECTANGLE_EXT); glActiveTexture(GL_TEXTURE0);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
  }
  for (i = 0; i < 10; i++) quad("last", 0, 1, 1, 1);
  printf("DONE %u drawings\n", number);
  return 0;
}
