/*
 * gl-rect.c
 * Known drawings for the measuring build of XenosGLD, part seven (roadmap G-05, rectangle textures; 2026-12-04): what GLEngine
 * keeps of a GL_TEXTURE_RECTANGLE_EXT texture when a drawing slot is called. Questions: the unit's target word (4 was seen in
 * step 4.3) and where the state points to the container (4dfc was seen); whether the container's fields (wrap modes, filters,
 * border colour, internal format, level 0's record: size, row, format, type, picture) stand where gl-tex found them for 2D
 * textures; what GLEngine keeps for each source format and type; and whether the texture coordinates in the vertex (+0x80) are
 * in texels, as the application gives them, or divided by the size.
 *
 * As gl-tex (same sources, internal formats, environment modes, client storage one in three), but: sizes 1 to 100 (not powers
 * of two), one level, wrap modes GL_CLAMP, GL_CLAMP_TO_EDGE and GL_CLAMP_TO_BORDER only (the ones GL allows for rectangles),
 * nearest or linear filters, coordinates in texels (-1/4 to 5/4 of the size, eighths), a texture matrix one in three (in
 * texels). Then partial updates (group "sub") of one 60 x 30 rectangle texture. Drawn off-screen with renderer 0x20400
 * (GLRendererFloat), glFinish after each. Run through GL_RESOURCES with GLDriverXenosDraw; tools/gpu/gl-rect.py reads the
 * recording. Nothing here touches a GPU. Exit: 0 drawn, 1 a GL or CGL error.
 */
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifndef GL_UNPACK_CLIENT_STORAGE_APPLE
#define GL_UNPACK_CLIENT_STORAGE_APPLE 0x85B2
#endif
#ifndef GL_TEXTURE_RECTANGLE_EXT
#define GL_TEXTURE_RECTANGLE_EXT 0x84F5
#endif
#ifndef GL_CLAMP_TO_BORDER
#define GL_CLAMP_TO_BORDER 0x812D
#endif

enum { W = 200, H = 150, kDrawings = 120, kSubs = 12 };
static uint32_t picture[W * H];
static uint32_t random32 = 6161;
static unsigned number;

static unsigned pick(unsigned limit) { random32 = random32 * 1664525u + 1013904223u; return (random32 >> 8) % limit; }

static void done(const char *group) {
  const GLenum e = glGetError();
  glFinish();
  if (e) { printf("FAIL draw %u %s: GL error 0x%x\n", number, group, (unsigned)e); exit(1); }
}

/* Source format, type and bytes per pixel. */
static const struct { GLenum format, type; unsigned bytes; } sources[] = {
  {GL_RGBA, GL_UNSIGNED_BYTE, 4}, {GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, 4}, {GL_BGRA, GL_UNSIGNED_BYTE, 4},
  {GL_RGBA, GL_UNSIGNED_INT_8_8_8_8, 4}, {GL_RGB, GL_UNSIGNED_BYTE, 3}, {GL_LUMINANCE, GL_UNSIGNED_BYTE, 1},
  {GL_ALPHA, GL_UNSIGNED_BYTE, 1}, {GL_LUMINANCE_ALPHA, GL_UNSIGNED_BYTE, 2}, {GL_RGB, GL_UNSIGNED_SHORT_5_6_5, 2},
  {GL_BGRA, GL_UNSIGNED_SHORT_1_5_5_5_REV, 2}, {GL_BGRA, GL_UNSIGNED_SHORT_4_4_4_4_REV, 2}, {GL_RGBA, GL_FLOAT, 16}};
enum { kSources = sizeof sources / sizeof sources[0] };
static const GLenum internals[] = {GL_RGBA8, GL_RGB8, GL_RGBA, GL_RGB, GL_LUMINANCE8, GL_ALPHA8, GL_LUMINANCE8_ALPHA8,
                                   GL_INTENSITY8, GL_RGB5, GL_RGB5_A1, GL_RGBA4, 4, 3};
enum { kInternals = sizeof internals / sizeof internals[0] };
static const GLenum wraps[3] = {GL_CLAMP, GL_CLAMP_TO_EDGE, GL_CLAMP_TO_BORDER};
static const GLenum filters[2] = {GL_NEAREST, GL_LINEAR};
static const GLenum envModes[5] = {GL_REPLACE, GL_MODULATE, GL_DECAL, GL_BLEND, GL_ADD};

static void *keep[kDrawings + 1];        /* client storage pictures, freed after their drawing */

/* A random picture of w x h pixels with rows padded to the alignment. */
static void *image(unsigned w, unsigned h, unsigned bytes, unsigned align) {
  const unsigned row = (w * bytes + align - 1) / align * align;
  uint8_t *p = malloc(row * h + 16);
  unsigned i;
  for (i = 0; i < row * h; i++) p[i] = (uint8_t)pick(256);
  if (bytes == 16) {                       /* floats from 0 to 1 */
    float *f = (float *)p;
    for (i = 0; i < w * h * 4; i++) f[i] = (float)pick(256) / 255;
  }
  return p;
}

/* A quad with texture coordinates in texels of a w x h texture: from -1/4 to 5/4 of the size, in eighths. */
static void quad(unsigned w, unsigned h) {
  const int x0 = (int)pick(W / 2), y0 = (int)pick(H / 2), x1 = x0 + 8 + (int)pick(W / 2), y1 = y0 + 8 + (int)pick(H / 2);
  const float s0 = (float)((int)pick(41) - 10) / 32 * (float)w, t0 = (float)((int)pick(41) - 10) / 32 * (float)h;
  const float s1 = (float)((int)pick(41) - 10) / 32 * (float)w, t1 = (float)((int)pick(41) - 10) / 32 * (float)h;
  printf(" x0=%d y0=%d x1=%d y1=%d s0=%.4f t0=%.4f s1=%.4f t1=%.4f\n", x0, y0, x1, y1, s0, t0, s1, t1);
  glBegin(GL_QUADS);
  glTexCoord2f(s0, t0); glVertex2i(x0, y0);
  glTexCoord2f(s1, t0); glVertex2i(x1, y0);
  glTexCoord2f(s1, t1); glVertex2i(x1, y1);
  glTexCoord2f(s0, t1); glVertex2i(x0, y1);
  glEnd();
}

int main(void) {
  CGLPixelFormatAttribute list[] = {kCGLPFAOffScreen, kCGLPFAColorSize, 32, kCGLPFAAlphaSize, 8, kCGLPFARendererID, (CGLPixelFormatAttribute)0x20400, 0};
  CGLPixelFormatObj format = NULL;
  CGLContextObj context;
  long count = 0;
  unsigned i;
  setvbuf(stdout, NULL, _IOLBF, 0);
  alarm(300);
  if (CGLChoosePixelFormat(list, &format, &count) || !format || CGLCreateContext(format, NULL, &context) || CGLSetCurrentContext(context) ||
      CGLSetOffScreen(context, W, H, W * 4, picture)) {
    printf("FAIL no context\n");
    return 1;
  }
  printf("renderer %s, version %s, %d x %d\n", (const char *)glGetString(GL_RENDERER), (const char *)glGetString(GL_VERSION), W, H);
  glDrawBuffer(GL_FRONT_LEFT);
  glViewport(0, 0, W, H);
  glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, W, H, 0, -1, 1);
  glMatrixMode(GL_MODELVIEW); glLoadIdentity();
  glDisable(GL_DITHER); glDisable(GL_DEPTH_TEST);
  number++;
  printf("draw %u start\n", number);
  glClearColor(0, 0, 0, 1);
  glClear(GL_COLOR_BUFFER_BIT);
  done("start");
  glEnable(GL_TEXTURE_RECTANGLE_EXT);
  for (i = 0; i < kDrawings; i++) {
    const unsigned w = 1 + pick(100), h = 1 + pick(100);
    const unsigned src = pick(kSources), internal = internals[pick(kInternals)];
    const unsigned client = pick(3) == 0, align = pick(2) ? 4 : 1;
    const unsigned wraps_ = wraps[pick(3)], wrapt = wraps[pick(3)], mag = filters[pick(2)], minf = filters[pick(2)];
    const unsigned br = pick(256), bg = pick(256), bb = pick(256), ba = pick(256), env = envModes[pick(5)];
    const unsigned matrix = pick(3) == 0;
    const float ms = (float)(1 + pick(8)) / 4, mt = (float)((int)pick(9) - 4) / 4;
    const float cr = (float)pick(256) / 255, cg = (float)pick(256) / 255, cb = (float)pick(256) / 255, ca = (float)pick(256) / 255;
    GLuint name;
    GLint got[4];
    void *p;
    number++;
    printf("draw %u tex w=%u h=%u levels=1 format=0x%x type=0x%x internal=0x%x client=%u align=%u wraps=0x%x wrapt=0x%x min=0x%x mag=0x%x"
           " borderr=%.6f borderg=%.6f borderb=%.6f bordera=%.6f env=0x%x matrix=%u ms=%.4f mt=%.4f cr=%.6f cg=%.6f cb=%.6f ca=%.6f",
           number, w, h, (unsigned)sources[src].format, (unsigned)sources[src].type, internal, client, align, wraps_, wrapt, minf, mag,
           (float)br / 255, (float)bg / 255, (float)bb / 255, (float)ba / 255, env, matrix, ms, mt, cr, cg, cb, ca);
    glGenTextures(1, &name);
    glBindTexture(GL_TEXTURE_RECTANGLE_EXT, name);
    glPixelStorei(GL_UNPACK_ALIGNMENT, (GLint)align);
    glPixelStorei(GL_UNPACK_CLIENT_STORAGE_APPLE, (GLint)client);
    p = image(w, h, sources[src].bytes, align);
    printf(" addr0=0x%lx", (unsigned long)p);
    glTexImage2D(GL_TEXTURE_RECTANGLE_EXT, 0, (GLint)internal, (GLsizei)w, (GLsizei)h, 0, sources[src].format, sources[src].type, p);
    if (client) keep[i] = p; else free(p);
    glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_WRAP_S, (GLint)wraps_);
    glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_WRAP_T, (GLint)wrapt);
    glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_MIN_FILTER, (GLint)minf);
    glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_MAG_FILTER, (GLint)mag);
    {
      const GLfloat border[4] = {(float)br / 255, (float)bg / 255, (float)bb / 255, (float)ba / 255};
      glTexParameterfv(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_BORDER_COLOR, border);
    }
    printf(" paramerr=0x%x", (unsigned)glGetError());     /* a parameter this renderer does not take: recorded, not fatal */
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, (GLint)env);
    glMatrixMode(GL_TEXTURE); glLoadIdentity();
    if (matrix) { glTranslatef(mt * (float)w, -mt * (float)h, 0); glScalef(ms, ms * 2, 1); }
    glMatrixMode(GL_MODELVIEW);
    glColor4f(cr, cg, cb, ca);
    glGetTexLevelParameteriv(GL_TEXTURE_RECTANGLE_EXT, 0, GL_TEXTURE_RED_SIZE, got);
    glGetTexLevelParameteriv(GL_TEXTURE_RECTANGLE_EXT, 0, GL_TEXTURE_ALPHA_SIZE, got + 1);
    glGetTexLevelParameteriv(GL_TEXTURE_RECTANGLE_EXT, 0, GL_TEXTURE_LUMINANCE_SIZE, got + 2);
    glGetTexLevelParameteriv(GL_TEXTURE_RECTANGLE_EXT, 0, GL_TEXTURE_INTENSITY_SIZE, got + 3);
    printf(" redbits=%d alphabits=%d lumbits=%d intbits=%d", (int)got[0], (int)got[1], (int)got[2], (int)got[3]);
    quad(w, h);
    done("tex");
    glDeleteTextures(1, &name);
    free(keep[i]);
    keep[i] = NULL;
  }
  glMatrixMode(GL_TEXTURE); glLoadIdentity(); glMatrixMode(GL_MODELVIEW);
  {                                        /* partial updates of one 60 x 30 RGBA8 rectangle texture (BGRA, 8888_REV source) */
    GLuint name;
    void *p = image(60, 30, 4, 4);
    glGenTextures(1, &name);
    glBindTexture(GL_TEXTURE_RECTANGLE_EXT, name);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glPixelStorei(GL_UNPACK_CLIENT_STORAGE_APPLE, 0);
    glTexImage2D(GL_TEXTURE_RECTANGLE_EXT, 0, GL_RGBA8, 60, 30, 0, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, p);
    free(p);
    glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
    for (i = 0; i < kSubs; i++) {
      const unsigned x = pick(60), y = pick(30), w = 1 + pick(60 - x), h = 1 + pick(30 - y);
      number++;
      printf("draw %u sub x=%u y=%u w=%u h=%u", number, x, y, w, h);
      p = image(w, h, 4, 4);
      glTexSubImage2D(GL_TEXTURE_RECTANGLE_EXT, 0, (GLint)x, (GLint)y, (GLsizei)w, (GLsizei)h, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, p);
      free(p);
      quad(60, 30);
      done("sub");
    }
    glDeleteTextures(1, &name);
  }
  printf("DONE %u drawings\n", number);
  return 0;
}
