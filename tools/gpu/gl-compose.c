/*
 * gl-compose.c
 * Random updates as Tiger's compositor draws them, through OpenGL into ordinary memory (GPU plan step 4.3, g1d). Meant to
 * run with the checking GLD (XenosGLD/src/xenos_gld_check.c) through GL_RESOURCES; without it, it only draws.
 *   gl-compose UPDATES SEED [linear]
 * Each update: 1 to 6 rectangles of whole pixels (textured with MODULATE or set A, fades, fills, scissor, opaque and
 * premultiplied), some textures changed before, then glFinish. Every tenth update has one drawing the GPU part must not take.
 */
#include <AvailabilityMacros.h>
#include <OpenGL/CGLCurrent.h>
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { W = 220, H = 160, TEXTURES = 4 };
static uint32_t picture[W * H];
static uint32_t random32;
static GLuint texture[TEXTURES];
static uint32_t *image[TEXTURES];
static const int sizes[TEXTURES][3] = {{200, 140, 200}, {120, 90, 150}, {64, 64, 64}, {180, 60, 200}};

static uint32_t pick(uint32_t limit) {
  random32 = random32 * 1664525u + 1013904223u;
  return (random32 >> 8) % limit;
}

static void fillImage(int i) {           /* premultiplied */
  int k;
  for (k = 0; k < sizes[i][2] * sizes[i][1]; k++) {
    const uint32_t a = pick(3) ? 255 : pick(256);
    image[i][k] = a << 24 | pick(a + 1) << 16 | pick(a + 1) << 8 | pick(a + 1);
  }
}

static void environment(int setA) {
  if (!setA) { glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE); return; }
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
}

static void layer(int refuse) {
  const int textured = pick(4) != 0, t = (int)pick(TEXTURES);
  int w = 1 + (int)pick(120), h = 1 + (int)pick(90), x, y, s, u, half = 0;
  if (textured && w > sizes[t][0]) w = sizes[t][0];
  if (textured && h > sizes[t][1]) h = sizes[t][1];
  x = (int)pick((uint32_t)(W + 30)) - 15;
  y = (int)pick((uint32_t)(H + 30)) - 15;
  s = textured ? (int)pick((uint32_t)(sizes[t][0] - w + 1)) : 0;
  u = textured ? (int)pick((uint32_t)(sizes[t][1] - h + 1)) : 0;
  if (pick(3) == 0) { glEnable(GL_SCISSOR_TEST); glScissor((GLint)pick(W), (GLint)pick(H), (GLsizei)pick(W), (GLsizei)pick(H)); }
  else glDisable(GL_SCISSOR_TEST);
  if (textured) {
    const unsigned a = pick(3) ? 255 : pick(256);
    glEnable(GL_TEXTURE_RECTANGLE_EXT);
    glBindTexture(GL_TEXTURE_RECTANGLE_EXT, texture[t]);
    environment((int)pick(2));
    glColor4ub((GLubyte)a, (GLubyte)a, (GLubyte)a, (GLubyte)a);
    if (pick(3)) { glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA); } else glDisable(GL_BLEND);
  } else {
    const unsigned a = pick(2) ? 255 : pick(256);
    unsigned r = pick(256), g = pick(256), b = pick(256);
    glDisable(GL_TEXTURE_RECTANGLE_EXT);
    if (pick(3) == 0) glDisable(GL_BLEND);
    else {
      glEnable(GL_BLEND);
      if (pick(2)) glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
      else { glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA); r = r * a / 255; g = g * a / 255; b = b * a / 255; }
    }
    glColor4ub((GLubyte)r, (GLubyte)g, (GLubyte)b, (GLubyte)a);
  }
  if (refuse == 1) half = 1;
  if (refuse == 2) { glEnable(GL_ALPHA_TEST); glAlphaFunc(GL_GREATER, 0.5f); }
  if (refuse == 3) glColorMask(1, 0, 1, 1);
  glBegin(refuse == 4 ? GL_TRIANGLE_FAN : GL_QUADS);
  {
    const float xs[4] = {(float)x + (float)half * 0.5f, (float)(x + w) + (float)half * 0.5f, (float)(x + w) + (float)half * 0.5f, (float)x + (float)half * 0.5f};
    const float ys[4] = {(float)y, (float)y, (float)(y + h), (float)(y + h)};
    const float ss[4] = {(float)s, (float)(s + w), (float)(s + w), (float)s}, ts[4] = {(float)u, (float)u, (float)(u + h), (float)(u + h)};
    int i;
    for (i = 0; i < 4; i++) {
      if (textured) glTexCoord2f(ss[i], ts[i]);
      glVertex2f(xs[i], ys[i]);
    }
  }
  glEnd();
  glDisable(GL_ALPHA_TEST);
  glColorMask(1, 1, 1, 1);
}

int main(int argc, char **argv) {
  CGLPixelFormatAttribute list[] = {kCGLPFAOffScreen, kCGLPFAColorSize, 32, kCGLPFAAlphaSize, 8, kCGLPFARendererID, (CGLPixelFormatAttribute)0x20400, 0};
  CGLPixelFormatObj format = NULL;
  CGLContextObj context = NULL;
  long count = 0;
  char where[64];
  unsigned updates, n, changed = 0, odd = 0;
  int i;
  GLint filter;
  if (argc < 3) return 2;
  updates = (unsigned)atoi(argv[1]);
  random32 = (uint32_t)atoi(argv[2]) * 2654435761u + 7;
  filter = argc > 3 ? GL_LINEAR : GL_NEAREST;
  setvbuf(stdout, NULL, _IOLBF, 0);
  alarm(900);
  snprintf(where, sizeof where, "%lx,%u,%u", (unsigned long)picture, (unsigned)W, (unsigned)H);
  setenv("XENOS_CHECK", where, 1);
  for (i = 0; i < W * H; i++) picture[i] = pick(1 << 24);
  if (CGLChoosePixelFormat(list, &format, &count) || !format || CGLCreateContext(format, NULL, &context) || CGLSetCurrentContext(context) ||
      CGLSetOffScreen(context, W, H, W * 4, picture)) {
    printf("FAIL no context\n");
    return 1;
  }
  glDrawBuffer(GL_FRONT_LEFT);
  glViewport(0, 0, W, H);
  glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, W, H, 0, -1, 1);
  glMatrixMode(GL_MODELVIEW); glLoadIdentity();
  glDisable(GL_DITHER); glDisable(GL_DEPTH_TEST);
  glGenTextures(TEXTURES, texture);
  for (i = 0; i < TEXTURES; i++) {
    image[i] = malloc((size_t)(sizes[i][2] * sizes[i][1] * 4));
    fillImage(i);
    glBindTexture(GL_TEXTURE_RECTANGLE_EXT, texture[i]);
    glPixelStorei(GL_UNPACK_CLIENT_STORAGE_APPLE, i != 2);
    glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_MAG_FILTER, filter);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, sizes[i][2]);
    glTexImage2D(GL_TEXTURE_RECTANGLE_EXT, 0, GL_RGBA8, sizes[i][0], sizes[i][1], 0, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, image[i]);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
  }
  glPixelStorei(GL_UNPACK_CLIENT_STORAGE_APPLE, 0);
  printf("renderer %s, picture 0x%lx, %d x %d, %u updates, seed %s\n", (const char *)glGetString(GL_RENDERER), (unsigned long)picture, W, H, updates, argv[2]);
  for (n = 0; n < updates; n++) {
    const int layers = 1 + (int)pick(6), refuse = n % 10 == 9 ? 1 + (int)pick(4) : 0;
    int at = refuse ? (int)pick((uint32_t)layers) : -1;
    if (pick(4) == 0) {                  /* change a part of a texture: through GL, and the copy without client storage too */
      const int t = (int)pick(TEXTURES), w = 1 + (int)pick((uint32_t)(sizes[t][0] - 1)), h = 1 + (int)pick((uint32_t)(sizes[t][1] - 1));
      static uint32_t part[200 * 140];
      int k;
      for (k = 0; k < w * h; k++) { const uint32_t a = pick(256); part[k] = a << 24 | pick(a + 1) << 16 | pick(a + 1) << 8 | pick(a + 1); }
      glBindTexture(GL_TEXTURE_RECTANGLE_EXT, texture[t]);
      glTexSubImage2D(GL_TEXTURE_RECTANGLE_EXT, 0, (GLint)pick((uint32_t)(sizes[t][0] - w + 1)), (GLint)pick((uint32_t)(sizes[t][1] - h + 1)), w, h,
                      GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, part);
      changed++;
    }
    for (i = 0; i < layers; i++) layer(i == at ? refuse : 0);
    if (refuse) odd++;
    glFinish();
  }
  printf("DONE %u updates, %u texture changes, %u with a drawing to refuse, error %u\n", updates, changed, odd, (unsigned)glGetError());
  CGLSetCurrentContext(NULL);
  CGLDestroyContext(context);
  return 0;
}
