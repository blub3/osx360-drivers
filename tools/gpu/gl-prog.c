/*
 * gl-prog.c
 * Known drawings for the measuring build of XenosGLD, part three (GPU plan step 4.3, r3d): where GLEngine's state says that
 * an ARB fragment program or an ARB vertex program is on. 24 drawings: each program off, on, or bound but off, in every
 * combination, with random positions and colours; each drawing is announced ("draw NUMBER prog fp=0|1 vp=0|1 fpname=N
 * vpname=N"), drawn off-screen with renderer 0x20400 and ended with glFinish. Run through GL_RESOURCES with
 * GLDriverXenosDraw; gl-prog.py finds the fields in the recording.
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
static uint32_t random32 = 4242;
static unsigned number;

static unsigned pick(unsigned limit) { random32 = random32 * 1664525u + 1013904223u; return (random32 >> 8) % limit; }

static void failed(const char *what) {
  const GLenum e = glGetError();
  if (e) { printf("FAIL %s: GL error 0x%x\n", what, (unsigned)e); exit(1); }
}

static GLuint load(GLenum target, const char *text) {
  GLuint name = 0;
  GLint at = -1;
  glGenProgramsARB(1, &name);
  glBindProgramARB(target, name);
  glProgramStringARB(target, GL_PROGRAM_FORMAT_ASCII_ARB, (GLsizei)strlen(text), text);
  glGetIntegerv(GL_PROGRAM_ERROR_POSITION_ARB, &at);
  if (at != -1) { printf("FAIL program at %d: %s\n", (int)at, (const char *)glGetString(GL_PROGRAM_ERROR_STRING_ARB)); exit(1); }
  failed("program");
  return name;
}

int main(void) {
  CGLPixelFormatAttribute list[] = {kCGLPFAOffScreen, kCGLPFAColorSize, 32, kCGLPFAAlphaSize, 8, kCGLPFARendererID, (CGLPixelFormatAttribute)0x20400, 0};
  CGLPixelFormatObj format = NULL;
  CGLContextObj context = NULL;
  long count = 0;
  GLuint fp[2], vp[2];
  int i, k;
  setvbuf(stdout, NULL, _IOLBF, 0);
  alarm(120);
  if (CGLChoosePixelFormat(list, &format, &count) || !format || CGLCreateContext(format, NULL, &context) || CGLSetCurrentContext(context) ||
      CGLSetOffScreen(context, W, H, W * 4, picture)) { printf("FAIL no context\n"); return 1; }
  printf("renderer %s\n", (const char *)glGetString(GL_RENDERER));
  glViewport(0, 0, W, H);
  glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, W, H, 0, -1, 1);
  glMatrixMode(GL_MODELVIEW); glLoadIdentity();
  glDisable(GL_DITHER);
  /* two of each, so that the bound name and the "on" are told apart */
  fp[0] = load(GL_FRAGMENT_PROGRAM_ARB, "!!ARBfp1.0\nMOV result.color, fragment.color;\nEND\n");
  fp[1] = load(GL_FRAGMENT_PROGRAM_ARB, "!!ARBfp1.0\nTEMP c;\nMUL c, fragment.color, 0.5;\nMOV result.color, c;\nEND\n");
  vp[0] = load(GL_VERTEX_PROGRAM_ARB, "!!ARBvp1.0\nOPTION ARB_position_invariant;\nMOV result.color, vertex.color;\nEND\n");
  vp[1] = load(GL_VERTEX_PROGRAM_ARB, "!!ARBvp1.0\nOPTION ARB_position_invariant;\nMOV result.color, vertex.color.zyxw;\nEND\n");
  glBindProgramARB(GL_FRAGMENT_PROGRAM_ARB, 0);
  glBindProgramARB(GL_VERTEX_PROGRAM_ARB, 0);
  printf("programs fragment %u %u vertex %u %u\n", (unsigned)fp[0], (unsigned)fp[1], (unsigned)vp[0], (unsigned)vp[1]);
  for (i = 0; i < 24; i++) {
    /* each program: 0 off and unbound, 1 on, 2 bound but off; the bound one of the two picked at random */
    const int f = i % 3, v = (i / 3) % 3;
    const GLuint fname = f ? fp[pick(2)] : 0, vname = v ? vp[pick(2)] : 0;
    const int x = 1 + (int)pick(100), y = 1 + (int)pick(80), w = 5 + (int)pick(30), h = 4 + (int)pick(20);
    unsigned c[4];
    glBindProgramARB(GL_FRAGMENT_PROGRAM_ARB, fname);
    glBindProgramARB(GL_VERTEX_PROGRAM_ARB, vname);
    if (f == 1) glEnable(GL_FRAGMENT_PROGRAM_ARB); else glDisable(GL_FRAGMENT_PROGRAM_ARB);
    if (v == 1) glEnable(GL_VERTEX_PROGRAM_ARB); else glDisable(GL_VERTEX_PROGRAM_ARB);
    failed("state");
    for (k = 0; k < 4; k++) c[k] = pick(256);
    number++;
    printf("draw %u prog fp=%d vp=%d fpname=%u vpname=%u x=%d y=%d w=%d h=%d r=%u g=%u b=%u a=%u\n", number, f == 1, v == 1, (unsigned)fname, (unsigned)vname,
           x, y, w, h, c[0], c[1], c[2], c[3]);
    glColor4ub((GLubyte)c[0], (GLubyte)c[1], (GLubyte)c[2], (GLubyte)c[3]);
    glBegin(GL_QUADS);
    glVertex2i(x, y); glVertex2i(x + w, y); glVertex2i(x + w, y + h); glVertex2i(x, y + h);
    glEnd();
    failed("drawing");
    glFinish();
  }
  glDisable(GL_FRAGMENT_PROGRAM_ARB);
  glDisable(GL_VERTEX_PROGRAM_ARB);
  printf("DONE %u drawings\n", number);
  return 0;
}
