/* r55p (decision 128): xenos_texture_levels_where against xenos_texture_check. A chain is built whole (GL_RGBA, 8888,
   mipmapped, levels 0 to top), then one fault is put in; the check must refuse it with XT_LEVELS and levels_where name
   the fault and its level. A whole chain must pass both. Exit 0 and "PASS n checks", or the first mismatch. */
#include <stdio.h>
#include <string.h>
#include "xenos_texture.h"

static unsigned checks, fails;
static void whole(XenosTextureInfo *t, uint32_t w, uint32_t h, uint32_t base, uint32_t maxLevel) {
  uint32_t k;
  memset(t, 0, sizeof *t);
  t->internal = 0x1908; t->wrapS = t->wrapT = 0x2901; t->magFilter = 0x2601; t->minFilter = 0x2703;
  t->base = base; t->maxLevel = maxLevel; t->minLod = -1000; t->maxLod = 1000;
  for (k = base; k < XT_MAX_LEVELS; k++) {
    XenosTextureLevel *l = &t->level[k];
    l->width = w >> (k - base) ? w >> (k - base) : 1; l->height = h >> (k - base) ? h >> (k - base) : 1;
    l->row = l->width; l->format = 0x1908; l->type = 0x1401; l->picture = 0x1000 + k; l->revision = 1;
  }
}
static void expect(const char *what, const XenosTextureInfo *t, uint32_t place, uint32_t level) {
  uint32_t top, lv = 99, got;
  const XenosTextureReason c = xenos_texture_check(t, &top);
  got = xenos_texture_levels_where(t, &lv);
  checks++;
  if (place == 0 ? (c == XT_LEVELS || got != 0) : (c != XT_LEVELS || got != place || lv != level)) {
    if (fails++ < 10) printf("FAIL %s: check %d, where %u at %u (wanted %u at %u)\n", what, (int)c, got, lv, place, level);
  }
}
int main(void) {
  static const uint32_t sizes[] = {1, 2, 3, 8, 64, 100, 256, 512, 1024, 2048};
  uint32_t a, b, base, k;
  XenosTextureInfo t;
  for (a = 0; a < 10; a++) for (b = 0; b < 10; b++) for (base = 0; base < 3; base++) {
    const uint32_t w = sizes[a], h = sizes[b], m = w > h ? w : h;
    uint32_t p = 0, top;
    while (m >> (p + 1)) p++;
    top = base + p;
    if (top >= XT_MAX_LEVELS) { whole(&t, w, h, base, 1000); expect("top", &t, XT_LW_TOP, base); continue; }
    whole(&t, w, h, base, 1000); expect("whole", &t, 0, 0);
    whole(&t, w, h, base, 1000); t.level[base].picture = 0; expect("empty", &t, XT_LW_EMPTY, base);
    for (k = base + 1; k <= top; k++) {
      whole(&t, w, h, base, 1000); t.level[k].width++; expect("size", &t, XT_LW_SIZE, k);
      whole(&t, w, h, base, 1000); t.level[k].type = 0x8367; expect("format", &t, XT_LW_FORMAT, k);
      whole(&t, w, h, base, 1000); t.level[k].picture = 0; expect("picture", &t, XT_LW_PICTURE, k);
      whole(&t, w, h, base, 1000); t.level[k].row = 0; expect("row", &t, XT_LW_ROW, k);
      whole(&t, w, h, base, k - 1 > base ? k - 1 : base); t.level[k].picture = 0;   /* above maxLevel: not looked at */
      expect("above max", &t, 0, 0);
    }
  }
  whole(&t, 64, 64, XT_MAX_LEVELS, 1000); expect("base", &t, XT_LW_BASE, XT_MAX_LEVELS);
  printf("%s %u checks\n", fails ? "FAIL" : "PASS", checks);
  return fails != 0;
}
