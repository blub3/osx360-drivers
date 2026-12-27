/* pfcheck: the pixel format and context Quake 3's windowed start asks for (macosx_glimp.m GetPixelAttributes with r_fullscreen 0,
   r_allowSoftwareGL 1, r_depthbits 0, r_stencilbits 8; colour the desktop's 32): found or not, and the renderer's name. */
#import <Cocoa/Cocoa.h>
#include <OpenGL/gl.h>
#include <stdio.h>
int main(void) {
  NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
  NSOpenGLPixelFormatAttribute a[] = {NSOpenGLPFADoubleBuffer, NSOpenGLPFAColorSize, 32, NSOpenGLPFADepthSize, 16, NSOpenGLPFAStencilSize, 8, 0};
  NSOpenGLPixelFormat *f = [[[NSOpenGLPixelFormat alloc] initWithAttributes: a] autorelease];
  NSOpenGLContext *c;
  long v = 0;
  printf("pixel format %s\n", f ? "found" : "NOT FOUND");
  if (!f) return 1;
  [f getValues: &v forAttribute: NSOpenGLPFARendererID forVirtualScreen: 0]; printf("renderer id %08lx\n", v);
  [f getValues: &v forAttribute: NSOpenGLPFAAccelerated forVirtualScreen: 0]; printf("accelerated %ld\n", v);
  [f getValues: &v forAttribute: NSOpenGLPFAStencilSize forVirtualScreen: 0]; printf("stencil %ld\n", v);
  [f getValues: &v forAttribute: NSOpenGLPFADepthSize forVirtualScreen: 0]; printf("depth %ld\n", v);
  c = [[NSOpenGLContext alloc] initWithFormat: f shareContext: nil];
  printf("context %s\n", c ? "made" : "NOT MADE");
  if (c) { [c makeCurrentContext]; printf("GL_RENDERER %s\n", (const char *)glGetString(GL_RENDERER)); [c release]; }
  [pool release];
  return c ? 0 : 1;
}
