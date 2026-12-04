/*
 * gl-cube.c
 * G-01 (roadmap, the measuring part) and B-08's question "do applications' OpenGL windows still show": a GLUT window of
 * 320 x 320 with a textured cube turning for SECONDS, double-buffered, at most 60 frames a second. At the end the cube stops,
 * one still frame is drawn and swapped, and after 500 ms the pixel at the window's centre is read twice: from the renderer
 * (glReadPixels of the front buffer) and from Tiger's framebuffer (CGDisplayBaseAddress, read only). With Quartz Extreme off
 * the window server copies the window into the framebuffer; in composite mode the compositor's CPU picture lands there too
 * (B-03's first form), so both must agree on a shown window.
 *
 *   gl-cube SECONDS          (1 to 600; run as the console user, it opens a window)
 * Prints the renderer, vendor and version strings, the frames drawn, both centre pixels and one verdict line:
 *   "gl-cube: window shown" (the two pixels within 8 per channel) or "gl-cube: window NOT shown".
 * Exit: 0 shown, 1 not shown or a GL error, 2 usage.
 *
 * Build (G5): gcc -std=c99 -Wall -arch ppc -mmacosx-version-min=10.4 -isysroot /Developer/SDKs/MacOSX10.4u.sdk
 *   -framework GLUT -framework OpenGL -framework ApplicationServices -o gl-cube tools/gpu/gl-cube.c
 */
#include <ApplicationServices/ApplicationServices.h>
#include <GLUT/glut.h>
#include <OpenGL/gl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/time.h>
#include <unistd.h>

enum { SIDE = 320, TEX = 64 };
static double started, seconds;
static unsigned frames;
static float angle;
static int still;
static GLuint texture;

static double now(void) {
  struct timeval t;
  gettimeofday(&t, NULL);
  return t.tv_sec + t.tv_usec / 1e6;
}

static void face(float nx, float ny, float nz, const float v[4][3]) {
  static const float st[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
  int i;
  glNormal3f(nx, ny, nz);
  for (i = 0; i < 4; i++) {
    glTexCoord2f(st[i][0], st[i][1]);
    glVertex3fv(v[i]);
  }
}

static void draw(void) {
  static const float f[6][4][3] = {
    {{-1, -1, 1}, {1, -1, 1}, {1, 1, 1}, {-1, 1, 1}},     {{1, -1, -1}, {-1, -1, -1}, {-1, 1, -1}, {1, 1, -1}},
    {{1, -1, 1}, {1, -1, -1}, {1, 1, -1}, {1, 1, 1}},     {{-1, -1, -1}, {-1, -1, 1}, {-1, 1, 1}, {-1, 1, -1}},
    {{-1, 1, 1}, {1, 1, 1}, {1, 1, -1}, {-1, 1, -1}},     {{-1, -1, -1}, {1, -1, -1}, {1, -1, 1}, {-1, -1, 1}}};
  static const float n[6][3] = {{0, 0, 1}, {0, 0, -1}, {1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}};
  int i;
  glClearColor(0.10f, 0.20f, 0.45f, 1);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  glMatrixMode(GL_MODELVIEW);
  glLoadIdentity();
  glTranslatef(0, 0, -5);
  glRotatef(angle, 1, 0.6f, 0.2f);
  glBegin(GL_QUADS);
  for (i = 0; i < 6; i++) face(n[i][0], n[i][1], n[i][2], f[i]);
  glEnd();
  glutSwapBuffers();
  frames++;
}

/* The pixel at the window's centre in Tiger's framebuffer, as 0xRRGGBB; -1 if it cannot be read. */
static long screenCentre(void) {
  const CGDirectDisplayID display = CGMainDisplayID();
  volatile const uint32_t *fb = (volatile const uint32_t *)CGDisplayBaseAddress(display);
  const long x = glutGet(GLUT_WINDOW_X) + SIDE / 2, y = glutGet(GLUT_WINDOW_Y) + SIDE / 2;
  if (!fb || x < 0 || y < 0 || x >= (long)CGDisplayPixelsWide(display) || y >= (long)CGDisplayPixelsHigh(display)) return -1;
  return (long)(fb[y * (long)(CGDisplayBytesPerRow(display) / 4) + x] & 0xffffffu);
}

static void finish(void) {
  unsigned char p[4] = {0, 0, 0, 0};
  long s, r, d = 0;
  int k;
  glReadBuffer(GL_FRONT);
  glReadPixels(SIDE / 2, SIDE / 2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, p);
  r = (long)p[0] << 16 | (long)p[1] << 8 | p[2];
  s = screenCentre();
  for (k = 0; k < 24 && s >= 0; k += 8) {
    const long e = labs((s >> k & 255) - (r >> k & 255));
    if (e > d) d = e;
  }
  printf("gl-cube: %u frames in %.1f s; centre from the renderer 0x%06lx, from the framebuffer 0x%06lx (%ld apart); GL error 0x%x\n",
         frames, now() - started, r, s, d, (unsigned)glGetError());
  printf("gl-cube: window %s\n", s >= 0 && d <= 8 ? "shown" : "NOT shown");
  exit(s >= 0 && d <= 8 ? 0 : 1);
}

static void tick(int value) {
  (void)value;
  if (still) { finish(); return; }
  if (now() - started >= seconds) {
    still = 1;
    angle = 30;
    draw();
    glutTimerFunc(500, tick, 0);
    return;
  }
  angle += 2;
  glutPostRedisplay();
  glutTimerFunc(16, tick, 0);
}

int main(int argc, char **argv) {
  static unsigned char texels[TEX * TEX * 4];
  int i;
  seconds = argc == 2 ? atof(argv[1]) : 0;
  if (seconds < 1 || seconds > 600) { fprintf(stderr, "usage: gl-cube SECONDS (1 to 600)\n"); return 2; }
  glutInit(&argc, argv);
  glutInitDisplayMode(GLUT_RGBA | GLUT_DOUBLE | GLUT_DEPTH);
  glutInitWindowSize(SIDE, SIDE);
  glutInitWindowPosition(1400, 560);
  glutCreateWindow("gl-cube");
  printf("gl-cube: renderer \"%s\", vendor \"%s\", version \"%s\"\n", (const char *)glGetString(GL_RENDERER),
         (const char *)glGetString(GL_VENDOR), (const char *)glGetString(GL_VERSION));
  for (i = 0; i < TEX * TEX; i++) {
    const int on = ((i % TEX) / 8 + (i / TEX) / 8) & 1;
    texels[i * 4 + 0] = on ? 240 : 40;
    texels[i * 4 + 1] = on ? 200 : 90;
    texels[i * 4 + 2] = on ? 60 : 160;
    texels[i * 4 + 3] = 255;
  }
  glGenTextures(1, &texture);
  glBindTexture(GL_TEXTURE_2D, texture);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, TEX, TEX, 0, GL_RGBA, GL_UNSIGNED_BYTE, texels);
  glEnable(GL_TEXTURE_2D);
  glEnable(GL_DEPTH_TEST);
  glEnable(GL_LIGHTING);
  glEnable(GL_LIGHT0);
  glEnable(GL_COLOR_MATERIAL);
  glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
  glMatrixMode(GL_PROJECTION);
  glLoadIdentity();
  glFrustum(-1, 1, -1, 1, 2, 10);
  glutDisplayFunc(draw);
  started = now();
  glutTimerFunc(16, tick, 0);
  glutMainLoop();
  return 0;
}
