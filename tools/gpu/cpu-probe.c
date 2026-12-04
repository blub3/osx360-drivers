/*
 * cpu-probe.c
 * GPU plan step 4.3, r3c and r3d: the CPU path of "GPU alone" inside the GLD (GLDriverXenos-alone on GLDriver, through
 * GL_RESOURCES) against GLRendererFloat in the same program. Random updates of the compositor's kinds: fills, textures 1:1
 * and scaled, nearest and linear, CoreGraphics' four combiner set-ups, the constant colour, blending, alpha test, scissor,
 * colours per vertex, now and then corners off the pixel grid. Everything in memory; the "screen" is a buffer here.
 *   cpu-probe compare UPDATES SEED    r3c: every pixel within its limit (see below)
 *   (compare: exit 3 when our attach is refused, after a summary of the updates before it)
 *   CPU_PROBE_LARGE: a 1024 x 768 screen and updates up to 512 x 512 (h7, the times of large updates)
 *   CPU_PROBE_NEAR: nearest layers with edges and texture coordinates up to 1/16 off whole numbers (h8b)
 *   CPU_PROBE_STRETCH: about half the layers after the first become stretched copies as the compositor draws them (c2c):
 *                      one unit (set A or MODULATE), nearest, clamped to the edge, 1/4 to 1 texel per pixel in each
 *                      direction (3 in 4) or 5/4 to 3 (shrinking, refused since c2c), now and then mirrored, an opaque or faded colour, alpha test only GREATER 0 with an
 *                      opaque colour; at the end the number of stretched layers drawn
 *   CPU_PROBE_STRETCH=linear (c3c): the same, linear filtered (the textures are premultiplied, so an alpha-tested blended
 *                      one may go to the GPU's filter shader, which the pretend build uses only with XENOS_SHADER_FILTER=1)
 *   CPU_PROBE_SHADOW (b04t, B-04's shadows and wraps): about half the layers after the first become magnified nearest copies
 *                      as WindowServer draws its window shadows and frame pieces: half of them shadows (a 75 x 87 GL_ALPHA
 *                      texture, MODULATE with opaque black, alpha test GREATER 0, blend ONE, ONE_MINUS_SRC_ALPHA), half
 *                      copies of the RGBA textures; wrap GL_CLAMP on all copies and half the shadows (CLAMP_TO_EDGE on the
 *                      rest); 3 in 4 with every sample inside the texture (taken since B-04), 1 in 4 starting up to 3 texels
 *                      before it (a GL_CLAMP one then refused); at the end the counts. Wraps are put back to CLAMP_TO_EDGE after
 *                      each such layer (the texture objects are shared with the other layers and units).
 *   cpu-probe selftest                the per-pixel limit rule on fixed layers (no GL)
 *   cpu-probe refuse KIND             r3d: KIND decal, pixels, program (a fragment program bound and on): the update is given
 *                                     up, the next attach refused
 * The limit of a pixel: 0 under an opaque nearest 1:1 layer; 1 under an opaque scaled, filtered or several-unit layer; each
 * blended layer adds 1 (a faded or scaled one 2) to what is below it.
 * Nearest-filtered layers have all their texture coordinates moved by 1/64 texel (the owner's "Off the edges"): which texel a
 * sample exactly on the edge between two gives is not said by GL, and GLRendererFloat (float) and the CPU path (double) round
 * it differently. Without the move every coordinate at a pixel centre is a multiple of 1/32 (starts in halves, corners off the
 * grid in eighths, scales in quarters), so with it none lies closer than 1/64 texel to an edge.
 */
#include <OpenGL/CGLCurrent.h>
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* The screen and the largest update: 300 x 200 and 150 x 110, or with CPU_PROBE_LARGE (h7) 1024 x 768 and 512 x 512. */
enum { TEXTURES = 3, MAX_SW = 1024, MAX_SH = 768, MAX_W = 512, MAX_H = 512 };
static int SW = 300, SH = 200, MAXW = 150, MAXH = 110;
static uint32_t screen[MAX_SW * MAX_SH], ref[MAX_W * MAX_H], own[MAX_W * MAX_H], below[MAX_W * MAX_H];
static uint32_t random32;
static unsigned beyondRGB, worstRGB;       /* the same counted on red, green and blue only (the screen has no use for alpha) */
static GLuint texture[2][TEXTURES];
enum { SHADOW_W = 75, SHADOW_H = 87 };      /* b03-5's shadow texture */
static GLuint shadowTexture[2];
static uint8_t shadowImage[SHADOW_W * SHADOW_H];
static unsigned shadowLayers, clampLayers, outsideLayers;
static uint32_t *image[TEXTURES];
static const int sizes[TEXTURES][3] = {{120, 90, 120}, {64, 64, 64}, {100, 50, 128}};
static unsigned errors;

static uint32_t pick(uint32_t limit) { random32 = random32 * 1664525u + 1013904223u; return (random32 >> 8) % limit; }
static void check(const char *what, int which) {
  GLenum e = glGetError();
  if (e) { errors++; if (errors < 20) printf("GL error 0x%x at %s (%s)\n", (unsigned)e, what, which ? "reference" : "ours"); }
}

static CGLContextObj context(GLint renderer) {
  CGLPixelFormatAttribute list[] = {kCGLPFAOffScreen, kCGLPFAColorSize, 32, kCGLPFAAlphaSize, 8, kCGLPFARendererID, (CGLPixelFormatAttribute)renderer, 0};
  CGLPixelFormatObj format = NULL;
  CGLContextObj c = NULL;
  long count = 0;
  if (CGLChoosePixelFormat(list, &format, &count) || !format || CGLCreateContext(format, NULL, &c)) return NULL;
  CGLDestroyPixelFormat(format);
  return c;
}

static void setup(CGLContextObj c, int which) {
  int i;
  CGLSetCurrentContext(c);
  glDisable(GL_DITHER);
  glGenTextures(TEXTURES, texture[which]);
  for (i = 0; i < TEXTURES; i++) {
    glBindTexture(GL_TEXTURE_RECTANGLE_EXT, texture[which][i]);
    glPixelStorei(GL_UNPACK_CLIENT_STORAGE_APPLE, i != 1);
    glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, sizes[i][2]);
    glTexImage2D(GL_TEXTURE_RECTANGLE_EXT, 0, GL_RGBA8, sizes[i][0], sizes[i][1], 0, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, image[i]);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    check("texture", which);
  }
  glPixelStorei(GL_UNPACK_CLIENT_STORAGE_APPLE, 0);
  if (getenv("CPU_PROBE_SHADOW")) {       /* the shadow texture (b04t): GL_ALPHA, bytes, rows of 75 */
    glGenTextures(1, &shadowTexture[which]);
    glBindTexture(GL_TEXTURE_RECTANGLE_EXT, shadowTexture[which]);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_RECTANGLE_EXT, 0, GL_ALPHA, SHADOW_W, SHADOW_H, 0, GL_ALPHA, GL_UNSIGNED_BYTE, shadowImage);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    check("shadow texture", which);
  }
}

typedef struct {
  int kind;                            /* 0 fill, 1 set A, 2 set A with the constant alpha, 3 the unit-1 set, 4 the three-unit set, 5 MODULATE */
  int t, t1, t2, blend, src, linear, scaled, alphaTest, scissor, smooth, fraction;
  float x, y, w, h, s, u, sw, sh;      /* position and size; texture position and size (sw x sh texels over w x h pixels) */
  unsigned c[4][4], k[4], ref;         /* colours of the corners, constant colour, alpha reference */
  int sx, sy, sxw, syh;
  int noUnit2;                         /* diagnosis only: the three-unit set without its third unit */
  float nudge;                         /* diagnosis only: added to unit 1's coordinates */
  int clamp;                           /* CPU_PROBE_STRETCH: wrap CLAMP_TO_EDGE set on unit 0 */
  int shadow;                          /* CPU_PROBE_SHADOW: unit 0 the shadow texture */
  GLenum wrap;                         /* CPU_PROBE_SHADOW: this wrap on unit 0 (both directions), put back after the layer */
} Layer;
static unsigned stretchedLayers, stretchedUpdates;

static void env(GLenum n, GLint v) { glTexEnvi(GL_TEXTURE_ENV, n, v); }
static void setA(GLint alphaSource) {
  env(GL_TEXTURE_ENV_MODE, GL_COMBINE); env(GL_COMBINE_RGB, GL_MODULATE); env(GL_COMBINE_ALPHA, GL_MODULATE);
  env(GL_SOURCE0_RGB, GL_PREVIOUS); env(GL_SOURCE0_ALPHA, GL_PREVIOUS); env(GL_SOURCE1_RGB, GL_TEXTURE); env(GL_SOURCE1_ALPHA, alphaSource);
  env(GL_OPERAND0_RGB, GL_SRC_COLOR); env(GL_OPERAND0_ALPHA, GL_SRC_ALPHA); env(GL_OPERAND1_RGB, GL_SRC_COLOR); env(GL_OPERAND1_ALPHA, GL_SRC_ALPHA);
}
static void bindUnit(GLenum unit, GLuint name, int linear, int clamp) {
  glActiveTexture(unit);
  glEnable(GL_TEXTURE_RECTANGLE_EXT);
  glBindTexture(GL_TEXTURE_RECTANGLE_EXT, name);
  glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_MIN_FILTER, linear ? GL_LINEAR : GL_NEAREST);
  glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_MAG_FILTER, linear ? GL_LINEAR : GL_NEAREST);
  if (clamp) {        /* the default of a rectangle texture, said explicitly (c2c) */
    glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  }
}
static void unitOff(GLenum unit) { glActiveTexture(unit); glDisable(GL_TEXTURE_RECTANGLE_EXT); glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE); }

static void draw(const Layer *l, int which, const char *extra) {
  static const float ones[4] = {0, 1, 1, 0}, downs[4] = {0, 0, 1, 1};
  const GLfloat k[4] = {l->k[0] / 255.0f, l->k[1] / 255.0f, l->k[2] / 255.0f, l->k[3] / 255.0f};
  const float e = l->linear ? 0 : 1 / 64.0f;    /* off the texel edges (see the top) */
  int i;
  if (l->scissor) { glEnable(GL_SCISSOR_TEST); glScissor(l->sx, l->sy, l->sxw, l->syh); } else glDisable(GL_SCISSOR_TEST);
  if (l->blend) { glEnable(GL_BLEND); glBlendFunc(l->src ? GL_SRC_ALPHA : GL_ONE, GL_ONE_MINUS_SRC_ALPHA); } else glDisable(GL_BLEND);
  if (l->alphaTest) { glEnable(GL_ALPHA_TEST); glAlphaFunc(GL_GREATER, l->ref / 255.0f); } else glDisable(GL_ALPHA_TEST);
  unitOff(GL_TEXTURE2); unitOff(GL_TEXTURE1); unitOff(GL_TEXTURE0);
  if (l->kind != 0) bindUnit(GL_TEXTURE0, l->shadow ? shadowTexture[which] : texture[which][l->t], l->linear, l->clamp);
  if (l->kind != 0 && l->wrap) {
    glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_WRAP_S, (GLint)l->wrap);
    glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_WRAP_T, (GLint)l->wrap);
  }
  if (l->kind == 1 || l->kind == 4) setA(GL_TEXTURE);
  if (l->kind == 2) { setA(GL_CONSTANT); glTexEnvfv(GL_TEXTURE_ENV, GL_TEXTURE_ENV_COLOR, k); }
  if (l->kind == 3) {
    bindUnit(GL_TEXTURE1, texture[which][l->t1], l->linear, 0);
    env(GL_TEXTURE_ENV_MODE, GL_COMBINE); env(GL_COMBINE_RGB, GL_MODULATE); env(GL_COMBINE_ALPHA, GL_MODULATE);
    env(GL_SOURCE0_RGB, GL_CONSTANT); env(GL_SOURCE0_ALPHA, GL_CONSTANT); env(GL_SOURCE1_RGB, GL_CONSTANT); env(GL_SOURCE1_ALPHA, GL_CONSTANT);
    env(GL_OPERAND0_RGB, GL_SRC_COLOR); env(GL_OPERAND0_ALPHA, GL_SRC_ALPHA); env(GL_OPERAND1_RGB, GL_SRC_ALPHA); env(GL_OPERAND1_ALPHA, GL_SRC_ALPHA);
    glTexEnvfv(GL_TEXTURE_ENV, GL_TEXTURE_ENV_COLOR, k);
  }
  if (l->kind == 4) {
    bindUnit(GL_TEXTURE1, texture[which][l->t1], l->linear, 0);
    env(GL_TEXTURE_ENV_MODE, GL_COMBINE); env(GL_COMBINE_RGB, GL_SUBTRACT); env(GL_COMBINE_ALPHA, GL_REPLACE);
    env(GL_SOURCE0_RGB, GL_TEXTURE); env(GL_SOURCE0_ALPHA, GL_PREVIOUS); env(GL_SOURCE1_RGB, GL_PREVIOUS); env(GL_SOURCE1_ALPHA, GL_PREVIOUS);
    env(GL_OPERAND0_RGB, GL_SRC_COLOR); env(GL_OPERAND0_ALPHA, GL_SRC_ALPHA); env(GL_OPERAND1_RGB, GL_SRC_COLOR); env(GL_OPERAND1_ALPHA, GL_SRC_ALPHA);
    if (!l->noUnit2) {
    bindUnit(GL_TEXTURE2, texture[which][l->t2], l->linear, 0);
    env(GL_TEXTURE_ENV_MODE, GL_COMBINE); env(GL_COMBINE_RGB, GL_MODULATE); env(GL_COMBINE_ALPHA, GL_MODULATE);
    env(GL_SOURCE0_RGB, GL_PREVIOUS); env(GL_SOURCE0_ALPHA, GL_PREVIOUS); env(GL_SOURCE1_RGB, GL_PRIMARY_COLOR); env(GL_SOURCE1_ALPHA, GL_PRIMARY_COLOR);
    env(GL_OPERAND0_RGB, GL_SRC_COLOR); env(GL_OPERAND0_ALPHA, GL_SRC_ALPHA); env(GL_OPERAND1_RGB, GL_SRC_COLOR); env(GL_OPERAND1_ALPHA, GL_SRC_ALPHA);
    }
  }
  glActiveTexture(GL_TEXTURE0);
  if (l->kind == 5) env(GL_TEXTURE_ENV_MODE, GL_MODULATE);
  if (extra && !strcmp(extra, "decal")) env(GL_TEXTURE_ENV_MODE, GL_DECAL);
  check("state", which);
  glBegin(GL_QUADS);
  for (i = 0; i < 4; i++) {
    glColor4ub((GLubyte)l->c[i][0], (GLubyte)l->c[i][1], (GLubyte)l->c[i][2], (GLubyte)l->c[i][3]);
    glTexCoord2f(l->s + e + ones[i] * l->sw, l->u + e + downs[i] * l->sh);
    glMultiTexCoord2f(GL_TEXTURE1, l->s * 0.5f + 1 + e + l->nudge + ones[i] * l->sw, l->u * 0.5f + 1 + e + l->nudge + downs[i] * l->sh);
    glMultiTexCoord2f(GL_TEXTURE2, 2 + e + ones[i] * l->sw, 3 + e + downs[i] * l->sh);
    glVertex2f(l->x + ones[i] * l->w, l->y + downs[i] * l->h);
  }
  glEnd();
  check("drawing", which);
  if (l->kind != 0 && l->wrap) {          /* back to the rectangle texture's default (b04t) */
    glActiveTexture(GL_TEXTURE0);
    glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    check("wrap back", which);
  }
}

static void makeLayer(Layer *l, int w, int h, int first) {
  int i, k;
  memset(l, 0, sizeof *l);
  l->kind = first ? 0 : (int)pick(6);
  l->t = (int)pick(TEXTURES); l->t1 = (int)pick(TEXTURES); l->t2 = (int)pick(TEXTURES);
  l->w = first ? (float)w : (float)(1 + pick((uint32_t)w)); l->h = first ? (float)h : (float)(1 + pick((uint32_t)h));
  l->x = first ? 0 : (float)pick((uint32_t)w) - 8; l->y = first ? 0 : (float)pick((uint32_t)h) - 8;
  l->fraction = !first && pick(5) == 0;
  if (l->fraction) { l->x += 0.125f + 0.25f * (float)pick(3); l->y += 0.375f; l->w += 0.25f; }
  l->scaled = !first && l->kind && pick(3) == 0;
  l->linear = l->kind && pick(2);
  l->sw = l->w * (l->scaled ? (0.25f + 0.25f * (float)pick(12)) : 1); l->sh = l->h * (l->scaled ? (0.25f + 0.25f * (float)pick(12)) : 1);
  l->s = (float)pick(30); l->u = (float)pick(20);
  l->smooth = !first && pick(4) == 0;
  for (k = 0; k < 4; k++) l->c[0][k] = first ? 255 : pick(256);
  if (l->kind == 0 && !first && pick(2)) l->c[0][3] = 255;
  if (l->kind && pick(3)) l->c[0][0] = l->c[0][1] = l->c[0][2] = l->c[0][3] = pick(2) ? 255 : pick(256);
  for (i = 1; i < 4; i++) for (k = 0; k < 4; k++) l->c[i][k] = l->smooth ? pick(256) : l->c[0][k];
  for (k = 0; k < 4; k++) l->k[k] = pick(256);
  l->blend = !first && pick(3) != 0;
  l->src = l->blend && !l->kind && pick(2);
  l->alphaTest = !first && pick(6) == 0; l->ref = pick(256);
  l->scissor = !first && pick(4) == 0; l->sx = (int)pick((uint32_t)w); l->sy = (int)pick((uint32_t)h); l->sxw = (int)pick((uint32_t)w); l->syh = (int)pick((uint32_t)h);
}

/* the limit of a layer for a pixel it covers (see the top) */
static unsigned layerLimit(const Layer *l, unsigned below) {
  const int simple = (l->kind == 0 || l->kind == 1 || l->kind == 5) && !l->scaled && !l->linear && !l->smooth && !l->fraction;
  const int faded = l->kind && l->c[0][3] != 255;
  if (!l->blend) return simple ? 0 + (faded ? 1 : 0) : 1;
  return below + 1 + (faded ? 1 : 0) + (simple ? 0 : 1);
}

/* The limit of the pixel (px, py) (from the top) of an update of height h under its layers. A pixel whose centre lies in a
   layer, more than 1/1000 from its edges, gets that layer's limit; one in the layer's margin (the edge band, and for layers
   off the grid or stretched one pixel more around them: corners off the grid) may or may not be drawn by it, so it gets the
   larger of the two limits (c3c: an unblended stretched layer's margin set the limit to 1 over pixels it does not cover, where
   a blended stretched layer showed, limit 2). A layer whose scissor keeps it off the pixel does not count. */
static unsigned pixelLimit(const Layer *list, int layers, int px, int py, int h) {
  unsigned limit = 0;
  int j;
  for (j = 0; j < layers; j++) {
    const Layer *l = &list[j];
    const float m = l->fraction || l->scaled ? 1.0f : 0.0f, cx = px + 0.5f, cy = py + 0.5f, e = 0.001f;
    unsigned with;
    if (cx < l->x - m || cx > l->x + l->w + m || cy < l->y - m || cy > l->y + l->h + m) continue;
    /* and inside its scissor (window coordinates, from the bottom; the picture's rows are from the top): a layer the scissor
       keeps off this pixel neither draws it nor changes its limit (fixed after h8b-1, which tripped on an opaque fill whose
       rectangle covered pixels its scissor kept it from drawing) */
    if (l->scissor && (px < l->sx || px >= l->sx + l->sxw || h - 1 - py < l->sy || h - 1 - py >= l->sy + l->syh)) continue;
    with = layerLimit(l, limit);
    if (cx > l->x + e && cx < l->x + l->w - e && cy > l->y + e && cy < l->y + l->h - e) limit = with;
    else if (with > limit) limit = with;
  }
  return limit;
}

/* cpu-probe selftest: pixelLimit on c3c's update 133 (the probe's numbering) and a few more; no GL. */
static int selftest(void) {
  Layer list[3];
  unsigned bad = 0;
  memset(list, 0, sizeof list);
  list[0].w = 119; list[0].h = 109;                                                   /* the opaque fill: limit 0 */
  list[1].kind = 1; list[1].scaled = 1; list[1].blend = 1; list[1].c[0][3] = 255;
  list[1].x = 0; list[1].y = 44; list[1].w = 94; list[1].h = 65;                      /* blended stretched: + 2 */
  list[2].kind = 1; list[2].scaled = 1; list[2].c[0][3] = 255;
  list[2].x = 45; list[2].y = 25; list[2].w = 74; list[2].h = 84;                     /* unblended stretched: 1 */
#define EXPECT(n, px, py, want) do { unsigned got = pixelLimit(list, n, px, py, 109); if (got != (want)) { bad++; printf("selftest: %d layers (%d,%d): limit %u, %u wanted\n", n, px, py, got, (unsigned)(want)); } } while (0)
  EXPECT(3, 44, 61, 2);      /* c3c: in the unblended layer's margin over the blended one: the larger */
  EXPECT(3, 44, 107, 2);
  EXPECT(3, 46, 61, 1);      /* inside the unblended layer */
  EXPECT(3, 45, 61, 1);      /* centre 45.5: inside */
  EXPECT(3, 30, 61, 2);      /* the blended layer only */
  EXPECT(3, 30, 20, 0);      /* the fill only */
  EXPECT(3, 100, 30, 1);     /* inside the unblended layer only (above the blended one) */
  EXPECT(3, 44, 30, 1);      /* the unblended layer's margin over the fill: the larger of 0 and 1 */
  EXPECT(2, 44, 61, 2);
  list[2].x = 45.25f;        /* corners off the grid: centre 45.5 is inside by 1/4 */
  EXPECT(3, 45, 61, 1);
  list[2].x = 45.5f;         /* centre on the edge: either */
  EXPECT(3, 45, 61, 2);
  list[2].scissor = 1; list[2].sx = 0; list[2].sy = 0; list[2].sxw = 40; list[2].syh = 109;   /* its scissor keeps it off */
  EXPECT(3, 100, 30, 0);
#undef EXPECT
  printf("cpu-probe selftest: %s (%u wrong)\n", bad ? "FAIL" : "PASS", bad);
  return bad != 0;
}

static int update(CGLContextObj ours, CGLContextObj reference, unsigned n, const char *refuseKind, unsigned *worst, unsigned *beyond, unsigned long *compared) {
  const int w = 16 + (int)pick(MAXW - 16), h = 16 + (int)pick(MAXH - 16), x = (int)pick((uint32_t)(SW - w)), y = (int)pick((uint32_t)(SH - h));
  int layers = 1 + (int)pick(5);
  Layer list[6];
  char text[128];
  int k, j;
  CGLError e;
  const int shown = getenv("CPU_PROBE_SHOW") && (unsigned)atoi(getenv("CPU_PROBE_SHOW")) == n;
  const char *off = shown ? getenv("CPU_PROBE_OFF") : NULL;
  unsigned here = 0;
  int bx0 = 1 << 30, by0 = 1 << 30, bx1 = -1, by1 = -1;
  for (k = 0; k < layers; k++) makeLayer(&list[k], w, h, k == 0);
  /* CPU_PROBE_NEAR (h8b): nearest-filtered layers not otherwise off the grid get each edge and each texture coordinate up to
     1/16 off its whole number, as the Dock's tiles are; GL's picture must stay the whole-number one */
  for (k = 1; getenv("CPU_PROBE_NEAR") && k < layers; k++) {
    Layer *l = &list[k];
    float e[4];
    if (l->linear || l->fraction || l->scaled) continue;
    for (j = 0; j < 4; j++) e[j] = ((float)pick(2001) - 1000.0f) / 1000.0f * (1.0f / 16 - 0.001f);
    l->x += e[0]; l->w += e[1] - e[0];
    l->y += e[2]; l->h += e[3] - e[2];
    l->s += ((float)pick(2001) - 1000.0f) / 1000.0f * (1.0f / 16 - 0.001f);
    l->u += ((float)pick(2001) - 1000.0f) / 1000.0f * (1.0f / 16 - 0.001f);
    l->sw = l->w; l->sh = l->h;        /* still one texel per pixel */
  }
  /* CPU_PROBE_STRETCH (c2c): stretched nearest copies as the compositor draws them (see the top). Every sample stays 1/64 texel
     off a texel edge: the scales are quarters, so a pixel centre's coordinate is a multiple of 1/8, moved by 1/64 in draw().
     CPU_PROBE_STRETCH=linear (c3c): linear ones, not moved. The random picks are the same in both. */
  {
    int any = 0;
    for (k = 1; getenv("CPU_PROBE_STRETCH") && k < layers; k++) {
      Layer *l = &list[k];
      /* mostly not shrinking (what the GPU part takes since c2c), now and then shrinking (refused) */
      const float a = pick(4) ? 0.25f * (float)(1 + pick(4)) : 1.25f + 0.25f * (float)pick(8);
      const float b = pick(4) ? 0.25f * (float)(1 + pick(4)) : 1.25f + 0.25f * (float)pick(8);
      unsigned colour;
      if (pick(2)) continue;
      l->kind = pick(4) ? 1 : 5;
      l->scaled = 1; l->linear = !strcmp(getenv("CPU_PROBE_STRETCH"), "linear"); l->fraction = 0; l->smooth = 0; l->clamp = 1;
      l->sw = l->w * a; l->sh = l->h * b;
      l->s = (float)pick(40) - 5; l->u = (float)pick(30) - 5;        /* now and then past the texture's edges: clamped */
      if (pick(4) == 0) { l->s += l->sw; l->sw = -l->sw; }            /* mirrored in x */
      if (pick(6) == 0) { l->u += l->sh; l->sh = -l->sh; }            /* or in y */
      colour = pick(3) ? 255 : pick(256);
      l->alphaTest = pick(4) == 0; l->ref = 0;
      if (l->alphaTest) colour = 255;
      for (j = 0; j < 4; j++) l->c[j][0] = l->c[j][1] = l->c[j][2] = l->c[j][3] = colour;
      stretchedLayers++; any = 1;
    }
    stretchedUpdates += any;
  }
  /* CPU_PROBE_SHADOW (b04t): shadows and GL_CLAMP copies (see the top). Magnified only (1/4 to 1 texel per pixel), the
     layer made narrower or lower where its texels would not fit in the texture. */
  for (k = 1; getenv("CPU_PROBE_SHADOW") && k < layers; k++) {
    Layer *l = &list[k];
    const float a = 0.25f * (float)(1 + pick(4)), b = 0.25f * (float)(1 + pick(4));
    int tw, th;
    unsigned colour;
    if (pick(2)) continue;
    l->shadow = pick(2) == 0;
    l->scaled = 1; l->linear = 0; l->fraction = 0; l->smooth = 0; l->clamp = 0;
    l->x = (float)(int)l->x; l->y = (float)(int)l->y; l->w = (float)(int)l->w; l->h = (float)(int)l->h;   /* on the grid */
    if (l->w < 1) l->w = 1;
    if (l->h < 1) l->h = 1;
    l->wrap = !l->shadow || pick(2) ? GL_CLAMP : GL_CLAMP_TO_EDGE;
    tw = l->shadow ? SHADOW_W : sizes[l->t][0]; th = l->shadow ? SHADOW_H : sizes[l->t][1];
    if (l->w * a > (float)tw - 1) l->w = (float)(int)(((float)tw - 1) / a);
    if (l->h * b > (float)th - 1) l->h = (float)(int)(((float)th - 1) / b);
    l->sw = l->w * a; l->sh = l->h * b;
    l->s = (float)pick((uint32_t)((float)tw - l->sw)); l->u = (float)pick((uint32_t)((float)th - l->sh));
    if (pick(4) == 0) { l->s -= (float)(1 + pick(3)); outsideLayers++; }      /* samples before the texture's left edge */
    if (pick(4) == 0) { l->s += l->sw; l->sw = -l->sw; }                     /* mirrored in x */
    if (pick(6) == 0) { l->u += l->sh; l->sh = -l->sh; }                     /* or in y */
    if (l->shadow) {
      l->kind = 5; l->blend = 1; l->src = 0; l->alphaTest = 1; l->ref = 0;
      for (j = 0; j < 4; j++) { l->c[j][0] = l->c[j][1] = l->c[j][2] = 0; l->c[j][3] = 255; }
      shadowLayers++;
    } else {
      l->kind = pick(4) ? 1 : 5;
      colour = pick(3) ? 255 : pick(256);
      l->alphaTest = pick(4) == 0; l->ref = 0;
      if (l->alphaTest) colour = 255;
      for (j = 0; j < 4; j++) l->c[j][0] = l->c[j][1] = l->c[j][2] = l->c[j][3] = colour;
    }
    clampLayers += l->wrap == GL_CLAMP;
  }
  if (getenv("CPU_PROBE_NUDGE")) for (k = 0; k < layers; k++) list[k].nudge = 0.25f;   /* diagnosis: unit 1 off the texel edges everywhere */
  /* for diagnosis: one feature after another turned off in the layers of the shown update (after all the random picks) */
  for (k = 1; off && k < layers; k++) {
    Layer *l = &list[k];
    if (strstr(off, "alpha")) l->alphaTest = 0;
    if (strstr(off, "linear")) l->linear = 0;
    if (strstr(off, "smooth")) { l->smooth = 0; for (j = 1; j < 4; j++) memcpy(l->c[j], l->c[0], sizeof l->c[0]); }
    if (strstr(off, "scaled")) { l->scaled = 0; l->sw = l->w; l->sh = l->h; }
    if (strstr(off, "scissor")) l->scissor = 0;
    if (strstr(off, "blend")) l->blend = 0;
    if (strstr(off, "unit2") && l->kind == 4) l->noUnit2 = 1;
    if (strstr(off, "unit1") && l->kind == 4) l->kind = 1;
    if (strstr(off, "ref0")) l->ref = 0;
    if (strstr(off, "nudge")) l->nudge = 0.25f;
  }
  if (shown)    /* for diagnosis: the layers of one update */
    for (k = 0; k < layers; k++) {
      const Layer *l = &list[k];
      printf("update %u layer %d: kind %d t %d t1 %d t2 %d at %.3f,%.3f %.3fx%.3f texels %.2f,%.2f %.2fx%.2f blend %d src %d linear %d scaled %d smooth %d alpha test %d ref %u scissor %d (%d,%d %dx%d) colour %u %u %u %u constant %u %u %u %u shadow %d wrap 0x%x\n",
             n, k, l->kind, l->t, l->t1, l->t2, l->x, l->y, l->w, l->h, l->s, l->u, l->sw, l->sh, l->blend, l->src, l->linear, l->scaled, l->smooth, l->alphaTest, l->ref,
             l->scissor, l->sx, l->sy, l->sxw, l->syh, l->c[0][0], l->c[0][1], l->c[0][2], l->c[0][3], l->k[0], l->k[1], l->k[2], l->k[3], l->shadow, (unsigned)l->wrap);
    }
  if (refuseKind) { layers = 2; list[1].kind = 1; list[1].blend = 0; list[1].scaled = 0; list[1].linear = 0; }
  unsetenv("XENOS_STANDIN");
  CGLSetCurrentContext(reference);
  for (k = 0; k < h; k++) memcpy(ref + k * w, screen + (y + k) * SW + x, (size_t)w * 4);
  memcpy(below, ref, (size_t)(w * h) * 4);
  if (CGLSetOffScreen(reference, w, h, w * 4, ref)) { printf("FAIL reference drawable\n"); return 1; }
  glViewport(0, 0, w, h); glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, w, h, 0, -1, 1); glMatrixMode(GL_MODELVIEW); glLoadIdentity();
  for (k = 0; k < layers; k++) draw(&list[k], 1, NULL);
  glFinish();
  snprintf(text, sizeof text, "%u,5,%d,%d,%d,%d;%d,%d,%d,%d", n + 1, x, y, w, h, x, y, w, h);
  setenv("XENOS_SHAPE", text, 1);
  setenv("XENOS_STANDIN", "1", 1);
  unsetenv("XENOS_SHOWN");
  CGLSetCurrentContext(ours);
  CGLClearDrawable(ours);
  e = CGLSetOffScreen(ours, w, h, w * 4, own);
  unsetenv("XENOS_STANDIN");
  if (e) { printf("our attach refused (update %u): %d\n", n, (int)e); return 2; }
  glViewport(0, 0, w, h); glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, w, h, 0, -1, 1); glMatrixMode(GL_MODELVIEW); glLoadIdentity();
  for (k = 0; k < layers; k++) {
    if (refuseKind && k == 1 && !strcmp(refuseKind, "pixels")) { glRasterPos2i(2, 10); glDrawPixels(4, 4, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, image[0]); check("draw pixels", 0); }
    if (refuseKind && k == 1 && !strcmp(refuseKind, "program")) {     /* a real program, bound and on while the layer is drawn */
      static const char text[] = "!!ARBfp1.0\nMOV result.color, fragment.color;\nEND\n";
      GLuint name = 0;
      GLint at = -1;
      glGenProgramsARB(1, &name);
      glBindProgramARB(GL_FRAGMENT_PROGRAM_ARB, name);
      glProgramStringARB(GL_FRAGMENT_PROGRAM_ARB, GL_PROGRAM_FORMAT_ASCII_ARB, (GLsizei)strlen(text), text);
      glGetIntegerv(GL_PROGRAM_ERROR_POSITION_ARB, &at);
      glEnable(GL_FRAGMENT_PROGRAM_ARB);
      printf("fragment program %u bound and on (error position %d): GL error 0x%x\n", (unsigned)name, (int)at, (unsigned)glGetError());
    }
    draw(&list[k], 0, refuseKind && k == 1 ? refuseKind : NULL);
    if (refuseKind && k == 1 && !strcmp(refuseKind, "program")) { glDisable(GL_FRAGMENT_PROGRAM_ARB); glBindProgramARB(GL_FRAGMENT_PROGRAM_ARB, 0); check("program off", 0); }
  }
  glFlush();
  if (refuseKind) return 0;
  for (k = 0; k < w * h; k++) {
    const int px = k % w, py = k / w;
    const uint32_t a = screen[(y + py) * SW + x + px], b = ref[k];
    const unsigned limit = pixelLimit(list, layers, px, py, h);
    unsigned d = 0;
    int c;
    for (c = 0; c < 32; c += 8) { int v = (int)(a >> c & 255) - (int)(b >> c & 255); if (v < 0) v = -v; if ((unsigned)v > d) d = (unsigned)v; }
    {
      unsigned rgb = 0;
      for (c = 0; c < 24; c += 8) { int v = (int)(a >> c & 255) - (int)(b >> c & 255); if (v < 0) v = -v; if ((unsigned)v > rgb) rgb = (unsigned)v; }
      if (rgb > worstRGB) worstRGB = rgb;
      if (rgb > limit) { if (beyondRGB < 10) printf("update %u (%d,%d) in RGB: ours 0x%08x reference 0x%08x, limit %u\n", n, px, py, a, b, limit); beyondRGB++; }
    }
    (*compared)++;
    if (d > *worst) *worst = d;
    if (shown && d > limit) {
      here++;
      if (px < bx0) bx0 = px;
      if (py < by0) by0 = py;
      if (px > bx1) bx1 = px;
      if (py > by1) by1 = py;
      if (getenv("CPU_PROBE_ALL") && here <= (unsigned)atoi(getenv("CPU_PROBE_ALL"))) printf("  (%d,%d) ours 0x%08x reference 0x%08x below 0x%08x\n", px, py, a, b, below[k]);
    }
    if (d > limit) { if (*beyond < 10) printf("update %u (%d,%d): ours 0x%08x reference 0x%08x, limit %u\n", n, px, py, a, b, limit); (*beyond)++; }
  }
  if (shown) printf("update %u: %u pixels beyond their limit%s", n, here, here ? "" : "\n");
  if (shown && here) printf(", within x %d..%d, y %d..%d (from the top) of %dx%d\n", bx0, bx1, by0, by1, w, h);
  return 0;
}

int main(int argc, char **argv) {
  CGLContextObj ours, reference;
  unsigned updates, n, worst = 0, beyond = 0;
  unsigned long compared = 0;
  char text[96];
  int i, k;
  if (argc == 2 && !strcmp(argv[1], "selftest")) return selftest();
  if (argc < 3) return 2;
  setvbuf(stdout, NULL, _IOLBF, 0);
  alarm(600);
  random32 = (uint32_t)(argc > 3 ? atoi(argv[3]) : 1) * 2654435761u + 3;
  for (i = 0; i < TEXTURES; i++) {
    image[i] = malloc((size_t)(sizes[i][2] * sizes[i][1] * 4));
    for (k = 0; k < sizes[i][2] * sizes[i][1]; k++) { const uint32_t a = pick(3) ? 255 : pick(256); image[i][k] = a << 24 | pick(a + 1) << 16 | pick(a + 1) << 8 | pick(a + 1); }
  }
  /* the shadow texture: a border of 0 (discarded by the alpha test), inside a smooth ramp with now and then a hole of 0
     (no random picks: the other modes keep their flow) */
  for (k = 0; k < SHADOW_W * SHADOW_H; k++) {
    const int sx = k % SHADOW_W, sy = k / SHADOW_W;
    shadowImage[k] = sx < 2 || sy < 2 || sx >= SHADOW_W - 2 || sy >= SHADOW_H - 2 || (sx * 7 + sy * 13) % 29 == 0 ? 0 : (uint8_t)(1 + (sx * 3 + sy * 5) % 255);
  }
  if (getenv("CPU_PROBE_LARGE")) { SW = MAX_SW; SH = MAX_SH; MAXW = MAX_W; MAXH = MAX_H; }
  for (k = 0; k < SW * SH; k++) screen[k] = 0xff000000u | pick(1u << 24);
  snprintf(text, sizeof text, "%lx,%u,%u,%u", (unsigned long)screen, (unsigned)(SW * 4), (unsigned)SW, (unsigned)SH);
  setenv("XENOS_SCREEN", text, 1);
  setenv("XENOS_DISPLAY", "check,100000,100000", 1);
  if (!getenv("CPU_PROBE_GPU")) setenv("XENOS_CPU", "1", 1);   /* CPU_PROBE_GPU: the real GPU draws what the GPU part understands */
  setenv("XENOS_PRETEND", "1", 1);      /* the pretend build (g3-2): only our context's request counts as the compositor's */
  ours = context(0x20200);
  unsetenv("XENOS_PRETEND");
  reference = context(0x20400);
  if (!ours || !reference) { printf("FAIL no context\n"); return 1; }
  setup(ours, 0);
  setup(reference, 1);
  if (!strcmp(argv[1], "compare")) {
    updates = (unsigned)atoi(argv[2]);
    for (n = 0; n < updates; n++) {
      const int r = update(ours, reference, n, NULL, &worst, &beyond, &compared);
      if (r == 2) {                      /* refused: the limits of the WindowServer build (g3-2) */
        printf("%u updates, %lu pixels compared, %u beyond their limit, worst difference %u, GL errors %u; stopped: our attach refused at update %u\n", n, compared, beyond, worst, errors, n);
        return 3;
      }
      if (r) return 1;
    }
    printf("%u updates, %lu pixels compared, %u beyond their limit, worst difference %u, GL errors %u\n", updates, compared, beyond, worst, errors);
    printf("red, green and blue only: %u beyond their limit, worst difference %u\n", beyondRGB, worstRGB);
    if (getenv("CPU_PROBE_STRETCH")) printf("stretched layers: %u in %u updates\n", stretchedLayers, stretchedUpdates);
    if (getenv("CPU_PROBE_SHADOW")) printf("shadow mode: %u shadows, %u copies with GL_CLAMP, %u starting before the texture\n", shadowLayers, clampLayers, outsideLayers);
    printf("%s\n", beyond || errors ? "NOT AS EXPECTED" : "AS EXPECTED");
    CGLSetCurrentContext(NULL); CGLDestroyContext(ours); CGLDestroyContext(reference);
    return beyond || errors;
  }
  if (!strcmp(argv[1], "refuse")) {
    static uint32_t before[MAX_W * MAX_H];
    int r1, r2, same;
    errors = 0;
    memcpy(before, screen, sizeof before);
    r1 = update(ours, reference, 0, argv[2], &worst, &beyond, &compared);
    same = memcmp(before, screen, sizeof before) == 0;
    r2 = update(ours, reference, 1, NULL, &worst, &beyond, &compared);
    printf("%s: the update %s; the screen %s; the next attach %s; GL errors %u\n", argv[2], r1 ? "was not drawn" : "was drawn", same ? "did not change" : "changed",
           r2 == 2 ? "was refused" : "was taken", errors);
    CGLSetCurrentContext(NULL); CGLDestroyContext(ours); CGLDestroyContext(reference);
    printf("%s\n", r1 == 0 && same && r2 == 2 ? "AS EXPECTED" : "NOT AS EXPECTED");
    return !(r1 == 0 && same && r2 == 2);
  }
  return 2;
}
