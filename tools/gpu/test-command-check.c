/*
 * test-command-check: host tests for XenosGPU's address check (GPU plan step 1.4).
 *
 * Runs the commands of every libxenos test through xenosCheckCommands (they must pass), every
 * reject case (each must be refused for its expected reason), XenosGPU's own display shaders
 * through the shader check, and edge cases of the region check. No Xbox needed.
 *
 *   gcc -std=c99 -Wall -I XenosGPU/src -I libxenos -o /tmp/test-command-check tools/gpu/test-command-check.c \
 *       XenosGPU/src/XenosCommandCheck.c libxenos/xenos_cmd.c libxenos/xenos_tests.c libxenos/xenos_staged_tests.c libxenos/xenos_vertex_tests.c libxenos/xenos_quad_tests.c libxenos/xenos_2d.c libxenos/xenos_2d_probe.c libxenos/xenos_2d_tests.c libxenos/xenos_2d_catalog.c libxenos/xenos_state.c libxenos/xenos_shader.c && /tmp/test-command-check
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "XenosCommandCheck.h"
#include "xenos_cmd.h"
#include "xenos_tests.h"
#include "xenos_2d.h"

static unsigned gFailures;

static void expect(int ok, const char *what, uint32_t reason, const XenosCheckResult *r) {
  printf("  %s %-46s reason %2u word %4u detail 0x%08x draws %u resolves %u\n", ok ? "ok:  " : "FAIL:", what,
         reason, r->word, r->detail, r->draws, r->resolves);
  if (!ok) gFailures++;
}

int main(void) {
  static uint32_t memoryWords[XENOS_TEST_MEMORY / 4];
  static uint32_t commands[XENOS_TEST_COMMAND_WORDS];
  XenosTestMemory memory = { 0x09000000, memoryWords };
  XenosCheckRegion regions[2] = { { 0x09000000, XENOS_TEST_MEMORY }, { 0x0A000000, 4096 } };
  uint8_t used[2];
  XenosCheckContext context = { 1920, 1080, regions, 2, used };
  XenosCheckResult result;

  printf("tests (must pass):\n");
  for (uint32_t i = 0; i < xenos_test_count; i++) {
    XenosCmd cmd;
    xenos_cmd_init(&cmd, commands, XENOS_TEST_COMMAND_WORDS);
    xenos_test_prepare(&memory);
    uint32_t words = xenos_tests[i].build(&memory, 7, &cmd);
    uint32_t reason = xenosCheckCommands(commands, words, &context, &result);
    char what[64];
    snprintf(what, sizeof what, "%s (%u words)", xenos_tests[i].name, words);
    expect(words != 0 && reason == kXenosCheckOK && used[0] == 1 && used[1] == 0, what, reason, &result);
  }

  printf("reject cases (must be refused for the given reason):\n");
  for (uint32_t i = 0; i < xenos_reject_count; i++) {
    XenosCmd cmd;
    xenos_cmd_init(&cmd, commands, XENOS_TEST_COMMAND_WORDS);
    uint32_t words = xenos_reject_cases[i].build(&memory, &cmd);
    uint32_t reason = xenosCheckCommands(commands, words, &context, &result);
    expect(reason == xenos_reject_cases[i].reason, xenos_reject_cases[i].name, reason, &result);
  }

  printf("XenosGPU's display shaders (initDisplayState):\n");
  static const uint32_t vs[] = { 0x000D2003, 0x00001000, 0xC2000000, 0x00001005, 0x00001000, 0xC4000000,
                                 0x00001006, 0x00002000, 0x00000000, 0x0B482000, 0x00253B48, 0x00000002,
                                 0x01481000, 0x40393A88, 0x00000003, 0x140F803E, 0x00000000, 0xE2010100,
                                 0x140F8000, 0x00000000, 0xE2020200 };
  static const uint32_t ps[] = { 0x00031002, 0x00001000, 0xC4000000, 0x00001003, 0x00002000, 0x00000000,
                                 0x10000001, 0x1FFFF688, 0x00000000, 0x140F8000, 0x00000000, 0xE2000000 };
  memset(&result, 0, sizeof result);
  expect(xenosCheckShader(vs, 21) == kXenosCheckOK, "display vertex shader accepted", 0, &result);
  expect(xenosCheckShader(ps, 12) == kXenosCheckOK, "display pixel shader accepted", 0, &result);
  expect(xenosCheckShader(ps, 6) != kXenosCheckOK, "pixel shader cut after its CF refused", 0, &result);
  expect(xenosCheckShader(ps, 11) != kXenosCheckOK, "shader not a multiple of 3 words refused", 0, &result);

  printf("region edges:\n");
  {
    XenosCmd cmd;
    uint32_t reason;
    /* A resolve whose 4 KiB end lands exactly at the end of the second region: allowed. */
    xenos_cmd_init(&cmd, commands, XENOS_TEST_COMMAND_WORDS);
    xenos_vertices(&cmd, 0x09002000, 48, 0x09002040, 32);
    xenos_scissors(&cmd, 32, 32);
    xenos_edram_mode(&cmd, XENOS_EDRAM_COPY);
    xenos_resolve_target(&cmd, 0x0A000000, 32, 32, XENOS_RESOLVE_CONVERT, XENOS_RESOLVE_FORMAT);
    xenos_draw(&cmd, XENOS_PRIM_RECTLIST, 3);
    reason = xenosCheckCommands(commands, cmd.count, &context, &result);
    expect(reason == kXenosCheckOK && used[0] && used[1], "resolve filling a region exactly", reason, &result);
    /* One word further: refused. */
    commands[cmd.count - 6] = 0x0A000004;   /* RB_COPY_DEST_BASE in the resolve target packet */
    reason = xenosCheckCommands(commands, cmd.count, &context, &result);
    expect(reason == kXenosCheckResolveTarget, "resolve 4 bytes past a region", reason, &result);
    /* Spanning two regions is not one region: refused. */
    regions[1].base = 0x09000000 + XENOS_TEST_MEMORY;
    commands[cmd.count - 6] = 0x09000000 + XENOS_TEST_MEMORY - 2048;
    reason = xenosCheckCommands(commands, cmd.count, &context, &result);
    expect(reason == kXenosCheckResolveTarget, "resolve across two adjacent allocations", reason, &result);
    regions[1].base = 0x0A000000;
    /* Wrap-around: a destination near 4 GiB. */
    commands[cmd.count - 6] = 0xFFFFF800;
    reason = xenosCheckCommands(commands, cmd.count, &context, &result);
    expect(reason == kXenosCheckResolveTarget, "resolve wrapping past 4 GiB", reason, &result);
    /* A batch of nothing and a batch too long. */
    reason = xenosCheckCommands(commands, 0, &context, &result);
    expect(reason == kXenosCheckEmpty, "empty batch", reason, &result);
    /* A1 (decision 50): the check reads up to kXenosCheckLimitWords; the count is refused before any word is read. */
    reason = xenosCheckCommands(commands, kXenosCheckLimitWords + 1, &context, &result);
    expect(reason == kXenosCheckTruncated, "batch over 7,680 words", reason, &result);
    /* A client without allocations cannot resolve anywhere. */
    XenosCheckContext none = { 1920, 1080, regions, 0, NULL };
    xenos_cmd_init(&cmd, commands, XENOS_TEST_COMMAND_WORDS);
    xenos_test_prepare(&memory);
    xenos_tests[0].build(&memory, 0, &cmd);
    reason = xenosCheckCommands(commands, cmd.count, &none, &result);
    expect(reason != kXenosCheckOK, "client without allocations", reason, &result);
    /* Index DMA: a buffer ending exactly at the end of an allocation, and every way out of it. */
    {
      /* 6 indices, counted as 24 bytes: the buffer's last byte is the region's last byte. */
      uint32_t batch[] = { 0xC0012D00, 0x00040208, XENOS_EDRAM_COLOR_DEPTH, 0xC0032200, 0, (6u << 16) | XENOS_PRIM_TRILIST, 0x0A000000 + 4096 - 24, 6 | (1u << 30) };
      uint32_t prim, *draw = batch + 3;
      reason = xenosCheckCommands(batch, 8, &context, &result);
      expect(reason == kXenosCheckOK && used[1], "index buffer ending exactly at a region's end", reason, &result);
      draw[3] = 0x0A000000 + 4096 - 22;
      reason = xenosCheckCommands(batch, 8, &context, &result);
      expect(reason == kXenosCheckIndexBuffer, "index buffer 2 bytes past a region's end", reason, &result);
      regions[1].base = 0x09000000 + XENOS_TEST_MEMORY;
      draw[3] = 0x09000000 + XENOS_TEST_MEMORY - 12;
      reason = xenosCheckCommands(batch, 8, &context, &result);
      expect(reason == kXenosCheckIndexBuffer, "index buffer across two adjacent allocations", reason, &result);
      regions[1].base = 0x0A000000;
      draw[3] = 0x0A000000;
      for (prim = 0; prim < 64; prim++) {
        draw[2] = (6u << 16) | prim;
        reason = xenosCheckCommands(batch, 8, &context, &result);
        expect((prim >= 1 && prim <= 6) ? reason == kXenosCheckOK : reason == kXenosCheckDraw, "primitive types of an indexed draw",
               reason, &result);
      }
      /* Every single initiator, size and address bit that is not part of the form. */
      for (uint32_t bit = 6; bit < 16; bit++) {
        draw[2] = (6u << 16) | XENOS_PRIM_TRILIST | (1u << bit);
        reason = xenosCheckCommands(batch, 8, &context, &result);
        expect(reason == kXenosCheckDraw, "an initiator bit outside the form", reason, &result);
      }
      draw[2] = (6u << 16) | XENOS_PRIM_TRILIST;
      for (uint32_t bit = 24; bit < 30; bit++) {
        draw[4] = 6 | (1u << 30) | (1u << bit);
        reason = xenosCheckCommands(batch, 8, &context, &result);
        expect(reason == kXenosCheckDraw, "a size bit outside the form", reason, &result);
      }
      for (uint32_t swap = 0; swap < 4; swap++) {
        draw[4] = 6 | (swap << 30);
        reason = xenosCheckCommands(batch, 8, &context, &result);
        expect(reason == kXenosCheckOK, "a swap mode", reason, &result);
      }
      draw[4] = 6 | (1u << 30);
      draw[1] = 1;
      reason = xenosCheckCommands(batch, 8, &context, &result);
      expect(reason == kXenosCheckDraw, "viz query in an indexed draw", reason, &result);
      draw[1] = 0;
      draw[4] = 5 | (1u << 30);
      reason = xenosCheckCommands(batch, 8, &context, &result);
      expect(reason == kXenosCheckDraw, "fewer indices in the size word than in the initiator", reason, &result);
      /* An indexed draw is still a draw: in copy mode it needs a resolve target, and its vertex fetches are checked. */
      draw[2] = (6u << 16) | XENOS_PRIM_TRILIST;
      draw[4] = 6 | (1u << 30);
      batch[2] = XENOS_EDRAM_COPY;
      reason = xenosCheckCommands(batch, 8, &context, &result);
      expect(reason == kXenosCheckResolveTarget, "indexed draw in copy mode without a target", reason, &result);
      batch[2] = XENOS_EDRAM_COLOR_DEPTH;
      {
        uint32_t with[] = { 0xC0062D00, (1u << 16) | 0x78, 0x00001003, 48 | 2, 0x09000003, 32 | 2, 0, 0,
                            0xC0012D00, 0x00040208, XENOS_EDRAM_COLOR_DEPTH, 0xC0032200, 0,
                            (6u << 16) | XENOS_PRIM_TRILIST, 0x0A000000, 6 | (1u << 30) };
        reason = xenosCheckCommands(with, 16, &context, &result);
        expect(reason == kXenosCheckVertexFetch, "indexed draw with vertices outside the memory", reason, &result);
        with[2] = 0x09000003;
        reason = xenosCheckCommands(with, 16, &context, &result);
        expect(reason == kXenosCheckOK && result.draws == 1, "indexed draw with its vertices inside", reason, &result);
      }
      /* The largest draw: 65,535 indices, 262,140 bytes, larger than any region here. */
      draw[2] = (65535u << 16) | XENOS_PRIM_TRILIST;
      draw[4] = 65535 | (1u << 30);
      reason = xenosCheckCommands(batch, 8, &context, &result);
      expect(reason == kXenosCheckIndexBuffer, "65,535 indices in 4 KiB", reason, &result);
    }
    /* Step 1.5: the kernel's idle wait passes, a wait on other bits or for another value does not. */
    uint32_t idleWait[] = { 0xC0035200, 0x05d0, 0, 0x5F601000, 1 };
    reason = xenosCheckCommands(idleWait, 5, &context, &result);
    expect(reason == kXenosCheckOK, "WAIT_REG_EQ idle wait (XenosGPU's form)", reason, &result);
    idleWait[3] = 0x00001000;
    reason = xenosCheckCommands(idleWait, 5, &context, &result);
    expect(reason == kXenosCheckOK, "WAIT_REG_EQ idle wait on one busy bit", reason, &result);
    idleWait[3] = 0x00000001;
    reason = xenosCheckCommands(idleWait, 5, &context, &result);
    expect(reason == kXenosCheckPacketForm, "WAIT_REG_EQ on a bit outside the idle mask", reason, &result);
  }

  /* B-01 (roadmap): the screen surface. Its owner's submissions get the second scanout buffer as one more region
     (XenosGPU_Submit.cpp: base 0x0F800000, 8 MiB); every other client's do not. A fill of the whole 1920 x 1080
     surface in the scanout's byte order, chunk by chunk, with the scratch in the client's own memory. */
  printf("screen surface (B-01):\n");
  {
    static uint32_t scratchWords[XENOS_2D_SCRATCH / 4];
    XenosCheckRegion owner[2] = { { 0x09000000, XENOS_TEST_MEMORY }, { 0x0F800000, 0x800000 } };
    uint8_t ownerUsed[2];
    XenosCheckContext ownerContext = { 1920, 1080, owner, 2, ownerUsed };
    XenosCheckContext otherContext = { 1920, 1080, owner, 1, ownerUsed };
    Xenos2DScratch scratch = { 0x09000000, scratchWords };
    Xenos2DOp op;
    uint32_t chunks, c, bad = 0, reason = 0;
    memset(&op, 0, sizeof op);
    op.kind = XENOS_2D_FILL;
    op.color = 0xFF336699;
    expect(xenos_2d_surface_init(&op.dst, 0x0F800000, 1920, 1080) <= 0x800000, "the 1080p surface fits in 8 MiB", 0, &result);
    op.dst.format = XENOS_2D_SCANOUT;
    op.rect.right = 1920;
    op.rect.bottom = 1080;
    chunks = xenos_2d_chunks(&op);
    for (c = 0; c < chunks; c++) {
      XenosCmd cmd;
      xenos_cmd_init(&cmd, commands, XENOS_TEST_COMMAND_WORDS);
      xenos_2d_record(&cmd, &op, c, &scratch);
      reason = xenosCheckCommands(commands, cmd.count, &ownerContext, &result);
      if (cmd.overflow || reason != kXenosCheckOK || !ownerUsed[1]) bad++;
    }
    expect(chunks > 0 && bad == 0, "the owner fills the whole surface", reason, &result);
    for (c = 0, bad = 0; c < chunks; c++) {
      XenosCmd cmd;
      xenos_cmd_init(&cmd, commands, XENOS_TEST_COMMAND_WORDS);
      xenos_2d_record(&cmd, &op, c, &scratch);
      reason = xenosCheckCommands(commands, cmd.count, &otherContext, &result);
      if (reason != kXenosCheckResolveTarget) bad++;
    }
    expect(bad == 0, "another client: every chunk refused", reason, &result);
    /* A surface that claims more rows than the 8 MiB hold: the last chunks reach past the region. */
    xenos_2d_surface_init(&op.dst, 0x0F800000, 1920, 1120);
    op.dst.format = XENOS_2D_SCANOUT;
    op.rect.bottom = 1120;
    chunks = xenos_2d_chunks(&op);
    for (c = 0, bad = 0; c < chunks; c++) {
      XenosCmd cmd;
      xenos_cmd_init(&cmd, commands, XENOS_TEST_COMMAND_WORDS);
      xenos_2d_record(&cmd, &op, c, &scratch);
      reason = xenosCheckCommands(commands, cmd.count, &ownerContext, &result);
      if (reason == kXenosCheckResolveTarget || reason == kXenosCheckResolveBounds) bad++;
    }
    expect(chunks > 0 && bad > 0, "the owner: 1,120 rows reach past the buffer", reason, &result);
    /* The desktop's own buffer just below the surface is no region of anybody's. */
    xenos_2d_surface_init(&op.dst, 0x0F800000 - 0x800000, 1920, 1080);
    op.dst.format = XENOS_2D_SCANOUT;
    op.rect.bottom = 1080;
    {
      XenosCmd cmd;
      xenos_cmd_init(&cmd, commands, XENOS_TEST_COMMAND_WORDS);
      xenos_2d_record(&cmd, &op, 0, &scratch);
      reason = xenosCheckCommands(commands, cmd.count, &ownerContext, &result);
      expect(reason == kXenosCheckResolveTarget, "the owner: the buffer below the surface", reason, &result);
    }
  }

  printf("test-command-check: %s (%u failures)\n", gFailures ? "FAIL" : "PASS", gFailures);
  return gFailures != 0;
}
