/*
 * gl-replay (r53f, 2026-12-28): one recorded frame of the App GLD (conf `record N`, version 4: with the texture pictures and the
 * drawable's picture; layout in XenosGLD/src/xenos_gld_app.c) drawn through this Mac's own OpenGL, as the picture a real Mac
 * draws from the same calls (the test standard: where results must match a real Mac, compare against the G5). Every clear and
 * drawing of the recording is drawn, refused or not, with its own state: scissor, colour mask, blending (separate functions and
 * equations, the blend colour), the alpha test, the depth test and writes, polygon offset, the stencil test, flat or smooth
 * shading, dithering, unit 0's and unit 1's texture (2D or rectangle: GLEngine's levels, base and top level, filters, wrap, the
 * border colour, the LOD clamps and the unit's LOD bias) and texture environment (mode and colour). The vertices are GLEngine's
 * window vertices: x and y in window coordinates, z the window depth (times the recording's z scale), +0x0c 1/w; a vertex with
 * 1/w other than 1 goes in as clip coordinates (w = 1 over it), so colours and texture coordinates are interpolated as GL would
 * for the original vertices; s, t and q with q equal to 1/w are divided as xenos_raster does (`homogeneous`).
 * Not drawn as GL would and counted ("not as GL"): fog, logic operations, a two-sided stencil that differs, polygon modes other
 * than fill, a texture combine mode, a per-texture LOD bias, a texture level whose picture the recording lacks.
 * The frame starts from the recorded picture ('P', the drawable at the frame's begin) where there is one, else black; the
 * depth buffer from GL_REPLAY_DEPTH (default 1.0) and the stencil from 0, since a recording does not hold them: a frame that
 * does not depend on them (a clear first, or r53e's `depthfree` drawings) gives the same picture for any GL_REPLAY_DEPTH.
 * Drawn into a framebuffer object (the screen saver cannot cover it), read back with glReadPixels, written as
 * OUT (the capture's layout: "XCAP", width, height, row bytes, then the rows from the top, ARGB words big-endian).
 *
 * Build (G5): gcc -std=gnu99 -Wall -arch ppc -mmacosx-version-min=10.4 -isysroot /Developer/SDKs/MacOSX10.4u.sdk
 *   -I XenosGLD/src -I libxenos -I XenosGPU/src -o gl-replay tools/gpu/gl-replay.c XenosGLD/src/xenos_texture.c libxenos/xenos_cmd.c
 *   -framework OpenGL -framework GLUT
 * Started from the console session (a wrapper application), not over SSH.   gl-replay RECORDING OUT
 * Exit: 0 drawn (the counts on stdout), 1 a GL error, an incomplete framebuffer or OUT not written, 2 usage or the recording.
 */
#include "xenos_gld_state.h"
#include "xenos_texture.h"
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <GLUT/glut.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { kVertexBytes = XGS_V_TEX1 + 16, kContainerBytes = 0x200, kMaxTexels = 4096 };

static const uint8_t *data;
static size_t size, at;
static int bad;
static uint32_t stateWords, rasterWords;
static uint32_t get32(void) {
  uint32_t v;
  if (at + 4 > size) { bad = 1; return 0; }
  v = (uint32_t)data[at] << 24 | (uint32_t)data[at + 1] << 16 | (uint32_t)data[at + 2] << 8 | data[at + 3];
  at += 4;
  return v;
}
static float getF(void) { const uint32_t w = get32(); float f; memcpy(&f, &w, 4); return f; }
static double getD(void) { const uint64_t q = (uint64_t)get32() << 32 | get32(); double d; memcpy(&d, &q, 8); return d; }
static const uint8_t *getBytes(size_t n) {
  const uint8_t *p = data + at;
  if (at + n > size) { bad = 1; return NULL; }
  at += n;
  return p;
}
static float be32f(const uint8_t *p) {
  const uint32_t w = (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
  float f;
  memcpy(&f, &w, 4);
  return f;
}
static void getState(XenosGLDState *s, XenosGLDRaster *rs) {
  uint32_t w[256], k;
  for (k = 0; k < stateWords; k++) w[k] = get32();
  memcpy(s, w, sizeof *s);
  for (k = 0; k < rasterWords; k++) w[k] = get32();
  memset(rs, 0, sizeof *rs);
  memcpy(rs, w, rasterWords * 4);
  rs->clearDepth = getD();
}

static uint32_t texelId[kMaxTexels], texels;
static const uint8_t *texelAt[kMaxTexels];
static const uint8_t *texelsOf(uint32_t address) {
  uint32_t i;
  for (i = texels; i-- > 0;) if (texelId[i] == address) return texelAt[i];
  return NULL;
}

static uint32_t notGl, missingLevels, drawings, clears;
static double zScale = 1;
static void notAsGl(const char *what, uint32_t call) {
  if (notGl++ < 16) printf("not as GL: %s (call %u)\n", what, call);
}

/* One unit's texture from its container: every level whose picture is recorded, GL's parameters as GLEngine holds them */
static GLenum textureOf(GLuint name, const uint8_t *container, int rectangle, uint32_t call) {
  XenosTextureInfo info;
  const GLenum target = rectangle ? GL_TEXTURE_RECTANGLE_EXT : GL_TEXTURE_2D;
  uint32_t k;
  xenos_texture_read(container, &info);
  glBindTexture(target, name);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  for (k = 0; k < XT_MAX_LEVELS; k++) {
    const XenosTextureLevel *l = &info.level[k];
    const uint8_t *p;
    if (l->picture == 0 || l->width == 0 || l->height == 0) continue;
    if (rectangle && k != 0) continue;
    if ((p = texelsOf(l->picture)) == NULL) {
      if (k >= info.base && k <= info.maxLevel) { missingLevels++; notAsGl("a level's picture not recorded", call); }
      continue;
    }
    glPixelStorei(GL_UNPACK_ROW_LENGTH, (GLint)l->row);
    glTexImage2D(target, (GLint)k, (GLint)info.internal, (GLsizei)l->width, (GLsizei)l->height, 0, l->format, l->type, p);
  }
  glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
  glTexParameteri(target, GL_TEXTURE_WRAP_S, (GLint)info.wrapS);
  glTexParameteri(target, GL_TEXTURE_WRAP_T, (GLint)info.wrapT);
  glTexParameteri(target, GL_TEXTURE_MIN_FILTER, (GLint)info.minFilter);
  glTexParameteri(target, GL_TEXTURE_MAG_FILTER, (GLint)info.magFilter);
  if (!rectangle) {
    glTexParameteri(target, GL_TEXTURE_BASE_LEVEL, (GLint)info.base);
    glTexParameteri(target, GL_TEXTURE_MAX_LEVEL, (GLint)info.maxLevel);
    glTexParameterf(target, GL_TEXTURE_MIN_LOD, info.minLod);
    glTexParameterf(target, GL_TEXTURE_MAX_LOD, info.maxLod);
  }
  glTexParameterfv(target, GL_TEXTURE_BORDER_COLOR, info.border);
  if (info.bias != 0) notAsGl("a per-texture LOD bias", call);
  return target;
}

static void unitOn(int unit, GLuint name, const uint8_t *container, int rectangle, uint32_t mode, const float *envColor,
                   float unitBias, uint32_t call) {
  GLenum target;
  glActiveTextureARB(GL_TEXTURE0_ARB + unit);
  glDisable(GL_TEXTURE_2D);
  glDisable(GL_TEXTURE_RECTANGLE_EXT);
  if (container == NULL) return;
  target = textureOf(name, container, rectangle, call);
  glEnable(target);
  if (mode == GL_COMBINE_ARB) notAsGl("a texture combine mode", call);
  glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, (GLint)mode);
  glTexEnvfv(GL_TEXTURE_ENV, GL_TEXTURE_ENV_COLOR, envColor);
  glTexEnvf(GL_TEXTURE_FILTER_CONTROL_EXT, GL_TEXTURE_LOD_BIAS_EXT, unitBias);
}

static void stateOn(const XenosGLDState *s, const XenosGLDRaster *rs, uint32_t call) {
  if (s->scissorOn) { glEnable(GL_SCISSOR_TEST); glScissor((GLint)s->scissorX, (GLint)s->scissorY, (GLsizei)s->scissorW, (GLsizei)s->scissorH); }
  else glDisable(GL_SCISSOR_TEST);
  glColorMask(s->colorMask & 8 ? GL_TRUE : GL_FALSE, s->colorMask & 4 ? GL_TRUE : GL_FALSE, s->colorMask & 2 ? GL_TRUE : GL_FALSE,
              s->colorMask & 1 ? GL_TRUE : GL_FALSE);
  glDepthMask(rs->depthMask ? GL_TRUE : GL_FALSE);
  glStencilMask(rs->stencilWriteMask);
  if (rs->dither) glEnable(GL_DITHER); else glDisable(GL_DITHER);
  (void)call;
}

static void drawOne(uint32_t slot, uint32_t count, const uint8_t *const *list, const XenosGLDState *s, const XenosGLDRaster *rs,
                    int hasUnit, const uint8_t *container, const uint8_t *container1, const float *env, const float *env1,
                    float bias, float bias1, GLuint *names, uint32_t width, uint32_t height, uint32_t call) {
  const int rectangle = s->targets[0] == XGS_TARGET_RECTANGLE;
  const int textured = (s->targets[0] == XGS_TARGET_2D || rectangle) && hasUnit;
  const int two = textured && !rectangle && s->targets[1] == XGS_TARGET_2D && container1 != NULL;
  GLenum mode;
  uint32_t k;
  stateOn(s, rs, call);
  if (s->blendOn) {
    glEnable(GL_BLEND);
    glBlendFuncSeparateEXT(s->srcRGB, s->dstRGB, s->srcA, s->dstA);
    glBlendEquationSeparateEXT(rs->equationRGB ? rs->equationRGB : GL_FUNC_ADD, rs->equationAlpha ? rs->equationAlpha : GL_FUNC_ADD);
    glBlendColor(rs->blendColor[0], rs->blendColor[1], rs->blendColor[2], rs->blendColor[3]);
  } else glDisable(GL_BLEND);
  if (s->alphaTest) { glEnable(GL_ALPHA_TEST); glAlphaFunc(s->alphaFunc, s->alphaRef); } else glDisable(GL_ALPHA_TEST);
  if (s->depthTest) { glEnable(GL_DEPTH_TEST); glDepthFunc(rs->depthFunc); } else glDisable(GL_DEPTH_TEST);
  if (rs->offsetFill) { glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(rs->offsetFactor, rs->offsetUnits); }
  else glDisable(GL_POLYGON_OFFSET_FILL);
  if (s->stencilTest) {
    glEnable(GL_STENCIL_TEST);
    glStencilFunc(rs->stencilFunc, (GLint)rs->stencilRef, rs->stencilValueMask);
    glStencilOp(rs->stencilFail, rs->stencilDepthFail, rs->stencilPass);
    if (rs->backStencilFunc != rs->stencilFunc || rs->backStencilFail != rs->stencilFail ||
        rs->backStencilDepthFail != rs->stencilDepthFail || rs->backStencilPass != rs->stencilPass)
      notAsGl("a two-sided stencil", call);
  } else glDisable(GL_STENCIL_TEST);
  glShadeModel(s->shade == GL_FLAT ? GL_FLAT : GL_SMOOTH);
  if (s->fog) notAsGl("fog", call);
  if (s->logicOp) notAsGl("a logic operation", call);
  if ((s->polygonFront && s->polygonFront != GL_FILL) || (s->polygonBack && s->polygonBack != GL_FILL)) notAsGl("a polygon mode", call);
  unitOn(0, names[0], textured ? container : NULL, rectangle, s->env[0] >> 16, env, bias, call);
  unitOn(1, names[1], two ? container1 : NULL, 0, s->env1 >> 16, env1, bias1, call);
  glActiveTextureARB(GL_TEXTURE0_ARB);
  switch (slot) {
    case 11: mode = GL_TRIANGLES; break;
    case 12: mode = GL_TRIANGLE_FAN; break;
    case 13: mode = GL_TRIANGLE_STRIP; break;
    case 14: mode = GL_QUADS; break;
    case 15: mode = GL_QUAD_STRIP; break;
    default: mode = GL_POLYGON; break;                 /* 10 and 18 (polygons by pointers) */
  }
  glBegin(mode);
  for (k = 0; k < count; k++) {
    const uint8_t *v = list[k];
    const float x = be32f(v + XGS_V_WINDOW), y = be32f(v + XGS_V_WINDOW + 4), z = be32f(v + XGS_V_WINDOW + 8);
    const float rw = be32f(v + XGS_V_WINDOW + 12);
    float st[2][3];
    int u;
    for (u = 0; u < 2; u++) {
      const uint32_t o = u ? XGS_V_TEX1 : XGS_V_TEX0;
      const float q = be32f(v + o + 12);
      st[u][0] = be32f(v + o); st[u][1] = be32f(v + o + 4); st[u][2] = q;
      if (q != 1.0f && q > 1e-6f && (q - rw < 0 ? rw - q : q - rw) <= 1e-6f * rw) { st[u][0] /= q; st[u][1] /= q; st[u][2] = 1; }
    }
    glColor4f(be32f(v + XGS_V_COLOR), be32f(v + XGS_V_COLOR + 4), be32f(v + XGS_V_COLOR + 8), be32f(v + XGS_V_COLOR + 12));
    glMultiTexCoord4fARB(GL_TEXTURE0_ARB, st[0][0], st[0][1], 0, st[0][2]);
    glMultiTexCoord4fARB(GL_TEXTURE1_ARB, st[1][0], st[1][1], 0, st[1][2]);
    {
      const double xn = 2.0 * x / width - 1, yn = 2.0 * y / height - 1, zn = 2.0 * (z * zScale) - 1;
      const double wc = rw != 1.0f && rw > 1e-6f ? 1.0 / rw : 1.0;
      glVertex4d(xn * wc, yn * wc, zn * wc, wc);
    }
  }
  glEnd();
}

int main(int argc, char **argv) {
  FILE *f;
  uint8_t *file;
  uint32_t version, frame, width, height, pictured, bgAddress, bgRowBytes, bgRowsTop, calls = 0, k;
  const uint8_t *picture = NULL;
  uint32_t pictureBytes = 0;
  GLuint fbo, colour, depthStencil, names[2];
  GLenum status;
  uint32_t *pixels, head[4];
  const char *dz = getenv("GL_REPLAY_DEPTH");
  GLint stencilBits = 8;
  if (argc != 3 || (f = fopen(argv[1], "rb")) == NULL) { fprintf(stderr, "usage: gl-replay RECORDING OUT\n"); return 2; }
  fseek(f, 0, SEEK_END); size = (size_t)ftell(f); fseek(f, 0, SEEK_SET);
  file = malloc(size ? size : 1);
  if (fread(file, 1, size, f) != size) { fprintf(stderr, "gl-replay: short read\n"); return 2; }
  fclose(f);
  data = file;
  if (get32() != 0x58524331 || (version = get32()) != 4) { fprintf(stderr, "gl-replay: not a recording of version 4\n"); return 2; }
  frame = get32(); stateWords = get32(); rasterWords = get32();
  if (stateWords != sizeof(XenosGLDState) / 4 || rasterWords * 4 > offsetof(XenosGLDRaster, clearDepth) ||
      offsetof(XenosGLDRaster, clearDepth) - rasterWords * 4 >= 8) { fprintf(stderr, "gl-replay: the state's words differ\n"); return 2; }
  (void)getD(); zScale = getD();
  for (k = 0; k < 9; k++) (void)get32();              /* homogeneous .. border black: the GPU path's settings, not GL's */
  (void)get32();                                     /* lod */
  if (get32() != 'B') { fprintf(stderr, "gl-replay: no begin\n"); return 2; }
  width = get32(); height = get32(); pictured = get32(); bgAddress = get32(); bgRowBytes = get32(); bgRowsTop = get32();
  (void)bgAddress;

  glutInit(&argc, argv);
  glutInitDisplayMode(GLUT_RGBA | GLUT_DEPTH | GLUT_STENCIL);
  glutInitWindowSize(64, 64);
  glutCreateWindow("gl-replay");
  glGenFramebuffersEXT(1, &fbo);
  glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, fbo);
  glGenRenderbuffersEXT(1, &colour);
  glBindRenderbufferEXT(GL_RENDERBUFFER_EXT, colour);
  glRenderbufferStorageEXT(GL_RENDERBUFFER_EXT, GL_RGBA8, (GLsizei)width, (GLsizei)height);
  glFramebufferRenderbufferEXT(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT, GL_RENDERBUFFER_EXT, colour);
  glGenRenderbuffersEXT(1, &depthStencil);
  glBindRenderbufferEXT(GL_RENDERBUFFER_EXT, depthStencil);
  glRenderbufferStorageEXT(GL_RENDERBUFFER_EXT, GL_DEPTH24_STENCIL8_EXT, (GLsizei)width, (GLsizei)height);
  glFramebufferRenderbufferEXT(GL_FRAMEBUFFER_EXT, GL_DEPTH_ATTACHMENT_EXT, GL_RENDERBUFFER_EXT, depthStencil);
  glFramebufferRenderbufferEXT(GL_FRAMEBUFFER_EXT, GL_STENCIL_ATTACHMENT_EXT, GL_RENDERBUFFER_EXT, depthStencil);
  if ((status = glCheckFramebufferStatusEXT(GL_FRAMEBUFFER_EXT)) != GL_FRAMEBUFFER_COMPLETE_EXT) {
    fprintf(stderr, "gl-replay: the framebuffer is incomplete (0x%x)\n", (unsigned)status);
    return 1;
  }
  glViewport(0, 0, (GLsizei)width, (GLsizei)height);
  glMatrixMode(GL_PROJECTION); glLoadIdentity();
  glMatrixMode(GL_MODELVIEW); glLoadIdentity();
  glDepthRange(0, 1);
  glDisable(GL_CULL_FACE);
  glDisable(GL_LIGHTING);
  glGenTextures(2, names);
  glClearColor(0, 0, 0, 0);
  glClearDepth(dz != NULL ? atof(dz) : 1.0);
  glClearStencil(0);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

  for (;;) {
    const uint32_t type = get32();
    XenosGLDState s;
    XenosGLDRaster rs;
    if (bad) { fprintf(stderr, "gl-replay: the recording ends inside a call (%u read)\n", calls); return 2; }
    if (type == 'E') break;
    if (type == 'P' || type == 'T') {
      const uint32_t address = type == 'T' ? get32() : 0, revision = type == 'T' ? get32() : 0, bytes = get32();
      const uint8_t *p = getBytes((bytes + 3) & ~3u);
      (void)revision;
      if (type == 'P') { picture = p; pictureBytes = bytes; }
      else if (texels < kMaxTexels) { texelId[texels] = address; texelAt[texels++] = p; }
      if (type == 'P' && pictured && p != NULL && bytes >= bgRowBytes * height && bgRowBytes >= width * 4) {
        /* the frame's start: the drawable's rows, bottom row first for GL */
        uint32_t y;
        glDisable(GL_SCISSOR_TEST); glDisable(GL_BLEND); glDisable(GL_ALPHA_TEST); glDisable(GL_DEPTH_TEST);
        glDisable(GL_STENCIL_TEST); glDisable(GL_DITHER); glColorMask(1, 1, 1, 1);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, (GLint)(bgRowBytes / 4));
        for (y = 0; y < height; y++) {
          const uint32_t row = bgRowsTop ? height - 1 - y : y;
          glWindowPos2i(0, (GLint)y);
          glDrawPixels((GLsizei)width, 1, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, p + (size_t)row * bgRowBytes);
        }
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
      }
      continue;
    }
    if (type != 'C' && type != 'D') { fprintf(stderr, "gl-replay: unknown record 0x%x after %u calls\n", type, calls); return 2; }
    {
      const uint32_t slot = get32(), arg = get32();
      getState(&s, &rs);
      if (type == 'C') {
        (void)get32();                               /* the answer */
        stateOn(&s, &rs, calls);
        glClearColor(rs.clearColor[0], rs.clearColor[1], rs.clearColor[2], rs.clearColor[3]);
        glClearDepth(rs.clearDepth);
        glClearStencil((GLint)rs.clearStencil);
        glClear(arg & (GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT));
        clears++;
      } else {
        const uint32_t hasUnit = get32();
        const uint8_t *container = NULL, *container1 = NULL;
        float env[4] = {0, 0, 0, 0}, env1[4] = {0, 0, 0, 0}, bias = 0, bias1 = 0;
        const uint8_t **list;
        if (hasUnit) {
          (void)get32(); bias = getF();
          for (k = 0; k < 4; k++) env[k] = getF();
          (void)get32(); bias1 = getF();
          for (k = 0; k < 4; k++) env1[k] = getF();
          container = getBytes(kContainerBytes);
          if (get32()) container1 = getBytes(kContainerBytes);
        }
        list = malloc((arg ? arg : 1) * sizeof *list);
        for (k = 0; k < arg; k++) list[k] = getBytes(kVertexBytes);
        (void)get32();                               /* the answer */
        if (bad) { fprintf(stderr, "gl-replay: the recording ends inside a drawing (%u read)\n", calls); return 2; }
        drawOne(slot, arg, list, &s, &rs, (int)hasUnit, container, container1, env, env1, bias, bias1, names, width, height, calls);
        free(list);
        drawings++;
      }
      calls++;
    }
  }
  glFinish();
  pixels = malloc((size_t)width * height * 4);
  glPixelStorei(GL_PACK_ALIGNMENT, 4);
  glReadPixels(0, 0, (GLsizei)width, (GLsizei)height, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, pixels);
  {
    const GLenum e = glGetError();
    glGetIntegerv(GL_STENCIL_BITS, &stencilBits);
    printf("recording: frame %u, %ux%u, %u calls (%u clears, %u drawings), picture %u (%u bytes), %u texture pictures; "
           "not as GL %u, levels missing %u; GL error 0x%x; stencil bits %d; GL_RENDERER %s\n", frame, width, height, calls, clears,
           drawings, pictured, pictureBytes, texels, notGl, missingLevels, (unsigned)e, (int)stencilBits, (const char *)glGetString(GL_RENDERER));
    if (e != GL_NO_ERROR) return 1;
  }
  if ((f = fopen(argv[2], "wb")) == NULL) return 1;
  head[0] = 0x58434150u; head[1] = width; head[2] = height; head[3] = width * 4;
  {
    uint32_t y, w[4];
    int failed = 0;
    for (k = 0; k < 4; k++) {                          /* big-endian words, as the capture's */
      const uint8_t b[4] = {(uint8_t)(head[k] >> 24), (uint8_t)(head[k] >> 16), (uint8_t)(head[k] >> 8), (uint8_t)head[k]};
      memcpy(&w[k], b, 4);
    }
    failed |= fwrite(w, 4, 4, f) != 4;
    for (y = 0; y < height; y++) {                     /* the top row first; each word ARGB, big-endian */
      const uint32_t *row = pixels + (size_t)(height - 1 - y) * width;
      uint32_t x;
      for (x = 0; x < width; x++) {
        const uint32_t p = row[x];
        const uint8_t b[4] = {(uint8_t)(p >> 24), (uint8_t)(p >> 16), (uint8_t)(p >> 8), (uint8_t)p};
        failed |= fwrite(b, 1, 4, f) != 4;
      }
    }
    if (fclose(f) != 0 || failed) return 1;
  }
  return 0;
}
