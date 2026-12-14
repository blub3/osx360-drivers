/*
 * gl-check.c
 * Draws 15 scenes with OpenGL into an off-screen 256 x 256 buffer (software renderer) and writes each
 * picture to OUTDIR/scene-NN.raw; the printed text and the pictures are compared between renderer
 * installations (GPU plan step 4.1b). OUTDIR must exist.   gl-check OUTDIR
 *
 * Build (G5): gcc -std=c99 -Wall -arch ppc -mmacosx-version-min=10.4 -isysroot
 *   /Developer/SDKs/MacOSX10.4u.sdk -framework OpenGL -o gl-check tools/gpu/gl-check.c
 * Exit: 0 all scenes drawn, 1 a GL or CGL error, 2 usage.
 *
 * GL_CHECK_WINDOW=1 (r23, 2026-12-14): the scenes in a GLUT window of 256 x 256 (double-buffered, alpha 8, depth) in place of
 * the off-screen buffer, each read back with glReadPixels from the back buffer and then swapped, so that a renderer that
 * draws windows (Apple's generic one, or the App GLD wrapping it) is compared the same way; scene 14 (a second, shared
 * context set off-screen) is left out. Build with -framework GLUT as well. Started from the console session (a wrapper
 * application), not over SSH.
 */

#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <GLUT/glut.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { SIDE = 256 };

static uint32_t *buffer;
static uint32_t pixels[SIDE * SIDE];
static const char *outDir, *extensions;
static int failures;
static CGLPixelFormatObj format;
static CGLContextObj context;
static int windowMode;                /* GL_CHECK_WINDOW */

static void fail(const char *what, int code) {
  printf("ERROR %s 0x%x\n", what, code);
  failures++;
}

static int has(const char *name) {
  size_t length = strlen(name);
  const char *p = extensions;
  while ((p = strstr(p, name)) != NULL) {
    if ((p == extensions || p[-1] == ' ') && (p[length] == ' ' || p[length] == 0))
      return 1;
    p += length;
  }
  return 0;
}

static void begin(void) {
  glBindTexture(GL_TEXTURE_2D, 0);
  glDisable(GL_TEXTURE_2D);
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_BLEND);
  glMatrixMode(GL_PROJECTION);
  glLoadIdentity();
  glOrtho(0, SIDE, 0, SIDE, -1, 1);
  glMatrixMode(GL_MODELVIEW);
  glLoadIdentity();
  glViewport(0, 0, SIDE, SIDE);
  glColor4f(1, 1, 1, 1);
  glClearColor(0.1f, 0.2f, 0.3f, 1);
  glClearDepth(1);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

static void end(int number, const char *name) {
  char path[1024];
  FILE *file;
  uint32_t hash = 2166136261U;
  unsigned i;
  GLenum error;
  glFinish();
  glReadPixels(0, 0, SIDE, SIDE, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, pixels);
  error = glGetError();
  if (error)
    fail(name, (int)error);
  for (i = 0; i < SIDE * SIDE; i++)
    hash = (hash ^ pixels[i]) * 16777619U;
  printf("scene %02d %-12s %08x\n", number, name, hash);
  snprintf(path, sizeof path, "%s/scene-%02d.raw", outDir, number);
  file = fopen(path, "wb");
  if (file == NULL || fwrite(pixels, 4, SIDE * SIDE, file) != SIDE * SIDE)
    fail("writing the picture", number);
  if (file)
    fclose(file);
  if (windowMode)
    glutSwapBuffers();
}

static void quad(float x0, float y0, float x1, float y1, float s, float t) {
  glBegin(GL_QUADS);
  glTexCoord2f(0, 0); glVertex2f(x0, y0);
  glTexCoord2f(s, 0); glVertex2f(x1, y0);
  glTexCoord2f(s, t); glVertex2f(x1, y1);
  glTexCoord2f(0, t); glVertex2f(x0, y1);
  glEnd();
}

static uint32_t texels[64 * 64];

static GLuint texture(unsigned side, unsigned seed, GLenum filter) {
  GLuint name;
  unsigned i;
  for (i = 0; i < side * side; i++)
    texels[i] = 0xff000000U | (i * 2654435761U + seed * 7919U) >> 8;
  glGenTextures(1, &name);
  glBindTexture(GL_TEXTURE_2D, name);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, (GLint)filter);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter == GL_NEAREST ? GL_NEAREST : GL_LINEAR);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, (GLsizei)side, (GLsizei)side, 0, GL_BGRA,
               GL_UNSIGNED_INT_8_8_8_8_REV, texels);
  glEnable(GL_TEXTURE_2D);
  return name;
}

static void gradient(void) {
  begin();
  glBegin(GL_TRIANGLES);
  glColor3f(1, 0, 0); glVertex2f(10, 10);
  glColor3f(0, 1, 0); glVertex2f(246, 30);
  glColor3f(0, 0, 1); glVertex2f(100, 240);
  glEnd();
  end(1, "gradient");
}

static void textured(void) {
  GLuint name;
  begin();
  name = texture(64, 1, GL_NEAREST);
  quad(8, 8, 200, 220, 2, 2);
  end(2, "texture");
  glDeleteTextures(1, &name);
}

/* Scene 15 (decision 37, 2026-12-13): scene 2's texture at its scale (1.5 pixels per texel, NEAREST) on a 192 x 192 quad moved
   by a quarter pixel, so that no sample lies nearer than 1/6 texel to a texel boundary: a sampler whose rule is right away
   from ties matches Apple's renderer here exactly, with no tie pixel. */
static void guard(void) {
  GLuint name;
  begin();
  name = texture(64, 1, GL_NEAREST);
  quad(8.25f, 8.25f, 200.25f, 200.25f, 2, 2);
  end(15, "guard");
  glDeleteTextures(1, &name);
}

static void mipmaps(void) {
  GLuint name;
  int level;
  begin();
  name = texture(64, 2, GL_LINEAR_MIPMAP_LINEAR);
  for (level = 1; level <= 6; level++) {
    GLsizei side = 64 >> level;
    glTexImage2D(GL_TEXTURE_2D, level, GL_RGBA8, side, side, 0, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, texels + level);
  }
  quad(0, 0, 200, 200, 8, 8);
  quad(210, 0, 250, 40, 8, 8);
  end(3, "mipmaps");
  glDeleteTextures(1, &name);
}

static void depth(void) {
  unsigned i;
  begin();
  glEnable(GL_DEPTH_TEST);
  for (i = 0; i < 8; i++) {
    glColor3f(i / 8.0f, 1 - i / 8.0f, 0.5f);
    glBegin(GL_TRIANGLES);
    glVertex3f(10.0f + 20 * i, 10, -0.9f + 0.2f * i);
    glVertex3f(240, 20.0f + 20 * i, 0.8f - 0.2f * i);
    glVertex3f(60, 240.0f - 10 * i, 0);
    glEnd();
  }
  end(4, "depth");
}

static void blending(void) {
  unsigned i;
  begin();
  glEnable(GL_BLEND);
  for (i = 0; i < 6; i++) {
    glBlendFunc(i & 1 ? GL_SRC_ALPHA : GL_ONE, i & 2 ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(i / 6.0f, 0.3f, 1 - i / 6.0f, 0.2f + i / 10.0f);
    quad(10.0f + 15 * i, 20.0f + 10 * i, 150.0f + 15 * i, 170.0f + 10 * i, 0, 0);
  }
  end(5, "blending");
}

static void arrays(void) {
  static const float vertices[] = {20, 20, 230, 40, 130, 230, 10, 120};
  static const float colors[] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 1, 1, 0};
  static const unsigned short indices[] = {0, 1, 2, 0, 2, 3};
  begin();
  glEnableClientState(GL_VERTEX_ARRAY);
  glEnableClientState(GL_COLOR_ARRAY);
  glVertexPointer(2, GL_FLOAT, 0, vertices);
  glColorPointer(3, GL_FLOAT, 0, colors);
  glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, indices);
  glDrawArrays(GL_LINE_LOOP, 0, 4);
  glDisableClientState(GL_VERTEX_ARRAY);
  glDisableClientState(GL_COLOR_ARRAY);
  end(6, "arrays");
}

static void buffers(void) {
  static const float vertices[] = {30, 10, 250, 80, 40, 250};
  GLuint name;
  begin();
  if (has("GL_ARB_vertex_buffer_object")) {
    float *mapped;
    glGenBuffersARB(1, &name);
    glBindBufferARB(GL_ARRAY_BUFFER_ARB, name);
    glBufferDataARB(GL_ARRAY_BUFFER_ARB, sizeof vertices, vertices, GL_STATIC_DRAW_ARB);
    mapped = (float *)glMapBufferARB(GL_ARRAY_BUFFER_ARB, GL_READ_WRITE_ARB);
    if (mapped)
      mapped[0] += 5;
    glUnmapBufferARB(GL_ARRAY_BUFFER_ARB);
    glEnableClientState(GL_VERTEX_ARRAY);
    glVertexPointer(2, GL_FLOAT, 0, NULL);
    glColor3f(0.9f, 0.4f, 0.1f);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glDisableClientState(GL_VERTEX_ARRAY);
    glBindBufferARB(GL_ARRAY_BUFFER_ARB, 0);
    glDeleteBuffersARB(1, &name);
  }
  end(7, "buffers");
}

static void list(void) {
  GLuint name;
  begin();
  name = glGenLists(1);
  glNewList(name, GL_COMPILE);
  glColor3f(0.2f, 0.8f, 0.6f);
  quad(0, 0, 40, 40, 0, 0);
  glEndList();
  for (int i = 0; i < 5; i++) {
    glTranslatef(40, 35, 0);
    glCallList(name);
  }
  glDeleteLists(name, 1);
  end(8, "list");
}

static void updates(void) {
  GLuint name;
  begin();
  name = texture(64, 3, GL_NEAREST);
  quad(0, 0, 64, 64, 1, 1);
  glTexSubImage2D(GL_TEXTURE_2D, 0, 8, 8, 16, 16, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, texels + 100);
  quad(64, 0, 128, 64, 1, 1);
  glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 32, 32, 0, 0, 32, 32);
  quad(128, 0, 192, 64, 1, 1);
  memset(texels, 0, sizeof texels);
  glGetTexImage(GL_TEXTURE_2D, 0, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, texels);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 64, 64, 0, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, texels);
  quad(0, 100, 128, 228, 1, 1);
  end(9, "updates");
  glDeleteTextures(1, &name);
}

static void pixelCopies(void) {
  unsigned i;
  begin();
  for (i = 0; i < 64 * 64; i++)
    texels[i] = 0xff000000U | i * 4099U;
  glRasterPos2i(20, 20);
  glDrawPixels(64, 64, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, texels);
  glRasterPos2i(120, 120);
  glCopyPixels(20, 20, 64, 64, GL_COLOR);
  end(10, "pixels");
}

static void programs(void) {
  static const char vertexText[] =
      "!!ARBvp1.0\nOUTPUT c = result.color;\nPARAM m[4] = { state.matrix.mvp };\n"
      "DP4 result.position.x, m[0], vertex.position;\nDP4 result.position.y, m[1], vertex.position;\n"
      "DP4 result.position.z, m[2], vertex.position;\nDP4 result.position.w, m[3], vertex.position;\n"
      "MUL c, vertex.color, {0.5, 1, 0.75, 1};\nEND\n";
  static const char fragmentText[] =
      "!!ARBfp1.0\nTEMP t;\nMUL t, fragment.color, {1, 0.5, 1, 1};\nADD result.color, t, {0, 0.1, 0, 0};\nEND\n";
  GLuint name[2];
  begin();
  if (has("GL_ARB_vertex_program") && has("GL_ARB_fragment_program")) {
    glGenProgramsARB(2, name);
    glBindProgramARB(GL_VERTEX_PROGRAM_ARB, name[0]);
    glProgramStringARB(GL_VERTEX_PROGRAM_ARB, GL_PROGRAM_FORMAT_ASCII_ARB, (GLsizei)strlen(vertexText), vertexText);
    glBindProgramARB(GL_FRAGMENT_PROGRAM_ARB, name[1]);
    glProgramStringARB(GL_FRAGMENT_PROGRAM_ARB, GL_PROGRAM_FORMAT_ASCII_ARB, (GLsizei)strlen(fragmentText), fragmentText);
    glEnable(GL_VERTEX_PROGRAM_ARB);
    glEnable(GL_FRAGMENT_PROGRAM_ARB);
    glColor4f(1, 1, 0.5f, 1);
    quad(30, 40, 220, 200, 0, 0);
    glDisable(GL_VERTEX_PROGRAM_ARB);
    glDisable(GL_FRAGMENT_PROGRAM_ARB);
    glDeleteProgramsARB(2, name);
  }
  end(11, "programs");
}

static void framebuffer(void) {
  GLuint target, name;
  begin();
  if (has("GL_EXT_framebuffer_object")) {
    target = texture(64, 4, GL_NEAREST);
    glDisable(GL_TEXTURE_2D);
    glGenFramebuffersEXT(1, &name);
    glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, name);
    glFramebufferTexture2DEXT(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT, GL_TEXTURE_2D, target, 0);
    printf("framebuffer status 0x%x\n", (unsigned)glCheckFramebufferStatusEXT(GL_FRAMEBUFFER_EXT));
    if (glCheckFramebufferStatusEXT(GL_FRAMEBUFFER_EXT) == GL_FRAMEBUFFER_COMPLETE_EXT) {
      glColor3f(1, 0.2f, 0.7f);
      quad(10, 10, 40, 50, 0, 0);
    }
    glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, 0);
    glColor3f(1, 1, 1);
    glEnable(GL_TEXTURE_2D);
    quad(20, 20, 220, 220, 1, 1);
    glDeleteFramebuffersEXT(1, &name);
    glDeleteTextures(1, &target);
  }
  end(12, "framebuffer");
}

static void objects(void) {
  begin();
  if (has("GL_ARB_occlusion_query")) {
    GLuint query, count = 0;
    glGenQueriesARB(1, &query);
    glBeginQueryARB(GL_SAMPLES_PASSED_ARB, query);
    quad(10, 10, 110, 60, 0, 0);
    glEndQueryARB(GL_SAMPLES_PASSED_ARB);
    glGetQueryObjectuivARB(query, GL_QUERY_RESULT_ARB, &count);
    printf("query %u\n", (unsigned)count);
    glDeleteQueriesARB(1, &query);
  }
  if (has("GL_APPLE_fence")) {
    GLuint fence;
    glGenFencesAPPLE(1, &fence);
    glSetFenceAPPLE(fence);
    glFinishFenceAPPLE(fence);
    printf("fence %d\n", (int)glTestFenceAPPLE(fence));
    glDeleteFencesAPPLE(1, &fence);
  }
  end(13, "objects");
}

static void shared(void) {
  CGLContextObj second = NULL;
  GLuint name;
  CGLError error = CGLCreateContext(format, context, &second);
  uint32_t *other = (uint32_t *)calloc(SIDE * SIDE, 4);
  begin();
  if (error || other == NULL) {
    fail("shared context", (int)error);
    return;
  }
  name = texture(64, 5, GL_NEAREST);
  glFlush();
  CGLSetCurrentContext(second);
  error = CGLSetOffScreen(second, SIDE, SIDE, SIDE * 4, other);
  if (error)
    fail("shared off-screen", (int)error);
  begin();
  glEnable(GL_TEXTURE_2D);
  glBindTexture(GL_TEXTURE_2D, name);
  quad(16, 16, 240, 240, 1, 1);
  end(14, "shared");
  CGLSetCurrentContext(context);
  glDeleteTextures(1, &name);
  CGLDestroyContext(second);
  free(other);
}

static void rendererRecords(void) {
  static const struct { const char *name; CGLRendererProperty property; } list[] = {
    {"id", kCGLRPRendererID}, {"accelerated", kCGLRPAccelerated}, {"window", kCGLRPWindow},
    {"compliant", kCGLRPCompliant}, {"buffers", kCGLRPBufferModes}, {"colors", kCGLRPColorModes},
    {"depths", kCGLRPDepthModes}, {"video", kCGLRPVideoMemory}, {"texture", kCGLRPTextureMemory}
  };
  CGLRendererInfoObj info;
  GLint count = 0, i;
  unsigned k;
  CGLError error = CGLQueryRendererInfo(0xffffffffU, &info, &count);
  if (error) {
    fail("CGLQueryRendererInfo", (int)error);
    return;
  }
  for (i = 0; i < count; i++) {
    printf("renderer %d:", (int)i);
    for (k = 0; k < sizeof list / sizeof list[0]; k++) {
      GLint value = 0;
      error = CGLDescribeRenderer(info, i, list[k].property, &value);
      if (error)
        printf(" %s error %d", list[k].name, (int)error);
      else
        printf(" %s 0x%x", list[k].name, (unsigned)value);
    }
    printf("\n");
  }
  CGLDestroyRendererInfo(info);
}

static int runScenes(void);
static void windowDisplay(void);
static void windowScenes(int value);

int main(int argc, char **argv) {
  CGLPixelFormatAttribute attributes[] = {
    kCGLPFAOffScreen, kCGLPFAColorSize, (CGLPixelFormatAttribute)32, kCGLPFAAlphaSize,
    (CGLPixelFormatAttribute)8, kCGLPFADepthSize, (CGLPixelFormatAttribute)32, (CGLPixelFormatAttribute)0,
    (CGLPixelFormatAttribute)0, (CGLPixelFormatAttribute)0
  };
  /* A1 (2026-12-13): GL_CHECK_RENDERER=0x20400 asks for that renderer alone. A1 run 3 had GLRendererFloat (through
     GLDriverXenosApp) as the only renderer, and the framework dropped its format (0 formats); runs 1 and 2 had Apple's
     generic renderer too, both formats were kept, and the context was the generic one's (the first). */
  const char *asked = getenv("GL_CHECK_RENDERER");
  GLint count = 0;
  CGLError error;
  if (argc != 2)
    return 2;
  outDir = argv[1];
  setvbuf(stdout, NULL, _IOLBF, 0);
  if (getenv("GL_CHECK_WINDOW") != NULL && *getenv("GL_CHECK_WINDOW")) {
    int one = 1;
    windowMode = 1;
    glutInit(&one, argv);
    glutInitDisplayMode(GLUT_RGBA | GLUT_ALPHA | GLUT_DOUBLE | GLUT_DEPTH);
    glutInitWindowSize(SIDE, SIDE);
    glutInitWindowPosition(1400, 560);
    glutCreateWindow("gl-check");
    printf("window mode, renderer %s\n", (const char *)glGetString(GL_RENDERER));
    glutDisplayFunc(windowDisplay);
    glutTimerFunc(1500, windowScenes, 0);   /* let the window come up first */
    glutMainLoop();
    return 1;
  }
  if (asked != NULL && *asked) {
    char *end = NULL;
    const unsigned long id = strtoul(asked, &end, 16);
    if (end == asked || *end != 0 || id == 0 || id > 0xffffffffUL) {
      printf("GL_CHECK_RENDERER: not a renderer ID: %s\n", asked);
      return 2;
    }
    attributes[7] = kCGLPFARendererID;
    attributes[8] = (CGLPixelFormatAttribute)id;
    printf("renderer asked 0x%lx\n", id);
  }
  rendererRecords();
  error = CGLChoosePixelFormat(attributes, &format, &count);
  printf("formats %d\n", (int)count);
  if (error || format == NULL) {
    fail("CGLChoosePixelFormat", (int)error);
    return 1;
  }
  error = CGLCreateContext(format, NULL, &context);
  if (error || context == NULL) {
    fail("CGLCreateContext", (int)error);
    return 1;
  }
  buffer = (uint32_t *)calloc(SIDE * SIDE, 4);
  CGLSetCurrentContext(context);
  error = buffer ? CGLSetOffScreen(context, SIDE, SIDE, SIDE * 4, buffer) : kCGLBadAlloc;
  if (error) {
    fail("CGLSetOffScreen", (int)error);
    return 1;
  }
  if (!runScenes())
    return 1;
  CGLSetCurrentContext(NULL);
  CGLDestroyContext(context);
  CGLDestroyPixelFormat(format);
  printf("%s\n", failures ? "FAIL" : "PASS");
  return failures != 0;
}

static int runScenes(void) {
  extensions = (const char *)glGetString(GL_EXTENSIONS);
  if (extensions == NULL) {
    fail("glGetString", (int)glGetError());
    return 0;
  }
  printf("vendor %s\nrenderer %s\nversion %s\nextensions %s\n", (const char *)glGetString(GL_VENDOR),
         (const char *)glGetString(GL_RENDERER), (const char *)glGetString(GL_VERSION), extensions);
  gradient();
  textured();
  mipmaps();
  depth();
  blending();
  arrays();
  buffers();
  list();
  updates();
  pixelCopies();
  programs();
  framebuffer();
  objects();
  guard();                           /* in the main context, before shared() makes its second one */
  if (!windowMode)
    shared();
  return 1;
}

static void windowDisplay(void) { }

static void windowScenes(int value) {
  (void)value;
  if (!runScenes())
    exit(1);
  printf("%s\n", failures ? "FAIL" : "PASS");
  exit(failures != 0);
}
