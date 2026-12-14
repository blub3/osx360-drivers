/*
 * mip-floor.c (2026-12-14, decisions 41 condition 4 and 42): the chip's own choice of mip level, measured. A floor in perspective
 * in a GLUT window of 384 x 384, its texture 256 x 256 with all nine levels, each level one flat colour (GL_REPLACE,
 * GL_LINEAR_MIPMAP_NEAREST as Quake 3 sets it, GL_LINEAR magnification, GL_REPEAT), on a dark clear. The floor (y = -1)
 * is a trapezoid that fills the frustum to 1.2 times its width at every depth, so every vertex is in front of the eye and
 * within 2 in normalized coordinates (no clipping). Three poses: A, straight ahead; B, rolled 20 degrees about the view
 * axis and its texture coordinates turned 35 degrees in the floor's plane; C, rolled 45 degrees (decision 42: where the
 * specification's bounds on rho differ most). Twelve frames, frame n in pose "ABC"[(n - 1) % 3] (glClear, the floor as
 * one quad, glFinish), each read back from the back buffer with glReadPixels (rows from the bottom, GL_BGRA 8888_REV)
 * into OUTDIR/frame-n.raw, then swapped. Through the App GLD with "enter 3", frames 1 to 3 (one of each pose) are Apple's
 * renderer, the control, and frames 4 to 12 the GPU's; tools/gpu/mip-floor.py reads the colours back as levels and compares them with GL's rule, computed exactly from the
 * geometry printed in the "geometry" line.
 *
 * Build (G5): gcc -std=c99 -Wall -arch ppc -mmacosx-version-min=10.4 -isysroot /Developer/SDKs/MacOSX10.4u.sdk
 *   -framework OpenGL -framework GLUT -o mip-floor tools/gpu/mip-floor.c
 * Started from the console session (a wrapper application), not over SSH.   mip-floor OUTDIR
 * MIP_FLOOR_FBO=1 (the G5's reference run, where the screen saver may cover the window): the frames are drawn into a
 * framebuffer object of 384 x 384 (GL_EXT_framebuffer_object) and read from it; the window only holds the context.
 * Exit: 0 drawn, 1 a GL error or a file not written, 2 usage.
 */
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <GLUT/glut.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

enum { SIDE = 384, TEX = 256, LEVELS = 9, POSES = 3, FRAMES = 12 };

/* The levels' colours (R, G, B): far apart, none near the clear colour (32, 32, 32). mip-floor.py has the same table. */
static const unsigned char kColour[LEVELS][3] = {
  {255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {255, 255, 0}, {255, 0, 255}, {0, 255, 255}, {255, 255, 255}, {255, 128, 0}, {128, 0, 255}
};
/* The frustum (near 1), the floor (model y = -1, |x| up to kSpread times -z, z from -1.5 to -120), texture coordinates per
   model unit, turned by kTurn degrees in the floor's plane, and the poses' roll (degrees, glRotatef(roll, 0, 0, 1)). */
static const double kHalf = 0.6, kNear = 1, kFar = 300, kSpread = 0.72, kZnear = -1.5, kZfar = -120, kScale = 0.5;
static const double kTurn[POSES] = {0, 35, 0}, kRoll[POSES] = {0, 20, 45};

static void corner(int pose, double x, double z) {
  const double a = kTurn[pose] * 3.14159265358979323846 / 180;
  glTexCoord2d((x * cos(a) - z * sin(a)) * kScale, (x * sin(a) + z * cos(a)) * kScale);
  glVertex3d(x, -1, z);
}

static const char *outDir;
static uint32_t pixels[SIDE * SIDE];
static unsigned char level[TEX * TEX * 4];
static int failures, fbo;

static void drawPose(int pose) {
  glClearColor(32 / 255.0f, 32 / 255.0f, 32 / 255.0f, 1);
  glClear(GL_COLOR_BUFFER_BIT);
  glMatrixMode(GL_PROJECTION);
  glLoadIdentity();
  glFrustum(-kHalf, kHalf, -kHalf, kHalf, kNear, kFar);
  glMatrixMode(GL_MODELVIEW);
  glLoadIdentity();
  glRotatef((float)kRoll[pose], 0, 0, 1);
  glEnable(GL_TEXTURE_2D);
  glColor4f(1, 1, 1, 1);
  glBegin(GL_QUADS);
  corner(pose, kSpread * kZnear, kZnear);
  corner(pose, -kSpread * kZnear, kZnear);
  corner(pose, -kSpread * kZfar, kZfar);
  corner(pose, kSpread * kZfar, kZfar);
  glEnd();
}

static void frames(int value) {
  int n;
  GLenum error;
  (void)value;
  if (getenv("MIP_FLOOR_FBO") != NULL && *getenv("MIP_FLOOR_FBO")) {
    GLuint frame, colour;
    glGenFramebuffersEXT(1, &frame);
    glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, frame);
    glGenRenderbuffersEXT(1, &colour);
    glBindRenderbufferEXT(GL_RENDERBUFFER_EXT, colour);
    glRenderbufferStorageEXT(GL_RENDERBUFFER_EXT, GL_RGBA8, SIDE, SIDE);
    glFramebufferRenderbufferEXT(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT, GL_RENDERBUFFER_EXT, colour);
    if (glCheckFramebufferStatusEXT(GL_FRAMEBUFFER_EXT) != GL_FRAMEBUFFER_COMPLETE_EXT) {
      printf("ERROR framebuffer object not complete\n");
      printf("FAIL\n");
      exit(1);
    }
    glViewport(0, 0, SIDE, SIDE);
    fbo = 1;
    printf("framebuffer object %d x %d\n", SIDE, SIDE);
  }
  for (n = 1; n <= FRAMES; n++) {
    const int pose = (n - 1) % POSES;
    char path[1024];
    FILE *file;
    drawPose(pose);
    glFinish();
    glReadPixels(0, 0, SIDE, SIDE, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, pixels);
    if ((error = glGetError()) != 0) { printf("ERROR frame %d GL 0x%x\n", n, (unsigned)error); failures++; }
    snprintf(path, sizeof path, "%s/frame-%d.raw", outDir, n);
    file = fopen(path, "wb");
    if (file == NULL || fwrite(pixels, 4, SIDE * SIDE, file) != SIDE * SIDE) { printf("ERROR writing %s\n", path); failures++; }
    if (file) fclose(file);
    printf("frame %d pose %c written\n", n, 'A' + pose);
    glutSwapBuffers();
  }
  printf("%s\n", failures ? "FAIL" : "PASS");
  exit(failures != 0);
}

static void display(void) { }

int main(int argc, char **argv) {
  int one = 1, k;
  GLuint name;
  if (argc != 2) return 2;
  outDir = argv[1];
  setvbuf(stdout, NULL, _IOLBF, 0);
  glutInit(&one, argv);
  glutInitDisplayMode(GLUT_RGBA | GLUT_ALPHA | GLUT_DOUBLE | GLUT_DEPTH);
  glutInitWindowSize(SIDE, SIDE);
  glutInitWindowPosition(1400, 560);
  glutCreateWindow("mip-floor");
  printf("renderer %s\n", (const char *)glGetString(GL_RENDERER));
  printf("geometry side %d tex %d levels %d half %g near %g far %g spread %g znear %g zfar %g scale %g turnA %g rollA %g turnB %g rollB %g"
         " turnC %g rollC %g\n", SIDE, TEX, LEVELS, kHalf, kNear, kFar, kSpread, kZnear, kZfar, kScale, kTurn[0], kRoll[0], kTurn[1],
         kRoll[1], kTurn[2], kRoll[2]);
  glGenTextures(1, &name);
  glBindTexture(GL_TEXTURE_2D, name);
  for (k = 0; k < LEVELS; k++) {
    const int side = TEX >> k;
    int i;
    for (i = 0; i < side * side; i++) {
      level[4 * i] = kColour[k][0]; level[4 * i + 1] = kColour[k][1]; level[4 * i + 2] = kColour[k][2]; level[4 * i + 3] = 255;
    }
    glTexImage2D(GL_TEXTURE_2D, k, GL_RGBA8, side, side, 0, GL_RGBA, GL_UNSIGNED_BYTE, level);
  }
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
  glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
  glutDisplayFunc(display);
  glutTimerFunc(1500, frames, 0);   /* let the window come up first */
  glutMainLoop();
  return 1;
}
