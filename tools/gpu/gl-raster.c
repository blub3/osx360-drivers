/*
 * gl-raster.c
 * Known drawings for the measuring build of XenosGLD, part four (roadmap G-03, the reading part; 2026-12-04): where
 * GLEngine's state keeps what a rasterizer needs beyond what step 4.3 found (depth function and mask, depth range, clear
 * values, face culling, front face, polygon offset, stencil, blend equation and colour, line width, point size), and what
 * GLEngine does itself before a slot is called (face culling, flat shading, polygon offset, the depth range in the vertex).
 * Every drawing sets all of those fields to random values, is announced ("draw NUMBER GROUP name=value ..."; floats with a
 * point), drawn off-screen with renderer 0x20400 (GLRendererFloat, with a depth and a stencil buffer if the renderer gives
 * them) and ended with glFinish. Run through GL_RESOURCES with GLDriverXenosDraw; tools/gpu/gl-raster.py finds the fields.
 * Nothing here touches a GPU: Apple's software renderer draws everything.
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
static uint32_t random32 = 9090;
static unsigned number;
static CGLContextObj context;

static unsigned pick(unsigned limit) { random32 = random32 * 1664525u + 1013904223u; return (random32 >> 8) % limit; }

static void done(const char *group) {
  const GLenum e = glGetError();
  glFinish();
  if (e) { printf("FAIL draw %u %s: GL error 0x%x\n", number, group, (unsigned)e); exit(1); }
}

static const GLenum funcs[8] = {GL_NEVER, GL_LESS, GL_EQUAL, GL_LEQUAL, GL_GREATER, GL_NOTEQUAL, GL_GEQUAL, GL_ALWAYS};
static const GLenum stencilOps[8] = {GL_KEEP, GL_ZERO, GL_REPLACE, GL_INCR, GL_DECR, GL_INVERT, GL_INCR_WRAP, GL_DECR_WRAP};
static const GLenum equations[5] = {GL_FUNC_ADD, GL_FUNC_SUBTRACT, GL_FUNC_REVERSE_SUBTRACT, GL_MIN, GL_MAX};
static const GLenum cullModes[3] = {GL_FRONT, GL_BACK, GL_FRONT_AND_BACK};

/* Random values for every field; printed after "draw N group". Culling stays off unless the group turns it on. */
static void randomState(void) {
  const unsigned depthFunc = funcs[pick(8)], depthMask = pick(2), front = pick(2) ? GL_CW : GL_CCW, cullMode = cullModes[pick(3)];
  const float factor = (float)((int)pick(64) - 32) / 8, units = (float)((int)pick(64) - 32) / 4;
  const unsigned offsetFill = pick(2), offsetLine = pick(2), offsetPoint = pick(2);
  const unsigned stencilFunc = funcs[pick(8)], stencilRef = pick(256), stencilValueMask = pick(256), stencilWriteMask = pick(256);
  const unsigned sfail = stencilOps[pick(8)], dpfail = stencilOps[pick(8)], dppass = stencilOps[pick(8)], stencilOn = pick(2);
  const unsigned equation = equations[pick(5)], br = pick(256), bg = pick(256), bb = pick(256), ba = pick(256);
  const float lineWidth = (float)(1 + pick(16)) / 2, pointSize = (float)(1 + pick(16)) / 2;
  const float nearZ = (float)pick(128) / 256, farZ = (float)(128 + pick(128)) / 256;
  const unsigned depthOn = pick(2), dither = pick(2);
  glDepthFunc(depthFunc); glDepthMask((GLboolean)depthMask);
  if (depthOn) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
  glFrontFace(front); glCullFace(cullMode); glDisable(GL_CULL_FACE);
  glPolygonOffset(factor, units);
  if (offsetFill) glEnable(GL_POLYGON_OFFSET_FILL); else glDisable(GL_POLYGON_OFFSET_FILL);
  if (offsetLine) glEnable(GL_POLYGON_OFFSET_LINE); else glDisable(GL_POLYGON_OFFSET_LINE);
  if (offsetPoint) glEnable(GL_POLYGON_OFFSET_POINT); else glDisable(GL_POLYGON_OFFSET_POINT);
  glStencilFunc(stencilFunc, (GLint)stencilRef, stencilValueMask); glStencilMask(stencilWriteMask); glStencilOp(sfail, dpfail, dppass);
  if (stencilOn) glEnable(GL_STENCIL_TEST); else glDisable(GL_STENCIL_TEST);
  glBlendEquation(equation); glBlendColor((float)br / 255, (float)bg / 255, (float)bb / 255, (float)ba / 255);
  glLineWidth(lineWidth); glPointSize(pointSize);
  glDepthRange(nearZ, farZ);
  if (dither) glEnable(GL_DITHER); else glDisable(GL_DITHER);
  printf(" depthfunc=0x%x depthmask=%u depthon=%u front=0x%x cullmode=0x%x factor=%.4f units=%.4f offsetfill=%u offsetline=%u offsetpoint=%u"
         " stencilfunc=0x%x stencilref=%u stencilvaluemask=%u stencilwritemask=%u sfail=0x%x dpfail=0x%x dppass=0x%x stencilon=%u"
         " equation=0x%x blendr=%.6f blendg=%.6f blendb=%.6f blenda=%.6f linewidth=%.4f pointsize=%.4f near=%.6f far=%.6f dither=%u",
         depthFunc, depthMask, depthOn, front, cullMode, factor, units, offsetFill, offsetLine, offsetPoint, stencilFunc, stencilRef,
         stencilValueMask, stencilWriteMask, sfail, dpfail, dppass, stencilOn, equation, (float)br / 255, (float)bg / 255,
         (float)bb / 255, (float)ba / 255, lineWidth, pointSize, nearZ, farZ, dither);
}

/* A triangle at random places (window y from the top, glOrtho below), its corners' colours and z (-1 to 1) random; clockwise on
   the screen (y down) if cw, else counter-clockwise. */
static void triangle(int cw, int sameZ) {
  int x[3], y[3], i;
  float z[3];
  unsigned c[3][3];
  long area;
  do {
    for (i = 0; i < 3; i++) { x[i] = 5 + (int)pick(190); y[i] = 5 + (int)pick(140); }
    area = (long)(x[1] - x[0]) * (y[2] - y[0]) - (long)(x[2] - x[0]) * (y[1] - y[0]);
  } while (area == 0 || labs(area) < 200);
  if ((area > 0) != (cw != 0)) { int t = x[1]; x[1] = x[2]; x[2] = t; t = y[1]; y[1] = y[2]; y[2] = t; }
  for (i = 0; i < 3; i++) {
    z[i] = sameZ ? 0.25f : (float)((int)pick(256) - 128) / 128;
    c[i][0] = pick(256); c[i][1] = pick(256); c[i][2] = pick(256);
  }
  printf(" cw=%d", cw);
  for (i = 0; i < 3; i++)
    printf(" x%d=%d y%d=%d winy%d=%d z%d=%.6f r%d=%u g%d=%u b%d=%u", i, x[i], i, y[i], i, H - y[i], i, z[i], i, c[i][0], i, c[i][1], i, c[i][2]);
  printf("\n");
  glBegin(GL_TRIANGLES);
  for (i = 0; i < 3; i++) { glColor4ub((GLubyte)c[i][0], (GLubyte)c[i][1], (GLubyte)c[i][2], 255); glVertex3f((float)x[i], (float)y[i], z[i]); }
  glEnd();
}

int main(void) {
  CGLPixelFormatAttribute full[] = {kCGLPFAOffScreen, kCGLPFAColorSize, 32, kCGLPFAAlphaSize, 8, kCGLPFADepthSize, 32, kCGLPFAStencilSize, 8,
                                    kCGLPFARendererID, (CGLPixelFormatAttribute)0x20400, 0};
  CGLPixelFormatObj format = NULL;
  long count = 0, depthBits = 0, stencilBits = 0;
  int i;
  setvbuf(stdout, NULL, _IOLBF, 0);
  alarm(120);
  if (CGLChoosePixelFormat(full, &format, &count) || !format || CGLCreateContext(format, NULL, &context) || CGLSetCurrentContext(context) ||
      CGLSetOffScreen(context, W, H, W * 4, picture)) {
    printf("FAIL no context\n");
    return 1;
  }
  CGLDescribePixelFormat(format, 0, kCGLPFADepthSize, &depthBits);
  CGLDescribePixelFormat(format, 0, kCGLPFAStencilSize, &stencilBits);
  printf("renderer %s, picture 0x%lx, %d x %d, depth %ld bits, stencil %ld bits\n", (const char *)glGetString(GL_RENDERER),
         (unsigned long)picture, W, H, depthBits, stencilBits);
  glDrawBuffer(GL_FRONT_LEFT);
  glViewport(0, 0, W, H);
  glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, W, H, 0, -1, 1);
  glMatrixMode(GL_MODELVIEW); glLoadIdentity();
  glDisable(GL_TEXTURE_2D);

  number++;                                        /* 1: the start, so that every glFinish has its announcement */
  printf("draw %u start\n", number);
  glClearColor(0.25f, 0.5f, 0.75f, 1); glClearDepth(1); glClearStencil(0);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
  done("start");

  for (i = 0; i < 60; i++) {                       /* every field random, one triangle, culling off */
    number++;
    printf("draw %u raster", number);
    randomState();
    triangle((int)pick(2), 0);
    done("raster");
  }
  for (i = 0; i < 24; i++) {                       /* culling on: does GLEngine drop the culled side before any slot? */
    number++;
    printf("draw %u cull", number);
    randomState();
    glEnable(GL_CULL_FACE);
    {
      int cw = (int)pick(2);
      GLint front = 0, mode = 0;
      glGetIntegerv(GL_FRONT_FACE, &front); glGetIntegerv(GL_CULL_FACE_MODE, &mode);
      /* A triangle clockwise on the screen is clockwise in window coordinates (glOrtho's y flip maps object to window
         coordinates; the winding is judged in the window): front if front is GL_CW. (Build 9fbf61fe, run g03r, had this
         inverted; gl-raster.py applies the rule itself.) */
      {
        const int isFront = (cw && front == GL_CW) || (!cw && front == GL_CCW);
        const int culled = mode == GL_FRONT_AND_BACK || (mode == GL_FRONT && isFront) || (mode == GL_BACK && !isFront);
        printf(" culled=%d", culled);
      }
      triangle(cw, 0);
    }
    glDisable(GL_CULL_FACE);
    done("cull");
  }
  glDisable(GL_DEPTH_TEST); glDisable(GL_STENCIL_TEST); glDepthRange(0, 1);
  for (i = 0; i < 8; i++) {                        /* flat shading: are the vertex colours still different? */
    number++;
    glShadeModel(GL_FLAT);
    glDisable(GL_POLYGON_OFFSET_FILL);
    printf("draw %u flat", number);
    triangle((int)pick(2), 0);
    glShadeModel(GL_SMOOTH);
    done("flat");
  }
  for (i = 0; i < 12; i++) {                       /* polygon offset: is z in the vertex already moved? pairs of the same sloped
                                                      triangle, without and with the offset (factor only: the slope term is large) */
    static uint32_t pairSeed;
    static float factor;
    const int on = i & 1;
    if (!on) { factor = (float)(1 + pick(8)); pairSeed = random32; } else random32 = pairSeed;
    number++;
    glPolygonOffset(factor, 0);
    if (on) glEnable(GL_POLYGON_OFFSET_FILL); else glDisable(GL_POLYGON_OFFSET_FILL);
    printf("draw %u offset offsetfill=%d factor=%.4f", number, on, factor);
    triangle(1, 0);
    done("offset");
  }
  glDisable(GL_POLYGON_OFFSET_FILL);
  for (i = 0; i < 12; i++) {                       /* clear values and the mask */
    static const GLbitfield masks[4] = {GL_COLOR_BUFFER_BIT, GL_DEPTH_BUFFER_BIT, GL_STENCIL_BUFFER_BIT,
                                        GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT};
    const unsigned r = pick(256), g = pick(256), b = pick(256), a = pick(256), stencil = pick(256), mask = masks[i % 4];
    const float depth = (float)pick(256) / 256;
    number++;
    glClearColor((float)r / 255, (float)g / 255, (float)b / 255, (float)a / 255); glClearDepth(depth); glClearStencil((GLint)stencil);
    glDepthMask(GL_TRUE); glStencilMask(0xff);
    printf("draw %u clear clearr=%.6f clearg=%.6f clearb=%.6f cleara=%.6f cleardepth=%.6f clearstencil=%u mask=0x%x\n", number, (float)r / 255,
           (float)g / 255, (float)b / 255, (float)a / 255, depth, stencil, mask);
    glClear(mask);
    done("clear");
  }
  for (i = 0; i < 12; i++) {                       /* lines and points with their sizes */
    const int lines = i < 6;
    const float size = (float)(1 + pick(16)) / 2;
    number++;
    if (lines) glLineWidth(size); else glPointSize(size);
    printf("draw %u %s %s=%.4f\n", number, lines ? "lines" : "points", lines ? "linewidth" : "pointsize", size);
    glColor4ub(200, 100, 50, 255);
    glBegin(lines ? GL_LINES : GL_POINTS);
    glVertex2i(10 + i * 10, 20); glVertex2i(60 + i * 10, 90);
    glEnd();
    done(lines ? "lines" : "points");
  }
  printf("DONE %u drawings\n", number);
  return 0;
}
