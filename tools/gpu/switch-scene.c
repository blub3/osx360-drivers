/*
 * switch-scene.c (2026-12-14, App GLD r45, decision 48 b): a scene of many shader switches, for the console check of the GLD's
 * own word cuts ("programs shared": RGB batches on the RGBA program; "constants keep": the fragment constants not sent again
 * after a shader switch when unchanged). A window of 256 x 256, a grid of 8 x 8 quads of 32 x 32 pixels, each with one of four
 * textures (8 x 8: RGB, RGBA with alpha varying, LUMINANCE, a second RGB), an environment mode (REPLACE, MODULATE, DECAL,
 * BLEND, ADD; DECAL never on LUMINANCE, where GL leaves it undefined) and a vertex colour, chosen by the quad's place and the
 * frame's kind so that nearly every quad switches the shaders; the environment colour changes only every eight quads, so
 * most switches come with unchanged constants. GL_NEAREST, 4 pixels a texel, pixel centres never on a texel's edge. Rows 1
 * and 5 blend on the source alpha (SRC_ALPHA, ONE_MINUS_SRC_ALPHA), rows 3 and 7 have the alpha test GREATER 0.4, the
 * others neither: the texture's alpha reaches the picture's colours (the lead's check on row 158).
 *   kind 1, 2, 3: three assignments of texture and mode to the quads
 * drawn in the order 1 2 3 1 2 3 (through the App GLD with "enter 3": the first three Apple's renderer, the control, the
 * last three the GPU's), each read back with glReadPixels (rows from the bottom, GL_BGRA 8888_REV) into OUTDIR/frame-n.raw.
 * tools/gpu/switch-scene.py compares the GPU's frames with Apple's, and the GPU's frames of two runs (a part on and off).
 *
 * Build (G5): gcc -std=c99 -Wall -arch ppc -mmacosx-version-min=10.4 -isysroot /Developer/SDKs/MacOSX10.4u.sdk
 *   -framework OpenGL -framework GLUT -o switch-scene tools/gpu/switch-scene.c
 * Started from the console session (a wrapper application), not over SSH.   switch-scene OUTDIR
 * SWITCH_SCENE_FBO=1 (a reference run on the G5): the frames are drawn into a framebuffer object of 256 x 256.
 * Exit: 0 drawn, 1 a GL error or a file not written, 2 usage.
 */
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <GLUT/glut.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#ifndef GL_ADD
#define GL_ADD 0x0104
#endif

enum { SIDE = 256, GRID = 8, TEX = 8, TEXTURES = 4, FRAMES = 6 };

static const char *outDir;
static uint32_t pixels[SIDE * SIDE];
static GLuint names[TEXTURES];
static int failures;

/* A texel's 8-bit value from its place and a channel: a fixed pattern, no randomness (switch-scene.py needs none of it). */
static unsigned char texel(int texture, int x, int y, int channel) { return (unsigned char)((x * 37 + y * 59 + channel * 83 + texture * 101) % 251); }

static void makeTextures(void) {
  static const GLenum internal[TEXTURES] = {GL_RGB8, GL_RGBA8, GL_LUMINANCE8, GL_RGB8};
  static const GLenum format[TEXTURES] = {GL_RGB, GL_RGBA, GL_LUMINANCE, GL_RGB};
  static const int channels[TEXTURES] = {3, 4, 1, 3};
  unsigned char data[TEX * TEX * 4];
  int t, x, y, c;
  glGenTextures(TEXTURES, names);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  for (t = 0; t < TEXTURES; t++) {
    for (y = 0; y < TEX; y++)
      for (x = 0; x < TEX; x++)
        for (c = 0; c < channels[t]; c++) data[(y * TEX + x) * channels[t] + c] = texel(t, x, y, c);
    glBindTexture(GL_TEXTURE_2D, names[t]);
    glTexImage2D(GL_TEXTURE_2D, 0, internal[t], TEX, TEX, 0, format[t], GL_UNSIGNED_BYTE, data);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
  }
}

static void draw(int kind) {
  static const GLenum modes[5] = {GL_REPLACE, GL_MODULATE, GL_DECAL, GL_BLEND, GL_ADD};
  int q;
  glClearColor(16 / 255.0f, 32 / 255.0f, 48 / 255.0f, 1);
  glClear(GL_COLOR_BUFFER_BIT);
  glEnable(GL_TEXTURE_2D);
  for (q = 0; q < GRID * GRID; q++) {
    const int gx = q % GRID, gy = q / GRID;
    const int t = (q * kind + gy) % TEXTURES;
    GLenum mode = modes[(q + kind * 2 + gy) % 5];
    const float x0 = -1 + 2.0f * gx / GRID, y0 = -1 + 2.0f * gy / GRID, x1 = x0 + 2.0f / GRID, y1 = y0 + 2.0f / GRID;
    const GLfloat env[4] = {((gy * 3 + kind) % 8) / 7.0f, ((gy * 5 + 1) % 8) / 7.0f, ((gy + kind * 3) % 8) / 7.0f, ((gy + 2) % 4) / 3.0f};
    if (t == 2 && mode == GL_DECAL) mode = GL_MODULATE;
    /* the texture's alpha into the colours: rows 1 and 5 blend on the source alpha, rows 3 and 7 test it (GREATER 0.4); kinds
       1 and 3 put RGB and LUMINANCE quads in every row, where GL's As is 1 (2.1, table 3.20), so a texel alpha other than 1
       under "programs shared" changes the picture's RGB */
    if (gy % 4 == 1) { glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); } else glDisable(GL_BLEND);
    if (gy % 4 == 3) { glEnable(GL_ALPHA_TEST); glAlphaFunc(GL_GREATER, 0.4f); } else glDisable(GL_ALPHA_TEST);
    glBindTexture(GL_TEXTURE_2D, names[t]);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, mode);
    glTexEnvfv(GL_TEXTURE_ENV, GL_TEXTURE_ENV_COLOR, env);   /* the same for a row of eight quads */
    glColor4f(((q * 7) % 16) / 15.0f, ((q * 11 + 3) % 16) / 15.0f, ((q * 13 + 5) % 16) / 15.0f, ((q * 3 + 7) % 16) / 15.0f);
    glBegin(GL_QUADS);
    glTexCoord2f(0, 0); glVertex2f(x0, y0);
    glTexCoord2f(1, 0); glVertex2f(x1, y0);
    glTexCoord2f(1, 1); glVertex2f(x1, y1);
    glTexCoord2f(0, 1); glVertex2f(x0, y1);
    glEnd();
  }
}

static void frames(int value) {
  int n;
  GLenum error;
  (void)value;
  if (getenv("SWITCH_SCENE_FBO") != NULL && *getenv("SWITCH_SCENE_FBO")) {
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
  int one = 1;
  if (argc != 2) return 2;
  outDir = argv[1];
  setvbuf(stdout, NULL, _IOLBF, 0);
  glutInit(&one, argv);
  glutInitDisplayMode(GLUT_RGBA | GLUT_ALPHA | GLUT_DOUBLE | GLUT_DEPTH);
  glutInitWindowSize(SIDE, SIDE);
  glutInitWindowPosition(1400, 560);
  glutCreateWindow("switch-scene");
  printf("renderer %s\n", (const char *)glGetString(GL_RENDERER));
  printf("geometry side %d grid %d tex %d textures %d\n", SIDE, GRID, TEX, TEXTURES);
  makeTextures();
  glMatrixMode(GL_PROJECTION);
  glLoadIdentity();
  glMatrixMode(GL_MODELVIEW);
  glLoadIdentity();
  glutDisplayFunc(display);
  glutTimerFunc(1500, frames, 0);   /* let the window come up first */
  glutMainLoop();
  return 1;
}
