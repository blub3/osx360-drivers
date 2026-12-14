/*
 * test-gld-state: prints what xenos_gld_state.c reads, for test-gld-state.py. Input: per drawing the number of vertices,
 * the vertices, 0x8000 bytes of state, the length of the container block and the block, all big endian.
 *   gcc -std=c99 -Wall -I XenosGLD/src -o test-gld-state XenosGLD/test/test-gld-state.c XenosGLD/src/xenos_gld_state.c XenosGLD/src/xenos_compose.c -lm
 */
#include "xenos_compose.h"
#include <stdio.h>
#include <stdlib.h>

static uint8_t vertices[64 * 256], state[0x8000], container[0x1000];

int main(void) {
  uint8_t head[4];
  while (fread(head, 1, 4, stdin) == 4) {
    uint32_t count = xgs32(head), bytes, i, k;
    XenosGLDVertex v[64];
    XenosGLDState s;
    XenosGLDTexture t = {0};
    if (count > 64 || fread(vertices, 256, count, stdin) != count || fread(state, 1, sizeof state, stdin) != sizeof state || fread(head, 1, 4, stdin) != 4) return 1;
    bytes = xgs32(head);
    if (bytes > sizeof container || fread(container, 1, bytes, stdin) != bytes) return 1;
    for (i = 0; i < count; i++) xenos_gld_read_vertex(vertices + i * 256, &v[i]);
    xenos_gld_read_state(state, &s);
    if (bytes >= 0x100) xenos_gld_read_texture(container, &t);
    if (count == 4) {                    /* what the decision says, with a white colour if textured, blending off, no scissor */
      XenosCompose c;
      XenosGLDState plain = s;
      XenosGLDVertex white[4];
      plain.blendOn = plain.scissorOn = 0;
      for (i = 0; i < 4; i++) { white[i] = v[i]; if (s.targets[0]) for (k = 0; k < 4; k++) white[i].color[k] = 1; }
      xenos_compose_begin(&c, 200, 150);
      xenos_compose_draw(&c, XC_SLOT_QUADS, white, 4, &plain, bytes >= 0x100 ? &t : NULL);
      if (c.count) printf("layer=%u,%u,%u,%u src=%u,%u argb=0x%08x ", c.layer[0].left, c.layer[0].top, c.layer[0].right, c.layer[0].bottom, c.layer[0].srcX, c.layer[0].srcY, c.layer[0].color);
      else printf("refused=%s ", xenos_compose_name(c.reason)[0] ? "yes" : "no");
    }
    printf("x="); for (i = 0; i < count; i++) printf("%s%.3f", i ? "," : "", v[i].x);
    printf(" y="); for (i = 0; i < count; i++) printf("%s%.3f", i ? "," : "", v[i].y);
    printf(" s="); for (i = 0; i < count; i++) printf("%s%.3f", i ? "," : "", v[i].s);
    printf(" t="); for (i = 0; i < count; i++) printf("%s%.3f", i ? "," : "", v[i].t);
    printf(" color="); for (k = 0; k < 4; k++) printf("%s%.5f", k ? "," : "", count ? v[0].color[k] : 0);
    printf(" scissorOn=%u scissorX=%u scissorY=%u scissorW=%u scissorH=%u blendOn=%u srcRGB=0x%x dstRGB=0x%x target0=%u env0=0x%08x env=", s.scissorOn, s.scissorX, s.scissorY,
           s.scissorW, s.scissorH, s.blendOn, s.srcRGB, s.dstRGB, s.targets[0], s.env[0]);
    for (i = 0; i < XGS_S_ENV_WORDS; i++) printf("%s%08x", i ? "," : "", s.env[i]);
    printf(" srcA=0x%x dstA=0x%x mask=%u alphaTest=%u depthTest=%u stencilTest=%u logicOp=%u fog=%u shade=0x%x front=0x%x back=0x%x internal=0x%x format=0x%x type=0x%x", s.srcA, s.dstA,
           s.colorMask, s.alphaTest, s.depthTest, s.stencilTest, s.logicOp, s.fog, s.shade, s.polygonFront, s.polygonBack, t.internal, t.format, t.type);
    printf(" name=%u width=%u height=%u picture=0x%x row=%u revision=0x%x\n", t.name, t.width, t.height, t.picture, t.row, t.revision);
  }
  return 0;
}
