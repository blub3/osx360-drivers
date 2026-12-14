/*
 * xenos_band_tests.c
 * libxenos: rectangles with depth, drawn in bands. See xenos_band_tests.h.
 */

#include "xenos_band_tests.h"
#include "xenos_state.h"
#include "xenos_vertex_tests.h"

enum { kHiZReg = 0x2203 };

static uint32_t next(uint32_t *state) {
  *state = *state * 1664525u + 1013904223u;
  return *state >> 8;
}

void xenos_band_scene(XenosBandScene *scene, const XenosBands *plan, uint32_t seed) {
  uint32_t state = seed * 2654435761u + 1;
  uint32_t order[XENOS_BAND_RECTS];
  scene->background = 0xff4cb237u;
  scene->count = seed <= 1 ? 6 : 4 + next(&state) % (XENOS_BAND_RECTS - 4);
  for (uint32_t i = 0; i < scene->count; i++) order[i] = i;
  for (uint32_t i = scene->count; i > 1; i--) {
    uint32_t k = next(&state) % i, t = order[i - 1];
    order[i - 1] = order[k];
    order[k] = t;
  }
  for (uint32_t i = 0; i < scene->count; i++) {
    XenosBandRect *r = &scene->rects[i];
    uint32_t a = next(&state) % plan->width, b = next(&state) % plan->width;
    uint32_t c = next(&state) % plan->height, d = next(&state) % plan->height;
    if (seed <= 1) {                                     /* large, around the middle of the picture */
      a = plan->width * i / 12;
      b = plan->width - 1 - plan->width * i / 16;
      c = plan->height * (i + 1) / 16;
      d = plan->height - 1 - plan->height * i / 20;
    }
    r->left = a < b ? a : b;
    r->right = (a < b ? b : a) + 1;
    r->top = c < d ? c : d;
    r->bottom = (c < d ? d : c) + 1;
    r->depth = 16 + order[i] * 960 / scene->count;        /* all different, between 1/64 and 61/64 */
    r->color = 0xff000000u | next(&state);
  }
}

uint32_t xenos_band_expected(const XenosBands *plan, const XenosBandScene *scene, uint32_t x, uint32_t y) {
  uint32_t color = scene->background, nearest = 1024;
  for (uint32_t i = 0; i < scene->count; i++) {
    const XenosBandRect *r = &scene->rects[i];
    if (x < r->left || x >= r->right || y < r->top || y >= r->bottom) continue;
    if (plan->depth && r->depth >= nearest) continue;
    nearest = r->depth;
    color = r->color;
  }
  return color;
}

uint32_t xenos_band_word(const XenosBands *plan, uint32_t x, uint32_t y) {
  return ((y / 32) * (plan->destPitch / 32) + x / 32) * 1024 + xenos_tile_word(x % 32, y % 32);
}

static void putVertex(const XenosBandMemory *m, uint32_t *at, const XenosBands *plan, uint32_t x, uint32_t y, float z,
                      uint32_t argb) {
  const float values[8] = { 2.0f * x / plan->width - 1.0f, 1.0f - 2.0f * y / plan->height, z, 1.0f,
                            ((argb >> 16) & 0xff) / 255.0f, ((argb >> 8) & 0xff) / 255.0f, (argb & 0xff) / 255.0f, 1.0f };
  for (uint32_t i = 0; i < 8; i++, *at += 4) m->cpu[*at / 4] = xenos_float(values[i]);
}

static void putRect(const XenosBandMemory *m, uint32_t *at, const XenosBands *plan, uint32_t left, uint32_t top, uint32_t right,
                    uint32_t bottom, float z, uint32_t argb) {
  const uint32_t xs[6] = { left, right, left, right, right, left }, ys[6] = { top, top, bottom, top, bottom, bottom };
  for (uint32_t i = 0; i < 6; i++) putVertex(m, at, plan, xs[i], ys[i], z, argb);
}

uint32_t xenos_band_build(const XenosBandMemory *m, const XenosBands *plan, const XenosBandScene *scene, XenosCmd *cmd) {
  static const float quad[] = { -1, -1, 0, 1, -1, 0, -1, 1, 0, 1, 1, 0 }, uv[] = { 0, 1, 1, 1, 0, 0, 1, 0 };
  uint32_t at = m->vertexOffset, vertices = m->gpu + m->vertexOffset, rect = m->gpu + m->rectOffset;
  XenosState base, clear, draw;
  for (uint32_t i = 0; i < 12; i++) m->cpu[m->rectOffset / 4 + i] = xenos_float(quad[i]);
  for (uint32_t i = 0; i < 8; i++) m->cpu[m->rectOffset / 4 + 16 + i] = xenos_float(uv[i]);
  /* Vertices 0 to 5: the whole picture at depth 1 (clears colour and depth), then the rectangles. */
  putRect(m, &at, plan, 0, 0, plan->width, plan->height, 1.0f, scene->background);
  for (uint32_t i = 0; i < scene->count; i++) {
    const XenosBandRect *r = &scene->rects[i];
    putRect(m, &at, plan, r->left, r->top, r->right, r->bottom, r->depth / 1024.0f, r->color);
  }
  xenos_state_default(&base, plan->width, plan->bandRows);
  base.directXClip = 1;
  clear = draw = base;
  if (plan->depth) {
    clear.depthTest = clear.depthWrite = 1;
    clear.depthFunc = XENOS_FUNC_ALWAYS;
    draw.depthTest = draw.depthWrite = 1;
    draw.depthFunc = XENOS_FUNC_LESS;
  }
  xenos_wait_idle(cmd);
  xenos_sync_memory(cmd, vertices, XENOS_BAND_VERTEX_BYTES, XENOS_COHER_VERTEX_CACHE);
  xenos_sync_memory(cmd, rect, 4096, XENOS_COHER_VERTEX_CACHE);
  for (uint32_t band = 0; band < plan->bands; band++) {
    xenos_vertex_color_shaders(cmd);
    xenos_reg(cmd, XENOS_REG_RB_COPY_CONTROL, 0);
    xenos_reg(cmd, kHiZReg, 0);
    xenos_state_emit(cmd, &clear);                       /* sets the scissor too; the band sets its own below */
    xenos_band_begin(cmd, plan, band);
    xenos_vertices(cmd, vertices, 6 * 32 * (scene->count + 1), rect + 0x40, 32);
    xenos_draw(cmd, XENOS_PRIM_TRILIST, 6);
    xenos_state_emit_changes(cmd, &draw, &clear);
    xenos_vertices(cmd, vertices + 6 * 32, 6 * 32 * scene->count, rect + 0x40, 32);
    xenos_draw(cmd, XENOS_PRIM_TRILIST, 6 * scene->count);
    xenos_wait_idle(cmd);
    xenos_state_emit_changes(cmd, &base, &draw);
    xenos_vertices(cmd, rect, 48, rect + 0x40, 32);
    xenos_display_shaders(cmd);
    xenos_band_resolve(cmd, plan, band, m->gpu + m->destOffset);
  }
  /* Make the whole picture visible to the CPU. */
  xenos_type3(cmd, XENOS_OP_EVENT_WRITE, 1);
  xenos_put(cmd, 6);
  xenos_reg(cmd, XENOS_REG_COHER_DEST_BASE_1, 0);
  xenos_sync_memory(cmd, m->gpu + m->destOffset, plan->destBytes, XENOS_COHER_RESOLVE);
  xenos_wait_idle(cmd);
  return cmd->overflow ? 0 : cmd->count;
}
