/*
 * gl-cube.c
 * G-01 (roadmap, the measuring part) and B-08's question "do applications' OpenGL windows still show": a GLUT window of
 * 320 x 320 with a textured cube turning for SECONDS, double-buffered, at most 60 frames a second. At the end the cube stops,
 * one still frame is drawn and swapped, and after 500 ms the 64 x 64 block at the window's centre is read from the renderer
 * (glReadPixels of the front buffer) and looked for in Tiger's framebuffer (CGDisplayBaseAddress, read only) near the
 * window's position. With Quartz Extreme off the window server copies the window into the framebuffer; in composite mode the
 * compositor's CPU picture lands there too (B-03's first form), so a shown window is found there.
 *
 *   gl-cube SECONDS          (1 to 600; run as the console user, it opens a window)
 * Prints the renderer, vendor and version strings, the frames drawn, the offset where the block was found and one verdict
 * line: "gl-cube: window shown" (95 % of the block within 8 per channel) or "gl-cube: window NOT shown".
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

/* Is the renderer's picture in Tiger's framebuffer? The 64 x 64 block at the window's centre, read from the renderer's
   front buffer, is looked for in the framebuffer around where GLUT says the window is (up to 48 rows and 8 columns off:
   GLUT's window position may or may not count the title bar; run G1 found the single centre pixel 70 apart in both the
   control and the measured run). Shown: at the best offset at least 95 % of the block's pixels within 8 per channel. */
enum { BLOCK = 64, ROWS_OFF = 48, COLUMNS_OFF = 8 };
static void finish(void) {
  static unsigned char p[BLOCK * BLOCK * 4];
  const CGDirectDisplayID display = CGMainDisplayID();
  volatile const uint32_t *fb = (volatile const uint32_t *)CGDisplayBaseAddress(display);
  const long wx = glutGet(GLUT_WINDOW_X), wy = glutGet(GLUT_WINDOW_Y), width = (long)CGDisplayPixelsWide(display),
             height = (long)CGDisplayPixelsHigh(display), pitch = (long)(CGDisplayBytesPerRow(display) / 4);
  long best = -1, bestX = 0, bestY = 0, dx, dy, centre;
  const long origin = (SIDE - BLOCK) / 2;
  glReadBuffer(GL_FRONT);
  glReadPixels(origin, origin, BLOCK, BLOCK, GL_RGBA, GL_UNSIGNED_BYTE, p);
  centre = (long)p[(BLOCK / 2 * BLOCK + BLOCK / 2) * 4] << 16 | (long)p[(BLOCK / 2 * BLOCK + BLOCK / 2) * 4 + 1] << 8 |
           p[(BLOCK / 2 * BLOCK + BLOCK / 2) * 4 + 2];
  for (dy = -ROWS_OFF; fb && dy <= ROWS_OFF; dy++)
    for (dx = -COLUMNS_OFF; dx <= COLUMNS_OFF; dx++) {
      long match = 0, r, c;
      for (r = 0; r < BLOCK; r++) {
        /* row r of the block counts from the bottom; the framebuffer's rows from the top */
        const long y = wy + (SIDE - 1 - origin - r) + dy;
        if (y < 0 || y >= height) continue;
        for (c = 0; c < BLOCK; c++) {
          const long x = wx + origin + c + dx;
          const unsigned char *q = p + (r * BLOCK + c) * 4;
          uint32_t v;
          long k, worst = 0;
          if (x < 0 || x >= width) continue;
          v = fb[y * pitch + x];
          for (k = 0; k < 3; k++) {
            const long e = labs((long)(v >> (16 - 8 * k) & 255) - (long)q[k]);
            if (e > worst) worst = e;
          }
          if (worst <= 8) match++;
        }
      }
      if (match > best) { best = match; bestX = dx; bestY = dy; }
    }
  printf("gl-cube: %u frames in %.1f s; centre from the renderer 0x%06lx; window at %ld, %ld; block found at offset %ld, %ld "
         "with %ld of %d pixels within 8; GL error 0x%x\n", frames, now() - started, centre, wx, wy, bestX, bestY, best,
         BLOCK * BLOCK, (unsigned)glGetError());
  printf("gl-cube: window %s\n", best * 100 >= 95L * BLOCK * BLOCK ? "shown" : "NOT shown");
  exit(best * 100 >= 95L * BLOCK * BLOCK ? 0 : 1);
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
