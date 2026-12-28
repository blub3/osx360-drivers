/*
 * gl-swaps.c
 * 2026-12-13, after queue 93 and the owner's Chess look ("the field is not updated ... moving the window redraws the field
 * correct"): does every swap of a windowed GL context reach the screen, or only the first frame and recomposes? A GLUT window
 * of 320 x 320 at (1400, 560), double-buffered (or single with "single", glFlush in place of the swap). STEPS times: the
 * window cleared to a colour of its own, swapped (or flushed), WAIT ms later the window's rectangle in Tiger's framebuffer
 * (CGDisplayBaseAddress, read only; the CPU copy the platform's screen copy shows) counted for that colour. One line per step;
 * "shown" when at least 90 % of the window's 320 x 320 pixels are within 8 of the colour. Nothing else is drawn.
 *
 *   gl-swaps STEPS [WAIT_MS [single]]     (STEPS 1 to 20, WAIT_MS 100 to 5000, default 700; run as the console user)
 * Exit 0 when every step was shown, 1 when only the first was, 3 otherwise.
 */
#include <GLUT/glut.h>
#include <OpenGL/gl.h>
#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>

enum { SIDE = 320, TITLE = 48 };
static int steps, step, single, shownCount, firstShown;
static unsigned waitMs = 700;
static double started;
static const unsigned colours[20] = {0x10e030, 0xe03010, 0x3010e0, 0xe0e010, 0x10e0e0, 0xe010e0, 0x80f040, 0x40f0f0,
                                     0xf04080, 0x2060a0, 0xa06020, 0x60a020, 0xc0c0f0, 0xf0c0c0, 0x30a0f0, 0xf0a030,
                                     0x50d090, 0x9050d0, 0xd09050, 0x70e0b0};

static double now(void) {
  struct timeval t;
  gettimeofday(&t, NULL);
  return t.tv_sec + t.tv_usec / 1e6;
}

static void paint(void) {
  const unsigned c = colours[step];
  glClearColor((c >> 16 & 255) / 255.0f, (c >> 8 & 255) / 255.0f, (c & 255) / 255.0f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT);
  if (single) glFlush(); else glutSwapBuffers();
}

static long count(unsigned colour) {
  const CGDirectDisplayID display = CGMainDisplayID();
  volatile const uint32_t *fb = (volatile const uint32_t *)CGDisplayBaseAddress(display);
  const long wx = glutGet(GLUT_WINDOW_X), wy = glutGet(GLUT_WINDOW_Y), width = (long)CGDisplayPixelsWide(display),
             height = (long)CGDisplayPixelsHigh(display), pitch = (long)(CGDisplayBytesPerRow(display) / 4);
  long x, y, n = 0;
  if (!fb) return -1;
  /* the window's rectangle, with room for a title bar above or a shift below */
  for (y = wy - TITLE; y < wy + SIDE + TITLE; y++) {
    if (y < 0 || y >= height) continue;
    for (x = wx; x < wx + SIDE; x++) {
      uint32_t v;
      int k, ok = 1;
      if (x < 0 || x >= width) continue;
      v = fb[y * pitch + x];
      for (k = 0; k < 3; k++)
        if (labs((long)(v >> (16 - 8 * k) & 255) - (long)(colour >> (16 - 8 * k) & 255)) > 8) ok = 0;
      n += ok;
    }
  }
  return n;
}

static void checkStep(int value) {
  const long n = count(colours[step]);
  const int shown = n * 100 >= 90L * SIDE * SIDE;
  (void)value;
  printf("gl-swaps: step %d at %.2f s: colour 0x%06x, %ld of %d pixels in the framebuffer, %s\n", step + 1, now() - started,
         colours[step], n, SIDE * SIDE, shown ? "shown" : "NOT shown");
  fflush(stdout);
  shownCount += shown;
  if (step == 0) firstShown = shown;
  if (++step >= steps) {
    printf("gl-swaps: %d of %d steps shown (first %s); %s; GL error 0x%x\n", shownCount, steps, firstShown ? "shown" : "not",
           single ? "single-buffered, glFlush" : "double-buffered, swap", (unsigned)glGetError());
    exit(shownCount == steps ? 0 : firstShown && shownCount == 1 ? 1 : 3);
  }
  paint();
  glutTimerFunc(waitMs, checkStep, 0);
}

static void display(void) { }

static void start(int value) {
  (void)value;
  started = now();
  paint();
  glutTimerFunc(waitMs, checkStep, 0);
}

int main(int argc, char **argv) {
  steps = argc >= 2 ? atoi(argv[1]) : 0;
  if (argc >= 3) waitMs = (unsigned)atoi(argv[2]);
  single = argc >= 4 && !strcmp(argv[3], "single");
  if (steps < 1 || steps > 20 || waitMs < 100 || waitMs > 5000 || argc > 4 || (argc == 4 && !single)) {
    fprintf(stderr, "usage: gl-swaps STEPS [WAIT_MS [single]]   (STEPS 1 to 20, WAIT_MS 100 to 5000)\n");
    return 2;
  }
  glutInit(&argc, argv);
  glutInitDisplayMode(GLUT_RGBA | (single ? GLUT_SINGLE : GLUT_DOUBLE));
  glutInitWindowSize(SIDE, SIDE);
  glutInitWindowPosition(1400, 560);
  glutCreateWindow("gl-swaps");
  printf("gl-swaps: renderer \"%s\", window at %d, %d\n", (const char *)glGetString(GL_RENDERER), glutGet(GLUT_WINDOW_X),
         glutGet(GLUT_WINDOW_Y));
  glutDisplayFunc(display);
  glutTimerFunc(1500, start, 0);          /* let the window come up and be composed first */
  glutMainLoop();
  return 0;
}
