/*
 * gl-persp.c
 * Known drawings for the measuring build of XenosGLD, part five (roadmap G-03, the reading part, 2026-12-04): what GLEngine
 * puts into a vertex under a perspective projection (is +0x0c w, 1/w or 1?), and whether Apple's software renderer
 * interpolates colours with perspective correction. 16 drawings, each one triangle under glFrustum with random corners,
 * announced with each corner's clip coordinates as GL computes them ("draw N persp xc0=... wc0=..."); then one quad slanted
 * in depth, red at its near edge and blue at its far edge, whose pixel on the screen's middle row is printed together with
 * what affine and perspective-correct interpolation would give there. Drawn off-screen with renderer 0x20400, glFinish after
 * each. Run through GL_RESOURCES with GLDriverXenosDraw; tools/gpu/gl-persp.py reads the recording. No GPU is involved.
 * Exit: 0 drawn, 1 a GL or CGL error.
 */
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { W = 200, H = 150 };
static uint32_t picture[W * H];
static uint32_t random32 = 777;
static unsigned number;

static unsigned pick(unsigned limit) { random32 = random32 * 1664525u + 1013904223u; return (random32 >> 8) % limit; }

static void done(const char *group) {
  const GLenum e = glGetError();
  glFinish();
  if (e) { printf("FAIL draw %u %s: GL error 0x%x\n", number, group, (unsigned)e); exit(1); }
}

/* The projection glFrustum(-1, 1, -0.75, 0.75, 1, 10) times a point (x, y, z, 1) of eye space. */
static void project(double x, double y, double z, double clip[4]) {
  const double l = -1, r = 1, b = -0.75, t = 0.75, n = 1, f = 10;
  clip[0] = 2 * n / (r - l) * x + (r + l) / (r - l) * z;
  clip[1] = 2 * n / (t - b) * y + (t + b) / (t - b) * z;
  clip[2] = -(f + n) / (f - n) * z - 2 * f * n / (f - n);
  clip[3] = -z;
}

int main(void) {
  CGLPixelFormatAttribute list[] = {kCGLPFAOffScreen, kCGLPFAColorSize, 32, kCGLPFAAlphaSize, 8, kCGLPFARendererID, (CGLPixelFormatAttribute)0x20400, 0};
  CGLPixelFormatObj format = NULL;
  CGLContextObj context;
  long count = 0;
  int i, k;
  setvbuf(stdout, NULL, _IOLBF, 0);
  alarm(60);
  if (CGLChoosePixelFormat(list, &format, &count) || !format || CGLCreateContext(format, NULL, &context) || CGLSetCurrentContext(context) ||
      CGLSetOffScreen(context, W, H, W * 4, picture)) {
    printf("FAIL no context\n");
    return 1;
  }
  printf("renderer %s, %d x %d\n", (const char *)glGetString(GL_RENDERER), W, H);
  glDrawBuffer(GL_FRONT_LEFT);
  glViewport(0, 0, W, H);
  glMatrixMode(GL_PROJECTION); glLoadIdentity(); glFrustum(-1, 1, -0.75, 0.75, 1, 10);
  glMatrixMode(GL_MODELVIEW); glLoadIdentity();
  glDisable(GL_DITHER); glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE); glShadeModel(GL_SMOOTH);
  number++;
  printf("draw %u start\n", number);
  glClearColor(0, 0, 0, 1);
  glClear(GL_COLOR_BUFFER_BIT);
  done("start");
  for (i = 0; i < 16; i++) {                       /* triangles well inside the frustum: GLEngine does not clip them */
    double eye[3][3], clip[4];
    number++;
    printf("draw %u persp", number);
    for (k = 0; k < 3; k++) {
      eye[k][2] = -(1.5 + (double)pick(700) / 100);          /* z from -1.5 to -8.5 */
      eye[k][0] = ((double)pick(1001) / 1000 - 0.5) * -eye[k][2] * 0.9;
      eye[k][1] = ((double)pick(1001) / 1000 - 0.5) * -eye[k][2] * 0.7;
      project(eye[k][0], eye[k][1], eye[k][2], clip);
      printf(" xc%d=%.6f yc%d=%.6f zc%d=%.6f wc%d=%.6f", k, clip[0], k, clip[1], k, clip[2], k, clip[3]);
    }
    printf("\n");
    glBegin(GL_TRIANGLES);
    for (k = 0; k < 3; k++) { glColor3ub((GLubyte)pick(256), (GLubyte)pick(256), (GLubyte)pick(256)); glVertex3d(eye[k][0], eye[k][1], eye[k][2]); }
    glEnd();
    done("persp");
  }
  {                                                /* a floor quad (y = -1) from z = -1.5 (red) to z = -9 (blue) */
    const double zn = -1.5, zf = -9, half = 0.6;
    double cn[4], cf[4];
    number++;
    glClear(GL_COLOR_BUFFER_BIT);
    printf("draw %u slant\n", number);
    glBegin(GL_QUADS);
    glColor3ub(255, 0, 0); glVertex3d(-half * -zn, -1, zn); glVertex3d(half * -zn, -1, zn);
    glColor3ub(0, 0, 255); glVertex3d(half * -zf, -1, zf); glVertex3d(-half * -zf, -1, zf);
    glEnd();
    done("slant");
    project(0, -1, zn, cn);
    project(0, -1, zf, cf);
    {
      /* GL rows from the bottom: the near edge's and the far edge's; half way between them on the screen the eye-space
         fraction is (s / |zf|) / ((1 - s) / |zn| + s / |zf|) with s = 1/2. The picture's memory order (first row at the top
         or at the bottom) is not known here, so both rows are printed. */
      const double yn = (cn[1] / cn[3] + 1) / 2 * H, yf = (cf[1] / cf[3] + 1) / 2 * H, ymid = (yn + yf) / 2;
      const double s = 0.5, persp = (s / -zf) / ((1 - s) / -zn + s / -zf);
      const int row = (int)ymid;
      const uint32_t bottomFirst = picture[row * W + W / 2], topFirst = picture[(H - 1 - row) * W + W / 2];
      printf("slant near row %.2f far row %.2f middle row %d: pixel %08x (rows from the bottom) %08x (rows from the top); "
             "affine red %.1f, perspective-correct red %.1f\n", yn, yf, row, bottomFirst, topFirst, 255 * (1 - s), 255 * (1 - persp));
    }
  }
  printf("DONE %u drawings\n", number);
  return 0;
}
