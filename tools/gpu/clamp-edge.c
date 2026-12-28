/*
 * clamp-edge.c (2026-12-14, App GLD r42): GL_CLAMP with linear filtering at a texture's edges, for the fetch constant's clamp
 * mode 4 ("clamp to halfway", Xenia's name) and its border colour. A window of 256 x 256, one quad over all of it with
 * texture coordinates from -0.5 to 1.5 in s and t, a 4 x 4 RGBA texture of opaque colours (magnified: 32 pixels a texel),
 * GL_LINEAR for both filters, GL_CLAMP in s and t, GL_REPLACE. Three kinds of frame:
 *   1  border (0, 0, 0, 0): beside an edge GL gives half the edge texel and half the border
 *   2  as 1 with the alpha test GL_GREATER 0.75: beside an edge GL's alpha is 0.5 (killed: the clear colour shows); with a
 *      hardware black of alpha 1 it would be 1 (drawn), so the picture tells the black's alpha without reading alpha back
 *   3  border (1, 1, 1, 1)
 * drawn in the order 1 2 3 1 2 3 (through the App GLD with "enter 3": the first three Apple's renderer, the control, the
 * last three the GPU's), each read back with glReadPixels (rows from the bottom, GL_BGRA 8888_REV) into OUTDIR/frame-n.raw.
 * tools/gpu/clamp-edge.py compares them with GL's rule.
 *
 * Build (G5): gcc -std=c99 -Wall -arch ppc -mmacosx-version-min=10.4 -isysroot /Developer/SDKs/MacOSX10.4u.sdk
 *   -framework OpenGL -framework GLUT -o clamp-edge tools/gpu/clamp-edge.c
 * Started from the console session (a wrapper application), not over SSH.   clamp-edge OUTDIR
 * CLAMP_EDGE_FBO=1 (the G5's reference run, where the screen saver may cover the window): the frames are drawn into a
 * framebuffer object of 256 x 256 (GL_EXT_framebuffer_object) and read from it; the window only holds the context.
 * Exit: 0 drawn, 1 a GL error or a file not written, 2 usage.
 */
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <GLUT/glut.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

enum { SIDE = 256, TEX = 4, FRAMES = 6 };

/* The texels (R, G, B) by row from t = 0; all opaque. clamp-edge.py has the same table. */
static const unsigned char kTexel[TEX * TEX][3] = {
  {200, 40, 40}, {40, 200, 40}, {40, 40, 200}, {200, 200, 40},
  {200, 40, 200}, {40, 200, 200}, {120, 120, 120}, {240, 160, 80},
  {80, 160, 240}, {160, 80, 240}, {240, 80, 160}, {100, 220, 60},
  {60, 100, 220}, {220, 60, 100}, {180, 180, 180}, {20, 120, 220}
};

static const char *outDir;
static uint32_t pixels[SIDE * SIDE];
static int failures;

static void draw(int kind) {
  const GLfloat black[4] = {0, 0, 0, 0}, white[4] = {1, 1, 1, 1};
  glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, kind == 3 ? white : black);
  glClearColor(16 / 255.0f, 32 / 255.0f, 48 / 255.0f, 1);
  glClear(GL_COLOR_BUFFER_BIT);
  if (kind == 2) {
    glEnable(GL_ALPHA_TEST);
    glAlphaFunc(GL_GREATER, 0.75f);
  } else glDisable(GL_ALPHA_TEST);
  glEnable(GL_TEXTURE_2D);
  glBegin(GL_QUADS);
  glTexCoord2f(-0.5f, -0.5f); glVertex2f(-1, -1);
  glTexCoord2f(1.5f, -0.5f); glVertex2f(1, -1);
  glTexCoord2f(1.5f, 1.5f); glVertex2f(1, 1);
  glTexCoord2f(-0.5f, 1.5f); glVertex2f(-1, 1);
  glEnd();
}

static void frames(int value) {
  int n;
  GLenum error;
  (void)value;
  if (getenv("CLAMP_EDGE_FBO") != NULL && *getenv("CLAMP_EDGE_FBO")) {
    GLuint frame, colour;
    glGenFramebuffersEXT(1, &frame);
    glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, frame);
    glGenRenderbuffersEXT(1, &colour);
    glBindRenderbufferEXT(GL_RENDERBUFFER_EXT, colour);
    glRenderbufferStorageEXT(GL_RENDERBUFFER_EXT, GL_RGBA8, SIDE, SIDE);
    glFramebufferRenderbufferEXT(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT, GL_RENDERBUFFER_EXT, colour);
    if (glCheckFramebufferStatusEXT(GL_FRAMEBUFFER_EXT) != GL_FRAMEBUFFER_COMPLETE_EXT) {
      printf("ERROR framebuffer object not complete\nFAIL\n");
      exit(1);
    }
    glViewport(0, 0, SIDE, SIDE);
    printf("framebuffer object %d x %d\n", SIDE, SIDE);
  }
  for (n = 1; n <= FRAMES; n++) {
    const int kind = (n - 1) % 3 + 1;
    char path[1024];
    FILE *file;
    draw(kind);
    glFinish();
    glReadPixels(0, 0, SIDE, SIDE, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, pixels);
    if ((error = glGetError()) != 0) { printf("ERROR frame %d GL 0x%x\n", n, (unsigned)error); failures++; }
    snprintf(path, sizeof path, "%s/frame-%d.raw", outDir, n);
    file = fopen(path, "wb");
    if (file == NULL || fwrite(pixels, 4, SIDE * SIDE, file) != SIDE * SIDE) { printf("ERROR writing %s\n", path); failures++; }
    if (file) fclose(file);
    printf("frame %d kind %d written\n", n, kind);
    glutSwapBuffers();
  }
  printf("%s\n", failures ? "FAIL" : "PASS");
  exit(failures != 0);
}

static void display(void) { }

int main(int argc, char **argv) {
  int one = 1, i;
  GLuint name;
  unsigned char texels[TEX * TEX * 4];
  if (argc != 2) return 2;
  outDir = argv[1];
  setvbuf(stdout, NULL, _IOLBF, 0);
  glutInit(&one, argv);
  glutInitDisplayMode(GLUT_RGBA | GLUT_ALPHA | GLUT_DOUBLE | GLUT_DEPTH);
  glutInitWindowSize(SIDE, SIDE);
  glutInitWindowPosition(1400, 560);
  glutCreateWindow("clamp-edge");
  printf("renderer %s\n", (const char *)glGetString(GL_RENDERER));
  printf("geometry side %d tex %d s0 -0.5 s1 1.5\n", SIDE, TEX);
  for (i = 0; i < TEX * TEX; i++) {
    texels[4 * i] = kTexel[i][0]; texels[4 * i + 1] = kTexel[i][1]; texels[4 * i + 2] = kTexel[i][2]; texels[4 * i + 3] = 255;
  }
  glGenTextures(1, &name);
  glBindTexture(GL_TEXTURE_2D, name);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, TEX, TEX, 0, GL_RGBA, GL_UNSIGNED_BYTE, texels);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
  glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
  glMatrixMode(GL_PROJECTION);
  glLoadIdentity();
  glMatrixMode(GL_MODELVIEW);
  glLoadIdentity();
  glutDisplayFunc(display);
  glutTimerFunc(1500, frames, 0);   /* let the window come up first */
  glutMainLoop();
  return 1;
}
