/*
 * xenos_tests.c
 * libxenos: GPU tests as user programs (GPU plan step 1.4). See xenos_tests.h.
 *
 * Memory layout of a test allocation (byte offsets):
 *   0x0000 discard page      the clear resolves the old eDRAM contents here
 *   0x1000 readback page     the result, one resolved 32 x 32 tile
 *   0x2000 rectangle         positions of the resolve rectangle (XenosGPU's display quad), UVs at 0x2040
 *   0x3000 geometry          triangle positions, UVs at 0x3040
 *   0x4000 texture           64 x 32 texels, 8 KiB
 *   0x8000 scissor target    64 x 64 resolve target, 16 KiB (resolve scissor test)
 *   0x10000 commands         up to 16 KiB
 */

#include "xenos_tests.h"
#include "xenos_staged_tests.h"
#include "xenos_vertex_tests.h"
#include "xenos_quad_tests.h"
#include "xenos_2d_catalog.h"
#include "XenosCommandCheck.h"

enum {
  kDiscard = 0x0000, kReadback = XENOS_TEST_READBACK, kRect = 0x2000, kRectUV = 0x2040, kGeometry = 0x3000,
  kGeometryUV = 0x3040, kTexture = 0x4000, kScissorTarget = 0x8000
};

static const uint32_t kEdramPitch = 160;       /* two 80-pixel eDRAM tiles per row */
static const uint32_t kEdramTile = 0x7f0;      /* beyond the 1080p desktop surface */
static const uint32_t kSentinel = 0xa5a5a5a5;
static const uint32_t kClearExpected = 0xff4cb237;   /* ChatGPT's clear colour as read back */
static const uint32_t kWhite = 0xffffffff;
static const uint32_t kTextureWidth = 64, kTextureHeight = 32;

/* gpu-textured-triangle's texture: coloured cells, boundaries one texel off the grid. */
static uint32_t textureCellColor(uint32_t cellX, uint32_t cellY) {
  uint32_t red = 19 + cellX * 23, green = 29 + cellY * 21, blue = 41 + ((cellX * 3 + cellY * 5) % 9) * 19;
  return 0xff000000U | (red << 16) | (green << 8) | blue;
}

static uint32_t textureTexel(uint32_t u, uint32_t v) {
  return textureCellColor((u + 8 - 1) / 8, (v + 4 - 1) / 4);
}

static uint32_t edramColor(uint32_t argb) {
  /* eDRAM holds red in the low byte; the resolve swaps red and blue back. */
  return (argb & 0xff00ff00U) | ((argb >> 16) & 0xff) | ((argb & 0xff) << 16);
}

static uint32_t clearColorFor(uint32_t seed) {
  if (seed == 0) {
    return kClearExpected;
  }
  seed = seed * 1664525U + 1013904223U;
  return 0xff000000U | (seed >> 8);
}

static void putFloat(const XenosTestMemory *memory, uint32_t offset, float value) {
  memory->cpu[offset / 4] = xenos_float(value);
}

static void writeRectangle(const XenosTestMemory *memory) {
  static const float quad[] = { -1, -1, 0, 1, -1, 0, -1, 1, 0, 1, 1, 0 };
  static const float uv[] = { 0, 1, 1, 1, 0, 0, 1, 0 };
  for (uint32_t i = 0; i < 12; i++) putFloat(memory, kRect + 4 * i, quad[i]);
  for (uint32_t i = 0; i < 8; i++) putFloat(memory, kRectUV + 4 * i, uv[i]);
}

static void writeTriangle(const XenosTestMemory *memory, int textured) {
  /* The 32 x 32 viewport maps these to (4,4), (28,4) and (4,28). */
  static const float positions[] = { -0.75f, 0.75f, 0, 0.75f, 0.75f, 0, -0.75f, -0.75f, 0 };
  static const float uvs[] = { 0, 0, 1, 0, 0, 1 };
  for (uint32_t i = 0; i < 9; i++) putFloat(memory, kGeometry + 4 * i, positions[i]);
  for (uint32_t i = 0; i < 6; i++) putFloat(memory, kGeometryUV + 4 * i, textured ? uvs[i] : 0.0f);
  for (uint32_t v = 0; v < kTextureHeight; v++)
    for (uint32_t u = 0; u < kTextureWidth; u++)
      memory->cpu[(kTexture / 4) + v * kTextureWidth + u] = textured ? textureTexel(u, v) : kWhite;
}

void xenos_test_prepare(const XenosTestMemory *memory) {
  for (uint32_t i = 0; i < 1024; i++) {
    memory->cpu[(kDiscard / 4) + i] = kSentinel;
    memory->cpu[(kReadback / 4) + i] = kSentinel;
  }
  for (uint32_t i = 0; i < 4096; i++) {
    memory->cpu[(kScissorTarget / 4) + i] = kSentinel;
  }
}

/* Clear the 32 x 32 eDRAM target: resolve its old contents to the discard page, then clear. */
static void clearTarget(const XenosTestMemory *memory, XenosCmd *cmd, uint32_t argb, uint32_t side) {
  xenos_wait_idle(cmd);
  xenos_surface(cmd, kEdramPitch, kEdramTile);
  xenos_viewport(cmd, side, side);
  xenos_scissors(cmd, XENOS_TEST_SIDE, XENOS_TEST_SIDE);
  xenos_vertices(cmd, memory->gpu + kRect, 48, memory->gpu + kRectUV, 32);
  xenos_sync_memory(cmd, memory->gpu + kRect, 4096, XENOS_COHER_VERTEX_CACHE);
  xenos_edram_mode(cmd, XENOS_EDRAM_COPY);
  xenos_type0(cmd, XENOS_REG_RB_COLOR_CLEAR, 2);
  xenos_put(cmd, edramColor(argb));
  xenos_put(cmd, edramColor(argb));
  xenos_resolve_target(cmd, memory->gpu + kDiscard, XENOS_TEST_SIDE, XENOS_TEST_SIDE,
                       XENOS_RESOLVE_CONVERT | XENOS_RESOLVE_COLOR_CLEAR, XENOS_RESOLVE_FORMAT);
  xenos_draw(cmd, XENOS_PRIM_RECTLIST, 3);
  xenos_wait_idle(cmd);
}

/* Resolve the eDRAM target to the readback page and make it visible to the CPU. */
static void resolveTarget(const XenosTestMemory *memory, XenosCmd *cmd) {
  xenos_vertices(cmd, memory->gpu + kRect, 48, memory->gpu + kRectUV, 32);
  xenos_edram_mode(cmd, XENOS_EDRAM_COPY);
  xenos_resolve_target(cmd, memory->gpu + kReadback, XENOS_TEST_SIDE, XENOS_TEST_SIDE, XENOS_RESOLVE_CONVERT,
                       XENOS_RESOLVE_FORMAT);
  xenos_draw(cmd, XENOS_PRIM_RECTLIST, 3);
  xenos_wait_idle(cmd);
  xenos_flush_resolve(cmd, memory->gpu + kReadback);
}

static uint32_t finish(XenosCmd *cmd) {
  return cmd->overflow ? 0 : cmd->count;
}

/* ---- Clear ---- */

static uint32_t buildClear(const XenosTestMemory *memory, uint32_t seed, XenosCmd *cmd) {
  writeRectangle(memory);
  clearTarget(memory, cmd, clearColorFor(seed), XENOS_TEST_SIDE);
  resolveTarget(memory, cmd);
  return finish(cmd);
}

static void report(XenosTestReport *r, uint32_t x, uint32_t y, uint32_t observed, uint32_t expected) {
  r->mask[y * XENOS_TEST_SIDE + x] = XENOS_PIXEL_WRONG;
  if (r->mismatches++ == 0) {
    r->firstX = x;
    r->firstY = y;
    r->observed = observed;
    r->expected = expected;
  }
}

static void readImage(const XenosTestMemory *memory, XenosTestReport *r) {
  r->pixels = XENOS_TEST_PIXELS;
  r->mismatches = 0;
  r->hash = 2166136261U;
  for (uint32_t y = 0; y < XENOS_TEST_SIDE; y++) {
    for (uint32_t x = 0; x < XENOS_TEST_SIDE; x++) {
      uint32_t value = memory->cpu[(kReadback / 4) + xenos_tile_word(x, y)];
      r->image[y * XENOS_TEST_SIDE + x] = value;
      r->mask[y * XENOS_TEST_SIDE + x] = XENOS_PIXEL_OK;
      r->hash = (r->hash ^ value) * 16777619U;
    }
  }
}

static int verifyClear(const XenosTestMemory *memory, uint32_t seed, XenosTestReport *r) {
  uint32_t expected = clearColorFor(seed);
  readImage(memory, r);
  for (uint32_t i = 0; i < XENOS_TEST_PIXELS; i++) {
    r->reference[i] = expected;
    if (r->image[i] != expected) report(r, i % 32, i / 32, r->image[i], expected);
  }
  return r->mismatches == 0;
}

/* ---- Solid triangle (gpu-triangle-test) ---- */

static uint32_t buildTriangle(const XenosTestMemory *memory, uint32_t seed, XenosCmd *cmd, int textured) {
  (void)seed;
  writeRectangle(memory);
  writeTriangle(memory, textured);
  clearTarget(memory, cmd, kClearExpected, XENOS_TEST_SIDE);
  xenos_sync_memory(cmd, memory->gpu + kGeometry, 0x3000, xenos_texture_sync_actions);
  xenos_reg(cmd, XENOS_REG_RB_COPY_CONTROL, 0);
  xenos_vertices(cmd, memory->gpu + kGeometry, 36, memory->gpu + kGeometryUV, 24);
  xenos_texture(cmd, memory->gpu + kTexture, kTextureWidth, kTextureHeight,
                textured ? XENOS_FILTER_POINT : XENOS_FILTER_BILINEAR);
  if (textured) {
    xenos_type3(cmd, XENOS_OP_INVALIDATE_STATE, 1);
    xenos_put(cmd, 0x00000200);
    xenos_texture_pixel_shader(cmd, 1);
  }
  xenos_edram_mode(cmd, XENOS_EDRAM_COLOR_DEPTH);
  xenos_draw(cmd, XENOS_PRIM_TRILIST, 3);
  xenos_wait_idle(cmd);
  if (textured) {
    xenos_type3(cmd, XENOS_OP_INVALIDATE_STATE, 1);
    xenos_put(cmd, 0x00000200);
    xenos_texture_pixel_shader(cmd, 0);
  }
  resolveTarget(memory, cmd);
  return finish(cmd);
}

static uint32_t buildSolidTriangle(const XenosTestMemory *memory, uint32_t seed, XenosCmd *cmd) {
  return buildTriangle(memory, seed, cmd, 0);
}

static int verifySolidTriangle(const XenosTestMemory *memory, uint32_t seed, XenosTestReport *r) {
  (void)seed;
  readImage(memory, r);
  for (uint32_t y = 0; y < 32; y++) {
    for (uint32_t x = 0; x < 32; x++) {
      uint32_t color = r->image[y * 32 + x];
      /* Either test colour is accepted on the rasterization edges. */
      int outside = x < 4 || y < 4 || x + y > 32;
      int inside = x > 4 && y > 4 && x + y < 31;
      int valid = (color == kWhite && !outside) || (color == kClearExpected && !inside);
      /* Reference: the top-left fill rule. Pixel centres exactly on the slanted edge (x + y = 31) lie on a
         bottom-right edge and stay uncovered; the hardware does this (step 1.4b). */
      r->reference[y * 32 + x] = x >= 4 && y >= 4 && x + y <= 30 ? kWhite : kClearExpected;
      if (!inside && !outside) r->mask[y * 32 + x] = XENOS_PIXEL_EITHER;
      if (!valid) report(r, x, y, color, inside ? kWhite : kClearExpected);
    }
  }
  return r->mismatches == 0;
}

/* ---- Textured triangle (gpu-textured-triangle) ---- */

static uint32_t buildTexturedTriangle(const XenosTestMemory *memory, uint32_t seed, XenosCmd *cmd) {
  return buildTriangle(memory, seed, cmd, 1);
}

static uint32_t expectedTexturedPixel(uint32_t x, uint32_t y) {
  if (x < 4 || y < 4 || x + y >= 31) {
    return kClearExpected;
  }
  /* UVs rise from 0 to 1 along each 24-pixel edge; point sampling at the half-pixel centre. */
  uint32_t u = (2 * (x - 4) + 1) * kTextureWidth / 48;
  uint32_t v = (2 * (y - 4) + 1) * kTextureHeight / 48;
  return textureTexel(u, v);
}

static int verifyTexturedTriangle(const XenosTestMemory *memory, uint32_t seed, XenosTestReport *r) {
  (void)seed;
  readImage(memory, r);
  for (uint32_t y = 0; y < 32; y++) {
    for (uint32_t x = 0; x < 32; x++) {
      r->reference[y * 32 + x] = expectedTexturedPixel(x, y);
      if (r->image[y * 32 + x] != expectedTexturedPixel(x, y))
        report(r, x, y, r->image[y * 32 + x], expectedTexturedPixel(x, y));
    }
  }
  return r->mismatches == 0;
}

/* ---- Resolve scissor (driver check for the address check's assumption) ---- */

static uint32_t buildResolveScissor(const XenosTestMemory *memory, uint32_t seed, XenosCmd *cmd) {
  (void)seed;
  writeRectangle(memory);
  /* A 64 x 64 viewport and rectangle, a 32 x 32 scissor, a 64 x 64 destination. */
  clearTarget(memory, cmd, kClearExpected, 64);
  xenos_edram_mode(cmd, XENOS_EDRAM_COPY);
  xenos_resolve_target(cmd, memory->gpu + kScissorTarget, 64, 64, XENOS_RESOLVE_CONVERT, XENOS_RESOLVE_FORMAT);
  xenos_draw(cmd, XENOS_PRIM_RECTLIST, 3);
  xenos_wait_idle(cmd);
  xenos_type3(cmd, XENOS_OP_EVENT_WRITE, 1);
  xenos_put(cmd, 6);
  xenos_reg(cmd, XENOS_REG_COHER_DEST_BASE_1, 0);
  xenos_sync_memory(cmd, memory->gpu + kScissorTarget, 16384, XENOS_COHER_RESOLVE);
  xenos_wait_idle(cmd);
  return finish(cmd);
}

static int verifyResolveScissor(const XenosTestMemory *memory, uint32_t seed, XenosTestReport *r) {
  (void)seed;
  uint32_t cleared = 0, untouched = 0, other = 0;
  r->pixels = 4096;
  r->mismatches = 0;
  r->hash = 2166136261U;
  for (uint32_t i = 0; i < 4096; i++) {
    uint32_t value = memory->cpu[(kScissorTarget / 4) + i];
    cleared += value == kClearExpected;
    untouched += value == kSentinel;
    other += value != kClearExpected && value != kSentinel;
    r->hash = (r->hash ^ value) * 16777619U;
  }
  if (cleared != 1024 || untouched != 3072) {
    r->mismatches = other + (cleared > 1024 ? cleared - 1024 : 1024 - cleared);
    r->observed = cleared;
    r->expected = 1024;
  }
  /* The picture: the whole 64 x 64 target at half scale. It is tiled in 32 x 32 tiles of 4 KiB,
     row by row; only the top-left tile lies inside the scissor, the rest keeps the sentinel. */
  int countsFailed = r->mismatches != 0;
  for (uint32_t y = 0; y < 32; y++) {
    for (uint32_t x = 0; x < 32; x++) {
      uint32_t tx = 2 * x, ty = 2 * y, tile = (ty >> 5) * 2 + (tx >> 5);
      uint32_t value = memory->cpu[(kScissorTarget / 4) + tile * 1024 + xenos_tile_word(tx & 31, ty & 31)];
      uint32_t expected = tile == 0 ? kClearExpected : kSentinel;
      r->image[y * 32 + x] = value;
      r->reference[y * 32 + x] = expected;
      r->mask[y * 32 + x] = XENOS_PIXEL_OK;
      if (value != expected && countsFailed) {
        r->mask[y * 32 + x] = XENOS_PIXEL_WRONG;   /* the counts above already failed the run */
      } else if (value != expected) {
        report(r, x, y, value, expected);
      }
    }
  }
  return r->mismatches == 0;
}

const XenosTest xenos_tests[] = {
  { "clear", "3D basics", "Clear", "gpu-clear-test", buildClear, verifyClear },
  { "triangle", "3D basics", "Solid triangle", "gpu-triangle-test", buildSolidTriangle, verifySolidTriangle },
  { "texture", "3D basics", "Textured triangle", "gpu-textured-triangle", buildTexturedTriangle,
    verifyTexturedTriangle },
  { "scissor", "Driver", "Resolve clipped by the scissor", "address check", buildResolveScissor,
    verifyResolveScissor },
  { "blend", "Batched rendering", "Blending, batched", "gpu-quad-batch-blend", xenos_build_Blend, xenos_verify_Blend },
  { "quadscissor", "Batched rendering", "Scissor", "gpu-quad-batch-scissor", xenos_build_Scissor, xenos_verify_Scissor },
  { "stencil", "Batched rendering", "Stencil", "gpu-quad-batch-stencil", xenos_build_Stencil, xenos_verify_Stencil },
  { "scissorstencil", "Batched rendering", "Scissor and stencil", "gpu-quad-batch-scissor-stencil",
    xenos_build_ScissorStencil, xenos_verify_ScissorStencil },
  { "depth", "Batched rendering", "Depth with clipping", "gpu-quad-batch-depth", xenos_build_Depth, xenos_verify_Depth },
  { "rendertexture", "Batched rendering", "Two-pass render to texture", "gpu-quad-batch-render-texture",
    xenos_build_RenderTexture, xenos_verify_RenderTexture },
  { "bilinear", "Filtering", "Bilinear", "gpu-quad-batch-bilinear", xenos_build_Bilinear, xenos_verify_Bilinear },
  { "mipmap", "Filtering", "Mip levels 0 and 1", "gpu-quad-batch-mipmap", xenos_build_Mipmap, xenos_verify_Mipmap },
  { "trilinear", "Filtering", "Trilinear", "gpu-quad-batch-trilinear", xenos_build_Trilinear, xenos_verify_Trilinear },
  { "anisotropic", "Filtering", "Anisotropic", "gpu-quad-batch-anisotropic", xenos_build_Aniso, xenos_verify_Aniso },
  { "vertexcolor", "3D basics", "Vertex-colour triangle", "gpu-color-triangle", xenos_build_VertexColor,
    xenos_verify_VertexColor },
  { "depthtriangles", "Composition", "Depth", "gpu-depth-triangles", xenos_build_DepthTriangles,
    xenos_verify_DepthTriangles },
  { "alphatriangles", "Composition", "Alpha blending", "gpu-alpha-blend", xenos_build_AlphaTriangles,
    xenos_verify_AlphaTriangles },
  { "texturepass", "Composition", "Render to texture", "gpu-render-texture", xenos_build_TexturePass,
    xenos_verify_TexturePass },
  { "overlap", "Composition", "Overlapping textures", "gpu-texture-composite", xenos_build_Overlap, xenos_verify_Overlap },
  { "appquad", "App submission", "Textured quad", "gpu-user-quad", xenos_build_AppQuad, xenos_verify_AppQuad },
  { "appupload", "App submission", "Texture upload", "gpu-quad-upload", xenos_build_AppUpload, xenos_verify_AppUpload },
  { "appgeometry", "App submission", "Vertex and UV upload", "gpu-quad-geometry", xenos_build_AppGeometry,
    xenos_verify_AppGeometry },
  { "approtate", "App submission", "Rotation", "gpu-quad-rotate", xenos_build_AppRotate, xenos_verify_AppRotate },
  { "appbatch", "App submission", "Two quads in one submission", "gpu-quad-batch", xenos_build_AppBatch,
    xenos_verify_AppBatch },
  { "moving", "Presentation", "Moving texture", "gpu-moving-composite", xenos_build_Moving, xenos_verify_Moving },
  { "indexedquad", "Composition", "Indexed quad", "gpu-indexed-quad", xenos_build_Indexed, xenos_verify_Indexed },
  { "copy", "2D", "Copy", "gpu-fb-blit-surface", xenos_build_Copy2D, xenos_verify_Copy2D },
  { "scroll", "2D", "Overlapping copy (scroll)", "gpu-window-batched-overlap", xenos_build_Scroll2D, xenos_verify_Scroll2D },
  /* C-07 (2026-12-04): the compositor's operation classes, against libxenos' CPU reference with D-01's tolerances */
  { "fill2d", "Compositor", "Fill", "xenos_2d (step 2.5)", xenos_build_Fill2D, xenos_verify_Fill2D },
  { "blendfill2d", "Compositor", "Blended fill", "xenos_2d (step 2.5)", xenos_build_BlendFill2D, xenos_verify_BlendFill2D },
  { "blendcopy2d", "Compositor", "Blended copy", "xenos_2d (step 2.5)", xenos_build_BlendCopy2D, xenos_verify_BlendCopy2D },
  { "fade2d", "Compositor", "Faded copy", "xenos_2d (step 4.3)", xenos_build_Fade2D, xenos_verify_Fade2D },
  { "stretch2d", "Compositor", "Stretched copy", "xenos_2d C2 (step 4.3)", xenos_build_Stretch2D, xenos_verify_Stretch2D },
  { "formats2d", "Compositor", "Source formats", "xenos_2d (step 2.5)", xenos_build_Formats2D, xenos_verify_Formats2D },
};
const uint32_t xenos_test_count = sizeof(xenos_tests) / sizeof(xenos_tests[0]);

/* ---- Batches the address check must refuse ---- */

static uint32_t rejectResolveToScanout(const XenosTestMemory *memory, XenosCmd *cmd) {
  writeRectangle(memory);
  clearTarget(memory, cmd, kClearExpected, 32);
  xenos_resolve_target(cmd, 0x1F800000, 32, 32, XENOS_RESOLVE_CONVERT, XENOS_RESOLVE_FORMAT);
  xenos_draw(cmd, XENOS_PRIM_RECTLIST, 3);
  return finish(cmd);
}

static uint32_t rejectResolveUnset(const XenosTestMemory *memory, XenosCmd *cmd) {
  xenos_vertices(cmd, memory->gpu + kRect, 48, memory->gpu + kRectUV, 32);
  xenos_edram_mode(cmd, XENOS_EDRAM_COPY);
  xenos_draw(cmd, XENOS_PRIM_RECTLIST, 3);    /* the GPU still holds the scanout as destination */
  return finish(cmd);
}

static uint32_t rejectResolveScissor(const XenosTestMemory *memory, XenosCmd *cmd) {
  xenos_vertices(cmd, memory->gpu + kRect, 48, memory->gpu + kRectUV, 32);
  xenos_scissors(cmd, 64, 64);
  xenos_edram_mode(cmd, XENOS_EDRAM_COPY);
  xenos_resolve_target(cmd, memory->gpu + kReadback, 32, 32, XENOS_RESOLVE_CONVERT, XENOS_RESOLVE_FORMAT);
  xenos_draw(cmd, XENOS_PRIM_RECTLIST, 3);
  return finish(cmd);
}

static uint32_t rejectKernelTexture(const XenosTestMemory *memory, XenosCmd *cmd) {
  xenos_vertices(cmd, memory->gpu + kGeometry, 36, memory->gpu + kGeometryUV, 24);
  xenos_texture(cmd, 0x08200000, 64, 32, XENOS_FILTER_POINT);   /* XenosGPU's own ring */
  xenos_edram_mode(cmd, XENOS_EDRAM_COLOR_DEPTH);
  xenos_draw(cmd, XENOS_PRIM_TRILIST, 3);
  return finish(cmd);
}

static uint32_t rejectVertexAtZero(const XenosTestMemory *memory, XenosCmd *cmd) {
  (void)memory;
  xenos_vertices(cmd, 0x00001000, 48, 0x00002000, 32);
  xenos_edram_mode(cmd, XENOS_EDRAM_COLOR_DEPTH);
  xenos_draw(cmd, XENOS_PRIM_TRILIST, 3);
  return finish(cmd);
}

static uint32_t rejectMemWrite(const XenosTestMemory *memory, XenosCmd *cmd) {
  xenos_type3(cmd, XENOS_OP_MEM_WRITE, 2);
  xenos_put(cmd, memory->gpu + kReadback);
  xenos_put(cmd, 0x12345678);
  return finish(cmd);
}

static uint32_t rejectIndirectBuffer(const XenosTestMemory *memory, XenosCmd *cmd) {
  xenos_type3(cmd, XENOS_OP_INDIRECT_BUFFER, 2);
  xenos_put(cmd, memory->gpu + XENOS_TEST_COMMANDS);
  xenos_put(cmd, 16);
  return finish(cmd);
}

static uint32_t rejectRingRegister(const XenosTestMemory *memory, XenosCmd *cmd) {
  (void)memory;
  xenos_reg(cmd, 0x01C0, 0x08200000);          /* CP_RB_BASE */
  return finish(cmd);
}

static uint32_t rejectCoherDest(const XenosTestMemory *memory, XenosCmd *cmd) {
  (void)memory;
  xenos_reg(cmd, XENOS_REG_COHER_DEST_BASE_1, 0x1F800000);
  return finish(cmd);
}

static uint32_t rejectShaderExport(const XenosTestMemory *memory, XenosCmd *cmd) {
  (void)memory;
  xenos_texture_pixel_shader(cmd, 1);
  cmd->words[cmd->count - 10] = 0xc6000000;    /* the ALLOC now selects export memory */
  return finish(cmd);
}

static uint32_t rejectShaderJump(const XenosTestMemory *memory, XenosCmd *cmd) {
  (void)memory;
  xenos_texture_pixel_shader(cmd, 1);
  cmd->words[cmd->count - 10] = 0xb0000000;    /* second CF of the pair: COND_JMP */
  return finish(cmd);
}

static uint32_t rejectType1(const XenosTestMemory *memory, XenosCmd *cmd) {
  (void)memory;
  xenos_put(cmd, 0x40000000 | (0x2000 << 11) | 0x2001);
  xenos_put(cmd, 0);
  xenos_put(cmd, 0);
  return finish(cmd);
}

static uint32_t rejectTruncated(const XenosTestMemory *memory, XenosCmd *cmd) {
  (void)memory;
  xenos_type3(cmd, XENOS_OP_SET_CONSTANT, 5);
  xenos_put(cmd, (4 << 16) | 0x10f);
  return finish(cmd);
}

static uint32_t rejectFetchRange(const XenosTestMemory *memory, XenosCmd *cmd) {
  (void)memory;
  xenos_type3(cmd, XENOS_OP_SET_CONSTANT, 3);
  xenos_put(cmd, (1 << 16) | 191);             /* two words from the last fetch word on */
  xenos_put(cmd, 0);
  xenos_put(cmd, 0);
  return finish(cmd);
}

static uint32_t rejectTimestampEvent(const XenosTestMemory *memory, XenosCmd *cmd) {
  xenos_type3(cmd, XENOS_OP_EVENT_WRITE, 3);
  xenos_put(cmd, 4);                           /* CACHE_FLUSH_TS */
  xenos_put(cmd, memory->gpu + kReadback);
  xenos_put(cmd, 1);
  return finish(cmd);
}

static uint32_t rejectTextureCacheValue(const XenosTestMemory *memory, XenosCmd *cmd) {
  (void)memory;
  xenos_reg(cmd, 0x0e00, 0xffffffff);          /* TC_CNTL_STATUS: only L2_INVALIDATE is allowed */
  return finish(cmd);
}

/* An indexed draw inside the caller's memory, then changed in one place by each case. */
static uint32_t indexed(const XenosTestMemory *memory, XenosCmd *cmd, uint32_t form, uint32_t initiator, uint32_t address,
                        uint32_t size) {
  xenos_type3(cmd, XENOS_OP_DRAW_INDX, form);
  xenos_put(cmd, 0);
  xenos_put(cmd, initiator);
  if (form > 2) xenos_put(cmd, address ? address : memory->gpu + kGeometry);
  if (form > 3) xenos_put(cmd, size);
  if (form > 4) xenos_put(cmd, 0);
  return finish(cmd);
}
enum { kIndexedInitiator = (6 << 16) | XENOS_PRIM_TRILIST, kIndexedSize = 6 | (1 << 30) };

static uint32_t rejectIndexDmaOutside(const XenosTestMemory *memory, XenosCmd *cmd) {
  return indexed(memory, cmd, 4, kIndexedInitiator, 0x1000, kIndexedSize);
}
static uint32_t rejectIndexDmaEnd(const XenosTestMemory *memory, XenosCmd *cmd) {   /* past the end of the memory */
  return indexed(memory, cmd, 4, kIndexedInitiator, memory->gpu + XENOS_TEST_MEMORY - 22, kIndexedSize);
}
static uint32_t rejectIndexDmaOdd(const XenosTestMemory *memory, XenosCmd *cmd) {
  return indexed(memory, cmd, 4, kIndexedInitiator, memory->gpu + kGeometry + 1, kIndexedSize);
}
static uint32_t rejectIndexDmaWrap(const XenosTestMemory *memory, XenosCmd *cmd) {
  return indexed(memory, cmd, 4, kIndexedInitiator, 0xFFFFFFF0, kIndexedSize);
}
static uint32_t rejectIndexDma32(const XenosTestMemory *memory, XenosCmd *cmd) {
  return indexed(memory, cmd, 4, kIndexedInitiator | (1 << 11), 0, kIndexedSize);
}
static uint32_t rejectIndexDmaPrim(const XenosTestMemory *memory, XenosCmd *cmd) {
  return indexed(memory, cmd, 4, (6 << 16) | XENOS_PRIM_RECTLIST, 0, kIndexedSize);
}
static uint32_t rejectIndexDmaCount(const XenosTestMemory *memory, XenosCmd *cmd) {   /* more indices than the buffer */
  return indexed(memory, cmd, 4, (7 << 16) | XENOS_PRIM_TRILIST, 0, kIndexedSize);
}
static uint32_t rejectIndexDmaNone(const XenosTestMemory *memory, XenosCmd *cmd) {
  return indexed(memory, cmd, 4, XENOS_PRIM_TRILIST, 0, 1 << 30);
}
static uint32_t rejectIndexDmaSizeBits(const XenosTestMemory *memory, XenosCmd *cmd) {
  return indexed(memory, cmd, 4, kIndexedInitiator, 0, kIndexedSize | (1 << 24));
}
static uint32_t rejectIndexDmaSource(const XenosTestMemory *memory, XenosCmd *cmd) {   /* immediate indices, four words */
  return indexed(memory, cmd, 4, kIndexedInitiator | (1 << 6), 0, kIndexedSize);
}
static uint32_t rejectIndexDmaForm3(const XenosTestMemory *memory, XenosCmd *cmd) {
  return indexed(memory, cmd, 3, kIndexedInitiator, 0, kIndexedSize);
}
static uint32_t rejectIndexDmaForm5(const XenosTestMemory *memory, XenosCmd *cmd) {
  return indexed(memory, cmd, 5, kIndexedInitiator, 0, kIndexedSize);
}

/* Waits that could block the GPU forever (step 1.5): a status RBBM_STATUS never has, and a cache sync
   that was never started. */
static uint32_t rejectWaitForever(const XenosTestMemory *memory, XenosCmd *cmd) {
  (void)memory;
  xenos_type3(cmd, XENOS_OP_WAIT_REG_EQ, 4);
  xenos_put(cmd, 0x05d0);                      /* RBBM_STATUS */
  xenos_put(cmd, 0x12345678);
  xenos_put(cmd, 0xFFFFFFFF);
  xenos_put(cmd, 1);
  return finish(cmd);
}

static uint32_t rejectWaitSyncStarted(const XenosTestMemory *memory, XenosCmd *cmd) {
  (void)memory;
  xenos_type3(cmd, XENOS_OP_WAIT_REG_MEM, 5);
  xenos_put(cmd, 3);
  xenos_put(cmd, XENOS_REG_COHER_STATUS_HOST);
  xenos_put(cmd, 1U << 31);                    /* until a sync starts: never, if none is pending */
  xenos_put(cmd, 1U << 31);
  xenos_put(cmd, 8);
  return finish(cmd);
}

const XenosRejectCase xenos_reject_cases[] = {
  { "resolve to the scanout buffer", kXenosCheckResolveTarget, rejectResolveToScanout },
  { "resolve without a destination", kXenosCheckResolveTarget, rejectResolveUnset },
  { "resolve scissor larger than its destination", kXenosCheckResolveBounds, rejectResolveScissor },
  { "texture in XenosGPU's ring", kXenosCheckTextureFetch, rejectKernelTexture },
  { "vertices at physical 0x1000", kXenosCheckVertexFetch, rejectVertexAtZero },
  { "CP_MEM_WRITE", kXenosCheckOpcode, rejectMemWrite },
  { "CP_INDIRECT_BUFFER", kXenosCheckOpcode, rejectIndirectBuffer },
  { "write CP_RB_BASE", kXenosCheckRegister, rejectRingRegister },
  { "COHER_DEST_BASE_1 not zero", kXenosCheckRegisterValue, rejectCoherDest },
  { "shader with memory export", kXenosCheckShader, rejectShaderExport },
  { "shader with a jump", kXenosCheckShader, rejectShaderJump },
  { "type 1 packet", kXenosCheckPacketType, rejectType1 },
  { "truncated packet", kXenosCheckTruncated, rejectTruncated },
  { "fetch constant out of range", kXenosCheckConstantRange, rejectFetchRange },
  { "event with a memory timestamp", kXenosCheckPacketForm, rejectTimestampEvent },
  { "index buffer at physical 0x1000", kXenosCheckIndexBuffer, rejectIndexDmaOutside },
  { "index buffer past the end of the memory", kXenosCheckIndexBuffer, rejectIndexDmaEnd },
  { "index buffer at an odd address", kXenosCheckIndexBuffer, rejectIndexDmaOdd },
  { "index buffer wrapping past 4 GiB", kXenosCheckIndexBuffer, rejectIndexDmaWrap },
  { "32-bit indices", kXenosCheckDraw, rejectIndexDma32 },
  { "indexed rectangle list", kXenosCheckDraw, rejectIndexDmaPrim },
  { "more indices than the size word says", kXenosCheckDraw, rejectIndexDmaCount },
  { "indexed draw of nothing", kXenosCheckDraw, rejectIndexDmaNone },
  { "unknown bits in the index size word", kXenosCheckDraw, rejectIndexDmaSizeBits },
  { "immediate indices in a four-word draw", kXenosCheckDraw, rejectIndexDmaSource },
  { "indexed draw of three words", kXenosCheckDraw, rejectIndexDmaForm3 },
  { "indexed draw of five words", kXenosCheckDraw, rejectIndexDmaForm5 },
  { "TC_CNTL_STATUS other than L2_INVALIDATE", kXenosCheckRegisterValue, rejectTextureCacheValue },
  { "wait for an RBBM_STATUS that never occurs", kXenosCheckPacketForm, rejectWaitForever },
  { "wait for a cache sync to start", kXenosCheckPacketForm, rejectWaitSyncStarted },
};
const uint32_t xenos_reject_count = sizeof(xenos_reject_cases) / sizeof(xenos_reject_cases[0]);
