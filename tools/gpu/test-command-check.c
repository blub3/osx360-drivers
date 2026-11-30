/*
 * test-command-check: host tests for XenosGPU's address check (GPU plan step 1.4).
 *
 * Runs the commands of every libxenos test through xenosCheckCommands (they must pass), every
 * reject case (each must be refused for its expected reason), XenosGPU's own display shaders
 * through the shader check, and edge cases of the region check. No Xbox needed.
 *
 *   gcc -std=c99 -Wall -I XenosGPU/src -I libxenos -o /tmp/test-command-check tools/gpu/test-command-check.c \
 *       XenosGPU/src/XenosCommandCheck.c libxenos/xenos_cmd.c libxenos/xenos_tests.c libxenos/xenos_staged_tests.c libxenos/xenos_vertex_tests.c libxenos/xenos_quad_tests.c libxenos/xenos_state.c libxenos/xenos_shader.c && /tmp/test-command-check
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "XenosCommandCheck.h"
#include "xenos_cmd.h"
#include "xenos_tests.h"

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
    reason = xenosCheckCommands(commands, kXenosCheckMaxWords + 1, &context, &result);
    expect(reason == kXenosCheckTruncated, "batch over 4096 words", reason, &result);
    /* A client without allocations cannot resolve anywhere. */
    XenosCheckContext none = { 1920, 1080, regions, 0, NULL };
    xenos_cmd_init(&cmd, commands, XENOS_TEST_COMMAND_WORDS);
    xenos_test_prepare(&memory);
    xenos_tests[0].build(&memory, 0, &cmd);
    reason = xenosCheckCommands(commands, cmd.count, &none, &result);
    expect(reason != kXenosCheckOK, "client without allocations", reason, &result);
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

  printf("test-command-check: %s (%u failures)\n", gFailures ? "FAIL" : "PASS", gFailures);
  return gFailures != 0;
}
