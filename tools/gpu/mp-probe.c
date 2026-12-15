/* mp-probe.c (the lead's decision 63 (3a), 2026-12-15): does this system's OpenGL accept Apple's multithreaded engine
 * (CGLEnable(context, kCGLCEMPEngine), value 313)? A context with Quake 3's windowed pixel format (double buffer, colour 32,
 * depth 16, stencil 8, not accelerated: tools/gpu/q3-pfcheck.m), no drawable; prints CGLEnable's and CGLIsEnabled's answers and
 * the renderer. No window, nothing drawn.
 * Build (G5): gcc -arch ppc -isysroot /Developer/SDKs/MacOSX10.4u.sdk -mmacosx-version-min=10.4 -o mp-probe mp-probe.c
 *   -framework OpenGL */
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <stdio.h>

int main(void) {
  CGLPixelFormatAttribute attributes[] = {kCGLPFADoubleBuffer, kCGLPFAColorSize, (CGLPixelFormatAttribute)32,
                                          kCGLPFADepthSize, (CGLPixelFormatAttribute)16, kCGLPFAStencilSize,
                                          (CGLPixelFormatAttribute)8, (CGLPixelFormatAttribute)0};
  CGLPixelFormatObj format = NULL;
  CGLContextObj context = NULL;
  GLint formats = 0, enabled = -1;
  CGLError e = CGLChoosePixelFormat(attributes, &format, &formats);
  printf("choose pixel format: %d (%s), formats %d\n", (int)e, CGLErrorString(e), (int)formats);
  if (e != kCGLNoError || format == NULL) return 1;
  e = CGLCreateContext(format, NULL, &context);
  printf("create context: %d (%s)\n", (int)e, CGLErrorString(e));
  if (e != kCGLNoError || context == NULL) return 1;
  CGLSetCurrentContext(context);
  printf("renderer: %s / %s\n", (const char *)glGetString(GL_VENDOR), (const char *)glGetString(GL_RENDERER));
  e = CGLIsEnabled(context, (CGLContextEnable)313, &enabled);
  printf("MP engine (313) before: %d (%s), enabled %d\n", (int)e, CGLErrorString(e), (int)enabled);
  e = CGLEnable(context, (CGLContextEnable)313);
  printf("CGLEnable(313): %d (%s)\n", (int)e, CGLErrorString(e));
  enabled = -1;
  e = CGLIsEnabled(context, (CGLContextEnable)313, &enabled);
  printf("MP engine (313) after: %d (%s), enabled %d\n", (int)e, CGLErrorString(e), (int)enabled);
  glClear(GL_COLOR_BUFFER_BIT);
  glFinish();
  printf("a clear and a finish after it: GL error %d\n", (int)glGetError());
  CGLSetCurrentContext(NULL);
  CGLDestroyContext(context);
  CGLDestroyPixelFormat(format);
  return 0;
}
